#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nds.h"

/* Mapa de memória e registradores de E/S dos dois processadores. */

static inline uint32_t LD(const uint8_t *p, int size) {
  if (size == 4) { uint32_t v; memcpy(&v, p, 4); return v; }
  if (size == 2) { uint16_t v; memcpy(&v, p, 2); return v; }
  return *p;
}
static inline void ST(uint8_t *p, uint32_t v, int size) {
  if (size == 4) memcpy(p, &v, 4);
  else if (size == 2) { uint16_t h = (uint16_t)v; memcpy(p, &h, 2); }
  else *p = (uint8_t)v;
}

/* ---------------- VRAM ---------------- */

static const struct { uint32_t off, size; } BANK[9] = {{0, 0x20000}, {0x20000, 0x20000}, {0x40000, 0x20000}, {0x60000, 0x20000},
                                                        {0x80000, 0x10000}, {0x90000, 0x4000}, {0x94000, 0x4000}, {0x98000, 0x8000}, {0xA0000, 0x4000}};

static void map_pages(uint8_t **tbl, int tbl_n, int page, uint8_t *base, int pages) {
  for (int i = 0; i < pages; i++)
    if (page + i >= 0 && page + i < tbl_n) tbl[page + i] = base + i * 0x4000;
}

void vram_remap(NDS *n) {
  memset(n->pg_bga, 0, sizeof n->pg_bga); memset(n->pg_bgb, 0, sizeof n->pg_bgb);
  memset(n->pg_obja, 0, sizeof n->pg_obja); memset(n->pg_objb, 0, sizeof n->pg_objb);
  memset(n->pg_lcdc, 0, sizeof n->pg_lcdc); memset(n->pg_arm7, 0, sizeof n->pg_arm7);
  memset(n->pg_tex, 0, sizeof n->pg_tex); memset(n->pg_texpal, 0, sizeof n->pg_texpal);
  memset(n->pg_bgxa, 0, sizeof n->pg_bgxa); memset(n->pg_bgxb, 0, sizeof n->pg_bgxb);
  n->pg_objxa = n->pg_objxb = NULL;
  for (int b = 0; b < 9; b++) {
    uint8_t cnt = n->vramcnt[b];
    if (!(cnt & 0x80)) continue;
    int mst = cnt & 7, ofs = (cnt >> 3) & 3;
    uint8_t *base = n->vram + BANK[b].off;
    int pages = BANK[b].size >> 14;
    if (mst == 0) { map_pages(n->pg_lcdc, 41, BANK[b].off >> 14, base, pages); continue; }
    switch (b) {
    case 0: case 1:
      if (mst == 1) map_pages(n->pg_bga, 32, ofs * 8, base, 8);
      else if (mst == 2) map_pages(n->pg_obja, 16, (ofs & 1) * 8, base, 8);
      else if (mst == 3) map_pages(n->pg_tex, 32, ofs * 8, base, 8);
      break;
    case 2: case 3:
      if (mst == 1) map_pages(n->pg_bga, 32, ofs * 8, base, 8);
      else if (mst == 2) map_pages(n->pg_arm7, 16, (ofs & 1) * 8, base, 8);
      else if (mst == 3) map_pages(n->pg_tex, 32, ofs * 8, base, 8);
      else if (mst == 4 && b == 2) map_pages(n->pg_bgb, 8, 0, base, 8);
      else if (mst == 4 && b == 3) map_pages(n->pg_objb, 8, 0, base, 8);
      break;
    case 4:
      if (mst == 1) map_pages(n->pg_bga, 32, 0, base, 4);
      else if (mst == 2) map_pages(n->pg_obja, 16, 0, base, 4);
      else if (mst == 3) map_pages(n->pg_texpal, 6, 0, base, 4);
      else if (mst == 4) for (int i = 0; i < 4; i++) n->pg_bgxa[i] = base + i * 0x2000;
      break;
    case 5: case 6: {
      int pg = (ofs & 1) + (ofs >> 1) * 4;
      if (mst == 1) map_pages(n->pg_bga, 32, pg, base, 1);
      else if (mst == 2) map_pages(n->pg_obja, 16, pg, base, 1);
      else if (mst == 3) map_pages(n->pg_texpal, 6, pg, base, 1);
      else if (mst == 4) { int s = (ofs & 1) ? 2 : 0; n->pg_bgxa[s] = base; n->pg_bgxa[s + 1] = base + 0x2000; }
      else if (mst == 5) n->pg_objxa = base;
      break;
    }
    case 7:
      if (mst == 1) map_pages(n->pg_bgb, 8, 0, base, 2);
      else if (mst == 2) for (int i = 0; i < 4; i++) n->pg_bgxb[i] = base + i * 0x2000;
      break;
    case 8:
      if (mst == 1) map_pages(n->pg_bgb, 8, 2, base, 1);
      else if (mst == 2) map_pages(n->pg_objb, 8, 0, base, 1);
      else if (mst == 3) n->pg_objxb = base;
      break;
    }
  }
}

static inline uint8_t *page_ptr(uint8_t *const *tbl, uint32_t off) { return tbl[off >> 14] ? tbl[off >> 14] + (off & 0x3FFF) : NULL; }

static uint32_t vram9_read(NDS *n, uint32_t a, int size) {
  uint8_t *p;
  switch ((a >> 21) & 7) {
  case 0: p = page_ptr(n->pg_bga, a & 0x7FFFF); break;
  case 1: p = page_ptr(n->pg_bgb, a & 0x1FFFF); break;
  case 2: p = page_ptr(n->pg_obja, a & 0x3FFFF); break;
  case 3: p = page_ptr(n->pg_objb, a & 0x1FFFF); break;
  default: p = (a & 0x1FFFFF) < 0xA4000 ? page_ptr(n->pg_lcdc, a & 0x1FFFFF) : NULL; break;
  }
  return p ? LD(p, size) : 0;
}

static void vram9_write(NDS *n, uint32_t a, uint32_t v, int size) {
  uint8_t *p;
  switch ((a >> 21) & 7) {
  case 0: p = page_ptr(n->pg_bga, a & 0x7FFFF); break;
  case 1: p = page_ptr(n->pg_bgb, a & 0x1FFFF); break;
  case 2: p = page_ptr(n->pg_obja, a & 0x3FFFF); break;
  case 3: p = page_ptr(n->pg_objb, a & 0x1FFFF); break;
  default: p = (a & 0x1FFFFF) < 0xA4000 ? page_ptr(n->pg_lcdc, a & 0x1FFFFF) : NULL; break;
  }
  if (p) ST(p, v, size);
}

/* ---------------- registradores do ARM9 ---------------- */

static uint32_t sign28(uint32_t v) { return (uint32_t)((int32_t)(v << 4) >> 4); }

static uint32_t eng_r32(NDS *n, int e, uint32_t off) {
  uint32_t v;
  memcpy(&v, &n->eng_io[e][off], 4);
  return v;
}

