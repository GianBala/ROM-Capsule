/* Testes da transferência de Pokémon (launcher/core/pkm*.c e transfer.c) sem ROM nem save de verdade: ROMs e saves sintéticos no formato dos jogos, montados aqui com números inventados.
 * A comparação com os jogos reais é feita à parte, com as ROMs do usuário (docs/levantamento-conexao-3ds-2026-12-24.md, seção 3.4).
 * Uso: pkm_test [PASTA_TEMPORARIA] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "../core/lang.h"
#include "../core/pkmsign.h"
#include "../core/plat.h"
#include "../core/saves.h"
#include "../core/spawn.h"
#include "../core/pkmview.h"
#include "../core/pkmfront.h"
#include "../core/transfer.h"
#include "pkm_key.h"

static int g_falhas = 0, g_checks = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_falhas++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static char T[512];
static const char *P(const char *n) { static char b[8][1024]; static int i; i = (i + 1) & 7; snprintf(b[i], sizeof b[i], "%s/%s", T, n); return b[i]; }

static void p16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p16(p, v & 0xFFFF); p16(p + 2, v >> 16); }
static uint16_t g16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t g32(const uint8_t *p) { return g16(p) | (uint32_t)g16(p + 2) << 16; }
static uint32_t rng_s = 1;
static uint32_t rng(void) { rng_s ^= rng_s << 13; rng_s ^= rng_s >> 17; rng_s ^= rng_s << 5; return rng_s; }

/* um buffer que cresce */
typedef struct { uint8_t *d; size_t n, cap; } B;
static void poe(B *b, const void *d, size_t n) {
  if (b->n + n > b->cap) { b->cap = (b->n + n) * 2 + 64; b->d = realloc(b->d, b->cap); }
  if (n) { if (d) memcpy(b->d + b->n, d, n); else memset(b->d + b->n, 0, n); }
  b->n += n;
}
static void u32(B *b, uint32_t v) { uint8_t x[4]; p32(x, v); poe(b, x, 4); }
static void u16_(B *b, unsigned v) { uint8_t x[2]; p16(x, v); poe(b, x, 2); }
static void alinha(B *b, size_t a) { while (b->n % a) poe(b, NULL, 1); }
static void grava(const char *path, const B *b) { FILE *f = pkn_fopen(path, "wb"); if (!f || (b->n && fwrite(b->d, 1, b->n, f) != b->n)) { printf("não gravei %s\n", path); exit(2); } fclose(f); }
static B le(const char *path) { uint64_t n; B b = {0}; if (pkn_file_size(path, &n)) return b; poe(&b, NULL, (size_t)n + 1); b.n = (size_t)n; FILE *f = pkn_fopen(path, "rb"); if (!f || fread(b.d, 1, b.n, f) != b.n) exit(2); fclose(f); return b; }
static int iguais(const B *a, const B *b) { return a->n == b->n && !memcmp(a->d, b->d, a->n); }

/* ---- ROMs sintéticas */
typedef struct { char path[16]; B b; } Arq;
static void narc(B *o, const B *f, int n) {
  B x = {0}; uint32_t p = 0;
  poe(&x, "NARC\xFE\xFF\x00\x01\0\0\0\0\x10\0\x03\0" "BTAF", 20); u32(&x, 12 + 8 * (uint32_t)n); u32(&x, (uint32_t)n);
  for (int i = 0; i < n; i++) { u32(&x, p); p += (uint32_t)f[i].n; u32(&x, p); p = (p + 3) & ~3u; }
  poe(&x, "BTNF\x10\0\0\0\x04\0\0\0\0\0\x01\0GMIF", 20); u32(&x, p + 8);
  for (int i = 0; i < n; i++) { poe(&x, f[i].d, f[i].n); alinha(&x, 4); }
  *o = x;
}
static void garc(B *o, const B *f, int n) {
  B x = {0}; uint32_t p = 0, h = 0x1C, base = h + 12 + 4 * (uint32_t)n + 12 + 16 * (uint32_t)n + 12;
  poe(&x, "CRAG", 4); u32(&x, h); poe(&x, "\xFF\xFE\0\x04", 4); u32(&x, 4); u32(&x, base); u32(&x, 0); u32(&x, 0);
  poe(&x, "OTAF", 4); u32(&x, 12 + 4 * (uint32_t)n); u16_(&x, (unsigned)n); u16_(&x, 0xFFFF);
  for (int i = 0; i < n; i++) u32(&x, 16 * (uint32_t)i);
  poe(&x, "BTAF", 4); u32(&x, 12 + 16 * (uint32_t)n); u32(&x, (uint32_t)n);
  for (int i = 0; i < n; i++) { u32(&x, 1); u32(&x, p); p += (uint32_t)f[i].n; u32(&x, p); u32(&x, (uint32_t)f[i].n); }
  poe(&x, "BMIF", 4); u32(&x, 12); u32(&x, p);
  for (int i = 0; i < n; i++) poe(&x, f[i].d, f[i].n);
  *o = x;
}
static void libera(B *f, int n) { for (int i = 0; i < n; i++) free(f[i].d); }

/* dados inventados: a espécie s tem as habilidades s%150+1 e s%149+2 (a oculta, s%100+1), amizade 70 e curva de experiência s%6 */
/* os tipos: o número que cada geração usa e, na mesma posição, o que o núcleo tem de responder (PKN_TYPE_*) */
static const uint8_t CRU[8][19] = {{0}, {0, 1, 2, 3, 4, 5, 7, 8, 20, 21, 22, 23, 24, 25, 26}, {0, 1, 2, 3, 4, 5, 7, 8, 9, 19, 20, 21, 22, 23, 24, 25, 26, 27}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17},
  {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17}};
static const uint8_t VALE[8][19] = {{0}, {0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 18, 9, 10, 11, 12, 13, 14, 15, 16}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 18, 9, 10, 11, 12, 13, 14, 15, 16}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 18, 9, 10, 11, 12, 13, 14, 15, 16},
  {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17}};
static const int NTIPO[8] = {1, 15, 18, 18, 18, 17, 18, 18};
static uint8_t cru(int gen, int i) { return CRU[gen][(i - 1 + NTIPO[gen]) % NTIPO[gen]]; } /* os golpes 1 e 2 são Normal e Lutador, como nos jogos */
/* os ícones dos itens: só o primeiro azulejo tem cor, a do número do item, e o segundo ponto dele fica vazio */
static B item_ds(int n) {
  static B f[1400]; B o; memset(f, 0, sizeof f);
  for (int i = 0; i < n + 2; i++) {
    poe(&f[2 * i], NULL, 0x30 + 512); memcpy(f[2 * i].d, "RGCN", 4); memset(f[2 * i].d + 0x30, (i % 15 + 1) * 17, 32); f[2 * i].d[0x30] &= 15;
    poe(&f[2 * i + 1], NULL, 0x28 + 512); memcpy(f[2 * i + 1].d, "RLCN", 4); for (int k = 0; k < 16; k++) p16(f[2 * i + 1].d + 0x28 + 2 * k, (unsigned)k | (unsigned)(i % 32) << 5 | (unsigned)(i / 32) << 10);
  }
  narc(&o, f, 2 * n + 4); libera(f, 2 * n + 4); return o;
}
static void pessoal(uint8_t *p, int s) { p[6] = (uint8_t)(s % 17); p[7] = (uint8_t)(s * 3 % 17); p[0x12] = s == 29 ? 254 : s > 149 ? 255 : 127; p[0x14] = 70; p[0x15] = (uint8_t)(s % 6); p[0x18] = (uint8_t)(s % 150 + 1); p[0x19] = (uint8_t)(s % 149 + 2); p[0x1A] = (uint8_t)(s % 100 + 1); p[0x20] = 1; }
static void nome_de(int s, int lang, char *o) { snprintf(o, 13, "Esp%d-%d", s % 1000, lang % 10); }
static int bolso5(int i) { return i >= 149 && i <= 212 ? PKN_POCKET_BERRIES : i >= 17 && i <= 54 ? PKN_POCKET_MEDICINE : i >= 328 && i <= 425 ? PKN_POCKET_TM : i >= 428 && i <= 484 ? PKN_POCKET_KEY : PKN_POCKET_ITEMS; }
static const char *const LISTA[PKN_TXTS] = {"Especie", "Item", "Habilidade", "Natureza", "Golpe", "Lugar", "Troca", "Evento", "Pessoa"};
static void linha_de(int kind, int i, int lang, char *o) { if (kind < 0) nome_de(i, lang, o); else snprintf(o, 16, "%s %d", LISTA[kind], i % 1000); }
static B texto(int cnt, int lang, int kind) { /* kind < 0: os nomes das espécies com o idioma; senão, a lista PKN_TXT_* */
  B x = {0}; uint32_t o = 4 + 8 * (uint32_t)cnt;
  u16_(&x, 1); u16_(&x, (unsigned)cnt); u32(&x, 0); u32(&x, 0); u32(&x, 16); u32(&x, 0);
  for (int i = 0; i < cnt; i++) { char s[16]; linha_de(kind, i, lang, s); u32(&x, o); u16_(&x, (unsigned)strlen(s) + 1); u16_(&x, 0); o += 2 * (uint32_t)(strlen(s) + 1); }
  for (int i = 0; i < cnt; i++) {
    char s[16]; linha_de(kind, i, lang, s); uint16_t q = (uint16_t)(0x7C89 + i * 0x2983);
    for (size_t j = 0; j <= strlen(s); j++) { u16_(&x, (uint8_t)s[j] ^ q); q = (uint16_t)(q << 3 | q >> 13); }
  }
  return x;
}
static B lz_literal(const B *f) { /* LZ11 só com literais: qualquer descompressor aceita */
  B x = {0}; uint8_t h[4] = {0x11, (uint8_t)f->n, (uint8_t)(f->n >> 8), (uint8_t)(f->n >> 16)};
  poe(&x, h, 4);
  for (size_t i = 0; i < f->n; i++) { if (i % 8 == 0) poe(&x, "", 1); poe(&x, f->d + i, 1); }
  return x;
}

/* ---- saves sintéticos */
static uint16_t crc_a(const uint8_t *d, size_t n) { uint16_t c = 0xFFFF; while (n--) { c ^= (uint16_t)(*d++ << 8); for (int k = 0; k < 8; k++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1); } return c; }
static uint16_t crc_b(const uint8_t *d, size_t n) { uint16_t c = 0xFFFF; while (n--) { c ^= *d++; for (int k = 0; k < 8; k++) c = (uint16_t)(c & 1 ? c >> 1 ^ 0xA001 : c >> 1); } return (uint16_t)~c; }
static void fecha5(uint8_t *d, int b2) { /* as somas do save do DS, escritas de forma independente do núcleo */
  uint32_t F = b2 ? 0x25F00 : 0x23F00, N = b2 ? 0x26000 : 0x24000; int nb = b2 ? 74 : 70;
  for (int i = 0; i <= 26; i++) {
    uint32_t o = i == 0 ? 0 : i == 26 ? (b2 ? 0x21400 : 0x21600) : i == 25 ? 0x18400 : 0x400 + 0x1000 * (uint32_t)(i - 1), l = i == 0 ? 0x3E0 : i == 26 ? (b2 ? 0x4DC : 0x4D4) : i == 25 ? (b2 ? 0x9EC : 0x9C0) : 0xFF0;
    uint16_t c = crc_a(d + o, l); p16(d + o + l + 2, c); p16(d + F + 2 * (i < 26 ? i : b2 ? 54 : 55), c);
  }
  p16(d + F + (b2 ? 0xA2 : 0x9A), crc_a(d + F, (size_t)nb * 2));
  memcpy(d + N, d, N);
}
static void selo5(const uint8_t *u, uint8_t *e) { /* fecha um Pokémon da geração 5: embaralha na ordem 0,1,2,3 (o PID é escolhido para isso) e cifra */
  unsigned c = 0; memcpy(e, u, 136); for (int i = 8; i < 136; i += 2) c += g16(u + i);
  p16(e + 6, c & 0xFFFF); uint32_t s = c & 0xFFFF; for (int i = 8; i < 136; i += 2) { s = s * 0x41C64E6Du + 0x6073u; e[i] ^= (uint8_t)(s >> 16); e[i + 1] ^= (uint8_t)(s >> 24); }
}
static void mon5(uint8_t *u, int sp, int item) {
  memset(u, 0, 136);
  p32(u, 0x12340000u | (rng() & 0x1FFF)); /* bits 13 a 17 zerados: a ordem natural das partes */
  p16(u + 8, (unsigned)sp); p16(u + 0xA, (unsigned)item); p16(u + 0xC, 11111); p16(u + 0xE, 22222); p32(u + 0x10, 8000); u[0x14] = 200; u[0x15] = (uint8_t)(sp % 150 + 1); u[0x17] = 2;
  u[0x18] = 255; u[0x19] = 100; p16(u + 0x28, 33); p16(u + 0x2A, 45); u[0x30] = 3; u[0x34] = 3; p32(u + 0x38, 0x1FFFFFFF); u[0x40] = 2; u[0x41] = 3; u[0x5F] = 21; p32(u + 0x3C, 7);
  static const char n[] = "NIDO"; for (int i = 0; i < 4; i++) p16(u + 0x48 + 2 * i, (unsigned)n[i]); p16(u + 0x50, 0x246D); p16(u + 0x52, 0xFFFF);
  p16(u + 0x68, 'A'); p16(u + 0x6A, 0xFFFF); memcpy(u + 0x78, "\x0B\x03\x04\x0B\x03\x05\x01\x02\x03\x04", 10); u[0x83] = 4; u[0x84] = 0x90;
}
#include "pkm_old.h"
#include "pkm_gb.h"

static void rom_ds(const char *path, const char *code, int b2) {
  int per = b2 ? 76 : 60, n = b2 ? 711 : 669;
  B f[720] = {0}, pers, itens;
  for (int i = 0; i < n; i++) { poe(&f[i], NULL, i == n - 1 ? 1300 : (size_t)per); if (i && i < n - 1) pessoal(f[i].d, i); }
  f[201].d[0x20] = 28; f[412].d[0x20] = 3; p16(f[412].d + 0x1E, 33); f[493].d[0x20] = 17; f[646].d[0x20] = b2 ? 3 : 1; p16(f[646].d + 0x1E, 58); /* as formas com ícone próprio */
  narc(&pers, f, n); libera(f, 720); memset(f, 0, sizeof f);
  for (int i = 0; i < 627; i++) { /* o bolso está nos bits 7 a 9 da palavra em 8 */
    poe(&f[i], NULL, 36); p16(f[i].d + 8, (unsigned)bolso5(i) << 7 | 0x1F);
  }
  narc(&itens, f, 627); libera(f, 720);
  /* os textos e os ícones (cada ícone tem uma cor só, a do seu número, e um ponto no canto para se ver a orientação) */
  static const int TX[2][PKN_TXTS] = {{70, 54, 182, 24, 203, 89, 92, 90, 91}, {90, 64, 374, 27, 403, 109, 112, 110, 111}}, QT[PKN_TXTS] = {652, 639, 165, 25, 560, 117, 14, 50, 3};
  static B g[1520]; B textos, icones; int nt_ = b2 ? 404 : 204, base = b2 ? 8 : 7, ni = b2 ? 751 : 712;
  memset(g, 0, sizeof g);
  for (int i = 0; i < nt_; i++) poe(&g[i], "vazio", 5);
  for (int k = 0; k < PKN_TXTS; k++) { free(g[TX[b2][k]].d); g[TX[b2][k]] = texto(QT[k], 2, k); }
  narc(&textos, g, nt_); libera(g, nt_); memset(g, 0, sizeof g);
  poe(&g[0], NULL, 0x28 + 96); memcpy(g[0].d, "RLCN", 4);
  for (int i = 0; i < 48; i++) p16(g[0].d + 0x28 + 2 * i, (unsigned)(i % 16) | (unsigned)(i * 7 % 32) << 5 | (unsigned)(i / 16 * 15) << 10);
  for (int i = 1; i < base; i++) poe(&g[i], "RNAN", 4);
  for (int i = 0; i < ni; i++) for (int s = 0; s < (i == 521 ? 2 : 1); s++) {
    B *o = &g[base + 2 * i + s]; poe(o, NULL, 0x30 + 1024); memcpy(o->d, "RGCN", 4);
    memset(o->d + 0x30, ((i + s) % 15 + 1) * 17, 1024); o->d[0x30] = 0;
  }
  narc(&icones, g, base + 2 * ni); libera(g, base + 2 * ni);
  static const uint8_t PAL[24] = {0x00, 0x11, 0x11, 0x11, 0, 0, 0, 0, 0x22, 0x22, 0x11, 0x11, 0, 0x11, 0x22, 0x22, 0, 0, 0, 0x22, 0x11, 0, 0, 0x22};
  B arm = {0}; poe(&arm, NULL, 0x800); memcpy(arm.d + 0x100, PAL, 24); arm.d[0x100 + 521] = 0x21; /* macho 1, fêmea 2 */
  arm.d[0x100 + (b2 ? 685 : 650)] = 0x11; arm.d[0x100 + (b2 ? 686 : 651)] = 0x22;
  alinha(&arm, 4); for (int i = 0; i < 700; i++) u16_(&arm, (unsigned)i); /* uma lista parecida, que não é a certa */
  u16_(&arm, 1254); u16_(&arm, 1255); for (int i = 1; i < 627; i++) { u16_(&arm, 2 * (unsigned)i); u16_(&arm, 2 * (unsigned)i + 1); } poe(&arm, NULL, 64); /* os últimos bytes são o rodapé da compressão: zero = sem */
  ArqN a[7] = {{"a/0/0/2", textos}, {"a/0/0/7", icones}, {"a/0/1/6", pers}, {"a/0/2/4", itens}, {"a/0/2/1", golpes5()}, {"dl_rom/child_r_eng.srl", filho5()}, {"a/0/2/5", item_ds(627)}};
  rom_nds(path, code, a, 7, &arm, NULL); free(arm.d);
}

