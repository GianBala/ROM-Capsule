/* cam:u. O jogo liga uma câmera (Activate), escolhe tamanho e formato, pede um quadro para um endereço (SetReceiving) e recebe um evento quando ele chega; outro evento avisa cada quadro do sensor.
 * Aqui o sensor de 640x480 vê a imagem que o jogador escolheu, no meio da parte do sensor que o jogo usa, sobre um fundo claro. Se ela tem um QR Code, só ele
 * aparece, enquadrado, como se o jogador apontasse a câmera. Sem imagem, só um fundo cinza.
 * Números dos comandos e ordem dos argumentos: libctru (cam.h e cam.c). Tamanhos prontos, erros e o que vale com nenhuma ou com as duas portas: observados no Azahar, só como referência. Os limites do
 * tamanho das transferências (até 5120 bytes por vez, sempre em múltiplos de 256) são os que a libctru e os jogos usam. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cam.h"
#include "picture.h"
#include "svcutil.h"

enum { SENSOR_W = 640, SENSOR_H = 480, ERR_ENUM = (int)0xE0E053ED, ERR_RANGE = (int)0xE0E053FD, UNIT = 256 };
typedef struct { uint16_t w, h, x0, y0, x1, y1; uint8_t flip, effect, rgb565; } Ctx;
typedef struct { Ctx ctx[2]; uint8_t cur, rate; } Lens;
typedef struct {
  KObj *done, *error, *vsync;
  uint32_t dst, size, bytes;
  uint64_t due, next;                  /* quando o quadro pedido chega (0 = nenhum pedido); o próximo aviso do sensor */
  uint16_t x0, y0, x1, y1;
  uint8_t lens;
  bool active, busy, waiting, trim;    /* ligada; filmando; quadro pedido antes de começar a filmar */
} Port;
typedef struct { int x0, y0, x1, y1; } View;
struct Cam {
  Port port[2]; Lens lens[3];
  uint32_t *pic, *src; int sw, sh, cx, cy, cw, ch, modules; View view; /* o que o sensor vê; a imagem do jogador e o pedaço dela que interessa (o QR Code, se há um); a parte do sensor que o jogo usa */
  uint32_t sleep; uint64_t stamp[2][8];
};

static const uint16_t SIZES[8][6] = {{640, 480, 0, 0, 639, 479}, {320, 240, 0, 0, 639, 479}, {160, 120, 0, 0, 639, 479}, {352, 288, 26, 0, 613, 479},
                                     {176, 144, 26, 0, 613, 479}, {256, 192, 0, 0, 639, 479}, {512, 384, 0, 0, 639, 479}, {400, 240, 0, 48, 639, 431}};
static const uint8_t RATE_MS[13] = {67, 67, 67, 100, 118, 200, 50, 50, 33, 33, 67, 50, 33};

static void set_size(Ctx *x, int k) { const uint16_t *s = SIZES[k]; x->w = s[0]; x->h = s[1]; x->x0 = s[2]; x->y0 = s[3]; x->x1 = s[4]; x->y1 = s[5]; }
static void reset_port(Port *p) {
  Port z = {.done = p->done, .error = p->error, .vsync = p->vsync, .bytes = UNIT};
  *p = z;
}
static void defaults(struct Cam *m) {
  for (int i = 0; i < 2; i++) reset_port(&m->port[i]);
  for (int i = 0; i < 3; i++) { m->lens[i] = (Lens){0}; for (int k = 0; k < 2; k++) set_size(&m->lens[i].ctx[k], 0); }
}
static struct Cam *get(N3DS *n) {
  if (!n->cam) {
    struct Cam *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    defaults(m);
    n->cam = m;
  }
  return n->cam;
}
static void free_ev(KObj **slot) { kobj_keep(slot, NULL); }
void cam_free(N3DS *n) {
  struct Cam *m = n->cam;
  if (!m) return;
  for (int i = 0; i < 2; i++) { free_ev(&m->port[i].done); free_ev(&m->port[i].error); free_ev(&m->port[i].vsync); }
  free(m->pic); free(m->src); free(m);
  n->cam = NULL;
}