static void eng_ref_update(NDS *n, int e, uint32_t off) {
  if (off == 0x28 || off == 0x2C) { n->ref_x[e][0] = (int32_t)sign28(eng_r32(n, e, 0x28)); n->ref_y[e][0] = (int32_t)sign28(eng_r32(n, e, 0x2C)); }
  if (off == 0x38 || off == 0x3C) { n->ref_x[e][1] = (int32_t)sign28(eng_r32(n, e, 0x38)); n->ref_y[e][1] = (int32_t)sign28(eng_r32(n, e, 0x3C)); }
}

static uint32_t io9_r32(NDS *n, uint32_t a) {
  uint32_t off = a & 0xFFFFFF;
  if (off < 0x70 || (off >= 0x1000 && off < 0x1070)) {
    int e = off >= 0x1000;
    uint32_t o = off & 0xFFF;
    if (!e && o == 0x04) return n->dispstat[0] | (n->line << 16);
    if (!e && o == 0x60) return n->g3.disp3dcnt;
    if (!e && o == 0x64) return n->dispcapcnt;
    if (e && o == 0x04) return 0;
    if (o >= 0x68 && o < 0x6C) return 0;
    return eng_r32(n, e, o);
  }
  if (off >= 0x280 && off < 0x2C0) { if (off >= 0x2B0) sqrt_sync(n); else div_sync(n); } /* a conta em andamento termina se o tempo do ARM9 já passou */
  switch (off) {
  case 0xB0 ... 0xDF: {
    int ch = (off - 0xB0) / 12, f = (off - 0xB0) % 12;
    Dma *d = &n->dma[0][ch];
    return f == 0 ? d->sad : f == 4 ? d->dad : d->cnt;
  }
  case 0xE0: case 0xE4: case 0xE8: case 0xEC: return n->dma_fill[(off - 0xE0) >> 2];
  case 0x100: case 0x104: case 0x108: case 0x10C: {
    int t = (off - 0x100) >> 2;
    return timer_read(n, 0, t) | (uint32_t)n->timer[0][t].cnt << 16;
  }
  case 0x130: return (~n->keys & 0x3FF) | (uint32_t)n->keycnt[0] << 16;
  case 0x180: return ((n->ipcsync[1] >> 8) & 0xF) | (n->ipcsync[0] & 0x4F00);
  case 0x184: {
    uint16_t v = n->fifocnt[0] & 0x8404;
    v |= n->fifo[0].cnt == 0 ? 1 : 0;
    v |= n->fifo[0].cnt == 16 ? 2 : 0;
    v |= n->fifo[1].cnt == 0 ? 0x100 : 0;
    v |= n->fifo[1].cnt == 16 ? 0x200 : 0;
    v |= n->fifocnt[0] & 0x4000;
    return v;
  }
  case 0x1A0: return n->aux_spicnt | (uint32_t)n->aux_data << 16;
  case 0x1A4: return n->romctrl;
  case 0x1A8: return LD(&n->romcmd[0], 4);
  case 0x1AC: return LD(&n->romcmd[4], 4);
  case 0x204: return n->exmem;
  case 0x208: return n->ime[0];
  case 0x210: return n->ie[0];
  case 0x214: return n->iflag[0];
  case 0x240: return n->vramcnt[0] | n->vramcnt[1] << 8 | n->vramcnt[2] << 16 | (uint32_t)n->vramcnt[3] << 24;
  case 0x244: return n->vramcnt[4] | n->vramcnt[5] << 8 | n->vramcnt[6] << 16 | n->wramcnt << 24;
  case 0x248: return n->vramcnt[7] | n->vramcnt[8] << 8;
  case 0x280: return n->divcnt;
  case 0x290: return (uint32_t)n->div_num;
  case 0x294: return (uint32_t)(n->div_num >> 32);
  case 0x298: return (uint32_t)n->div_den;
  case 0x29C: return (uint32_t)(n->div_den >> 32);
  case 0x2A0: return (uint32_t)n->div_res;
  case 0x2A4: return (uint32_t)(n->div_res >> 32);
  case 0x2A8: return (uint32_t)n->div_rem;
  case 0x2AC: return (uint32_t)(n->div_rem >> 32);
  case 0x2B0: return n->sqrtcnt;
  case 0x2B4: return n->sqrt_res;
  case 0x2B8: return (uint32_t)n->sqrt_param;
  case 0x2BC: return (uint32_t)(n->sqrt_param >> 32);
  case 0x300: return n->postflg[0];
  case 0x304: return n->powcnt1;
  default: break;
  }
  if (off >= 0x320 && off < 0x700) return g3_read(n, off);
  if ((off & 0xF00000) == 0x100000) {
    if ((off & 0xFFFFF) == 0) return ipc_fifo_recv(n, 0);
    if ((off & 0xFFFFF) == 0x10) return cart_data_read(n);
  }
  return 0;
}

/* VCOUNT (0x04000006, nos dois processadores) aceita escrita: o jogo alinha o vídeo de dois aparelhos ligados pelo Wi-Fi (GBATEK; ficha 3.j). O valor vale no começo da linha seguinte (sys.c, ev_line). */
static void vcount_write(NDS *n, int cpu, uint32_t v) {
  if (g_wifilog) wifi_logf(n, n->now, "VCOUNT escrito pelo ARM%d: %u (linha atual %d)", cpu ? 7 : 9, (unsigned)v, n->line);
  if (v < LINES) n->vcount_next = (int)v + 1;                 /* a linha seguinte é o valor escrito + 1 */
}

