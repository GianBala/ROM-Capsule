#include <math.h>
#include <string.h>

#include "gba.h"

/* Som do GBA: 4 canais de onda (os do Game Boy) + 2 canais de amostras digitais (FIFO A e B).
 * Registradores em 0x60-0x8F ficam em regs[off - 0x60]; a RAM de onda (0x90-0x9F) em wave[][]. */

enum { SAMPLE_RATE = 44100 };
static const uint8_t DUTY[4] = {0x01, 0x81, 0x87, 0x7E};

static inline uint8_t R(const APU *a, int off) { return a->regs[off - 0x60]; }

static int period_t(const Chan *c, int i) { return i == 2 ? (2048 - c->freq) * 2 : (2048 - c->freq) * 4; }

static void sweep_calc(Chan *c) {
  int d = c->shadow >> c->sweep_shift;
  int n = c->sweep_neg ? c->shadow - d : c->shadow + d;
  if (n > 2047) c->on = false;
  else if (c->sweep_shift) c->shadow = c->freq = n;
}

static void trigger(APU *a, int i) {
  Chan *c = &a->ch[i];
  c->on = c->dac;
  if (!c->len) c->len = i == 2 ? 256 : 64;
  c->timer = i == 3 ? 0 : period_t(c, i);
  if (i != 2) {
    int e = i == 0 ? R(a, 0x63) : i == 1 ? R(a, 0x69) : R(a, 0x79);
    c->vol = e >> 4;
    c->env_period = e & 7;
    c->env_dir = (e >> 3) & 1;
    c->env_timer = c->env_period ? c->env_period : 8;
  }
  if (i == 0) {
    int sw = R(a, 0x60);
    c->shadow = c->freq;
    c->sweep_period = (sw >> 4) & 7;
    c->sweep_shift = sw & 7;
    c->sweep_neg = sw & 8;
    c->sweep_timer = c->sweep_period ? c->sweep_period : 8;
    c->sweep_en = c->sweep_period || c->sweep_shift;
    if (c->sweep_shift) {
      int d = c->shadow >> c->sweep_shift;
      if ((c->sweep_neg ? c->shadow - d : c->shadow + d) > 2047) c->on = false;
    }
  }
  if (i == 2) a->wave_pos = 0;
  if (i == 3) c->lfsr = 0x7FFF;
}

void apu_reset(GBA *g) {
  APU *a = &g->apu;
  band_init(0.91); /* 20 kHz */
  memset(a, 0, sizeof *a);
  a->ch[3].lfsr = 0x7FFF;
  a->regs[0x89 - 0x60] = 0x02; /* SOUNDBIAS = 0x200; o som começa desligado (SOUNDCNT_X = 0) e o jogo o liga */
}

/* RegisterRamReset com o bit dos registradores de som: tudo zerado (o som desliga) e o SOUNDBIAS volta a 0x200; a RAM de onda fica */
void apu_ram_reset(GBA *g) {
  APU *a = &g->apu;
  memset(a->regs, 0, sizeof a->regs);
  memset(a->ch, 0, sizeof a->ch);
  a->ch[3].lfsr = 0x7FFF;
  a->fifo_rd[0] = a->fifo_rd[1] = a->fifo_cnt[0] = a->fifo_cnt[1] = 0;
  a->held[0] = a->held[1] = 0;
  a->master_on = false;
  a->regs[0x89 - 0x60] = 0x02;
  a->dirty = true;
}

uint8_t apu_read8(GBA *g, uint32_t off) {
  APU *a = &g->apu;
  if (off >= 0x90 && off < 0xA0) { /* a CPU enxerga a bancada de onda que NÃO está tocando */
    int cpu_bank = !((R(a, 0x70) >> 6) & 1);
    return a->wave[cpu_bank][off - 0x90];
  }
  if (off == 0x84) return (a->master_on ? 0x80 : 0) | a->ch[0].on | a->ch[1].on << 1 | a->ch[2].on << 2 | a->ch[3].on << 3;
  if (off >= 0xA0) return 0;
  return a->regs[off - 0x60];
}