/* ---------- a imagem ---------- */
static void compose(struct Cam *m, const View *v) { /* põe a imagem no meio do pedaço do sensor que o jogo usa: ampliada por vizinhos (um QR Code continua nítido) ou reduzida pela média */
  const uint32_t *src = m->src + (size_t)m->cy * (size_t)m->sw + (size_t)m->cx;
  int w = m->cw, h = m->ch, vw = v->x1 - v->x0, vh = v->y1 - v->y0;
  int tw = vw, th = vh * 7 / 10; /* a folga em volta: os jogos mostram um quadrado no centro onde o QR Code tem de caber */
  if (m->modules && th < 3 * m->modules) th = vh * 9 / 10; /* um código denso num quadro pequeno (ORAS) precisa de todos os pixels */
  if ((int64_t)w * th > (int64_t)h * tw) { th = (int)((int64_t)h * tw / w); if (th < 1) th = 1; } else { tw = (int)((int64_t)w * th / h); if (tw < 1) tw = 1; }
  for (int i = 0; i < SENSOR_W * SENSOR_H; i++) m->pic[i] = 0xFFE8E8E8;
  int ox = v->x0 + (vw - tw) / 2, oy = v->y0 + (vh - th) / 2;
  for (int y = 0; y < th; y++) {
    int ya = (int)((int64_t)y * h / th), yb = (int)((int64_t)(y + 1) * h / th);
    if (yb <= ya) yb = ya + 1;
    for (int x = 0; x < tw; x++) {
      int xa = (int)((int64_t)x * w / tw), xb = (int)((int64_t)(x + 1) * w / tw);
      if (xb <= xa) xb = xa + 1;
      uint64_t r = 0, g = 0, b = 0, k = (uint64_t)(xb - xa) * (uint64_t)(yb - ya);
      for (int t = ya; t < yb; t++) for (int u = xa; u < xb; u++) { uint32_t c = src[(size_t)t * (size_t)m->sw + (size_t)u]; r += c & 255; g += c >> 8 & 255; b += c >> 16 & 255; }
      m->pic[(oy + y) * SENSOR_W + ox + x] = 0xFF000000u | (uint32_t)(b / k) << 16 | (uint32_t)(g / k) << 8 | (uint32_t)(r / k);
    }
  }
  m->view = *v;
}
bool n3ds_cam_picture(N3DS *n, const uint32_t *rgba, int w, int h) {
  struct Cam *m = get(n);
  if (!m) return false;
  if (!rgba) { free(m->pic); free(m->src); m->pic = m->src = NULL; return true; }
  if (w < 1 || h < 1) return false;
  uint32_t *src = malloc((size_t)w * (size_t)h * 4);
  if (!m->pic) m->pic = malloc(SENSOR_W * SENSOR_H * 4);
  if (!src || !m->pic) { free(src); return false; }
  memcpy(src, rgba, (size_t)w * (size_t)h * 4);
  free(m->src);
  m->src = src; m->sw = m->cw = w; m->sh = m->ch = h; m->cx = m->cy = 0; m->modules = 0;
  float b[4];
  if (picture_code(rgba, w, h, &b[0], &b[1], &b[2], &b[3], &m->modules)) { /* numa foto, num cartão ou numa captura de tela, a câmera aponta para o QR Code, como o jogador faria */
    int x0 = (int)lroundf(b[0]), y0 = (int)lroundf(b[1]), x1 = (int)lroundf(b[2]), y1 = (int)lroundf(b[3]);
    m->cx = x0 < 0 ? 0 : x0; m->cy = y0 < 0 ? 0 : y0; m->cw = (x1 > w ? w : x1) - m->cx; m->ch = (y1 > h ? h : y1) - m->cy;
  }
  compose(m, &(View){0, 0, SENSOR_W, SENSOR_H});
  return true;
}
bool n3ds_cam_has(const N3DS *n) { return n->cam && n->cam->pic; }
bool n3ds_cam_on(const N3DS *n) { return n->cam && (n->cam->port[0].busy || n->cam->port[1].busy); }

