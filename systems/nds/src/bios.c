#include <math.h>
#include <string.h>

#include "nds.h"
#include "timing.h"

/* BIOS simulado (HLE): as chamadas SWI são feitas em C; só os vetores de exceção existem como código ARM. */

/* com a temporização ligada, cada acesso do corpo de uma chamada soma a diferença da sua região (timing.h); RAW8 e RAW16 não somam (quem usa soma à mão o que o BIOS do melonDS faz de outro jeito) */
static inline uint32_t RAW8(Cpu *c, uint32_t a) { return c->is9 ? bus9_rd8(c->nds, a) : bus7_rd8(c->nds, a); }
static inline void RAW_WR16(Cpu *c, uint32_t a, uint32_t v) { if (c->is9) bus9_wr16(c->nds, a, v); else bus7_wr16(c->nds, a, v); }
static inline uint32_t RD8(Cpu *c, uint32_t a) { if (c->tmode) bios_acc(c, a, 1, false); return RAW8(c, a); }
static inline uint32_t RD16(Cpu *c, uint32_t a) { if (c->tmode) bios_acc(c, a, 2, false); return c->is9 ? bus9_rd16(c->nds, a) : bus7_rd16(c->nds, a); }
static inline uint32_t RD32(Cpu *c, uint32_t a) { if (c->tmode) bios_acc(c, a, 4, false); return c->is9 ? bus9_rd32(c->nds, a) : bus7_rd32(c->nds, a); }
static inline void WR8(Cpu *c, uint32_t a, uint32_t v) { if (c->tmode) bios_acc(c, a, 1, true); if (c->is9) bus9_wr8(c->nds, a, v); else bus7_wr8(c->nds, a, v); }
static inline void WR16(Cpu *c, uint32_t a, uint32_t v) { if (c->tmode) bios_acc(c, a, 2, true); if (c->is9) bus9_wr16(c->nds, a, v); else bus7_wr16(c->nds, a, v); }
static inline void WR32(Cpu *c, uint32_t a, uint32_t v) { if (c->tmode) bios_acc(c, a, 4, true); if (c->is9) bus9_wr32(c->nds, a, v); else bus7_wr32(c->nds, a, v); }

static void put32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }

void bios_init(NDS *n) {
  memset(n->bios9, 0, sizeof n->bios9);
  memset(n->bios7, 0, sizeof n->bios7);
  /* vetores: reset/undefined/swi/prefetch/data abort/reservado ficam num laço infinito; IRQ salta pelo ponteiro do jogo */
  for (int i = 0; i < 8; i++) { put32(n->bios9 + 4 * i, 0xEAFFFFFE); put32(n->bios7 + 4 * i, 0xEAFFFFFE); }
  static const uint32_t irq9[] = {
      0xE92D500F, /* STMFD SP!,{R0-R3,R12,LR} */
      0xEE190F11, /* MRC p15,0,R0,c9,c1,0 (base da DTCM) */
      0xE1A00620, /* MOV R0,R0,LSR #12 */
      0xE1A00600, /* MOV R0,R0,LSL #12 */
      0xE2800901, /* ADD R0,R0,#0x4000 */
      0xE28FE000, /* ADD LR,PC,#0 */
      0xE510F004, /* LDR PC,[R0,#-4] */
      0xE8BD500F, /* LDMFD SP!,{R0-R3,R12,LR} */
      0xE25EF004, /* SUBS PC,LR,#4 */
  };
  static const uint32_t irq7[] = {
      0xE92D500F, /* STMFD SP!,{R0-R3,R12,LR} */
      0xE3A00301, /* MOV R0,#0x04000000 */
      0xE28FE000, /* ADD LR,PC,#0 */
      0xE510F004, /* LDR PC,[R0,#-4] */
      0xE8BD500F, /* LDMFD SP!,{R0-R3,R12,LR} */
      0xE25EF004, /* SUBS PC,LR,#4 */
  };
  for (size_t i = 0; i < sizeof irq9 / 4; i++) put32(n->bios9 + 0x18 + 4 * i, irq9[i]);
  for (size_t i = 0; i < sizeof irq7 / 4; i++) put32(n->bios7 + 0x18 + 4 * i, irq7[i]);
}

/* ---------------- descompressão ---------------- */

