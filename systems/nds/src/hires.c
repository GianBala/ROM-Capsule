/* A imagem do DS em alta resolução (hires.h): a cena e as texturas dela, a resolução, as threads e a montagem do quadro. O desenho em si está em hires_rast.inc. */
#include "hires.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "hires_rast.h"
#include "nds.h"

enum { TEX_BUCKETS = 1024, TEX_LIMIT = 48 << 20, MAX_S = 6, BAND = 4, NBANDS = SCREEN_H / BAND }; /* BAND: linhas do aparelho por tarefa */

/* Uma textura decodificada. A VRAM muda sem aviso, então a cada cena o conteúdo é conferido por um resumo dos bytes da textura e outro das cores da paleta que ela usa. */
typedef struct Tex {
  struct Tex *next;
  uint32_t param, pltt;
  uint64_t sum, pal_sum;
  uint32_t pal_lo, pal_hi;        /* a faixa da paleta que a textura usa */
  uint32_t used;                  /* a última cena que a usou */
  size_t bytes;
  uint32_t *px;
} Tex;

struct Hires {
  const HrOps *ops;
  void (*begin)(void (*)(void *, int), void *, int);
  void (*wait)(void);
  bool busy;                      /* o desenho da cena corre nas outras threads */
  int res;
  bool aa;
  double ratio;
  int S, R, O;                    /* a resolução pedida, a dos pontos (o dobro, com aa) e a da imagem */
  int cap, slow;                  /* o teto da automática, e há quantos quadros a espera passa do limite */
  double wait_ms;
  HrScene sc;
  bool have, pending;             /* há cena; ela ainda não foi desenhada */
  HrPlanes pl;
  HrLine line[SCREEN_H];
  uint32_t fb[SCREEN_W * SCREEN_H]; /* a imagem do aparelho no último quadro montado */
  uint32_t *out;
  bool shown;                     /* a imagem vale para o quadro atual */
  unsigned serial;
  int side, since, dual;          /* em que tela o motor A está, há quantos quadros não troca e por quantos a cena em duas telas ainda vale */
  Tex *tex[TEX_BUCKETS];
  size_t tex_bytes;
  uint32_t frame;
  HrFinal fin;
};

/* ---- texturas ---- */

static uint64_t mix(uint64_t h, uint64_t v) { h = (h ^ v) * 0x9E3779B97F4A7C15u; return h ^ (h >> 29); }

static uint64_t sum_vram(const NDS *n, uint32_t off, uint32_t len) { /* a VRAM de texturas pelas páginas de 16 KB; página sem banco lê zero */
  uint64_t h[4] = {1, 2, 3, 4};
  while (len) {
    off &= 0x7FFFF;
    uint32_t k = 0x4000 - (off & 0x3FFF);
    if (k > len) k = len;
    const uint8_t *p = n->pg_tex[off >> 14];
    if (!p) h[0] = mix(h[0], k);
    else {
      p += off & 0x3FFF;
      uint32_t i = 0;
      for (; i + 32 <= k; i += 32) { uint64_t v[4]; memcpy(v, p + i, 32); for (int j = 0; j < 4; j++) h[j] = mix(h[j], v[j]); }
      for (; i < k; i++) h[0] = mix(h[0], p[i]);
    }
    off += k; len -= k;
  }
  return mix(mix(mix(h[0], h[1]), h[2]), h[3]);
}

static uint64_t sum_tex(const NDS *n, uint32_t param) {
  static const uint8_t BITS[8] = {0, 8, 2, 4, 8, 2, 8, 16};
  uint32_t addr = (param & 0xFFFF) << 3, size = (64u << ((param >> 20) & 7)) << ((param >> 23) & 7), fmt = (param >> 26) & 7;
  uint64_t h = sum_vram(n, addr, size * BITS[fmt] / 8);
  if (fmt == 5) h = mix(h, sum_vram(n, 0x20000 + ((addr & 0x1FFFC) >> 1) + (addr >= 0x40000 ? 0x10000 : 0), size / 8)); /* a descrição dos blocos */
  return h;
}

static uint64_t sum_pal(NDS *n, uint32_t lo, uint32_t hi) {
  uint64_t h = 5;
  for (uint32_t o = lo; o < hi; o += 2) h = mix(h, g3_palette(n, o));
  return h;
}

