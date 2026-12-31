/* Ver ds_net.h. */
#ifndef _WIN32
#define _GNU_SOURCE
#endif
#include "ds_net.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "air.h"
#include "lang.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#include <unistd.h>
#endif

#define HZ 67027964 /* ciclos do ARM9 por segundo */
enum { FRAME = 1120380 /* um quadro */, MS = HZ / 1000 };
enum { COAST_MS = 400, TALK_MS = 1000, ROUND = 48, JUMP_MS = 100, FAR_N = 6, KNOT_MS = 300, B_MAC = 0, B_WAIT = 1 /* 1 byte: por quem espera; e 1 por lugar: quantas vezes desfez um nó com ele */, WAIT_LEN = 1 + DSNET_SEATS };
/* COAST_MS: quanto se anda sem notícia do outro numa conversa; o jogo aguenta alguns segundos sem resposta, então 0,4 s não o assusta, e uma oscilação do Wi-Fi não chega a parar ninguém */
typedef struct { int64_t t; uint32_t a, b, c; } Wire;
_Static_assert(DSNET_DATA + sizeof(Wire) <= AIR_MSG_MAX, "a maior mensagem do aparelho tem de caber no meio");

static bool g_on;
void dsnet_use(bool on, const char *ip) { g_on = on; air_use_lan(on, ip); }
bool dsnet_wanted(void) { return g_on; }

static int64_t us(void) {
#ifdef _WIN32
  static LARGE_INTEGER f;
  LARGE_INTEGER t;
  if (!f.QuadPart) QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&t);
  return t.QuadPart / f.QuadPart * 1000000 + t.QuadPart % f.QuadPart * 1000000 / f.QuadPart;
#else
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
#endif
}
int64_t dsnet_us(void) { return us(); }
static int64_t cyc(int64_t u) { return u / 1000000 * HZ + u % 1000000 * HZ / 1000000; }

uint32_t dsnet_machine(void) {
  char s[400] = "";
  size_t n = 0;
#ifdef _WIN32
  DWORD k = 200, vol = 0;
  if (GetComputerNameA(s, &k)) n = k;
  GetVolumeInformationA("C:\\", NULL, 0, &vol, NULL, NULL, NULL, 0);
  n += (size_t)snprintf(s + n, sizeof s - n, "%08lX", (unsigned long)vol);
#else
  if (gethostname(s, 200) != 0) s[0] = 0;
  s[199] = 0;
  n = strlen(s);
  FILE *f = fopen("/etc/machine-id", "r");
  if (f) { n += fread(s + n, 1, 64, f); fclose(f); }
#endif
  const char *e = getenv("POKE_LAN_MACHINE"); /* ensaio: dois "computadores" num só */
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; i++) h = (h ^ (uint8_t)s[i]) * 16777619u;
  for (; e && *e; e++) h = (h ^ (uint8_t)*e) * 16777619u;
  return h ^ h >> 15;
}

void dsnet_init(DsNet *d, const char *gen, const char *tag, const char *name, int profile, const uint8_t mac[6]) {
  int lang = d->lang;
  memset(d, 0, sizeof *d);
  d->on = true; d->lang = lang; d->profile = profile;
  snprintf(d->gen, sizeof d->gen, "%s", gen);
  snprintf(d->tag, sizeof d->tag, "%s", tag ? tag : "");
  snprintf(d->name, sizeof d->name, "%s", name);
  memcpy(d->mac, mac, 6);
}

void dsnet_enable(DsNet *d, bool on) {
  if (on == (d->air != NULL)) return;
  if (!on) { air_close(d->air); d->air = NULL; memset(d->peer, 0, sizeof d->peer); d->frozen = false; return; }
  d->air = air_open(d->gen, d->tag, d->name, d->profile);
  if (!d->air) { snprintf(d->notice, sizeof d->notice, "%s", TR(d->lang, "The local network could not be opened", "Não foi possível abrir a rede local")); d->notice_new = true; return; }
  air_publish(d->air, B_MAC, d->mac, 6);
  air_set_paused(d->air, d->paused);
}
void dsnet_pause(DsNet *d, bool paused) { if (d->paused == paused) return; d->paused = paused; if (d->air) air_set_paused(d->air, paused); }

