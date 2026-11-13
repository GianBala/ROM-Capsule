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

/* ---- tempo das chamadas ----
 * A BIOS por software gasta o que a referência gasta: um custo fixo de entrada e saída (45 ciclos mais as esperas da região do código que chamou), e, nas rotinas que o aparelho
 * executa de verdade, o tempo do laço. O código da BIOS roda sem espera, então só os dados da RAM e da ROM pesam. */
static inline int wsn(const GBA *g, const uint8_t *t, uint32_t a) { uint32_t r = a >> 24; return r < 16 ? t[r] : 0; }
static int swi_overhead(const GBA *g) {
  bool th = g->cpsr & F_T;
  return 45 + wsn(g, g->ws_n16, g->pc) + wsn(g, th ? g->ws_n16 : g->ws_n32, g->pc) + wsn(g, th ? g->ws_s16 : g->ws_s32, g->pc);
}
/* leitura e gravação avulsas de 8 e 16 bits (a espera é a mesma) e de 32 bits; ler custa um ciclo interno a mais */
static inline int c_ld(const GBA *g, uint32_t a) { return 2 + wsn(g, g->ws_n16, a); }
static inline int c_ld32(const GBA *g, uint32_t a) { return 2 + wsn(g, g->ws_n32, a); }
static inline int c_st(const GBA *g, uint32_t a) { return 1 + wsn(g, g->ws_n16, a); }
static inline int c_ldm(const GBA *g, uint32_t a, int n) { return wsn(g, g->ws_s32, a) - wsn(g, g->ws_n32, a) + n * (1 + wsn(g, g->ws_s32, a)) + 1; }
static inline int c_stm(const GBA *g, uint32_t a, int n) { return c_ldm(g, a, n) - 1; }
/* a descompressão roda no contexto de quem chamou: com o código na ROM e a pré-busca ligada, os acessos à RAM passam pelo buffer de pré-busca como os da CPU */
static inline int stall_ram(GBA *g, uint32_t a, int w) { return (a >> 24) < 8 ? cpu_prefetch_stall(g, w) : w; }
static inline int s_ld(GBA *g, uint32_t a, int bytes) { return stall_ram(g, a, 2 + wsn(g, bytes == 4 ? g->ws_n32 : g->ws_n16, a)); }
static inline int s_st(GBA *g, uint32_t a) { return stall_ram(g, a, 1 + wsn(g, g->ws_n16, a)); }

static int clz32(uint32_t x) { return x ? __builtin_clz(x) : 32; }

/* O laço de divisão da BIOS gasta 13 ciclos por bit do quociente. */
static void div_result(GBA *g, int32_t num, int32_t den) {
  int loops = clz32((uint32_t)den) - clz32((uint32_t)num);
  g->extra_cycles += 4 + 13 * (loops < 1 ? 1 : loops) + 7;
  if (den == 0) { g->r[0] = num < 0 ? (uint32_t)-1 : 1; g->r[1] = num; g->r[3] = 1; return; }
  if (num == INT32_MIN && den == -1) { g->r[0] = 0x80000000; g->r[1] = 0; g->r[3] = 0x80000000; return; }
  int32_t q = num / den, r = num % den;
  g->r[0] = q; g->r[1] = r; g->r[3] = q < 0 ? 0u - (uint32_t)q : (uint32_t)q; /* INT32_MIN / 1: o valor absoluto é 0x80000000 e a negação com sinal não é definida em C */
}

/* a multiplicação do ARM7TDMI gasta 1 a 4 ciclos conforme o operando */
static int mul_wait(int32_t r) {
  if ((r & 0xFFFFFF00) == 0xFFFFFF00 || !(r & 0xFFFFFF00)) return 1;
  if ((r & 0xFFFF0000) == 0xFFFF0000 || !(r & 0xFFFF0000)) return 2;
  if ((r & 0xFF000000) == 0xFF000000 || !(r & 0xFF000000)) return 3;
  return 4;
}

/* Série de ArcTan da BIOS: uma multiplicação de 32 bits por termo (que pode estourar, e o aparelho trunca), e o tempo de cada uma vai para a conta. */
static int32_t mul32(int32_t x, int32_t y) { return (int32_t)((uint32_t)x * (uint32_t)y); }
static int32_t arctan_poly(GBA *g, int32_t i) {
  int c = 37 + mul_wait(mul32(i, i));
  int32_t a = -(mul32(i, i) >> 14);
  c += mul_wait(mul32(0xA9, a));
  int32_t b = (mul32(0xA9, a) >> 14) + 0x390;
  static const int32_t k[] = {0x91C, 0xFB6, 0x16AA, 0x2081, 0x3651, 0xA2F9};
  for (int j = 0; j < 6; j++) { c += mul_wait(mul32(b, a)); b = (mul32(b, a) >> 14) + k[j]; }
  g->extra_cycles += c;
  return mul32(i, b) >> 16;
}