/* bytecost: a variante para a VRAM do BIOS do melonDS grava byte a byte (o RLE), então cada byte paga o acesso de um byte, e não só o par de bytes gravado de uma vez */
static void unfilter_write(Cpu *c, uint32_t dst, uint32_t i, uint8_t b, bool vram, uint8_t *pend, bool *has, bool bytecost) {
  if (!vram) { WR8(c, dst + i, b); return; }
  if (bytecost && c->tmode) bios_acc(c, dst + i, 1, true);
  if (!*has) { *pend = b; *has = true; }
  else if (bytecost) { RAW_WR16(c, (dst + i - 1) & ~1u, *pend | b << 8); *has = false; }
  else { WR16(c, (dst + i - 1) & ~1u, *pend | b << 8); *has = false; }
}

static void lz77(Cpu *c, bool vram) {
  uint32_t src = c->r[0], dst = c->r[1];
  uint32_t hdr = RD32(c, src);
  uint32_t size = hdr >> 8, out = 0;
  src += 4;
  uint8_t pend = 0;
  bool has = false;
  int64_t lit = 0, cp = 0, byt = 0, fl = 0; /* literais, cópias, bytes copiados e bytes de flags: o custo do BIOS é linear neles */
  while (out < size) {
    uint32_t flags = RD8(c, src++);
    fl++;
    for (int i = 0; i < 8 && out < size; i++, flags <<= 1) {
      if (flags & 0x80) {
        uint32_t b1 = RD8(c, src++), b2 = RD8(c, src++);
        uint32_t len = (b1 >> 4) + 3, disp = (((b1 & 15) << 8) | b2) + 1;
        cp++;
        for (uint32_t k = 0; k < len && out < size; k++, out++) {
          byt++;
          uint8_t v;
          if (vram) { /* a origem pode ter acabado de ser escrita e ainda estar no byte pendente */
            uint32_t from = out - disp;
            if (has && from == out - 1) { v = pend; if (c->tmode) bios_acc(c, dst + from, 1, false); } /* o BIOS lê o byte mesmo assim */
            else v = (uint8_t)RD8(c, dst + from);
          } else v = (uint8_t)RD8(c, dst + out - disp);
          unfilter_write(c, dst, out, v, vram, &pend, &has, false);
        }
      } else {
        unfilter_write(c, dst, out, (uint8_t)RD8(c, src++), vram, &pend, &has, false);
        out++;
        lit++;
      }
    }
  }
  /* medido no melonDS (décimos de ciclo; ajuste linear, erro até 7 ciclos no ARM9 e 1 no ARM7) */
  if (vram) bios_add(c, (2133 + 1197 * lit + 954 * cp + 959 * byt + 263 * fl) / 10, (489 + 175 * lit + 159 * cp + 145 * byt + 53 * fl) / 10);
  else bios_add(c, (1933 + 797 * lit + 954 * cp + 559 * byt + 263 * fl) / 10, (442 + 130 * lit + 159 * cp + 100 * byt + 53 * fl) / 10);
  c->r[0] = src; c->r[1] = dst + out;
}

static void rle(Cpu *c, bool vram) {
  uint32_t src = c->r[0], dst = c->r[1];
  uint32_t size = RD32(c, src) >> 8, out = 0;
  src += 4;
  uint8_t pend = 0;
  bool has = false;
  int64_t runs = 0, rb = 0, blocks = 0, lb = 0; /* corridas, bytes repetidos, blocos literais e bytes literais */
  while (out < size) {
    uint32_t f = RD8(c, src++);
    if (f & 0x80) {
      uint32_t len = (f & 0x7F) + 3;
      uint8_t v = (uint8_t)RD8(c, src++);
      runs++;
      for (uint32_t k = 0; k < len && out < size; k++, out++, rb++) unfilter_write(c, dst, out, v, vram, &pend, &has, true);
    } else {
      uint32_t len = (f & 0x7F) + 1;
      blocks++;
      for (uint32_t k = 0; k < len && out < size; k++, out++, lb++) unfilter_write(c, dst, out, (uint8_t)RD8(c, src++), vram, &pend, &has, true);
    }
  }
  bios_add(c, 192 + 56 * runs + 48 * rb + 56 * blocks + 56 * lb, 44 + 11 * runs + 7 * rb + 9 * blocks + 10 * lb); /* medido no melonDS (a variante para a VRAM custa o mesmo) */
}