static void fifo_reset(APU *a, int f) { a->fifo_rd[f] = 0; a->fifo_cnt[f] = 0; a->held[f] = 0; }

static void fifo_push_byte(APU *a, int f, int8_t v) {
  if (a->fifo_cnt[f] >= 32) return;
  a->fifo[f][(a->fifo_rd[f] + a->fifo_cnt[f]) & 31] = v;
  a->fifo_cnt[f]++;
}

void apu_fifo_push(GBA *g, int which, uint32_t word) {
  for (int i = 0; i < 4; i++) fifo_push_byte(&g->apu, which, (int8_t)(word >> (8 * i)));
}

void apu_write8(GBA *g, uint32_t off, uint8_t v) {
  APU *a = &g->apu;
  a->dirty = true;
  if (off >= 0xA0 && off < 0xA8) { fifo_push_byte(a, (off - 0xA0) >> 2, (int8_t)v); return; }
  if (off >= 0x90 && off < 0xA0) { int cpu_bank = !((R(a, 0x70) >> 6) & 1); a->wave[cpu_bank][off - 0x90] = v; return; }
  if (off >= 0xA8) return;
  if (off == 0x84) {
    bool on = v & 0x80;
    if (!on && a->master_on) { memset(a->regs, 0, 0x22); memset(a->ch, 0, sizeof a->ch); a->ch[3].lfsr = 0x7FFF; }
    a->master_on = on;
    a->regs[0x84 - 0x60] = on ? 0x80 : 0;
    return;
  }
  if (off == 0x83) { /* SOUNDCNT_H, byte alto: bits 3 e 7 zeram os FIFOs */
    if (v & 0x08) fifo_reset(a, 0);
    if (v & 0x80) fifo_reset(a, 1);
    a->regs[off - 0x60] = v & 0x77;
    return;
  }
  if (off < 0x82 && !a->master_on) return; /* com o som desligado os canais de onda não aceitam escrita */
  a->regs[off - 0x60] = v;
  switch (off) {
  case 0x62: a->ch[0].len = 64 - (v & 63); a->ch[0].duty = v >> 6; break;
  case 0x63: a->ch[0].dac = v & 0xF8; if (!a->ch[0].dac) a->ch[0].on = false; break;
  case 0x64: a->ch[0].freq = (a->ch[0].freq & 0x700) | v; break;
  case 0x65: a->ch[0].freq = (a->ch[0].freq & 0xFF) | ((v & 7) << 8); a->ch[0].len_en = v & 0x40; if (v & 0x80) trigger(a, 0); break;
  case 0x68: a->ch[1].len = 64 - (v & 63); a->ch[1].duty = v >> 6; break;
  case 0x69: a->ch[1].dac = v & 0xF8; if (!a->ch[1].dac) a->ch[1].on = false; break;
  case 0x6C: a->ch[1].freq = (a->ch[1].freq & 0x700) | v; break;
  case 0x6D: a->ch[1].freq = (a->ch[1].freq & 0xFF) | ((v & 7) << 8); a->ch[1].len_en = v & 0x40; if (v & 0x80) trigger(a, 1); break;
  case 0x70: a->ch[2].dac = v & 0x80; if (!a->ch[2].dac) a->ch[2].on = false; break;
  case 0x72: a->ch[2].len = 256 - v; break;
  case 0x74: a->ch[2].freq = (a->ch[2].freq & 0x700) | v; break;
  case 0x75: a->ch[2].freq = (a->ch[2].freq & 0xFF) | ((v & 7) << 8); a->ch[2].len_en = v & 0x40; if (v & 0x80) trigger(a, 2); break;
  case 0x78: a->ch[3].len = 64 - (v & 63); break;
  case 0x79: a->ch[3].dac = v & 0xF8; if (!a->ch[3].dac) a->ch[3].on = false; break;
  case 0x7D: a->ch[3].len_en = v & 0x40; if (v & 0x80) trigger(a, 3); break;
  default: break;
  }
}