static void no16(B *b, const char *s) { for (; *s; s++) u16_(b, (uint8_t)*s); alinha(b, 4); }
static void rom_3ds(const char *path, const char *code, PknGroup g, int embutida) {
  static const struct { const char *per, *mov; int size, n, mx, txt, first, idx; } C[] = {[PKN_G_XY] = {"a/2/1/8", "a/2/1/2", 64, 799, 721, 7, 2, 80}, [PKN_G_ORAS] = {"a/1/9/5", "a/1/8/9", 80, 826, 721, 7, 1, 98},
    [PKN_G_SM] = {"a/0/1/7", "a/0/1/1", 84, 960, 802, 3, 0, 55}, [PKN_G_USUM] = {"a/0/1/7", "a/0/1/1", 84, 972, 807, 3, 0, 60}};
  static Arq a[16]; int na = 0; B f[720] = {0}, m = {0};
  memset(a, 0, sizeof a);
  poe(&f[0], NULL, 8); poe(&f[1], NULL, (size_t)(C[g].n * C[g].size));
  for (int i = 1; i <= C[g].mx; i++) pessoal(f[1].d + i * C[g].size, i);
  snprintf(a[na].path, 16, "%s", C[g].per); garc(&a[na++].b, f, 2); libera(f, 2); memset(f, 0, sizeof f);
  snprintf(a[na].path, 16, "%s", C[g].mov);
  if (g == PKN_G_XY) { for (int i = 0; i < 618; i++) { poe(&f[i], NULL, 36); f[i].d[0] = cru(6, i); f[i].d[5] = (uint8_t)(i % 8 * 5 + 5); } garc(&a[na++].b, f, 618); libera(f, 618); }
  else {
    poe(&m, "WD", 2); u16_(&m, 720); for (int i = 0; i <= 720; i++) u32(&m, 4 + 4 * 721 + 36 * (uint32_t)i);
    for (int i = 0; i < 720; i++) { poe(&m, NULL, 36); m.d[m.n - 36] = cru(6, i); m.d[m.n - 31] = (uint8_t)(i % 8 * 5 + 5); }
    garc(&a[na++].b, &m, 1); free(m.d);
  }
  memset(f, 0, sizeof f);
  if (pkn_group_gen(g) == 6) { /* os itens, com o bolso */
    static B x[776]; int nx = g == PKN_G_XY ? 718 : 776; memset(x, 0, sizeof x);
    for (int i = 0; i < nx; i++) { poe(&x[i], NULL, 36); p16(x[i].d + 8, (unsigned)bolso5(i) << 7 | 0x1F); }
    snprintf(a[na].path, 16, "%s", g == PKN_G_XY ? "a/2/2/0" : "a/1/9/7"); garc(&a[na++].b, x, nx); libera(x, nx);
  }
  static const int LG[] = {1, 1, 2, 3, 4, 5, 7, 8};
  for (int j = 1; j < 8; j++) {
    int cnt = C[g].mx + 10; B t = texto(cnt, LG[j], -1), z = j & 1 ? lz_literal(&t) : t; /* metade dos arquivos vem comprimida */
    for (int i = 0; i < 120; i++) { memset(&f[i], 0, sizeof f[i]); poe(&f[i], "vazio", 5); }
    free(f[C[g].idx].d); f[C[g].idx] = z;
    static const int TX[][PKN_TXTS] = {[PKN_G_XY] = {80, 98, 34, 47, 14, 72, 68, 70, 69}, [PKN_G_ORAS] = {98, 116, 37, 51, 15, 90, 85, 87, 86}, [PKN_G_SM] = {55, 36, 96, 87, 113, 67, 70, 68, 69}, [PKN_G_USUM] = {60, 40, 101, 92, 118, 72, 75, 73, 74}};
    if (j == 2) for (int k = 1; k < PKN_TXTS; k++) { free(f[TX[g][k]].d); f[TX[g][k]] = texto((const int[PKN_TXTS]){0, 700, 234, 26, 618, 350, 17, 50, 4}[k], 2, k); }
    snprintf(a[na].path, 16, "a/0/%d/%d", C[g].txt % 10, (C[g].first + j) % 10); garc(&a[na++].b, f, 120); libera(f, 120);
    if (z.d != t.d) free(t.d);
  }
  /* os ícones: o arquivo n é da espécie n; depois as formas da 201 e da 412, e por último o ovo. Geração 6: paleta e índices; 7: cores diretas, deitado */
  static B ic[900]; int ni = C[g].mx + 1 + 27 + 2 + 1, g7 = pkn_group_gen(g) == 7;
  memset(ic, 0, sizeof ic);
  for (int i = 0; i < ni; i++) {
    unsigned cor = (unsigned)(i % 31 + 1) << 11 | (unsigned)(i * 5 % 32) << 6 | (unsigned)(i * 11 % 32) << 1 | 1; B x = {0};
    if (g7) for (int q = 0; q < 2048 + 20; q++) u16_(&x, q ? cor : 0);
    else { u16_(&x, 2); u16_(&x, 2); u16_(&x, 0); u16_(&x, cor); poe(&x, NULL, 1024 + 40); memset(x.d + 8, 0x11, 1024); x.d[8] = 0x01; }
    if (i & 1) { ic[i] = lz_literal(&x); free(x.d); } else ic[i] = x;
  }
  snprintf(a[na].path, 16, "%s", g == PKN_G_XY ? "a/0/9/3" : g == PKN_G_ORAS ? "a/0/9/1" : "a/0/6/2"); garc(&a[na++].b, ic, ni); libera(ic, ni);
  memset(ic, 0, sizeof ic); /* os itens, no mesmo formato: o arquivo n é do item n + 1, e o último é o vazio */
  for (int i = 0; i < 701; i++) {
    unsigned cor = (unsigned)(i % 31 + 1) << 11 | (unsigned)(i * 5 % 32) << 6 | (unsigned)(i * 11 % 32) << 1 | 1; B x = {0};
    if (g7) for (int q = 0; q < 1024 + 20; q++) u16_(&x, q < 64 && q != 1 && i < 700 ? cor : 0);
    else { u16_(&x, 2); u16_(&x, 2); u16_(&x, 0); u16_(&x, cor); poe(&x, NULL, 512 + 40); if (i < 700) { memset(x.d + 8, 0x11, 32); x.d[8] = 0x10; } }
    if (i & 1) { ic[i] = lz_literal(&x); free(x.d); } else ic[i] = x;
  }
  snprintf(a[na].path, 16, "%s", g == PKN_G_XY ? "a/0/9/4" : g == PKN_G_ORAS ? "a/0/9/2" : "a/0/6/1"); garc(&a[na++].b, ic, 701); libera(ic, 701);
  /* RomFS: raiz, "a", e uma pasta por nível; os metadados guardam só o que o leitor usa (irmã, primeira filha, primeiro arquivo) */
  struct { char p[16]; uint32_t off, pai, irma, filha, arq; } D[40] = {0}; int nd = 1; struct { uint32_t off, irmao, dir; int i; } F[16]; B dm = {0}, fm = {0}, da = {0};
  D[0].irma = D[0].filha = D[0].arq = 0xFFFFFFFF;
  for (int i = 0; i < na; i++) for (char *q = a[i].path; (q = strchr(q, '/')); q++) {
    char p[16]; snprintf(p, sizeof p, "%.*s", (int)(q - a[i].path), a[i].path); int k = 0;
    while (k < nd && strcmp(D[k].p, p)) k++;
    if (k == nd) { memcpy(D[nd].p, p, 16); D[nd].irma = D[nd].filha = D[nd].arq = 0xFFFFFFFF; nd++; }
  }
  for (int i = 0; i < nd; i++) { D[i].off = (uint32_t)dm.n; const char *b = strrchr(D[i].p, '/'); b = b ? b + 1 : D[i].p; poe(&dm, NULL, 24); p32(dm.d + D[i].off + 20, 2 * (uint32_t)strlen(b)); no16(&dm, b); }
  for (int i = 1; i < nd; i++) { char p[16]; memcpy(p, D[i].p, 16); char *b = strrchr(p, '/'); if (b) *b = 0; else *p = 0; int k = 0; while (strcmp(D[k].p, p)) k++; D[i].pai = D[k].off; D[i].irma = D[k].filha; D[k].filha = D[i].off; }
  for (int i = 0; i < na; i++) {
    char p[16]; memcpy(p, a[i].path, 16); char *b = strrchr(p, '/'); *b++ = 0; int k = 0; while (strcmp(D[k].p, p)) k++;
    F[i].off = (uint32_t)fm.n; poe(&fm, NULL, 32); p32(fm.d + F[i].off, D[k].off); p32(fm.d + F[i].off + 4, D[k].arq); D[k].arq = F[i].off;
    alinha(&da, 16); p32(fm.d + F[i].off + 8, (uint32_t)da.n); p32(fm.d + F[i].off + 16, (uint32_t)a[i].b.n); poe(&da, a[i].b.d, a[i].b.n);
    p32(fm.d + F[i].off + 28, 2 * (uint32_t)strlen(b)); no16(&fm, b); free(a[i].b.d);
  }
  for (int i = 0; i < nd; i++) { p32(dm.d + D[i].off, D[i].pai); p32(dm.d + D[i].off + 4, D[i].irma); p32(dm.d + D[i].off + 8, D[i].filha); p32(dm.d + D[i].off + 12, D[i].arq); }
  /* o código: a tabela de formas e, na geração 7, a chave (a de teste) */
  B c = {0};
  poe(&c, NULL, 0x1000);
  if (pkn_group_gen(g) == 6) { static const uint16_t t6[][3] = {{201, 28, 0}, {386, 4, 0}, {412, 3, 0}, {487, 2, 0}, {550, 2, 0}, {585, 4, 0}, {479, 6, 0}, {493, 18, 0}, {649, 5, 0}, {422, 2, 0}, {423, 2, 0}, {666, 20, 0}, {669, 5, 0}, {670, 6, 0}, {676, 10, 0}, {0, 0, 0}}; for (size_t i = 0; i < 16; i++) for (int j = 0; j < 3; j++) u16_(&c, t6[i][j]); }
  else { static const uint16_t t7[][2] = {{3, 2}, {6, 3}, {9, 2}, {15, 2}, {201, 28}, {386, 4}, {412, 3}, {422, 2}, {423, 2}, {479, 6}, {487, 2}, {493, 18}, {550, 2}, {585, 4}, {649, 5}, {666, 20}, {669, 5}, {676, 10}, {151, 251}}; for (size_t i = 0; i < 19; i++) for (int j = 0; j < 2; j++) u16_(&c, t7[i][j]); }
  alinha(&c, 4);
  size_t fo = c.n; for (int i = 0; i < 28; i++) u16_(&c, i ? (unsigned)(C[g].mx + i) : 201); for (int i = 0; i < 3; i++) u16_(&c, i ? (unsigned)(C[g].mx + 27 + i) : 412);
  alinha(&c, 4);
  for (int i = 1; i <= C[g].mx; i++) { /* macho e fêmea; a lista das formas (o código fica em 0x100000) e quantas são */
    int q = i == 201 ? 28 : i == 412 ? 3 : 0;
    u16_(&c, (unsigned)i); u16_(&c, i == 521 ? 522 : (unsigned)i); u32(&c, q ? 0x100000 + (uint32_t)fo + (i == 412 ? 56 : 0) : 0); u32(&c, 0); u16_(&c, (unsigned)q); u16_(&c, 0);
  }
  for (int i = 0; i < 800; i++) u32(&c, (uint32_t)i); /* uma lista parecida, que não é a certa */
  for (int i = 0; i < 700; i++) u32(&c, i ? (uint32_t)i - 1 : 700);
  poe(&c, NULL, 0x103); poe(&c, TEST_PRIV, sizeof TEST_PRIV); poe(&c, NULL, 0x51); poe(&c, TEST_PUB, sizeof TEST_PUB); alinha(&c, 512);
  B r = {0};
  if (embutida) { poe(&r, NULL, 777); memcpy(r.d, "MZ", 2); } /* o executável montado: motor + ROM + trailer */
  size_t z = r.n;
#define NCCH (z + 0x4000)
  poe(&r, NULL, 0x4000 + 0x200 + 0x800); memcpy(r.d + z + 0x100, "NCSD", 4); p32(r.d + z + 0x120, 0x20);
  while ((r.n - z) % 512) poe(&r, NULL, 1);
  p32(r.d + NCCH + 0x1A0, (uint32_t)((r.n - NCCH) / 512));
  size_t ex = r.n; poe(&r, NULL, 0x200); memcpy(r.d + ex, ".code", 5); p32(r.d + ex + 12, (uint32_t)c.n); poe(&r, c.d, c.n);
  p32(r.d + NCCH + 0x1A4, (uint32_t)((r.n - ex + 511) / 512)); memcpy(r.d + NCCH + 0x118, "\0\x5E\x05\0\0\0\4", 8); memcpy(r.d + NCCH + 0x400, r.d + NCCH + 0x118, 8); /* o ID do programa, repetido no ExHeader */
  p32(r.d + NCCH + 0x1B0, (uint32_t)((r.n - NCCH) / 512));
  size_t fs = r.n; poe(&r, NULL, 0x1000); memcpy(r.d + fs, "IVFC", 4); p32(r.d + fs + 8, 0x20); p32(r.d + fs + 0x4C, 12);
  size_t l3 = r.n; poe(&r, NULL, 0x28); uint32_t o = 0x28;
  p32(r.d + l3 + 0x0C, o); p32(r.d + l3 + 0x10, (uint32_t)dm.n); o += (uint32_t)dm.n; p32(r.d + l3 + 0x1C, o); p32(r.d + l3 + 0x20, (uint32_t)fm.n); o += (uint32_t)fm.n; p32(r.d + l3 + 0x24, o);
  poe(&r, dm.d, dm.n); poe(&r, fm.d, fm.n); poe(&r, da.d, da.n);
  memcpy(r.d + NCCH + 0x100, "NCCH", 4); snprintf((char *)r.d + NCCH + 0x150, 16, "CTR-P-%s", code); r.d[NCCH + 0x18F] = 4;
  if (embutida) { uint32_t n = (uint32_t)(r.n - z); poe(&r, "PKNPACK1", 8); u32(&r, n); u32(&r, 0); poe(&r, "3ds\0\0\0\0\0" "0123456789abcde", 24); }
  grava(path, &r);
  free(r.d); free(c.d); free(dm.d); free(fm.d); free(da.d);
}

#define NMON 12
static const int SP[NMON] = {1, 412, 25, 493, 550, 151, 649, 29, 500, 646, 133, 201}, IT[NMON] = {0, 0, 200, 300, 1, 20, 0, 330, 0, 0, 1, 0};
static void save_ds(const char *path, int b2, int nacional) {
  B b = {0}; poe(&b, NULL, 0x80000); uint8_t u[136];
  for (int i = 0; i < 720; i++) pkn_mon5_empty(b.d + 0x400 + 0x1000 * (i / 30) + 136 * (i % 30));
  if (!g_vazio) for (int i = 0; i < NMON; i++) {
    mon5(u, SP[i], IT[i]);
    if (SP[i] == 412) u[0x40] = 2 | 2 << 3; /* Burmy de lixo */
    if (SP[i] == 493) u[0x40] = 4 | 5 << 3; /* a forma vem do item */
    if (SP[i] == 646) u[0x40] = 4 | 1 << 3; /* Kyurem fundido */
    if (SP[i] == 133) p32(u + 0x38, 0x5FFFFFFF); /* ovo */
    if (SP[i] == 500) p32(u + 0x38, 0x9FFFFFFF); /* com apelido */
    if (SP[i] == 25) { char s[16]; nome_de(25, 2, s); int k = 0; for (; s[k]; k++) p16(u + 0x48 + 2 * k, (unsigned)(s[k] >= 'a' && s[k] <= 'z' ? s[k] - 32 : s[k])); p16(u + 0x48 + 2 * k, 0xFFFF); } /* veio da geração 4: o nome da espécie todo em maiúsculas */
    if (SP[i] == 29) { uint32_t x = 11111 ^ 22222; p32(u, (x ^ 0x1234 ^ 9u) << 16 | 0x1234); if (((g16(u) | (uint32_t)g16(u + 2) << 16) >> 13 & 31) % 24) p32(u, (x ^ 0x0011 ^ 9u) << 16 | 0x0011); } /* valor de brilho 9 */
    selo5(u, b.d + 0x400 + 0x1000 * (i / 10) + 136 * (i % 10));
  }
  for (int i = 0; i < 24; i++) for (int j = 0; j < 4; j++) p16(b.d + 4 + 40 * i + 2 * j, (unsigned)"Cxa\xFF"[j] | (j == 3 ? 0xFF00 : 0));
  p16(b.d + 0x18400, 1); p16(b.d + 0x18402, 998); /* o item 1 aceita só mais um */
  p32(b.d + (b2 ? 0x21400 : 0x21600), 0xBEEFCAFE); p32(b.d + (b2 ? 0x21404 : 0x21604), (uint32_t)nacional);
  fecha5(b.d, b2); grava(path, &b); free(b.d);
}
static const struct { uint32_t n, tr, menu; int blocos, bit; } S3[] = {[PKN_G_XY] = {0x65600, 0x14000, 0x17A00, 55, 1}, [PKN_G_ORAS] = {0x76000, 0x14000, 0x18400, 58, 1}, [PKN_G_SM] = {0x6BE00, 0x1200, 0x4200, 37, 17}, [PKN_G_USUM] = {0x6CC00, 0x1400, 0x462C, 39, 16}};
static void save_3ds(const char *path, PknGroup g, int dex) {
  B b = {0}; uint32_t n = S3[g].n; int nb = S3[g].blocos;
  poe(&b, "PFS3", 4); u32(&b, 2); u32(&b, 2); poe(&b, "4:", 2); u32(&b, 1); u32(&b, 12); poe(&b, NULL, 12); u32(&b, 6); poe(&b, "4:main", 6); u32(&b, 0); u32(&b, n);
  size_t o = b.n; poe(&b, NULL, n); uint8_t *m = b.d + o;
  memcpy(m + n - 0x1F0, "FEEB", 4);
  uint32_t off = 0; int g7 = pkn_group_gen(g) == 7;
  m[S3[g].tr + 5] = 1; m[S3[g].tr + (g7 ? 0x2F : 0x27)] = 49; p16(m + S3[g].tr + (g7 ? 0x38 : 0x48), 'Z');
  uint8_t nada[232] = {0}; uint32_t cx = g == PKN_G_XY ? 0x22600 : g == PKN_G_ORAS ? 0x33000 : g == PKN_G_SM ? 0x4E00 : 0x5200;
  for (int i = 0; i < 900; i++) if (i / 30 % 2 == 0) pkn_mon67_seal(nada, m + cx + 232 * i); /* a vaga vazia como o jogo a grava; nas outras caixas, só zeros */
  if (dex) p32(m + S3[g].menu, 1u << S3[g].bit);
  for (int i = 0; i < nb; i++) {
    uint32_t len = i == 35 ? n - 0x200 - 0x200 * (uint32_t)(nb - 1) : 0x200;
    uint8_t *e = m + n - 0x1EC + 8 * i;
    p32(e, len); p16(e + 4, (unsigned)i); p16(e + 6, g7 ? crc_b(m + off, len) : crc_a(m + off, len));
    off += len;
  }
  grava(path, &b); free(b.d);
}

/* ---- os testes */
static void test_cripto(void) {
  uint8_t k[16], in[16], out[96];
  for (int i = 0; i < 16; i++) { k[i] = (uint8_t)i; in[i] = (uint8_t)(i * 17); }
  pkn_aes128_encrypt(k, in, out); /* FIPS 197, apêndice C.1 */
  CHECK(!memcmp(out, "\x69\xc4\xe0\xd8\x6a\x7b\x04\x30\xd8\xcd\xb7\x80\x70\xb4\xc5\x5a", 16));
  pkn_modexp768(TEST_M, TEST_D, TEST_N, out); CHECK(!memcmp(out, TEST_C, 96));
  uint8_t e[96] = {0}; e[93] = 1; e[95] = 1; /* 65537: volta à mensagem */
  pkn_modexp768(TEST_C, e, TEST_N, out); CHECK(!memcmp(out, TEST_M, 96));
}
static void test_compressao(void) {
  PknBuf o;
  static const uint8_t z[] = {0x11, 12, 0, 0, 0x20, 'a', 'b', 0x90, 0x01}; /* "ab" e uma cópia de 10 bytes a 2 de distância */
  CHECK(pkn_lz11(z, sizeof z, &o) == 0 && o.n == 12 && !memcmp(o.d, "abababababab", 12)); pkn_buf_free(&o);
  for (size_t n = 0; n < sizeof z; n++) CHECK(pkn_lz11(z, n, &o) == -1);
  static const uint8_t ruim[] = {0x11, 12, 0, 0, 0x80, 0x90, 0x05}; CHECK(pkn_lz11(ruim, sizeof ruim, &o) == -1); /* aponta para antes do começo */
  static const uint8_t b[] = {'x', 'y', 0x01, 0x50, 'b', 'a', 0x20, 0xFF, 15, 0, 0, 8, 1, 0, 0, 0}; /* estragado de propósito */
  if (pkn_blz(b, sizeof b, &o) == 0) pkn_buf_free(&o);
  static const uint8_t cru[] = {1, 2, 3, 4, 5, 6, 7, 8, 0, 0, 0, 0}; CHECK(pkn_blz(cru, 12, &o) == 0 && o.n == 12 && !memcmp(o.d, cru, 12)); pkn_buf_free(&o);
}

static const struct { const char *id, *rom, *code; PknGroup g; } J[] = {{"pokemon-black", "b.nds", "IRBO", PKN_G_BW}, {"pokemon-white2", "w2.nds", "IRDO", PKN_G_B2W2}, {"pokemon-y", "y.3ds", "EK2A", PKN_G_XY}, {"pokemon-omegaruby", "or.exe", "ECRA", PKN_G_ORAS}, {"pokemon-moon", "m.3ds", "BNEA", PKN_G_SM}, {"pokemon-ultrasun", "us.exe", "A2AA", PKN_G_USUM},
  {"pokemon-emerald", "e.gba", "BPEE", PKN_G_E}, {"pokemon-firered", "fr.exe", "BPRE", PKN_G_FRLG}, {"pokemon-pearl", "p.nds", "APAE", PKN_G_DP}, {"pokemon-soulsilver", "ss.nds", "IPGE", PKN_G_HGSS}, {"pokemon-platinum", "pt.nds", "CPUE", PKN_G_PT},
  {"pokemon-red", "r.gb", "POKEMON RED", PKN_G_RB}, {"pokemon-yellow", "am.exe", "POKEMON YELLOW", PKN_G_Y}, {"pokemon-gold", "g.gbc", "POKEMON_GLD", PKN_G_GS}, {"pokemon-crystal", "c.exe", "PM_CRYSTAL", PKN_G_C}};
