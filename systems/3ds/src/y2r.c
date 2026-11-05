/* y2r:u: o conversor de cor do 3DS (YUV para RGB), que os jogos usam para os quadros de vídeo. O jogo informa o formato e o tamanho, entrega os planos
 * Y, U e V (ou o YUYV) e o destino; ao iniciar a conversão tudo é feito na hora e o evento de fim de transferência dispara. Formatos de entrada: 0 = YUV422
 * em planos de 8 bits, 1 = YUV420 em planos de 8 bits, 2 e 3 = os mesmos com 16 bits por amostra, 4 = YUV422 empacotado (YUYV). Formatos de saída: 0 = RGB de
 * 32 bits (R, G, B e alfa), 1 = RGB de 24 bits, 2 = RGB555 mais alfa, 3 = RGB565. Com o alinhamento em blocos o resultado sai em blocos 8x8 na ordem de
 * Morton, que o GPU lê como textura. Comandos e formatos da documentação pública (3dbrew: Y2R Services); os coeficientes são os de BT.601 de faixa limitada. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "n3ds.h"

enum { RES_OK = 0 };

typedef struct {
  uint32_t src[4], size[4];     /* planos Y, U, V e YUYV: endereço e tamanho em bytes */
  uint16_t unit[4], gap[4];
  uint32_t dst, dst_size; uint16_t dst_unit, dst_gap;
  int in_fmt, out_fmt, rotation, block;
  int width, lines;
  int alpha, std;
  int16_t coef[8];              /* 3 coeficientes (R-V, G-U, G-V, B-U) em 1.8.8 */
  bool use_std;
} Y2r;

static Y2r *st(N3DS *n) {
  if (!n->y2r) { Y2r *y = calloc(1, sizeof(Y2r)); if (y) y->alpha = 0xFF; n->y2r = y; }
  return (Y2r *)n->y2r;
}

static uint32_t morton8(uint32_t x, uint32_t y) { return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3); }
static int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

/* lê um plano inteiro: a transferência manda `size` bytes em pedaços de `unit` bytes, e entre um pedaço e o seguinte a memória do jogo tem `gap` bytes
 * que não fazem parte da imagem (uma imagem de 320 de largura guardada em linhas de 512); devolve o buffer do host, sem os intervalos */
static uint8_t *read_plane(N3DS *n, uint32_t va, uint32_t size, uint32_t unit, uint32_t gap) {
  if (!va || !size || size > (8u << 20)) return NULL;
  uint8_t *b = malloc(size);
  if (!b) return NULL;
  if (!unit || !gap) unit = size;
  for (uint32_t done = 0; done < size; ) {
    uint32_t k = size - done < unit ? size - done : unit;
    if (!sys_read(n, va + done / unit * (unit + gap) + done % unit, b + done, k)) { free(b); return NULL; }
    done += k;
  }
  return b;
}