static void io9_w32(NDS *n, uint32_t a, uint32_t v, uint32_t mask) {
  uint32_t off = a & 0xFFFFFF;
  if (off < 0x70 || (off >= 0x1000 && off < 0x1070)) {
    int e = off >= 0x1000;
    uint32_t o = off & 0xFFF;
    if (!e && o == 0x04) { /* DISPSTAT (os 3 bits de flag são só de leitura); o VCOUNT aceita escrita e vale na linha seguinte */
      if (mask & 0xFFFF) n->dispstat[0] = (n->dispstat[0] & ~(mask & 0xFFB8)) | (v & mask & 0xFFB8);
      if ((mask & 0xFFFF0000u) == 0xFFFF0000u) vcount_write(n, 0, (v >> 16) & 0x1FF);
      return;
    }
    if (!e && o == 0x60) { /* DISP3DCNT: os bits 12 e 13 só são limpos escrevendo 1 neles (e não são gravados) */
      uint32_t old = n->g3.disp3dcnt, nv = (old & ~mask) | (v & mask);
      n->g3.disp3dcnt = (nv & 0x4FFF) | (old & 0x3000 & ~(v & mask & 0x3000));
      return;
    }
    if (!e && o == 0x64) { n->dispcapcnt = (n->dispcapcnt & ~mask) | (v & mask); return; }
    if (o == 0x68 && e == 0) { dfifo_write(n, v, mask); return; }
    uint32_t cur = eng_r32(n, e, o), nv = (cur & ~mask) | (v & mask);
    memcpy(&n->eng_io[e][o], &nv, 4);
    eng_ref_update(n, e, o);
    return;
  }
  if (off >= 0x280 && off < 0x2C0) { if (off >= 0x2B0) sqrt_sync(n); else div_sync(n); } /* uma conta que já passou do tempo termina antes de o registrador mudar */
  switch (off) {
  case 0xB0 ... 0xDF: {
    int ch = (off - 0xB0) / 12, f = (off - 0xB0) % 12;
    Dma *d = &n->dma[0][ch];
    if (f == 0) d->sad = (d->sad & ~mask) | (v & mask & 0x0FFFFFFF);
    else if (f == 4) d->dad = (d->dad & ~mask) | (v & mask & 0x0FFFFFFF);
    else {
      d->cnt = (d->cnt & ~mask) | (v & mask);
      if (mask & 0xFF000000) dma_ctrl_write(n, 0, ch);
    }
    return;
  }
  case 0xE0: case 0xE4: case 0xE8: case 0xEC: {
    uint32_t *p = &n->dma_fill[(off - 0xE0) >> 2];
    *p = (*p & ~mask) | (v & mask);
    return;
  }
  case 0x100: case 0x104: case 0x108: case 0x10C: {
    int t = (off - 0x100) >> 2;
    /* uma escrita de 8 bits só troca o byte escolhido: o outro byte (do reload, do controle) continua como estava */
    if (mask & 0xFFFF) timer_write_reload(n, 0, t, (uint16_t)((n->timer[0][t].reload & ~mask) | (v & mask)));
    if (mask & 0xFFFF0000) timer_write_ctrl(n, 0, t, (uint16_t)((n->timer[0][t].cnt & ~(mask >> 16)) | ((v & mask) >> 16)));
    return;
  }
  case 0x130:
    if (mask & 0xFFFF0000) { uint16_t old = n->keycnt[0]; n->keycnt[0] = (n->keycnt[0] & ~(mask >> 16)) | ((v & mask) >> 16); keypad_irq_check(n, 0, old, n->keys); }
    return;
  case 0x180: if (mask & 0xFFFF) ipc_sync_write(n, 0, (uint16_t)((n->ipcsync[0] & ~mask) | (v & mask))); return;
  case 0x184: if (mask & 0xFFFF) ipc_fifocnt_write(n, 0, (uint16_t)(((n->fifocnt[0] & 0x8404) & ~mask) | (v & mask))); return;
  case 0x188: if (mask == 0xFFFFFFFF) ipc_fifo_send(n, 0, v); return;
  case 0x1A0:
    if (mask & 0xFFFF) auxspi_ctrl(n, (uint16_t)((n->aux_spicnt & ~mask) | (v & mask)));
    if (mask & 0xFF0000) auxspi_data(n, (uint8_t)(v >> 16));
    return;
  case 0x1A4: cart_romctrl_write(n, (n->romctrl & ~mask) | (v & mask)); return;
  case 0x1A8: case 0x1AC:
    for (int i = 0; i < 4; i++) if (mask & (0xFFu << (8 * i))) n->romcmd[(off - 0x1A8) + i] = (uint8_t)(v >> (8 * i));
    return;
  case 0x204: if (mask & 0xFFFF) n->exmem = (uint16_t)(((n->exmem & ~mask) | (v & mask)) & 0xE8FF) | 0x6000; return;
  case 0x208: n->ime[0] = (n->ime[0] & ~mask) | (v & mask & 1); irq_update(n); return;
  case 0x210: n->ie[0] = (n->ie[0] & ~mask) | (v & mask); irq_update(n); return;
  case 0x214: n->iflag[0] &= ~(v & mask); irq_update(n); if (v & mask & (1u << IRQ_GXFIFO)) g3_irq_acked(n); return;
  case 0x240: case 0x244: case 0x248: {
    uint32_t base = off - 0x240;
    for (int i = 0; i < 4; i++) {
      if (!(mask & (0xFFu << (8 * i)))) continue;
      uint8_t b = (uint8_t)(v >> (8 * i));
      uint32_t idx = base + i;
      if (idx <= 2 + 1) { n->vramcnt[idx] = b & 0x9F; }
      else if (idx == 4) n->vramcnt[4] = b & 0x9F;
      else if (idx == 5) n->vramcnt[5] = b & 0x9F;
      else if (idx == 6) n->vramcnt[6] = b & 0x9F;
      else if (idx == 7) { n->wramcnt = b & 3; }
      else if (idx == 8) n->vramcnt[7] = b & 0x9F;
      else if (idx == 9) n->vramcnt[8] = b & 0x9F;
    }
    vram_remap(n);
    return;
  }
  case 0x280: n->divcnt = (n->divcnt & ~(mask & 0xFFFF)) | (v & mask & 3); div_start(n); return; /* só os bits 0 e 1 guardam o que se escreve; a escrita refaz os bits 14 e 15 */
  case 0x290: n->div_num = (n->div_num & ~(uint64_t)mask) | (v & mask); div_start(n); return;
  case 0x294: n->div_num = (n->div_num & ~((uint64_t)mask << 32)) | ((uint64_t)(v & mask) << 32); div_start(n); return;
  case 0x298: n->div_den = (n->div_den & ~(uint64_t)mask) | (v & mask); div_start(n); return;
  case 0x29C: n->div_den = (n->div_den & ~((uint64_t)mask << 32)) | ((uint64_t)(v & mask) << 32); div_start(n); return;
  case 0x2B0: n->sqrtcnt = (n->sqrtcnt & ~(mask & 0xFFFF)) | (v & mask & 1); sqrt_start(n); return;
  case 0x2B8: n->sqrt_param = (n->sqrt_param & ~(uint64_t)mask) | (v & mask); sqrt_start(n); return;
  case 0x2BC: n->sqrt_param = (n->sqrt_param & ~((uint64_t)mask << 32)) | ((uint64_t)(v & mask) << 32); sqrt_start(n); return;
  case 0x300: if (mask & 0xFF) n->postflg[0] = (n->postflg[0] & 1) | (v & 3); return;
  case 0x304: n->powcnt1 = (n->powcnt1 & ~(mask & 0xFFFF)) | (v & mask & 0x820F); return;
  default: break;
  }
  if (off >= 0x320 && off < 0x700) { g3_write(n, off, v, mask); return; }
}


/* Bits legíveis de cada registrador de E/S (por meia palavra), medidos contra o melonDS: os de escrita apenas leem zero e os demais só devolvem os bits que existem.
 * Cada faixa vale do deslocamento `lo` ao `hi`, de 2 em 2 bytes. */