/* o relógio do jogo, sem os trancos de cada quadro */
static int64_t smooth(DsNet *d, int64_t now) {
  int64_t r = cyc(us()), m = now - r, v;
  if (d->paused) { d->mean_ok = false; return now; }
  if (!d->mean_ok || m - d->mean > 6 * FRAME || d->mean - m > 6 * FRAME) { d->mean = m; d->mean_ok = true; }
  v = r + d->mean;
  return v > now + FRAME ? now + FRAME : v < now - FRAME ? now - FRAME : v;
}

static void note(DsNet *d, const char *fmt, const char *who) { snprintf(d->notice, sizeof d->notice, fmt, who); d->notice_new = true; }

void dsnet_poll(DsNet *d, int64_t now, bool full) {
  if (!d->air) return;
  int64_t u = us(), v = smooth(d, now);
  d->now = now;
  if (!full && u - d->step_us < 5000) return;
  if (full && d->mean_ok) d->mean += (now - cyc(u) - d->mean) / 64;
  d->step_us = u;
  air_poll(d->air, (uint64_t)v);
  for (int k = 0; k < DSNET_SEATS; k++) {
    uint32_t s = air_session(d->air, k);
    if (s != d->peer[k].session) {
      char old[40];
      memcpy(old, d->peer[k].name, sizeof old);
      memset(&d->peer[k], 0, sizeof d->peer[k]);
      d->peer[k].session = s;
      if (s) {
        int prof = 1;
        const char *nm = air_name(d->air, k, &prof);
        snprintf(d->peer[k].name, sizeof d->peer[k].name, prof > 1 ? "%s P%d" : "%s", nm, prof);
        note(d, TR(d->lang, "Connected to %s", "Conectado com %s"), d->peer[k].name);
      } else note(d, TR(d->lang, "%s left", "%s saiu"), old);
    }
    if (!s) continue;
    if (!d->peer[k].mac_ok) {
      uint8_t b[AIR_BOARD_MAX];
      if (air_read(d->air, k, B_MAC, b) == 6) {
        memcpy(d->peer[k].mac, b, 6);
        d->peer[k].mac_ok = true;
        d->peer[k].clash = !memcmp(b, d->mac, 6);
        if (d->peer[k].clash) note(d, "%s", TR(d->lang, "The other game has the same address (the same game and profile): open one of them in another profile", "O outro jogo tem o mesmo endereço (o mesmo jogo e perfil): abra um deles em outro perfil"));
      }
    }
    uint64_t w = air_walk(d->air, k);
    if (w == d->peer[k].walk) continue;
    int64_t raw = v - (int64_t)w;
    d->peer[k].walk = w; d->peer[k].walk_us = u;
    if (d->paused || d->frozen || air_paused(d->air, k)) { d->peer[k].n = 0; if (d->peer[k].off_ok) continue; } /* com um dos dois parado, a diferença entre os relógios muda e não diz nada */
    if (!d->peer[k].off_ok) { d->peer[k].off = d->peer[k].least = raw; d->peer[k].off_ok = true; d->peer[k].n = 0; }
    if (!d->peer[k].n || raw < d->peer[k].least) d->peer[k].least = raw;
    /* fora de uma conversa um dos dois pode ficar parado sem avisar (a janela arrastada, o computador ocupado), e a conversa pode começar logo depois: um erro grande demais para ser a rede não espera a rodada */
    if (d->peer[k].talk <= now && (raw < d->peer[k].off - (int64_t)JUMP_MS * MS || (raw > d->peer[k].off + (int64_t)JUMP_MS * MS && ++d->peer[k].away >= FAR_N))) { d->peer[k].off = d->peer[k].least = raw; d->peer[k].n = d->peer[k].away = 0; continue; }
    if (raw <= d->peer[k].off + (int64_t)JUMP_MS * MS) d->peer[k].away = 0;
    if (++d->peer[k].n < ROUND) continue;
    d->peer[k].n = 0;
    int64_t e = d->peer[k].least - d->peer[k].off;
    if (d->peer[k].talk > now) e = e > MS ? MS : e < -MS ? -MS : e;
    d->peer[k].off += e;
  }
}