static void clock_len(Chan *c) { if (c->len_en && c->len && --c->len == 0) c->on = false; }
static void clock_env(Chan *c) {
  if (!c->env_period || --c->env_timer > 0) return;
  c->env_timer = c->env_period;
  if (c->env_dir && c->vol < 15) c->vol++;
  else if (!c->env_dir && c->vol > 0) c->vol--;
}

static int wave_sample(const APU *a) {
  int dual = (R(a, 0x70) >> 5) & 1, bank = (R(a, 0x70) >> 6) & 1, p = a->wave_pos & (dual ? 63 : 31);
  int b = dual ? (bank ^ (p >> 5)) : bank, q = p & 31;
  uint8_t byte = a->wave[b][q >> 1];
  int s = (q & 1) ? byte & 0xF : byte >> 4;
  int vol = (R(a, 0x73) >> 5) & 3;
  if (R(a, 0x73) & 0x80) return (s * 3) >> 2;
  return vol == 0 ? 0 : s >> (vol - 1);
}

static int ch_out(const APU *a, int i) {
  const Chan *c = &a->ch[i];
  if (!c->on || !c->dac) return 0;
  switch (i) {
  case 0: case 1: return ((DUTY[c->duty] >> (7 - c->pos)) & 1) ? c->vol : 0;
  case 2: return wave_sample(a);
  default: return (c->lfsr & 1) ? 0 : c->vol;
  }
}

/* Avança 4 ciclos do relógio do Game Boy (16 ciclos do GBA) dos canais de onda. true = a saída de algum pode ter mudado. */
static bool psg_tick4(APU *a) {
  bool moved = false;
  for (int i = 0; i < 4; i++) {
    Chan *c = &a->ch[i];
    if (!c->on) continue;
    c->timer -= 4;
    while (c->timer <= 0) {
      moved = true;
      if (i == 3) {
        static const int div[8] = {8, 16, 32, 48, 64, 80, 96, 112};
        uint8_t nr43 = R(a, 0x7C);
        c->timer += div[nr43 & 7] << (nr43 >> 4);
        int x = (c->lfsr & 1) ^ ((c->lfsr >> 1) & 1);
        c->lfsr = (c->lfsr >> 1) | (x << 14);
        if (nr43 & 8) c->lfsr = (c->lfsr & ~0x40) | (x << 6);
      } else if (i == 2) {
        int p = period_t(c, i);
        c->timer += p > 0 ? p : 2;
        a->wave_pos = (a->wave_pos + 1) & 63; /* só os 6 bits baixos valem (32 ou 64 amostras); um contador que só cresce estouraria depois de uns 17 minutos */
      } else {
        int p = period_t(c, i);
        c->timer += p > 0 ? p : 4;
        c->pos = (c->pos + 1) & 7;
      }
    }
  }
  a->fs_timer += 4;
  if (a->fs_timer >= 8192) {
    a->fs_timer -= 8192;
    moved = true;
    int s = a->fs_step;
    if (!(s & 1)) for (int i = 0; i < 4; i++) clock_len(&a->ch[i]);
    if (s == 2 || s == 6) {
      Chan *c = &a->ch[0];
      if (c->sweep_timer > 0 && --c->sweep_timer == 0) {
        c->sweep_timer = c->sweep_period ? c->sweep_period : 8;
        if (c->sweep_en && c->sweep_period) sweep_calc(c);
      }
    }
    if (s == 7) { clock_env(&a->ch[0]); clock_env(&a->ch[1]); clock_env(&a->ch[3]); }
    a->fs_step = (s + 1) & 7;
  }
  return moved;
}

void apu_timer_overflow(GBA *g, int timer) {
  APU *a = &g->apu;
  if (!a->master_on) return;
  uint8_t hi = R(a, 0x83);
  for (int f = 0; f < 2; f++) {
    int sel = (hi >> (f ? 6 : 2)) & 1;
    if (sel != timer) continue;
    if (a->fifo_cnt[f] > 0) {
      a->held[f] = a->fifo[f][a->fifo_rd[f]];
      a->fifo_rd[f] = (a->fifo_rd[f] + 1) & 31;
      a->fifo_cnt[f]--;
      a->dirty = true;
    }
    if (a->fifo_cnt[f] <= 16) dma_sound(g, f); /* a fila está pela metade: pede mais 16 bytes por DMA */
  }
}

