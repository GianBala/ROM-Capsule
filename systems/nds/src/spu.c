#include <math.h>
#include <string.h>

#include "nds.h"

/* Som do ARM7: 16 canais (PCM8, PCM16, ADPCM, quadrada e ruído) misturados a 32,7 kHz, como no aparelho, e postos em 44,1 kHz pelo filtro de bandlimit.h. */

enum { MIX_PERIOD = 2048, OUT_HZ = 44100 };

static const int16_t STEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173,
    190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
    18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t IDX_ADJ[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static uint32_t rd32le(const uint8_t *r, int o) { uint32_t v; memcpy(&v, r + o, 4); return v; }
#define r32(o) rd32le(n->spu.raw, (o))
#define r16(o) ((uint16_t)(n->spu.raw[(o)] | n->spu.raw[(o) + 1] << 8))

void spu_reset(NDS *n) {
  band_init(0.70); /* 15,4 kHz: a mistura vai até 16,4 kHz, e o que passa daí é repetição dela */
  memset(&n->spu, 0, sizeof n->spu);
  n->spu.raw[0x105] = 0x02; /* SOUNDBIAS = 0x200, como o BIOS deixa */
  n->ev[EV_SPU] = MIX_PERIOD;
}

/* o filtro passa-altas tira a média do sinal: perto do fundo de escala a diferença passa do limite, e converter sem prender daria a volta (estalo) */
static int16_t clip16(double v) { return v > 32767.0 ? 32767 : v < -32768.0 ? -32768 : (int16_t)v; }

static int64_t period_of(NDS *n, int ch) { return (int64_t)(0x10000 - r16(ch * 16 + 8)) * 4; }

static void chan_start(NDS *n, int ch) {
  SpuChan *c = &n->spu.ch[ch];
  uint32_t cnt = r32(ch * 16);
  c->on = true;
  c->pos = 0;
  c->acc = period_of(n, ch);
  c->cur = 0;
  c->lfsr = 0x7FFF;
  c->psg_pos = 0;
  int fmt = (cnt >> 29) & 3;
  c->start_delay = fmt == 3 ? 0 : fmt == 2 ? 10 : 2;
  if (fmt == 2) {
    uint32_t sad = r32(ch * 16 + 4) & 0x7FFFFFC;
    c->adpcm_pred = (int16_t)bus7_rd16(n, sad);
    c->adpcm_idx = bus7_rd8(n, sad + 2) & 0x7F;
    if (c->adpcm_idx > 88) c->adpcm_idx = 88;
    c->pos = 8;
    c->adpcm_hdr_done = 0;
  }
}

static void chan_advance(NDS *n, int ch) {
  SpuChan *c = &n->spu.ch[ch];
  uint32_t cnt = r32(ch * 16);
  int fmt = (cnt >> 29) & 3, rep = (cnt >> 27) & 3;
  uint32_t sad = r32(ch * 16 + 4) & 0x7FFFFFC, pnt = r16(ch * 16 + 0xA), len = r32(ch * 16 + 0xC) & 0x3FFFFF;
  if (c->start_delay > 0 && fmt != 3) { c->start_delay--; return; }
  if (fmt == 3) {
    if (ch >= 8 && ch <= 13) {
      int duty = (cnt >> 24) & 7;
      c->cur = (duty != 7 && c->psg_pos >= 7 - duty) ? 0x7FFF : -0x7FFF; /* o trecho alto fica no fim do período */
      c->psg_pos = (c->psg_pos + 1) & 7;
    } else if (ch >= 14) {
      bool carry = c->lfsr & 1;
      c->lfsr >>= 1;
      if (carry) { c->lfsr ^= 0x6000; c->cur = -0x7FFF; } else c->cur = 0x7FFF;
    } else c->cur = 0;
    return;
  }
  uint32_t total;
  if (fmt == 0) total = (pnt + len) * 4;
  else if (fmt == 1) total = (pnt + len) * 2;
  else total = (pnt + len) * 8;
  if (c->pos >= total) {
    if (rep == 1) {
      c->pos = pnt * (fmt == 0 ? 4 : fmt == 1 ? 2 : 8);
      if (fmt == 2) { c->adpcm_pred = c->adpcm_loop_pred; c->adpcm_idx = c->adpcm_loop_idx; }
    } else if (rep == 2) {
      c->on = false;
      n->spu.raw[ch * 16 + 3] &= 0x7F;
      c->cur = 0;
      return;
    } else {
      c->cur = 0;
      return;
    }
  }
  if (fmt == 0) c->cur = (int32_t)(int8_t)bus7_rd8(n, sad + c->pos++) * 256;
  else if (fmt == 1) c->cur = (int16_t)bus7_rd16(n, sad + c->pos++ * 2);
  else {
    if (c->pos == pnt * 8) { c->adpcm_loop_pred = c->adpcm_pred; c->adpcm_loop_idx = c->adpcm_idx; }
    uint8_t b = (uint8_t)bus7_rd8(n, sad + c->pos / 2);
    int nib = (c->pos & 1) ? b >> 4 : b & 15;
    c->pos++;
    int step = STEP[c->adpcm_idx];
    int diff = step >> 3;
    if (nib & 1) diff += step >> 2;
    if (nib & 2) diff += step >> 1;
    if (nib & 4) diff += step;
    c->adpcm_pred += (nib & 8) ? -diff : diff;
    if (c->adpcm_pred > 32767) c->adpcm_pred = 32767;
    if (c->adpcm_pred < -32767) c->adpcm_pred = -32767;
    c->adpcm_idx += IDX_ADJ[nib & 7];
    if (c->adpcm_idx < 0) c->adpcm_idx = 0;
    if (c->adpcm_idx > 88) c->adpcm_idx = 88;
    c->cur = c->adpcm_pred;
  }
}

/* O canal 1 dá o período da captura 0 e o canal 3 o da captura 1: o mesmo registrador de timer, recarregado a cada amostra gravada. */
static void cap_flush(NDS *n, int i) {
  SpuCap *c = &n->spu.cap[i];
  uint32_t dad = r32(0x110 + 8 * i) & 0x07FFFFFC, len = (uint32_t)(r16(0x114 + 8 * i)) << 2;
  if (!len) len = 4;
  for (int k = 0; k < 4; k++) {
    uint32_t w;
    memcpy(&w, c->fifo + 4 * c->rpos, 4);
    bus7_wr32(n, dad + c->woff, w);
    c->rpos = (c->rpos + 1) & 3;
    c->level = c->level >= 4 ? c->level - 4 : 0;
    c->woff += 4;
    if (c->woff >= len) { c->woff = 0; break; }
  }
}

static void cap_run(NDS *n, int i, int32_t sample) {
  SpuCap *c = &n->spu.cap[i];
  if (!(c->cnt & 0x80)) return;
  uint32_t reload = r16(0x18 + 0x20 * i), len = (uint32_t)(r16(0x114 + 8 * i)) << 2;
  if (!len) len = 4;
  bool b8 = c->cnt & 8;
  uint32_t size = b8 ? 1 : 2;
  c->timer += MIX_PERIOD / 4; /* o timer do som anda a cada 4 ciclos do ARM9 */
  while (c->timer >> 16) {
    c->timer = reload + (c->timer - 0x10000);
    if (b8) c->fifo[c->wpos] = (uint8_t)(sample >> 8);
    else { int16_t v = (int16_t)sample; memcpy(c->fifo + c->wpos, &v, 2); }
    c->wpos = (c->wpos + size) & 15;
    c->level += size;
    if (c->level >= 16) cap_flush(n, i);
    c->pos += size;
    if (c->pos >= len) {
      if (c->level >= 4) cap_flush(n, i);
      if (c->cnt & 4) { c->cnt &= 0x7F; n->spu.raw[0x108 + i] = c->cnt; return; } /* uma vez só */
      c->pos = 0;
    }
  }
}

void spu_tick(NDS *n, int64_t when) {
  Spu *s = &n->spu;
  n->ev[EV_SPU] = when + MIX_PERIOD;
  uint16_t scnt = r16(0x100);
  int64_t lsum = 0, rsum = 0;
  if (scnt & 0x8000) {
    int64_t lmix = 0, rmix = 0;
    int64_t out[4] = {0, 0, 0, 0}; /* saída dos canais 1 e 3 (antes do pan) e o pan de cada um, para a saída direta */
    int pan13[2] = {0, 0};
    for (int ch = 0; ch < 16; ch++) {
      SpuChan *c = &s->ch[ch];
      if (!c->on) continue;
      uint32_t cnt = r32(ch * 16);
      int fmt = (cnt >> 29) & 3;
      if (fmt != 3 && (((r32(ch * 16 + 0xC) & 0x1FFFFF) + r16(ch * 16 + 0xA)) << 2) < 16) continue; /* dado de menos de 16 bytes: o canal fica mudo e parado */
      if (c->key_on) { chan_start(n, ch); c->key_on = false; }
      int64_t per = period_of(n, ch);
      if (per < 4) per = 4;
      c->acc -= MIX_PERIOD;
      while (c->acc <= 0 && c->on) { c->acc += per; chan_advance(n, ch); }
      cnt = r32(ch * 16);
      int vol = cnt & 127, shift = (cnt >> 8) & 3, pan = (cnt >> 16) & 127;
      static const int VS[4] = {4, 3, 2, 0}; /* o divisor 1, 2, 4 ou 16 vira um deslocamento à esquerda, sem perder bits */
      if (vol == 127) vol = 128;
      if (pan == 127) pan = 128;
      int64_t v = (int64_t)c->cur * (1 << VS[shift]) * vol; /* multiplicação: deslocar um valor negativo à esquerda é indefinido */
      if (ch == 1 || ch == 3) { out[ch / 2] = v; pan13[ch / 2] = pan; }
      if ((ch == 1 && (scnt & 0x1000)) || (ch == 3 && (scnt & 0x2000))) continue; /* fora da mistura: o canal só sai pela saída direta ou pela captura */
      lmix += (v * (128 - pan)) >> 10;
      rmix += (v * pan) >> 10;
    }
    /* captura de som: grava a mistura, antes do volume geral */
    { int64_t cl = lmix >> 8, cr = rmix >> 8;
      cap_run(n, 0, cl > 32767 ? 32767 : cl < -32768 ? -32768 : (int32_t)cl);
      cap_run(n, 1, cr > 32767 ? 32767 : cr < -32768 ? -32768 : (int32_t)cr); }
    /* a saída de cada lado é a mistura, o canal 1, o canal 3 ou os dois (o canal direto pesa o mesmo que pesaria na mistura) */
    switch (scnt & 0x0300) {
    case 0x0000: lsum = lmix; break;
    case 0x0100: lsum = (out[0] * (128 - pan13[0])) >> 10; break;
    case 0x0200: lsum = (out[1] * (128 - pan13[1])) >> 10; break;
    default: lsum = ((out[0] * (128 - pan13[0])) >> 10) + ((out[1] * (128 - pan13[1])) >> 10); break;
    }
    switch (scnt & 0x0C00) {
    case 0x0000: rsum = rmix; break;
    case 0x0400: rsum = (out[0] * pan13[0]) >> 10; break;
    case 0x0800: rsum = (out[1] * pan13[1]) >> 10; break;
    default: rsum = ((out[0] * pan13[0]) >> 10) + ((out[1] * pan13[1]) >> 10); break;
    }
    int mv = scnt & 127;
    if (mv == 127) mv = 128;
    lsum = ((lsum * mv) >> 7) >> 8;
    rsum = ((rsum * mv) >> 7) >> 8;
  }
  /* SOUNDBIAS soma o nível de repouso (0x200 não muda nada); o alto-falante desligado no POWCNT2 dá silêncio */
  int64_t bias = ((int64_t)(r16(0x104) & 0x3FF) << 6) - 0x8000;
  lsum += bias;
  rsum += bias;
  if (!(n->powcnt2 & 1)) lsum = rsum = 0;
  if (lsum > 32767) lsum = 32767;
  if (lsum < -32768) lsum = -32768;
  if (rsum > 32767) rsum = 32767;
  if (rsum < -32768) rsum = -32768;
  /* de 32,7 kHz para 44,1 kHz: cada amostra da mistura entra no filtro no instante dela, com o peso das amostras de saída que ela cobre */
  double step = (double)OUT_HZ / ((double)ARM9_HZ / MIX_PERIOD); /* saídas por amostra nativa */
  s->rs_phase += step;
  while (s->rs_phase >= 1.0) {
    s->rs_phase -= 1.0;
    float o[2];
    band_take(&s->band, o);
    double l = o[0], r = o[1];
    /* filtro passa-altas leve contra nível constante */
    s->hp_l += (float)(l - s->hp_l) * 0.0005f;
    s->hp_r += (float)(r - s->hp_r) * 0.0005f;
    if (s->nbuf < 4096) {
      s->buf[2 * s->nbuf] = clip16(l - s->hp_l);
      s->buf[2 * s->nbuf + 1] = clip16(r - s->hp_r);
      s->nbuf++;
    }
  }
  band_add(&s->band, 0, (float)((double)lsum * step), (float)s->rs_phase);
  band_add(&s->band, 1, (float)((double)rsum * step), (float)s->rs_phase);
}

uint32_t spu_read(NDS *n, uint32_t off, int size) {
  uint32_t v = 0;
  for (int i = 0; i < size && off + i < sizeof n->spu.raw; i++) {
    uint8_t b = n->spu.raw[off + i];
    if (off + i < 0x100 && ((off + i) & 15) == 3) b = (b & 0x7F) | (n->spu.ch[(off + i) >> 4].on ? 0x80 : 0);
    v |= (uint32_t)b << (8 * i);
  }
  return v;
}

void spu_write(NDS *n, uint32_t off, uint32_t v, int size) {
  for (int i = 0; i < size && off + i < sizeof n->spu.raw; i++) {
    uint32_t o = off + i;
    uint8_t b = (uint8_t)(v >> (8 * i));
    if (o < 0x100 && (o & 15) == 3) {
      int ch = o >> 4;
      bool was = n->spu.raw[o] & 0x80;
      n->spu.raw[o] = b;
      if (!was && (b & 0x80)) { n->spu.ch[ch].on = true; n->spu.ch[ch].key_on = true; }
      else if (was && !(b & 0x80)) { n->spu.ch[ch].on = false; n->spu.ch[ch].key_on = false; }
    } else if (o == 0x108 || o == 0x109) { /* SNDCAPxCNT: o bit 7 liga e começa do início; o bit 0 (somar o canal) só vale ligado */
      SpuCap *c = &n->spu.cap[o - 0x108];
      if ((b & 0x80) && !(c->cnt & 0x80)) {
        c->timer = r16(0x18 + 0x20 * (o - 0x108));
        c->pos = c->wpos = c->rpos = c->woff = c->level = 0;
      }
      b &= 0x8F;
      if (!(b & 0x80)) b &= ~1;
      c->cnt = b;
      n->spu.raw[o] = b;
    } else n->spu.raw[o] = b;
  }
}
