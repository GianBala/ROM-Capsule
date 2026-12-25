/* Miniaplicativos do sistema (HLE). A ordem que o jogo segue, da libctru (aptLaunchLibraryApplet) e conferida com o traço do X: prepara (0x18), espera ficar
 * registrado (0x09), manda o tamanho da cópia da tela (0x0C, comando 2) e recebe a memória dela (comando 3), inicia com o parâmetro (0x1E) e só volta a andar quando o
 * miniaplicativo devolve o parâmetro e o acorda (comando 10). Só o de erro tem tela; os outros respondem na hora com o parâmetro como veio, que é o que o jogo recebe
 * quando o jogador desiste. */
#include <stdio.h>
#include <string.h>

#include "n3ds.h"
#include "svcutil.h"

enum { APPID_APPLICATION = 0x300, APPID_HOMEMENU = 0x101 };
enum { CMD_REQUEST = 2, CMD_RESPONSE = 3, CMD_WAKEUP_EXIT = 10 };
enum { ERR_TYPE_CODE = 0, ERR_TYPE_TEXT = 1, ERR_OFF_CODE = 4, ERR_OFF_TEXT = 0xC, ERR_TEXT_MAX = 1900, ERR_OFF_RESULT = 0xF70 };
#define RES_OK 0u
#define RES_NOT_FOUND 0xC880CFFAu /* o mesmo do APT: não há esse miniaplicativo */

static bool is_error(uint32_t id) { return (id & 0xFF) == 6; } /* 0x206 e 0x406 */
static bool is_library(uint32_t id) { return (id & 0xF00) == 0x200 || (id & 0xF00) == 0x400; }

static void send(N3DS *n, int command, const void *data, uint32_t len, KObj *obj) {
  n->apt_signal = command;
  n->apt_sender = n->applet.id;
  n->apt_len = len > sizeof n->apt_buf ? (uint32_t)sizeof n->apt_buf : len;
  if (n->apt_len) memcpy(n->apt_buf, data, n->apt_len);
  kobj_keep(&n->apt_obj, obj);
  if (n->apt_resume) kobj_signal(n, n->apt_resume);
}

/* A memória onde o jogo guarda a cópia da tela: na FCRAM do sistema, depois da fonte, porque quem copia é a GPU. */
static KObj *capture_memory(N3DS *n, uint32_t size) {
  uint32_t off = n->app_region_size + 0x400000;
  size = (size + 0xFFF) & ~0xFFFu;
  if (!size || size > 0x400000 || (uint64_t)off + size > FCRAM_SIZE) return NULL;
  KObj *m = kobj_new(n, KT_SHMEM);
  if (!m) return NULL;
  m->shm_size = size;
  m->shm_host = n->fcram + off;
  m->shm_def = VA_LINEAR + off;
  return m;
}

static void finish(N3DS *n) {
  Applet *a = &n->applet;
  a->showing = false;
  a->hold = true;
  send(n, CMD_WAKEUP_EXIT, a->param, a->len, NULL);
  a->id = 0;
}

static void put_utf8(char *out, size_t cap, size_t *k, uint32_t ch) {
  char b[4]; size_t l = 0;
  if (ch < 0x80) b[l++] = (char)ch;
  else if (ch < 0x800) { b[l++] = (char)(0xC0 | ch >> 6); b[l++] = (char)(0x80 | (ch & 63)); }
  else { b[l++] = (char)(0xE0 | ch >> 12); b[l++] = (char)(0x80 | (ch >> 6 & 63)); b[l++] = (char)(0x80 | (ch & 63)); }
  if (*k + l + 1 > cap) return;
  memcpy(out + *k, b, l);
  *k += l;
}

