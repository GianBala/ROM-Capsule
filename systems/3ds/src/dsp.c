/* DSP do 3DS em alto nível: o jogo fala com ele por duas regiões de 0x8000 bytes na RAM do DSP (0x1FF50000 e 0x1FF70000) e pelo evento do pipe de áudio.
 * A cada 160 amostras (32728,5 Hz, uns 4,9 ms) o "DSP" lê a região atual (a de contador de quadros maior), aplica o que o jogo mudou (cada campo
 * tem a sua flag de "sujo"), gera 160 amostras de cada uma das 24 fontes (PCM8, PCM16 e ADPCM, fila de buffers, laços, interpolação linear), mistura
 * com os ganhos, aplica o volume mestre e escreve o estado e as amostras na outra região, cujo contador sobe para a frente do da atual.
 * O layout das estruturas e o protocolo vêm da documentação pública (3dbrew: DSP Memory Region) e de medições do que os jogos escrevem. Os filtros
 * de cada fonte (um polo e biquad) estão feitos; os efeitos (eco e reverberação) e o compressor não: eles recebem som pelos barramentos auxiliares e,
 * nos 6.000 primeiros quadros dos 8 jogos, nenhuma fonte tem ganho neles (dsp_report, PN_DSPSTAT). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "n3ds.h"

enum { NSRC = 24, TICK_SAMPLES = 160 };
enum { REG0 = 0x50000, REG1 = 0x70000 };                               /* deslocamentos das duas regiões na RAM do DSP */
enum { O_FRAME = 0x7FFE, O_CFG = 0x3D24, O_STATUS = 0x0D00, O_ADPCM = 0x4F24, O_DSPCFG = 0x2860, O_DSPSTATUS = 0x0800, O_FINAL = 0x0A80 };
enum { CFG_SIZE = 192, STATUS_SIZE = 12, ADPCM_SIZE = 32, BUF_SIZE = 20 };
/* bits de "sujo" da configuração de uma fonte */
enum { D_FORMAT = 1u << 0, D_CHANNELS = 1u << 1, D_ADPCM_COEF = 1u << 2, D_PARTIAL_EMB = 1u << 3, D_PARTIAL_RESET = 1u << 4, D_ENABLE = 1u << 16, D_INTERP = 1u << 17, D_RATE = 1u << 18,
       D_QUEUE = 1u << 19, D_LOOP = 1u << 20, D_PLAYPOS = 1u << 21, D_FILT_EN = 1u << 22, D_FILT_SIMPLE = 1u << 23, D_FILT_BIQUAD = 1u << 24, D_GAIN0 = 1u << 25, D_GAIN1 = 1u << 26, D_GAIN2 = 1u << 27, D_SYNC = 1u << 28, D_RESET = 1u << 29, D_EMBEDDED = 1u << 30 };

typedef struct { uint32_t paddr, len; uint8_t ps; int16_t yn1, yn2; bool adpcm_dirty, looping; uint16_t id; bool from_queue, has_played; uint32_t start_pos; } DBuf; /* from_queue: veio da fila (e não do buffer embutido); has_played: já tocou uma vez (a repetição de um laço) */

typedef struct {
  bool enabled, active;           /* enabled: o jogo ligou; active: há buffer em reprodução */
  int channels, codec;            /* 1 ou 2 canais; 0 = PCM8, 1 = PCM16, 2 = ADPCM */
  float gain[3][4];
  float rate;
  uint16_t sync_count, buf_id, last_buf_id; /* o buffer que toca e o último que terminou (0 enquanto a fila anda; vale o id do último quando ela esvazia) */
  bool buf_changed;
  DBuf q[32]; int qn;             /* fila de buffers esperando */
  DBuf cur;                       /* o que está tocando */
  uint32_t pos;                   /* amostras já consumidas do buffer atual */
  int16_t coef[16];
  int16_t yn1, yn2; uint8_t ps;   /* estado do ADPCM */
  int16_t s0[2], s1[2];           /* as duas últimas amostras (para a interpolação) */
  double phase;
  const uint8_t *mem;             /* dados do buffer atual no host */
  int16_t dec[2][14]; int dec_n, dec_k; /* amostras ADPCM decodificadas do quadro atual */
  uint16_t filt_en;               /* filtros ligados (+58 da configuração): bit 0 o simples (um polo, Q15), bit 1 o biquad (Q14) */
  int16_t sf_b0, sf_a1;           /* simples (+60 e +62): y = (b0 * x + a1 * y1) >> 15 */
  int16_t bq[5];                  /* biquad (+64 a +72), nesta ordem na memória: a2, a1, b2, b1, b0; y = (b0 * x + b1 * x1 + b2 * x2 + a1 * y1 + a2 * y2) >> 14 */
  int32_t sf_y1[2], bq_x1[2], bq_x2[2], bq_y1[2], bq_y2[2]; /* o estado de cada canal */
} Src;