#define NJ 15 /* os seis primeiros: DS da geração 5 e 3DS; depois, GBA e DS da geração 4; os quatro últimos, Game Boy */
static PknTables TB[NJ]; static PknView VW[NJ];
static int ger(int i) { return pkn_group_gen(J[i].g); }
static void rom_de(int i) {
  if (ger(i) < 3) rom_gb(P(J[i].rom), J[i].code, ger(i), i == 14, !(i & 1)); else if (ger(i) == 3) rom_gba(P(J[i].rom), J[i].code, i & 1); else if (ger(i) == 4) rom_ds4(P(J[i].rom), J[i].code, J[i].g);
  else if (i < 2) rom_ds(P(J[i].rom), J[i].code, i); else rom_3ds(P(J[i].rom), J[i].code, J[i].g, i & 1);
}
static void save_de(const char *path, int i, int pronto) { /* pronto: já tem a Pokédex (Nacional) */
  if (ger(i) < 3) save_gb(path, ger(i), i == 14, pronto); else if (ger(i) == 3) save_gba(path, pronto); else if (ger(i) == 4) save_ds4(path, J[i].g, pronto); else if (i < 2) save_ds(path, i, pronto); else save_3ds(path, J[i].g, pronto);
}
static void roms_velhas(int i) {
  const PknTables *t = &TB[i];
  CHECK(t->lang == 2);
  if (ger(i) < 3) {
    int g1 = ger(i) == 1; const uint8_t *p = pkn_personal(t, 112, 0);
    CHECK(p && p[0] == 112 && t->internal[112] == (g1 ? 1 : 112) && t->national[g1 ? dentro1(77) : 77] == 77 && t->max_species == (g1 ? 151 : 251) && t->nmoves == (g1 ? 166 : 252));
    CHECK(g1 ? !t->item_from3 : t->item_from3[0x19] == 0x92 && t->item_from3[0xFF] == 0xAD && t->item_from3[112] == 112);
    return;
  }
  if (ger(i) == 3) {
    CHECK(t->internal[252] == 277 && t->internal[386] == 280 && t->national[411] == 255 && t->national[260] == 0 && t->deoxys_form == (i == 6 ? 3 : 1));
    const uint8_t *p = pkn_personal(t, 300, 0); CHECK(p && p[19] == 0 && p[22] == 21 && p[23] == 0);
    return;
  }
  CHECK(t->pp[33] == 30 && t->pocket[1] == 2 && t->pocket[200] == 4 && t->pocket[20] == 1 && t->nitems == (i == 8 ? 465 : i == 9 ? 537 : 468));
  CHECK(t->item_from3[2] == 2 && t->item_from3[14] == 4 && !t->item_from3[10] && t->item_from3[376] == 366);
  CHECK(t->letters[0xBB][1] == 0x12B && t->letters[5][0] == 11 && t->no_move[7] == 291 && t->nno_item == 105 && t->no_item[104] == 364);
}
static void test_roms(void) {
  char e[400];
  for (int i = 0; i < NJ; i++) rom_de(i);
  for (int i = 0; i < NJ; i++) {
    CHECK(pkn_group_of_game(J[i].id) == J[i].g);
    PknRom *r = pkn_rom_open(P(J[i].rom), e, sizeof e);
    CHECK(r && pkn_rom_group(r) == J[i].g && strstr(pkn_rom_code_str(r), J[i].code));
    if (!r) { puts(e); exit(1); }
    CHECK(pkn_tables_load(r, &TB[i], e, sizeof e) == 0);
    CHECK(pkn_view_load(r, &TB[i], &VW[i], e, sizeof e) == 0);
    PknBuf b; CHECK(pkn_rom_file(r, "a/0/9", &b) == -1); CHECK(pkn_rom_file(r, "a/0/1/99", &b) == -1); CHECK(pkn_rom_file(r, "nada", &b) == -1);
    pkn_rom_close(r);
    CHECK(!pkn_personal(&TB[i], 0, 0) && !pkn_personal(&TB[i], TB[i].max_species + 1, 0));
    if (i >= 6) { roms_velhas(i); continue; }
    const uint8_t *p = pkn_personal(&TB[i], 151, 0); CHECK(p && p[0x18] == 2 && p[0x19] == 4);
    if (i < 2) { CHECK(TB[i].pp[33] == 20 && TB[i].charset[0x12B] == 'A' && TB[i].charset[0x1111] == 0x1100 && !TB[i].charset[0x500] == (0x500 - 0x200 >= 2815)); CHECK(TB[i].pocket[200] == PKN_POCKET_BERRIES && TB[i].pocket[20] == PKN_POCKET_MEDICINE); continue; }
    CHECK(TB[i].pp[33] == 10 && TB[i].form_count[201] == 28 && !TB[i].form_count[151] && TB[i].has_sign == (i >= 4));
    char s[16]; nome_de(29, 5, s); int ig = 1; for (size_t j = 0; j <= strlen(s); j++) ig &= TB[i].names[5][29][j] == (uint8_t)s[j]; CHECK(ig);
  }
  CHECK(pkn_group_of_game("pokemon-rede") == PKN_G_NONE);
  CHECK(pkn_route(PKN_G_RB, PKN_G_C) && pkn_route(PKN_G_GS, PKN_G_Y) && pkn_route(PKN_G_RB, PKN_G_Y) && pkn_route(PKN_G_GS, PKN_G_C) && pkn_route(PKN_G_C, PKN_G_E) && !pkn_route(PKN_G_RB, PKN_G_E) && !pkn_route(PKN_G_C, PKN_G_DP) && pkn_route(PKN_G_Y, PKN_G_SM) && pkn_route(PKN_G_C, PKN_G_USUM) && !pkn_route(PKN_G_RB, PKN_G_XY) && !pkn_route(PKN_G_GS, PKN_G_ORAS) && !pkn_route(PKN_G_SM, PKN_G_RB) && !pkn_route(PKN_G_E, PKN_G_C));
  CHECK(!pkn_rom_open(P("nao-existe"), e, sizeof e) && strstr(e, "nao-existe"));
  /* 3DS sem a marca de "sem criptografia": abre se o conteúdo está legível (solta e dentro do executável), e não abre se está cifrado */
  for (int i = 2; i < 4; i++) {
    B b = le(P(J[i].rom)); size_t z = i & 1 ? 777 : 0; PknRom *r;
    CHECK(b.n > z + 0x4400 && b.d[z + 0x418F] == 4);
    b.d[z + 0x418F] = 0; grava(P("sem-marca"), &b);
    CHECK((r = pkn_rom_open(P("sem-marca"), e, sizeof e)) != NULL && pkn_rom_group(r) == J[i].g); pkn_rom_close(r);
    b.d[z + 0x4401] ^= 0x5A; grava(P("sem-marca"), &b);
    CHECK((r = pkn_rom_open(P("sem-marca"), e, sizeof e)) == NULL); pkn_rom_close(r);
    pkn_remove(P("sem-marca")); free(b.d);
  }
  CHECK(pkn_route(PKN_G_BW, PKN_G_XY) && pkn_route(PKN_G_B2W2, PKN_G_USUM) && !pkn_route(PKN_G_XY, PKN_G_BW) && pkn_route(PKN_G_XY, PKN_G_SM)->item_back && !pkn_route(PKN_G_SM, PKN_G_XY) && !pkn_route(PKN_G_BW, PKN_G_BW)->item_back);
  CHECK(pkn_route(PKN_G_E, PKN_G_DP) && pkn_route(PKN_G_PT, PKN_G_B2W2) && !pkn_route(PKN_G_E, PKN_G_BW) && pkn_route(PKN_G_DP, PKN_G_HGSS) && !pkn_route(PKN_G_DP, PKN_G_E) && !pkn_route(PKN_G_DP, PKN_G_XY));
}

/* o ícone de cada caso, conferido pela cor (que diz o arquivo) e pelo ponto transparente do primeiro azulejo (que diz a orientação) */
static void test_vista(void) {
  uint8_t o[PKN_ICON_W * PKN_ICON_H * 4]; int w, h;
  for (int i = 0; i < 6; i++) {
    int ds = i < 2, b2 = i == 1, mx = TB[i].max_species, ovo = ds ? b2 ? 683 : 650 : mx + 30;
    struct { int sp, form, gen, egg, arq, pal; } Q[] = {{4, 0, 0, 0, 4, 0}, {1, 0, 0, 0, 1, 1}, {8, 0, 0, 0, 8, 2}, {201, 0, 2, 0, 201, 0}, {201, 5, 2, 0, ds ? ovo + 2 + 4 : mx + 5, 0}, {412, 2, 1, 0, ds ? ovo + 2 + 34 : mx + 29, 0},
      {521, 0, 0, 0, 521, 1}, {521, 0, 1, 0, 522, 2}, {493, 4, 2, 0, 493, 0}, {25, 0, 0, 1, ovo, 1}, {490, 0, 2, 1, ds ? ovo + 1 : ovo, 2}};
    for (size_t k = 0; k < sizeof Q / sizeof *Q; k++) {
      PknMonInfo m = {0}; uint8_t c[3]; m.species = Q[k].sp; m.form = Q[k].form; m.gender = Q[k].gen; m.egg = Q[k].egg;
      CHECK(pkn_view_icon(&VW[i], &m, o, &w, &h) == 0 && w == (ds ? 32 : 40) && h == (ds ? 32 : 30));
      int f = Q[k].arq, q = 16 * Q[k].pal + f % 15 + 1;
      if (ds) { c[0] = (uint8_t)(q % 16 * 255 / 31); c[1] = (uint8_t)(q * 7 % 32 * 255 / 31); c[2] = (uint8_t)(q / 16 * 15 * 255 / 31); }
      else { c[0] = (uint8_t)((f % 31 + 1) * 255 / 31); c[1] = (uint8_t)(f * 5 % 32 * 255 / 31); c[2] = (uint8_t)(f * 11 % 32 * 255 / 31); }
      const uint8_t *x = o + 4 * (w * 20 + 20);
      CHECK(x[3] == 255 && !memcmp(x, c, 3));
      CHECK(o[3] == (i < 4 ? 0 : 255) && o[4 * 2 + 3] == 255); /* na geração 7 o ponto fica fora do quadro de 40 x 30 */
    }
    PknMonInfo m = {0}; CHECK(pkn_view_icon(&VW[i], &m, o, &w, &h) == -1); m.species = mx + 1; CHECK(pkn_view_icon(&VW[i], &m, o, &w, &h) == -1);
    CHECK(!strcmp(pkn_view_text(&VW[i], PKN_TXT_ITEM, 234), "Item 234") && !strcmp(pkn_view_text(&VW[i], PKN_TXT_ABILITY, 26), "Habilidade 26") && !strcmp(pkn_view_text(&VW[i], PKN_TXT_NATURE, 24), "Natureza 24"));
    CHECK(!strcmp(pkn_view_text(&VW[i], PKN_TXT_MOVE, 33), "Golpe 33") && !strcmp(pkn_view_text(&VW[i], PKN_TXT_MOVE, i < 2 ? 559 : 617), i < 2 ? "Golpe 559" : "Golpe 617"));
    CHECK(!*pkn_view_text(&VW[i], PKN_TXT_NATURE, 99) && !*pkn_view_text(&VW[i], PKN_TXT_ITEM, -1) && !*pkn_view_text(&VW[i], 9, 1) && strstr(pkn_view_text(&VW[i], PKN_TXT_SPECIES, 25), "25"));
  }
}

/* o nome dos lugares: as faixas de números de cada geração; e, no Ruby, o desenho das bolas */
static int lugar_e(int i, int l, const char *certo) { char s[64] = ""; int r = pkn_view_place(&VW[i], l, s, sizeof s); return certo ? !r && !strcmp(s, certo) : r == -1; }
static void test_lugares(void) {
  for (int i = 0; i < NJ; i++) {
    int g = ger(i); PknGroup q = J[i].g;
    CHECK(lugar_e(i, -1, NULL) && lugar_e(i, 9999, NULL) && lugar_e(i, 70000, NULL));
    if (g < 3) CHECK(q == PKN_G_C ? lugar_e(i, 1, "NEW BARK TOWN") && lugar_e(i, 2, "ROUTE 2") && lugar_e(i, 95, "ROUTE 95") && lugar_e(i, 0, NULL) && lugar_e(i, 96, NULL) : lugar_e(i, 1, NULL));
    else if (g == 3) {
      int k = q == PKN_G_FRLG, e = q == PKN_G_E;
      CHECK(lugar_e(i, 0, k ? NULL : "LITTLEROOT TOWN") && lugar_e(i, 66, k ? NULL : !strcmp(J[i].code, "AXVE") ? "MAGMA HIDEOUT" : "AQUA HIDEOUT") && lugar_e(i, 88, k ? "PALLET TOWN" : e ? "LUGAR 88" : NULL));
      CHECK(lugar_e(i, 196, k || e ? "LUGAR 196" : NULL) && lugar_e(i, 212, e ? "LUGAR 212" : NULL) && lugar_e(i, 213, NULL) && lugar_e(i, 255, NULL));
    } else if (g == 4) CHECK(lugar_e(i, 55, "Lugar 55") && lugar_e(i, 2002, "Troca 2") && lugar_e(i, 3001, "Evento 1") && lugar_e(i, 2015, NULL) && lugar_e(i, 1999, NULL));
    else CHECK(lugar_e(i, 55, "Lugar 55") && lugar_e(i, 30001, "Troca 0") && lugar_e(i, 30004, "Troca 3") && lugar_e(i, 40002, "Evento 1") && lugar_e(i, 60002, "Pessoa 1") && lugar_e(i, 60009, NULL) && lugar_e(i, 30000, NULL));
    if (q == PKN_G_RS) {
      uint8_t p[PKN_ITEM_W * PKN_ITEM_W * 4]; static const int IT[12] = {4, 3, 5, 2, 1, 6, 7, 8, 9, 10, 11, 12};
      CHECK(VW[i].nitem == 13 && pkn_view_item(&VW[i], 13, p) == -1);
      for (int k = 0; k < 12; k++) {
        CHECK(pkn_view_item(&VW[i], IT[k], p) == 0); int n = 0; for (int y = 0; y < PKN_ITEM_W * PKN_ITEM_W; y++) n += p[4 * y + 3] != 0;
        CHECK(n == 256 && p[4 * (32 * 8 + 8) + 3] == 255 && p[4 * (32 * 23 + 23) + 3] == 255 && p[4 * (32 * 9 + 9)] == (k + 1) * 255 / 31 && p[4 * (32 * 22 + 22) + 1] == 4 * 255 / 31);
      }
    }
  }
}
/* a bola e o encontro, no lugar em que cada formato os guarda */
static void test_encontro(void) {
  PknMonInfo m;
#define ZERA(grupo, tam) PknTables t = {0}; uint8_t u[232] = {0}; t.group = grupo; t.per_size = tam; t.nper = 2; t.max_species = 1; t.personal = calloc(2, tam); t.lang = 2
#define LE pkn_mon_info(u, &t, &m)
  { /* GBA */
    ZERA(PKN_G_E, 28); uint16_t nac[2] = {0, 1}; t.national = nac; t.internal[1] = 1; t.raw_name = calloc(2, 11); p16(u + 32, 1);
    p16(u + 0x46, 7u | 5u << 7 | 11u << 11 | 0x8000u); u[0x45] = 101; LE;
    CHECK(m.ball == 11 && m.origin == 5 && m.met == PKN_MET_PLACE && m.place == 101 && m.met_level == 7 && !m.hatched && !m.met_date[0]);
    t.group = PKN_G_FRLG; LE; CHECK(m.met == PKN_MET_PLACE); t.group = PKN_G_RS; LE; CHECK(m.met == PKN_MET_REGION && pkn_region(m.origin) == PKN_KANTO);
    u[0x45] = 199; LE; CHECK(m.met == PKN_MET_PLACE); t.group = PKN_G_FRLG; LE; CHECK(m.met == PKN_MET_REGION); u[0x45] = 20; LE; CHECK(m.met == PKN_MET_REGION);
    p16(u + 0x46, 3u << 7 | 15u << 11); u[0x45] = 253; LE; CHECK(m.hatched && !m.ball && m.met == PKN_MET_GIFT); u[0x45] = 254; LE; CHECK(m.met == PKN_MET_TRADE); u[0x45] = 255; LE; CHECK(m.met == PKN_MET_EVENT);
    t.group = PKN_G_FRLG; u[0x45] = 146; p16(u + 0x46, 4u << 7 | 4u << 11); u[41] = 18; LE; CHECK(m.hatched && !m.hatch);
    u[0x4B] = 0x40; LE; CHECK(m.egg && m.hatch == 18 && !m.hatched && m.met == PKN_MET_PLACE && m.place == 146 && m.ball == 4); /* o ovo que ainda não chocou */
    free(t.personal); free(t.raw_name);
  }
  for (int k = 0; k < 6; k++) { /* DS e 3DS */
    static const PknGroup G[6] = {PKN_G_DP, PKN_G_HGSS, PKN_G_B2W2, PKN_G_XY, PKN_G_SM, PKN_G_USUM}; static const uint8_t ORG[6] = {10, 7, 23, 25, 30, 33};
    int g = pkn_group_gen(G[k]), g5 = g < 6, L = g5 ? 0x80 : 0xDA, D = g5 ? 0x7B : 0xD4, O = g5 ? 0x5F : 0xDF, N = g5 ? 0x84 : 0xDD, C = g5 ? 0x83 : 0xDC;
    ZERA(G[k], 84); p16(u + 8, 1); p16(u + L, 20); u[O] = ORG[k]; u[N] = 0x80 | 14; memcpy(u + D, "\x0E\x02\x1C", 3); u[C] = 16; LE;
    CHECK(m.ball == 16 && m.origin == ORG[k] && m.met == PKN_MET_PLACE && m.place == 20 && m.met_level == 14 && m.met_date[0] == 28 && m.met_date[1] == 2 && m.met_date[2] == 2014 && !m.hatched);
    u[C] = 17; LE; CHECK(m.ball == 492); u[C] = 24; LE; CHECK(m.ball == 499); u[C] = 25; LE; CHECK(m.ball == (g == 4 ? 0 : 576)); u[C] = 26; LE; CHECK(m.ball == (g == 7 ? 851 : 0)); u[C] = 27; LE; CHECK(!m.ball);
    u[D + 1] = 13; LE; CHECK(!m.met_date[0] && !m.met_date[2]); p16(u + (g5 ? 0x7E : 0xD8), 2000); LE; CHECK(m.hatched);
    u[O] = 5; LE; CHECK(m.met == PKN_MET_REGION && pkn_region(m.origin) == PKN_KANTO); u[O] = 26; LE; CHECK(m.met == (g == 6 ? PKN_MET_PLACE : PKN_MET_REGION)); u[O] = 41; LE; CHECK(m.met == PKN_MET_REGION && pkn_region(m.origin) == PKN_JOHTO);
    u[O] = ORG[k]; p16(u + L, 0); LE; CHECK(m.met == PKN_MET_NONE);
    if (g == 4) { u[0x86] = 20; p16(u + 0x46, 130); u[0x83] = 4; LE; CHECK(k ? m.ball == 495 && m.met == PKN_MET_PLACE && m.place == 130 : m.ball == 4 && m.met == PKN_MET_NONE); }
    /* o ovo que ainda não chocou: de onde ele veio, quando, e o contador no lugar da amizade */
    p16(u + 0x44, 0); if (g == 4) p16(u + 0x46, 0);
    int E = g5 ? 0x7E : 0xD8; p16(u + L, 0); p16(u + E, 30); memcpy(u + D - 3, "\x19\x0B\x08", 3); u[g5 ? 0x14 : 0xCA] = 20; LE; CHECK(!m.egg && !m.hatch && m.hatched);
    u[g5 ? 0x3B : 0x77] = 0x40; LE; CHECK(m.egg && m.hatch == 20 && !m.hatched && m.met == PKN_MET_PLACE && m.place == 30 && m.met_date[0] == 8 && m.met_date[1] == 11 && m.met_date[2] == 2025);
    p16(u + L, 20); LE; CHECK(m.place == 30); /* o ovo trocado guarda a troca no encontro */
    if (k == 1) { p16(u + 0x44, 99); LE; CHECK(m.place == 99); }
    free(t.personal);
  }
  for (int k = 0; k < 3; k++) { /* no Game Boy, só o Crystal */
    ZERA(!k ? PKN_G_GS : k == 1 ? PKN_G_C : PKN_G_RB, 32); uint16_t nac[2] = {0, 1}; t.national = nac; t.internal[1] = 1; t.raw_name = calloc(2, 11); u[0] = u[1] = 1;
    u[30] = 0x40 | 9; u[31] = 0x80 | 3; LE; CHECK(!m.ball && (k == 1 ? m.met == PKN_MET_PLACE && m.place == 3 && m.met_level == 9 && !m.hatched : !m.met && !m.met_level));
    if (k == 1) { u[30] = 1; u[31] = 126; LE; CHECK(m.met == PKN_MET_GIFT && m.hatched); u[31] = 127; LE; CHECK(m.met == PKN_MET_EVENT); u[30] = u[31] = 0; LE; CHECK(!m.met && !m.hatched);
      u[0] = 253; u[28] = 12; u[30] = 1; u[31] = 3; LE; CHECK(m.egg && m.hatch == 12 && !m.hatched && !m.met && !m.met_level); }
    free(t.personal); free(t.raw_name);
  }
  CHECK(!pkn_region(0) && !pkn_region(15) && !pkn_region(34) && !pkn_region(255) && !pkn_region(-1) && pkn_region(12) == PKN_SINNOH && pkn_region(21) == PKN_UNOVA && pkn_region(24) == PKN_KALOS && pkn_region(27) == PKN_HOENN && pkn_region(31) == PKN_ALOLA);
#undef ZERA
#undef LE
}
/* os tipos dos golpes e das espécies e os ícones dos itens, em todos os jogos */
static void test_tipos(void) {
  for (int i = 0; i < NJ; i++) {
    int g = ger(i), n = g == 1 ? 165 : g == 2 ? 251 : g == 3 ? 354 : g == 4 ? 467 : g == 5 ? 559 : 617, mal = 0, o[2]; uint8_t p[PKN_ITEM_W * PKN_ITEM_W * 4];
    CHECK(TB[i].nmove_type > n && TB[i].move_type[0] == PKN_TYPE_NONE);
    for (int k = 1; k <= n; k++) mal += TB[i].move_type[k] != (g == 1 && k == 2 ? PKN_TYPE_NORMAL : VALE[g][(k - 1) % NTIPO[g]]);
    CHECK(!mal);
    pkn_types(&TB[i], 1, 0, o); if (g < 5) CHECK(o[0] == PKN_TYPE_GRASS && o[1] == PKN_TYPE_POISON); else CHECK(o[0] == 1 && o[1] == 3);
    pkn_types(&TB[i], 5000, 0, o); CHECK(o[0] == PKN_TYPE_NONE && o[1] == PKN_TYPE_NONE);
    if (g > 3) { pkn_types(&TB[i], 493, 10, o); CHECK(o[0] == (g == 4 ? PKN_TYPE_FIRE : PKN_TYPE_WATER) && o[1] == o[0]); } /* o Arceus tem o tipo da placa */
    int tem = g > 3 || J[i].g == PKN_G_E || J[i].g == PKN_G_FRLG, ult = VW[i].nitem - 1;
    CHECK((VW[i].nitem > 300) == tem && pkn_view_item(&VW[i], 0, p) == -1 && pkn_view_item(&VW[i], 5000, p) == -1 && pkn_view_item(&VW[i], -1, p) == -1);
    for (int k = 0; tem && k < 4; k++) {
      int it = k == 0 ? 1 : k == 1 ? 2 : k == 2 ? 200 : ult, f = it - 1; uint8_t c[3];
      CHECK(pkn_view_item(&VW[i], it, p) == 0);
      if (g > 5) { c[0] = (uint8_t)((f % 31 + 1) * 255 / 31); c[1] = (uint8_t)(f * 5 % 32 * 255 / 31); c[2] = (uint8_t)(f * 11 % 32 * 255 / 31); }
      else { c[0] = (uint8_t)((it % 15 + 1) * 255 / 31); c[1] = (uint8_t)(it % 32 * 255 / 31); c[2] = (uint8_t)(it / 32 * 255 / 31); }
      int cheios = 0; for (int q = 0; q < PKN_ITEM_W * PKN_ITEM_W; q++) cheios += p[4 * q + 3] != 0;
#define EM(x, y) (p + 4 * (PKN_ITEM_W * (y) + (x)))
      CHECK(cheios == 63 && EM(12, 12 + (g == 7 ? 7 : 0))[3] == 255 && EM(19, 19)[3] == 255 && !memcmp(EM(16, 16), c, 3) && !EM(g == 7 ? 12 : 13, g == 7 ? 18 : 12)[3]); /* no meio do quadro, e de pé */
#undef EM
    }
  }
}
static void vista_velha(int i) { /* o ícone certo sai da cor, como em test_vista */
  int g3 = ger(i) == 3; uint8_t o[PKN_ICON_W * PKN_ICON_H * 4]; int w, h;
  struct { int sp, form, egg, arq; } Q3[] = {{4, 0, 0, 4}, {252, 0, 0, 277}, {386, 3, 0, 280}, {201, 0, 0, 201}, {201, 27, 0, 439}, {25, 0, 1, 412}},
    Q4[] = {{4, 0, 0, 4}, {252, 0, 0, 252}, {386, 3, 0, 498}, {201, 0, 0, 201}, {201, 27, 0, 526}, {25, 0, 1, 494}, {490, 0, 1, 495}, {413, 2, 0, 530}, {479, 5, 0, i == 8 ? 479 : 539}, {493, 5, 0, 493}};
  for (int k = 0; k < (g3 ? 6 : 10); k++) {
    PknMonInfo m = {0}; m.species = g3 ? Q3[k].sp : Q4[k].sp; m.form = g3 ? Q3[k].form : Q4[k].form; m.egg = g3 ? Q3[k].egg : Q4[k].egg;
    int f = g3 ? Q3[k].arq : Q4[k].arq, pal = g3 || f >= 24 ? f % 3 : 0, q = 16 * pal + f % 15 + 1;
    CHECK(pkn_view_icon(&VW[i], &m, o, &w, &h) == 0 && w == 32 && h == 32);
    uint8_t c[3] = {(uint8_t)(q % 16 * 255 / 31), (uint8_t)(q * 7 % 32 * 255 / 31), (uint8_t)(q / 16 * 15 * 255 / 31)};
    CHECK(o[3] == 0 && o[4 * (32 * 20 + 20) + 3] == 255 && !memcmp(o + 4 * (32 * 20 + 20), c, 3));
  }
  PknMonInfo m = {0}; CHECK(pkn_view_icon(&VW[i], &m, o, &w, &h) == -1); m.species = TB[i].max_species + 1; CHECK(pkn_view_icon(&VW[i], &m, o, &w, &h) == -1);
  CHECK(!strcmp(pkn_view_text(&VW[i], PKN_TXT_ITEM, 234), g3 ? "ITEM 234" : "Item 234") && !strcmp(pkn_view_text(&VW[i], PKN_TXT_ABILITY, 26), g3 ? "HAB 26" : "Habilidade 26"));
  CHECK(!strcmp(pkn_view_text(&VW[i], PKN_TXT_NATURE, 24), g3 ? "NAT 24" : "Natureza 24") && !strcmp(pkn_view_text(&VW[i], PKN_TXT_MOVE, 354), g3 ? "GOLPE 354" : "Golpe 354") && !strcmp(pkn_view_text(&VW[i], PKN_TXT_SPECIES, 252), g3 ? "ESP 252" : "Especie 252") && !*pkn_view_text(&VW[i], PKN_TXT_NATURE, 25));
}

