/* Testes da transferência de Pokémon (launcher/core/pkm*.c e transfer.c) sem ROM nem save de verdade: ROMs e saves sintéticos no formato dos jogos, montados aqui com números inventados.
 * A comparação com os jogos reais é feita à parte, com as ROMs do usuário (docs/levantamento-conexao-3ds-2026-12-24.md, seção 3.4).
 * Uso: pkm_test [PASTA_TEMPORARIA] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
#include "../core/transfer.h"
#include "pkm_key.h"

static int g_falhas = 0, g_checks = 0;
#define CHECK(c) do { g_checks++; if (!(c)) { g_falhas++; printf("FALHOU %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
static char T[512];
static const char *P(const char *n) { static char b[8][1024]; static int i; i = (i + 1) & 7; snprintf(b[i], sizeof b[i], "%s/%s", T, n); return b[i]; }

static void p16(uint8_t *p, unsigned v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void p32(uint8_t *p, uint32_t v) { p16(p, v & 0xFFFF); p16(p + 2, v >> 16); }
static uint16_t g16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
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
static void pessoal(uint8_t *p, int s) { p[0x14] = 70; p[0x15] = (uint8_t)(s % 6); p[0x18] = (uint8_t)(s % 150 + 1); p[0x19] = (uint8_t)(s % 149 + 2); p[0x1A] = (uint8_t)(s % 100 + 1); p[0x20] = 1; }
static void nome_de(int s, int lang, char *o) { snprintf(o, 13, "Esp%d-%d", s % 1000, lang % 10); }
static const char *const LISTA[PKN_TXTS] = {"Especie", "Item", "Habilidade", "Natureza"};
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

static void rom_ds(const char *path, const char *code, int b2) {
  int per = b2 ? 76 : 60, n = b2 ? 711 : 669;
  B f[720] = {0}, pers, itens;
  for (int i = 0; i < n; i++) { poe(&f[i], NULL, i == n - 1 ? 1300 : (size_t)per); if (i && i < n - 1) pessoal(f[i].d, i); }
  f[201].d[0x20] = 28; f[412].d[0x20] = 3; p16(f[412].d + 0x1E, 33); f[493].d[0x20] = 17; f[646].d[0x20] = b2 ? 3 : 1; p16(f[646].d + 0x1E, 58); /* as formas com ícone próprio */
  narc(&pers, f, n); libera(f, 720); memset(f, 0, sizeof f);
  for (int i = 0; i < 627; i++) { /* o bolso está nos bits 7 a 9 da palavra em 8 */
    int bolso = i >= 149 && i <= 212 ? PKN_POCKET_BERRIES : i >= 17 && i <= 54 ? PKN_POCKET_MEDICINE : i >= 328 && i <= 425 ? PKN_POCKET_TM : i >= 428 && i <= 484 ? PKN_POCKET_KEY : PKN_POCKET_ITEMS;
    poe(&f[i], NULL, 36); p16(f[i].d + 8, (unsigned)bolso << 7 | 0x1F);
  }
  narc(&itens, f, 627); libera(f, 720);
  /* os textos e os ícones (cada ícone tem uma cor só, a do seu número, e um ponto no canto para se ver a orientação) */
  static const int TX[2][PKN_TXTS] = {{70, 54, 182, 24}, {90, 64, 374, 27}}, QT[PKN_TXTS] = {652, 639, 165, 25};
  static B g[1520]; B textos, icones; int nt_ = b2 ? 375 : 183, base = b2 ? 8 : 7, ni = b2 ? 751 : 712;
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
  /* a/0/0/2, a/0/0/7, a/0/1/6 e a/0/2/4: pastas 0 (raiz), 1 = a, 2 = a/0, 3 = a/0/0, 4 = a/0/1, 5 = a/0/2 */
  B nt = {0}; uint8_t d[6 * 8] = {0}; static const char *sub[6] = {"\x81" "a\x01\xF0", "\x81" "0\x02\xF0", "\x81" "0\x03\xF0\x81" "1\x04\xF0\x81" "2\x05\xF0", "\x01" "2\x01" "7", "\x01" "6", "\x01" "4"};
  static const int sl[6] = {4, 4, 12, 4, 2, 2}, fid[6] = {0, 0, 0, 0, 2, 3};
  poe(&nt, d, sizeof d);
  for (int i = 0; i < 6; i++) { p32(nt.d + 8 * i, (uint32_t)nt.n); p16(nt.d + 8 * i + 4, (unsigned)fid[i]); poe(&nt, sub[i], (size_t)sl[i]); poe(&nt, "", 1); }
  B r = {0};
  poe(&r, NULL, 0x4000); memcpy(r.d, "POKEMON", 7); memcpy(r.d + 0xC, code, 4);
  static const uint8_t PAL[24] = {0x00, 0x11, 0x11, 0x11, 0, 0, 0, 0, 0x22, 0x22, 0x11, 0x11, 0, 0x11, 0x22, 0x22, 0, 0, 0, 0x22, 0x11, 0, 0, 0x22};
  p32(r.d + 0x20, (uint32_t)r.n); p32(r.d + 0x2C, 0x800); poe(&r, NULL, 0x800); memcpy(r.d + 0x4100, PAL, 24); r.d[0x4100 + 521] = 0x21; /* macho 1, fêmea 2 */
  r.d[0x4100 + (b2 ? 685 : 650)] = 0x11; r.d[0x4100 + (b2 ? 686 : 651)] = 0x22;
  p32(r.d + 0x40, (uint32_t)r.n); p32(r.d + 0x44, (uint32_t)nt.n); poe(&r, nt.d, nt.n); alinha(&r, 512);
  const B *arqs[4] = {&textos, &icones, &pers, &itens};
  uint32_t fat = (uint32_t)r.n; p32(r.d + 0x48, fat); p32(r.d + 0x4C, 32); poe(&r, NULL, 32); alinha(&r, 512);
  for (int i = 0; i < 4; i++) { p32(r.d + fat + 8 * i, (uint32_t)r.n); poe(&r, arqs[i]->d, arqs[i]->n); p32(r.d + fat + 8 * i + 4, (uint32_t)r.n); alinha(&r, 512); free(arqs[i]->d); }
  grava(path, &r);
  free(r.d); free(nt.d);
}

