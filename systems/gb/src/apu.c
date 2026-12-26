#include <math.h>
#include <string.h>

#include "gb.h"

/* Som do Game Boy: dois canais de onda quadrada (o 1 com varredura de frequência), um de onda programável e um de ruído, mais o sequenciador
 * de quadros que cuida de duração, varredura e envelope. O sequenciador anda com a borda de descida do bit 12 do contador do DIV (o bit 13 em
 * velocidade dupla), então zerar o DIV o adianta. Os canais andam em passos de 4 ciclos (um ciclo de máquina) e guardam há quanto tempo a
 * onda leu a sua RAM, porque a CPU só enxerga essa RAM enquanto a onda toca e por 2 ciclos depois da leitura.
 * O mesmo arquivo serve aos dois sistemas: APU_CGB (definido em gb.h) escolhe o comportamento do Color ou o do original. */

enum { SAMPLE_RATE = 44100, T_HZ = 4194304 };

static const uint8_t DUTY[4] = {0x01, 0x81, 0x87, 0x7E};
static const uint8_t READ_MASK[0x20] = {
    0x80, 0x3F, 0x00, 0xFF, 0xBF, 0xFF, 0x3F, 0x00, 0xFF, 0xBF, 0x7F, 0xFF, 0x9F, 0xFF, 0xBF, 0xFF,
    0xFF, 0x00, 0x00, 0xBF, 0x00, 0x00, 0x70, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
/* índices em regs[] (endereço - 0xFF10) */
enum { NR11 = 1, NR12 = 2, NR21 = 6, NR22 = 7, NR42 = 17, NR43 = 18, NR50 = 20, NR51 = 21, NR52 = 22 };

static int period_t(const Chan *c, int i) { return i == 2 ? (2048 - c->freq) * 2 : (2048 - c->freq) * 4; }

/* O DAC de cada canal: o canal 3 tem o bit 7 do NR30; os outros ligam com o volume inicial ou a direção do envelope (bits 3 a 7 do NRx2). */
static inline bool dac_on(const APU *a, int i) { return i == 2 ? a->ch[2].dac : (a->regs[i == 0 ? NR12 : i == 1 ? NR22 : NR42] & 0xF8) != 0; }

/* ---- varredura de frequência do canal 1 ---- */

/* Uma conta da varredura. Com `initial` só confere o estouro (é a do disparo). A subtração marca que o modo foi usado: limpar o bit depois
 * disso desliga o canal. Devolve false se passou de 2047 (o canal desliga). O período recarrega o contador (0 vale 8). */
static bool sweep_calc(Chan *c, bool initial) {
  if (initial || c->sweep_period) {
    int f = c->shadow;
    if (c->sweep_neg) {
      f -= f >> c->sweep_shift;
      if (!initial && f >= 0 && c->sweep_shift) c->shadow = c->freq = f;
    } else {
      f += f >> c->sweep_shift;
      if (f > 2047) return false;
      if (!initial && c->sweep_shift) {
        c->shadow = c->freq = f;
        if (!sweep_calc(c, true)) return false; /* a segunda conta, só para o estouro */
      }
    }
    c->sweep_used = true;
  }
  c->sweep_timer = c->sweep_period ? c->sweep_period : 8;
  return true;
}

/* ---- disparo, duração, envelope ---- */

static void env_load(APU *a, int i) {
  Chan *c = &a->ch[i];
  uint8_t r = a->regs[i == 0 ? NR12 : i == 1 ? NR22 : NR42];
  c->vol = r >> 4;
  c->env_dir = (r >> 3) & 1;
  c->env_period = r & 7;
  c->env_timer = c->env_period ? c->env_period : 8;
  c->env_run = c->env_period != 0;
}

static void trigger(APU *a, int i) {
  Chan *c = &a->ch[i];
  c->on = dac_on(a, i);
  if (i != 2) env_load(a, i);
  if (!c->len) {
    c->len = i == 2 ? 256 : 64;
    if (c->len_en && !(a->frame & 1)) c->len--;
  }
  if (i == 0) {
    c->shadow = c->freq;
    c->sweep_timer = c->sweep_period ? c->sweep_period : 8;
    c->sweep_on = c->sweep_period || c->sweep_shift;
    c->sweep_used = false;
    if (c->on && c->sweep_shift && !sweep_calc(c, true)) c->on = false;
  }
  if (i == 2) {
    c->pos = 0;
    c->sample = 0;
    c->age = 100; /* a RAM só responde depois da primeira leitura */
    c->timer = period_t(c, 2) + 6; /* a primeira leitura demora 6 ciclos além do período */
  } else if (i == 3) {
    c->lfsr = 0x7FFF;
    c->timer = 0;
  } else {
    c->timer = period_t(c, i);
  }
}

/* Passo do sequenciador de quadros: duração nos passos 0, 2, 4 e 6; varredura nos 2 e 6; envelope no 7. */
void apu_div_event(GB *g) {
  APU *a = &g->apu;
  if (!a->power) return;
  if (a->skip) { a->skip = false; return; }
  a->dirty = true;
  int s = a->frame = (a->frame + 1) & 7;
  if (!(s & 1)) {
    if (s == 2 || s == 6) {
      Chan *c = &a->ch[0];
      if (c->sweep_on && --c->sweep_timer == 0 && !sweep_calc(c, false)) c->on = false;
    }
    for (int i = 0; i < 4; i++) {
      Chan *c = &a->ch[i];
      if (c->len_en && c->len && --c->len == 0) c->on = false;
    }
  } else if (s == 7) {
    for (int i = 0; i < 4; i++) {
      Chan *c = &a->ch[i];
      if (i == 2 || !c->on || !c->env_run) continue;
      if (--c->env_timer > 0) continue;
      c->env_timer = c->env_period;
      if (c->env_dir) { if (c->vol < 15) c->vol++; if (c->vol == 15) c->env_run = false; }
      else { if (c->vol > 0) c->vol--; if (c->vol == 0) c->env_run = false; }
    }
  }
}

/* ---- onda: posição vigente e se a RAM responde agora ---- */

/* A CPU acessa 1 ciclo depois do começo do passo (como no mGBA, a referência): se a leitura da onda cai nesse ciclo, a posição já avançou. */
static bool wave_pos(const APU *a, int *pos) {
  const Chan *c = &a->ch[2];
  *pos = c->pos;
  if (c->timer <= 1) { *pos = (c->pos + 1) & 31; return true; }
  return c->age + 1 < 2;
}

/* ---- registradores ---- */

void apu_reset(GB *g) {
  APU *a = &g->apu;
  band_init(0.91); /* 20 kHz */
  memset(a, 0, sizeof *a);
#if APU_CGB
  for (int i = 0; i < 16; i++) a->regs[0x20 + i] = i & 1 ? 0xFF : 0x00;
#else
  static const uint8_t wave[16] = {0x84, 0x40, 0x43, 0xAA, 0x2D, 0x78, 0x92, 0x3C, 0x60, 0x59, 0x59, 0xB0, 0x34, 0xB8, 0x2E, 0xDA};
  memcpy(&a->regs[0x20], wave, 16);
#endif
  a->power = true;
  a->ch[3].lfsr = 0x7FFF;
  a->ch[0].sweep_timer = 8;
  static const uint8_t init[0x17] = {0x80, 0xBF, 0xF3, 0xFF, 0xBF, 0x00, 0x3F, 0x00, 0xFF, 0xBF, 0x7F, 0xFF,
                                     0x9F, 0xFF, 0xBF, 0x00, 0xFF, 0x00, 0x00, 0xBF, 0x77, 0xF3, 0xF1};
  /* escreve os registradores sem disparar canais: só o DAC, a duração e o envelope guardados importam */
  for (int i = 0; i < 0x17; i++) {
    int r = 0x10 + i;
    if (r == 0x14 || r == 0x19 || r == 0x1E || r == 0x23) apu_write(g, 0xFF00 + r, init[i] & 0x7F);
    else apu_write(g, 0xFF00 + r, init[i]);
  }
  a->ch[0].on = true; /* NR52 lê 0xF1 depois da BIOS: o canal 1 ainda toca o som de abertura */
  a->ch[0].vol = 0;
  a->ch[0].age = 100;
  a->ch[2].age = 100;
  a->frame = 0;
}

uint8_t apu_read(GB *g, uint16_t addr) {
  APU *a = &g->apu;
  int r = (addr & 0xFF) - 0x10;
  if (r >= 0x20) { /* RAM da onda */
    if (!a->ch[2].on) return a->regs[r];
    int pos;
    bool ok = wave_pos(a, &pos);
#if APU_CGB
    ok = true;
#endif
    return ok ? a->regs[0x20 + (pos >> 1)] : 0xFF;
  }
  if (r == NR52) return 0x70 | (a->power << 7) | a->ch[0].on | (a->ch[1].on << 1) | (a->ch[2].on << 2) | (a->ch[3].on << 3);
  return a->regs[r] | READ_MASK[r];
}

static int ch_out(const APU *a, int i) {
  const Chan *c = &a->ch[i];
  if (!c->on) return 0;
  switch (i) {
  case 0: case 1: return ((DUTY[c->duty] >> (7 - c->pos)) & 1) ? c->vol : 0;
  case 2: {
    static const int shift[4] = {4, 0, 1, 2};
    return c->sample >> shift[c->level];
  }
  default: return (c->lfsr & 1) ? 0 : c->vol;
  }
}

/* Saída digital dos canais (PCM12 e PCM34, só no Color): o valor de 4 bits de cada um, já com o envelope ou o volume. */
uint8_t apu_pcm(const GB *g, int which) {
  const APU *a = &g->apu;
  if (!a->power) return 0;
  return (uint8_t)(ch_out(a, which ? 2 : 0) | ch_out(a, which ? 3 : 1) << 4);
}

/* Desligar o som zera todos os registradores de NR10 a NR51 (a RAM da onda fica). No original os contadores de duração sobrevivem; no Color
 * voltam ao máximo. */
static void power_off(APU *a) {
  memset(a->regs, 0, 0x16);
  int len[4];
  for (int i = 0; i < 4; i++) len[i] = a->ch[i].len;
  uint16_t lfsr = a->ch[3].lfsr;
  memset(a->ch, 0, sizeof a->ch);
  a->ch[3].lfsr = lfsr;
  a->ch[0].sweep_timer = 8;
  a->ch[0].age = a->ch[2].age = 100;
  for (int i = 0; i < 4; i++) a->ch[i].len = APU_CGB ? (i == 2 ? 256 : 64) : len[i];
}

void apu_write(GB *g, uint16_t addr, uint8_t v) {
  APU *a = &g->apu;
  a->dirty = true;
  int r = (addr & 0xFF) - 0x10;
  if (r >= 0x20) { /* RAM da onda */
    if (a->ch[2].on) {
      int pos;
      bool ok = wave_pos(a, &pos);
#if APU_CGB
      ok = true;
#endif
      if (ok) a->regs[0x20 + (pos >> 1)] = v;
    } else a->regs[r] = v;
    return;
  }
  if (r == NR52) {
    bool p = v & 0x80;
    if (!p && a->power) power_off(a);
    else if (p && !a->power) { /* ligar: o sequenciador recomeça e, se o bit do DIV já está alto, pula o primeiro passo */
      a->frame = 7;
      a->skip = (g->sysclk >> (APU_DBL(g) ? 13 : 12)) & 1;
    }
    a->power = p;
    return;
  }
  int ch, o;
  if (r <= 4) { ch = 0; o = r; }
  else if (r >= 6 && r <= 9) { ch = 1; o = r - 5; }
  else if (r >= 10 && r <= 14) { ch = 2; o = r - 10; }
  else if (r >= 16 && r <= 19) { ch = 3; o = r - 15; }
  else if (r == 20 || r == 21) { if (a->power) a->regs[r] = v; return; } /* NR50 e NR51 */
  else return; /* sem registrador */
  Chan *c = &a->ch[ch];
  if (!a->power) {
#if !APU_CGB
    /* desligado, o original ainda aceita as durações */
    if (o == 1) c->len = ch == 2 ? 256 - v : 64 - (v & 63);
#endif
    return;
  }
  uint8_t old = a->regs[r];
  a->regs[r] = v;
  switch (o) {
  case 0: /* NR10 e NR30 */
    if (ch == 0) {
      bool neg = v & 8;
      if (c->sweep_used && c->sweep_neg && !neg) c->on = false; /* limpar o modo de subtração depois de usá-lo desliga o canal */
      c->sweep_neg = neg;
      c->sweep_used = false;
      c->sweep_shift = v & 7;
      c->sweep_period = (v >> 4) & 7;
    } else if (ch == 2) {
      c->dac = v & 0x80;
      if (!c->dac) c->on = false;
    }
    break;
  case 1: /* NRx1 */
    if (ch == 2) c->len = 256 - v;
    else {
      c->len = 64 - (v & 63);
      if (ch < 2) c->duty = v >> 6;
    }
    break;
  case 2: /* NRx2 */
    if (ch == 2) c->level = (v >> 5) & 3;
    else {
      if (!(v & 7)) { /* envelope "zumbi": com período 0 uma escrita ainda mexe no volume */
#if APU_CGB
        bool dir = v & 8;
        if (dir == (bool)((old >> 3) & 1)) c->vol = (c->vol + (dir ? 1 : 2)) & 15;
        else c->vol = 0;
#else
        (void)old;
        c->vol = (c->vol + 1) & 15;
#endif
      }
      c->env_period = v & 7;
      c->env_dir = (v >> 3) & 1;
      c->env_run = c->env_period != 0 && c->vol != (c->env_dir ? 15 : 0);
      if (!dac_on(a, ch)) c->on = false;
    }
    break;
  case 3: /* NRx3 */
    if (ch < 3) c->freq = (c->freq & 0x700) | v;
    break;
  default: { /* NRx4 */
    if (ch < 3) c->freq = (c->freq & 0xFF) | ((v & 7) << 8);
    bool was = c->len_en;
    c->len_en = v & 0x40;
    if (!was && c->len_en && c->len && !(a->frame & 1) && --c->len == 0) c->on = false; /* ligar a duração fora do passo de duração conta uma vez já */
    if (v & 0x80) {
#if !APU_CGB
      int pos;
      if (ch == 2 && c->on && c->dac && wave_pos(a, &pos)) { /* disparar a onda quando ela lê a RAM corrompe os primeiros bytes */
        int idx = pos >> 1;
        if (pos < 8) a->regs[0x20] = a->regs[0x20 + idx];
        else for (int k = 0; k < 4; k++) a->regs[0x20 + k] = a->regs[0x20 + (idx & ~3) + k];
      }
#endif
      trigger(a, ch);
    }
    break;
  }
  }
}

/* ---- passo de 4 ciclos e amostras ---- */

/* true = a saída de algum canal pode ter mudado */
static bool advance(APU *a, int n) {
  bool moved = false;
  for (int i = 0; i < 4; i++) {
    Chan *c = &a->ch[i];
    if (i == 2) {
      if (!c->on) { if (c->age < 100) c->age += n; continue; }
      int left = n;
      while (c->timer <= left) {
        left -= c->timer;
        moved = true;
        c->pos = (c->pos + 1) & 31;
        uint8_t b = a->regs[0x20 + (c->pos >> 1)];
        c->sample = (c->pos & 1) ? b & 0xF : b >> 4;
        c->timer = period_t(c, 2);
        if (c->timer < 2) c->timer = 2;
        c->age = 0;
      }
      c->timer -= left;
      c->age += left;
      continue;
    }
    if (!c->on) continue;
    c->timer -= n;
    while (c->timer <= 0) {
      moved = true;
      if (i == 3) {
        static const int div[8] = {8, 16, 32, 48, 64, 80, 96, 112};
        uint8_t nr43 = a->regs[NR43];
        c->timer += div[nr43 & 7] << (nr43 >> 4);
        if ((nr43 >> 4) < 14) {
          int x = (c->lfsr & 1) ^ ((c->lfsr >> 1) & 1);
          c->lfsr = (c->lfsr >> 1) | (x << 14);
          if (nr43 & 8) c->lfsr = (c->lfsr & ~0x40) | (x << 6);
        }
      } else {
        int p = period_t(c, i);
        c->timer += p > 0 ? p : 4;
        c->pos = (c->pos + 1) & 7;
      }
    }
  }
  return moved;
}

/* A mistura: a soma dos canais de cada lado (0 a 15 cada um) vezes o volume dele (1 a 8). */
static void mix_update(APU *a) {
  int now[2] = {0, 0};
  a->dirty = false;
  if (a->power) {
    uint8_t nr50 = a->regs[NR50], nr51 = a->regs[NR51];
    for (int i = 0; i < 4; i++) {
      int s = ch_out(a, i);
      if (nr51 & (0x10 << i)) now[0] += s;
      if (nr51 & (1 << i)) now[1] += s;
    }
    now[0] *= ((nr50 >> 4) & 7) + 1;
    now[1] *= (nr50 & 7) + 1;
  }
  for (int c = 0; c < 2; c++) {
    if (now[c] == a->lev[c]) continue;
    /* ganho escolhido para o nível do mGBA na mesma cena (RMS 0,31 -> 1,0 e pico de 28.951 de 32.767 no título do Red) */
    band_add(&a->band, c, (float)(now[c] - a->lev[c]) * (46200.0f / 480), (float)a->sample_acc / T_HZ);
    a->lev[c] = now[c];
  }
}

void apu_tick(GB *g) {
  APU *a = &g->apu;
  if (a->dirty) mix_update(a);
  bool moved = a->power && advance(a, 4);
  a->sample_acc += SAMPLE_RATE * 4;
  if (a->sample_acc >= T_HZ) {
    a->sample_acc -= T_HZ;
    int16_t *o = a->nbuf < 2048 ? &a->buf[a->nbuf++ * 2] : NULL;
    float d[2];
    band_take(&a->band, d);
    for (int c = 0; c < 2; c++) { /* a soma dos degraus, com um passa-alta que tira o nível contínuo, como o capacitor de saída do aparelho */
      float v = d[c] + 0.996f * a->hp[c];
      if (fabsf(v) < 1e-6f) v = 0; /* no silêncio a conta não fica presa em números minúsculos, que são lentos */
      a->hp[c] = v;
      if (o) o[c] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); /* satura em vez de estourar */
    }
  }
  if (moved) mix_update(a);
}
