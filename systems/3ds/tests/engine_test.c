/* Testes do motor do 3DS, sem janela e sem ROM de jogo: CPU (ARM, Thumb, ARMv6, VFP), kernel (threads, sincronização, memória, IPC), leitor de
 * contêiner (NCSD/NCCH/ExeFS/RomFS) e a descompressão do .code. Os programas e as respostas vêm de engine_progs.h (gerado por
 * scripts/gen-test-progs.py com um modelo independente). Se as ROMs reais estiverem em Pokemon-<Jogo>/rom/, também as confere. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <fcntl.h>
#include <time.h>

#include "compat.h"
#include "aac.h"
#include "aac_fixture.h"
#include "aac_tab.h"
#include "n3ds.h"
#include "savefile.h"
#include "pica_rast.h"
#include "pica_mid.h"
#include "script.h"
#include "engine_progs.h"

static int checks, fails;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { fails++; printf("FALHOU: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static N3DS g_n; /* reaproveitado em cada caso (n3ds_init zera tudo) */

/* Com -DPN_THREAD_TEST (o modo "tsan" e o "thr" de scripts/sanitizadores-linux.sh) cada desenho roda com a rasterização em 4 threads de verdade, como no jogo, e as mesmas
 * verificações têm de passar; sob o ThreadSanitizer isso procura corridas de dados nas faixas. Sem a macro nada muda (o laço paralelo é o serial). */
#ifdef PN_THREAD_TEST
#include <pthread.h>
typedef struct { void (*fn)(void *, int); void *ctx; int count, next; } PJob;
static void *pjob_main(void *a) { PJob *j = a; for (int i; (i = __atomic_fetch_add(&j->next, 1, __ATOMIC_RELAXED)) < j->count;) j->fn(j->ctx, i); return NULL; }
static void pthread_for(void (*fn)(void *, int), void *ctx, int count) {
  pthread_t th[4];
  PJob job = {fn, ctx, count, 0};
  for (int i = 0; i < 4; i++) pthread_create(&th[i], NULL, pjob_main, &job);
  for (int i = 0; i < 4; i++) pthread_join(th[i], NULL);
}
static void pica_process_list_thr(N3DS *n, uint32_t va, uint32_t size) {
  bool own = !n->parallel_for;
  if (own) n3ds_set_parallel(n, pthread_for, 4);
  pica_process_list(n, va, size);
  if (own) n3ds_set_parallel(n, NULL, 0);
}
#define pica_process_list pica_process_list_thr
#endif

#define DATA 0x00300000u

/* ---------------------------------------------------------------- programas de CPU e de kernel */
static bool setup_case(N3DS *n, const Case *cs, Thread **out) {
  if (!n3ds_init(n)) return false;
  n3ds_map_kernel_pages(n);
  uint32_t lo = 0xFFFFFFFFu, hi = 0;
  for (int i = 0; i < cs->nseg; i++) {
    uint32_t bytes = (uint32_t)cs->seg[i].n * (cs->seg[i].thumb ? 2 : 4);
    if (cs->seg[i].addr < lo) lo = cs->seg[i].addr;
    if (cs->seg[i].addr + bytes > hi) hi = cs->seg[i].addr + bytes;
  }
  lo &= ~0xFFFu;
  uint32_t pages = (hi - lo + 0xFFF) >> 12;
  long first = fcram_alloc_run(n, pages);
  if (first < 0) return false;
  uint8_t *host = n->fcram + (size_t)first * PAGE_SIZE;
  for (int i = 0; i < cs->nseg; i++) memcpy(host + (cs->seg[i].addr - lo), cs->seg[i].words, (size_t)cs->seg[i].n * (cs->seg[i].thumb ? 2 : 4));
  mem_map(n, lo, host, pages * PAGE_SIZE, PERM_R | PERM_X);
  long d = fcram_alloc_run(n, 2);
  long s = fcram_alloc_run(n, 16);
  if (d < 0 || s < 0) return false;
  mem_map(n, DATA, n->fcram + (size_t)d * PAGE_SIZE, 2 * PAGE_SIZE, PERM_R | PERM_W);
  mem_map(n, VA_STACK_TOP - 16 * PAGE_SIZE, n->fcram + (size_t)s * PAGE_SIZE, 16 * PAGE_SIZE, PERM_R | PERM_W);
  Thread *t = kernel_create_thread(n, cs->entry, 0, VA_STACK_TOP, 0x30, 0);
  if (!t) return false;
  *out = t;
  for (int i = 0; i < cs->ninit; i++) {
    const Op *o = &cs->init[i];
    if (o->kind == OP_R) t->cpu.r[o->a] = o->b;
    else if (o->kind == OP_M) sys_wr32(n, DATA + o->a, o->b);
    else if (o->kind == OP_S) t->cpu.vfp.s[o->a] = o->b;
    else if (o->kind == OP_C) t->cpu.cpsr = o->a;
  }
  return true;
}

static void run_one(const Case *cs) {
  N3DS *n = &g_n;
  Thread *t = NULL;
  if (!setup_case(n, cs, &t)) { CHECK(0, "%s: preparo", cs->name); return; }
  for (int it = 0; it < 300 && !n->exited; it++) kernel_run(n, 1000000);
  CHECK(!n->warn[0], "%s: %s", cs->name, n->warn);
  CHECK(t->state == TS_DEAD, "%s: o programa não terminou (estado %d, pc=%08X)", cs->name, t->state, t->cpu.r[15]);
  for (int i = 0; i < cs->nexp; i++) {
    const Op *o = &cs->exp[i];
    if (o->kind == OP_R) CHECK(t->cpu.r[o->a] == o->b, "%s: r%u = %08X, esperado %08X", cs->name, o->a, t->cpu.r[o->a], o->b);
    else if (o->kind == OP_T) CHECK(t->cpu.r[o->a] == t->tls_va, "%s: r%u = %08X, esperado o TLS %08X", cs->name, o->a, t->cpu.r[o->a], t->tls_va);
    else if (o->kind == OP_M) { uint32_t v = sys_rd32(n, DATA + o->a); CHECK(v == o->b, "%s: memória[+%X] = %08X, esperado %08X", cs->name, o->a, v, o->b); }
    else if (o->kind == OP_S) CHECK(t->cpu.vfp.s[o->a] == o->b, "%s: s%u = %08X, esperado %08X", cs->name, o->a, t->cpu.vfp.s[o->a], o->b);
    else if (o->kind == OP_C) CHECK((t->cpu.cpsr & o->a) == o->b, "%s: cpsr & %08X = %08X, esperado %08X (cpsr=%08X)", cs->name, o->a, t->cpu.cpsr & o->a, o->b, t->cpu.cpsr);
  }
  n3ds_free(n);
}

/* o combinador com números reais (as funções da documentação pública do PICA200): A, B e C em [0, 1]; o resultado ainda sem a escala e sem o corte */
static double tev_ref(int op, double A, double B, double C) {
  switch (op) {
  case 0: return A;                         /* substituir */
  case 1: return A * B;                     /* modular */
  case 2: return A + B;                     /* somar */
  case 3: return A + B - 0.5;               /* somar com sinal */
  case 4: return A * C + B * (1 - C);       /* interpolar */
  case 5: return A - B;                     /* subtrair */
  case 8: return A * B + C;                 /* multiplicar e somar */
  default: return (A + B) * C;              /* 9: somar e multiplicar */
  }
}

/* o decodificador ETC1 de referência, escrito a partir da especificação do formato (individual e diferencial, as duas orientações de subbloco, as oito tabelas de modificadores). m = os 8 bytes
 * do bloco na ordem da memória do 3DS (a palavra de 64 bits em little-endian: os bytes da especificação vêm invertidos); out[x * 4 + y] = R, G, B do pixel (x, y) */
static void etc1_ref(const uint8_t m[8], int out[16][3]) {
  static const int T[8][4] = {{-8, -2, 2, 8}, {-17, -5, 5, 17}, {-29, -9, 9, 29}, {-42, -13, 13, 42}, {-60, -18, 18, 60}, {-80, -24, 24, 80}, {-106, -33, 33, 106}, {-183, -47, 47, 183}};
  static const int MAP[4] = {2, 3, 1, 0};                              /* o índice (msb, lsb): 00 e 01 somam o pequeno e o grande, 10 e 11 subtraem */
  uint8_t b[8];
  for (int i = 0; i < 8; i++) b[i] = m[7 - i];
  int flip = b[3] & 1, diff = (b[3] >> 1) & 1, tab[2] = {(b[3] >> 5) & 7, (b[3] >> 2) & 7}, base[2][3];
  for (int k = 0; k < 3; k++) {
    if (diff) {
      int c1 = b[k] >> 3, d = b[k] & 7, c2 = c1 + (d > 3 ? d - 8 : d);
      base[0][k] = (c1 << 3) | (c1 >> 2);
      base[1][k] = (c2 << 3) | (c2 >> 2);
    } else {
      base[0][k] = (b[k] >> 4) * 17;
      base[1][k] = (b[k] & 15) * 17;
    }
  }
  int msb = (b[4] << 8) | b[5], lsb = (b[6] << 8) | b[7];
  for (int x = 0; x < 4; x++) for (int y = 0; y < 4; y++) {
    int i = x * 4 + y, sb = flip ? y >= 2 : x >= 2, idx = (((msb >> i) & 1) << 1) | ((lsb >> i) & 1), mod = T[tab[sb]][MAP[idx]];
    for (int k = 0; k < 3; k++) { int v = base[sb][k] + mod; out[i][k] = v < 0 ? 0 : v > 255 ? 255 : v; }
  }
}

/* o modelo da mistura com números reais (fatores e equações da documentação pública do PICA200): o fator de cada canal em [0, 1] */
static double mix_f(int f, const int s[4], const int d[4], const int k[4], int ch) {
  double sv = s[ch] / 255.0, dv = d[ch] / 255.0, kv = k[ch] / 255.0, sa = s[3] / 255.0, da = d[3] / 255.0, ka = k[3] / 255.0;
  switch (f) {
  case 0: return 0;
  case 1: return 1;
  case 2: return sv;
  case 3: return 1 - sv;
  case 4: return dv;
  case 5: return 1 - dv;
  case 6: return sa;
  case 7: return 1 - sa;
  case 8: return da;
  case 9: return 1 - da;
  case 10: return kv;
  case 11: return 1 - kv;
  case 12: return ka;
  case 13: return 1 - ka;
  default: return ch == 3 ? 1.0 : (sa < 1 - da ? sa : 1 - da); /* 14: fonte saturada (no alfa vale 1) */
  }
}

static int mix_ref(int eq, int fs, int fd, const int s[4], const int d[4], const int k[4], int ch) {
  double S = s[ch] / 255.0, D = d[ch] / 255.0, v;
  switch (eq) {
  case 0: v = S * mix_f(fs, s, d, k, ch) + D * mix_f(fd, s, d, k, ch); break;
  case 1: v = S * mix_f(fs, s, d, k, ch) - D * mix_f(fd, s, d, k, ch); break;
  case 2: v = D * mix_f(fd, s, d, k, ch) - S * mix_f(fs, s, d, k, ch); break;
  case 3: v = S < D ? S : D; break;
  default: v = S > D ? S : D; break;
  }
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  return (int)(v * 255 + 0.5);
}

/* as 16 operações lógicas por nome (a ordem de GL: Clear, And, AndReverse, Copy, Set, CopyInverted, NoOp, Invert, Nand, Or, Nor, Xor, Equiv, AndInverted, OrReverse, OrInverted) */
static int logic_ref(int op, int s, int d) {
  int r;
  switch (op) {
  case 0: r = 0; break;
  case 1: r = s & d; break;
  case 2: r = s & ~d; break;
  case 3: r = s; break;
  case 4: r = 0xFF; break;
  case 5: r = ~s; break;
  case 6: r = d; break;
  case 7: r = ~d; break;
  case 8: r = ~(s & d); break;
  case 9: r = s | d; break;
  case 10: r = ~(s | d); break;
  case 11: r = s ^ d; break;
  case 12: r = ~(s ^ d); break;
  case 13: r = ~s & d; break;
  case 14: r = s | ~d; break;
  default: r = ~s | d; break;
  }
  return r & 0xFF;
}

/* ---- modelo da transferência de exibição, escrito à parte do motor a partir da descrição pública: a entrada é sempre em blocos 8x8 em ordem de Morton (blocos em linhas); cada pixel da saída é a
 * média por canal da caixa de sx por sy pixels da entrada; a saída é linear ou em blocos, e a inversão vertical troca as linhas da saída. Formatos: 0 RGBA8, 1 RGB8, 2 RGB565, 3 RGB5A1, 4 RGBA4.
 * Um canal curto vira 8 bits repetindo os bits altos nos baixos, e a volta corta os bits baixos. */
static int gm_bpp(int f) { return f == 0 ? 4 : f == 1 ? 3 : 2; }
static int gm_spread(int x, int bits) {
  int v = x << (8 - bits);
  for (int s = bits; s < 8; s += bits) v |= (x << (8 - bits)) >> s;
  return v;
}
static size_t gm_pos(int tiled, int x, int y, int w) {
  if (!tiled) return (size_t)y * w + x;
  size_t m = 0;
  for (int b = 0; b < 3; b++) m |= (size_t)(((x >> b) & 1) << (2 * b)) | (size_t)(((y >> b) & 1) << (2 * b + 1));
  return ((size_t)(y >> 3) * (w >> 3) + (x >> 3)) * 64 + m;
}
static void gm_decode(int f, const uint8_t *p, int c[4]) {
  int v = p[0] | (f >= 2 ? p[1] << 8 : 0);
  switch (f) {
  case 0: c[0] = p[3]; c[1] = p[2]; c[2] = p[1]; c[3] = p[0]; break;
  case 1: c[0] = p[2]; c[1] = p[1]; c[2] = p[0]; c[3] = 255; break;
  case 2: c[0] = gm_spread(v >> 11, 5); c[1] = gm_spread((v >> 5) & 63, 6); c[2] = gm_spread(v & 31, 5); c[3] = 255; break;
  case 3: c[0] = gm_spread(v >> 11, 5); c[1] = gm_spread((v >> 6) & 31, 5); c[2] = gm_spread((v >> 1) & 31, 5); c[3] = (v & 1) ? 255 : 0; break;
  default: c[0] = gm_spread(v >> 12, 4); c[1] = gm_spread((v >> 8) & 15, 4); c[2] = gm_spread((v >> 4) & 15, 4); c[3] = gm_spread(v & 15, 4); break;
  }
}
static void gm_encode(int f, uint8_t *p, const int c[4]) {
  int v;
  switch (f) {
  case 0: p[3] = (uint8_t)c[0]; p[2] = (uint8_t)c[1]; p[1] = (uint8_t)c[2]; p[0] = (uint8_t)c[3]; return;
  case 1: p[2] = (uint8_t)c[0]; p[1] = (uint8_t)c[1]; p[0] = (uint8_t)c[2]; return;
  case 2: v = ((c[0] >> 3) << 11) | ((c[1] >> 2) << 5) | (c[2] >> 3); break;
  case 3: v = ((c[0] >> 3) << 11) | ((c[1] >> 3) << 6) | ((c[2] >> 3) << 1) | (c[3] >> 7); break;
  default: v = ((c[0] >> 4) << 12) | ((c[1] >> 4) << 8) | ((c[2] >> 4) << 4) | (c[3] >> 4); break;
  }
  p[0] = (uint8_t)(v & 255); p[1] = (uint8_t)(v >> 8);
}
static void gm_transfer(const uint8_t *in, int ifmt, int iw, int ih, uint8_t *out, int ofmt, int ow, int oh, int scale, int flip, int itiled, int otiled) {
  int sx = scale >= 1 ? 2 : 1, sy = scale >= 2 ? 2 : 1;
  (void)ih;
  for (int y = 0; y < oh; y++) for (int x = 0; x < ow; x++) {
    int sum[4] = {0, 0, 0, 0}, c[4];
    for (int j = 0; j < sy; j++) for (int i = 0; i < sx; i++) {
      gm_decode(ifmt, in + gm_pos(itiled, x * sx + i, y * sy + j, iw) * gm_bpp(ifmt), c);
      for (int k = 0; k < 4; k++) sum[k] += c[k];
    }
    for (int k = 0; k < 4; k++) c[k] = sum[k] / (sx * sy);
    gm_encode(ofmt, out + gm_pos(otiled, x, flip ? oh - 1 - y : y, ow) * gm_bpp(ofmt), c);
  }
}

/* desenha um quadrado que cobre um alvo de 8x8 com a configuração pedida do combinador, da mistura e de uma textura 2x2 de quatro texels, e devolve o pixel (3, 3) como está na memória
 * (bytes A, B, G, R). st[i] = os registradores do estágio i: fontes, operandos, combinador, constante e escala; os demais estágios só repassam o anterior. */
typedef struct {
  uint32_t st[2][5];
  uint32_t buf, upd, b100, b101;
  float v[4];                    /* a cor do vértice */
  float tc[2];                   /* a coordenada de textura (constante no quadrado) */
  uint32_t dst;                  /* o pixel de destino antes do desenho (4 bytes na memória) */
  uint32_t lop;                  /* operação lógica + 1 (0 = a cópia, o padrão); vale com a mistura desligada */
  uint32_t b103, b104, b107;     /* cor constante da mistura, teste de alfa e profundidade/máscara de cor (0 = o padrão do px_run: máscara cheia, sem teste de profundidade) */
  bool dbuf;                     /* liga o buffer de profundidade D24S8, com dold e sold em todos os pixels antes do desenho */
  uint32_t dold;                 /* a profundidade que já estava no buffer (24 bits) */
  uint8_t sold;                  /* o estêncil que já estava no buffer */
  uint32_t b105, b106;           /* teste de estêncil e as três operações do estêncil */
  uint32_t dwr1;                 /* escrita da profundidade e do estêncil (0x115) + 1; 0 = o padrão (os dois ligados) */
  float zoff;                    /* a profundidade do fragmento, que sai do deslocamento de profundidade (0x4E): 0 = o padrão do px_run, 0,5 */
  const uint8_t *texdata;        /* uma textura à escolha (no lugar da 2x2 de quatro texels): os bytes, o formato, a largura e a altura; filtro "vizinho mais próximo" */
  size_t texlen;
  uint32_t texfmt, texw, texh;
  bool texnull;                  /* o endereço da textura à escolha vale 0 */
  bool tcmap;                    /* a coordenada de textura vem da posição no quadrado (o texel i do alvo lê o texel i da textura), em vez de constante */
  float tcoff, tcscale;          /* com tcmap: a coordenada vale tcoff + tcscale * (posição, de 0 a 1); tcscale 0 = 1 */
  uint32_t texparam, texborder;  /* parâmetros da textura (0x83: filtros e modos de borda) e cor de borda (0x81) da textura à escolha */
  int prim, nv;                  /* topologia (0 lista, 1 tira, 2 leque) e quantos vértices vêm de vtx (0 = os seis do quadrado padrão) */
  const float *vtx;              /* nv vértices de 12 floats (posição, cor, coordenada de textura) à escolha */
  const void *idx;               /* índices de 8 ou de 16 bits (nidx deles): o desenho passa a ser indexado */
  int nidx;
  bool idx16;
  uint32_t scis, scis_a, scis_b; /* recorte: modo (0x65: 0 desligado, 1 só fora, 3 só dentro) e os dois cantos (0x66 e 0x67, incluídos) */
  uint32_t cull;                 /* culling (0x40): 0 nenhum, 1 mantém o sentido horário, 2 o anti-horário */
  uint8_t *all;                  /* se não for nulo, recebe os 256 bytes do alvo 8x8 inteiro (a ordem de Morton da memória) */
  uint32_t cfmt1;                /* formato do buffer de cor + 1 (0 = RGBA8, o padrão) */
  const uint8_t *dstraw;         /* os bytes do alvo antes do desenho, no formato escolhido (no lugar do dst de 4 bytes por pixel) */
  size_t dstlen;
  uint32_t dfmt1;                /* formato do buffer de profundidade + 1 (0 = D24S8 com dbuf, ou D24 sem) */
  int fog;                       /* 1 = névoa com a tabela em rampa (o fator vale a profundidade), 2 = com a profundidade invertida; a cor vai em fogcol */
  uint32_t fogcol;
  bool s16;                      /* os vértices do quadrado em inteiros de 16 bits com sinal, no lugar de floats */
  int first;                     /* quantos vértices de lixo vêm antes (o desenho começa neste) */
  bool ramo;                     /* o shader pinta de preto, por um desvio, os vértices com x negativo */
  float tw;                      /* a terceira coordenada de textura do quadrado (0x52 diz para onde ela vai) */
  const uint32_t (*ex)[2];       /* nex registradores a mais (número, valor), escritos por último, antes do desenho */
  int nex;
  bool tex;                      /* liga a textura 2x2 RGBA8 com filtro linear e borda "prender": os texels (x, y) valem 0, 200, 100 e 40 em todos os bytes */
} PxCfg;

static void px_run_ex(N3DS *n, const PxCfg *c, uint8_t px[4], uint32_t *dep, uint8_t *sten) {
  enum { LIST = 0x0B070000 };
  static uint8_t lbuf[0x4000] __attribute__((aligned(4096)));
  static bool mapped;
  if (!mapped) { mem_map(n, LIST, lbuf, sizeof lbuf, PERM_R | PERM_W); mapped = true; }
  uint32_t *w = (uint32_t *)lbuf;
  int nw = 0;
  #define PUSH(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
  #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
  PUSH(0x03000000, 0x11D); PUSH(0x03006000, 0x11C); PUSH((7u << 12) | 8, 0x11E); PUSH(c->cfmt1 ? (c->cfmt1 - 1) << 16 : 0u, 0x117); PUSH(c->dfmt1 ? c->dfmt1 - 1 : c->dbuf ? 3u : 2u, 0x116);
  PUSH(0xF, 0x113); PUSH(c->dwr1 ? c->dwr1 - 1 : 3u, 0x115); PUSH(c->lop ? c->lop - 1 : 3u, 0x102); PUSH(c->b107 ? c->b107 : 0xF00, 0x107); PUSH(c->b103, 0x103); PUSH(c->b104, 0x104); PUSH(c->b105, 0x105); PUSH(c->b106, 0x106); PUSH(c->b100, 0x100); PUSH(c->b101, 0x101);
  PUSH(F24(4.0f), 0x41); PUSH(F24(4.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(c->zoff != 0 ? c->zoff : 0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
  PUSH(c->cull, 0x40); PUSH(3, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51); PUSH(0x1F1F0D0C, 0x52);
  if (c->texdata) { PUSH(1, 0x80); PUSH((c->texw << 16) | c->texh, 0x82); PUSH(c->texparam, 0x83); PUSH(c->texborder, 0x81); PUSH(c->texnull ? 0 : 0x0300A000, 0x85); PUSH(c->texfmt, 0x8E); }
  else if (c->tex) { PUSH(1, 0x80); PUSH((2u << 16) | 2, 0x82); PUSH(2, 0x83); PUSH(0x0300A000, 0x85); PUSH(0, 0x8E); } else PUSH(0, 0x80);
  for (int st = 0; st < 6; st++) {
    static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
    if (st < 2) { PUSH(c->st[st][0], B[st]); PUSH(c->st[st][1], B[st] + 1); PUSH(c->st[st][2], B[st] + 2); PUSH(c->st[st][3], B[st] + 3); PUSH(c->st[st][4], B[st] + 4); }
    else { PUSH(0x000F000F, B[st]); PUSH(0, B[st] + 1); PUSH(0, B[st] + 2); PUSH(0, B[st] + 3); PUSH(0, B[st] + 4); }
  }
  PUSH(c->upd | (c->fog ? 5u | (uint32_t)(c->fog - 1) << 16 : 0u), 0xE0); PUSH(c->buf, 0xFD);
  if (c->fog) { PUSH(c->fogcol, 0xE1); PUSH(0, 0xE6); for (uint32_t i = 0; i < 128; i++) PUSH(i * 16 << 13 | 16, 0xE8 + (i & 7)); }
  PUSH(0x03008000, 0x200); PUSH(c->s16 ? 0xEEE : 0xFFF, 0x201); PUSH(2u << 28, 0x202);
  PUSH(0, 0x203); PUSH(0x210, 0x204); PUSH((3u << 28) | ((c->s16 ? 24u : 48u) << 16), 0x205);
  PUSH(2, 0x242); PUSH(0x210, 0x2BB); PUSH(0, 0x2BA); PUSH((uint32_t)c->prim << 8, 0x25E);
  PUSH(0, 0x2CB); PUSH((0x13u << 26) | (0u << 21) | (0u << 12), 0x2CC); PUSH((0x13u << 26) | (1u << 21) | (1u << 12), 0x2CC); PUSH((0x13u << 26) | (2u << 21) | (2u << 12), 0x2CC);
  if (c->ramo) { /* CMP v0.x < v7.x (v7 = 0, 0, 0, 1); IFC x: MOV o1, v7 */
    PUSH((0x2Eu << 26) | (2u << 24) | (2u << 21) | (0u << 12) | (7u << 7), 0x2CC); PUSH((0x28u << 26) | (2u << 22) | (1u << 25) | (6u << 10), 0x2CC); PUSH((0x13u << 26) | (1u << 21) | (7u << 12), 0x2CC);
  }
  PUSH(0x22u << 26, 0x2CC);
  PUSH(0, 0x2D5); PUSH(0x36F, 0x2D6);
  PUSH(c->scis, 0x65); PUSH(c->scis_a, 0x66); PUSH(c->scis_b, 0x67);
  for (int i = 0; i < c->nex; i++) PUSH(c->ex[i][1], c->ex[i][0]);
  PUSH((uint32_t)(c->nidx ? c->nidx : c->nv ? c->nv : 6), 0x228); PUSH((uint32_t)c->first, 0x22A);
  if (c->nidx) { PUSH(0x4000u | (c->idx16 ? 1u << 31 : 0u), 0x227); PUSH(1, 0x22F); } else PUSH(1, 0x22E);
  #undef PUSH
  #undef F24
  static const float P[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
  static const int ORD[6] = {0, 1, 2, 2, 1, 3};
  float verts[6][12];
  for (int i = 0; i < 6; i++) {
    float x = P[ORD[i]][0], y = P[ORD[i]][1];
    float v[12] = {x, y, 0, 1, c->v[0], c->v[1], c->v[2], c->v[3], c->tcmap ? c->tcoff + (c->tcscale != 0 ? c->tcscale : 1.0f) * (x + 1) / 2 : c->tc[0], c->tcmap ? c->tcoff + (c->tcscale != 0 ? c->tcscale : 1.0f) * (y + 1) / 2 : c->tc[1], c->tw, 1};
    memcpy(verts[i], v, sizeof v);
  }
  if (c->s16) { int16_t sv[6][12]; for (int i = 0; i < 6; i++) for (int k = 0; k < 12; k++) sv[i][k] = (int16_t)verts[i][k]; memcpy(verts, sv, sizeof sv); }
  sys_write(n, 0x1F040000, verts, sizeof verts);
  if (c->first) { static const uint8_t lixo[48 * 5]; sys_write(n, 0x1F040000, lixo, 48u * (uint32_t)c->first); sys_write(n, 0x1F040000 + 48u * (uint32_t)c->first, verts, sizeof verts); }
  if (c->vtx) sys_write(n, 0x1F040000, c->vtx, (uint32_t)c->nv * 48u);
  if (c->nidx) sys_write(n, 0x1F044000, c->idx, (uint32_t)c->nidx * (c->idx16 ? 2u : 1u));
  uint8_t dst[64 * 4];
  for (int i = 0; i < 64; i++) memcpy(dst + 4 * i, &c->dst, 4);
  sys_write(n, 0x1F000000, dst, sizeof dst);
  if (c->dstraw) sys_write(n, 0x1F000000, c->dstraw, (uint32_t)c->dstlen);
  if (c->dbuf) {                                       /* D24S8: 3 bytes de profundidade e 1 de estêncil por pixel; D24: 3 bytes; D16: 2 bytes */
    uint8_t db[64 * 4];
    uint32_t df = c->dfmt1 ? c->dfmt1 - 1 : 3u;
    int bp = df == 0 ? 2 : df == 2 ? 3 : 4;
    for (int i = 0; i < 64; i++) {
      if (df == 0) { uint32_t v = c->dold >> 8; db[bp * i] = (uint8_t)v; db[bp * i + 1] = (uint8_t)(v >> 8); }
      else { db[bp * i] = (uint8_t)c->dold; db[bp * i + 1] = (uint8_t)(c->dold >> 8); db[bp * i + 2] = (uint8_t)(c->dold >> 16); if (bp == 4) db[bp * i + 3] = c->sold; }
    }
    sys_write(n, 0x1F030000, db, (uint32_t)(bp * 64));
  }
  if (c->texdata) sys_write(n, 0x1F050000, c->texdata, (uint32_t)c->texlen);
  else if (c->tex) {
    uint8_t tx[16];                                      /* 2x2 RGBA8 em blocos 8x8: o texel (x, y) fica no índice de Morton de (x, 1 - y) */
    static const uint8_t V[2][2] = {{0, 200}, {100, 40}}; /* V[y][x] */
    for (int y = 0; y < 2; y++) for (int x = 0; x < 2; x++) { int ry = 1 - y, mi = (x & 1) | ((ry & 1) << 1); memset(tx + 4 * mi, V[y][x], 4); }
    sys_write(n, 0x1F050000, tx, sizeof tx);
  }
  pica_process_list(n, LIST, (uint32_t)nw * 4);
  uint32_t mi = (3 & 1) | ((3 & 1) << 1) | ((3 & 2) << 1) | ((3 & 2) << 2);
  sys_read(n, 0x1F000000 + mi * 4, px, 4);
  if (c->all) sys_read(n, 0x1F000000, c->all, 256);
  if (c->dbuf && (dep || sten)) {
    uint8_t dq[4] = {0, 0, 0, 0};
    uint32_t df = c->dfmt1 ? c->dfmt1 - 1 : 3u;
    int bp = df == 0 ? 2 : df == 2 ? 3 : 4;
    sys_read(n, 0x1F030000 + mi * (uint32_t)bp, dq, (uint32_t)bp);
    if (df == 0) { if (dep) *dep = ((uint32_t)dq[0] | ((uint32_t)dq[1] << 8)) << 8; }   /* D16: devolve já em 24 bits, como o motor o compara */
    else if (dep) *dep = (uint32_t)dq[0] | ((uint32_t)dq[1] << 8) | ((uint32_t)dq[2] << 16);
    if (sten) *sten = bp == 4 ? dq[3] : 0;
  }
}

/* um espelho da alta resolução que só anota o que o motor avisa (HrOps) */
static struct { int lb, le, fl, fi, tr, ruim, fora; uint32_t tri, len, val, larg; const uint8_t *p; uint8_t antes[4]; float x0, y0; HrXfer x; uint32_t nmid; float mx, my; bool extra; } g_hrec;
static void hrec_lb(void) { g_hrec.lb++; if (g_hrec.lb != g_hrec.le + 1) g_hrec.ruim++; }
static void hrec_le(void) { g_hrec.le++; if (g_hrec.lb != g_hrec.le) g_hrec.ruim++; }
static void hrec_fi(const uint8_t *p, uint32_t len, uint32_t v, int w) { g_hrec.fi++; g_hrec.p = p; g_hrec.len = len; g_hrec.val = v; g_hrec.larg = (uint32_t)w; memcpy(g_hrec.antes, p, 4); }
static void hrec_tr(const HrXfer *x) { g_hrec.tr++; g_hrec.x = *x; }
static struct { int n; const uint8_t *in, *out; uint32_t len; bool feita; } g_hcopy;
static void hrec_co(const uint8_t *in, const uint8_t *out, uint32_t len) { g_hcopy.n++; g_hcopy.in = in; g_hcopy.out = out; g_hcopy.len = len; g_hcopy.feita = !memcmp(in, out, len); }
static void hrec_fl(const RQueue *q) {
  g_hrec.fl++; g_hrec.tri += q->ntri; g_hrec.extra = q->extra; g_hrec.nmid = q->nmid; if (q->nmid) { g_hrec.mx = q->mid[0].t[0].fx[0]; g_hrec.my = q->mid[0].t[0].fy[0]; }
  if (g_hrec.lb != g_hrec.le + 1 || !q->nst || !q->ntri) { g_hrec.ruim++; return; }
  memcpy(g_hrec.antes, q->st[0].fb.color, 4);
  g_hrec.x0 = q->tri[0].fx[0]; g_hrec.y0 = q->tri[0].fy[0];
  for (uint32_t i = 0; i < q->ntri; i++) {
    const Tri *t = &q->tri[i];
    if (t->st >= q->nst) { g_hrec.ruim++; continue; }
    g_hrec.fora += t->x1 < t->x0;
    for (int k = 0; k < 3; k++) if (!(fabsf(t->fx[k] - (float)t->x[k] / SUBPX) <= 0.0006f && fabsf(t->fy[k] - (float)t->y[k] / SUBPX) <= 0.0006f)) g_hrec.ruim++;
  }
}
static const HrOps HREC = {hrec_lb, hrec_fl, hrec_le, hrec_fi, hrec_tr, hrec_co};

static void px_base(PxCfg *c, const int s[4], const int d[4]);
static void px_run(N3DS *n, const PxCfg *c, uint8_t px[4]) { px_run_ex(n, c, px, NULL, NULL); }

/* ------------------------------------------------------------------ o quadro extra (pica_mid.h) */
/* uma malha de `nv` vértices em volta de (x, y), à distância w da câmera; persp: cada vértice com a sua; m: na cena atual dela, ou NULL = solta */
static CV *mid_mesh(Mid *m, float x, float y, float w, uint32_t nv, bool persp) {
  CV *v = m ? mid_room(m, nv) : malloc(nv * sizeof *v);
  if (!v) return NULL;
  memset(v, 0, nv * sizeof *v);
  for (uint32_t i = 0; i < nv; i++) {
    float d = persp ? w + 0.1f * (float)(i % 5) : w;
    v[i].p[0] = (x + 0.05f * (float)(i % 3)) * d; v[i].p[1] = (y + 0.05f * (float)(i % 4)) * d; v[i].p[3] = d;
    v[i].a[A_T0] = 0.1f * (float)(i % 7); v[i].a[A_Q + 3] = 1;
  }
  return v;
}
/* uma cena com um desenho em (x, y): devolve o par dele na anterior */
static const CV *mid_scene(Mid *m, uint64_t key, float x, float y, float w, bool persp, CV **me) {
  CV *v = mid_mesh(m, x, y, w, 40, persp);
  const CV *from = mid_push(m, key, v, 40);
  if (me) *me = v;
  mid_next(m, 0);
  return from;
}
/* o cenário visto por uma câmera que anda e gira de uma cena para a outra: onde (x, y, z) aparece na cena t (0 ou 1) */
static void mid_cam(float x, float y, float z, int t, float o[4]) {
  float a = 0.02f * (float)t, X = x - 0.1f * (float)t, Z = z + 0.08f * (float)t, c = cosf(a), s = sinf(a), w = c * Z + s * X;
  o[0] = 1.7f * (c * X - s * Z); o[1] = 2.3f * y; o[2] = -w + 0.1f; o[3] = w;
}
/* uma fileira de `np` tufos de 4 vértices; at[i]: o lugar do tufo i, ou -99 = recolhido num ponto só */
static const CV *mid_grass(Mid *m, const int *at, int np, int t, const CV **from) {
  CV *v = mid_room(m, (uint32_t)np * 4);
  memset(v, 0, (size_t)np * 4 * sizeof *v);
  for (int i = 0; i < np * 4; i++) if (at[i / 4] != -99) mid_cam((float)at[i / 4] * 0.4f + 0.1f * (float)(i & 1), 0.2f * (float)(i >> 1 & 1), 6, t, v[i].p);
  *from = mid_push(m, 5, v, (uint32_t)np * 4);
  return v;
}

/* os defeitos que a varredura dos jogos achou em 26/12/2026, um a um */
static void test_mid_scenery(void) {
  Mid *m = calloc(1, sizeof *m);
  const CV *f[40], *grass[2], *from = NULL;
  enum { TUFOS = 32, NV = 4 * TUFOS, NI = 6 * TUFOS, NOVO = TUFOS - 1 };
  int A[2][TUFOS]; /* dois tufos trocam de lugar no buffer, e o último, que estava recolhido, entra na tela */
  for (int i = 0; i < TUFOS; i++) A[0][i] = A[1][i] = i - 16;
  A[1][20] = 5; A[1][21] = 4; A[0][NOVO] = -99;
  CV *o = malloc(NV * sizeof *o);
  uint32_t slot[NI];
  for (uint32_t i = 0; i < NI; i++) slot[i] = i / 6 * 4 + (uint32_t[]){0, 1, 2, 2, 1, 3}[i % 6];
  for (int t = 0; t < 2; t++) {
    for (int i = 0; i < 40; i++) { /* vinte peças únicas do cenário e uma cerca de vinte iguais */
      CV *v = mid_room(m, 12);
      memset(v, 0, 12 * sizeof *v);
      for (int k = 0; k < 12; k++) mid_cam((i < 20 ? (float)i * 0.7f - 7 : (float)(i - 20) * 0.8f - 8) + 0.05f * (float)(k % 3), 0.1f * (float)(k % 4) + (float)(i % 3), 8 + (float)(i < 20 ? i % 7 : 0) + 0.02f * (float)k, t, v[k].p);
      f[i] = mid_push(m, i < 20 ? 100 + (uint64_t)i : 7, v, 12);
    }
    grass[t] = mid_grass(m, A[t], TUFOS, t, &from);
    if (!t) mid_next(m, 0);
  }
  MidGo go;
  float p[4], q[4], want[4];
  CHECK(mid_fit(&m->s[m->cur], &go), "quadro extra: o cenário diz como a câmera andou");
  mid_cam(2, 1, 9, 0, p); mid_cam(2, 1, 9, 1, q); mid_move(&go, p, 1, p);
  CHECK(mid_off(p, q, &(MidGo){0}) < 0.002f, "quadro extra: ...e um ponto qualquer dele aparece onde a conta diz (%g, %g)", p[0], q[0]);
  int right = 0;
  for (int i = 1; i < 20; i++) right += f[i] == m->s[!m->cur].d[i].v;
  CHECK(right == 19, "quadro extra: as peças do cenário têm par com a câmera girando (%d)", right);
  CHECK(from == grass[0], "quadro extra: o capim tem par");
  if (!from) return;
  CHECK(mid_mix(from, grass[1], NV, o), "quadro extra: ...e anda");
  CHECK(o[4 * NOVO].p[3] < 0.6f * grass[1][4 * NOVO].p[3], "quadro extra: ...e a média pura põe na frente da câmera o tufo que estava recolhido (%g)", o[4 * NOVO].p[3]);
  mid_parts(from, grass[1], NV, slot, NI, 0, &go, true, o);
  for (int i = 0; i < TUFOS; i++) {
    const int at = A[1][i];
    mid_cam((float)at * 0.4f, 0, 6, 0, p); mid_cam((float)at * 0.4f, 0, 6, 1, q);
    for (int k = 0; k < 4; k++) want[k] = (p[k] + q[k]) * 0.5f;
    CHECK(mid_off(o[i * 4].p, want, &(MidGo){0}) < 0.004f, "quadro extra: o tufo %d fica no meio do caminho dele (%g e %g)", i, o[i * 4].p[0], want[0]);
  }
  mid_mix(from, grass[1], NV, o);
  mid_parts(from, grass[1], NV, slot, NI, 0, &go, false, o);
  CHECK(o[4 * NOVO].p[3] > 5, "quadro extra: sem a conta desta cena, o recolhido também sai da frente da câmera (%g)", o[4 * NOVO].p[3]);
  CHECK(o[80].p[0] == (from[80].p[0] + grass[1][80].p[0]) * 0.5f, "quadro extra: ...e só ele: os outros dependem de saber como a câmera andou agora");
  { /* o mesmo capim numa tira só, com os tufos ligados por vértices repetidos */
    uint32_t strip[6 * TUFOS], n = 0;
    for (uint32_t i = 0; i < TUFOS; i++) { if (i) { strip[n] = strip[n - 1]; n++; strip[n++] = i * 4; } for (uint32_t k = 0; k < 4; k++) strip[n++] = i * 4 + k; }
    mid_mix(from, grass[1], NV, o);
    mid_parts(from, grass[1], NV, strip, n, 1, &go, true, o);
    int whole = 0;
    for (int i = 0; i < TUFOS; i++) {
      mid_cam((float)A[1][i] * 0.4f, 0, 6, 0, p); mid_cam((float)A[1][i] * 0.4f, 0, 6, 1, q);
      for (int k = 0; k < 4; k++) want[k] = (p[k] + q[k]) * 0.5f;
      whole += mid_off(o[i * 4].p, want, &(MidGo){0}) < 0.004f;
    }
    CHECK(whole == TUFOS, "quadro extra: os vértices repetidos que ligam uma tira não fazem dela um pedaço só (%d de %d)", whole, TUFOS);
  }
  { /* pedaços de três vértices (o último pode ter quatro), cada um num lugar da fileira em cada cena; run: a média, e depois os pedaços */
    enum { NP = 8, BIG = 600 };
    static CV v[2][BIG * 3 + 1], w[BIG * 3 + 1], mix[BIG * 3 + 1];
    static const float OFF[4][2] = {{-0.05f, -0.05f}, {0.05f, -0.05f}, {0, 0.1f}, {0, 0}};
    static float at[2][BIG];
#define MP_RUN(np, last4) do { \
      const uint32_t nn = (uint32_t)(np) * 3 + (last4); \
      static uint32_t ix[BIG * 3 + 3]; uint32_t ni = 0; \
      memset(v, 0, sizeof v); \
      for (int t = 0; t < 2; t++) for (uint32_t i = 0; i < nn; i++) { \
        const uint32_t part = i / 3 < (uint32_t)(np) ? i / 3 : (uint32_t)(np) - 1, k = i - part * 3; \
        mid_cam(at[t][part] + OFF[k][0], OFF[k][1], 6, t, v[t][i].p); v[t][i].a[A_COL] = at[t][part]; \
      } \
      for (uint32_t i = 0; i < (uint32_t)(np) * 3; i++) ix[ni++] = i; \
      if (last4) { ix[ni++] = nn - 3; ix[ni++] = nn - 2; ix[ni++] = nn - 1; } \
      mid_mix(v[0], v[1], nn, w); memcpy(mix, w, sizeof w); \
      mid_parts(v[0], v[1], nn, ix, ni, 0, &go, true, w); \
    } while (0)
#define MP_OK(part, k) (mid_cam(at[1][part] + OFF[k][0], OFF[k][1], 6, 0, p), mid_cam(at[1][part] + OFF[k][0], OFF[k][1], 6, 1, q), want[0] = (p[0] + q[0]) / 2, want[1] = (p[1] + q[1]) / 2, want[2] = 0, want[3] = (p[3] + q[3]) / 2, mid_off(w[(part) * 3 + (k)].p, want, &(MidGo){0}) < 0.004f)
    for (int i = 0; i < NP; i++) at[0][i] = at[1][i] = (float)(i - 4) * 0.5f;
    at[1][1] = at[0][2]; at[1][2] = at[0][1];
    MP_RUN(NP, 0);
    CHECK(MP_OK(1, 0) && MP_OK(2, 2) && w[3].a[A_COL] == v[1][3].a[A_COL], "quadro extra: dois pedaços que trocam de lugar no buffer ficam cada um no seu, com a cor que têm agora");
    at[1][5] += 0.21f; at[1][6] += 0.23f; at[1][7] += 1.3f; at[1][4] += 0.27f; /* metade anda por conta própria: só dois continuam parados */
    MP_RUN(NP, 0);
    CHECK(MP_OK(1, 0) && MP_OK(2, 2), "quadro extra: ...mesmo com a maior parte dos outros andando por conta própria");
    for (int i = 0; i < NP; i++) at[1][i] = at[0][i] + 0.5f;
    at[1][7] += 0.4f;
    MP_RUN(NP, 0);
    CHECK(!memcmp(w, mix, sizeof w), "quadro extra: um corpo que anda o espaço entre dois pedaços dele não é um cenário parado que trocou de ordem");
    for (int i = 0; i < NP; i++) at[1][i] = at[0][i];
    at[1][6] = at[0][7]; at[1][7] = at[0][6];
    MP_RUN(NP, 1);
    CHECK(MP_OK(6, 0) && MP_OK(7, 0) && MP_OK(7, 3), "quadro extra: um pedaço não é par de outro com mais vértices: os dois andam com o cenário");
    for (int i = 0; i < BIG; i++) at[0][i] = at[1][i] = (float)(i - BIG / 2) * 0.01f;
    at[1][590] = at[0][560]; at[1][560] = at[0][590];
    MP_RUN(BIG, 0);
    CHECK(!memcmp(w, mix, sizeof w), "quadro extra: com pedaços demais, vale a média");
#undef MP_RUN
#undef MP_OK
  }
  { /* o mesmo num desenho sem índices, em que cada vértice é o da vez (slot = NULL): dois triângulos soltos trocam de lugar no buffer */
    CV v[2][24], w[24];
    memset(v, 0, sizeof v);
    for (int t = 0; t < 2; t++) for (int i = 0; i < 24; i++) {
      int at = i / 3 - 4;
      if (t && (at == 1 || at == 2)) at = 3 - at;
      mid_cam((float)at * 0.4f + 0.1f * (float)(i % 3 == 1), 0.2f * (float)(i % 3 == 2), 6, t, v[t][i].p);
    }
    CHECK(mid_mix(v[0], v[1], 24, w), "quadro extra: um desenho sem índices também anda");
    mid_parts(v[0], v[1], 24, NULL, 24, 0, &go, true, w);
    mid_cam(2 * 0.4f, 0, 6, 0, p); mid_cam(2 * 0.4f, 0, 6, 1, q);
    for (int k = 0; k < 4; k++) want[k] = (p[k] + q[k]) * 0.5f;
    CHECK(mid_off(w[15].p, want, &(MidGo){0}) < 0.004f, "quadro extra: ...e cada pedaço fica no meio do caminho dele (%g e %g)", w[15].p[0], want[0]);
  }
  /* a câmera andou a distância entre duas estacas da cerca: a que entrou não rouba o par da vizinha */
  mid_next(m, 0); memset(&m->go, 0, sizeof m->go); m->go.m[0][3] = -0.3f * 8;
  const CV *g[2][6];
  for (int t = 0; t < 2; t++) {
    if (t) { mid_next(m, 0); memset(&m->go, 0, sizeof m->go); m->go.m[0][3] = -2.4f; }
    for (int i = 0; i < 6; i++) { /* na segunda cena, uma nova na frente de todas */
      CV *v = mid_room(m, 12);
      memset(v, 0, 12 * sizeof *v);
      int post = t ? (i ? i - 1 : 6) : i;
      for (int k = 0; k < 12; k++) { v[k].p[0] = (float)post * 2.4f + 0.05f * (float)(k % 3) - 2.4f * (float)t; v[k].p[1] = 0.1f * (float)(k % 4); v[k].p[3] = 8 + 0.02f * (float)k; }
      g[t][i] = v; f[i] = mid_push(m, 9, v, 12);
    }
  }
  CHECK(!f[0], "quadro extra: a estaca que entrou na tela não tem par");
  for (int i = 1; i < 6; i++) CHECK(f[i] == g[0][i - 1], "quadro extra: ...e a %d tem o dela", i);
  /* as faixas em volta da abertura em círculo: retângulos enormes, que fora da tela andam muito */
  mid_next(m, 0);
  CV *a = mid_room(m, 4), *b;
  memset(a, 0, 4 * sizeof *a);
  for (int i = 0; i < 4; i++) { a[i].p[0] = i & 1 ? -1.1f : -34.1f; a[i].p[1] = i & 2 ? 11.7f : -11.7f; a[i].p[3] = 1; }
  mid_push(m, 11, a, 4); mid_next(m, 0);
  b = mid_room(m, 4);
  memcpy(b, a, 4 * sizeof *b);
  for (int i = 0; i < 4; i++) { b[i].p[0] *= 1.083f; b[i].p[1] *= 1.083f; }
  CHECK(mid_push(m, 11, b, 4) == a, "quadro extra: as faixas em volta de uma abertura andam junto com ela");
  free(o); mid_free(m);
}

/* na cena atual, `n` peças únicas (chaves a partir de `key`) nos lugares de sempre, vistas na cena t; own: cada uma anda para o seu lado */
static void mid_pieces(Mid *m, uint64_t key, int n, int t, bool own) {
  for (int i = 0; i < n; i++) {
    CV *v = mid_room(m, 12);
    memset(v, 0, 12 * sizeof *v);
    for (int k = 0; k < 12; k++) mid_cam((float)i * 0.7f - 7 + 0.05f * (float)(k % 3) + (own ? (float)(i * 7 % 5 - 2) * 0.12f * (float)t : 0), 0.1f * (float)(k % 4) + (float)(i % 3) + (own ? (float)(i * 3 % 7 - 3) * 0.1f * (float)t : 0), 8 + (float)(i % 7) + 0.02f * (float)k, t, v[k].p);
    mid_push(m, key + (uint64_t)i, v, 12);
  }
}
/* a conta da câmera e o corte entre duas cenas, cada regra sozinha */
static void test_mid_rules(void) {
  MidGo go;
  for (int k = 0; k < 3; k++) {
    Mid *m = calloc(1, sizeof *m);
    const int n = k == 1 ? 8 : 20;
    for (int t = 0; t < 2; t++) { mid_pieces(m, 100, n, t, k == 2); if (!t) mid_next(m, 0); }
    const bool fit = mid_fit(&m->s[m->cur], &go);
    CHECK(fit == (k == 0), "quadro extra: %s", k == 0 ? "vinte peças dizem como a câmera andou" : k == 1 ? "oito são poucas para dizer" : "...e vinte que andam cada uma para o seu lado não dizem");
    if (!k) { /* depois de um corte, o que se sabia da câmera não vale mais */
      mid_next(m, 0);
      CHECK(m->go.m[0][3] != 0, "quadro extra: o quanto a câmera andou fica para a cena seguinte");
      mid_pieces(m, 900, n, 1, false); mid_next(m, 0);
      CHECK(m->cut && !memcmp(&m->go, &(MidGo){0}, sizeof m->go), "quadro extra: ...a não ser que ela mostre outro lugar");
    }
    mid_free(m);
  }
  { /* tudo à mesma distância: a conta tem muitas respostas, e vale a da câmera que só anda */
    Mid *m = calloc(1, sizeof *m);
    for (int t = 0; t < 2; t++) {
      for (int i = 0; i < 20; i++) {
        CV *v = mid_room(m, 12);
        memset(v, 0, 12 * sizeof *v);
        for (int k = 0; k < 12; k++) { v[k].p[0] = (float)(i % 5) * 2 - 4 + 0.1f * (float)(k % 3) - 0.8f * (float)t; v[k].p[1] = (float)(i / 5) * 1.5f - 2 + 0.1f * (float)(k % 4); v[k].p[3] = 8 + 0.25f * (float)(k % 2); }
        mid_push(m, 300 + (uint64_t)i, v, 12);
      }
      if (!t) mid_next(m, 0);
    }
    float p[4] = {3, 1, 0, 30};
    CHECK(mid_fit(&m->s[m->cur], &go), "quadro extra: com tudo no mesmo plano ainda dá para saber quanto a câmera andou");
    mid_move(&go, p, 1, p);
    CHECK(fabsf(p[0] - 2.2f) < 0.02f && fabsf(p[1] - 1) < 0.02f && fabsf(p[3] - 30) < 0.02f, "quadro extra: ...e o que está mais longe anda o mesmo tanto (%g, %g, %g)", p[0], p[1], p[3]);
    mid_free(m);
  }
  for (int k = 0; k < 2; k++) { /* o corte olha as duas contas: a maior parte dos vértices, e a dos desenhos */
    Mid *m = calloc(1, sizeof *m);
    for (int t = 0; t < 2; t++) {
      mid_push(m, k ? 500 : 500 + (uint64_t)t, mid_mesh(m, 0, 0, 5, 400, true), 400);
      mid_pieces(m, k ? 600 + 100 * (uint64_t)t : 600, 6, 0, false);
      mid_next(m, 0);
    }
    CHECK(m->cut, "quadro extra: %s", k ? "só o chão é o mesmo, e os seis objetos não: é outro lugar" : "só seis objetos pequenos são os mesmos, e o chão não: é outro lugar");
    mid_free(m);
  }
}

/* doze triângulos pequenos pela GPU, com o primeiro e o segundo em alturas trocadas (swap), o primeiro recolhido num ponto só (gone) e tudo dx para o lado */
enum { MG_TRI = 12 };
static void mid_gpu(N3DS *n, PxCfg *c, uint32_t key, float dx, bool swap, bool gone, bool persp) {
  static const float OFF[3][2] = {{-0.05f, -0.05f}, {0.05f, -0.05f}, {0, 0.1f}};
  float v[MG_TRI * 3][12];
  uint32_t ex[1][2] = {{0x101, key}}; /* a cor constante da mistura, que não muda a imagem e diz qual é o desenho */
  uint8_t px[4];
  for (int i = 0; i < MG_TRI * 3; i++) {
    const int t = i / 3;
    const float cx = t < 2 ? -0.5f : -0.4f + 0.08f * (float)t, cy = t < 2 ? ((t == 1) != swap ? 0.4f : -0.4f) : 0.1f * (float)(t % 3), w = persp ? 1 + 0.1f * (float)(i % 3) : 1;
    const float q[12] = {cx + OFF[i % 3][0] + dx, cy + OFF[i % 3][1], 0, w, 1, 1, 1, 1};
    memcpy(v[i], q, sizeof q);
    if (gone && !t) memset(v[i], 0, 4 * sizeof(float));
  }
  c->nv = MG_TRI * 3; c->vtx = &v[0][0]; c->ex = (const uint32_t (*)[2])ex; c->nex = 1;
  memset(&g_hrec, 0, sizeof g_hrec);
  px_run(n, c, px);
}
/* os mesmos pedaços e a mesma conta da câmera, no caminho de verdade: o que o motor entrega ao espelho */
static void test_mid_gpu(N3DS *n) {
  static const int S1[4] = {200, 100, 50, 255}, D1[4] = {10, 20, 30, 40};
  uint32_t save[4];
  static const uint32_t TEX[4] = {0x85, 0x95, 0x9D, 0x101};
  PxCfg c;
  px_base(&c, S1, D1);
  for (int i = 0; i < 4; i++) save[i] = n->gpu->regs[TEX[i]];
  n->hr = &HREC; n->hr_extra = 2;
#define SCENERY(dx) do { for (uint32_t i_ = 0; i_ < 14; i_++) mid_gpu(n, &c, 1000 + i_, (dx), false, false, true); } while (0)
  float y0[2];
  SCENERY(0); mid_gpu(n, &c, 1, 0, false, false, true); y0[0] = g_hrec.y0; mid_gpu(n, &c, 2, 0, false, false, false); pica_mid_screen(n, 0);
  SCENERY(0); mid_gpu(n, &c, 1, 0, true, false, true); y0[1] = g_hrec.y0;
  CHECK(g_hrec.nmid == MG_TRI && fabsf(y0[1] - y0[0]) > 2 && fabsf(g_hrec.my - y0[1]) < 1e-3f, "quadro extra: pela GPU, dois pedaços do cenário que trocam de lugar no buffer ficam onde estão (%g; %g e %g)", g_hrec.my, y0[0], y0[1]);
  mid_gpu(n, &c, 2, 0, true, false, false);
  CHECK(fabsf(g_hrec.my - (y0[0] + g_hrec.y0) / 2) < 0.2f, "quadro extra: ...e no 2D, que não é cenário, eles andam (%g, %g)", g_hrec.my, g_hrec.y0);
  pica_mid_screen(n, 0);
  /* a câmera anda, a cena muda para outro lugar, e nele um pedaço que estava recolhido entra na tela: o que se sabia da câmera de antes não vale */
  SCENERY(0.2f); pica_mid_screen(n, 0);
  mid_gpu(n, &c, 3, 0, false, true, true); pica_mid_screen(n, 0);
  mid_gpu(n, &c, 3, 0, false, false, true);
  CHECK(g_hrec.nmid == MG_TRI && fabsf(g_hrec.mx - g_hrec.x0) < 1e-3f, "quadro extra: o pedaço que entra na tela não anda com a câmera do lugar de antes (%g, %g)", g_hrec.mx, g_hrec.x0);
  pica_mid_screen(n, 0);
  /* a textura faz parte do que o desenho é */
  mid_gpu(n, &c, 3, 0.1f, false, false, true);
  CHECK(g_hrec.x0 - g_hrec.mx > 0.1f, "quadro extra: o mesmo desenho com a mesma textura anda (%g, %g)", g_hrec.mx, g_hrec.x0);
  for (int i = 0; i < 3; i++) {
    pica_mid_screen(n, 0);
    n->gpu->regs[TEX[i]] ^= 0x40;
    mid_gpu(n, &c, 3, i & 1 ? 0.1f : 0, false, false, true);
    CHECK(g_hrec.nmid == MG_TRI && g_hrec.mx == g_hrec.x0, "quadro extra: ...e com outra na unidade %d é outro desenho (%g, %g)", i, g_hrec.mx, g_hrec.x0);
  }
#undef SCENERY
  /* quem separa as cenas é a cópia de uma tela pronta: a de cima, e nenhuma outra enquanto ela for desenhada */
  n->hr_extra = 0; mid_gpu(n, &c, 4, 0, false, false, true); n->hr_extra = 2; /* começa de novo */
  #define READY(h) gpu_display_transfer(n, (uint32_t[8]){3, 0x1F100000, 0x1F180000, (uint32_t)(h) << 16 | 8, (uint32_t)(h) << 16 | 8, 0, 0, 0})
  mid_gpu(n, &c, 5, 0, false, false, true); mid_gpu(n, &c, 4, 0, false, false, true); READY(64);
  mid_gpu(n, &c, 4, 0.1f, false, false, true);
  CHECK(g_hrec.mx == g_hrec.x0, "quadro extra: a cópia de uma imagem que não é uma tela não termina a cena (%g, %g)", g_hrec.mx, g_hrec.x0);
  READY(320); mid_gpu(n, &c, 4, 0, false, false, true);
  CHECK(g_hrec.mx == g_hrec.x0, "quadro extra: ...nem a da tela de baixo, com a de cima por vir (%g, %g)", g_hrec.mx, g_hrec.x0);
  READY(400);
  CHECK(g_hrec.tr == 1 && g_hrec.x.cut, "quadro extra: o espelho sabe que a primeira cena não tem meio do caminho");
  mid_gpu(n, &c, 5, 0.1f, false, false, true);
  CHECK(g_hrec.x0 - g_hrec.mx > 0.1f, "quadro extra: ...e a da tela de cima termina (%g, %g)", g_hrec.mx, g_hrec.x0);
  READY(320); mid_gpu(n, &c, 5, 0.1f, false, false, true); READY(400);
  CHECK(!g_hrec.x.cut, "quadro extra: ...e que a segunda tem");
  #undef READY
  for (int i = 0; i < 4; i++) n->gpu->regs[TEX[i]] = save[i];
  n->hr_extra = 0; mid_gpu(n, &c, save[3], 0, false, false, true);
  n->hr = NULL;
}

static void test_mid(N3DS *n) {
  test_mid_scenery();
  test_mid_gpu(n);
  test_mid_rules();
  Mid *m = calloc(1, sizeof *m);
  CV *a, *b, o[40];
  const CV *f, *f2;
  CHECK(!mid_scene(m, 1, 0, 0, 5, true, &a) && m->cut, "quadro extra: a primeira cena não tem anterior");
  f = mid_scene(m, 1, 0.1f, 0, 5, true, &b);
  CHECK(f == a && !m->cut, "quadro extra: o mesmo desenho na cena seguinte acha o par");
  a = mid_mesh(NULL, 0, 0, 5, 40, true); /* a cena de duas atrás já deu o lugar */
  bool ok = mid_mix(a, b, 40, o);
  for (int i = 0; i < 40; i++) for (int k = 0; k < 4; k++) ok &= fabsf(o[i].p[k] - (a[i].p[k] + b[i].p[k]) / 2) < 1e-6f;
  free(a);
  CHECK(ok, "quadro extra: ...e fica no meio do caminho");
  CHECK(!mid_mix(b, b, 40, o), "quadro extra: o que não se mexe vale como está");
  f = mid_scene(m, 2, 0.1f, 0, 5, true, NULL);
  CHECK(!f && m->cut, "quadro extra: outra malha não é par, e uma cena sem pares é outra cena");
  mid_scene(m, 2, 0.1f, 0, 5, true, NULL);
  f = mid_scene(m, 2, 0.6f, 0, 5, true, NULL);
  CHECK(!f && m->cut, "quadro extra: longe demais, a câmera mudou de lugar");
  mid_scene(m, 2, 0.6f, 0, 5, true, NULL);
  f = mid_scene(m, 2, 0.6f, 0, 9, true, NULL);
  CHECK(!f && m->cut, "quadro extra: ...e também quando só a distância muda muito");
  a = mid_mesh(m, 0, 0, 5, 40, true); mid_push(m, 3, a, 40); mid_next(m, 0);
  b = mid_room(m, 40); memcpy(b, a, 40 * sizeof *b);
  for (int i = 0; i < 40; i++) b[i].p[3] += 4;
  CHECK(!mid_push(m, 3, b, 40), "quadro extra: ...mesmo sem sair do meio da tela");
  mid_next(m, 0);
  for (int g = 0; g < 2; g++) { /* um personagem que vira: 20 graus ainda tem meio, meia-volta não */
    CV *p[2];
    for (int k = 0; k < 2; k++) {
    p[k] = mid_mesh(m, 0, 0, 5, 40, true);
    for (int i = 0; i < 40; i++) {
      float an = (float)i * 0.7f + (float)k * (g ? 3.14f : 0.35f);
      p[k][i].p[0] = 0.3f * cosf(an); p[k][i].p[1] = 0.05f * (float)i; p[k][i].p[3] = 5 + 0.3f * sinf(an);
    }
    f = mid_push(m, 77 + (uint64_t)g, p[k], 40);
    if (!k) mid_next(m, 0);
    }
    CHECK(f == (g ? NULL : p[0]), "quadro extra: %s", g ? "quem dá meia-volta já aparece virado" : "quem vira um pouco tem meio");
    mid_next(m, 0);
  }
  /* três árvores iguais; a primeira sai da tela, e as outras continuam com o par certo */
  const CV *from[3];
  CV *t[3], *u[2];
  for (int i = 0; i < 3; i++) from[i] = mid_push(m, 7, t[i] = mid_mesh(m, -0.6f + 0.3f * (float)i, 0, 5, 40, true), 40);
  mid_next(m, 0);
  for (int i = 0; i < 2; i++) from[i] = mid_push(m, 7, u[i] = mid_mesh(m, -0.35f + 0.3f * (float)i, 0, 5, 40, true), 40);
  CHECK(from[0] == t[1] && from[1] == t[2], "quadro extra: entre malhas iguais o par é a mais perto");
  from[2] = mid_push(m, 7, mid_mesh(m, 0.0f, 0, 5, 40, true), 40);
  CHECK(from[2] != t[2], "quadro extra: um desenho não é par de dois");
  mid_next(m, 0);
  CHECK(!m->cut, "quadro extra: a cena com um pedaço novo continua a anterior");
  for (int i = 0; i < 3; i++) from[i] = mid_push(m, 7, mid_mesh(m, -0.35f + 0.3f * (float)i, 0, 5, 40, true), 40);
  for (int i = 0; i < 9; i++) f = mid_push(m, 100 + (uint64_t)i, mid_mesh(m, 0, 0, 5, 40, true), 40);
  mid_next(m, 0);
  CHECK(!m->cut, "quadro extra: ...mesmo com muito mais desenhos novos do que os de antes");
  /* o 2D: a letra que muda não anda, o balão que sobe anda; e ele não decide se a cena continua */
  mid_scene(m, 9, 0, 0, 1, false, &a);
  f = mid_scene(m, 9, 0, 0.1f, 1, false, NULL);
  CHECK(f == a && !m->cut, "quadro extra: um desenho 2D que anda tem par, e uma tela só de 2D não é um corte");
  b = mid_mesh(m, 0, 0.2f, 1, 40, false);
  b[7].a[A_T0] += 0.02f;
  f = mid_push(m, 9, b, 40);
  CHECK(!f, "quadro extra: no 2D, outra parte da textura é outro desenho");
  mid_next(m, 0);
  /* a textura que corre, a que pula, e o sinal do quatérnio */
  a = mid_mesh(NULL, 0, 0, 5, 40, true); b = mid_mesh(NULL, 0, 0, 5, 40, true);
  for (int i = 0; i < 40; i++) b[i].a[A_T0] += 0.04f;
  CHECK(mid_mix(a, b, 40, o) && fabsf(o[3].a[A_T0] - a[3].a[A_T0] - 0.02f) < 1e-6f, "quadro extra: a textura que corre anda meio passo");
  b[39].a[A_T0] += 0.5f;
  CHECK(mid_mix(a, b, 40, o) && o[3].a[A_T0] == b[3].a[A_T0] && o[39].a[A_T0] == b[39].a[A_T0], "quadro extra: a que pula para outro quadro da animação já é a nova, no desenho todo");
  b[5].a[A_Q + 3] = -1; mid_mix(a, b, 40, o);
  CHECK(fabsf(o[5].a[A_Q + 3]) == 1, "quadro extra: q e -q são a mesma rotação");
  free(a); free(b);
  /* a tela de cima para de ser desenhada: a de baixo passa a separar as cenas, e nada se acumula */
  for (int i = 0; i < 6; i++) { f2 = mid_push(m, 50, mid_mesh(m, 0, 0, 1, 40, false), 40); mid_next(m, 1); }
  CHECK(m->delim == 1 && m->s[0].n + m->s[1].n <= 3 && f2, "quadro extra: só a tela de baixo desenhada: as cenas continuam a passar (%u)", m->s[0].n + m->s[1].n);
  for (int i = 0; i < 4; i++) { f2 = mid_push(m, 50, mid_mesh(m, 0, 0, 1, 40, false), 40); mid_next(m, 0); mid_next(m, 1); }
  CHECK(f2 && m->s[0].n + m->s[1].n == 1, "quadro extra: ...e as duas de novo");
  int kept = 0;
  for (int i = 0; i < MID_DRAWS + 50; i++) { CV *v = mid_mesh(m, 0, 0, 1, 1, false); if (v) { kept++; mid_push(m, 60, v, 1); } if (i == 30) mid_next(m, 1); }
  CHECK(kept <= MID_DRAWS + 31 && kept >= MID_DRAWS, "quadro extra: há um limite de desenhos por cena (%d)", kept);
  mid_next(m, 1);
  for (int i = 0; i < 6; i++) { /* desenhos maiores que um bloco, e os blocos reaproveitados */
    CV *v = mid_mesh(m, 0, 0, 5, MID_BLOCK + 100, true), *w = mid_mesh(m, 0, 0, 5, 40, true);
    CHECK(v && w && (w >= v + MID_BLOCK + 100 || w + 40 <= v), "quadro extra: cada desenho tem o seu lugar");
    mid_next(m, 1);
  }
  CHECK(m->s[0].nb <= 6 && m->s[1].nb <= 6, "quadro extra: ...e os blocos não se acumulam (%d e %d)", m->s[0].nb, m->s[1].nb);
  mid_free(m);

  /* pela GPU: o quadrado anda meio alvo, e o espelho recebe também o do meio; a memória do jogo não muda */
  PxCfg c;
  uint8_t px[4], ref[256], com[256];
  static const int s1[4] = {200, 100, 50, 255}, d1[4] = {10, 20, 30, 40};
  px_base(&c, s1, d1);
  float v[2][6][12];
  static const float P[6][2] = {{-1, -1}, {1, -1}, {-1, 1}, {-1, 1}, {1, -1}, {1, 1}};
  for (int k = 0; k < 2; k++) for (int i = 0; i < 6; i++) { float q[12] = {P[i][0] * 0.5f + 0.25f * (float)k, P[i][1] * 0.5f, 0, 1, 1, 1, 1, 1}; memcpy(v[k][i], q, sizeof q); }
  c.nv = 6;
  c.vtx = &v[1][0][0]; c.all = ref; px_run(n, &c, px);
  n->hr = &HREC; n->hr_extra = 2; memset(&g_hrec, 0, sizeof g_hrec);
  c.vtx = &v[0][0][0]; c.all = com; px_run(n, &c, px);
  float x0 = g_hrec.x0;
  CHECK(g_hrec.extra && g_hrec.nmid == 2 && g_hrec.mx == x0 && pica_mid_cut(n) == false, "quadro extra: a primeira cena vai como está (%u triângulos)", g_hrec.nmid);
  pica_mid_screen(n, 0);
  c.vtx = &v[1][0][0]; px_run(n, &c, px);
  CHECK(!memcmp(ref, com, 256), "quadro extra: ...e a memória do jogo é a mesma que sem ele");
  CHECK(g_hrec.nmid == 2 && fabsf(g_hrec.mx - (x0 + g_hrec.x0) / 2) < 1e-4f && fabsf(g_hrec.x0 - x0 - 1) < 1e-4f, "quadro extra: a segunda tem os triângulos do meio (%g entre %g e %g)", g_hrec.mx, x0, g_hrec.x0);
  pica_mid_screen(n, 0);
  uint32_t sides[2];
  for (uint32_t k = 0; k < 2; k++) { c.cull = k + 1; memset(&g_hrec, 0, sizeof g_hrec); px_run(n, &c, px); sides[k] = g_hrec.nmid; CHECK(g_hrec.nmid == g_hrec.tri, "quadro extra: as faces de costas também somem no do meio (%u e %u)", g_hrec.nmid, g_hrec.tri); }
  CHECK(sides[0] + sides[1] == 2, "quadro extra: ...e só elas");
  pica_mid_screen(n, 0);
  c.cull = 0;
  n->hr_extra = 1; memset(&g_hrec, 0, sizeof g_hrec); px_run(n, &c, px);
  CHECK(!g_hrec.extra && !g_hrec.nmid && g_hrec.tri == 2, "quadro extra: com uma cena por quadro ele só guarda os vértices");
  pica_mid_screen(n, 0);
  n->hr_extra = 2; c.vtx = &v[0][0][0]; px_run(n, &c, px);
  CHECK(g_hrec.nmid == 2 && fabsf(g_hrec.mx - g_hrec.x0 - 0.5f) < 1e-4f, "quadro extra: ...e o par já está lá quando elas voltam a durar dois (%g, %g)", g_hrec.mx, g_hrec.x0);
  n->hr_extra = 0; px_run(n, &c, px);
  CHECK(!g_hrec.nmid && pica_mid_cut(n), "quadro extra: desligado, as cenas guardadas são soltas");
  /* a camada que escurece uma tela é igual à da outra: uma não é a cena anterior da outra (a batalha começava com um clarão) */
  n->hr_extra = 2; c.vtx = &v[0][0][0]; px_run(n, &c, px); pica_mid_screen(n, 1); pica_mid_screen(n, 1); /* a de baixo duas vezes seguidas: é ela que termina a cena */
  c.vtx = &v[0][0][0]; px_run(n, &c, px); pica_mid_screen(n, 0); pica_mid_screen(n, 1);
  pica_mid_screen(n, 0); c.vtx = &v[1][0][0]; memset(&g_hrec, 0, sizeof g_hrec); px_run(n, &c, px); pica_mid_screen(n, 1);
  CHECK(g_hrec.nmid == 2 && g_hrec.mx == g_hrec.x0, "quadro extra: o desenho de uma tela não é par do igual na outra (%g, %g)", g_hrec.mx, g_hrec.x0);
  pica_mid_screen(n, 0); c.vtx = &v[0][0][0]; memset(&g_hrec, 0, sizeof g_hrec); px_run(n, &c, px); pica_mid_screen(n, 1);
  CHECK(g_hrec.nmid == 2 && fabsf(g_hrec.mx - g_hrec.x0 - 0.5f) < 1e-4f, "quadro extra: ...e é par dele mesmo na cena anterior (%g, %g)", g_hrec.mx, g_hrec.x0);
  n->hr_extra = 0; px_run(n, &c, px);
  n->hr = NULL;
}

/* o caso básico dos testes do estágio final: a cor do fragmento é a do vértice (o combinador repassa a primária) e o destino é d (R, G, B, A) */
static void px_base(PxCfg *c, const int s[4], const int d[4]) {
  memset(c, 0, sizeof *c);
  for (int i = 0; i < 4; i++) c->v[i] = s[i] / 255.0f;
  c->st[1][0] = 0x000F000F;
  uint8_t mem[4] = {(uint8_t)d[3], (uint8_t)d[2], (uint8_t)d[1], (uint8_t)d[0]}; /* A, B, G, R na memória */
  memcpy(&c->dst, mem, 4);
}

/* as contas do combinador e da mistura com o valor exato, os alvos de 16 bits relidos, os limites da textura e do volume de corte */
static void sh_run_test(Pica *P, const uint32_t *code, int nc, const float in[16][4], float o0[4]);
static void test_gpu_recursos(N3DS *n);
static void test_pica_vertices(N3DS *n);
static void test_pica_exact(N3DS *n) {
  PxCfg c;
  uint8_t px[4], all[256];
  { static const int S[4] = {100, 255, 128, 255}, D[4] = {0, 0, 0, 0};
    px_base(&c, S, D); c.st[0][0] = 0x000000E0; c.st[0][2] = 3; c.st[0][3] = 0xFF00003Cu;
    px_run(n, &c, px);
    CHECK(px[3] == 32, "pica: somar com sinal: 100 + 60 - 128 = 32 (%u)", px[3]);
    static const int S2[4] = {255, 128, 128, 255};
    px_base(&c, S2, D); c.st[0][0] = 0x000000E0; c.st[0][2] = 6; c.st[0][3] = 0xFF8080FFu;
    px_run(n, &c, px);
    CHECK(px[3] == 254 && px[2] == 254 && px[1] == 254, "pica: o produto escalar com um só canal cheio dá 254 (%u)", px[3]);
    static const int S3[4] = {200, 100, 50, 255};
    px_base(&c, S3, D); c.st[0][0] = 0x00000EF0; c.st[0][2] = 1; c.st[0][3] = 0xFF808080u;   /* fontes: primária, anterior e constante */
    px_run(n, &c, px);
    CHECK(px[3] == 100 && px[2] == 50, "pica: no primeiro estágio, que não tem anterior, o operando 1 recebe a fonte do terceiro (%u %u)", px[3], px[2]);
  }
  { static const int S[4] = {200, 77, 255, 1}, D[4] = {0, 0, 0, 0};
    px_base(&c, S, D); c.b100 = 0x100; c.b101 = 0x01010000u;
    px_run(n, &c, px);
    CHECK(px[3] == 200 && px[2] == 77 && px[1] == 255 && px[0] == 1, "pica: a mistura com os fatores 1 e 0 devolve a origem exata (%u %u %u %u)", px[3], px[2], px[1], px[0]);
    c.b101 = 0x76760000u;
    px_run(n, &c, px);
    CHECK(px[1] == 1, "pica: a mistura padrão com alfa 1 ainda soma 1 ao azul (%u)", px[1]);
  }
  { /* na mesma linha do bloco, metade dos pixels opaca e metade com alfa 128 */
    uint8_t tx[256];
    for (int i = 0; i < 64; i++) { memset(tx + 4 * i, 255, 4); if (!(i & 1)) tx[4 * i] = 128; }
    static const int S[4] = {0, 0, 0, 0}, D[4] = {0, 0, 0, 0};
    px_base(&c, S, D); c.st[0][0] = 0x00030003; c.b100 = 0x100; c.b101 = 0x76760000u; c.texdata = tx; c.texlen = 256; c.texw = c.texh = 8; c.tcmap = true; c.all = all;
    px_run(n, &c, px);
    int ruins = 0;
    for (int i = 0; i < 64; i++) ruins += all[4 * i + 3] != ((i & 1) ? 255 : 128);
    CHECK(ruins == 0, "pica: a mistura padrão com pixels opacos e translúcidos vizinhos (%d de 64 errados: %u %u)", ruins, all[3], all[7]);
    /* a borda colorida só começa depois do último texel */
    for (int i = 0; i < 256; i++) tx[i] = (uint8_t)(i + 1);
    c.b100 = 0; c.b101 = 0; c.texparam = 0x1100; c.texborder = 0xDEADBEEFu;
    px_run(n, &c, px);
    ruins = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { /* a imagem é guardada de cabeça para baixo */
      #define MT(X, Y) (((X) & 1) | ((Y) & 1) << 1 | ((X) & 2) << 1 | ((Y) & 2) << 2 | ((X) & 4) << 2 | ((Y) & 4) << 3)
      ruins += memcmp(all + 4 * MT(x, y), tx + 4 * MT(x, 7 - y), 4) != 0;
      #undef MT
    }
    CHECK(ruins == 0, "pica: com borda colorida os 64 texels ainda aparecem, inclusive os da última linha e coluna (%d errados)", ruins);
  }
  { /* os alvos de 16 bits relidos para a soma: cada canal expande repetindo os bits de cima */
    static const struct { uint32_t fmt; uint16_t dst, want; int s[4]; const char *what; } T[] = {
      {3, 32 << 5, 33 << 5, {0, 2, 0, 0}, "RGB565: verde 32 lido como 130"}, {2, 16 << 1, 16 << 1, {0, 0, 0, 0}, "RGB5A1: o azul nos bits 1 a 5"}, {4, 8, 9, {0, 0, 0, 8}, "RGBA4: alfa 8 lido como 136"}};
    for (size_t k = 0; k < 3; k++) {
      static const int D[4] = {0, 0, 0, 0};
      uint16_t raw[64], w;
      for (int i = 0; i < 64; i++) raw[i] = T[k].dst;
      px_base(&c, T[k].s, D); c.cfmt1 = T[k].fmt + 1; c.dstraw = (const uint8_t *)raw; c.dstlen = 128; c.b100 = 0x100; c.b101 = 0x11110000u; c.all = all;
      px_run(n, &c, px);
      memcpy(&w, all + 2 * 21, 2);
      CHECK(w == T[k].want, "pica: %s (%04X, esperado %04X)", T[k].what, w, T[k].want);
    }
  }
  { /* textura ligada com endereço nulo: transparente, e a mistura deixa o fundo como estava */
    static const int S[4] = {255, 255, 255, 255}, D[4] = {40, 50, 60, 255};
    static const uint8_t NADA[4] = {0};
    px_base(&c, S, D); c.st[0][0] = 0x00030003; c.b100 = 0x100; c.b101 = 0x76760000u; c.texdata = NADA; c.texlen = 4; c.texnull = true;
    px_run(n, &c, px);
    CHECK(px[3] == 40 && px[2] == 50 && px[1] == 60, "pica: a textura de endereço nulo é transparente (%u %u %u)", px[3], px[2], px[1]);
  }
  for (int k = 0; k < 2; k++) { /* tudo além do plano de longe (z > 0) ou aquém do de perto (z < -w): nada é desenhado */
    static const int S[4] = {255, 255, 255, 255}, D[4] = {9, 9, 9, 9};
    static const float XY[6][2] = {{-1, -1}, {1, -1}, {-1, 1}, {-1, 1}, {1, -1}, {1, 1}};
    float vt[6][12];
    for (int i = 0; i < 6; i++) { float q[12] = {XY[i][0], XY[i][1], k ? -2.0f : 0.5f, 1, 1, 1, 1, 1, 0, 0, 0, 1}; memcpy(vt[i], q, sizeof q); }
    px_base(&c, S, D); c.nv = 6; c.vtx = &vt[0][0];
    px_run(n, &c, px);
    CHECK(px[3] == 9 && px[0] == 9, "pica: o plano de %s corta o que está fora (%u)", k ? "perto" : "longe", px[3]);
  }
  { /* numa mesma lista: desenhar num alvo, usá-lo como textura, redesenhá-lo e usá-lo de novo; trocar de alvo sem perder o que estava na fila; e um alvo de 32x16 */
    enum { LIST = 0x0B070000, T1 = 0x03000000, T2 = 0x03001000, T3 = 0x03002000 };
    static const int S[4] = {0, 0, 0, 0}, D[4] = {0, 0, 0, 0};
    px_base(&c, S, D); px_run(n, &c, px);
    uint32_t w[256]; int nw = 0;
    #define PUT(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
    #define PINTA(alvo, cor) do { PUT(alvo, 0x11D); PUT(0, 0x80); PUT(0x000E000E, 0xC0); PUT(cor, 0xC3); PUT(1, 0x22E); } while (0)
    #define COPIA(alvo, de) do { PUT(alvo, 0x11D); PUT(1, 0x80); PUT((8u << 16) | 8, 0x82); PUT(0, 0x83); PUT(de, 0x85); PUT(0, 0x8E); PUT(0x00030003, 0xC0); PUT(1, 0x22E); } while (0)
    PINTA(T1, 0xFF0000AAu); COPIA(T2, T1); PINTA(T1, 0xFF0000BBu); COPIA(T3, T1);
    sys_write(n, LIST, w, (uint32_t)nw * 4); pica_process_list(n, LIST, (uint32_t)nw * 4);
    uint8_t a[4], b[4];
    sys_read(n, 0x1F008000, a, 4); sys_read(n, 0x1F010000, b, 4);
    CHECK(a[3] == 0xAA && b[3] == 0xBB, "pica: a textura que é um alvo acompanha o que foi desenhado nele (%02X %02X)", a[3], b[3]);
    nw = 0;
    PINTA(T1, 0xFF0000C1u); PINTA(T2, 0xFF0000D2u); COPIA(T3, T2);
    sys_write(n, LIST, w, (uint32_t)nw * 4); pica_process_list(n, LIST, (uint32_t)nw * 4);
    sys_read(n, 0x1F000000, a, 4); sys_read(n, 0x1F010000, b, 4);
    CHECK(a[3] == 0xC1 && b[3] == 0xD2, "pica: trocar de alvo desenha o que estava na fila do anterior (%02X %02X)", a[3], b[3]);
    uint8_t big[4 * 32 * 24];
    memset(big, 0, sizeof big); sys_write(n, 0x1F000000, big, sizeof big);
    nw = 0;
    PUT((15u << 12) | 32, 0x11E); PUT(0x43 << 16, 0x41); PUT(0x42 << 16, 0x43);               /* 16 e 8: metade de 32x16 */
    PINTA(T1, 0xFF0000E7u);
    PUT((7u << 12) | 8, 0x11E); PUT(0x41 << 16, 0x41); PUT(0x41 << 16, 0x43);
    sys_write(n, LIST, w, (uint32_t)nw * 4); pica_process_list(n, LIST, (uint32_t)nw * 4);
    sys_read(n, 0x1F000000, big, sizeof big);
    int ruins = 0;
    for (int i = 0; i < 32 * 24; i++) ruins += big[4 * i + 3] != (i < 512 ? 0xE7 : 0);
    CHECK(ruins == 0, "pica: um alvo de 32x16 é coberto inteiro e nada além dele (%d pixels errados)", ruins);
    #undef PUT
    #undef PINTA
    #undef COPIA
  }
  { /* FLR em cada componente; e um deslocamento relativo fora de -128..127 vale 0 */
    Pica *P = calloc(1, sizeof *P);
    float in[16][4] = {{0}}, o0[4];
    static const uint32_t FLR[2] = {0x0Bu << 26, 0x22u << 26}, REL[3] = {0x12u << 26, 0x13u << 26 | 1u << 19 | 0x20u << 12, 0x22u << 26};
    P->vs.desc[0] = 0x36F;
    in[0][0] = 1.5f; in[0][1] = -1.5f; in[0][2] = 2.25f; in[0][3] = -0.25f;
    sh_run_test(P, FLR, 2, in, o0);
    CHECK(o0[0] == 1 && o0[1] == -2 && o0[2] == 2 && o0[3] == -1, "shader: FLR nos quatro componentes (%g %g %g %g)", o0[0], o0[1], o0[2], o0[3]);
    in[0][0] = 200; in[0][1] = 0;
    P->vs.dirty = true; P->vs.fconst[0][0] = 5; P->vs.fconst[72][0] = 6;
    sh_run_test(P, REL, 3, in, o0);
    CHECK(o0[0] == 5, "shader: o deslocamento 200 não anda (%g)", o0[0]);
    free(P);
  }
}

/* instruções de sistema que os jogos quase não usam e que o gerador de programas não cobre, escritas à mão: o resultado vem da arquitetura ARMv6, não do código do motor */
static const uint32_t XW0[] = {0xE10F0000, 0xEF000009};                                   /* MRS r0, CPSR */
static const Seg XS0[] = {{0x00200000, 0, 2, XW0}};
static const Op XI0[] = {{OP_C, 0xA0000010u, 0}};                                         /* o cpsr inteiro: N e C ligados, modo usuário */
static const Op XE0[] = {{OP_R, 0, 0xA0000010u}};
static const uint32_t XW1[] = {0xE128F001, 0xE10F0000, 0xEF000009};                       /* MSR CPSR_f, r1 e MRS r0, CPSR */
static const Seg XS1[] = {{0x00200000, 0, 3, XW1}};
static const Op XI1[] = {{OP_R, 1, 0x50000000u}};
static const Op XE1[] = {{OP_C, 0xF0000000u, 0x50000000u}};
static const uint32_t XW2[] = {0xEE100F10, 0xEF000009};                                   /* MRC p15, 0, r0, c0, c0, 0: o ID principal */
static const Seg XS2[] = {{0x00200000, 0, 2, XW2}};
static const Op XI2[] = {{OP_R, 0, 0xFFFFFFFFu}};
static const Op XE2[] = {{OP_R, 0, 0x410FB024u}};
static const uint32_t XW3[] = {0xEE100FB0, 0xEF000009};                                   /* MRC p15, 0, r0, c0, c0, 5: o MPIDR */
static const Seg XS3[] = {{0x00200000, 0, 2, XW3}};
static const Op XE3[] = {{OP_R, 0, 0}};
/* SETEND BE liga a flag E do cpsr (bit 9) e SETEND LE a desliga. LIMITAÇÃO CONHECIDA: o motor não consulta a flag, então as leituras e escritas de dados continuam little-endian
 * (na arquitetura o LDR depois de SETEND BE devolveria os bytes trocados); nenhum jogo de 3DS usa dados em big-endian */
static const uint32_t XW4[] = {0xF1010200, 0xE10F2000, 0xF1010000, 0xE10F3000, 0xEF000009}; /* SETEND BE, MRS r2, CPSR, SETEND LE, MRS r3, CPSR */
static const Seg XS4[] = {{0x00200000, 0, 5, XW4}};
static const Op XE4[] = {{OP_R, 2, 0x200}, {OP_R, 3, 0}};
static const uint32_t XW5[] = {0xE12FFF21, 0xE3A02001, 0xE1A00000, 0xE1A00000, 0xE3A03007, 0xEF000009}; /* BXJ r1 (sem Jazelle vale como BX): pula o MOV r2 e cai no MOV r3 */
static const Seg XS5[] = {{0x00200000, 0, 6, XW5}};
static const Op XI5[] = {{OP_R, 1, 0x00200010u}};
static const Op XE5[] = {{OP_R, 2, 0}, {OP_R, 3, 7}};
static const uint32_t XW6[] = {0xEE070F90, 0xE3A02005, 0xEF000009};                       /* MCR p15, 0, r0, c7, c0, 4 (esperar interrupção) não trava nem falha */
static const Seg XS6[] = {{0x00200000, 0, 3, XW6}};
static const Op XE6[] = {{OP_R, 2, 5}};
static const Case XCASES[] = {
  {"MRS lê o cpsr inteiro", 1, XS0, 0x00200000, 1, 1, XI0, XE0},
  {"MSR CPSR_f escreve só as flags", 1, XS1, 0x00200000, 1, 1, XI1, XE1},
  {"MRC do ID principal do ARM11", 1, XS2, 0x00200000, 1, 1, XI2, XE2},
  {"MRC do MPIDR", 1, XS3, 0x00200000, 0, 1, NULL, XE3},
  {"SETEND BE liga a flag E e SETEND LE desliga", 1, XS4, 0x00200000, 0, 2, NULL, XE4},
  {"BXJ vale como BX", 1, XS5, 0x00200000, 1, 2, XI5, XE5},
  {"MCR de espera de interrupção segue adiante", 1, XS6, 0x00200000, 0, 1, NULL, XE6},
};

static void test_programs(void) {
  int bench = -1;
  for (int i = 0; i < NCASES; i++) {
    if (!strcmp(CASES[i].name, "bench_loop")) { bench = i; continue; }
    run_one(&CASES[i]);
  }
  for (size_t i = 0; i < sizeof XCASES / sizeof XCASES[0]; i++) run_one(&XCASES[i]);
  printf("  %d programas de CPU e de kernel\n", NCASES - (bench >= 0) + (int)(sizeof XCASES / sizeof XCASES[0]));
  if (bench >= 0) { /* G1: desempenho do interpretador num laço de carga, soma e gravação */
    N3DS *n = &g_n;
    Thread *t = NULL;
    setup_case(n, &CASES[bench], &t);
    clock_t t0 = clock();
    for (int it = 0; it < 300 && !n->exited; it++) kernel_run(n, 1000000);
    double sec = (double)(clock() - t0) / CLOCKS_PER_SEC;
    double mips = sec > 0 ? (double)t->cpu.instr / sec / 1e6 : 0;
    printf("  G1: %llu instruções em %.3f s = %.0f milhões de instruções por segundo (o quadro do 3DS tem %u ciclos)\n", (unsigned long long)t->cpu.instr, sec, mips, FRAME_CYCLES);
    CHECK(t->cpu.r[0] == 0 && t->state == TS_DEAD, "benchmark terminou");
#if defined(__SANITIZE_THREAD__)
    (void)mips; /* o ThreadSanitizer deixa o interpretador de 5 a 15 vezes mais lento: o limite de desempenho não vale nesse modo */
#else
    CHECK(mips > 30, "interpretador muito lento: %.0f MIPS (esperado > 30)", mips);
#endif
    n3ds_free(n);
  }
}

/* ---------------------------------------------------------------- o executor rápido contra o interpretador simples */
static uint32_t g_seq = 0x2545F491u;
static uint32_t rnd(void) { g_seq ^= g_seq << 13; g_seq ^= g_seq >> 17; g_seq ^= g_seq << 5; return g_seq; }
static uint32_t rnd_n(uint32_t n) { return (rnd() >> 7) % n; }

enum { XC = 0x00200000, XD = 0x00300000, XCODE = 2 * PAGE_SIZE, XDATA = 3 * PAGE_SIZE }; /* duas páginas de código (com escrita, como as de um CRO) e três de dados */

/* Uma instrução sorteada. Os registradores 8 a 11 costumam apontar para os dados (ou para o código), e são os preferidos como base. Ficam de fora o SVC (precisa do kernel) e o PC como
 * destino das instruções em que ele é imprevisível na arquitetura. */
static uint32_t rnd_insn(void) {
  static const uint32_t COND[8] = {14, 14, 14, 14, 14, 14, 14, 99};
  uint32_t cc = COND[rnd_n(8)], i, base = 8 + rnd_n(4), r = rnd();
  if (cc == 99) cc = rnd_n(14);
  cc <<= 28;
  switch (rnd_n(21)) {
  case 0: case 1: i = 0x02000000 | (r & 0x01FFFFFF); if ((i & 0x01900000) == 0x01000000) i |= 0x00100000; return cc | i;                       /* dados, imediato */
  case 2: case 3: i = r & 0x01FFFFEF; if ((i & 0x01900000) == 0x01000000) i |= 0x00100000; return cc | i;                                       /* deslocamento imediato */
  case 4: i = (r & 0x01FFFF7F) | 0x10; if ((i & 0x01900000) == 0x01000000) i |= 0x00100000; if ((i & 0xF000) == 0xF000) i ^= 0x1000; return cc | i; /* por registrador */
  case 5: i = 0x04000000 | (r & 0x01F0F0FF) | (base << 16); if (rnd_n(4) == 0) i = (i & ~0x00200000u) | 0x010F0000; if (rnd_n(8)) i &= ~0xF000u | (rnd_n(15) << 12); return cc | i; /* LDR, STR */
  case 6: i = 0x06000000 | (r & 0x01F0F06F) | (base << 16) | (rnd_n(4) << 7); if (rnd_n(8)) i &= ~0xF000u | (rnd_n(15) << 12); return cc | i;   /* com registrador */
  case 7: i = 0x00000090 | (r & 0x01F00F6F) | (base << 16) | (rnd_n(15) << 12); if (!(i & 0x60)) i |= 0x20; return cc | i;                      /* meia palavra e dupla */
  case 8: case 9: i = 0x08000000 | (r & 0x01F0FFFF) | (base << 16); if (rnd_n(2)) i &= ~0xFF00u; if (rnd_n(6)) i &= ~0x8000u; return cc | i;    /* LDM, STM */
  case 10: return cc | 0x0A000000 | (rnd_n(3) ? 0 : 0x01000000) | ((rnd_n(40) - (rnd_n(4) ? 2u : 30u)) & 0xFFFFFF);                              /* B, BL para perto */
  case 11: return cc | (r & 0x00F00F0F) | 0x90 | (rnd_n(15) << 12) | (rnd_n(15) << 16);                                                    /* multiplicações (e as indefinidas da faixa) */
  case 12: return cc | 0x06000F10 | (rnd_n(8) << 20) | (rnd_n(8) << 5) | (r & 0x000F000F) | (rnd_n(15) << 12);                                   /* SIMD paralelo */
  case 13: { static const uint32_t M[14] = {0x06800FB0, 0x06800010, 0x06800050, 0x06800070, 0x06A00070, 0x06B00070, 0x06C00070, 0x06E00070, 0x06F00070, 0x06B00F30, 0x06B00FB0, 0x06F00FB0, 0x06A00010, 0x06E00010};
    return cc | M[rnd_n(14)] | (r & 0x000F0F8F & (rnd_n(2) ? ~0u : ~0xF80u)) | (rnd_n(15) << 12); }                                             /* SEL, PKH, extensões, REV, saturação */
  case 14: { static const uint32_t M[8] = {0x01900F9F, 0x01800F90, 0x01900F9F, 0x01800F90, 0x0E1D0F70, 0x0320F000, 0x016F0F10, 0x010F0000};
    uint32_t k = rnd_n(8); i = M[k] | (rnd_n(15) << 12); if (k < 4) i |= base << 16; if (k == 1 || k == 3 || k == 6) i |= rnd_n(15); return cc | (k == 5 ? M[5] : i); } /* LDREX, STREX, TLS, NOP, CLZ, MRS */
  case 15: { static const uint32_t M[4] = {0x028F0000, 0x024F0000, 0x051F0000, 0x059F0000}; return cc | M[rnd_n(4)] | (rnd_n(rnd_n(6) ? 15 : 16) << 12) | (rnd_n(2) ? rnd_n(64) * 4 : r & 0xFFF); } /* ADR e literais */
  case 16: return cc | 0x0E000A00 | (r & 0x00FFF0EF);                                                                                            /* VFP: contas em precisão simples, de um operando e imediato */
  case 17: { static const uint32_t FNS[8] = {0, 1, 4, 5, 4, 5, 8, 13}; return cc | 0x0EB00A40 | (FNS[rnd_n(8)] << 16) | (r & 0x0040F0AF); }       /* ...VMOV, VABS, VNEG, VSQRT, comparações e conversões */
  case 18: return rnd_n(3) ? cc | 0x0E000A10 | (r & 0x001F0080) | (rnd_n(rnd_n(6) ? 15 : 16) << 12) : rnd_n(8) ? cc | 0x0EF1FA10 : cc | 0x0EE10A10 | (rnd_n(8) << 12); /* ...de e para o núcleo, VMRS e VMSR */
  case 19: return rnd_n(2) ? cc | 0x0D000A00 | (r & 0x00D0F100) | (rnd_n(8) ? base << 16 : 0xF0000) | (rnd_n(4) ? r & 15 : r & 255)              /* ...VLDR e VSTR */
                           : cc | 0x0C000A00 | (r & 0x01B0F100 & (rnd_n(4) ? ~0xC000u : ~0u)) | (rnd_n(4) ? 0 : r & 0x00400000) | (base << 16) | rnd_n(rnd_n(4) ? 17 : 36); /* ...VLDM e VSTM */
  default: return rnd_n(3) ? cc | 0x012FFF10 | (rnd_n(2) << 5) | (12 + rnd_n(3)) : rnd_n(2) ? 0xF57FF01Fu : cc | 0x0E000A00 | (r & 0x00FF01EF & ~0x00100010u) | 0x00300000; /* BX, BLX, CLREX, VFP */
  }
}

static bool fast_same(const Cpu *a, const Cpu *b) {
  return !memcmp(a->r, b->r, sizeof a->r) && a->cpsr == b->cpsr && !memcmp(&a->vfp, &b->vfp, sizeof a->vfp) && a->fpscr == b->fpscr && a->excl_valid == b->excl_valid && (!a->excl_valid || a->excl_addr == b->excl_addr)
      && a->fault == b->fault && (!a->fault || (a->fault_addr == b->fault_addr && a->fault_pc == b->fault_pc)) && (a->budget > 0 ? a->budget : 0) == (b->budget > 0 ? b->budget : 0) && a->budget == b->budget;
}

/* o caminho direto das contas em precisão simples contra o geral: com LEN = 2 e o destino no banco 0 a operação continua escalar, mas sai do caminho direto */
void vfp_exec(Cpu *c, uint32_t insn);
static uint32_t rnd_float(void) {
  uint32_t r = rnd();
  switch (rnd_n(12)) {
  case 0: return r & 0x807FFFFF;                         /* subnormal */
  case 1: return r & 0x80000000;                         /* zero */
  case 2: return (r & 0x80000000) | 0x7F800000;          /* infinito */
  case 3: return r | 0x7F800000;                         /* NaN (ou infinito) */
  case 4: return (r & 0x80FFFFFF) | (rnd_n(3) << 23);    /* perto do menor normal */
  case 5: return (r & 0x807FFFFF) | ((0x3F - 8 + rnd_n(16)) << 23); /* o produto de dois destes é subnormal ou quase */
  case 6: return (r & 0x807FFFFF) | ((0xF0 + rnd_n(15)) << 23);     /* transborda */
  default: return (r & 0x80FFFFFF) + 0x3E800000;
  }
}
static void test_vfp_fast(void) {
  static const uint32_t OP[9] = {0x0E000A00, 0x0E000A40, 0x0E100A00, 0x0E100A40, 0x0E200A00, 0x0E200A40, 0x0E300A00, 0x0E300A40, 0x0E800A00};
  int bad = 0, nans = 0, subs = 0;
  for (int it = 0; it < 400000 && bad < 5; it++) {
    Cpu a, b;
    memset(&a, 0, sizeof a);
    for (int k = 0; k < 32; k++) a.vfp.s[k] = rnd_float();
    a.fpscr = (rnd() & 0xF0000000u) | (rnd_n(2) << 25) | (rnd_n(2) << 24);
    uint32_t d = rnd_n(8), sn = rnd_n(32), sm = rnd_n(32), insn = 0xE0000000u | OP[it % 9] | (d >> 1) << 12 | (d & 1) << 22 | (sn >> 1) << 16 | (sn & 1) << 7 | sm >> 1 | (sm & 1) << 5;
    b = a;
    b.fpscr |= 1u << 16;
    vfp_exec(&a, insn); vfp_exec(&b, insn);
    b.fpscr &= ~(1u << 16);
    nans += (a.vfp.s[d] & 0x7FFFFFFF) > 0x7F800000; subs += (a.vfp.s[d] & 0x7F800000) == 0 && (a.vfp.s[d] & 0x7FFFFFFF);
    if (memcmp(&a, &b, sizeof a)) { bad++; CHECK(0, "vfp: %08X com fpscr %08X: s%u = %08X, pelo caminho geral %08X", insn, a.fpscr, d, a.vfp.s[d], b.vfp.s[d]); }
  }
  CHECK(!bad && nans > 1000 && subs > 1000, "vfp: o caminho direto dá o mesmo que o geral em 400 mil contas (%d NaN e %d subnormais)", nans, subs);
  Cpu c;
  memset(&c, 0, sizeof c); /* 1 + 2^-24 fica em 1 no arredondamento padrão e sobe com RMode = mais infinito: o modo pedido não pode ser ignorado */
  c.vfp.s[1] = 0x3F800000; c.vfp.s[2] = 0x33800000;
  vfp_exec(&c, 0xEE300A81);
  CHECK(c.vfp.s[0] == 0x3F800000, "vfp: 1 + 2^-24 para o mais próximo (%08X)", c.vfp.s[0]);
  c.fpscr = 1u << 22;
  vfp_exec(&c, 0xEE300A81);
  CHECK(c.vfp.s[0] == 0x3F800001, "vfp: ...e para cima (%08X)", c.vfp.s[0]);
  memset(&c, 0, sizeof c); /* vetorial: s8 e s9 recebem s16 + s24 e s17 + s25 */
  c.fpscr = 1u << 16;
  c.vfp.s[16] = 0x3F800000; c.vfp.s[17] = 0x40000000; c.vfp.s[24] = 0x3F800000; c.vfp.s[25] = 0x3F800000;
  vfp_exec(&c, 0xEE384A0C);
  CHECK(c.vfp.s[8] == 0x40000000 && c.vfp.s[9] == 0x40400000, "vfp: o modo vetorial segue pelo caminho geral (%08X %08X)", c.vfp.s[8], c.vfp.s[9]);
}

static void test_arm_fast(void) {
  N3DS *n = &g_n;
  CHECK(n3ds_init(n), "init");
  if (getenv("TEST_SEED")) g_seq = (uint32_t)strtoul(getenv("TEST_SEED"), NULL, 0) | 1;
  uint8_t *code = n->fcram + 0x100000, *data = n->fcram + 0x200000;
  static uint32_t code0[XCODE / 4], data0[XDATA / 4];
  static uint8_t code1[XCODE], data1[XDATA];
  mem_map(n, XC, code, XCODE, PERM_R | PERM_W | PERM_X);
  static const int ORD[3] = {2, 1, 0}; /* as páginas de dados fora de ordem no host: um acesso que cruza a página e segue em linha reta pega a memória errada */
  for (int k = 0; k < 3; k++) mem_map(n, XD + k * PAGE_SIZE, data + ORD[k] * PAGE_SIZE, PAGE_SIZE, PERM_R | PERM_W);
  Cpu ini, a, b;
  int bad = 0, faults = 0, fora = 0;
  long total = 0;
  for (int i = 0; i < XDATA / 4; i++) data0[i] = rnd();
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
  const int rounds = 30000;
#else
  const int rounds = 300000;
#endif
  for (int k = 0; k < XCODE / 4; k++) code0[k] = rnd_insn();
  for (int it = 0; it < rounds && bad < 5; it++) {
    uint32_t at = rnd_n(8) ? rnd_n(1000) : 1010 + rnd_n(14); /* de vez em quando no fim da página: a passagem de uma para a outra */
    for (int k = 0; k < 14; k++) code0[at + k] = rnd_insn();
    memcpy(data, data0, XDATA);
    sys_write(n, XC, code0, PAGE_SIZE); sys_write(n, XC + PAGE_SIZE, code0 + PAGE_SIZE / 4, PAGE_SIZE);
    cpu_reset(&ini, n);
    for (int k = 0; k < 15; k++) ini.r[k] = rnd_n(4) ? rnd() : rnd_n(3) ? rnd_n(40) : 0x80000000u - rnd_n(2);
    for (int k = 8; k < 12; k++) ini.r[k] = rnd_n(12) ? XD + (rnd_n(4) ? 0x400 + rnd_n(0x400) * 4 : rnd_n(2) ? PAGE_SIZE - 16 + rnd_n(32) : rnd_n(XDATA)) : XC + 4 * (at + rnd_n(16)); /* os dados; às vezes o próprio código */
    if (rnd_n(4) == 0) ini.r[rnd_n(8)] = 4 * rnd_n(64);
    for (int k = 12; k < 15; k++) ini.r[k] = XC + (rnd_n(2) ? 4 * (at + rnd_n(16)) : 4 * rnd_n(XCODE / 4));
    ini.r[15] = XC + 4 * at;
    ini.cpsr = 0x10 | (rnd() & 0xF80F0000u);
    ini.tls = 0x1FF82000;
    const bool raros = rnd_n(3) == 0; /* subnormais, infinitos e NaN */
    for (int k = 0; k < 32; k++) ini.vfp.s[k] = raros ? rnd_float() : 0x3F800000u + (rnd() & 0x00FFFFFF);
    if (rnd_n(4) == 0) ini.fpscr = rnd() & 0xF3F79F9Fu & (rnd_n(2) ? ~0u : ~0x00F70000u); /* arredondamento, modo vetorial, DN e FZ */
    ini.excl_valid = rnd_n(2); ini.excl_addr = ini.r[8 + rnd_n(4)];
    int64_t cycles = 1 + rnd_n(24);
    a = b = ini;
    cpu_run_simples(&a, cycles);
    memcpy(code1, code, XCODE); memcpy(data1, data, XDATA);
    memcpy(data, data0, XDATA);
    if (rnd_n(2)) { sys_write(n, XC, code0, PAGE_SIZE); sys_write(n, XC + PAGE_SIZE, code0 + PAGE_SIZE / 4, PAGE_SIZE); }
    else for (int k = 0; k < XCODE / 4; k++) if (((uint32_t *)code)[k] != code0[k]) mem_wr32(&ini, XC + 4 * k, code0[k]);
    cpu_run(&b, cycles);
    total += cycles;
    faults += a.fault != 0;
    if (!fast_same(&a, &b) || memcmp(code1, code, XCODE) || memcmp(data1, data, XDATA)) {
      /* O código se sobrescreve às vezes, e a palavra gravada pode ser uma forma que a arquitetura deixa imprevisível (o PC como destino ou com escrita de volta): o PC fica desalinhado e
       * cada executor segue de um jeito. Só essas sequências ficam de fora: refaz uma instrução de cada vez para ver. */
      bool imprevisivel = false;
      for (int64_t cy = 1; cy <= cycles && !imprevisivel; cy++) {
        memcpy(data, data0, XDATA); sys_write(n, XC, code0, PAGE_SIZE); sys_write(n, XC + PAGE_SIZE, code0 + PAGE_SIZE / 4, PAGE_SIZE);
        Cpu p = ini;
        cpu_run_simples(&p, cy);
        imprevisivel = !(p.cpsr & 0x20) && (p.r[15] & 3);
      }
      if (imprevisivel) { fora++; continue; }
      bad++;
      CHECK(0, "executor rápido difere na sequência %d: pc %08X/%08X cpsr %08X/%08X ciclos %lld/%lld falha %d/%d em %08X/%08X, memória %d %d", it, a.r[15], b.r[15], a.cpsr, b.cpsr, (long long)a.budget, (long long)b.budget,
            a.fault, b.fault, a.fault_addr, b.fault_addr, memcmp(code1, code, XCODE) != 0, memcmp(data1, data, XDATA) != 0);
      for (int k = 0; k < 15; k++) if (a.r[k] != b.r[k]) printf("    r%d %08X/%08X (antes %08X)\n", k, a.r[k], b.r[k], ini.r[k]);
      printf("    código:"); for (int k = 0; k < 14; k++) printf(" %08X", code0[at + k]);
      printf("\n");
    }
  }
  CHECK(bad == 0, "executor rápido igual ao interpretador simples em %d sequências", rounds);
  CHECK(fora < rounds / 10000, "poucas sequências caem em forma imprevisível (%d)", fora);
  CHECK(faults > rounds / 50 && faults < rounds * 3 / 4, "as sequências sorteadas exercitam as falhas sem parar todas nelas (%d de %d)", faults, rounds);
  printf("  executor rápido: %d sequências sorteadas, %ld ciclos, %d com falha\n", rounds, total, faults);

  { /* a cópia decodificada acompanha o código: escrita da CPU, escrita do sistema, troca de mapa, troca de permissão */
    static const uint32_t P[3] = {0xE3A00001, 0xE3A01002, 0xEAFFFFFE}; /* MOV r0,#1; MOV r1,#2; B . */
    for (int modo = 0; modo < 4; modo++) {
      const uint32_t novo = 0xE3A00007; /* MOV r0,#7 */
      sys_write(n, XC, P, sizeof P);
      cpu_reset(&a, n); a.r[15] = XC; cpu_run(&a, 2);
      CHECK(a.r[0] == 1 && a.r[1] == 2 && a.r[15] == XC + 8, "código rodado uma vez (%u %u)", a.r[0], a.r[1]);
      if (modo == 0) mem_wr32(&a, XC, novo);
      else if (modo == 1) sys_write(n, XC, &novo, 4);
      else if (modo == 2) { memcpy(code + PAGE_SIZE, P, sizeof P); memcpy(code + PAGE_SIZE, &novo, 4); mem_map(n, XC, code + PAGE_SIZE, PAGE_SIZE, PERM_R | PERM_X); }
      else { mem_wr8(&a, XC, 7); mem_wr16(&a, XC + 4, 0x1003); }
      CHECK(!a.fault, "escrita em página de código com escrita não falha (modo %d)", modo);
      a.r[15] = XC; cpu_run(&a, 2);
      CHECK(a.r[0] == 7 && a.r[1] == (modo == 3 ? 3u : 2u), "o código novo é o que roda (modo %d: %u %u)", modo, a.r[0], a.r[1]);
      if (modo == 2) { mem_wr32(&a, XC, 0); CHECK(a.fault == FAULT_DATA, "página de código sem escrita continua sem escrita depois de rodar"); mem_map(n, XC, code, XCODE, PERM_R | PERM_W | PERM_X); }
    }
    cpu_reset(&a, n); a.r[15] = XC; cpu_run(&a, 2);
    a.r[0] = 5; a.r[1] = XC; a.r[2] = 0; a.r[3] = PAGE_SIZE; a.r[0] = 6; a.r[4] = PERM_R; kernel_svc(&a, 0x01); /* ControlMemory PROTECT: só leitura */
    cpu_reset(&a, n); a.r[15] = XC; cpu_run(&a, 2);
    CHECK(a.fault == FAULT_PREFETCH && a.fault_pc == XC, "página que perdeu a execução não roda mais (falha %d)", a.fault);
    sys_write(n, XC + PAGE_SIZE, P, sizeof P);
    cpu_reset(&a, n); a.r[15] = XC + PAGE_SIZE; cpu_run(&a, 2);
    CHECK(!a.fault && a.r[1] == 2, "a segunda página, que ainda pode executar, roda");
    mem_unmap(n, XC, XCODE);
    cpu_reset(&a, n); a.r[15] = XC + PAGE_SIZE; cpu_run(&a, 2);
    CHECK(a.fault == FAULT_PREFETCH, "página desmapeada não roda mais");
  }
  n3ds_free(n);
}

/* ---------------------------------------------------------------- memória */
static void test_memory(void) {
  N3DS *n = &g_n;
  CHECK(n3ds_init(n), "init");
  long a = fcram_alloc_run(n, 4), b = fcram_alloc_run(n, 4);
  CHECK(a == 0 && b == 4, "alocação em primeira posição livre: %ld %ld", a, b);
  fcram_free_run(n, (uint32_t)a, 4);
  CHECK(fcram_alloc_run(n, 2) == 0 && fcram_alloc_run(n, 4) == 8, "reaproveita o buraco liberado e pula o que não cabe");
  CHECK(fcram_alloc_run(n, 0x7FFFFFFF) < 0, "pedido grande demais falha");
  long z = fcram_alloc_run(n, 1);
  memset(n->fcram + (size_t)z * PAGE_SIZE, 0xAA, PAGE_SIZE);
  fcram_free_run(n, (uint32_t)z, 1);
  long z2 = fcram_alloc_run(n, 1);
  CHECK(z2 == z && n->fcram[(size_t)z * PAGE_SIZE] == 0 && n->fcram[(size_t)z * PAGE_SIZE + PAGE_SIZE - 1] == 0, "página reaproveitada volta zerada");
  uint8_t *host = n->fcram + 0x100000;
  mem_map(n, 0x00400000, host, 2 * PAGE_SIZE, PERM_R | PERM_W);
  mem_map(n, 0x00402000, host + 0x2000, PAGE_SIZE, PERM_R);
  Cpu c;
  cpu_reset(&c, n);
  mem_wr32(&c, 0x00400FFE, 0xAABBCCDD); /* cruza a página */
  CHECK(!c.fault && mem_rd32(&c, 0x00400FFE) == 0xAABBCCDD && host[0xFFE] == 0xDD && host[0x1001] == 0xAA, "acesso que cruza a página");
  mem_wr32(&c, 0x00402000, 1);
  CHECK(c.fault == FAULT_DATA && c.fault_addr == 0x00402000, "escrita em página só de leitura falha");
  cpu_reset(&c, n);
  (void)mem_rd32(&c, 0x00500000);
  CHECK(c.fault == FAULT_DATA, "leitura de página não mapeada falha");
  cpu_reset(&c, n);
  host[0x1FFE] = 0x77;
  mem_wr32(&c, 0x00401FFE, 1); /* cruza da página RW para a página só de leitura: falha e não grava nada */
  CHECK(c.fault == FAULT_DATA && host[0x1FFE] == 0x77, "escrita que cruza para uma página só de leitura falha sem gravar");
  cpu_reset(&c, n);
  mem_wr16(&c, 0x00400FFF, 0x1234);
  CHECK(!c.fault && host[0xFFF] == 0x34 && host[0x1000] == 0x12, "escrita de meia palavra que cruza duas páginas RW");
  mem_unmap(n, 0x00400000, PAGE_SIZE);
  CHECK(!mem_is_mapped(n, 0x00400000) && mem_is_mapped(n, 0x00401000), "unmap de uma página");
  uint8_t tmp[8];
  CHECK(!sys_read(n, 0x003FFFFC, tmp, 8) && sys_write(n, 0x00401000, "abcdefgh", 8) && sys_read(n, 0x00401000, tmp, 8) && !memcmp(tmp, "abcdefgh", 8), "sys_read/sys_write");
  n3ds_free(n);
}

/* ---------------------------------------------------------------- compressão do .code */
static uint32_t lcg_state = 12345;
static uint32_t lcg(void) { lcg_state = lcg_state * 1664525u + 1013904223u; return lcg_state >> 8; }

static uint32_t lz_encode(const uint8_t *plain, uint32_t plen, uint32_t prefix, uint8_t *out) {
  uint8_t *tmp = malloc(plen * 2 + 64);
  uint32_t tn = 0;
  int64_t q = (int64_t)plen - 1;
  while (q >= (int64_t)prefix) {
    uint8_t ctl = 0, items[24];
    int ni = 0;
    for (int b = 0; b < 8 && q >= (int64_t)prefix; b++) {
      int best_len = 0, best_dist = 0;
      for (int dist = 3; dist <= 4098; dist++) {
        int len = 0;
        while (len < 18 && q - len >= (int64_t)prefix && (uint64_t)(q - len + dist) < plen && plain[q - len] == plain[q - len + dist]) len++;
        if (len > best_len) { best_len = len; best_dist = dist; }
      }
      if (best_len >= 3) {
        ctl |= (uint8_t)(0x80 >> b);
        uint32_t seg = ((uint32_t)(best_len - 3) << 12) | (uint32_t)(best_dist - 3);
        items[ni++] = (uint8_t)(seg >> 8); /* na ordem em que o descompressor lê: byte alto primeiro */
        items[ni++] = (uint8_t)seg;
        q -= best_len;
      } else { items[ni++] = plain[q]; q--; }
    }
    tmp[tn++] = ctl;
    for (int i = 0; i < ni; i++) tmp[tn++] = items[i];
  }
  memcpy(out, plain, prefix);
  for (uint32_t i = 0; i < tn; i++) out[prefix + i] = tmp[tn - 1 - i]; /* a ordem na memória é a inversa da de leitura */
  uint32_t n = prefix + tn + 8, clen = tn + 8, extra = plen - n;
  uint32_t tb = (8u << 24) | clen;
  memcpy(out + n - 8, &tb, 4);
  memcpy(out + n - 4, &extra, 4);
  free(tmp);
  return n;
}

static void test_lz(void) {
  enum { PLEN = 30000, PREFIX = 100 };
  static uint8_t plain[PLEN], comp[PLEN * 2];
  for (int i = 0; i < PREFIX; i++) plain[i] = (uint8_t)i;
  uint32_t p = PREFIX;
  while (p < PLEN) { /* texto com repetições de vários tamanhos e distâncias, e trechos aleatórios */
    uint32_t kind = lcg() % 4, len = 3 + lcg() % 40;
    if (kind == 0 && p > 300) { uint32_t from = p - 3 - lcg() % 280; for (uint32_t i = 0; i < len && p < PLEN; i++) plain[p++] = plain[from + i]; }
    else if (kind == 1) { uint8_t v = (uint8_t)lcg(); for (uint32_t i = 0; i < len && p < PLEN; i++) plain[p++] = v; }
    else for (uint32_t i = 0; i < len && p < PLEN; i++) plain[p++] = (uint8_t)lcg();
  }
  uint32_t n = lz_encode(plain, PLEN, PREFIX, comp);
  CHECK(n < PLEN, "o codificador de teste comprime (%u de %u bytes)", n, (unsigned)PLEN);
  uint8_t *out = NULL;
  uint32_t outn = 0;
  CHECK(lz_backward_decompress(comp, n, &out, &outn) && outn == PLEN && !memcmp(out, plain, PLEN), "descompressão devolve o original");
  free(out);
  out = NULL;
  uint8_t bad[16] = {1, 2, 3, 4, 5, 6, 7, 8, 1, 0, 0, 5, 0, 0, 0, 0}; /* tamanho do cabeçalho 5 (< 8) */
  CHECK(!lz_backward_decompress(bad, sizeof bad, &out, &outn), "cabeçalho de tamanho inválido é recusado");
  /* cabeçalho de 5 bytes com o tamanho comprimido coerente: só a regra do cabeçalho mínimo (8) o recusa */
  uint8_t hdr5[16] = {1, 2, 3, 4, 5, 6, 7, 8, 0x0C, 0, 0, 5, 0, 0, 0, 0};
  CHECK(!lz_backward_decompress(hdr5, sizeof hdr5, &out, &outn), "cabeçalho menor que 8 é recusado mesmo com o resto coerente");
  uint32_t tb = (8u << 24) | 0xFFFFFF;
  memcpy(bad + 8, &tb, 4);
  CHECK(!lz_backward_decompress(bad, sizeof bad, &out, &outn), "tamanho comprimido maior que o arquivo é recusado");
  CHECK(!lz_backward_decompress(bad, 4, &out, &outn), "arquivo menor que o rodapé é recusado");
  /* uma referência que aponta para fora do que já foi escrito */
  uint8_t evil[32] = {0};
  tb = (8u << 24) | 12u;
  memcpy(evil + 24, &tb, 4);
  evil[23] = 0x80; /* o descompressor lê de trás para frente: o controle é o último byte antes do rodapé, e o primeiro item é uma referência */
  evil[21] = 0xFF; evil[22] = 0xFF;
  CHECK(!lz_backward_decompress(evil, 32, &out, &outn), "referência inválida é recusada");
}

/* ---------------------------------------------------------------- contêiner sintético */
static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }
static void put64(uint8_t *p, uint64_t v) { memcpy(p, &v, 8); }
static void put_name(uint8_t *p, const char *s) { for (int i = 0; s[i]; i++) { p[2 * i] = (uint8_t)s[i]; p[2 * i + 1] = 0; } }

enum { IMG_SIZE = 0x40000, NCCH_AT = 0x4000 };

static uint8_t *build_image(void) {
  uint8_t *b = calloc(1, IMG_SIZE), *c = b + NCCH_AT;
  memcpy(b + 0x100, "NCSD", 4);
  put32(b + 0x104, IMG_SIZE / 0x200);
  put32(b + 0x120, NCCH_AT / 0x200);
  put32(b + 0x124, (IMG_SIZE - NCCH_AT) / 0x200);
  memcpy(c + 0x100, "NCCH", 4);
  put64(c + 0x118, 0x0004000000ABCDEFull);
  memcpy(c + 0x150, "CTR-P-TEST", 10);
  put32(c + 0x180, 0x400);
  c[0x188 + 7] = 4; /* sem criptografia */
  put32(c + 0x1A0, 0xA00 / 0x200); put32(c + 0x1A4, 0x3200 / 0x200);
  put32(c + 0x1B0, 0x4000 / 0x200); put32(c + 0x1B4, 0x4000 / 0x200);
  uint8_t *e = c + 0x200; /* ExHeader */
  memcpy(e, "TESTAPP", 7);
  put32(e + 0x10, 0x00100000); put32(e + 0x14, 1); put32(e + 0x18, 0x100);
  put32(e + 0x1C, 0x4000);
  put32(e + 0x20, 0x00101000); put32(e + 0x24, 1); put32(e + 0x28, 0x10);
  put32(e + 0x30, 0x00102000); put32(e + 0x34, 1); put32(e + 0x38, 0x100);
  put32(e + 0x3C, 0x1000);
  put64(e + 0x1C0, 0x20000);
  put64(e + 0x200, 0x0004000000ABCDEFull); /* o ID do programa, igual ao do NCCH */
  e[0x20E] = 0; e[0x20F] = 0x30;
  e[0x370] = 0x32; e[0x371] = 0x02; e[0x373] = 0xFC; /* descritor do kernel: versão mínima 2.50 */
  memcpy(e + 0x250, "srv:", 4); memcpy(e + 0x258, "APT:U", 5); memcpy(e + 0x260, "gsp::Gpu", 8);
  uint8_t *x = c + 0xA00; /* ExeFS: cabeçalho e o .code de 3 páginas */
  memcpy(x, ".code", 5); put32(x + 8, 0); put32(x + 12, 0x3000);
  uint8_t *code = x + 0x200;
  put32(code + 0x00, 0xE3A0002A); /* mov r0, #42 */
  put32(code + 0x04, 0xE59F100C); /* ldr r1, [pc, #12] */
  put32(code + 0x08, 0xE5912000); /* ldr r2, [r1] */
  put32(code + 0x0C, 0xE59F3008); /* ldr r3, [pc, #8] */
  put32(code + 0x10, 0xE5D33000); /* ldrb r3, [r3] */
  put32(code + 0x14, 0xEF000009); /* svc 9 */
  put32(code + 0x18, 0x00102000); put32(code + 0x1C, 0x00101000);
  memcpy(code + 0x1000, "hi", 2);
  put32(code + 0x2000, 0x12345678);
  uint8_t *r = c + 0x4000; /* RomFS: IVFC com o nível 3 em +0x1000 */
  memcpy(r, "IVFC", 4); put32(r + 4, 0x10000); put32(r + 8, 0x20); put32(r + 0x4C, 12);
  uint8_t *l3 = r + 0x1000;
  put32(l3 + 0x00, 0x28);
  put32(l3 + 0x04, 0x28); put32(l3 + 0x08, 4);       /* tabela de hash de pastas */
  put32(l3 + 0x0C, 0x30); put32(l3 + 0x10, 0x38);    /* metadados de pastas */
  put32(l3 + 0x14, 0x68); put32(l3 + 0x18, 4);       /* tabela de hash de arquivos */
  put32(l3 + 0x1C, 0x6C); put32(l3 + 0x20, 0x60);    /* metadados de arquivos */
  put32(l3 + 0x24, 0x100);                           /* dados */
  put32(l3 + 0x28, 0xFFFFFFFFu); put32(l3 + 0x68, 0xFFFFFFFFu);
  uint8_t *dm = l3 + 0x30; /* pasta raiz e "dir" */
  put32(dm + 0, 0); put32(dm + 4, 0xFFFFFFFFu); put32(dm + 8, 0x18); put32(dm + 12, 0); put32(dm + 16, 0xFFFFFFFFu); put32(dm + 20, 0);
  put32(dm + 0x18, 0); put32(dm + 0x1C, 0xFFFFFFFFu); put32(dm + 0x20, 0xFFFFFFFFu); put32(dm + 0x24, 0x34); put32(dm + 0x28, 0xFFFFFFFFu); put32(dm + 0x2C, 6);
  put_name(dm + 0x30, "dir");
  uint8_t *fm = l3 + 0x6C; /* hello.txt e dir/a.bin */
  put32(fm + 0, 0); put32(fm + 4, 0xFFFFFFFFu); put64(fm + 8, 0); put64(fm + 16, 5); put32(fm + 24, 0xFFFFFFFFu); put32(fm + 28, 18);
  put_name(fm + 32, "hello.txt");
  put32(fm + 0x34, 0x18); put32(fm + 0x38, 0xFFFFFFFFu); put64(fm + 0x3C, 0x10); put64(fm + 0x44, 4); put32(fm + 0x4C, 0xFFFFFFFFu); put32(fm + 0x50, 10);
  put_name(fm + 0x54, "a.bin");
  memcpy(l3 + 0x100, "HELLO", 5);
  memcpy(l3 + 0x110, "ABCD", 4);
  return b;
}

static void write_file(const char *path, const uint8_t *d, size_t n) { FILE *f = fopen(path, "wb"); if (f) { fwrite(d, 1, n, f); fclose(f); } }

static void test_container(void) {
  uint8_t *img = build_image();
  const char *path = "synth3ds.tmp";
  write_file(path, img, IMG_SIZE);
  N3DS *n = &g_n;
  char err[200];
  CHECK(n3ds_init(n), "init");
  CHECK(ncch_parse(n, path, 0, 0, err, sizeof err), "parse do contêiner sintético: %s", err);
  Ncch *x = &n->ncch;
  CHECK(x->title_id == 0x0004000000ABCDEFull && !strcmp(x->product, "CTR-P-TEST") && !strcmp(x->app_name, "TESTAPP"), "título e código do produto");
  CHECK(!x->code_compressed && x->text.addr == 0x00100000 && x->text.pages == 1 && x->ro.addr == 0x00101000 && x->data.addr == 0x00102000 && x->bss_size == 0x1000 && x->stack_size == 0x4000, "segmentos do ExHeader");
  CHECK(x->kernel_version == 0x232 && n->linear_base == 0x30000000u, "a versão do kernel do ExHeader (2.50) manda a memória linear para 0x30000000");
  CHECK(x->main_prio == 0x30 && x->sys_mode == 0 && x->app_region_size == (64u << 20) && x->save_size == 0x20000, "prioridade, modo de memória e save");
  CHECK(x->nservices == 3 && !strcmp(x->services[0], "srv:") && !strcmp(x->services[1], "APT:U") && !strcmp(x->services[2], "gsp::Gpu"), "lista de serviços do ExHeader");
  RomfsEntry e;
  uint8_t buf[8] = {0};
  CHECK(romfs_lookup(n, "/hello.txt", &e) && !e.is_dir && e.size == 5 && romfs_read(n, &e, 0, buf, 5) && !memcmp(buf, "HELLO", 5), "RomFS: /hello.txt");
  CHECK(romfs_lookup(n, "/dir/a.bin", &e) && e.size == 4 && romfs_read(n, &e, 0, buf, 4) && !memcmp(buf, "ABCD", 4), "RomFS: /dir/a.bin");
  CHECK(romfs_lookup(n, "/dir", &e) && e.is_dir && romfs_lookup(n, "/", &e) && e.is_dir, "RomFS: pastas");
  CHECK(!romfs_lookup(n, "/nope", &e) && !romfs_lookup(n, "/dir/nope", &e) && !romfs_lookup(n, "/hello.txt/x", &e), "RomFS: caminhos que não existem");
  CHECK(!romfs_lookup(n, "/hel", &e) && !romfs_lookup(n, "/hello.txt2", &e) && !romfs_lookup(n, "/di", &e) && !romfs_lookup(n, "/dir/a", &e), "RomFS: um nome que só começa igual não é o arquivo");
  CHECK(!romfs_read(n, &e, 0, buf, 1) || e.is_dir == true, "RomFS: ler uma pasta falha");
  uint32_t bytes = 0;
  CHECK(romfs_count(n, &bytes) == 2 && bytes == 9, "RomFS: percorre a árvore (2 arquivos, 9 bytes)");
  CHECK(romfs_lookup(n, "/hello.txt", &e) && !romfs_read(n, &e, 3, buf, 3), "RomFS: leitura além do fim do arquivo é recusada");
  /* carrega e roda como processo */
  CHECK(ncch_load_process(n, err, sizeof err), "carregar o processo: %s", err);
  for (int it = 0; it < 10 && !n->exited; it++) kernel_run(n, 100000);
  Thread *t = &n->thread[0];
  CHECK(t->state == TS_DEAD && !n->warn[0], "o programa do ExeFS terminou: %s", n->warn);
  CHECK(t->cpu.r[0] == 42 && t->cpu.r[2] == 0x12345678 && t->cpu.r[3] == 'h' && t->cpu.r[13] == VA_STACK_TOP, "o programa leu o código, o RomFS-data e o ro do ExeFS (r0=%u r2=%08X r3=%02X)", t->cpu.r[0], t->cpu.r[2], t->cpu.r[3]);
  n3ds_free(n);

  /* recusas */
  /* sem a flag NoCrypto vale o conteúdo: legível, abre (há ferramentas que descriptografam e não ligam a flag); com o ExHeader, o ExeFS ou o RomFS cifrado, é recusada */
  img[NCCH_AT + 0x188 + 7] = 0;
  write_file(path, img, IMG_SIZE);
  n3ds_init(n);
  CHECK(ncch_parse(n, path, 0, 0, err, sizeof err) && romfs_lookup(n, "/hello.txt", &e) && e.size == 5, "imagem descriptografada sem a flag NoCrypto abre: %s", err);
  n3ds_free(n);
  static const struct { uint32_t at, n; const char *what; } CIF[] = {{0x200, 0x400, "ExHeader"}, {0xA00, 0x200, "ExeFS"}, {0x4000, 0x200, "RomFS"}};
  for (int k = 0; k < 3; k++) {
    for (uint32_t i = 0; i < CIF[k].n; i++) img[NCCH_AT + CIF[k].at + i] ^= (uint8_t)(0x5A + 7 * i);
    write_file(path, img, IMG_SIZE);
    n3ds_init(n);
    err[0] = 0;
    CHECK(!ncch_parse(n, path, 0, 0, err, sizeof err) && strstr(err, "criptografada"), "imagem com o %s criptografado é recusada com mensagem clara: %s", CIF[k].what, err);
    n3ds_free(n);
    for (uint32_t i = 0; i < CIF[k].n; i++) img[NCCH_AT + CIF[k].at + i] ^= (uint8_t)(0x5A + 7 * i);
  }
  img[NCCH_AT + 0x188 + 7] = 4;
  memcpy(img + 0x100, "XXXX", 4);
  memcpy(img + NCCH_AT + 0x100, "YYYY", 4);
  write_file(path, img, IMG_SIZE);
  n3ds_init(n);
  CHECK(!ncch_parse(n, path, 0, 0, err, sizeof err), "formato desconhecido é recusado: %s", err);
  n3ds_free(n);
  n3ds_init(n);
  CHECK(!ncch_parse(n, "nao-existe.3ds", 0, 0, err, sizeof err), "arquivo inexistente: %s", err);
  n3ds_free(n);
  write_file(path, img, 0x80);
  n3ds_init(n);
  CHECK(!ncch_parse(n, path, 0, 0, err, sizeof err), "arquivo menor que o cabeçalho: %s", err);
  n3ds_free(n);
  /* ROM dentro de outro arquivo (o que o .exe e o AppImage vão usar): deslocamento e tamanho */
  memcpy(img + 0x100, "NCSD", 4);
  memcpy(img + NCCH_AT + 0x100, "NCCH", 4);
  /* o deslocamento da unidade de mídia (flags[6]) vem da imagem: acima de 12 é recusado em vez de deslocar por 32 ou mais (indefinido em C) */
  img[0x188 + 6] = 0x20;
  write_file(path, img, IMG_SIZE);
  n3ds_init(n);
  CHECK(!ncch_parse(n, path, 0, 0, err, sizeof err) && strstr(err, "unidade de mídia"), "NCSD com unidade de mídia absurda é recusado: %s", err);
  n3ds_free(n);
  img[0x188 + 6] = 0;
  img[NCCH_AT + 0x188 + 6] = 0x20;
  write_file(path, img, IMG_SIZE);
  n3ds_init(n);
  CHECK(!ncch_parse(n, path, 0, 0, err, sizeof err) && strstr(err, "unidade de mídia"), "NCCH com unidade de mídia absurda é recusado: %s", err);
  n3ds_free(n);
  img[NCCH_AT + 0x188 + 6] = 0;
  uint8_t *wrapped = calloc(1, IMG_SIZE + 0x1234);
  memset(wrapped, 0xEE, 0x1234);
  memcpy(wrapped + 0x1234, img, IMG_SIZE);
  write_file(path, wrapped, IMG_SIZE + 0x1234);
  n3ds_init(n);
  CHECK(ncch_parse(n, path, 0x1234, IMG_SIZE, err, sizeof err) && n->ncch.title_id == 0x0004000000ABCDEFull, "ROM embutida em outro arquivo (deslocamento e tamanho): %s", err);
  n3ds_free(n);
  free(wrapped);
  free(img);
  remove(path);
}

static int serial_calls;
#ifdef PN_THREAD_TEST
static void serial_for(void (*fn)(void *, int), void *ctx, int count) { serial_calls = count; pthread_for(fn, ctx, count); }
#else
static void serial_for(void (*fn)(void *, int), void *ctx, int count) { serial_calls = count; for (int i = 0; i < count; i++) fn(ctx, i); }
#endif
/* um laço paralelo que roda os blocos em ordem INVERSA: se o resultado de um desenho não muda, os blocos (de vértices e de linhas) são independentes entre si */
static int rev_calls;
static void rev_for(void (*fn)(void *, int), void *ctx, int count) { rev_calls++; for (int i = count - 1; i >= 0; i--) fn(ctx, i); }
static uint32_t le32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint32_t sys_rd32_host(const uint8_t *p) { return le32(p); }

/* os campos de 32 bits das estruturas compartilhadas do DSP (endereço e tamanho dos buffers) têm as duas metades de 16 bits trocadas no hardware */
static void w32d(uint8_t *p, uint32_t v) { v = (v << 16) | (v >> 16); memcpy(p, &v, 4); }

/* ---------------------------------------------------------------- interpretador de shader do PICA */
static bool sh_eq(const float *a, const float *b) {
  for (int i = 0; i < 4; i++) {
    if (isnan(a[i]) || isnan(b[i])) return false;            /* NaN nunca é igual a nada (uma comparação com NaN é sempre falsa e deixaria passar) */
    if (isinf(a[i]) || isinf(b[i])) { if (a[i] != b[i]) return false; }
    else if (!(fabsf(a[i] - b[i]) <= 1e-4f * (1.0f + fabsf(b[i])))) return false;
  }
  return true;
}

/* carrega um programa na unidade de vértices (entrada 0), roda com as entradas `in` e devolve o0; os descritores e os uniformes já estão em P */
static void sh_run_test(Pica *P, const uint32_t *code, int nc, const float in[16][4], float o0[4]) {
  memset(P->vs.code, 0, sizeof P->vs.code);
  memcpy(P->vs.code, code, (size_t)nc * 4);
  P->vs.entry = 0;
  float out[16][4];
  pica_run_vs(P, in, out);
  memcpy(o0, out[0], 16);
}

/* ---------------------------------------------------------------- serviços do sistema (APT, FS, CFG) e a fonte compartilhada */
static KObj *g_sessions[2048]; /* as sessões criadas por conn não entram na tabela de handles: o teste as libera no fim (conn_free_all), como o motor faria ao fechar o handle */
static int g_nsessions;
static KObj *conn(N3DS *n, const char *name) {
  KObj *s = NULL;
  if (service_connect(n, name, &s) != 0) return NULL;
  if (g_nsessions < (int)(sizeof g_sessions / sizeof g_sessions[0])) g_sessions[g_nsessions++] = s;
  return s;
}
static void conn_free_all(void) { for (int i = 0; i < g_nsessions; i++) free(g_sessions[i]); g_nsessions = 0; }
/* um handle para um objeto que o teste criou com kobj_new: a referência da criação passa para o handle, como nos svc que criam objetos (senão n3ds_free não o libera) */
static uint32_t khandle(N3DS *n, KObj *o) { uint32_t h = kobj_handle(n, o); o->refs--; return h; }

static uint32_t req(N3DS *n, KObj *s, uint32_t *cmd) {
  Cpu c;
  cpu_reset(&c, n);
  service_request(&c, s, cmd);
  return cmd[1];
}

enum { BUF = 0x0FFFE000 }; /* um pedaço da pilha do processo, para os buffers dos comandos */

static KObj *fs_open_direct(N3DS *n, KObj *fs, uint32_t archive, uint32_t path_type, const void *path, uint32_t plen, uint32_t *res) {
  uint32_t cmd[IPC_WORDS] = {0x08030204, 0, archive, 1, 1, path_type, plen, 1, 0, 0x4802, BUF + 0x100, (plen << 14) | 2, BUF};
  sys_write(n, BUF, path, plen);
  *res = req(n, fs, cmd);
  return *res == 0 ? kobj_get(n, cmd[3], KT_SESSION) : NULL;
}

static uint32_t file_read(N3DS *n, KObj *f, uint64_t off, uint32_t len, uint32_t dst, uint32_t *got) {
  uint32_t cmd[IPC_WORDS] = {0x080200C2, (uint32_t)off, (uint32_t)(off >> 32), len, (len << 4) | 0xC, dst};
  uint32_t r = req(n, f, cmd);
  *got = cmd[2];
  return r;
}

/* dois módulos sintéticos (um CRS e um CRO, cada um com um símbolo que o outro importa), usados no teste do ldr:ro e no fuzz do carregador */
#define P32(o, v) do { uint32_t v_ = (v); memcpy(img + (o), &v_, 4); } while (0)
#define P8(o, v) (img[(o)] = (uint8_t)(v))
enum { CRS_AT = 0x00800000, CRO_AT = 0x00810000, SRC_CRS = 0x0A000000, SRC_CRO = 0x0A001000, DATA_VA = 0x0A002000, BSS_VA = 0x0A003000 };

static void build_crs(uint8_t *img) {
  memset(img, 0, 0x1000);
  memcpy(img + 0x80, "CRO0", 4);
  P32(0x84, 0x200); P32(0xC0, 0x200); P32(0xC4, 7); memcpy(img + 0x200, "static", 7);
  P32(0xC8, 0x210); P32(0xCC, 1); P32(0x210, CRS_AT); P32(0x214, 0x1000); P32(0x218, 0);      /* segmento 0 = a própria imagem (endereço absoluto) */
  P32(0xD0, 0x230); P32(0xD4, 1); P32(0x230, 0x300); P32(0x234, (0x40 << 4) | 0);              /* exporta crs_func em +0x40 */
  memcpy(img + 0x300, "crs_func", 9);
  P32(0xF8, 0x260); P32(0x100, 0x240); P32(0x104, 1); P32(0x240, 0x320); P32(0x244, 0x260);     /* importa cro_func */
  memcpy(img + 0x320, "cro_func", 9);
  P32(0x260, (0x80 << 4) | 0); P8(0x264, 2); P8(0x265, 1); P32(0x268, 4);                       /* ABS32 em +0x80, adendo 4 */
  P32(0xAC, (0x70 << 4) | 0);                                                                    /* a função de "não resolvido" fica em +0x70 */
  P32(0xD8, 0x2C0); P32(0xDC, 1); P32(0x2C0, (0x50 << 4) | 0);                                    /* exportação por índice: o símbolo 0 fica em +0x50 */
  P32(0x90, 0x1000);
}

static void build_cro(uint8_t *img) {
  memset(img, 0, 0x1000);
  memcpy(img + 0x80, "CRO0", 4);
  P32(0x84, 0x200); P32(0xC0, 0x200); P32(0xC4, 4); memcpy(img + 0x200, "cro", 4);
  P32(0xB8, 0x400); P32(0xBC, 0x10); memcpy(img + 0x400, "DADOS-DO-CRO!!!!", 16);
  P32(0xC8, 0x210); P32(0xCC, 3);
  P32(0x210, 0x100); P32(0x214, 0x100); P32(0x218, 0);                                          /* texto */
  P32(0x21C, 0x400); P32(0x220, 0x10); P32(0x224, 2);                                           /* dados */
  P32(0x228, 0); P32(0x22C, 0x10); P32(0x230, 3);                                               /* bss */
  P32(0xD0, 0x240); P32(0xD4, 1); P32(0x240, 0x300); P32(0x244, (0x20 << 4) | 0);              /* exporta cro_func em +0x20 do texto */
  memcpy(img + 0x300, "cro_func", 9);
  P32(0xF8, 0x280); P32(0x100, 0x250); P32(0x104, 1); P32(0x250, 0x320); P32(0x254, 0x280);     /* importa crs_func */
  memcpy(img + 0x320, "crs_func", 9);
  P32(0x280, (0x10 << 4) | 0); P8(0x284, 2); P8(0x285, 1); P32(0x288, 8);                       /* ABS32 em +0x10 do texto, adendo 8 */
  P32(0x128, 0x2A0); P32(0x12C, 6);                                                             /* relocações internas */
  P32(0x2DC, (0x40 << 4) | 0); P8(0x2E0, 10); P8(0x2E1, 0); P32(0x2E4, 0x20);                    /* BL do Thumb em +0x40, para o texto +0x20 */
  P32(0xF0, 0x340); P32(0xF4, 1);                                                               /* importa de um módulo: o estático */
  P32(0x340, 0x360); P32(0x344, 0x380); P32(0x348, 1); P32(0x34C, 0x3A0); P32(0x350, 1);         /* nome, tabela por índice (1 entrada) e tabela anônima (1 entrada) */
  memcpy(img + 0x360, "static", 7);
  P32(0x108, 0x380); P32(0x10C, 1); P32(0x110, 0x3A0); P32(0x114, 1);                            /* as tabelas globais de importações por índice e anônimas (o rebase converte as levas por elas) */
  P32(0x380, 0); P32(0x384, 0x3C0);                                                             /* por índice: o símbolo 0 do exportador, relocações em 0x3C0 */
  P32(0x3A0, (0x58 << 4) | 0); P32(0x3A4, 0x3E0);                                               /* anônima: o símbolo em +0x58 do estático, relocações em 0x3E0 */
  P32(0x3C0, (0x44 << 4) | 0); P8(0x3C4, 2); P8(0x3C5, 1); P32(0x3C8, 0);                       /* ABS32 em +0x44 do texto */
  P32(0x3E0, (0x48 << 4) | 0); P8(0x3E4, 2); P8(0x3E5, 1); P32(0x3E8, 4);                       /* ABS32 em +0x48 do texto, adendo 4 */
  P32(0x2AC, (0x34 << 4) | 0); P8(0x2B0, 3); P8(0x2B1, 2); P32(0x2B4, 4);                       /* REL32 em +0x34: bss + 4 - alvo */
  P32(0x2B8, (0x38 << 4) | 0); P8(0x2BC, 28); P8(0x2BD, 0); P32(0x2C0, 0x100);                  /* desvio ARM em +0x38 */
  P32(0x100 + 0x38, 0xEB000000);                                  /* a instrução BL que será corrigida */
  P32(0x2C4, (0x3C << 4) | 0); P8(0x2C8, 42); P8(0x2C9, 0); P32(0x2CC, 0x200);                  /* PREL31 em +0x3C */
  P32(0x100 + 0x3C, 0x80000000u);
  P32(0x2D0, (8 << 4) | 1); P8(0x2D4, 2); P8(0x2D5, 0); P32(0x2D8, 0x10);                      /* ABS32 no segmento de dados (+8): texto + 0x10 */
  P32(0x2A0, (0x30 << 4) | 0); P8(0x2A4, 2); P8(0x2A5, 2); P32(0x2A8, 4);                       /* ABS32 em +0x30 do texto = bss + 4 */
  P32(0x90, 0x1000);
}
#undef P32
#undef P8

/* ---- aac: os livros de Huffman, os trechos sintéticos contra o decodificador do Windows, e dados estragados */
static void test_aac(void) {
  static const struct { const uint32_t *t; int n; } LIVROS[12] = {{HCBSF, 121}, {HCB1, 81}, {HCB2, 81}, {HCB3, 81}, {HCB4, 81}, {HCB5, 81}, {HCB6, 81}, {HCB7, 64}, {HCB8, 64}, {HCB9, 169}, {HCB10, 169}, {HCB11, 289}};
  for (int b = 0; b < 12; b++) {
    uint32_t soma = 0;
    for (int i = 0; i < LIVROS[b].n; i++) soma += 1u << (24 - (LIVROS[b].t[i] >> 24));
    CHECK(soma == 1u << 24, "aac: o livro %d é completo (Kraft %u)", b, soma);
  }
  static const struct { const uint8_t *d; size_t n; const int16_t *pcm; int ch, frames, rate; } T[4] = {
    {AAC_A, sizeof AAC_A, PCM_A, 2, 16, 4}, {AAC_B, sizeof AAC_B, PCM_B, 2, 6, 3}, {AAC_C, sizeof AAC_C, PCM_C, 1, 8, 4}, {AAC_D, sizeof AAC_D, PCM_D, 1, 4, 4}};
  static int16_t pcm[2][AAC_FRAME], de_novo[2][AAC_FRAME];
  AacInfo info;
  for (int t = 0; t < 4; t++) {
    Aac *a = aac_new();
    size_t at = 0;
    int f = 0, pior = 0;
    const int16_t *e = T[t].pcm;
    while (at < T[t].n) {
      int u = aac_decode(a, T[t].d + at, T[t].n - at, pcm, &info);
      if (u < 0) break;
      CHECK(info.rate == T[t].rate && info.channels == T[t].ch, "aac: taxa e canais do trecho %d", t);
      if (f) for (int i = 0; i < AAC_FRAME; i += 16) for (int c = 0; c < T[t].ch; c++) { int d = abs(*e++ - pcm[c][i]); if (d > pior) pior = d; }
      if (T[t].ch == 1) CHECK(!memcmp(pcm[0], pcm[1], sizeof pcm[0]), "aac: com um canal os dois lados saem iguais");
      at += (size_t)u; f++;
    }
    CHECK(f == T[t].frames && at == T[t].n && pior <= 2, "aac: o trecho %d bate com o decodificador de referência (%d quadros, maior diferença %d)", t, f, pior);
    aac_reset(a);
    aac_decode(a, T[t].d, T[t].n, de_novo, &info);
    Aac *b = aac_new();
    aac_decode(b, T[t].d, T[t].n, pcm, &info);
    CHECK(!memcmp(pcm, de_novo, sizeof pcm), "aac: depois do reset o trecho %d sai como num decodificador novo", t);
    for (size_t n = 0; n < 40; n++) CHECK(aac_decode(a, T[t].d, n, pcm, &info) == -1, "aac: um quadro cortado em %zu bytes é recusado", n);
    aac_free(b);
    uint8_t *ruim = malloc(T[t].n); /* do tamanho exato: o sanitizador pega uma leitura além do fim */
    srand(7 + (unsigned)t);
    int aceitos = 0;
    for (int k = 0; k < 1500; k++) {
      memcpy(ruim, T[t].d, T[t].n);
      for (int q = 0; q < 1 + k % 4; q++) ruim[7 + (size_t)rand() % (k & 1 ? 40 : T[t].n - 7)] ^= (uint8_t)(1 << (rand() & 7));
      size_t p = 0;
      int u;
      while (p < T[t].n && (u = aac_decode(a, ruim + p, T[t].n - p, pcm, &info)) > 0) { p += (size_t)u; aceitos++; }
    }
    CHECK(aceitos > 0, "aac: dados estragados não derrubam o decodificador");
    free(ruim);
    aac_free(a);
  }
  Aac *a = aac_new();
  CHECK(aac_decode(a, AAC_RUIM, sizeof AAC_RUIM, pcm, &info) == -1, "aac: um fator de escala negativo é recusado");
  uint8_t curto[sizeof AAC_D];
  memcpy(curto, AAC_D, sizeof curto);
  curto[4] = 6; /* o cabeçalho diz 48 bytes e o bloco continua depois deles: nada além do quadro pode ser lido */
  CHECK(aac_decode(a, curto, sizeof curto, pcm, &info) == -1, "aac: um bloco que passa do fim do quadro é recusado");
  aac_free(a);
}

/* ---- dsp: as fontes e o mixer. Cada teste publica a configuração como o jogo (na região que o DSP acabou de preencher, com o contador seguinte) e a vê soar a partir do tick seguinte.
 * Sem interpolação (modo 2) a saída é a própria amostra, duas posições atrás da que a janela lê; com volume 1,0 (0x7FFF) a amostra v sai como (v * 32767) >> 15. */
enum { DS_EN = 1 << 16, DS_INTERP = 1 << 17, DS_RATE = 1 << 18, DS_QUEUE = 1 << 19, DS_POS = 1 << 21, DS_GAIN0 = 1 << 25, DS_GAIN1 = 1 << 26, DS_RESET = 1 << 29, DS_EMB = 1 << 30, DS_START = DS_EN | DS_INTERP | DS_RATE | DS_GAIN0 | DS_EMB | DS_POS | DS_RESET };
#define VOL1(v) (((v) * 32767) >> 15)
static uint8_t *ds_reg(N3DS *n, int k) { return n->dspram + (k ? 0x70000 : 0x50000); }
static int ds_cur(N3DS *n) { return (ds_reg(n, 0)[0x7FFE] | ds_reg(n, 0)[0x7FFF] << 8) > (ds_reg(n, 1)[0x7FFE] | ds_reg(n, 1)[0x7FFF] << 8) ? 0 : 1; }
static uint8_t *ds_publish(N3DS *n) { /* a região nova, com as configurações limpas */
  int c = ds_cur(n);
  uint16_t k = (uint16_t)((ds_reg(n, c)[0x7FFE] | ds_reg(n, c)[0x7FFF] << 8) + 1);
  uint8_t *r = ds_reg(n, !c);
  memset(r + 0x2860, 0, 196); memset(r + 0x3D24, 0, 192 * 24);
  memcpy(r + 0x7FFE, &k, 2);
  return r;
}
static const uint8_t *ds_tick(N3DS *n) { int c = ds_cur(n); dsp_tick(n); return ds_reg(n, !c); }
static int ds_out(const uint8_t *r, int i, int c) { int16_t v; memcpy(&v, r + 0x0A80 + 320 * c + 2 * i, 2); return v; }
static uint8_t *ds_src(uint8_t *r, int k, uint32_t dirty, int codec, int ch, float left, float right, float rate) {
  uint8_t *c = r + 0x3D24 + 192 * k;
  float g[4] = {left, right, 0, 0};
  uint16_t en = 1, fmt = (uint16_t)(ch | codec << 2);
  memcpy(c, &dirty, 4); memcpy(c + 4, g, 16); memcpy(c + 52, &rate, 4); c[56] = 2; memcpy(c + 160, &en, 2); memcpy(c + 180, &fmt, 2);
  return c;
}
static void ds_emb(uint8_t *c, uint32_t pa, uint32_t len, int loop, uint16_t id) { uint16_t f = loop ? 2 : 0; w32d(c + 172, pa); w32d(c + 176, len); memcpy(c + 188, &f, 2); memcpy(c + 190, &id, 2); }
static void ds_queue(uint8_t *c, int slot, uint32_t pa, uint32_t len, uint16_t id) { c[74] |= (uint8_t)(1 << slot); w32d(c + 76 + 20 * slot, pa); w32d(c + 80 + 20 * slot, len); memcpy(c + 76 + 20 * slot + 16, &id, 2); }
typedef struct { int on, changed, id, last; uint32_t pos; } DsStat;
static DsStat ds_stat(const uint8_t *r, int k) {
  const uint8_t *p = r + 0x0D00 + 12 * k;
  DsStat s = {p[0], p[1], p[8] | p[9] << 8, p[10] | p[11] << 8, (uint32_t)(p[6] | p[7] << 8) | (uint32_t)(p[4] | p[5] << 8) << 16};
  return s;
}
static void ds_stop(N3DS *n) { uint8_t *r = ds_publish(n); for (int k = 0; k < 24; k++) { uint32_t d = DS_RESET; memcpy(r + 0x3D24 + 192 * k, &d, 4); } ds_tick(n); ds_tick(n); }

static void test_dsp_sources(N3DS *n, KObj *ev) {
  enum { PCM = 0x100000 };
  int16_t *m = (int16_t *)(void *)(n->fcram + PCM);
  const uint32_t PA = 0x20000000u + PCM;
  for (int i = 0; i < 2000; i++) m[i] = (int16_t)(10 * i + 100);
  { /* sem volume mestre nada soa; com ele, o buffer embutido traz o próprio formato (o X e o Y não ligam o bit de formato: o som deles saía como PCM8, uma escada) */
    uint8_t *r = ds_publish(n);
    ds_emb(ds_src(r, 0, DS_START, 1, 1, 0.5f, 0.25f, 1), PA, 1000, 0, 7);
    const uint8_t *o = ds_tick(n);
    DsStat st = ds_stat(o, 0);
    CHECK(st.on == 1 && st.id == 7 && st.last == 0 && st.changed == 0 && st.pos == 0, "dsp: o buffer embutido liga a fonte, informa o id e não avisa a mudança (%d %d %d %d %u)", st.on, st.id, st.last, st.changed, st.pos);
    o = ds_tick(n);
    CHECK(ds_out(o, 50, 0) == 0, "dsp: com o volume mestre em zero não sai som");
    r = ds_publish(n);
    uint32_t d = 1u << 16 | 1u << 26; float v = 1; uint16_t f = 1;
    memcpy(r + 0x2860, &d, 4); memcpy(r + 0x2864, &v, 4); memcpy(r + 0x2860 + 22, &f, 2);
    ds_tick(n);
    int16_t lixo[2 * 1024]; while (n3ds_take_audio(n, lixo, 1024) > 0) {}
    ev->signaled = 0;
    o = ds_tick(n);
    CHECK(ev->signaled, "dsp: sem região nova do jogo o DSP ainda dispara o evento do pipe 2");
    int e = m[2 * 160 + 30 - 2];
    CHECK(ds_out(o, 30, 0) == VOL1(e / 2) && ds_out(o, 30, 1) == VOL1(e / 4), "dsp: PCM16 mono nos dois lados, com os ganhos (%d %d, amostra %d)", ds_out(o, 30, 0), ds_out(o, 30, 1), e);
    st = ds_stat(o, 0);
    CHECK(st.pos >= 477 && st.pos <= 480, "dsp: a posição no buffer depois de três ticks tocados (%u)", st.pos);
    int16_t got[2 * 400];
    int k = n3ds_take_audio(n, got, 400);
    CHECK(k == 160 && got[60] == ds_out(o, 30, 0) && got[61] == ds_out(o, 30, 1), "dsp: a mistura vai para a fila de áudio do frontend (%d)", k);
    for (int i = 0; i < 4; i++) o = ds_tick(n);
    st = ds_stat(o, 0);
    CHECK(st.on == 0 && st.id == 0 && st.last == 7 && st.changed == 1, "dsp: ao acabar a fonte desliga, o último é o 7 e o aviso sobe (%d %d %d %d)", st.on, st.id, st.last, st.changed);
    r = ds_publish(n);
    ds_emb(ds_src(r, 0, DS_EMB | DS_POS, 1, 1, 0, 0, 1), PA, 1000, 0, 8);
    ds_tick(n); o = ds_tick(n);
    CHECK(ds_stat(o, 0).on == 0, "dsp: um buffer novo não religa uma fonte que acabou (só o bit de ligar)");
  }
  { /* a fila de quatro lugares dá a volta e os buffers emendam sem buraco: 6 buffers de 100 amostras, repostos à medida que tocam */
    ds_stop(n);
    uint8_t *r = ds_publish(n), *c = ds_src(r, 1, DS_START | DS_QUEUE, 1, 1, 1, 1, 1);
    ds_emb(c, PA, 100, 0, 1);
    for (int i = 0; i < 3; i++) ds_queue(c, i, PA + 200 * (uint32_t)(i + 1), 100, (uint16_t)(i + 2));
    const uint8_t *o = ds_tick(n);
    r = ds_publish(n); c = ds_src(r, 1, DS_QUEUE, 1, 1, 0, 0, 1);
    ds_queue(c, 3, PA + 800, 100, 5);
    int bad = -1, avisos = 0;
    for (int t = 0; t < 3; t++) {
      if (t == 1) { r = ds_publish(n); c = ds_src(r, 1, DS_QUEUE, 1, 1, 0, 0, 1); ds_queue(c, 0, PA + 1000, 100, 6); }
      o = ds_tick(n);
      avisos += ds_stat(o, 1).changed;
      for (int i = 0; i < 160; i++) { int p = 160 * t + i - 2; if (ds_out(o, i, 0) != (p < 0 ? 0 : VOL1(m[p])) && bad < 0) bad = p; }
    }
    CHECK(bad < 0, "dsp: a fila emenda os buffers sem buraco (primeira diferença na amostra %d)", bad);
    CHECK(ds_stat(o, 1).id == 5 && avisos == 3, "dsp: o buffer da fila avisa a mudança (id %d, %d avisos)", ds_stat(o, 1).id, avisos);
    r = ds_publish(n); ds_src(r, 1, 1 << 4, 1, 1, 0, 0, 1);                    /* reset parcial: a fila esvazia, o atual segue */
    ds_tick(n);
    CHECK(ds_stat(ds_tick(n), 1).on == 0, "dsp: o reset parcial esvazia a fila (o buffer 6 não toca)");
  }
  { /* laço; o embutido troca o que toca na hora; o tamanho e o laço do atual mudam pelo id; e o reset para a fonte sem perder os ganhos */
    ds_stop(n);
    uint8_t *r = ds_publish(n);
    ds_emb(ds_src(r, 2, DS_START, 1, 1, 1, 1, 1), PA, 4, 1, 11);
    ds_tick(n);
    const uint8_t *o = ds_tick(n);
    bool ok = true;
    for (int i = 2; i < 160; i++) ok &= ds_out(o, i, 0) == VOL1(m[(i - 2) % 4]);
    CHECK(ok && ds_stat(o, 2).on && ds_stat(o, 2).changed == 0, "dsp: o laço repete as quatro amostras e não avisa mudança");
    r = ds_publish(n);
    ds_emb(ds_src(r, 2, DS_EMB | DS_POS, 1, 1, 0, 0, 1), PA + 2000, 500, 0, 12);
    o = ds_tick(n);
    CHECK(ds_stat(o, 2).id == 12, "dsp: um buffer embutido novo entra no lugar do laço");
    o = ds_tick(n);
    CHECK(ds_out(o, 10, 0) == VOL1(m[1008]), "dsp: e toca do começo (%d)", ds_out(o, 10, 0));
    r = ds_publish(n); ds_emb(ds_src(r, 2, 1 << 3, 1, 1, 0, 0, 1), 0, 200, 0, 99); ds_tick(n);
    CHECK(ds_stat(ds_tick(n), 2).on == 1, "dsp: a mudança parcial com outro id não vale");
    r = ds_publish(n); ds_emb(ds_src(r, 2, 1 << 3, 1, 1, 0, 0, 1), 0, 200, 0, 12);
    CHECK(ds_stat(ds_tick(n), 2).on == 0, "dsp: com o id do atual, o buffer encurtado acaba");
    r = ds_publish(n); ds_emb(ds_src(r, 2, DS_RESET | DS_EN | DS_EMB | DS_POS, 1, 1, 0, 0, 1), PA, 500, 0, 13);
    ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 20, 0) == VOL1(m[18]), "dsp: o reset guarda os ganhos e a taxa (%d)", ds_out(o, 20, 0));
    r = ds_publish(n); { uint8_t *c = ds_src(r, 2, DS_EN, 1, 1, 0, 0, 1); c[160] = 0; }
    CHECK(ds_stat(ds_tick(n), 2).on == 0, "dsp: o jogo desliga a fonte");
  }
  { /* ADPCM de 4 bits (escala 2, coeficientes nulos: nibble * 4) e PCM8 estéreo */
    ds_stop(n);
    static const uint8_t ADP[8] = {0x02, 0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE};
    static const int8_t P8[6] = {10, -10, 20, -20, 30, -30};
    memcpy(n->fcram + 0x112000, ADP, 8); memcpy(n->fcram + 0x113000, P8, 6);
    uint8_t *r = ds_publish(n);
    memset(r + 0x4F24 + 32 * 3, 0, 32);
    ds_emb(ds_src(r, 3, DS_START | 1 << 2, 2, 1, 1, 0, 1), 0x20112000, 14, 0, 31);
    ds_emb(ds_src(r, 4, DS_START, 0, 2, 0, 1, 1), 0x20113000, 3, 0, 32);
    ds_tick(n);
    const uint8_t *o = ds_tick(n);
    bool ok = true;
    for (int i = 0; i < 14; i++) { int nib = i + 1; if (nib > 7) nib -= 16; ok &= ds_out(o, i + 2, 0) == VOL1(4 * nib); }
    CHECK(ok && ds_out(o, 16, 0) == 0, "dsp: o quadro ADPCM dá as 14 amostras e o silêncio (%d %d %d)", ds_out(o, 2, 0), ds_out(o, 9, 0), ds_out(o, 15, 0));
    CHECK(ds_out(o, 2, 1) == VOL1(-2560) && ds_out(o, 4, 1) == VOL1(-7680), "dsp: PCM8 estéreo: o canal direito, com cada amostra valendo << 8 (%d %d)", ds_out(o, 2, 1), ds_out(o, 4, 1));
  }
  { /* os dois filtros contra a recorrência: primeiro o biquad (Q14, estado de 32 bits), depois o simples (Q15); com entrada constante o passa-baixas a deixa passar e o passa-altas a zera */
    static const int16_t SF[2] = {10532, 22235}, BQ[5] = {-15410, 31749, 14997, -29994, 14997};
    for (int en = 0; en < 4; en++) for (int dc = 0; dc < 2; dc++) {
      ds_stop(n);
      int16_t *in = (int16_t *)(void *)(n->fcram + 0x114000);
      for (int i = 0; i < 400; i++) in[i] = dc ? 8000 : (int16_t)((i * 7919) % 20001 - 10000);
      uint8_t *r = ds_publish(n), *c = ds_src(r, 10 + 2 * en + dc, DS_START | 7 << 22, 1, 1, 1, 1, 1);
      c[58] = (uint8_t)en; memcpy(c + 60, SF, 4); memcpy(c + 64, BQ, 10);
      ds_emb(c, 0x20114000, 400, 0, 1);
      ds_tick(n);
      const uint8_t *o = ds_tick(n);
      int32_t sy = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
      int bad = -1;
      for (int i = 0; i < 160; i++) {
        int32_t v = i < 2 ? 0 : in[i - 2];
        if (en & 2) { int32_t y = (int32_t)(((int64_t)BQ[4] * v + (int64_t)BQ[3] * x1 + (int64_t)BQ[2] * x2 + (int64_t)BQ[1] * y1 + (int64_t)BQ[0] * y2) >> 14); x2 = x1; x1 = v; y2 = y1; y1 = y; v = y > 32767 ? 32767 : y < -32768 ? -32768 : y; }
        if (en & 1) { sy = (SF[0] * v + SF[1] * sy) >> 15; v = sy; }
        if (ds_out(o, i, 0) != VOL1(v) && bad < 0) bad = i;
      }
      CHECK(bad < 0, "dsp: filtros %d (constante %d) seguem a recorrência (primeira diferença na amostra %d)", en, dc, bad);
      if (dc && en == 1) CHECK(ds_out(o, 159, 0) > 7900, "dsp: o passa-baixas deixa passar a entrada constante (%d)", ds_out(o, 159, 0));
      if (dc && en == 2) CHECK(abs(ds_out(o, 159, 0)) < 500, "dsp: o passa-altas zera a entrada constante (%d)", ds_out(o, 159, 0));
    }
  }
  { /* os ganhos entram em rampa ao longo de um tick; a taxa meia repete com a interpolação linear no meio; a taxa zero segura a posição */
    ds_stop(n);
    int16_t *in = (int16_t *)(void *)(n->fcram + 0x115000);
    for (int i = 0; i < 1000; i++) in[i] = 10000;
    uint8_t *r = ds_publish(n);
    ds_emb(ds_src(r, 5, DS_START, 1, 1, 0.25f, 1, 1), 0x20115000, 1000, 0, 1);
    ds_tick(n); ds_tick(n);
    r = ds_publish(n); ds_src(r, 5, DS_GAIN0, 1, 1, 0.75f, 1, 1);
    const uint8_t *o = ds_tick(n);
    CHECK(ds_out(o, 80, 0) == VOL1(2500), "dsp: o ganho novo vale no tick seguinte");
    o = ds_tick(n);
    CHECK(ds_out(o, 0, 0) == VOL1(2500) && abs(ds_out(o, 80, 0) - 5000) < 30 && abs(ds_out(o, 159, 0) - 7470) < 30, "dsp: e sobe em rampa de um tick (%d %d %d)", ds_out(o, 0, 0), ds_out(o, 80, 0), ds_out(o, 159, 0));
    ds_stop(n);
    r = ds_publish(n);
    { uint8_t *c = ds_src(r, 6, DS_START, 1, 1, 1, 1, 0.5f); c[56] = 1; ds_emb(c, PA, 1000, 0, 1); }
    ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 20, 0) == VOL1(m[8]) && ds_out(o, 21, 0) == VOL1((m[8] + m[9]) / 2), "dsp: a meia taxa a interpolação linear dá o ponto do meio (%d %d)", ds_out(o, 20, 0), ds_out(o, 21, 0));
    r = ds_publish(n); ds_src(r, 6, DS_RATE, 1, 1, 0, 0, 0); ds_tick(n);
    uint32_t p0 = ds_stat(ds_tick(n), 6).pos; o = ds_tick(n);
    CHECK(ds_stat(o, 6).pos == p0 && ds_stat(o, 6).on && ds_out(o, 9, 0) == 0, "dsp: a taxa zero segura a posição, calada (%u %u)", ds_stat(o, 6).pos, p0);
  }
  { /* a interpolação polifásica usa as tabelas achadas no componente do jogo pela simetria (aqui um componente sintético com lixo em volta) */
    int16_t comp[4000], tab[3][128][4];
    for (int i = 0; i < 4000; i++) comp[i] = (int16_t)(i * 31 + 5);
    for (int t = 0; t < 3; t++) for (int p = 0; p < 64; p++) for (int k = 0; k < 4; k++) {
      int16_t v = (int16_t)(k == 1 ? 20000 - 90 * p - 400 * t : k == 2 ? 10000 + 70 * p : k ? 100 + p : 2500 + t - 3 * p);
      tab[t][p][k] = v; tab[t][127 - p][3 - k] = v;
    }
    memcpy(comp + 1234, tab, sizeof tab);
    mem_map(n, 0x0C100000u, n->fcram + 0x118000, 0x2000, PERM_R | PERM_W);
    sys_write(n, 0x0C100000u, comp, sizeof comp);
    dsp_load_component(n, 0x0C100000u, sizeof comp);
    mem_unmap(n, 0x0C100000u, 0x2000);
    ds_stop(n);
    uint8_t *r = ds_publish(n), *c = ds_src(r, 7, DS_START, 1, 1, 1, 1, 0.75f);
    c[56] = 0; c[57] = 1;
    ds_emb(c, PA, 1000, 0, 1);
    ds_tick(n);
    const uint8_t *o = ds_tick(n);
    int bad = -1;
    for (int i = 8; i < 160; i++) {
      int at = 3 * i / 4 - 3, f = (3 * i % 4) * 32, v = 0;
      for (int k = 0; k < 4; k++) v += tab[1][f][k] * m[at + k];
      if (ds_out(o, i, 0) != VOL1(v >> 15) && bad < 0) bad = i;
    }
    CHECK(bad < 0, "dsp: a interpolação polifásica usa a fase e a tabela certas (primeira diferença em %d: %d)", bad, bad < 0 ? 0 : ds_out(o, bad, 0));
  }
  { /* o mixer: o barramento auxiliar ligado passa pelo jogo e volta dois ticks depois; saída mono; canais traseiros; corte suave */
    ds_stop(n);
    int16_t *in = (int16_t *)(void *)(n->fcram + 0x115000);
    for (int i = 0; i < 1000; i++) in[i] = 8000;
    uint8_t *r = ds_publish(n), *c = ds_src(r, 8, (DS_START & ~DS_GAIN0) | DS_GAIN1, 1, 1, 0, 0, 1);
    float g1[4] = {1, 0.5f, 0, 0}, v = 1;
    memcpy(c + 20, g1, 16);
    ds_emb(c, 0x20115000, 4, 1, 1);
    uint32_t d = 1u << 8 | 1u << 24; uint16_t on = 1;
    memcpy(r + 0x2860, &d, 4); memcpy(r + 0x2868, &v, 4); memcpy(r + 0x2860 + 40, &on, 2);
    memset(ds_reg(n, 0) + 0x2924, 0, 5120); memset(ds_reg(n, 1) + 0x2924, 0, 5120);
    ds_tick(n);
    const uint8_t *o = ds_tick(n);
    int32_t env[2]; memcpy(&env[0], o + 0x2924 + 4 * 50, 4); memcpy(&env[1], o + 0x2924 + 640 + 4 * 50, 4);
    CHECK(env[0] == 8000 && env[1] == 4000 && ds_out(o, 50, 0) == 0, "dsp: o auxiliar ligado manda a mistura ao jogo e ainda não soa (%d %d %d)", env[0], env[1], ds_out(o, 50, 0));
    int32_t eco = 1234; memcpy((uint8_t *)(uintptr_t)o + 0x2924 + 4 * 50, &eco, 4);        /* o jogo troca a amostra */
    o = ds_tick(n);
    CHECK(ds_out(o, 50, 0) == VOL1(VOL1(1234)), "dsp: a volta do auxiliar soa quando a região retorna ao DSP (%d)", ds_out(o, 50, 0));
    r = ds_publish(n); d = 1u << 8; memcpy(r + 0x2860, &d, 4); ds_tick(n);
    ds_stop(n);
    r = ds_publish(n); c = ds_src(r, 9, DS_START, 1, 1, 1, 0, 1);
    float g0[4] = {1, 0, 0, 0.5f}; memcpy(c + 4, g0, 16);
    ds_emb(c, 0x20115000, 4, 1, 1);
    ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 50, 0) == VOL1(8000) && ds_out(o, 50, 1) == 0, "dsp: sem a razão dos traseiros eles não soam");
    r = ds_publish(n); d = 1u << 31; uint16_t rr = 0x8000; memcpy(r + 0x2860, &d, 4); memcpy(r + 0x2860 + 34, &rr, 2); ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 50, 1) == VOL1(4000), "dsp: a razão 0x8000 soma os traseiros inteiros (%d)", ds_out(o, 50, 1));
    r = ds_publish(n); d = 1u << 26; memcpy(r + 0x2860, &d, 4); ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 50, 0) == VOL1(6000) && ds_out(o, 50, 1) == VOL1(6000), "dsp: a saída mono é a média dos dois lados (%d)", ds_out(o, 50, 0));
    r = ds_publish(n); d = 1u << 26 | 1u << 27; memcpy(r + 0x2860, &d, 4); memcpy(r + 0x2860 + 22, &on, 2); memcpy(r + 0x2860 + 24, &on, 2); ds_tick(n);
    int antes = -40000; bool cresce = true;
    for (int k = -3; k <= 3; k++) {
      for (int i = 0; i < 8; i++) in[i] = (int16_t)(k * 10000);
      ds_tick(n); int s = ds_out(ds_tick(n), 50, 0); cresce &= s > antes && abs(s) <= 32767 && (!k || abs(s - k * 10000) < 4000); antes = s;
    }
    CHECK(cresce, "dsp: o corte suave cresce sempre e acompanha a entrada");
    r = ds_publish(n); d = 1u << 27 | 1u << 31; memcpy(r + 0x2860, &d, 4); ds_tick(n);
    ds_stop(n);
  }
  int16_t fim[2 * 1024]; while (n3ds_take_audio(n, fim, 1024) > 0) {}
}

/* os casos que só um valor exato separa do defeito: cada bit "sujo" no seu campo, os canais, o volume, a rampa que termina, o histórico do ADPCM, a taxa mínima e o corte suave */
static void test_dsp_edges(N3DS *n) {
  const uint32_t PA = 0x20115000u;
  int16_t *in = (int16_t *)(void *)(n->fcram + 0x115000);
  for (int i = 0; i < 1000; i++) in[i] = 8000;
  uint8_t *r = ds_publish(n), *c;
  const uint8_t *o;
  uint32_t d = 1u << 8 | 1u << 9 | 1u << 16 | 1u << 26 | 1u << 27 | 1u << 31;
  float v = 1; uint16_t f = 1;
  memcpy(r + 0x2860, &d, 4); memcpy(r + 0x2864, &v, 4); memcpy(r + 0x2860 + 22, &f, 2);       /* volume 1, estéreo, sem auxiliares, sem corte suave, sem traseiros */
  ds_tick(n); ds_stop(n);
  { /* os três campos dos filtros têm cada um o seu bit; os outros campos da configuração vêm com lixo de propósito */
    static const struct { uint32_t dirty; int en, sf, b0, want; const char *what; } F[] = {
      {7u << 22, 0, 16384, 16384, 7999, "os três, tudo desligado"}, {1u << 22, 1, 0, 0, 3999, "só o de ligar: o simples entra com o coeficiente antigo"},
      {1u << 23, 0, 8192, 0, 1999, "só o do simples"}, {1u << 22, 2, 0, 0, 7999, "só o de ligar: agora o biquad antigo"}, {1u << 24, 0, 0, 8192, 3999, "só o do biquad"}};
    for (size_t k = 0; k < sizeof F / sizeof F[0]; k++) {
      r = ds_publish(n); c = ds_src(r, 0, F[k].dirty | (k ? 0 : DS_START), 1, 1, 1, 1, 1);
      int16_t sf[2] = {(int16_t)F[k].sf, 0}, bq[5] = {0, 0, 0, 0, (int16_t)F[k].b0};
      c[58] = (uint8_t)F[k].en; memcpy(c + 60, sf, 4); memcpy(c + 64, bq, 10);
      if (!k) ds_emb(c, PA, 4, 1, 1);
      ds_tick(n); o = ds_tick(n);
      CHECK(ds_out(o, 100, 0) == F[k].want, "dsp: bits dos filtros: %s (%d, esperado %d)", F[k].what, ds_out(o, 100, 0), F[k].want);
    }
  }
  { /* PCM8 e PCM16 estéreo: cada canal no seu lado */
    ds_stop(n);
    static const int8_t P8[6] = {10, -10, 20, -20, 30, -30};
    memcpy(n->fcram + 0x113000, P8, 6);
    int16_t *e = (int16_t *)(void *)(n->fcram + 0x114000);
    for (int i = 0; i < 200; i++) { e[2 * i] = (int16_t)(50 * i); e[2 * i + 1] = (int16_t)(-30 * i); }
    r = ds_publish(n);
    ds_emb(ds_src(r, 1, DS_START, 0, 2, 1, 1, 1), 0x20113000, 3, 0, 1);
    ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 3, 0) == VOL1(5120) && ds_out(o, 3, 1) == VOL1(-5120), "dsp: PCM8 estéreo nos dois lados (%d %d)", ds_out(o, 3, 0), ds_out(o, 3, 1));
    ds_stop(n);
    r = ds_publish(n);
    ds_emb(ds_src(r, 2, DS_START, 1, 2, 1, 1, 1), 0x20114000, 200, 0, 1);
    ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 102, 0) == VOL1(5000) && ds_out(o, 102, 1) == VOL1(-3000), "dsp: PCM16 estéreo nos dois lados (%d %d)", ds_out(o, 102, 0), ds_out(o, 102, 1));
  }
  { /* o volume mestre pela metade; e o ganho que terminou a rampa fica onde chegou */
    ds_stop(n);
    r = ds_publish(n);
    ds_emb(ds_src(r, 3, DS_START, 1, 1, 0.25f, 1, 1), PA, 4, 1, 1);
    d = 1u << 16; v = 0.5f; memcpy(r + 0x2860, &d, 4); memcpy(r + 0x2864, &v, 4);
    ds_tick(n); ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 50, 1) == 4000, "dsp: o volume mestre 0,5 (%d)", ds_out(o, 50, 1));
    r = ds_publish(n); ds_src(r, 3, DS_GAIN0, 1, 1, 0.75f, 1, 1); v = 1; memcpy(r + 0x2860, &d, 4); memcpy(r + 0x2864, &v, 4);
    ds_tick(n); ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 0, 0) == VOL1(6000) && ds_out(o, 159, 0) == VOL1(6000), "dsp: depois da rampa o ganho fica no valor novo (%d %d)", ds_out(o, 0, 0), ds_out(o, 159, 0));
  }
  { /* ADPCM: com o preditor 1,0 e os nibbles em zero cada amostra repete a anterior, então o histórico que o buffer traz é o que se ouve */
    ds_stop(n);
    memset(n->fcram + 0x112000, 0, 8);
    r = ds_publish(n);
    int16_t co[2] = {2048, 0}, y1 = 1000; uint16_t fl = 1;
    memset(r + 0x4F24 + 32 * 4, 0, 32); memcpy(r + 0x4F24 + 32 * 4, co, 4);
    c = ds_src(r, 4, DS_START | 1 << 2, 2, 1, 1, 1, 1);
    ds_emb(c, 0x20112000, 14, 0, 1); memcpy(c + 188, &fl, 2); memcpy(c + 184, &y1, 2);
    ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 5, 0) == VOL1(1000) && ds_out(o, 13, 0) == VOL1(1000), "dsp: o ADPCM parte do histórico que o buffer traz (%d %d)", ds_out(o, 5, 0), ds_out(o, 13, 0));
  }
  { /* o reset parcial tira da fila o que ainda não tocou; e a taxa quase nula anda uma amostra por tick */
    ds_stop(n);
    r = ds_publish(n); c = ds_src(r, 5, DS_START | DS_QUEUE, 1, 1, 1, 1, 1);
    ds_emb(c, PA, 400, 0, 1); ds_queue(c, 0, PA, 400, 2);
    ds_tick(n);
    r = ds_publish(n); ds_src(r, 5, 1 << 4, 1, 1, 0, 0, 1);
    for (int t = 0; t < 4; t++) o = ds_tick(n);
    CHECK(ds_stat(o, 5).on == 0 && ds_stat(o, 5).last == 1, "dsp: o reset parcial tira o segundo buffer da fila (ligada %d, id %d, último %d)", ds_stat(o, 5).on, ds_stat(o, 5).id, ds_stat(o, 5).last);
    r = ds_publish(n);
    ds_emb(ds_src(r, 6, DS_START, 1, 1, 1, 1, 0.001f), PA, 900, 0, 1);
    for (int t = 0; t < 41; t++) o = ds_tick(n);
    CHECK(abs((int)ds_stat(o, 6).pos - 40) <= 2, "dsp: a taxa mínima é uma amostra por tick (%u amostras em 40)", ds_stat(o, 6).pos);
  }
  { /* sem interpolação, a meia taxa cada amostra sai duas vezes; e o auxiliar desligado não soa nem com o que o jogo deixou nele */
    ds_stop(n);
    int16_t *e = (int16_t *)(void *)(n->fcram + 0x114000);
    for (int i = 0; i < 400; i++) e[i] = (int16_t)(100 * i);
    r = ds_publish(n);
    ds_emb(ds_src(r, 7, DS_START, 1, 1, 1, 1, 0.5f), 0x20114000, 400, 0, 1);
    ds_tick(n); o = ds_tick(n);
    CHECK(ds_out(o, 20, 0) == VOL1(800) && ds_out(o, 21, 0) == VOL1(800) && ds_out(o, 22, 0) == VOL1(900), "dsp: sem interpolação a amostra se repete (%d %d %d)", ds_out(o, 20, 0), ds_out(o, 21, 0), ds_out(o, 22, 0));
    ds_stop(n);
    for (int k = 0; k < 2; k++) for (int i = 0; i < 320; i++) { int32_t x = 9999; memcpy(ds_reg(n, k) + 0x2924 + 4 * i, &x, 4); }
    o = ds_tick(n);
    CHECK(ds_out(o, 50, 0) == 0, "dsp: o auxiliar desligado não soa (%d)", ds_out(o, 50, 0));
  }
  { /* o corte suave tem a curva a - 0,2963 a^3 (com a = 1/2 e a saída em dobro): 30000 vira 26274, e duas fontes somadas passam do fundo de escala sem estalar */
    ds_stop(n);
    for (int i = 0; i < 4; i++) in[i] = 30000;
    r = ds_publish(n);
    ds_emb(ds_src(r, 8, DS_START, 1, 1, 1, 1, 1), PA, 4, 1, 1);
    d = 1u << 27; f = 1; memcpy(r + 0x2860, &d, 4); memcpy(r + 0x2860 + 24, &f, 2);
    ds_tick(n); o = ds_tick(n);
    CHECK(abs(ds_out(o, 50, 0) - 26274) <= 3, "dsp: o corte suave de 30000 (%d)", ds_out(o, 50, 0));
    r = ds_publish(n); memcpy(r + 0x2860, &d, 4); ds_tick(n);
    ds_stop(n);
  }
  int16_t fim[2 * 1024]; while (n3ds_take_audio(n, fim, 1024) > 0) {}
}
#undef VOL1

static void test_services(void) {
  uint8_t *img = build_image();
  put64(img + NCCH_AT + 0x4000 + 0x44, 0x1000); /* tamanho do nível 3 do RomFS, que o IVFC informa */
  const char *path = "synth3ds-svc.tmp";
  write_file(path, img, IMG_SIZE);
  free(img);
  N3DS *n = &g_n;
  char err[200];
  CHECK(n3ds_init(n) && n3ds_load(n, path, err, sizeof err), "carregar o contêiner sintético: %s", err);
  n->running = &n->thread[0];

  /* ---- chamadas sem implementação: ficam anotadas com a contagem (serviço, comando); o que o motor implementa não entra */
  {
    n->nmiss = 0;
    KObj *st = conn(n, "news:u"), *sv = conn(n, "srv:"), *fr = conn(n, "frd:u");
    uint32_t c1[IPC_WORDS] = {0};
    c1[0] = 0x01230000; req(n, st, c1);
    c1[0] = 0x01230000; req(n, st, c1);
    c1[0] = 0x00450000; req(n, st, c1);
    CHECK(n->nmiss == 2 && !strcmp(n->miss[0].svc, "news:u") && n->miss[0].cmd == 0x0123 && n->miss[0].count == 2 && n->miss[1].cmd == 0x0045 && n->miss[1].count == 1, "serviços: o comando de um serviço de mentira é anotado com a contagem");
    uint32_t c2[IPC_WORDS] = {0};
    c2[0] = 0x00050100; memcpy(&c2[1], "nope:u", 6); c2[3] = 6;
    req(n, sv, c2);
    CHECK(n->nmiss == 3 && !strcmp(n->miss[2].svc, "nope:u") && n->miss[2].cmd == 0xFFFFFFFFu && n->miss[2].count == 1, "serviços: pedir um serviço que não existe é anotado");
    uint32_t c3[IPC_WORDS] = {0};
    c3[0] = 0x00050000; req(n, fr, c3);                                     /* GetMyFriendKey: implementado */
    CHECK(n->nmiss == 3, "serviços: um comando que o motor implementa não é anotado como faltando");
    c3[0] = 0x00FF0000; req(n, fr, c3);
    CHECK(n->nmiss == 4 && !strcmp(n->miss[3].svc, "frd:u") && n->miss[3].cmd == 0x00FF, "serviços: um comando desconhecido de um serviço de verdade é anotado");
    c3[0] = 0x01230000; req(n, fr, c3);                                     /* o mesmo número de comando em outro serviço é outra linha */
    CHECK(n->nmiss == 5 && !strcmp(n->miss[4].svc, "frd:u") && n->miss[4].cmd == 0x0123 && n->miss[4].count == 1 && n->miss[0].count == 2, "serviços: o mesmo comando em outro serviço não se mistura com o primeiro");
    { /* err:f: o Throw deixa o conteúdo do erro (tipo, resultado, endereço e texto) no aviso do motor; antes o serviço respondia sucesso sem ler nada e o jogo parava sem dizer por quê */
      KObj *ef = conn(n, "err:f");
      uint8_t info[0x80] = {0};
      info[0] = 3;
      info[4] = 0x78; info[5] = 0x56; info[6] = 0x34; info[7] = 0x12;
      info[10] = 0x20;
      memcpy(info + 0x28, "falha de teste", 15);
      sys_write(n, BUF + 0x1500, info, sizeof info);
      uint32_t ce[IPC_WORDS] = {0};
      ce[0] = 0x00010800; ce[1] = ((uint32_t)sizeof info << 14) | 2; ce[2] = BUF + 0x1500;
      n->warn[0] = 0;
      uint32_t r = req(n, ef, ce);
      CHECK(r == 0 && strstr(n->warn, "tipo=3") && strstr(n->warn, "resultado=12345678") && strstr(n->warn, "pc=00200000") && strstr(n->warn, "falha de teste"), "err:f: o Throw deixa tipo, resultado, endereço e texto no aviso (%s)", n->warn);
      n->warn[0] = 0;
    }
    { /* a memória linear e o deslocamento que o jogo usa para calcular endereços físicos (GetProcessInfo 20): na faixa antiga e na nova (kernel 2.44 em diante) */
      Cpu cm;
      cpu_reset(&cm, n);
      static const struct { uint32_t base, off; } LIN[2] = {{0x14000000u, 0x0C000000u}, {0x30000000u, 0xF0000000u}};
      for (int k = 0; k < 2; k++) {
        n->linear_base = LIN[k].base;
        uint32_t usado0 = n->app_region_size - fcram_free_pages(n) * PAGE_SIZE;
        cm.r[0] = 0x10003; cm.r[1] = 0; cm.r[2] = 0; cm.r[3] = 0x2000; cm.r[4] = 3;             /* COMMIT linear: o endereço quem escolhe é o kernel */
        kernel_svc(&cm, 0x01);
        uint32_t va = cm.r[1], marca = 0x600DF00Du + (uint32_t)k;
        CHECK(cm.r[0] == 0 && va >= LIN[k].base && va < LIN[k].base + n->app_region_size && sys_write(n, va + 8, &marca, 4), "kernel: a memória linear sai na faixa de %08X (%08X)", LIN[k].base, va);
        cm.r[1] = 0xFFFF8001u; cm.r[2] = 20; kernel_svc(&cm, 0x2B);
        CHECK(cm.r[0] == 0 && cm.r[1] == LIN[k].off && cm.r[2] == 0, "kernel: GetProcessInfo 20 devolve %08X (%08X %08X)", LIN[k].off, cm.r[1], cm.r[2]);
        uint32_t pa = va + cm.r[1];
        CHECK(pa >= 0x20000000u && pa < 0x20000000u + FCRAM_SIZE && !memcmp(n->fcram + (pa - 0x20000000u) + 8, &marca, 4), "kernel: o virtual linear mais o deslocamento é o endereço físico na FCRAM");
        cm.r[1] = 0xFFFF8001u; cm.r[2] = 2; kernel_svc(&cm, 0x2B);
        CHECK(cm.r[1] == usado0 + 0x2000, "kernel: GetProcessInfo 2 conta a memória em uso (%u, esperado %u)", cm.r[1], usado0 + 0x2000);
        cm.r[1] = 0; cm.r[2] = 1; kernel_svc(&cm, 0x2A);
        CHECK(cm.r[1] == usado0 + 0x2000, "kernel: GetSystemInfo 0 conta a memória em uso do aplicativo");
        cm.r[1] = 26; cm.r[2] = 0; kernel_svc(&cm, 0x2A);
        CHECK(cm.r[1] == 5, "kernel: GetSystemInfo 26 diz 5 processos abertos pelo kernel");
        cm.r[0] = 1; cm.r[1] = va; cm.r[2] = 0; cm.r[3] = 0x2000; cm.r[4] = 0; kernel_svc(&cm, 0x01);
      }
      n->linear_base = 0x14000000u;
    }
    { /* ControlMemory: PROTECT com permissão 0 e de volta devolve a página com os dados (o Omega Ruby protege uma página do heap, usa um alias e depois a lê: o motor perdia o ponteiro e o jogo caía) */
      Cpu cm;
      cpu_reset(&cm, n);
      const uint32_t va = 0x08400000u;
      cm.r[0] = 3; cm.r[1] = va; cm.r[2] = 0; cm.r[3] = 0x2000; cm.r[4] = 3;                    /* COMMIT de duas páginas */
      kernel_svc(&cm, 0x01);
      CHECK(cm.r[0] == 0 && mem_is_mapped(n, va), "kernel: ControlMemory COMMIT mapeia a página");
      uint32_t padrao = 0xCAFEBABEu, lido = 0;
      sys_write(n, va + 0x42C, &padrao, 4);
      cm.r[0] = 6; cm.r[1] = va; cm.r[2] = 0; cm.r[3] = 0x2000; cm.r[4] = 0;                    /* PROTECT sem acesso */
      kernel_svc(&cm, 0x01);
      CHECK(cm.r[0] == 0 && mem_is_mapped(n, va) && !sys_read(n, va + 0x42C, &lido, 4), "kernel: ControlMemory PROTECT com 0 tira o acesso e a página continua mapeada");
      cm.r[0] = 6; cm.r[1] = va; cm.r[2] = 0; cm.r[3] = 0x2000; cm.r[4] = 3;                    /* PROTECT de volta para leitura e escrita */
      kernel_svc(&cm, 0x01);
      lido = 0;
      CHECK(cm.r[0] == 0 && sys_read(n, va + 0x42C, &lido, 4) && lido == padrao, "kernel: ControlMemory PROTECT de volta devolve a página com os dados que estavam nela (%08X)", lido);
      cm.r[0] = 1; cm.r[1] = va; cm.r[2] = 0; cm.r[3] = 0x2000; cm.r[4] = 0;                    /* FREE: uma página sem acesso também é liberada */
      kernel_svc(&cm, 0x01);
      CHECK(cm.r[0] == 0 && !mem_is_mapped(n, va), "kernel: ControlMemory FREE desmapeia a página");
    }
    { /* CreateMemoryBlock com endereço: o bloco é a memória que o processo já tem ali (o conteúdo fica e nenhuma página nova do FCRAM é consumida); o motor pegava páginas novas e trocava a memória do jogo
       * por páginas zeradas, e o Omega Ruby, com o FCRAM quase cheio, não achava 20 páginas seguidas para um bloco de 80 KiB e lançava o erro fatal "sem memória" */
      Cpu cm;
      cpu_reset(&cm, n);
      const uint32_t va = 0x08500000u, va2 = 0x08600000u;
      cm.r[0] = 3; cm.r[1] = va; cm.r[2] = 0; cm.r[3] = 0x4000; cm.r[4] = 3;                    /* COMMIT de quatro páginas */
      kernel_svc(&cm, 0x01);
      uint32_t padrao = 0x13572468u, lido = 0;
      sys_write(n, va + 0x1230, &padrao, 4);
      uint32_t livres = fcram_free_pages(n);
      cm.r[0] = 3; cm.r[1] = va; cm.r[2] = 0x4000; cm.r[3] = 3;                                 /* ABI do kernel: permissão dos outros, endereço, tamanho, permissão do processo */
      kernel_svc(&cm, 0x1E);
      uint32_t h = cm.r[1];
      CHECK(cm.r[0] == 0 && h && fcram_free_pages(n) == livres, "kernel: CreateMemoryBlock com endereço não consome páginas do FCRAM (%u livres, antes %u)", fcram_free_pages(n), livres);
      CHECK(sys_read(n, va + 0x1230, &lido, 4) && lido == padrao, "kernel: CreateMemoryBlock com endereço preserva o conteúdo da memória do processo (%08X)", lido);
      cm.r[0] = h; cm.r[1] = va2; cm.r[2] = 3; cm.r[3] = 3;
      kernel_svc(&cm, 0x1F);
      lido = 0;
      CHECK(cm.r[0] == 0 && sys_read(n, va2 + 0x1230, &lido, 4) && lido == padrao, "kernel: MapMemoryBlock do bloco mostra os mesmos dados em outro endereço (%08X)", lido);
      { /* a permissão do processo (r2) vale: com leitura e escrita o jogo escreve no bloco mapeado (o motor mapeava sempre só para leitura) */
        const uint32_t va3 = 0x08700000u, escrito = 0x5A5AA5A5u;
        Cpu cw;
        cpu_reset(&cw, n);
        cm.r[0] = h; cm.r[1] = va3; cm.r[2] = 3; cm.r[3] = 3;
        kernel_svc(&cm, 0x1F);
        mem_wr32(&cw, va3 + 0x1230, escrito);
        CHECK(cm.r[0] == 0 && sys_rd32(n, va3 + 0x1230) == escrito, "kernel: MapMemoryBlock com permissão de escrita deixa o jogo escrever no bloco (%08X)", sys_rd32(n, va3 + 0x1230));
        sys_wr32(n, va + 0x1230, padrao);
        cm.r[0] = h; cm.r[1] = va3; cm.r[2] = 0; cm.r[3] = 0;
        kernel_svc(&cm, 0x20);                                                                   /* UnmapMemoryBlock */
      }
      cm.r[0] = h; cm.r[1] = va2; cm.r[2] = 0; cm.r[3] = 0;
      kernel_svc(&cm, 0x20);
      cm.r[0] = 1; cm.r[1] = va; cm.r[2] = 0; cm.r[3] = 0x4000; cm.r[4] = 0;
      kernel_svc(&cm, 0x01);
    }
    {
      Cpu cb;
      cpu_reset(&cb, n);
      cb.r[0] = 2;
      n->exited = false; n->warn[0] = 0;
      kernel_svc(&cb, 0x3C);
      CHECK(n->exited && strstr(n->warn, "svcBreak (motivo 2)"), "kernel: svcBreak para o jogo e deixa o motivo no aviso");
      n->exited = false; n->warn[0] = 0;
      kernel_svc(&cb, 0x03);
      CHECK(n->exited && !n->warn[0] && cb.r[0] == 0, "kernel: ExitProcess termina o processo sem aviso");
      n->exited = false;
      sys_write(n, BUF + 0x1300, "ola", 4);
      cb.r[0] = BUF + 0x1300; cb.r[1] = 3;
      kernel_svc(&cb, 0x3D);
      CHECK(cb.r[0] == 0 && !n->exited, "kernel: OutputDebugString devolve sucesso");
      cb.r[0] = BUF + 0x1300; cb.r[1] = 100000;                    /* o texto é limitado a 255 bytes: um tamanho enorme não pode estourar o buffer */
      kernel_svc(&cb, 0x3D);
      CHECK(cb.r[0] == 0 && !n->exited, "kernel: OutputDebugString com tamanho enorme é limitado");
    }
    Cpu cs;
    cpu_reset(&cs, n);
    kernel_svc(&cs, 0x7E);
    CHECK(n->nmiss == 6 && !strcmp(n->miss[5].svc, "svc") && n->miss[5].cmd == 0x7E && cs.r[0] != 0, "serviços: um svc que o motor não implementa é anotado como serviço \"svc\"");
    for (uint32_t k = 0; k < 120; k++) { c1[0] = (0x2000 + k) << 16; req(n, st, c1); }
    CHECK(n->nmiss == (int)(sizeof n->miss / sizeof n->miss[0]) && n->miss[0].count == 2, "serviços: a tabela cheia para de anotar o que é novo sem estourar e sem perder a contagem do que já tinha");
    FILE *rep = fopen("build/3ds/miss_relatorio.txt", "w+");
    char buf[400] = "";
    if (rep) { n->nmiss = 2; svc_miss_report(n, rep); fseek(rep, 0, SEEK_SET); size_t k = fread(buf, 1, sizeof buf - 1, rep); buf[k] = 0; fclose(rep); }
    CHECK(strstr(buf, "news:u") && strstr(buf, "cmd 0123: 2 vezes") && strstr(buf, "cmd 0045: 1 vezes"), "serviços: o relatório lista serviço, comando e contagem (%s)", buf);
    n->nmiss = 0;
  }

  /* ---- kernel: o agendamento é cooperativo por prioridade, como no Azahar. A thread que continua pronta só cede a outra de prioridade melhor, ou quando espera, dorme zero ou sai; a que acorda vai
   * para o fim da fila da sua prioridade. O X depende disso: com rodízio por fatia a thread de polling era revezada com as irmãs e a abertura travava depois de "We live together". Cada thread
   * roda um laço curto que conta numa palavra da memória, e o que importa é quem conseguiu contar. */
  {
    enum { CODE = 0x0B050000, CNT = 0x0B051000 };
    static uint8_t sbuf[0x2000] __attribute__((aligned(4096)));
    mem_map(n, CODE, sbuf, sizeof sbuf, PERM_R | PERM_W | PERM_X);
    static const uint32_t SPIN[] = {0xE1A04000, 0xE5942000, 0xE2822001, 0xE5842000, 0xEAFFFFFB};                 /* mov r4, r0; laço: ldr, add, str, b (conta sem parar) */
    static const uint32_t YIELD[] = {0xE1A04000, 0xE5942000, 0xE2822001, 0xE5842000, 0xE3A00000, 0xE3A01000, 0xEF00000A, 0xEAFFFFF8}; /* conta e dorme zero (cede a vez) */
    static const uint32_t NAP[] = {0xE1A04000, 0xE5942000, 0xE2822001, 0xE5842000, 0xE3A00801, 0xE3A01000, 0xEF00000A, 0xEAFFFFF8};   /* conta e dorme 65 microssegundos */
    memcpy(sbuf + 0x000, SPIN, sizeof SPIN);
    memcpy(sbuf + 0x100, YIELD, sizeof YIELD);
    memcpy(sbuf + 0x200, NAP, sizeof NAP);
    memcpy(sbuf + 0x300, NAP, sizeof NAP);
    uint32_t main_state = (uint32_t)n->thread[0].state;                                                       /* a thread principal do contêiner sintético fica fora da disputa */
    n->thread[0].state = TS_WAIT;
    n->thread[0].wake_at = ~(uint64_t)0;
    uint32_t cnt[6];
    #define SCHED(code_off, slot, prio) kernel_create_thread(n, CODE + (code_off), CNT + 4 * (slot), VA_STACK_TOP, (prio), 0)
    #define SCHED_RUN() do { memset(sbuf + 0x1000, 0, 0x100); kernel_run(n, 3000000); memcpy(cnt, sbuf + 0x1000, sizeof cnt); } while (0)
    #define SCHED_FREE(t) do { if ((t) && (t)->obj) { free((t)->obj); (t)->obj = NULL; } if (t) { (t)->used = false; (t)->state = TS_DEAD; n->tls_used[((t)->tls_va - VA_TLS) / TLS_SLOT] = 0; } } while (0)
    Thread *ta, *tb, *tc;
    ta = SCHED(0x000, 0, 0x30); tb = SCHED(0x000, 1, 0x30);
    SCHED_RUN();
    CHECK(cnt[0] > 1000 && cnt[1] == 0, "kernel: duas threads de mesma prioridade que não esperam: a primeira roda e a segunda não recebe fatia (contagens %u e %u)", cnt[0], cnt[1]);
    SCHED_FREE(ta); SCHED_FREE(tb);
    ta = SCHED(0x100, 0, 0x30); tb = SCHED(0x100, 1, 0x30);
    SCHED_RUN();
    CHECK(cnt[0] > 100 && cnt[1] > 100 && (cnt[0] > cnt[1] ? cnt[0] - cnt[1] : cnt[1] - cnt[0]) <= 1, "kernel: dormir zero cede a vez à outra thread de mesma prioridade (contagens %u e %u)", cnt[0], cnt[1]);
    SCHED_FREE(ta); SCHED_FREE(tb);
    ta = SCHED(0x000, 0, 0x30); tb = SCHED(0x000, 1, 0x30); tc = SCHED(0x200, 2, 0x20);
    SCHED_RUN();
    CHECK(cnt[2] > 5 && cnt[0] > 1000 && cnt[1] == 0, "kernel: uma thread melhor que acorda interrompe a primeira, que volta na frente da irmã (contagens %u, %u e %u)", cnt[0], cnt[1], cnt[2]);
    SCHED_FREE(ta); SCHED_FREE(tb); SCHED_FREE(tc);
    tc = SCHED(0x300, 2, 0x30); ta = SCHED(0x000, 0, 0x30);
    SCHED_RUN();
    CHECK(cnt[2] == 1 && cnt[0] > 1000, "kernel: a thread que acorda de uma espera vai para o fim da fila e não interrompe a de mesma prioridade que está rodando (contagens %u e %u)", cnt[2], cnt[0]);
    SCHED_FREE(ta); SCHED_FREE(tc);
    /* a thread melhor que acorda assume no meio da fatia: quem sinaliza já encontra o trabalho feito na linha seguinte (o Ultra Moon parava na tela de troca sem isso) e não perde o resto da fatia */
    static const uint32_t ASK[] = {0xE1A04000, 0xE5945100, 0xE1A00005, 0xEF000018, 0xE5941004, 0xE5841008, 0xE1A00005, 0xEF000018, 0xE5941004, 0xE584100C, /* sinaliza e lê a resposta, duas vezes */
                                   0xE5942000, 0xE2822001, 0xE5842000, 0xE1A00005, 0xEF000018, 0xEAFFFFF9};                                                 /* e segue contando e sinalizando */
    static const uint32_t WORK[] = {0xE1A04000, 0xE5945100, 0xE1A00005, 0xE3E02000, 0xE3E03000, 0xEF000024, 0xE5941004, 0xE2811001, 0xE5841004, 0xEAFFFFF7}; /* espera o evento e conta uma resposta */
    memcpy(sbuf + 0x400, ASK, sizeof ASK);
    memcpy(sbuf + 0x500, WORK, sizeof WORK);
    KObj *work = kobj_new(n, KT_EVENT);
    uint32_t work_h = work ? kobj_handle(n, work) : 0;
    memcpy(sbuf + 0x1100, &work_h, 4);
    ta = SCHED(0x400, 0, 0x30); tc = SCHED(0x500, 0, 0x20);
    SCHED_RUN();
    CHECK(work_h && cnt[2] == 1 && cnt[3] == 2, "kernel: a thread melhor que acorda responde antes da linha seguinte de quem a acordou (respostas vistas %u e %u)", cnt[2], cnt[3]);
    CHECK(cnt[0] > 50000 && cnt[1] >= cnt[0], "kernel: ser interrompida não custa o resto da fatia (contagens %u e %u)", cnt[0], cnt[1]);
    SCHED_FREE(ta); SCHED_FREE(tc);
    tc = SCHED(0x500, 0, 0x30); ta = SCHED(0x400, 0, 0x30); /* a que trabalha espera primeiro */
    SCHED_RUN();
    CHECK(cnt[0] > 1000 && cnt[1] == 0, "kernel: a thread de mesma prioridade que acorda não interrompe quem a acordou (contagens %u e %u)", cnt[0], cnt[1]);
    SCHED_FREE(ta); SCHED_FREE(tc);
    if (work_h) { n->handles[work_h - 0x1000u] = NULL; free(work); }
    #undef SCHED
    #undef SCHED_RUN
    #undef SCHED_FREE
    n->thread[0].state = (int)main_state;
    n->thread[0].wake_at = ~(uint64_t)0;
  }

  /* ---- idioma do console (--lang): o bloco 0x000A0002 do cfg:u */
  {
    KObj *cf = conn(n, "cfg:u");
    uint32_t cl[IPC_WORDS];
    #define LANG_NOW() (cl[0] = 0x00010082, cl[1] = 1, cl[2] = 0x000A0002, cl[3] = (1u << 4) | 0xC, cl[4] = BUF + 0x400, sys_write(n, BUF + 0x400, "\xEE", 1), req(n, cf, cl), (int)(sys_rd32(n, BUF + 0x400) & 0xFF))
    CHECK(LANG_NOW() == 1, "idioma: o padrão é o inglês");
    CHECK(n3ds_set_language(n, "fr") && LANG_NOW() == 2, "idioma: --lang fr dá 2 (francês)");
    CHECK(n3ds_set_language(n, "JA") && LANG_NOW() == 0, "idioma: o código vale em maiúsculas e o japonês é 0 (não se confunde com o padrão)");
    CHECK(n3ds_set_language(n, "tw") && LANG_NOW() == 11, "idioma: tw (chinês tradicional) é o 11, o último");
    CHECK(!n3ds_set_language(n, "xx") && !n3ds_set_language(n, "") && !n3ds_set_language(n, "eng") && !n3ds_set_language(n, NULL) && LANG_NOW() == 11, "idioma: código inválido é recusado e não muda nada");
    static const char *const LC[12] = {"ja", "en", "fr", "de", "it", "es", "zh", "ko", "nl", "pt", "ru", "tw"};
    bool all = true;
    for (int k = 0; k < 12; k++) if (!n3ds_set_language(n, LC[k]) || LANG_NOW() != k) all = false;
    CHECK(all, "idioma: cada um dos 12 códigos dá o seu valor, de 0 a 11");
    /* a região (SecureInfoGetRegion, comando 2, e GetRegionCanadaUSA, comando 4) acompanha o idioma: o Sun só mostra o japonês, o coreano e os chineses se a região for a do idioma
     * (0 Japão, 1 Américas, 2 Europa, 4 China, 5 Coreia, 6 Taiwan) */
    static const struct { const char *code; int region; } RG[] = {{"en", 1}, {"fr", 1}, {"es", 1}, {"pt", 1}, {"ja", 0}, {"de", 2}, {"it", 2}, {"nl", 2}, {"ru", 2}, {"zh", 4}, {"ko", 5}, {"tw", 6}};
    int rerr = 0;
    for (size_t k = 0; k < sizeof RG / sizeof RG[0]; k++) {
      n3ds_set_language(n, RG[k].code);
      cl[0] = 0x00020000; req(n, cf, cl);
      int r2 = (int)cl[2];
      cl[0] = 0x00040000; req(n, cf, cl);
      int r4 = (int)cl[2];
      if (r2 != RG[k].region || r4 != (RG[k].region == 1)) { rerr++; CHECK(0, "idioma: %s deu região %d e \"Canadá/EUA\" %d, esperado %d e %d", RG[k].code, r2, r4, RG[k].region, RG[k].region == 1); }
    }
    CHECK(rerr == 0, "idioma: a região acompanha o idioma nos 12 códigos (%d errados)", rerr);
    n->cfg_lang_set = false;
    cl[0] = 0x00020000; req(n, cf, cl);
    CHECK(cl[2] == 1, "idioma: sem --lang a região é a das Américas");
    cl[0] = 0x00040000; req(n, cf, cl);
    CHECK(cl[2] == 1, "idioma: sem --lang o console é do Canadá ou dos EUA");
    #undef LANG_NOW
  }

  /* ---- fs:USER */
  KObj *fs = conn(n, "fs:USER");
  CHECK(fs != NULL, "fs:USER existe");
  uint32_t r = 0, got = 0;
  uint8_t zeros[12] = {0}, buf[64];
  KObj *f = fs_open_direct(n, fs, 3, 2, zeros, 12, &r);
  CHECK(f && f->f_size == n->ncch.romfs_l3_size && f->f_size == 0x1000, "archive 3 com caminho binário: o RomFS inteiro, sem os níveis de hash (%llu bytes)", f ? (unsigned long long)f->f_size : 0ull);
  CHECK(f && file_read(n, f, 0, 0x28, BUF + 0x200, &got) == 0 && got == 0x28 && sys_rd32(n, BUF + 0x200) == 0x28, "leitura do cabeçalho do nível 3 (0x28)");
  CHECK(f && file_read(n, f, 0x100, 5, BUF + 0x300, &got) == 0 && got == 5 && sys_read(n, BUF + 0x300, buf, 5) && !memcmp(buf, "HELLO", 5), "leitura dos dados do arquivo pelo deslocamento do RomFS");
  CHECK(f && file_read(n, f, 0xFFE, 100, BUF + 0x300, &got) == 0 && got == 2, "leitura além do fim devolve só o que sobra (%u)", got);
  CHECK(f && file_read(n, f, 0x2000, 16, BUF + 0x300, &got) == 0 && got == 0, "leitura depois do fim devolve 0 bytes");
  if (f) { /* o cartão demora: quem pede dorme até os dados chegarem, e as outras threads trabalham (sem isso o Ultra Sun parava no Photo Club e no Hall da Fama) */
    Thread *old = n->running, *t = &n->thread[MAX_THREADS - 1], keep = *t;
    static const uint32_t LEN[3] = {5, 0x800, 0x1000}, GOT[3] = {5, 0x800, 0xF00}; /* a última passa do fim do arquivo: conta o que veio */
    for (int k = 0; k < 3; k++) {
      memset(t, 0, sizeof *t);
      t->used = true; t->wake_at = ~(uint64_t)0; t->id = 9999; t->prio = 0x30;
      n->running = t;
      uint32_t rr = file_read(n, f, 0x100, LEN[k], BUF + 0x300, &got);
      double ms = (double)(int64_t)(t->wake_at - n->now) / 268111.856, want = 0.6 + 95e-6 * GOT[k];
      CHECK(rr == 0 && got == GOT[k] && t->state == TS_SLEEP && ms > want - 0.001 && ms < want + 0.001, "a leitura de %u bytes faz a thread dormir %.3f ms (esperado %.3f)", GOT[k], ms, want);
    }
    uint32_t sz[IPC_WORDS] = {0x08040000};
    memset(t, 0, sizeof *t); t->used = true; t->wake_at = ~(uint64_t)0; t->state = TS_READY; n->running = t;
    CHECK(req(n, f, sz) == 0 && t->state == TS_READY, "...e perguntar o tamanho não espera pelo cartão");
    *t = keep; n->running = old;
  }
  uint32_t size_cmd[IPC_WORDS] = {0x08040000};
  CHECK(f && req(n, f, size_cmd) == 0 && size_cmd[2] == 0x1000 && size_cmd[3] == 0, "GetSize");

  f = fs_open_direct(n, fs, 3, 3, "/hello.txt", 10, &r);
  CHECK(f && f->f_size == 5 && file_read(n, f, 0, 5, BUF + 0x300, &got) == 0 && sys_read(n, BUF + 0x300, buf, 5) && !memcmp(buf, "HELLO", 5), "caminho ASCII dentro do RomFS");
  f = fs_open_direct(n, fs, 3, 3, "/dir/a.bin", 10, &r);
  CHECK(f && f->f_size == 4, "caminho ASCII numa subpasta");
  f = fs_open_direct(n, fs, 3, 3, "/nao-existe", 11, &r);
  CHECK(!f && r == 0xC8804464u, "arquivo que não existe: erro de não encontrado (%08X)", r);
  f = fs_open_direct(n, fs, 3, 3, "/dir", 4, &r);
  CHECK(!f && r == 0xC8804464u, "uma pasta não abre como arquivo");
  f = fs_open_direct(n, fs, 4, 3, "/main", 5, &r);
  CHECK(!f && r == 0xC8A04554u, "o archive de save sem formatar: erro de não formatado");

  uint8_t selfpath[12] = {2, 0, 0, 0, '.', 'c', 'o', 'd', 'e', 0, 0, 0}; /* NCCH próprio: tipo 2 = arquivo do ExeFS, nome de 8 caracteres */
  f = fs_open_direct(n, fs, 0x2345678A, 2, selfpath, 12, &r);
  CHECK(f && f->f_size == 0x3000 && file_read(n, f, 0, 4, BUF + 0x300, &got) == 0 && sys_rd32(n, BUF + 0x300) == 0xE3A0002A, ".code do ExeFS pelo NCCH próprio (SelfNCCH)");
  selfpath[4] = 'x';
  f = fs_open_direct(n, fs, 0x2345678A, 2, selfpath, 12, &r);
  CHECK(!f && r == 0xC8804464u, "arquivo do ExeFS que não existe");
  uint8_t selfrom[12] = {0};
  f = fs_open_direct(n, fs, 0x2345678A, 2, selfrom, 12, &r);
  CHECK(f && f->f_size == 0x1000, "SelfNCCH tipo 0: o RomFS inteiro");

  uint32_t oa[IPC_WORDS] = {0x080C00C2, 3, 1, 1, 0x4802, BUF + 0x100};
  CHECK(req(n, fs, oa) == 0 && oa[2] >= 1, "OpenArchive devolve um handle");
  uint32_t slot = oa[2];
  sys_write(n, BUF, "/hello.txt", 10);
  uint32_t of[IPC_WORDS] = {0x08020280, 0, slot, 0, 3, 10, 1, 0, (10 << 14) | 2, BUF};
  CHECK(req(n, fs, of) == 0 && kobj_get(n, of[3], KT_SESSION) && kobj_get(n, of[3], KT_SESSION)->f_size == 5, "OpenFile dentro de um archive aberto");
  uint32_t ca[IPC_WORDS] = {0x080E0080, slot, 0};
  CHECK(req(n, fs, ca) == 0, "CloseArchive");
  uint32_t of2[IPC_WORDS] = {0x08020280, 0, slot, 0, 3, 10, 1, 0, (10 << 14) | 2, BUF};
  CHECK(req(n, fs, of2) != 0, "depois de fechar, o handle do archive não vale mais");

  /* ---- fs:USER: arquivo de um título do sistema (não vem na ROM): RomFS vazio sintético */
  {
    uint8_t ap[16] = {0x02, 0x03, 0x01, 0x00, 0xDB, 0x00, 0x04, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 1, 0, 0, 0};
    sys_write(n, BUF + 0x200, ap, 16);
    uint32_t od[IPC_WORDS] = {0x08030204, 0, 0x2345678A, 2, 16, 2, 20, 1, 0, 0x00040802, BUF + 0x200, 0x00050002, BUF + 0x300};
    CHECK(req(n, fs, od) == 0, "fs: OpenFileDirectly de um título do sistema abre");
    KObj *sf = kobj_get(n, od[3], KT_SESSION);
    CHECK(sf && sf->f_data && sf->f_size >= 0x58 && sys_rd32_host(sf->f_data) == 0x28, "fs: o arquivo do sistema é um RomFS sintético com cabeçalho de 0x28 bytes");
    uint32_t got2 = 0;
    CHECK(sf && file_read(n, sf, 0, 4, BUF + 0x400, &got2) == 0 && got2 == 4 && sys_rd32(n, BUF + 0x400) == 0x28, "fs: o cabeçalho do RomFS sintético");
  }

  /* ---- cfg:u */
  KObj *cfg = conn(n, "cfg:u");
  uint32_t lang[IPC_WORDS] = {0x00010082, 1, 0x000A0002, (1 << 4) | 0xC, BUF + 0x400};
  sys_write(n, BUF + 0x400, "\x77", 1);
  CHECK(req(n, cfg, lang) == 0 && sys_read(n, BUF + 0x400, buf, 1) && buf[0] == 1, "cfg:u: o idioma é o inglês (1)");
  uint32_t other[IPC_WORDS] = {0x00010082, 4, 0x00130000, (4 << 4) | 0xC, BUF + 0x400};
  sys_write(n, BUF + 0x400, "\x55\x55\x55\x55", 4);
  CHECK(req(n, cfg, other) == 0 && sys_rd32(n, BUF + 0x400) == 0, "cfg:u: um bloco desconhecido vem zerado");
  uint32_t ctry[IPC_WORDS] = {0x00010082, 4, 0x000B0000, (4 << 4) | 0xC, BUF + 0x400};
  CHECK(req(n, cfg, ctry) == 0 && sys_rd32(n, BUF + 0x400) == 0x31020000, "cfg:u: o bloco do país traz o estado no byte 2 e o país (49, Estados Unidos) no 3");
  uint32_t reg[IPC_WORDS] = {0x00020000};
  CHECK(req(n, cfg, reg) == 0 && reg[2] == 1, "cfg:u: região dos EUA");
  { /* páginas de configuração e compartilhada: versão do kernel, ganho do relógio e a hora do PC em milissegundos desde 1900 */
    uint64_t ms = (uint64_t)sys_rd32(n, 0x1FF81040) | ((uint64_t)sys_rd32(n, 0x1FF81044) << 32);
    long zone = 0;
    pn_gmtoff(time(NULL), &zone);
    uint64_t utc_ms = (uint64_t)time(NULL) * 1000 + 2208988800000ull, pc_ms = utc_ms + (uint64_t)((int64_t)zone * 1000);
    CHECK(sys_rd32(n, 0x1FF80000) == 0x023A0000 && sys_rd32(n, 0x1FF81050) == 268111856u && sys_rd32(n, 0x1FF81000) == 1, "páginas do sistema: versão do kernel e ganho do relógio");
    CHECK(ms + 120000ull > pc_ms && ms < pc_ms + 120000ull, "página compartilhada: a data e a hora são as locais do PC, com o fuso (desde 1900)");
    n3ds_set_clock(n, 86400, true);
    ms = (uint64_t)sys_rd32(n, 0x1FF81040) | ((uint64_t)sys_rd32(n, 0x1FF81044) << 32);
    CHECK(ms > utc_ms + 86400000ull - 120000ull && ms < utc_ms + 86400000ull + 120000ull, "o deslocamento do relógio (--clock) entra na página compartilhada");
    n3ds_set_clock_at(n, 86400, true, 1000000000);                  /* com o instante do PC dado, o valor é exato: nada lê o relógio do computador */
    ms = (uint64_t)sys_rd32(n, 0x1FF81040) | ((uint64_t)sys_rd32(n, 0x1FF81044) << 32);
    CHECK(ms == (1000000000ull + 86400ull) * 1000ull + 2208988800000ull, "n3ds_set_clock_at: o deslocamento soma ao instante dado, em milissegundos desde 1900");
    n3ds_set_clock_at(n, 86400, false, 1000000000);
    ms = (uint64_t)sys_rd32(n, 0x1FF81040) | ((uint64_t)sys_rd32(n, 0x1FF81044) << 32);
    pn_gmtoff(1000000000, &zone);
    CHECK(ms == (uint64_t)(1000000000ll + zone) * 1000ull + 2208988800000ull, "n3ds_set_clock_at: sem horário específico vale a hora local do PC, e o deslocamento é ignorado");
    { /* o relógio do jogo acompanha o do PC quando o jogo não anda no tempo real */
      const uint64_t t0 = n->now;
      const int64_t h0 = 1000000000000ll;
      int64_t host = h0, prev = 0, pior = 0, volta = 0;
      n3ds_set_clock_at(n, 0, true, h0 / 1000);
      for (int f = 0; f < 3600; f++) { /* 60 s de jogo a 4x: 15 s no PC */
        n3ds_clock_sync(n, host);
        n->now += ARM11_HZ / 60;
        int64_t c = n3ds_clock_now(n);
        if (f % 4 == 3) host += 1000 / 60 + (f % 12 == 3 ? 0 : 1);
        if (c < prev) volta++;
        prev = c;
        if (f > 60 && llabs(c - host) > pior) pior = llabs(c - host);
      }
      CHECK(pior < 300 && !volta, "relógio a 4x: segue a hora do PC (diferença máxima %lld ms) e nunca anda para trás (%lld vezes)", (long long)pior, (long long)volta);
      host += 600000; /* 10 minutos com o menu aberto */
      n->now += ARM11_HZ / 4;
      n3ds_clock_sync(n, host);
      CHECK(llabs(n3ds_clock_now(n) - host) < 5, "relógio: depois de uma pausa ele pula para a hora do PC");
      uint32_t sel = sys_rd32(n, 0x1FF81000);
      for (int f = 0; f < 600; f++) { n->now += ARM11_HZ / 60; if (f % 3) host += 17; else host += 16; n3ds_clock_sync(n, host); }
      CHECK(sys_rd32(n, 0x1FF81000) - sel <= 2 && llabs(n3ds_clock_now(n) - host) < 60, "relógio a 1x: anda sozinho, sem correção a cada quadro");
      host -= 3600000; /* o relógio do PC foi atrasado em 1 hora */
      n->now += ARM11_HZ / 4;
      n3ds_clock_sync(n, host);
      CHECK(llabs(n3ds_clock_now(n) - host) < 5, "relógio: uma mudança grande no relógio do PC vale na hora");
      n->now = t0;
      sys_wr32(n, 0x1FF81000, 1);
      uint32_t hz = ARM11_HZ, zero = 0; memcpy(n->kmem + 0x1050, &hz, 4); memcpy(n->kmem + 0x1054, &zero, 4);
    }
    n3ds_set_clock(n, 0, false);
  }
  uint32_t ster[IPC_WORDS] = {0x00010082, 32, 0x00050005, (32 << 4) | 0xC, BUF + 0x400};
  sys_write(n, BUF + 0x400, "UUUU", 4);
  CHECK(req(n, cfg, ster) == 0 && sys_rd32(n, BUF + 0x400) == 0x42780000 && sys_rd32(n, BUF + 0x40C) == 0x423851EC && sys_rd32(n, BUF + 0x41C) == 0x41AC8F5C, "cfg:u: os ajustes estereoscópicos (8 floats) não vêm zerados");
  { /* sem vaga: a de uma thread que terminou (e sem handle aberto) é reaproveitada, senão o jogo que cria threads o tempo todo para no 64º */
    int filled[MAX_THREADS], nf = 0;
    for (int i = 0; i < MAX_THREADS; i++) if (!n->thread[i].used) { n->thread[i].used = true; n->thread[i].state = TS_DEAD; n->thread[i].obj = NULL; filled[nf++] = i; }
    Thread *nt = kernel_create_thread(n, 0x00100000, 0, VA_STACK_TOP, 0x30, 0);
    CHECK(nf > 0 && nt != NULL, "kernel: com a tabela cheia de threads mortas, criar outra reaproveita uma vaga");
    if (nt) { int slot = (int)((nt->tls_va - VA_TLS) / TLS_SLOT); n->tls_used[slot] = 0; free(nt->obj); nt->obj = NULL; nt->used = false; nt->state = TS_DEAD; }
    for (int i = 0; i < nf; i++) { n->thread[filled[i]].used = false; }
  }

  /* ---- fs:USER: o cartão SD existe (os jogos de 7ª geração dão erro fatal sem ele) */
  uint32_t sd[IPC_WORDS] = {0x08170000};
  CHECK(req(n, fs, sd) == 0 && sd[2] == 1, "fs:USER: IsSdmcDetected diz que há cartão");

  /* ---- dsp::DSP: o protocolo do pipe 2 que o jogo usa para ligar o áudio */
  KObj *dsp = conn(n, "dsp::DSP");
  uint32_t ldc[IPC_WORDS] = {0x001100C2, 0xC25C, 0xFF, 0xFF, 0, 0};
  CHECK(req(n, dsp, ldc) == 0 && ldc[2] == 1, "dsp: LoadComponent diz que carregou");
  uint32_t ev[IPC_WORDS] = {0x00150082, 2, 2, 0, 0};
  KObj *dspev = kobj_new(n, KT_EVENT);
  dspev->reset = RESET_ONESHOT;
  ev[4] = khandle(n, dspev);
  CHECK(req(n, dsp, ev) == 0 && n->dsp_pipe_ev[2] == dspev, "dsp: RegisterInterruptEvents guarda o evento do canal 2");
  CHECK(dspev->refs == 2, "dsp: o evento do canal 2 tem a referência do motor, além da do handle (referências: %d)", (int)dspev->refs);
  uint32_t sem[IPC_WORDS] = {0x00160000};
  CHECK(req(n, dsp, sem) == 0 && kobj_get(n, sem[3], KT_EVENT), "dsp: GetSemaphoreEventHandle devolve um evento");
  { /* chamado de novo, devolve outro handle para o mesmo evento; fechar um deles não pode liberar o evento que o outro e o motor ainda usam (o ASan achou o uso depois de liberar num fuzz do IPC) */
    uint32_t sem2[IPC_WORDS] = {0x00160000};
    CHECK(req(n, dsp, sem2) == 0 && sem2[3] != sem[3] && kobj_get(n, sem2[3], KT_EVENT) == kobj_get(n, sem[3], KT_EVENT) && n->dsp_sem == kobj_get(n, sem[3], KT_EVENT), "dsp: GetSemaphoreEventHandle de novo dá outro handle para o mesmo evento");
    Cpu cc;
    cpu_reset(&cc, n);
    cc.r[0] = sem[3];
    kernel_svc(&cc, 0x23);
    CHECK(cc.r[0] == 0 && kobj_get(n, sem2[3], KT_EVENT) == n->dsp_sem && n->dsp_sem->refs == 2, "dsp: fechar um handle do semáforo deixa o evento vivo para o outro handle e para o motor (referências: %d)", n->dsp_sem ? (int)n->dsp_sem->refs : -1);
    sem[3] = sem2[3];
  }
  uint32_t rsz[IPC_WORDS] = {0x000F0080, 2, 0};
  CHECK(req(n, dsp, rsz) == 0 && rsz[2] == 0, "dsp: antes do comando de inicialização o pipe está vazio");
  uint32_t wp[IPC_WORDS] = {0x000D0082, 2, 4, 0, 0};
  CHECK(req(n, dsp, wp) == 0 && dspev->signaled, "dsp: escrever no pipe 2 dispara a interrupção");
  CHECK(req(n, dsp, rsz) == 0 && rsz[2] == 32, "dsp: o pipe tem 32 bytes para ler");
  uint32_t rp[80] = {0x001000C0, 2, 0, 0x10002}; /* o jogo manda 0x10002: só os 16 bits baixos são o tamanho */
  rp[64] = (2 << 14) | 2; rp[65] = BUF + 0x500;
  CHECK(req(n, dsp, rp) == 0 && rp[2] == 2 && (sys_rd32(n, BUF + 0x500) & 0xFFFF) == 0x000F, "dsp: a primeira leitura devolve a contagem (15)");
  uint32_t rp2[80] = {0x001000C0, 2, 0, 0x1E};
  rp2[64] = (0x1E << 14) | 2; rp2[65] = BUF + 0x520;
  CHECK(req(n, dsp, rp2) == 0 && rp2[2] == 0x1E && (sys_rd32(n, BUF + 0x520) & 0xFFFF) == 0xBFFF, "dsp: a segunda leitura devolve os 15 endereços");
  { /* canal 3: o pipe binário do decodificador AAC (pedido de 0x20 bytes, resposta de 0x20 bytes); cada chamada usa um vetor novo porque a resposta sobrescreve o pedido */
    KObj *e3 = kobj_new(n, KT_EVENT);
    e3->reset = RESET_ONESHOT;
    uint32_t ev3[IPC_WORDS] = {0x00150082, 2, 3, 0, khandle(n, e3)};
    CHECK(req(n, dsp, ev3) == 0 && n->dsp_pipe_ev[3] == e3, "dsp: RegisterInterruptEvents guarda o evento do canal 3");
    uint32_t r3a[IPC_WORDS] = {0x000F0080, 3, 0};
    CHECK(req(n, dsp, r3a) == 0 && r3a[2] == 0, "dsp: antes do primeiro pedido o pipe 3 está vazio");
    const uint32_t init[8] = {0x00000001, 0, 1, 0xFFFFFFFFu, 1, 0, 1, 0x20};           /* codec 1 (AAC), comando 0 (Init) */
    sys_write(n, BUF + 0x600, init, 32);
    uint32_t w3a[IPC_WORDS] = {0x000D0082, 3, 0x20, 0, BUF + 0x600};
    e3->signaled = 0;
    CHECK(req(n, dsp, w3a) == 0 && e3->signaled, "dsp: escrever no pipe 3 dispara a interrupção do canal 3");
    uint32_t r3b[IPC_WORDS] = {0x000F0080, 3, 0};
    CHECK(req(n, dsp, r3b) == 0 && r3b[2] == 32, "dsp: a resposta do canal 3 tem 32 bytes");
    uint32_t rd3[80] = {0x001000C0, 3, 0, 0x20};
    rd3[64] = (0x20 << 14) | 2; rd3[65] = BUF + 0x640;
    CHECK(req(n, dsp, rd3) == 0 && rd3[2] == 0x20 && sys_rd32(n, BUF + 0x640) == 0x00000001 && sys_rd32(n, BUF + 0x644) == 0, "dsp: o Init é respondido com o resultado sucesso (word 1 = 0)");
    uint32_t r3c[IPC_WORDS] = {0x000F0080, 3, 0};
    CHECK(req(n, dsp, r3c) == 0 && r3c[2] == 0, "dsp: lida a resposta, o pipe 3 fica vazio");
    const uint32_t dec[8] = {0x00010001, 0x17537FF4, 0x20100000, 0x12C, 0x20200000, 0x20200800, 0, 0}; /* comando 1: decodificar 0x12C bytes; o word 1 é lixo no pedido */
    sys_write(n, BUF + 0x600, dec, 32);
    memset(n->fcram + 0x200000, 0x55, 0x2000);                                          /* as duas saídas (2 x 2048 bytes) e o que vem depois */
    uint32_t w3b[IPC_WORDS] = {0x000D0082, 3, 0x20, 0, BUF + 0x600};
    CHECK(req(n, dsp, w3b) == 0, "dsp: o pedido de decodificação é aceito");
    uint32_t rd4[80] = {0x001000C0, 3, 0, 0x20};
    rd4[64] = (0x20 << 14) | 2; rd4[65] = BUF + 0x680;
    CHECK(req(n, dsp, rd4) == 0 && sys_rd32(n, BUF + 0x684) == 0 && sys_rd32(n, BUF + 0x688) == 0 && sys_rd32(n, BUF + 0x68C) == 2 && sys_rd32(n, BUF + 0x690) == 0x12C && sys_rd32(n, BUF + 0x69C) == 1024,
          "dsp: a decodificação responde sucesso, 48 kHz, 2 canais, o tamanho do pedido e 1.024 amostras");
    CHECK(n->fcram[0x200000] == 0 && n->fcram[0x200FFF] == 0 && n->fcram[0x201000] == 0x55, "dsp: as duas saídas (2 x 2048 bytes) ficam em silêncio e o que vem depois não é tocado");
    { /* o mesmo pedido com três quadros AAC de verdade: as saídas levam o som e a resposta diz a taxa e as amostras */
      uint32_t tam = 0;
      for (int k = 0; k < 3; k++) tam += (AAC_A[tam + 3] & 3u) << 11 | (uint32_t)AAC_A[tam + 4] << 3 | AAC_A[tam + 5] >> 5;
      memcpy(n->fcram + 0x100000, AAC_A, tam);
      memset(n->fcram + 0x200000, 0x55, 0x8000);
      uint32_t p[8] = {0x00000001, 0, 0, 0, 0, 0, 0, 0};
      uint8_t resp[32];
      dsp_aac_request(n, (const uint8_t *)p, resp);                                      /* Init: esquece o que veio antes */
      p[0] = 0x00010001; p[2] = 0x20100000; p[3] = tam; p[4] = 0x20200000; p[5] = 0x20204000;
      dsp_aac_request(n, (const uint8_t *)p, resp);
      uint32_t r[8];
      memcpy(r, resp, 32);
      CHECK(r[1] == 0 && r[2] == 1 && r[3] == 2 && r[4] == tam && r[7] == 3072, "dsp: três quadros AAC de 44,1 kHz (taxa %u, canais %u, amostras %u)", r[2], r[3], r[7]);
      int pior = 0;
      for (int k = 0; k < 2048; k += 16) for (int c = 0; c < 2; c++) {
        int16_t v; memcpy(&v, n->fcram + 0x200000 + 0x4000 * c + 2 * (1024 + k), 2);
        int d = abs(v - PCM_A[k / 16 * 2 + c]); if (d > pior) pior = d;
      }
      CHECK(pior <= 2 && n->fcram[0x201800] == 0x55 && n->fcram[0x205800] == 0x55, "dsp: o som AAC chega às duas saídas, sem passar do fim (diferença %d)", pior);
    }
    const uint32_t other[8] = {0x00000002, 0, 0, 0, 0, 0, 0, 0};                        /* outro codec */
    sys_write(n, BUF + 0x600, other, 32);
    uint32_t w3c[IPC_WORDS] = {0x000D0082, 3, 0x20, 0, BUF + 0x600};
    uint32_t rd5[80] = {0x001000C0, 3, 0, 0x20};
    rd5[64] = (0x20 << 14) | 2; rd5[65] = BUF + 0x6C0;
    CHECK(req(n, dsp, w3c) == 0 && req(n, dsp, rd5) == 0 && sys_rd32(n, BUF + 0x6C4) == 1, "dsp: outro codec responde com o resultado erro (1)");
    uint32_t rdz[IPC_WORDS] = {0x000F0080, 2, 0};
    CHECK(req(n, dsp, rdz) == 0 && rdz[2] == 0, "dsp: o pipe 2 não foi mexido pelo canal 3");
  }
  uint32_t cv[IPC_WORDS] = {0x000C0040, 0xBFFF};
  CHECK(req(n, dsp, cv) == 0 && cv[2] == 0x1FF40000u + 0x17FFE, "dsp: ConvertProcessAddressFromDspDram (endereço em palavras de 16 bits)");
  CHECK(mem_is_mapped(n, VA_DSPRAM) && mem_is_mapped(n, VA_VRAM), "a RAM do DSP e a VRAM estão mapeadas");

  /* ---- cfg:u: um bloco grande não é recusado (o jogo pede 0x800 bytes) */
  uint32_t big[IPC_WORDS] = {0x00010082, 0x800, 0x000B0001, (0x800 << 4) | 0xC, BUF + 0x1000};
  sys_write(n, BUF + 0x1000, "UUUU", 4);
  CHECK(req(n, cfg, big) == 0 && sys_rd32(n, BUF + 0x1000) == 0x006E0055 && sys_rd32(n, BUF + 0x1100) == 0, "cfg:u: o bloco de 0x800 bytes (nome do país) traz \"Un\" em UTF-16 e o resto zerado");
  uint32_t huge[IPC_WORDS] = {0x00010082, 0x2000, 0x000B0001, (0x2000 << 4) | 0xC, BUF + 0x1000};
  CHECK(req(n, cfg, huge) == 0xE0E01BF2u, "cfg:u: acima de 0x1000 bytes é recusado");

  /* ---- ptm:u: o estado do aparelho e o histórico de passos (o jogo pede as últimas 24 horas e conta com o buffer preenchido, não com o lixo da pilha) */
  KObj *ptm = conn(n, "ptm:u");
  uint32_t shell[IPC_WORDS] = {0x00060000};
  CHECK(req(n, ptm, shell) == 0 && shell[2] == 1, "ptm:u: a tampa está aberta");
  uint32_t batt[IPC_WORDS] = {0x00070000};
  CHECK(req(n, ptm, batt) == 0 && batt[2] == 5, "ptm:u: a bateria está cheia (5)");
  uint32_t steps[IPC_WORDS] = {0x000B00C2, 24, 0x33E4F400, 0xC5, (48 << 4) | 0xC, BUF + 0x1200};
  { uint8_t lixo[64]; memset(lixo, 0x55, sizeof lixo); sys_write(n, BUF + 0x1200, lixo, sizeof lixo); }
  CHECK(req(n, ptm, steps) == 0 && sys_rd32(n, BUF + 0x1200) == 0 && sys_rd32(n, BUF + 0x122C) == 0 && sys_rd32(n, BUF + 0x1230) == 0x55555555 && steps[3] == BUF + 0x1200,
        "ptm:u: o histórico de 24 horas (48 bytes) vem zerado, sem passar do tamanho do buffer");
  uint32_t total[IPC_WORDS] = {0x000C0000, 0xAAAAAAAA, 0xBBBBBBBB};
  CHECK(req(n, ptm, total) == 0 && total[2] == 0, "ptm:u: a contagem total de passos é zero");

  /* ---- frd:u: sem conta de amigos; a chave de amigo vem zerada mesmo que o buffer tenha lixo */
  KObj *frd = conn(n, "frd:u");
  uint32_t fk[IPC_WORDS] = {0x00050000, 0, 0xAAAAAAAA, 0xBBBBBBBB, 0xCCCCCCCC, 0xDDDDDDDD};
  CHECK(req(n, frd, fk) == 0 && fk[2] == 0 && fk[3] == 0 && fk[4] == 0 && fk[5] == 0, "frd:u: GetMyFriendKey zerada");
  uint32_t fl[IPC_WORDS] = {0x00010000};
  CHECK(req(n, frd, fl) == 0 && fl[2] == 0, "frd:u: HasLoggedIn = não");

  /* ---- gsp::Gpu: a fila de interrupções na memória compartilhada */
  KObj *gsp = conn(n, "gsp::Gpu");
  KObj *gev = kobj_new(n, KT_EVENT);
  gev->reset = RESET_ONESHOT;
  uint32_t rg[IPC_WORDS] = {0x00130042, 1, 0, khandle(n, gev)};
  CHECK(req(n, gsp, rg) == 0 && n->gsp_shm && n->gsp_event == gev, "gsp: RegisterInterruptRelayQueue cria a memória compartilhada");
  CHECK(gev->refs == 2, "gsp: o motor guarda o evento de interrupção com a sua própria referência, além da do handle (referências: %d)", (int)gev->refs);
  { /* srv: o semáforo de notificações também tem a referência do motor e a do handle */
    KObj *sv = conn(n, "srv:");
    uint32_t en[IPC_WORDS] = {0x00020000};
    CHECK(sv && req(n, sv, en) == 0 && n->srv_notif_event && n->srv_notif_event->refs == 2 && kobj_get(n, en[3], KT_SEMAPHORE) == n->srv_notif_event, "srv: EnableNotification guarda o semáforo com a referência do motor e a do handle");
  }
  uint8_t *gq = n->gsp_shm;
  gq[0x800] = 0; gq[0x801] = 2;                 /* dois comandos GX pendentes */
  gq[0x820] = 2;                                 /* MemoryFill */
  gq[0x840] = 3;                                 /* DisplayTransfer */
  uint32_t trig[IPC_WORDS] = {0x000C0000};
  CHECK(req(n, gsp, trig) == 0 && gq[0x801] == 0 && gq[0x800] == 2, "gsp: TriggerCmdReqQueue consome a fila de comandos");
  CHECK(gq[1] == 0 && !gev->signaled && n->gsp_due > n->now, "gsp: as interrupções do GX ainda não saem no instante do comando (ficam agendadas)");
  n->now = n->gsp_due - 1; n->exited = false;  /* os testes de antes terminaram o processo; um ciclo antes do fim da GPU nada chegou */
  kernel_run(n, 1);
  CHECK(gq[1] == 0, "gsp: antes de a GPU terminar nada chega");
  n->exited = false;
  kernel_run(n, 1000);
  CHECK(gq[1] == 3 && gev->signaled && !n->gsp_due, "gsp: pouco depois do comando chegam PSC0, PSC1 e PPF (a GPU é rápida; esperar o fim do quadro dobrava o tempo de cada quadro do jogo)");
  services_vblank(n);
  CHECK(gq[1] == 5 && gev->signaled, "gsp: no fim do quadro chegam os dois VBlank (5 no total)");
  CHECK(gq[0xC] == 0 && gq[0xD] == 1 && gq[0xE] == 4 && gq[0xF] == 2 && gq[0x10] == 3, "gsp: ordem PSC0, PSC1, PPF, VBlank0, VBlank1 a partir de +0xC");
  gq[1] = 0x34; gev->signaled = 0;
  services_vblank(n);
  CHECK(gq[2] == 1 && !gev->signaled, "gsp: fila cheia marca o erro e não dispara o evento");

  /* ---- gsp::Gpu: a atualização de framebuffer que o jogo deixa na memória compartilhada é aplicada no VBlank */
  gq[1] = 0; gq[2] = 0;
  uint8_t *fu = gq + 0x240;                      /* tela inferior */
  fu[0] = 1; fu[1] = 1;                          /* entrada 1 ativa, flag "sujo" */
  uint32_t *fe = (uint32_t *)(fu + 4 + 0x1C);
  fe[1] = 0x18000000; fe[2] = 0x18100000; fe[3] = 0x2D0; fe[4] = 2;
  services_vblank(n);
  CHECK(fu[1] == 0 && n->fb[1].valid && n->fb[1].addr_left == 0x18000000 && n->fb[1].addr_right == 0x18100000 && n->fb[1].stride == 0x2D0 && n->fb[1].format == 2,
        "gsp: o VBlank limpa a flag e guarda o framebuffer da tela inferior");
  CHECK(!n->fb[0].valid, "gsp: a tela superior, sem atualização, não muda");

  /* ---- ldr:ro: um CRS e um CRO sintéticos, cada um com um símbolo que o outro importa */
  {
    static uint8_t img[0x1000];
    static uint8_t hostbuf[0x4000] __attribute__((aligned(4096)));
    mem_map(n, SRC_CRS, hostbuf, sizeof hostbuf, PERM_R | PERM_W);
    KObj *ro = conn(n, "ldr:ro");

    build_crs(img);
    sys_write(n, SRC_CRS, img, sizeof img);
    uint32_t ini[IPC_WORDS] = {0x000100C2, SRC_CRS, 0x1000, CRS_AT};
    CHECK(req(n, ro, ini) == 0 && n->ro_crs && n->ro_crs->base == CRS_AT, "ldr:ro: Initialize carrega o módulo estático");
    CHECK(sys_rd32(n, CRS_AT + 0x84) == CRS_AT + 0x200 && sys_rd32(n, CRS_AT + 0x210) == CRS_AT, "ldr:ro: o rebase do estático converte os deslocamentos mas deixa os segmentos");
    uint32_t ini2[IPC_WORDS] = {0x000100C2, SRC_CRS, 0x1000, CRS_AT};
    CHECK(req(n, ro, ini2) != 0, "ldr:ro: o módulo estático só inicializa uma vez");

    build_cro(img);
    sys_write(n, SRC_CRO, img, sizeof img);
    uint32_t lc[IPC_WORDS] = {0x000900C2, SRC_CRO, CRO_AT, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 1, 0};
    CHECK(req(n, ro, lc) == 0 && lc[2] == 0x1000, "ldr:ro: LoadCRO devolve o tamanho reservado");
    CHECK(sys_rd32(n, CRO_AT + 0x110) == CRS_AT + 0x40 + 8, "ldr:ro: o CRO importa o símbolo do estático (adendo somado)");
    CHECK(sys_rd32(n, CRS_AT + 0x80) == CRO_AT + 0x100 + 0x20 + 4, "ldr:ro: o estático recebe o símbolo que o CRO exporta");
    CHECK(sys_rd32(n, CRO_AT + 0x130) == BSS_VA + 4, "ldr:ro: relocação interna usa o segmento de bss");
    CHECK(sys_rd32(n, CRO_AT + 0x134) == BSS_VA + 4 - (CRO_AT + 0x134), "ldr:ro: relocação relativa (REL32)");
    CHECK(sys_rd32(n, CRO_AT + 0x138) == (0xEB000000u | (((0x200u - 0x138u - 8u) >> 2) & 0xFFFFFFu)), "ldr:ro: desvio ARM com 24 bits e a instrução preservada");
    CHECK(sys_rd32(n, CRO_AT + 0x13C) == (0x80000000u | (0x200u - 0x3Cu)), "ldr:ro: PREL31 preserva o bit alto");
    CHECK(sys_rd32(n, DATA_VA + 8) == CRO_AT + 0x100 + 0x10, "ldr:ro: relocação no segmento de dados cai no buffer do jogo");
    CHECK(sys_rd32(n, CRO_AT + 0x400 + 8) == CRO_AT + 0x100 + 0x10, "ldr:ro: e também na cópia original dos dados dentro da imagem (que o jogo recopia)");
    uint8_t dd[16];
    CHECK(sys_read(n, DATA_VA, dd, 16) && !memcmp(dd, "DADOS-DO", 8), "ldr:ro: o segmento de dados vai para o buffer do jogo");
    CHECK(sys_rd32(n, CRO_AT + 0x84) == CRO_AT + 0x200 && sys_rd32(n, CRO_AT + 0x21C) == DATA_VA && sys_rd32(n, CRO_AT + 0x210) == CRO_AT + 0x100, "ldr:ro: o rebase do CRO converte os deslocamentos e os segmentos");
    CHECK(sys_rd32(n, CRO_AT + 0x144) == CRS_AT + 0x50, "ldr:ro: a importação por índice recebe o símbolo da tabela de índices do exportador");
    CHECK(sys_rd32(n, CRO_AT + 0x148) == CRS_AT + 0x58 + 4, "ldr:ro: a importação anônima recebe o tag do exportador (adendo somado)");
    CHECK(sys_rd32(n, CRO_AT + 0x140) == 0xFFEEF7FFu, "ldr:ro: a relocação de BL do Thumb grava o par de meias palavras de 11 bits");
    uint32_t bad[IPC_WORDS] = {0x000900C2, SRC_CRS, CRO_AT + 0x10000, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 1, 0};
    sys_write(n, SRC_CRS + 0x80, "XXXX", 4);
    CHECK(req(n, ro, bad) == 0xD9012C11u, "ldr:ro: um arquivo sem a assinatura CRO0 é recusado");
    uint32_t ul[IPC_WORDS] = {0x00050042, CRO_AT};
    CHECK(req(n, ro, ul) == 0 && !mem_is_mapped(n, CRO_AT), "ldr:ro: UnloadCRO libera o módulo");
    uint32_t ul2[IPC_WORDS] = {0x00050042, CRO_AT};
    CHECK(req(n, ro, ul2) == 0xD8A12C1Fu, "ldr:ro: descarregar de novo é erro");
    CHECK(sys_rd32(n, CRS_AT + 0x80) == CRS_AT + 0x70 + 4, "ldr:ro: ao descarregar, o que o estático importava do módulo volta à função de não resolvido (%08X)", sys_rd32(n, CRS_AT + 0x80));
    {
      uint32_t outra[IPC_WORDS] = {0x000900C2, SRC_CRO, CRO_AT + 0x10000, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 1, 0};
      CHECK(req(n, ro, outra) == 0 && sys_rd32(n, CRS_AT + 0x80) == CRO_AT + 0x10000 + 0x100 + 0x20 + 4, "ldr:ro: recarregado em outro endereço, o estático passa a apontar para o novo (%08X)", sys_rd32(n, CRS_AT + 0x80));
      uint32_t fim[IPC_WORDS] = {0x00050042, CRO_AT + 0x10000};
      CHECK(req(n, ro, fim) == 0, "ldr:ro: descarrega o módulo recarregado");
    }
    { /* um módulo com muitos nomes é procurado pelo índice (ro.c): vale o primeiro de dois iguais, e um nome que falta continua sem resolver */
      for (int falta = 0; falta < 2; falta++) {
        build_cro(img);
        uint32_t t = 0x600, q = 32;
        memcpy(img + 0xD0, &t, 4); memcpy(img + 0xD4, &q, 4);
        for (uint32_t i = 0; i < q; i++) {
          uint32_t nm = 0x700 + 16 * i, tag = (0x200 + 4 * i) << 4;
          bool eh = i == 12 || i == 15;
          snprintf((char *)img + nm, 16, eh ? falta ? "cro_fun%c" : "cro_func" : "cro_func%u", eh && falta ? 'x' : (unsigned)i);
          memcpy(img + t + 8 * i, &nm, 4); memcpy(img + t + 8 * i + 4, &tag, 4);
        }
        sys_write(n, SRC_CRO, img, sizeof img);
        uint32_t l3[IPC_WORDS] = {0x000900C2, SRC_CRO, CRO_AT, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 1, 0}, u3[IPC_WORDS] = {0x00050042, CRO_AT};
        CHECK(req(n, ro, l3) == 0, "ldr:ro: carrega o módulo de 32 nomes");
        uint32_t v = sys_rd32(n, CRS_AT + 0x80), e = falta ? CRS_AT + 0x70 + 4 : CRO_AT + 0x100 + 0x200 + 4 * 12 + 4;
        CHECK(v == e, "ldr:ro: 32 nomes, %s (%08X, esperado %08X)", falta ? "nenhum é o pedido" : "o primeiro dos dois iguais", v, e);
        CHECK(req(n, ro, u3) == 0 && sys_rd32(n, CRS_AT + 0x80) == CRS_AT + 0x70 + 4, "ldr:ro: ...e ao descarregar a importação volta à função de não resolvido");
      }
      build_cro(img);
      sys_write(n, SRC_CRO, img, sizeof img);
    }
    { /* a imagem do módulo fica na memória do anfitrião e não no FCRAM da aplicação: com todas as páginas ocupadas o LoadCRO funciona do mesmo jeito (o X usa 62,9 dos 64 MiB e o módulo de 1,2 MiB do quadro 8.742 não cabia) */
      static long uso[32768];
      int nu = 0;
      long pg;
      while (nu < 32768 && (pg = fcram_alloc_run(n, 1)) >= 0) uso[nu++] = pg;
      uint32_t lc2[IPC_WORDS] = {0x000900C2, SRC_CRO, CRO_AT + 0x20000, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 0, 0};
      CHECK(fcram_free_pages(n) == 0 && req(n, ro, lc2) == 0 && mem_is_mapped(n, CRO_AT + 0x20000) && sys_rd32(n, CRO_AT + 0x20000 + 0x80) == 0x304F5243u,
            "ldr:ro: LoadCRO funciona com o FCRAM da aplicação todo ocupado (a imagem fica na memória do anfitrião)");
      uint32_t ul3[IPC_WORDS] = {0x00050042, CRO_AT + 0x20000};
      CHECK(req(n, ro, ul3) == 0 && !mem_is_mapped(n, CRO_AT + 0x20000), "ldr:ro: UnloadCRO do módulo carregado com o FCRAM cheio");
      for (int i = 0; i < nu; i++) fcram_free_run(n, (uint32_t)uso[i], 1);
    }

    /* o deslocamento dos dados em 0xFFFFFFFF: somado ao tamanho dá a volta em 32 bits; a imagem carrega sem copiar nada para o buffer do jogo */
    uint8_t keep[16];
    memset(keep, 0xEE, sizeof keep);
    sys_write(n, DATA_VA, keep, sizeof keep);
    build_cro(img);
    put32(img + 0xB8, 0xFFFFFFFFu);
    sys_write(n, SRC_CRO, img, sizeof img);
    uint32_t lf[IPC_WORDS] = {0x000900C2, SRC_CRO, CRO_AT, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 1, 0};
    CHECK(req(n, ro, lf) == 0 && sys_read(n, DATA_VA, dd, 16) && !memcmp(dd, keep, 8) && !memcmp(dd + 12, keep, 4),
        "ldr:ro: o deslocamento dos dados fora da imagem (a soma dá a volta em 32 bits) não copia nada (a relocação em +8 é do segmento)");
    uint32_t ulf[IPC_WORDS] = {0x00050042, CRO_AT};
    req(n, ro, ulf);

    /* tabelas do cabeçalho que não cabem na imagem: a contagem absurda (milhões de módulos importados), o deslocamento além do fim e a tabela de um módulo importado */
    struct { uint32_t off, val, off2, val2, off3, val3; const char *what; } BADT[] = {
      {0xF4, 0x007F8001u, 0, 0, 0, 0, "contagem de módulos importados absurda"},
      {0xD0, 0xFFFFFFF0u, 0, 0, 0, 0, "tabela de símbolos exportados com o deslocamento além do fim"},
      {0xF0, 0x340, 0xF4, 1, 0x344, 0xFFFFFFF0u, "tabela de importação por índice de um módulo além do fim"},
    };
    for (size_t q = 0; q < sizeof BADT / sizeof BADT[0]; q++) {
      build_cro(img);
      put32(img + BADT[q].off, BADT[q].val);
      if (BADT[q].off2) put32(img + BADT[q].off2, BADT[q].val2);
      if (BADT[q].off3) { put32(img + BADT[q].off3, BADT[q].val3); put32(img + BADT[q].off3 + 4, 4); }
      sys_write(n, SRC_CRO, img, sizeof img);
      uint32_t lb[IPC_WORDS] = {0x000900C2, SRC_CRO, CRO_AT, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 1, 0};
      CHECK(req(n, ro, lb) == 0xD9012C12u && !mem_is_mapped(n, CRO_AT), "ldr:ro: %s é recusada e nada fica mapeado", BADT[q].what);
    }
    /* LoadCRO sem ligar sozinho deixa as importações como estavam; LinkCRO resolve, e um endereço sem módulo é erro */
    build_cro(img);
    sys_write(n, SRC_CRO, img, sizeof img);
    uint32_t lm[IPC_WORDS] = {0x000900C2, SRC_CRO, CRO_AT, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 0, 0};
    CHECK(req(n, ro, lm) == 0 && sys_rd32(n, CRO_AT + 0x144) == 0 && sys_rd32(n, CRO_AT + 0x148) == 0, "ldr:ro: LoadCRO sem ligar deixa as importações como estavam");
    uint32_t lk[IPC_WORDS] = {0x00060042, CRO_AT};
    CHECK(req(n, ro, lk) == 0 && sys_rd32(n, CRO_AT + 0x144) == CRS_AT + 0x50 && sys_rd32(n, CRO_AT + 0x148) == CRS_AT + 0x5C, "ldr:ro: LinkCRO resolve as importações");
    uint32_t lk2[IPC_WORDS] = {0x00060042, 0x12340000};
    CHECK(req(n, ro, lk2) == 0xD8A12C1Fu, "ldr:ro: LinkCRO de um endereço sem módulo é erro");
    uint32_t ulk[IPC_WORDS] = {0x00050042, CRO_AT};
    req(n, ro, ulk);
    { /* um módulo que importa de outro módulo (não do estático): por índice e por símbolo anônimo; quando o exportador sai, as duas voltam para a função de "não resolvido" do importador */
      enum { EXP_AT = CRO_AT + 0x30000 };
      build_crs(img);
      memcpy(img + 0x200, "outro\0", 7); memcpy(img + 0x300, "ou_func", 8); put32(img + 0xC4, 6); put32(img + 0x210, 0); put32(img + 0x104, 0);
      put32(img + 0x120, 0x900); put32(img + 0x124, 1); put32(img + 0x900, (0x24 << 4) | 0); put32(img + 0x904, 0x910); /* e entrega um símbolo anônimo ao estático: corrige +0x90 dele */
      put32(img + 0x910, (0x600 << 4) | 0); img[0x914] = 2; img[0x915] = 1; put32(img + 0x918, 4);
      sys_write(n, SRC_CRO, img, sizeof img);
      uint32_t la[IPC_WORDS] = {0x000900C2, SRC_CRO, EXP_AT, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 1, 0};
      CHECK(req(n, ro, la) == 0, "ldr:ro: carrega um segundo módulo");
      CHECK(sys_rd32(n, CRS_AT + 0x600) == EXP_AT + 0x24 + 4, "ldr:ro: o símbolo anônimo que o módulo entrega chega ao estático (%08X)", sys_rd32(n, CRS_AT + 0x600));
      build_cro(img);
      memcpy(img + 0x360, "outro\0", 7); put32(img + 0xAC, (0x70 << 4) | 0);
      sys_write(n, SRC_CRO, img, sizeof img);
      uint32_t lb[IPC_WORDS] = {0x000900C2, SRC_CRO, CRO_AT, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 1, 0};
      CHECK(req(n, ro, lb) == 0 && sys_rd32(n, CRO_AT + 0x144) == EXP_AT + 0x50 && sys_rd32(n, CRO_AT + 0x148) == EXP_AT + 0x58 + 4, "ldr:ro: as importações vêm do módulo pedido pelo nome");
      uint32_t ua[IPC_WORDS] = {0x00050042, EXP_AT}, ub[IPC_WORDS] = {0x00050042, CRO_AT};
      CHECK(req(n, ro, ua) == 0 && sys_rd32(n, CRO_AT + 0x144) == CRO_AT + 0x170 && sys_rd32(n, CRO_AT + 0x148) == CRO_AT + 0x170 + 4, "ldr:ro: o exportador saiu: as importações voltam a não resolvidas (%08X %08X)",
            sys_rd32(n, CRO_AT + 0x144), sys_rd32(n, CRO_AT + 0x148));
      CHECK(sys_rd32(n, CRO_AT + 0x110) == CRS_AT + 0x40 + 8, "ldr:ro: e a que vem do estático não muda");
      CHECK(sys_rd32(n, CRS_AT + 0x600) == CRS_AT + 0x70 + 4, "ldr:ro: o estático também volta (%08X)", sys_rd32(n, CRS_AT + 0x600));
      req(n, ro, ub);
    }
    { /* nomes que atravessam a divisa de página: o do importador e o do exportador em posições diferentes dentro dela */
      static uint8_t big[0x2000];
      build_cro(img);
      memcpy(big, img, 0x1000); memset(big + 0x1000, 0, 0x1000);
      memcpy(big + 0xFFC, "crs_func", 9); memcpy(big + 0x250, "\xFC\x0F\0\0", 4);
      sys_write(n, SRC_CRO, big, sizeof big);
      uint32_t lb[IPC_WORDS] = {0x000900C2, SRC_CRO, CRO_AT, 0x2000, DATA_VA + 0x1800, 0, 0x10, BSS_VA, 0x10, 1, 0};
      CHECK(req(n, ro, lb) == 0 && sys_rd32(n, CRO_AT + 0x110) == CRS_AT + 0x40 + 8, "ldr:ro: um nome que atravessa a divisa de página também resolve (%08X)", sys_rd32(n, CRO_AT + 0x110));
      uint32_t ub[IPC_WORDS] = {0x00050042, CRO_AT};
      req(n, ro, ub);
    }
  }

  /* ---- gpu: MemoryFill, DisplayTransfer, TextureCopy e a leitura das telas */
  {
    enum { G = 0x0B000000 };
    static uint8_t gbuf[0x20000] __attribute__((aligned(4096)));
    mem_map(n, G, gbuf, sizeof gbuf, PERM_R | PERM_W);
    uint8_t t[64];
    uint32_t mf[8] = {2, G, 0x11223344, G + 16, G + 0x100, 0xAABBCCDD, G + 0x100 + 6, 0x01010201};  /* área 0: 32 bits; área 1: 24 bits */
    gpu_memory_fill(n, mf);
    sys_read(n, G, t, 16);
    CHECK(t[0] == 0x44 && t[1] == 0x33 && t[2] == 0x22 && t[3] == 0x11 && t[12] == 0x44 && t[15] == 0x11, "gpu: MemoryFill de 32 bits repete o valor");
    sys_read(n, G + 0x100, t, 6);
    CHECK(t[0] == 0xDD && t[1] == 0xCC && t[2] == 0xBB && t[3] == 0xDD && t[5] == 0xBB, "gpu: MemoryFill de 24 bits repete os 3 bytes baixos");
    uint32_t mf2[8] = {2, G + 0x200, 0xA1B2C3D4, G + 0x204, G + 0x300, 0xFFFFFFFF, G + 0x304, 0x00000001};
    gpu_memory_fill(n, mf2);
    sys_read(n, G + 0x200, t, 6);
    CHECK(t[0] == 0xD4 && t[1] == 0xC3 && t[2] == 0xD4 && t[3] == 0xC3 && t[4] == 0, "gpu: MemoryFill de 16 bits e o fim exclusivo");
    sys_read(n, G + 0x300, t, 4);
    CHECK(t[0] == 0, "gpu: a segunda área sem disparo não é preenchida");

    /* DisplayTransfer: bloco 8x8 em ordem de Morton, RGBA8 -> RGB8 linear */
    static uint8_t tiled[8 * 8 * 4];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
      int mi = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
      tiled[mi * 4 + 3] = (uint8_t)(x * 10); tiled[mi * 4 + 2] = (uint8_t)(y * 10); tiled[mi * 4 + 1] = 7; tiled[mi * 4 + 0] = 0xFF;   /* R, G, B, A */
    }
    sys_write(n, G + 0x1000, tiled, sizeof tiled);
    uint32_t dt[8] = {3, G + 0x1000, G + 0x2000, (8u << 16) | 8, (8u << 16) | 8, 0x1000, 0, 0};
    gpu_display_transfer(n, dt);
    uint8_t px[3];
    sys_read(n, G + 0x2000 + 3 * (2 * 8 + 5), px, 3);
    CHECK(px[2] == 50 && px[1] == 20 && px[0] == 7, "gpu: DisplayTransfer destila o bloco em Morton para linear (pixel 5,2) e converte para RGB8");
    dt[5] = 0x1001; dt[2] = G + 0x3000;
    gpu_display_transfer(n, dt);
    sys_read(n, G + 0x3000 + 3 * (2 * 8 + 5), px, 3);
    CHECK(px[2] == 50 && px[1] == 50 && px[0] == 7, "gpu: DisplayTransfer com inversão vertical (linha 2 vem da 5)");
    dt[5] = 0x0002 | 0x1000; dt[2] = G + 0x4000;
    gpu_display_transfer(n, dt);
    sys_read(n, G + 0x4000 + 3 * ((0 * 8 + 1) * 1), px, 3);
    CHECK(px[2] == tiled[7] && px[1] == tiled[6] && px[0] == 7, "gpu: DisplayTransfer de linhas para blocos (%u %u %u)", px[2], px[1], px[0]);
    dt[5] = 0x0021; dt[2] = G + 0x4000;
    gpu_display_transfer(n, dt);
    sys_read(n, G + 0x4000, t, 4);
    CHECK(t[2] == 70 && t[3] == 0, "gpu: DisplayTransfer de blocos para blocos com inversão: a linha 0 vem da 7 (%u %u)", t[3], t[2]);
    { uint32_t inv[8] = {3, G + 0x1000, G + 0x4000, (8u << 16) | 8, (8u << 16) | 6, 0x1005, 0, 0};
      memset(gbuf + 0x4000, 0xAB, 0x100); gpu_display_transfer(n, inv);
      CHECK(gbuf[0x4000 + 41] == 0xAB && gbuf[0x4000 + 42] == 7 && gbuf[0x4000 + 43] == 70, "gpu: inverter e recortar desloca a saída (8 - 6) x 7 pixels (%u)", gbuf[0x4000 + 43]); }
    { /* o espelho da alta resolução ouve os dois, depois de feitos, com os endereços do host */
      n->hr = &HREC; memset(&g_hrec, 0, sizeof g_hrec);
      uint32_t f2[8] = {2, G + 0x400, 0xA1B2C3D4, G + 0x500, 0, 0, 0, 0x00000201}, d2[8] = {3, G + 0x1000, G + 0x2000, (8u << 16) | 8, (8u << 16) | 8, 0x1001, 0, 0}, s2[8] = {3, G + 0x1000, G + 0x5800, (8u << 16) | 8, (8u << 16) | 8, 0x1000 | (2u << 24), 0, 0};
      gpu_memory_fill(n, f2);
      CHECK(g_hrec.fi == 1 && g_hrec.p == gbuf + 0x400 && g_hrec.len == 0x100 && g_hrec.val == 0xA1B2C3D4 && g_hrec.larg == 4 && g_hrec.antes[0] == 0xD4, "alta resolução: o preenchimento é avisado já feito (%d avisos, %u bytes)", g_hrec.fi, g_hrec.len);
      gpu_display_transfer(n, d2);
      const HrXfer *q = &g_hrec.x;
      CHECK(g_hrec.tr == 1 && q->in == gbuf + 0x1000 && q->out == gbuf + 0x2000 && q->iw == 8 && q->ih == 8 && q->ow == 8 && q->oh == 8 && !q->ifmt && q->ofmt == 1 && q->sx == 1 && q->sy == 1 && q->in_tiled && !q->out_tiled && q->flip,
            "alta resolução: a transferência é avisada com o que mudou (%d avisos)", g_hrec.tr);
      gpu_display_transfer(n, s2);
      CHECK(g_hrec.tr == 2 && q->ow == 4 && q->oh == 4 && q->sx == 2 && q->sy == 2 && !q->flip, "alta resolução: ...e com a redução (%u x %u, %d x %d)", q->ow, q->oh, q->sx, q->sy);
      d2[1] = 0x05000000; gpu_display_transfer(n, d2); f2[1] = 0x05000000; f2[3] = 0x05000100; gpu_memory_fill(n, f2);
      CHECK(g_hrec.tr == 2 && g_hrec.fi == 1, "alta resolução: endereço que não existe não é avisado");
      n->hr = NULL;
      gpu_memory_fill(n, mf);
      CHECK(g_hrec.fi == 1, "alta resolução: desligada, o motor não avisa nada");
    }
    memset(gbuf + 0x5000, 0xAB, 0x100);
    uint32_t sc[8] = {3, G + 0x1000, G + 0x5000, (8u << 16) | 8, (8u << 16) | 8, 0x1000 | (2u << 24) | (0u << 8), 0, 0};
    gpu_display_transfer(n, sc);
    sys_read(n, G + 0x5000, px, 3);
    CHECK(px[2] == 5 && px[1] == 5 && px[0] == 7, "gpu: DisplayTransfer com redução 2x2 promedia os quatro pixels");
    { /* a saída real de uma redução 2x2 de 8x8 é 4x4 (48 bytes em RGB8): nada pode ser escrito depois disso */
      int intacto = 1;
      for (int i = 48; i < 0x100; i++) if (gbuf[0x5000 + i] != 0xAB) intacto = 0;
      CHECK(intacto, "gpu: DisplayTransfer com redução 2x2 escreve só a saída reduzida (4x4), sem passar do fim (o X zerava objetos vizinhos)");
    }

    /* imagem em blocos 8x8 com largura ou altura que não é múltipla de 8 não existe: o comando é ignorado (o índice passaria do fim do buffer) */
    static const struct { uint32_t in_dim, out_dim, flags; const char *what; } ODD[] = {
      {(8u << 16) | 9, (8u << 16) | 8, 0x1000, "largura da entrada 9"},
      {(9u << 16) | 8, (8u << 16) | 8, 0x1000, "altura da entrada 9"},
      {(8u << 16) | 8, (8u << 16) | 9, 0x1002, "largura da saída 9 em blocos"},
      {(8u << 16) | 8, (9u << 16) | 8, 0x1002, "altura da saída 9 em blocos"},
    };
    for (size_t q = 0; q < sizeof ODD / sizeof ODD[0]; q++) {
      memset(gbuf + 0xA000, 0xAB, 0x400);
      uint32_t odd[8] = {3, G + 0x1000, G + 0xA000, ODD[q].in_dim, ODD[q].out_dim, ODD[q].flags, 0, 0};
      gpu_display_transfer(n, odd);
      int same = 1;
      for (int i = 0; i < 0x400; i++) if (gbuf[0xA000 + i] != 0xAB) same = 0;
      CHECK(same, "gpu: DisplayTransfer com %s é ignorado", ODD[q].what);
    }
    uint32_t crop[8] = {3, G + 0x1000, G + 0xB000, (8u << 16) | 8, (4u << 16) | 5, 0x1000, 0, 0};
    gpu_display_transfer(n, crop);
    sys_read(n, G + 0xB000 + 3 * (3 * 5 + 4), px, 3);
    CHECK(px[2] == 40 && px[1] == 30 && px[0] == 7, "gpu: DisplayTransfer linear com largura de saída 5 (recorte) continua valendo");

    /* TextureCopy: duas linhas de 16 bytes com intervalo de 16 na entrada */
    for (int i = 0; i < 64; i++) gbuf[0x6000 - 0 + i] = (uint8_t)(i + 1);
    uint32_t tc[8] = {4, G + 0x6000, G + 0x7000, 32, (1u << 16) | 1, 1, 0, 0};
    gpu_texture_copy(n, tc);
    sys_read(n, G + 0x7000, t, 32);
    CHECK(t[0] == 1 && t[15] == 16 && t[16] == 33 && t[31] == 48, "gpu: TextureCopy respeita a largura de linha e o intervalo da entrada");

    { /* as cópias de imagem que o espelho da alta resolução precisa acompanhar: a cena que o jogo guarda (TextureCopy) e devolve a cada quadro (RequestDma) */
      n->hr = &HREC;
      for (int i = 0; i < 0x1800; i++) gbuf[0x6000 + i] = (uint8_t)(i * 7 + (i >> 8));
      memset(&g_hcopy, 0, sizeof g_hcopy); memset(gbuf + 0x9000, 0, 0x1800);
      uint32_t save[8] = {4, G + 0x6000, G + 0x9000, 0x1808, 0x100, 0x100, 0, 0};
      gpu_texture_copy(n, save);
      CHECK(g_hcopy.n == 1 && g_hcopy.in == gbuf + 0x6000 && g_hcopy.out == gbuf + 0x9000 && g_hcopy.len == 0x1800 && g_hcopy.feita, "alta resolução: o TextureCopy sem intervalo avisa a cópia, depois dela e com o tamanho que copiou (%d, %u)", g_hcopy.n, g_hcopy.len);
      memset(&g_hcopy, 0, sizeof g_hcopy); memset(gbuf + 0x6000, 0, 0x1800);
      uint32_t back[8] = {0, G + 0x9000, G + 0x6000, 0x1800, 0, 0, 0, 0};
      gpu_dma(n, back);
      CHECK(g_hcopy.n == 1 && g_hcopy.in == gbuf + 0x9000 && g_hcopy.out == gbuf + 0x6000 && g_hcopy.len == 0x1800 && g_hcopy.feita, "alta resolução: o RequestDma avisa a cópia, depois dela (%d, %u)", g_hcopy.n, g_hcopy.len);
      memset(&g_hcopy, 0, sizeof g_hcopy);
      save[4] = (1u << 16) | 1; gpu_texture_copy(n, save);
      save[4] = 0x100; save[5] = (1u << 16) | 1; gpu_texture_copy(n, save);
      CHECK(!g_hcopy.n, "alta resolução: com intervalo na entrada ou na saída a cópia não é a mesma imagem, e não há aviso (%d)", g_hcopy.n);
      back[1] = 0x00000010; gpu_dma(n, back);
      CHECK(!g_hcopy.n, "alta resolução: uma cópia que falhou não avisa (%d)", g_hcopy.n);
      const uint32_t shut[2] = {(G + 0x9000) >> 12, (G + 0x6000) >> 12}; /* a página existe, mas sem acesso: uma vez a origem de uma cópia, outra o destino */
      back[1] = G + 0x9000; save[4] = save[5] = 0x100;
      for (int k = 0; k < 2; k++) { uint8_t *had = n->rpg[shut[k]]; n->rpg[shut[k]] = NULL; gpu_dma(n, back); gpu_texture_copy(n, save); n->rpg[shut[k]] = had; }
      CHECK(!g_hcopy.n, "alta resolução: a cópia recusada na leitura ou na escrita também não avisa (%d)", g_hcopy.n);
      back[1] = G + 0x9000; /* a memória que não é contínua no host não é uma imagem que o espelho conheça */
      uint8_t *page = n->hpg[(G + 0xA000) >> 12];
      n->hpg[(G + 0xA000) >> 12] = page + 0x1000; gpu_dma(n, back);
      n->hpg[(G + 0xA000) >> 12] = NULL; gpu_dma(n, back);
      n->hpg[(G + 0xA000) >> 12] = page;
      CHECK(!g_hcopy.n, "alta resolução: uma faixa que não é contínua no host não é avisada (%d)", g_hcopy.n);
      back[3] = 0x1000; n->hpg[(G + 0xA000) >> 12] = NULL; gpu_dma(n, back); n->hpg[(G + 0xA000) >> 12] = page;
      CHECK(g_hcopy.n == 1, "alta resolução: a página seguinte à faixa não conta (%d)", g_hcopy.n);
      n->hr = NULL; back[3] = 0x1800; gpu_dma(n, back); gpu_texture_copy(n, tc);
      CHECK(g_hcopy.n == 1, "alta resolução desligada: nada é avisado");
    }

    /* DisplayTransfer contra o modelo: os 5 formatos de entrada e de saída, as 3 escalas (1:1, 2:1 na horizontal e 2:1 nas duas), com e sem inversão, entrada e saída em linhas e em blocos (600 casos de dados
     * aleatórios de semente fixa); o resultado tem de bater byte a byte, inclusive o que fica depois do fim da saída */
    {
      static uint8_t src[32 * 16 * 4], want[16 * 8 * 4 + 64];
      uint32_t seed = 0x1234567u;
      int ruins = 0, total = 0;
      for (int ifmt = 0; ifmt < 5; ifmt++) for (int ofmt = 0; ofmt < 5; ofmt++) for (int scale = 0; scale < 3; scale++) for (int flip = 0; flip < 2; flip++) for (int ord = 0; ord < 4; ord++) {
        int itiled = !(ord & 1), otiled = itiled == ord >> 1; /* bit 1: entrada em linhas; bit 5: a saída na mesma ordem da entrada */
        int sx = scale >= 1 ? 2 : 1, sy = scale >= 2 ? 2 : 1, ow = 16, oh = 8, iw = ow * sx, ih = oh * sy, ib = gm_bpp(ifmt);
        for (int i = 0; i < iw * ih * ib; i++) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; src[i] = (uint8_t)(seed >> 11); }
        memset(want, 0xEE, sizeof want);
        gm_transfer(src, ifmt, iw, ih, want, ofmt, ow, oh, scale, flip, itiled, otiled);
        sys_write(n, G + 0x10000, src, (uint32_t)(iw * ih * ib));
        memset(gbuf + 0x12000, 0xEE, sizeof want);
        uint32_t dtw[8] = {3, G + 0x10000, G + 0x12000, ((uint32_t)ih << 16) | (uint32_t)iw, ((uint32_t)ih << 16) | (uint32_t)iw, /* a dimensão de saída informada é a de antes da redução */
                           (uint32_t)flip | ((uint32_t)(ord & 1) << 1) | ((uint32_t)(ord >> 1) << 5) | ((uint32_t)ifmt << 8) | ((uint32_t)ofmt << 12) | ((uint32_t)scale << 24), 0, 0};
        gpu_display_transfer(n, dtw);
        total++;
        if (memcmp(gbuf + 0x12000, want, sizeof want)) {
          ruins++;
          int at = 0;
          while (gbuf[0x12000 + at] == want[at]) at++;
          if (ruins <= 4) CHECK(0, "gpu: DisplayTransfer do formato %d para o %d, escala %d, inversão %d, ordem %d difere do modelo (primeiro byte diferente: %d)", ifmt, ofmt, scale, flip, ord, at);
        }
      }
      CHECK(ruins == 0, "gpu: DisplayTransfer bate com o modelo nos 5 formatos de entrada e de saída, nas 3 escalas, com e sem inversão, nas 4 combinações de linhas e blocos (%d de %d casos errados)", ruins, total);

      /* cópia crua (bit 3): os bytes passam sem conversão, no menor dos dois tamanhos (o que o motor faz; o comportamento do aparelho não foi conferido) */
      static const struct { int iw, ih, ifmt, ow, oh, ofmt; } RAW[] = {{16, 8, 0, 8, 8, 2}, {8, 8, 2, 16, 8, 0}};
      for (size_t q = 0; q < sizeof RAW / sizeof RAW[0]; q++) {
        int ib = gm_bpp(RAW[q].ifmt), ob = gm_bpp(RAW[q].ofmt), il = RAW[q].iw * RAW[q].ih * ib, ol = RAW[q].ow * RAW[q].oh * ob, len = il < ol ? il : ol;
        for (int i = 0; i < il; i++) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; src[i] = (uint8_t)(seed >> 11); }
        sys_write(n, G + 0x10000, src, (uint32_t)il);
        memset(gbuf + 0x12000, 0xEE, 0x400);
        uint32_t dtr[8] = {3, G + 0x10000, G + 0x12000, ((uint32_t)RAW[q].ih << 16) | (uint32_t)RAW[q].iw, ((uint32_t)RAW[q].oh << 16) | (uint32_t)RAW[q].ow,
                           8u | ((uint32_t)RAW[q].ifmt << 8) | ((uint32_t)RAW[q].ofmt << 12), 0, 0};
        gpu_display_transfer(n, dtr);
        int bom = !memcmp(gbuf + 0x12000, src, (size_t)len);
        for (int i = len; i < 0x400; i++) if (gbuf[0x12000 + i] != 0xEE) bom = 0;
        CHECK(bom, "gpu: DisplayTransfer cru %d: copia os %d bytes sem converter e não toca no resto", (int)q, len);
      }
    }

    /* TextureCopy contra o modelo de fluxo: o byte k do fluxo sai de entrada + (k / larguraE) * (larguraE + intervaloE) + k % larguraE e vai para saída + (k / larguraS) * (larguraS + intervaloS) + k % larguraS,
     * com larguras e intervalos diferentes dos dois lados e tamanhos que não fecham uma linha. O tamanho é cortado para um múltiplo de 16, e sem intervalo o fluxo é contínuo seja qual for a largura */
    {
      static const struct { uint32_t size, iw, ig, ow, og; } TC2[] = {   /* larguras e intervalos em unidades de 16 bytes */
        {64, 1, 1, 1, 1}, {96, 1, 2, 3, 1}, {96, 3, 1, 1, 2}, {80, 2, 0, 5, 3}, {80, 5, 3, 2, 0}, {48, 1, 0, 3, 0}, {100, 2, 1, 3, 2}, {128, 4, 4, 4, 0}, {96, 0, 0, 2, 1}, {96, 2, 1, 0, 0}, {111, 0, 0, 0, 0}, {80, 2, 1, 3, 1},
      };
      static uint8_t src[0x2000], want[0x2000];
      uint32_t seed = 0x9E3779B9u;
      int ruins = 0;
      for (size_t q = 0; q < sizeof TC2 / sizeof TC2[0]; q++) {
        uint32_t iw = TC2[q].iw * 16, ig = TC2[q].ig * 16, ow = TC2[q].ow * 16, og = TC2[q].og * 16, size = TC2[q].size;
        for (int i = 0; i < 0x2000; i++) { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; src[i] = (uint8_t)(seed >> 11); }
        memset(want, 0xEE, sizeof want);
        for (uint32_t k = 0; k < (size & ~15u); k++) want[og ? (k / ow) * (ow + og) + k % ow : k] = src[ig ? (k / iw) * (iw + ig) + k % iw : k];
        sys_write(n, G + 0xC000, src, sizeof src);
        memset(gbuf + 0xE000, 0xEE, sizeof want);
        uint32_t tcw[8] = {4, G + 0xC000, G + 0xE000, size, (TC2[q].ig << 16) | TC2[q].iw, (TC2[q].og << 16) | TC2[q].ow, 0, 0};
        gpu_texture_copy(n, tcw);
        if (memcmp(gbuf + 0xE000, want, sizeof want)) {
          ruins++;
          CHECK(0, "gpu: TextureCopy de %u bytes (entrada %u+%u, saída %u+%u) difere do modelo de fluxo", size, iw, ig, ow, og);
        }
      }
      CHECK(ruins == 0, "gpu: TextureCopy bate com o modelo de fluxo com larguras e intervalos diferentes na entrada e na saída (%d de %d casos errados)", ruins, (int)(sizeof TC2 / sizeof TC2[0]));
    }

    /* leitura da tela: coluna x=3 do framebuffer, baixo para cima */
    memset(&n->fb[0], 0, sizeof n->fb[0]);
    CHECK(!gpu_screen_rgba(n, 0, (uint32_t *)gbuf), "gpu: sem framebuffer a tela não existe");
    n->fb[0].valid = 1; n->fb[0].addr_left = G + 0x8000; n->fb[0].stride = 240 * 3; n->fb[0].format = 1;
    static uint8_t col[240 * 3];
    memset(col, 0, sizeof col);
    col[0] = 1; col[1] = 2; col[2] = 3;                          /* pixel de baixo (y = 239): B=1, G=2, R=3 */
    col[239 * 3] = 9; col[239 * 3 + 1] = 8; col[239 * 3 + 2] = 7; /* pixel de cima (y = 0) */
    sys_write(n, G + 0x8000 + 3 * 240 * 3, col, sizeof col);
    static uint32_t scr[400 * 240];
    CHECK(gpu_screen_rgba(n, 0, scr) && scr[239 * 400 + 3] == (0xFF000000u | (1u << 16) | (2u << 8) | 3u) && scr[0 * 400 + 3] == (0xFF000000u | (9u << 16) | (8u << 8) | 7u),
          "gpu: a tela superior lê colunas do framebuffer de baixo para cima");
  }

  /* ---- pica: uma lista de comandos que desenha um triângulo vermelho com o shader de vértices (MOV, MOV, END) */
  {
    enum { LIST = 0x0B010000, VBUF = 0x18040000 };
    static uint8_t lbuf[0x4000] __attribute__((aligned(4096)));
    mem_map(n, 0x0B010000, lbuf, sizeof lbuf, PERM_R | PERM_W);
    uint32_t *w = (uint32_t *)lbuf;
    int nw = 0;
    #define PUSH(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
    #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
    PUSH(0x03000000, 0x11D); PUSH(0x03006000, 0x11C);                     /* cor e profundidade em VRAM */
    PUSH((15u << 12) | 16, 0x11E); PUSH(0, 0x117); PUSH(2, 0x116);        /* 16x16, RGBA8, profundidade de 24 bits */
    PUSH(0xF, 0x113); PUSH(3, 0x115); PUSH(3, 0x102); PUSH(0xF00, 0x107); PUSH(0, 0x100);  /* escrita ligada, operação lógica "copiar", sem teste de profundidade */
    PUSH(F24(8.0f), 0x41); PUSH(F24(8.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
    PUSH(0, 0x40); PUSH(2, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51);   /* duas saídas: posição e cor */
    PUSH(0, 0x80);                                                          /* sem texturas */
    for (int st = 0; st < 6; st++) { static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8}; PUSH(st ? 0x000F000F : 0, B[st]); PUSH(0, B[st] + 1); PUSH(0, B[st] + 2); PUSH(0, B[st] + 4); }
    PUSH(0x03008000, 0x200); PUSH(0xFF, 0x201); PUSH(1u << 28, 0x202);
    PUSH(0, 0x203); PUSH(0x10, 0x204); PUSH((2u << 28) | (32u << 16), 0x205);
    PUSH(1, 0x242); PUSH(0x10, 0x2BB); PUSH(0, 0x2BA); PUSH(0, 0x25E);
    PUSH(0, 0x2CB);
    w[nw++] = (0x13u << 26) | (0u << 21) | (0u << 12); w[nw++] = 0x2CCu | (0xFu << 16) | (1u << 20); w[nw++] = (0x13u << 26) | (1u << 21) | (1u << 12); w[nw++] = 0; /* duas palavras de código numa escrita (extra = 1, com o preenchimento) */
    PUSH(0x22u << 26, 0x2CC);
    PUSH(0, 0x2D5); PUSH(0x36F, 0x2D6);
    PUSH(3, 0x228); PUSH(0, 0x22A); PUSH(1, 0x22E);
    #undef PUSH
    const float verts[3][8] = {{-1, -1, 0, 1, 1, 0, 0, 1}, {1, -1, 0, 1, 1, 0, 0, 1}, {-1, 1, 0, 1, 1, 0, 0, 1}};
    sys_write(n, 0x1F040000, verts, sizeof verts);   /* a VRAM em 0x18040000 pelo endereço virtual da VRAM */
    n->trace_gpu = getenv("PICADBG") != NULL;
    pica_process_list(n, LIST, (uint32_t)nw * 4);
    n->trace_gpu = false;
    uint8_t px[4];
    uint32_t idx2 = ((2 >> 3) * 2 * 64 + (2 >> 3) * 64 + ((2 & 1) | ((2 & 1) << 1) | ((2 & 2) << 1) | ((2 & 2) << 2))) * 4;
    sys_read(n, 0x1F000000 + idx2, px, 4);
    CHECK(px[3] == 255 && px[2] == 0 && px[1] == 0 && px[0] == 255, "pica: o pixel (2,2) dentro do triângulo é vermelho opaco");
    uint32_t idx12 = ((12 >> 3) * 2 * 64 + (12 >> 3) * 64 + ((12 & 1) | ((12 & 1) << 1) | ((12 & 2) << 1) | ((12 & 2) << 2) | ((12 & 4) << 2) | ((12 & 4) << 3))) * 4;
    sys_read(n, 0x1F000000 + idx12, px, 4);
    CHECK(px[3] == 0 && px[2] == 0 && px[1] == 0, "pica: o pixel (12,12) fora do triângulo fica intocado");
    uint32_t idx210 = ((10 >> 3) * 2 * 64 + (2 >> 3) * 64 + ((2 & 2) << 1) + ((10 & 1) << 1) + ((10 & 2) << 2) + ((10 & 4) << 3)) * 4;
    sys_read(n, 0x1F000000 + idx210, px, 4);
    CHECK(px[3] == 255 && px[2] == 0 && px[0] == 255, "pica: o pixel (2,10), em outro bloco 8x8, também é vermelho");
    #undef F24
  }

  /* ---- pica: modo imediato: os vértices chegam pelos registradores de atributo fixo (índice 15) e a primitiva é montada sem buffer de vértices */
  {
    enum { LIST = 0x0B040000 };
    static uint8_t lbuf[0x4000] __attribute__((aligned(4096)));
    mem_map(n, LIST, lbuf, sizeof lbuf, PERM_R | PERM_W);
    uint32_t *w = (uint32_t *)lbuf;
    int nw = 0;
    #define PUSH(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
    #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); b_ == 0 ? 0u : (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
    #define VEC(x, y, z, wv) do { uint32_t X_ = F24(x), Y_ = F24(y), Z_ = F24(z), W_ = F24(wv); PUSH((Z_ >> 16) | (W_ << 8), 0x233); PUSH((Y_ >> 8) | (Z_ << 16), 0x234); PUSH(X_ | (Y_ << 24), 0x235); } while (0)
    PUSH(0x03010000, 0x11D); PUSH(0x03016000, 0x11C);
    PUSH((15u << 12) | 16, 0x11E); PUSH(0, 0x117); PUSH(2, 0x116);
    PUSH(0xF, 0x113); PUSH(3, 0x115); PUSH(3, 0x102); PUSH(0xF00, 0x107); PUSH(0, 0x100);
    PUSH(F24(8.0f), 0x41); PUSH(F24(8.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
    PUSH(0, 0x40); PUSH(2, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51);
    PUSH(0, 0x80);
    for (int st = 0; st < 6; st++) { static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8}; PUSH(st ? 0x000F000F : 0, B[st]); PUSH(0, B[st] + 1); PUSH(0, B[st] + 2); PUSH(0, B[st] + 4); }
    PUSH(1, 0x242); PUSH(0x10, 0x2BB); PUSH(0, 0x2BA); PUSH(0, 0x25E);   /* dois atributos por vértice, lista de triângulos */
    PUSH(0, 0x2CB);
    w[nw++] = (0x13u << 26) | (0u << 21) | (0u << 12); w[nw++] = 0x2CCu | (0xFu << 16) | (1u << 20); w[nw++] = (0x13u << 26) | (1u << 21) | (1u << 12); w[nw++] = 0;
    PUSH(0x22u << 26, 0x2CC);
    PUSH(0, 0x2D5); PUSH(0x36F, 0x2D6);
    PUSH(15, 0x232);                                                       /* a partir daqui os dados são do vértice imediato */
    VEC(-1.0f, -1.0f, 0.0f, 1.0f); VEC(0.0f, 1.0f, 0.0f, 1.0f);
    VEC(1.0f, -1.0f, 0.0f, 1.0f);  VEC(0.0f, 1.0f, 0.0f, 1.0f);
    VEC(-1.0f, 1.0f, 0.0f, 1.0f);  VEC(0.0f, 1.0f, 0.0f, 1.0f);
    #undef VEC
    #undef PUSH
    n->hr = &HREC; n->hr_extra = 2; memset(&g_hrec, 0, sizeof g_hrec); /* com o quadro extra, e sem nenhum desenho de buffer antes: ainda não há cena guardada (o X abria assim e caía) */
    pica_process_list(n, LIST, (uint32_t)nw * 4);
    n->hr = NULL; n->hr_extra = 0;
    CHECK(g_hrec.tri == 1 && g_hrec.nmid == 1, "quadro extra: o triângulo do modo imediato também está no meio do caminho (%u e %u)", g_hrec.nmid, g_hrec.tri);
    uint8_t px[4];
    uint32_t idx2 = ((2 >> 3) * 2 * 64 + (2 >> 3) * 64 + ((2 & 1) | ((2 & 1) << 1) | ((2 & 2) << 1) | ((2 & 2) << 2))) * 4;
    sys_read(n, 0x1F080000 + idx2, px, 4);
    CHECK(px[0] == 255 && px[1] == 0 && px[2] == 255 && px[3] == 0, "pica: o triângulo do modo imediato (3 vértices, 2 atributos) é desenhado em verde");
    uint32_t idx12 = ((12 >> 3) * 2 * 64 + (12 >> 3) * 64 + ((12 & 1) | ((12 & 1) << 1) | ((12 & 2) << 1) | ((12 & 2) << 2) | ((12 & 4) << 2) | ((12 & 4) << 3))) * 4;
    sys_read(n, 0x1F080000 + idx12, px, 4);
    CHECK(px[0] == 0, "pica: fora do triângulo do modo imediato nada é desenhado");
    #undef F24
  }

  /* ---- pica: salto de buffer de comandos (CMDBUF_JUMP, registradores 0x238-0x23D): a GPU passa a executar o buffer apontado (tamanho em bytes/8, endereço físico/8) e abandona o resto da lista
   * que fez o salto; o X põe os desenhos da tela de cima nesses buffers. Os registradores 0xF0-0xF5 só guardam o valor escrito e servem de marcas. */
  {
    enum { LIST = 0x0B060000 };
    static uint8_t lbuf[0x1000] __attribute__((aligned(4096)));
    mem_map(n, LIST, lbuf, sizeof lbuf, PERM_R | PERM_W);
    long pg = fcram_alloc_run(n, 2);
    CHECK(pg >= 0, "pica: páginas de FCRAM para os buffers do salto");
    if (pg >= 0) {
      uint32_t pa0 = 0x20000000u + (uint32_t)pg * PAGE_SIZE, pa1 = pa0 + PAGE_SIZE;
      uint32_t *b0 = (uint32_t *)(n->fcram + (size_t)pg * PAGE_SIZE), *b1 = (uint32_t *)(n->fcram + ((size_t)pg + 1) * PAGE_SIZE);
      #define PUSHB(buf, k, val, id) do { (buf)[(k)++] = (val); (buf)[(k)++] = (id) | (0xFu << 16); } while (0)
      int k1 = 0, k0 = 0, nw = 0;
      uint32_t *w = (uint32_t *)lbuf;
      PUSHB(b1, k1, 0x55, 0xF4);                                                                    /* o segundo buffer: uma marca e o fim */
      PUSHB(b0, k0, 0x22, 0xF1);                                                                    /* o primeiro buffer: uma marca, o salto ao segundo (índice 1) e uma marca que se perde */
      PUSHB(b0, k0, (uint32_t)k1 * 4 / 8, 0x239); PUSHB(b0, k0, pa1 >> 3, 0x23B); PUSHB(b0, k0, 1, 0x23D); PUSHB(b0, k0, 0x44, 0xF3);
      PUSHB(w, nw, 0x11, 0xF0);                                                                     /* a lista: uma marca, o salto ao primeiro buffer (índice 0) e uma marca que se perde */
      PUSHB(w, nw, (uint32_t)k0 * 4 / 8, 0x238); PUSHB(w, nw, pa0 >> 3, 0x23A); PUSHB(w, nw, 1, 0x23C); PUSHB(w, nw, 0x33, 0xF2);
      pica_process_list(n, LIST, (uint32_t)nw * 4);
      Pica *g = n->gpu;
      CHECK(g->regs[0xF0] == 0x11 && g->regs[0xF1] == 0x22 && g->regs[0xF4] == 0x55, "pica: o salto de buffer executa o buffer apontado e, de lá, o segundo salto o seguinte");
      CHECK(g->regs[0xF2] == 0 && g->regs[0xF3] == 0, "pica: depois do salto o resto da lista (e do buffer) que o fez se perde");
      /* um buffer que salta para si mesmo não prende a GPU, e um salto para um buffer de tamanho 0 só termina a lista */
      k0 = 0; nw = 0;
      PUSHB(b0, k0, 3, 0x238); PUSHB(b0, k0, pa0 >> 3, 0x23A); PUSHB(b0, k0, 1, 0x23C);
      PUSHB(w, nw, (uint32_t)k0 * 4 / 8, 0x238); PUSHB(w, nw, pa0 >> 3, 0x23A); PUSHB(w, nw, 1, 0x23C);
      pica_process_list(n, LIST, (uint32_t)nw * 4);
      nw = 0;
      PUSHB(w, nw, 0, 0x238); PUSHB(w, nw, pa0 >> 3, 0x23A); PUSHB(w, nw, 1, 0x23C); PUSHB(w, nw, 0x66, 0xF5);
      pica_process_list(n, LIST, (uint32_t)nw * 4);
      CHECK(g->regs[0xF5] == 0, "pica: o salto para um buffer de tamanho zero termina a lista e a GPU não trava com um buffer que salta para si mesmo");
      /* o endereço é sempre físico: um virtual da memória linear que cai na faixa da VRAM lê a VRAM, e um que não é físico só termina a lista */
      k0 = 0; nw = 0;
      PUSHB(b0, k0, 0x77, 0xF6);
      mem_map(n, 0x18480000u, (uint8_t *)b0, PAGE_SIZE, PERM_R | PERM_W);
      memset(n->vram + 0x480000, 0, 64); { uint32_t vr[2] = {0x99, 0x000F00F8u}; memcpy(n->vram + 0x480000, vr, 8); }
      PUSHB(w, nw, 1, 0x238); PUSHB(w, nw, 0x18480000u >> 3, 0x23A); PUSHB(w, nw, 1, 0x23C);
      pica_process_list(n, LIST, (uint32_t)nw * 4);
      CHECK(g->regs[0xF6] == 0 && g->regs[0xF8] == 0x99, "pica: 0x18480000 é VRAM mesmo com uma página virtual de mesmo número mapeada");
      nw = 0; PUSHB(w, nw, 1, 0x238); PUSHB(w, nw, (0x14000000u + (uint32_t)pg * PAGE_SIZE) >> 3, 0x23A); PUSHB(w, nw, 1, 0x23C);
      pica_process_list(n, LIST, (uint32_t)nw * 4);
      CHECK(g->regs[0xF6] == 0, "pica: um endereço que não é físico não é lido");
      mem_unmap(n, 0x18480000u, PAGE_SIZE);
      #undef PUSHB
      fcram_free_run(n, (uint32_t)pg, 2);
    }
  }

  /* ---- pica: iluminação por fragmento (pica_light.c): luz direcional, difusa, ambiente, dois lados, tabela D0, configuração sem D0 e a escrita das tabelas */
  {
    static Pica P;
    const uint32_t W255 = (255u << 20) | (255u << 10) | 255u;
    const float qi[4] = {0, 0, 0, 1}, view[3] = {0, 0, 1};
    uint8_t o[8];
    #define LRESET() do { memset(&P, 0, sizeof P); P.regs[0x1C4] = 0xFF7FFFFF; P.regs[0x140 + 9] = 1; P.regs[0x140 + 2] = W255; P.regs[0x140 + 5] = 0x3C00; } while (0)
    LRESET();
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] == 255 && o[1] == 255 && o[2] == 255 && o[3] == 255 && o[4] == 0 && o[5] == 0 && o[6] == 0, "luz: a luz direcional de frente (N.L = 1) dá a cor difusa cheia e nenhum brilho");
    P.regs[0x140 + 5] = 0xBC00; /* z = -1: a luz está atrás da superfície */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] == 0 && o[1] == 0 && o[2] == 0, "luz: por trás da superfície a difusa é zero");
    P.regs[0x140 + 9] = 1 | 2; /* dois lados */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] == 255, "luz: com a luz de dois lados o módulo de N.L vale");
    LRESET();
    P.regs[0x140 + 4] = 0x3AEE; P.regs[0x140 + 5] = 0x3800; /* (0,866, 0, 0,5): 60 graus, N.L = 0,5 */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] >= 126 && o[0] <= 128, "luz: a 60 graus a difusa é metade");
    LRESET();
    P.regs[0x140 + 5] = 0x3C00;
    for (int v = 1; v < 255; v += 3) { /* a cor da luz passa intacta: 8 bits que viram fração e voltam arredondados */
      P.regs[0x140 + 2] = (uint32_t)v << 20 | (uint32_t)v << 10 | (uint32_t)v;
      pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
      if (o[0] != v) { CHECK(0, "luz: a cor difusa %d saiu %d", v, o[0]); break; }
    }
    P.regs[0x140 + 4] = 0x3A00; P.regs[0x140 + 5] = 0x394A; P.regs[0x140 + 2] = 201u << 20 | 201u << 10 | 201u; /* (0,75, 0, 0,661): N.L = 0,661 */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] == 133 && o[1] == 133 && o[2] == 133, "luz: 201 x 0,661 = 132,9 arredonda para 133 (%d)", o[0]);
    LRESET();
    P.regs[0x140 + 5] = 0xBC00; P.regs[0x140 + 3] = (51u << 20) | (51u << 10) | 51u;     /* atrás, com ambiente 0,2 */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] == 51 && o[1] == 51, "luz: o ambiente da luz soma mesmo sem difusa");
    P.regs[0x1C0] = (100u << 20) | (100u << 10) | 100u;                                   /* e o ambiente global */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] == 151 && o[3] == 255, "luz: o ambiente global soma por cima");
    P.regs[0x1C0] = (1000u << 20) | (1000u << 10) | 1000u;
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] == 255, "luz: o resultado satura em 255");
    /* a tabela D0 (rampa) liga o brilho: especular_0 branco, entrada N.H = 1 */
    LRESET();
    P.regs[0x140 + 0] = W255;
    P.regs[0x1C4] = 0xFF7FFFFF & ~(1u << 16);                                             /* tabela D0 ligada */
    P.regs[0x1C5] = 0;                                                                    /* tabela 0, índice 0 */
    for (int i = 0; i < 256; i++) pica_light_lut_write(&P, (uint32_t)(i * 16));
    CHECK(((P.regs[0x1C5]) & 0xFF) == 0 && P.light_lut[0][255] == 255u * 16 && P.light_lut[0][1] == 16, "luz: a escrita das tabelas grava cada entrada e avança o índice (volta ao zero depois de 256)");
    P.regs[0x1C5] = (6u << 8) | 5;                                                        /* tabela 6 (reflexão vermelha), índice 5 */
    pica_light_lut_write(&P, 0x123456);
    pica_light_lut_write(&P, 0xABCDEF);
    CHECK(P.light_lut[6][5] == 0x123456 && P.light_lut[6][6] == 0xABCDEF && (P.regs[0x1C5] & 0xFF) == 7 && P.light_lut[0][5] == 5u * 16, "luz: cada tabela tem as suas entradas (a 6 não mexe na 0)");
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[4] == 254 && o[5] == 254 && o[6] == 254, "luz: o brilho segue a tabela D0 (entrada 255 de 4095 = 0,996)");
    P.regs[0x1C3] = 1u << 4;                                                              /* configuração 1: sem a tabela D0, o fator vale 1 */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[4] == 255, "luz: numa configuração sem D0 o fator da distribuição é 1");
    P.regs[0x1C3] = 0;
    P.regs[0x1C4] |= 1u << 16;                                                            /* D0 desligada pelo registrador */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[4] == 255, "luz: com D0 desligada o fator é 1");
    /* a diferença da entrada (0.0.11 com sinal) vale entre uma entrada e a próxima: a entrada 255 com valor 0,5 e diferença +/-0,125 */
    LRESET();
    P.regs[0x140 + 0] = W255;
    P.regs[0x1C4] = 0xFF7FFFFF & ~(1u << 16);
    P.light_lut[0][255] = 0x800u | (256u << 12);                                          /* 0,5 + 256/2047 */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[4] >= 158 && o[4] <= 160, "luz: a diferença positiva da tabela soma ao valor (0,5 + 0,125 = 0,625)");
    P.light_lut[0][255] = 0x800u | (256u << 12) | (1u << 23);
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[4] >= 94 && o[4] <= 96, "luz: o bit de sinal faz a diferença subtrair (0,5 - 0,125 = 0,375)");
    P.light_lut[0][255] = 0xFFF;                                                          /* o valor máximo da entrada (12 bits) é exatamente 1,0 */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[4] == 255, "luz: a entrada de valor máximo (0xFFF) dá 1,0 exato");
    /* ligada só com o registrador 0x8F e a luz não desabilitada em 0x1C6 */
    memset(&P, 0, sizeof P);
    CHECK(!pica_light_enabled(&P), "luz: sem o bit do registrador 0x8F a iluminação está desligada");
    P.regs[0x8F] = 1;
    CHECK(pica_light_enabled(&P), "luz: com o bit ligado e sem o desabilitar de 0x1C6 está ligada");
    P.regs[0x1C6] = 1;
    CHECK(!pica_light_enabled(&P), "luz: o bit de desabilitar de 0x1C6 desliga");
    LRESET();
    /* o quatérnion gira a superfície: 180 graus em torno de x vira o normal para trás */
    LRESET();
    const float qx[4] = {1, 0, 0, 0};
    pica_light_prepare(&P); pica_light_frag(&P, qx, view, o);
    CHECK(o[0] == 0, "luz: um quatérnion de 180 graus em x vira o normal e a luz de frente deixa de iluminar");
    /* luz posicional: a direção até a luz é a posição mais o vetor da vista (V = (0, 0, 1) aqui); a direcional usa só a posição */
    LRESET();
    P.regs[0x140 + 4] = 0x3C00; P.regs[0x140 + 5] = 0;                                    /* posição (1, 0, 0) */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] == 0, "luz: a luz direcional em (1, 0, 0) ilumina de lado: N.L = 0");
    P.regs[0x140 + 9] = 0;                                                                /* posicional */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] >= 179 && o[0] <= 181, "luz: a posicional em (1, 0, 0) soma a vista: N.L = 0,707 (%u)", o[0]);
    P.regs[0x140 + 4] = 0x3C00u << 16;                                                    /* posição (0, 1, 0) */
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] >= 179 && o[0] <= 181, "luz: o y da posição também entra (%u)", o[0]);
    /* atenuação pela distância: a luz posicional em (0, 0, 1) fica a 2 da superfície (posição mais a vista); o fator é a tabela em (escala * distância + deslocamento) * 256 */
    LRESET();
    P.regs[0x140 + 9] = 0;
    P.regs[0x1C4] &= ~(1u << 24);                                                         /* atenuação da luz 0 ligada */
    P.regs[0x140 + 10] = 0x3D000;                                                         /* deslocamento 0,25 (float de 20 bits: expoente 61, mantissa 0) */
    P.regs[0x140 + 11] = 0x3C000;                                                         /* escala 0,125 */
    P.regs[0x1C5] = 16u << 8;                                                             /* tabela 16 (atenuação da luz 0) */
    for (int i = 0; i < 256; i++) pica_light_lut_write(&P, (uint32_t)(i * 16));
    pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
    CHECK(o[0] >= 126 && o[0] <= 128, "luz: a atenuação lê a tabela em escala * 2 + deslocamento = 0,5 (%u)", o[0]);
    /* spot: o produto da direção do spot pela direção da luz entra na tabela do spot (tabela 8); um eixo de cada vez */
    for (int ax = 0; ax < 3; ax++) {
      LRESET();
      P.regs[0x140 + 2] = 0; P.regs[0x140 + 3] = W255;                                    /* só o ambiente da luz: aparece mesmo com N.L = 0 */
      P.regs[0x140 + 4] = ax == 0 ? 0x3C00u : ax == 1 ? 0x3C00u << 16 : 0u; P.regs[0x140 + 5] = ax == 2 ? 0x3C00u : 0u;
      P.regs[0x140 + 6] = ax == 0 ? 2047u : ax == 1 ? 2047u << 16 : 0u; P.regs[0x140 + 7] = ax == 2 ? 2047u : 0u;
      P.regs[0x1C4] &= ~(1u << 8);                                                        /* spot da luz 0 ligado */
      P.regs[0x1D1] = 4u << 8;                                                            /* a entrada do spot é o produto escalar do spot */
      P.regs[0x1C5] = 8u << 8;
      for (int i = 0; i < 256; i++) pica_light_lut_write(&P, (uint32_t)(i * 16));
      pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
      CHECK(o[0] >= 253 && o[0] <= 255, "luz: o spot com a direção no eixo %d lê a entrada 255 da tabela (%u)", ax, o[0]);
    }
    /* ordem das luzes: o registrador 0x1D9 diz qual luz vem em cada posição, e a última entrega o Fresnel ao alfa */
    for (int perm = 0; perm < 2; perm++) {
      LRESET();
      P.regs[0x1C2] = 1;                                                                  /* duas luzes */
      P.regs[0x1D9] = perm ? 0x01u : 0x10u;                                               /* perm 0: 0 e depois 1; perm 1: 1 e depois 0 */
      P.regs[0x150 + 2] = W255; P.regs[0x150 + 4] = 0x3C00; P.regs[0x150 + 5] = 0; P.regs[0x150 + 9] = 1; /* a luz 1: direcional em (1, 0, 0), N.L = 0 (a luz 0 tem N.L = 1) */
      P.regs[0x1C3] = (1u << 4) | 4;                                                      /* configuração 1 (tem o Fresnel) e o Fresnel vai para o alfa da difusa */
      P.regs[0x1C4] &= ~(1u << 19);                                                       /* tabela de Fresnel ligada */
      P.regs[0x1D1] = 3u << 12;                                                           /* a entrada do Fresnel é N.L */
      P.regs[0x1C5] = 3u << 8;
      for (int i = 0; i < 256; i++) pica_light_lut_write(&P, i == 255 ? 0xFFFu : 0x800u);
      pica_light_prepare(&P); pica_light_frag(&P, qi, view, o);
      CHECK(perm ? o[3] == 255 : (o[3] >= 126 && o[3] <= 128), "luz: o Fresnel vem da última luz na ordem do registrador de permutação (perm %d, alfa %u)", perm, o[3]);
    }
    #undef LRESET
  }

  /* ---- pica: um desenho com iluminação ligada: o triângulo recebe a cor difusa da luz (verde), o que exige os parâmetros decodificados no início do desenho */
  {
    enum { LIST = 0x0B060000 };
    static uint8_t lbuf[0x4000] __attribute__((aligned(4096)));
    mem_map(n, LIST, lbuf, sizeof lbuf, PERM_R | PERM_W);
    uint32_t *w = (uint32_t *)lbuf;
    int nw = 0;
    #define PUSH(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
    #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
    PUSH(0x03000000, 0x11D); PUSH(0x03006000, 0x11C);
    PUSH((15u << 12) | 16, 0x11E); PUSH(0, 0x117); PUSH(2, 0x116);
    PUSH(0xF, 0x113); PUSH(3, 0x115); PUSH(3, 0x102); PUSH(0xF00, 0x107); PUSH(0, 0x100);
    PUSH(F24(8.0f), 0x41); PUSH(F24(8.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
    PUSH(0, 0x40); PUSH(2, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51);
    PUSH(0, 0x80);
    for (int st = 0; st < 6; st++) { static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8}; PUSH(st ? 0x000F000F : 0x00010001, B[st]); PUSH(0, B[st] + 1); PUSH(0, B[st] + 2); PUSH(0, B[st] + 4); } /* o estágio 0 lê a cor primária do fragmento (a da luz) */
    PUSH(1, 0x8F);                                                          /* iluminação ligada */
    PUSH(0, 0x1C2); PUSH(0, 0x1D9); PUSH(0, 0x1C3); PUSH(0xFF7FFFFFu, 0x1C4); PUSH(0, 0x1C0);
    PUSH((255u << 10), 0x142); PUSH(0x3C00, 0x144); PUSH(0, 0x145); PUSH(1, 0x149); /* uma luz direcional com a difusa verde. O shader não escreve o quatérnion, e o que ele não escreve
                                                                              * vale 1: (1, 1, 1, 1) leva o normal (0, 0, 1) para (1, 0, 0), e a luz vem de lá */
    PUSH(0x03008000, 0x200); PUSH(0xFF, 0x201); PUSH(1u << 28, 0x202);
    PUSH(0, 0x203); PUSH(0x10, 0x204); PUSH((2u << 28) | (32u << 16), 0x205);
    PUSH(1, 0x242); PUSH(0x10, 0x2BB); PUSH(0, 0x2BA); PUSH(0, 0x25E);
    PUSH(0, 0x2CB);
    w[nw++] = (0x13u << 26) | (0u << 21) | (0u << 12); w[nw++] = 0x2CCu | (0xFu << 16) | (1u << 20); w[nw++] = (0x13u << 26) | (1u << 21) | (1u << 12); w[nw++] = 0;
    PUSH(0x22u << 26, 0x2CC);
    PUSH(0, 0x2D5); PUSH(0x36F, 0x2D6);
    PUSH(3, 0x228); PUSH(0, 0x22A); PUSH(1, 0x22E);
    #undef PUSH
    const float verts[3][8] = {{-1, -1, 0, 1, 1, 0, 0, 1}, {1, -1, 0, 1, 1, 0, 0, 1}, {-1, 1, 0, 1, 1, 0, 0, 1}};
    sys_write(n, 0x1F040000, verts, sizeof verts);
    pica_process_list(n, LIST, (uint32_t)nw * 4);
    uint8_t px[4];
    uint32_t idx2 = ((2 >> 3) * 2 * 64 + (2 >> 3) * 64 + ((2 & 1) | ((2 & 1) << 1) | ((2 & 2) << 1) | ((2 & 2) << 2))) * 4;
    sys_read(n, 0x1F000000 + idx2, px, 4);
    CHECK(px[0] == 255 && px[1] == 0 && px[2] == 255 && px[3] == 0, "pica: o triângulo desenhado com a iluminação ligada sai verde opaco, a cor difusa da luz (bytes A B G R: %u %u %u %u)", px[0], px[1], px[2], px[3]);
    #undef F24
  }

  test_pica_exact(n); test_gpu_recursos(n);
  test_pica_vertices(n);
  /* ---- pica: o combinador geral (operandos, seletores de constante, anterior e buffer), a mistura padrão com alfa parcial e a amostragem linear de textura: um quadrado 8x8 por caso */
  {
    uint8_t px[4];
    PxCfg c;
    #define CFG_RESET() do { memset(&c, 0, sizeof c); c.v[0] = c.v[1] = c.v[2] = c.v[3] = 1; c.dst = 0; c.st[0][0] = 0; c.st[1][0] = 0x000F000F; } while (0) /* o estágio 1 repassa o anterior, a menos que o caso o configure */
    CFG_RESET();
    c.v[0] = 1; c.v[1] = 0.5f; c.v[2] = 0; c.st[0][1] = 0x00000001;                                   /* o operando 0 da cor é "um menos" */
    px_run(n, &c, px);
    CHECK(px[3] == 0 && px[2] == 127 && px[1] == 255 && px[0] == 255, "pica: o operando \"um menos a cor\" de (255, 128, 0) dá (0, 127, 255) (R G B A: %u %u %u %u)", px[3], px[2], px[1], px[0]);
    CFG_RESET();
    c.v[0] = 0.5f; c.v[1] = 0; c.v[2] = 0; c.v[3] = 1; c.st[0][1] = 2u << 12;                          /* o alfa vem do canal vermelho */
    px_run(n, &c, px);
    CHECK(px[0] == 128, "pica: o operando \"alfa = canal vermelho\" leva o vermelho 128 para o alfa (%u)", px[0]);
    CFG_RESET();
    c.st[0][0] = 0x000E000E; c.st[0][3] = 0xFF204080u;                                                 /* a fonte é a constante do estágio */
    px_run(n, &c, px);
    CHECK(px[3] == 0x80 && px[2] == 0x40 && px[1] == 0x20 && px[0] == 0xFF, "pica: a fonte \"constante\" entrega a cor do estágio (R G B A: %02X %02X %02X %02X)", px[3], px[2], px[1], px[0]);
    CFG_RESET();
    c.st[1][0] = 0x00EF00EF; c.st[1][2] = 0x00010001; c.st[1][3] = 0xFF808080u;                        /* o estágio 1 multiplica o anterior pela constante 0x80 */
    px_run(n, &c, px);
    CHECK(px[3] == 128 && px[2] == 128 && px[1] == 128 && px[0] == 255, "pica: a fonte \"anterior\" leva o resultado do estágio 0 ao estágio 1 (255 vezes 0x80 = 128; %u %u %u %u)", px[3], px[2], px[1], px[0]);
    CFG_RESET();
    c.buf = 0xFF30D0A0u; c.st[1][0] = 0x000D000D;                                                      /* o estágio 1 repete o buffer (o estágio 0 não o atualiza) */
    px_run(n, &c, px);
    CHECK(px[3] == 0xA0 && px[2] == 0xD0 && px[1] == 0x30 && px[0] == 0xFF, "pica: a fonte \"buffer\" entrega a cor do buffer e não a do estágio anterior (R G B A: %02X %02X %02X %02X)", px[3], px[2], px[1], px[0]);
    /* mistura padrão (alfa da fonte e um menos o alfa) com alfa parcial: 128 vermelho sobre o fundo (60, 0, 255, 255) */
    CFG_RESET();
    c.v[0] = 1; c.v[1] = 0; c.v[2] = 0; c.v[3] = 0.5f; c.b100 = 0x100; c.b101 = 0x76760000u;
    { uint8_t d[4] = {255, 255, 0, 60}; memcpy(&c.dst, d, 4); }                                       /* A, B, G, R na memória */
    px_run(n, &c, px);
    CHECK(px[3] == 158 && px[2] == 0 && px[1] == 127 && px[0] == 191, "pica: a mistura padrão com alfa 128: R = 128 + 60 * 127 / 255 = 157,9, B = 255 * 127 / 255, A = 64 + 127 (R G B A: %u %u %u %u)", px[3], px[2], px[1], px[0]);
    /* textura 2x2 com filtro linear: os texels valem 0, 200 (primeira linha) e 100, 40 (segunda) */
    CFG_RESET();
    c.tex = true; c.st[0][0] = 0x00030003; c.tc[0] = 0.5f; c.tc[1] = 0.5f;
    px_run(n, &c, px);
    CHECK(px[3] == 85 && px[0] == 85, "pica: no centro da textura o filtro linear soma os quatro texels com o mesmo peso (0 + 200 + 100 + 40) / 4 = 85 (R G B A: %u %u %u %u)", px[3], px[2], px[1], px[0]);
    c.tc[0] = 0.375f;                                                                                  /* x = 0,25 entre o texel 0 e o 1, y = 0,5 */
    px_run(n, &c, px);
    CHECK(px[3] == 68, "pica: fora do centro os pesos mudam: 0,375 * 0 + 0,125 * 200 + 0,375 * 100 + 0,125 * 40 = 67,5 (R G B A: %u %u %u %u)", px[3], px[2], px[1], px[0]);
    c.tc[0] = 1.0f; c.tc[1] = 0.5f;                                                                    /* na borda direita o vizinho é prendido ao último texel */
    px_run(n, &c, px);
    CHECK(px[3] == 120, "pica: na borda direita o vizinho que não existe repete o último texel: (200 + 40) / 2 = 120 (R G B A: %u %u %u %u)", px[3], px[2], px[1], px[0]);
    c.tc[0] = 0.5f; c.tc[1] = 1.0f;                                                                    /* e na borda de baixo */
    px_run(n, &c, px);
    CHECK(px[3] == 70, "pica: na borda de baixo o vizinho repete a última linha: (100 + 40) / 2 = 70 (R G B A: %u %u %u %u)", px[3], px[2], px[1], px[0]);
    /* o caminho dos vértices: inteiros de 16 bits com sinal, primeiro vértice diferente de zero e um desvio que separa o grupo de 8 */
    CFG_RESET();
    c.v[1] = 0; c.s16 = true;
    px_run(n, &c, px);
    CHECK(px[3] == 255 && px[2] == 0 && px[1] == 255 && px[0] == 255, "pica: vértices em inteiros de 16 bits com sinal (R G B A: %u %u %u %u)", px[3], px[2], px[1], px[0]);
    CFG_RESET();
    uint8_t todos[256];
    c.v[1] = 0; c.first = 3; c.all = todos;
    px_run(n, &c, px);
    int pintados = 0;
    for (int i = 0; i < 64; i++) pintados += todos[4 * i + 3] == 255 && todos[4 * i + 2] == 0 && todos[4 * i] == 255;
    CHECK(pintados == 64, "pica: o desenho começa no vértice de 0x22A e cobre o alvo (%d pixels de 64)", pintados);
    CFG_RESET();
    c.ramo = true;
    px_run(n, &c, px);
    CHECK(px[3] == 112 && px[2] == 112 && px[0] == 255, "pica: o desvio que só os vértices com x negativo tomam dá o degradê de preto a branco: 255 * 3,5 / 8 = 111,6 (R G B A: %u %u %u %u)", px[3], px[2], px[1], px[0]);
    #undef CFG_RESET
  }

  /* ---- pica: a névoa mistura a cor do fragmento com a da névoa pelo fator da tabela, lida (e interpolada) pela profundidade; o alfa não muda */
  {
    static const int C[4] = {200, 60, 10, 90}, F[3] = {40, 180, 250}, Z[4] = {1, 5, 11, 15};
    static const int DD[4] = {0, 0, 0, 0};
    int ruins = 0;
    for (int m = 1; m <= 2; m++) for (int k = 0; k < 4; k++) {
      PxCfg c;
      uint8_t px[4];
      px_base(&c, C, DD);
      c.fog = m; c.fogcol = (uint32_t)F[0] | (uint32_t)F[1] << 8 | (uint32_t)F[2] << 16;
      c.zoff = ((float)Z[k] + 0.03f) / 16;
      px_run(n, &c, px);
      double z = m == 1 ? c.zoff : 1 - c.zoff, f = z * 128 * 16 / 2047;
      for (int ch = 0; ch < 3; ch++) { int want = (int)(C[ch] * f + F[ch] * (1 - f) + 0.5); if (abs(px[3 - ch] - want) > (fabs(C[ch] * f + F[ch] * (1 - f) + 0.5 - want) < 0.02 ? 1 : 0)) { ruins++; CHECK(0, "pica: névoa modo %d z %g canal %d: saiu %d, esperado %d", m, z, ch, px[3 - ch], want); } }
      if (px[0] != C[3]) ruins++;
    }
    CHECK(ruins == 0, "pica: a névoa bate com a conta real, nas duas direções da profundidade (%d diferentes)", ruins);
  }

  /* ---- pica: o estágio final inteiro contra a conta com números reais: 5 equações x 15 fatores de origem x 15 de destino em RGB e em alfa (as combinações do alfa são outras, trocadas por uma
   * permutação, e também passam por todas), as 16 operações lógicas, as 8 funções do teste de alfa e as 16 máscaras de cor */
  {
    static const int S[4] = {200, 100, 30, 150}, Dd[4] = {20, 220, 90, 60}, K[4] = {70, 160, 250, 110};
    PxCfg c;
    uint8_t px[4];
    int ruins = 0, total = 0, mostrados = 0;
    for (int er = 0; er < 5; er++) for (int sf = 0; sf < 15; sf++) for (int df = 0; df < 15; df++) {
      int ea = (er + 2) % 5, sa = (sf + 3) % 15, da = (df + 5) % 15;
      px_base(&c, S, Dd);
      c.b100 = 0x100;
      c.b101 = (uint32_t)er | ((uint32_t)ea << 8) | ((uint32_t)sf << 16) | ((uint32_t)df << 20) | ((uint32_t)sa << 24) | ((uint32_t)da << 28);
      c.b103 = (uint32_t)K[0] | ((uint32_t)K[1] << 8) | ((uint32_t)K[2] << 16) | ((uint32_t)K[3] << 24);
      px_run(n, &c, px);
      const int got[4] = {px[3], px[2], px[1], px[0]};
      for (int ch = 0; ch < 4; ch++) {
        int want = mix_ref(ch == 3 ? ea : er, ch == 3 ? sa : sf, ch == 3 ? da : df, S, Dd, K, ch);
        total++;
        if (got[ch] != want) {
          ruins++;
          if (mostrados++ < 6) CHECK(0, "pica: mistura equação %d fatores %d e %d no canal %d: saiu %d, esperado %d", ch == 3 ? ea : er, ch == 3 ? sa : sf, ch == 3 ? da : df, ch, got[ch], want);
        }
      }
    }
    CHECK(ruins == 0, "pica: a mistura (5 equações x 225 pares de fatores, RGB e alfa) bate com a conta real arredondada: %d de %d canais diferentes", ruins, total);
    ruins = 0; total = 0;
    for (int op = 0; op < 16; op++) {
      px_base(&c, S, Dd);
      c.lop = (uint32_t)op + 1;                                        /* b100 = 0: a mistura desligada, vale a operação lógica */
      px_run(n, &c, px);
      const int got[4] = {px[3], px[2], px[1], px[0]};
      for (int ch = 0; ch < 4; ch++) {
        total++;
        if (got[ch] != logic_ref(op, S[ch], Dd[ch])) { ruins++; CHECK(0, "pica: operação lógica %d no canal %d: saiu %02X, esperado %02X", op, ch, got[ch], logic_ref(op, S[ch], Dd[ch])); }
      }
    }
    CHECK(ruins == 0, "pica: as 16 operações lógicas batem com a tabela por nome (%d de %d canais errados)", ruins, total);
    ruins = 0; total = 0;
    for (int fn = 0; fn < 8; fn++) for (int ref = 99; ref <= 101; ref++) {
      px_base(&c, S, Dd);
      c.v[3] = 100 / 255.0f;                                           /* o alfa do fragmento é 100 */
      c.b104 = 1u | ((uint32_t)fn << 4) | ((uint32_t)ref << 8);
      px_run(n, &c, px);
      const int a = 100;
      bool passa = fn == 0 ? false : fn == 1 ? true : fn == 2 ? a == ref : fn == 3 ? a != ref : fn == 4 ? a < ref : fn == 5 ? a <= ref : fn == 6 ? a > ref : a >= ref;
      total++;
      if (px[3] != (passa ? S[0] : Dd[0])) { ruins++; CHECK(0, "pica: teste de alfa função %d contra %d: o pixel %s (R = %d)", fn, ref, passa ? "devia ser desenhado" : "devia ficar como estava", px[3]); }
    }
    CHECK(ruins == 0, "pica: as 8 funções do teste de alfa (contra 99, 100 e 101) deixam passar o que devem (%d de %d erradas)", ruins, total);
    ruins = 0; total = 0;
    for (int mask = 0; mask < 16; mask++) {
      px_base(&c, S, Dd);
      c.b107 = ((uint32_t)mask << 8) | 0x11u;                         /* com o teste de profundidade ligado e a função "sempre" (passa): assim a máscara 0 não vira o padrão do px_run */
      px_run(n, &c, px);
      const int got[4] = {px[3], px[2], px[1], px[0]};
      for (int ch = 0; ch < 4; ch++) {
        total++;
        int want = (mask >> ch) & 1 ? S[ch] : Dd[ch];
        if (got[ch] != want) { ruins++; CHECK(0, "pica: máscara de cor %X no canal %d: saiu %d, esperado %d", mask, ch, got[ch], want); }
      }
    }
    CHECK(ruins == 0, "pica: a máscara de cor liga e desliga cada canal (%d de %d canais errados)", ruins, total);
  }

  /* ---- pica: os formatos do buffer de cor (RGBA8, RGB8, RGB5A1, RGB565, RGBA4: a posição dos campos nos bytes da memória) e do de profundidade (D16, D24 e D24S8: a função "menor" funciona nos três e
   * o valor gravado volta igual) */
  {
    static const int S[4] = {200, 100, 30, 150}, Dd[4] = {20, 220, 90, 60};
    PxCfg c;
    uint8_t px[4], all[256];
    int ruins = 0, total = 0;
    static const int CBYTES[5] = {4, 3, 2, 2, 2};
    for (int fmt = 0; fmt < 5; fmt++) {
      px_base(&c, S, Dd);
      c.cfmt1 = (uint32_t)fmt + 1;
      c.all = all;
      px_run(n, &c, px);
      int mi = 0x3 | (0x3 << 1);
      mi = (3 & 1) | ((3 & 1) << 1) | ((3 & 2) << 1) | ((3 & 2) << 2);
      const uint8_t *q = all + mi * CBYTES[fmt];
      int got[4], want[4] = {S[0], S[1], S[2], S[3]}, tol = 0;
      switch (fmt) {
      case 0: got[0] = q[3]; got[1] = q[2]; got[2] = q[1]; got[3] = q[0]; break;                  /* R G B A nos bytes 3 2 1 0 */
      case 1: got[0] = q[2]; got[1] = q[1]; got[2] = q[0]; got[3] = 255; want[3] = 255; break;     /* B G R: R no byte 2 */
      case 2: { int v = q[0] | (q[1] << 8); got[0] = (v >> 11) & 31; got[1] = (v >> 6) & 31; got[2] = (v >> 1) & 31; got[3] = (v & 1) * 255; for (int k = 0; k < 3; k++) want[k] >>= 3; want[3] = 255; tol = 1; break; }
      case 3: { int v = q[0] | (q[1] << 8); got[0] = (v >> 11) & 31; got[1] = (v >> 5) & 63; got[2] = v & 31; got[3] = 255; want[0] >>= 3; want[1] >>= 2; want[2] >>= 3; want[3] = 255; tol = 1; break; }
      default: { int v = q[0] | (q[1] << 8); got[0] = (v >> 12) & 15; got[1] = (v >> 8) & 15; got[2] = (v >> 4) & 15; got[3] = v & 15; for (int k = 0; k < 4; k++) want[k] >>= 4; tol = 1; break; }
      }
      for (int ch = 0; ch < 4; ch++) {
        total++;
        if (abs(got[ch] - want[ch]) > tol) { ruins++; CHECK(0, "pica: formato de cor %d no canal %d: o campo na memória vale %d, esperado %d", fmt, ch, got[ch], want[ch]); }
      }
    }
    { /* a leitura do destino em RGB8: a operação lógica XOR com o pixel (B, G, R) que já estava no buffer */
      uint8_t dr[64 * 3];
      for (int i = 0; i < 64; i++) { dr[3 * i] = 90; dr[3 * i + 1] = 220; dr[3 * i + 2] = 20; }
      px_base(&c, S, Dd);
      c.cfmt1 = 2; c.lop = 12; c.dstraw = dr; c.dstlen = sizeof dr; c.all = all;
      px_run(n, &c, px);
      int mi = (3 & 1) | ((3 & 1) << 1) | ((3 & 2) << 1) | ((3 & 2) << 2);
      const uint8_t *q = all + mi * 3;
      total++;
      if (q[2] != (200 ^ 20) || q[1] != (100 ^ 220) || q[0] != (30 ^ 90)) { ruins++; CHECK(0, "pica: XOR sobre um destino RGB8: saiu R %d G %d B %d, esperado %d %d %d", q[2], q[1], q[0], 200 ^ 20, 100 ^ 220, 30 ^ 90); }
    }
    CHECK(ruins == 0, "pica: os 5 formatos do buffer de cor guardam os campos nos bytes certos (%d de %d campos errados)", ruins, total);
    ruins = 0; total = 0;
    static const int DFMT[3] = {0, 2, 3};
    for (int di = 0; di < 3; di++) for (int rel = -1; rel <= 1; rel++) {
      uint32_t dep;
      uint8_t sten;
      px_base(&c, S, Dd);
      c.dbuf = true; c.zoff = 0.5f; c.dfmt1 = (uint32_t)DFMT[di] + 1;
      uint32_t dnew = DFMT[di] == 0 ? 0x800000u : 0x800000u;          /* 0,5 em 16 bits (0x8000) e em 24 bits (0x800000), comparados já em 24 bits */
      c.dold = dnew + (uint32_t)(rel * (DFMT[di] == 0 ? 0x100 : 1)); /* no D16 o passo menor é 0x100 em 24 bits */
      c.b107 = 0xF00u | 0x1000u | 0x1u | (4u << 4);                    /* profundidade: menor */
      px_run_ex(n, &c, px, &dep, &sten);
      bool passa = rel > 0;                                           /* o fragmento (dnew) é menor que o do buffer só quando dold > dnew */
      total++;
      bool ok = px[3] == (passa ? S[0] : Dd[0]) && dep == (passa ? dnew : c.dold);
      if (!ok) { ruins++; CHECK(0, "pica: profundidade D%s com o fragmento %s: cor R = %d, profundidade %06X (esperado %s)", DFMT[di] == 0 ? "16" : DFMT[di] == 2 ? "24" : "24S8", rel < 0 ? "menor" : rel == 0 ? "igual" : "maior", px[3], dep, passa ? "desenhado e profundidade nova" : "intacto"); }
    }
    CHECK(ruins == 0, "pica: a função \"menor\" e a gravação da profundidade funcionam em D16, D24 e D24S8 (%d de %d erradas)", ruins, total);
  }

  /* ---- pica: as topologias (lista, tira e leque), os índices de 8 e de 16 bits e o recorte. Um quadrado de duas formas diferentes tem de cobrir cada um dos 64 pixels exatamente uma vez (a soma de
   * 64 + 64 daria 128 num pixel coberto duas vezes, e 0 numa lacuna, na diagonal compartilhada); o recorte "só dentro" e "só fora" desenham o retângulo e o complemento */
  {
    static const int B64[4] = {64, 64, 64, 64}, D0[4] = {0, 0, 0, 0}, S[4] = {200, 100, 30, 150}, Dd[4] = {20, 220, 90, 60};
    static const float Q[4][12] = {{-1, -1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}, {1, -1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1},
                                   {-1, 1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}, {1, 1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}};
    static const uint8_t I8_LISTA[6] = {0, 1, 2, 2, 1, 3}, I8_TIRA[4] = {0, 1, 2, 3}, I8_LEQUE[4] = {0, 1, 3, 2};
    static const uint16_t I16_LISTA[6] = {0, 1, 2, 2, 1, 3}, I16_LEQUE[4] = {0, 1, 3, 2};
    static const uint16_t I16_ALTOS[6] = {256, 257, 258, 258, 257, 259};   /* o byte alto do índice vale 1: um índice lido só pelo byte baixo erraria */
    static float GRANDE[260][12];
    for (int k = 0; k < 4; k++) memcpy(GRANDE[256 + k], Q[k], sizeof Q[k]);
    static const float BORBOLETA[6][12] = {                              /* dois triângulos que dividem a aresta horizontal em y = -0,125 (o centro da linha 3 do alvo) */
      {-1, -0.125f, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}, {1, -0.125f, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}, {0, -1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1},
      {-1, -0.125f, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}, {0, 1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}, {1, -0.125f, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}};
    static const float F_LEQUE[4][12] = {{-1, -1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}, {1, -1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1},
                                         {1, 1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}, {-1, 1, 0, 1, 0.25f, 0.25f, 0.25f, 0.25f, 0, 0, 0, 1}};
    static const struct { const char *nome; int prim, nv, nidx; bool idx16; const float *vtx; const void *idx; } F[] = {
      {"lista", 0, 0, 0, false, NULL, NULL},
      {"tira", 1, 4, 0, false, &Q[0][0], NULL},
      {"leque", 2, 4, 0, false, &F_LEQUE[0][0], NULL},
      {"lista com índices de 8 bits", 0, 4, 6, false, &Q[0][0], I8_LISTA},
      {"lista com índices de 16 bits", 0, 4, 6, true, &Q[0][0], I16_LISTA},
      {"tira com índices de 8 bits", 1, 4, 4, false, &Q[0][0], I8_TIRA},
      {"leque com índices de 8 bits", 2, 4, 4, false, &Q[0][0], I8_LEQUE},
      {"leque com índices de 16 bits", 2, 4, 4, true, &Q[0][0], I16_LEQUE},
      {"lista com índices de 16 bits acima de 255", 0, 260, 6, true, &GRANDE[0][0], I16_ALTOS},
    };
    PxCfg c;
    uint8_t px[4], all[256];
    int ruins = 0, total = 0;
    for (size_t f = 0; f < sizeof F / sizeof F[0]; f++) {
      px_base(&c, B64, D0);
      c.v[0] = c.v[1] = c.v[2] = c.v[3] = 0.25f;                       /* 64 em cada canal (a lista padrão usa c.v; as outras usam a cor dos vértices) */
      c.b100 = 0x100; c.b101 = 0x11110000u;                            /* mistura: soma, fator 1 na origem e 1 no destino */
      c.prim = F[f].prim; c.nv = F[f].nv; c.vtx = F[f].vtx; c.idx = F[f].idx; c.nidx = F[f].nidx; c.idx16 = F[f].idx16; c.all = all;
      c.cull = 2;                                                      /* mantém o anti-horário: o sentido de todas as formas acima (a tira troca a ordem dos triângulos pares para mantê-lo) */
      px_run(n, &c, px);
      int errados = 0, primeiro = -1;
      for (int i = 0; i < 64; i++) for (int ch = 0; ch < 4; ch++) if (abs(all[4 * i + ch] - 64) > 1) { errados++; if (primeiro < 0) primeiro = 4 * i + ch; }
      total++;
      if (errados) { ruins++; CHECK(0, "pica: %s não cobre cada pixel exatamente uma vez (%d bytes fora de 64 em 256: lacuna ou cobertura dupla; o primeiro é o byte %d, que vale %d)", F[f].nome, errados, primeiro, all[primeiro]); }
    }
    CHECK(ruins == 0, "pica: o quadrado em lista, tira, leque e com índices de 8 e de 16 bits cobre cada pixel exatamente uma vez (%d de %d formas erradas)", ruins, total);
    ruins = 0; total = 0;
    px_base(&c, B64, D0);                                              /* a aresta horizontal dividida: os 8 pixels da linha 3 têm o centro sobre ela e ficam com um só dos triângulos */
    c.v[0] = c.v[1] = c.v[2] = c.v[3] = 0.25f; c.b100 = 0x100; c.b101 = 0x11110000u; c.nv = 6; c.vtx = &BORBOLETA[0][0]; c.all = all;
    px_run(n, &c, px);
    for (int X = 0; X < 8; X++) {
      int mi = (X & 1) | ((3 & 1) << 1) | ((X & 2) << 1) | ((3 & 2) << 2) | ((X & 4) << 2) | ((3 & 4) << 3);
      total++;
      if (abs(all[mi * 4 + 3] - 64) > 1) { ruins++; CHECK(0, "pica: na aresta horizontal compartilhada o pixel (%d, 3) vale %d, esperado 64", X, all[mi * 4 + 3]); }
    }
    CHECK(ruins == 0, "pica: os pixels com o centro sobre uma aresta horizontal compartilhada ficam com um só dos dois triângulos (%d de %d errados)", ruins, total);
    ruins = 0; total = 0;
    static const int MODOS[3] = {0, 1, 3};
    for (int mi_ = 0; mi_ < 3; mi_++) {
      px_base(&c, S, Dd);
      c.scis = (uint32_t)MODOS[mi_]; c.scis_a = 2u | (1u << 16); c.scis_b = 5u | (4u << 16);   /* o retângulo de (2, 1) a (5, 4), incluídos */
      c.all = all;
      px_run(n, &c, px);
      for (int Y = 0; Y < 8; Y++) for (int X = 0; X < 8; X++) {
        bool dentro = X >= 2 && X <= 5 && Y >= 1 && Y <= 4;
        bool desenha = MODOS[mi_] == 0 ? true : MODOS[mi_] == 1 ? !dentro : dentro;
        int mi = (X & 1) | ((Y & 1) << 1) | ((X & 2) << 1) | ((Y & 2) << 2) | ((X & 4) << 2) | ((Y & 4) << 3);
        total++;
        if (all[mi * 4 + 3] != (desenha ? S[0] : Dd[0])) { ruins++; if (ruins <= 4) CHECK(0, "pica: recorte modo %d no pixel (%d, %d): R = %d, esperado %d", MODOS[mi_], X, Y, all[mi * 4 + 3], desenha ? S[0] : Dd[0]); }
      }
    }
    CHECK(ruins == 0, "pica: o recorte desligado, só dentro e só fora desenham os pixels certos do retângulo (%d de %d pixels errados)", ruins, total);
  }

  /* ---- pica: o endereço de textura dentro da VRAM física é VRAM mesmo que exista uma página virtual com o mesmo número (o X tem a textura do cômodo em 0x181BF880 e a lia do FCRAM zerado) */
  {
    static const int D0[4] = {0, 0, 0, 0};
    static uint8_t colide[0x1000] __attribute__((aligned(4096)));
    mem_map(n, 0x18050000u, colide, sizeof colide, PERM_R | PERM_W); /* o endereço virtual 0x18050000 existe: a textura (física 0x18050000) pode ser lida errado como linear */
    uint8_t tex[256];
    memset(tex, 200, sizeof tex);
    PxCfg c;
    uint8_t px[4];
    px_base(&c, D0, D0);
    c.st[0][0] = 0x00030003u;                                                /* o estágio 0 só repassa a textura 0 */
    c.texdata = tex; c.texlen = sizeof tex; c.texfmt = 0; c.texw = 8; c.texh = 8; c.tcmap = true; c.tcoff = 0; c.tcscale = 1; c.texparam = 0;
    px_run(n, &c, px);
    CHECK(px[0] == 200 && px[3] == 200, "pica: a textura em endereço da VRAM física é lida da VRAM e não do FCRAM mesmo com uma página virtual de mesmo número (%d %d)", px[0], px[3]);
    n->app_region_size = 96u << 20; /* nem com a região maior (Sun e Moon), em que a memória linear teria esse número na faixa antiga */
    px_run(n, &c, px);
    CHECK(px[0] == 200 && px[3] == 200, "pica: a VRAM física vence também com a região do aplicativo de 96 MiB (%d %d)", px[0], px[3]);
    n->app_region_size = 64u << 20;
    memset(n->fcram + 0x4050000u, 0, 256);
    mem_unmap(n, 0x18050000u, sizeof colide);
  }

  /* ---- pica: os modos de borda da textura (prender na borda, cor de borda, repetir e espelhar), nos dois eixos, com a amostragem do vizinho mais próximo: uma textura 8x8 em que o vermelho
   * diz a coluna e o verde a linha do texel, lida com coordenadas de -1 a 2 (o pixel X do alvo cai no texel -7, -4, -1, 2, 5, 8, 11 e 14) */
  {
    static const int D0[4] = {0, 0, 0, 0};
    static const uint32_t BORDA = 250u | (5u << 8) | (120u << 16) | (255u << 24);
    uint8_t tex[256], all[256];
    for (int ty = 0; ty < 8; ty++) for (int tx = 0; tx < 8; tx++) {
      int ry = 7 - ty, mi = (tx & 1) | ((ry & 1) << 1) | ((tx & 2) << 1) | ((ry & 2) << 2) | ((tx & 4) << 2) | ((ry & 4) << 3); /* guardada de cabeça para baixo, em blocos de Morton */
      tex[mi * 4 + 3] = (uint8_t)(16 * tx + 8); tex[mi * 4 + 2] = (uint8_t)(16 * ty + 8); tex[mi * 4 + 1] = 0; tex[mi * 4 + 0] = 255;
    }
    PxCfg c;
    uint8_t px[4];
    int ruins = 0, total = 0, mostrados = 0;
    for (int ws = 0; ws < 4; ws++) for (int wt = 0; wt < 4; wt++) {
      px_base(&c, D0, D0);
      c.st[0][0] = 0x00030003u;
      c.texdata = tex; c.texlen = sizeof tex; c.texfmt = 0; c.texw = 8; c.texh = 8; c.tcmap = true; c.tcoff = -1; c.tcscale = 3;
      c.texparam = ((uint32_t)ws << 12) | ((uint32_t)wt << 8); c.texborder = BORDA; c.all = all;
      px_run(n, &c, px);
      for (int Y = 0; Y < 8; Y++) for (int X = 0; X < 8; X++) {
        int ix = (int)floor(-8.0 + 3.0 * (X + 0.5)), iy = (int)floor(-8.0 + 3.0 * (Y + 0.5)), t[2] = {ix, iy}, modo[2] = {ws, wt}, res[2];
        bool borda = false;
        for (int e = 0; e < 2; e++) {
          int i = t[e], m = ((i % 16) + 16) % 16;
          switch (modo[e]) {
          case 0: res[e] = i < 0 ? 0 : i > 7 ? 7 : i; break;                       /* prender na borda */
          case 1: if (i < 0 || i > 7) borda = true; res[e] = i; break;            /* cor de borda */
          case 2: res[e] = ((i % 8) + 8) % 8; break;                              /* repetir */
          default: res[e] = m < 8 ? m : 15 - m; break;                            /* espelhar */
          }
        }
        int mi = (X & 1) | ((Y & 1) << 1) | ((X & 2) << 1) | ((Y & 2) << 2) | ((X & 4) << 2) | ((Y & 4) << 3);
        const int got[4] = {all[mi * 4 + 3], all[mi * 4 + 2], all[mi * 4 + 1], all[mi * 4 + 0]};
        const int want[4] = {borda ? 250 : 16 * res[0] + 8, borda ? 5 : 16 * res[1] + 8, borda ? 120 : 0, 255};
        total++;
        if (got[0] != want[0] || got[1] != want[1] || got[2] != want[2] || got[3] != want[3]) {
          ruins++;
          if (mostrados++ < 6) CHECK(0, "pica: borda S=%d T=%d no pixel (%d, %d), texel (%d, %d): saiu %d %d %d %d, esperado %d %d %d %d", ws, wt, X, Y, ix, iy, got[0], got[1], got[2], got[3], want[0], want[1], want[2], want[3]);
        }
      }
    }
    CHECK(ruins == 0, "pica: os 4 modos de borda nos dois eixos (16 combinações, 64 pixels cada) amostram o texel que a conta manda (%d de %d pixels errados)", ruins, total);
  }

  /* ---- pica: as texturas ETC1 e ETC1A4 contra o decodificador de referência: 64 blocos aleatórios de cada formato (individual, diferencial, as duas orientações, as oito tabelas), um tile 8x8 por
   * desenho; a textura ETC1 desenhada tem de dar os mesmos 64 pixels da mesma imagem em RGBA8 (que o modelo decodificou), passando pelo mesmo pipeline */
  {
    uint32_t rs = 0x2468ACE1u;
    #define RND() (rs = rs * 1664525u + 1013904223u, rs >> 8)
    static const int D0[4] = {0, 0, 0, 0};
    PxCfg c;
    uint8_t out_e[256], out_r[256];
    int ruins = 0, total = 0, mostrados = 0;
    for (int fmt = 0xC; fmt <= 0xD; fmt++) for (int t = 0; t < 64; t++) {
      uint8_t etc[64], rgba[256];
      size_t bs = fmt == 0xC ? 8 : 16;
      for (size_t i = 0; i < bs * 4; i++) etc[i] = (uint8_t)RND();
      for (int bl = 0; bl < 4; bl++) {
        uint8_t *cb = etc + bl * bs + (fmt == 0xD ? 8 : 0);
        if (t < 32) cb[4] = (uint8_t)((cb[4] & ~3) | (t & 3));         /* o byte 3 da especificação é o byte 4 da memória (invertido): diferencial = bit 1, orientação = bit 0; os 32 primeiros tiles fixam os quatro modos */
        if ((cb[4] >> 1) & 1) {                                          /* modo diferencial: base + delta tem de ficar em 0 a 31 (a especificação proíbe o resto; o resultado ali é indefinido) */
          for (int k = 0; k < 3; k++) {
            uint8_t *sb = &cb[7 - k];
            int c1 = *sb >> 3, d = *sb & 7;
            if (d > 3) d -= 8;
            if (c1 + d < 0 || c1 + d > 31) *sb = (uint8_t)(*sb & ~7);
          }
        }
        int px[16][3];
        etc1_ref(cb, px);
        for (int i = 0; i < 16; i++) {
          int x = (bl & 1) * 4 + i / 4, Y = (bl >> 1) * 4 + i % 4;       /* o pixel (x, y) do bloco fica em i = x * 4 + y */
          int mi = (x & 1) | ((Y & 1) << 1) | ((x & 2) << 1) | ((Y & 2) << 2) | ((x & 4) << 2) | ((Y & 4) << 3);
          int a = 255;
          if (fmt == 0xD) { const uint8_t *ab = etc + bl * bs; a = ((i & 1) ? ab[i >> 1] >> 4 : ab[i >> 1] & 15) * 17; }
          rgba[mi * 4 + 0] = (uint8_t)a; rgba[mi * 4 + 1] = (uint8_t)px[i][2]; rgba[mi * 4 + 2] = (uint8_t)px[i][1]; rgba[mi * 4 + 3] = (uint8_t)px[i][0];
        }
      }
      for (int pass = 0; pass < 2; pass++) {
        uint8_t px[4];
        px_base(&c, D0, D0);
        c.st[0][0] = 0x00030003u;
        c.texdata = pass ? rgba : etc; c.texlen = pass ? sizeof rgba : bs * 4; c.texfmt = pass ? 0u : (uint32_t)fmt; c.texw = 8; c.texh = 8; c.tcmap = true;
        c.all = pass ? out_r : out_e;
        px_run(n, &c, px);
      }
      total++;
      if (memcmp(out_e, out_r, 256)) {
        ruins++;
        int first = 0;
        while (first < 256 && out_e[first] == out_r[first]) first++;
        if (mostrados++ < 4) CHECK(0, "pica: textura %s, tile %d: a decodificação difere no byte %d (%02X contra %02X)", fmt == 0xC ? "ETC1" : "ETC1A4", t, first, out_e[first], out_r[first]);
      }
    }
    CHECK(ruins == 0, "pica: ETC1 e ETC1A4 (128 tiles aleatórios) decodificam como o decodificador de referência (%d de %d tiles diferentes)", ruins, total);
    #undef RND
  }

  /* ---- pica: o combinador contra a conta com números reais: as 8 funções (de A, B e C, que aqui são a cor primária, a constante do estágio e o buffer) com as escalas 1, 2 e 4, em RGB e em alfa
   * (as combinações do alfa são outras, trocadas por uma permutação, e também passam por todas); os 10 operandos de cor e os 8 de alfa; e o produto escalar (DOT3_RGB e DOT3_RGBA) */
  {
    static const int A[4] = {100, 60, 30, 90}, B[4] = {70, 100, 150, 110}, C[4] = {90, 170, 20, 60}, Dd[4] = {20, 220, 90, 60};
    static const int OPS[8] = {0, 1, 2, 3, 4, 5, 8, 9};
    PxCfg c;
    uint8_t px[4];
    int ruins = 0, total = 0, mostrados = 0;
    for (int i = 0; i < 8; i++) for (int rs = 0; rs < 3; rs++) {
      int rop = OPS[i], aop = OPS[(i + 3) % 8], as = (rs + 1) % 3;
      px_base(&c, A, Dd);
      c.st[0][0] = 0;                                                  /* o estágio 0 passa a cor primária; o buffer vale zero nele, e só do estágio 1 em diante tem a cor do registrador */
      c.st[1][0] = 0x0DE00DE0u;                                        /* fontes 0, 1 e 2 de cor e de alfa: a primária, a constante do estágio e o buffer */
      c.st[1][2] = (uint32_t)rop | ((uint32_t)aop << 16);
      c.st[1][3] = (uint32_t)B[0] | ((uint32_t)B[1] << 8) | ((uint32_t)B[2] << 16) | ((uint32_t)B[3] << 24);
      c.st[1][4] = (uint32_t)rs | ((uint32_t)as << 16);
      c.buf = (uint32_t)C[0] | ((uint32_t)C[1] << 8) | ((uint32_t)C[2] << 16) | ((uint32_t)C[3] << 24);
      px_run(n, &c, px);
      const int got[4] = {px[3], px[2], px[1], px[0]};
      for (int ch = 0; ch < 4; ch++) {
        double v = tev_ref(ch == 3 ? aop : rop, A[ch] / 255.0, B[ch] / 255.0, C[ch] / 255.0);
        int esc = 1 << (ch == 3 ? as : rs), want = v <= 0 ? 0 : (int)(v * 255 + 0.5) * esc; /* o estágio arredonda para 8 bits e só depois multiplica pela escala */
        if (want > 255) want = 255;
        total++;
        if (abs(got[ch] - want) > ((ch == 3 ? aop : rop) == 3 ? esc : 0)) { /* na soma com sinal (A + B - 0,5) a conta cai sempre no meio de dois valores: vale qualquer um dos dois */
          ruins++;
          if (mostrados++ < 6) CHECK(0, "pica: combinador função %d escala %d no canal %d: saiu %d, esperado %d", ch == 3 ? aop : rop, ch == 3 ? as : rs, ch, got[ch], want);
        }
      }
    }
    CHECK(ruins == 0, "pica: as 8 funções do combinador com as escalas 1, 2 e 4, em RGB e em alfa, batem com a conta real arredondada (%d de %d canais diferentes)", ruins, total);
    { /* o que um estágio grava no buffer aparece dois estágios depois: o seguinte ainda lê a cor inicial */
      px_base(&c, A, Dd);
      c.upd = 0x1100;                                                  /* o estágio 0 grava cor e alfa no buffer */
      c.st[0][0] = 0;
      c.st[1][0] = 0x000D000Du;                                        /* e o 1 devolve o buffer */
      c.buf = 0x11223344;
      px_run(n, &c, px);
      CHECK(px[3] == 0x44 && px[2] == 0x33 && px[1] == 0x22 && px[0] == 0x11, "pica: o estágio 1 lê a cor inicial do buffer e não a que o estágio 0 acabou de gravar (%02X%02X%02X%02X)", px[0], px[1], px[2], px[3]);
      c.st[0][0] = 0x000D000Du; c.st[1][0] = 0x000F000Fu; c.upd = 0;
      px_run(n, &c, px);
      CHECK(px[0] == 0 && px[1] == 0 && px[2] == 0 && px[3] == 0, "pica: no estágio 0 o buffer vale zero (%02X%02X%02X%02X)", px[0], px[1], px[2], px[3]);
    }
    ruins = 0; total = 0;
    static const int ROPS[10] = {0, 1, 2, 3, 4, 5, 8, 9, 12, 13};
    for (int k = 0; k < 10; k++) {
      px_base(&c, A, Dd);
      c.st[0][1] = (uint32_t)ROPS[k];                                  /* o operando da fonte 0 de cor */
      px_run(n, &c, px);
      const int got[3] = {px[3], px[2], px[1]};
      int base = ROPS[k] <= 1 ? -1 : ROPS[k] <= 3 ? 3 : ROPS[k] <= 5 ? 0 : ROPS[k] <= 9 ? 1 : 2;   /* de qual canal sai o valor (-1: cada canal o seu) */
      bool inverte = ROPS[k] & 1;
      for (int ch = 0; ch < 3; ch++) {
        int v = A[base < 0 ? ch : base];
        int want = inverte ? 255 - v : v;
        total++;
        if (abs(got[ch] - want) > 1) { ruins++; CHECK(0, "pica: operando de cor %d no canal %d: saiu %d, esperado %d", ROPS[k], ch, got[ch], want); }
      }
      total++;
      if (px[0] != A[3]) { ruins++; CHECK(0, "pica: o operando de cor %d não pode mexer no alfa (saiu %d, esperado %d)", ROPS[k], px[0], A[3]); }
    }
    for (int k = 0; k < 8; k++) {
      px_base(&c, A, Dd);
      c.st[0][1] = (uint32_t)k << 12;                                  /* o operando da fonte 0 de alfa */
      px_run(n, &c, px);
      int v = A[k <= 1 ? 3 : k <= 3 ? 0 : k <= 5 ? 1 : 2], want = k & 1 ? 255 - v : v;
      total++;
      if (abs(px[0] - want) > 1) { ruins++; CHECK(0, "pica: operando de alfa %d: saiu %d, esperado %d", k, px[0], want); }
    }
    CHECK(ruins == 0, "pica: os 10 operandos de cor e os 8 de alfa fazem o que a documentação diz (%d de %d erradas)", ruins, total);
    ruins = 0; total = 0;
    static const int D3[4] = {210, 90, 40, 77}, V3[4] = {200, 100, 30, 150};
    double soma = 0;
    for (int ch = 0; ch < 3; ch++) soma += (V3[ch] / 255.0 - 0.5) * (D3[ch] / 255.0 - 0.5);
    soma *= 4;
    int d = (int)((soma < 0 ? 0 : soma > 1 ? 1 : soma) * 255 + 0.5);
    for (int rop = 6; rop <= 7; rop++) {
      px_base(&c, V3, Dd);
      c.st[0][0] = 0x0DE00DE0u;
      c.st[0][2] = (uint32_t)rop;                                      /* o alfa usa a substituição (a própria primária) */
      c.st[0][3] = (uint32_t)D3[0] | ((uint32_t)D3[1] << 8) | ((uint32_t)D3[2] << 16) | ((uint32_t)D3[3] << 24);
      px_run(n, &c, px);
      const int got[4] = {px[3], px[2], px[1], px[0]};
      for (int ch = 0; ch < 4; ch++) {
        int want = ch < 3 || rop == 7 ? d : V3[3];
        total++;
        if (abs(got[ch] - want) > 2) { ruins++; CHECK(0, "pica: DOT3 modo %d no canal %d: saiu %d, esperado %d", rop, ch, got[ch], want); }
      }
    }
    CHECK(ruins == 0, "pica: o produto escalar (DOT3_RGB só nas cores, DOT3_RGBA também no alfa) bate com 4 * soma((A - 0,5) * (B - 0,5)) = %d (%d de %d erradas)", d, ruins, total);
  }

  /* ---- pica: o teste de profundidade (8 funções contra menor, igual e maior) e o de estêncil (8 funções, as 8 operações em cada um dos três pontos, e a máscara de escrita do buffer) contra a
   * conta feita no teste, com a profundidade do fragmento em 0x800000 */
  {
    static const int S[4] = {200, 100, 30, 150}, Dd[4] = {20, 220, 90, 60};
    enum { DNEW = 0x800000 };
    PxCfg c;
    uint8_t px[4];
    uint32_t dep;
    uint8_t sten;
    int ruins = 0, total = 0;
    #define BASE_D() do { px_base(&c, S, Dd); c.dbuf = true; c.zoff = 0.5f; c.b107 = 0xF00u | 0x1000u | 0x1u | (1u << 4); } while (0) /* profundidade: teste ligado com a função "sempre" e a escrita ligada */
    for (int fn = 0; fn < 8; fn++) for (int rel = -1; rel <= 1; rel++) {
      BASE_D();
      c.dold = (uint32_t)(DNEW - rel);                                 /* rel = -1: o fragmento é menor que o do buffer */
      c.b107 = 0xF00u | 0x1000u | 0x1u | ((uint32_t)fn << 4);          /* teste ligado, a função, escrita da profundidade ligada */
      px_run_ex(n, &c, px, &dep, &sten);
      bool passa = fn == 0 ? false : fn == 1 ? true : fn == 2 ? rel == 0 : fn == 3 ? rel != 0 : fn == 4 ? rel < 0 : fn == 5 ? rel <= 0 : fn == 6 ? rel > 0 : rel >= 0;
      total++;
      bool ok = (px[3] == (passa ? S[0] : Dd[0])) && dep == (passa ? (uint32_t)DNEW : c.dold);
      if (!ok) { ruins++; CHECK(0, "pica: teste de profundidade função %d com o fragmento %s do buffer: cor R = %d, profundidade %06X (esperado %s)", fn, rel < 0 ? "menor" : rel == 0 ? "igual" : "maior", px[3], dep, passa ? "desenhado e profundidade nova" : "intacto"); }
    }
    CHECK(ruins == 0, "pica: as 8 funções do teste de profundidade (menor, igual e maior) desenham e gravam a profundidade só quando devem (%d de %d erradas)", ruins, total);
    for (int k = 0; k < 4; k++) {                                       /* no limite distante e além dele, em D24S8 e em D24: a conta em float passa de 24 bits por um */
      BASE_D();
      c.dold = DNEW; c.zoff = k & 1 ? 1.076f : 1.0f;
      if (k & 2) { c.dbuf = false; c.dfmt1 = 2 + 1; }
      px_run_ex(n, &c, px, &dep, &sten);
      CHECK(px[3] == S[0] && dep == 0xFFFFFF, "pica: a profundidade %g grava o valor mais distante, e não zero (o fundo da faixa do Surf escondia o Pokémon) (%06X)", c.zoff, dep);
    }
    ruins = 0; total = 0;
    BASE_D();
    c.dold = DNEW + 5;
    c.b107 = 0xF00u | 0x1u | (1u << 4);                                /* teste "sempre" e a escrita da profundidade desligada */
    px_run_ex(n, &c, px, &dep, &sten);
    CHECK(px[3] == S[0] && dep == c.dold, "pica: sem a escrita da profundidade (bit 12) o pixel é desenhado e a profundidade fica como estava (R = %d, profundidade %06X)", px[3], dep);
    BASE_D();
    c.dold = DNEW + 5;
    c.b107 = 0xF00u | 0x1000u | 0x1u | (1u << 4);
    c.dwr1 = 1u + 1u;                                                  /* 0x115 = 1: o estêncil grava, a profundidade não */
    px_run_ex(n, &c, px, &dep, &sten);
    CHECK(px[3] == S[0] && dep == c.dold, "pica: com o registrador de escrita (0x115) sem o bit da profundidade ela não é gravada (R = %d, profundidade %06X)", px[3], dep);
    /* estêncil: a função compara (referência & máscara) com (estêncil & máscara) */
    static const int SOLD[3] = {0, 5, 255};
    for (int fn = 0; fn < 8; fn++) for (int so = 0; so < 3; so++) {
      static const int REF = 5, MASK = 0xFF;
      BASE_D();
      c.dold = DNEW + 5;
      c.sold = (uint8_t)SOLD[so];
      c.b105 = 1u | ((uint32_t)fn << 4) | (0xFFu << 8) | ((uint32_t)REF << 16) | ((uint32_t)MASK << 24);
      c.b106 = 0 | (0 << 4) | (2u << 8);                               /* falha do estêncil: manter; falha da profundidade: manter; passou: substituir */
      px_run_ex(n, &c, px, &dep, &sten);
      int a = REF & MASK, b = SOLD[so] & MASK;
      bool passa = fn == 0 ? false : fn == 1 ? true : fn == 2 ? a == b : fn == 3 ? a != b : fn == 4 ? a < b : fn == 5 ? a <= b : fn == 6 ? a > b : a >= b;
      total++;
      bool ok = (px[3] == (passa ? S[0] : Dd[0])) && sten == (passa ? REF : SOLD[so]);
      if (!ok) { ruins++; CHECK(0, "pica: teste de estêncil função %d (referência %d contra %d): cor R = %d, estêncil %d (esperado %s)", fn, REF, SOLD[so], px[3], sten, passa ? "desenhado e estêncil substituído" : "intacto"); }
    }
    CHECK(ruins == 0, "pica: as 8 funções do teste de estêncil (contra 0, 5 e 255) deixam passar o que devem (%d de %d erradas)", ruins, total);
    ruins = 0; total = 0;
    /* as operações do estêncil, em cada um dos três pontos: falha do estêncil, falha da profundidade e passou */
    for (int ponto = 0; ponto < 3; ponto++) for (int op = 0; op < 8; op++) for (int so = 0; so < 3; so++) {
      BASE_D();
      c.sold = (uint8_t)SOLD[so];
      c.dold = ponto == 1 ? (uint32_t)DNEW - 1 : (uint32_t)DNEW + 5;   /* ponto 1: a profundidade falha (o fragmento é maior que o buffer com a função "menor") */
      c.b107 = 0xF00u | 0x1000u | 0x1u | (4u << 4);                    /* profundidade: menor */
      uint32_t ref = 77;
      /* ponto 0: o estêncil falha (função "nunca"); pontos 1 e 2: o estêncil passa (função "sempre") */
      c.b105 = 1u | ((ponto == 0 ? 0u : 1u) << 4) | (0xFFu << 8) | (ref << 16) | (0xFFu << 24);
      c.b106 = (ponto == 0 ? (uint32_t)op : 0u) | ((ponto == 1 ? (uint32_t)op : 0u) << 4) | ((ponto == 2 ? (uint32_t)op : 0u) << 8);
      px_run_ex(n, &c, px, &dep, &sten);
      int v = SOLD[so], r;
      switch (op) { case 0: r = v; break; case 1: r = 0; break; case 2: r = (int)ref; break; case 3: r = v < 255 ? v + 1 : 255; break; case 4: r = v > 0 ? v - 1 : 0; break; case 5: r = ~v & 255; break; case 6: r = (v + 1) & 255; break; default: r = (v - 1) & 255; break; }
      total++;
      bool desenha = ponto == 2;
      if (sten != r || px[3] != (desenha ? S[0] : Dd[0])) { ruins++; CHECK(0, "pica: operação de estêncil %d no ponto %d com o estêncil %d: saiu %d, esperado %d (R = %d)", op, ponto, v, sten, r, px[3]); }
    }
    CHECK(ruins == 0, "pica: as 8 operações do estêncil nos 3 pontos (falha do estêncil, falha da profundidade, passou) com 0, 5 e 255 (%d de %d erradas)", ruins, total);
    ruins = 0; total = 0;
    /* a máscara de escrita do buffer (bits 8 a 15 do registrador do teste): só os bits dela mudam no estêncil */
    for (int bm = 0; bm < 4; bm++) {
      static const int BMASK[4] = {0xFF, 0x0F, 0xF0, 0x00};
      BASE_D();
      c.dold = DNEW + 5;
      c.sold = 0x3C;
      c.b105 = 1u | (1u << 4) | ((uint32_t)BMASK[bm] << 8) | (0xA5u << 16) | (0xFFu << 24);
      c.b106 = 2u << 8;                                                /* passou: substituir pela referência 0xA5 */
      px_run_ex(n, &c, px, &dep, &sten);
      int want = (0xA5 & BMASK[bm]) | (0x3C & ~BMASK[bm] & 255);
      total++;
      if (sten != want) { ruins++; CHECK(0, "pica: máscara de escrita do estêncil %02X: saiu %02X, esperado %02X", BMASK[bm], sten, want); }
    }
    CHECK(ruins == 0, "pica: a máscara de escrita do buffer de estêncil (bits 8 a 15) limita os bits gravados (%d de %d erradas)", ruins, total);
    #undef BASE_D
  }

  /* ---- pica: culling de faces. KeepClockWise (1) mantém o triângulo horário e KeepCounterClockWise (2) o anti-horário (com y para cima na tela); 0 mantém os dois.
   * O sentido estava ao contrário: todo modelo 3D com culling sumia (a cena do X com o chão e a cúpula só aparecia depois da correção). */
  {
    enum { LIST = 0x0B050000 };
    static uint8_t lbuf[0x4000] __attribute__((aligned(4096)));
    mem_map(n, LIST, lbuf, sizeof lbuf, PERM_R | PERM_W);
    static const struct { int cull, cw; bool drawn; const char *what; } K[] = {
      {0, 0, true, "sem culling: o triângulo anti-horário é desenhado"}, {0, 1, true, "sem culling: o horário também"},
      {1, 0, false, "KeepClockWise: o anti-horário é descartado"}, {1, 1, true, "KeepClockWise: o horário é mantido"},
      {2, 0, true, "KeepCounterClockWise: o anti-horário é mantido"}, {2, 1, false, "KeepCounterClockWise: o horário é descartado"}};
    for (unsigned k = 0; k < sizeof K / sizeof *K; k++) {
      memset(lbuf, 0, sizeof lbuf);
      uint32_t *w = (uint32_t *)lbuf;
      int nw = 0;
      #define PUSH(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
      #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); b_ == 0 ? 0u : (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
      PUSH(0x03020000, 0x11D); PUSH(0x03026000, 0x11C);
      PUSH((15u << 12) | 16, 0x11E); PUSH(0, 0x117); PUSH(2, 0x116);
      PUSH(0xF, 0x113); PUSH(3, 0x115); PUSH(3, 0x102); PUSH(0xF00, 0x107); PUSH(0, 0x100);
      PUSH(F24(8.0f), 0x41); PUSH(F24(8.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
      PUSH((uint32_t)K[k].cull, 0x40); PUSH(2, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51);
      PUSH(0, 0x80);
      for (int st = 0; st < 6; st++) { static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8}; PUSH(st ? 0x000F000F : 0, B[st]); PUSH(0, B[st] + 1); PUSH(0, B[st] + 2); PUSH(0, B[st] + 4); }
      PUSH(0x03030000, 0x200); PUSH(0xFF, 0x201); PUSH(1u << 28, 0x202);
      PUSH(0, 0x203); PUSH(0x10, 0x204); PUSH((2u << 28) | (32u << 16), 0x205);
      PUSH(1, 0x242); PUSH(0x10, 0x2BB); PUSH(0, 0x2BA); PUSH(0, 0x25E);
      PUSH(0, 0x2CB);
      w[nw++] = (0x13u << 26) | (0u << 21) | (0u << 12); w[nw++] = 0x2CCu | (0xFu << 16) | (1u << 20); w[nw++] = (0x13u << 26) | (1u << 21) | (1u << 12); w[nw++] = 0;
      PUSH(0x22u << 26, 0x2CC);
      PUSH(0, 0x2D5); PUSH(0x36F, 0x2D6);
      PUSH(3, 0x228); PUSH(0, 0x22A); PUSH(1, 0x22E);
      #undef F24
      #undef PUSH
      /* (-1,-1), (1,-1), (-1,1) é anti-horário com y para cima; trocar o segundo e o terceiro dá o horário */
      float ccw[3][8] = {{-1, -1, 0, 1, 1, 0, 0, 1}, {1, -1, 0, 1, 1, 0, 0, 1}, {-1, 1, 0, 1, 1, 0, 0, 1}}, v[3][8];
      for (int i = 0; i < 3; i++) memcpy(v[i], ccw[K[k].cw ? (i == 0 ? 0 : 3 - i) : i], sizeof v[i]);
      sys_write(n, 0x1F180000, v, sizeof v);
      static uint8_t zeros[0x400];
      sys_write(n, 0x1F100000, zeros, sizeof zeros);               /* limpa o alvo antes de cada caso */
      pica_process_list(n, LIST, (uint32_t)nw * 4);
      uint8_t px[4];
      uint32_t idx2 = ((2 >> 3) * 2 * 64 + (2 >> 3) * 64 + ((2 & 1) | ((2 & 1) << 1) | ((2 & 2) << 1) | ((2 & 2) << 2))) * 4;
      sys_read(n, 0x1F100000 + idx2, px, 4);
      char msg[96];
      snprintf(msg, sizeof msg, "pica: %s", K[k].what);
      CHECK((px[3] == 255 && px[0] == 255) == K[k].drawn, "%s", msg);
    }
  }

  /* ---- pica: o interpretador de shader, instrução por instrução. Cada caso monta um programa pequeno na unidade de vértices e confere o0. Entradas: v0 = (1,2,3,4), v1 = (5,6,7,8), c0 = (0,5, -2, 0, 3), c1 = (10,20,30,40), c2 = (100,200,300,400), c3 = (2,2,2,2). */
  {
    static Pica SP;
    memset(&SP, 0, sizeof SP);
    float in[16][4];
    memset(in, 0, sizeof in);
    static const float IN[10][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}, {4, 16, 8, -1.5f}, {0, 2, 0, 3}, {INFINITY, INFINITY, 5, 2}, {8, 0.25f, 1, 1}, {16, 0, 0, 0}, {2, 2, 2, 2}, {1.5f, -1.5f, 2, 0.2f}, {1.9f, 2.5f, 0, 0}};
    memcpy(in, IN, sizeof IN);
    static const float CN[4][4] = {{0.5f, -2, 0, 3}, {10, 20, 30, 40}, {100, 200, 300, 400}, {2, 2, 2, 2}};
    memcpy(SP.vs.fconst, CN, sizeof CN);
    #define SH_SW(a, b, c, d) (((a) << 6) | ((b) << 4) | ((c) << 2) | (d))
    #define SH_ID SH_SW(0, 1, 2, 3)
    #define SH_DESC(m, n1, s1, n2, s2, n3, s3) ((uint32_t)(m) | ((uint32_t)(n1) << 4) | ((uint32_t)(s1) << 5) | ((uint32_t)(n2) << 13) | ((uint32_t)(s2) << 14) | ((uint32_t)(n3) << 22) | ((uint32_t)(s3) << 23))
    SP.vs.desc[0] = SH_DESC(0xF, 0, SH_ID, 0, SH_ID, 0, SH_ID);
    SP.vs.desc[1] = SH_DESC(0xF, 1, SH_ID, 0, SH_ID, 0, SH_ID);                 /* -src1 */
    SP.vs.desc[2] = SH_DESC(0xF, 0, SH_ID, 0, SH_SW(0, 0, 0, 0), 0, SH_ID);     /* src2.xxxx */
    SP.vs.desc[3] = SH_DESC(0xA, 0, SH_ID, 0, SH_ID, 0, SH_ID);                 /* só x e z */
    SP.vs.desc[4] = SH_DESC(0xF, 0, SH_ID, 1, SH_ID, 0, SH_ID);                 /* -src2 */
    SP.vs.desc[5] = SH_DESC(0xF, 0, SH_ID, 0, SH_ID, 1, SH_ID);                 /* -src3 */
    SP.vs.desc[6] = SH_DESC(0xF, 1, SH_SW(3, 2, 1, 0), 0, SH_ID, 0, SH_ID);     /* -src1.wzyx */
    SP.vs.desc[7] = SH_DESC(0x8, 0, SH_ID, 0, SH_ID, 0, SH_ID);                 /* só x (MOVA a0.x) */
    SP.vs.desc[8] = SH_DESC(0x4, 0, SH_ID, 0, SH_ID, 0, SH_ID);                 /* só y (MOVA a0.y) */
    #define V(n) (n)
    #define RT(n) (0x10 + (n))
    #define C(n) (0x20 + (n))
    #define SH_A(op, dst, s1, s2, d, idx) (((uint32_t)(op) << 26) | ((uint32_t)(dst) << 21) | ((uint32_t)(idx) << 19) | ((uint32_t)(s1) << 12) | ((uint32_t)(s2) << 7) | (uint32_t)(d))
    #define SH_AI(op, dst, s1, s2, d, idx) (((uint32_t)(op) << 26) | ((uint32_t)(dst) << 21) | ((uint32_t)(idx) << 19) | ((uint32_t)(s1) << 14) | ((uint32_t)(s2) << 7) | (uint32_t)(d))
    #define SH_MAD(dst, idx, i1, i2, i3, d) ((7u << 29) | ((uint32_t)(dst) << 24) | ((uint32_t)(idx) << 22) | ((uint32_t)(i1) << 17) | ((uint32_t)(i2) << 10) | ((uint32_t)(i3) << 5) | (uint32_t)(d))
    #define SH_MADI(dst, idx, i1, i2, i3, d) ((6u << 29) | ((uint32_t)(dst) << 24) | ((uint32_t)(idx) << 22) | ((uint32_t)(i1) << 17) | ((uint32_t)(i2) << 12) | ((uint32_t)(i3) << 5) | (uint32_t)(d))
    #define SH_COND(op, refx, refy) (((uint32_t)(op) << 22) | ((uint32_t)(refy) << 24) | ((uint32_t)(refx) << 25))
    #define SH_FLOW(op, dst, num) (((uint32_t)(op) << 26) | ((uint32_t)(dst) << 10) | (uint32_t)(num))
    #define SH_CMP(cx, cy, s1, s2) ((0x2Eu << 26) | ((uint32_t)(cx) << 24) | ((uint32_t)(cy) << 21) | ((uint32_t)(s1) << 12) | ((uint32_t)(s2) << 7))
    #define SH_END (0x22u << 26)
    #define SH_NOP (0x21u << 26)
    #define SH_MOV(dst, src, d, idx) SH_A(0x13, dst, src, 0, d, idx)
    #define SHT(nm, e0, e1, e2, e3, ...) do { const uint32_t cd_[] = {__VA_ARGS__}; float o_[4], ex_[4] = {e0, e1, e2, e3}; sh_run_test(&SP, cd_, (int)(sizeof cd_ / 4), in, o_); CHECK(sh_eq(o_, ex_), "shader: %s (veio %g %g %g %g)", nm, o_[0], o_[1], o_[2], o_[3]); } while (0)
    /* o programa decodificado leva os descritores dentro: o mesmo código com outro descritor é outro programa */
    SP.vs.desc[90] = 0x36F; SP.vs.dirty = true;
    SHT("MOV com o descritor na ordem", in[0][0], in[0][1], in[0][2], in[0][3], SH_MOV(0, V(0), 90, 0), SH_END);
    SP.vs.desc[90] = 0x00F; SP.vs.dirty = true;
    SHT("o mesmo MOV depois de o jogo trocar só o descritor", in[0][0], in[0][0], in[0][0], in[0][0], SH_MOV(0, V(0), 90, 0), SH_END);
    /* aritméticas de dois operandos */
    SHT("ADD", 6, 8, 10, 12, SH_A(0x00, 0, V(0), V(1), 0, 0), SH_END);
    SHT("MUL", 5, 12, 21, 32, SH_A(0x08, 0, V(0), V(1), 0, 0), SH_END);
    SHT("MUL: zero vezes infinito vale zero", 0, INFINITY, 0, 6, SH_A(0x08, 0, V(3), V(4), 0, 0), SH_END);
    SHT("DP3", 38, 38, 38, 38, SH_A(0x01, 0, V(0), V(1), 0, 0), SH_END);
    SHT("DP4", 70, 70, 70, 70, SH_A(0x02, 0, V(0), V(1), 0, 0), SH_END);
    SHT("DPH: o w do primeiro é 1", 46, 46, 46, 46, SH_A(0x03, 0, V(0), V(1), 0, 0), SH_END);
    SHT("DST", 1, 12, 3, 8, SH_A(0x04, 0, V(0), V(1), 0, 0), SH_END);
    SHT("SGE", 0, 1, 1, 1, SH_A(0x09, 0, V(0), V(7), 0, 0), SH_END);
    SHT("SLT", 1, 0, 0, 0, SH_A(0x0A, 0, V(0), V(7), 0, 0), SH_END);
    SHT("MAX", 2, 2, 3, 4, SH_A(0x0C, 0, V(0), V(7), 0, 0), SH_END);
    SHT("MIN", 1, 2, 2, 2, SH_A(0x0D, 0, V(0), V(7), 0, 0), SH_END);
    /* de um operando: o resultado do EX2, LG2, RCP e RSQ vai para os quatro componentes */
    SHT("EX2", 16, 16, 16, 16, SH_A(0x05, 0, V(2), 0, 0, 0), SH_END);
    SHT("LG2", 3, 3, 3, 3, SH_A(0x06, 0, V(5), 0, 0, 0), SH_END);
    SHT("RCP", 0.25f, 0.25f, 0.25f, 0.25f, SH_A(0x0E, 0, V(2), 0, 0, 0), SH_END);
    SHT("RSQ", 0.25f, 0.25f, 0.25f, 0.25f, SH_A(0x0F, 0, V(6), 0, 0, 0), SH_END);
    SHT("FLR", 1, -2, 2, 0, SH_A(0x0B, 0, V(8), 0, 0, 0), SH_END);
    SHT("MOV", 1, 2, 3, 4, SH_MOV(0, V(0), 0, 0), SH_END);
    /* as variantes com a ordem dos operandos invertida (o primeiro com 5 bits, o segundo com 7: pode ser uma constante) */
    SHT("DPHI", 180, 180, 180, 180, SH_AI(0x18, 0, V(0), C(1), 0, 0), SH_END);
    SHT("DSTI", 1, 40, 3, 40, SH_AI(0x19, 0, V(0), C(1), 0, 0), SH_END);
    SHT("SGEI", 0, 1, 1, 1, SH_AI(0x1A, 0, V(0), C(3), 0, 0), SH_END);
    SHT("SLTI", 1, 0, 0, 0, SH_AI(0x1B, 0, V(0), C(3), 0, 0), SH_END);
    /* negação, swizzle e máscara de destino */
    SHT("negação do primeiro operando", 4, 4, 4, 4, SH_A(0x00, 0, V(0), V(1), 1, 0), SH_END);
    SHT("negação do segundo operando", -4, -4, -4, -4, SH_A(0x00, 0, V(0), V(1), 4, 0), SH_END);
    SHT("swizzle do segundo operando (xxxx)", 5, 10, 15, 20, SH_A(0x08, 0, V(0), V(1), 2, 0), SH_END);
    SHT("negação com swizzle wzyx", -4, -3, -2, -1, SH_MOV(0, V(0), 6, 0), SH_END);
    SHT("máscara de destino (só x e z)", 5, 0, 7, 0, SH_MOV(0, V(1), 3, 0), SH_END);
    /* endereçamento relativo: MOVA converte (trunca) para inteiro; a0.x e a0.y escolhem a constante */
    SHT("MOVA a0.x e c[a0.x]", 10, 20, 30, 40, SH_A(0x12, 0, V(9), 0, 7, 0), SH_MOV(0, C(0), 0, 1), SH_END);
    SHT("MOVA a0.y e c[a0.y]", 100, 200, 300, 400, SH_A(0x12, 0, V(9), 0, 8, 0), SH_MOV(0, C(0), 0, 2), SH_END);
    /* MAD (a constante no segundo operando) e MADI (no terceiro) */
    SHT("MAD", 6, 14, 24, 36, SH_MAD(0, 0, V(0), V(1), V(0), 0), SH_END);
    SHT("MAD com a constante no segundo operando", 15, 46, 97, 168, SH_MAD(0, 0, V(0), C(1), V(1), 0), SH_END);
    SHT("MAD com o terceiro operando negado", 4, 10, 18, 28, SH_MAD(0, 0, V(0), V(1), V(0), 5), SH_END);
    SHT("MADI", 15, 32, 51, 72, SH_MADI(0, 0, V(0), V(1), C(1), 0), SH_END);
    /* fluxo: CMP + IFC (a condição combina os dois resultados de CMP) */
    SHT("CMP e IFC: x verdadeiro entra no ramo", 1, 2, 3, 4, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP e IFC: x esperado falso vai para o senão", 5, 6, 7, 8, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 0, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP e IFC: y falso (condição Y com referência 1)", 5, 6, 7, 8, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x28, 4, 1) | SH_COND(3, 0, 1), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP e IFC: E (x verdadeiro e y falso)", 1, 2, 3, 4, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x28, 4, 1) | SH_COND(1, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP e IFC: OU de dois falsos", 5, 6, 7, 8, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x28, 4, 1) | SH_COND(0, 0, 1), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP: v0.x >= v1.x é falso (cx = GE, referência 1) e igual é verdadeiro", 5, 6, 7, 8, SH_CMP(5, 0, V(0), V(1)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP: v0.x == v0.x é verdadeiro", 1, 2, 3, 4, SH_CMP(0, 0, V(0), V(0)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP: v0.x <= v7.x (1 <= 2) é verdadeiro", 1, 2, 3, 4, SH_CMP(3, 0, V(0), V(7)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP: v0.x != v7.x é verdadeiro", 1, 2, 3, 4, SH_CMP(1, 0, V(0), V(7)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP: com valores iguais, < é falso", 5, 6, 7, 8, SH_CMP(2, 0, V(0), V(0)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP: com valores iguais, <= é verdadeiro", 1, 2, 3, 4, SH_CMP(3, 0, V(0), V(0)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP: com valores iguais, > é falso", 5, 6, 7, 8, SH_CMP(4, 0, V(0), V(0)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP: com valores iguais, >= é verdadeiro", 1, 2, 3, 4, SH_CMP(5, 0, V(0), V(0)), SH_FLOW(0x28, 4, 1) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("CMP: y usa a segunda componente (v0.y > v1.y é falso)", 5, 6, 7, 8, SH_CMP(0, 4, V(0), V(1)), SH_FLOW(0x28, 4, 1) | SH_COND(3, 0, 1), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("IFC: E com x verdadeiro e y falso é falso", 5, 6, 7, 8, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x28, 4, 1) | SH_COND(1, 1, 1), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("IFC: OU com x verdadeiro e y falso é verdadeiro", 1, 2, 3, 4, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x28, 4, 1) | SH_COND(0, 1, 1), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    /* IFU com o uniforme booleano */
    SP.vs.bools = 1;
    SHT("IFU com o booleano ligado executa o ramo", 1, 2, 3, 4, SH_FLOW(0x27, 3, 1), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SP.vs.bools = 0;
    SHT("IFU com o booleano desligado executa o senão", 5, 6, 7, 8, SH_FLOW(0x27, 3, 1), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    SP.vs.bools = 2;
    SHT("IFU usa o booleano indicado (b1 ligado)", 1, 2, 3, 4, SH_FLOW(0x27, 3, 1) | (1u << 22), SH_MOV(0, V(0), 0, 0), SH_NOP, SH_MOV(0, V(1), 0, 0), SH_END);
    /* CALL, CALLC, CALLU */
    SHT("CALL executa a sub-rotina e volta", 1, 2, 3, 4, SH_FLOW(0x24, 4, 1), SH_MOV(0, RT(0), 0, 0), SH_END, SH_NOP, SH_MOV(RT(0), V(0), 0, 0));
    SP.vs.bools = 0;
    SHT("CALLU com o booleano desligado não chama", 0, 0, 0, 0, SH_FLOW(0x26, 4, 1), SH_MOV(0, RT(0), 0, 0), SH_END, SH_NOP, SH_MOV(RT(0), V(0), 0, 0));
    SP.vs.bools = 1;
    SHT("CALLU com o booleano ligado chama", 1, 2, 3, 4, SH_FLOW(0x26, 4, 1), SH_MOV(0, RT(0), 0, 0), SH_END, SH_NOP, SH_MOV(RT(0), V(0), 0, 0));
    SHT("CALLC com a condição verdadeira chama", 1, 2, 3, 4, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x25, 5, 1) | SH_COND(2, 1, 0), SH_MOV(0, RT(0), 0, 0), SH_END, SH_NOP, SH_MOV(RT(0), V(0), 0, 0));
    SHT("CALLC com a condição falsa não chama", 0, 0, 0, 0, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x25, 5, 1) | SH_COND(2, 0, 0), SH_MOV(0, RT(0), 0, 0), SH_END, SH_NOP, SH_MOV(RT(0), V(0), 0, 0));
    /* LOOP: count + 1 voltas; aL começa em init e soma step; c[aL] soma c0 + c1 + c2 */
    SP.vs.ints[0] = 0x010002;                                                   /* count 2, init 0, step 1 */
    SHT("LOOP com c[aL] soma três constantes", 110.5f, 218, 330, 443, SH_FLOW(0x29, 1, 0), SH_A(0x00, RT(0), C(0), RT(0), 0, 3), SH_MOV(0, RT(0), 0, 0), SH_END);
    SP.vs.ints[0] = 0x020101;                                                   /* count 1, init 1, step 2: aL = 1 e 3 */
    SHT("LOOP com init e passo (aL = 1 e 3)", 12, 22, 32, 42, SH_FLOW(0x29, 1, 0), SH_A(0x00, RT(0), C(0), RT(0), 0, 3), SH_MOV(0, RT(0), 0, 0), SH_END);
    SP.vs.ints[0] = 0x000005;                                                   /* count 5: seis voltas */
    SHT("LOOP: o laço roda count + 1 vezes", 6, 12, 18, 24, SH_FLOW(0x29, 1, 0), SH_A(0x00, RT(0), V(0), RT(0), 0, 0), SH_MOV(0, RT(0), 0, 0), SH_END);
    { /* quatro laços aninhados de 256 voltas (4 bilhões de voltas) têm de terminar: o orçamento de passos corta a execução, e o MOV depois deles não chega a rodar */
      uint32_t ints_ = SP.vs.ints[0], ints1_ = SP.vs.ints[1], ints2_ = SP.vs.ints[2], ints3_ = SP.vs.ints[3];
      SP.vs.ints[0] = SP.vs.ints[1] = SP.vs.ints[2] = SP.vs.ints[3] = 0xFF;
      clock_t t_ = clock();
      SHT("o orçamento de passos corta laços aninhados sem fim", 0, 0, 0, 0, SH_FLOW(0x29, 8, 0), SH_FLOW(0x29, 7, 0) | (1u << 22), SH_FLOW(0x29, 6, 0) | (2u << 22), SH_FLOW(0x29, 5, 0) | (3u << 22),
          SH_A(0x00, RT(0), V(0), RT(0), 0, 0), SH_NOP, SH_NOP, SH_NOP, SH_NOP, SH_MOV(0, RT(0), 0, 0), SH_END);
      CHECK((double)(clock() - t_) / CLOCKS_PER_SEC < 0.25, "shader: o orçamento de passos faz o programa sem fim terminar em menos de 0,25 s");
      SP.vs.ints[0] = ints_; SP.vs.ints[1] = ints1_; SP.vs.ints[2] = ints2_; SP.vs.ints[3] = ints3_;
    }
    { /* um IFU falso cujo "senão" volta para o próprio IFU recursaria para sempre: a profundidade máxima corta e o programa termina sem estourar a pilha (o MOV depois dele não roda) */
      uint32_t bools_ = SP.vs.bools;
      SP.vs.bools = 0;
      SHT("a profundidade máxima corta o IF que chama a si mesmo", 0, 0, 0, 0, SH_NOP, SH_FLOW(0x27, 0, 2), SH_MOV(0, V(0), 0, 0), SH_END);
      SP.vs.bools = bools_;
    }
    SHT("BREAK sai do laço na primeira volta", 1, 2, 3, 4, SH_FLOW(0x29, 2, 0), SH_A(0x00, RT(0), V(0), RT(0), 0, 0), (0x20u << 26), SH_MOV(0, RT(0), 0, 0), SH_END);
    SHT("BREAKC com a condição verdadeira sai do laço", 1, 2, 3, 4, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x29, 3, 0), SH_A(0x00, RT(0), V(0), RT(0), 0, 0), SH_FLOW(0x23, 0, 0) | SH_COND(2, 1, 0), SH_MOV(0, RT(0), 0, 0), SH_END);
    SHT("BREAKC com a condição falsa não sai", 6, 12, 18, 24, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x29, 3, 0), SH_A(0x00, RT(0), V(0), RT(0), 0, 0), SH_FLOW(0x23, 0, 0) | SH_COND(2, 0, 0), SH_MOV(0, RT(0), 0, 0), SH_END);
    /* saltos e END */
    SP.vs.bools = 1;
    SHT("JMPU com o booleano ligado salta", 5, 6, 7, 8, SH_FLOW(0x2D, 3, 0), SH_MOV(0, V(0), 0, 0), SH_END, SH_MOV(0, V(1), 0, 0), SH_END);
    SP.vs.bools = 0;
    SHT("JMPU com o booleano desligado não salta", 1, 2, 3, 4, SH_FLOW(0x2D, 3, 0), SH_MOV(0, V(0), 0, 0), SH_END, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("JMPU com o bit 0 salta quando o booleano está desligado", 5, 6, 7, 8, SH_FLOW(0x2D, 3, 1), SH_MOV(0, V(0), 0, 0), SH_END, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("JMPC com a condição verdadeira salta", 5, 6, 7, 8, SH_CMP(2, 4, V(0), V(1)), SH_FLOW(0x2C, 4, 0) | SH_COND(2, 1, 0), SH_MOV(0, V(0), 0, 0), SH_END, SH_MOV(0, V(1), 0, 0), SH_END);
    SHT("END para a execução", 1, 2, 3, 4, SH_MOV(0, V(0), 0, 0), SH_END, SH_MOV(0, V(1), 0, 0));
    #undef SHT
    #undef SH_MOV
    #undef SH_NOP
    #undef SH_END
    #undef SH_CMP
    #undef SH_FLOW
    #undef SH_COND
    #undef SH_MADI
    #undef SH_MAD
    #undef SH_AI
    #undef SH_A
    #undef C
    #undef RT
    #undef V
    #undef SH_DESC
    #undef SH_ID
    #undef SH_SW
  }

  /* ---- pica: shader de geometria (SETEMIT/EMIT). No modo ponto o shader roda uma vez por vértice de entrada e emite três vértices com `ADD o0, cK, v3`, cada um na posição
   * dada pelo SETEMIT; o último fecha a primitiva. Confere a posição de destino, a flag de primitiva, o bit de inversão do sentido, a chave de 0x229 e uma execução por entrada. */
  {
    enum { LIST = 0x0B060000 };
    static uint8_t lbuf[0x4000] __attribute__((aligned(4096)));
    mem_map(n, LIST, lbuf, sizeof lbuf, PERM_R | PERM_W);
    static const struct { int cull, va, vb, vc, nv; bool gs, prim, inv, d2, d13; const char *what; } K[] = {
      {0, 0, 1, 2, 1, true, true, false, true, false, "uma entrada vira o triângulo emitido"},
      {2, 0, 1, 2, 1, true, true, false, true, false, "as posições 0, 1, 2 dão o sentido anti-horário (KeepCounterClockWise mantém)"},
      {2, 0, 1, 2, 1, true, true, true, false, false, "o bit de inversão do SETEMIT troca o sentido e o anti-horário cai fora"},
      {1, 0, 1, 2, 1, true, true, true, true, false, "o triângulo invertido é mantido por KeepClockWise"},
      {2, 0, 2, 1, 1, true, true, false, false, false, "a posição vem do SETEMIT: emitir nas posições 0, 2, 1 inverte o sentido"},
      {1, 0, 2, 1, 1, true, true, false, true, false, "e o horário assim formado é mantido por KeepClockWise"},
      {0, 0, 1, 2, 1, true, false, false, false, false, "sem a flag de primitiva o EMIT só guarda o vértice: nada é desenhado"},
      {0, 0, 1, 2, 1, false, true, false, false, false, "com 0x229 desligado o shader de geometria não roda"},
      {0, 0, 1, 2, 2, true, true, false, true, true, "o shader roda uma vez por vértice de entrada (dois triângulos)"}};
    #define PXI(x, y) ((((y) >> 3) * 2 * 64 + ((x) >> 3) * 64 + (((x) & 1) | (((y) & 1) << 1) | (((x) & 2) << 1) | (((y) & 2) << 2) | (((x) & 4) << 2) | (((y) & 4) << 3))) * 4)
    for (unsigned k = 0; k < sizeof K / sizeof *K; k++) {
      memset(lbuf, 0, sizeof lbuf);
      uint32_t *w = (uint32_t *)lbuf;
      int nw = 0;
      #define PUSH(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
      #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); b_ == 0 ? 0u : (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
      #define F32(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); b_; })
      #define UNI(x, y, z, wv) do { PUSH(F32(wv), 0x291); PUSH(F32(z), 0x291); PUSH(F32(y), 0x291); PUSH(F32(x), 0x291); } while (0)
      PUSH(0x03020000, 0x11D); PUSH(0x03026000, 0x11C);
      PUSH((15u << 12) | 16, 0x11E); PUSH(0, 0x117); PUSH(2, 0x116);
      PUSH(0xF, 0x113); PUSH(3, 0x115); PUSH(3, 0x102); PUSH(0xF00, 0x107); PUSH(0, 0x100);
      PUSH(F24(8.0f), 0x41); PUSH(F24(8.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
      PUSH((uint32_t)K[k].cull, 0x40); PUSH(2, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51);
      PUSH(0, 0x80);
      for (int st = 0; st < 6; st++) { static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8}; PUSH(st ? 0x000F000F : 0, B[st]); PUSH(0, B[st] + 1); PUSH(0, B[st] + 2); PUSH(0, B[st] + 4); }
      PUSH(0x03030000, 0x200); PUSH(0xFF, 0x201); PUSH(1u << 28, 0x202);
      PUSH(0, 0x203); PUSH(0x10, 0x204); PUSH((2u << 28) | (32u << 16), 0x205);
      PUSH(1, 0x242); PUSH(0x10, 0x2BB); PUSH(0, 0x2BA); PUSH(0, 0x25E);
      /* o shader de vértices só repassa a posição e a cor */
      PUSH(0, 0x2CB);
      PUSH((0x13u << 26) | (0u << 21) | (0u << 12), 0x2CC); PUSH((0x13u << 26) | (1u << 21) | (1u << 12), 0x2CC); PUSH(0x22u << 26, 0x2CC);
      PUSH(0, 0x2D5); PUSH(0x36F, 0x2D6);
      /* o de geometria: o modo ponto, dois atributos de entrada (posição e cor) que a permutação leva para v3 e v2 */
      PUSH(K[k].gs ? 2 : 0, 0x229); PUSH(0x08000001, 0x289); PUSH(1, 0x24A); PUSH(0, 0x252); PUSH(0x76540123, 0x28B); PUSH(0xFEDCBA98, 0x28C); PUSH(0, 0x28A);
      uint32_t flags = ((uint32_t)K[k].prim << 23) | ((uint32_t)K[k].inv << 22);
      PUSH(0, 0x29B);
      PUSH((0x13u << 26) | (1u << 21) | (2u << 12), 0x29C);                                                    /* MOV o1, v2 */
      PUSH((0x2Bu << 26) | ((uint32_t)K[k].va << 24), 0x29C);                                                   /* SETEMIT va */
      PUSH((0x00u << 26) | (0u << 21) | ((0x20u + 0) << 12) | (3u << 7) | 1u, 0x29C);                           /* ADD o0, c0, v3 */
      PUSH(0x2Au << 26, 0x29C);                                                                                 /* EMIT */
      PUSH((0x2Bu << 26) | ((uint32_t)K[k].vb << 24), 0x29C);
      PUSH((0x00u << 26) | (0u << 21) | ((0x20u + 1) << 12) | (3u << 7) | 1u, 0x29C);
      PUSH(0x2Au << 26, 0x29C);
      PUSH((0x2Bu << 26) | ((uint32_t)K[k].vc << 24) | flags, 0x29C);
      PUSH((0x00u << 26) | (0u << 21) | ((0x20u + 2) << 12) | (3u << 7) | 1u, 0x29C);
      PUSH(0x2Au << 26, 0x29C);
      PUSH(0x22u << 26, 0x29C);
      PUSH(0, 0x2A5); PUSH(0x36F, 0x2A6); PUSH(0x6C36F, 0x2A6);                                                 /* descritor 1: a segunda fonte também em ordem */
      PUSH(0x80000000, 0x290);
      UNI(-1, -1, 0, 0); UNI(1, -1, 0, 0); UNI(-1, 1, 0, 0); UNI(1, 1, 0, 1);
      PUSH((uint32_t)K[k].nv, 0x228); PUSH(0, 0x22A); PUSH(1, 0x22E);
      #undef UNI
      #undef F32
      #undef F24
      #undef PUSH
      float v[2][8] = {{0, 0, 0, 1, 1, 1, 0, 1}, {1, 1, 0, 1, 1, 1, 0, 1}};
      sys_write(n, 0x1F180000, v, sizeof v);
      static uint8_t zeros[0x400];
      sys_write(n, 0x1F100000, zeros, sizeof zeros);
      n->hr = &HREC; n->hr_extra = 2; memset(&g_hrec, 0, sizeof g_hrec);
      pica_process_list(n, LIST, (uint32_t)nw * 4);
      n->hr = NULL; n->hr_extra = 0;
      CHECK(g_hrec.nmid == g_hrec.tri && (g_hrec.tri > 0) == (K[k].d2 || K[k].d13), "quadro extra: os triângulos do shader de geometria também estão no meio do caminho (%u e %u)", g_hrec.nmid, g_hrec.tri);
      uint8_t p2[4], p13[4];
      sys_read(n, 0x1F100000 + PXI(2, 2), p2, 4);
      sys_read(n, 0x1F100000 + PXI(13, 13), p13, 4);
      char msg[160];
      snprintf(msg, sizeof msg, "pica: geometria: %s", K[k].what);
      CHECK(((p2[3] == 255 && p2[0] == 255) == K[k].d2) && ((p13[3] == 255 && p13[0] == 255) == K[k].d13), "%s", msg);
    }
    #undef PXI
    { /* o estado da GPU é um só: desliga o shader de geometria para os testes seguintes */
      uint32_t off[2] = {0, 0x229u | (0xFu << 16)};
      sys_write(n, LIST, off, sizeof off);
      pica_process_list(n, LIST, sizeof off);
    }
  }

  /* ---- pica: a rasterização em faixas de linhas (laço paralelo simulado em série) dá o mesmo resultado e cobre as faixas todas */
  {
    static uint8_t lbuf[0x4000] __attribute__((aligned(4096)));
    mem_map(n, 0x0B030000, lbuf, sizeof lbuf, PERM_R | PERM_W);
    uint32_t *w = (uint32_t *)lbuf;
    int nw = 0;
    #define PUSH(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
    #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
    PUSH(0x03000000, 0x11D); PUSH(0x03006000, 0x11C); PUSH((127u << 12) | 64, 0x11E); PUSH(0, 0x117); PUSH(2, 0x116);
    PUSH(0xF, 0x113); PUSH(3, 0x115); PUSH(3, 0x102); PUSH(0xF00, 0x107); PUSH(0, 0x100);
    PUSH(F24(32.0f), 0x41); PUSH(F24(64.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
    PUSH(0, 0x40); PUSH(2, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51); PUSH(0, 0x80);
    for (int st = 0; st < 6; st++) { static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8}; PUSH(st ? 0x000F000F : 0, B[st]); PUSH(0, B[st] + 1); PUSH(0, B[st] + 2); PUSH(0, B[st] + 4); }
    PUSH(0x03008000, 0x200); PUSH(0xFF, 0x201); PUSH(1u << 28, 0x202);
    PUSH(0, 0x203); PUSH(0x10, 0x204); PUSH((2u << 28) | (32u << 16), 0x205);
    PUSH(1, 0x242); PUSH(0x10, 0x2BB); PUSH(0, 0x2BA); PUSH(0, 0x25E);
    PUSH(0, 0x2CB); PUSH((0x13u << 26) | (0u << 21) | (0u << 12), 0x2CC); PUSH((0x13u << 26) | (1u << 21) | (1u << 12), 0x2CC); PUSH(0x22u << 26, 0x2CC);
    PUSH(0, 0x2D5); PUSH(0x36F, 0x2D6);
    PUSH(3, 0x228); PUSH(0, 0x22A); PUSH(1, 0x22E);
    #undef PUSH
    #undef F24
    const float verts[3][8] = {{-1, -1, 0, 1, 0, 1, 0, 1}, {1, -1, 0, 1, 0, 1, 0, 1}, {-1, 1, 0, 1, 0, 1, 0, 1}};
    sys_write(n, 0x1F040000, verts, sizeof verts);
    memset(n->vram, 0, 0x8000);
    n3ds_set_parallel(n, serial_for, 4);
    pica_process_list(n, 0x0B030000, (uint32_t)nw * 4);
    n3ds_set_parallel(n, NULL, 0);
    #define PXIDX(x, y) ((((y) >> 3) * 8 * 64 + ((x) >> 3) * 64 + ((x) & 1) + (((y) & 1) << 1) + (((x) & 2) << 1) + (((y) & 2) << 2) + (((x) & 4) << 2) + (((y) & 4) << 3)) * 4)
    uint8_t g1 = n->vram[PXIDX(5, 5) + 2], g2 = n->vram[PXIDX(5, 100) + 2], g3 = n->vram[PXIDX(50, 100) + 2], g4 = n->vram[PXIDX(5, 64) + 2], g5 = n->vram[PXIDX(5, 63) + 2];
    CHECK(g1 == 255 && g2 == 255 && g4 == 255 && g5 == 255 && g3 == 0, "pica: com as faixas, o triângulo cobre as faixas de cima e de baixo e deixa o resto");
    CHECK(serial_calls == 8, "pica: o desenho de 128 linhas e cerca de 8.400 pixels de caixa usa 8 faixas de 16 linhas (%d)", serial_calls);
    #undef PXIDX
  }

  /* ---- pica: o desenho com a rasterização em faixas e o shader de vértices em blocos dá o mesmo resultado do desenho serial (300 triângulos que se sobrepõem, 900 vértices, alvo 128x128),
   * mesmo com os blocos rodando em ordem inversa; um desenho pequeno (3 vértices, caixa pequena) não acorda o laço paralelo */
  {
    static uint8_t lbuf[0x4000] __attribute__((aligned(4096)));
    mem_map(n, 0x0B070000, lbuf, sizeof lbuf, PERM_R | PERM_W);
    uint32_t *w = (uint32_t *)lbuf;
    int nw = 0;
    #define PUSH(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
    #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
    PUSH(0x03000000, 0x11D); PUSH(0x03006000, 0x11C); PUSH((127u << 12) | 128, 0x11E); PUSH(0, 0x117); PUSH(2, 0x116);
    PUSH(0xF, 0x113); PUSH(3, 0x115); PUSH(3, 0x102); PUSH(0xF00, 0x107); PUSH(0, 0x100);
    PUSH(F24(64.0f), 0x41); PUSH(F24(64.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
    PUSH(0, 0x40); PUSH(2, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51); PUSH(0, 0x80);
    for (int st = 0; st < 6; st++) { static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8}; PUSH(st ? 0x000F000F : 0, B[st]); PUSH(0, B[st] + 1); PUSH(0, B[st] + 2); PUSH(0, B[st] + 4); }
    PUSH(0x03008000, 0x200); PUSH(0xFF, 0x201); PUSH(1u << 28, 0x202);
    PUSH(0, 0x203); PUSH(0x10, 0x204); PUSH((2u << 28) | (32u << 16), 0x205);
    PUSH(1, 0x242); PUSH(0x10, 0x2BB); PUSH(0, 0x2BA); PUSH(0, 0x25E);
    PUSH(0, 0x2CB); PUSH((0x13u << 26) | (0u << 21) | (0u << 12), 0x2CC); PUSH((0x13u << 26) | (1u << 21) | (1u << 12), 0x2CC); PUSH(0x22u << 26, 0x2CC);
    PUSH(0, 0x2D5); PUSH(0x36F, 0x2D6);
    PUSH(0, 0x65);                                                          /* sem recorte de tesoura (os testes anteriores podem ter deixado um ligado) */
    const int cfg_words = nw;
    /* Uma lista com muitos desenhos ao acaso, que trocam de programa (mais do que os que ficam guardados), de uniformes, de topologia, de faces e de índices, com triângulos do modo imediato no meio.
     * Os vértices da fila inteira são feitos de uma vez, e cada um tem de sair com o estado que valia no seu desenho: a imagem é a do caminho que faz um desenho por vez. */
    {
      static uint8_t mbuf[0x20000] __attribute__((aligned(4096)));
      static uint8_t want[0x10000];
      mem_map(n, 0x0B0C0000, mbuf, sizeof mbuf, PERM_R | PERM_W);
      static float mv[1024][8];
      static uint16_t mi[2048];
      uint32_t *lista = w;
      const int cfg = nw;
      int iguais = 0, pintados = 0;
      enum { LISTAS = 12 };
      for (int l = 0; l < LISTAS; l++) {
        for (int i = 0; i < 1024; i++) for (int k = 0; k < 8; k++) mv[i][k] = k < 2 ? (float)rnd_n(2001) / 1000 - 1 : k == 2 ? 0 : k == 3 || k == 7 ? 1 : (float)rnd_n(256) / 255;
        for (int i = 0; i < 2048; i++) mi[i] = (uint16_t)rnd_n(rnd_n(4) ? 40 : 1024);
        sys_write(n, 0x1F040000, mv, sizeof mv);
        sys_write(n, 0x1F048000, mi, sizeof mi);
        w = (uint32_t *)mbuf; nw = cfg;
        memcpy(w, lista, (size_t)cfg * 4);
        PUSH(0, 0x2D5); PUSH(0x36F | 0x1Bu << 14, 0x2D6); PUSH(0x36F | 0x1Bu << 14, 0x2D6);
        const int progs = l & 1 ? 90 : 6;
        for (int d = 0; d < 150; d++) {
          if (l & 1 || !rnd_n(2)) { PUSH(1, 0x2CB); PUSH(((rnd_n(2) ? 0x08u : 0x00u) << 26) | (1u << 21) | ((0x20u + rnd_n((uint32_t)progs)) << 12) | (1u << 7) | 1u, 0x2CC); } /* mul ou add o1, c[k], v1: cada k é outro programa */
          if (!rnd_n(4)) { PUSH(1, 0x2D5); PUSH(0x36F | (rnd_n(64) << 2 | 3u) << 14, 0x2D6); } /* a ordem dos componentes de v1 também faz parte do programa */
          if (!rnd_n(3)) {
            PUSH(0x80000000u | rnd_n((uint32_t)progs), 0x2C0);
            for (int k = 0; k < 4; k++) { float f = k ? (float)rnd_n(256) / 255 : 1; uint32_t b; memcpy(&b, &f, 4); PUSH(b, 0x2C1); }
          }
          if (!rnd_n(4)) PUSH(rnd_n(3), 0x40);
          uint32_t topo = rnd_n(3), nvt = 3 + rnd_n(rnd_n(5) ? 30 : 400);
          PUSH(topo << 8, 0x25E); PUSH(nvt, 0x228);
          uint32_t modo = rnd_n(8);
          if (modo < 4) { PUSH(rnd_n(1024 - nvt), 0x22A); PUSH(1, 0x22E); }
          else if (modo < 7) { PUSH(0x80008000u + 2 * rnd_n(2048 - nvt), 0x227); PUSH(1, 0x22F); }
          else {
            PUSH(0, 0x25E); PUSH(1, 0x25F); PUSH(15, 0x232);
            for (int v = 0; v < 3; v++) for (int at = 0; at < 2; at++) {
              const float *s = &mv[rnd_n(1024)][4 * at];
              uint32_t q[4];
              for (int k = 0; k < 4; k++) q[k] = s[k] == 0 ? 0 : F24(s[k]);
              PUSH(q[3] << 8 | q[2] >> 16, 0x233); PUSH(q[2] << 16 | q[1] >> 8, 0x234); PUSH(q[1] << 24 | q[0], 0x235);
            }
          }
        }
        CHECK((size_t)nw * 4 < sizeof mbuf, "pica: a lista de desenhos ao acaso cabe na memória");
        void (*const LACO[4])(void (*)(void *, int), void *, int) = {NULL, NULL, rev_for, serial_for}; /* a primeira só deixa os registradores como a lista os termina: todas as outras partem daí */
        bool ok = true;
        for (int k = 0; k < 4; k++) {
          memset(n->vram, 0, 0x10000);
          n3ds_set_parallel(n, LACO[k], LACO[k] ? 8 : 0);
          pica_process_list(n, 0x0B0C0000, (uint32_t)nw * 4);
          if (k < 2) memcpy(want, n->vram, sizeof want); else ok &= !memcmp(want, n->vram, sizeof want);
        }
        n3ds_set_parallel(n, NULL, 0);
        iguais += ok;
        for (int i = 0; i < 0x10000; i += 4) pintados += want[i] == 255;
        nw = cfg; w = lista;
      }
      CHECK(iguais == LISTAS && pintados > LISTAS * 8000, "pica: os vértices de 150 desenhos feitos de uma vez dão a imagem dos desenhos feitos um a um, em qualquer ordem dos blocos (%d de %d listas, %d pixels)", iguais, LISTAS, pintados);
    }
    PUSH(900, 0x228); PUSH(0, 0x22A); PUSH(1, 0x22E);
    #undef PUSH
    #undef F24
    static float verts[900][8];
    uint32_t seed = 12345;
    for (int i = 0; i < 900; i++) {
      for (int k = 0; k < 8; k++) {
        seed = seed * 1664525u + 1013904223u;
        float r = (float)(seed >> 8) / 16777216.0f;
        verts[i][k] = k == 0 || k == 1 ? r * 2 - 1 : k == 2 ? 0 : k == 3 ? 1 : k == 7 ? 1 : r; /* x e y em [-1, 1], z 0, w 1, cor aleatória opaca */
      }
    }
    static const float quad[6][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, -1}, {1, 1}, {-1, 1}}; /* os dois primeiros triângulos cobrem o alvo todo, inclusive a primeira e a última linha */
    for (int i = 0; i < 6; i++) { verts[i][0] = quad[i][0]; verts[i][1] = quad[i][1]; }
    sys_write(n, 0x1F040000, verts, sizeof verts);
    static uint8_t ref[0x10000];
    memset(n->vram, 0, 0x10000);
    n3ds_set_parallel(n, NULL, 0);
    pica_process_list(n, 0x0B070000, (uint32_t)nw * 4);
    memcpy(ref, n->vram, sizeof ref);
    int vistos = 0;
    for (int i = 0; i < (int)sizeof ref; i += 4) vistos += ref[i] == 255; /* a ordem em memória é A, B, G, R */
    #define PXA(x, y) ref[((((y) >> 3) * 16 * 64) + (((x) >> 3) * 64) + ((x) & 1) + (((y) & 1) << 1) + (((x) & 2) << 1) + (((y) & 2) << 2) + (((x) & 4) << 2) + (((y) & 4) << 3)) * 4]
    int topo_vistos = 0, base_vistos = 0;
    for (int x = 0; x < 128; x++) { topo_vistos += PXA(x, 0) == 255; base_vistos += PXA(x, 127) == 255; }
    #undef PXA
    CHECK(topo_vistos > 20 && base_vistos > 20, "pica: o desenho serial chega à primeira e à última linha do alvo (%d e %d pixels opacos)", topo_vistos, base_vistos);
    memset(n->vram, 0, 0x10000);
    rev_calls = 0;
    n3ds_set_parallel(n, rev_for, 8);
    pica_process_list(n, 0x0B070000, (uint32_t)nw * 4);
    n3ds_set_parallel(n, NULL, 0);
    CHECK(vistos > 8000 && memcmp(ref, n->vram, sizeof ref) == 0, "pica: 300 triângulos em 128x128 com faixas e blocos de vértices em ordem inversa dão o mesmo alvo do desenho serial (%d pixels opacos)", vistos);
    CHECK(rev_calls == 3, "pica: o desenho grande usa o laço paralelo três vezes (vértices, montagem e faixas): %d", rev_calls);
    /* um desenho de 3 vértices e caixa pequena (um quadrado de 16x16 pixels) roda sem acordar o laço paralelo */
    nw = cfg_words;
    w[nw++] = 180; w[nw++] = 0x228u | (0xFu << 16);
    w[nw++] = 0; w[nw++] = 0x22Au | (0xFu << 16);
    w[nw++] = 1; w[nw++] = 0x22Eu | (0xFu << 16);
    float pq[180][8] = {{-0.1f, -0.1f, 0, 1, 1, 0, 0, 1}, {0.1f, -0.1f, 0, 1, 1, 0, 0, 1}, {-0.1f, 0.1f, 0, 1, 1, 0, 0, 1}}; /* 180 vértices são dois blocos; os outros triângulos são um ponto só */
    for (int i = 3; i < 180; i++) memcpy(pq[i], pq[0], sizeof pq[0]);
    sys_write(n, 0x1F040000, pq, sizeof pq);
    memset(n->vram, 0, 0x10000);
    rev_calls = 0;
    n3ds_set_parallel(n, rev_for, 8);
    pica_process_list(n, 0x0B070000, (uint32_t)nw * 4);
    n3ds_set_parallel(n, NULL, 0);
    int pq_vistos = 0;
    for (int i = 0; i < 0x10000; i += 4) pq_vistos += n->vram[i] == 255;
    CHECK(rev_calls == 0 && pq_vistos > 20, "pica: um desenho pequeno roda na thread do motor, sem o laço paralelo, e desenha (%d pixels)", pq_vistos);
  }

  /* ---- pica: a textura repartida entre as threads sai igual à decodificada numa só, com cada pixel no lugar; as pequenas não acordam as threads */
  {
    static const int BPP2[14] = {8, 6, 4, 4, 4, 4, 4, 2, 2, 2, 1, 1, 1, 2};
    static const int WH[5][2] = {{128, 128}, {256, 24}, {64, 72}, {32, 32}, {20, 12}};
    static uint8_t src[128 * 128 * 4];
    static uint32_t a[128 * 128], b[128 * 128];
    for (size_t i = 0; i < sizeof src; i++) src[i] = (uint8_t)rnd();
    for (int s = 0; s < 5; s++) for (int f = 0; f < 14; f++) {
      const int tw = WH[s][0], th = WH[s][1];
      n3ds_set_parallel(n, NULL, 0);
      memset(a, 1, sizeof a); memset(b, 1, sizeof b);
      pica_tex_decode(n, src, tw, th, f, a);
      rev_calls = 0;
      n3ds_set_parallel(n, rev_for, 8);
      pica_tex_decode(n, src, tw, th, f, b);
      n3ds_set_parallel(n, NULL, 0);
      CHECK(!memcmp(a, b, sizeof a) && rev_calls == (tw * th >= 4096), "pica: textura %dx%d no formato %d igual com e sem as threads (%d chamadas)", tw, th, f, rev_calls);
      int fora = 0;
      for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) { /* cada bloco 8x8 sozinho é uma textura de 8x8 */
        static uint32_t t[64];
        if (!(x & 7) && !(y & 7)) {
          pica_tex_decode(n, src + ((y >> 3) * (tw >> 3) + (x >> 3)) * 32 * BPP2[f], 8, 8, f, t);
          for (int j = 0; j < 8 && y + j < th; j++) for (int i = 0; i < 8 && x + i < tw; i++) fora += a[(th - 1 - y - j) * tw + x + i] != t[(7 - j) * 8 + i];
        }
        if (f == 7) { uint32_t m = (uint32_t)((x & 1) | (y & 1) << 1 | (x & 2) << 1 | (y & 2) << 2 | (x & 4) << 2 | (y & 4) << 3); fora += (a[(th - 1 - y) * tw + x] & 0xFF) != src[((y >> 3) * (tw >> 3) + (x >> 3)) * 64 + (int)m]; }
      }
      CHECK(!fora, "pica: textura %dx%d no formato %d: cada pixel no seu lugar (%d fora)", tw, th, f, fora);
    }
  }

  /* ---- pica: um quad com textura em cada formato (todos os texels iguais) e o combinador "substituir" */
  {
    static uint8_t lbuf[0x4000] __attribute__((aligned(4096)));
    static uint8_t tbuf[0x2000];
    mem_map(n, 0x0B020000, lbuf, sizeof lbuf, PERM_R | PERM_W);
    static const struct { int fmt; uint8_t pat[4]; int plen; uint8_t exp[4]; const char *nome; bool mod; } T[] = {
      {0, {0x80, 0x10, 0x20, 0x30}, 4, {0x30, 0x20, 0x10, 0x80}, "RGBA8", false},
      {0, {0x80, 0x10, 0x20, 0x30}, 4, {0x18, 0x10, 0x08, 0x40}, "RGBA8 vezes a cor constante 0x80 (combinador geral)", true},
      {1, {0x11, 0x22, 0x33, 0}, 3, {0x33, 0x22, 0x11, 0xFF}, "RGB8", false},
      {2, {0xFF, 0xFF, 0, 0}, 2, {0xFF, 0xFF, 0xFF, 0xFF}, "RGB5A1", false},
      {3, {0x00, 0x04, 0, 0}, 2, {0x00, 0x82, 0x00, 0xFF}, "RGB565", false},
      {4, {0xF8, 0xF0, 0, 0}, 2, {0xFF, 0x00, 0xFF, 0x88}, "RGBA4", false},
      {5, {0x40, 0x90, 0, 0}, 2, {0x90, 0x90, 0x90, 0x40}, "IA8", false},
      {7, {0x55, 0, 0, 0}, 1, {0x55, 0x55, 0x55, 0xFF}, "I8", false},
      {8, {0x77, 0, 0, 0}, 1, {0x00, 0x00, 0x00, 0x77}, "A8", false},
      {9, {0x4C, 0, 0, 0}, 1, {0x44, 0x44, 0x44, 0xCC}, "IA4", false},
      {0xA, {0xAB, 0, 0, 0}, 1, {0xAA, 0xAA, 0xAA, 0xFF}, "I4", false},
      {0xB, {0x57, 0, 0, 0}, 1, {0x00, 0x00, 0x00, 0x55}, "A4", false},
    };
    for (size_t ti = 0; ti < sizeof T / sizeof T[0]; ti++) {
      uint32_t *w = (uint32_t *)lbuf;
      int nw = 0;
      #define PUSH(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
      #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
      memset(tbuf, 0, sizeof tbuf);
      if (T[ti].fmt == 0xA || T[ti].fmt == 0xB) memset(tbuf, T[ti].pat[0], 64 * 8 / 2 / 8 * 8); /* nibbles: 64 texels = 32 bytes */
      else for (int i = 0; i < 64 * T[ti].plen; i++) tbuf[i] = T[ti].pat[i % T[ti].plen];
      sys_write(n, 0x1F050000, tbuf, 0x100);
      PUSH(0x03000000, 0x11D); PUSH(0x03006000, 0x11C); PUSH((7u << 12) | 8, 0x11E); PUSH(0, 0x117); PUSH(2, 0x116);
      PUSH(0xF, 0x113); PUSH(3, 0x115); PUSH(3, 0x102); PUSH(0xF00, 0x107); PUSH(0, 0x100);
      PUSH(F24(4.0f), 0x41); PUSH(F24(4.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
      PUSH(0, 0x40); PUSH(3, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51); PUSH(0x1F1F0D0C, 0x52);
      PUSH(1, 0x80); PUSH((8u << 16) | 8, 0x82); PUSH(0, 0x83); PUSH(0x0300A000, 0x85); PUSH((uint32_t)T[ti].fmt, 0x8E); PUSH(0, 0x8F);
      for (int st = 0; st < 6; st++) {
        static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
        bool md = st == 0 && T[ti].mod; /* textura 0 vezes a constante do estágio: não é um dos atalhos do combinador */
        PUSH(md ? 0x00E300E3 : st ? 0x000F000F : 0x00030003, B[st]); PUSH(0, B[st] + 1); PUSH(md ? 0x00010001 : 0, B[st] + 2); PUSH(md ? 0x80808080 : 0, B[st] + 3); PUSH(0, B[st] + 4);
      }
      PUSH(0x03008000, 0x200); PUSH(0xFFF, 0x201); PUSH(2u << 28, 0x202);
      PUSH(0, 0x203); PUSH(0x210, 0x204); PUSH((3u << 28) | (48u << 16), 0x205);
      PUSH(2, 0x242); PUSH(0x210, 0x2BB); PUSH(0, 0x2BA); PUSH(0, 0x25E);
      PUSH(0, 0x2CB); PUSH((0x13u << 26) | (0u << 21) | (0u << 12), 0x2CC); PUSH((0x13u << 26) | (1u << 21) | (1u << 12), 0x2CC); PUSH((0x13u << 26) | (2u << 21) | (2u << 12), 0x2CC); PUSH(0x22u << 26, 0x2CC);
      PUSH(0, 0x2D5); PUSH(0x36F, 0x2D6);
      PUSH(6, 0x228); PUSH(0, 0x22A); PUSH(1, 0x22E);
      #undef PUSH
      #undef F24
      static const float P[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
      static const int ORD[6] = {0, 1, 2, 2, 1, 3};
      float verts[6][12];
      for (int i = 0; i < 6; i++) {
        float x = P[ORD[i]][0], y = P[ORD[i]][1];
        float v[12] = {x, y, 0, 1, 1, 1, 1, 1, (x + 1) / 2, (y + 1) / 2, 0, 1};
        memcpy(verts[i], v, sizeof v);
      }
      sys_write(n, 0x1F040000, verts, sizeof verts);
      pica_process_list(n, 0x0B020000, (uint32_t)nw * 4);
      uint32_t mi = (3 & 1) | ((3 & 1) << 1) | ((3 & 2) << 1) | ((3 & 2) << 2);
      uint8_t px[4];
      sys_read(n, 0x1F000000 + mi * 4, px, 4);
      CHECK(px[3] == T[ti].exp[0] && px[2] == T[ti].exp[1] && px[1] == T[ti].exp[2] && px[0] == T[ti].exp[3], "pica: textura %s renderizada com o combinador substituir (%02X%02X%02X%02X)", T[ti].nome, px[3], px[2], px[1], px[0]);
    }
  }

  /* ---- romfs_build: o RomFS sintético tem as pastas e os arquivos pedidos e a hash dos nomes bate com a do jogo */
  {
    static const uint8_t d1[5] = {1, 2, 3, 4, 5}, d2[3] = {9, 8, 7};
    RomfsSrc files[3] = {{"/JP/country_LZ.bin", d1, 5}, {"/JP/outro.bin", d2, 3}, {"/raiz.txt", d2, 3}};
    uint32_t sz = 0;
    uint8_t *img = romfs_build(files, 3, &sz);
    CHECK(img && sz > 0x80, "romfs_build: gera a imagem");
    if (img) {
      uint32_t dh = le32(img + 4), dhs = le32(img + 8), dm = le32(img + 12), fh = le32(img + 20), fhs = le32(img + 24), fm = le32(img + 28), data = le32(img + 36);
      /* procura "JP" na raiz e depois "country_LZ.bin" dentro dela, como o jogo faz: hash do nome com o deslocamento do pai, resto pelo número de buckets */
      #define NAMEHASH(parent, nm, out) do { uint32_t h_ = (parent) ^ 123456789u; for (const char *c_ = (nm); *c_; c_++) { h_ = (h_ >> 5) | (h_ << 27); h_ ^= (uint8_t)*c_; } out = h_; } while (0)
      uint32_t h; NAMEHASH(0, "JP", h);
      uint32_t doff = le32(img + dh + 4 * (h % (dhs / 4)));
      bool dir_ok = doff != 0xFFFFFFFFu && le32(img + dm + doff + 20) == 4 && img[dm + doff + 24] == 'J';
      CHECK(dir_ok, "romfs_build: a pasta JP é achada pela tabela de hash das pastas");
      NAMEHASH(dir_ok ? doff : 0, "country_LZ.bin", h);
      uint32_t foffs = le32(img + fh + 4 * (h % (fhs / 4)));
      bool file_ok = false;
      while (dir_ok && foffs != 0xFFFFFFFFu) { if (le32(img + fm + foffs + 28) == 28 && img[fm + foffs + 32] == 'c') { file_ok = true; break; } foffs = le32(img + fm + foffs + 24); }
      CHECK(file_ok, "romfs_build: o arquivo é achado pela tabela de hash dos arquivos");
      if (file_ok) {
        uint64_t off, size;
        memcpy(&off, img + fm + foffs + 8, 8); memcpy(&size, img + fm + foffs + 16, 8);
        CHECK(size == 5 && !memcmp(img + data + off, d1, 5), "romfs_build: o conteúdo do arquivo está no deslocamento certo");
      }
      #undef NAMEHASH
      free(img);
    }
  }

  /* ---- fs: os archives graváveis (SaveData, ExtSaveData) */
  {
    char pre[32], ext[32];
    uint8_t none[1] = {0};
    static const uint8_t EXTID_[12] = {1, 0, 0, 0, 0x48, 0x16, 0, 0, 0, 0, 0, 0};
    #define EXTID EXTID_
    CHECK(fsstore_open_archive(n, 4, none, 0, pre, sizeof pre) == 0xC8A04554u, "save: sem formatar, o SaveData responde \"não formatado\"");
    CHECK(fsstore_format(n, 4, none, 0, 10, 20) == 0 && fsstore_open_archive(n, 4, none, 0, pre, sizeof pre) == 0, "save: formatar cria o archive");
    uint32_t fi[3] = {0, 0, 0};
    CHECK(fsstore_format_info(n, pre, fi) && fi[1] == 10 && fi[2] == 20, "save: a informação de formato guarda pastas e arquivos");
    CHECK(fsstore_create_file(n, pre, "/main", 16) == 0 && fsstore_create_file(n, pre, "/main", 16) == 0xC82044BEu, "save: criar um arquivo que já existe é erro");
    uint32_t err = 0, got = 0;
    int node = fsstore_open_file(n, pre, "/main", 2, &err);
    uint8_t data[8] = {1, 2, 3, 4, 5, 6, 7, 8}, back[8] = {0};
    CHECK(node >= 0 && fsstore_size(n, node) == 16, "save: o arquivo tem o tamanho pedido");
    CHECK(fsstore_write(n, node, 12, data, 8, &got) == 0 && fsstore_size(n, node) == 20, "save: escrever depois do fim aumenta o arquivo");
    CHECK(fsstore_read(n, node, 12, back, 8, &got) == 0 && got == 8 && !memcmp(back, data, 8), "save: a leitura devolve o que foi escrito");
    CHECK(fsstore_read(n, node, 100, back, 8, &got) == 0 && got == 0, "save: ler depois do fim devolve 0 bytes");
    CHECK(fsstore_open_file(n, pre, "/nada", 1, &err) < 0 && err == 0xC8804464u, "save: abrir sem criar um arquivo que não existe é erro");
    CHECK(fsstore_open_file(n, pre, "/novo", 4, &err) >= 0, "save: abrir com a flag de criar cria o arquivo");
    CHECK(fsstore_create_dir(n, pre, "/dir") == 0 && fsstore_create_file(n, pre, "/dir/a", 4) == 0, "save: pasta e arquivo dentro dela");
    CHECK(fsstore_create_file(n, pre, "/x/y", 4) == 0xC8804464u, "save: a pasta pai precisa existir");
    CHECK(fsstore_delete(n, pre, "/dir", true, false) == 0xC82044B1u, "save: apagar pasta com conteúdo exige o modo recursivo");
    char nm[64]; bool isd = false; uint64_t sz = 0;
    CHECK(fsstore_list(n, pre, "/", 0, nm, sizeof nm, &isd, &sz) == 1, "save: a pasta raiz lista os arquivos");
    CHECK(fsstore_rename(n, pre, "/dir", "/pasta", true) == 0 && fsstore_open_file(n, pre, "/pasta/a", 1, &err) >= 0, "save: renomear uma pasta leva o conteúdo");
    CHECK(fsstore_delete(n, pre, "/pasta", true, true) == 0 && fsstore_open_file(n, pre, "/pasta/a", 1, &err) < 0, "save: apagar a pasta recursivamente");
    CHECK(fsstore_open_archive(n, 6, EXTID, 12, ext, sizeof ext) == 0xC8804478u, "save: o ExtSaveData que não existe dá o erro próprio");
    CHECK(fsstore_format(n, 6, EXTID, 12, 15, 829) == 0 && fsstore_open_archive(n, 6, EXTID, 12, ext, sizeof ext) == 0, "save: criar o ExtSaveData e abrir");
    CHECK(strcmp(ext, pre) != 0, "save: cada archive tem o seu prefixo");
    static const uint8_t EXTID_HI[12] = {1, 0, 0, 0, 0x48, 0x16, 0, 0, 1, 0, 0, 0};
    CHECK(fsstore_open_archive(n, 6, EXTID_HI, 12, ext, sizeof ext) == 0xC8804478u, "save: o ExtSaveData com a mesma parte baixa do id e outra parte alta é outro archive");
    /* persistência: grava num arquivo, esquece tudo e relê */
    n3ds_set_save_path(n, "build/3ds/teste_save.bin");
    remove("build/3ds/teste_save.bin");
    fsstore_write(n, node, 0, data, 8, &got);
    fsstore_save(n);
    FILE *chk = fopen("build/3ds/teste_save.bin", "rb");
    CHECK(chk != NULL, "save: o arquivo do save foi gravado");
    if (chk) fclose(chk);
    n3ds_set_save_path(n, "build/3ds/teste_save.bin");
    node = fsstore_open_file(n, pre, "/main", 1, &err);
    memset(back, 0, 8);
    CHECK(node >= 0 && fsstore_read(n, node, 0, back, 8, &got) == 0 && !memcmp(back, data, 8) && fsstore_size(n, node) == 20, "save: o conteúdo volta depois de reler o arquivo");
    remove("build/3ds/teste_save.bin");
    n3ds_set_save_path(n, "");
    #undef EXTID
  }

  /* ---- save: a trava contra duas janelas, a cópia de segurança de um arquivo danificado e o .tmp que uma queda de energia deixa */
  {
    const char *SV = "build/3ds/teste_save2.bin";
    char tmpn[64], lockn[64], origp[64];
    snprintf(tmpn, sizeof tmpn, "%s.tmp", SV); snprintf(lockn, sizeof lockn, "%s.lock", SV); snprintf(origp, sizeof origp, "%s.orig", SV);
    remove(SV); remove(tmpn); remove(lockn); remove(origp);
    int other = open(lockn, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    CHECK(other >= 0 && flock(other, LOCK_EX | LOCK_NB) == 0, "save: a trava de teste (outra janela) foi tomada");
    CHECK(!n3ds_set_save_path(n, SV) && n->lock_busy && !n->save_path[0], "save: com outra janela usando o save o caminho é recusado e nada fica definido");
    if (other >= 0) close(other);
    CHECK(n3ds_set_save_path(n, SV) && !n->lock_busy && n->lock_fd > 0, "save: depois que a outra janela sai, a trava é tomada");
    uint8_t none2[1] = {0}, dd[16], bb[16], one = 0x55;
    char p2[32];
    uint32_t er2 = 0, g2 = 0;
    for (int i = 0; i < 16; i++) dd[i] = (uint8_t)(0xA0 + i);
    CHECK(fsstore_format(n, 4, none2, 0, 10, 20) == 0 && fsstore_open_archive(n, 4, none2, 0, p2, sizeof p2) == 0, "save: formata o archive para gravar");
    fsstore_create_file(n, p2, "/main", 16);
    int nd = fsstore_open_file(n, p2, "/main", 2, &er2);
    fsstore_write(n, nd, 0, dd, 16, &g2);
    fsstore_save(n);
    FILE *sf = fopen(SV, "rb");
    long good = sf ? savefile_size(sf) : -1;
    if (sf) fclose(sf);
    CHECK(good > 16, "save: o save foi gravado (%ld bytes)", good);
    /* queda de energia no meio da gravação: sobra um .tmp pela metade; o save de verdade continua íntegro, a carga o ignora e a próxima gravação o consome */
    FILE *tf = fopen(tmpn, "wb");
    if (tf) { fputs("PFS3 meio gravado", tf); fclose(tf); }
    CHECK(n3ds_set_save_path(n, SV), "save: reabre o save com um .tmp abandonado do lado");
    nd = fsstore_open_file(n, p2, "/main", 1, &er2);
    memset(bb, 0, sizeof bb);
    CHECK(nd >= 0 && fsstore_read(n, nd, 0, bb, 16, &g2) == 0 && !memcmp(bb, dd, 16), "save: o .tmp abandonado não atrapalha: o conteúdo vem do save íntegro");
    CHECK(access(origp, F_OK) != 0, "save: um save íntegro não gera cópia de segurança");
    fsstore_write(n, nd, 0, &one, 1, &g2);
    fsstore_save(n);
    CHECK(access(tmpn, F_OK) != 0, "save: a gravação seguinte consome o .tmp (a troca é atômica)");
    /* um arquivo que não é um save deste motor é copiado para .orig antes de ser regravado */
    FILE *gf = fopen(SV, "wb");
    if (gf) { fputs("isto nao e um save de 3DS", gf); fclose(gf); }
    CHECK(n3ds_set_save_path(n, SV), "save: abre um arquivo que não é um save");
    char ob[64] = "";
    FILE *of = fopen(origp, "rb");
    if (of) { size_t k = fread(ob, 1, sizeof ob - 1, of); ob[k] = 0; fclose(of); }
    CHECK(!strcmp(ob, "isto nao e um save de 3DS"), "save: o arquivo que não é um save foi copiado para .orig, com o conteúdo original");
    /* um save de verdade cortado ao meio também */
    remove(SV); remove(origp);
    fsstore_free(n);
    CHECK(fsstore_format(n, 4, none2, 0, 10, 20) == 0 && fsstore_open_archive(n, 4, none2, 0, p2, sizeof p2) == 0, "save: formata de novo para gravar");
    fsstore_create_file(n, p2, "/main", 16);
    nd = fsstore_open_file(n, p2, "/main", 2, &er2);
    fsstore_write(n, nd, 0, dd, 16, &g2);
    n3ds_set_save_path(n, SV);
    fsstore_save(n);
    uint8_t whole[4096];
    FILE *rf = fopen(SV, "rb");
    size_t wl = rf ? fread(whole, 1, sizeof whole, rf) : 0;
    if (rf) fclose(rf);
    FILE *cf = fopen(SV, "wb");
    if (cf) { fwrite(whole, 1, wl / 2, cf); fclose(cf); }
    CHECK(wl > 32, "save: o save inteiro foi lido para ser cortado (%zu bytes)", wl);
    CHECK(n3ds_set_save_path(n, SV), "save: abre o save truncado");
    FILE *tr = fopen(origp, "rb");
    long trl = tr ? savefile_size(tr) : -1;
    if (tr) fclose(tr);
    CHECK(trl == (long)(wl / 2), "save: o save truncado foi copiado para .orig, inteiro como estava (%ld de %zu bytes)", trl, wl / 2);
    /* um arquivo vazio não tem o que perder: sem cópia */
    remove(origp);
    FILE *ef = fopen(SV, "wb");
    if (ef) fclose(ef);
    CHECK(n3ds_set_save_path(n, SV) && access(origp, F_OK) != 0, "save: um arquivo vazio não gera cópia");
    n3ds_set_save_path(n, "");
    remove(SV); remove(tmpn); remove(lockn); remove(origp);
  }

  /* ---- fs: o mesmo fluxo pelo IPC (OpenArchive, CreateFile com caminho UTF-16, OpenFile, Write, Read) */
  {
    uint8_t ap[1] = {0};
    sys_write(n, BUF + 0x600, ap, 0);
    fsstore_format(n, 4, ap, 0, 1, 1);
    uint32_t oa2[IPC_WORDS] = {0x080C00C2, 4, 1, 0, 0x00000002, BUF + 0x600};
    CHECK(req(n, fs, oa2) == 0 && oa2[2] >= 1, "save/ipc: OpenArchive do SaveData formatado");
    uint32_t slot2 = oa2[2];
    const uint16_t path16[] = {'/', 'a', 'b', 0};
    sys_write(n, BUF + 0x700, path16, sizeof path16);
    uint32_t cf[IPC_WORDS] = {0x08080204, 0, slot2, 0, 4, 8, 0, 32, 0, (8 << 14) | 2, BUF + 0x700};
    CHECK(req(n, fs, cf) == 0, "save/ipc: CreateFile (UTF-16) cria o arquivo de 32 bytes");
    uint32_t cf2[IPC_WORDS] = {0x08080204, 0, slot2, 0, 4, 8, 0, 32, 0, (8 << 14) | 2, BUF + 0x700};
    CHECK(req(n, fs, cf2) == 0xC82044BEu, "save/ipc: CreateFile de novo dá \"já existe\"");
    uint32_t of3[IPC_WORDS] = {0x08020280, 0, slot2, 0, 4, 8, 3, 0, (8 << 14) | 2, BUF + 0x700};
    CHECK(req(n, fs, of3) == 0, "save/ipc: OpenFile para leitura e escrita");
    KObj *hf = kobj_get(n, of3[3], KT_SESSION);
    CHECK(hf && hf->host && hf->f_size == 32, "save/ipc: o handle é uma sessão do archive gravável");
    sys_write(n, BUF + 0x800, "SAVEDATA", 8);
    uint32_t wr[IPC_WORDS] = {0x08030102, 4, 0, 8, 0, (8 << 4) | 0xA, BUF + 0x800};
    CHECK(hf && req(n, hf, wr) == 0 && wr[2] == 8, "save/ipc: Write devolve os bytes gravados");
    uint8_t rdbuf[8] = {0};
    uint32_t rd2[IPC_WORDS] = {0x080200C2, 4, 0, 8, (8 << 4) | 0xC, BUF + 0x900};
    CHECK(hf && req(n, hf, rd2) == 0 && rd2[2] == 8 && sys_read(n, BUF + 0x900, rdbuf, 8) && !memcmp(rdbuf, "SAVEDATA", 8), "save/ipc: Read devolve os bytes lidos");
    /* o resto dos comandos de arquivo, na ordem de palavras da documentação pública (3dbrew, FS:USER e fs:FILE) */
    #define FS(o, ...) do { uint32_t c_[IPC_WORDS] = {__VA_ARGS__}; memcpy(o, c_, sizeof c_); } while (0)
    uint32_t q[IPC_WORDS];
    FS(q, 0x08040000); CHECK(req(n, hf, q) == 0 && q[2] == 32 && q[3] == 0, "save/ipc: GetSize (%u)", q[2]);
    FS(q, 0x08050080, 6, 0); CHECK(req(n, hf, q) == 0, "save/ipc: SetSize encurta o arquivo");
    FS(q, 0x08050080, 12, 0); CHECK(req(n, hf, q) == 0, "save/ipc: SetSize estica o arquivo");
    FS(q, 0x080200C2, 0, 0, 40, (40 << 4) | 0xC, BUF + 0x900);
    uint8_t m12[12];
    CHECK(req(n, hf, q) == 0 && q[2] == 12 && sys_read(n, BUF + 0x900, m12, 12) && !memcmp(m12 + 4, "SA\0\0\0\0\0\0", 8), "save/ipc: o que o SetSize cortou volta como zeros (%u bytes)", q[2]);
    FS(q, 0x080C0000); CHECK(req(n, hf, q) == 0 && kobj_get(n, q[3], KT_SESSION) && kobj_get(n, q[3], KT_SESSION)->hnode == hf->hnode && q[3] != of3[3], "save/ipc: OpenLinkFile dá outro handle para o mesmo arquivo");
    FS(q, 0x08020280, 0, slot2, 0, 4, 8, 1, 0, (8 << 14) | 2, BUF + 0x700);
    CHECK(req(n, fs, q) == 0, "save/ipc: OpenFile só para leitura");
    KObj *so = kobj_get(n, q[3], KT_SESSION);
    FS(q, 0x08030102, 0, 0, 8, 0, (8 << 4) | 0xA, BUF + 0x800); CHECK(so && req(n, so, q) == 0xC8804464u, "save/ipc: Write num arquivo aberto só para leitura é erro");
    FS(q, 0x08050080, 1, 0); CHECK(so && req(n, so, q) == 0xC8804464u, "save/ipc: SetSize também");
    FS(q, 0x08090000); CHECK(req(n, hf, q) == 0, "save/ipc: Flush");
    sys_write(n, BUF + 0x700, "/pasta\0/a.txt\0/pasta/b.bin", 27); /* +0: /pasta, +7: /a.txt, +14: /pasta/b.bin */
    FS(q, 0x08090182, 0, slot2, 0, 3, 7, 0, (7 << 14) | 2, BUF + 0x700); CHECK(req(n, fs, q) == 0, "save/ipc: CreateDirectory");
    FS(q, 0x08080202, 0, slot2, 0, 3, 7, 0, 5, 0, (7 << 14) | 2, BUF + 0x707); CHECK(req(n, fs, q) == 0, "save/ipc: CreateFile com caminho ASCII");
    FS(q, 0x080B0102, slot2, 0, 3, 2, (2 << 14) | 2, BUF + 0x780);
    sys_write(n, BUF + 0x780, "/", 2);
    CHECK(req(n, fs, q) == 0, "save/ipc: OpenDirectory da raiz");
    KObj *dh = kobj_get(n, q[3], KT_SESSION);
    static uint8_t ent[4][0x228];
    int vistos = 0;
    FS(q, 0x08010042, 2, (2 * 0x228 << 4) | 0xC, BUF + 0xA00);
    CHECK(dh && req(n, dh, q) == 0 && q[2] == 2, "save/ipc: a leitura da pasta para na quantidade pedida (%u)", q[2]);
    sys_read(n, BUF + 0xA00, ent[0], 2 * 0x228);
    FS(q, 0x08010042, 2, (2 * 0x228 << 4) | 0xC, BUF + 0xA00);
    CHECK(dh && req(n, dh, q) == 0 && q[2] == 1, "save/ipc: e continua de onde parou (%u)", q[2]);
    sys_read(n, BUF + 0xA00, ent[2], 0x228);
    for (int i = 0; i < 3; i++) {
      const uint8_t *e = ent[i];
      uint64_t sz;
      memcpy(&sz, e + 0x220, 8);
      if (e[0] == 'p') vistos += !memcmp(e, "p\0a\0s\0t\0a\0\0", 12) && e[0x21A] == 1 && e[0x21C] == 1 && e[0x21E] == 0 && !memcmp(e + 0x20C, "PASTA\0", 6);
      else if (e[2] == '.') vistos += 10 * (sz == 5 && e[0x21A] == 1 && e[0x21C] == 0 && e[0x21E] == 1 && !memcmp(e + 0x20C, "A\0", 2) && !memcmp(e + 0x216, "TXT", 4));
      else vistos += 100 * (sz == 12 && e[0] == 'a' && e[2] == 'b' && e[0x21C] == 0);
    }
    CHECK(vistos == 111, "save/ipc: nome, nome curto, atributos e tamanho das entradas da pasta (%d)", vistos);
    FS(q, 0x08020000); CHECK(dh && req(n, dh, q) == 0, "save/ipc: fecha a pasta");
    FS(q, 0x08050244, 0, slot2, 0, 3, 7, slot2, 0, 3, 13, (7 << 14) | 2, BUF + 0x707, (13 << 14) | 2, BUF + 0x70E); CHECK(req(n, fs, q) == 0, "save/ipc: RenameFile leva o arquivo para a pasta");
    FS(q, 0x08060142, 0, slot2, 0, 3, 7, (7 << 14) | 2, BUF + 0x700); CHECK(req(n, fs, q) == 0xC82044B1u, "save/ipc: DeleteDirectory não apaga pasta com conteúdo");
    FS(q, 0x08040142, 0, slot2, 0, 3, 13, (13 << 14) | 2, BUF + 0x70E); CHECK(req(n, fs, q) == 0, "save/ipc: DeleteFile");
    FS(q, 0x08040142, 0, slot2, 0, 3, 13, (13 << 14) | 2, BUF + 0x70E); CHECK(req(n, fs, q) == 0xC8804464u, "save/ipc: DeleteFile de novo é erro");
    FS(q, 0x080A0244, 0, slot2, 0, 3, 7, slot2, 0, 3, 7, (7 << 14) | 2, BUF + 0x700, (7 << 14) | 2, BUF + 0x707); CHECK(req(n, fs, q) == 0, "save/ipc: RenameDirectory");
    FS(q, 0x08070142, 0, slot2, 0, 3, 7, (7 << 14) | 2, BUF + 0x707); CHECK(req(n, fs, q) == 0, "save/ipc: DeleteDirectoryRecursively");
    FS(q, 0x080B0102, slot2, 0, 3, 7, (7 << 14) | 2, BUF + 0x707); req(n, fs, q);
    FS(q, 0x080F0180, 0x200, 7, 9, 11, 13, 1); CHECK(req(n, fs, q) == 0, "save/ipc: FormatThisUserSaveData");
    FS(q, 0x084500C2, 4, 1, 0, 2, BUF + 0x600); CHECK(req(n, fs, q) == 0 && q[3] == 7 && q[4] == 9, "save/ipc: GetFormatInfo devolve pastas e arquivos (%u %u)", q[3], q[4]);
    FS(q, 0x08020280, 0, slot2, 0, 4, 8, 1, 0, (8 << 14) | 2, BUF + 0x700); CHECK(req(n, fs, q) == 0xC8804464u, "save/ipc: formatar apagou os arquivos");
    FS(q, 0x084C0242, 4, 1, 0, 0x200, 3, 4, 5, 7, 1, 2, BUF + 0x600); CHECK(req(n, fs, q) == 0, "save/ipc: FormatSaveData");
    FS(q, 0x084500C2, 4, 1, 0, 2, BUF + 0x600); CHECK(req(n, fs, q) == 0 && q[3] == 3 && q[4] == 4, "save/ipc: GetFormatInfo depois do FormatSaveData (%u %u)", q[3], q[4]);
    static const uint32_t EXT[3] = {1, 0x1234, 0};
    sys_write(n, BUF + 0x780, EXT, 12);
    FS(q, 0x084500C2, 6, 2, 12, (12 << 14) | 2, BUF + 0x780); CHECK(req(n, fs, q) == 0xC8804478u, "save/ipc: o ExtSaveData ainda não existe (%08X)", q[1]);
    FS(q, 0x08510242, 1, 0x1234, 0, 0, 5, 6, 0xFFFFFFFFu, 0xFFFFFFFFu, 0, 0xA, BUF); CHECK(req(n, fs, q) == 0, "save/ipc: CreateExtSaveData");
    FS(q, 0x084500C2, 6, 2, 12, (12 << 14) | 2, BUF + 0x780); CHECK(req(n, fs, q) == 0 && q[3] == 5 && q[4] == 6, "save/ipc: e o mesmo id o encontra (%u %u)", q[3], q[4]);
    sys_write(n, BUF + 0x700, "/extra", 7);
    FS(q, 0x08030204, 0, 6, 2, 12, 3, 7, 7, 0, (12 << 14) | 0x802, BUF + 0x780, (7 << 14) | 2, BUF + 0x700); CHECK(req(n, fs, q) == 0 && kobj_get(n, q[3], KT_SESSION)->hwrite, "save/ipc: OpenFileDirectly cria um arquivo no ExtSaveData");
    FS(q, 0x08520100, 1, 0x1234, 0, 0); CHECK(req(n, fs, q) == 0, "save/ipc: DeleteExtSaveData");
    FS(q, 0x08030204, 0, 6, 2, 12, 3, 7, 1, 0, (12 << 14) | 0x802, BUF + 0x780, (7 << 14) | 2, BUF + 0x700); CHECK(req(n, fs, q) == 0xC8804478u, "save/ipc: depois dele o ExtSaveData não abre (%08X)", q[1]);
    FS(q, 0x08520100, 1, 0x1234, 0, 0); CHECK(req(n, fs, q) != 0, "save/ipc: apagar de novo é erro");
    FS(q, 0x080E0080, slot2, 0); req(n, fs, q);
    FS(q, 0x08040142, 0, slot2, 0, 3, 7, (7 << 14) | 2, BUF + 0x700); req(n, fs, q);
    CHECK(q[0] >> 16 == 0x0804, "save/ipc: um comando num archive fechado responde sem derrubar o motor");
    #undef FS
  }

  /* ---- y2r:u: YUV420 em planos para RGB24, linear e em blocos 8x8 */
  {
    enum { Y = 0x0B040000 };
    static uint8_t ybuf[0x4000] __attribute__((aligned(4096)));
    mem_map(n, Y, ybuf, sizeof ybuf, PERM_R | PERM_W);
    KObj *y2r = conn(n, "y2r:u");
    uint8_t yp[16 * 8], up[8 * 4], vp[8 * 4];
    memset(yp, 235, sizeof yp); yp[0] = 16; memset(up, 128, sizeof up); memset(vp, 128, sizeof vp);
    sys_write(n, Y, yp, sizeof yp); sys_write(n, Y + 0x100, up, sizeof up); sys_write(n, Y + 0x200, vp, sizeof vp);
    uint32_t c1[IPC_WORDS] = {0x00010040, 1}; CHECK(req(n, y2r, c1) == 0, "y2r: SetInputFormat");
    uint32_t c2[IPC_WORDS] = {0x00030040, 1}; req(n, y2r, c2);
    uint32_t c3[IPC_WORDS] = {0x00070040, 0}; req(n, y2r, c3);
    uint32_t c3b[IPC_WORDS] = {0x00200040, 2}; req(n, y2r, c3b); /* BT.601 de faixa limitada */
    uint32_t c4[IPC_WORDS] = {0x001A0040, 16}; req(n, y2r, c4);
    uint32_t c5[IPC_WORDS] = {0x001C0040, 8}; req(n, y2r, c5);
    uint32_t s1[IPC_WORDS] = {0x00100102, Y, 128, 16, 0}; req(n, y2r, s1);
    uint32_t s2[IPC_WORDS] = {0x00110102, Y + 0x100, 32, 8, 0}; req(n, y2r, s2);
    uint32_t s3[IPC_WORDS] = {0x00120102, Y + 0x200, 32, 8, 0}; req(n, y2r, s3);
    uint32_t rc[IPC_WORDS] = {0x00180102, Y + 0x400, 16 * 8 * 3, 48, 0}; req(n, y2r, rc);
    uint32_t ev[IPC_WORDS] = {0x000F0000};
    CHECK(req(n, y2r, ev) == 0 && kobj_get(n, ev[3], KT_EVENT), "y2r: GetTransferEndEvent devolve um evento");
    { /* de novo: outro handle para o mesmo evento, e fechar um não libera o que o outro e o motor ainda usam (o ASan achou o uso depois de liberar) */
      uint32_t ev2[IPC_WORDS] = {0x000F0000};
      CHECK(req(n, y2r, ev2) == 0 && ev2[3] != ev[3] && kobj_get(n, ev2[3], KT_EVENT) == n->y2r_event, "y2r: GetTransferEndEvent de novo dá outro handle para o mesmo evento");
      Cpu cy;
      cpu_reset(&cy, n);
      cy.r[0] = ev[3];
      kernel_svc(&cy, 0x23);
      CHECK(cy.r[0] == 0 && kobj_get(n, ev2[3], KT_EVENT) == n->y2r_event && n->y2r_event->refs == 2, "y2r: fechar um handle do evento deixa o objeto vivo para o outro e para o motor (referências: %d)", n->y2r_event ? (int)n->y2r_event->refs : -1);
      ev[3] = ev2[3];
    }
    KObj *yev = kobj_get(n, ev[3], KT_EVENT);
    yev->signaled = 0;
    uint32_t go[IPC_WORDS] = {0x00260000};
    CHECK(req(n, y2r, go) == 0 && yev->signaled, "y2r: StartConversion dispara o evento de fim");
    uint8_t px[6];
    sys_read(n, Y + 0x400, px, 6);
    CHECK(px[0] == 0 && px[1] == 0 && px[2] == 0 && px[3] == 255 && px[4] == 255 && px[5] == 255, "y2r: Y=16 vira preto e Y=235 vira branco (RGB24 linear)");
    uint32_t bk[IPC_WORDS] = {0x00070040, 1}; req(n, y2r, bk);
    uint32_t rc2[IPC_WORDS] = {0x00180102, Y + 0x1000, 16 * 8 * 3, 48, 0}; req(n, y2r, rc2);
    req(n, y2r, go);
    uint8_t px2[3];
    sys_read(n, Y + 0x1000 + 3 * 64, px2, 3);   /* o primeiro pixel do segundo bloco 8x8 */
    uint8_t px3[3];
    sys_read(n, Y + 0x1000, px3, 3);
    CHECK(px3[0] == 0 && px2[0] == 255 && px2[1] == 255, "y2r: com blocos 8x8 o pixel (0,0) fica no bloco 0 e o (8,0) no bloco 1");
    { /* o pixel (0,1) fica na posição 2 do bloco (ordem de Morton) e não na 16 (linha a linha) */
      yp[16] = 16; sys_write(n, Y, yp, sizeof yp);
      uint32_t bkm[IPC_WORDS] = {0x00070040, 1}; req(n, y2r, bkm);
      uint32_t o2[IPC_WORDS] = {0x00030040, 1}; req(n, y2r, o2);
      uint32_t rcm[IPC_WORDS] = {0x00180102, Y + 0x1000, 16 * 8 * 3, 48, 0}; req(n, y2r, rcm);
      req(n, y2r, go);
      uint8_t m2[3], m16[3];
      sys_read(n, Y + 0x1000 + 3 * 2, m2, 3); sys_read(n, Y + 0x1000 + 3 * 16, m16, 3);
      CHECK(m2[0] == 0 && m16[0] == 255, "y2r: em blocos 8x8 o pixel (0,1) vai para a posição 2 (Morton)");
      yp[16] = 235; sys_write(n, Y, yp, sizeof yp);
    }
    uint32_t cu[IPC_WORDS] = {0x00220040, 0x80}; req(n, y2r, cu);
    uint32_t o0[IPC_WORDS] = {0x00030040, 0}; req(n, y2r, o0);
    uint32_t bk0[IPC_WORDS] = {0x00070040, 0}; req(n, y2r, bk0);
    uint32_t rc3[IPC_WORDS] = {0x00180102, Y + 0x2000, 16 * 8 * 4, 64, 0}; req(n, y2r, rc3);
    req(n, y2r, go);
    uint8_t px4[8];
    sys_read(n, Y + 0x2000 + 4, px4, 4);
    CHECK(px4[0] == 0x80 && px4[1] == 255 && px4[2] == 255 && px4[3] == 255, "y2r: RGB32 traz o alfa configurado");
    /* os quatro conjuntos de coeficientes: BT.709 de faixa total com Y=100, U=128, V=200 */
    memset(yp, 100, sizeof yp); memset(vp, 200, sizeof vp);
    sys_write(n, Y, yp, sizeof yp); sys_write(n, Y + 0x200, vp, sizeof vp);
    uint32_t o1[IPC_WORDS] = {0x00030040, 1}; req(n, y2r, o1);
    uint32_t rc4[IPC_WORDS] = {0x00180102, Y + 0x3000, 16 * 8 * 3, 48, 0}; req(n, y2r, rc4);
    int expect[4][3] = {{(256 * 100 + 359 * 72 + 128) >> 8, (256 * 100 - 183 * 72 + 128) >> 8, 100}, {213, 66, 100}, {(298 * 84 + 409 * 72 + 128) >> 8, (298 * 84 - 208 * 72 + 128) >> 8, (298 * 84 + 128) >> 8}, {(298 * 84 + 459 * 72 + 128) >> 8, (298 * 84 - 136 * 72 + 128) >> 8, (298 * 84 + 128) >> 8}};
    for (int m = 0; m < 4; m++) {
      uint32_t sc[IPC_WORDS] = {0x00200040, (uint32_t)m}; req(n, y2r, sc);
      req(n, y2r, go);
      uint8_t q[3];
      sys_read(n, Y + 0x3000, q, 3);
      CHECK(q[0] == expect[m][2] && q[1] == expect[m][1] && q[2] == expect[m][0], "y2r: coeficiente %d (%d %d %d)", m, q[2], q[1], q[0]);
    }
    /* o plano Y chega em pedaços de 16 bytes com 16 bytes de intervalo na memória (largura 16 guardada em linhas de 32), e o resultado também sai com intervalos */
    { uint8_t line[32];
      for (int r = 0; r < 8; r++) { memset(line, 0xAA, sizeof line); memset(line, 20 + r * 20, 16); sys_write(n, Y + 0x800 + 32 * (uint32_t)r, line, 32); }
      memset(vp, 128, sizeof vp); sys_write(n, Y + 0x200, vp, sizeof vp);
      uint32_t sc2[IPC_WORDS] = {0x00200040, 2}; req(n, y2r, sc2);
      uint32_t sg[IPC_WORDS] = {0x00100102, Y + 0x800, 128, 16, 16}; req(n, y2r, sg);
      uint32_t rg[IPC_WORDS] = {0x00180102, Y + 0x2800, 16 * 8 * 3, 48, 16}; req(n, y2r, rg);
      memset(ybuf + 0x2800, 0x55, 0x400);
      req(n, y2r, go);
      uint8_t a0[3], a7[3], j[3];
      sys_read(n, Y + 0x2800, a0, 3); sys_read(n, Y + 0x2800 + 48 + 16 + 48 * 6 + 16 * 6 + 3 * 5, a7, 3); sys_read(n, Y + 0x2800 + 48, j, 3);
      CHECK(a0[0] == ((298 * 4 + 128) >> 8) && a0[2] == a0[0] && a7[0] == ((298 * 144 + 128) >> 8) && j[0] == 0x55, "y2r: entrada e saída em pedaços com intervalo entre eles (%d %d %d)", a0[0], a7[0], j[0]);
    }
    /* entrada YUYV empacotada (Y0 U Y1 V), saída RGB565 e RGB555 com alfa, o pacote de parâmetros numa mensagem só e os comandos de estado */
    {
      uint8_t yuyv[8] = {100, 128, 100, 200, 0, 128, 255, 128};       /* um par de pixels com V alto (divide U e V) e depois um preto e um branco */
      sys_write(n, Y + 0x3800, yuyv, sizeof yuyv);
      uint32_t i4[IPC_WORDS] = {0x00010040, 4}; req(n, y2r, i4);              /* SetInputFormat: YUYV */
      uint32_t f3[IPC_WORDS] = {0x00030040, 3}; req(n, y2r, f3);              /* SetOutputFormat: RGB565 */
      uint32_t k0[IPC_WORDS] = {0x00070040, 0}; req(n, y2r, k0);
      uint32_t t0[IPC_WORDS] = {0x00200040, 0}; req(n, y2r, t0);              /* BT.601 de faixa total */
      uint32_t al[IPC_WORDS] = {0x00220040, 0x80}; req(n, y2r, al);
      uint32_t w4[IPC_WORDS] = {0x001A0040, 4}; req(n, y2r, w4);
      uint32_t l1[IPC_WORDS] = {0x001C0040, 1}; req(n, y2r, l1);
      uint32_t sy[IPC_WORDS] = {0x00130102, Y + 0x3800, 8, 8, 0}; req(n, y2r, sy);
      uint32_t rr[IPC_WORDS] = {0x00180102, Y + 0x3900, 8, 8, 0}; req(n, y2r, rr);
      memset(ybuf + 0x3900, 0x77, 16);
      req(n, y2r, go);
      uint8_t o[8];
      sys_read(n, Y + 0x3900, o, 8);
      /* pelas fórmulas do BT.601 (Y=100, U=128, V=200) dá R 201, G 49, B 100; Y=0 e Y=255 com U=V=128 dão preto e branco */
      uint16_t c0 = (uint16_t)(((201 >> 3) << 11) | ((49 >> 2) << 5) | (100 >> 3)), cw = 0xFFFF;
      CHECK((o[0] | (o[1] << 8)) == c0 && (o[2] | (o[3] << 8)) == c0 && (o[4] | (o[5] << 8)) == 0 && (o[6] | (o[7] << 8)) == cw,
            "y2r: YUYV em RGB565, o par de pixels divide U e V e o verde tem 6 bits (%02X%02X %02X%02X %02X%02X %02X%02X)", o[1], o[0], o[3], o[2], o[5], o[4], o[7], o[6]);
      uint32_t pk[IPC_WORDS] = {0x00290000, 4 | (2u << 8), 4 | (1u << 16)};  /* SetPackageParameter: entrada YUYV, saída RGB555 com alfa, largura 4 e 1 linha */
      CHECK(req(n, y2r, pk) == 0, "y2r: SetPackageParameter é aceito");
      memset(ybuf + 0x3900, 0x77, 16);
      req(n, y2r, go);
      sys_read(n, Y + 0x3900, o, 8);
      uint16_t d0 = (uint16_t)(((201 >> 3) << 11) | ((49 >> 3) << 6) | ((100 >> 3) << 1) | 1);
      CHECK((o[0] | (o[1] << 8)) == d0 && (o[4] | (o[5] << 8)) == 0x0001 && (o[6] | (o[7] << 8)) == 0xFFFF,
            "y2r: RGB555 com o bit de alfa vindo do alfa configurado (%02X%02X %02X%02X %02X%02X %02X%02X)", o[1], o[0], o[3], o[2], o[5], o[4], o[7], o[6]);
      uint32_t fin[IPC_WORDS] = {0x00140000};
      CHECK(req(n, y2r, fin) == 0 && fin[2] == 1, "y2r: IsFinishedSending diz que terminou");
      uint32_t busy[IPC_WORDS] = {0x00280000};
      CHECK(req(n, y2r, busy) == 0 && busy[2] == 0, "y2r: IsBusyConversion diz que não está ocupado");
      uint32_t stop[IPC_WORDS] = {0x00270000};
      CHECK(req(n, y2r, stop) == 0, "y2r: StopConversion é aceito");
      uint32_t rot[IPC_WORDS] = {0x00050040, 2};
      CHECK(req(n, y2r, rot) == 0, "y2r: SetRotation é aceito (a rotação ainda não é aplicada na conversão)");
    }
  }

  /* ---- hid:USER: os eventos de pad e de toque disparam a cada quadro e o índice da entrada mais recente avança */
  KObj *hid = conn(n, "hid:USER");
  uint32_t hh[IPC_WORDS] = {0x000A0000};
  CHECK(req(n, hid, hh) == 0 && n->hid_shm && n->hid_ev[0] && n->hid_ev[1] && kobj_get(n, hh[4], KT_EVENT) == n->hid_ev[0], "hid: GetIPCHandles guarda a memória e os eventos");
  uint32_t before = (uint32_t)n->hid_shm[0x10];
  n->hid_ev[0]->signaled = 0; n->hid_ev[1]->signaled = 0;
  services_vblank(n);
  CHECK(n->hid_ev[0]->signaled && n->hid_ev[1]->signaled && n->hid_shm[0x10] == ((before + 1) & 7), "hid: o quadro dispara os eventos de pad e avança o índice");
  for (int k = 0; k < 8; k++) services_vblank(n);
  CHECK(n->hid_shm[0x10] == ((before + 9) & 7), "hid: o índice dá a volta nas 8 entradas");
  /* a marca de tempo das filas só muda quando o índice volta a 0: é por ela que o leitor do jogo conta as amostras novas. Renovada todo quadro, um toque valia por dois nos teclados da geração 7 */
  int renewed[2] = {0, 0}, early = 0;
  for (int i = 0; i < 16; i++) {
    uint8_t mark[2][8]; const uint32_t at[2] = {0, 0xA8};
    for (int k = 0; k < 2; k++) memcpy(mark[k], n->hid_shm + at[k], 8);
    n->now += 1000; services_vblank(n);
    for (int k = 0; k < 2; k++) if (memcmp(mark[k], n->hid_shm + at[k], 8)) { renewed[k]++; early += n->hid_shm[at[k] + 0x10] != 0 || memcmp(mark[k], n->hid_shm + at[k] + 8, 8); }
  }
  CHECK(renewed[0] == 2 && renewed[1] == 2 && !early, "hid: a marca de tempo das filas de botões e de toque só muda na volta do índice, e a anterior fica guardada");

  /* ---- hid: botões, círculo analógico e toque aparecem nas entradas do pad e do toque */
  n3ds_set_input(n, KEY_A | KEY_START | KEY_Y | KEY_CPAD_LEFT, 100, -100, true, 10, 20);
  services_vblank(n);
  {
    uint32_t pidx = le32(n->hid_shm + 0x10), st = le32(n->hid_shm + 0x28 + 0x10 * pidx);
    CHECK(pidx < 8 && (st & 0xFFF) == (KEY_A | KEY_START | KEY_Y) && (st & (1u << 28)) && (st & (1u << 31)) && !(st & (1u << 29)) && !(st & (1u << 30)), "hid: o estado do pad tem os botões e as direções do círculo (>40)");
    int16_t cx, cy;
    memcpy(&cx, n->hid_shm + 0x28 + 0x10 * pidx + 12, 2); memcpy(&cy, n->hid_shm + 0x28 + 0x10 * pidx + 14, 2);
    CHECK(cx == 100 && cy == -100, "hid: o círculo analógico guarda os valores");
    CHECK(le32(n->hid_shm + 0x28 + 0x10 * pidx + 4) == st, "hid: os botões que entraram num quadro novo");
    uint32_t tidx = le32(n->hid_shm + 0xB8);
    uint16_t tx, ty;
    memcpy(&tx, n->hid_shm + 0xC8 + 8 * tidx, 2); memcpy(&ty, n->hid_shm + 0xC8 + 8 * tidx + 2, 2);
    CHECK(tidx < 8 && tx == 10 && ty == 20 && le32(n->hid_shm + 0xC8 + 8 * tidx + 4) == 1, "hid: o toque guarda a posição e a validade");
    services_vblank(n);                                    /* mesmos botões no quadro seguinte: nada entra nem sai */
    { uint32_t p2 = le32(n->hid_shm + 0x10); CHECK(le32(n->hid_shm + 0x28 + 0x10 * p2) == st && le32(n->hid_shm + 0x28 + 0x10 * p2 + 4) == 0 && le32(n->hid_shm + 0x28 + 0x10 * p2 + 8) == 0, "hid: botões mantidos não entram de novo"); }
    n3ds_set_input(n, 0, 0, 0, false, 0, 0);
    services_vblank(n);
    pidx = le32(n->hid_shm + 0x10);
    CHECK(le32(n->hid_shm + 0x28 + 0x10 * pidx) == 0 && le32(n->hid_shm + 0x28 + 0x10 * pidx + 8) == st, "hid: soltar os botões registra os que saíram");
    tidx = le32(n->hid_shm + 0xB8);
    CHECK(le32(n->hid_shm + 0xC8 + 8 * tidx + 4) == 0, "hid: sem toque, a entrada fica inválida");
    n3ds_set_input(n, 0, 500, -500, true, 999, -5);
    services_vblank(n);
    pidx = le32(n->hid_shm + 0x10); tidx = le32(n->hid_shm + 0xB8);
    int16_t lx, ly; uint16_t ux, uy;
    memcpy(&lx, n->hid_shm + 0x28 + 0x10 * pidx + 12, 2); memcpy(&ly, n->hid_shm + 0x28 + 0x10 * pidx + 14, 2);
    memcpy(&ux, n->hid_shm + 0xC8 + 8 * tidx, 2); memcpy(&uy, n->hid_shm + 0xC8 + 8 * tidx + 2, 2);
    CHECK(lx == 156 && ly == -156 && ux == 319 && uy == 0, "hid: o círculo (±156) e o toque (320x240) são limitados");
    n3ds_set_input(n, 0, 0, 0, false, 0, 0);
  }

  /* ---- dsp::DSP: a cada quadro o pipe de áudio dispara a interrupção */
  dspev->signaled = 0;
  CHECK(n->dsp_on, "dsp: o primeiro comando do pipe 2 liga o DSP");
  memset(n->dspram + 0x50000, 0, 0x8000); memset(n->dspram + 0x70000, 0, 0x8000);
  n->dspram[0x50000 + 0x7FFE] = 4;                       /* o jogo publica a região 0 com o contador 4 */
  dsp_tick(n);
  CHECK(dspev->signaled, "dsp: o quadro de áudio dispara o evento do pipe 2");
  CHECK(n->dspram[0x70000 + 0x7FFE] == 0 && n->dspram[0x50000 + 0x7FFE] == 4, "dsp: o DSP não mexe nos contadores de quadro (quem os incrementa é o jogo)");

  test_dsp_sources(n, dspev);
  test_dsp_edges(n);

  /* ---- APT: Initialize, Enable, o parâmetro de "acordar" e a fonte compartilhada */
  KObj *apt = conn(n, "APT:U");
  uint32_t init[IPC_WORDS] = {0x00020080, 0x300, 0};
  CHECK(req(n, apt, init) == 0 && init[2] == 0x04000000, "APT:Initialize devolve dois handles");
  KObj *notif = kobj_get(n, init[3], KT_EVENT), *resume = kobj_get(n, init[4], KT_EVENT);
  CHECK(notif && resume && notif != resume && !resume->signaled, "os dois eventos existem e ainda não dispararam");
  uint32_t gl[IPC_WORDS] = {0x000E0080, 0x300, 0x1000};
  CHECK(req(n, apt, gl) == 0 && gl[3] == 0, "antes do Enable não há parâmetro (sinal 0)");
  uint32_t en[IPC_WORDS] = {0x00030040, 0};
  CHECK(req(n, apt, en) == 0 && resume->signaled, "APT:Enable dispara o evento de retomada");
  uint32_t gl2[IPC_WORDS] = {0x000E0080, 0x300, 0x1000};
  CHECK(req(n, apt, gl2) == 0 && gl2[2] == 0x101 && gl2[3] == 1 && gl2[0] == 0x000E0104, "GlanceParameter: o menu HOME mandou o sinal de acordar (1)");
  uint32_t rc[IPC_WORDS] = {0x000D0080, 0x300, 0x1000};
  CHECK(req(n, apt, rc) == 0 && rc[3] == 1 && rc[0] == 0x000D0104, "ReceiveParameter entrega o mesmo sinal");
  uint32_t rc2[IPC_WORDS] = {0x000D0080, 0x300, 0x1000};
  CHECK(req(n, apt, rc2) == 0 && rc2[3] == 0, "e o consome: da segunda vez não há nada");
  uint32_t inq[IPC_WORDS] = {0x000B0040, 0x300};
  CHECK(req(n, apt, inq) == 0 && inq[2] == 0, "InquireNotification: nenhuma notificação pendente");

  uint32_t font[IPC_WORDS] = {0x00440000};
  CHECK(req(n, apt, font) == 0 && font[2] == 0x18000000 && font[0] == 0x00440082, "GetSharedFont devolve o endereço padrão 0x18000000");
  KObj *fb = kobj_get(n, font[4], KT_SHMEM);
  CHECK(fb && fb->shm_size == 0x332000, "o bloco da fonte tem 0x332000 bytes");
  Cpu *cp = &n->thread[0].cpu;
  cp->r[0] = font[4]; cp->r[1] = 0; cp->r[2] = 1; cp->r[3] = 0x10000000;
  kernel_svc(cp, 0x1F);
  CHECK(cp->r[0] == 0 && mem_is_mapped(n, 0x18000000) && mem_is_mapped(n, 0x18331000) && !mem_is_mapped(n, 0x18332000), "MapMemoryBlock com endereço 0 usa o endereço padrão do bloco");
  { uint8_t mg[4]; CHECK(sys_read(n, 0x18000080, mg, 4) && !memcmp(mg, "CFNU", 4) && sys_rd32(n, 0x18000080 + 12) == 0xC1C8 && sys_rd32(n, 0x18000008) == 0xC1C8,
                       "a fonte mínima é um BCFNT já ligado (assinatura CFNU e tamanho)"); }
  CHECK(sys_rd32(n, 0x18000080 + 0x24) == 0x18000080 + 0x34 + 8 && sys_rd32(n, 0x18000080 + 0x34 + 28) == 0x18000080 + 0x80 && sys_rd32(n, 0x18000080 + 0x28) == 0x18000080 + 0xC080 + 8,
        "a fonte mínima já vem relocada: ponteiros absolutos para o TGLP, a folha e o CWDH");
  { uint8_t fi[0x20], tg[0x20], cm[0x18]; /* as medidas da fonte do console: os jogos põem a fonte deles em par com esta e a escala do texto sai da maior altura */
    CHECK(sys_read(n, 0x18000094, fi, 0x20) && sys_read(n, 0x180000B4, tg, 0x20) && sys_read(n, sys_rd32(n, 0x18000080 + 0x2C) - 8, cm, 0x18) && !memcmp(fi, "FINF", 4) && !memcmp(tg, "TGLP", 4) && !memcmp(cm, "CMAP", 4), "a fonte mínima tem os blocos FINF, TGLP e CMAP");
    CHECK(fi[9] == 30 && fi[0x1C] == 30 && fi[0x1D] == 25 && fi[0x1E] == 25, "a fonte mínima tem a entrelinha, a altura, a largura e o ascendente da fonte do console (%u %u %u %u)", fi[9], fi[0x1C], fi[0x1D], fi[0x1E]);
    CHECK(tg[8] == 24 && tg[9] == 30 && tg[10] == 25, "a fonte mínima tem a célula e a linha de base da fonte do console (%u %u %u)", tg[8], tg[9], tg[10]);
    unsigned nch = (unsigned)(cm[10] | cm[11] << 8) - (unsigned)(cm[8] | cm[9] << 8) + 1, cab = (unsigned)tg[16] * tg[20] * tg[22], bytes = (unsigned)(tg[12] | tg[13] << 8 | tg[14] << 16);
    CHECK(nch <= cab && tg[20] * (tg[8] + 1) <= (tg[24] | tg[25] << 8) && tg[22] * (tg[9] + 1) <= (tg[26] | tg[27] << 8) && bytes * tg[16] + 0x80 == 0xC080, "a fonte mínima tem folhas para todos os caracteres (%u de %u)", nch, cab); }
  CHECK(sys_rd32(n, 0x18000000) == 2 && sys_rd32(n, 0x18000004) == 1 && sys_rd32(n, 0x18000010) == 0, "a fonte entregue diz \"carregada\" (estado 2) e não tem dados (a fonte do console não faz parte das ROMs)");
  cp->r[0] = 0; cp->r[1] = 0; cp->r[2] = 1; cp->r[3] = 0x10000000;
  kernel_svc(cp, 0x1F);
  CHECK(cp->r[0] == 0xD8E007F7u, "MapMemoryBlock com handle inválido");

  /* ---- uma sessão de arquivo não responde como serviço de sistema */
  CHECK(conn(n, "fs:file") == NULL && conn(n, "fs:USERX") == NULL, "nomes que não são serviços não conectam");
  n3ds_free(n);
  remove(path);
}

/* ---------------------------------------------------------------- ROMs reais (só se existirem) */
static const struct { const char *dir, *rom; } GAMES[] = {
  {"X", "Pokemon X (USA).3ds"}, {"Y", "Pokemon Y (USA).3ds"}, {"OmegaRuby", "Pokemon Omega Ruby (USA).3ds"}, {"AlphaSapphire", "Pokemon Alpha Sapphire (USA).3ds"},
  {"Sun", "Pokemon Sun (USA) (En,Ja,Fr,De,Es,It,Zh,Ko).3ds"}, {"Moon", "Pokemon Moon (USA) (En,Ja,Fr,De,Es,It,Zh,Ko).3ds"},
  {"UltraSun", "Pokemon Ultra Sun (USA) (En,Ja,Fr,De,Es,It,Zh,Ko).3ds"}, {"UltraMoon", "Pokemon Ultra Moon (USA) (En,Ja,Fr,De,Es,It,Zh,Ko).3ds"},
};

static void test_real_roms(void) {
  int seen = 0;
  for (size_t i = 0; i < sizeof GAMES / sizeof *GAMES; i++) {
    char path[300], err[200];
    snprintf(path, sizeof path, "Pokemon-%s/rom/%s", GAMES[i].dir, GAMES[i].rom);
    FILE *f = fopen(path, "rb");
    if (!f) continue;
    fclose(f);
    seen++;
    N3DS *n = &g_n;
    n3ds_init(n);
    CHECK(ncch_parse(n, path, 0, 0, err, sizeof err), "%s: parse: %s", GAMES[i].dir, err);
    Ncch *x = &n->ncch;
    CHECK(x->product[0] == 'C' && x->text.addr == 0x00100000 && x->text.pages > 500 && x->stack_size >= 0x10000, "%s: ExHeader plausível (%s)", GAMES[i].dir, x->product);
    uint32_t sz = 0;
    uint8_t *code = ncch_read_code(n, &sz, err, sizeof err);
    CHECK(code && sz == (x->text.pages + x->ro.pages + x->data.pages) * PAGE_SIZE, "%s: .code descomprimido tem o tamanho dos segmentos (%u)", GAMES[i].dir, sz);
    if (code) {
      uint32_t w0;
      memcpy(&w0, code, 4);
      CHECK((w0 >> 24) == 0xEB, "%s: o código começa por um bl (%08X)", GAMES[i].dir, w0);
      /* alvos de bl devem cair em código: 60% ou mais começam como início de função ARM típico */
      uint32_t tot = 0, ok = 0;
      for (uint32_t off = 0; off + 4 <= x->text.pages * PAGE_SIZE; off += 4) {
        uint32_t w;
        memcpy(&w, code + off, 4);
        if ((w >> 24) != 0xEB) continue;
        int32_t d = (int32_t)(w << 8) >> 6;
        int64_t tgt = (int64_t)off + 8 + d;
        if (tgt < 0 || tgt + 4 > (int64_t)(x->text.pages * PAGE_SIZE)) continue;
        uint32_t t;
        memcpy(&t, code + tgt, 4);
        tot++;
        if ((t & 0xFFFF4000) == 0xE92D4000 || (t & 0xFFFFF000) == 0xE24DD000 || t == 0xE1A0C00D || (t & 0x0FFFFFF0) == 0x012FFF10 || (t & 0xFFFF0000) == 0xE59F0000 ||
            (t & 0xFFF0F000) == 0xE5900000 || (t & 0xFFFFFF00) == 0xE3500000 || (t & 0xFFF00000) == 0xE3100000 || (t & 0xFFFFF000) == 0xE92D0000) ok++;
      }
      CHECK(tot > 10000 && ok * 100 / tot >= 60, "%s: alvos de bl parecem início de função (%u de %u)", GAMES[i].dir, ok, tot);
      free(code);
    }
    uint32_t bytes = 0;
    int files = romfs_count(n, &bytes);
    CHECK(files > 500 && bytes > (1u << 30), "%s: RomFS com %d arquivos e %u bytes", GAMES[i].dir, files, bytes);
    CHECK(x->nservices >= 20, "%s: %d serviços no ExHeader", GAMES[i].dir, x->nservices);
    n3ds_free(n);
    /* e roda alguns quadros: o jogo executa o seu código de partida sem falhar */
    n3ds_init(n);
    bool ld = n3ds_load(n, path, err, sizeof err);
    CHECK(ld, "%s: carregar o processo: %s", GAMES[i].dir, err);
    if (ld) {
      for (int fr = 0; fr < 30 && !n->exited; fr++) n3ds_run_frame(n);
      CHECK(!n->warn[0], "%s: rodou 30 quadros sem falha: %s", GAMES[i].dir, n->warn);
      uint64_t instr = 0;
      for (int k = 0; k < MAX_THREADS; k++) if (n->thread[k].used) instr += n->thread[k].cpu.instr;
      CHECK(instr > 100000, "%s: executou código de verdade (%llu instruções)", GAMES[i].dir, (unsigned long long)instr);
      CHECK(n->svc_calls[0x32] > 0 && n->nsvc_hits > 0, "%s: falou com os serviços do sistema (SendSyncRequest %u vezes)", GAMES[i].dir, n->svc_calls[0x32]);
    }
    n3ds_free(n);
  }
  printf("  ROMs reais conferidas: %d de %d%s\n", seen, (int)(sizeof GAMES / sizeof *GAMES), seen ? "" : " (nenhuma em Pokemon-<Jogo>/rom/: esta parte foi pulada)");
}

/* ---------------------------------------------------------------- roteiro de jogo (script.c): passos com condição, sobre uma fonte falsa de memória e de tela */
typedef struct { int frame; } RotFake; /* quadros já rodados quando o roteiro olha */
static char rot_shot_path[8][256];
static int rot_shots;

/* a memória: 0x1000 muda de 0x00AB0001 para 0x00AB0042 no quadro 40; 0x1004 é o número do quadro */
static uint32_t rf_mem(void *u, uint32_t a) {
  const RotFake *f = u;
  if (a == 0x1000) return f->frame >= 40 ? 0x00AB0042u : 0x00AB0001u;
  if (a == 0x1004) return (uint32_t)f->frame;
  return 0;
}
static uint32_t rot_px(int x, int y, int blue) { return (uint32_t)(x & 255) | ((uint32_t)(y & 255) << 8) | ((uint32_t)blue << 16); }
/* a tela: um padrão que depende da posição, com o azul em 10 até o quadro 24, 50 do 25 ao 69 e 90 daí em diante */
static void rf_screen(void *u, uint32_t *px) {
  const RotFake *f = u;
  int blue = f->frame < 25 ? 10 : f->frame < 70 ? 50 : 90;
  for (int y = 0; y < ROT_H; y++) for (int x = 0; x < ROT_W; x++) px[y * ROT_W + x] = rot_px(x, y, blue);
}
static void rf_shot(void *u, const char *path) { (void)u; if (rot_shots < 8) snprintf(rot_shot_path[rot_shots], sizeof rot_shot_path[0], "%s", path); rot_shots++; }
static uint32_t rf_button(const char *n) { return !strcmp(n, "a") ? 1u : !strcmp(n, "b") ? 2u : !strcmp(n, "start") ? 8u : 0u; }

static void rot_write_ref(const char *path, int blue) {
  FILE *f = fopen(path, "wb");
  if (!f) return;
  fprintf(f, "P6\n%d %d\n255\n", ROT_W, ROT_H);
  for (int y = 0; y < ROT_H; y++) for (int x = 0; x < ROT_W; x++) { uint32_t p = rot_px(x, y, blue); fputc((int)(p & 255), f); fputc((int)((p >> 8) & 255), f); fputc((int)((p >> 16) & 255), f); }
  fclose(f);
}

static Script *rot_parse(const char *text) {
  char err[300];
  Script *s = script_parse(text, "build/3ds", rf_button, err, sizeof err);
  if (!s) printf("  (roteiro de teste recusado: %s)\n", err);
  return s;
}

/* roda o roteiro até acabar ou falhar; devolve o estado e deixa em f->frame o quadro do último tick */
static int rot_run(Script *s, RotFake *f, int max, RotInput *log) {
  RotSource src = {rf_mem, rf_screen, rf_shot, f};
  int st = ROT_RUNNING;
  for (f->frame = 0; f->frame < max; f->frame++) {
    RotInput in;
    st = script_tick(s, &src, &in);
    if (log) log[f->frame] = in;
    if (st != ROT_RUNNING) break;
  }
  return st;
}

static bool rot_err_has(const char *text, const char *needle) {
  char err[300] = "";
  Script *s = script_parse(text, "build/3ds", rf_button, err, sizeof err);
  if (s) { script_free(s); return false; }
  return strstr(err, needle) != NULL;
}

static void test_script(void) {
  rot_write_ref("build/3ds/rot_ref50.ppm", 50);
  rot_write_ref("build/3ds/rot_ref52.ppm", 52);
  rot_write_ref("build/3ds/rot_ref10.ppm", 10);
  RotFake f = {0};
  RotInput log[700];

  /* ---- análise do texto: cada erro diz a linha e o motivo */
  CHECK(rot_err_has("passo a\nvoa 1\n", "linha 2") && rot_err_has("passo a\nvoa 1\n", "'voa'"), "roteiro: diretiva desconhecida é recusada com a linha");
  CHECK(rot_err_has("espera quadros 5\n", "fora de um passo"), "roteiro: diretiva antes do primeiro passo é recusada");
  CHECK(rot_err_has("# só comentário\n\n", "nenhum passo"), "roteiro: roteiro sem passo é recusado");
  CHECK(rot_err_has("passo a\nlimite x\n", "limite"), "roteiro: número inválido é recusado");
  CHECK(rot_err_has("passo a\nlimite 0\n", "limite"), "roteiro: limite zero é recusado");
  CHECK(rot_err_has("passo a\naperta z\n", "botão 'z'"), "roteiro: botão desconhecido é recusado");
  CHECK(rot_err_has("passo a\nspam a 4 4\n", "menor que o período"), "roteiro: spam cujo aperto não cabe no período é recusado");
  CHECK(rot_err_has("passo a\naperta a 10\nlimite 5\n", "limite (5)"), "roteiro: limite menor que a ação é recusado");
  CHECK(rot_err_has("passo a\ntoca 320 0\n", "319,239"), "roteiro: toque fora da tela é recusado");
  CHECK(rot_err_has("passo a\nespera mem 0x10 ~~ 1\n", "operador"), "roteiro: operador de memória desconhecido é recusado");
  CHECK(rot_err_has("passo a\nespera tela rot_ref50.ppm 390 0 20 10 0\n", "fora da tela"), "roteiro: recorte que sai da tela é recusado");
  CHECK(rot_err_has("passo a\nespera tela nao_existe.ppm 0 0 10 10 0\n", "referência"), "roteiro: referência inexistente é recusada");
  {
    FILE *w = fopen("build/3ds/rot_pequeno.ppm", "wb");
    if (w) { fputs("P6\n4 4\n255\n", w); for (int i = 0; i < 48; i++) fputc(0, w); fclose(w); }
    CHECK(rot_err_has("passo a\nespera tela rot_pequeno.ppm 0 0 2 2 0\n", "400x480"), "roteiro: referência que não é um --shot de 400x480 é recusada");
  }

  {
    Script *b1 = rot_parse("passo a\nespera tela rot_ref50.ppm 380 470 20 10 0\n"); /* o recorte pode encostar na borda (x + largura = 400, y + altura = 480) */
    CHECK(b1 != NULL, "roteiro: um recorte que termina exatamente na borda da tela é aceito");
    script_free(b1);
  }

  /* ---- quadros e ordem dos passos */
  {
    Script *s = rot_parse("passo p1\nespera quadros 5\npasso p2\nespera quadros 3\n");
    int st = s ? rot_run(s, &f, 100, NULL) : -1;
    CHECK(st == ROT_DONE && script_steps_done(s) == 2 && script_steps_total(s) == 2, "roteiro: dois passos por quadros terminam");
    CHECK(script_step_frames(s, 0) == 5 && script_step_frames(s, 1) == 3 && script_step_frames(s, 2) == -1, "roteiro: cada passo leva os quadros pedidos (%d e %d)", s ? script_step_frames(s, 0) : -1, s ? script_step_frames(s, 1) : -1);
    CHECK(f.frame == 8, "roteiro: o segundo passo começa no quadro em que o primeiro acaba (terminou no quadro %d)", f.frame);
    script_free(s);
  }
  {
    Script *s = rot_parse("passo vazio\npasso b\nespera quadros 2\n");
    int st1 = ROT_RUNNING;
    if (s) { RotSource src = {rf_mem, rf_screen, rf_shot, &f}; RotInput in; f.frame = 0; st1 = script_tick(s, &src, &in); }
    CHECK(st1 == ROT_RUNNING && script_steps_done(s) == 1 && script_step_frames(s, 0) == 0, "roteiro: passo sem condição nem ação termina na hora e o seguinte já começa");
    script_free(s);
  }

  /* ---- memória do jogo: cada operador */
  {
    struct { const char *line; int expect; const char *what; } m[] = {
      {"espera mem 0x1000 == 0x00AB0042", 40, "=="},
      {"espera mem 0x1000 == 0x42 0xFF", 40, "== com máscara"},
      {"espera mem 0x1000 != 0x00AB0001", 40, "!="},
      {"espera mem 0x1000 >= 0x00AB0042", 40, ">="},
      {"espera mem 0x1000 <= 0x00AB0001", 0, "<= (já vale no quadro 0)"},
      {"espera mem 0x1000 & 0x40", 40, "& (todos os bits ligados)"},
      {"espera mem 0x1004 >= 12", 12, ">= no contador de quadros"},
      {"espera nao mem 0x1000 == 0x00AB0001", 40, "nao"},
    };
    for (size_t i = 0; i < sizeof m / sizeof m[0]; i++) {
      char text[200];
      snprintf(text, sizeof text, "passo m\n%s\n", m[i].line);
      Script *s = rot_parse(text);
      int st = s ? rot_run(s, &f, 100, NULL) : -1;
      CHECK(st == ROT_DONE && script_step_frames(s, 0) == m[i].expect, "roteiro: memória %s termina no quadro %d (veio %d, estado %d)", m[i].what, m[i].expect, s ? script_step_frames(s, 0) : -1, st);
      script_free(s);
    }
    Script *s = rot_parse("passo m\nlimite 100\nespera mem 0x1000 & 0x03\n"); /* 0x42 & 3 = 2 e 0x01 & 3 = 1: nunca os dois bits */
    CHECK(s && rot_run(s, &f, 300, NULL) == ROT_FAILED, "roteiro: '&' exige todos os bits de VALOR, não só um");
    script_free(s);
  }

  /* ---- recorte da tela contra um --shot de referência */
  {
    Script *s = rot_parse("passo t\nespera tela rot_ref50.ppm 100 300 50 40 0\n");
    int st = s ? rot_run(s, &f, 200, NULL) : -1;
    CHECK(st == ROT_DONE && script_step_frames(s, 0) == 25, "roteiro: o recorte exato vale a partir do quadro em que a tela vira o padrão da referência (quadro %d)", s ? script_step_frames(s, 0) : -1);
    script_free(s);
    s = rot_parse("passo t\nespera nao tela rot_ref50.ppm 100 300 50 40 0\n");
    CHECK(s && rot_run(s, &f, 200, NULL) == ROT_DONE && script_step_frames(s, 0) == 0, "roteiro: 'nao tela' vale enquanto a tela é outra");
    script_free(s);
    s = rot_parse("passo t\nlimite 60\nespera tela rot_ref52.ppm 100 300 50 40 0.6\n"); /* diferença média 2/3 = 0,67 por canal */
    int st2 = s ? rot_run(s, &f, 200, NULL) : -1;
    CHECK(st2 == ROT_FAILED && strstr(script_fail_message(s), "diferença média 0.7") != NULL, "roteiro: tolerância 0,6 recusa uma diferença de 0,67 e a falha diz o valor (%s)", s ? script_fail_message(s) : "");
    script_free(s);
    s = rot_parse("passo t\nlimite 60\nespera tela rot_ref52.ppm 100 300 50 40 0.7\n");
    CHECK(s && rot_run(s, &f, 200, NULL) == ROT_DONE && script_step_frames(s, 0) == 25, "roteiro: tolerância 0,7 aceita a diferença de 0,67");
    script_free(s);
    s = rot_parse("passo t\nlimite 30\nespera tela rot_ref10.ppm 100 300 50 40 0\n"); /* a tela é o padrão da referência só até o quadro 24, e o passo já começa nele */
    CHECK(s && rot_run(s, &f, 200, NULL) == ROT_DONE && script_step_frames(s, 0) == 0, "roteiro: o recorte confere o quadro atual, não o do início do passo");
    script_free(s);
  }

  /* ---- tela parada e tela que mudou */
  {
    Script *s = rot_parse("passo a\nespera quadros 20\npasso b\nespera parada 10\n"); /* o passo b começa no quadro 20; a tela muda no 25 e zera a contagem */
    int st = s ? rot_run(s, &f, 200, NULL) : -1;
    CHECK(st == ROT_DONE && script_step_frames(s, 1) == 15, "roteiro: a tela que muda zera a contagem de parada (levou %d quadros, esperado 15)", s ? script_step_frames(s, 1) : -1);
    script_free(s);
    s = rot_parse("passo a\nespera quadros 10\npasso b\nespera mudou\n");
    st = s ? rot_run(s, &f, 200, NULL) : -1;
    CHECK(st == ROT_DONE && script_step_frames(s, 1) == 15, "roteiro: 'mudou' vale quando a tela difere da do início do passo (levou %d quadros, esperado 15)", s ? script_step_frames(s, 1) : -1);
    script_free(s);
    s = rot_parse("passo a\nlimite 12\nespera mudou\n"); /* a tela só muda no quadro 25 */
    CHECK(s && rot_run(s, &f, 200, NULL) == ROT_FAILED, "roteiro: 'mudou' não vale com a tela igual");
    script_free(s);
    s = rot_parse("passo a\nespera mudou\npasso b\nespera mudou\n"); /* a tela muda no quadro 25 e no 70: o passo b não herda o 'mudou' do a */
    st = s ? rot_run(s, &f, 200, NULL) : -1;
    CHECK(st == ROT_DONE && script_step_frames(s, 0) == 25 && script_step_frames(s, 1) == 45, "roteiro: cada passo compara com a tela do seu próprio início (%d e %d quadros, esperado 25 e 45)", s ? script_step_frames(s, 0) : -1, s ? script_step_frames(s, 1) : -1);
    script_free(s);
  }

  /* ---- entrada: aperta, toca e spam */
  {
    Script *s = rot_parse("passo a\naperta a 3\nespera quadros 5\n");
    int st = s ? rot_run(s, &f, 100, log) : -1;
    CHECK(st == ROT_DONE && log[0].keys == 1 && log[1].keys == 1 && log[2].keys == 1 && log[3].keys == 0 && log[4].keys == 0, "roteiro: 'aperta a 3' segura o botão por 3 quadros e solta");
    script_free(s);
    s = rot_parse("passo a\naperta start 4\n");
    st = s ? rot_run(s, &f, 100, log) : -1;
    CHECK(st == ROT_DONE && script_step_frames(s, 0) == 4 && log[3].keys == 8, "roteiro: passo só com ação termina quando a ação acaba (%d quadros)", s ? script_step_frames(s, 0) : -1);
    script_free(s);
    s = rot_parse("passo a\naperta b\nespera quadros 10\n");
    st = s ? rot_run(s, &f, 100, log) : -1;
    CHECK(st == ROT_DONE && log[5].keys == 2 && log[6].keys == 0, "roteiro: o aperto padrão dura 6 quadros");
    script_free(s);
    s = rot_parse("passo a\nspam b 4 2\nespera quadros 10\n");
    st = s ? rot_run(s, &f, 100, log) : -1;
    const uint32_t want[10] = {2, 2, 0, 0, 2, 2, 0, 0, 2, 2};
    bool same = st == ROT_DONE;
    for (int i = 0; i < 10; i++) if (log[i].keys != want[i]) same = false;
    CHECK(same, "roteiro: 'spam b 4 2' aperta 2 quadros a cada 4");
    script_free(s);
    s = rot_parse("passo a\ntoca 10 20 3\nespera quadros 6\n");
    st = s ? rot_run(s, &f, 100, log) : -1;
    CHECK(st == ROT_DONE && log[0].touch && log[0].x == 10 && log[0].y == 20 && log[2].touch && !log[3].touch, "roteiro: 'toca 10 20 3' toca nas coordenadas por 3 quadros");
    script_free(s);
    s = rot_parse("passo a\nspam a 8\nespera mem 0x1000 == 0x00AB0042\npasso b\nespera quadros 5\n"); /* aperta 6 quadros a cada 8 (o padrão) enquanto espera; o passo b não aperta nada */
    st = s ? rot_run(s, &f, 100, log) : -1;
    CHECK(st == ROT_DONE && log[32].keys == 1 && log[37].keys == 1 && log[38].keys == 0 && log[39].keys == 0, "roteiro: o spam segue até a condição valer (6 quadros apertados a cada 8)");
    CHECK(log[40].keys == 0 && log[44].keys == 0, "roteiro: o spam do passo anterior não vaza para o seguinte");
    script_free(s);
  }

  /* ---- limite, mensagem de falha, captura e várias condições */
  {
    Script *lim = rot_parse("passo a\naperta a 4\nlimite 4\n");
    CHECK(lim && rot_run(lim, &f, 100, NULL) == ROT_DONE && script_step_frames(lim, 0) == 4, "roteiro: limite igual ao tempo da ação é aceito");
    script_free(lim);
    Script *s = rot_parse("passo a\nlimite 7\nespera mem 0x1004 == 0xFFFFFFFF\n");
    int st = s ? rot_run(s, &f, 100, NULL) : -1;
    CHECK(st == ROT_FAILED && f.frame == 7 && script_steps_done(s) == 0, "roteiro: o passo falha ao completar o limite (quadro %d)", f.frame);
    CHECK(strstr(script_fail_message(s), "limite de 7 quadros") && strstr(script_fail_message(s), "mem 0x1004 == 0xFFFFFFFF") && strstr(script_fail_message(s), "atual 0x7"), "roteiro: a falha diz o passo, o limite, a condição e o valor lido (%s)", script_fail_message(s));
    RotSource src = {rf_mem, rf_screen, rf_shot, &f};
    RotInput in;
    CHECK(script_tick(s, &src, &in) == ROT_FAILED, "roteiro: depois de falhar o roteiro continua falhado");
    script_free(s);
    s = rot_parse("passo a\nlimite 40\nespera mem 0x1004 == 40\n"); /* a condição vale exatamente no quadro do limite */
    CHECK(s && rot_run(s, &f, 100, NULL) == ROT_DONE, "roteiro: condição que vale no quadro do limite passa");
    script_free(s);
    s = rot_parse("passo a\nlimite 39\nespera mem 0x1004 == 40\n");
    CHECK(s && rot_run(s, &f, 100, NULL) == ROT_FAILED, "roteiro: condição que só valeria depois do limite falha");
    script_free(s);
    s = rot_parse("passo a\nespera mem 0x1004 == 0xFFFFFFF0\n");
    st = s ? rot_run(s, &f, 2000, NULL) : -1;
    CHECK(st == ROT_FAILED && f.frame == ROT_DEFAULT_LIMIT, "roteiro: sem 'limite' o passo falha em %d quadros (falhou no %d)", ROT_DEFAULT_LIMIT, f.frame);
    script_free(s);
    rot_shots = 0;
    s = rot_parse("passo a\nespera quadros 3\ncaptura a.ppm\npasso c\nespera quadros 1\ncaptura /abs/c.ppm\npasso b\nlimite 5\nespera mem 0x1004 == 0xFFFFFFFF\ncaptura b.ppm\n");
    st = s ? rot_run(s, &f, 100, NULL) : -1;
    CHECK(st == ROT_FAILED && rot_shots == 2 && !strcmp(rot_shot_path[0], "build/3ds/a.ppm") && !strcmp(rot_shot_path[1], "/abs/c.ppm"),
          "roteiro: a captura sai quando o passo termina (relativa à pasta do roteiro, ou absoluta) e não sai quando ele falha (%d capturas: %s, %s)", rot_shots, rot_shot_path[0], rot_shot_path[1]);
    script_free(s);
    s = rot_parse("passo a\nespera mem 0x1000 == 0x00AB0042\nespera tela rot_ref50.ppm 100 300 50 40 0\n"); /* memória no 40, tela boa de 25 a 69 */
    CHECK(s && rot_run(s, &f, 200, NULL) == ROT_DONE && script_step_frames(s, 0) == 40, "roteiro: duas condições valem juntas no quadro em que a segunda chega");
    script_free(s);
    s = rot_parse("passo a\nlimite 90\nespera mem 0x1000 == 0x00AB0042\nespera tela rot_ref10.ppm 100 300 50 40 0\n"); /* a tela de referência só vale até o 24 */
    CHECK(s && rot_run(s, &f, 200, NULL) == ROT_FAILED, "roteiro: com duas condições, as duas têm de valer ao mesmo tempo");
    script_free(s);
  }

  /* ---- carregar de arquivo (a referência é relativa à pasta do roteiro) e o relatório */
  {
    FILE *w = fopen("build/3ds/rot_teste.txt", "wb");
    if (w) { fputs("# roteiro de teste\npasso um\n  espera tela rot_ref50.ppm 0 0 40 40 0\npasso dois\n  limite 3\n  espera quadros 99\n", w); fclose(w); }
    char err[300];
    Script *s = script_load("build/3ds/rot_teste.txt", rf_button, err, sizeof err);
    CHECK(s != NULL, "roteiro: carrega o arquivo com a referência relativa à pasta dele (%s)", s ? "" : err);
    int st = s ? rot_run(s, &f, 200, NULL) : -1;
    CHECK(st == ROT_FAILED && script_steps_done(s) == 1 && script_step_frames(s, 0) == 25, "roteiro: o arquivo roda: passo um em 25 quadros, passo dois falha");
    FILE *rep = fopen("build/3ds/rot_relatorio.txt", "w+");
    char buf[600] = "";
    if (rep && s) { script_report(s, rep); fseek(rep, 0, SEEK_SET); size_t k = fread(buf, 1, sizeof buf - 1, rep); buf[k] = 0; }
    if (rep) fclose(rep);
    CHECK(strstr(buf, "roteiro: 1 de 2 passos") && strstr(buf, "ok      01 um") && strstr(buf, "FALHOU  02 dois"), "roteiro: o relatório conta os passos, lista os feitos e mostra a falha");
    script_free(s);
    CHECK(script_load("build/3ds/nao_existe.txt", rf_button, err, sizeof err) == NULL && strstr(err, "roteiro"), "roteiro: arquivo que não existe é recusado");
  }
}

/* ---------------------------------------------------------------- fuzz: entrada não confiável (listas de comandos da GPU, shaders), determinístico */
static uint64_t fz_s = 0x9E3779B97F4A7C15ull;
static uint32_t fz_rand(void) { fz_s ^= fz_s << 13; fz_s ^= fz_s >> 7; fz_s ^= fz_s << 17; return (uint32_t)(fz_s >> 16); }

/* o valor original na maior parte das vezes; no resto, um valor de canto (nada, tudo, um bit, NaN e infinito em ponto flutuante de 24 e de 32 bits) */
static uint32_t fz_val(uint32_t base) {
  switch (fz_rand() % 16) {
  case 0: return fz_rand();
  case 1: return base ^ (1u << (fz_rand() % 32));
  case 2: return 0;
  case 3: return 0xFFFFFFFFu;
  case 4: return 0x7FC00000u;           /* NaN de 32 bits */
  case 5: return 0x7F800000u;           /* infinito de 32 bits */
  case 6: return 0x80000000u;
  case 7: return 0x007F8001u;           /* NaN de 24 bits (expoente cheio, mantissa não nula) */
  case 8: return 0x007F0000u;           /* infinito de 24 bits */
  case 9: return fz_rand() & 0xFFFFu;
  default: return base;
  }
}

/* O shader de 8 vértices por vez (pica_sh8.inc, nas versões básica e AVX2) contra o de um vértice (pica_sh.c): programas aleatórios com todas as instruções, desvios, laços, chamadas e endereçamento
 * relativo, e entradas com zeros, infinitos e NaN. Cada componente de cada saída tem de ser igual bit a bit (ou NaN nos dois). O grupo só pode desistir se o programa tem um desvio que depende do vértice. */
static uint64_t s8_s;
static uint32_t s8_r(void) { s8_s ^= s8_s << 13; s8_s ^= s8_s >> 7; s8_s ^= s8_s << 17; return (uint32_t)(s8_s >> 20); }
static float s8_val(void) {
  static const float E[14] = {0.0f, -0.0f, 1.0f, -1.0f, INFINITY, -INFINITY, NAN, 0.5f, 2.0f, 127.0f, -128.0f, 200.0f, 1e-20f, 3e18f};
  uint32_t k = s8_r() % 8;
  return k == 0 ? E[s8_r() % 14] : k < 4 ? (float)((int)(s8_r() % 41) - 20) : (float)((int)(s8_r() & 0xFFFF) - 32768) / 777.0f;
}
/* Recursos da GPU que os quadrados simples não exercitam: níveis de detalhe, cubo, projeção, sombra (leitura e escrita), textura procedural, mapa de normais, sombra na luz, profundidade W e o
 * plano de corte do jogo. O valor esperado sai da definição de cada recurso (o cubo é o do OpenGL), não do motor. */
static int gx_mort(int x, int y) { int m = 0; for (int b = 0; b < 3; b++) m |= ((x >> b) & 1) << (2 * b) | ((y >> b) & 1) << (2 * b + 1); return m; }
static void gx_tex(PxCfg *c, const uint8_t *d, size_t len, int w, int h, uint32_t par) {
  static const int Z[4] = {0, 0, 0, 0};
  px_base(c, Z, Z);
  c->st[0][0] = 0x00030003; /* a textura 0 */
  c->texdata = d; c->texlen = len; c->texw = (uint32_t)w; c->texh = (uint32_t)h; c->texparam = par;
}
/* o caminho dos vértices até o rasterizador: a máscara das saídas do shader, o alinhamento dos atributos no buffer, os atributos fixos, o espelho das unidades de shader e os modos do shader de geometria */
static void test_pica_vertices(N3DS *n) {
  #define MOV(d, s) (0x13u << 26 | (uint32_t)(d) << 21 | (uint32_t)(s) << 12)
  #define FIM (0x22u << 26)
  static const int COR[4] = {255, 0, 204, 255}, FUNDO[4] = {0, 0, 0, 0};
  PxCfg c;
  uint8_t px[4], all[256];
  uint32_t ex[64][2];
  Pica *g = n->gpu;
  #define EX(r, v) do { ex[c.nex][0] = (r); ex[c.nex++][1] = (v); } while (0)
  #define BASE() do { px_base(&c, COR, FUNDO); c.ex = (const uint32_t (*)[2])ex; } while (0)
  #define COR_OK (px[3] == 255 && px[2] == 0 && px[1] == 204 && px[0] == 255)
  /* a cor sai em o3 e a máscara liga o0 e o3: a segunda ligada é o atributo 1. Com um desvio que separa os vértices o shader roda de um em um, e o resultado é o mesmo */
  for (int ramo = 0; ramo < 2; ramo++) {
    BASE();
    EX(0x2BD, 9); EX(0x2CB, 0); EX(0x2CC, MOV(0, 0)); EX(0x2CC, MOV(3, 1));
    if (ramo) { EX(0x2CC, 0x2Eu << 26 | 2u << 24 | 2u << 21 | 7u << 7); EX(0x2CC, 0x28u << 26 | 2u << 22 | 1u << 25 | 5u << 10); EX(0x2CC, MOV(3, 1)); }
    EX(0x2CC, FIM);
    EX(0x4F, 2);
    px_run(n, &c, px);
    CHECK(COR_OK, "pica: as saídas ligadas na máscara saem do shader uma atrás da outra%s (%u %u %u %u)", ramo ? ", também de um vértice em um" : "", px[3], px[2], px[1], px[0]);
  }
  { /* o mesmo no vértice imediato: os atributos vêm pelo índice 15 */
    BASE();
    static const float V[3][2][4] = {{{-1, -1, 0, 1}, {1, 0, 1, 1}}, {{3, -1, 0, 1}, {1, 0, 1, 1}}, {{-1, 3, 0, 1}, {1, 0, 1, 1}}};
    EX(0x2BD, 9); EX(0x2CB, 0); EX(0x2CC, MOV(0, 0)); EX(0x2CC, MOV(3, 1)); EX(0x2CC, FIM); EX(0x4F, 2); EX(0x242, 1); EX(0x25F, 1); EX(0x232, 15);
    for (int i = 0; i < 3; i++) for (int a = 0; a < 2; a++) {
      uint32_t q[4];
      for (int k = 0; k < 4; k++) { uint32_t b; memcpy(&b, &V[i][a][k], 4); q[k] = b ? (b >> 31 << 23) | (((b >> 23 & 0xFF) - 64) << 16) | (b >> 7 & 0xFFFF) : 0; }
      EX(0x233, q[3] << 8 | q[2] >> 16); EX(0x234, q[2] << 16 | q[1] >> 8); EX(0x235, q[1] << 24 | q[0]);
    }
    c.nv = 1; c.vtx = (const float[12]){0}; /* o desenho do fim tem um vértice só */
    px_run(n, &c, px);
    CHECK(px[3] == 255 && px[2] == 0 && px[1] == 255 && px[0] == 255, "pica: a máscara de saída vale também no vértice imediato (%u %u %u %u)", px[3], px[2], px[1], px[0]);
  }
  /* o buffer: a posição (16 bytes), um byte e a cor, em inteiros de 16 bits ou em floats, com ou sem enchimento */
  static const struct { const char *nome; uint32_t fmt, comp, cnt; int at; bool sh; } AL[] = {
    {"16 bits depois de um byte começam no múltiplo de 2", 0x1EF, 0x120, 3, 18, true}, {"um float depois de um byte começa no múltiplo de 4", 0x1FF, 0x120, 3, 20, false},
    {"o enchimento de 4 bytes parte do múltiplo de 4", 0x1EF, 0x1C20, 4, 24, true}, {"e o de 8 também", 0x1FF, 0x1D20, 4, 28, false}, {"um atributo já alinhado não anda", 0x1EF, 0x210, 3, 16, true},
  };
  static const float P[6][2] = {{-1, -1}, {1, -1}, {-1, 1}, {-1, 1}, {1, -1}, {1, 1}};
  for (size_t k = 0; k < sizeof AL / sizeof *AL; k++) {
    static float v[6][12];
    memset(v, 0x7F, sizeof v);
    for (int i = 0; i < 6; i++) {
      const float p[4] = {P[i][0], P[i][1], 0, 1}, cf[4] = {1, 0, 1, 1};
      const int16_t cs[4] = {1, 0, 1, 1};
      memcpy(v[i], p, 16);
      memcpy((uint8_t *)v[i] + AL[k].at, AL[k].sh ? (const void *)cs : (const void *)cf, AL[k].sh ? 8 : 16);
    }
    BASE();
    EX(0x2BD, 0); EX(0x201, AL[k].fmt); EX(0x204, AL[k].comp); EX(0x205, AL[k].cnt << 28 | 48u << 16);
    c.vtx = v[0]; c.nv = 6;
    px_run(n, &c, px);
    CHECK(px[3] == 255 && px[2] == 0 && px[1] == 255 && px[0] == 255, "pica: atributos no buffer: %s (%u %u %u %u)", AL[k].nome, px[3], px[2], px[1], px[0]);
  }
  /* um atributo marcado como fixo ignora o que houver para ele no buffer */
  BASE();
  EX(0x202, 2u << 28 | 1u << 17); EX(0x232, 1); EX(0x233, 0x3F0000u << 8); EX(0x234, 0x3F00u); EX(0x235, 0);
  px_run(n, &c, px);
  CHECK(px[3] == 0 && px[2] == 255 && px[1] == 0 && px[0] == 255, "pica: o atributo fixo ganha do buffer (%u %u %u %u)", px[3], px[2], px[1], px[0]);
  /* sem shader de geometria, o que se escreve nas unidades de vértices vai também para a quarta unidade */
  for (int k = 0; k < 3; k++) {
    BASE();
    ShUnit *u = &g->gs;
    u->code[7] = u->desc[5] = u->ints[1] = u->bools = 0; u->fconst[9][2] = u->fconst[10][0] = 0; g->regs[0x28D] = 0;
    EX(0x244, k == 1); EX(0x229, k == 2 ? 2 : 0);
    EX(0x2BD, 0x35); EX(0x2B0, 0x1234); EX(0x2B2, 0x00030201); EX(0x2CB, 7); EX(0x2CC, FIM | 3); EX(0x2D5, 5); EX(0x2D7, 0x36E);
    EX(0x2C0, 0x80000009); for (int i = 0; i < 4; i++) EX(0x2C1, 0x40400000);
    EX(0x2C0, 10); EX(0x2C1, 0x3F000000); EX(0x2C2, 0); EX(0x2C3, 0x3F0000);
    EX(0x2CB, 0); EX(0x2D5, 0); EX(0x229, 0); EX(0x244, 1); EX(0x2BD, 0);
    px_run(n, &c, px);
    bool tudo = u->code[7] == (FIM | 3) && u->desc[5] == 0x36E && u->ints[1] == 0x00030201 && u->bools == 0x1234 && u->fconst[9][2] == 3 && u->fconst[10][0] == 1 && g->regs[0x28D] == 0x35;
    bool nada = !u->code[7] && !u->desc[5] && !u->ints[1] && !u->bools && u->fconst[9][2] == 0 && u->fconst[10][0] == 0 && !g->regs[0x28D];
    CHECK(k ? nada : tudo, "pica: a escrita nas unidades de vértices %s", k == 0 ? "vale também para a quarta, quando não há shader de geometria" : k == 1 ? "não passa para a quarta quando ela tem configuração própria" : "não passa para a que roda o shader de geometria");
    CHECK(g->vs.code[7] == (FIM | 3) && g->vs.fconst[9][2] == 3 && g->vs.fconst[10][0] == 1, "pica: e chega sempre às de vértices (%d)", k);
  }
  /* os modos do shader de geometria. O programa monta um triângulo com as posições dos registradores PG[k] e as cores de CG[k]; os seis vértices do quadrado dão dois */
  static const struct { const char *nome; uint32_t cfg, in, nv, main; int pos[3], cor[3], idx; bool so1, om; int cheios; } GS[] = {
    {"modo ponto: três vértices enchem os registradores de entrada", 0, 5, 1, 0, {0, 2, 4}, {1, 3, 5}, 0, false, false, 64},
    {"modo ponto, com a cor em outra saída ligada na máscara", 0, 5, 1, 0, {0, 2, 4}, {1, 3, 5}, 0, false, true, 64},
    {"o booleano 15 separa a primeira execução das outras", 0, 5, 1, 0, {0, 2, 4}, {1, 3, 5}, 0, true, false, 0},
    {"primitiva fixa: três vértices nos uniformes a partir de c10", 2 | 2 << 8 | 1 << 12 | 10 << 16, 0, 1, 0, {0x2A, 0x2C, 0x2E}, {0x2B, 0x2D, 0x2F}, 0, false, false, 64},
    {"primitiva variável: o número de vértices no índice, e só o primeiro com todos os atributos", 1, 0, 1, 0, {0x21, 0x23, 0x24}, {0x22, 0x22, 0x22}, 1, false, false, 64},
    {"primitiva variável com dois vértices principais", 1, 0, 1, 1, {0x21, 0x23, 0x25}, {0x22, 0x24, 0x24}, 1, false, false, 64},
    {"primitiva variável sem índices: nada é desenhado", 1, 0, 1, 0, {0x21, 0x23, 0x24}, {0x22, 0x22, 0x22}, 0, false, false, 0},
    {"primitiva variável com zero vértices: o desenho acaba ali", 1, 0, 1, 0, {0x21, 0x23, 0x24}, {0x22, 0x22, 0x22}, 2, false, false, 0},
  };
  int um = 0;
  for (size_t k = 0; k < sizeof GS / sizeof *GS; k++) {
    static const uint8_t IDXS[2][8] = {{3, 0, 1, 2, 3, 3, 4, 5}, {0, 5, 3, 0, 1, 2, 0, 0}};
    const uint8_t *IDX = IDXS[GS[k].idx == 2];
    BASE();
    EX(0x229, 2); EX(0x244, 1); EX(0x252, GS[k].cfg); EX(0x254, GS[k].main); EX(0x24A, GS[k].nv); EX(0x289, 0x08000000u | GS[k].in); EX(0x28B, 0x76543210); EX(0x28C, 0xFEDCBA98); EX(0x28A, 0); EX(0x280, 0x7FFF);
    EX(0x28D, GS[k].om ? 9 : 3); EX(0x4F, 2);
    EX(0x29B, 0);
    if (GS[k].so1) EX(0x29C, 0x2Du << 26 | 15u << 22 | 13u << 10); /* JMPU b15: a segunda execução vai direto para o fim */
    for (uint32_t i = 0; i < 3; i++) { EX(0x29C, 0x2Bu << 26 | i << 24 | (i == 2 ? 1u << 23 : 0)); EX(0x29C, MOV(0, GS[k].pos[i])); EX(0x29C, MOV(GS[k].om ? 3 : 1, GS[k].cor[i])); if (i < 2) EX(0x29C, 0x2Au << 26); }
    EX(0x29C, 0x2Au << 26); EX(0x29C, FIM); EX(0x29C, FIM);
    EX(0x2A5, 0); EX(0x2A6, 0x36F);
    if (GS[k].idx) { c.idx = IDX; c.nidx = 8; }
    c.all = all;
    px_run(n, &c, px);
    int cheios = 0;
    for (int i = 0; i < 64; i++) cheios += all[4 * i + 3] == 255 && all[4 * i + 2] == 0 && all[4 * i + 1] == 204 && all[4 * i] == 255;
    if (GS[k].so1) { um = cheios; CHECK(cheios >= 28 && cheios <= 36, "pica: geometria: %s (%d pixels)", GS[k].nome, cheios); }
    else CHECK(cheios == GS[k].cheios, "pica: geometria: %s (%d pixels, esperado %d)", GS[k].nome, cheios, GS[k].cheios);
    if (GS[k].cheios) CHECK(g->gs.bools == 0xFFFF, "pica: geometria: o booleano 15 fica ligado depois da execução");
    if (GS[k].idx == 1) CHECK(g->gs.fconst[0][0] == 3 && g->gs.fconst[0][3] == 3, "pica: geometria: o número de vértices da primitiva fica em c0");
  }
  CHECK(um > 0, "pica: geometria: a primeira execução desenhou");
  /* o estado da GPU é um só: volta ao que os outros testes esperam */
  BASE();
  EX(0x229, 0); EX(0x244, 0); EX(0x24A, 0); EX(0x252, 0); EX(0x254, 0); EX(0x289, 0); EX(0x28D, 0); EX(0x2BD, 0);
  px_run(n, &c, px);
  CHECK(COR_OK, "pica: sem o shader de geometria o quadrado sai como antes");
  #undef COR_OK
  #undef BASE
  #undef EX
  #undef FIM
  #undef MOV
}

static void test_gpu_recursos(N3DS *n) {
  static uint8_t tx[8192];
  uint8_t px[4], all[256];
  PxCfg c;
  /* --- níveis de detalhe: 32x16, nível 0 = 40, nível 1 = 120 --- */
  memset(tx, 40, 32 * 16 * 4); memset(tx + 32 * 16 * 4, 120, 16 * 8 * 4);
  static const struct { const char *nome; int w, h, bias, lmin, lmax; float esc; uint32_t mip; int quer, tol; } L[] = {
    {"2 texels por pixel: o nível 1", 16, 16, 0, 0, 1, 1, 1, 120, 1},
    {"sem níveis no registrador: o 0", 16, 16, 0, 0, 0, 1, 1, 40, 0},
    {"o bias de -0,5 mistura os dois níveis ao meio", 16, 16, -128, 0, 1, 1, 1, 80, 1},
    {"o bias de -0,25 dá três quartos do nível 1", 16, 16, -64, 0, 1, 1, 1, 100, 1},
    {"sem mistura entre níveis, 0,7 arredonda para o 1", 16, 16, -77, 0, 1, 1, 0, 120, 0},
    {"sem mistura entre níveis, 0,3 arredonda para o 0", 16, 16, -179, 0, 1, 1, 0, 40, 0},
    {"o nível mínimo vale mesmo ampliando", 16, 16, 0, 1, 1, 0.25f, 1, 120, 0},
    {"ampliando, o nível 0", 16, 16, 0, 0, 1, 0.25f, 1, 40, 0},
    {"o bias de +1 compensa a ampliação de 2 vezes", 16, 16, 256, 0, 1, 0.25f, 1, 40, 1},
    {"o bias de +3 passa da ampliação", 16, 16, 768, 0, 1, 0.5f, 1, 120, 0},
    {"4 texels por pixel em x e 2 em y: vale o maior (2 - 1,5 = 0,5)", 32, 16, -384, 0, 1, 1, 1, 80, 1},
    {"2 em x e 4 em y: vale o maior", 16, 32, -384, 0, 1, 1, 1, 80, 1},
    {"entre os níveis 0 e 1 com o mínimo em 1, o nível 1", 32, 32, -384, 1, 2, 1, 1, 120, 0},
    {"4 texels por pixel: o nível 2, depois dos outros dois na memória", 32, 32, 0, 0, 2, 1, 1, 220, 0},
  };
  for (size_t i = 0; i < sizeof L / sizeof *L; i++) {
    int n0 = L[i].w * L[i].h * 4;
    memset(tx, 40, (size_t)n0); memset(tx + n0, 120, (size_t)n0 / 4); memset(tx + n0 * 5 / 4, 220, (size_t)n0 / 16);
    gx_tex(&c, tx, (size_t)n0 * 21 / 16, L[i].w, L[i].h, 6u | L[i].mip << 24 | 2u << 8 | 2u << 12);
    c.tcmap = true; c.tcscale = L[i].esc;
    const uint32_t ex[1][2] = {{0x84, ((uint32_t)L[i].bias & 0x1FFF) | (uint32_t)L[i].lmax << 16 | (uint32_t)L[i].lmin << 24}};
    c.ex = ex; c.nex = 1;
    px_run(n, &c, px);
    CHECK(abs(px[3] - L[i].quer) <= L[i].tol, "pica: nível de detalhe: %s (%u, esperado %d)", L[i].nome, px[3], L[i].quer);
  }
  { /* reduzindo vale o filtro de redução e ampliando o de ampliação: xadrez de 0 e 200 com o ponto a meio caminho entre dois texels */
    for (int i = 0; i < 16 * 16; i++) memset(tx + 4 * i, (i & 1) ? 200 : 0, 4); /* colunas alternadas */
    for (int k = 0; k < 4; k++) {
      bool reduz = k & 1, liso = k >> 1;
      gx_tex(&c, tx, 1024, 16, 16, (reduz == liso ? 4u : 2u) | 2u << 8 | 2u << 12); /* só um dos dois filtros é o liso */
      c.tcmap = true; c.tcscale = reduz ? 1.5f : 0.25f; c.tcoff = 1.0f / 64;
      static const uint32_t ex[1][2] = {{0x84, 0}};
      c.ex = ex; c.nex = 1;
      c.all = all;
      px_run(n, &c, px);
      int meio = 0;
      for (int i = 0; i < 64; i++) meio += all[4 * i + 3] > 20 && all[4 * i + 3] < 180;
      CHECK(liso ? meio > 16 : meio == 0, "pica: %s usa o filtro de %s (%d pixels misturados)", reduz ? "reduzir" : "ampliar", reduz ? "redução" : "ampliação", meio);
    }
  }
  { /* com o espelho da alta resolução ligado a imagem do jogo é a mesma, e ele recebe os desenhos antes de o alvo mudar */
    uint8_t ref[256], com[256];
    static const int s1[4] = {200, 100, 50, 255}, d1[4] = {10, 20, 30, 40};
    px_base(&c, s1, d1);
    c.all = ref; px_run(n, &c, px);
    n->hr = &HREC; memset(&g_hrec, 0, sizeof g_hrec);
    c.all = com; px_run(n, &c, px);
    CHECK(!memcmp(ref, com, 256) && g_hrec.fl == 1 && g_hrec.lb == 1 && g_hrec.le == 1 && g_hrec.tri == 2 && !g_hrec.ruim && !memcmp(g_hrec.antes, &c.dst, 4) && memcmp(g_hrec.antes, com, 4), "alta resolução: mesmo resultado, com um aviso antes do desenho (%d avisos, %u triângulos)", g_hrec.fl, g_hrec.tri);
    /* um triângulo menor que 1/1024 de pixel, e outro entre dois centros: o aparelho não desenha nada, mas a alta resolução tem de vê-los */
    const float a = 0.26f, m = 0.00005f, p = 0.03f;
    float v[6][12] = {{a, a}, {a + m, a}, {a, a + m}, {a, a}, {a + p, a}, {a, a + p}};
    for (int i = 0; i < 6; i++) { v[i][3] = 1; for (int k = 4; k < 8; k++) v[i][k] = 1; }
    c.vtx = &v[0][0]; c.nv = 6;
    memset(&g_hrec, 0, sizeof g_hrec);
    px_run(n, &c, px);
    CHECK(g_hrec.tri == 2 && g_hrec.fora == 2 && !g_hrec.ruim && !memcmp(com, com + 4, 252), "alta resolução: os triângulos que não tocam nenhum centro de pixel chegam a ela e não mudam a imagem (%u, %d)", g_hrec.tri, g_hrec.fora);
    n->hr = NULL; memset(&g_hrec, 0, sizeof g_hrec);
    px_run(n, &c, px);
    CHECK(!g_hrec.fl && !g_hrec.lb && !memcmp(com, com + 4, 252), "alta resolução: desligada, eles são descartados como sempre");
    { /* duas malhas que se encontram: um vértice de uma cai no meio da aresta da outra (o chão do Sun). O arredondamento não pode abrir uma fresta entre as duas */
      int fresta = 0;
      uint32_t seed = 12345;
      #define AZAR() (seed = seed * 1664525u + 1013904223u, (float)(seed >> 8) / 16777216.0f)
      for (int k = 0; k < 2000; k++) {
        float xa = AZAR() * 1.2f - 0.6f, xb = AZAR() * 1.2f - 0.6f, u = 0.1f + 0.8f * AZAR(), xm = xa + (xb - xa) * u, ym = -1 + 2 * u;
        float q[15][12] = {{xa, -1}, {2, -1}, {xb, 1}, {xb, 1}, {2, -1}, {2, 1}, {-2, -1}, {xa, -1}, {xm, ym}, {-2, -1}, {xm, ym}, {-2, 1}, {-2, 1}, {xm, ym}, {xb, 1}};
        for (int i = 0; i < 15; i++) { q[i][3] = 1; for (int j = 4; j < 8; j++) q[i][j] = 1; }
        c.vtx = &q[0][0]; c.nv = 15;
        memset(com, 0, 256); c.all = com;
        px_run(n, &c, px);
        for (int i = 0; i < 64; i++) fresta += !memcmp(com + 4 * i, &c.dst, 4);
      }
      #undef AZAR
      CHECK(fresta <= 1, "pica: a emenda de duas malhas não deixa pontos sem pintar (%d em 2000 emendas)", fresta);
      c.vtx = &v[0][0]; c.nv = 6;
    }
    test_mid(n);
    { /* o resumo da memória: cada bit, a ordem e o tamanho contam */
      static uint8_t b[512 + 5];
      for (int i = 0; i < 517; i++) b[i] = (uint8_t)(i * 7 + i / 100);
      uint64_t h = pica_mem_hash(b, 517);
      int cego = 0;
      for (int i = 0; i < 517 * 8; i++) { b[i >> 3] ^= (uint8_t)(1 << (i & 7)); cego += pica_mem_hash(b, 517) == h; b[i >> 3] ^= (uint8_t)(1 << (i & 7)); }
      uint8_t t[128]; memcpy(t, b, 128); memcpy(b, b + 128, 128); memcpy(b + 128, t, 128);
      cego += pica_mem_hash(b, 517) == h;
      memset(b, 0, sizeof b);
      for (uint32_t i = 0; i < 517; i++) cego += pica_mem_hash(b, i) == pica_mem_hash(b, i + 1);
      CHECK(!cego, "pica: o resumo da memória muda com qualquer bit, com a ordem e com o tamanho (%d cegos)", cego);
    }
  }
  /* --- cubo: 6 faces de 8x8; cada texel diz a coluna, a linha (de baixo para cima) e a face --- */
  static const uint32_t FACES[6][2] = {{0x85, 0x0300A000}, {0x86, 0xA020}, {0x87, 0xA040}, {0x88, 0xA060}, {0x89, 0xA080}, {0x8A, 0xA0A0}};
  for (int f = 0; f < 6; f++) for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
    uint8_t *q = tx + 256 * f + 4 * gx_mort(x, 7 - y);
    q[3] = (uint8_t)(10 * x); q[2] = (uint8_t)(10 * y); q[1] = (uint8_t)(10 * f); q[0] = 255;
  }
  uint32_t semw[8][2] = {{0x52, 0x1F100D0C}};
  for (int f = 0; f < 6; f++) memcpy(semw[1 + f], FACES[f], sizeof FACES[f]);
  srand(77);
  int erros = 0, face[6] = {0};
  for (int k = 0; k < 120; k++) {
    float d[3];
    for (int i = 0; i < 3; i++) d[i] = (float)(rand() % 2001 - 1000) / 640.0f;
    int e = fabsf(d[0]) >= fabsf(d[1]) && fabsf(d[0]) >= fabsf(d[2]) ? 0 : fabsf(d[1]) >= fabsf(d[2]) ? 1 : 2, f = 2 * e + (d[e] < 0);
    float s = f == 0 ? -d[2] : f == 1 ? d[2] : f == 5 ? -d[0] : d[0], v = f == 2 ? d[2] : f == 3 ? -d[2] : -d[1], ma = fabsf(d[e]);
    if (ma < 0.1f) continue;
    float ps = (s / ma + 1) * 4, pv = (v / ma + 1) * 4;
    if (fabsf(ps - roundf(ps)) < 0.01f || fabsf(pv - roundf(pv)) < 0.01f) continue; /* na divisa de dois texels o arredondamento decide */
    gx_tex(&c, tx, 256 * 6, 8, 8, 1u << 28);
    c.tc[0] = d[0]; c.tc[1] = d[1]; c.tw = d[2]; c.ex = (const uint32_t (*)[2])semw; c.nex = 7;
    px_run(n, &c, px);
    face[f]++;
    if (px[1] != 10 * f || px[3] != 10 * (int)ps || px[2] != 10 * (int)pv) { if (!erros++) printf("  cubo (%.2f %.2f %.2f): face %d texel %d %d, esperado %d %d %d\n", d[0], d[1], d[2], px[1] / 10, px[3] / 10, px[2] / 10, f, (int)ps, (int)pv); }
  }
  CHECK(erros == 0 && face[0] && face[1] && face[2] && face[3] && face[4] && face[5], "pica: textura de cubo: %d de 120 direções caem no texel errado", erros);
  /* --- projeção: u/w e v/w --- */
  for (int k = 0; k < 16; k++) {
    float w = 0.5f + (float)k * 0.25f, u = ((float)(k % 8) + 0.5f) / 8, v = ((float)(k * 5 % 8) + 0.5f) / 8;
    gx_tex(&c, tx, 256, 8, 8, 3u << 28);
    c.tc[0] = u * w; c.tc[1] = v * w; c.tw = w; c.ex = (const uint32_t (*)[2])semw; c.nex = 1;
    px_run(n, &c, px);
    if (px[3] != 10 * (k % 8) || px[2] != 10 * (k * 5 % 8)) { CHECK(0, "pica: textura projetada com w = %.2f: texel %d %d, esperado %d %d", w, px[3] / 10, px[2] / 10, k % 8, k * 5 % 8); break; }
  }
  CHECK(1, "pica: a textura projetada divide a coordenada por w");
  /* --- mapa de sombras: 24 bits de profundidade (o maior primeiro) e a intensidade; o fragmento mais longe que o guardado fica na sombra --- */
  for (int i = 0; i < 64; i++) { tx[4 * i] = 0x80; tx[4 * i + 1] = 0x12; tx[4 * i + 2] = 0x34; tx[4 * i + 3] = 200; }
  static const struct { const char *nome; float z; uint32_t reg; int quer; } SM[] = {
    {"mais perto que o guardado", 0.49f, 1, 200}, {"mais longe", 0.51f, 1, 0}, {"mais longe, mas dentro do bias", 0.51f, 1 | 0x40000, 200},
    {"logo antes, pelos bytes baixos", (8393268.0f - 60) / 16777215.0f, 1, 200}, {"logo depois, pelos bytes baixos", (8393268.0f + 60) / 16777215.0f, 1, 0}, {"em perspectiva", 0.49f, 0, 200},
  };
  for (size_t i = 0; i < sizeof SM / sizeof *SM; i++) for (int tipo = 2; tipo <= 4; tipo += 2) {
    gx_tex(&c, tx, 256, 8, 8, (uint32_t)tipo << 28);
    uint32_t ex[4][2] = {{0x52, 0x1F100D0C}, {0x8B, SM[i].reg}, {0x89, 0xA000}, {0x85, 0x0300A000}};
    c.tw = SM[i].z; c.ex = (const uint32_t (*)[2])ex; c.nex = 4; /* no cubo a face é a +Z */
    if (tipo == 2) c.tc[0] = c.tc[1] = SM[i].reg & 1 ? 0.5f : 0.5f * SM[i].z;
    px_run(n, &c, px);
    CHECK(px[3] == SM[i].quer && px[0] == SM[i].quer, "pica: mapa de sombras %s: %s (%u, esperado %d)", tipo == 2 ? "2D" : "em cubo", SM[i].nome, px[3], SM[i].quer);
  }
  { /* a perspectiva divide a coordenada: só a coluna 6 está iluminada */
    for (int i = 0; i < 64; i++) tx[4 * i + 3] = 0;
    for (int y = 0; y < 8; y++) tx[4 * gx_mort(6, y) + 3] = 200;
    for (int orto = 0; orto < 2; orto++) {
      gx_tex(&c, tx, 256, 8, 8, 2u << 28);
      uint32_t ex[2][2] = {{0x52, 0x1F100D0C}, {0x8B, (uint32_t)orto}};
      c.tc[0] = 6.5f / 8 * (orto ? 1 : 0.4f); c.tc[1] = 0.5f * (orto ? 1 : 0.4f); c.tw = 0.4f; c.ex = (const uint32_t (*)[2])ex; c.nex = 2;
      px_run(n, &c, px);
      CHECK(px[3] == 200, "pica: mapa de sombras %s (%u)", orto ? "ortográfico: a coordenada não se divide" : "em perspectiva: a coordenada se divide por w", px[3]);
    }
  }
  { /* os quatro texels em volta são comparados e os resultados se misturam; quem está na mesma profundidade fica na sombra; fora da imagem 2D há luz, e a face do cubo repete a borda */
    static const struct { const char *nome; int tipo; float u, v, z; uint32_t bias, prof; int quer; } SF[] = {
      {"no meio de duas colunas, uma na sombra: metade", 2, 0.5f, 0.5f, 0.25f, 0, 0x800000, 100}, {"a um quarto da coluna iluminada", 2, 4.25f / 8, 0.5f, 0.25f, 0, 0x800000, 150},
      {"no meio da coluna iluminada", 2, 4.5f / 8, 0.5f, 0.25f, 0, 0x800000, 200}, {"no canto entre quatro texels", 2, 0.5f, 4.0f / 8, 0.25f, 0, 0x800000, 100},
      {"fora da imagem há luz", 2, -0.5f, 0.5f, 0.75f, 0, 0x800000, 255}, {"fora da imagem, na vertical", 2, 0.5f, 1.5f, 0.75f, 0, 0x800000, 255}, {"passando da borda de cima: um quarto do texel e três do que está fora", 2, 5.5f / 8, 8.25f / 8, 0.25f, 0, 0x800000, 241},
      {"na borda da imagem: metade luz de fora", 2, 1, 0.5f, 0.75f, 0, 0x800000, 128}, {"no cubo a borda se repete", 4, 1, 0, 1, 0, 0xFFFFFF, 0},
      {"no cubo, no meio de duas colunas", 4, 0, 0, 0.25f, 0, 0x800000, 100}, {"a mesma profundidade fica na sombra", 2, 5.5f / 8, 0.5f, 0.5f, 0, 0x7FFFFF, 0},
      {"uma unidade à frente tem luz", 2, 5.5f / 8, 0.5f, 0.5f, 0, 0x800000, 200}, {"o bias não passa de zero", 2, 5.5f / 8, 0.5f, 0, 0x40000, 0, 0},
    };
    for (size_t i = 0; i < sizeof SF / sizeof *SF; i++) {
      for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { uint8_t *q = tx + 4 * gx_mort(x, y); uint32_t d = x < 4 ? 0 : SF[i].prof; q[0] = (uint8_t)(d >> 16); q[1] = (uint8_t)(d >> 8); q[2] = (uint8_t)d; q[3] = 200; }
      gx_tex(&c, tx, 256, 8, 8, (uint32_t)SF[i].tipo << 28);
      uint32_t ex[4][2] = {{0x52, 0x1F100D0C}, {0x8B, 1 | SF[i].bias}, {0x89, 0xA000}, {0x85, 0x0300A000}};
      c.tc[0] = SF[i].u; c.tc[1] = SF[i].v; c.tw = SF[i].z; c.ex = (const uint32_t (*)[2])ex; c.nex = 4;
      px_run(n, &c, px);
      CHECK(abs(px[3] - SF[i].quer) <= 1 && px[0] == px[3], "pica: mapa de sombras: %s (%u, esperado %d)", SF[i].nome, px[3], SF[i].quer);
    }
  }
  /* --- escrita no mapa de sombras --- */
  static const struct { const char *nome; float z; int verde; uint32_t pen; int d, i, antes; /* a intensidade que já estava lá; 0 = 0xFF */ } SO[] = {
    {"o ocluidor mais perto grava a profundidade e deixa a intensidade", 0.25f, 0, 0x00003C00, 0x400000, 0xFF, 0},
    {"o mais longe não grava nada", 0.75f, 0, 0x00003C00, 0x800000, 0xFF, 0},
    {"a penumbra constante grava só a intensidade", 0.25f, 100, 0x00003C00, 0x800000, 100, 0},
    {"a constante 2 divide a penumbra por 2", 0.25f, 100, 0x00004000, 0x800000, 50, 0},
    {"a parte linear: 1 + 2 x (0,25 / 0,5) = 2", 0.25f, 100, 0x40003C00, 0x800000, 50, 0},
    {"a penumbra mais longe não grava nada", 0.75f, 100, 0x00003C00, 0x800000, 0xFF, 0},
    {"a penumbra mais clara que a guardada não muda nada", 0.25f, 100, 0x00003C00, 0x800000, 60, 60},
  };
  for (size_t i = 0; i < sizeof SO / sizeof *SO; i++) {
    const int s[4] = {0, SO[i].verde, 0, 0}, z[4] = {0, 0, 0, 0};
    px_base(&c, s, z);
    const uint32_t ex[1][2] = {{0x130, SO[i].pen}};
    const uint8_t D[4] = {0x80, 0, 0, (uint8_t)(SO[i].antes ? SO[i].antes : 0xFF)};
    memcpy(&c.dst, D, 4); c.b100 = 3; c.zoff = SO[i].z; c.ex = ex; c.nex = 1;
    px_run(n, &c, px);
    int d = px[0] << 16 | px[1] << 8 | px[2];
    CHECK(abs(d - SO[i].d) <= 1 && px[3] == SO[i].i, "pica: escrita no mapa de sombras: %s (%06X %d)", SO[i].nome, d, px[3]);
  }
  /* --- textura procedural: tabelas em rampa (a saída é a própria entrada) e 128 cores numeradas --- */
  static uint32_t pt[1200][2];
  int np = 0;
  #define PT(tab, i0, m, val) do { pt[np][0] = 0xAF; pt[np++][1] = (uint32_t)(tab) << 8 | (i0); for (int i = 0; i < (m); i++) { pt[np][0] = 0xB0 + (i & 7); pt[np++][1] = (uint32_t)(val); } } while (0)
  #define RAMPA(i) ((uint32_t)((i) * 4095 / 128) | (uint32_t)(((i) + 1) * 4095 / 128 - (i) * 4095 / 128) << 12)
  PT(2, 0, 128, RAMPA(i)); PT(3, 0, 128, RAMPA(i));
  PT(4, 0, 256, (i < 200 ? i : 255) * 0x010101u | 0x50000000u); PT(5, 0, 256, 0x7FF60A00u); /* a diferença do azul é negativa (-10) */
  int base = np;
  static const float UV[8][2] = {{0.3f, 0.8f}, {0.9f, 0.2f}, {1.3f, 0.6f}, {-0.7f, 0.4f}, {2.25f, 1.6f}, {0.45f, -1.2f}, {3.7f, 2.9f}, {0.55f, 0.05f}};
  int ruins = 0;
  for (int cl = 0; cl < 25; cl++) for (int op = 0; op < 10; op++) for (int k = 0; k < 8; k++) {
    float w[2];
    for (int e = 0; e < 2; e++) {
      float a = fabsf(UV[k][e]);
      int m = e ? cl / 5 : cl % 5;
      w[e] = m == 0 ? (a > 1 ? 0 : a) : m == 1 ? (a > 1 ? 1 : a) : m == 2 ? a - floorf(a) : m == 3 ? 1 - fabsf(fmodf(a, 2) - 1) : a > 0.5f; /* zero, borda, repetir, espelhar, pulso */
    }
    float u = w[0], v = w[1], r = hypotf(u, v), md = (u + v) / 2;
    const float O[10] = {u, u * u, v, v * v, md, (u * u + v * v) / 2, r, u < v ? u : v, u > v ? u : v, (md + r) / 2};
    float q = O[op] > 1 ? 1 : O[op];
    np = base;
    pt[np][0] = 0x80; pt[np++][1] = 1u << 10; pt[np][0] = 0xA8; pt[np++][1] = (uint32_t)(cl % 5) | (uint32_t)(cl / 5) << 3 | (uint32_t)op << 6;
    pt[np][0] = 0xAC; pt[np++][1] = 100u << 11; pt[np][0] = 0xAD; pt[np++][1] = 20;
    static const int Z[4] = {0, 0, 0, 0};
    px_base(&c, Z, Z); c.st[0][0] = 0x00060006; c.tc[0] = UV[k][0]; c.tc[1] = UV[k][1]; c.ex = (const uint32_t (*)[2])(cl || op || k ? pt + base : pt); c.nex = cl || op || k ? np - base : np;
    px_run(n, &c, px);
    if (fabsf((float)px[3] - (20 + q * 99)) > 1.01f || px[0] != 0x50) { if (!ruins++) printf("  procedural: modos %d %d, conta %d, (%.2f %.2f): %u, esperado %.1f\n", cl % 5, cl / 5, op, UV[k][0], UV[k][1], px[3], 20 + q * 99); }
  }
  CHECK(ruins == 0, "pica: textura procedural: %d das 2.000 combinações de modo de borda e de conta fora do modelo", ruins);
  static const struct { const char *nome; uint32_t cfg, filt; float u, v; int r, a; } PR[] = {
    {"o deslocamento par soma meio na faixa ímpar de v", 1 | 1 << 16, 0, 0.2f, 2.3f, 20 + 69, 0x50}, {"e nada na faixa par", 1 | 1 << 16, 0, 0.2f, 1.3f, 20 + 20, 0x50},
    {"o deslocamento ímpar começa uma faixa antes", 1 | 2 << 16, 0, 0.2f, 1.3f, 20 + 69, 0x50}, {"e termina antes", 1 | 2 << 16, 0, 0.2f, 3.3f, 20 + 20, 0x50},
    {"o deslocamento de v segue u", 1 << 3 | 1 | 2 << 6 | 1 << 18, 0, 2.3f, 0.2f, 20 + 69, 0x50}, {"no espelhado o deslocamento é de um inteiro", 3 | 1 << 16, 0, 0.2f, 2.3f, 20 + 79, 0x50},
    {"o alfa à parte lê a sua tabela com a outra conta", 1 | 1 << 3 | 1 << 14 | 2 << 10, 0, 0.2f, 0.6f, 20 + 20, 153},
  };
  for (size_t i = 0; i < sizeof PR / sizeof *PR; i++) {
    np = base;
    pt[np][0] = 0x80; pt[np++][1] = 1u << 10; pt[np][0] = 0xA8; pt[np++][1] = PR[i].cfg; pt[np][0] = 0xAC; pt[np++][1] = 100u << 11 | PR[i].filt; pt[np][0] = 0xAD; pt[np++][1] = 20;
    static const int Z[4] = {0, 0, 0, 0};
    px_base(&c, Z, Z); c.st[0][0] = 0x00060006; c.tc[0] = PR[i].u; c.tc[1] = PR[i].v; c.ex = (const uint32_t (*)[2])(pt + base); c.nex = np - base;
    px_run(n, &c, px);
    CHECK(abs(px[3] - PR[i].r) <= 1 && abs(px[0] - PR[i].a) <= 1, "pica: textura procedural: %s (%u %u, esperado %d %d)", PR[i].nome, px[3], px[0], PR[i].r, PR[i].a);
  }
  { /* o filtro linear soma a diferença da cor pela fração da posição: a posição 20 + 99 x 0,505 = 69,995; a diferença do verde é 10 por meia unidade (o dobro na conta) */
    for (int k = 0; k < 2; k++) {
      np = base;
      pt[np][0] = 0x80; pt[np++][1] = 1u << 10; pt[np][0] = 0xA8; pt[np++][1] = 1; pt[np][0] = 0xAC; pt[np++][1] = 100u << 11 | (uint32_t)k; pt[np][0] = 0xAD; pt[np++][1] = 20;
      static const int Z[4] = {0, 0, 0, 0};
      px_base(&c, Z, Z); c.st[0][0] = 0x00060006; c.tc[0] = 0.5f; c.ex = (const uint32_t (*)[2])(pt + base); c.nex = np - base;
      px_run(n, &c, px); /* posição 69,5: sem filtro a cor 70 (ou 69); com filtro 69 + 0,5 x 2 x 10 = 79 no verde e 69 no vermelho */
      CHECK(k ? px[3] == 69 && abs(px[2] - 79) <= 1 && abs(px[1] - 59) <= 1 : (px[2] == 69 || px[2] == 70), "pica: textura procedural: filtro %s (R %u, G %u, B %u)", k ? "linear" : "mais próximo", px[3], px[2], px[1]);
    }
  }
  #undef PT
  #undef RAMPA
  /* --- mapa de normais e sombra na iluminação: o quatérnion (0, 0, 0, 1) entra pela cor do vértice, a vista (0, 0, 1) pela terceira coordenada --- */
  static const struct { const char *nome; int r, g, b, luz; uint32_t cfg; int fonte, quer, tol, ta, qa; /* o alfa da textura (0 = 255) e o esperado na saída (0 = não conferir) */ } NM[] = {
    {"o normal (0,6, 0, 0,8) com a luz de frente", 204, 128, 0, 2, 1u << 28, 1, 204, 2, 0, 0}, {"e com a luz do lado x", 204, 128, 0, 0, 1u << 28, 1, 153, 1, 0, 0}, {"o y vem do verde", 128, 204, 0, 1, 1u << 28, 1, 153, 1, 0, 0},
    {"sem reconstruir, o z vem do azul", 128, 128, 191, 2, 1u << 28 | 1u << 30, 1, 127, 2, 0, 0}, {"o mapa de tangentes não mexe no normal", 204, 128, 0, 0, 2u << 28, 1, 0, 0, 0, 0}, {"desligado, o normal é o do vértice", 204, 128, 0, 2, 0, 1, 255, 0, 0, 0},
    {"a sombra escurece a difusa", 128, 128, 128, 2, 1 | 1u << 16, 1, 128, 0, 0, 0}, {"a sombra invertida", 100, 100, 100, 2, 1 | 1u << 16 | 1u << 18, 1, 155, 0, 0, 0}, {"sem o bit da difusa ela não muda", 100, 100, 100, 2, 1 | 1u << 17, 1, 255, 0, 0, 0},
    {"a sombra escurece o brilho", 100, 100, 100, 2, 1 | 1u << 17, 2, 100, 0, 0, 0}, {"sem o bit do brilho ele não muda", 100, 100, 100, 2, 1 | 1u << 16, 2, 255, 0, 0, 0}, {"sem a sombra ligada nada muda", 100, 100, 100, 2, 1u << 16 | 1u << 17, 1, 255, 0, 0, 0},
    {"a sombra escurece o alfa da difusa", 100, 100, 100, 2, 1 | 1u << 19 | 1u << 2, 1, 255, 0, 90, 90}, {"e o do brilho", 100, 100, 100, 2, 1 | 1u << 19 | 1u << 3, 2, 255, 0, 90, 90},
    {"sem o bit do alfa ele não muda", 100, 100, 100, 2, 1 | 1u << 2 | 1u << 3, 1, 255, 0, 90, 255}, {"nem sem o Fresnel na difusa", 100, 100, 100, 2, 1 | 1u << 19 | 1u << 3, 1, 255, 0, 90, 255},
  };
  for (size_t i = 0; i < sizeof NM / sizeof *NM; i++) for (int un = 0; un < 2; un++) {
    for (int k = 0; k < 64; k++) { tx[4 * k] = (uint8_t)(NM[i].ta ? NM[i].ta : 255); tx[4 * k + 1] = (uint8_t)NM[i].b; tx[4 * k + 2] = (uint8_t)NM[i].g; tx[4 * k + 3] = (uint8_t)NM[i].r; }
    gx_tex(&c, tx, 256, 8, 8, 0);
    static const uint32_t DIR[3][2] = {{0x00003C00, 0}, {0x3C000000, 0}, {0, 0x3C00}};
    uint32_t ex[24][2] = {{0x51, 0x07060504}, {0x52, 0x1F140D0C}, {0x8F, 1}, {0x1C6, 0}, {0x1C2, 0}, {0x1C3, NM[i].cfg | (un ? 5u << 22 : 0)}, {0x1C4, 0xFFFFFF00u}, {0x1D9, 0}, {0x1C0, 0},
      {0x140, 255u << 20 | 255u << 10 | 255}, {0x141, 0}, {0x142, 255u << 20 | 255u << 10 | 255}, {0x143, 0}, {0x144, DIR[NM[i].luz][0]}, {0x145, DIR[NM[i].luz][1]}, {0x149, 1}, {0x80, un ? 2 : 1},
      {0x92, 8u << 16 | 8}, {0x93, 0}, {0x94, 0}, {0x95, 0x0300A000}, {0x96, 0}};
    c.v[3] = 1; c.tw = 1; c.st[0][0] = (uint32_t)NM[i].fonte * 0x10001u; c.ex = (const uint32_t (*)[2])ex; c.nex = 22;
    px_run(n, &c, px);
    CHECK(abs(px[3] - NM[i].quer) <= NM[i].tol, "pica: luz com a textura %d: %s (%u, esperado %d)", un, NM[i].nome, px[3], NM[i].quer);
    if (NM[i].qa) CHECK(px[0] == NM[i].qa, "pica: luz com a textura %d: %s (alfa %u, esperado %d)", un, NM[i].nome, px[0], NM[i].qa);
  }
  { /* desliga a luz para os testes seguintes */
    static const int Z[4] = {9, 9, 9, 9};
    static const uint32_t ex[2][2] = {{0x8F, 0}, {0x1C3, 0}};
    px_base(&c, Z, Z); c.ex = ex; c.nex = 2; px_run(n, &c, px);
    CHECK(px[3] == 9, "pica: com a luz desligada volta a cor do vértice");
  }
  /* --- profundidade W: com w = 2 a profundidade guardada é o dobro da Z --- */
  for (int k = 0; k < 2; k++) {
    static const int Z[4] = {9, 9, 9, 9};
    static const float Q[6][2] = {{-1, -1}, {1, -1}, {-1, 1}, {-1, 1}, {1, -1}, {1, 1}};
    float v[6][12] = {{0}};
    for (int i = 0; i < 6; i++) { v[i][0] = 2 * Q[i][0]; v[i][1] = 2 * Q[i][1]; v[i][3] = 2; v[i][11] = 1; }
    const uint32_t ex[1][2] = {{0x6D, (uint32_t)k}};
    uint32_t dep = 0;
    px_base(&c, Z, Z); c.vtx = v[0]; c.nv = 6; c.zoff = 0.25f; c.dbuf = true; c.dold = 0xFFFFFF; c.b107 = 1u << 12 | 0xF00 | 1 << 4 | 1; c.ex = ex; c.nex = 1;
    px_run_ex(n, &c, px, &dep, NULL);
    CHECK(abs((int)dep - (k ? 0x400000 : 0x800000)) <= 2, "pica: a profundidade em modo %s com w = 2 (%06X)", k ? "Z" : "W", dep);
  }
  /* --- o plano de corte do jogo: fica o lado em que plano . posição >= 0 --- */
  static const struct { uint32_t p[4]; int liga, quer; } UC[] = {
    {{0x3F0000, 0, 0, 0}, 1, 32}, {{0x3F0000, 0, 0, 0}, 0, 64}, {{0, 0x3F0000, 0, 0x3E0000}, 1, 48}, {{0, 0xBF0000, 0, 0xBE0000}, 1, 16}, {{0, 0, 0, 0xBF0000}, 1, 0}, {{0, 0, 0, 0x3F0000}, 1, 64},
  };
  for (size_t i = 0; i < sizeof UC / sizeof *UC; i++) {
    static const int F[4] = {255, 255, 255, 255}, Z[4] = {0, 0, 0, 0};
    const uint32_t ex[5][2] = {{0x47, (uint32_t)UC[i].liga}, {0x48, UC[i].p[0]}, {0x49, UC[i].p[1]}, {0x4A, UC[i].p[2]}, {0x4B, UC[i].p[3]}};
    px_base(&c, F, Z); c.all = all; c.ex = ex; c.nex = 5;
    px_run(n, &c, px);
    int k = 0;
    for (int j = 0; j < 64; j++) k += all[4 * j] == 255;
    CHECK(k == UC[i].quer, "pica: plano de corte %d: %d pixels, esperado %d", (int)i, k, UC[i].quer);
  }
  { static const int Z[4] = {0, 0, 0, 0}; static const uint32_t ex[2][2] = {{0x47, 0}, {0x6D, 1}}; px_base(&c, Z, Z); c.ex = ex; c.nex = 2; px_run(n, &c, px); }
}

static void test_shader8(void) {
  static Pica P;
  static ShState st;
  static _Alignas(32) float in[16][4][8], out[16][4][8];
  static const uint8_t OPC[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0x12, 0x12, 0x13, 0x13, 0x18, 0x19, 0x1A, 0x1B, 0x2E, 0x2F, 0x30, 0x34, 0x38, 0x3C, 0x3F, 0, 8, 2};
  const RastOps *vs[2] = {&pica_rast_base, __builtin_cpu_supports("avx2") ? pica_rast_avx2 : NULL};
  int ruins = 0, juntos = 0, separados = 0, indevidos = 0, partidos = 0;
  s8_s = 0x9E3779B97F4A7C15ull;
  for (int it = 0; it < 6000; it++) {
    ShUnit *u = &P.vs;
    bool cond = false, salto = false, laco = false;
    int len = 8 + (int)(s8_r() % 40);
    memset(u->code, 0, sizeof u->code[0] * 128);
    for (int i = 0; i < 128; i++) u->desc[i] = s8_r();
    for (int i = 0; i < 96; i++) for (int k = 0; k < 4; k++) u->fconst[i][k] = s8_val();
    u->bools = s8_r() & 0xFFFF; u->entry = 0; u->code_top = 128; u->dirty = true;
    for (int i = 0; i < 4; i++) u->ints[i] = s8_r() % 4 | (s8_r() % 100) << 8 | (s8_r() % 4) << 16;
    for (int i = 0; i < len; i++) {
      uint32_t k = s8_r() % 25, to = (uint32_t)i + 1 + s8_r() % 6, num = s8_r() % 5, flags = (s8_r() & 0xF) << 22;
      uint32_t alvo = to << 10 | num | flags;
      if (k == 0) u->code[i] = 0x27u << 26 | alvo;                                                          /* IFU */
      else if (k == 1 && it % 3) { u->code[i] = 0x28u << 26 | alvo; cond = true; }                          /* IFC */
      else if (k == 2) { u->code[i] = 0x29u << 26 | (to << 10) | (s8_r() & 3) << 22; laco = true; }          /* LOOP */
      else if (k == 3) u->code[i] = (s8_r() & 1 ? 0x24u : 0x26u) << 26 | ((64 + s8_r() % 40) << 10) | (1 + s8_r() % 6) | flags; /* CALL e CALLU */
      else if (k == 4 && it % 3) { bool j = it % 3 == 1 && s8_r() & 1; u->code[i] = (j ? 0x2Cu : 0x23u) << 26 | alvo; cond = true; salto |= j; } /* JMPC e BREAKC */
      else if (k == 6 && it % 3) { u->code[i] = 0x25u << 26 | ((64 + s8_r() % 40) << 10) | (1 + s8_r() % 6) | flags; cond = true; } /* CALLC */
      else if (k == 7 && it % 3 && s8_r() & 1) u->code[i] = (s8_r() & 1 ? 0x20u : 0x22u) << 26;              /* BREAK e END no meio do programa */
      else if (k == 5) u->code[i] = 0x2Du << 26 | alvo;                                                     /* JMPU */
      else u->code[i] = (uint32_t)OPC[s8_r() % sizeof OPC] << 26 | (s8_r() & 0x3FFFFFF);
    }
    if (it % 3 == 2) u->code[len - 1] = 0x13u << 26 | (s8_r() & 15) << 21 | 3u << 19 | (0x20 + s8_r() % 80) << 12 | (s8_r() & 0x7F); /* MOV de uma constante pelo contador do último laço */
    u->code[len] = 0x22u << 26;                                                                             /* END */
    for (int i = 64; i < 112; i++) u->code[i] = (uint32_t)OPC[s8_r() % sizeof OPC] << 26 | (s8_r() & 0x3FFFFFF); /* o corpo das chamadas */
    if (it % 3 == 2) for (int i = 64; i < 112; i += 7 + (int)(s8_r() % 9)) { static const uint8_t F[4] = {0x23, 0x20, 0x22, 0x28}; u->code[i] = (uint32_t)F[s8_r() & 3] << 26 | (uint32_t)(i + 2) << 10 | 1 | (s8_r() & 0xF) << 22; cond = true; }
    sh_prepare(u);
    for (int r = 0; r < 16; r++) for (int c = 0; c < 4; c++) {
      float v = s8_val();
      bool igual = it % 2 || s8_r() % 4 == 0;                                                               /* metade dos programas com entradas iguais: os desvios não separam o grupo */
      for (int l = 0; l < 8; l++) in[r][c][l] = igual ? v : s8_val();
    }
    for (int v = 0; v < 2; v++) {
      if (!vs[v]) continue;
      if (!vs[v]->sh8(u->prog, &u->uni, (const float (*)[4][8])in, out)) { separados++; if (!cond || it % 2 || (!salto && !laco)) indevidos++; continue; } /* só um salto, ou o contador de um laço de que os vértices saem em voltas diferentes, faz desistir */
      juntos++;
      partidos += cond && !(it % 2);
      for (int l = 0; l < 8; l++) {
        memset(&st, 0, sizeof st);
        st.p = u->prog; st.c = &u->uni;
        for (int r = 0; r < 16; r++) for (int c = 0; c < 4; c++) st.in[r].v[c] = in[r][c][l];
        sh_run(&st);
        for (int r = 0; r < 16; r++) for (int c = 0; c < 4; c++) {
          float a = st.out[r].v[c], b = out[r][c][l];
          if (memcmp(&a, &b, 4) && !(a != a && b != b)) { if (ruins++ < 3) CHECK(0, "shader8 (%s): programa %d, vértice %d, o%d[%d]: %g, um por um %g", vs[v]->name, it, l, r, c, b, a); }
        }
      }
    }
  }
  CHECK(ruins == 0, "shader8: 8 vértices de uma vez dão os mesmos bits que um por um (%d diferenças em %d grupos)", ruins, juntos);
  /* a segunda metade do caminho: das saídas aos vértices prontos (semânticas, cor em módulo e saturada, planos de corte, janela) */
  int cvr = 0;
  for (int it = 0; it < 2000; it++) {
    Asm as = {.hw = 1 + (float)(s8_r() % 200), .hh = 1 + (float)(s8_r() % 200), .vx = (float)(s8_r() % 40), .vy = (float)(s8_r() % 40), .uclip = it & 1};
    for (int k = 0; k < 4; k++) as.user[k] = s8_val();
    P.regs[0x4F] = 1 + s8_r() % 7;
    for (int k = 0; k < 7; k++) P.regs[0x50 + k] = s8_r() & 0x1F1F1F1F;
    if (it % 4) { P.regs[0x50] = 0x03020100; P.regs[0x51] = 0x0B0A0908; }
    for (int r = 0; r < 16; r++) for (int c = 0; c < 4; c++) for (int l = 0; l < 8; l++) out[r][c][l] = s8_val();
    CV um[8], oito[8];
    CvMap m;
    for (int l = 0; l < 8; l++) { float o1[16][4]; for (int r = 0; r < 16; r++) for (int c = 0; c < 4; c++) o1[r][c] = out[r][c][l]; pica_out_cv(&P, &as, (const float (*)[4])o1, &um[l], &m); }
    for (int v = 0; v < 2; v++) if (vs[v]) {
      memset(oito, 0x5A, sizeof oito);
      vs[v]->cv8(&m, &as, (const float (*)[4][8])out, oito, 7);
      for (int l = 0; l < 7; l++) {
        const float *a = um[l].p, *b = oito[l].p; /* 26 floats seguidos: posição, atributos, x e y */
        bool ok = um[l].out == oito[l].out;
        for (int k = 0; k < 4 + A_N + 2; k++) ok = ok && (!memcmp(&a[k], &b[k], 4) || (a[k] != a[k] && b[k] != b[k]));
        if (!ok && cvr++ < 3) CHECK(0, "shader8 (%s): caso %d, vértice %d: planos %X, um por um %X", vs[v]->name, it, l, oito[l].out, um[l].out);
      }
      uint32_t resto; memcpy(&resto, oito[7].p, 4);
      if (resto != 0x5A5A5A5Au) cvr++;
    }
  }
  if (getenv("S8_CONTA")) fprintf(stderr, "shader8: %d juntos, %d partidos, %d refeitos, %d sem motivo\n", juntos, partidos, separados, indevidos);
  CHECK(cvr == 0, "shader8: as saídas viram os mesmos vértices prontos que um por um, e só os pedidos são escritos (%d diferenças)", cvr);
  CHECK(indevidos == 0 && juntos > 9000 && separados > 50 && partidos > 2000, "shader8: o grupo só é refeito num salto ou num contador que depende do vértice (%d juntos, %d deles com desvios, %d refeitos, %d sem motivo)", juntos, partidos, separados, indevidos);
}

static void test_fuzz_gpu(void) {
  enum { LIST = 0x0B010000, LISTSZ = 0x10000, ITER_PADRAO = 300 };
  /* FUZZ_N (listas) e FUZZ_SEED (semente) permitem rodar uma campanha maior sob o UBSan (systems/3ds/scripts/ubsan.sh); o padrão é curto e fixo */
  const int ITER = getenv("FUZZ_N") ? atoi(getenv("FUZZ_N")) : ITER_PADRAO;
  if (getenv("FUZZ_SEED")) fz_s ^= (uint64_t)strtoull(getenv("FUZZ_SEED"), NULL, 10) * 0x2545F4914F6CDD1Dull;
  static uint8_t lbuf[LISTSZ] __attribute__((aligned(4096)));
  N3DS *n = &g_n;
  CHECK(n3ds_init(n), "fuzz: init");
  n3ds_map_kernel_pages(n);
  mem_map(n, LIST, lbuf, sizeof lbuf, PERM_R | PERM_W);
  uint32_t *w = (uint32_t *)lbuf;
  #define F24(f) ({ float f_ = (f); uint32_t b_; memcpy(&b_, &f_, 4); (b_ >> 31 << 23) | ((((b_ >> 23) & 0xFF) - 127 + 63) << 16) | ((b_ >> 7) & 0xFFFF); })
  clock_t t0 = clock();
  double worst = 0;
  for (int it = 0; it < ITER; it++) {
    clock_t ti = clock();
    int nw = 0;
    #define PUSH(val, id) do { uint32_t id_ = (id), v_ = (val); if (fz_rand() % 5 == 0) v_ = fz_val(v_); if (nw < LISTSZ / 4 - 8) { w[nw++] = v_; w[nw++] = id_ | (0xFu << 16); } } while (0)
    /* a contagem de vértices fica fora das mutações: até 65.536 vértices rodando um shader aleatório são trabalho legítimo (e lento); os valores maiores já são recusados por count > 65536 */
    #define PUSHN(val, id) do { w[nw++] = (val); w[nw++] = (id) | (0xFu << 16); } while (0)
    PUSH(0x03000000, 0x11D); PUSH(0x03006000, 0x11C);
    PUSH((15u << 12) | 16, 0x11E); PUSH(0, 0x117); PUSH(2, 0x116);
    PUSH(0xF, 0x113); PUSH(3, 0x115); PUSH(3, 0x102); PUSH(0xF00, 0x107); PUSH(0, 0x100);
    PUSH(F24(8.0f), 0x41); PUSH(F24(8.0f), 0x43); PUSH(0, 0x68); PUSH(1, 0x6D); PUSH(F24(0.5f), 0x4E); PUSH(F24(-1.0f), 0x4D);
    PUSH(fz_rand() % 3, 0x40); PUSH(2, 0x4F); PUSH(0x03020100, 0x50); PUSH(0x0B0A0908, 0x51);
    PUSH(fz_rand() & 0x11111, 0x80);                          /* texturas ligadas ao acaso */
    PUSH(0x03008000, 0x81); PUSH(0x00100010, 0x82); PUSH(fz_rand() % 14, 0x8E); PUSH(0x03010000, 0x85);
    for (int st = 0; st < 6; st++) { static const int B[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8}; PUSH(st ? 0x000F000F : 0, B[st]); PUSH(0, B[st] + 1); PUSH(0, B[st] + 2); PUSH(0, B[st] + 4); }
    PUSH(0x03008000, 0x200); PUSH(0xFF, 0x201); PUSH(1u << 28, 0x202);
    PUSH(0, 0x203); PUSH(0x10, 0x204); PUSH((2u << 28) | (32u << 16), 0x205);
    PUSH(1, 0x242); PUSH(0x10, 0x2BB); PUSH(0, 0x2BA); PUSH(0, 0x25E);
    /* uniformes de ponto flutuante: modo float24 (3 palavras) ou float32 (4), com valores de canto */
    PUSH(fz_rand() % 2 ? 0x80000000u | (fz_rand() % 96) : (fz_rand() % 96), 0x2C0);
    for (int k = 0; k < 12; k++) PUSH(fz_rand() % 3 ? F24((float)(int)(fz_rand() % 200) - 100.0f) : fz_rand(), 0x2C1);
    PUSH(fz_rand() & 0xFFFFu, 0x2B0);                         /* uniformes booleanos e inteiros */
    for (int k = 0; k < 4; k++) PUSH(fz_rand(), 0x2B1 + k);
    /* o programa: instruções ao acaso (inclui laços, desvios, chamadas) mais um END */
    PUSH(0, 0x2CB);
    for (int k = 0; k < 24; k++) PUSH(fz_rand() % 4 ? (fz_rand() & 0xFFFFFFFFu) : (0x22u << 26), 0x2CC);
    PUSH(0x22u << 26, 0x2CC);
    PUSH(0, 0x2D5); for (int k = 0; k < 16; k++) PUSH(fz_rand(), 0x2D6);
    PUSH(fz_rand() % 40, 0x2BA); PUSH(fz_rand() % 8, 0x2BB);
    /* escritas soltas em registradores ao acaso (as mutações dos pontos acima já cobrem os valores) */
    for (int k = 0, m = (int)(fz_rand() % 24); k < m; k++) PUSH(fz_rand(), fz_rand() % 0x300);
    PUSHN(fz_rand() % 100, 0x228); PUSHN(fz_rand() % 8, 0x22A); PUSHN(1, 0x22E);
    PUSHN(fz_rand() % 100, 0x228); PUSHN(0, 0x22A); PUSHN(1, 0x22F);
    #undef PUSH
    #undef PUSHN
    float vb[64];
    for (int k = 0; k < 64; k++) vb[k] = fz_rand() % 5 ? (float)(int)(fz_rand() % 40) / 8.0f - 2.0f : (float)(int)fz_rand();
    sys_write(n, 0x1F040000, vb, sizeof vb);
    n->hr = it & 1 ? &HREC : NULL; /* metade com o espelho da alta resolução ligado */
    g_hrec.lb = g_hrec.le = 0;
    n->hr_extra = (uint8_t)(it % 6 == 1 ? 1 : n->hr ? 2 : 0);
    pica_process_list(n, LIST, (uint32_t)nw * 4);
    if (n->hr_extra) { /* a mesma lista de novo, com alguns vértices mudados: o quadro extra casa as duas cenas */
      for (int k = 0; k < 4; k++) vb[fz_rand() % 64] += fz_rand() % 3 ? 0.1f : 1e30f;
      sys_write(n, 0x1F040000, vb, sizeof vb);
      pica_mid_screen(n, it & 4 ? 1 : 0); n->hr_extra = 2;
      pica_process_list(n, LIST, (uint32_t)nw * 4);
    }
    n->hr = NULL; n->hr_extra = 0;
    double dt = (double)(clock() - ti) / CLOCKS_PER_SEC;
    if (getenv("FUZZ_TIMES") && dt > 0.3 && n->gpu) { const Pica *g = n->gpu; printf("  [fuzz] regs: fbdim=%08X count=%u first=%u view=%08X,%08X scissor=%08X,%08X gs=%08X fragmentos=%u\n", g->regs[0x11E], g->regs[0x228], g->regs[0x22A], g->regs[0x41], g->regs[0x43], g->regs[0x66], g->regs[0x67], g->regs[0x229], g->frags); }
    pica_free(n);
    if (dt > worst) worst = dt;
    if (getenv("FUZZ_TIMES") && dt > 0.3) printf("  [fuzz] lista %d: %.2f s (%d palavras)\n", it, dt, nw);
  }
  #undef F24
  double total = (double)(clock() - t0) / CLOCKS_PER_SEC;
  CHECK(worst < 5.0, "fuzz da GPU: nenhuma lista levou mais de 5 s (a pior levou %.2f s)", worst);
  CHECK(total < 20.0 * (ITER / 300.0 + 1), "fuzz da GPU: %d listas em %.1f s", ITER, total);
  n3ds_free(n);
}

/* fuzz do leitor de contêiner: a imagem sintética com bytes de cabeçalho trocados (ou truncada) tem de ser aceita ou recusada com mensagem, sem travar nem cair, e, se aceita, o RomFS, a carga do
 * processo e a execução de poucas instruções do código (que pode ter virado lixo) também */
static void fz_mutate_image(uint8_t *img) {
  static const struct { uint32_t lo, len; } R[] = {{0, 0x200}, {0x100, 0x100}, {NCCH_AT, 0x200}, {NCCH_AT + 0x100, 0x100}, {NCCH_AT + 0x200, 0x400}, {NCCH_AT + 0x600, 0x400},
                                                  {NCCH_AT + 0xA00, 0x200}, {NCCH_AT + 0x4000, 0x200}, {NCCH_AT + 0x5000, 0x180}};
  int k = 1 + (int)(fz_rand() % 6);
  for (int i = 0; i < k; i++) {
    uint32_t pos;
    if (fz_rand() % 8 == 0) pos = fz_rand() % IMG_SIZE;
    else { uint32_t r = fz_rand() % (sizeof R / sizeof R[0]); pos = R[r].lo + fz_rand() % R[r].len; }
    if (pos + 4 > IMG_SIZE) continue;
    static const uint32_t SPECIAL[] = {0, 0xFFFFFFFFu, 0x80000000u, 0x7FFFFFFFu, 0x00000001u, 0xFFFFFFFEu, 0x00010000u, 0x20000000u};
    if (fz_rand() % 2) img[pos] = (uint8_t)(fz_rand() % 3 == 0 ? fz_rand() : fz_rand() % 3 == 0 ? 0xFF : 0);
    else { uint32_t v = fz_rand() % 3 ? SPECIAL[fz_rand() % (sizeof SPECIAL / sizeof SPECIAL[0])] : fz_rand(); memcpy(img + (pos & ~3u), &v, 4); }
  }
}

static void test_fuzz_container(void) {
  const int ITER = getenv("FUZZ_CN") ? atoi(getenv("FUZZ_CN")) : 150;
  if (getenv("FUZZ_SEED")) fz_s ^= (uint64_t)strtoull(getenv("FUZZ_SEED"), NULL, 10) * 0x9E3779B97F4A7C15ull;
  const char *path = "build/3ds/fuzz_img.tmp";
  N3DS *n = &g_n;
  uint8_t *base = build_image(), *img = malloc(IMG_SIZE);
  int ok = 0, recusadas = 0;
  double worst = 0;
  for (int it = 0; it < ITER; it++) {
    memcpy(img, base, IMG_SIZE);
    fz_mutate_image(img);
    size_t sz = fz_rand() % 8 == 0 ? (size_t)(fz_rand() % IMG_SIZE) : IMG_SIZE;
    write_file(path, img, sz);
    clock_t ti = clock();
    char err[200] = "";
    if (!n3ds_init(n)) { CHECK(0, "fuzz do contêiner: init"); break; }
    if (ncch_parse(n, path, 0, 0, err, sizeof err)) {
      ok++;
      RomfsEntry e;
      uint8_t buf[64];
      static const char *const P[] = {"/", "/hello.txt", "/dir", "/dir/a.bin", "/nope"};
      for (size_t q = 0; q < sizeof P / sizeof P[0]; q++) if (romfs_lookup(n, P[q], &e) && !e.is_dir) romfs_read(n, &e, fz_rand() % 8, buf, sizeof buf);
      uint32_t bytes = 0;
      romfs_count(n, &bytes);
      if (ncch_load_process(n, err, sizeof err)) for (int s = 0; s < 3 && !n->exited; s++) kernel_run(n, 20000);
    } else {
      recusadas++;
      if (!err[0]) { CHECK(0, "fuzz do contêiner: imagem recusada sem mensagem (iteração %d)", it); }
    }
    n3ds_free(n);
    double dt = (double)(clock() - ti) / CLOCKS_PER_SEC;
    if (dt > worst) worst = dt;
  }
  CHECK(worst < 5.0, "fuzz do contêiner: nenhuma imagem levou mais de 5 s (a pior levou %.2f s)", worst);
  CHECK(ok + recusadas == ITER, "fuzz do contêiner: toda imagem foi aceita ou recusada (%d aceitas, %d recusadas)", ok, recusadas);
  free(base); free(img);
  remove(path);
}

/* fuzz dos pacotes IPC: comandos aleatórios (identificador, contagens, endereços válidos e inválidos, descritores de buffer) para os serviços; nenhum pode derrubar o motor ou prender o jogo */
static uint32_t fz_word(void) {
  switch (fz_rand() % 14) {
  case 0: return 0;
  case 1: return 1;
  case 2: return fz_rand() % 0x100;
  case 3: return BUF + (fz_rand() % 0x1000);                       /* um endereço mapeado (a pilha do processo) */
  case 4: return 0xFFFFFFFFu;
  case 5: return fz_rand();
  case 6: return ((fz_rand() % 0x4000) << 14) | 2;                  /* descritor de buffer estático */
  case 7: return ((fz_rand() % 0x1000) << 4) | (fz_rand() % 3 ? 0xA : 0xC) ; /* buffer mapeado, leitura ou escrita */
  case 8: return 0x80000000u;
  case 9: return 0x1F000000u + (fz_rand() % 0x10000);               /* VRAM */
  case 10: return 0x14000000u + (fz_rand() % 0x100000);             /* memória linear */
  case 11: return 0x00100000u + (fz_rand() % 0x10000);             /* código do processo */
  default: return fz_rand() % 16;
  }
}

static void test_fuzz_ipc(void) {
  const int ITER = getenv("FUZZ_IN") ? atoi(getenv("FUZZ_IN")) : 800;
  if (getenv("FUZZ_SEED")) fz_s ^= (uint64_t)strtoull(getenv("FUZZ_SEED"), NULL, 10) * 0xD6E8FEB86659FD93ull;
  static const char *const NAMES[] = {"srv:", "APT:U", "gsp::Gpu", "hid:USER", "fs:USER", "cfg:u", "ptm:u", "dsp::DSP", "ldr:ro", "y2r:u", "frd:u", "ac:u"};
  enum { NN = sizeof NAMES / sizeof NAMES[0] };
  uint8_t *img = build_image();
  put64(img + NCCH_AT + 0x4000 + 0x44, 0x1000);
  const char *path = "build/3ds/fuzz_ipc.tmp";
  write_file(path, img, IMG_SIZE);
  free(img);
  N3DS *n = &g_n;
  char err[200];
  CHECK(n3ds_init(n) && n3ds_load(n, path, err, sizeof err), "fuzz do IPC: carregar o contêiner sintético: %s", err);
  n->running = &n->thread[0];
  KObj *ses[NN];
  for (int i = 0; i < NN; i++) { ses[i] = conn(n, NAMES[i]); CHECK(ses[i] != NULL, "fuzz do IPC: o serviço %s existe", NAMES[i]); }
  double worst = 0;
  for (int it = 0; it < ITER; it++) {
    KObj *s = ses[fz_rand() % NN];
    if (!s) continue;
    uint32_t cmd[IPC_WORDS] = {0}; /* como no kernel: 64 palavras do comando e 16 dos buffers estáticos (descritor e endereço em cmd[64], cmd[65]...) */
    cmd[0] = ((fz_rand() % 3 ? fz_rand() % 0x60 : fz_rand() % 0x1000) << 16) | ((fz_rand() % 16) << 6) | (fz_rand() % 8);
    for (int k = 1; k < 24; k++) cmd[k] = fz_word();
    for (int k = 64; k < 80; k++) cmd[k] = fz_word();
    clock_t ti = clock();
    req(n, s, cmd);
    double dt = (double)(clock() - ti) / CLOCKS_PER_SEC;
    if (dt > worst) worst = dt;
  }
  CHECK(worst < 5.0, "fuzz do IPC: nenhum comando levou mais de 5 s (o pior levou %.2f s)", worst);
  n3ds_free(n);
  remove(path);
}

/* fuzz do carregador de módulos (ldr:ro): o CRS e o CRO sintéticos com palavras trocadas (deslocamentos, contagens, tabelas de símbolos e de relocação) têm de ser aceitos ou recusados,
 * sem cair nem prender o motor; o módulo aceito é descarregado de novo */
static void fz_mutate_cro(uint8_t *img) {
  static const struct { uint32_t lo, len; } R[] = {{0x80, 0x80}, {0xA0, 0x60}, {0x100, 0x20}, {0x200, 0x40}, {0x240, 0x30}, {0x280, 0x60}, {0x2A0, 0x40}, {0x300, 0x40}, {0x400, 0x20}};
  int k = 1 + (int)(fz_rand() % 5);
  for (int i = 0; i < k; i++) {
    uint32_t r = fz_rand() % (sizeof R / sizeof R[0]);
    uint32_t pos = (fz_rand() % 10 == 0 ? fz_rand() % 0x1000 : R[r].lo + fz_rand() % R[r].len) & ~3u;
    uint32_t old, v;
    memcpy(&old, img + pos, 4);
    v = fz_val(old);
    memcpy(img + pos, &v, 4);
  }
}

static void test_fuzz_cro(void) {
  const int ITER = getenv("FUZZ_RO") ? atoi(getenv("FUZZ_RO")) : 300;
  if (getenv("FUZZ_SEED")) fz_s ^= (uint64_t)strtoull(getenv("FUZZ_SEED"), NULL, 10) * 0xC2B2AE3D27D4EB4Full;
  uint8_t *img = build_image();
  put64(img + NCCH_AT + 0x4000 + 0x44, 0x1000);
  const char *path = "build/3ds/fuzz_ro.tmp";
  write_file(path, img, IMG_SIZE);
  free(img);
  static uint8_t hostbuf[0x4000] __attribute__((aligned(4096)));
  static uint8_t crs[0x1000], cro[0x1000];
  N3DS *n = &g_n;
  int aceitos = 0, recusados = 0;
  double worst = 0;
  for (int it = 0; it < ITER; it++) {
    char err[200];
    if (!n3ds_init(n) || !n3ds_load(n, path, err, sizeof err)) { CHECK(0, "fuzz do CRO: carregar o contêiner sintético: %s", err); break; }
    n->running = &n->thread[0];
    mem_map(n, SRC_CRS, hostbuf, sizeof hostbuf, PERM_R | PERM_W);
    KObj *ro = conn(n, "ldr:ro");
    build_crs(crs);
    if (getenv("FUZZ_TIMES")) write_file("build/3ds/fuzz_ro_crs_ok.bin", crs, sizeof crs);
    if (fz_rand() % 4) fz_mutate_cro(crs);
    sys_write(n, SRC_CRS, crs, sizeof crs);
    if (getenv("FUZZ_TIMES")) { write_file("build/3ds/fuzz_ro_crs.bin", crs, sizeof crs); fprintf(stderr, "  [fuzz] CRO %d\n", it); }
    clock_t ti = clock();
    uint32_t ini[IPC_WORDS] = {0x000100C2, SRC_CRS, 0x1000, CRS_AT};
    if (req(n, ro, ini) == 0) {
      build_cro(cro);
      if (getenv("FUZZ_TIMES")) write_file("build/3ds/fuzz_ro_cro_ok.bin", cro, sizeof cro);
      if (fz_rand() % 4) fz_mutate_cro(cro);
      sys_write(n, SRC_CRO, cro, sizeof cro);
      if (getenv("FUZZ_TIMES")) write_file("build/3ds/fuzz_ro_cro.bin", cro, sizeof cro);
      uint32_t lc[IPC_WORDS] ={0x000900C2, SRC_CRO, CRO_AT, 0x1000, DATA_VA, 0, 0x10, BSS_VA, 0x10, 1, 0};
      if (req(n, ro, lc) == 0) {
        aceitos++;
        uint32_t ul[IPC_WORDS] = {0x00050042, CRO_AT};
        req(n, ro, ul);
      } else recusados++;
    } else recusados++;
    double dt = (double)(clock() - ti) / CLOCKS_PER_SEC;
    if (dt > worst) worst = dt;
    n3ds_free(n);
  }
  CHECK(worst < 5.0, "fuzz do CRO: nenhum módulo levou mais de 5 s (o pior levou %.2f s)", worst);
  CHECK(aceitos > 0 && recusados > 0, "fuzz do CRO: houve módulos aceitos e recusados (%d e %d)", aceitos, recusados);
  remove(path);
}

/* fuzz da fila de comandos GX: comandos de 0x20 bytes na memória compartilhada do GSP, com identificador, endereços e tamanhos aleatórios (válidos, inválidos, enormes) */
static uint32_t fz_gx_word(void) {
  switch (fz_rand() % 11) {
  case 0: return 0;
  case 1: return 1;
  case 2: return 0x1F000000u + (fz_rand() % 0x600000);               /* VRAM */
  case 3: return 0x14000000u + (fz_rand() % 0x8000000);              /* memória linear */
  case 4: return fz_rand() % 0x1000;
  case 5: return fz_rand();
  case 6: return ((fz_rand() % 0x400) << 16) | (fz_rand() % 0x400);  /* altura e largura */
  case 7: return fz_rand() & 0x3FFFFF;
  case 8: return 0xFFFFFFFFu;
  case 9: return fz_rand() % 0x100000;
  default: return fz_rand() % 16;
  }
}

static void test_fuzz_gx(void) {
  const int ITER = getenv("FUZZ_GX") ? atoi(getenv("FUZZ_GX")) : 400;
  if (getenv("FUZZ_SEED")) fz_s ^= (uint64_t)strtoull(getenv("FUZZ_SEED"), NULL, 10) * 0xA24BAED4963EE407ull;
  uint8_t *img = build_image();
  put64(img + NCCH_AT + 0x4000 + 0x44, 0x1000);
  const char *path = "build/3ds/fuzz_gx.tmp";
  write_file(path, img, IMG_SIZE);
  free(img);
  N3DS *n = &g_n;
  char err[200];
  CHECK(n3ds_init(n) && n3ds_load(n, path, err, sizeof err), "fuzz do GX: carregar o contêiner sintético: %s", err);
  n->running = &n->thread[0];
  KObj *gsp = conn(n, "gsp::Gpu");
  KObj *gev = kobj_new(n, KT_EVENT);
  gev->reset = RESET_ONESHOT;
  uint32_t rg[IPC_WORDS] = {0x00130042, 1, 0, khandle(n, gev)};
  CHECK(req(n, gsp, rg) == 0 && n->gsp_shm, "fuzz do GX: a memória compartilhada do GSP existe");
  double worst = 0;
  for (int it = 0; it < ITER && n->gsp_shm; it++) {
    uint8_t *gq = n->gsp_shm;
    int cnt = 1 + (int)(fz_rand() % 15), idx = (int)(fz_rand() % 15);
    gq[1] = 0; gq[2] = 0;
    gq[0x800] = (uint8_t)idx; gq[0x801] = (uint8_t)cnt;
    for (int k = 0; k < cnt; k++) {
      uint32_t w[8];
      w[0] = fz_rand() % 4 == 0 ? fz_rand() : fz_rand() % 7;
      for (int j = 1; j < 8; j++) w[j] = fz_gx_word();
      memcpy(gq + 0x820 + 0x20 * ((idx + k) % 15), w, sizeof w);
    }
    clock_t ti = clock();
    uint32_t trig[IPC_WORDS] = {0x000C0000};
    req(n, gsp, trig);
    services_gsp_deliver(n);
    services_vblank(n);
    double dt = (double)(clock() - ti) / CLOCKS_PER_SEC;
    if (dt > worst) worst = dt;
  }
  CHECK(worst < 5.0, "fuzz do GX: nenhuma fila levou mais de 5 s (a pior levou %.2f s)", worst);
  n3ds_free(n);
  remove(path);
}

/* o laço do quadro (sem processo carregado: só o tempo anda), as esperas de vários objetos e os comandos de sistema que só os jogos exercitavam */
static uint64_t g_relogio;
static uint64_t relogio_falso(void) { return g_relogio += 1000; }
static int g_respiros;
static void respiro(void) { g_respiros++; }
static int g_entres;
static void entre(void) { g_entres++; }
static void test_quadro(void) {
  N3DS *n = &g_n;
  CHECK(n3ds_init(n), "init");
  n->clock_ns = relogio_falso;
  n->breathe = respiro; n->between = entre;
  uint64_t t0 = n->now, p0 = n->prof_dsp_ns;
  for (int i = 0; i < 40; i++) n3ds_run_frame(n);
  uint64_t cyc = 40ull * FRAME_CYCLES, tk = cyc / AUDIO_TICK_CYCLES;
  CHECK(n->frames == 40 && n->now - t0 == cyc, "quadro: 40 quadros avançam %llu ciclos (%llu)", (unsigned long long)cyc, (unsigned long long)(n->now - t0));
  CHECK(n->prof_dsp_ns - p0 == tk * 1000 && n->audio_next == AUDIO_TICK_CYCLES - cyc % AUDIO_TICK_CYCLES, "quadro: o som anda a cada 160 amostras, sem perder a sobra entre quadros (%llu de %llu)", (unsigned long long)(n->prof_dsp_ns - p0) / 1000, (unsigned long long)tk);
  CHECK(g_respiros >= 40 * 3 && g_respiros <= 40 * 5, "quadro: a janela tem a vez de 3 a 5 vezes por quadro (%d em 40)", g_respiros);
  n->clock_ns = NULL;
  CHECK(g_entres >= g_respiros, "quadro: a imagem que espera a hora dela é consultada mais vezes que isso (%d)", g_entres);
  g_entres = 0;
  kernel_run(n, 1);
  CHECK(g_entres > 0, "quadro: ...e também a cada pedaço da CPU, que pode levar milésimos de verdade entre dois desenhos (%d)", g_entres);
  n->breathe = n->between = NULL;
  n3ds_set_keys(n, 5);
  CHECK(n->buttons == 5, "quadro: os botões soltos do roteiro");

  mem_map(n, BUF, n->fcram + 0x300000, PAGE_SIZE, PERM_R | PERM_W);
  Thread *t = &n->thread[0];
  t->used = true; t->id = 1; t->state = TS_READY; n->running = t;
  Cpu *c = &t->cpu;
  cpu_reset(c, n);
  KObj *a = kobj_new(n, KT_EVENT), *b = kobj_new(n, KT_EVENT);
  uint32_t hs[2] = {kobj_handle(n, a), kobj_handle(n, b)};
  a->refs--; b->refs--;
  a->reset = b->reset = RESET_ONESHOT;
  sys_write(n, BUF, hs, 8);
  #define ESPERA(todos, ns) do { c->r[0] = (ns); c->r[1] = BUF; c->r[2] = 2; c->r[3] = (todos); c->r[4] = 0; kernel_svc(c, 0x25); } while (0)
  a->signaled = true;
  ESPERA(1, 0);
  CHECK(c->r[0] == 0x09401BFEu && a->signaled, "espera por todos: com um só pronto o tempo acaba e nenhum é consumido (%08X)", c->r[0]);
  ESPERA(0, 0);
  CHECK(c->r[0] == 0 && c->r[1] == 0 && !a->signaled, "espera por qualquer um: devolve o índice do pronto e o consome");
  b->signaled = true;
  ESPERA(1, 0);
  CHECK(c->r[0] == 0x09401BFEu && b->signaled, "espera por todos: só com o segundo também não");
  ESPERA(0, 0);
  CHECK(c->r[0] == 0 && c->r[1] == 1 && !b->signaled, "espera por qualquer um: o segundo");
  a->signaled = b->signaled = true;
  ESPERA(1, 0);
  CHECK(c->r[0] == 0 && !a->signaled && !b->signaled, "espera por todos: com os dois prontos consome os dois");
  ESPERA(1, 1000000000);
  CHECK(t->state == TS_WAIT, "espera por todos: sem nenhum pronto a thread dorme");
  c->r[0] = hs[0]; n->running = NULL;
  Thread *o = &n->thread[1]; /* outra thread sinaliza um evento de cada vez */
  o->used = true; o->id = 2; o->state = TS_READY; cpu_reset(&o->cpu, n); n->running = o;
  o->cpu.r[0] = hs[0]; kernel_svc(&o->cpu, 0x18);
  CHECK(t->state == TS_WAIT && a->signaled, "espera por todos: um evento só não acorda, e ele continua sinalizado");
  o->cpu.r[0] = hs[0]; kernel_svc(&o->cpu, 0x19);
  CHECK(o->cpu.r[0] == 0 && !a->signaled, "ClearEvent apaga o sinal");
  o->cpu.r[0] = 0xBAD; kernel_svc(&o->cpu, 0x19);
  CHECK(o->cpu.r[0] == 0xD8E007F7u, "ClearEvent com um handle inválido é erro (%08X)", o->cpu.r[0]);
  o->cpu.r[0] = hs[1]; kernel_svc(&o->cpu, 0x18);
  CHECK(t->state == TS_WAIT && b->signaled, "espera por todos: só com o segundo ela continua dormindo");
  o->cpu.r[0] = hs[0]; kernel_svc(&o->cpu, 0x18);
  CHECK(t->state != TS_WAIT && !a->signaled && !b->signaled, "espera por todos: com o segundo a thread acorda e os dois são consumidos (estado %d)", t->state);
  #undef ESPERA
  o->cpu.r[1] = hs[0]; kernel_svc(&o->cpu, 0x27);
  CHECK(o->cpu.r[0] == 0 && o->cpu.r[1] != hs[0] && kobj_get(n, o->cpu.r[1], KT_EVENT) == a, "DuplicateHandle: outro handle, o mesmo objeto");
  o->cpu.r[1] = 0xFFFF8001u; kernel_svc(&o->cpu, 0x27);
  CHECK(o->cpu.r[0] == 0 && kobj_get(n, o->cpu.r[1], 0) == n->process_obj, "DuplicateHandle do processo atual");
  o->cpu.r[1] = 0xBAD; kernel_svc(&o->cpu, 0x27);
  CHECK(o->cpu.r[0] == 0xD8E007F7u, "DuplicateHandle de um handle inválido é erro");
  n->running = NULL;

  uint32_t q[IPC_WORDS] = {0x00010040, 0};
  KObj *apt = conn(n, "APT:U"), *dsp = conn(n, "dsp::DSP"), *ptm = conn(n, "ptm:u"), *srv = conn(n, "srv:");
  CHECK(req(n, apt, q) == 0 && q[0] == 0x000100C2 && q[2] == 0 && q[3] == 0 && q[4] == 0 && kobj_get(n, q[5], KT_MUTEX) && kobj_get(n, q[5], KT_MUTEX)->signaled, "APT: GetLockHandle entrega o mutex, livre, na palavra 5");
  n->dsp_on = true; q[0] = 0x00010040; q[1] = 0;
  CHECK(req(n, dsp, q) == 0 && q[2] == 0, "dsp: RecvData com o som ligado");
  n->dsp_on = false; q[0] = 0x00010040; q[1] = 0;
  CHECK(req(n, dsp, q) == 0 && q[2] == 1, "dsp: RecvData com o som desligado");
  q[0] = 0x00020040; q[1] = 0;
  CHECK(req(n, dsp, q) == 0 && q[2] == 1, "dsp: RecvDataIsReady");
  q[0] = 0x00050000; CHECK(req(n, ptm, q) == 0 && q[2] == 0, "ptm: sem carregador");
  q[0] = 0x00080000; CHECK(req(n, ptm, q) == 0 && q[2] == 0, "ptm: a bateria não está carregando");
  q[0] = 0x000B0000; CHECK(req(n, srv, q) == 0 && q[2] == 0, "srv: nenhuma notificação");
  n3ds_free(n);
}

int main(void) {
  printf("== 3ds: engine_test\n");
  test_quadro();
  test_arm_fast();
  test_vfp_fast();
  test_memory();
  test_lz();
  test_container();
  test_aac();
  test_services();
  test_programs();
  test_script();
  test_shader8();
  test_fuzz_gpu();
  test_fuzz_container();
  test_fuzz_ipc();
  test_fuzz_cro();
  test_fuzz_gx();
  test_real_roms();
  conn_free_all();
  printf("%d verificações, %d falha(s)\n", checks, fails);
  return fails ? 1 : 0;
}
