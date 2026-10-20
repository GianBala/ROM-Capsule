#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "gba.h"

#define PI 3.14159265358979323846

/* BIOS por software: não há BIOS real, então as chamadas SWI são tratadas aqui e o código de interrupção
 * (vetor 0x18) é um trecho de ARM escrito à mão na memória do BIOS, igual ao do aparelho. */

void bios_init(GBA *g) {
  static const uint32_t irq[] = {
      0xE92D500F, /* stmfd sp!, {r0-r3, r12, lr} */
      0xE3A00301, /* mov   r0, #0x04000000        */
      0xE28FE000, /* add   lr, pc, #0             */
      0xE510F004, /* ldr   pc, [r0, #-4]  (o programa registra o tratador em 0x03007FFC) */
      0xE8BD500F, /* ldmfd sp!, {r0-r3, r12, lr}  */
      0xE25EF004, /* subs  pc, lr, #4             */
  };
  memset(g->bios, 0, sizeof g->bios);
  uint32_t w[2] = {0xE1B0F00E, 0xEA000042}; /* 0x08: movs pc, lr    0x18: b 0x128 */
  memcpy(g->bios + 0x08, &w[0], 4);
  memcpy(g->bios + 0x18, &w[1], 4);
  memcpy(g->bios + 0x128, irq, sizeof irq);
  uint32_t tail = 0xE55EC002; /* 0x144: ldrb r12, [lr, #-2], parte do tratador de SWI; é o que o BIOS "lê" logo depois de uma interrupção */
  memcpy(g->bios + 0x144, &tail, 4);
  g->bios_open = 0xE129F000; /* o que o BIOS buscou por último ao entregar o controle ao jogo */
}

static inline uint32_t rd8(GBA *g, uint32_t a) { return bus_read8(g, a); }
static inline uint32_t rd16(GBA *g, uint32_t a) { return bus_read16(g, a); }
static inline uint32_t rd32(GBA *g, uint32_t a) { return bus_read32(g, a); }

static void div_result(GBA *g, int32_t num, int32_t den) {
  if (den == 0) { g->r[0] = num < 0 ? (uint32_t)-1 : 1; g->r[1] = num; g->r[3] = 1; return; }
  if (num == INT32_MIN && den == -1) { g->r[0] = 0x80000000; g->r[1] = 0; g->r[3] = 0x80000000; return; }
  int32_t q = num / den, r = num % den;
  g->r[0] = q; g->r[1] = r; g->r[3] = q < 0 ? -q : q;
}

static int32_t arctan_poly(int32_t i) {
  int32_t a = -((i * i) >> 14);
  int32_t b = ((0xA9 * a) >> 14) + 0x390;
  b = ((b * a) >> 14) + 0x91C;
  b = ((b * a) >> 14) + 0xFB6;
  b = ((b * a) >> 14) + 0x16AA;
  b = ((b * a) >> 14) + 0x2081;
  b = ((b * a) >> 14) + 0x3651;
  b = ((b * a) >> 14) + 0xA2F9;
  return (i * b) >> 16;
}

static void cpu_set(GBA *g) {
  uint32_t src = g->r[0], dst = g->r[1], ctl = g->r[2];
  uint32_t n = ctl & 0x1FFFFF;
  bool fill = ctl & (1u << 24), word = ctl & (1u << 26);
  if (word) {
    src &= ~3u; dst &= ~3u;
    uint32_t v = rd32(g, src);
    for (uint32_t i = 0; i < n; i++) { bus_write32(g, dst + 4 * i, fill ? v : rd32(g, src + 4 * i)); }
  } else {
    src &= ~1u; dst &= ~1u;
    uint32_t v = rd16(g, src);
    for (uint32_t i = 0; i < n; i++) { bus_write16(g, dst + 2 * i, fill ? v : rd16(g, src + 2 * i)); }
  }
  g->extra_cycles += 2 * (int)n;
}