static uint32_t sensor(const struct Cam *m, const Ctx *x, int u, int v) { /* o pixel (u, v) do quadro que o jogo configurou */
  if (x->flip & 1) u = x->w - 1 - u;
  if (x->flip & 2) v = x->h - 1 - v;
  int sx = x->x0 + u * (x->x1 - x->x0 + 1) / x->w, sy = x->y0 + v * (x->y1 - x->y0 + 1) / x->h;
  if (!m->pic) return 0xFF606060;
  return m->pic[sy * SENSOR_W + sx];
}
static uint8_t luma(uint32_t c) { return (uint8_t)((77 * (c & 255) + 150 * (c >> 8 & 255) + 29 * (c >> 16 & 255) + 128) >> 8); }
static int lim(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static uint32_t effect(uint32_t c, int e) { /* 1 = preto e branco, 2 = sépia, 3 = negativo, 4 = negativo da cor, 5 = sépia (outra); a foto do jogador nunca precisa ser igual à do aparelho */
  int y = luma(c);
  if (e == 1) return 0xFF000000u | (uint32_t)y * 0x010101u;
  if (e == 2 || e == 5) return 0xFF000000u | (uint32_t)lim(y * 7 / 10) << 16 | (uint32_t)lim(y * 9 / 10) << 8 | (uint32_t)lim(y * 11 / 10);
  if (e == 3 || e == 4) return c ^ 0xFFFFFF;
  return c;
}
static void deliver(N3DS *n, Port *p) {
  struct Cam *m = n->cam;
  const Lens *l = &m->lens[p->lens];
  const Ctx *x = &l->ctx[l->cur];
  int x0 = 0, y0 = 0, x1 = x->w, y1 = x->h;
  if (p->trim) { x0 = p->x0; y0 = p->y0; x1 = p->x1 > x->w ? x->w : p->x1; y1 = p->y1 > x->h ? x->h : p->y1; }
  uint32_t left = p->size, at = p->dst, W = x1 > x0 ? (uint32_t)(x1 - x0) : 0;
  uint8_t row[2 * SENSOR_W + 4];
  if (m->pic && W && y1 > y0) {
    int fw = x->x1 - x->x0 + 1, fh = x->y1 - x->y0 + 1;
    View v = {x->x0 + x0 * fw / x->w, x->y0 + y0 * fh / x->h, x->x0 + x1 * fw / x->w, x->y0 + y1 * fh / x->h};
    if (v.x1 > v.x0 && v.y1 > v.y0 && memcmp(&v, &m->view, sizeof v)) compose(m, &v);
  }
  for (int y = y0; y < y1 && W && left; y++) {
    for (uint32_t i = 0; i < W; i += 2) {
      uint32_t a = effect(sensor(m, x, x0 + (int)i, y), x->effect), b = i + 1 < W ? effect(sensor(m, x, x0 + (int)i + 1, y), x->effect) : a;
      uint8_t *o = row + 2 * i;
      if (x->rgb565) {
        uint32_t t[2] = {a, b};
        for (int k = 0; k < 2; k++) { uint32_t v = (t[k] & 0xF8) << 8 | (t[k] >> 5 & 0x7E0) | (t[k] >> 19 & 0x1F); o[2 * k] = (uint8_t)v; o[2 * k + 1] = (uint8_t)(v >> 8); }
      } else { /* Y0 U Y1 V, de faixa inteira: é o que GetSuitableY2rStandardCoefficient (0) promete */
        int r = (int)((a & 255) + (b & 255)) / 2, g = (int)((a >> 8 & 255) + (b >> 8 & 255)) / 2, bl = (int)((a >> 16 & 255) + (b >> 16 & 255)) / 2;
        o[0] = luma(a); o[2] = luma(b);
        o[1] = (uint8_t)lim((-43 * r - 85 * g + 128 * bl + 32896) >> 8); o[3] = (uint8_t)lim((128 * r - 107 * g - 21 * bl + 32896) >> 8);
      }
    }
    uint32_t k = 2 * W < left ? 2 * W : left;
    if (!sys_write(n, at, row, k)) break;
    at += k; left -= k;
  }
}
static uint64_t period(const struct Cam *m, const Port *p) { return (uint64_t)RATE_MS[m->lens[p->lens].rate] * (ARM11_HZ / 1000); }
static void ask(N3DS *n, Port *p) { p->due = n->now + period(n->cam, p); }
void cam_tick(N3DS *n) {
  struct Cam *m = n->cam;
  if (!m) return;
  for (int i = 0; i < 2; i++) {
    Port *p = &m->port[i];
    if (p->active && n->now >= p->next) {
      p->next += period(m, p);
      if (p->next <= n->now) p->next = n->now + period(m, p);
      memmove(&m->stamp[i][1], m->stamp[i], sizeof m->stamp[i] - sizeof m->stamp[i][0]);
      m->stamp[i][0] = n->now;
      if (p->vsync) kobj_signal(n, p->vsync);
    }
    if (p->due && n->now >= p->due) {
      p->due = 0;
      deliver(n, p);
      if (p->done) kobj_signal(n, p->done);
    }
  }
}

/* ---------- os comandos ---------- */
static void give(N3DS *n, uint32_t *cmd, uint32_t id, KObj **slot) {
  if (!*slot) { KObj *e = new_event(n, RESET_ONESHOT); kobj_keep(slot, e); if (e) e->refs--; }
  if (!*slot) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
  reply(cmd, id, 1, 2, 0);
  (*slot)->refs++;
  put_handle(n, cmd, 2, *slot);
}
static void bad(uint32_t *cmd, uint32_t id, uint32_t res) { reply(cmd, id, 1, 0, res); }
static uint32_t biggest(uint32_t w, uint32_t h, uint32_t cap) { /* o maior pedaço até `cap` bytes, em linhas inteiras, que divide o quadro; 0 = não há */
  for (uint32_t k = cap / (2 * w) < h ? cap / (2 * w) : h; k; k--) if (!(h % k) && !(k * w * 2 % UNIT)) return k;
  return 0;
}
static void activate(N3DS *n, uint32_t set) { /* porta 0: a câmera de fora (direita) ou a de dentro; porta 1: a de fora esquerda */
  struct Cam *m = n->cam;
  int want[2] = {set & 1 ? 0 : set & 2 ? 1 : -1, set & 4 ? 2 : -1};
  for (int i = 0; i < 2; i++) {
    Port *p = &m->port[i];
    if (want[i] < 0) { if (!set) { p->active = p->busy = p->waiting = false; p->due = 0; } continue; }
    if (p->busy && p->lens != want[i]) { p->busy = false; p->due = 0; }
    p->lens = (uint8_t)want[i];
    if (!p->active) { p->active = true; p->next = n->now + period(m, p); }
  }
}

void cam_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16, set = cmd[1] & 0xFF;
  struct Cam *m = get(n);
  if (!m) { bad(cmd, id, 0xD86007F3); return; }
  Port *one = set == 1 ? &m->port[0] : set == 2 ? &m->port[1] : NULL;
#define EACH_PORT(p) for (int i_ = 0; i_ < 2; i_++) for (Port *p = &m->port[i_]; p && (set >> i_ & 1); p = NULL)
#define EACH_CTX(x, ctxs) for (int l_ = 0; l_ < 3; l_++) for (int k_ = 0; k_ < 2; k_++) for (Ctx *x = &m->lens[l_].ctx[k_]; x && (set >> l_ & 1) && ((ctxs) >> k_ & 1); x = NULL)
  switch (id) {
  case 0x01: case 0x02: case 0x03: case 0x04: case 0x07: case 0x08: case 0x09: case 0x0B: case 0x0C: case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x12: case 0x05: case 0x06: {
    uint32_t p = id == 7 ? cmd[2] & 0xFF : set;
    bool single = id >= 0x05 && id <= 0x08;
    single |= id == 0x0C || id == 0x0F || id == 0x11;
    if (p > 3 || (single && p != 1 && p != 2)) { bad(cmd, id, (uint32_t)ERR_ENUM); return; }
    break;
  }
  case 0x13: case 0x14: case 0x15: case 0x16: case 0x17: case 0x18: case 0x19: case 0x1B: case 0x1D: case 0x1E: case 0x1F: case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: case 0x27: case 0x28:
    if (set > 7) { bad(cmd, id, (uint32_t)ERR_ENUM); return; }
    break;
  }
  switch (id) {
  case 0x01: EACH_PORT(p) if (p->active && !p->busy) { p->busy = true; if (p->waiting) { p->waiting = false; ask(n, p); } } reply(cmd, id, 1, 0, 0); break;   /* StartCapture */
  case 0x02: EACH_PORT(p) { p->busy = false; p->due = 0; } reply(cmd, id, 1, 0, 0); break;                                                                     /* StopCapture */
  case 0x03: { bool v = true; EACH_PORT(p) v &= p->busy; reply(cmd, id, 2, 0, 0); cmd[2] = v; break; }                                                         /* IsBusy */
  case 0x04: reply(cmd, id, 1, 0, 0); break;                                                                                                                  /* ClearBuffer */
  case 0x05: give(n, cmd, id, &one->vsync); break;
  case 0x06: give(n, cmd, id, &one->error); break;
  case 0x07: { /* SetReceiving(endereço, porta, tamanho, unidade, processo) */
    Port *p = &m->port[(cmd[2] & 0xFF) - 1];
    p->dst = cmd[1]; p->size = cmd[3]; p->due = 0;
    if (p->busy) ask(n, p); else p->waiting = true;
    if (p->done) p->done->signaled = false;
    give(n, cmd, id, &p->done);
    break;
  }
  case 0x08: reply(cmd, id, 2, 0, 0); cmd[2] = !one->due && !one->waiting; break; /* IsFinishedReceiving */
  case 0x09: { uint32_t k = (cmd[2] & 0xFFFF) * (cmd[3] & 0xFFFF) * 2; EACH_PORT(p) p->bytes = k; reply(cmd, id, 1, 0, 0); break; } /* SetTransferLines */
  case 0x0A: case 0x0D: { /* GetMaxLines, GetMaxBytes (largura, altura) */
    uint32_t w = cmd[1] & 0xFFFF, h = cmd[2] & 0xFFFF, v = 0;
    if (w && h && !(w * h * 2 % UNIT)) {
      if (id == 0x0A) v = biggest(w, h, 20 * UNIT);
      else for (v = 20 * UNIT; v && w * h * 2 % v; v -= UNIT) {}
    }
    if (!v) { bad(cmd, id, (uint32_t)ERR_RANGE); return; }
    reply(cmd, id, 2, 0, 0); cmd[2] = v;
    break;
  }
  case 0x0B: { uint32_t k = cmd[2] & 0xFFFF; EACH_PORT(p) p->bytes = k; reply(cmd, id, 1, 0, 0); break; }
  case 0x0C: reply(cmd, id, 2, 0, 0); cmd[2] = one->bytes; break;
  case 0x0E: { bool v = cmd[2] & 1; EACH_PORT(p) p->trim = v; reply(cmd, id, 1, 0, 0); break; }
  case 0x0F: reply(cmd, id, 2, 0, 0); cmd[2] = one->trim; break;
  case 0x10: { uint32_t a[4] = {cmd[2], cmd[3], cmd[4], cmd[5]}; EACH_PORT(p) { p->x0 = (uint16_t)a[0]; p->y0 = (uint16_t)a[1]; p->x1 = (uint16_t)a[2]; p->y1 = (uint16_t)a[3]; } reply(cmd, id, 1, 0, 0); break; }
  case 0x11: { Port p = *one; reply(cmd, id, 5, 0, 0); cmd[2] = p.x0; cmd[3] = p.y0; cmd[4] = p.x1; cmd[5] = p.y1; break; }
  case 0x12: { /* SetTrimmingParamsCenter(largura e altura do recorte, largura e altura da câmera) */
    int tw = cmd[2] & 0xFFFF, th = cmd[3] & 0xFFFF, w = cmd[4] & 0xFFFF, h = cmd[5] & 0xFFFF;
    EACH_PORT(p) { p->x0 = (uint16_t)(w > tw ? (w - tw) / 2 : 0); p->y0 = (uint16_t)(h > th ? (h - th) / 2 : 0); p->x1 = (uint16_t)(p->x0 + tw); p->y1 = (uint16_t)(p->y0 + th); }
    reply(cmd, id, 1, 0, 0);
    break;
  }
  case 0x13: if ((set & 3) == 3) { bad(cmd, id, (uint32_t)ERR_ENUM); return; } activate(n, set); reply(cmd, id, 1, 0, 0); break;
  case 0x14: { uint32_t k = cmd[2] & 0xFF; if (k != 1 && k != 2) { bad(cmd, id, (uint32_t)ERR_ENUM); return; } for (int i = 0; i < 3; i++) if (set >> i & 1) m->lens[i].cur = (uint8_t)(k - 1); reply(cmd, id, 1, 0, 0); break; } /* SwitchContext */
  case 0x1D: { uint32_t v = cmd[2]; EACH_CTX(x, cmd[3]) x->flip = v & 3; reply(cmd, id, 1, 0, 0); break; }
  case 0x1E: { /* SetDetailSize(câmera, largura, altura, recorte do sensor, contexto) */
    Ctx t = {(uint16_t)cmd[2], (uint16_t)cmd[3], (uint16_t)cmd[4], (uint16_t)cmd[5], (uint16_t)cmd[6], (uint16_t)cmd[7], 0, 0, 0};
    if (!t.w || !t.h || t.w > SENSOR_W || t.h > SENSOR_H || t.x0 > t.x1 || t.y0 > t.y1 || t.x1 >= SENSOR_W || t.y1 >= SENSOR_H) { bad(cmd, id, (uint32_t)ERR_RANGE); return; }
    EACH_CTX(x, cmd[8]) { t.flip = x->flip; t.effect = x->effect; t.rgb565 = x->rgb565; *x = t; }
    reply(cmd, id, 1, 0, 0);
    break;
  }
  case 0x1F: { int k = cmd[2] & 0xFF; if (k > 7) { bad(cmd, id, (uint32_t)ERR_ENUM); return; } EACH_CTX(x, cmd[3]) set_size(x, k); reply(cmd, id, 1, 0, 0); break; }
  case 0x20: { uint32_t k = cmd[2] & 0xFF; if (k > 12) { bad(cmd, id, (uint32_t)ERR_ENUM); return; } for (int i = 0; i < 3; i++) if (set >> i & 1) m->lens[i].rate = (uint8_t)k; reply(cmd, id, 1, 0, 0); break; }
  case 0x22: { uint32_t v = cmd[2] & 0xFF; EACH_CTX(x, cmd[3]) x->effect = v > 5 ? 0 : (uint8_t)v; reply(cmd, id, 1, 0, 0); break; }
  case 0x25: { uint32_t v = cmd[2] & 0xFF; EACH_CTX(x, cmd[3]) x->rgb565 = v == 1; reply(cmd, id, 1, 0, 0); break; }
  case 0x15: case 0x16: case 0x17: case 0x18: case 0x19: case 0x1B: case 0x21: case 0x23: case 0x24: case 0x26: case 0x27: case 0x28: /* exposição, branco, nitidez, contraste, lente, ruído */
  case 0x29: case 0x38: case 0x3E: reply(cmd, id, 1, 0, 0); break;             /* SynchronizeVsyncTiming, PlayShutterSound, SetBrightnessSynchronization */
  case 0x1A: case 0x1C: reply(cmd, id, 2, 0, 0); cmd[2] = 1; break;             /* IsAutoExposure, IsAutoWhiteBalance */
  case 0x2A: { /* GetLatestVsyncTiming(porta, quantos): os últimos instantes, em microssegundos */
    uint32_t k = cmd[2], to = cmd[65];
    if (!one || k > 8) { bad(cmd, id, (uint32_t)ERR_RANGE); return; }
    for (uint32_t i = 0; i < k; i++) { uint64_t us = m->stamp[one - m->port][i] / (ARM11_HZ / 1000000); sys_write(n, to + 8 * i, &us, 8); }
    reply(cmd, id, 1, 2, 0); cmd[2] = k * 8 << 14 | 2; cmd[3] = to;
    break;
  }
  case 0x2B: { /* GetStereoCameraCalibrationData: duas lentes perfeitas e paralelas */
    struct { uint8_t ok, pad[3]; float scale, rz, tx, ty, rx, ry, ar, al, chart, apart; int16_t w, h; uint8_t zero[16]; } k = {.scale = 1, .ar = 64.9f, .al = 64.9f, .chart = 250, .apart = 35, .w = SENSOR_W, .h = SENSOR_H};
    reply(cmd, id, 1 + sizeof k / 4, 0, 0); memcpy(&cmd[2], &k, sizeof k);
    break;
  }
  case 0x33: { const uint8_t *p = (const uint8_t *)&cmd[1]; if (p[8] <= 12) for (int i = 0; i < 3; i++) if (set >> i & 1) m->lens[i].rate = p[8]; reply(cmd, id, 1, 0, 0); break; }
  case 0x34: case 0x35: { /* SetPackageParameterWithContext(Detail): câmera, contexto, espelho, efeito, e o tamanho pronto ou por extenso */
    uint8_t p[24]; uint16_t v[6];
    memcpy(p, &cmd[1], sizeof p); memcpy(v, p + 4, sizeof v);
    bool full = id == 0x35;
    if (set > 7 || (!full && p[4] > 7)) { bad(cmd, id, (uint32_t)ERR_ENUM); return; }
    if (full && (!v[0] || !v[1] || v[0] > SENSOR_W || v[1] > SENSOR_H || v[2] > v[4] || v[3] > v[5] || v[4] >= SENSOR_W || v[5] >= SENSOR_H)) { bad(cmd, id, (uint32_t)ERR_RANGE); return; }
    EACH_CTX(x, p[1]) {
      x->flip = p[2] & 3; x->effect = p[3] > 5 ? 0 : p[3];
      if (full) { x->w = v[0]; x->h = v[1]; x->x0 = v[2]; x->y0 = v[3]; x->x1 = v[4]; x->y1 = v[5]; } else set_size(x, p[4]);
    }
    reply(cmd, id, 1, 0, 0);
    break;
  }
  case 0x36: reply(cmd, id, 2, 0, 0); cmd[2] = 0; break; /* GetSuitableY2rStandardCoefficient: BT.601 de faixa inteira */
  case 0x39: case 0x3A: defaults(m); reply(cmd, id, 1, 0, 0); break; /* DriverInitialize, DriverFinalize */
  case 0x3B: { uint32_t v = 0; if (m->port[0].active) v |= 1u << m->port[0].lens; if (m->port[1].active) v |= 4; reply(cmd, id, 2, 0, 0); cmd[2] = v; break; } /* GetActivatedCamera */
  case 0x3C: reply(cmd, id, 2, 0, 0); cmd[2] = m->sleep; break;
  case 0x3D: m->sleep = set; reply(cmd, id, 1, 0, 0); break;
  default: svc_miss(n, s->name, id); reply(cmd, id, 1, 0, 0); break;
  }
}
