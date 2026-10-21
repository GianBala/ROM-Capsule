/* Chamadas SWI do BIOS (HLE) com entradas aleatórias: mesma semente, mesmo estado. */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static uint32_t sg_s;
static uint32_t sg_rnd(void) { sg_s ^= sg_s << 13; sg_s ^= sg_s >> 17; sg_s ^= sg_s << 5; return sg_s; }
static uint32_t sg_pick(uint32_t n) { return sg_rnd() % n; }
enum { SRC = 0x02000000, DST = 0x02001000, SRC2 = 0x02002000 };
typedef struct { int swi; uint32_t r[4]; uint8_t src[0x400]; uint8_t dst0[0x400]; uint8_t src2[0x100]; } SwiCase;
static uint32_t sg_val(void) { switch (sg_pick(8)) { case 0: return 0; case 1: return 1; case 2: return 0x80000000u; case 3: return 0xFFFFFFFFu; case 4: return sg_pick(100); case 5: return 0x7FFFFFFFu; default: return sg_rnd(); } }
static void sg_make(SwiCase *c, uint32_t seed, int which) {
  sg_s = seed * 2654435761u ^ 0x9E3779B9u; if (!sg_s) sg_s = 1; for (int i = 0; i < 6; i++) sg_rnd();
  memset(c, 0, sizeof *c);
  for (int i = 0; i < 0x400; i++) c->src[i] = (uint8_t)sg_rnd();
  for (int i = 0; i < 0x400; i++) c->dst0[i] = (uint8_t)sg_rnd();
  for (int i = 0; i < 0x100; i++) c->src2[i] = (uint8_t)sg_rnd();
  static const int list[] = {0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x1F};
  c->swi = which >= 0 ? which : list[sg_pick(sizeof list / sizeof list[0])];
  for (int i = 0; i < 4; i++) c->r[i] = sg_val();
  switch (c->swi) {
  case 0x06: case 0x07: if (sg_pick(4)) c->r[1] = sg_pick(2) ? sg_pick(100) + 1 : sg_rnd() | 1; break;
  case 0x08: if (sg_pick(2)) c->r[0] = sg_rnd(); break;
  case 0x09: c->r[0] = sg_pick(2) ? sg_rnd() & 0xFFFF : (uint32_t)(int32_t)(int16_t)sg_rnd(); break;
  case 0x0A: c->r[0] = sg_pick(2) ? (uint32_t)(int32_t)(int16_t)sg_rnd() : sg_rnd(); c->r[1] = sg_pick(2) ? (uint32_t)(int32_t)(int16_t)sg_rnd() : sg_rnd(); break;
  case 0x0B: { uint32_t n = sg_pick(0x40) + 1, fill = sg_pick(2), w = sg_pick(2); c->r[0] = SRC + (w ? 4 * sg_pick(0x10) : 2 * sg_pick(0x20)); c->r[1] = DST + (w ? 4 * sg_pick(0x10) : 2 * sg_pick(0x20)); c->r[2] = n | (fill << 24) | (w << 26); break; }
  case 0x0C: { uint32_t n = (sg_pick(0x20) + 1) * 1, fill = sg_pick(2); c->r[0] = SRC + 4 * sg_pick(0x10); c->r[1] = DST + 4 * sg_pick(0x10); c->r[2] = n | (fill << 24); break; }
  case 0x0E: { c->r[0] = SRC; c->r[1] = DST; c->r[2] = 1 + sg_pick(6); c->r[3] = 8 * (sg_pick(2) + 1) /* ou 2 */; if (sg_pick(2)) c->r[3] = 2; break; }
  case 0x0F: { c->r[0] = SRC; c->r[1] = DST; c->r[2] = 1 + sg_pick(6); c->r[3] = sg_pick(2) ? 2 : 8; break; }
  case 0x10: { /* BitUnPack: r0 fonte, r1 destino, r2 ponteiro da estrutura (len16, srcbits8, dstbits8, offset32) */
    uint32_t sb = 1 << sg_pick(4), db = 1 << sg_pick(6); if (db > 32) db = 32; if (db < sb) db = sb;
    uint16_t len = 1 + sg_pick(0x40); uint32_t off = sg_rnd() & 0x80000000 ? 0x80000000u | sg_pick(0x100) : sg_pick(0x100);
    memcpy(&c->src2[0], &len, 2); c->src2[2] = (uint8_t)sb; c->src2[3] = (uint8_t)db; memcpy(&c->src2[4], &off, 4);
    c->r[0] = SRC; c->r[1] = DST; c->r[2] = SRC2; break; }
  case 0x11: case 0x12: { /* LZ77 válido: referências só para trás dentro do que já foi escrito e blocos que não passam do tamanho */
    uint32_t n = 1 + sg_pick(0x1F0); if (c->swi == 0x12 && sg_pick(2)) n &= ~1u; if (!n) n = 2;
    c->src[0] = 0x10; c->src[1] = n & 0xFF; c->src[2] = (n >> 8) & 0xFF; c->src[3] = 0;
    uint32_t sp = 4, out = 0;
    while (out < n) {
      uint32_t fp = sp++; uint8_t flags = 0;
      for (int b = 0; b < 8 && out < n; b++) {
        uint32_t rem = n - out;
        if (out >= 1 && rem >= 3 && sg_pick(2)) { uint32_t len = 3 + sg_pick(16 < rem - 2 ? 16 : rem - 2), maxd = out < 4096 ? out : 4096, disp = 1 + sg_pick(maxd); if (len > rem) len = rem; if (len < 3) { c->src[sp++] = (uint8_t)sg_rnd(); out++; continue; }
          flags |= 0x80 >> b; c->src[sp++] = (uint8_t)(((len - 3) << 4) | ((disp - 1) >> 8)); c->src[sp++] = (uint8_t)((disp - 1) & 0xFF); out += len; }
        else { c->src[sp++] = (uint8_t)sg_rnd(); out++; }
      }
      c->src[fp] = flags;
    }
    c->r[0] = SRC; c->r[1] = DST; break; }
  case 0x13: { /* Huffman válido: árvore cheia aleatória (folhas pares para a tabela alinhar em 4) e fluxo de bits MSB primeiro */
    static const uint32_t bl[] = {2, 4, 4, 8, 8, 8, 1, 3};
    uint32_t bits = bl[sg_pick(8)], maxl = bits == 2 ? 4 : bits == 4 ? 16 : 32; if (bits == 1 || bits == 3) maxl = 8;
    uint32_t L = 2 * (1 + sg_pick(maxl / 2)), I = L - 1, n = 4 * (1 + sg_pick(0x10));
    int ch[32][2], leaf[32][2]; /* ch = índice do interno ou -1; leaf = valor quando folha */
    for (uint32_t i = 0; i < I; i++) ch[i][0] = ch[i][1] = -2; /* -2 livre, -1 folha */
    for (uint32_t i = 1; i < I; i++) { for (;;) { uint32_t p = sg_pick(i), sd = sg_pick(2); if (ch[p][sd] == -2) { ch[p][sd] = (int)i; break; } } }
    for (uint32_t i = 0; i < I; i++) for (int sd = 0; sd < 2; sd++) if (ch[i][sd] == -2) { ch[i][sd] = -1; leaf[i][sd] = (int)sg_pick(256); }
    int order[32], bfs[32], head = 0, tail = 0; order[tail++] = 0;
    while (head < tail) { int x = order[head]; bfs[x] = head++; for (int sd = 0; sd < 2; sd++) if (ch[x][sd] >= 0) order[tail++] = ch[x][sd]; }
    uint8_t *t = c->src + 4; /* t[0] = tamanho; nó na posição pos fica em t[pos] */
    t[0] = (uint8_t)(L - 1);
    int pos[32]; pos[0] = 1;
    for (uint32_t j = 0; j < I; j++) { int x = order[j]; for (int sd = 0; sd < 2; sd++) if (ch[x][sd] >= 0) pos[ch[x][sd]] = 2 + 2 * (int)j + sd; }
    for (uint32_t j = 0; j < I; j++) { int x = order[j];
      for (int sd = 0; sd < 2; sd++) { if (ch[x][sd] < 0) t[2 + 2 * j + sd] = (uint8_t)leaf[x][sd]; }
      t[pos[x]] = (uint8_t)((bfs[x] - (pos[x] >> 1)) | (ch[x][1] < 0 ? 0x40 : 0) | (ch[x][0] < 0 ? 0x80 : 0)); }
    uint32_t words = (n + 3) / 4, symbols = words * (32 / (bits ? bits : 8)), bp = 0;
    uint8_t *d = c->src + 4 + 2 * L; memset(d, 0, 0x180);
    for (uint32_t k = 0; k < symbols && bp < 0x170 * 8; k++) { /* caminho de uma folha aleatória */
      int x = 0; for (;;) { int sd = (int)sg_pick(2); d[bp >> 3] |= 0; /* gravado abaixo */
        uint32_t w = bp >> 5, bi = 31 - (bp & 31); uint32_t cur; memcpy(&cur, d + 4 * w, 4); cur |= (uint32_t)sd << bi; memcpy(d + 4 * w, &cur, 4); bp++;
        if (ch[x][sd] < 0) break; x = ch[x][sd]; if (bp >= 0x170 * 8) break; } }
    c->src[0] = 0x20 | bits; c->src[1] = n & 0xFF; c->src[2] = (n >> 8) & 0xFF; c->src[3] = 0;
    c->r[0] = SRC; c->r[1] = DST; break; }
  case 0x14: case 0x15: { uint32_t n = 1 + sg_pick(0x1F0); if (c->swi == 0x15) n &= ~1u; if (!n) n = 2; /* RL válido */
    c->src[0] = 0x30; c->src[1] = n & 0xFF; c->src[2] = (n >> 8) & 0xFF; c->src[3] = 0; uint32_t sp = 4, out = 0;
    while (out < n) { uint32_t rem = n - out;
      if (rem >= 3 && sg_pick(2)) { uint32_t len = 3 + sg_pick((rem < 130 ? rem : 130) - 2); c->src[sp++] = (uint8_t)(0x80 | (len - 3)); c->src[sp++] = (uint8_t)sg_rnd(); out += len; }
      else { uint32_t len = 1 + sg_pick(rem < 128 ? rem : 128); c->src[sp++] = (uint8_t)(len - 1); for (uint32_t k = 0; k < len; k++) c->src[sp++] = (uint8_t)sg_rnd(); out += len; } }
    c->r[0] = SRC; c->r[1] = DST; break; }
  case 0x16: case 0x17: case 0x18: { uint32_t n = 4 * (1 + sg_pick(0x40)); c->src[0] = (c->swi == 0x18) ? 0x82 : 0x81; c->src[1] = n & 0xFF; c->src[2] = n >> 8; c->src[3] = 0; c->r[0] = SRC; c->r[1] = DST; break; }
  case 0x1F: c->r[0] = SRC2; /* estrutura: o BIOS lê o campo de frequência em +4 */ c->r[1] = sg_pick(0x100); c->r[2] = sg_pick(0x100); break;
  default: break;
  }
}