static void cpu_fast_set(GBA *g) {
  uint32_t src = g->r[0] & ~3u, dst = g->r[1] & ~3u, ctl = g->r[2];
  uint32_t n = ((ctl & 0x1FFFFF) + 7) & ~7u;
  bool fill = ctl & (1u << 24);
  uint32_t v = rd32(g, src);
  for (uint32_t i = 0; i < n; i++) bus_write32(g, dst + 4 * i, fill ? v : rd32(g, src + 4 * i));
  g->extra_cycles += (int)n;
}

static void write_out(GBA *g, uint32_t dst, const uint8_t *out, uint32_t n, bool vram) {
  if (vram) {
    for (uint32_t i = 0; i < n; i += 2) bus_write16(g, dst + i, out[i] | (i + 1 < n ? out[i + 1] << 8 : 0));
  } else {
    for (uint32_t i = 0; i < n; i++) bus_write8(g, dst + i, out[i]);
  }
  g->extra_cycles += (int)n;
}

static void lz77(GBA *g, bool vram) {
  uint32_t src = g->r[0], dst = g->r[1], size = rd32(g, src) >> 8;
  src += 4;
  uint8_t *out = calloc(size + 4, 1);
  uint32_t n = 0;
  while (n < size) {
    uint32_t flags = rd8(g, src++);
    for (int i = 7; i >= 0 && n < size; i--) {
      if (flags & (1u << i)) {
        uint32_t b0 = rd8(g, src++), b1 = rd8(g, src++);
        uint32_t len = (b0 >> 4) + 3, disp = (((b0 & 15) << 8) | b1) + 1;
        for (uint32_t k = 0; k < len && n < size; k++, n++) out[n] = n >= disp ? out[n - disp] : 0;
      } else {
        out[n++] = rd8(g, src++);
      }
    }
  }
  write_out(g, dst, out, size, vram);
  g->r[0] = src; g->r[1] = dst + size; g->r[3] = 0;
  free(out);
}

static void rl_uncomp(GBA *g, bool vram) {
  uint32_t src = g->r[0], dst = g->r[1], size = rd32(g, src) >> 8;
  src += 4;
  uint8_t *out = calloc(size + 4, 1);
  uint32_t n = 0;
  while (n < size) {
    uint32_t flag = rd8(g, src++), len = flag & 0x7F;
    if (flag & 0x80) { len += 3; uint8_t v = rd8(g, src++); for (uint32_t k = 0; k < len && n < size; k++) out[n++] = v; }
    else { len += 1; for (uint32_t k = 0; k < len && n < size; k++) out[n++] = rd8(g, src++); }
  }
  write_out(g, dst, out, size, vram);
  free(out);
}

static void huff_uncomp(GBA *g) {
  uint32_t src = g->r[0], dst = g->r[1], hdr = rd32(g, src), size = hdr >> 8;
  int bits = hdr & 0xF;
  uint32_t tree = src + 4, tsize = rd8(g, tree), data = src + 4 + (tsize + 1) * 2;
  uint8_t *out = calloc(size + 4, 1);
  uint32_t n = 0, node = tree + 1, word = 0;
  int nbit = 0, cur = 0, curbits = 0;
  while (n < size) {
    if (!nbit) { word = rd32(g, data); data += 4; nbit = 32; }
    int bit = (word >> 31) & 1;
    word <<= 1; nbit--;
    uint32_t nv = rd8(g, node), next = (node & ~1u) + (nv & 0x3F) * 2 + 2 + bit;
    bool leaf = bit ? (nv & 0x40) : (nv & 0x80);
    if (!leaf) { node = next; continue; }
    uint32_t v = rd8(g, next);
    node = tree + 1;
    cur |= (int)(v << curbits);
    curbits += bits;
    if (curbits >= 8) { out[n++] = cur & 0xFF; cur >>= 8; curbits -= 8; }
  }
  write_out(g, dst, out, size, false);
  free(out);
}