typedef struct Dsp Dsp;
struct Dsp {
  Src src[NSRC];
  int16_t ring[2 * 32768];
  uint32_t rpos, wpos;
  /* medição do que os jogos usam e o DSP não faz (dsp_report): quantas vezes cada bit "sujo" da configuração geral e da de uma fonte veio ligado, e as fontes ativas com ganho nos barramentos auxiliares */
  uint64_t st_ticks, st_cfg_bit[32], st_src_bit[32], st_active, st_aux1, st_aux2, st_filt[4]; /* st_filt: o campo de filtros ligados (bit 0 simples, bit 1 biquad) quando a configuração do filtro veio suja */
};

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
/* os campos de 32 bits das estruturas compartilhadas do DSP (endereço e tamanho dos buffers, posição) guardam as duas metades de 16 bits trocadas ("u32_dsp"): o endereço
 * físico 0x235398A0 aparece na memória como 0x98A02353. Lidos como inteiros comuns, os endereços saíam inválidos e os buffers de som dos jogos eram descartados. */
static uint32_t swap_halves(uint32_t v) { return (v << 16) | (v >> 16); }
static uint32_t rd32d(const uint8_t *p) { return swap_halves(rd32(p)); }
static void wr32d(uint8_t *p, uint32_t v) { wr32(p, swap_halves(v)); }
static float rdf(const uint8_t *p) { uint32_t v = rd32(p); float f; memcpy(&f, &v, 4); return f; }

/* os buffers de áudio vêm como o SDK dos jogos calcula: físico (0x20000000), ou o endereço virtual da memória linear; os dois caem no mesmo lugar */
static const uint8_t *audio_mem(N3DS *n, uint32_t a, uint32_t len) {
  if (a >= 0x14000000u && a < 0x1C000000u && mem_is_mapped(n, a)) a += 0x0C000000u;
  if (a >= 0x20000000u && (uint64_t)a - 0x20000000u + len <= FCRAM_SIZE) return n->fcram + (a - 0x20000000u);
  return NULL;
}

/* O pipe binário (canal 3) é o "decodificador AAC" do DSP. Mensagem de 0x20 bytes: codec (u16), comando (u16), resultado (u32) e 24 bytes de dados; no pedido de decodificação os
 * dados são endereço de origem (físico), tamanho, e os endereços de saída dos canais esquerdo e direito; na resposta, taxa (0 = 48 kHz), canais, tamanho e amostras por canal.
 * Não há decodificador AAC de verdade: a inicialização e os demais comandos dão sucesso, e a decodificação devolve o quadro padrão (48 kHz, 2 canais, 1.024 amostras) com
 * silêncio nas duas saídas. Sem a resposta o jogo (o X e o Y, que usam AAC na música) esperava para sempre no primeiro pedido. */
static uint8_t *fcram_phys(N3DS *n, uint32_t a, uint32_t len) {
  if (a >= 0x20000000u && (uint64_t)a - 0x20000000u + len <= FCRAM_SIZE) return n->fcram + (a - 0x20000000u);
  return NULL;
}

