#include <string.h>

#include "gb.h"

enum { SAMPLE_RATE = 44100, T_HZ = 4194304 };

static const uint8_t DUTY[4] = {0x01, 0x81, 0x87, 0x7E};
static const uint8_t READ_MASK[0x20] = {
    0x80, 0x3F, 0x00, 0xFF, 0xBF, 0xFF, 0x3F, 0x00, 0xFF, 0xBF, 0x7F, 0xFF, 0x9F, 0xFF, 0xBF, 0xFF,
    0xFF, 0x00, 0x00, 0xBF, 0x00, 0x00, 0x70, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

static int period_t(const Chan *c, int i) {
  if (i == 2) return (2048 - c->freq) * 2;
  return (2048 - c->freq) * 4;
}

static void sweep_calc(Chan *c) {
  int d = c->shadow >> c->sweep_shift;
  int n = c->sweep_neg ? c->shadow - d : c->shadow + d;
  if (n > 2047) c->on = false;
  else if (c->sweep_shift) { c->shadow = c->freq = n; }
}

static void trigger(APU *a, int i) {
  Chan *c = &a->ch[i];
  const uint8_t *r = &a->regs[i == 0 ? 0 : i == 1 ? 5 : i == 2 ? 10 : 15];
  c->on = c->dac;
  if (!c->len) c->len = i == 2 ? 256 : 64;
  c->timer = i == 3 ? 0 : period_t(c, i);
  if (i != 2) {
    c->vol = r[2] >> 4;
    c->env_period = r[2] & 7;
    c->env_dir = (r[2] >> 3) & 1;
    c->env_timer = c->env_period ? c->env_period : 8;
  }
  if (i == 0) {
    c->shadow = c->freq;
    c->sweep_period = (r[0] >> 4) & 7;
    c->sweep_shift = r[0] & 7;
    c->sweep_neg = r[0] & 8;
    c->sweep_timer = c->sweep_period ? c->sweep_period : 8;
    c->sweep_en = c->sweep_period || c->sweep_shift;
    if (c->sweep_shift) {
      int d = c->shadow >> c->sweep_shift;
      if ((c->sweep_neg ? c->shadow - d : c->shadow + d) > 2047) c->on = false;
    }
  }
  if (i == 2) c->pos = 0;
  if (i == 3) c->lfsr = 0x7FFF;
}

void apu_reset(GB *g) {
  APU *a = &g->apu;
  memset(a, 0, sizeof *a);
  static const uint8_t wave[16] = {0x84, 0x40, 0x43, 0xAA, 0x2D, 0x78, 0x92, 0x3C, 0x60, 0x59, 0x59, 0xB0, 0x34, 0xB8, 0x2E, 0xDA};
  memcpy(&a->regs[0x20], wave, 16);
  a->power = true;
  a->ch[3].lfsr = 0x7FFF;
  static const uint8_t init[0x17] = {0x80, 0xBF, 0xF3, 0xFF, 0xBF, 0x00, 0x3F, 0x00, 0xFF, 0xBF, 0x7F, 0xFF,
                                     0x9F, 0xFF, 0xBF, 0x00, 0xFF, 0x00, 0x00, 0xBF, 0x77, 0xF3, 0xF1};
  /* write registers without triggering channels: only DAC/length/envelope shadows matter */
  for (int i = 0; i < 0x17; i++) {
    int r = 0x10 + i;
    if (r == 0x14 || r == 0x19 || r == 0x1E || r == 0x23) apu_write(g, 0xFF00 + r, init[i] & 0x7F);
    else apu_write(g, 0xFF00 + r, init[i]);
  }
  a->ch[0].on = true; /* NR52 reads 0xF1 after boot: channel 1 still playing the boot chime */
  a->ch[0].vol = 0;
}

uint8_t apu_read(GB *g, uint16_t addr) {
  APU *a = &g->apu;
  int r = (addr & 0xFF) - 0x10;
  if (r >= 0x20) return a->regs[r];
  if (r == 0x16) return 0x70 | (a->power << 7) | a->ch[0].on | (a->ch[1].on << 1) | (a->ch[2].on << 2) | (a->ch[3].on << 3);
  return a->regs[r] | READ_MASK[r];
}

void apu_write(GB *g, uint16_t addr, uint8_t v) {
  APU *a = &g->apu;
  int r = (addr & 0xFF) - 0x10;
  if (r >= 0x20) { a->regs[r] = v; return; }
  if (r == 0x16) {
    bool p = v & 0x80;
    if (!p && a->power) {
      memset(a->regs, 0, 0x20);
      memset(a->ch, 0, sizeof a->ch);
      a->ch[3].lfsr = 0x7FFF;
    }
    if (p && !a->power) { a->fs_step = 0; a->fs_timer = 0; }
    a->power = p;
    return;
  }
  if (!a->power) return;
  a->regs[r] = v;
  int ch = r < 5 ? 0 : r < 10 ? 1 : r < 15 ? 2 : r < 20 ? 3 : -1;
  if (ch < 0) return;
  Chan *c = &a->ch[ch];
  int o = r - (ch == 0 ? 0 : ch == 1 ? 5 : ch == 2 ? 10 : 15);
  switch (o) {
  case 0:
    if (ch == 2) { c->dac = v & 0x80; if (!c->dac) c->on = false; }
    break;
  case 1:
    c->len = (ch == 2 ? 256 : 64) - (ch == 2 ? v : (v & 63));
    if (ch < 2) c->duty = v >> 6;
    break;
  case 2:
    if (ch == 2) c->level = (v >> 5) & 3;
    else { c->dac = v & 0xF8; if (!c->dac) c->on = false; }
    break;
  case 3:
    if (ch < 3) c->freq = (c->freq & 0x700) | v;
    break;
  case 4:
    if (ch < 3) c->freq = (c->freq & 0xFF) | ((v & 7) << 8);
    c->len_en = v & 0x40;
    if (v & 0x80) trigger(a, ch);
    break;
  }
}

static void clock_len(Chan *c) {
  if (c->len_en && c->len && --c->len == 0) c->on = false;
}
static void clock_env(Chan *c) {
  if (!c->env_period) return;
  if (--c->env_timer > 0) return;
  c->env_timer = c->env_period;
  if (c->env_dir && c->vol < 15) c->vol++;
  else if (!c->env_dir && c->vol > 0) c->vol--;
}

static int ch_out(APU *a, int i) {
  Chan *c = &a->ch[i];
  if (!c->on || !c->dac) return 0;
  switch (i) {
  case 0: case 1: return ((DUTY[c->duty] >> (7 - c->pos)) & 1) ? c->vol : 0;
  case 2: {
    static const int shift[4] = {4, 0, 1, 2};
    uint8_t b = a->regs[0x20 + c->pos / 2];
    return ((c->pos & 1) ? b & 0xF : b >> 4) >> shift[c->level];
  }
  default: return (c->lfsr & 1) ? 0 : c->vol;
  }
}

void apu_tick(GB *g) {
  APU *a = &g->apu;
  if (!a->power) {
    /* keep the sample clock running so pacing stays steady */
  } else {
    for (int i = 0; i < 4; i++) {
      Chan *c = &a->ch[i];
      if (!c->on) continue;
      c->timer -= 4;
      while (c->timer <= 0) {
        if (i == 3) {
          static const int div[8] = {8, 16, 32, 48, 64, 80, 96, 112};
          uint8_t nr43 = a->regs[0x12];
          c->timer += div[nr43 & 7] << (nr43 >> 4);
          int x = (c->lfsr & 1) ^ ((c->lfsr >> 1) & 1);
          c->lfsr = (c->lfsr >> 1) | (x << 14);
          if (nr43 & 8) c->lfsr = (c->lfsr & ~0x40) | (x << 6);
        } else {
          int p = period_t(c, i);
          c->timer += p > 0 ? p : 4;
          c->pos = (c->pos + 1) & (i == 2 ? 31 : 7);
        }
      }
    }
    a->fs_timer += 4;
    if (a->fs_timer >= 8192) {
      a->fs_timer -= 8192;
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
  }

  a->sample_acc += SAMPLE_RATE * 4;
  if (a->sample_acc < T_HZ) return;
  a->sample_acc -= T_HZ;
  if (a->nbuf >= 2048) return;

  float l = 0, r = 0;
  if (a->power) {
    uint8_t nr50 = a->regs[0x14], nr51 = a->regs[0x15];
    for (int i = 0; i < 4; i++) {
      float s = ch_out(a, i) / 15.0f;
      if (nr51 & (0x10 << i)) l += s;
      if (nr51 & (1 << i)) r += s;
    }
    l *= (((nr50 >> 4) & 7) + 1) / 8.0f / 4.0f;
    r *= ((nr50 & 7) + 1) / 8.0f / 4.0f;
  }
  /* DC-blocking high-pass, like the console's output capacitor */
  float ol = l - a->prev_l + 0.996f * a->hp_l, or_ = r - a->prev_r + 0.996f * a->hp_r;
  a->prev_l = l; a->prev_r = r; a->hp_l = ol; a->hp_r = or_;
  /* ganho escolhido para o nível do mGBA na mesma cena (RMS 0,31 -> 1,0 e pico de 28.951 de 32.767 no título do Red); satura em vez de estourar */
  float xl = ol * 46200.0f, xr = or_ * 46200.0f;
  a->buf[a->nbuf * 2] = (int16_t)(xl > 32767 ? 32767 : xl < -32768 ? -32768 : xl);
  a->buf[a->nbuf * 2 + 1] = (int16_t)(xr > 32767 ? 32767 : xr < -32768 ? -32768 : xr);
  a->nbuf++;
}