static int32_t div14(int32_t a, int32_t b) { /* (a << 14) / b sem o estouro de INT_MIN / -1 */
  int32_t n = (int32_t)((uint32_t)a << 14);
  return b == -1 ? (int32_t)(0u - (uint32_t)n) : n / b;
}

/* ArcTan2 como a BIOS: reduz ao primeiro octante e usa a série de ArcTan do quociente. */
static int32_t arctan2(GBA *g, int32_t x, int32_t y) {
  if (!y) { g->extra_cycles += 11; return x >= 0 ? 0 : 0x8000; }
  if (!x) { g->extra_cycles += 11; return y >= 0 ? 0x4000 : 0xC000; }
  if (y >= 0) {
    if (x >= 0) { if (x >= y) return arctan_poly(g, div14(y, x)); }
    else if (-x >= y) return arctan_poly(g, div14(y, x)) + 0x8000;
    return 0x4000 - arctan_poly(g, div14(x, y));
  }
  if (x <= 0) { if (-x > -y) return arctan_poly(g, div14(y, x)) + 0x8000; }
  else if (x >= -y) return arctan_poly(g, div14(y, x)) + 0x10000;
  return 0xC000 - arctan_poly(g, div14(x, y));
}

/* Tempo do laço de Sqrt da BIOS (aproximações sucessivas por bisseção). */
static int sqrt_cycles(uint32_t x) {
  if (!x) return 53;
  int c = 15;
  uint32_t upper = x, bound = 1;
  while (bound < upper) { upper >>= 1; bound <<= 1; c += 6; }
  for (;;) {
    c += 6;
    upper = x;
    uint32_t accum = 0, lower = bound;
    for (;;) {
      c += 5;
      uint32_t old = lower;
      if (lower <= upper >> 1) lower <<= 1;
      if (old >= upper >> 1) break;
    }
    for (;;) {
      c += 8;
      accum <<= 1;
      if (upper >= lower) { accum++; upper -= lower; }
      if (lower == bound) break;
      lower >>= 1;
    }
    uint32_t old_bound = bound;
    bound = (bound + accum) >> 1;
    if (bound >= old_bound) break;
  }
  return c;
}

/* CpuSet e CpuFastSet são código ARM de verdade na BIOS: o tempo é o do laço (cada unidade compara, lê, grava e desvia de volta, 3 ciclos) mais a parte fixa de cada variante, medida no
 * mesmo laço da referência. O custo fixo de entrada e saída (swi_overhead) já foi cobrado. */
static void cpu_set(GBA *g) {
  uint32_t src = g->r[0], dst = g->r[1], ctl = g->r[2];
  uint32_t n = ctl & 0x1FFFFF;
  bool fill = ctl & (1u << 24), word = ctl & (1u << 26);
  int fixed, unit;
  if (word) {
    src &= ~3u; dst &= ~3u;
    uint32_t v = rd32(g, src);
    for (uint32_t i = 0; i < n; i++) { bus_write32(g, dst + 4 * i, fill ? v : rd32(g, src + 4 * i)); }
    unit = fill ? 5 + c_stm(g, dst, 1) : 6 + c_ldm(g, src, 1) + c_stm(g, dst, 1);
    fixed = fill ? 46 + c_ldm(g, src, 1) - 2 : 46;
  } else {
    src &= ~1u; dst &= ~1u;
    uint32_t v = rd16(g, src);
    for (uint32_t i = 0; i < n; i++) { bus_write16(g, dst + 2 * i, fill ? v : rd16(g, src + 2 * i)); }
    unit = fill ? 5 + c_st(g, dst) : 6 + c_ld(g, src) + c_st(g, dst);
    fixed = fill ? 50 + c_ld(g, src) - 2 : 45;
  }
  g->extra_cycles += fixed + (int)n * unit;
}