void dsp_aac_request(N3DS *n, const uint8_t req[32], uint8_t resp[32]) {
  memcpy(resp, req, 32);
  uint16_t codec = rd16(req), cmd = rd16(req + 2);
  wr32(resp + 4, codec == 1 ? 0 : 1);                         /* resultado: sucesso para o decodificador AAC, erro para outro codec */
  if (codec != 1 || cmd != 1) return;                         /* Init, Shutdown, LoadState, SaveState: sucesso e o resto como no pedido */
  uint32_t size = rd32(req + 12), d0 = rd32(req + 16), d1 = rd32(req + 20);
  uint8_t *p;
  if ((p = fcram_phys(n, d0, 2048))) memset(p, 0, 2048);
  if ((p = fcram_phys(n, d1, 2048))) memset(p, 0, 2048);
  memset(resp + 8, 0, 24);
  wr32(resp + 8, 0);                                          /* taxa: 48 kHz */
  wr32(resp + 12, 2);                                         /* canais */
  wr32(resp + 16, size);
  wr32(resp + 28, 1024);                                      /* amostras por canal */
}

static int current_region(const uint8_t *r0, const uint8_t *r1) {
  uint16_t c0 = rd16(r0 + O_FRAME), c1 = rd16(r1 + O_FRAME);
  if (c0 == 0xFFFF && c1 != 0xFFFE) return 1;
  if (c1 == 0xFFFF && c0 != 0xFFFE) return 0;
  return c0 > c1 ? 0 : 1;
}

static void src_reset(Src *s) { memset(s, 0, sizeof *s); s->rate = 1.0f; }

static void queue_push(Src *s, const DBuf *b) {
  if (s->qn < 32) s->q[s->qn++] = *b;
}

static DBuf parse_buf(const uint8_t *p) { /* 20 bytes: endereço, amostras, ADPCM (6), sujo, laço, id */
  DBuf b;
  b.paddr = rd32d(p); b.len = rd32d(p + 4); b.start_pos = 0;
  b.ps = p[8]; b.yn1 = (int16_t)rd16(p + 10); b.yn2 = (int16_t)rd16(p + 12);
  b.adpcm_dirty = p[14] != 0; b.looping = p[15] != 0; b.id = rd16(p + 16);
  b.from_queue = true; b.has_played = false;
  return b;
}

static void parse_config(N3DS *n, Src *s, uint8_t *cfg, const uint8_t *coef) {
  uint32_t d = rd32(cfg);
  if (!d) return;
  for (int b = 0; b < 32; b++) if (d & (1u << b)) n->dsp->st_src_bit[b]++;
  if (d & (1u << 22)) n->dsp->st_filt[rd16(cfg + 58) & 3]++;
  if (n->trace_services && getenv("DSPDUMP") && (d & D_ENABLE)) { fprintf(stderr, "[dsp] cfg sujo=%08X:", d); for (int i = 0; i < 192; i += 4) fprintf(stderr, " %08X", rd32(cfg + i)); fputc(10, stderr); }
  if (d & D_RESET) src_reset(s);
  if (d & D_ENABLE) { s->enabled = rd16(cfg + 160) != 0; if (n->trace_services) fprintf(stderr, "[dsp] fonte %d: %s (formato %04X)", (int)(((cfg - (n->dspram + (cfg >= n->dspram + REG1 ? REG1 : REG0))) - O_CFG) / CFG_SIZE), s->enabled ? "ligada" : "desligada", rd16(cfg + 180)), fputc(10, stderr); }
  if (d & D_RATE) s->rate = rdf(cfg + 52);
  if (d & (D_FORMAT | D_CHANNELS)) {
    uint16_t f = rd16(cfg + 180);
    int ch = f & 3;
    s->channels = ch == 2 ? 2 : 1;
    s->codec = (f >> 2) & 3;
  }
  if (d & D_ADPCM_COEF) for (int i = 0; i < 16; i++) s->coef[i] = (int16_t)rd16(coef + 2 * i);
  if (d & D_FILT_EN) s->filt_en = rd16(cfg + 58) & 3;
  if (d & D_FILT_SIMPLE) { s->sf_b0 = (int16_t)rd16(cfg + 60); s->sf_a1 = (int16_t)rd16(cfg + 62); }
  if (d & D_FILT_BIQUAD) for (int i = 0; i < 5; i++) s->bq[i] = (int16_t)rd16(cfg + 64 + 2 * i);
  for (int g = 0; g < 3; g++) if (d & (D_GAIN0 << g)) for (int i = 0; i < 4; i++) s->gain[g][i] = rdf(cfg + 4 + 16 * g + 4 * i);
  if (d & D_SYNC) s->sync_count = rd16(cfg + 162);
  uint32_t play_pos = (d & D_PLAYPOS) ? rd32d(cfg + 164) : 0;
  if (d & D_EMBEDDED) {
    DBuf b;
    b.paddr = rd32d(cfg + 172); b.len = rd32d(cfg + 176); b.start_pos = play_pos; /* só o buffer embutido começa fora do início, e só se a posição veio junto */
    b.ps = cfg[182]; b.yn1 = (int16_t)rd16(cfg + 184); b.yn2 = (int16_t)rd16(cfg + 186);
    b.adpcm_dirty = (rd16(cfg + 188) & 1) != 0; b.looping = (rd16(cfg + 188) & 2) != 0; b.id = rd16(cfg + 190);
    b.from_queue = false; b.has_played = false;
    queue_push(s, &b);
  }
  if (d & D_QUEUE) {
    uint16_t dirty = rd16(cfg + 74);
    for (int i = 0; i < 4; i++) if (dirty & (1u << i)) { DBuf b = parse_buf(cfg + 76 + BUF_SIZE * i); queue_push(s, &b); }
    wr16(cfg + 74, 0);
  }
  wr32(cfg, 0);
}