static void convert(N3DS *n, Y2r *y) {
  int w = y->width, h = y->lines;
  if (n->trace_services) fprintf(stderr, "[y2r] converte %dx%d entrada=%d saida=%d bloco=%d rot=%d Y=%08X/%X U=%08X/%X V=%08X/%X YUYV=%08X/%X destino=%08X/%X alfa=%02X\n", w, h, y->in_fmt, y->out_fmt, y->block, y->rotation, y->src[0], y->size[0], y->src[1], y->size[1], y->src[2], y->size[2], y->src[3], y->size[3], y->dst, y->dst_size, y->alpha);
  if (w <= 0 || h <= 0 || w > 2048 || h > 2048) return;
  uint8_t *py = NULL, *pu = NULL, *pv = NULL, *pk = NULL;
  bool planar = y->in_fmt != 4, sub420 = y->in_fmt == 1 || y->in_fmt == 3, wide = y->in_fmt == 2 || y->in_fmt == 3;
  int bps = wide ? 2 : 1;
  if (planar) { py = read_plane(n, y->src[0], y->size[0], y->unit[0], y->gap[0]); pu = read_plane(n, y->src[1], y->size[1], y->unit[1], y->gap[1]); pv = read_plane(n, y->src[2], y->size[2], y->unit[2], y->gap[2]); if (!py || !pu || !pv) goto out; }
  else { pk = read_plane(n, y->src[3], y->size[3], y->unit[3], y->gap[3]); if (!pk) goto out; }
  if (n->trace_services && py) { int lo = 255, hi = 0; for (uint32_t i = 0; i < y->size[0]; i++) { if (py[i] < lo) lo = py[i]; if (py[i] > hi) hi = py[i]; } fprintf(stderr, "[y2r]   Y de %d a %d\n", lo, hi); }
  int ob = y->out_fmt == 0 ? 4 : y->out_fmt == 1 ? 3 : 2;
  uint32_t total = (uint32_t)w * (uint32_t)h * (uint32_t)ob;
  uint8_t *dst = calloc(1, total ? total : 1);
  if (!dst) goto out;
  /* coeficientes em ponto fixo de 8 bits (as fórmulas públicas do BT.601 e do BT.709; a faixa limitada soma 255/219 ao ganho de Y e ao das cores):
   * faixa total: R = Y + 1,402 V, G = Y - 0,344 U - 0,714 V, B = Y + 1,772 U (601); R = Y + 1,575 V, G = Y - 0,187 U - 0,468 V, B = Y + 1,856 U (709) */
  static const int K[4][5] = {{256, 359, 88, 183, 454}, {256, 403, 48, 120, 475}, {298, 409, 100, 208, 516}, {298, 459, 55, 136, 541}};
  const int *k = K[y->std & 3];
  bool lim = (y->std & 3) >= 2;
  for (int yy = 0; yy < h; yy++) {
    for (int x = 0; x < w; x++) {
      int Y, U, V;
      if (planar) {
        int cx = sub420 || y->in_fmt == 0 || y->in_fmt == 2 ? x / 2 : x, cy = sub420 ? yy / 2 : yy;
        int cw = (w + 1) / 2;
        Y = py[((size_t)yy * w + x) * bps]; U = pu[((size_t)cy * cw + cx) * bps]; V = pv[((size_t)cy * cw + cx) * bps];
      } else { /* YUYV: Y0 U Y1 V a cada 2 pixels */
        const uint8_t *p = pk + ((size_t)yy * w + (x & ~1)) * 2;
        Y = p[(x & 1) ? 2 : 0]; U = p[1]; V = p[3];
      }
      int c = Y - (lim ? 16 : 0), d = U - 128, e = V - 128;
      int r = clamp8((k[0] * c + k[1] * e + 128) >> 8), g = clamp8((k[0] * c - k[2] * d - k[3] * e + 128) >> 8), b = clamp8((k[0] * c + k[4] * d + 128) >> 8);
      uint32_t pos;
      if (y->block) pos = (uint32_t)(((yy >> 3) * ((w + 7) >> 3) + (x >> 3)) * 64) + morton8((uint32_t)x, (uint32_t)yy);
      else pos = (uint32_t)yy * (uint32_t)w + (uint32_t)x;
      uint8_t *o = dst + (size_t)pos * (size_t)ob;
      if (pos * (uint32_t)ob + (uint32_t)ob > total) continue;
      if (y->out_fmt == 0) { o[0] = (uint8_t)y->alpha; o[1] = (uint8_t)b; o[2] = (uint8_t)g; o[3] = (uint8_t)r; }
      else if (y->out_fmt == 1) { o[0] = (uint8_t)b; o[1] = (uint8_t)g; o[2] = (uint8_t)r; }
      else if (y->out_fmt == 2) { uint16_t v = (uint16_t)(((r >> 3) << 11) | ((g >> 3) << 6) | ((b >> 3) << 1) | (y->alpha >> 7)); o[0] = (uint8_t)v; o[1] = (uint8_t)(v >> 8); }
      else { uint16_t v = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)); o[0] = (uint8_t)v; o[1] = (uint8_t)(v >> 8); }
    }
  }
  if (y->dst) {
    uint32_t size = total < y->dst_size || !y->dst_size ? total : y->dst_size, unit = y->dst_unit, gap = y->dst_gap;
    if (!unit || !gap) unit = size ? size : 1;
    for (uint32_t done = 0; done < size; ) { /* o resultado sai em pedaços de `unit` bytes, com `gap` bytes de intervalo na memória do jogo */
      uint32_t chunk = size - done < unit ? size - done : unit;
      sys_write(n, y->dst + done / unit * (unit + gap) + done % unit, dst + done, chunk);
      done += chunk;
    }
  }
  free(dst);