static void bit_unpack(GBA *g) {
  uint32_t src = g->r[0], dst = g->r[1], info = g->r[2];
  uint32_t len = rd16(g, info), sw = rd8(g, info + 2), dw = rd8(g, info + 3), off = rd32(g, info + 4);
  bool zero = off & 0x80000000;
  off &= 0x7FFFFFFF;
  uint32_t acc = 0; int accbits = 0;
  for (uint32_t i = 0; i < len; i++) {
    uint32_t b = rd8(g, src + i);
    for (uint32_t s = 0; s < 8; s += sw) {
      uint32_t v = (b >> s) & ((1u << sw) - 1);
      if (v || zero) v += off;
      acc |= v << accbits;
      accbits += dw;
      if (accbits >= 32) { bus_write32(g, dst, acc); dst += 4; acc = 0; accbits = 0; }
    }
  }
}

static void diff_unfilter(GBA *g, bool half, bool vram) {
  uint32_t src = g->r[0], dst = g->r[1], size = rd32(g, src) >> 8;
  src += 4;
  uint8_t *out = calloc(size + 4, 1);
  if (!half) { uint8_t v = 0; for (uint32_t i = 0; i < size; i++) { v += rd8(g, src + i); out[i] = v; } }
  else { uint16_t v = 0; for (uint32_t i = 0; i + 1 < size; i += 2) { v += rd16(g, src + i); out[i] = v; out[i + 1] = v >> 8; } }
  write_out(g, dst, out, size, vram || half);
  free(out);
}

static void affine_set(GBA *g, bool bg) {
  uint32_t src = g->r[0], dst = g->r[1], n = g->r[2];
  for (uint32_t i = 0; i < n; i++) {
    int32_t ox = 0, oy = 0; int16_t cx = 0, cy = 0, sx, sy; uint16_t th;
    if (bg) {
      ox = rd32(g, src); oy = rd32(g, src + 4); cx = rd16(g, src + 8); cy = rd16(g, src + 10);
      sx = rd16(g, src + 12); sy = rd16(g, src + 14); th = rd16(g, src + 16); src += 20;
    } else {
      sx = rd16(g, src); sy = rd16(g, src + 2); th = rd16(g, src + 4); src += 8;
    }
    double a = (th >> 8) / 128.0 * PI, c = cos(a), s = sin(a);
    int16_t pa = (int16_t)lrint(c * sx), pb = (int16_t)lrint(-s * sx), pc = (int16_t)lrint(s * sy), pd = (int16_t)lrint(c * sy);
    if (bg) {
      bus_write16(g, dst, pa); bus_write16(g, dst + 2, pb); bus_write16(g, dst + 4, pc); bus_write16(g, dst + 6, pd);
      bus_write32(g, dst + 8, ox - pa * cx - pb * cy);
      bus_write32(g, dst + 12, oy - pc * cx - pd * cy);
      dst += 16;
    } else {
      uint32_t step = g->r[3];
      bus_write16(g, dst, pa); bus_write16(g, dst + step, pb); bus_write16(g, dst + 2 * step, pc); bus_write16(g, dst + 3 * step, pd);
      dst += 4 * step;
    }
  }
}

static void ram_reset(GBA *g) {
  uint32_t f = g->r[0];
  if (f & 1) memset(g->ewram, 0, sizeof g->ewram);
  if (f & 2) memset(g->iwram, 0, sizeof g->iwram - 0x200);
  if (f & 4) memset(g->pal, 0, sizeof g->pal);
  if (f & 8) memset(g->vram, 0, sizeof g->vram);
  if (f & 16) memset(g->oam, 0, sizeof g->oam);
  if (f & 0x80) { memset(g->io, 0, 0x60); g->io[0] = 0x80; g->io[0x21] = g->io[0x27] = g->io[0x31] = g->io[0x37] = 0x01; } /* registradores de vídeo: tela em branco forçado; matrizes de BG2 e BG3 em identidade (PA = PD = 0x100) */
  if (f & 0x40) { memset(&g->io[0x60], 0, 0x48); g->io[0x88] = 0x00; g->io[0x89] = 0x02; }
}