/* começa o próximo buffer da fila; devolve false se não há mais nenhum */
static bool start_next(N3DS *n, Src *s) {
  if (!s->qn) { /* a fila acabou: a fonte desliga, o buffer que tocava vira o último terminado, o atual volta a 0 e o aviso de mudança sobe */
    if (s->active) { s->last_buf_id = s->buf_id; s->buf_id = 0; s->buf_changed = true; } /* (a fonte desliga em generate(), quando a última amostra sai) */
    s->active = false;
    return false;
  }
  s->cur = s->q[0];
  memmove(s->q, s->q + 1, (size_t)(--s->qn) * sizeof s->q[0]);
  uint32_t bytes = s->cur.len * (s->codec == 0 ? 1 : 2) * (uint32_t)s->channels;
  if (s->codec == 2) bytes = (s->cur.len + 13) / 14 * 8;
  s->mem = audio_mem(n, s->cur.paddr, bytes);
  s->pos = s->cur.start_pos < s->cur.len ? s->cur.start_pos : 0;
  s->dec_n = s->dec_k = 0;
  if (s->codec == 2 || s->cur.adpcm_dirty) { s->ps = s->cur.ps; s->yn1 = s->cur.yn1; s->yn2 = s->cur.yn2; }
  s->active = s->mem != NULL && s->cur.len > 0;
  s->buf_id = s->cur.id;
  s->last_buf_id = 0;
  s->buf_changed = s->cur.from_queue && !s->cur.has_played; /* só o buffer da fila, na primeira vez, avisa o jogo; o embutido e a repetição de um laço não */
  return s->active;
}