typedef struct { uint16_t lo, hi, mask; } IoRMask;
static const IoRMask IO9_RMASK[] = {
  {0x010, 0x046, 0}, {0x04C, 0x04E, 0}, {0x050, 0x050, 0x3FFF}, {0x052, 0x052, 0x1F1F}, {0x054, 0x05E, 0}, {0x064, 0x064, 0x1F1F}, {0x066, 0x066, 0xEF3F}, {0x06C, 0x06C, 0xC01F}, {0x06E, 0x06E, 0},
  {0x1000, 0x1000, 0xFFF7}, {0x1002, 0x1002, 0xC0B1}, {0x1010, 0x1046, 0}, {0x104C, 0x104E, 0}, {0x1050, 0x1050, 0x3FFF}, {0x1052, 0x1052, 0x1F1F}, {0x1054, 0x1066, 0}, {0x106C, 0x106C, 0xC01F}, {0x106E, 0x106E, 0},
  {0x0B0, 0x0B6, 0}, {0x0BC, 0x0C2, 0}, {0x0C8, 0x0CE, 0}, {0x0D4, 0x0DA, 0},   /* SAD e DAD dos DMAs: só escrita */
  {0x1A8, 0x1AE, 0},                                                            /* comando da ROM */
  {0x240, 0x240, 0x9B9B}, {0x242, 0x242, 0x9F9F}, {0x244, 0x244, 0x9F87}, {0x246, 0x246, 0x039F}, {0x248, 0x248, 0x8383}, /* bancos de VRAM: só os bits que existem em cada um */
  {0x330, 0x33E, 0}, {0x380, 0x3BE, 0},                                         /* cor da borda e tabela do toon: só escrita */
};
static const IoRMask IO7_RMASK[] = {
  {0x504, 0x504, 0x03FF}, {0x502, 0x502, 0}, {0x506, 0x506, 0}, {0x50A, 0x51E, 0},
  {0x0B0, 0x0B6, 0}, {0x0BC, 0x0C2, 0}, {0x0C8, 0x0CE, 0}, {0x0D4, 0x0DA, 0}, /* SAD e DAD dos DMAs: só escrita */
};
/* As faixas abertas numa tabela por meia palavra, montada na primeira leitura: os jogos leem esses registradores o tempo todo à espera de algo, e percorrer as faixas a cada leitura custava 4% do quadro. */
enum { RMASK9_END = 0x1070, RMASK7_END = 0x520 };
static uint16_t rmask9[RMASK9_END / 2], rmask7[RMASK7_END / 2];
static void rmask_fill(uint16_t *o, uint32_t end, const IoRMask *t, size_t n) {
  for (uint32_t a = 0; a < end; a += 2) {
    uint16_t m = 0xFFFF;
    for (size_t i = 0; i < n; i++) if (a >= t[i].lo && a <= t[i].hi) m = t[i].mask;
    o[a / 2] = m;
  }
}
static bool rmask_ready;
static __attribute__((noinline)) void rmask_init(void) {
  rmask_fill(rmask9, RMASK9_END, IO9_RMASK, sizeof IO9_RMASK / sizeof *IO9_RMASK);
  rmask_fill(rmask7, RMASK7_END, IO7_RMASK, sizeof IO7_RMASK / sizeof *IO7_RMASK);
  rmask_ready = true;
}
static inline uint32_t io_rmask32(const uint16_t *t, uint32_t end, uint32_t off) {
  if (__builtin_expect(!rmask_ready, 0)) rmask_init();
  return off < end ? t[off / 2] | (uint32_t)t[off / 2 + 1] << 16 : 0xFFFFFFFFu; /* off é múltiplo de 4 */
}
/* Os 16 canais do SPU: o controle (SOUNDxCNT) só tem os bits que existem; fonte, período, laço e tamanho são só de escrita. */
static uint32_t io7_rmask(uint32_t off) {
  uint32_t m = io_rmask32(rmask7, RMASK7_END, off);
  if (off >= 0x400 && off < 0x500) {
    uint32_t f = off & 0xF;
    m = f == 0 ? 0xFF7F837Fu : 0;
  }
  if (off == 0x500) m = 0x0000BF7Fu | (m & 0xFFFF0000u);
  return m;
}

static uint32_t io9_read(NDS *n, uint32_t a, int size) {
  uint32_t v = io9_r32(n, a & ~3u) & io_rmask32(rmask9, RMASK9_END, a & 0xFFFFFC);
  if (size != 4) { v >>= (a & 3) * 8; v = size == 2 ? v & 0xFFFF : v & 0xFF; }
  return v;
}

static void io9_write(NDS *n, uint32_t a, uint32_t v, int size) {
  int sh = (a & 3) * 8;
  if (g_wifilog) wifi_log_io_write(0, a & 0xFFFFFF, size); /* F0.5: escritas em VCOUNT */
  if (size == 4) { io9_w32(n, a & ~3u, v, 0xFFFFFFFF); return; }
  uint32_t m = size == 2 ? 0xFFFFu : 0xFFu;
  /* o registrador de comandos de geometria só aceita palavras inteiras; o resto aceita qualquer largura */
  io9_w32(n, a & ~3u, (v & m) << sh, m << sh);
}

/* ---------------- registradores do ARM7 ---------------- */

static uint32_t io7_r32(NDS *n, uint32_t a) {
  uint32_t off = a & 0xFFFFFF;
  switch (off) {
  case 0x004: return n->dispstat[1] | (n->line << 16);
  case 0xB0 ... 0xDF: {
    int ch = (off - 0xB0) / 12, f = (off - 0xB0) % 12;
    Dma *d = &n->dma[1][ch];
    return f == 0 ? d->sad : f == 4 ? d->dad : d->cnt;
  }
  case 0x100: case 0x104: case 0x108: case 0x10C: {
    int t = (off - 0x100) >> 2;
    return timer_read(n, 1, t) | (uint32_t)n->timer[1][t].cnt << 16;
  }
  case 0x130: return (~n->keys & 0x3FF) | (uint32_t)n->keycnt[1] << 16;
  case 0x134: {
    uint32_t ext = 0x7F;
    if (n->keys & KEY_X) ext &= ~1u;
    if (n->keys & KEY_Y) ext &= ~2u;
    if (n->pen) ext &= ~0x40u;
    return n->rcnt | ext << 16;
  }
  case 0x138: return rtc_read(n);
  case 0x308: return 0x1204; /* BIOSPROT: o valor que o boot direto deixa (a proteção em si não é emulada) */
  case 0x180: return ((n->ipcsync[0] >> 8) & 0xF) | (n->ipcsync[1] & 0x4F00);
  case 0x184: {
    uint16_t v = n->fifocnt[1] & 0x8404;
    v |= n->fifo[1].cnt == 0 ? 1 : 0;
    v |= n->fifo[1].cnt == 16 ? 2 : 0;
    v |= n->fifo[0].cnt == 0 ? 0x100 : 0;
    v |= n->fifo[0].cnt == 16 ? 0x200 : 0;
    v |= n->fifocnt[1] & 0x4000;
    return v;
  }
  case 0x1A0: return n->aux_spicnt | (uint32_t)n->aux_data << 16;
  case 0x1A4: return n->romctrl;
  case 0x1A8: return LD(&n->romcmd[0], 4);
  case 0x1AC: return LD(&n->romcmd[4], 4);
  case 0x1C0: return n->spicnt | (uint32_t)n->spidata << 16;
  case 0x204: return n->exmem;
  case 0x208: return n->ime[1];
  case 0x210: return n->ie[1];
  case 0x214: return n->iflag[1];
  case 0x240: return ((n->vramcnt[2] & 0x87) == 0x82 ? 1 : 0) | ((n->vramcnt[3] & 0x87) == 0x82 ? 2 : 0) | (uint32_t)n->wramcnt << 8;
  case 0x300: return n->postflg[1];
  case 0x304: return n->powcnt2;
  default: break;
  }
  if (off >= 0x400 && off < 0x520) return spu_read(n, off - 0x400, 4);
  if ((off & 0xF00000) == 0x100000) {
    if ((off & 0xFFFFF) == 0) return ipc_fifo_recv(n, 1);
    if ((off & 0xFFFFF) == 0x10) return cart_data_read(n);
  }
  return 0;
}

