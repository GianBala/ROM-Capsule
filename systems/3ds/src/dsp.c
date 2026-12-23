/* DSP do 3DS em alto nível: o jogo fala com ele por duas regiões de 0x8000 bytes na RAM do DSP (0x1FF50000 e 0x1FF70000) e pelo evento do pipe de áudio.
 * A cada 160 amostras (32728,5 Hz, uns 4,9 ms) cada uma das 24 fontes toca (PCM8, PCM16 ou ADPCM; buffer embutido, fila de quatro e laços; interpolação polifásica, linear ou nenhuma;
 * filtros), as três misturas de quatro canais são somadas com os ganhos em rampa e o mixer final dá o som (barramentos auxiliares, traseiros, volume, corte suave). A configuração é lida da
 * região atual (a de contador maior; cada campo tem a sua flag de "sujo") e o estado e as amostras vão para a outra.
 * O layout e o protocolo vêm da documentação pública (3dbrew: DSP Memory Region) e de medições do que os jogos escrevem; o comportamento fino (o que cada flag faz, a ordem das coisas, os
 * arredondamentos) foi conferido lendo o DSP do Azahar, que o mediu em console. Não há eco, reverberação, compressor nem o processamento surround: o dsp_report (PN_DSPSTAT) conta quem os pede. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aac.h"
#include "n3ds.h"

enum { NSRC = 24, TICK_SAMPLES = 160 };
enum { REG0 = 0x50000, REG1 = 0x70000 };                               /* deslocamentos das duas regiões na RAM do DSP */
enum { O_FRAME = 0x7FFE, O_CFG = 0x3D24, O_STATUS = 0x0D00, O_ADPCM = 0x4F24, O_DSPCFG = 0x2860, O_DSPSTATUS = 0x0800, O_FINAL = 0x0A80,
       O_AUX = 0x2860 + 196 };
enum { CFG_SIZE = 192, STATUS_SIZE = 12, ADPCM_SIZE = 32, BUF_SIZE = 20 };
/* bits de "sujo" da configuração de uma fonte */
enum { D_FORMAT = 1u << 0, D_CHANNELS = 1u << 1, D_ADPCM_COEF = 1u << 2, D_PARTIAL_EMB = 1u << 3, D_PARTIAL_RESET = 1u << 4, D_ENABLE = 1u << 16, D_INTERP = 1u << 17, D_RATE = 1u << 18,
       D_QUEUE = 1u << 19, D_LOOP = 1u << 20, D_PLAYPOS = 1u << 21, D_FILT_EN = 1u << 22, D_FILT_SIMPLE = 1u << 23, D_FILT_BIQUAD = 1u << 24, D_GAIN0 = 1u << 25, D_GAIN1 = 1u << 26, D_GAIN2 = 1u << 27, D_SYNC = 1u << 28, D_RESET = 1u << 29, D_EMBEDDED = 1u << 30 };

typedef struct { uint32_t paddr, len, start; int16_t yn1, yn2; bool adpcm_dirty, looping, has_start; uint16_t id; } DBuf;

enum { FIX24 = 1 << 24 };