out:
  free(py); free(pu); free(pv); free(pk);
}

void y2r_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  Y2r *y = st(n);
  (void)s;
  if (!y) { cmd[0] = id << 16 | (1u << 6); cmd[1] = 0xD86007F3; return; }
  uint32_t res = RES_OK;
  int normal = 1, translate = 0;
  uint32_t out2 = 0, out3 = 0;
  switch (id) {
  case 0x0001: y->in_fmt = (int)cmd[1]; break;             /* SetInputFormat */
  case 0x0003: y->out_fmt = (int)cmd[1]; break;            /* SetOutputFormat */
  case 0x0005: y->rotation = (int)cmd[1]; break;          /* SetRotation */
  case 0x0007: y->block = (int)cmd[1]; break;             /* SetBlockAlignment: 1 = blocos 8x8 */
  case 0x0010: case 0x0011: case 0x0012: case 0x0013: {   /* SetSendingY, U, V, YUYV(endereço, tamanho, unidade, intervalo) */
    int k = (int)(id - 0x10);
    y->src[k] = cmd[1]; y->size[k] = cmd[2]; y->unit[k] = (uint16_t)cmd[3]; y->gap[k] = (uint16_t)cmd[4];
    break;
  }
  case 0x0018: y->dst = cmd[1]; y->dst_size = cmd[2]; y->dst_unit = (uint16_t)cmd[3]; y->dst_gap = (uint16_t)cmd[4]; break; /* SetReceiving */
  case 0x001A: y->width = (int)cmd[1]; break;             /* SetInputLineWidth */
  case 0x001C: y->lines = (int)cmd[1]; break;             /* SetInputLines */
  case 0x0020: y->std = (int)(cmd[1] & 3); break;         /* SetStandardCoefficient: 0 = BT.601, 1 = BT.709, 2 e 3 = os mesmos com a faixa limitada (16 a 235) */
  case 0x0022: y->alpha = (int)cmd[1]; break;             /* SetAlpha */
  case 0x0026: if (n->trace_services && n->running) fprintf(stderr, "[y2r] StartConversion da thread %d, lr=%08X\n", n->running->id, c->r[14]); convert(n, y); if (n->y2r_event) kobj_signal(n, n->y2r_event); break; /* StartConversion */
  case 0x0027: break;                                      /* StopConversion */
  case 0x0014: case 0x0015: case 0x0016: case 0x0017: case 0x0019: normal = 2; out2 = 1; break; /* IsFinishedSending(Yuv, Y, U, V) / IsFinishedReceiving: sempre terminado */
  case 0x0028: normal = 2; out2 = 0; break;               /* IsBusyConversion: nunca */
  case 0x000F: { /* GetTransferEndEvent */
    if (!n->y2r_event) { n->y2r_event = kobj_new(n, KT_EVENT); if (n->y2r_event) n->y2r_event->reset = RESET_ONESHOT; }
    if (!n->y2r_event) { res = 0xD86007F3; break; }
    cmd[0] = (id << 16) | (1u << 6) | 2u; cmd[1] = RES_OK; cmd[2] = 0; cmd[3] = kobj_handle(n, n->y2r_event); /* o motor guarda o ponteiro: a referência dele fica e cada handle ganha a sua */
    return;
  }
  case 0x0029: { /* SetPackageParameter(formatos, rotação, bloco, largura, linhas, ...): vem tudo numa mensagem só */
    y->in_fmt = (int)(cmd[1] & 0xFF); y->out_fmt = (int)(cmd[1] >> 8 & 0xFF); y->rotation = (int)(cmd[1] >> 16 & 0xFF); y->block = (int)(cmd[1] >> 24 & 0xFF);
    y->width = (int)(cmd[2] & 0xFFFF); y->lines = (int)(cmd[2] >> 16 & 0xFFFF);
    break;
  }
  default: svc_miss(n, s->name, id); break;
  }
  cmd[0] = (id << 16) | ((uint32_t)normal << 6) | (uint32_t)translate;
  cmd[1] = res;
  if (normal > 1) cmd[2] = out2;
  if (normal > 2) cmd[3] = out3;
}

void y2r_free(N3DS *n) { free(n->y2r); n->y2r = NULL; }