static void no16(B *b, const char *s) { for (; *s; s++) u16_(b, (uint8_t)*s); alinha(b, 4); }
static void rom_3ds(const char *path, const char *code, PknGroup g, int embutida) {
  static const struct { const char *per, *mov; int size, n, mx, txt, first, idx; } C[] = {[PKN_G_XY] = {"a/2/1/8", "a/2/1/2", 64, 799, 721, 7, 2, 80}, [PKN_G_ORAS] = {"a/1/9/5", "a/1/8/9", 80, 826, 721, 7, 1, 98},
    [PKN_G_SM] = {"a/0/1/7", "a/0/1/1", 84, 960, 802, 3, 0, 55}, [PKN_G_USUM] = {"a/0/1/7", "a/0/1/1", 84, 972, 807, 3, 0, 60}};
  static Arq a[14]; int na = 0; B f[720] = {0}, m = {0};
  memset(a, 0, sizeof a);
  poe(&f[0], NULL, 8); poe(&f[1], NULL, (size_t)(C[g].n * C[g].size));
  for (int i = 1; i <= C[g].mx; i++) pessoal(f[1].d + i * C[g].size, i);
  snprintf(a[na].path, 16, "%s", C[g].per); garc(&a[na++].b, f, 2); libera(f, 2); memset(f, 0, sizeof f);
  snprintf(a[na].path, 16, "%s", C[g].mov);
  if (g == PKN_G_XY) { for (int i = 0; i < 618; i++) { poe(&f[i], NULL, 36); f[i].d[5] = (uint8_t)(i % 8 * 5 + 5); } garc(&a[na++].b, f, 618); libera(f, 618); }
  else {
    poe(&m, "WD", 2); u16_(&m, 720); for (int i = 0; i <= 720; i++) u32(&m, 4 + 4 * 721 + 36 * (uint32_t)i);
    for (int i = 0; i < 720; i++) { poe(&m, NULL, 36); m.d[m.n - 31] = (uint8_t)(i % 8 * 5 + 5); }
    garc(&a[na++].b, &m, 1); free(m.d);
  }
  memset(f, 0, sizeof f);
  static const int LG[] = {1, 1, 2, 3, 4, 5, 7, 8};
  for (int j = 1; j < 8; j++) {
    int cnt = C[g].mx + 10; B t = texto(cnt, LG[j], -1), z = j & 1 ? lz_literal(&t) : t; /* metade dos arquivos vem comprimida */
    for (int i = 0; i < 120; i++) { memset(&f[i], 0, sizeof f[i]); poe(&f[i], "vazio", 5); }
    free(f[C[g].idx].d); f[C[g].idx] = z;
    static const int TX[][PKN_TXTS] = {[PKN_G_XY] = {80, 98, 34, 47}, [PKN_G_ORAS] = {98, 116, 37, 51}, [PKN_G_SM] = {55, 36, 96, 87}, [PKN_G_USUM] = {60, 40, 101, 92}};
    if (j == 2) for (int k = 1; k < PKN_TXTS; k++) { free(f[TX[g][k]].d); f[TX[g][k]] = texto(k == 1 ? 700 : k == 2 ? 234 : 26, 2, k); }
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
  /* RomFS: raiz, "a", e uma pasta por nível; os metadados guardam só o que o leitor usa (irmã, primeira filha, primeiro arquivo) */
  struct { char p[16]; uint32_t off, pai, irma, filha, arq; } D[40] = {0}; int nd = 1; struct { uint32_t off, irmao, dir; int i; } F[14]; B dm = {0}, fm = {0}, da = {0};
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
  poe(&c, NULL, 0x103); poe(&c, TEST_PRIV, sizeof TEST_PRIV); poe(&c, NULL, 0x51); poe(&c, TEST_PUB, sizeof TEST_PUB); alinha(&c, 512);
  B r = {0};
  if (embutida) { poe(&r, NULL, 777); memcpy(r.d, "MZ", 2); } /* o executável montado: motor + ROM + trailer */
  size_t z = r.n;
#define NCCH (z + 0x4000)
  poe(&r, NULL, 0x4000 + 0x200 + 0x800); memcpy(r.d + z + 0x100, "NCSD", 4); p32(r.d + z + 0x120, 0x20);
  while ((r.n - z) % 512) poe(&r, NULL, 1);
  p32(r.d + NCCH + 0x1A0, (uint32_t)((r.n - NCCH) / 512));
  size_t ex = r.n; poe(&r, NULL, 0x200); memcpy(r.d + ex, ".code", 5); p32(r.d + ex + 12, (uint32_t)c.n); poe(&r, c.d, c.n);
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

/* ---- saves sintéticos */
static uint16_t crc_a(const uint8_t *d, size_t n) { uint16_t c = 0xFFFF; while (n--) { c ^= (uint16_t)(*d++ << 8); for (int k = 0; k < 8; k++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1); } return c; }
static uint16_t crc_b(const uint8_t *d, size_t n) { uint16_t c = 0xFFFF; while (n--) { c ^= *d++; for (int k = 0; k < 8; k++) c = (uint16_t)(c & 1 ? c >> 1 ^ 0xA001 : c >> 1); } return (uint16_t)~c; }
static void fecha5(uint8_t *d, int b2) { /* as somas do save do DS, escritas de forma independente do núcleo */
  uint32_t F = b2 ? 0x25F00 : 0x23F00, N = b2 ? 0x26000 : 0x24000; int nb = b2 ? 74 : 70;
  for (int i = 0; i <= 25; i++) { uint32_t o = i == 0 ? 0 : i == 25 ? 0x18400 : 0x400 + 0x1000 * (uint32_t)(i - 1), l = i == 0 ? 0x3E0 : i == 25 ? (b2 ? 0x9EC : 0x9C0) : 0xFF0; uint16_t c = crc_a(d + o, l); p16(d + o + l + 2, c); p16(d + F + 2 * i, c); }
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
#define NMON 12
static const int SP[NMON] = {1, 412, 25, 493, 550, 151, 649, 29, 500, 646, 133, 201}, IT[NMON] = {0, 0, 200, 300, 1, 20, 0, 330, 0, 0, 1, 0};
static void save_ds(const char *path, int b2) {
  B b = {0}; poe(&b, NULL, 0x80000); uint8_t u[136];
  for (int i = 0; i < 720; i++) pkn_mon5_empty(b.d + 0x400 + 0x1000 * (i / 30) + 136 * (i % 30));
  for (int i = 0; i < NMON; i++) {
    mon5(u, SP[i], IT[i]);
    if (SP[i] == 412) u[0x40] = 2 | 2 << 3; /* Burmy de lixo */
    if (SP[i] == 493) u[0x40] = 4 | 5 << 3; /* a forma vem do item */
    if (SP[i] == 646) u[0x40] = 4 | 1 << 3; /* Kyurem fundido */
    if (SP[i] == 133) p32(u + 0x38, 0x5FFFFFFF); /* ovo */
    if (SP[i] == 500) p32(u + 0x38, 0x9FFFFFFF); /* com apelido */
    if (SP[i] == 29) { uint32_t x = 11111 ^ 22222; p32(u, (x ^ 0x1234 ^ 9u) << 16 | 0x1234); if (((g16(u) | (uint32_t)g16(u + 2) << 16) >> 13 & 31) % 24) p32(u, (x ^ 0x0011 ^ 9u) << 16 | 0x0011); } /* valor de brilho 9 */
    selo5(u, b.d + 0x400 + 0x1000 * (i / 10) + 136 * (i % 10));
  }
  for (int i = 0; i < 24; i++) for (int j = 0; j < 4; j++) p16(b.d + 4 + 40 * i + 2 * j, (unsigned)"Cxa\xFF"[j] | (j == 3 ? 0xFF00 : 0));
  p16(b.d + 0x18400, 1); p16(b.d + 0x18402, 998); /* o item 1 aceita só mais um */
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

static const struct { const char *id, *rom, *code; PknGroup g; } J[] = {{"pokemon-black", "b.nds", "IRBO", PKN_G_BW}, {"pokemon-white2", "w2.nds", "IRDO", PKN_G_B2W2}, {"pokemon-y", "y.3ds", "EK2A", PKN_G_XY}, {"pokemon-omegaruby", "or.exe", "ECRA", PKN_G_ORAS}, {"pokemon-moon", "m.3ds", "BNEA", PKN_G_SM}, {"pokemon-ultrasun", "us.exe", "A2AA", PKN_G_USUM}};
static PknTables TB[6]; static PknView VW[6];
static void test_roms(void) {
  char e[400];
  rom_ds(P("b.nds"), "IRBO", 0); rom_ds(P("w2.nds"), "IRDO", 1);
  for (int i = 2; i < 6; i++) rom_3ds(P(J[i].rom), J[i].code, J[i].g, i & 1);
  for (int i = 0; i < 6; i++) {
    CHECK(pkn_group_of_game(J[i].id) == J[i].g);
    PknRom *r = pkn_rom_open(P(J[i].rom), e, sizeof e);
    CHECK(r && pkn_rom_group(r) == J[i].g && strstr(pkn_rom_code_str(r), J[i].code));
    if (!r) { puts(e); exit(1); }
    CHECK(pkn_tables_load(r, &TB[i], e, sizeof e) == 0);
    CHECK(pkn_view_load(r, &TB[i], &VW[i], e, sizeof e) == 0);
    PknBuf b; CHECK(pkn_rom_file(r, "a/0/9", &b) == -1); CHECK(pkn_rom_file(r, "a/0/1/99", &b) == -1); CHECK(pkn_rom_file(r, "nada", &b) == -1);
    pkn_rom_close(r);
    const uint8_t *p = pkn_personal(&TB[i], 151, 0); CHECK(p && p[0x18] == 2 && p[0x19] == 4);
    CHECK(!pkn_personal(&TB[i], 0, 0) && !pkn_personal(&TB[i], TB[i].max_species + 1, 0));
    if (i < 2) { CHECK(TB[i].pocket[200] == PKN_POCKET_BERRIES && TB[i].pocket[20] == PKN_POCKET_MEDICINE); continue; }
    CHECK(TB[i].pp[33] == 10 && TB[i].form_count[201] == 28 && !TB[i].form_count[151] && TB[i].has_sign == (i >= 4));
    char s[16]; nome_de(29, 5, s); int ig = 1; for (size_t j = 0; j <= strlen(s); j++) ig &= TB[i].names[5][29][j] == (uint8_t)s[j]; CHECK(ig);
  }
  CHECK(pkn_group_of_game("pokemon-red") == PKN_G_NONE);
  CHECK(!pkn_rom_open(P("nao-existe"), e, sizeof e) && strstr(e, "nao-existe"));
  CHECK(pkn_route(PKN_G_BW, PKN_G_XY) && pkn_route(PKN_G_B2W2, PKN_G_USUM) && !pkn_route(PKN_G_XY, PKN_G_BW) && !pkn_route(PKN_G_XY, PKN_G_SM) && !pkn_route(PKN_G_BW, PKN_G_BW));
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
    CHECK(!*pkn_view_text(&VW[i], PKN_TXT_NATURE, 99) && !*pkn_view_text(&VW[i], PKN_TXT_ITEM, -1) && !*pkn_view_text(&VW[i], 9, 1) && strstr(pkn_view_text(&VW[i], PKN_TXT_SPECIES, 25), "25"));
  }
}

static void abre_par(PknSide *a, PknSide *b, int i, int j) { CHECK(pkn_side_open(a, P("ds.sav"), &TB[i]) == PKN_SV_OK); CHECK(pkn_side_open(b, P("3ds.sav"), &TB[j]) == PKN_SV_OK); }
static void novos(int i, int j) { save_ds(P("ds.sav"), J[i].g == PKN_G_B2W2); save_3ds(P("3ds.sav"), J[j].g, 1); }
static const PknMove BONS[] = {{0, 0, 0, 0}, {0, 1, 0, 5}, {0, 2, 3, 29}, {0, 3, 30, 0}, {0, 4, 0, 1}, {0, 5, 0, 2}, {0, 7, 0, 3}, {0, 8, 0, 4}, {1, 1, 0, 6}};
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
    int sp = SP[m->from_box * 10 + m->from_slot]; pkn_mon_info(u, 232, &TB[j], &inf);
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

static int para_em(void *u, int s) { return *(int *)u == s; }
static int quantos(int sp, int i, int j, int *d) { /* onde está a espécie depois de reabrir os dois do disco: devolve em quantos lugares; *d = quantos são do DS */
  PknSide a, b; uint8_t u[232]; int n = 0;
  abre_par(&a, &b, i, j); *d = 0;
  for (int k = 0; k < 24 * 30; k++) if (pkn_mon5_open(pkn_save_slot(&a.save, k / 30, k % 30), u) == 1 && g16(u + 8) == sp) { n++; ++*d; }
  for (int k = 0; k < b.save.boxes * 30; k++) if (pkn_mon67_open(pkn_save_slot(&b.save, k / 30, k % 30), u) == 1 && g16(u + 8) == sp) n++;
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
    } else { abre_par(&a, &b, i, j); CHECK(pkn_transfer_commit(&a, &b, BONS, NBONS, &r, para_em, &p) == PKN_TR_IO); pkn_side_close(&a); pkn_side_close(&b); pkn_remove(r.backup_from); pkn_remove(r.backup_to); }
    for (int k = 0; k < NBONS; k++) {
      int d, n = quantos(SP[BONS[k].from_box * 10 + BONS[k].from_slot], i, j, &d);
      CHECK(n == (p == PKN_STEP_VERIFY_TO || p == PKN_STEP_WRITE_FROM ? 2 : 1)); /* nunca some; só pode haver cópia entre gravar o destino e tirar da origem */
      CHECK(d == (p <= PKN_STEP_WRITE_FROM));
    }
    char l[1100]; snprintf(l, sizeof l, "%s.lock", P("ds.sav")); CHECK(pkn_save_lock_busy(l) == 0); /* a trava não fica presa */
  }
}

/* estraga o que foi gravado, entre a gravação e a conferência */
static int estraga_destino(void *u, int s) { (void)u; if (s == PKN_STEP_VERIFY_TO) { B b = le(P("3ds.sav")); b.d[b.n / 2] ^= 1; grava(P("3ds.sav"), &b); free(b.d); } return 0; }
static int estraga_origem(void *u, int s) { (void)u; if (s == PKN_STEP_VERIFY_FROM) { B b = le(P("ds.sav")); b.d[0x500] ^= 1; grava(P("ds.sav"), &b); free(b.d); } return 0; }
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
  novos(0, 2); save_3ds(P("3ds.sav"), PKN_G_XY, 0); abre_par(&a, &b, 0, 2); CHECK(!pkn_save_has_dex(&b.save) && pkn_transfer_check(&a, &b, 0, 0) == PKN_WHY_NO_DEX); /* sem Pokédex */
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
  for (int w = 0; w <= PKN_WHY_NO_DEX; w++) for (int g = 0; g < 2; g++) { pkn_set_lang(g); CHECK(w == 0 || *pkn_why_text((PknWhy)w)); CHECK(w > PKN_TR_DUPLICATED || *pkn_transfer_text((PknTransferStatus)w)); }
  pkn_set_lang(0);
}