/* A mistura em unidades de 9 bits, como o aparelho: cada canal de onda vale 0 a 15 e entra multiplicado por 8, o volume do lado (1 a 8) e o do PSG
 * (1/4, 1/2 ou 1/1 do total, em deslocamentos de 4, 3 e 2); cada FIFO entra com 8 bits multiplicados por 4 (volume cheio) ou por 2. A soma sai
 * presa em 9 bits em volta do SOUNDBIAS. */
static void mix(const APU *a, int out[2]) {
  int l = 0, r = 0;
  if (a->master_on) {
    uint8_t cl = R(a, 0x80), ch = R(a, 0x81), hl = R(a, 0x82), hh = R(a, 0x83);
    int psg_l = 0, psg_r = 0;
    for (int i = 0; i < 4; i++) {
      int s = ch_out(a, i);
      if (ch & (0x10 << i)) psg_l += s;
      if (ch & (1 << i)) psg_r += s;
    }
    int shift = 4 - (hl & 3);
    psg_l = ((psg_l << 3) * (((cl >> 4) & 7) + 1)) >> shift;
    psg_r = ((psg_r << 3) * ((cl & 7) + 1)) >> shift;
    l = psg_l;
    r = psg_r;
    for (int f = 0; f < 2; f++) {
      int s = (a->held[f] * 4) >> !((hl >> (2 + f)) & 1);
      if (hh & (f ? 0x20 : 0x02)) l += s;
      if (hh & (f ? 0x10 : 0x01)) r += s;
    }
    int bias = (R(a, 0x88) | R(a, 0x89) << 8) & 0x3FF;
    l = (l + bias > 0x3FF ? 0x3FF : l + bias < 0 ? 0 : l + bias) - bias;
    r = (r + bias > 0x3FF ? 0x3FF : r + bias < 0 ? 0 : r + bias) - bias;
  }
  out[0] = l; out[1] = r;
}

/* Confere a mistura e, se ela mudou, entrega o degrau ao filtro no instante de agora: sample_acc diz quanto já passou desde a última amostra. */
static void mix_update(APU *a) {
  int now[2];
  a->dirty = false;
  mix(a, now);
  for (int c = 0; c < 2; c++) {
    if (now[c] == a->lev[c]) continue;
    band_add(&a->band, c, (float)(now[c] - a->lev[c]) * 48.0f, (float)a->sample_acc / CPU_HZ); /* cada unidade vale 48 no nosso 16 bits */
    a->lev[c] = now[c];
  }
}

static void make_sample(APU *a) {
  int16_t *o = a->nbuf < 4096 ? &a->buf[a->nbuf++ * 2] : NULL;
  float d[2];
  band_take(&a->band, d);
  for (int c = 0; c < 2; c++) { /* a soma dos degraus, com um passa-alta que tira o nível contínuo, como o capacitor de saída do aparelho */
    float v = d[c] + 0.996f * a->hp[c];
    if (fabsf(v) < 1e-6f) v = 0; /* no silêncio a conta não fica presa em números minúsculos, que são lentos */
    a->hp[c] = v;
    if (o) o[c] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
  }
}

/* Em passos de até 16 ciclos, o dos canais de onda: a mistura e as amostras andam juntas mesmo em passos longos (DMA, CPU parada). */
void apu_step(GBA *g, int cycles) {
  APU *a = &g->apu;
  if (a->dirty) mix_update(a);
  while (cycles > 0) {
    int c = 16 - a->cyc16;
    if (c > cycles) c = cycles;
    cycles -= c;
    a->sample_acc += (int64_t)SAMPLE_RATE * c;
    if (a->sample_acc >= CPU_HZ) {
      a->sample_acc -= CPU_HZ;
      make_sample(a);
    }
    a->cyc16 += c;
    if (a->cyc16 < 16) break;
    a->cyc16 = 0;
    if (a->master_on && psg_tick4(a)) mix_update(a);
  }
}
