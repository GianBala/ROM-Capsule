/* HDMA/GDMA do Color com parâmetros aleatórios: o programa roda de verdade (LDH (n),A), mesma semente, mesmo estado. */
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static uint32_t hg_s;
static uint32_t hg_rnd(void) { hg_s ^= hg_s << 13; hg_s ^= hg_s >> 17; hg_s ^= hg_s << 5; return hg_s; }
static uint32_t hg_pick(uint32_t n) { return hg_rnd() % n; }
typedef struct { uint8_t prog[64]; int nprog; uint8_t lcdc; uint8_t ly_wait; int speed2; uint8_t wram[0x200]; int hblank; int blocks; uint16_t src, dst; int bank; int wait_steps; } HdCase;
static void hg_make(HdCase *c, uint32_t seed) {
  hg_s = seed * 2654435761u ^ 0x9E3779B9u; if (!hg_s) hg_s = 1; for (int i = 0; i < 6; i++) hg_rnd();
  memset(c, 0, sizeof *c);
  c->hblank = hg_pick(2); c->blocks = 1 + hg_pick(hg_pick(3) ? 6 : 24);
  static const uint16_t srcs[] = {0xC000, 0xC100, 0xD000, 0x0100, 0x4000, 0x1000, 0xA000};
  c->src = srcs[hg_pick(7)] + 16 * hg_pick(8);
  c->dst = 0x8000 + 16 * hg_pick(0x80);
  c->bank = hg_pick(2);
  c->lcdc = hg_pick(3) ? 0x91 : 0x00;     /* LCD ligado (fundo e janela por padrão) ou desligado */
  c->ly_wait = hg_pick(160);
  c->speed2 = 0;
  for (int i = 0; i < 0x200; i++) c->wram[i] = (uint8_t)hg_rnd();
  int p = 0;
  #define LD_A(v) do { c->prog[p++] = 0x3E; c->prog[p++] = (v); } while (0)
  #define LDH_N(n) do { c->prog[p++] = 0xE0; c->prog[p++] = (n); } while (0)
  LD_A(c->bank); LDH_N(0x4F);
  LD_A(c->src >> 8); LDH_N(0x51); LD_A(c->src & 0xF0); LDH_N(0x52);
  LD_A((c->dst >> 8) & 0x1F); LDH_N(0x53); LD_A(c->dst & 0xF0); LDH_N(0x54);
  LD_A((c->hblank ? 0x80 : 0x00) | (c->blocks - 1)); LDH_N(0x55);
  for (int i = 0; i < 20; i++) c->prog[p++] = 0x00;
  c->nprog = p;
  c->wait_steps = 20 + c->blocks * 12 + (c->hblank ? 800 : 0);
}