static void huffman(Cpu *c) {
  uint32_t src = c->r[0], dst = c->r[1];
  uint32_t hdr = RD32(c, src);
  int bits = hdr & 15;
  if (bits < 1 || bits > 8 || 32 % bits) return; /* o BIOS espera 4 ou 8; 0 nunca fecharia uma palavra de saída */
  uint32_t size = hdr >> 8;
  uint32_t tree = src + 5, treesz = (RD8(c, src + 4) + 1) * 2;
  src += 4 + treesz;
  uint32_t node = tree, out = 0, acc = 0;
  int nb = 0;
  /* uma árvore sem folha alcançável nunca produziria saída: cada passo gasta um bit, e um dado de verdade não precisa de mais que
   * 64 bits por byte de saída (árvores de verdade são rasas) */
  uint64_t budget = ((uint64_t)size + 16) * 64;
  while (out < size && budget) { /* o BIOS livre do melonDS devolve cedo, sem decodificar: só o custo de uma chamada sem corpo */
    uint32_t w = RD32(c, src);
    src += 4;
    for (int i = 31; i >= 0 && out < size && budget; i--, budget--) {
      uint32_t bit = (w >> i) & 1;
      uint32_t nv = RD8(c, node);
      uint32_t next = (node & ~1u) + (nv & 0x3F) * 2 + 2 + bit;
      uint32_t leaf = RD8(c, next);
      bool is_leaf = bit ? (nv & 0x40) : (nv & 0x80);
      if (is_leaf) {
        acc |= (leaf & ((1u << bits) - 1)) << nb;
        nb += bits;
        node = tree;
        if (nb >= 32) { WR32(c, dst + out, acc); out += 4; acc = 0; nb = 0; }
      } else node = next;
    }
  }
  c->r[0] = src; c->r[1] = dst + out;
}

static void bitunpack(Cpu *c) {
  uint32_t src = c->r[0], dst = c->r[1], info = c->r[2];
  uint32_t len = RD16(c, info), sb = RD8(c, info + 2), db = RD8(c, info + 3), off = RD32(c, info + 4);
  if ((sb != 1 && sb != 2 && sb != 4 && sb != 8) || (db != 1 && db != 2 && db != 4 && db != 8 && db != 16 && db != 32)) return; /* larguras que o BIOS aceita; as outras travariam o laço */
  bool zero = off & 0x80000000;
  off &= 0x7FFFFFFF;
  uint32_t out = 0, ob = 0;
  int64_t units = 0, words = 0;
  for (uint32_t i = 0; i < len; i++) {
    uint32_t b = RD8(c, src + i);
    for (uint32_t k = 0; k < 8; k += sb) {
      uint32_t v = (b >> k) & ((1u << sb) - 1);
      if (v || zero) v += off;
      out |= v << ob;
      ob += db;
      units++;
      if (ob >= 32) { WR32(c, dst, out); dst += 4; out = 0; ob = 0; words++; }
    }
  }
  bios_add(c, 389 + 138 * units, 84 + 2 * (int64_t)len + 19 * units + words); /* medido no melonDS */
}

static void diff_unfilter(Cpu *c, int kind) {
  uint32_t src = c->r[0], dst = c->r[1];
  uint32_t size = RD32(c, src) >> 8;
  src += 4;
  if (kind == 2) {
    uint32_t acc = 0;
    for (uint32_t i = 0; i < size; i += 2) { acc = (acc + RD16(c, src + i)) & 0xFFFF; WR16(c, dst + i, acc); }
    bios_add(c, 208 + 24 * (int64_t)size, 0); /* o ARM7 do melonDS não tem estas chamadas: só o custo de uma sem corpo (abaixo) */
  } else {
    uint8_t acc = 0, pend = 0;
    bool has = false;
    for (uint32_t i = 0; i < size; i++) {
      acc += (uint8_t)RD8(c, src + i);
      unfilter_write(c, dst, i, acc, kind == 1, &pend, &has, false);
    }
    bios_add(c, 200 + 48 * (int64_t)size, 0); /* a variante para a VRAM (0x17) o melonDS não aceita; usa-se o custo da outra */
  }
}