static void io7_w32(NDS *n, uint32_t a, uint32_t v, uint32_t mask) {
  uint32_t off = a & 0xFFFFFF;
  switch (off) {
  case 0x004:
    if (mask & 0xFFFF) n->dispstat[1] = (n->dispstat[1] & ~(mask & 0xFFB8)) | (v & mask & 0xFFB8);
    if ((mask & 0xFFFF0000u) == 0xFFFF0000u) vcount_write(n, 1, (v >> 16) & 0x1FF);
    return;
  case 0xB0 ... 0xDF: {
    int ch = (off - 0xB0) / 12, f = (off - 0xB0) % 12;
    Dma *d = &n->dma[1][ch];
    if (f == 0) d->sad = (d->sad & ~mask) | (v & mask & (ch == 0 ? 0x07FFFFFF : 0x0FFFFFFF));
    else if (f == 4) d->dad = (d->dad & ~mask) | (v & mask & (ch == 3 ? 0x0FFFFFFF : 0x07FFFFFF));
    else {
      d->cnt = (d->cnt & ~mask) | (v & mask);
      if (mask & 0xFF000000) dma_ctrl_write(n, 1, ch);
    }
    return;
  }
  case 0x100: case 0x104: case 0x108: case 0x10C: {
    int t = (off - 0x100) >> 2;
    if (mask & 0xFFFF) timer_write_reload(n, 1, t, (uint16_t)((n->timer[1][t].reload & ~mask) | (v & mask)));
    if (mask & 0xFFFF0000) timer_write_ctrl(n, 1, t, (uint16_t)((n->timer[1][t].cnt & ~(mask >> 16)) | ((v & mask) >> 16)));
    return;
  }
  case 0x130:
    if (mask & 0xFFFF0000) { uint16_t old = n->keycnt[1]; n->keycnt[1] = (n->keycnt[1] & ~(mask >> 16)) | ((v & mask) >> 16); keypad_irq_check(n, 1, old, n->keys); }
    return;
  case 0x134: if (mask & 0xFFFF) n->rcnt = (uint16_t)((n->rcnt & ~mask) | (v & mask)); return;
  case 0x138: if (mask & 0xFFFF) rtc_write(n, (uint16_t)((n->rtc_io & ~mask) | (v & mask))); return;
  case 0x180: if (mask & 0xFFFF) ipc_sync_write(n, 1, (uint16_t)((n->ipcsync[1] & ~mask) | (v & mask))); return;
  case 0x184: if (mask & 0xFFFF) ipc_fifocnt_write(n, 1, (uint16_t)(((n->fifocnt[1] & 0x8404) & ~mask) | (v & mask))); return;
  case 0x188: if (mask == 0xFFFFFFFF) ipc_fifo_send(n, 1, v); return;
  case 0x1A0:
    if (mask & 0xFFFF) auxspi_ctrl(n, (uint16_t)((n->aux_spicnt & ~mask) | (v & mask)));
    if (mask & 0xFF0000) auxspi_data(n, (uint8_t)(v >> 16));
    return;
  case 0x1A4: cart_romctrl_write(n, (n->romctrl & ~mask) | (v & mask)); return;
  case 0x1A8: case 0x1AC:
    for (int i = 0; i < 4; i++) if (mask & (0xFFu << (8 * i))) n->romcmd[(off - 0x1A8) + i] = (uint8_t)(v >> (8 * i));
    return;
  case 0x1C0:
    if (mask & 0xFFFF) {
      n->spicnt = (uint16_t)((n->spicnt & ~(mask & 0xCF03u)) | (v & mask & 0xCF03u));
    }
    if (mask & 0xFF0000) {
      int dev = (n->spicnt >> 8) & 3;
      bool hold = (n->spicnt & 0x800) != 0;
      if (!(n->spicnt & 0x8000)) return;
      if (n->bus_timing) { /* a transferência leva 8 bits à taxa escolhida (4 MHz, 2 MHz, 1 MHz ou 512 kHz); o bit 7 fica ligado enquanto ela dura */
        if (n->spicnt & 0x80) return;
        n->spi_pend = spi_write(n, (uint8_t)(v >> 16), dev, hold);
        n->spicnt |= 0x80;
        int64_t t = n->c7.time > n->now ? n->c7.time : n->now;
        n->ev[EV_SPI] = t + (128 << (n->spicnt & 3));
        return;
      }
      n->spidata = spi_write(n, (uint8_t)(v >> 16), dev, hold);
      if (n->spicnt & 0x4000) nds_raise_irq(n, 1, IRQ_SPI);
    }
    return;
  case 0x204: return; /* só o ARM9 manda aqui */
  case 0x208: n->ime[1] = (n->ime[1] & ~mask) | (v & mask & 1); irq_update(n); return;
  case 0x210: n->ie[1] = (n->ie[1] & ~mask) | (v & mask); irq_update(n); return;
  case 0x214: n->iflag[1] &= ~(v & mask); irq_update(n); return;
  case 0x300:
    if (mask & 0xFF) n->postflg[1] = (n->postflg[1] & 1) | (v & 1);
    if (mask & 0xFF00) { /* HALTCNT */
      unsigned m = (v >> 14) & 3;
      if (m == 2 || m == 3) nds_halt(n, 1);
    }
    return;
  case 0x304: { uint16_t velho = n->powcnt2; n->powcnt2 = (n->powcnt2 & ~(mask & 0xFFFF)) | (v & mask & 3); if ((velho ^ n->powcnt2) & 2) wifi_power_changed(n, velho); return; }
  default: break;
  }
  if (off >= 0x400 && off < 0x520) {
    /* os registradores de som são escritos por largura: repassa o dado como foi enviado */
    int sh = 0;
    uint32_t m = mask;
    while (m && !(m & 1)) { m >>= 1; sh++; }
    int size = m == 0xFFFFFFFF ? 4 : m == 0xFFFF ? 2 : 1;
    spu_write(n, off - 0x400 + sh / 8, (v & mask) >> sh, size);
    return;
  }
}

/* Wi-Fi (0x04800000-0x0480FFFF): cada acesso toca só os registradores de 16 bits que cobre, e só com a energia ligada no POWCNT2 */
static bool is_wifi(uint32_t a) { return (a & 0xFFFFFF) >= 0x800000; }

static uint32_t wifi_bus_read(NDS *n, uint32_t a, int size) {
  if (!(n->powcnt2 & 2)) return 0;
  if (size == 4) return wifi_read(n, a & ~3u) | (uint32_t)wifi_read(n, (a & ~3u) + 2) << 16;
  uint32_t v = wifi_read(n, a & ~1u);
  return size == 2 ? v : (v >> ((a & 1) * 8)) & 0xFF;
}

static void wifi_bus_write(NDS *n, uint32_t a, uint32_t v, int size) {
  if (!(n->powcnt2 & 2)) return;
  if (size == 4) { wifi_write(n, a & ~3u, (uint16_t)v); wifi_write(n, (a & ~3u) + 2, (uint16_t)(v >> 16)); return; }
  if (size == 2) { wifi_write(n, a & ~1u, (uint16_t)v); return; }
  /* escrita de 8 bits: o hardware só aceita 16 bits; junta com o que já está lá */
  uint32_t ra = a & 0x7FFE;
  uint16_t old = ra >= 0x4000 && ra < 0x6000 ? n->wifi.ram[(ra & 0x1FFE) >> 1] : ra < 0x1000 ? n->wifi.io[ra >> 1] : 0;
  wifi_write(n, a & ~1u, (a & 1) ? (uint16_t)((old & 0xFF) | v << 8) : (uint16_t)((old & 0xFF00) | (v & 0xFF)));
}

