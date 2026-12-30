/* Piloto de um jogo com cabo link, comandado por stdin. Motor e link.c do repositório SEM alteração; o laço é o headless() de main_single.c. Só ferramenta de teste. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <fcntl.h>
#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#define Sleep(ms) usleep((ms) * 1000u)
#define timeBeginPeriod(x) (void)0
typedef unsigned long DWORD;
#endif
#include <SDL.h>
#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif
#include "game.h"
#include "machine.h"
#include "romsrc.h"
#include "machine_hooks.h"
RomRange g_rom_range;
static Machine g;
#ifdef EH_GBA
#define RETRATO fprintf(stderr, "PRESO quadro %ld host=%d cic=%llu last=%llu near_ok=%d near=%llu had_off=%d al=%d off=%lld peer_t=%llu qn=%d par=%d fil=%d end=%llu susp=%lld fd=%d tx=%u/%u rx=%u\n", frame, g.link.host, (unsigned long long)g.cycles, (unsigned long long)g.lan.last, g.lan.near_ok, (unsigned long long)g.lan.near_t, g.lan.had_off, g.lan.aligned, (long long)g.lan.off, (unsigned long long)g.lan.peer_t, g.lan.qn, g.sio_parent, g.sio_child, (unsigned long long)g.sio_end, (long long)g.link.susp_ms, g.link.fd, g.link.tx_next, g.link.tx_seq, g.link.rx_seq);
#else
#define RETRATO fprintf(stderr, "PRESO quadro %ld lead=%d dots=%llu last=%llu near_ok=%d near=%llu had_off=%d al=%d off=%lld peer_t=%llu lpeer=%llu qn=%d q0=%llu mst=%d slv=%d send=%llu have=%d susp=%lld fd=%d tx=%u/%u rx=%u\n", frame, g.lan.lead, (unsigned long long)g.dots, (unsigned long long)g.lan.last, g.lan.near_ok, (unsigned long long)g.lan.near_t, g.lan.had_off, g.lan.aligned, (long long)g.lan.off, (unsigned long long)g.lan.peer_t, (unsigned long long)g.link.peer_t, g.lan.qn, (unsigned long long)g.lan.q[0].t0, g.ser_master, g.ser_slave, (unsigned long long)g.ser_end, g.lan.have, (long long)g.link.susp_ms, g.link.fd, g.link.tx_next, g.link.tx_seq, g.link.rx_seq);
#endif
static long vi = -1, vf; static FILE *vid, *aud, *wf; static struct { uint32_t a; int n; } wl[24]; static int nwl; static uint8_t wold[512], wnew[512];
#ifdef EH_GBA
static uint8_t *at(uint32_t a, int n) { if (a >= 0x02000000 && a + n <= 0x02040000) return &g.ewram[a - 0x02000000]; if (a >= 0x03000000 && a + n <= 0x03008000) return &g.iwram[a - 0x03000000]; return NULL; }
#else
static uint8_t *at(uint32_t a, int n) { if (a >= 0xFF80 && a + n <= 0xFFFF) return &g.hram[a - 0xFF80]; if (a >= 0xFF00 && a + n <= 0xFF80) return &g.io[a - 0xFF00]; if (a >= 0xC000 && a - 0xC000 + n <= sizeof g.wram) return &g.wram[a - 0xC000]; return NULL; }
#endif
static void rgb(FILE *f) { static uint8_t b[SCREEN_W * SCREEN_H * 3]; for (int i = 0; i < SCREEN_W * SCREEN_H; i++) { uint32_t c = g.fb[i]; b[3*i] = c >> 16; b[3*i+1] = c >> 8; b[3*i+2] = c; } fwrite(b, 1, sizeof b, f); }
int main(int argc, char **argv) {
  /* piloto ROM SAVE SOCK RELOGIO */
  long frame = 0, stalls = 0; char ln[4096];
  setvbuf(stdout, NULL, _IOFBF, 1 << 16);
  if (!m_load(&g, argv[1], argv[2])) { printf("erro carga: %s\n", g.warn); return 1; }
  ClockFields cf = {0}; if (sscanf(argv[4], "%d-%d-%dT%d:%d", &cf.year, &cf.month, &cf.day, &cf.hour, &cf.minute) == 5) { int64_t alvo = clock_from_fields(&cf); ClockCfg pc = {false, 0}, cli = {true, clock_offset_for(alvo, (int64_t)time(NULL))}; clock_engine_apply(&g, &pc, &cli); }
  link_init(&g.link, getenv("PIL_TC") ? "gbtc" : GAME_GEN, GAME_NAME, 1, GAME_LINK_WINDOW);
  if (strcmp(argv[3], "-")) { int papel = 0; if (getenv("PIL_IP")) { papel = getenv("POKE_LAN_DIRECT")[0] == 'H' ? 1 : 2; link_set_lan(&g.link, getenv("PIL_IP")); } else if (getenv("LAN")) { unsigned h = 5381; for (char *q = argv[3]; *q; q++) h = h * 33 + (unsigned char)*q; FILE *f = fopen(argv[3], "rb"); papel = f ? 2 : 1; if (f) fclose(f); else { f = fopen(argv[3], "wb"); fclose(f); } static char ev[64]; snprintf(ev, sizeof ev, "POKE_LAN_DIRECT=%c:%u", papel == 1 ? 'H' : 'C', 20000 + h % 20000); putenv(ev); link_set_lan(&g.link, NULL); } else link_set_path(&g.link, argv[3]); link_enable(&g.link, true);
    for (int i = 0; i < 200 && g.link.state == LINK_OFF; i++) { link_poll(&g.link, m_ticks(&g)); link_wait(&g.link, 1); }
    printf("escutando %d\n", papel ? papel == 1 : g.link.state == LINK_LISTENING); fflush(stdout);
    for (int i = 0; i < 8000 && !link_connected(&g.link); i++) { link_poll(&g.link, m_ticks(&g)); link_wait(&g.link, 1); }
  }
  printf("pronto %s conectado=%d host=%d\n", GAME_NAME, link_connected(&g.link), g.link.host); fflush(stdout);
  while (fgets(ln, sizeof ln, stdin)) {
    char c = ln[0], p[1024]; unsigned a, k; int n;
    static unsigned ja, jt; static uint16_t jp; static int jh;
    if (c == 'j') { ja = jt = 0; jh = 0; if (sscanf(ln + 1, "%d %x %x", &n, &ja, &jt) == 3) { snprintf(ln, sizeof ln, "r %d 0\n", n); c = 'r'; } } else ja = 0;
    if (c == 'r' && sscanf(ln + 1, "%d %x", &n, &k) == 2) {
      m_set_buttons(&g, (Buttons)k);
      for (int f = 0; f < n; f++) {
        if (ja) { uint8_t *x = at(ja, 2); if (x) { uint16_t q = (uint16_t)(x[0] | x[1] << 8), v = (uint16_t)(q - jp); jp = q; if (jh) jh--; else if (v >= 0x20 && v < 0x1400 && (uint16_t)(jt - q) <= 2u * v) jh = 4; m_set_buttons(&g, (Buttons)(jh > 1 ? 1 : 0)); } }
        m_set_draw(&g, vid || f >= n - 1 || (vi >= 0 && frame >= vi - 1 && frame <= vf)); /* como o turbo: so o estado, sem compor a imagem que ninguem ve */
        { /* ritmo: os dois jogos presos ao relogio, como com janela */
          static double ini = -1, rit = -1; static long base;
          if (rit < 0) { rit = getenv("POKE_RITMO") ? atof(getenv("POKE_RITMO")) : 0; timeBeginPeriod(1); }
          if (rit > 0) { if (ini < 0) { ini = (double)link_us(); base = frame; } double q = ini + (frame - base) * (280896.0 / 16777216.0 * 1e6) / rit, f2 = q - (double)link_us(); if (f2 > 1000) Sleep((DWORD)(f2 / 1000)); if (f2 < -1e6) ini -= f2; }
        }
        static FILE *cf2; static int cfi; if (!cfi) { cfi = 1; if (getenv("PIL_FPS")) { cf2 = fopen(getenv("PIL_FPS"), "wb"); if (cf2) setvbuf(cf2, NULL, _IOFBF, 1 << 16); } }
        { /* PIL_VIDEO=inicio:fim : grava as telas em SAVE.raw (rgb24) */
          static FILE *vo; if (vi == -1) { vi = -2; const char *e = getenv("PIL_VIDEO"); if (e) sscanf(e, "%ld:%ld", &vi, &vf); }
          if (vi >= 0 && frame >= vi && frame <= vf) { if (!vo) { char b[600]; snprintf(b, sizeof b, "%s.raw", argv[2]); vo = fopen(b, "wb"); } if (vo) rgb(vo); if (frame == vf && vo) { fclose(vo); vo = NULL; vi = -2; } }
        }
        { /* PIL_CONGELA=lado:quadro:segundos : este computador engasga nesse quadro */
          static char cl; static long cq = -1; static double cs; if (cq == -1) { cq = -2; const char *e = getenv("PIL_CONGELA"); char l; long q; double z; if (e && sscanf(e, "%c:%ld:%lf", &l, &q, &z) == 3 && l == argv[2][strlen(argv[2]) - 5]) { cl = l; cq = q; cs = z; } }
          if (frame == cq) { fprintf(stderr, "quadro %ld CONGELA %c %.1f s\n", frame, cl, cs); Sleep((DWORD)(cs * 1000)); }
        }
        uint64_t q0 = link_us();
        m_run_frame(&g);
        if (g.link.enabled) {
          link_poll(&g.link, m_ticks(&g));
          for (int t = 0; g.link_waiting && t < 20000; t++) { stalls++; link_publish(&g.link, m_ticks(&g), true); if (t == 3000) { RETRATO } link_wait(&g.link, 2); link_poll(&g.link, m_ticks(&g)); m_run_frame(&g); }
          if (g.link.notice_new) { fprintf(stderr, "quadro %ld link: %s\n", frame, g.link.notice); g.link.notice_new = false; }
        }
        if (cf2) { uint32_t v[2] = {(uint32_t)frame, (uint32_t)(link_us() - q0)}; fwrite(v, 4, 2, cf2); if (frame % 300 == 0) fflush(cf2); } /* custo do quadro, com a espera da rede e sem a do relogio */
        if (wf) { int o = 0; for (int i = 0; i < nwl; i++) { memcpy(wnew + o, at(wl[i].a, wl[i].n), wl[i].n); o += wl[i].n; }
          if (memcmp(wnew, wold, o)) { memcpy(wold, wnew, o); fprintf(wf, "%ld", frame); o = 0; for (int i = 0; i < nwl; i++) { fputc(' ', wf); for (int k = 0; k < wl[i].n; k++) fprintf(wf, "%02x", wnew[o++]); } fputc('\n', wf); } }
        if (vid) rgb(vid);
        if (aud) fwrite(g.apu.buf, 4, g.apu.nbuf, aud);
        g.apu.nbuf = 0; frame++;
      }
      printf("ok %ld %d %ld\n", frame, link_connected(&g.link), stalls);
    } else if (c == 'm') { /* m addr:len addr:len ... */
      char *s = ln + 1; int q;
      while (sscanf(s, " %x:%d%n", &a, &n, &q) == 2) { uint8_t *x = at(a, n); if (!x) printf("? "); else { for (int i = 0; i < n; i++) printf("%02x", x[i]); putchar(' '); } s += q; }
      putchar('\n');
    } else if (c == 'w' && sscanf(ln + 1, "%x %x", &a, &k) == 2) { uint8_t *x = at(a, 1); if (x) *x = (uint8_t)k; printf("ok\n");
    } else if (c == 's' && sscanf(ln + 1, " %1023[^\r\n]", p) == 1) { FILE *f = fopen(p, "wb"); if (f) { fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H); rgb(f); fclose(f); } printf("ok\n");
    } else if (c == 'v') { if (vid) { fclose(vid); fclose(aud); vid = aud = NULL; } if (sscanf(ln + 1, " %1000[^\r\n]", p) == 1) { char q[1100]; vid = fopen(p, "wb"); snprintf(q, sizeof q, "%s.pcm", p); aud = fopen(q, "wb"); } printf("ok\n");
    } else if (c == 'W' && sscanf(ln + 1, " %1023s%n", p, &n) == 1) { /* W arquivo addr:len ... : a cada quadro, grava os bytes vigiados quando mudam */
      char *q = ln + 1 + n; int k2, z; nwl = 0; memset(wold, 0xAA, sizeof wold); wf = fopen(p, "w");
      while (nwl < 24 && sscanf(q, " %x:%d%n", &a, &z, &k2) == 2) { if (at(a, z)) { wl[nwl].a = a; wl[nwl++].n = z; } q += k2; }
      printf("ok %d\n", nwl);
    } else if (c == 'g') { m_save(&g); printf("ok\n");
    } else if (c == 'q') break;
    else printf("?\n");
    fflush(stdout);
  }
  if (wf) fclose(wf);
#ifdef EH_GBA
  fprintf(stderr, "lan: quadros=%ld transf=%llu espera=%.1f ms (%.0f us por transf) pior atraso %llu ciclos, folga %d (pedida %d), desfeita %u, conferencia %u, perdidas %u\n", frame, (unsigned long long)g.lan.nx, g.lan.frame_wait / 1000.0, g.lan.nx ? (double)g.lan.frame_wait / g.lan.nx : 0, (unsigned long long)g.lan.late_max, g.lan.d, g.lan.want, g.lan.resets, g.lan.echo_bad, g.lan.lost);
#else
  fprintf(stderr, "lan: quadros=%ld transf=%llu espera=%.1f ms (%.0f us por transf)\n", frame, (unsigned long long)g.lan.nx, g.lan.frame_wait / 1000.0, g.lan.nx ? (double)g.lan.frame_wait / g.lan.nx : 0);
#endif
  link_enable(&g.link, false); m_save(&g); m_free(&g);
  return 0;
}