/* o desenho sai da cor e do lugar que rom_gb pôs, com o fundo transparente */
static void vista_gb(int i) {
  int g1 = ger(i) == 1; uint8_t o[PKN_ICON_W * PKN_ICON_H * 4]; int w, h;
  struct { int sp, form, egg, shiny; } Q[] = {{1, 0, 0, 0}, {2, 0, 0, 0}, {77, 0, 0, 0}, {151, 0, 0, 0}, {251, 0, 0, 0}, {30, 0, 0, 1}, {201, 0, 0, 0}, {201, 25, 0, 0}, {25, 0, 1, 1}};
  for (int k = 0; k < (g1 ? 4 : 9); k++) {
    PknMonInfo m = {0}; int sp = Q[k].sp, c, pal; uint8_t cor[3]; m.species = sp; m.form = Q[k].form; m.egg = Q[k].egg; m.shiny = Q[k].shiny;
    CHECK(pkn_view_icon(&VW[i], &m, o, &w, &h) == 0 && w == 56 && h == 56 && o[3] == 0);
    if (g1) {
      c = sp % 4 > 2 ? 3 : sp % 4 + 1; pal = sp == 1 || sp == 2 ? 0x16 : sp % 40; int y = 48;
      cor[0] = (uint8_t)((c * 8 + 1) * 255 / 31); cor[1] = (uint8_t)(pal % 32 * 255 / 31); cor[2] = (uint8_t)(c * 3 * 255 / 31);
      CHECK(o[4 * (56 * y + 24) + 3] == 255 && o[4 * (56 * y + 31) + 3] == 255 && !o[4 * (56 * y + 32) + 3] && !o[4 * (56 * y + 23) + 3] && !o[4 * (56 * (y + 1) + 24) + 3] && !memcmp(o + 4 * (56 * y + 27), cor, 3));
      continue;
    }
    int un = sp == 201 && !m.egg, idx = un ? m.form : m.egg ? (i == 14 ? 252 : 0) : sp - 1, z = m.egg || sp % 3 ? 40 : 48, x0 = (56 - z) / 2 / 8 * 8, y0 = 56 - z;
    c = idx % 2 ? 2 : 1; pal = m.egg ? 253 : sp; int n = (c - 1) + (m.shiny && !m.egg ? 2 : 0);
    unsigned v = pal == 1 ? g16((const uint8_t *)"\xEC\x2F\x5F\x19" + 2 * n) : (unsigned)(pal % 32) | (unsigned)(n * 7 + 3) << 5 | (unsigned)(n < 2 ? 5 : 25) << 10;
    cor[0] = (uint8_t)((v & 31) * 255 / 31); cor[1] = (uint8_t)((v >> 5 & 31) * 255 / 31); cor[2] = (uint8_t)((v >> 10 & 31) * 255 / 31);
    const uint8_t *p = o + 4 * (56 * (y0 + 9) + x0 + 9);
    CHECK(p[3] == 255 && !memcmp(p, cor, 3) && !o[4 * (56 * y0 + x0) + 3] && !o[4 * (56 * (y0 + 7) + x0 + 7) + 3] && o[4 * (56 * 55 + x0 + z - 1) + 3] == 255);
  }
  PknMonInfo m = {0}; CHECK(pkn_view_icon(&VW[i], &m, o, &w, &h) == -1); m.species = TB[i].max_species + 1; CHECK(pkn_view_icon(&VW[i], &m, o, &w, &h) == -1);
  CHECK(!strcmp(pkn_view_text(&VW[i], PKN_TXT_SPECIES, 77), "GB 77") && !strcmp(pkn_view_text(&VW[i], PKN_TXT_ITEM, 234), g1 ? "" : "ITEM 234") && !strcmp(pkn_view_text(&VW[i], PKN_TXT_MOVE, 2), "KARATE CHOP") && !strcmp(pkn_view_text(&VW[i], PKN_TXT_MOVE, g1 ? 165 : 251), g1 ? "GOLPE 165" : "GOLPE 251") && !*pkn_view_text(&VW[i], PKN_TXT_MOVE, 252) && !*pkn_view_text(&VW[i], PKN_TXT_NATURE, 3));
}

/* os stats: casos de conta conhecida, que não saem do código testado. O do Garchomp é o exemplo clássico da fórmula: nível 78, natureza que aumenta o ataque e diminui o ataque especial */
static int stats_ok(const PknTables *t, const uint8_t *u, const int *q) { PknMonInfo m; pkn_mon_info(u, t, &m); return !memcmp(m.stats, q, sizeof m.stats); }
static void test_stats(void) {
  static const PknGroup G[] = {PKN_G_E, PKN_G_PT, PKN_G_BW, PKN_G_XY, PKN_G_SM}; static const uint8_t EV[6] = {74, 190, 91, 23, 48, 84};
  static const int CERTO[6] = {289, 278, 193, 171, 135, 171};
  uint32_t iv = 24 | 12 << 5 | 30 << 10 | 5 << 15 | 16 << 20 | 23u << 25;
  for (int k = 0; k < 5; k++) {
    int g = k + 3, velho = g < 6, cv = g == 3 || g == 4 ? 0x13 : 0x15; PknTables t = {0}; uint8_t u[232] = {0}; uint16_t nac[2] = {0, 1};
    t.group = G[k]; t.per_size = g == 3 ? 28 : g == 4 ? 44 : g == 7 ? 84 : 64; t.nper = 510; t.max_species = 493; t.personal = calloc(510, (size_t)t.per_size); t.lang = 2;
    if (g == 3) { t.nper = 2; t.max_species = 1; t.national = nac; t.internal[1] = 1; t.raw_name = calloc(2, 11); }
    uint8_t *p = t.personal + t.per_size; memcpy(p, "\x6C\x82\x5F\x66\x50\x55", 6); p[cv] = 5; /* 108 130 95 102 80 85, na curva lenta */
    uint32_t xp = (uint32_t)pkn_level_exp(5, 78);
    if (g == 3) { p32(u, 3); p16(u + 32, 1); p32(u + 36, xp); p16(u + 44, 33); p16(u + 50, 354); memcpy(u + 56, EV, 6); p32(u + 0x48, iv); }
    else { p32(u + (velho ? 0 : 0x18), 3); p16(u + 8, 1); p32(u + 0x10, xp); p16(u + (velho ? 0x28 : 0x5A), 33); p16(u + (velho ? 0x2E : 0x60), 354); memcpy(u + (velho ? 0x18 : 0x1E), EV, 6); p32(u + (velho ? 0x38 : 0x74), iv); u[velho ? 0x41 : 0x1C] = 3; }
    PknMonInfo m; pkn_mon_info(u, &t, &m);
    CHECK(m.level == 78 && m.nature == 3 && !memcmp(m.stats, CERTO, sizeof CERTO) && m.moves[0] == 33 && !m.moves[1] && !m.moves[2] && m.moves[3] == 354);
    CHECK(m.iv[0] == 24 && m.iv[1] == 12 && m.iv[2] == 30 && m.iv[3] == 5 && m.iv[4] == 16 && m.iv[5] == 23 && m.ev[0] == 74 && m.ev[1] == 190 && m.ev[5] == 84 && m.exp == xp && !m.pokerus);
    if (g == 7) { u[0xDE] = 1 | 32; static const int Q[6] = {294, 278, 193, 192, 135, 171}; CHECK(stats_ok(&t, u, Q)); } /* treino especial nos PS e na velocidade, que é o último bit */
    if (g > 3) { memcpy(t.personal + 292 * t.per_size, p, (size_t)t.per_size); p16(u + 8, 292); pkn_mon_info(u, &t, &m); CHECK(m.stats[0] == 1 && m.stats[1] == 278); }
    if (g == 4) { /* a forma 2 do Deoxys está na linha 497; uma forma que não existe usa a da espécie */
      t.personal[497 * 44 + 2] = 160; t.personal[386 * 44 + 2] = 50; p16(u + 8, 386); u[0x40] = 2 << 3; pkn_mon_info(u, &t, &m); int a = m.stats[2]; u[0x40] = 9 << 3; pkn_mon_info(u, &t, &m); CHECK(a > m.stats[2] + 100);
      CHECK(pkn_personal(&t, 479, 5) == t.personal + 507 * 44 && pkn_personal(&t, 413, 1) == t.personal + 499 * 44 && pkn_personal(&t, 487, 1) == t.personal + 501 * 44 && pkn_personal(&t, 201, 3) == t.personal + 201 * 44);
    }
    free(t.personal); free(t.raw_name);
  }
  /* Game Boy, nível 100: o Mewtwo no máximo (415 318 278 358 406) e no mínimo */
  for (int g = 1; g < 3; g++) {
    int g1 = g == 1; PknTables t = {0}; uint8_t u[56] = {0}; uint16_t nac[2] = {0, 1};
    t.group = g1 ? PKN_G_RB : PKN_G_C; t.per_size = g1 ? 28 : 32; t.nper = 2; t.max_species = 1; t.personal = calloc(2, 32); t.national = nac; t.internal[1] = 1; t.raw_name = calloc(2, 11);
    memcpy(t.personal + t.per_size, g1 ? "\x01\x6A\x6E\x5A\x82\x9A" : "\x01\x6A\x6E\x5A\x82\x9A\x5A", g1 ? 6 : 7);
    u[0] = u[1] = 1; u[g1 ? 4 : 32] = 100; u[g1 ? 9 : 3] = 94; u[g1 ? 12 : 6] = 165;
    static const int MIN[2][6] = {{322, 225, 185, 265, 313, 313}, {322, 225, 185, 265, 313, 185}}, MAX[2][6] = {{415, 318, 278, 358, 406, 406}, {415, 318, 278, 358, 406, 278}};
    PknMonInfo m; pkn_mon_info(u, &t, &m); CHECK(!memcmp(m.stats, MIN[g - 1], sizeof m.stats) && m.moves[0] == 94 && !m.moves[1] && m.moves[3] == 165);
    CHECK(!m.iv[0] && !m.iv[5] && !m.ev[0] && m.friendship == (g1 ? -1 : 0));
    memset(u + (g1 ? 18 : 12), 0xFF, 12); pkn_mon_info(u, &t, &m); CHECK(!memcmp(m.stats, MAX[g - 1], sizeof m.stats));
    CHECK(m.iv[0] == 15 && m.iv[4] == 15 && m.iv[5] == 15 && m.ev[0] == 65535 && m.ev[5] == 65535 && m.ev[3] == 65535);
    free(t.personal); free(t.raw_name);
  }
}

static void abre_par(PknSide *a, PknSide *b, int i, int j) { CHECK(pkn_side_open(a, P("ds.sav"), &TB[i]) == PKN_SV_OK); CHECK(pkn_side_open(b, P("3ds.sav"), &TB[j]) == PKN_SV_OK); }
static void novos(int i, int j) { save_de(P("ds.sav"), i, 1); g_vazio = 1; save_de(P("3ds.sav"), j, 1); g_vazio = 0; }
static const PknMove BONS[] = {{0, 0, 0, 0}, {0, 1, 0, 5}, {0, 2, 3, 29}, {0, 3, 30, 0}, {0, 4, 0, 1}, {0, 5, 0, 2}, {0, 7, 0, 3}, {0, 8, 0, 4}, {1, 1, 0, 6}};
static const PknMove BONS_DS[] = {{0, 0, 4, 0}, {0, 1, 4, 5}, {0, 2, 3, 29}, {0, 3, 17, 0}, {0, 4, 4, 1}, {0, 5, 4, 2}, {0, 7, 4, 3}, {0, 8, 4, 4}, {1, 1, 4, 6}}; /* os jogos de DS têm menos caixas */
static const PknMove BONS_GB[] = {{0, 0, 0, 0}, {0, 1, 0, 5}, {0, 2, 3, 19}, {0, 3, 5, 0}, {0, 4, 0, 1}, {0, 5, 0, 2}, {0, 7, 0, 3}, {0, 8, 0, 4}, {1, 1, 0, 6}}; /* caixas de 20 */
static const PknMove BONS_VC[] = {{0, 0, 0, 0}, {0, 1, 0, 5}, {0, 2, 3, 29}, {0, 3, 31, 0}, {0, 5, 0, 1}, {0, 6, 0, 2}, {0, 7, 0, 3}, {0, 8, 0, 4}, {1, 1, 0, 6}}; /* do Virtual Console: sem o Mew, que não é o de distribuição */
static const PknMove *bons(int i, int j) { return ger(i) < 3 && ger(j) == 7 ? BONS_VC : ger(j) < 4 ? BONS_GB : ger(j) > 5 ? BONS : BONS_DS; }
static int especie(int i, const PknMove *m) { return (ger(i) < 3 ? SP1 : ger(i) == 3 ? SP3 : ger(i) == 4 ? SP4 : SP)[m->from_box * 10 + m->from_slot]; }
#define NBONS ((int)(sizeof BONS / sizeof *BONS))

static void test_transferir(int i, int j) {
  PknSide a, b; PknTransferResult r; int bad; uint8_t u[232], v[232];
  novos(i, j); abre_par(&a, &b, i, j);
  char s[64]; pkn_save_box_name(&a.save, 3, s, sizeof s); CHECK(!strcmp(s, "Cxa")); pkn_save_trainer(&b.save, s, sizeof s); CHECK(!strcmp(s, "Z"));
  CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_OK && pkn_transfer_check(&a, &b, 0, 9) == PKN_WHY_FUSED && pkn_transfer_check(&a, &b, 1, 0) == PKN_WHY_EGG);
  CHECK(pkn_transfer_check(&a, &b, 5, 5) == PKN_WHY_EMPTY && pkn_transfer_check(&a, &b, 24, 0) == PKN_WHY_BAD && pkn_transfer_check(&a, &b, 0, -1) == PKN_WHY_BAD);
  CHECK(pkn_transfer_check_all(&a, &b, BONS, NBONS, &bad) == PKN_WHY_OK && bad == -1);
  PknMove dois[] = {{0, 0, 0, 0}, {0, 1, 0, 0}}, rep[] = {{0, 0, 0, 0}, {0, 0, 0, 1}};
  CHECK(pkn_transfer_check_all(&a, &b, dois, 2, &bad) == PKN_WHY_BOX_TAKEN && bad == 1);
  CHECK(pkn_transfer_check_all(&a, &b, rep, 2, &bad) == PKN_WHY_EMPTY && bad == 1);
  B a0 = le(P("ds.sav")), b0 = le(P("3ds.sav"));
  CHECK(pkn_transfer_commit(&a, &b, dois, 2, &r, NULL, NULL) == PKN_TR_REFUSED && r.why == PKN_WHY_BOX_TAKEN && r.bad == 1);
  B a1 = le(P("ds.sav")), b1 = le(P("3ds.sav")); CHECK(iguais(&a0, &a1) && iguais(&b0, &b1)); free(a1.d); free(b1.d);
  CHECK(pkn_transfer_commit(&a, &b, BONS, NBONS, &r, NULL, NULL) == PKN_TR_OK);
  B ca = le(r.backup_from), cb = le(r.backup_to); CHECK(iguais(&a0, &ca) && iguais(&b0, &cb)); free(ca.d); free(cb.d); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
  /* reabre do disco: cada um no lugar, só o que devia mudar mudou, e a tela continua com o estado novo */
  PknSide a2, b2; abre_par(&a2, &b2, i, j);
  CHECK(!memcmp(a.hash, a2.hash, 32) && !memcmp(b.hash, b2.hash, 32));
  for (int k = 0; k < NBONS; k++) {
    PknMonInfo inf; const PknMove *m = &BONS[k];
    CHECK(pkn_mon5_open(pkn_save_slot(&a2.save, m->from_box, m->from_slot), v) == 0);
    CHECK(pkn_mon67_open(pkn_save_slot(&b2.save, m->to_box, m->to_slot), u) == 1);
    int sp = SP[m->from_box * 10 + m->from_slot]; pkn_mon_info(u, &TB[j], &inf);
    CHECK(inf.species == sp && inf.item == 0 && !inf.shiny && !strcmp(inf.ot, "A") && u[0x1E] == 252 && u[0x62] == 16 && u[0x93] == 1 && u[0xE0] == 49);
    char nm[16]; nome_de(sp, 2, nm); CHECK(!strcmp(inf.name, sp == 500 ? "NIDO♂" : nm));
    if (sp == 412) CHECK(inf.form == 2);
    if (sp == 493) CHECK(inf.form == 0);
    if (sp == 29) CHECK(!memcmp(u, u + 0x18, 3) && u[0x1B] == (u[3] ^ 0x80));
  }
  CHECK(pkn_mon5_open(pkn_save_slot(&a2.save, 0, 6), v) == 1 && g16(v + 8) == 649); /* quem não foi na lista ficou */
  CHECK(!pkn_save_bag_add(&a2.save, &TB[i], 1, 0)); /* 998 + o do Basculin = 999 */
  CHECK(pkn_transfer_check_all(&a2, &b2, &(PknMove){1, 0, 9, 9}, 1, &bad) == PKN_WHY_EGG);
  const uint8_t *bag = a2.save.m + 0x18400; CHECK(g16(bag + 2) == 999 && g16(bag + 4) == 300 && g16(bag + 6) == 1 && g16(bag + 0x7D8) == 20 && g16(bag + 0x898) == 200 && g16(bag + 0x624) == 330);
  uint32_t dex = J[j].g <= PKN_G_ORAS ? 0x15000 : J[j].g == PKN_G_SM ? 0x2A00 : 0x2C00, cau = J[j].g <= PKN_G_ORAS ? 8 : 0x88;
  for (int k = 0; k < NBONS; k++) { int sp = SP[BONS[k].from_box * 10 + BONS[k].from_slot] - 1; CHECK(b2.save.m[dex + cau + (uint32_t)(sp >> 3)] >> (sp & 7) & 1); }
  free(a0.d); free(b0.d); pkn_side_close(&a); pkn_side_close(&b); pkn_side_close(&a2); pkn_side_close(&b2);
}