static void cpuset(Cpu *c, bool fast) {
  uint32_t src = c->r[0], dst = c->r[1], cnt = c->r[2];
  uint32_t n = cnt & 0x1FFFFF;
  bool fill = cnt & (1u << 24), w32 = fast || (cnt & (1u << 26));
  if (fast) n = (n + 7) & ~7u;
  /* medido no melonDS: o laço leva 40 ciclos por unidade copiada e 32 por unidade preenchida no ARM9 (8 e 5 no ARM7) */
  if (fast) bios_add(c, (fill ? 272 : 256) + (fill ? 32 : 40) * (int64_t)n, (fill ? 54 : 50) + (fill ? 5 : 8) * (int64_t)n);
  else bios_add(c, (fill ? (w32 ? 296 : 288) : (w32 ? 280 : 272)) + (fill ? 32 : 40) * (int64_t)n, (fill ? (w32 ? 57 : 56) : (w32 ? 53 : 52)) + (fill ? 5 : 8) * (int64_t)n);
  if (w32) {
    uint32_t f = fill ? RD32(c, src) : 0;
    for (uint32_t i = 0; i < n; i++) WR32(c, dst + 4 * i, fill ? f : RD32(c, src + 4 * i));
  } else {
    uint32_t f = fill ? RD16(c, src) : 0;
    for (uint32_t i = 0; i < n; i++) WR16(c, dst + 2 * i, fill ? f : RD16(c, src + 2 * i));
  }
  c->cyc += (int)(n / 4);
}

/* ---------------- chamadas ---------------- */

static uint32_t intr_flag_addr(Cpu *c) { return c->is9 ? c->dtcm_base + 0x3FF8 : 0x0380FFF8; }