static void test_estragos(int voltas) { /* saves e ROMs com bytes trocados ou cortados: nunca pode ler nem escrever fora dos buffers (o ASan confere) */
  char e[400]; int abriu = 0;
  for (int k = 0; k < 6; k++) {
    int g5 = k < 2; if (g5) save_ds(P("f.sav"), k); else save_3ds(P("f.sav"), J[k].g, 1);
    B o = le(P("f.sav"));
    for (int v = 0; v < voltas; v++) {
      size_t n = v % 5 ? o.n : rng() % (o.n + 1); uint8_t *d = malloc(n + 1); memcpy(d, o.d, n);
      for (int q = 0; q < 1 + (int)(rng() % 4) && n; q++) { size_t at = rng() % 3 ? rng() % n : g5 ? (rng() & 1 ? 0x23F00 : 0x25F00) + rng() % 256 : rng() % 2 ? rng() % 40 : n - 1 - rng() % 0x200; if (at < n) d[at] = (uint8_t)rng(); }
      PknSave s;
      if (pkn_save_parse(d, n, J[k].g, &s) == PKN_SV_OK) {
        uint8_t u[232]; char nm[64]; PknMonInfo inf; abriu++;
        for (int i = 0; i < s.boxes * 30; i += 7) { const uint8_t *p = pkn_save_slot(&s, i / 30, i % 30); if ((g5 ? pkn_mon5_open(p, u) : pkn_mon67_open(p, u)) == 1) pkn_mon_info(u, s.slot_size, &TB[k], &inf); }
        pkn_save_box_name(&s, 23, nm, sizeof nm); pkn_save_trainer(&s, nm, sizeof nm); pkn_save_free(&s);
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
        if (!pkn_view_load(x, &t, &w, e, sizeof e)) { for (int q = 0; q < 300; q++) { PknMonInfo m = {0}; m.species = (int)(rng() % 900); m.form = (int)(rng() % 32); m.gender = (int)(rng() % 3); m.egg = rng() % 9 == 0; pkn_view_icon(&w, &m, o, &a, &b); } pkn_view_free(&w); }
        pkn_tables_free(&t);
      }
      pkn_rom_close(x); }
    }
    free(r.d);
  }
  for (int v = 0; v < voltas * 4; v++) { /* Pokémon com qualquer conteúdo */
    uint8_t p[136], u[232], z[232]; PknTrainer t = {0}; PknMonInfo inf; for (int i = 0; i < 136; i++) p[i] = (uint8_t)rng();
    p16(p + 8, 1 + rng() % 649); for (int i = 0; i < 4; i++) p16(p + 0x28 + 2 * i, rng() % 620);
    int d = 2 + (int)(rng() % 4); pkn_mon_info(p, 136, &TB[v & 1], &inf);
    if (!pkn_convert_5_to_67(p, &TB[v & 1], &TB[d], &t, u)) { uint8_t w[232]; pkn_mon67_seal(u, z); int r = pkn_mon67_open(z, w); CHECK(r == 1 && !memcmp(w + 8, u + 8, 224)); pkn_mon_info(u, 232, &TB[d], &inf); }
  }
  CHECK(abriu > 0);
}