/* as duas travessias mais velhas, campo por campo; as contas estão em pkm_old.h (o que se põe) e nas regras do Pal Park e do Poké Transfer (o que sai) */
static void test_velhos(int i, int j) {
  PknSide a, b, a2, b2; PknTransferResult r; int bad, g3 = ger(i) == 3, hg = J[j].g == PKN_G_HGSS; uint8_t u[232], v[232]; const PknMove *L = bons(i, j); char s[64];
  novos(i, j); abre_par(&a, &b, i, j);
  pkn_save_box_name(&a.save, 3, s, sizeof s); CHECK(!strcmp(s, "Cxa")); pkn_save_trainer(&a.save, s, sizeof s); CHECK(!strcmp(s, "Zeca"));
  CHECK(a.save.boxes == (g3 ? 14 : 18) && pkn_transfer_ready(&a, &b) == PKN_WHY_OK);
  CHECK(pkn_transfer_check(&a, &b, 0, 6) == PKN_WHY_OK && pkn_transfer_check(&a, &b, 0, 9) == (g3 ? PKN_WHY_MOVE : PKN_WHY_PICHU) && pkn_transfer_check(&a, &b, 1, 0) == PKN_WHY_EGG && pkn_transfer_check(&a, &b, 5, 5) == PKN_WHY_EMPTY);
  CHECK(pkn_transfer_check(&a, &b, a.save.boxes, 0) == PKN_WHY_BAD);
  B a0 = le(P("ds.sav")), b0 = le(P("3ds.sav"));
  CHECK(pkn_transfer_check_all(&a, &b, L, NBONS, &bad) == PKN_WHY_OK && bad == -1);
  CHECK(pkn_transfer_commit(&a, &b, L, NBONS, &r, NULL, NULL) == PKN_TR_OK);
  B ca = le(r.backup_from), cb = le(r.backup_to); CHECK(iguais(&a0, &ca) && iguais(&b0, &cb)); free(ca.d); free(cb.d); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
  abre_par(&a2, &b2, i, j);
  CHECK(!memcmp(a.hash, a2.hash, 32) && !memcmp(b.hash, b2.hash, 32));
  time_t agora = time(NULL); int ano = localtime(&agora)->tm_year - 100;
  const uint8_t *dx = g3 ? b2.save.gen + S4[J[j].g].dex + 4 : b2.save.m + (j ? 0x21408 : 0x21608);
  for (int k = 0; k < NBONS; k++) {
    PknMonInfo inf; int n = L[k].from_box * 10 + L[k].from_slot, sp = especie(i, &L[k]);
    CHECK(pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, L[k].from_box, L[k].from_slot), v) == 0);
    CHECK(pkn_mon_open(J[j].g, pkn_save_slot(&b2.save, L[k].to_box, L[k].to_slot), u) == 1);
    pkn_mon_info(u, &TB[j], &inf);
    CHECK(inf.species == sp && u[0x14] == 70 && u[0x7B] == ano && inf.nature == (int)((g16(u) | (uint32_t)g16(u + 2) << 16) % 25) && !inf.egg);
    CHECK(dx[(sp - 1) >> 3] >> ((sp - 1) & 7) & 1);
    if (g3) {
      int pid = 24 * (1000 + 37 * n), form = sp == 201 ? ((pid >> 8 & 3) << 2 | (pid & 3)) % 28 : sp == 386 ? (i == 6 ? 3 : 1) : 0;
      nome3(sp, s);
      CHECK(!strcmp(inf.name, n == 7 ? "Nini" : s) && inf.nicknamed == (n == 7) && !strcmp(inf.ot, n & 1 ? "Rui" : "ANA") && inf.lang == 2);
      CHECK(inf.item == (IT3[n] > 3 ? IT3[n] - 10 : IT3[n]) && inf.form == form && inf.ability == ((n & 1) && sp % 3 ? sp % 69 + 2 : sp % 70 + 1));
      CHECK(u[0x30] == 48 && u[0x31] == 20 && u[0x34] == 3 && u[0x16] == 5 && u[0x18] == 10 && u[0x23] == 21 && g16(u + 0x3C) == 0xF7 && g16(u + 0x3E) == 0x10 && (u[0x40] & 1) == (n == 4));
      CHECK(g16(u + 0x80) == 55 && g16(u + 0x46) == (J[j].g == PKN_G_DP ? 0 : 55) && u[0x5F] == 3 && u[0x83] == 4 && u[0x86] == (hg ? 4 : 0) && (u[0x84] & 127) == inf.level && u[0x84] >> 7 && inf.level > 1);
    } else {
      CHECK(!strcmp(inf.name, "NIDO\xE1\x84\x80") && !strcmp(inf.ot, "A") && inf.item == 0 && inf.form == (n == 1 ? 2 : n == 4 ? 3 : 0));
      CHECK(g16(u + 0x80) == (n == 8 ? 30010 : 30001) && g16(u + 0x46) == 0 && u[0x83] == 19 && u[0x86] == 0 && u[0x30] == 32 && u[0x31] == 20);
      if (n == 3) CHECK(u[0x15] == 493 % 110 + 1);
    }
  }
  CHECK(pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, 0, 6), v) == 1);
  if (!g3) { /* os itens voltaram, cada um para o seu bolso */
    const uint8_t *m = a2.save.gen + S4[J[i].g].bolsa; int h = J[i].g == PKN_G_HGSS;
    CHECK(g16(m) == 300 && g16(m + 2) == 1 && g16(m + 0x35C) == 330 && g16(m + (h ? 0x520 : 0x51C)) == 20 && g16(m + (h ? 0x5C0 : 0x5BC)) == 200 && g16(m + (h ? 0x6C2 : 0x6BE)) == 999);
    CHECK(!pkn_save_bag_add(&a2.save, &TB[i], 1, 0) && pkn_save_bag_add(&a2.save, &TB[i], 2, 0));
  } else { /* o que não passa: itens da lista, itens que a geração 4 não tem e os oito golpes de HM */
    static const int RUIM[] = {260, 364, 10, 376}; uint8_t *e = pkn_save_slot(&a2.save, 0, 6);
    for (int k = 0; k < 4; k++) { CHECK(pkn_mon_open(J[i].g, e, v) == 1); p16(v + 34, (unsigned)RUIM[k]); pkn_mon_seal(J[i].g, v, e); CHECK(pkn_transfer_check(&a2, &b2, 0, 6) == (k == 3 ? PKN_WHY_OK : PKN_WHY_ITEM)); }
    CHECK(pkn_mon_open(J[i].g, e, v) == 1); p16(v + 50, 291); pkn_mon_seal(J[i].g, v, e); CHECK(pkn_transfer_check(&a2, &b2, 0, 6) == PKN_WHY_MOVE);
  }
  free(a0.d); free(b0.d); pkn_side_close(&a); pkn_side_close(&b); pkn_side_close(&a2); pkn_side_close(&b2);
  novos(i, j); save_de(P("3ds.sav"), j, 0); abre_par(&a, &b, i, j); /* sem a Pokédex Nacional ninguém entra */
  CHECK(pkn_transfer_ready(&a, &b) == PKN_WHY_NO_NATIONAL && pkn_transfer_commit(&a, &b, L, 1, &r, NULL, NULL) == PKN_TR_REFUSED && r.why == PKN_WHY_NO_NATIONAL);
  pkn_side_close(&a); pkn_side_close(&b);
}
/* a Time Capsule, campo por campo; as contas estão em pkm_gb.h (o que se põe) e na seção 3.7 do levantamento (o que sai) */
static void confere_gb(const char *path, int j) { /* as somas, as cópias e as listas do arquivo, contadas de novo */
  B x = le(path), y = le(path); int g = ger(j), cr = j == 14, z = g == 1 ? 33 : 32, n = g == 1 ? 12 : 14;
  fecha12(y.d, g, cr); CHECK(iguais(&x, &y)); free(y.d);
  for (int k = 0; k <= n; k++) { const uint8_t *b = x.d + (k < n ? CX(g, k) : g == 1 ? 0x30C0 : S2[cr].ativa); int e = b[1 + b[0]] != 0xFF; for (int q = 0; q < b[0]; q++) e |= b[1 + q] != b[22 + z * q] && b[1 + q] != 0xFD; CHECK(b[0] <= 20 && !e); }
  if (g == 2) CHECK(!memcmp(x.d + CX(2, 1), x.d + S2[cr].ativa, 0x44E) || x.d[S2[cr].caixa] != 1);
  free(x.d);
}
static void test_capsula(int i, int j) {
  PknSide a, b, a2, b2; PknTransferResult r; int bad, g1 = ger(i) == 1; uint8_t u[232], v[232]; char s[64]; const PknMove *L = bons(i, j);
  novos(i, j); abre_par(&a, &b, i, j);
  pkn_save_box_name(&a.save, 3, s, sizeof s); CHECK(!strcmp(s, g1 ? "" : "Cxa")); pkn_save_trainer(&a.save, s, sizeof s); CHECK(!strcmp(s, "Zeca"));
  CHECK(a.save.boxes == (g1 ? 12 : 14) && a.save.slots == 20 && !pkn_save_slot(&a.save, 0, 20) && pkn_transfer_ready(&a, &b) == PKN_WHY_OK);
  CHECK(pkn_transfer_check(&a, &b, 0, 6) == PKN_WHY_OK && pkn_transfer_check(&a, &b, 0, 9) == (g1 ? PKN_WHY_BAD : PKN_WHY_MAIL) && pkn_transfer_check(&a, &b, 1, 0) == (g1 ? PKN_WHY_UNKNOWN : PKN_WHY_EGG));
  CHECK(pkn_transfer_check(&a, &b, 5, 5) == PKN_WHY_EMPTY && pkn_transfer_check(&a, &b, 0, 20) == PKN_WHY_BAD);
  if (g1) { /* os dois de quem o tipo gravado não é conferido */
    uint8_t *e = pkn_save_slot(&a.save, 0, 6), g = e[1];
    e[0] = e[1] = (uint8_t)dentro1(82); CHECK(pkn_transfer_check(&a, &b, 0, 6) == PKN_WHY_OK); e[0] = e[1] = (uint8_t)dentro1(83); CHECK(pkn_transfer_check(&a, &b, 0, 6) == PKN_WHY_BAD); e[0] = e[1] = g;
  }
  if (!g1) { /* o que a geração 1 não conhece */
    uint8_t *e = pkn_save_slot(&a.save, 0, 6), g[2] = {e[0], e[3]};
    e[0] = e[1] = 152; CHECK(pkn_transfer_check(&a, &b, 0, 6) == PKN_WHY_UNKNOWN); e[0] = e[1] = g[0];
    e[3] = 166; CHECK(pkn_transfer_check(&a, &b, 0, 6) == PKN_WHY_UNKNOWN); e[3] = g[1]; CHECK(pkn_transfer_check(&a, &b, 0, 6) == PKN_WHY_OK);
  }
  CHECK(pkn_transfer_check_all(&a, &b, L, NBONS, &bad) == PKN_WHY_OK);
  CHECK(pkn_transfer_check_all(&a, &b, &(PknMove){0, 0, 0, 20}, 1, &bad) == PKN_WHY_BOX_TAKEN);
  CHECK(pkn_transfer_commit(&a, &b, L, NBONS, &r, NULL, NULL) == PKN_TR_OK); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
  confere_gb(P("ds.sav"), i); confere_gb(P("3ds.sav"), j);
  abre_par(&a2, &b2, i, j);
  CHECK(!memcmp(a.hash, a2.hash, 32) && !memcmp(b.hash, b2.hash, 32) && !memcmp(a.save.m, a2.save.m, a.save.m_n) && !memcmp(b.save.m, b2.save.m, b.save.m_n));
  CHECK(pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, 0, 0), v) == 1 && TB[i].national[v[1]] == 150 && pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, 0, 1), v) == 1 && TB[i].national[v[1]] == 20); /* os que ficaram subiram */
  CHECK(!pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, 0, 2), v) && pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, 1, 0), v) == 1 && !pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, 1, 1), v));
  const uint8_t *dx = b2.save.file + (g1 ? S2[j == 14].dex : 0x25A3); int nd = g1 ? 32 : 19;
  for (int k = 0; k < NBONS; k++) {
    PknMonInfo inf; int n = L[k].from_box * 10 + L[k].from_slot, sp = SP1[n], ev = troca1(ger(i), sp), slot = L[k].to_box ? 0 : L[k].to_slot; uint8_t o[33], *q = u + 1;
    CHECK(pkn_mon_open(J[j].g, pkn_save_slot(&b2.save, L[k].to_box, slot), u) == 1);
    mon12(o, g1 ? 1 : 2, n); pkn_mon_info(u, &TB[j], &inf); nome1(ev, s);
    CHECK(inf.species == ev && inf.level == n * 8 + 5 && !strcmp(inf.name, n == 7 ? "Nini" : s) && inf.nicknamed == (n == 7) && !strcmp(inf.ot, n & 1 ? "Rui" : "ANA") && inf.nature == -1 && inf.ability == -1 && !inf.egg);
    for (int e = 0; e < 2; e++) { int x = (e ? ev : sp) - 1; CHECK(dx[x >> 3] >> (x & 7) & 1 && dx[nd + (x >> 3)] >> (x & 7) & 1); }
    if (g1) {
      CHECK(!memcmp(q + 2, o + 8, 21) && !memcmp(q + 23, o + 29, 4) && q[27] == 70 && !q[28] && !q[29] && !q[30] && inf.item == (n == 5 ? 0x53 : n == 11 ? 0xAD : IT2[n]));
      CHECK(inf.shiny == (n == 2) && inf.gender == (sp == 151 ? 2 : sp == 29 ? 1 : q[21] >> 4 <= 7));
    } else {
      int t = ev == 1 ? 22 : ev == 151 ? 24 : tipo1(ev), dv = q[27] << 8 | q[28], hp = (dv >> 12 & 1) << 3 | (dv >> 8 & 1) << 2 | (dv >> 4 & 1) << 1 | (dv & 1);
      int ex = 0; while (ex < 255 && ex * ex < (q[17] << 8 | q[18])) ex++; /* a raiz, para cima */
      CHECK(!memcmp(q + 8, o + 2, 21) && !memcmp(q + 29, o + 23, 4) && q[7] == IT2[n] && q[4] == 0 && q[5] == t && q[6] == (ev == 1 ? 3 : t));
      CHECK((q[1] << 8 | q[2]) == ((base_hp1(ev) + hp) * 2 + ex / 4) * inf.level / 100 + inf.level + 10);
    }
  }
  /* e volta: o que muda na ida não se perde na volta */
  if (!g1) { PknMonInfo x = {0}, y = {0}; pkn_transfer_preview(&b2, &a2, 0, 5, &x, &y); CHECK(x.species == 65 && y.species == 65 && y.item == 112); }
  pkn_side_close(&a2); pkn_side_close(&b2); pkn_side_close(&a); pkn_side_close(&b);
  save_de(P("3ds.sav"), j, 0); abre_par(&a, &b, i, j); CHECK(pkn_transfer_ready(&a, &b) == PKN_WHY_NO_DEX && pkn_transfer_commit(&a, &b, L, 1, &r, NULL, NULL) == PKN_TR_REFUSED); pkn_side_close(&a); pkn_side_close(&b);
}
/* entre jogos da mesma geração, até a 5: vai todo mundo que o outro conhece, com o item e no ovo, e nenhum byte muda */
static void test_mesma(int i, int j) {
  PknSide a, b, a2, b2; PknTransferResult r; PknMove L[12]; int n = 0, bad, g = ger(i), dp = J[j].g == PKN_G_DP; static uint8_t antes[12][136];
  novos(i, j); abre_par(&a, &b, i, j);
  for (int k = 0; k < 12; k++) {
    PknWhy q = g == 1 && k == 10 ? PKN_WHY_UNKNOWN : g == 2 && k == 9 ? PKN_WHY_MAIL : g == 4 && k == 9 ? PKN_WHY_PICHU : dp && k == 4 ? PKN_WHY_FORM : g == 5 && k == 9 ? PKN_WHY_FUSED : PKN_WHY_OK, w = pkn_transfer_check(&a, &b, k / 10, k % 10);
    CHECK(w == q);
    if (w) continue;
    memcpy(antes[n], pkn_save_slot(&a.save, k / 10, k % 10), (size_t)a.save.slot_size); L[n] = (PknMove){k / 10, k % 10, 2, n}; n++;
  }
  PknMonInfo x, y; CHECK(!pkn_transfer_preview(&a, &b, 0, 0, &x, &y) && x.friendship == y.friendship && x.exp == y.exp && x.item == y.item);
  CHECK(pkn_transfer_check_all(&a, &b, L, n, &bad) == PKN_WHY_OK && pkn_transfer_commit(&a, &b, L, n, &r, NULL, NULL) == PKN_TR_OK); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
  abre_par(&a2, &b2, i, j); CHECK(!memcmp(a.hash, a2.hash, 32) && !memcmp(b.hash, b2.hash, 32));
  if (g < 3) { confere_gb(P("ds.sav"), i); confere_gb(P("3ds.sav"), j); }
  int resta = 0; uint8_t u[232];
  for (int k = 0; k < a2.save.boxes; k++) for (int q = 0; q < a2.save.slots; q++) resta += pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, k, q), u) == 1;
  CHECK(resta == 12 - n);
  for (int k = 0; k < n; k++) {
    CHECK(!memcmp(antes[k], pkn_save_slot(&b2.save, 2, k), (size_t)b2.save.slot_size) && pkn_mon_open(J[j].g, pkn_save_slot(&b2.save, 2, k), u) == 1);
    pkn_mon_info(u, &TB[j], &x);
    if (g == 3) { /* a Pokédex: pego, e visto nos três lugares; o ovo não entra */
      int bit = x.species - 1, id[14]; const uint8_t *z = b2.save.gen, *ini = b2.save.file + (z - b2.save.file) / 0xE000 * 0xE000; unsigned v1 = j == 6 ? 0x988 : 0x5F8, v2 = j == 6 ? 0x3B24 : 0x3A18;
      for (int q = 0; q < 14; q++) id[g16(ini + 0x1000 * q + 0xFF4)] = q;
#define SB1(o) (ini + 0x1000 * id[1 + (o) / 0xF80] + (o) % 0xF80)
      CHECK((z[0x28 + bit / 8] >> (bit & 7) & 1) == !x.egg && (z[0x5C + bit / 8] >> (bit & 7) & 1) == !x.egg && (SB1(v1)[bit / 8] >> (bit & 7) & 1) == !x.egg && (SB1(v2)[bit / 8] >> (bit & 7) & 1) == !x.egg);
      if (x.species == 201 && !x.egg) CHECK(!memcmp(z + 0x1C, u, 4));
    }
  }
  /* e volta, igual */
  CHECK(pkn_transfer_check(&b2, &a2, 2, 0) == PKN_WHY_OK && pkn_transfer_commit(&b2, &a2, &(PknMove){2, 0, 3, 0}, 1, &r, NULL, NULL) == PKN_TR_OK && !memcmp(antes[0], pkn_save_slot(&a2.save, 3, 0), (size_t)a2.save.slot_size)); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
  CHECK(pkn_transfer_commit(&a2, &a2, &(PknMove){3, 0, 4, 0}, 1, &r, NULL, NULL) == PKN_TR_REFUSED); /* o mesmo save dos dois lados */
  pkn_side_close(&a); pkn_side_close(&b); pkn_side_close(&a2); pkn_side_close(&b2);
}
static void test_mesma_gba(void) { /* a Pokédex Nacional */
  PknSide a, b; uint8_t u[80]; PknMonInfo m;
  novos(6, 7); save_de(P("3ds.sav"), 7, 0); abre_par(&a, &b, 6, 7); CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_NO_DEX); pkn_side_close(&a); pkn_side_close(&b);
  for (int j = 6; j < 8; j++) {
    novos(13 - j, j); save_de(P("3ds.sav"), j, 2); abre_par(&a, &b, 13 - j, j); CHECK(!pkn_transfer_ready(&a, &b) && !pkn_save_has_national(&b.save));
    CHECK(pkn_transfer_check(&a, &b, 0, 0) == (j == 6 ? PKN_WHY_NATIONAL : PKN_WHY_OK) && pkn_transfer_check(&a, &b, 0, 1) == (j == 6 ? PKN_WHY_OK : PKN_WHY_NATIONAL) && pkn_transfer_check(&a, &b, 0, 2) == PKN_WHY_OK);
    pkn_side_close(&a); pkn_side_close(&b);
  }
  save_gba(P("rs.sav"), 2); PknTables t = TB[6]; t.group = PKN_G_RS; CHECK(pkn_side_open(&a, P("rs.sav"), &t) == PKN_SV_OK && pkn_save_has_dex(&a.save) && !pkn_save_has_national(&a.save));
  for (int k = 1; k >= 0; k--) { /* o Treecko é de Hoenn; o Bulbasaur, de fora, liga a Nacional do Ruby e do Sapphire */
    CHECK(pkn_mon_open(PKN_G_RS, pkn_save_slot(&a.save, 0, k), u) == 1); pkn_mon_info(u, &t, &m); CHECK(m.species == (k ? 252 : 1));
    pkn_save_dex_register(&a.save, &t, u); pkn_save_seal(&a.save, &t); CHECK(pkn_save_has_national(&a.save) == !k);
  }
  B x = {a.save.file, a.save.file_n, 0}; grava(P("rs.sav"), &x); PknSave s; CHECK(pkn_save_load(P("rs.sav"), PKN_G_RS, &s) == PKN_SV_OK && pkn_save_has_national(&s)); pkn_save_free(&s); pkn_side_close(&a);
}

/* da geração 6 em diante. A origem é montada com o que chegou da geração 5; `mexe` altera um save de 3DS já pronto e refaz as somas */
static void mexe(const char *path, int j, void (*f)(PknSave *, int), int x) { PknSave s; CHECK(pkn_save_load(path, J[j].g, &s) == PKN_SV_OK); f(&s, x); CHECK(!pkn_save_seal(&s, &TB[j])); B b = {s.file, s.file_n, 0}; grava(path, &b); pkn_save_free(&s); }
static void outro_dono(PknSave *s, int j) { uint8_t *t = s->m + S3[J[j].g].tr; int g7 = ger(j) == 7; t[0] = 7; t[5] = 0; t[g7 ? 0x2F : 0x27] = 20; p16(t + (g7 ? 0x38 : 0x48), 'Q'); }
static void enfeita(PknSave *s, int g7) { /* o que a geração 5 não põe */
  uint8_t u[232];
  for (int k = 0; k < NBONS; k++) {
    uint8_t *e = pkn_save_slot(s, BONS[k].to_box, BONS[k].to_slot); CHECK(pkn_mon67_open(e, u) == 1);
    static const int IT6[NBONS] = {300, 200, 20, 0, 330, 1}; p16(u + 0xA, (unsigned)IT6[k]);
    if (!g7) { u[0x2A] = 0x15; u[0x16] = 9; u[0x17] = 9; u[0xDE] = 7; } u[0xA3] = 40; u[0xCA] = 99; u[0x3C] = 0; u[0x6A] = 33;
    if (k == 6) { p32(u + 0xC, 7); u[0xDD] &= 127; memset(u + 0xB0, 0, 24); p16(u + 0xB0, 'Q'); } /* este é de quem vai receber */
    if (k == 7) u[0x77] |= 0x40;
    pkn_mon67_seal(u, e);
  }
}
static void origem_3ds(int i) {
  PknSide a, b; novos(0, i); abre_par(&a, &b, 0, i); CHECK(pkn_transfer_commit(&a, &b, BONS, NBONS, &(PknTransferResult){0}, NULL, NULL) == PKN_TR_OK); pkn_side_close(&a); pkn_side_close(&b);
  B x = le(P("3ds.sav")); grava(P("ds.sav"), &x); free(x.d); mexe(P("ds.sav"), i, enfeita, ger(i) == 7);
}
static int troca_forma(PknSide *a, PknSide *b, int sp, int f, int it, int mv) { /* o que responde a um Pokémon assim na primeira vaga */
  uint8_t u[232], g[232], *e = pkn_save_slot(&a->save, 0, 0); memcpy(g, e, 232); CHECK(pkn_mon67_open(e, u) == 1);
  p16(u + 8, (unsigned)sp); u[0x1D] = (uint8_t)(f << 3); p16(u + 0xA, (unsigned)it); if (mv) p16(u + 0x5A, (unsigned)mv); pkn_mon67_seal(u, e);
  int w = pkn_transfer_check(a, b, 0, 0); memcpy(e, g, 232); return w;
}
/* A vaga vazia como os jogos de 3DS a gravam, medida nos saves deles: a chave é zero, o que vem depois da soma é o começo da cifra dessa chave (00 00 7E E9) e a soma bate. Tudo em zeros não serve: o
 * jogo mostra um ovo. A pergunta não é feita a pkn_mon67_open, que aceita zeros para mostrar como vazia a vaga que uma versão antiga deixou. */
