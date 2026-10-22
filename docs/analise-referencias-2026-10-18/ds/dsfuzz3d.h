/* Gerador de cenas 3D do DS (comandos de geometria + estado de textura) compartilhado pelos dois executores. */
#ifndef DSFUZZ3D_H
#define DSFUZZ3D_H
#include <stdint.h>
#include <stdlib.h>
enum { D_TEX = 1, D_ALPHA = 2, D_LIGHT = 4, D_TOON = 8, D_EDGE = 16, D_FOG = 32, D_AA = 64, D_STRIP = 128, D_FEW = 256, D_ATEST = 512, D_SHADOW = 1024, D_WIRE = 2048, D_ORTHO = 4096, D_CULLBOTH = 8192, D_NOBLEND = 16384, D_CLEARA = 32768, D_CLIP = 65536, D_TEXMAT = 131072, D_MTX = 262144, D_VTX = 524288 };
typedef void (*demit_fn)(void *ctx, uint32_t addr, int size, uint32_t val);
static uint32_t ds_s;
static uint32_t ds_rnd(void) { ds_s ^= ds_s << 13; ds_s ^= ds_s >> 17; ds_s ^= ds_s << 5; return ds_s; }
#define W32(a, v) E(c, (a), 4, (uint32_t)(v))
#define W16(a, v) E(c, (a), 2, (uint32_t)(v))
#define W8(a, v) E(c, (a), 1, (uint32_t)(v))
#define CMD(cmd, v) W32(0x04000400 + 4 * (cmd), (v))
/* uma operação aleatória sobre a matriz de posição (modo 1) ou de posição e vetores (modo 2): pilha, carga, multiplicação, escala e translação */
static void dmtx_op(demit_fn E, void *c) {
  int32_t m[16];
  CMD(0x10, 1 + ds_rnd() % 2);
  int op = ds_rnd() % 13;
  if (op >= 5 && op <= 9) { /* matriz próxima da identidade: diagonal 0,75 a 1,25, rotação e translação pequenas */
    for (int i = 0; i < 16; i++) m[i] = (i % 5 == 0) ? 0x1000 : 0;
    for (int i = 0; i < 3; i++) m[i * 5] = 0xC00 + ds_rnd() % 0x800;
    for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) if (r != k) m[r * 4 + k] = (int32_t)(ds_rnd() % 0x601) - 0x300;
    for (int k = 0; k < 3; k++) m[12 + k] = (int32_t)(ds_rnd() % 0x1001) - 0x800;
    if (ds_rnd() % 8 == 0) for (int k = 0; k < 3; k++) m[k * 4 + 3] = (int32_t)(ds_rnd() % 0x101) - 0x80; /* coluna w não trivial */
  }
  switch (op) {
  case 0: CMD(0x15, 0); break;
  case 1: case 2: CMD(0x11, 0); break;
  case 3: CMD(0x12, ds_rnd() % 3); break;
  case 4: CMD(0x13, ds_rnd() % 31); CMD(0x14, ds_rnd() % 31); break;
  case 5: for (int i = 0; i < 16; i++) CMD(0x16, (uint32_t)m[i]); break;
  case 6: for (int r = 0; r < 4; r++) for (int k = 0; k < 3; k++) CMD(0x17, (uint32_t)m[r * 4 + k]); break;
  case 7: for (int i = 0; i < 16; i++) CMD(0x18, (uint32_t)m[i]); break;
  case 8: for (int r = 0; r < 4; r++) for (int k = 0; k < 3; k++) CMD(0x19, (uint32_t)m[r * 4 + k]); break;
  case 9: for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) CMD(0x1A, (uint32_t)m[r * 4 + k]); break;
  case 10: for (int i = 0; i < 3; i++) CMD(0x1B, 0x800 + ds_rnd() % 0x1000); break;
  case 11: for (int i = 0; i < 3; i++) CMD(0x1C, (uint32_t)((int32_t)(ds_rnd() % 0x1801) - 0xC00)); break;
  default: CMD(0x14, ds_rnd() % 31); break;
  }
}
static void dsfuzz3d(uint32_t seed, int fam, demit_fn E, void *c) {
  ds_s = seed * 2654435761u ^ 0xC2B2AE35u; if (!ds_s) ds_s = 1; for (int i = 0; i < 6; i++) ds_rnd();
  W16(0x04000304, 0x820F);                       /* LCD + motor A + 3D (renderização e geometria), A na tela de cima */
  /* texturas: bancos C e D (128 KB cada) e paleta nos bancos E (64 KB) e F; escreve em modo LCDC e depois mapeia */
  W8(0x04000242, 0x80); W8(0x04000243, 0x80); W8(0x04000244, 0x80); W8(0x04000245, 0x80);
  for (int i = 0; i < 0x8000; i++) W32(0x06800000 + 4 * i, ds_rnd());       /* C: 0x06800000..0x0681FFFF */
  for (int i = 0; i < 0x8000; i++) W32(0x06820000 + 4 * i, ds_rnd());       /* D: 0x06820000.. */
  for (int i = 0; i < 0x4000; i++) W32(0x06840000 + 4 * i, ds_rnd());       /* E: 0x06840000..0x0684FFFF (paleta de textura) */
  for (int i = 0; i < 0x1000; i++) W32(0x06850000 + 4 * i, ds_rnd());       /* F: 16 KB */
  W8(0x04000242, 0x83); W8(0x04000243, 0x8B); W8(0x04000244, 0x83); W8(0x04000245, 0x83);   /* C: slot 0, D: slot 1, E: paleta 0..3, F: paleta */
  /* motor 3D */
  uint32_t dcnt = 0;
  if (fam & D_TEX) dcnt |= 1;
  if (fam & D_TOON) dcnt |= 2;
  if (fam & D_ATEST) dcnt |= 4;
  if (fam & D_ALPHA) dcnt |= 8;
  if (fam & D_AA) dcnt |= 16;
  if (fam & D_EDGE) dcnt |= 32;
  if (fam & D_FOG) dcnt |= 0x80 | ((ds_rnd() & 1) << 6) | ((ds_rnd() % 11) << 8);
  W16(0x04000060, dcnt);
  W32(0x04000000, 0x00010108 | (1 << 3));        /* motor A: modo de tela 1, BG0 ligado como 3D, modo 0 */
  W16(0x04000008, 0);                            /* BG0CNT: prioridade 0 */
  W32(0x04000350, (ds_rnd() & 0x7FFF) | (((fam & D_CLEARA) ? (ds_rnd() & 31) : 31) << 16) | ((ds_rnd() & 63) << 24)); /* cor de fundo + alfa + id */
  W16(0x04000354, 0x7FFF);                       /* profundidade de fundo */
  W16(0x04000340, ds_rnd() & 31);
  for (int i = 0; i < 8; i++) W16(0x04000330 + 2 * i, ds_rnd() & 0x7FFF);
  W32(0x04000358, (ds_rnd() & 0x7FFF) | ((ds_rnd() & 31) << 16));
  W16(0x0400035C, ds_rnd() & 0x7FFF);
  for (int i = 0; i < 32; i++) W8(0x04000360 + i, ds_rnd() & 0x7F);
  for (int i = 0; i < 32; i++) W16(0x04000380 + 2 * i, ds_rnd() & 0x7FFF);
  /* matrizes: projeção em perspectiva fixa, posição identidade */
  CMD(0x60, 0xBFFF0000u);                        /* viewport 0,0 a 255,191 (os jogos sempre o definem) */
  CMD(0x10, 0); CMD(0x15, 0);
  if (fam & D_ORTHO) { /* ortogonal: x e y em [-1,1] */ }
  else {
    int32_t P[16] = {0x1000, 0, 0, 0, 0, 0x1000, 0, 0, 0, 0, -4306, -0x1000, 0, 0, -1680, 0};
    for (int i = 0; i < 16; i++) CMD(0x18, (uint32_t)P[i]);
  }
  if (fam & D_TEXMAT) { /* matriz de textura: escala, rotação e translação aleatórias (parâmetros em 1.19.12) */
    CMD(0x10, 3); CMD(0x15, 0);
    for (int i = 0; i < 3; i++) CMD(0x1B, 0x400 + ds_rnd() % 0x1800);
    for (int i = 0; i < 9; i++) CMD(0x1A, (uint32_t)((int32_t)(ds_rnd() % 0x2001) - 0x1000));
    for (int i = 0; i < 3; i++) CMD(0x1C, (uint32_t)((int32_t)(ds_rnd() % 0x8001) - 0x4000));
  }
  CMD(0x10, 1); CMD(0x15, 0);
  /* luzes e material */
  CMD(0x30, (ds_rnd() & 0x7FFF) | (ds_rnd() & 0x8000) | ((ds_rnd() & 0x7FFF) << 16));
  CMD(0x31, (ds_rnd() & 0x7FFF) | ((ds_rnd() & 0x7FFF) << 16) | (ds_rnd() & 0x8000));
  for (int l = 0; l < 4; l++) { CMD(0x32, (l << 30) | (ds_rnd() & 0x3FFFFFFF)); CMD(0x33, (l << 30) | (ds_rnd() & 0x7FFF)); }
  int npoly = (fam & D_FEW) ? 3 : 14;
  for (int p = 0; p < npoly; p++) {
    uint32_t alpha = (fam & D_ALPHA) ? (ds_rnd() % 3 == 0 ? (ds_rnd() % 32) : 31) : 31;
    if (!(fam & D_WIRE) && alpha == 0) alpha = 1;
    uint32_t mode = (fam & D_SHADOW) ? ds_rnd() % 4 : ((fam & D_TOON) ? ds_rnd() % 3 : ds_rnd() % 2);
    uint32_t attr = ((fam & D_LIGHT) ? (ds_rnd() & 15) : 0) | (mode << 4) | (((fam & D_CULLBOTH) ? 3 : 2) << 6) | (alpha << 16) | ((ds_rnd() & 63) << 24) | ((ds_rnd() & 1) << 11) | ((ds_rnd() & 1) << 14) | ((ds_rnd() & 1) << 15);
    CMD(0x29, attr);
    if (fam & D_TEX) {
      uint32_t fmt = 1 + ds_rnd() % 7; if (fmt > 7) fmt = 7;
      uint32_t tex = ((ds_rnd() % 0x8000) & ~7u) | ((ds_rnd() & 3) << 16) | ((ds_rnd() & 3) << 18) | ((ds_rnd() % 8) << 20) | ((ds_rnd() % 8) << 23) | (fmt << 26) | ((ds_rnd() & 1) << 29) | ((fam & D_TEXMAT) ? (ds_rnd() % 4) << 30 : 0);
      CMD(0x2A, tex);
      CMD(0x2B, ds_rnd() % 0x1000);                /* base da paleta: os 64 KB do banco E */
    }
    if (fam & D_MTX) for (int k = ds_rnd() % 4; k > 0; k--) dmtx_op(E, c);
    int kind = (fam & D_STRIP) ? ds_rnd() % 4 : ds_rnd() % 2;
    CMD(0x40, kind);
    int32_t zb = -(0x700 + (int32_t)(ds_rnd() % 0x2400));
    if (fam & D_CLIP) zb = -(0x100 + (int32_t)(ds_rnd() % 0x2800)); /* polígonos que cruzam o volume de visão (e o plano próximo) */
    if (fam & D_ORTHO) zb = (int32_t)(ds_rnd() % 0x1600) - 0xB00;
    int32_t lim = (fam & D_ORTHO) ? 0x1000 : (-zb) * 8 / 10;
    if (fam & D_CLIP) lim *= 4;
    int32_t cx = (int32_t)(ds_rnd() % (2 * lim / 2 + 1)) - lim / 2, cy = (int32_t)(ds_rnd() % (2 * lim / 2 + 1)) - lim / 2;
    int32_t R = lim / 3 + (int32_t)(ds_rnd() % (lim / 3 + 1));
    int32_t px[8], py[8], pz[8]; int nv = 3;
    if (kind == 0) { nv = 3; for (int v = 0; v < 3; v++) { px[v] = cx + (int32_t)(ds_rnd() % (2 * R + 1)) - R; py[v] = cy + (int32_t)(ds_rnd() % (2 * R + 1)) - R; } }
    else if (kind == 1) { /* paralelogramo: convexo */
      int32_t ax = (int32_t)(ds_rnd() % (2 * R + 1)) - R, ay = (int32_t)(ds_rnd() % (2 * R + 1)) - R, bx = (int32_t)(ds_rnd() % (2 * R + 1)) - R, by = (int32_t)(ds_rnd() % (2 * R + 1)) - R;
      nv = 4; px[0] = cx + ax; py[0] = cy + ay; px[1] = cx + bx; py[1] = cy + by; px[2] = cx - ax; py[2] = cy - ay; px[3] = cx - bx; py[3] = cy - by;
      if (getenv("D3_CONCAVE")) for (int v = 0; v < 4; v++) { px[v] = cx + (int32_t)(ds_rnd() % (2 * R + 1)) - R; py[v] = cy + (int32_t)(ds_rnd() % (2 * R + 1)) - R; } /* quadriláteros quaisquer: côncavos ou com os lados cruzados */
    } else if (kind == 2) { /* tira de triângulos em zigue-zague */
      nv = 3 + ds_rnd() % 4; int32_t dx = R / 2, ox = (int32_t)(ds_rnd() % (R + 1)) - R / 2, oy = (int32_t)(ds_rnd() % (R + 1)) - R / 2;
      for (int v = 0; v < nv; v++) { px[v] = cx - R + v * dx + (v & 1) * ox; py[v] = cy + (v & 1) * R / 2 + (v & 1 ? oy : 0) + (int32_t)(ds_rnd() % 64); }
    } else { /* tira de quadriláteros: escada */
      nv = 4 + 2 * (ds_rnd() % 2); int32_t dx = R / 2;
      for (int v = 0; v < nv; v++) { int col = v / 2, row = v & 1; px[v] = cx - R + col * dx + (int32_t)(ds_rnd() % 64); py[v] = cy + (row ? R / 2 : -R / 2) + (int32_t)(ds_rnd() % 64); }
    }
    for (int v = 0; v < nv; v++) {
      pz[v] = zb + (int32_t)(ds_rnd() % 0x180) - 0xC0; if (fam & D_ORTHO) pz[v] = zb;
      CMD(0x20, ds_rnd() & 0x7FFF);
      if (fam & (D_LIGHT | D_TEXMAT)) CMD(0x21, ds_rnd() & 0x3FFFFFFF);
      if (fam & D_TEX) CMD(0x22, ((ds_rnd() % 0x400) << 16) | (ds_rnd() % 0x400));
      uint32_t xy = ((uint32_t)(py[v] & 0xFFFF) << 16) | (uint32_t)(px[v] & 0xFFFF);
      int vk = (fam & D_VTX) ? ds_rnd() % 6 : 0; /* variantes do comando de vértice; as que omitem uma coordenada repetem a do vértice anterior */
      if (vk == 0) { CMD(0x23, xy); CMD(0x23, (uint32_t)(pz[v] & 0xFFFF)); }
      else if (vk == 1) CMD(0x24, (uint32_t)((px[v] >> 6) & 0x3FF) | (uint32_t)((py[v] >> 6) & 0x3FF) << 10 | (uint32_t)((pz[v] >> 6) & 0x3FF) << 20);
      else if (vk == 2) CMD(0x25, xy);
      else if (vk == 3) CMD(0x26, (uint32_t)(px[v] & 0xFFFF) | (uint32_t)(pz[v] & 0xFFFF) << 16);
      else if (vk == 4) CMD(0x27, (uint32_t)(py[v] & 0xFFFF) | (uint32_t)(pz[v] & 0xFFFF) << 16);
      else CMD(0x28, ds_rnd() & 0x3FFFFFFF);
    }
    CMD(0x41, 0);
  }
  CMD(0x50, ((fam & D_NOBLEND) ? 1 : 0) | ((ds_rnd() & 1) << 1));
}
#endif