/* t9/t7: custo base da chamada em ciclos do ARM9 / do ARM7 (medido no melonDS), somado no fim; as chamadas cujo corpo soma o custo inteiro (bios_add) zeram o que não usam */
static bool swi_body(Cpu *c, int num, int64_t *t9, int64_t *t7) {
  NDS *n = c->nds;
  int cpu = c->is9 ? 0 : 1;
  c->cyc += 6;
  switch (num) {
  case 0x00: n->reset_requested = true; break; /* SoftReset: quem roda o jogo reinicia a máquina */
  case 0x03: /* WaitByLoop */
    c->cyc += (int)(c->r[0] & 0x3FFFFFF) * 2 > 1000000 ? 1000000 : (int)(c->r[0] & 0x3FFFFFF) * 2;
    { int64_t k = (int32_t)c->r[0] > 0 ? (int64_t)(c->r[0] & 0x3FFFFFF) : 1; *t9 = 208 + 24 * k; *t7 = 44 + 3 * k; }
    break;
  case 0x04: case 0x05: {
    uint32_t flags = c->r[1], discard = c->r[0];
    if (num == 5) { flags = 1; discard = 1; }
    uint32_t addr = intr_flag_addr(c);
    bool first = !c->iw_active;
    /* custos do melonDS até a CPU parar (entrada do tratador, e com descarte a limpeza do flag), por conferência depois de acordar (a chamada auxiliar, que acha ou não o flag) e na saída */
    if (first) {
      *t9 = num == 5 ? 333 : discard ? 317 : 174; *t7 = num == 5 ? 53 : discard ? 51 : 32;
      if (discard) WR32(c, addr, RD32(c, addr) & ~flags);
      c->iw_active = true;
    } else { *t9 = 140; *t7 = 20; }
    uint32_t cur = RD32(c, addr);
    if (cur & flags) {
      *t9 += first ? 185 : 45; *t7 += first ? 25 : 5; /* saída do tratador; a conferência de quem acaba de chegar já está na entrada */
      WR32(c, addr, cur & ~flags);
      c->iw_active = false;
      if (c->iw_flags) { c->cpsr |= F_I; c->iw_flags = 0; }
      return true;
    }
    if (c->cpsr & F_I) { c->cpsr &= ~F_I; c->iw_flags = 1; } /* o BIOS espera com as interrupções ligadas */
    n->ime[cpu] = 1;
    irq_update(n);
    nds_halt(n, cpu);
    return false;
  }
  case 0x06: case 0x02: nds_halt(n, cpu); *t9 = 150; *t7 = 30; break; /* Halt */
  case 0x07: nds_halt(n, cpu); *t9 = 150; *t7 = 30; break;            /* Sleep: tratado como Halt */
  case 0x09: { /* Div */
    int32_t a = (int32_t)c->r[0], b = (int32_t)c->r[1];
    *t9 = 392; /* o melonDS divide por subtração: 96 ciclos por bit do quociente (a divisão por zero trava o BIOS dele); o ARM7 dele não tem esta chamada */
    if (b == 0) { c->r[0] = a < 0 ? 1 : (uint32_t)-1; c->r[1] = (uint32_t)a; c->r[3] = 1; break; }
    int64_t q = (int64_t)a / b, r = (int64_t)a % b;
    c->r[0] = (uint32_t)q; c->r[1] = (uint32_t)r; c->r[3] = (uint32_t)(q < 0 ? -q : q);
    for (uint64_t m = c->r[3]; m; m >>= 1) *t9 += 96;
    break;
  }
  case 0x0B: *t9 = *t7 = 0; cpuset(c, false); break;
  case 0x0C: *t9 = *t7 = 0; cpuset(c, true); break;
  case 0x0D: { /* Sqrt */
    *t9 = 1256; *t7 = 175;
    uint32_t v = c->r[0], r = (uint32_t)sqrt((double)v);
    while ((uint64_t)r * r > v) r--;
    while ((uint64_t)(r + 1) * (r + 1) <= v) r++;
    c->r[0] = r;
    break;
  }
  case 0x0E: { /* GetCRC16 (por byte, polinômio 0xA001) */
    uint16_t crc = (uint16_t)c->r[0];
    uint32_t p = c->r[1], len = c->r[2];
    *t9 = 276 + 136 * (int64_t)len; *t7 = 55 + 25 * (int64_t)len;
    for (uint32_t i = 0; i < len; i++) {
      if (c->tmode && !(i & 1)) bios_acc(c, p + i, 2, false); /* o BIOS do melonDS lê uma meia palavra por volta (dois bytes) */
      crc ^= (uint8_t)RAW8(c, p + i);
      for (int j = 0; j < 8; j++) crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
    }
    c->r[0] = crc;
    break;
  }
  case 0x0F: c->r[0] = 0; *t9 = 224; *t7 = 46; break; /* IsDebugger */
  case 0x10: *t9 = *t7 = 0; bitunpack(c); break;
  case 0x11: *t9 = *t7 = 0; lz77(c, false); break;
  case 0x12: *t9 = *t7 = 0; lz77(c, true); break;
  case 0x13: huffman(c); break;
  case 0x14: *t9 = *t7 = 0; rle(c, false); break;
  case 0x15: *t9 = *t7 = 0; rle(c, true); break;
  case 0x16: *t9 = 0; diff_unfilter(c, 0); break;
  case 0x17: *t9 = 0; diff_unfilter(c, 1); break;
  case 0x18: *t9 = 0; diff_unfilter(c, 2); break;
  case 0x1A:
    if (!c->is9) { c->r[0] = (uint32_t)lround(32767.0 * sin(c->r[0] * 3.14159265358979323846 / 128.0)); *t7 = 50; } /* GetSineTable (0..63) */
    break;
  case 0x1B:
    if (!c->is9) { c->r[0] = (uint32_t)lround(65536.0 * (pow(2.0, (c->r[0] % 768) / 768.0) - 1.0)); *t7 = 52; } /* GetPitchTable */
    break;
  case 0x1C:
    if (!c->is9) {
      *t7 = 49;
      /* GetVolumeTable: o índice é 723 + decibéis em passos de 0,1 dB (723 = volume máximo, 127). A tabela entrega a mantissa do volume: o
       * driver de som escolhe o divisor do canal pela faixa do índice (1 de 663 em diante, 2 de 603, 4 de 483, 16 abaixo) e o volume é mantissa / divisor.
       * No topo de três faixas (602, 662, 722) o aparelho dá 126 onde a conta dá 127. */
      int i = (int)c->r[0];
      if (i > 723) i = 723;
      int div = i >= 663 ? 1 : i >= 603 ? 2 : i >= 483 ? 4 : 16;
      int v = i < 0 ? 0 : (int)floor(128.0 * pow(10.0, (i - 723) / 200.0) * div + 0.5);
      if (v > 127) v = 127;
      if (i == 602 || i == 662 || i == 722) v = 126;
      c->r[0] = (uint32_t)v;
    }
    break;
  case 0x08: *t7 = 54; break; /* SoundBias */
  default: break; /* RegisterRamReset, SoftReset e afins: sem efeito */
  }
  return true;
}

bool bios_swi(Cpu *c, int num) {
  if (g_wifilog) wifi_log_swi(c->is9 ? 0 : 1, num); /* F0.5: inventário (POKE_WIFI_LOG) */
  int64_t t9 = 200, t7 = 43; /* uma chamada sem corpo no melonDS: entrada, despacho e saída do tratador */
  bool done = swi_body(c, num, &t9, &t7);
  if (c->tmode) bios_add(c, t9, t7);
  return done;
}