/* true = a instrução termina normalmente; false = repetir (esperando uma interrupção) */
bool bios_swi(GBA *g, int num) {
  g->extra_cycles += 40;
  g->bios_open = 0xE3A02004; /* última instrução buscada pelo BIOS depois de uma chamada SWI */
  switch (num) {
  case 0x00: { /* SoftReset */
    cpu_reset(g);
    memset(g->iwram + 0x7E00, 0, 0x200);
    g->pc = g->iwram[0x7FFA] ? 0x02000000 : 0x08000000;
    g->branched = true;
    return true;
  }
  case 0x01: ram_reset(g); return true;
  case 0x02: case 0x03: g->halted = true; return true;
  case 0x04: case 0x05: { /* IntrWait e VBlankIntrWait */
    uint32_t mask = num == 5 ? 1 : g->r[1], discard = num == 5 ? 1 : g->r[0];
    uint32_t flags = g->iwram[0x7FF8] | g->iwram[0x7FF9] << 8;
    if (!g->intrwait) { /* primeira chamada: descarta flags antigas se pedido e liga as interrupções */
      g->intrwait = true;
      if (discard) { flags &= ~mask; g->iwram[0x7FF8] = flags; g->iwram[0x7FF9] = flags >> 8; }
      g->io[0x208] = 1;
    }
    if (flags & mask) { /* a interrupção esperada já chegou */
      flags &= ~mask;
      g->iwram[0x7FF8] = flags; g->iwram[0x7FF9] = flags >> 8;
      g->intrwait = false;
      return true;
    }
    g->halted = true;
    return false;
  }
  case 0x06: div_result(g, (int32_t)g->r[0], (int32_t)g->r[1]); return true;
  case 0x07: div_result(g, (int32_t)g->r[1], (int32_t)g->r[0]); return true;
  case 0x08: { uint32_t v = g->r[0], r = (uint32_t)sqrt((double)v); while ((uint64_t)r * r > v) r--; while ((uint64_t)(r + 1) * (r + 1) <= v) r++; g->r[0] = r; return true; }
  case 0x09: g->r[0] = (uint32_t)arctan_poly((int32_t)g->r[0]); return true;
  case 0x0A: {
    double a = atan2((double)(int32_t)g->r[1], (double)(int32_t)g->r[0]);
    if (a < 0) a += 2 * PI;
    g->r[0] = (uint32_t)lrint(a / (2 * PI) * 65536.0) & 0xFFFF;
    return true;
  }
  case 0x0B: cpu_set(g); return true;
  case 0x0C: cpu_fast_set(g); return true;
  case 0x0D: g->r[0] = 0xBAAE187F; return true;
  case 0x0E: affine_set(g, true); return true;
  case 0x0F: affine_set(g, false); return true;
  case 0x10: bit_unpack(g); return true;
  case 0x11: lz77(g, false); return true;
  case 0x12: lz77(g, true); return true;
  case 0x13: huff_uncomp(g); return true;
  case 0x14: rl_uncomp(g, false); return true;
  case 0x15: rl_uncomp(g, true); return true;
  case 0x16: diff_unfilter(g, false, false); return true;
  case 0x17: diff_unfilter(g, false, true); return true;
  case 0x18: diff_unfilter(g, true, true); return true;
  case 0x1F: { /* MidiKey2Freq */
    float freq = (float)rd32(g, g->r[0] + 4);
    g->r[0] = (uint32_t)(freq / powf(2.0f, (180.0f - (float)(int32_t)g->r[1] - (float)(int32_t)g->r[2] / 256.0f) / 12.0f));
    return true;
  }
  default: return true; /* funções de som do BIOS e outras: os jogos usam a própria biblioteca */
  }
}