static uint16_t half(const NDS *n, uint32_t off) { off &= 0x7FFFF; const uint8_t *p = n->pg_tex[off >> 14]; return p ? (uint16_t)(p[off & 0x3FFF] | p[(off & 0x3FFF) + 1] << 8) : 0; }

static void pal_range(const NDS *n, Tex *t) {
  static const uint16_t BYTES[8] = {0, 64, 8, 32, 512, 0, 16, 0};
  uint32_t fmt = (t->param >> 26) & 7;
  t->pal_lo = t->pltt << (fmt == 2 ? 3 : 4);
  t->pal_hi = t->pal_lo + BYTES[fmt];
  if (fmt != 5) return;
  uint32_t addr = (t->param & 0xFFFF) << 3, blocks = (4u << ((t->param >> 20) & 7)) << ((t->param >> 23) & 7), info = 0x20000 + ((addr & 0x1FFFC) >> 1) + (addr >= 0x40000 ? 0x10000 : 0);
  uint32_t lo = 0x3FFF, hi = 0;
  for (uint32_t i = 0; i < blocks; i++) { uint32_t v = half(n, info + i * 2) & 0x3FFF; if (v < lo) lo = v; if (v > hi) hi = v; }
  t->pal_hi = t->pal_lo + hi * 4 + 8;
  t->pal_lo += lo * 4;
}

static void decode(NDS *n, Tex *t) {
  int w = 8 << ((t->param >> 20) & 7), h = 8 << ((t->param >> 23) & 7);
  uint32_t *o = t->px;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      uint16_t c;
      uint8_t a;
      g3_texel(n, t->param, t->pltt, x, y, &c, &a);
      uint32_t r = (c << 1) & 0x3E, g = (c >> 4) & 0x3E, b = (c >> 9) & 0x3E;
      *o++ = (r ? r + 1 : 0) | (g ? g + 1 : 0) << 8 | (b ? b + 1 : 0) << 16 | (uint32_t)a << 24;
    }
}

static void tex_trim(Hires *h, bool all) { /* passou do limite: saem as que a cena atual não usa */
  for (int i = 0; i < TEX_BUCKETS; i++)
    for (Tex **p = &h->tex[i]; *p;) {
      Tex *t = *p;
      if (!all && t->used == h->frame) { p = &t->next; continue; }
      *p = t->next;
      h->tex_bytes -= t->bytes;
      free(t->px);
      free(t);
    }
}

const uint32_t *hires_texture(NDS *n, uint32_t param, uint32_t pltt) {
  Hires *h = n->hr;
  param &= 0x3FF0FFFF; /* o modo de repetir e o de gerar coordenadas não mudam a imagem */
  if (((param >> 26) & 7) == 7) pltt = 0;
  Tex **slot = &h->tex[(uint32_t)(mix(param, pltt) >> 32) % TEX_BUCKETS], *t = *slot;
  while (t && (t->param != param || t->pltt != pltt)) t = t->next;
  if (t && t->used == h->frame) return t->px;
  uint64_t sum = sum_tex(n, param);
  if (t && t->sum == sum && t->pal_sum == sum_pal(n, t->pal_lo, t->pal_hi)) { t->used = h->frame; return t->px; }
  if (!t) {
    size_t bytes = ((size_t)256 << ((param >> 20) & 7)) << ((param >> 23) & 7);
    if (h->tex_bytes + bytes > TEX_LIMIT) { tex_trim(h, false); slot = &h->tex[(uint32_t)(mix(param, pltt) >> 32) % TEX_BUCKETS]; }
    t = calloc(1, sizeof *t);
    if (t) t->px = malloc(bytes);
    if (!t || !t->px) { free(t); return NULL; }
    t->param = param; t->pltt = pltt; t->bytes = bytes;
    t->next = *slot; *slot = t;
    h->tex_bytes += bytes;
  }
  t->used = h->frame;
  t->sum = sum;
  pal_range(n, t);
  t->pal_sum = sum_pal(n, t->pal_lo, t->pal_hi);
  decode(n, t);
  return t->px;
}

/* ---- tarefas ---- */