bool dsnet_pop(DsNet *d, int *seat, DsNetMsg *m, uint8_t *data) {
  static uint8_t b[AIR_MSG_MAX];
  uint32_t type, n;
  Wire w;
  while (d->air && air_recv(d->air, seat, &type, b, &n)) {
    int k = *seat;
    if (n < sizeof w || n - sizeof w > DSNET_DATA || d->peer[k].clash) continue;
    if (d->peer[k].session != air_session(d->air, k)) dsnet_poll(d, d->now, true); /* chegou agora mesmo */
    if (!d->peer[k].off_ok) { d->lost++; continue; }
    memcpy(&w, b, sizeof w);
    *m = (DsNetMsg){(int)type, w.t + d->peer[k].off, w.a, w.b, w.c, n - (uint32_t)sizeof w};
    memcpy(data, b + sizeof w, m->len);
    d->got++;
    return true;
  }
  return false;
}

void dsnet_send(DsNet *d, int type, int64_t t, uint32_t a, uint32_t b, uint32_t c, const void *data, uint32_t n) {
  static uint8_t o[AIR_MSG_MAX];
  if (!d->air || n > DSNET_DATA) return;
  Wire w = {t, a, b, c};
  memset(o, 0, sizeof w);
  memcpy(o, &w, sizeof w);
  if (n) memcpy(o + sizeof w, data, n);
  for (int k = 0; k < DSNET_SEATS; k++) if (air_present(d->air, k) && !d->peer[k].clash) { if (air_send(d->air, k, (uint32_t)type, o, (uint32_t)sizeof w + n)) d->sent++; else d->lost++; }
}

void dsnet_talk(DsNet *d, int k, int64_t now) { d->peer[k].talk = now + (int64_t)TALK_MS * MS; }

/* Cada um tem a própria conta da diferença entre os relógios. Se as contas discordam (alguém ficou parado sem avisar), dois podem achar ao mesmo tempo que o outro está atrás e esperar para sempre. Por
 * isso cada um publica por quem espera: se a espera dá a volta e chega aqui, ninguém está atrás de verdade, e a conta recomeça de onde os dois estão. O outro lado do nó recomeça a dele junto. */
static bool knot(const DsNet *d, int k) {
  int me = air_seat(d->air);
  unsigned seen = 1u << k, next = seen;
  while (next) {
    unsigned found = 0;
    for (int j = 0; j < DSNET_SEATS; j++) {
      uint8_t b[AIR_BOARD_MAX];
      if ((next & (1u << j)) && j != me && air_read(d->air, j, B_WAIT, b) == WAIT_LEN) found |= b[0];
    }
    if (me >= 0 && (found & (1u << me))) return true;
    next = found & ~seen & ((1u << DSNET_SEATS) - 1);
    seen |= next;
  }
  return false;
}

static void restart(DsNet *d, int k, int64_t now) { d->peer[k].off = now - (int64_t)d->peer[k].walk; d->peer[k].n = d->peer[k].away = 0; d->peer[k].knot_us = 0; }