typedef struct {
  bool enabled;                   /* a fonte toca */
  int channels, codec;            /* 1 ou 2 canais; 0 = PCM8, 1 = PCM16, 2 = ADPCM */
  uint16_t gain[3][4], played[3][4]; /* Q15: o que o jogo pediu e o que já soa (a diferença entra em rampa ao longo de um tick) */
  bool fade_in;                   /* o primeiro tick também sobe em rampa */
  uint32_t step;                  /* amostras da fonte por amostra de saída, 8.24 */
  uint8_t interp, table;          /* 0 = polifásica (com a tabela), 1 = linear, 2 = nenhuma */
  uint16_t sync_count, buf_id, last_buf_id; /* o buffer que toca e o último que terminou */
  bool buf_changed;
  DBuf q[4]; uint8_t filled, next; /* a fila: quatro lugares, os ocupados (um bit cada) e o próximo a tocar */
  DBuf emb; bool emb_pending;     /* o buffer embutido na configuração, que entra no lugar do atual */
  DBuf cur; bool cur_queued;      /* o que está tocando, e se veio da fila */
  uint32_t rd;                    /* a próxima amostra a ler do buffer atual */
  int16_t h[4][2];                /* a janela do interpolador: três amostras passadas e a próxima */
  bool held, held_prev;           /* a próxima já foi lida; e se ela ainda é do buffer anterior */
  uint32_t frac;                  /* a posição entre h[1] e h[2], 8.24 */
  int16_t coef[16];
  int16_t yn1, yn2;               /* estado do ADPCM */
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
  uint64_t st_ticks, st_cfg_bit[32], st_src_bit[32], st_active, st_aux1, st_aux2, st_filt[4], st_interp[3]; /* st_filt: o campo de filtros ligados (bit 0 simples, bit 1 biquad) quando a configuração do filtro veio suja */
  uint16_t master, aux_volume[2]; /* Q15 */
  bool aux_on[2], soft_clip;      /* os barramentos auxiliares que passam pelo jogo; o corte suave */
  uint16_t out_format;            /* 0 = mono, 1 = estéreo, 2 = surround (aqui sai como estéreo) */
  int32_t rear;                   /* quanto dos canais traseiros entra na saída, Q15 */
  bool has_poly;
  int16_t poly[3][128][4];        /* os filtros da interpolação polifásica, lidos do firmware do DSP que o jogo carrega (dsp_load_component) */
  Aac *aac;                       /* o decodificador do pipe binário, criado no primeiro pedido */
  uint64_t st_aac, st_aac_bad;    /* quadros AAC decodificados e pedidos recusados */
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

/* os endereços que o jogo entrega ao DSP são físicos, e o som mora na FCRAM */
static uint8_t *fcram_phys(N3DS *n, uint32_t a, uint32_t len) {
  if (a >= PA_FCRAM && (uint64_t)a - PA_FCRAM + len <= FCRAM_SIZE) return n->fcram + (a - PA_FCRAM);
  return NULL;
}

static void src_reset(Src *s) { memset(s, 0, sizeof *s); s->channels = 1; s->step = FIX24; }

static Dsp *dsp_get(N3DS *n) { /* o estado do DSP nasce no primeiro uso; NULL só sem memória */
  if (!n->dsp && (n->dsp = calloc(1, sizeof(Dsp)))) {
    for (int i = 0; i < NSRC; i++) src_reset(&n->dsp->src[i]);
    n->dsp->out_format = 1;
  }
  return n->dsp;
}

/* O pipe binário (canal 3) é o decodificador AAC do DSP: as músicas do X e do Y passam por ele (nos outros seis jogos nenhum pedido apareceu até agora). Mensagem de 0x20 bytes: codec (u16), comando (u16),
 * resultado (u32) e 24 bytes de dados. No pedido de decodificação os dados são o endereço físico da origem (um ou mais quadros ADTS), o tamanho e as saídas dos canais esquerdo e direito;
 * na resposta, taxa (0 = 48 kHz, 1 = 44,1 kHz ... 8 = 8 kHz), canais, tamanho e amostras por canal. Um pedido que não dá para decodificar é respondido com um quadro de silêncio: sem resposta
 * o jogo esperaria para sempre. */
void dsp_aac_request(N3DS *n, const uint8_t req[32], uint8_t resp[32]) {
  memcpy(resp, req, 32);
  uint16_t codec = rd16(req), cmd = rd16(req + 2);
  wr32(resp + 4, codec == 1 ? 0 : 1);                         /* resultado: sucesso para o decodificador AAC, erro para outro codec */
  Dsp *d = codec == 1 ? dsp_get(n) : NULL;
  if (d && cmd != 1 && d->aac) aac_reset(d->aac);             /* Init, Shutdown, LoadState, SaveState: sucesso e o resto como no pedido */
  if (codec != 1 || cmd != 1) return;
  if (d && !d->aac) d->aac = aac_new();
  uint32_t src = rd32(req + 8), size = rd32(req + 12), out[2] = {rd32(req + 16), rd32(req + 20)}, at = 0, total = 0;
  const uint8_t *in = fcram_phys(n, src, size);
  AacInfo info = {3, 2};
  int16_t pcm[2][AAC_FRAME];
  while (d && d->aac && in && at < size) {
    int used = aac_decode(d->aac, in + at, size - at, pcm, &info);
    if (used < 0) { d->st_aac_bad++; break; }
    for (int c = 0; c < 2; c++) { uint8_t *p = fcram_phys(n, out[c] + total * 2, sizeof pcm[c]); if (p) memcpy(p, pcm[c], sizeof pcm[c]); }
    at += (uint32_t)used; total += AAC_FRAME; d->st_aac++;
  }
  if (!total) {
    for (int c = 0; c < 2; c++) { uint8_t *p = fcram_phys(n, out[c], sizeof pcm[c]); if (p) memset(p, 0, sizeof pcm[c]); }
    total = AAC_FRAME;
  }
  memset(resp + 8, 0, 24);
  wr32(resp + 8, info.rate > 3 ? (uint32_t)info.rate - 3 : 0);
  wr32(resp + 12, 2);                                         /* canais: com um só, os dois lados saem iguais */
  wr32(resp + 16, size);
  wr32(resp + 28, total);                                     /* amostras por canal */
}

static int32_t clamp16(int64_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : (int32_t)v; }

static int current_region(const uint8_t *r0, const uint8_t *r1) {
  uint16_t c0 = rd16(r0 + O_FRAME), c1 = rd16(r1 + O_FRAME);
  if (c0 == 0xFFFF && c1 != 0xFFFE) return 1;
  if (c1 == 0xFFFF && c0 != 0xFFFE) return 0;
  return c0 > c1 ? 0 : 1;
}

/* O componente que o jogo entrega ao DSP (LoadComponent) é o firmware dele, e as três tabelas da interpolação polifásica (128 fases de 4 coeficientes Q15 cada) estão lá dentro. O motor as lê
 * de lá em vez de trazê-las: acha-as pela simetria (a fase p é a fase 127 - p de trás para a frente), que nada mais no arquivo tem. Sem elas, a interpolação é linear. */
void dsp_load_component(N3DS *n, uint32_t addr, uint32_t size) {
  Dsp *d = dsp_get(n);
  enum { TABS = 3 * 128 * 4 };
  if (!d || size < 2 * TABS || size > 0x100000) return;
  int16_t *w = malloc(size + 1);
  if (!w || !sys_read(n, addr, w, size & ~1u)) { free(w); return; }
  for (uint32_t k = 0; k + TABS <= size / 2; k++) {
    bool ok = w[k] != w[k + 4];
    for (int t = 0; ok && t < 3; t++) for (int i = 0; ok && i < 256; i++) ok = w[k + 512 * (uint32_t)t + (uint32_t)i] == w[k + 512 * (uint32_t)t + 511 - (uint32_t)i];
    if (ok) { memcpy(d->poly, w + k, sizeof d->poly); d->has_poly = true; break; }
  }
  free(w);
}

static DBuf parse_buf(const uint8_t *p) { /* 20 bytes: endereço, amostras, ADPCM (6), sujo, laço, id */
  DBuf b = {rd32d(p), rd32d(p + 4), 0, (int16_t)rd16(p + 10), (int16_t)rd16(p + 12), p[14] != 0, p[15] != 0, false, rd16(p + 16)};
  return b;
}

static uint32_t to_fixed(const uint8_t *p, int bits) { /* número de ponto flutuante positivo para ponto fixo, para baixo; negativo ou inválido vale 0 */
  float f = rdf(p);
  double v = f > 0 ? ldexp((double)f, bits) : 0;
  return v >= 4294967295.0 ? 0xFFFFFFFFu : (uint32_t)v;
}

/* zera a janela do interpolador; a próxima amostra, que já estava nela, também se cala (ou é pulada, se a posição já passou dela) */
static void window_clear(Src *s) {
  memset(s->h, 0, sizeof s->h);
  if (!s->held && s->rd < s->cur.len) s->rd++;
  s->held = s->frac < FIX24;
  if (!s->held) s->frac -= FIX24;
  s->held_prev = false;
}

static void parse_config(N3DS *n, Src *s, uint8_t *cfg, const uint8_t *coef) {
  uint32_t d = rd32(cfg);
  if (!d) return;
  for (int b = 0; b < 32; b++) if (d & (1u << b)) n->dsp->st_src_bit[b]++;
  if (d & D_FILT_EN) n->dsp->st_filt[rd16(cfg + 58) & 3]++;
  if (n->trace_services && (d & D_ENABLE)) fprintf(stderr, "[dsp] fonte %d: %s (formato %04X)\n", (int)(s - n->dsp->src), rd16(cfg + 160) ? "liga" : "desliga", rd16(cfg + 180));
  if (d & D_RESET) { /* para a fonte e esvazia a fila; os parâmetros (ganhos, taxa, filtros) ficam */
    s->enabled = false;
    if (s->codec != 2) window_clear(s);
    else memset(s->h, 0, 2 * sizeof s->h[0]);
    s->buf_id = s->last_buf_id = 0;
    s->filled = s->next = 0;
  }
  if (d & D_PARTIAL_RESET) s->filled = s->next = 0;
  if (d & D_ENABLE) s->enabled = (rd16(cfg + 160) & 0xFF) != 0;
  if (d & D_SYNC) s->sync_count = rd16(cfg + 162);
  if (d & D_RATE) { /* o passo mínimo é uma amostra por tick; só a taxa zero segura a posição */
    uint32_t v = to_fixed(cfg + 52, 24);
    s->step = rd32(cfg + 52) == 0 ? 0 : v < FIX24 / TICK_SAMPLES ? FIX24 / TICK_SAMPLES : v;
  }
  if (d & D_ADPCM_COEF) for (int i = 0; i < 16; i++) s->coef[i] = (int16_t)rd16(coef + 2 * i);
  for (int g = 0; g < 3; g++) if (d & (D_GAIN0 << g)) for (int i = 0; i < 4; i++) { uint32_t v = to_fixed(cfg + 4 + 16 * g + 4 * i, 15); s->gain[g][i] = (uint16_t)(v > 0xFFFF ? 0xFFFF : v); }
  if (d & D_FILT_EN) s->filt_en = rd16(cfg + 58) & 3;
  if (d & D_FILT_SIMPLE) { s->sf_b0 = (int16_t)rd16(cfg + 60); s->sf_a1 = (int16_t)rd16(cfg + 62); }
  if (d & D_FILT_BIQUAD) for (int i = 0; i < 5; i++) s->bq[i] = (int16_t)rd16(cfg + 64 + 2 * i);
  if (d & D_INTERP) { s->interp = cfg[56] > 2 ? 2 : cfg[56]; s->table = cfg[57] & 0x7F; n->dsp->st_interp[s->interp]++; }
  uint16_t fmt = rd16(cfg + 180);
  if (d & (D_FORMAT | D_EMBEDDED)) s->codec = (fmt >> 2) & 3; /* o buffer embutido traz o formato dele, com ou sem o bit de formato */
  if (d & (D_CHANNELS | D_EMBEDDED)) s->channels = (fmt & 3) == 2 ? 2 : 1;
  if (d & D_PARTIAL_EMB && rd16(cfg + 190) == s->buf_id) { s->cur.len = rd32d(cfg + 176); s->cur.looping = (rd16(cfg + 188) & 2) != 0; } /* muda o tamanho e o laço do buffer que toca */
  if (d & D_EMBEDDED && !(rd32d(cfg + 176) >> 31)) {
    DBuf b = {rd32d(cfg + 172), rd32d(cfg + 176), rd32d(cfg + 164), (int16_t)rd16(cfg + 184), (int16_t)rd16(cfg + 186), (rd16(cfg + 188) & 1) != 0, (rd16(cfg + 188) & 2) != 0, (d & D_PLAYPOS) != 0, rd16(cfg + 190)};
    s->emb = b;
    s->emb_pending = true;
    s->filled = 0;
    s->fade_in = (fmt >> 5) & 1;
  }
  if (d & D_QUEUE) {
    uint16_t dirty = rd16(cfg + 74);
    for (int i = 0; i < 4; i++) if (dirty & (1u << i)) {
      DBuf b = parse_buf(cfg + 76 + BUF_SIZE * i);
      if (!(b.len >> 31)) { s->q[i] = b; s->filled |= (uint8_t)(1 << i); }
    }
    wr16(cfg + 74, 0);
  }
  wr32(cfg, 0);
}

static void adpcm_history(Src *s) { /* no ADPCM as duas amostras anteriores do decodificador são também as do interpolador */
  if (s->codec != 2) return;
  for (int c = 0; c < 2; c++) { s->h[2][c] = s->yn1; s->h[1][c] = s->yn2; }
}

static bool dequeue(Src *s) { /* o próximo buffer passa a ser o atual: o embutido, se há um esperando, ou o próximo da fila */
  bool emb = s->emb_pending;
  DBuf b;
  if (emb) {
    b = s->emb;
    s->emb_pending = false;
    if (s->held) { if (!s->held_prev) s->rd--; s->held = false; }
    if (b.has_start) { s->rd = b.start; memset(s->h, 0, sizeof s->h); s->frac = 0; }
  } else {
    if (!(s->filled & (1 << s->next))) return false;
    b = s->q[s->next];
    s->filled &= (uint8_t)~(1 << s->next);
    s->next = (uint8_t)((s->next + 1) & 3);
    s->rd = 0;
    s->held_prev = s->held; /* a amostra já lida é a última do anterior e ainda toca */
  }
  s->cur = b;
  s->cur_queued = !emb;
  s->buf_id = b.id;
  s->buf_changed = !emb; /* só o buffer da fila avisa o jogo */
  if (emb && !b.has_start && s->codec != 2) window_clear(s); /* sem a posição, ele continua de onde o anterior estava */
  if (b.adpcm_dirty) { s->yn1 = b.yn1; s->yn2 = b.yn2; }
  if (emb || b.adpcm_dirty) adpcm_history(s);
  return true;
}

/* lê a amostra s->rd do buffer atual para a janela; false se o endereço não presta */
static bool read_sample(N3DS *n, Src *s) {
  uint32_t k = s->rd, ch = (uint32_t)s->channels, base = s->cur.paddr & ~3u;
  int16_t *o = s->h[3];
  const uint8_t *p;
  if (s->codec == 0) {
    if (!(p = fcram_phys(n, base + k * ch, ch))) return false;
    o[0] = (int16_t)((int8_t)p[0] * 256); o[1] = (int16_t)((int8_t)p[ch - 1] * 256);
  } else if (s->codec == 1) {
    if (!(p = fcram_phys(n, base + k * ch * 2, ch * 2))) return false;
    o[0] = (int16_t)rd16(p); o[1] = (int16_t)rd16(p + 2 * (ch - 1));
  } else { /* ADPCM de 4 bits: cada quadro de 8 bytes traz o cabeçalho (preditor e escala) e 14 amostras */
    if (!(p = fcram_phys(n, base + k / 14 * 8, 8))) return false;
    uint32_t i = k % 14;
    int nib = (p[1 + i / 2] >> (i & 1 ? 0 : 4)) & 15, pred = (p[0] >> 4) & 7;
    if (nib >= 8) nib -= 16;
    int64_t v = (int64_t)nib * (1 << (p[0] & 15)) * 2048 + 0x400 + (int64_t)s->coef[pred * 2] * s->yn1 + (int64_t)s->coef[pred * 2 + 1] * s->yn2;
    s->yn2 = s->yn1; s->yn1 = (int16_t)clamp16(v >> 11);
    o[0] = o[1] = s->yn1;
  }
  s->rd++;
  return true;
}

/* põe na janela a próxima amostra, passando ao buffer seguinte (ou ao começo, num laço) quando o atual acaba; false quando não há mais nenhuma */
static bool next_sample(N3DS *n, Src *s) {
  for (int tries = 0; s->rd >= s->cur.len; tries++) {
    if (tries > 4) return false; /* só buffers vazios */
    if (!s->cur.looping) { if (!dequeue(s)) return false; continue; }
    if (!s->cur.len) return false;
    s->rd = 0;
    if (s->codec == 2 && !(s->cur_queued && !s->cur.adpcm_dirty)) { /* um laço da fila sem histórico próprio segue com o do decodificador */
      s->yn1 = s->cur.adpcm_dirty ? s->cur.yn1 : 0; s->yn2 = s->cur.adpcm_dirty ? s->cur.yn2 : 0;
      adpcm_history(s);
    }
  }
  if (!read_sample(n, s)) { s->rd = s->cur.len; s->cur.looping = false; return false; }
  s->held = true; s->held_prev = false;
  return true;
}

static int16_t interpolate(const Dsp *d, const Src *s, int c) {
  int a = s->h[1][c], b = s->h[2][c];
  if (s->interp == 2) return (int16_t)a;
  if (s->interp == 0 && d->has_poly && s->table < 3) {
    const int16_t *t = d->poly[s->table][s->frac >> 17];
    return (int16_t)clamp16(((int64_t)t[0] * s->h[0][c] + (int64_t)t[1] * a + (int64_t)t[2] * b + (int64_t)t[3] * s->h[3][c]) >> 15);
  }
  return (int16_t)(a + (((int64_t)(s->frac >> 8) * clamp16(b - a)) >> 16));
}

/* Os dois filtros de uma fonte, depois da interpolação e antes dos ganhos: primeiro o biquad, depois o simples. O estado do biquad guarda a saída antes do corte em 16 bits. */
static void filter_frame(Src *s, int16_t x[TICK_SAMPLES][2]) {
  if (!s->filt_en) return;
  for (int i = 0; i < TICK_SAMPLES; i++) for (int c = 0; c < 2; c++) {
    int32_t v = x[i][c];
    if (s->filt_en & 2) {
      int64_t acc = (int64_t)s->bq[4] * v + (int64_t)s->bq[3] * s->bq_x1[c] + (int64_t)s->bq[2] * s->bq_x2[c] + (int64_t)s->bq[1] * s->bq_y1[c] + (int64_t)s->bq[0] * s->bq_y2[c];
      int32_t y = (int32_t)((acc > INT32_MAX ? INT32_MAX : acc < INT32_MIN ? INT32_MIN : acc) >> 14);
      s->bq_x2[c] = s->bq_x1[c]; s->bq_x1[c] = v; s->bq_y2[c] = s->bq_y1[c]; s->bq_y1[c] = y;
      v = clamp16(y);
    }
    if (s->filt_en & 1) v = s->sf_y1[c] = clamp16(((int64_t)s->sf_b0 * v + (int64_t)s->sf_a1 * s->sf_y1[c]) >> 15);
    x[i][c] = (int16_t)v;
  }
}

/* um tick da fonte (160 amostras a 32.728 Hz), somado nas três misturas de quatro canais (esquerda, direita e as duas traseiras) */
static void generate(N3DS *n, Src *s, int32_t mix[3][TICK_SAMPLES][4]) {
  int16_t x[TICK_SAMPLES][2];
  memset(x, 0, sizeof x);
  n->dsp->st_active++;
  int zeros = 0; /* no fim do som a janela ainda se esvazia: até três amostras nulas entram atrás dele */
  for (int i = 0; s->step && i < TICK_SAMPLES; i++) {
    while (!s->held || s->frac >= FIX24) {
      if (s->held) { memmove(s->h[0], s->h[1], 3 * sizeof s->h[0]); s->held = false; s->frac -= FIX24; }
      if (next_sample(n, s)) continue;
      if (++zeros > 3) goto fim;
      s->h[3][0] = s->h[3][1] = 0; s->held = true; s->held_prev = true;
    }
    for (int c = 0; c < 2; c++) x[i][c] = interpolate(n->dsp, s, c);
    s->frac += s->step;
    if (s->step >> 31 && !s->cur.looping) s->rd = s->cur.len;
  }
fim:
  filter_frame(s, x);
  for (int g = 0; g < 3; g++) {
    uint16_t *to = s->gain[g], *from = s->played[g];
    if (!(to[0] | to[1] | to[2] | to[3] | from[0] | from[1] | from[2] | from[3])) continue;
    if (g) { if (g == 1) n->dsp->st_aux1++; else n->dsp->st_aux2++; }
    for (int c = 0; c < 4; c++) {
      int32_t v = from[c], dv = 409 * (int16_t)(to[c] - from[c]); /* 1/160 da diferença por amostra, em 16.16 */
      uint32_t acc = (uint32_t)v << 16;
      for (int i = 0; i < TICK_SAMPLES; i++, acc += (uint32_t)dv) mix[g][i][c] += (int32_t)(((int64_t)x[i][c & 1] * (int32_t)(acc >> 16)) >> 15);
      from[c] = to[c];
    }
  }
}

/* Depois de tocar e de ler a configuração nova: troca de buffer quando o atual está no fim (o interpolador já segura a última amostra), ou desliga a fonte se não há outro. */
static void advance(N3DS *n, Src *s) {
  if (s->emb_pending) { dequeue(s); return; }
  if (!s->enabled || s->cur.looping) return;
  uint32_t left = (s->rd < s->cur.len ? s->cur.len - s->rd : 0) + (s->held && !s->held_prev);
  if (left > 1) return;
  if (left == 1 && !s->held && !next_sample(n, s)) s->held = false;
  if (dequeue(s)) return;
  s->enabled = false;
  s->buf_changed = true;
  s->last_buf_id = s->buf_id;
  s->buf_id = 0;
}

static int32_t q15(int32_t v, int32_t k) { return (int32_t)(((int64_t)v * k) >> 15); }

/* o corte suave do DSP: uma curva cúbica que chega ao máximo em 1,5 vez o fundo de escala */
static int16_t soft_clip(int32_t v) {
  int64_t a = ((int64_t)clamp16(q15(v, 0x5555)) * 0x6000) >> 15, b = (((a * a) >> 15) * -9708) >> 15;
  return (int16_t)clamp16(((b + 0x4000) * a) >> 13);
}

static void mixer_config(Dsp *d, uint8_t *cfg) {
  uint32_t dirty = rd32(cfg);
  if (!dirty) return;
  for (int b = 0; b < 32; b++) if (dirty & (1u << b)) d->st_cfg_bit[b]++;
  #define VOL(at) (uint16_t)(to_fixed(cfg + (at), 15) > 0x7FFF ? 0x7FFF : to_fixed(cfg + (at), 15))
  if (dirty & (1u << 8)) d->aux_on[0] = rd16(cfg + 40) != 0;
  if (dirty & (1u << 9)) d->aux_on[1] = rd16(cfg + 42) != 0;
  if (dirty & (1u << 16)) d->master = VOL(4);
  if (dirty & (1u << 24)) d->aux_volume[0] = VOL(8);
  if (dirty & (1u << 25)) d->aux_volume[1] = VOL(12);
  #undef VOL
  if (dirty & (1u << 26)) d->out_format = rd16(cfg + 22);
  if (dirty & (1u << 27)) d->soft_clip = rd16(cfg + 24) != 0;
  if (dirty & (1u << 31)) { uint16_t r = rd16(cfg + 34); d->rear = r == 0x8000 ? 0x8000 : (int16_t)r; }
  wr32(cfg, 0);
}

void dsp_tick(N3DS *n) {
  if (!n->dsp_on || !n->dspram || !dsp_get(n)) return;
  Dsp *d = n->dsp;
  uint8_t *r0 = n->dspram + REG0, *r1 = n->dspram + REG1;
  int cur = current_region(r0, r1);
  uint8_t *rd = cur ? r1 : r0, *wr = cur ? r0 : r1;
  /* O DSP lê a configuração da região mais recente (a de contador maior, a que o jogo publicou), escreve a saída na outra e processa TODAS as fontes a cada tick, o jogo tenha ou não
   * publicado uma região nova. Ele não mexe no contador de quadros: quem o incrementa é o jogo, ao escrever a configuração do próximo quadro na região que o DSP acabou de preencher.
   * A configuração nova vale a partir do tick seguinte: cada fonte toca primeiro e lê depois, e o mixer também. */
  static int32_t mix[3][TICK_SAMPLES][4];
  memset(mix, 0, sizeof mix);
  d->st_ticks++;
  for (int i = 0; i < NSRC; i++) {
    Src *s = &d->src[i];
    uint8_t *cfg = rd + O_CFG + CFG_SIZE * i, *st = wr + O_STATUS + STATUS_SIZE * i;
    if (s->enabled) generate(n, s, mix);
    bool was = s->enabled && !(rd32(cfg) & D_RESET);
    parse_config(n, s, cfg, rd + O_ADPCM + ADPCM_SIZE * i);
    advance(n, s);
    if (!was && s->enabled && !s->fade_in) memcpy(s->played, s->gain, sizeof s->played);
    st[0] = s->enabled;
    st[1] = s->buf_changed;
    s->buf_changed = false;
    wr16(st + 2, s->sync_count);
    wr32d(st + 4, s->held_prev || !s->held || !s->rd ? s->rd : s->rd - 1); /* a próxima amostra a tocar do buffer atual */
    wr16(st + 8, s->buf_id);
    wr16(st + 10, s->last_buf_id);
  }
  for (int b = 0; b < 2; b++) { /* os barramentos auxiliares: ligado, o jogo recebe a mistura e devolve o que fez dela dois ticks depois; desligado, ela só é mostrada e não soa */
    uint8_t *aux = wr + O_AUX + b * TICK_SAMPLES * 4 * 4;
    for (int c = 0; c < 4; c++) for (int i = 0; i < TICK_SAMPLES; i++, aux += 4) {
      int32_t back = (int32_t)rd32(aux), v = d->aux_volume[b] ? q15(back, d->aux_volume[b]) : back;
      wr32(aux, (uint32_t)mix[b + 1][i][c]);
      if (d->aux_on[b]) mix[0][i][c] += v;
    }
  }
  for (int i = 0; i < TICK_SAMPLES; i++) {
    int32_t v[2];
    for (int c = 0; c < 2; c++) v[c] = mix[0][i][c] + q15(mix[0][i][c + 2], d->rear);
    if (d->out_format == 0) v[0] = v[1] = (v[0] + v[1]) >> 1;
    uint32_t k = (d->wpos + (uint32_t)i) & 32767;
    for (int c = 0; c < 2; c++) {
      int16_t o = d->soft_clip ? soft_clip(q15(v[c], d->master)) : (int16_t)clamp16(q15(v[c], d->master));
      wr16(wr + O_FINAL + 2 * i + 320 * c, (uint16_t)o);
      d->ring[2 * k + (uint32_t)c] = o;
    }
  }
  d->wpos += TICK_SAMPLES;
  mixer_config(d, rd + O_DSPCFG);
  memset(wr + O_DSPSTATUS, 0, 32);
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

void dsp_free(N3DS *n) { if (n->dsp) aac_free(n->dsp->aac); free(n->dsp); n->dsp = NULL; }

/* o que o jogo pediu ao DSP além da mistura principal: bits "sujos" da configuração geral e das fontes (por bit, em quantas leituras vieram ligados) e fontes ativas com ganho nos
 * dois barramentos auxiliares e os filtros ligados (campo em +58 da configuração da fonte); os efeitos (bits 8 a 13 da configuração geral: mixers auxiliares, atraso e reverberação) não são feitos */
void dsp_report(const N3DS *n, FILE *f) {
  const Dsp *d = n->dsp;
  if (!d) { fprintf(f, "dsp: nunca rodou\n"); return; }
  fprintf(f, "dsp: %llu ticks, fontes ativas %llu (com ganho no auxiliar 1: %llu, no 2: %llu)\n", (unsigned long long)d->st_ticks, (unsigned long long)d->st_active, (unsigned long long)d->st_aux1, (unsigned long long)d->st_aux2);
  fprintf(f, "dsp: AAC: %llu quadros decodificados, %llu pedidos recusados\n", (unsigned long long)d->st_aac, (unsigned long long)d->st_aac_bad);
  fprintf(f, "dsp: interpolação pedida: polifásica %llu (tabelas do firmware: %s), linear %llu, nenhuma %llu; auxiliares ligados %d %d, saída %u, corte suave %d, traseiros %d, volume %u\n", (unsigned long long)d->st_interp[0], d->has_poly ? "sim" : "não",
          (unsigned long long)d->st_interp[1], (unsigned long long)d->st_interp[2], d->aux_on[0], d->aux_on[1], d->out_format, d->soft_clip, (int)d->rear, d->master);
  fprintf(f, "dsp: configuração geral, bits sujos:");
  for (int b = 0; b < 32; b++) if (d->st_cfg_bit[b]) fprintf(f, " %d=%llu", b, (unsigned long long)d->st_cfg_bit[b]);
  fputc(10, f);
  fprintf(f, "dsp: configuração das fontes, bits sujos:");
  for (int b = 0; b < 32; b++) if (d->st_src_bit[b]) fprintf(f, " %d=%llu", b, (unsigned long long)d->st_src_bit[b]);
  fputc(10, f);
  fprintf(f, "dsp: filtros ligados (campo em +58) quando a configuração dos filtros veio suja: nenhum=%llu simples=%llu biquad=%llu os dois=%llu", (unsigned long long)d->st_filt[0], (unsigned long long)d->st_filt[1], (unsigned long long)d->st_filt[2], (unsigned long long)d->st_filt[3]);
  fputc(10, f);
}