static void cpu_fast_set(GBA *g) {
  uint32_t src = g->r[0] & ~3u, dst = g->r[1] & ~3u, ctl = g->r[2];
  uint32_t n = ((ctl & 0x1FFFFF) + 7) & ~7u;
  bool fill = ctl & (1u << 24);
  uint32_t v = rd32(g, src);
  for (uint32_t i = 0; i < n; i++) bus_write32(g, dst + 4 * i, fill ? v : rd32(g, src + 4 * i));
  int unit = fill ? 5 + c_stm(g, dst, 8) : 6 + c_ldm(g, src, 8) + c_stm(g, dst, 8);
  g->extra_cycles += (fill ? 56 + c_ld32(g, src) : 48) + (int)(n / 8) * unit;
}

/* Saída em fluxo, como a BIOS: WRAM grava bytes; a variante VRAM junta dois bytes e grava a
 * meia-palavra, por isso uma referência de volta (LZ77) para o byte ainda pendente lê o conteúdo
 * antigo da memória, e um byte final em endereço par fica sem gravar. */
typedef struct { GBA *g; uint32_t dst; bool vram; uint32_t hw; } Sink;

static void sink_put(Sink *s, uint32_t b) {
  if (!s->vram) bus_write8(s->g, s->dst, b);
  else if (s->dst & 1) { bus_write16(s->g, s->dst ^ 1, s->hw | b << 8); }
  else s->hw = b;
  s->dst++;
}

/* O tempo do LZ77 é o do laço da BIOS: 14 por volta, 18 a mais por bloco, 10 por byte copiado, mais os acessos à memória. */
static void lz77(GBA *g, bool vram) {
  uint32_t src = g->r[0];
  Sink s = {g, g->r[1], vram, 0};
  uint32_t remaining = rd32(g, src) >> 8;
  int cyc = 20 + s_ld(g, src, 4);
  src += 4;
  while (remaining) {
    uint32_t flags = rd8(g, src);
    cyc += 14 + s_ld(g, src, 1);
    src++;
    for (int i = 0; i < 8 && remaining; i++, flags <<= 1) {
      cyc += 14 + 18;
      if (flags & 0x80) {
        uint32_t b0 = rd8(g, src), b1 = rd8(g, src + 1);
        cyc += 2 * s_ld(g, src, 1);
        src += 2;
        uint32_t len = (b0 >> 4) + 3, from = s.dst - (((b0 & 15) << 8) | b1) - 1;
        for (; len; len--, from++) {
          cyc += 10;
          if (!remaining) break;
          remaining--;
          if (vram) { cyc += s_ld(g, from, 1) + ((s.dst & 1) ? s_st(g, s.dst) : 0) + 4; sink_put(&s, (rd16(g, from & ~1u) >> ((from & 1) * 8)) & 0xFF); }
          else { cyc += s_ld(g, from, 1) + s_st(g, s.dst); sink_put(&s, rd8(g, from)); }
        }
      } else {
        cyc += s_ld(g, src, 1) + (vram ? ((s.dst & 1) ? s_st(g, s.dst) : 0) : s_st(g, s.dst));
        sink_put(&s, rd8(g, src++));
        remaining--;
      }
    }
  }
  g->extra_cycles += cyc;
  g->r[0] = src; g->r[1] = s.dst; g->r[3] = 0;
}

/* O RL completa o total até múltiplo de 4 bytes com zeros (a BIOS grava palavras inteiras). */
static void rl_uncomp(GBA *g, bool vram) {
  uint32_t src = g->r[0];
  Sink s = {g, g->r[1], vram, 0};
  uint32_t remaining = rd32(g, src & ~3u) >> 8, pad = (4 - remaining) & 3;
  src += 4;
  while (remaining) {
    uint32_t flag = rd8(g, src++), len = flag & 0x7F;
    if (flag & 0x80) { uint32_t v = rd8(g, src++); for (len += 3; len && remaining; len--, remaining--) sink_put(&s, v); }
    else for (len += 1; len && remaining; len--, remaining--) sink_put(&s, rd8(g, src++));
  }
  /* um tamanho ímpar na VRAM deixa pad ≥ 1: o primeiro zero fecha a meia-palavra pendente */
  while (pad--) sink_put(&s, 0);
  g->r[0] = src; g->r[1] = s.dst;
}