/* a próxima amostra do buffer atual, na ordem; acaba o buffer e passa ao seguinte (ou repete, se for um laço) */
static bool next_sample(N3DS *n, Src *s, int16_t out[2]) {
  while (s->active && s->pos >= s->cur.len) {
    if (s->cur.looping) { /* volta ao começo do mesmo buffer */
      s->pos = 0; s->dec_n = s->dec_k = 0;
      s->cur.has_played = true; s->last_buf_id = 0; s->buf_changed = false;
      if (s->codec == 2) { s->ps = s->cur.ps; s->yn1 = s->cur.yn1; s->yn2 = s->cur.yn2; }
    } else if (!start_next(n, s)) return false;
  }
  if (!s->active) return false;
  uint32_t k = s->pos++;
  if (s->codec == 0) {
    const uint8_t *p = s->mem + (size_t)k * (size_t)s->channels;
    out[0] = (int16_t)((int8_t)p[0] * 256);
    out[1] = s->channels == 2 ? (int16_t)((int8_t)p[1] * 256) : 0;
  } else if (s->codec == 1) {
    const uint8_t *p = s->mem + (size_t)k * 2 * (size_t)s->channels;
    out[0] = (int16_t)rd16(p);
    out[1] = s->channels == 2 ? (int16_t)rd16(p + 2) : 0;
  } else { /* ADPCM de 4 bits: cada quadro de 8 bytes traz 14 amostras */
    uint32_t fr = k / 14, idx = k % 14;
    if (idx == 0 || s->dec_n == 0) {
      /* decodifica o quadro `fr` inteiro (o estado do ADPCM só anda para a frente) */
      const uint8_t *p = s->mem + (size_t)fr * 8;
      int scale = p[0] & 15, pred = (p[0] >> 4) & 7;
      int c1 = s->coef[pred * 2], c2 = s->coef[pred * 2 + 1];
      for (int i = 0; i < 14; i++) {
        int nib = (p[1 + i / 2] >> (i & 1 ? 0 : 4)) & 15;
        if (nib >= 8) nib -= 16;
        int v = nib * (1 << scale) * 2048 + 0x400 + c1 * s->yn1 + c2 * s->yn2; /* (nib << scale) << 11; a multiplicação evita o deslocamento de um valor negativo */
        v >>= 11;
        if (v > 32767) v = 32767;
        if (v < -32768) v = -32768;
        s->dec[0][i] = (int16_t)v;
        s->yn2 = s->yn1; s->yn1 = (int16_t)v;
      }
      s->dec_n = 14;
    }
    out[0] = s->dec[0][idx];
    out[1] = 0;
  }
  return true;
}

static int32_t clamp16(int64_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int32_t)v; }

/* Os dois filtros de uma fonte, aplicados a cada canal depois da interpolação e antes dos ganhos: primeiro o simples, depois o biquad. Os formatos vêm do que os jogos escrevem (Sun e Moon
 * ligam os dois numa fonte): no simples b0 + a1 dá 32767 (ganho 1 em frequência zero, ou seja, Q15, um passa-baixas de uns 1,9 kHz); no biquad o numerador é (g, -2g, g) e a1 passa de 1,9 (só
 * cabe em Q14), um passa-altas de uns 230 Hz com polos estáveis. A ordem dos dois e o arredondamento (deslocamento aritmético, saída presa em 16 bits) não foram comparados com o Azahar. */
static void filter_sample(Src *s, int32_t x[2]) {
  for (int c = 0; c < 2; c++) {
    int32_t v = x[c];
    if (s->filt_en & 1) { v = clamp16(((int64_t)s->sf_b0 * v + (int64_t)s->sf_a1 * s->sf_y1[c]) >> 15); s->sf_y1[c] = v; }
    if (s->filt_en & 2) {
      int64_t acc = (int64_t)s->bq[4] * v + (int64_t)s->bq[3] * s->bq_x1[c] + (int64_t)s->bq[2] * s->bq_x2[c] + (int64_t)s->bq[1] * s->bq_y1[c] + (int64_t)s->bq[0] * s->bq_y2[c];
      int32_t y = clamp16(acc >> 14);
      s->bq_x2[c] = s->bq_x1[c]; s->bq_x1[c] = v; s->bq_y2[c] = s->bq_y1[c]; s->bq_y1[c] = y;
      v = y;
    }
    x[c] = v;
  }
}