static int morre(void *u, int s) { if (*(int *)u == s) { fflush(NULL); _exit(77); } return 0; }
int main(int argc, char **argv) {
  g_eu = argv[0];
  if (argc == 6 && !strcmp(argv[1], "--queda")) { /* o processo que morre no passo pedido */
    int p = atoi(argv[2]), i = atoi(argv[3]), j = atoi(argv[4]); char e[400]; PknSide a, b;
    snprintf(T, sizeof T, "%s", argv[5]);
    for (int k = 0; k < 2; k++) { int q = k ? j : i; PknRom *r = pkn_rom_open(P(J[q].rom), e, sizeof e); if (!r || pkn_tables_load(r, &TB[q], e, sizeof e)) return 3; pkn_rom_close(r); }
    abre_par(&a, &b, i, j);
    return pkn_transfer_commit(&a, &b, BONS, NBONS, NULL, morre, &p) == PKN_TR_OK ? 0 : 4;
  }
  if (argc == 3 && !strcmp(argv[1], "--montar")) { /* as ROMs e os saves sintéticos numa pasta, para o teste da interface do launcher (ui/selftest.cpp) */
    snprintf(T, sizeof T, "%s", argv[2]);
    if (pkn_mkdir_p(T)) return 2;
    B l = {0}; char e[400], sv[1200]; static const char *const KEY[6] = {"Black", "White2", "Y", "OmegaRuby", "Moon", "UltraSun"};
    for (int i = 0; i < 6; i++) {
      if (i < 2) rom_ds(P(J[i].rom), J[i].code, i); else rom_3ds(P(J[i].rom), J[i].code, J[i].g, i & 1);
      for (int p = 1; p <= 2; p++) { pkn_profile_save_path(T, J[i].id, p, sv, sizeof sv); if (i < 2) save_ds(sv, i); else save_3ds(sv, J[i].g, p == 1); } /* no perfil 2 dos jogos de 3DS falta a Pokédex */
      snprintf(e, sizeof e, "%s|%s\n", KEY[i], J[i].rom); poe(&l, e, strlen(e));
    }
    grava(P("lista.txt"), &l); free(l.d);
    return 0;
  }
  snprintf(T, sizeof T, "%s", argc > 1 ? argv[1] : "build/tmp/launcher-pkm");
  if (pkn_mkdir_p(T)) { printf("não consegui criar %s\n", T); return 2; }
  test_cripto(); test_compressao(); test_roms(); test_vista();
  for (int i = 0; i < 2; i++) for (int j = 2; j < 6; j++) test_transferir(i, j);
  test_queda(0, 2); test_queda(1, 5);
  test_recusas();
  test_estragos(argc > 2 ? atoi(argv[2]) : 400);
  for (int i = 0; i < 6; i++) { pkn_tables_free(&TB[i]); pkn_view_free(&VW[i]); }
  printf("%d verificações, %d falhas\n", g_checks, g_falhas);
  return g_falhas ? 1 : 0;
}