static int vazia_no_jogo(const uint8_t *e) {
  static const uint8_t INI[] = {0, 0, 0, 0, 0, 0}, CIFRA[] = {0, 0, 0x7E, 0xE9};
  unsigned c = 0, k = 0; uint32_t x = 0;
  for (int i = 8; i < 232; i += 2) { x = x * 0x41C64E6Du + 0x6073u; unsigned v = g16(e + i) ^ x >> 16; c += v; if (i == 8) k = v; }
  return !memcmp(e, INI, 6) && !memcmp(e + 8, CIFRA, 4) && (c & 0xFFFF) == g16(e + 6) && !k;
}
static int vagas_em_zeros(const PknSave *s) {
  static const uint8_t z[232]; int n = 0;
  for (int k = 0; k < s->boxes * 30; k++) n += !memcmp(pkn_save_slot(s, k / 30, k % 30), z, 232);
  return n;
}
/* As equipes de batalha da geração 7: 6 de 6 lugares, cada um com a vaga no primeiro byte e a caixa no segundo; FFFF = ninguém. Na geração 6 não há nada ali, e o que houver fica como está. */
#define EQP 72
static uint8_t *equipes(const PknSave *s) { return s->m + (s->group == PKN_G_USUM ? 0x4C00 : s->group == PKN_G_SM ? 0x4800 : 0x4400) + 0x4C4; }
static void poe_equipes(PknSave *s, int destino) {
  uint8_t *e = equipes(s); const PknMove *p = &BONS[1], *u = &BONS[NBONS - 1]; memset(e, 0xFF, EQP);
  if (destino) { e[0] = 0; e[1] = 5; e[4] = 9; e[5] = 4; return; } /* uma vaga em zeros, que é consertada, e uma vazia como o jogo a grava */
  memset(pkn_save_slot(s, 4, 10), 0, 232); /* o que uma versão antiga deixou */
  e[0] = (uint8_t)p->to_slot; e[1] = (uint8_t)p->to_box; e[2] = 9; e[3] = 4; e[4] = (uint8_t)p->to_box; e[5] = (uint8_t)p->to_slot; /* um que vai, um que fica e a mesma dupla ao contrário */
  e[EQP - 2] = (uint8_t)u->to_slot; e[EQP - 1] = (uint8_t)u->to_box; e[EQP - 14] = (uint8_t)p->to_slot; e[EQP - 13] = (uint8_t)p->to_box; /* o último lugar, e o mesmo Pokémon noutra equipe */
}
static void test_3ds(int i, int j) {
  PknSide a, b, a2, b2; PknTransferResult r; PknMove L[NBONS]; int n = 0, sobe = ger(i) < ger(j), g7 = ger(i) == 7; uint8_t u[232], v[232]; static uint8_t antes[NBONS][232];
  origem_3ds(i); g_vazio = 1; save_de(P("3ds.sav"), j, 1); g_vazio = 0; mexe(P("3ds.sav"), j, outro_dono, j);
  mexe(P("ds.sav"), i, poe_equipes, 0); mexe(P("3ds.sav"), j, poe_equipes, 1);
  abre_par(&a, &b, i, j);
  uint8_t ea[EQP], eb[EQP]; memcpy(ea, equipes(&a.save), EQP); memcpy(eb, equipes(&b.save), EQP);
  for (int k = 0; k < NBONS; k++) {
    CHECK(pkn_transfer_check(&a, &b, BONS[k].to_box, BONS[k].to_slot) == (sobe && k == 7 ? PKN_WHY_EGG : PKN_WHY_OK));
    if (sobe && k == 7) continue;
    CHECK(pkn_mon67_open(pkn_save_slot(&a.save, BONS[k].to_box, BONS[k].to_slot), antes[n]) == 1); L[n++] = (PknMove){BONS[k].to_box, BONS[k].to_slot, 5, k};
  }
  /* quem fica */
  CHECK(troca_forma(&a, &b, 25, 1, 0, 0) == (g7 ? PKN_WHY_OK : PKN_WHY_COSPLAY) && troca_forma(&a, &b, 646, 1, 0, 0) == PKN_WHY_FUSED && troca_forma(&a, &b, 646, 0, 0, 0) == PKN_WHY_OK);
  if (g7) CHECK(troca_forma(&a, &b, 800, 2, 0, 0) == PKN_WHY_FUSED && troca_forma(&a, &b, 800, 0, 0, 0) == PKN_WHY_OK);
  if (i == 5 && j == 4) CHECK(troca_forma(&a, &b, 805, 0, 0, 0) == PKN_WHY_UNKNOWN);
  if (!sobe) CHECK(troca_forma(&a, &b, 1, 0, j == 2 ? 718 : j == 3 ? 776 : j == 4 ? 948 : 960, 0) == PKN_WHY_ITEM && troca_forma(&a, &b, 1, 0, j == 2 ? 717 : 775, 0) == PKN_WHY_OK);
  if (i == 3 && j == 2) CHECK(troca_forma(&a, &b, 1, 0, 0, 619) == PKN_WHY_UNKNOWN);
  if (i != j) {
    uint8_t *f = TB[i].personal + 300 * TB[i].per_size + 0x20, *h = TB[j].personal + 300 * TB[j].per_size + 0x20, gf = *f, gh = *h;
    CHECK(troca_forma(&a, &b, 300, 3, 0, 0) == PKN_WHY_OK); *f = 5; *h = 2; CHECK(troca_forma(&a, &b, 300, 3, 0, 0) == PKN_WHY_FORM && troca_forma(&a, &b, 300, 1, 0, 0) == PKN_WHY_OK); *f = gf; *h = gh;
  }
  CHECK(pkn_transfer_commit(&a, &b, L, n, &r, NULL, NULL) == PKN_TR_OK); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
  abre_par(&a2, &b2, i, j); CHECK(!memcmp(a.hash, a2.hash, 32) && !memcmp(b.hash, b2.hash, 32));
  if (g7) { memset(ea, 0xFF, 2); memset(ea + EQP - 2, 0xFF, 2); memset(ea + EQP - 14, 0xFF, 2); } /* quem saiu deixa as equipes; os outros lugares não mudam */
  if (ger(j) == 7) memset(eb, 0xFF, 2);
  CHECK(!memcmp(ea, equipes(&a2.save), EQP) && !memcmp(eb, equipes(&b2.save), EQP));
  CHECK(!vagas_em_zeros(&a2.save) && !vagas_em_zeros(&b2.save)); /* as que uma versão antiga deixou são consertadas, dos dois lados */
  for (int q = 0; q < n; q++) {
    int k = L[q].to_slot, ovo = k == 7, dono = k == 6, sp; const uint8_t *p = antes[q]; PknMonInfo m;
    CHECK(pkn_mon67_open(pkn_save_slot(&a2.save, L[q].from_box, L[q].from_slot), v) == 0 && pkn_mon67_open(pkn_save_slot(&b2.save, 5, k), u) == 1);
    CHECK(vazia_no_jogo(pkn_save_slot(&a2.save, L[q].from_box, L[q].from_slot)));
    pkn_mon_info(u, &TB[j], &m); sp = m.species; CHECK(m.egg == ovo);
    CHECK(u[0x93] == (ovo ? p[0x93] : !dono) && g16(u + 0x78) == (ovo || dono ? 'Z' : 'Q') && u[0x92] == (ovo || dono) && u[0xCA] == 99 && u[0xA3] == (ovo || dono ? 40 : 0));
    if (!ovo && !dono) CHECK(u[0xA2] == 70 && u[0xA4] == !g7 && u[0xA5] == (g7 ? 0 : 4) && u[0x95] == 20 && u[0x97] == 49);
    CHECK(g16(u + 0xA) == (sobe ? 0 : g16(p + 0xA)));
    if (sobe) CHECK(g16(u + 0x16) == 0x111 && !u[0x2A] && !u[0xDE] && u[0x62] == TB[j].pp[33] * 8 / 5 && u[0x14] == pkn_personal(&TB[j], sp, m.form)[0x18 + (u[0x15] == 4 ? 2 : u[0x15] - 1)]);
    /* e nada mais mudou */
    static const uint8_t M6[][2] = {{6, 2}, {0xA, 2}, {0x14, 4}, {0x2A, 1}, {0x62, 4}, {0x78, 34}, {0xA2, 8}, {0xDE, 1}}, M[][2] = {{6, 2}, {0x78, 34}, {0xA2, 8}};
    memcpy(v, p, 232); for (size_t z = 0; z < (sobe ? sizeof M6 : sizeof M) / 2; z++) { const uint8_t *c = sobe ? M6[z] : M[z]; memcpy(v + c[0], u + c[0], c[1]); }
    CHECK(!memcmp(u, v, 232));
    if (ovo) CHECK(!memcmp(u, p, 232));
  }
  if (sobe) { /* cada item no seu bolso da mochila da geração 6 */
    const uint8_t *bag = a2.save.m + 0x400; int or_ = i == 3;
    CHECK(g16(bag) == 300 && g16(bag + 2) == 1 && g16(bag + 4) == 1 && g16(bag + 0x7C0) == 330 && g16(bag + (or_ ? 0x970 : 0x968)) == 20 && g16(bag + (or_ ? 0xA70 : 0xA68)) == 200);
    p16(a2.save.m + 0x402, 999); CHECK(!pkn_save_bag_add(&a2.save, &TB[i], 300, 0) && pkn_save_bag_add(&a2.save, &TB[i], 301, 0) && pkn_save_bag_add(&a2.save, &TB[i], 0, 1) && !pkn_save_bag_add(&a2.save, &TB[i], 776, 0));
  }
  if (g7) { /* o cristal Z não sai da mochila de onde está */
    PknMonInfo x, y; uint8_t *e = pkn_save_slot(&b2.save, 5, 0); CHECK(pkn_mon67_open(e, u) == 1); p16(u + 0xA, 780); pkn_mon67_seal(u, e);
    CHECK(!pkn_transfer_preview(&b2, &a2, 5, 0, &x, &y) && x.item == 780 && !y.item);
    CHECK(pkn_is_z_crystal(776) && pkn_is_z_crystal(836) && pkn_is_z_crystal(921) && pkn_is_z_crystal(947) && !pkn_is_z_crystal(775) && !pkn_is_z_crystal(796) && !pkn_is_z_crystal(837) && !pkn_is_z_crystal(933) && !pkn_is_z_crystal(0));
  }
  pkn_side_close(&a); pkn_side_close(&b); pkn_side_close(&a2); pkn_side_close(&b2);
  save_de(P("3ds.sav"), j, 0); abre_par(&a, &b, i, j); CHECK(pkn_transfer_ready(&a, &b) == PKN_WHY_NO_DEX); pkn_side_close(&a); pkn_side_close(&b);
}

/* do Virtual Console para a geração 7: as contas da seção 3.8, refeitas aqui */
static int cheios(const uint8_t *u) { int n = 0; for (int q = 0; q < 6; q++) n += (g32(u + 0x74) >> 5 * q & 31) == 31; return n; }
static int mochila2(const PknSave *s, int cr, const char *itens, size_t ni, const char *bolas, size_t nb, int tm) { const uint8_t *d = s->file + 0x23E6 + cr; return !memcmp(d + 0x39, itens, ni) && !memcmp(d + 0x7E, bolas, nb) && d[8] == tm; }
static void test_vc(int i, int j) {
  PknSide a, b, a2, b2; PknTransferResult r; PknTrainer t; int g1 = ger(i) == 1, n = 0; uint8_t u[232], w[232], v[232]; char s[64]; PknMonInfo inf;
  static const int VER[4] = {35, 38, 39, 41}; PknMove L[NBONS]; const PknDate dia = {2026, 12, 24};
  for (int k = 0; k < NBONS; k++) L[n++] = BONS_VC[k];
  novos(i, j); abre_par(&a, &b, i, j); pkn_save_trainer_info(&b.save, &t);
  CHECK(TB[i].version == VER[i - 11] && pkn_transfer_ready(&a, &b) == PKN_WHY_OK);
  for (int k = 0; k < n; k++) CHECK(pkn_transfer_check(&a, &b, L[k].from_box, L[k].from_slot) == PKN_WHY_OK);
  CHECK(pkn_transfer_check(&a, &b, 5, 5) == PKN_WHY_EMPTY && pkn_transfer_check(&a, &b, 0, 20) == PKN_WHY_BAD);
  if (!g1) CHECK(pkn_transfer_check(&a, &b, 0, 9) == PKN_WHY_MAIL && pkn_transfer_check(&a, &b, 0, 1) == PKN_WHY_OK && pkn_transfer_check(&a, &b, 1, 0) == PKN_WHY_EGG);
  { /* o Mew: só o de treinador GF e número 22796 */
    uint8_t *e = pkn_save_slot(&a.save, 0, 4); int id = g1 ? 13 : 7, ot = g1 ? 34 : 33, dv = g1 ? 28 : 22; if (!g1) e[2] = 0;
    CHECK(pkn_transfer_check(&a, &b, 0, 4) == PKN_WHY_MEW);
    e[id] = 22796 >> 8; e[id + 1] = 22796 & 255; CHECK(pkn_transfer_check(&a, &b, 0, 4) == PKN_WHY_MEW);
    memset(e + ot, 0, 11); txt1(e + ot, "GF", 11); CHECK(pkn_transfer_check(&a, &b, 0, 4) == PKN_WHY_OK);
    e[id]++; CHECK(pkn_transfer_check(&a, &b, 0, 4) == PKN_WHY_MEW); e[id]--;
    for (int k = 0; k < 40; k++) { e[dv] = (uint8_t)(k * 7); CHECK(!pkn_convert_vc_to_7(e, &TB[i], &TB[j], &t, dia, u) && cheios(u) >= 5 && u[0x1D] == 5 && g16(u + 0xC) == 22796); }
  }
  uint8_t *e = pkn_save_slot(&a.save, 0, 0), g[56]; memcpy(g, e, 56);
  if (!g1) {
    e[0] = e[1] = 251; e[32] = 29; CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_CELEBI); e[32] = 30; CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_OK);
    CHECK(!pkn_convert_vc_to_7(e, &TB[i], &TB[j], &t, dia, u) && u[0x1D] == 5 && cheios(u) >= 5);
    e[0] = e[1] = 236; e[4] = 146; CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_ODD_EGG); e[0] = e[1] = 237; CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_ODD_EGG); e[0] = e[1] = 115; CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_OK);
    e[0] = e[1] = 201; e[22] = 0x54; e[23] = 0x32; CHECK(!pkn_convert_vc_to_7(e, &TB[i], &TB[j], &t, dia, u) && u[0x1D] == (16 << 3 | 4)); /* 10 10 01 01 = 165; 165 / 10: a letra Q */
  } else { e[9] = 166; CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_UNKNOWN); }
  memcpy(e, g, 56);
  static const uint8_t LET[2][8] = {{0x92, 0xE1, 0xBD, 0xF5, 0xEF, 0xE4, 0x50}, {0x92, 0xE1, 0xD4, 0xF5, 0xEF, 0xD3, 0x50}}; /* S, PK, 's, a fêmea, o macho e 'r (letras juntas), em cada geração */
  static const uint16_t QUER[12] = {'S', 'P', 'K', 0x2019, 's', 0xE08F, 0xE08E, 0x2019, 'r'};
  memcpy(e + (g1 ? 45 : 44), LET[!g1], 7); CHECK(!pkn_convert_vc_to_7(e, &TB[i], &TB[j], &t, dia, u));
  int ig = 1; for (int k = 0; k < 12; k++) ig &= g16(u + 0x40 + 2 * k) == QUER[k] || (QUER[k] == 0x2019 && g16(u + 0x40 + 2 * k) == '\''); CHECK(ig && u[0x77] >> 7);
  memcpy(e, g, 56);
  int brilhos = 0; /* uma amostra dos potenciais, com todos os que brilham e os vizinhos deles: brilha se e só se brilhava, e o sexo sai do ataque */
  for (int x = 0; x < 1800 + 16 * 5; x++) {
    int k = x < 1800 ? x * 37 % 65536 : (x - 1800) / 5 << 12 | (0xAA8 + (x - 1800) % 5);
    if (x < 1800 && (k & 0xFFF) == 0xAAA) continue;
    e[g1 ? 28 : 22] = (uint8_t)(k >> 8); e[g1 ? 29 : 23] = (uint8_t)k;
    if (pkn_convert_vc_to_7(e, &TB[i], &TB[j], &t, dia, u)) { CHECK(0); break; }
    int br = (g16(u + 0xC) ^ g16(u + 0xE) ^ g16(u + 0x18) ^ g16(u + 0x1A)) < 16, at = k >> 12, quer = (k & 0xFFF) == 0xAAA && (at & 2);
    brilhos += br; if (br != quer || u[0x1D] != (at <= 7) << 1 || cheios(u) < 3) { CHECK(0); break; }
  }
  CHECK(brilhos == 8); memcpy(e, g, 56);
  pkn_side_close(&a); pkn_side_close(&b); abre_par(&a, &b, i, j);
  CHECK(pkn_transfer_commit(&a, &b, L, n, &r, NULL, NULL) == PKN_TR_OK); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
  confere_gb(P("ds.sav"), i); abre_par(&a2, &b2, i, j);
  CHECK(!memcmp(a.hash, a2.hash, 32) && !memcmp(b.hash, b2.hash, 32) && !memcmp(b.save.m, b2.save.m, b.save.m_n));
  if (!g1) CHECK(mochila2(&a2.save, i == 14, "\5\x10\x63\x52\x63\x52\6\x70\1\3\1\xFF", 12, "\1\5\x63\xFF", 4, 3)); /* o 112 e o 3 abriram pilhas, o 82 e a bola somaram e o TM também */
  uint32_t dex = J[j].g == PKN_G_SM ? 0x2A00 : 0x2C00;
  for (int k = 0; k < n; k++) {
    uint8_t o[33]; int q = L[k].from_box * 10 + L[k].from_slot, sp = SP1[q], cv = sp % 6; mon12(o, g1 ? 1 : 2, q); const uint8_t *c = o + (g1 ? 8 : 2);
    CHECK(pkn_mon67_open(pkn_save_slot(&b2.save, L[k].to_box, L[k].to_slot), u) == 1); pkn_mon_info(u, &TB[j], &inf);
    uint32_t ex = (uint32_t)c[6] << 16 | (uint32_t)c[7] << 8 | c[8], e0 = g32(u + 0x10); int lv = pkn_level(cv, ex), oc = sp % 100 != sp % 150, dv = c[19] << 8 | c[20];
    CHECK(e0 <= ex && (lv == 1 ? e0 == 0 : pkn_level(cv, e0) == lv && pkn_level(cv, e0 - 1) == lv - 1) && (u[0xDD] & 127) == lv && inf.level == lv);
    CHECK(inf.species == sp && inf.nature == (int)(ex % 25) && inf.ability == (oc ? sp % 100 + 1 : sp % 150 + 1) && u[0x15] == (oc ? 4 : 1) && inf.item == 0 && inf.shiny == (q == 2));
    CHECK(inf.gender == (sp == 29 ? 1 : sp > 149 ? 2 : dv >> 12 <= 7) && inf.nicknamed == (q == 7) && !strcmp(inf.ot, q & 1 ? "Rui" : "ANA"));
    nome_de(sp, 2, s); CHECK(!strcmp(inf.name, q == 7 ? "Nini" : s) && g16(u + 0xC) == (c[4] << 8 | c[5]) && !g16(u + 0xE));
    for (int z = 0; z < 4; z++) { int up = z == 0 ? 3 : z == 1; CHECK(g16(u + 0x5A + 2 * z) == c[z] && u[0x62 + z] == (c[z] ? TB[j].pp[c[z]] * (5 + up) / 5 : 0) && u[0x66 + z] == up); }
    static const uint8_t zero[6]; CHECK(!memcmp(u + 0x1E, zero, 6) && cheios(u) >= 3 && u[0xDC] == 4 && u[0xDF] == VER[i - 11] && g16(u + 0xDA) == (g1 ? 30013 : 30017) && u[0xE3] == 2 && u[0xE0] == 49 && u[0x93] == 1 && g16(u + 0x78) == 'Z' && u[0xCA] == 70);
    CHECK(b2.save.m[dex + 0x88 + (uint32_t)((sp - 1) >> 3)] >> ((sp - 1) & 7) & 1);
    CHECK(!pkn_convert_vc_to_7(pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, 0, 0), v) == 1 ? v : g, &TB[i], &TB[j], &t, dia, u) && !pkn_convert_vc_to_7(v, &TB[i], &TB[j], &t, dia, w) && !memcmp(u, w, 232)); /* refazer dá o mesmo */
  }
  pkn_side_close(&a2); pkn_side_close(&b2); pkn_side_close(&a); pkn_side_close(&b);
  save_de(P("3ds.sav"), j, 0); abre_par(&a, &b, i, j); CHECK(pkn_transfer_ready(&a, &b) == PKN_WHY_NO_DEX && pkn_transfer_commit(&a, &b, L, 1, &r, NULL, NULL) == PKN_TR_REFUSED); pkn_side_close(&a); pkn_side_close(&b);
}
/* da geração 2 para a 3: as contas são as da seção 3.12 */
static void test_23(int i, int j) {
  PknSide a, b, a2, b2; PknTransferResult r; int bad, cr = i == 14, e3 = J[j].g == PKN_G_E; uint8_t u[232], w[232], g[56]; char s[64]; const PknMove *L = bons(i, j); PknMonInfo inf;
  static const int PAR[12] = {0, 195, 0, 179, 1, 0, 0, 4, 0, 0, 0, 187}; /* o item de cada um depois da passagem; o 200 é um TM */
  novos(i, j); abre_par(&a, &b, i, j);
  CHECK(pkn_transfer_ready(&a, &b) == PKN_WHY_OK && pkn_transfer_check(&a, &b, 0, 6) == PKN_WHY_OK && pkn_transfer_check(&a, &b, 0, 9) == PKN_WHY_MAIL && pkn_transfer_check(&a, &b, 1, 0) == PKN_WHY_EGG && pkn_transfer_check(&a, &b, 5, 5) == PKN_WHY_EMPTY);
  CHECK(TB[j].version == (e3 ? 3 : 4) && TB[j].pp[1] == 35 && TB[j].pp[2] == 25 && TB[i].pocket[200] == 4 && TB[i].pocket[1] == 3);
  const PknRoute *rt = pkn_route(J[i].g, J[j].g); CHECK(!pkn_item_returns(rt, 0) && !pkn_item_returns(rt, 112) && pkn_item_returns(rt, 200) && pkn_item_returns(rt, 255) && !pkn_item_2_to_3(-1) && !pkn_item_2_to_3(175) && pkn_item_2_to_3(174) == 142);
  uint8_t *e = pkn_save_slot(&a.save, 0, 0); memcpy(g, e, 56);
  e[3] = 252; CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_UNKNOWN); memcpy(e, g, 56);
  e[0] = e[1] = 201; e[22] = 0x54; e[23] = 0x32; CHECK(!pkn_convert_2_to_3(e, &TB[i], &TB[j], u)); pkn_mon_info(u, &TB[j], &inf); CHECK(inf.species == 201 && inf.form == 16 && inf.gender == 2); memcpy(e, g, 56);
  static const uint8_t LET[] = {0x92, 0xE1, 0xD4, 0xF5, 0xEF, 0xD3, 0x9E, 0x7F, 0xE6, 0x50}; /* S, PK, 's, a fêmea, o macho, 'r, o colchete, um espaço e a interrogação */
  memcpy(e + 44, LET, sizeof LET); CHECK(!pkn_convert_2_to_3(e, &TB[i], &TB[j], u)); pkn_mon_info(u, &TB[j], &inf); CHECK(!strcmp(inf.name, "SPK\xE2\x80\x99s\xE2\x99\x80\xE2\x99\x82\xE2\x80\x99r(") && inf.nicknamed);
  memcpy(e, g, 56);
  int brilhos = 0; /* todos os que brilham, os vizinhos deles e uma amostra do resto: brilho, sexo, natureza e IVs */
  for (int x = 0; x < 700 + 16 * 3; x++) {
    int k = x < 700 ? x * 97 % 65536 : (x - 700) / 3 << 12 | (0xAA9 + (x - 700) % 3), quer = (k & 0xFFF) == 0xAAA && k >> 12 & 2, hp = (k >> 12 & 1) << 3 | (k >> 8 & 1) << 2 | (k >> 4 & 1) << 1 | (k & 1);
    if (x < 700 && (k & 0xFFF) == 0xAAA) continue;
    e[22] = (uint8_t)(k >> 8); e[23] = (uint8_t)k; e[11] = (uint8_t)x; e[9] = (uint8_t)(x % 16);
    if (pkn_convert_2_to_3(e, &TB[i], &TB[j], u)) { CHECK(0); break; }
    pkn_mon_info(u, &TB[j], &inf); brilhos += inf.shiny; uint32_t ex = (uint32_t)e[9] << 16 | (uint32_t)e[10] << 8 | e[11];
    if (inf.shiny != quer || inf.gender != (k >> 12 <= 7) || inf.nature != (int)(ex % 25) || inf.exp != ex || inf.iv[0] != 2 * hp + 1 || inf.iv[1] != 2 * (k >> 12) + 1 || inf.iv[2] != 2 * (k >> 8 & 15) + 1 || inf.iv[3] != 2 * (k >> 4 & 15) + 1 || inf.iv[4] != 2 * (k & 15) + 1 || inf.iv[5] != inf.iv[4]) { CHECK(0); break; }
  }
  CHECK(brilhos == 8); memcpy(e, g, 56);
  if (i == 13 && j == 6) { /* e ninguém passa a brilhar por acaso, o que aconteceria com um em 8192 */
    int azar = 0; for (int x = 0; x < 60000; x++) { e[10] = (uint8_t)(x >> 8); e[11] = (uint8_t)x; if (pkn_convert_2_to_3(e, &TB[i], &TB[j], u)) { CHECK(0); break; } azar += (g16(u) ^ g16(u + 2) ^ g16(u + 4)) < 8; }
    CHECK(!azar); memcpy(e, g, 56);
  }
  pkn_side_close(&a); pkn_side_close(&b); abre_par(&a, &b, i, j);
  CHECK(pkn_transfer_check_all(&a, &b, L, NBONS, &bad) == PKN_WHY_OK && pkn_transfer_commit(&a, &b, L, NBONS, &r, NULL, NULL) == PKN_TR_OK); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
  confere_gb(P("ds.sav"), i); abre_par(&a2, &b2, i, j);
  CHECK(!memcmp(a.hash, a2.hash, 32) && !memcmp(b.hash, b2.hash, 32) && mochila2(&a2.save, cr, "\3\x10\x63\x52\x63\x52\5\xFF", 8, "\1\5\x62\xFF", 4, 3)); /* só o TM voltou */
  for (int k = 0; k < NBONS; k++) {
    uint8_t o[32]; int q = L[k].from_box * 10 + L[k].from_slot, sp = SP1[q], bit = sp - 1; mon12(o, 2, q); const uint8_t *c = o + 2;
    CHECK(pkn_mon_open(J[j].g, pkn_save_slot(&b2.save, L[k].to_box, L[k].to_slot), u) == 1); pkn_mon_info(u, &TB[j], &inf); nome3(sp, s);
    uint32_t ex = (uint32_t)c[6] << 16 | (uint32_t)c[7] << 8 | c[8]; int lv = pkn_level(sp % 6, ex);
    CHECK(inf.species == sp && inf.exp == ex && inf.level == lv && inf.nature == (int)(ex % 25) && inf.item == PAR[q] && inf.shiny == (q == 2) && !inf.egg && inf.nicknamed == (q == 7) && !strcmp(inf.name, q == 7 ? "Nini" : s) && !strcmp(inf.ot, q & 1 ? "Rui" : "ANA"));
    CHECK(g16(u + 4) == (c[4] << 8 | c[5]) && !g16(u + 6) && u[0x12] == 2 && u[0x13] == 2 && u[41] == 70 && !u[0x44] && inf.met == PKN_MET_TRADE && inf.met_level == o[31] && inf.ball == 4 && inf.origin == TB[j].version && g16(u + 0x46) >> 15 == 0 && u[0x4F] == (sp == 151 ? 0x80 : 0));
    static const uint8_t zero[12]; CHECK(!memcmp(u + 56, zero, 12) && u[40] == (3 | 1 << 2));
    for (int z = 0; z < 4; z++) { int up = z == 0 ? 3 : z == 1; CHECK(g16(u + 44 + 2 * z) == c[z] && u[52 + z] == (c[z] ? TB[j].pp[c[z]] * (5 + up) / 5 : 0)); }
    CHECK(inf.ability == (u[75] >> 7 && sp % 3 ? sp % 69 + 2 : sp % 70 + 1) && (!(sp % 3) || (u[75] >> 7) == (u[0] & 1)));
    CHECK(b2.save.gen[0x28 + bit / 8] >> (bit & 7) & 1);
  }
  CHECK(pkn_mon_open(J[i].g, pkn_save_slot(&a2.save, 0, 0), w) == 1 && !pkn_convert_2_to_3(w, &TB[i], &TB[j], u) && !pkn_convert_2_to_3(w, &TB[i], &TB[j], w + 100) && !memcmp(u, w + 100, 80)); /* refazer dá o mesmo */
  w[31] = 0x80; CHECK(!pkn_convert_2_to_3(w, &TB[i], &TB[j], u) && g16(u + 0x46) >> 15 == cr); /* o sexo do treinador: só o Crystal o guarda */
  pkn_side_close(&a2); pkn_side_close(&b2); pkn_side_close(&a); pkn_side_close(&b);
  novos(i, j); save_de(P("3ds.sav"), j, 0); abre_par(&a, &b, i, j); CHECK(pkn_transfer_ready(&a, &b) == PKN_WHY_NO_DEX); pkn_side_close(&b);
  save_de(P("3ds.sav"), j, 2); CHECK(pkn_side_open(&b, P("3ds.sav"), &TB[j]) == PKN_SV_OK); e = pkn_save_slot(&a.save, 0, 0); /* sem a Nacional, só os da região */
  e[0] = e[1] = 152; CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_NATIONAL); e[0] = e[1] = 25; CHECK(pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_OK);
  /* a mochila: pilhas, bolsos cheios, o PC e o que não cabe em lugar nenhum */
  uint8_t *d = a.save.file + 0x23E6 + cr, *it = d + 0x39, *pc = d + 0x98;