bool dsnet_hold(DsNet *d, int64_t now, bool cheia) {
  bool h = false;
  uint8_t who = 0, b[AIR_BOARD_MAX];
  int me = d->air ? air_seat(d->air) : -1;
  int64_t u = us();
  if (d->air) for (int k = 0; k < DSNET_SEATS; k++) {
    if (!d->peer[k].session || !d->peer[k].off_ok || d->peer[k].talk <= now) { d->peer[k].knot_us = 0; continue; }
    if (me >= 0 && air_read(d->air, k, B_WAIT, b) == WAIT_LEN && b[1 + me] != d->peer[k].untied) { d->peer[k].untied = b[1 + me]; restart(d, k, now); }
    int64_t lead = now - (int64_t)d->peer[k].walk - d->peer[k].off;
    int64_t age = (u - d->peer[k].walk_us) / 1000;
    /* quem parou só volta a andar quando o outro o alcança de verdade: na beira do limite, os dois andariam juntos com uma parada curta a cada quadro */
    int64_t limit = (int64_t)COAST_MS * MS / (d->waiting & (1u << k) ? 16 : 4);
    bool wait = air_paused(d->air, k) ? lead > (int64_t)COAST_MS * MS : lead - (age > COAST_MS ? COAST_MS : age) * MS > limit;
    if (!wait || air_paused(d->air, k) || age > KNOT_MS || !knot(d, k)) d->peer[k].knot_us = 0;
    else if (!d->peer[k].knot_us) d->peer[k].knot_us = u;
    else if (u - d->peer[k].knot_us > (int64_t)KNOT_MS * 1000) { restart(d, k, now); d->knots++; d->mine[k]++; wait = false; }
    if (wait && !cheia) who |= (uint8_t)(1u << k); /* parado, o chip não esvazia a fila; com ela cheia nada mais é lido da rede, nem a notícia que acabaria com a espera: os dois lados travavam para sempre */
  }
  h = who != 0;
  b[0] = d->waiting = who;
  memcpy(b + 1, d->mine, DSNET_SEATS);
  if (d->air) air_publish(d->air, B_WAIT, b, WAIT_LEN); /* pela rede só vai o que mudou */
  if (h && d->frozen) d->frozen_ms += (unsigned)((u - d->frozen_us) / 1000), d->frozen_us += (u - d->frozen_us) / 1000 * 1000;
  else d->frozen_us = u;
#ifdef POKE_LANLOG
  { static int64_t t0; static unsigned k0;                          /* cada parada: em que quadro, quanto durou e o que se sabia do outro */
    if (h && !d->frozen) { t0 = u; k0 = d->knots;
      for (int k = 0; k < DSNET_SEATS; k++) if (who & (1u << k)) fprintf(stderr, "parou em %.2f s por %d: adiantado %.0f ms, sem notícia há %.0f ms, pausado=%d\n", (double)now / (MS * 1000.0), k,
        (double)(now - (int64_t)d->peer[k].walk - d->peer[k].off) / MS, (double)(u - d->peer[k].walk_us) / 1000, air_paused(d->air, k)); }
    if (!h && d->frozen && u - t0 > 0) fprintf(stderr, "  voltou depois de %.0f ms (nós %u)\n", (double)(u - t0) / 1000, d->knots - k0); }
#endif
  d->frozen = h;
  return h;
}

void dsnet_sleep(DsNet *d) {
#ifdef _WIN32
  Sleep(1);
#else
  nanosleep(&(struct timespec){0, 1000000}, NULL);
#endif
  dsnet_poll(d, d->now, false);
}

int dsnet_count(const DsNet *d) { int c = 0; for (int k = 0; k < DSNET_SEATS; k++) c += d->peer[k].session != 0 && !d->peer[k].clash; return c; }

int dsnet_status(DsNet *d, char *names, unsigned n, bool *paused) {
  names[0] = 0;
  *paused = false;
  for (int k = 0; k < DSNET_SEATS; k++) if (d->peer[k].session && !d->peer[k].clash) {
    size_t at = strlen(names);
    snprintf(names + at, n - at, "%s%s", at ? ", " : "", d->peer[k].name);
    *paused |= d->frozen && air_paused(d->air, k);
  }
  int64_t u = us();
  int bad = d->air ? air_trouble(d->air) : AIR_FINE;
  if (bad != AIR_FINE && !d->notice_new && u - d->trouble_us > 1000000) {
    d->trouble_us = u;
    note(d, "%s", bad == AIR_DOWN ? TR(d->lang, "Connection lost, trying again", "A conexão caiu, tentando de novo") : TR(d->lang, "The other game is from another version: update both", "O outro jogo é de outra versão: atualize os dois"));
  }
  return dsnet_count(d);
}