/* Blocos de 32 bits gravados inteiros, como a BIOS; larguras que não dividem 32 não fazem nada. */
static void huff_uncomp(GBA *g) {
  uint32_t src = g->r[0] & ~3u, dst = g->r[1], hdr = rd32(g, src), remaining = hdr >> 8;
  uint32_t bits = hdr & 0xF;
  if (!bits) bits = 8;
  if (32 % bits || bits == 1) return;
  uint32_t tree = src + 5, data = src + 5 + (rd8(g, src + 4) * 2 + 1);
  uint32_t node = tree, block = 0;
  uint32_t seen = 0;
  /* uma árvore sem folha alcançável nunca produziria saída: cada passo gasta um bit, e um dado de verdade não precisa de mais que 64 bits por byte de saída (árvores de verdade são rasas) */
  uint64_t budget = ((uint64_t)remaining + 16) * 64;
  while ((int32_t)remaining > 0 && budget) {
    uint32_t stream = rd32(g, data);
    data += 4;
    for (int i = 0; i < 32 && (int32_t)remaining > 0 && budget; i++, stream <<= 1, budget--) {
      uint32_t nv = rd8(g, node), next = (node & ~1u) + (nv & 0x3F) * 2 + 2, v;
      if (stream & 0x80000000u) { if (nv & 0x40) v = rd8(g, next + 1); else { node = next + 1; continue; } }
      else { if (nv & 0x80) v = rd8(g, next); else { node = next; continue; } }
      block |= (v & ((1u << bits) - 1)) << seen;
      seen += bits;
      node = tree;
      if (seen == 32) { bus_write32(g, dst, block); dst += 4; remaining -= 4; seen = 0; block = 0; }
    }
  }
  g->r[0] = data; g->r[1] = dst;
}

static void bit_unpack(GBA *g) {
  uint32_t src = g->r[0], dst = g->r[1], info = g->r[2];
  uint32_t len = rd16(g, info), sw = rd8(g, info + 2), dw = rd8(g, info + 3), off = rd32(g, info + 4);
  if ((sw != 1 && sw != 2 && sw != 4 && sw != 8) || (dw != 1 && dw != 2 && dw != 4 && dw != 8 && dw != 16 && dw != 32)) return; /* larguras que o BIOS aceita; as outras travariam o laço */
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
  uint32_t src = g->r[0] & ~3u, n = rd32(g, src) >> 8;
  Sink s = {g, g->r[1], vram || half, 0};
  src += 4;
  if (!half) { uint8_t v = 0; for (uint32_t i = 0; i < (vram ? (n + 1) & ~1u : n); i++) { v += rd8(g, src + i); sink_put(&s, v); } }
  else { uint16_t v = 0; for (uint32_t i = 0; i < n; i += 2) { v += rd16(g, src + i); sink_put(&s, v & 0xFF); sink_put(&s, v >> 8); } }
}

/* Float para inteiro com truncamento em direção a zero; fora da faixa dá INT32_MIN, como o x86 (o mesmo em qualquer máquina, em vez de comportamento indefinido). */
static int32_t f2i32(float v) { return (v >= -2147483648.0f && v < 2147483648.0f) ? (int32_t)v : INT32_MIN; }

/* BgAffineSet e ObjAffineSet no mesmo cálculo do mGBA (medido em 12/11/2026, N5-20: 0 divergências em 3.000 sementes de cada, com entradas pequenas e aleatórias; antes o nosso arredondava ao
 * mais próximo e diferia em ~98% dos casos): float de 32 bits, escala e centro em 8.8 divididos por 256, seno e cosseno só do byte alto do ângulo, cada resultado vezes 256 e truncado em direção
 * a zero, e o deslocamento inicial do Bg sai dos coeficientes SEM truncar. Não foi comparado com o BIOS do aparelho (que usa uma tabela de seno de 1.14 e inteiros). */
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
    float sxf = sx / 256.f, syf = sy / 256.f, theta = (th >> 8) / 128.f * 3.14159265358979323846;
    float sine = sinf(theta), cosine = cosf(theta);
    float fa = cosine * sxf, fb = -sine * sxf, fc = sine * syf, fd = cosine * syf;
    int16_t pa = (int16_t)f2i32(fa * 256), pb = (int16_t)f2i32(fb * 256), pc = (int16_t)f2i32(fc * 256), pd = (int16_t)f2i32(fd * 256);
    if (bg) {
      float offx = ox / 256.f - (fa * cx + fb * cy), offy = oy / 256.f - (fc * cx + fd * cy);
      bus_write16(g, dst, pa); bus_write16(g, dst + 2, pb); bus_write16(g, dst + 4, pc); bus_write16(g, dst + 6, pd);
      bus_write32(g, dst + 8, (uint32_t)f2i32(offx * 256));
      bus_write32(g, dst + 12, (uint32_t)f2i32(offy * 256));
      dst += 16;
    } else {
      uint32_t step = g->r[3];
      bus_write16(g, dst, pa); bus_write16(g, dst + step, pb); bus_write16(g, dst + 2 * step, pc); bus_write16(g, dst + 3 * step, pd);
      dst += 4 * step;
    }
  }
}