static uint32_t io7_read(NDS *n, uint32_t a, int size) {
  if (is_wifi(a)) return wifi_bus_read(n, a, size);
  uint32_t v = io7_r32(n, a & ~3u) & io7_rmask(a & 0xFFFFFC);
  if (size != 4) { v >>= (a & 3) * 8; v = size == 2 ? v & 0xFFFF : v & 0xFF; }
  return v;
}

static void io7_write(NDS *n, uint32_t a, uint32_t v, int size) {
  int sh = (a & 3) * 8;
  if (is_wifi(a)) { wifi_bus_write(n, a, v, size); return; }
  if (g_wifilog) wifi_log_io_write(1, a & 0xFFFFFF, size); /* F0.5: escritas em VCOUNT */
  if (size == 4) { io7_w32(n, a & ~3u, v, 0xFFFFFFFF); return; }
  uint32_t m = size == 2 ? 0xFFFFu : 0xFFu;
  io7_w32(n, a & ~3u, (v & m) << sh, m << sh);
}

/* ---------------- barramento do ARM9 (sem as memórias fortemente acopladas) ---------------- */

static uint8_t *wram9_ptr(NDS *n, uint32_t a) {
  switch (n->wramcnt) {
  case 0: return &n->wram[a & 0x7FFF];
  case 1: return &n->wram[0x4000 + (a & 0x3FFF)];
  case 2: return &n->wram[a & 0x3FFF];
  default: return NULL;
  }
}

#ifdef POKE_TRACE
/* Registro dos acessos ao slot 2 (só com -DPOKE_TRACE): POKE_S2_LOG=arquivo[|máximo]. Uma linha por acesso: CPU, tempo, pc, endereço, valor, largura, leitura ou escrita e os direitos do slot
 * (EXMEMCNT bit 7). Acessos seguidos da mesma CPU e instrução a endereços sequenciais saem um por linha de propósito: é o que mostra o padrão de leitura do jogo (F5.1 do plano). */
static void s2log(NDS *n, int cpu, uint32_t a, uint32_t v, int size, bool wr) {
  static FILE *fp; static int tried; static long left = 200000;
  if (!tried) {
    tried = 1; const char *e = getenv("POKE_S2_LOG"); char path[300] = ""; long mx = 0;
    if (e && *e) { if (sscanf(e, "%299[^|]|%ld", path, &mx) >= 1) { fp = fopen(path, "w"); if (mx > 0) left = mx; } }
  }
  if (!fp || left <= 0) return;
  left--;
  const Cpu *c = cpu ? &n->c7 : &n->c9;
  fprintf(fp, "%d t=%lld pc=%08X lr=%08X %c a=%08X v=%08X s=%d own=%c\n", cpu, (long long)c->time, c->pc, c->r[14], wr ? 'W' : 'R', a, v, size, (n->exmem & 0x80) ? '7' : '9');
  fflush(fp);
}
#define S2LOG(n, cpu, a, v, size, wr) s2log(n, cpu, a, v, size, wr)
#else
#define S2LOG(n, cpu, a, v, size, wr) ((void)0)
#endif

#ifdef POKE_TRACE
/* Vigia de LEITURA da memória principal (só com -DPOKE_TRACE): POKE_WATCHR="inicio:fim:max:arquivo" (inicio e fim em hex, comparados pelo endereço físico de 4 MiB). Uma linha por leitura de dados dos
 * dois núcleos (a busca de instruções não passa por aqui): serve para ver o que um programa que não é o jogo lê dos dados que o firmware deixa em 0x027FFxxx (F6, o filho do Poké Transfer). */
static void watch_r(NDS *n, int cpu, uint32_t a, uint32_t v, int size) {
  static FILE *fp; static int tried; static uint32_t lo, hi; static long left;
  if (!tried) { tried = 1; const char *e = getenv("POKE_WATCHR"); char path[300] = ""; unsigned long long l = 0, h = 0, mx = 0; if (e && sscanf(e, "%llx:%llx:%llu:%299s", &l, &h, &mx, path) == 4) { fp = fopen(path, "w"); lo = (uint32_t)l & 0x3FFFFF; hi = (uint32_t)h & 0x3FFFFF; left = (long)mx; } }
  uint32_t pa = a & 0x3FFFFF;
  if (!fp || left <= 0 || pa < lo || pa >= hi) return;
  left--;
  const Cpu *c = cpu ? &n->c7 : &n->c9;
  fprintf(fp, "%d t=%lld pc=%08X lr=%08X a=%08X v=%08X s=%d" "\n", cpu, (long long)c->time, c->pc, c->r[14], a, v, size); fflush(fp);
}
#define WATCH_R(n, cpu, a, v, size) watch_r(n, cpu, a, v, size)
#else
#define WATCH_R(n, cpu, a, v, size) ((void)0)
#endif

enum { BIOS9_LOGO = 0x20, BIOS9_LOGO_LEN = 156 }; /* onde a BIOS do ARM9 guarda o logotipo da Nintendo e o tamanho dele (GBATEK, cabeçalho de ROM: 0xC0, 156 bytes) */

static uint32_t mem9_read(NDS *n, uint32_t a, int size) {
  switch (a >> 24) {
  case 2: { uint32_t v = LD(&n->ram[a & 0x3FFFFF], size); WATCH_R(n, 0, a, v, size); return v; }
  case 3: { uint8_t *p = wram9_ptr(n, a); return p ? LD(p, size) : 0; }
  case 4: return io9_read(n, a, size);
  case 5: return LD(&n->pal[a & 0x7FF], size);
  case 6: return vram9_read(n, a, size);
  case 7: return LD(&n->oam[a & 0x7FF], size);
  case 8: case 9: case 0xA: if (n->s2.rom) { uint32_t v = slot2_read(&n->s2, a, size, !(n->exmem & 0x80)); S2LOG(n, 0, a, v, size, false); return v; }
    return (a >> 24) == 0xA ? 0xFF : size == 4 ? 0xFFFFFFFF : size == 2 ? 0xFFFF : 0xFF;
  case 0xFF:
    if (a >= 0xFFFF0000) {
      uint32_t o = a & 0x7FFF;
      /* O logotipo da Nintendo (156 bytes) fica na BIOS do ARM9, em 0xFFFF0020. O NitroSDK o copia dali (CTRDG_Init) e o ARM7 confere o logotipo do cartucho de GBA contra essa cópia: sem ele o SDK diz
       * "não é cartucho de GBA" e o Pal Park nem aparece (descoberto com o Platinum e o Emerald, 29/11/2026). Nossa BIOS simulada tem a rotina de IRQ em 0x18..0x3B, em cima dessa faixa, então só a LEITURA DE
       * DADOS devolve o logotipo (a busca de instrução, por outro caminho, segue vendo a rotina). A imagem é a do cabeçalho do próprio jogo (0xC0), igual à da BIOS de verdade nos jogos comerciais: não
       * há cópia da imagem da Nintendo no código do motor. */
      if (o >= BIOS9_LOGO && o + (uint32_t)size <= BIOS9_LOGO + BIOS9_LOGO_LEN) return LD(&n->rom_hdr[0xC0 + (o - BIOS9_LOGO)], size);
      return LD(&n->bios9[o], size);
    }
    return 0;
  default: return 0;
  }
}