#define GUARDA(x, y) pkn_save_bag_add(&a.save, &TB[i], x, y)
  CHECK(!GUARDA(7, 1) && !GUARDA(195, 1) && !GUARDA(220, 1) && !GUARDA(180, 1) && !GUARDA(250, 1) && !GUARDA(255, 1) && GUARDA(0, 1) && GUARDA(249, 1) && d[56] == 1 && GUARDA(221, 1) && d[28] == 1 && GUARDA(191, 1) && d[0] == 1 && GUARDA(194, 1) && d[3] == 1);
  d[8] = 99; CHECK(!GUARDA(200, 0)); it[0] = 20; for (int k = 0; k < 20; k++) { it[1 + 2 * k] = (uint8_t)(10 + k); it[2 + 2 * k] = 99; } it[41] = 0xFF; it[4] = 98;
  CHECK(GUARDA(11, 0) && it[4] == 98 && GUARDA(11, 1) && it[4] == 99 && !pc[0] && GUARDA(11, 1) && pc[0] == 1 && pc[1] == 11 && pc[2] == 1 && pc[3] == 0xFF && GUARDA(11, 1) && pc[0] == 1 && pc[2] == 2 && it[0] == 20 && it[41] == 0xFF);
  pc[0] = 50; for (int k = 0; k < 50; k++) { pc[1 + 2 * k] = (uint8_t)(100 + k); pc[2 + 2 * k] = 9; } pc[101] = 0xFF; CHECK(GUARDA(120, 0) && !GUARDA(12, 0)); pc[0] = 51; CHECK(!GUARDA(120, 0)); it[0] = 200; CHECK(!GUARDA(11, 0));
#undef GUARDA
  pkn_side_close(&a); pkn_side_close(&b);
  novos(i, 5); B x = le(P("ds.sav")); d = x.d + 0x23E6 + cr; d[8] = 99; fecha12(x.d, 2, cr); grava(P("ds.sav"), &x); free(x.d); /* o TM não cabe: ninguém vai, nas duas passagens */
  abre_par(&a, &b, i, 5); CHECK(pkn_transfer_check_all(&a, &b, BONS_VC, NBONS, &bad) == PKN_WHY_BAG_FULL && bad == 2); pkn_side_close(&a); pkn_side_close(&b);
}
static void test_saves_gb(void) {
  PknSave s; uint8_t u[232];
  for (int i = 11; i < NJ; i++) {
    int g = ger(i), cr = i == 14; save_de(P("v.sav"), i, 1); B x = le(P("v.sav")); uint8_t *d = x.d; size_t ativa = g == 1 ? 0x30C0 : S2[cr].ativa;
#define ABRE() (grava(P("v.sav"), &x), pkn_save_load(P("v.sav"), J[i].g, &s))
    CHECK(ABRE() == PKN_SV_OK && !pkn_mon_open(J[i].g, pkn_save_slot(&s, 1, 2), u) && pkn_mon_open(J[i].g, pkn_save_slot(&s, 1, 1), u) == 1 && TB[i].national[u[1]] == 61); /* vale a caixa de agora, não a cópia velha */
    CHECK(!pkn_save_seal(&s, &TB[i]) && !memcmp(s.file, d, x.n)); pkn_save_free(&s); /* sem nada a mudar, nenhum byte muda */
    d[ativa] = 21; fecha12(d, g, cr); CHECK(ABRE() == PKN_SV_DAMAGED); d[ativa] = 2;
    d[ativa + 2] = 0xFF; fecha12(d, g, cr); CHECK(ABRE() == PKN_SV_DAMAGED); d[ativa + 2] = d[ativa + 22 + (g == 1 ? 33 : 32)]; fecha12(d, g, cr);
    d[0x2700] ^= 1; CHECK(ABRE() == (g == 1 ? PKN_SV_DAMAGED : PKN_SV_OK)); /* a geração 2 tem a segunda cópia */
    if (g == 2) {
      d[0x2700] ^= 1; CHECK(!memcmp(s.file + 0x2009, d + 0x2009, S2[cr].fim - 0x2009)); pkn_save_free(&s); d[0x2700] ^= 1;
      d[S2[cr].outra] ^= 1; CHECK(ABRE() == PKN_SV_DAMAGED);
    }
    memset(d, 0xFF, x.n); CHECK(ABRE() == PKN_SV_EMPTY); memset(d, 0, x.n); CHECK(ABRE() == PKN_SV_EMPTY); free(x.d);
  }
  /* geração 1, quando o jogador ainda não trocou de caixa: o jogo apagaria as doze na primeira troca, então o que está nelas não existe */
  save_gb(P("v.sav"), 1, 0, 1); B x = le(P("v.sav")); x.d[0x284C] = 1; fecha12(x.d, 1, 0); grava(P("v.sav"), &x);
  CHECK(pkn_save_load(P("v.sav"), PKN_G_RB, &s) == PKN_SV_OK && !*pkn_save_slot(&s, 0, 0) && *pkn_save_slot(&s, 1, 0));
  CHECK(!pkn_save_seal(&s, &TB[11]) && !memcmp(s.file, x.d, x.n)); /* e abrir não muda isso */
  memcpy(pkn_save_slot(&s, 1, 9), pkn_save_slot(&s, 1, 1), 56); CHECK(!pkn_save_seal(&s, &TB[11]) && s.file[0x284C] == 1 && s.file[0x30C0] == 3 && *pkn_save_slot(&s, 1, 2)); /* na caixa de agora também não */
  memcpy(pkn_save_slot(&s, 7, 4), pkn_save_slot(&s, 1, 1), 56); CHECK(!pkn_save_seal(&s, &TB[11]) && s.file[0x284C] == 0x81 && s.file[CX(1, 7)] == 1 && !s.file[CX(1, 0)] && !s.file[CX(1, 1)]);
  pkn_save_free(&s); free(x.d);
}
static void test_saves_velhos(void) {
  PknSave s;
  save_gba(P("v.sav"), 1); B x = le(P("v.sav")); /* vale a cópia mais nova; estragada, a outra (que não tem Pokémon); as duas estragadas, nenhuma */
  CHECK(pkn_save_load(P("v.sav"), PKN_G_E, &s) == PKN_SV_OK && g16(pkn_save_slot(&s, 0, 0)) == 24000); pkn_save_free(&s);
  x.d[0xE000 + 0x100] ^= 1; grava(P("v.sav"), &x); CHECK(pkn_save_load(P("v.sav"), PKN_G_E, &s) == PKN_SV_OK && !g16(pkn_save_slot(&s, 0, 0))); pkn_save_free(&s);
  x.d[0x100] ^= 1; grava(P("v.sav"), &x); CHECK(pkn_save_load(P("v.sav"), PKN_G_E, &s) == PKN_SV_DAMAGED);
  memset(x.d, 0xFF, x.n); grava(P("v.sav"), &x); free(x.d); CHECK(pkn_save_load(P("v.sav"), PKN_G_E, &s) == PKN_SV_EMPTY);
  static const PknGroup G[] = {PKN_G_DP, PKN_G_PT, PKN_G_HGSS};
  for (int k = 0; k < 3; k++) {
    save_ds4(P("v.sav"), G[k], 1); x = le(P("v.sav"));
    CHECK(pkn_save_load(P("v.sav"), G[k], &s) == PKN_SV_OK && s.gen == s.file + 0x40000 && s.m == s.file + 0x40000 + S4[G[k]].box); pkn_save_free(&s);
    CHECK(pkn_save_load(P("v.sav"), G[(k + 1) % 3], &s) == PKN_SV_DAMAGED);
    x.d[0x40000 + S4[G[k]].box + 0x200] ^= 1; grava(P("v.sav"), &x); /* só as caixas novas estragaram: valem as da outra metade */
    CHECK(pkn_save_load(P("v.sav"), G[k], &s) == PKN_SV_OK && s.gen == s.file + 0x40000 && s.m == s.file + S4[G[k]].box); pkn_save_free(&s);
    x.d[0x40000 + 0x200] ^= 1; x.d[0x200] ^= 1; grava(P("v.sav"), &x); CHECK(pkn_save_load(P("v.sav"), G[k], &s) == PKN_SV_DAMAGED);
    memset(x.d, 0xFF, x.n); grava(P("v.sav"), &x); free(x.d); CHECK(pkn_save_load(P("v.sav"), G[k], &s) == PKN_SV_EMPTY);
  }
}

static int para_em(void *u, int s) { return *(int *)u == s; }
static int quantos(int sp, int i, int j, int *d) { /* onde está a espécie depois de reabrir os dois do disco: devolve em quantos lugares; *d = quantos são do DS */
  PknSide a, b; uint8_t u[232]; int n = 0;
  abre_par(&a, &b, i, j); *d = 0;
  for (int l = 0; l < 2; l++) for (int k = 0; k < (l ? &b : &a)->save.boxes * 30; k++) {
    const PknSide *s = l ? &b : &a; PknMonInfo m;
    if (!pkn_save_slot(&s->save, k / 30, k % 30)) continue;
    if (pkn_mon_open(s->save.group, pkn_save_slot(&s->save, k / 30, k % 30), u) != 1) continue;
    pkn_mon_info(u, s->tab, &m); if (m.species == sp || (ger(i) < 3 && ger(j) < 3 && m.species == troca1(ger(i), sp))) { n++; *d += !l; }
  }
  pkn_side_close(&a); pkn_side_close(&b);
  return n;
}
static char *g_eu;
static void test_queda(int i, int j) { /* a queda em cada passo, de duas formas: a função para sem arrumar nada, e um processo de verdade que morre ali */
  for (int morre = 0; morre < 2; morre++) for (int p = PKN_STEP_BACKUP; p <= PKN_STEP_DONE; p++) {
    PknSide a, b; PknTransferResult r;
    novos(i, j);
    if (morre) {
      char cmd[3000];
#ifdef _WIN32
      snprintf(cmd, sizeof cmd, "\"\"%s\" --queda %d %d %d \"%s\"\"", g_eu, p, i, j, T);
#else
      snprintf(cmd, sizeof cmd, "\"%s\" --queda %d %d %d \"%s\"", g_eu, p, i, j, T);
#endif
      int e = system(cmd);
#ifndef _WIN32
      e = WEXITSTATUS(e);
#endif
      CHECK(e == 77);
    } else { abre_par(&a, &b, i, j); CHECK(pkn_transfer_commit(&a, &b, bons(i, j), NBONS, &r, para_em, &p) == PKN_TR_IO); pkn_side_close(&a); pkn_side_close(&b); pkn_remove(r.backup_from); pkn_remove(r.backup_to); }
    for (int k = 0; k < NBONS; k++) {
      int d, n = quantos(especie(i, &bons(i, j)[k]), i, j, &d);
      CHECK(n == (p == PKN_STEP_VERIFY_TO || p == PKN_STEP_WRITE_FROM ? 2 : 1)); /* nunca some; só pode haver cópia entre gravar o destino e tirar da origem */
      CHECK(d == (p <= PKN_STEP_WRITE_FROM));
    }
    char l[1100]; snprintf(l, sizeof l, "%s.lock", P("ds.sav")); CHECK(pkn_save_lock_busy(l) == 0); /* a trava não fica presa */
  }
}