static void raster_job(void *ctx, int i) {
  Hires *h = ctx;
  h->ops->raster(&h->sc, &h->pl, i * BAND * h->R, (i + 1) * BAND * h->R);
}
static void final_job(void *ctx, int i) { Hires *h = ctx; h->ops->final(&h->fin, i * BAND, (i + 1) * BAND); }

static void settle(Hires *h) { if (h->busy) { h->wait(); h->busy = false; } } /* espera o desenho que estiver correndo */

static void run_raster(Hires *h) {
  settle(h);
  h->pending = false;
  if (!h->have || !h->pl.c) return;
  if (h->begin) { h->begin(raster_job, h, NBANDS); h->busy = true; }
  else for (int i = 0; i < NBANDS; i++) raster_job(h, i);
}

static void run_final(Hires *h) {
  settle(h);
  h->fin = (HrFinal){&h->sc, &h->pl, h->line, h->fb, h->out, h->O};
  if (h->begin) { h->begin(final_job, h, NBANDS); h->wait(); }
  else for (int i = 0; i < NBANDS; i++) final_job(h, i);
  h->serial++;
}

/* ---- resolução ---- */

static void free_planes(Hires *h) {
  free(h->pl.c); free(h->pl.z); free(h->pl.a); free(h->out);
  h->pl = (HrPlanes){0};
  h->out = NULL;
  h->S = h->R = h->O = 0;
  h->shown = false;
}

static bool alloc_planes(Hires *h, int S, int R, int O) {
  size_t pts = (size_t)(SCREEN_W * R) * (size_t)(SCREEN_H * R);
  h->pl = (HrPlanes){R, SCREEN_W * R, SCREEN_H * R, malloc(pts * 4), malloc(pts * 4), malloc(pts * 4)};
  h->out = malloc((size_t)(SCREEN_W * O) * (size_t)(SCREEN_H * O) * 4);
  h->S = S; h->R = R; h->O = O;
  if (h->pl.c && h->pl.z && h->pl.a && h->out) return true;
  free_planes(h);
  return false;
}

static int whole(double ratio) { /* a ampliação da janela arredondada para cima (2,004 ainda é 2) */
  double c = ceil(ratio - 0.01);
  return c < 1 ? 1 : c > MAX_S ? MAX_S : (int)c;
}

static void choose(const Hires *h, int *S, int *R, int *O) {
  int w = whole(h->ratio), s = h->res ? h->res : w < h->cap ? w : h->cap;
  *S = s < 1 ? 1 : s > MAX_S ? MAX_S : s;
  *R = *S * (h->aa ? 2 : 1);
  *O = *R;
  for (int o = 1; o <= *R; o++) if (*R % o == 0 && o >= w) { *O = o; break; } /* a imagem não passa do que a janela mostra: o que sobra vira suavização */
}

static void resize(Hires *h) {
  int S, R, O;
  choose(h, &S, &R, &O);
  if (S == h->S && R == h->R && O == h->O) return;
  settle(h);
  bool shown = h->shown, drawn = h->have && !h->pending;
  free_planes(h);
  if (!alloc_planes(h, S, R, O) || !drawn) return;
  run_raster(h);
  if (shown) { run_final(h); h->shown = true; } /* com o jogo pausado no menu, a imagem muda na hora */
}

void hires_config(Hires *h, int res, bool aa, double ratio) {
  if (!h) return;
  if (res < 0 || res > MAX_S) res = 0;
  if (!(ratio > 0)) ratio = 1;
  if (whole(ratio) != whole(h->ratio) || res != h->res || aa != h->aa) { h->cap = MAX_S; h->slow = 0; h->wait_ms = 0; } /* outra janela ou outro pedido: a máquina tem outra chance */
  h->res = res; h->aa = aa; h->ratio = ratio;
  resize(h);
}

/* A espera média acima de LIMIT_MS por quadro, por OVER quadros seguidos, tira um degrau da resolução automática. */
void hires_waited(Hires *h, double ms) {
  enum { LIMIT_MS = 5, OVER = 60 };
  if (!h) return;
  h->wait_ms += (ms - h->wait_ms) * 0.05;
  h->slow = h->wait_ms > LIMIT_MS ? h->slow + 1 : 0;
  if (h->slow < OVER || h->res || h->S < 2) return;
  h->cap = h->S - 1;
  h->slow = 0; h->wait_ms = 0;
  resize(h);
}