#ifdef POKE_TRACE
/* Vigia de escrita na memória principal (só com -DPOKE_TRACE): POKE_WATCH="inicio:fim:max:tempo:arquivo" (inicio e fim em hex; tempo = ciclo do ARM9 inicial). Registra o núcleo, pc, lr, endereço e valor de cada escrita. */
static FILE *wt_fp; static int wt_tried; static uint32_t wt_lo, wt_hi; static long wt_left; static int64_t wt_from;
static void watch_w(NDS *n, int cpu, uint32_t a, uint32_t v, int size) {
  if (!wt_tried) {
    wt_tried = 1; const char *e = getenv("POKE_WATCH");
    if (e && *e) { char path[300] = ""; unsigned long long lo = 0, hi = 0, mx = 1000, tf = 0; if (sscanf(e, "%llx:%llx:%llu:%llu:%299s", &lo, &hi, &mx, &tf, path) == 5) { wt_fp = fopen(path, "w"); wt_lo = (uint32_t)lo; wt_hi = (uint32_t)hi; wt_left = (long)mx; wt_from = (int64_t)tf; } }
  }
  uint32_t pa = a & 0x3FFFFF;                       /* a RAM principal se espelha de 4 em 4 MB: compara o endereço físico */
  if (!wt_fp || wt_left <= 0 || pa < (wt_lo & 0x3FFFFF) || pa >= (wt_hi & 0x3FFFFF)) return;
  const Cpu *c = cpu ? &n->c7 : &n->c9;
  if (c->time < wt_from) return;
  wt_left--;
  fprintf(wt_fp, "%d t=%lld pc=%08X lr=%08X a=%08X v=%08X s=%d" "\n", cpu, (long long)c->time, c->pc, c->r[14], a, v, size);
  fflush(wt_fp);
}
#define WATCH_W(n, cpu, a, v, size) watch_w(n, cpu, a, v, size)
static void watch_w7(NDS *n, uint32_t a, uint32_t v, int size) {
  const char *e = getenv("POKE_WATCH7"); static FILE *fp; static int tried; static uint32_t lo, hi; static long left;
  if (!tried) { tried = 1; char path[300] = ""; unsigned long long l = 0, h = 0, mx = 0; if (e && sscanf(e, "%llx:%llx:%llu:%299s", &l, &h, &mx, path) == 4) { fp = fopen(path, "w"); lo = (uint32_t)l; hi = (uint32_t)h; left = (long)mx; } }
  if (!fp || left <= 0 || a < lo || a >= hi) return;
  left--; fprintf(fp, "t=%lld pc=%08X lr=%08X a=%08X v=%08X s=%d" "\n", (long long)n->c7.time, n->c7.pc, n->c7.r[14], a, v, size); fflush(fp);
}
#define WATCH_W7(n, a, v, size) watch_w7(n, a, v, size)
static void watch_io9(NDS *n, uint32_t a, uint32_t v, int size) {
  const char *e = getenv("POKE_WATCHIO"); static FILE *fp; static int tried; static uint32_t lo, hi; static long left; static int64_t from;
  if (!tried) { tried = 1; char path[300] = ""; unsigned long long l = 0, h = 0, mx = 0, tf = 0; if (e && sscanf(e, "%llx:%llx:%llu:%llu:%299s", &l, &h, &mx, &tf, path) == 5) { fp = fopen(path, "w"); lo = (uint32_t)l; hi = (uint32_t)h; left = (long)mx; from = (int64_t)tf; } }
  if (!fp || left <= 0 || a < lo || a >= hi || n->c9.time < from) return;
  left--; fprintf(fp, "t=%lld pc=%08X lr=%08X a=%08X v=%08X s=%d" "\n", (long long)n->c9.time, n->c9.pc, n->c9.r[14], a, v, size); fflush(fp);
}
#define WATCH_IO9(n, a, v, size) watch_io9(n, a, v, size)
/* Experimento (só com -DPOKE_TRACE): POKE_FORCE7="endereço_hex:de:para" troca por `para` o valor `de` de toda escrita de 32 bits do ARM7 nesse endereço da RAM principal (comparado pelo endereço físico). */
static uint32_t force7(uint32_t a, uint32_t v, int size) {
  static int tried, on; static uint32_t fa, fde, fpara;
  if (!tried) { tried = 1; const char *e = getenv("POKE_FORCE7"); unsigned long long x = 0, y = 0, z = 0; if (e && sscanf(e, "%llx:%llu:%llu", &x, &y, &z) == 3) { fa = (uint32_t)x & 0x3FFFFF; fde = (uint32_t)y; fpara = (uint32_t)z; on = 1; } }
  if (on && size == 4 && (a & 0x3FFFFF) == fa && v == fde) return fpara;
  return v;
}
#define FORCE7(a, v, size) force7(a, v, size)
#else
#define FORCE7(a, v, size) (v)
#define WATCH_W(n, cpu, a, v, size) ((void)0)
#define WATCH_W7(n, a, v, size) ((void)0)
#define WATCH_IO9(n, a, v, size) ((void)0)
#endif

static void mem9_write(NDS *n, uint32_t a, uint32_t v, int size) {
  switch (a >> 24) {
  case 2: WATCH_W(n, 0, a, v, size); ST(&n->ram[a & 0x3FFFFF], v, size); break;
  case 3: { uint8_t *p = wram9_ptr(n, a); if (p) ST(p, v, size); break; }
  case 4: WATCH_IO9(n, a, v, size); io9_write(n, a, v, size); break;
  case 5: if (size > 1) ST(&n->pal[a & 0x7FF], v, size); break;
  case 6: vram9_write(n, a, v, size); break;
  case 7: if (size > 1) ST(&n->oam[a & 0x7FF], v, size); break;
  case 8: case 9: case 0xA: if (n->s2.rom) { S2LOG(n, 0, a, v, size, true); slot2_write(&n->s2, a, v, size, !(n->exmem & 0x80)); } break; /* slot 2: só a Flash do cartucho grava */
  default: break;
  }
}