/* RegisterRamReset, conferido contra o mGBA com o mesmo estado sujo: a chamada sempre deixa o vídeo em branco forçado (DISPCNT = 0x0080), os bits de memória limpam as memórias,
 * o 0x20 devolve a porta serial ao modo de uso geral, o 0x40 apaga o som (inclusive a RAM de onda) e o 0x80 zera os registradores de vídeo, os de DMA e de temporizador (que desligam
 * os canais), a porta serial multi-jogador, o IE, o IME e o WAITCNT. */
static void ram_reset(GBA *g) {
  uint32_t f = g->r[0];
  bus_write16(g, 0x04000000, 0x0080);
  if (f & 1) memset(g->ewram, 0, sizeof g->ewram);
  if (f & 2) memset(g->iwram, 0, sizeof g->iwram - 0x200);
  if (f & 4) memset(g->pal, 0, sizeof g->pal);
  if (f & 8) memset(g->vram, 0, sizeof g->vram);
  if (f & 16) memset(g->oam, 0, sizeof g->oam);
  if (f & 0x20) { /* porta serial: SIOMULTI0/1, SIOCNT = 0x0004, SIOMLT_SEND e RCNT = 0x8000 (modo de uso geral) */
    bus_write32(g, 0x04000120, 0);
    bus_write16(g, 0x04000128, 0x0004);
    bus_write16(g, 0x0400012A, 0);
    bus_write16(g, 0x04000134, 0x8000);
  }
  if (f & 0x40) { apu_ram_reset(g); memset(g->apu.wave, 0, sizeof g->apu.wave); }
  if (f & 0x80) {
    memset(g->io, 0, 0x60); g->io[0] = 0x80; g->io[0x21] = g->io[0x27] = g->io[0x31] = g->io[0x37] = 0x01; /* registradores de vídeo: tela em branco forçado; matrizes de BG2 e BG3 em identidade (PA = PD = 0x100) */
    for (uint32_t o = 0xB0; o < 0xE0; o += 2) bus_write16(g, 0x04000000 + o, 0);   /* os quatro canais de DMA (o controle zero desliga) */
    for (uint32_t o = 0x100; o < 0x110; o += 2) bus_write16(g, 0x04000000 + o, 0); /* os quatro temporizadores */
    bus_write32(g, 0x04000120, 0);
    bus_write16(g, 0x0400012A, 0);
    bus_write16(g, 0x04000200, 0);
    bus_write16(g, 0x04000204, 0);
    bus_write16(g, 0x04000208, 0);
  }
}

/* true = a instrução termina normalmente; false = repetir (esperando uma interrupção) */
static bool swi_run(GBA *g, int num) {
  g->extra_cycles += swi_overhead(g);
  g->bios_open = 0xE3A02004; /* última instrução buscada pelo BIOS depois de uma chamada SWI */
  switch (num) {
  case 0x00: { /* SoftReset */
    uint8_t to_ram = g->iwram[0x7FFA]; /* o seletor é lido antes de a região ser apagada (ela inclui o 0x03007FFA) */
    cpu_reset(g);
    memset(g->iwram + 0x7E00, 0, 0x200);
    g->pc = to_ram ? 0x02000000 : 0x08000000;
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
  case 0x08: { /* Sqrt: o resultado é a raiz inteira; o tempo é o do laço de aproximações da BIOS */
    uint32_t v = g->r[0], r = (uint32_t)sqrt((double)v);
    while ((uint64_t)r * r > v) r--;
    while ((uint64_t)(r + 1) * (r + 1) <= v) r++;
    g->extra_cycles += sqrt_cycles(v);
    g->r[0] = r;
    return true;
  }
  case 0x09: g->r[0] = (uint32_t)arctan_poly(g, (int32_t)g->r[0]); return true;
  case 0x0A: g->r[0] = (uint16_t)arctan2(g, (int32_t)g->r[0], (int32_t)g->r[1]); return true;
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

/* O custo da chamada vai também para bios_extra: o laço de quadros (bus.c) o gasta com as interrupções liberadas, como a BIOS de verdade, que roda
 * em modo System com o bit I de quem chamou. Só o total que cpu_step + extra_cycles devolve fica igual ao de sempre. */
bool bios_swi(GBA *g, int num) {
  int antes = g->extra_cycles;
  bool fim = swi_run(g, num);
  g->bios_extra += g->extra_cycles - antes;
  return fim;
}