static void start_error(N3DS *n) {
  Applet *a = &n->applet;
  const uint8_t *p = a->param;
  a->text[0] = 0;
  if (p[0] == ERR_TYPE_TEXT) {
    size_t k = 0;
    for (int i = 0; i < ERR_TEXT_MAX; i++) {
      uint32_t ch = (uint32_t)(p[ERR_OFF_TEXT + 2 * i] | p[ERR_OFF_TEXT + 2 * i + 1] << 8);
      if (!ch) break;
      if ((ch >= 0xD800 && ch < 0xE000) || (ch < 0x20 && ch != '\n')) ch = ' ';
      put_utf8(a->text, sizeof a->text, &k, ch);
    }
    a->text[k] = 0;
  } else if (p[0] == ERR_TYPE_CODE) { /* o console procura o texto do código no firmware; o que dá para mostrar é o número, como ele o escreve */
    int32_t code;
    memcpy(&code, p + ERR_OFF_CODE, 4);
    uint32_t v = code < 0 ? 0 : (uint32_t)code;
    snprintf(a->text, sizeof a->text, "Error code: %03u-%04u", (unsigned)(v / 10000 % 1000), (unsigned)(v % 10000));
  }
  a->param[ERR_OFF_RESULT] = 1; /* o jogador leu e fechou, ou aceitou o contrato */
  if (a->text[0]) { a->showing = true; a->prev = ~0u; }
  else finish(n);
}

bool applet_request(N3DS *n, uint32_t *cmd) {
  Applet *a = &n->applet;
  uint32_t id = cmd[0] >> 16;
  switch (id) {
  case 0x0009: { /* IsRegistered(appid) */
    uint32_t who = cmd[1];
    reply(cmd, id, 2, 0, RES_OK);
    cmd[2] = who == APPID_APPLICATION || who == APPID_HOMEMENU || (a->id && who == a->id);
    return true;
  }
  case 0x000C: { /* SendParameter(origem, destino, comando, tamanho, handle, dados) */
    uint32_t to = cmd[2], command = cmd[3], len = cmd[4], src = cmd[8], size = 0;
    if (!a->id || to != a->id) { reply(cmd, id, 1, 0, RES_NOT_FOUND); return true; }
    if (command == CMD_REQUEST && len >= 4 && sys_read(n, src, &size, 4)) {
      KObj *m = capture_memory(n, size);
      if (!m) { reply(cmd, id, 1, 0, 0xD86007F3); return true; }
      send(n, CMD_RESPONSE, NULL, 0, m);
      m->refs--; /* a do parâmetro fica */
    }
    reply(cmd, id, 1, 0, RES_OK);
    return true;
  }
  case 0x0016: case 0x0018: /* PreloadLibraryApplet / PrepareToStartLibraryApplet(appid) */
    if (!is_library(cmd[1])) { reply(cmd, id, 1, 0, RES_NOT_FOUND); return true; }
    if (a->id != cmd[1]) { memset(a, 0, sizeof *a); a->id = cmd[1]; }
    reply(cmd, id, 1, 0, RES_OK);
    return true;
  case 0x001E: { /* StartLibraryApplet(appid, tamanho, handle, parâmetro) */
    uint32_t len = cmd[2] > APPLET_PARAM ? APPLET_PARAM : cmd[2], src = cmd[6];
    if (!a->id || cmd[1] != a->id) { reply(cmd, id, 1, 0, RES_NOT_FOUND); return true; }
    memset(a->param, 0, sizeof a->param);
    a->len = len && sys_read(n, src, a->param, len) ? len : 0;
    if (n->trace_services || n->trace_net) { fprintf(stderr, "[applet] %03X inicia com %u bytes:", a->id, a->len); for (int i = 0; i < 0x40; i++) fprintf(stderr, " %02X", a->param[i]); fputc('\n', stderr); }
    reply(cmd, id, 1, 0, RES_OK);
    if (is_error(a->id)) start_error(n); else finish(n);
    return true;
  }
  case 0x003B: /* CancelLibraryApplet(o aplicativo vai sair) */
    reply(cmd, id, 1, 0, RES_OK);
    if (a->id) finish(n);
    return true;
  default: return false;
  }
}

void applet_tick(N3DS *n) {
  Applet *a = &n->applet;
  uint32_t now = (n->buttons & 0xFFF) | (n->touch_down ? 1u << 16 : 0);
  if (a->hold && !a->showing && !now) a->hold = false;
  if (!a->showing) return;
  if (now & ~a->prev & (KEY_A | KEY_B | KEY_START | 1u << 16)) finish(n);
  a->prev = now;
}

bool applet_owns_input(const N3DS *n) { return n->applet.showing || n->applet.hold; }
const char *n3ds_applet_text(const N3DS *n) { return n->applet.showing ? n->applet.text : NULL; }