uint32_t bus9_rd32(NDS *n, uint32_t a) {
  a &= ~3u;
  Cpu *c = &n->c9;
  if (a - c->dtcm_base < c->dtcm_rsize) return LD(&n->dtcm[(a - c->dtcm_base) & 0x3FFC], 4);
  if (a < c->itcm_rsize) return LD(&n->itcm[a & 0x7FFC], 4);
  return mem9_read(n, a, 4);
}
uint32_t bus9_rd16(NDS *n, uint32_t a) {
  a &= ~1u;
  Cpu *c = &n->c9;
  if (a - c->dtcm_base < c->dtcm_rsize) return LD(&n->dtcm[(a - c->dtcm_base) & 0x3FFE], 2);
  if (a < c->itcm_rsize) return LD(&n->itcm[a & 0x7FFE], 2);
  return mem9_read(n, a, 2);
}
uint32_t bus9_rd8(NDS *n, uint32_t a) {
  Cpu *c = &n->c9;
  if (a - c->dtcm_base < c->dtcm_rsize) return n->dtcm[(a - c->dtcm_base) & 0x3FFF];
  if (a < c->itcm_rsize) return n->itcm[a & 0x7FFF];
  return mem9_read(n, a, 1);
}
void bus9_wr32(NDS *n, uint32_t a, uint32_t v) {
  a &= ~3u;
  Cpu *c = &n->c9;
  if (a - c->dtcm_base < c->dtcm_size) { ST(&n->dtcm[(a - c->dtcm_base) & 0x3FFC], v, 4); return; }
  if (a < c->itcm_size) { ST(&n->itcm[a & 0x7FFC], v, 4); return; }
  mem9_write(n, a, v, 4);
}
void bus9_wr16(NDS *n, uint32_t a, uint32_t v) {
  a &= ~1u;
  Cpu *c = &n->c9;
  if (a - c->dtcm_base < c->dtcm_size) { ST(&n->dtcm[(a - c->dtcm_base) & 0x3FFE], v, 2); return; }
  if (a < c->itcm_size) { ST(&n->itcm[a & 0x7FFE], v, 2); return; }
  mem9_write(n, a, v, 2);
}
void bus9_wr8(NDS *n, uint32_t a, uint32_t v) {
  Cpu *c = &n->c9;
  if (a - c->dtcm_base < c->dtcm_size) { n->dtcm[(a - c->dtcm_base) & 0x3FFF] = (uint8_t)v; return; }
  if (a < c->itcm_size) { n->itcm[a & 0x7FFF] = (uint8_t)v; return; }
  mem9_write(n, a, v, 1);
}

/* ---------------- barramento do ARM7 ---------------- */

static uint8_t *wram7_ptr(NDS *n, uint32_t a) {
  if (a & 0x00800000) return &n->wram7[a & 0xFFFF];
  switch (n->wramcnt) {
  case 0: return &n->wram7[a & 0xFFFF];
  case 1: return &n->wram[a & 0x3FFF];
  case 2: return &n->wram[0x4000 + (a & 0x3FFF)];
  default: return &n->wram[a & 0x7FFF];
  }
}

static uint32_t mem7_read(NDS *n, uint32_t a, int size) {
  switch (a >> 24) {
  case 0: return a < 0x4000 ? LD(&n->bios7[a], size) : 0;
  case 2: { uint32_t v = LD(&n->ram[a & 0x3FFFFF], size); WATCH_R(n, 1, a, v, size); return v; }
  case 3: return LD(wram7_ptr(n, a), size);
  case 4: return io7_read(n, a, size);
  case 6: { uint8_t *p = page_ptr(n->pg_arm7, a & 0x3FFFF); return p ? LD(p, size) : 0; }
  case 8: case 9: case 0xA: if (n->s2.rom) { uint32_t v = slot2_read(&n->s2, a, size, (n->exmem & 0x80) != 0); S2LOG(n, 1, a, v, size, false); return v; }
    return (a >> 24) == 0xA ? 0xFF : size == 4 ? 0xFFFFFFFF : size == 2 ? 0xFFFF : 0xFF;
  default: return 0;
  }
}

static void mem7_write(NDS *n, uint32_t a, uint32_t v, int size) {
  switch (a >> 24) {
  case 2: v = FORCE7(a, v, size); WATCH_W(n, 1, a, v, size); ST(&n->ram[a & 0x3FFFFF], v, size); break;
  case 3: WATCH_W7(n, a, v, size); ST(wram7_ptr(n, a), v, size); break;
  case 4: io7_write(n, a, v, size); break;
  case 6: { uint8_t *p = page_ptr(n->pg_arm7, a & 0x3FFFF); if (p) ST(p, v, size); break; }
  case 8: case 9: case 0xA: if (n->s2.rom) { S2LOG(n, 1, a, v, size, true); slot2_write(&n->s2, a, v, size, (n->exmem & 0x80) != 0); } break;
  default: break;
  }
}

uint32_t bus7_rd32(NDS *n, uint32_t a) { return mem7_read(n, a & ~3u, 4); }
uint32_t bus7_rd16(NDS *n, uint32_t a) { return mem7_read(n, a & ~1u, 2); }
uint32_t bus7_rd8(NDS *n, uint32_t a) { return mem7_read(n, a, 1); }
void bus7_wr32(NDS *n, uint32_t a, uint32_t v) { mem7_write(n, a & ~3u, v, 4); }
void bus7_wr16(NDS *n, uint32_t a, uint32_t v) { mem7_write(n, a & ~1u, v, 2); }
void bus7_wr8(NDS *n, uint32_t a, uint32_t v) { mem7_write(n, a, v, 1); }

/* acesso de DMA: passa pelo barramento, mas não enxerga as memórias fortemente acopladas */
uint32_t dma_rd(NDS *n, int cpu, uint32_t a, int size) {
  a &= ~(uint32_t)(size - 1);
  return cpu == 0 ? mem9_read(n, a, size) : mem7_read(n, a, size);
}
void dma_wr(NDS *n, int cpu, uint32_t a, uint32_t v, int size) {
  a &= ~(uint32_t)(size - 1);
  if (cpu == 0) mem9_write(n, a, v, size); else mem7_write(n, a, v, size);
}

/* ---------------- busca de instruções ---------------- */

uint32_t nds_fetch32(Cpu *c, uint32_t a) {
  NDS *n = c->nds;
  a &= ~3u;
  if (c->is9) {
    if (a < c->itcm_rsize) return LD(&n->itcm[a & 0x7FFC], 4);
    switch (a >> 24) {
    case 2: return LD(&n->ram[a & 0x3FFFFC], 4);
    case 0xFF: if (a >= 0xFFFF0000) return LD(&n->bios9[a & 0x7FFC], 4); break;
    default: break;
    }
    return mem9_read(n, a, 4);
  }
  switch (a >> 24) {
  case 0: if (a < 0x4000) return LD(&n->bios7[a], 4); return 0;
  case 2: return LD(&n->ram[a & 0x3FFFFC], 4);
  default: return mem7_read(n, a, 4);
  }
}

uint32_t nds_fetch16(Cpu *c, uint32_t a) {
  NDS *n = c->nds;
  a &= ~1u;
  if (c->is9) {
    if (a < c->itcm_rsize) return LD(&n->itcm[a & 0x7FFE], 2);
    switch (a >> 24) {
    case 2: return LD(&n->ram[a & 0x3FFFFE], 2);
    case 0xFF: if (a >= 0xFFFF0000) return LD(&n->bios9[a & 0x7FFE], 2); break;
    default: break;
    }
    return mem9_read(n, a, 2);
  }
  switch (a >> 24) {
  case 0: if (a < 0x4000) return LD(&n->bios7[a], 2); return 0;
  case 2: return LD(&n->ram[a & 0x3FFFFE], 2);
  default: return mem7_read(n, a, 2);
  }
}