/* estraga o que foi gravado, entre a gravação e a conferência */
static int estraga_destino(void *u, int s) { (void)u; if (s == PKN_STEP_VERIFY_TO) { B b = le(P("3ds.sav")); b.d[b.n / 2] ^= 1; grava(P("3ds.sav"), &b); free(b.d); } return 0; }
static int estraga_origem(void *u, int s) { (void)u; if (s == PKN_STEP_VERIFY_FROM) { B b = le(P("ds.sav")); b.d[0x500] ^= 1; grava(P("ds.sav"), &b); free(b.d); } return 0; }
static int estraga_e_prende(void *u, int s) { /* e nem dá para desfazer: há uma pasta no lugar do arquivo temporário */
  if (s == PKN_STEP_VERIFY_TO) { estraga_destino(u, s); CHECK(!pkn_mkdir_p(P("3ds.sav.tmp"))); }
  return 0;
}
static void test_recusas(void) {
  PknSide a, b; PknTransferResult r; char l[1100];
  for (int k = 0; k < 2; k++) { /* perfil aberto, de um lado e do outro */
    novos(0, 2); abre_par(&a, &b, 0, 2);
    snprintf(l, sizeof l, "%s.lock", P(k ? "3ds.sav" : "ds.sav")); void *t = pkn_save_lock_take(l);
    CHECK(t && pkn_save_lock_busy(l) == 1 && !pkn_save_lock_take(l));
    B a0 = le(P("ds.sav")), b0 = le(P("3ds.sav"));
    CHECK(pkn_transfer_commit(&a, &b, BONS, 1, &r, NULL, NULL) == PKN_TR_OPEN);
    B a1 = le(P("ds.sav")), b1 = le(P("3ds.sav")); CHECK(iguais(&a0, &a1) && iguais(&b0, &b1)); free(a0.d); free(b0.d); free(a1.d); free(b1.d);
    pkn_save_lock_release(t); CHECK(pkn_save_lock_busy(l) == 0);
    pkn_side_close(&a); pkn_side_close(&b);
  }
  novos(0, 2); abre_par(&a, &b, 0, 2); /* o save mudou por fora */
  B x = le(P("ds.sav")); x.d[0x70000] ^= 1; grava(P("ds.sav"), &x); free(x.d);
  CHECK(pkn_transfer_commit(&a, &b, BONS, 1, &r, NULL, NULL) == PKN_TR_CHANGED); pkn_side_close(&a); pkn_side_close(&b);
  int (*est[2])(void *, int) = {estraga_destino, estraga_origem}; /* o que foi para o disco não é o que se mandou gravar: tudo volta */
  for (int k = 0; k < 2; k++) {
    novos(1, 4); B a0 = le(P("ds.sav")), b0 = le(P("3ds.sav")); abre_par(&a, &b, 1, 4);
    CHECK(pkn_transfer_commit(&a, &b, BONS, NBONS, &r, est[k], NULL) == PKN_TR_IO);
    B a1 = le(P("ds.sav")), b1 = le(P("3ds.sav")); CHECK(iguais(&a0, &a1) && iguais(&b0, &b1)); free(a0.d); free(b0.d); free(a1.d); free(b1.d);
    pkn_side_close(&a); pkn_side_close(&b); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
  }
  { /* o destino estragou e o desfazer também falha: a mensagem não pode dizer que nada mudou */
    novos(1, 4); B a0 = le(P("ds.sav")), b0 = le(P("3ds.sav")); abre_par(&a, &b, 1, 4);
    CHECK(pkn_transfer_commit(&a, &b, BONS, NBONS, &r, estraga_e_prende, NULL) == PKN_TR_DAMAGED); pkn_rmdir(P("3ds.sav.tmp"));
    B a1 = le(P("ds.sav")), b1 = le(r.backup_to), b2 = le(P("3ds.sav")); CHECK(iguais(&a0, &a1) && iguais(&b0, &b1) && !iguais(&b0, &b2)); free(a0.d); free(b0.d); free(a1.d); free(b1.d); free(b2.d);
    pkn_side_close(&a); pkn_side_close(&b); pkn_remove(r.backup_from); pkn_remove(r.backup_to);
    for (int g = 0; g < 2; g++) { pkn_set_lang(g); CHECK(!strstr(pkn_transfer_text(PKN_TR_DAMAGED), g ? "Nothing" : "Nada")); }
    pkn_set_lang(0);
  }
  novos(0, 2); save_de(P("3ds.sav"), 2, 0); abre_par(&a, &b, 0, 2); CHECK(!pkn_save_has_dex(&b.save) && pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_NO_DEX); /* sem Pokédex */
  CHECK(pkn_transfer_commit(&a, &b, BONS, 1, &r, NULL, NULL) == PKN_TR_REFUSED && r.why == PKN_WHY_NO_DEX); pkn_side_close(&a); pkn_side_close(&b);
  novos(0, 2); x = le(P("ds.sav")); p16(x.d + 0x18402, 999); fecha5(x.d, 0); grava(P("ds.sav"), &x); free(x.d); /* mochila cheia: ninguém vai, e o item não some */
  abre_par(&a, &b, 0, 2); int bad; CHECK(pkn_transfer_check_all(&a, &b, BONS, NBONS, &bad) == PKN_WHY_BAG_FULL && bad == 4); pkn_side_close(&a); pkn_side_close(&b);
  PknSave s; CHECK(pkn_save_load(P("nada.sav"), PKN_G_XY, &s) == PKN_SV_NONE);
  B z = {0}; grava(P("z.sav"), &z); CHECK(pkn_save_load(P("z.sav"), PKN_G_XY, &s) == PKN_SV_EMPTY && pkn_save_load(P("z.sav"), PKN_G_BW, &s) == PKN_SV_EMPTY);
  poe(&z, NULL, 0x80000); memset(z.d, 0xFF, z.n); grava(P("z.sav"), &z); free(z.d); CHECK(pkn_save_load(P("z.sav"), PKN_G_BW, &s) == PKN_SV_EMPTY && pkn_save_load(P("z.sav"), PKN_G_SM, &s) == PKN_SV_DAMAGED);
  novos(0, 2); CHECK(pkn_save_load(P("ds.sav"), PKN_G_B2W2, &s) == PKN_SV_DAMAGED && pkn_save_load(P("3ds.sav"), PKN_G_SM, &s) == PKN_SV_DAMAGED);
  x = le(P("ds.sav")); x.d[0x500] ^= 1; grava(P("ds.sav"), &x); /* a primeira cópia estragou: vale a segunda */
  CHECK(pkn_save_load(P("ds.sav"), PKN_G_BW, &s) == PKN_SV_OK && s.m == s.file + 0x24000); pkn_save_free(&s);
  x.d[0x24500] ^= 1; grava(P("ds.sav"), &x); free(x.d); CHECK(pkn_save_load(P("ds.sav"), PKN_G_BW, &s) == PKN_SV_DAMAGED);
  for (int w = 0; w <= PKN_WHY_PICHU; w++) for (int g = 0; g < 2; g++) { pkn_set_lang(g); CHECK(w == 0 || *pkn_why_text((PknWhy)w)); CHECK(w > PKN_TR_DAMAGED || *pkn_transfer_text((PknTransferStatus)w)); }
  pkn_set_lang(0);
}

static void test_estragos(int voltas) { /* saves e ROMs com bytes trocados ou cortados: nunca pode ler nem escrever fora dos buffers (o ASan confere) */
  char e[400]; int abriu = 0;
  for (int k = 0; k < NJ; k++) {
    int g5 = k < 2, gn = ger(k); save_de(P("f.sav"), k, 1);
    B o = le(P("f.sav"));
    for (int v = 0; v < voltas; v++) {
      size_t n = v % 5 ? o.n : rng() % (o.n + 1); uint8_t *d = malloc(n + 1); memcpy(d, o.d, n);
      for (int q = 0; q < 1 + (int)(rng() % 4) && n; q++) { size_t at = rng() % 3 ? rng() % n : gn < 3 ? (rng() & 1 ? 0x2598 + rng() % 0xF90 : CX(gn, rng() % 12) + rng() % 700) : gn == 3 ? 0x1000 * (rng() % 28) + 0xFF0 + rng() % 16 : gn == 4 ? (rng() & 1 ? 0x40000 : 0) + (rng() & 1 ? S4[J[k].g].gen_n : S4[J[k].g].box + S4[J[k].g].box_n) - 1 - rng() % 20 : g5 ? (rng() & 1 ? 0x23F00 : 0x25F00) + rng() % 256 : rng() % 2 ? rng() % 40 : n - 1 - rng() % 0x200; if (at < n) d[at] = (uint8_t)rng(); }
      if (gn < 3 && n == o.n && v % 3) fecha12(d, gn, k == 14); /* com a soma certa, o estrago chega até as listas */
      PknSave s;
      if (pkn_save_parse(d, n, J[k].g, &s) == PKN_SV_OK) {
        uint8_t u[232]; char nm[64]; PknMonInfo inf; abriu++;
        for (int i = 0; i < s.boxes * 30; i += 7) { const uint8_t *p = pkn_save_slot(&s, i / 30, i % 30); if (p && pkn_mon_open(J[k].g, p, u) == 1) pkn_mon_info(u, &TB[k], &inf); }
        pkn_save_box_name(&s, s.boxes - 1, nm, sizeof nm); pkn_save_trainer(&s, nm, sizeof nm); pkn_save_free(&s);
      }
    }
    free(o.d);
    B r = le(P(J[k].rom));
    for (int v = 0; v < voltas / 40; v++) {
      B c = {0}; poe(&c, r.d, v % 4 ? r.n : rng() % (r.n + 1));
      for (int q = 0; q < 6 && c.n; q++) { size_t at = rng() % 4 ? rng() % (c.n < 0x9000 ? c.n : 0x9000) : rng() % c.n; c.d[at] = (uint8_t)(rng() & 1 ? 0xFF : rng()); }
      grava(P("f.rom"), &c); free(c.d);
      PknRom *x = pkn_rom_open(P("f.rom"), e, sizeof e); PknTables t;
      if (x) { if (!pkn_tables_load(x, &t, e, sizeof e)) {
        PknView w; uint8_t o[PKN_ICON_W * PKN_ICON_H * 4]; int a, b;
        if (!pkn_view_load(x, &t, &w, e, sizeof e)) { PknFront f; int fr = !pkn_front_load(x, &f); for (int q = 0; q < 300; q++) { PknMonInfo m = {0}; m.species = (int)(rng() % 900); m.form = (int)(rng() % 32); m.gender = (int)(rng() % 3); m.egg = rng() % 9 == 0; pkn_view_icon(&w, &m, o, &a, &b); PknImg im; if (fr && !pkn_front_draw(&f, &w, &m, 64, &im)) pkn_img_free(&im); } if (fr) pkn_front_free(&f); pkn_view_free(&w); }
        pkn_tables_free(&t);
      }
      pkn_rom_close(x); }
    }
    free(r.d);
  }
  for (int v = 0; v < voltas * 4; v++) { /* Pokémon com qualquer conteúdo */
    uint8_t p[136], u[232], z[232]; PknTrainer t = {0}; PknMonInfo inf; for (int i = 0; i < 136; i++) p[i] = (uint8_t)rng();
    p16(p + 8, 1 + rng() % 649); for (int i = 0; i < 4; i++) p16(p + 0x28 + 2 * i, rng() % 620);
    int d = 2 + (int)(rng() % 4); pkn_mon_info(p, &TB[v & 1], &inf);
    if (!pkn_convert_5_to_67(p, &TB[v & 1], &TB[d], &t, u)) { uint8_t w[232]; pkn_mon67_seal(u, z); int r = pkn_mon67_open(z, w); CHECK(r == 1 && !memcmp(w + 8, u + 8, 224)); pkn_mon_info(u, &TB[d], &inf); }
  }
  for (int v = 0; v < voltas * 4; v++) { /* gerações 1 e 2 */
    uint8_t p[56], u[232]; PknMonInfo inf; int i = 11 + v % 4, j = ger(i) == 1 ? 13 + (v >> 2 & 1) : 11 + (v >> 2 & 1); for (int k = 0; k < 56; k++) p[k] = (uint8_t)rng();
    pkn_mon_info(p, &TB[i], &inf);
    if (!(ger(i) == 1 ? pkn_convert_1_to_2 : pkn_convert_2_to_1)(p, &TB[i], &TB[j], u)) { CHECK(u[0] == u[1] && TB[j].national[u[1]]); pkn_mon_info(u, &TB[j], &inf); }
    PknTrainer t = {0}; uint8_t z[232], w[232]; int d = 4 + (int)(rng() & 1); if (rng() & 1) p[0] = p[1];
    if (ger(i) == 2 && !pkn_convert_2_to_3(p, &TB[i], &TB[6 + (v >> 3 & 1)], u)) { pkn_mon_seal(PKN_G_E, u, z); int r = pkn_mon_open(PKN_G_E, z, w); CHECK(r == 1 && !memcmp(w + 32, u + 32, 48)); PknMonInfo y; pkn_mon_info(u, &TB[6 + (v >> 3 & 1)], &y); pkn_mon_info(p, &TB[i], &inf); CHECK(y.species == inf.species && y.shiny == inf.shiny && y.form == inf.form); }
    if (!pkn_convert_vc_to_7(p, &TB[i], &TB[d], &t, (PknDate){2026, 12, 24}, u)) { pkn_mon67_seal(u, z); int r = pkn_mon67_open(z, w); CHECK(r == 1 && !memcmp(w + 8, u + 8, 224)); pkn_mon_info(u, &TB[d], &inf); CHECK(inf.level >= 1 && inf.level <= 100 && inf.nature >= 0 && inf.nature < 25); }
  }
  for (int v = 0; v < voltas * 4; v++) { /* o mesmo nas gerações 3 e 4: abre o que fechou e converte qualquer coisa que as regras deixem passar */
    uint8_t p[136], u[136], z[136], w[136]; PknMonInfo inf; int g3 = v & 1, i = g3 ? 6 + (v >> 1 & 1) : 8 + (v >> 1) % 3, j = g3 ? 8 + (int)(rng() % 3) : (int)(rng() & 1);
    for (int k = 0; k < 136; k++) p[k] = (uint8_t)rng();
    if (g3) { p16(p + 32, rng() % 412); p16(p + 34, rng() % 400); for (int k = 0; k < 4; k++) p16(p + 44 + 2 * k, rng() % 400); }
    else { p16(p + 8, 1 + rng() % 493); for (int k = 0; k < 4; k++) p16(p + 0x28 + 2 * k, rng() % 480); }
    pkn_mon_seal(J[i].g, p, z); int r = pkn_mon_open(J[i].g, z, w), ini = g3 ? 32 : 8; CHECK(r == (g16(p + ini) != 0) && !memcmp(w + ini, p + ini, (g3 ? 80 : 136) - (size_t)ini));
    pkn_mon_info(p, &TB[i], &inf);
    PknDate h = {2026, 12, 24};
    if (!(g3 ? pkn_convert_3_to_4 : pkn_convert_4_to_5)(p, &TB[i], &TB[j], h, u)) { CHECK(u[0x7B] == 26 && u[0x7D] == 24 && g16(u + 8) == inf.species); pkn_mon_info(u, &TB[j], &inf); }
  }
  CHECK(abriu > 0);
}

/* o desenho de frente: nas gerações 1 e 2 é o do ícone, sem a margem; as ROMs sintéticas das outras não têm os desenhos, e aí a tela fica com os ícones */
static void test_frente(void) {
  static const char *const PC[] = {"a/0/0/7", "a/0/2/0", "a/0/9/1", "a/0/9/3", "a/0/6/2", "a/0/1/7", "a/0/0/2", "poketool/icongra/poke_icon.narc", "poketool/icongra/pl_poke_icon.narc"}; char e[400];
  for (int i = 0; i < NJ; i++) {
    PknRom *r = pkn_rom_open(P(J[i].rom), e, sizeof e); PknFront f; int g = ger(i), pacotes = 0;
    if (!r) { CHECK(0); continue; }
    CHECK(pkn_front_load(r, &f) == (g < 3 ? 0 : -1) && !f.img.path && !f.forms && !f.model.at);
    for (size_t k = 0; g > 3 && k < sizeof PC / sizeof *PC; k++) { /* o índice lê, um a um, os mesmos arquivos do pacote inteiro */
      PknPack q; PknIndex x; PknBuf b; int a = pkn_rom_pack(r, PC[k], &q), c = pkn_rom_index(r, PC[k], &x);
      CHECK(a == c);
      if (a || c) continue;
      int ig = q.count == x.count; pacotes++;
      for (int j = 0; j < x.count && ig; j += 1 + x.count / 40) { int v = pkn_index_read(&x, j, &b); ig &= q.at[j][1] ? !v && b.n == q.at[j][1] && !memcmp(b.d, q.d + q.at[j][0], b.n) : v == -1; if (!v) pkn_buf_free(&b); }
      CHECK(ig && pkn_index_read(&x, -1, &b) == -1 && pkn_index_read(&x, x.count, &b) == -1);
      x.size++; CHECK(pkn_index_read(&x, 0, &b) == -1); /* o arquivo mudou de tamanho desde a leitura do índice */
      pkn_pack_free(&q); pkn_index_free(&x); CHECK(!x.path && !x.at);
    }
    CHECK(g <= 3 || pacotes > 0);
    pkn_rom_close(r);
    if (g > 2) continue;
    for (int sp = 1; sp <= TB[i].max_species; sp += 7) {
      PknMonInfo m = {0}; PknImg q; uint8_t o[PKN_ICON_W * PKN_ICON_H * 4]; int w, h, x0 = 99, y0 = 99, x1 = -1, y1 = -1; m.species = sp;
      CHECK(!pkn_front_draw(&f, &VW[i], &m, 128, &q) && !pkn_view_icon(&VW[i], &m, o, &w, &h) && !pkn_front_slow(&f));
      for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (o[4 * (w * y + x) + 3]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
      int ig = q.w == x1 - x0 + 1 && q.h == y1 - y0 + 1;
      for (int y = 0; ig && y < q.h; y++) ig &= !memcmp(q.px + 4 * q.w * y, o + 4 * (w * (y0 + y) + x0), (size_t)q.w * 4);
      CHECK(ig); pkn_img_free(&q); CHECK(!q.px && !q.w);
    }
    PknMonInfo m = {0}; PknImg q; CHECK(pkn_front_draw(&f, &VW[i], &m, 128, &q) == -1); m.species = TB[i].max_species + 1; CHECK(pkn_front_draw(&f, &VW[i], &m, 128, &q) == -1); m.species = 1; CHECK(pkn_front_draw(&f, &VW[i], &m, 9999, &q) == -1);
    pkn_front_free(&f);
  }
  for (int v = 0; v < 300; v++) { /* um modelo que não é modelo */
    uint8_t d[3][700]; PknBuf b[3]; PknImg q; for (int k = 0; k < 3; k++) { for (int j = 0; j < 700; j++) d[k][j] = (uint8_t)rng(); memcpy(d[k], "PC\1\0\x0C\0\0\0\xBC\2\0\0" "BCH\0\x07", 17); b[k] = (PknBuf){d[k], v % 3 ? 700 : rng() % 700}; }
    if (v & 1) for (int k = 0; k < 3; k++) { static const uint8_t M[3][4] = {{0x17, 0x21, 0x12, 0x15}, {0x13, 0x12, 4, 0x15}, {0, 0, 6, 0}}; memcpy(d[k] + 12, M[k], 4); for (int j = 17; j < 20; j++) d[k][j] = 0; } /* o da geração 7 */
    CHECK(pkn_model_draw(&b[0], &b[1], &b[2], 64, &q) == -1 && !q.px); pkn_model_moves(&b[2]);
  }
}

static int morre(void *u, int s) { if (*(int *)u == s) { fflush(NULL); _exit(77); } return 0; }
int main(int argc, char **argv) {
  g_eu = argv[0];
  if (argc == 6 && !strcmp(argv[1], "--queda")) { /* o processo que morre no passo pedido */
    int p = atoi(argv[2]), i = atoi(argv[3]), j = atoi(argv[4]); char e[400]; PknSide a, b;
    snprintf(T, sizeof T, "%s", argv[5]);
    for (int k = 0; k < 2; k++) { int q = k ? j : i; PknRom *r = pkn_rom_open(P(J[q].rom), e, sizeof e); if (!r || pkn_tables_load(r, &TB[q], e, sizeof e)) return 3; pkn_rom_close(r); }
    abre_par(&a, &b, i, j);
    return pkn_transfer_commit(&a, &b, bons(i, j), NBONS, NULL, morre, &p) == PKN_TR_OK ? 0 : 4;
  }
  if (argc == 3 && !strcmp(argv[1], "--montar")) { /* as ROMs e os saves sintéticos numa pasta, para o teste da interface do launcher (ui/selftest.cpp) */
    snprintf(T, sizeof T, "%s", argv[2]);
    if (pkn_mkdir_p(T)) return 2;
    B l = {0}; char e[400], sv[1200]; static const char *const KEY[NJ] = {"Black", "White2", "Y", "OmegaRuby", "Moon", "UltraSun", "Emerald", "FireRed", "Pearl", "SoulSilver", "Platinum", "Red", "Yellow", "Gold", "Crystal"};
    for (int i = 0; i < NJ; i++) {
      rom_de(i);
      for (int p = 1; p <= 2; p++) { pkn_profile_save_path(T, J[i].id, p, sv, sizeof sv); save_de(sv, i, p == 1); } /* no perfil 2 falta a Pokédex (a Nacional, no DS) */
      if (i == 6) { grava(P("lista.txt"), &l); l.n = 0; } /* os de GBA e da geração 4 ficam noutra lista: o teste os liga depois */
      if (i == 11) { grava(P("lista-velhos.txt"), &l); l.n = 0; }
      snprintf(e, sizeof e, "%s|%s\n", KEY[i], J[i].rom); poe(&l, e, strlen(e));
    }
    grava(P("lista-gb.txt"), &l); free(l.d);
    return 0;
  }
  snprintf(T, sizeof T, "%s", argc > 1 ? argv[1] : "build/tmp/launcher-pkm");
  if (pkn_mkdir_p(T)) { printf("não consegui criar %s\n", T); return 2; }
  test_cripto(); test_compressao(); test_roms(); test_vista(); test_stats(); test_tipos(); test_lugares(); test_encontro();
  for (int i = 6; i < 11; i++) vista_velha(i);
  for (int i = 11; i < NJ; i++) vista_gb(i);
  for (int i = 0; i < 2; i++) for (int j = 2; j < 6; j++) test_transferir(i, j);
  test_velhos(6, 8); test_velhos(7, 9); test_velhos(6, 10); test_velhos(8, 0); test_velhos(9, 1); test_velhos(10, 0); test_saves_velhos();
  test_capsula(11, 13); test_capsula(12, 14); test_capsula(13, 12); test_capsula(14, 11); test_saves_gb();
  test_vc(11, 4); test_vc(12, 5); test_vc(13, 5); test_vc(14, 4); test_23(13, 6); test_23(14, 7); test_23(13, 7); test_23(14, 6);
  for (int i = 0; i < NJ; i++) for (int j = 0; j < NJ; j++) { if (ger(i) == ger(j) && ger(i) < 6) test_mesma(i, j); else if (ger(i) > 5 && ger(j) >= ger(i)) test_3ds(i, j); }
  test_mesma_gba();
  test_queda(0, 2); test_queda(1, 5); test_queda(6, 9); test_queda(9, 0); test_queda(12, 13); test_queda(14, 11); test_queda(11, 5); test_queda(13, 6); test_queda(6, 7); test_queda(1, 0);
  test_recusas(); test_frente();
  test_estragos(argc > 2 ? atoi(argv[2]) : 400);
  for (int i = 0; i < NJ; i++) { pkn_tables_free(&TB[i]); pkn_view_free(&VW[i]); }
  printf("%d verificações, %d falhas\n", g_checks, g_falhas);
  return g_falhas ? 1 : 0;
}