size_t hires_texture_bytes(const Hires *h) { return h->tex_bytes; }
int hires_scale(const Hires *h) { return h ? h->R : 0; }
unsigned hires_serial(const Hires *h) { return h ? h->serial : 0; }
const uint32_t *hires_image(const Hires *h, int *w, int *hh) {
  if (!h || !h->shown) return NULL;
  *w = SCREEN_W * h->O; *hh = SCREEN_H * h->O;
  return h->out;
}

/* ---- criação e ligação ao motor ---- */

Hires *hires_new(void) {
  Hires *h = calloc(1, sizeof *h);
  if (!h) return NULL;
  h->ops = hires_ops();
  h->sc.poly = malloc(HR_MAX_POLYS * sizeof *h->sc.poly);
  h->sc.img_c = malloc(3 * SCREEN_W * SCREEN_H * sizeof(uint32_t));
  h->cap = MAX_S;
  h->ratio = 1;
  if (!h->sc.poly || !h->sc.img_c) { hires_free(h); return NULL; }
  h->sc.img_z = h->sc.img_c + SCREEN_W * SCREEN_H;
  h->sc.img_a = h->sc.img_z + SCREEN_W * SCREEN_H;
  return h;
}

void hires_free(Hires *h) {
  if (!h) return;
  settle(h);
  free_planes(h);
  tex_trim(h, true);
  free(h->sc.poly);
  free(h->sc.img_c);
  free(h);
}

void hires_set_pool(Hires *h, void (*begin)(void (*fn)(void *, int), void *ctx, int count), void (*wait)(void)) {
  if (!h) return;
  settle(h);
  h->begin = begin && wait ? begin : NULL;
  h->wait = wait;
}

static void forget(Hires *h) { /* a cena e a imagem eram de outro motor, ou de antes de a alta resolução ser desligada */
  settle(h);
  h->have = h->pending = h->shown = false;
  h->dual = 0; h->since = 1000; h->side = -1;
  for (int y = 0; y < SCREEN_H; y++) h->line[y].used = false;
}

void hires_attach(Hires *h, NDS *n) {
  if (!h || n->hr == h) return;
  forget(h);
  n->hr = h;
}

void hires_detach(Hires *h, NDS *n) {
  if (h) forget(h);
  n->hr = NULL;
}

/* ---- o quadro ---- */

HrScene *hires_scene_begin(NDS *n) {
  Hires *h = n->hr;
  if (!h) return NULL;
  settle(h);
  h->frame++;
  return &h->sc;
}

void hires_scene_end(NDS *n) {
  Hires *h = n->hr;
  h->have = h->pending = true;
  if (!n->defer_3d || n->next_draw) run_raster(h); /* senão espera o próximo quadro desenhado (hires_kick) */
}

bool hires_has_scene(const Hires *h) { return h->have; }
void hires_kick(NDS *n) { if (n->hr && n->hr->pending) run_raster(n->hr); }
HrLine *hires_line_slot(Hires *h, int y) { return &h->line[y]; }

void hires_frame(NDS *n) {
  Hires *h = n->hr;
  if (!h) return;
  /* O 3D nas duas telas: o jogo troca o motor A de tela a cada quadro e mostra na outra a captura do anterior, que tem a resolução do aparelho. Com só metade dos quadros em alta resolução a imagem
   * tremeria; duas trocas em menos de 8 quadros deixam as duas telas na do aparelho, até 60 quadros depois da última. */
  int side = n->powcnt1 >> 15 & 1;
  if (h->side >= 0 && side != h->side) { if (h->since < 8) h->dual = 60; h->since = 0; }
  else if (h->since < 1000) h->since++;
  if (h->dual) h->dual--;
  h->side = side;
  bool any = false;
  for (int y = 0; y < SCREEN_H; y++) any |= h->line[y].used;
  if (!n->skip_draw) {
    h->shown = any && !h->dual && h->have && !h->pending && h->out;
    if (h->shown) { memcpy(h->fb, n->fb[0], sizeof h->fb); run_final(h); }
  }
  for (int y = 0; !h->shown && y < SCREEN_H; y++) h->line[y].used = false; /* com a imagem na tela as linhas ficam: refazem-na se a janela mudar */
}