/* gera TICK_SAMPLES amostras estéreo da fonte para a mistura principal e as duas auxiliares (só a principal é usada) */
static void generate(N3DS *n, Src *s, int32_t mix[TICK_SAMPLES][2]) {
  if (!s->enabled) return;
  n->dsp->st_active++;
  for (int c = 0; c < 4; c++) { if (s->gain[1][c] != 0.0f) { n->dsp->st_aux1++; break; } }
  for (int c = 0; c < 4; c++) { if (s->gain[2][c] != 0.0f) { n->dsp->st_aux2++; break; } }
  bool ending = false;
  for (int i = 0; i < TICK_SAMPLES; i++) {
    while (s->phase >= 1.0) {
      s->s0[0] = s->s1[0]; s->s0[1] = s->s1[1];
      if (!next_sample(n, s, s->s1)) { s->s1[0] = s->s1[1] = 0; ending = true; } /* acabou: o que ainda está na interpolação sai antes de desligar */
      s->phase -= 1.0;
    }
    float t = (float)s->phase;
    float l = (float)s->s0[0] + ((float)s->s1[0] - (float)s->s0[0]) * t, r = (float)s->s0[1] + ((float)s->s1[1] - (float)s->s0[1]) * t;
    if (s->filt_en) { int32_t x[2] = {(int32_t)lroundf(l), (int32_t)lroundf(r)}; filter_sample(s, x); l = (float)x[0]; r = (float)x[1]; }
    mix[i][0] += (int32_t)(l * s->gain[0][0] + r * s->gain[0][2]);
    mix[i][1] += (int32_t)(l * s->gain[0][1] + r * s->gain[0][3]);
    s->phase += s->rate > 0 ? s->rate : 1.0f;
    if (ending) { s->enabled = false; return; }
  }
}

void dsp_tick(N3DS *n) {
  if (!n->dsp_on || !n->dspram) return;
  if (!n->dsp) { n->dsp = calloc(1, sizeof(Dsp)); if (!n->dsp) return; for (int i = 0; i < NSRC; i++) src_reset(&n->dsp->src[i]); }
  Dsp *d = n->dsp;
  uint8_t *r0 = n->dspram + REG0, *r1 = n->dspram + REG1;
  int cur = current_region(r0, r1);
  uint8_t *rd = cur ? r1 : r0, *wr = cur ? r0 : r1;
  /* O DSP lê a configuração da região mais recente (a de contador maior, a que o jogo publicou), escreve a saída na outra e processa TODAS as fontes a cada tick, o jogo tenha ou não
   * publicado uma região nova. Ele não mexe no contador de quadros: quem o incrementa é o jogo, ao escrever a configuração do próximo quadro na região que o DSP acabou de preencher
   * (era o que este código fazia ao contrário: escrevia contador + 1 na saída, que virava a região "atual" no tick seguinte, e nos ticks sem região nova devolvia silêncio sem avançar as
   * fontes; o jogo respondia a cada dois ticks e perdia os avisos de troca de buffer, e a música em AAC do X e do Y parava). */
  static int32_t mix[TICK_SAMPLES][2];
  memset(mix, 0, sizeof mix);
  d->st_ticks++;
  { uint32_t cd = rd32(rd + O_DSPCFG); for (int b = 0; b < 32; b++) if (cd & (1u << b)) d->st_cfg_bit[b]++; }
  for (int i = 0; i < NSRC; i++) {
    Src *s = &d->src[i];
    parse_config(n, s, rd + O_CFG + CFG_SIZE * i, rd + O_ADPCM + ADPCM_SIZE * i);
    if (s->enabled && !s->active && s->qn) { start_next(n, s); s->phase = 1.0; }
    bool was_enabled = s->enabled;
    if (s->enabled && s->active) generate(n, s, mix);
    (void)was_enabled;
    uint8_t *st = wr + O_STATUS + STATUS_SIZE * i;
    if (n->trace_services && getenv("DSPSTAT") && i < 2) fprintf(stderr, "[dsp] estado fonte %d: ligada=%d ativa=%d fila=%d id=%u ultimo=%u aviso=%d pos=%u buf=%08X len=%u canais=%d codec=%d mem=%d", i, s->enabled, s->active, s->qn, s->buf_id, s->last_buf_id, s->buf_changed, s->pos, s->cur.paddr, s->cur.len, s->channels, s->codec, s->mem != NULL), fputc(10, stderr);
    st[0] = (s->enabled && s->active) ? 1 : 0;
    st[1] = s->buf_changed ? 1 : 0;
    wr16(st + 2, s->sync_count);
    wr32d(st + 4, s->pos);                             /* amostras já consumidas do buffer atual */
    wr16(st + 8, s->buf_id);
    wr16(st + 10, s->last_buf_id);
    s->buf_changed = false;
  }
  float vol = rdf(rd + O_DSPCFG + 4);
  if (!(vol > 0.0f && vol <= 4.0f)) vol = 1.0f;
  int16_t out[2 * TICK_SAMPLES];
  for (int i = 0; i < TICK_SAMPLES; i++) {
    for (int c = 0; c < 2; c++) {
      int32_t v = (int32_t)((float)mix[i][c] * vol);
      if (v > 32767) v = 32767;
      if (v < -32768) v = -32768;
      out[2 * i + c] = (int16_t)v;
      wr16(wr + O_FINAL + 2 * i + 320 * c, (uint16_t)(int16_t)v);
    }
  }
  memset(wr + O_DSPSTATUS, 0, 32);
  for (int i = 0; i < TICK_SAMPLES; i++) { uint32_t k = (d->wpos + (uint32_t)i) & 32767; d->ring[2 * k] = out[2 * i]; d->ring[2 * k + 1] = out[2 * i + 1]; }
  d->wpos += TICK_SAMPLES;
  if (n->dsp_pipe_ev[2]) kobj_signal(n, n->dsp_pipe_ev[2]);
}

int n3ds_take_audio(N3DS *n, int16_t *out, int max_frames) {
  Dsp *d = n->dsp;
  if (!d) return 0;
  int avail = (int)(d->wpos - d->rpos);
  if (avail > 32768) { d->rpos = d->wpos - 32768; avail = 32768; } /* quem consome atrasou demais: descarta o mais antigo */
  int k = avail < max_frames ? avail : max_frames;
  if (!out) { d->rpos += (uint32_t)avail; return 0; }
  for (int i = 0; i < k; i++) { uint32_t p = (d->rpos + (uint32_t)i) & 32767; out[2 * i] = d->ring[2 * p]; out[2 * i + 1] = d->ring[2 * p + 1]; }
  d->rpos += (uint32_t)k;
  return k;
}

void dsp_free(N3DS *n) { free(n->dsp); n->dsp = NULL; }

/* o que o jogo pediu ao DSP além da mistura principal: bits "sujos" da configuração geral e das fontes (por bit, em quantas leituras vieram ligados) e fontes ativas com ganho nos
 * dois barramentos auxiliares e os filtros ligados (campo em +58 da configuração da fonte); os efeitos (bits 8 a 13 da configuração geral: mixers auxiliares, atraso e reverberação) não são feitos */
void dsp_report(const N3DS *n, FILE *f) {
  const Dsp *d = n->dsp;
  if (!d) { fprintf(f, "dsp: nunca rodou\n"); return; }
  fprintf(f, "dsp: %llu ticks, fontes ativas %llu (com ganho no auxiliar 1: %llu, no 2: %llu)\n", (unsigned long long)d->st_ticks, (unsigned long long)d->st_active, (unsigned long long)d->st_aux1, (unsigned long long)d->st_aux2);
  fprintf(f, "dsp: configuração geral, bits sujos:");
  for (int b = 0; b < 32; b++) if (d->st_cfg_bit[b]) fprintf(f, " %d=%llu", b, (unsigned long long)d->st_cfg_bit[b]);
  fputc(10, f);
  fprintf(f, "dsp: configuração das fontes, bits sujos:");
  for (int b = 0; b < 32; b++) if (d->st_src_bit[b]) fprintf(f, " %d=%llu", b, (unsigned long long)d->st_src_bit[b]);
  fputc(10, f);
  fprintf(f, "dsp: filtros ligados (campo em +58) quando a configuração dos filtros veio suja: nenhum=%llu simples=%llu biquad=%llu os dois=%llu", (unsigned long long)d->st_filt[0], (unsigned long long)d->st_filt[1], (unsigned long long)d->st_filt[2], (unsigned long long)d->st_filt[3]);
  fputc(10, f);
}
