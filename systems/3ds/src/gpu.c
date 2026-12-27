/* GPU do 3DS em software. Esta parte: os comandos de cópia do GSP (MemoryFill, DisplayTransfer, TextureCopy) e a leitura das telas a partir dos
 * framebuffers. Formatos e ordem dos bytes da documentação pública (3dbrew); a orientação das telas (colunas de baixo para cima) e o cálculo dos blocos 8x8
 * em ordem de Morton foram conferidos no que os jogos fazem (a tela superior chega como 240 colunas de 400 pixels).
 * Os endereços dos comandos GX são endereços virtuais do processo (VRAM em 0x1F000000, memória linear em 0x14000000). */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pica.h"

enum { FMT_RGBA8 = 0, FMT_RGB8 = 1, FMT_RGB565 = 2, FMT_RGB5A1 = 3, FMT_RGBA4 = 4 };

static int fmt_bpp(int f) { return f == FMT_RGBA8 ? 4 : f == FMT_RGB8 ? 3 : 2; }

/* pixel na memória -> 0xAABBGGRR (R no byte baixo) */
static uint32_t px_decode(const uint8_t *p, int f) {
  uint32_t r, g, b, a = 255;
  switch (f) {
  case FMT_RGBA8: r = p[3]; g = p[2]; b = p[1]; a = p[0]; break;
  case FMT_RGB8: r = p[2]; g = p[1]; b = p[0]; break;
  case FMT_RGB565: { uint32_t v = p[0] | (p[1] << 8); r = (v >> 11) & 31; g = (v >> 5) & 63; b = v & 31; r = (r << 3) | (r >> 2); g = (g << 2) | (g >> 4); b = (b << 3) | (b >> 2); break; }
  case FMT_RGB5A1: { uint32_t v = p[0] | (p[1] << 8); r = (v >> 11) & 31; g = (v >> 6) & 31; b = (v >> 1) & 31; a = (v & 1) ? 255 : 0; r = (r << 3) | (r >> 2); g = (g << 3) | (g >> 2); b = (b << 3) | (b >> 2); break; }
  default: { uint32_t v = p[0] | (p[1] << 8); r = (v >> 12) & 15; g = (v >> 8) & 15; b = (v >> 4) & 15; a = v & 15; r *= 17; g *= 17; b *= 17; a *= 17; break; }
  }
  return r | (g << 8) | (b << 16) | (a << 24);
}

static void px_encode(uint8_t *p, int f, uint32_t c) {
  uint32_t r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255, a = c >> 24;
  switch (f) {
  case FMT_RGBA8: p[3] = (uint8_t)r; p[2] = (uint8_t)g; p[1] = (uint8_t)b; p[0] = (uint8_t)a; break;
  case FMT_RGB8: p[2] = (uint8_t)r; p[1] = (uint8_t)g; p[0] = (uint8_t)b; break;
  case FMT_RGB565: { uint32_t v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3); p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); break; }
  case FMT_RGB5A1: { uint32_t v = ((r >> 3) << 11) | ((g >> 3) << 6) | ((b >> 3) << 1) | (a >> 7); p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); break; }
  default: { uint32_t v = ((r >> 4) << 12) | ((g >> 4) << 8) | ((b >> 4) << 4) | (a >> 4); p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); break; }
  }
}

/* posição (em pixels) de (x, y) dentro de um bloco 8x8 em ordem de Morton */
static uint32_t morton8(uint32_t x, uint32_t y) {
  return (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
}
/* deslocamento em pixels de (x, y) numa imagem em blocos 8x8 (blocos em linhas) de largura w */
static uint32_t tiled_index(uint32_t x, uint32_t y, uint32_t w) { return (y >> 3) * (w >> 3) * 64 + (x >> 3) * 64 + morton8(x, y); }

/* o endereço no host; a VRAM e a memória linear, onde ficam as imagens, são contíguas */
static const uint8_t *host_of(N3DS *n, uint32_t va) { const uint8_t *p = n->hpg[va >> 12]; return p ? p + (va & 0xFFF) : NULL; }

/* o mesmo, para uma faixa inteira: NULL se ela não for contínua no host */
static const uint8_t *host_run(N3DS *n, uint32_t va, uint32_t len) {
  const uint8_t *p = host_of(n, va);
  for (uint32_t pg = (va >> 12) + 1; p && pg <= (va + len - 1) >> 12; pg++) if (n->hpg[pg] != n->hpg[va >> 12] + ((size_t)(pg - (va >> 12)) << 12)) return NULL;
  return p;
}
/* a cópia de uma imagem é a mesma imagem: o espelho leva junto a de alta resolução */
static void mirror_copy(N3DS *n, uint32_t in, uint32_t out, uint32_t len) {
  if (!n->hr || in + len < in || out + len < out) return;
  const uint8_t *a = host_run(n, in, len), *b = host_run(n, out, len);
  if (a && b) n->hr->copy(a, b, len);
}

void gpu_memory_fill(N3DS *n, const uint32_t *w) {
  for (int k = 0; k < 2; k++) {
    uint32_t start = w[1 + 3 * k], value = w[2 + 3 * k], end = w[3 + 3 * k], ctl = (w[7] >> (16 * k)) & 0xFFFF;
    if (!(ctl & 1) || end <= start || end - start > (32u << 20)) continue;
    int width = (ctl & 0x200) ? 4 : (ctl & 0x100) ? 3 : 2; /* 32, 24 ou 16 bits */
    uint32_t len = end - start;
    uint8_t buf[3 * 4096]; /* um pedaço com um número inteiro de pixels em qualquer das três larguras, repetido até o fim */
    uint32_t chunk = len < sizeof buf ? len : (uint32_t)sizeof buf;
    for (uint32_t i = 0; i < chunk; i++) buf[i] = i < (uint32_t)width ? (uint8_t)(value >> (8 * i)) : buf[i - (uint32_t)width];
    for (uint32_t at = 0; at < len; at += chunk) sys_write(n, start + at, buf, len - at < chunk ? len - at : chunk);
    const uint8_t *p = n->hr ? host_of(n, start) : NULL;
    if (p) n->hr->fill(p, len, value, width);
  }
}

static void display_transfer(N3DS *n, const uint32_t *w, HrXfer *x) {
  if (n->trace_services && n->gpu) { fprintf(stderr, "[gpu] transferencia: %u fragmentos desde a anterior", *(uint32_t *)((uint8_t *)n->gpu + offsetof(Pica, frags))), fputc(10, stderr); *(uint32_t *)((uint8_t *)n->gpu + offsetof(Pica, frags)) = 0; }
  uint32_t in = w[1], out = w[2], flags = w[5];
  uint32_t iw = w[3] & 0xFFFF, ih = w[3] >> 16, ow = w[4] & 0xFFFF, oh = w[4] >> 16;
  /* bit 1: a entrada está em linhas (sem ele, em blocos 8x8). A saída sai na outra ordem, a menos que o bit 5 peça a mesma da entrada: é assim que o X e o Y copiam a cena para a textura
   * do fundo na escolha do primeiro Pokémon */
  int in_tiled = !((flags >> 1) & 1), out_tiled = in_tiled == (int)((flags >> 5) & 1);
  int flip = flags & 1, raw = (flags >> 3) & 1, ifmt = (flags >> 8) & 7, ofmt = (flags >> 12) & 7, scale = (flags >> 24) & 3;
  uint32_t full = ow;
  if (!raw) { /* o registrador de dimensão de saída guarda o tamanho antes da redução: a saída real tem a metade em cada eixo reduzido (o X escreve com escala 2 e 128x256 e só reserva a saída de 64x128; sem isso o motor zerava 96 KiB de objetos vizinhos e o jogo parava no quadro 7527) */
    if (scale >= 1) ow >>= 1;
    if (scale >= 2) oh >>= 1;
  }
  if (!iw || !ih || !ow || !oh || iw > 1024 || ih > 1024 || ow > 1024 || oh > 1024 || ifmt > 4 || ofmt > 4) return;
  if (!raw && ((in_tiled && ((iw | ih) & 7)) || (out_tiled && ((ow | oh) & 7)))) return; /* a imagem em blocos 8x8 só existe com largura e altura múltiplas de 8: sem isso o índice passaria do buffer */
  int ib = fmt_bpp(ifmt), ob = fmt_bpp(ofmt);
  if (!raw) *x = (HrXfer){.in = host_of(n, in), .iw = iw, .ih = ih, .ow = ow, .oh = oh, .ifmt = ifmt, .ofmt = ofmt, .sx = scale >= 1 ? 2 : 1, .sy = scale >= 2 ? 2 : 1, .in_tiled = in_tiled, .out_tiled = out_tiled, .flip = flip};
  if (!raw && flip && (flags & 4) && iw > full) out += (iw - full) * (oh - 1) * (uint32_t)ob; /* inverter e recortar ao mesmo tempo desloca a saída no aparelho (medido por outros projetos) */
  x->out = host_of(n, out);
  uint8_t *src = malloc((size_t)iw * ih * ib), *dst = malloc((size_t)ow * oh * ob);
  if (!src || !dst) { free(src); free(dst); return; }
  sys_read(n, in, src, iw * ih * ib);
  if (n->trace_services) { size_t diff = 0; for (size_t i = 0; i + ib <= (size_t)iw * ih * ib; i += ib) if (memcmp(src + i, src, ib)) diff++; fprintf(stderr, "[gpu] transferencia de %08X: %zu pixels diferentes do primeiro; px(100,199)=%08X", in, diff, px_decode(src + (size_t)tiled_index(100, 199, iw) * ib, ifmt)), fputc(10, stderr); }
  if (raw) { /* cópia crua: o mesmo número de bytes */
    uint32_t len = ow * oh * ob < iw * ih * ib ? ow * oh * ob : iw * ih * ib;
    memcpy(dst, src, len);
    sys_write(n, out, dst, len);
    free(src); free(dst);
    return;
  }
  if (!scale && !flip && in_tiled == out_tiled && ifmt == ofmt && iw == ow) { /* a mesma imagem na mesma ordem */
    uint32_t len = iw * (oh < ih ? oh : ih) * (uint32_t)ib;
    sys_write(n, out, src, len);
    free(src); free(dst);
    return;
  }
  if (!scale && in_tiled && !out_tiled && ifmt == FMT_RGBA8 && ofmt == FMT_RGB8 && ow <= iw && oh <= ih) { /* o caso de toda tela de jogo: blocos RGBA8 para linhas RGB8 */
    static const uint8_t MX[8] = {0, 1, 4, 5, 16, 17, 20, 21};
    for (uint32_t y = 0; y < oh; y++) {
      const uint8_t *s = src + ((size_t)(y >> 3) * (iw >> 3) * 64 + MX[y & 7] * 2u) * 4;
      uint8_t *d = dst + (size_t)(flip ? oh - 1 - y : y) * ow * 3;
      for (uint32_t x = 0; x < ow; x++) { const uint8_t *p = s + ((size_t)(x >> 3) * 64 + MX[x & 7]) * 4; d[3 * x] = p[1]; d[3 * x + 1] = p[2]; d[3 * x + 2] = p[3]; }
    }
    sys_write(n, out, dst, ow * oh * ob);
    free(src); free(dst);
    return;
  }
  int sx = scale >= 1 ? 2 : 1, sy = scale >= 2 ? 2 : 1; /* a entrada é maior que a saída por esses fatores; os pixels vizinhos são promediados */
  for (uint32_t y = 0; y < oh; y++) {
    for (uint32_t x = 0; x < ow; x++) {
      uint32_t acc[4] = {0, 0, 0, 0};
      for (int j = 0; j < sy; j++) {
        for (int i = 0; i < sx; i++) {
          uint32_t px = x * sx + i, py = y * sy + j;
          if (px >= iw) px = iw - 1;
          if (py >= ih) py = ih - 1;
          uint32_t c = px_decode(src + (in_tiled ? (size_t)tiled_index(px, py, iw) : (size_t)py * iw + px) * ib, ifmt);
          for (int k = 0; k < 4; k++) acc[k] += (c >> (8 * k)) & 255;
        }
      }
      int cnt = sx * sy;
      uint32_t c = 0;
      for (int k = 0; k < 4; k++) c |= (acc[k] / cnt) << (8 * k);
      uint32_t dy = flip ? oh - 1 - y : y;
      size_t di = out_tiled ? tiled_index(x, dy, ow) : (size_t)dy * ow + x;
      px_encode(dst + di * ob, ofmt, c);
    }
  }
  sys_write(n, out, dst, ow * oh * ob);
  free(src); free(dst);
}

void gpu_display_transfer(N3DS *n, const uint32_t *w) {
  HrXfer x = {0};
  display_transfer(n, w, &x);
  if (n->hr && x.in && x.out) {
    if (!x.out_tiled && (x.oh == 400 || x.oh == 320)) pica_mid_screen(n, x.oh == 320); /* uma tela pronta */
    x.cut = pica_mid_cut(n);
    n->hr->transfer(&x);
  }
}

/* onde está a tela que o jogo exibe: o endereço no host, os bytes por coluna e o formato; NULL se ele não mandou exibir nada */
const uint8_t *gpu_screen_src(N3DS *n, int screen, uint32_t *stride, int *fmt) {
  if (!n->fb[screen].valid) return NULL;
  *fmt = (int)(n->fb[screen].format & 7);
  *stride = n->fb[screen].stride;
  return *fmt > 4 ? NULL : host_of(n, n->fb[screen].addr_left);
}

/* RequestDma(origem, destino, tamanho): cópia de memória (endereços virtuais do processo) */
void gpu_dma(N3DS *n, const uint32_t *w) {
  uint32_t src = w[1], dst = w[2], size = w[3];
  if (!size || size > (32u << 20)) return;
  uint8_t *buf = malloc(size);
  if (!buf) return;
  if (sys_read(n, src, buf, size) && sys_write(n, dst, buf, size)) mirror_copy(n, src, dst, size);
  free(buf);
}

void gpu_texture_copy(N3DS *n, const uint32_t *w) {
  uint32_t in = w[1], out = w[2], size = w[3] & ~15u; /* o hardware copia de 16 em 16 bytes */
  uint32_t iw = (w[4] & 0xFFFF) * 16, ig = (w[4] >> 16) * 16, ow = (w[5] & 0xFFFF) * 16, og = (w[5] >> 16) * 16;
  if (!ig) iw = size; /* sem pulo as linhas são contínuas, e a largura não conta (nem quando vale 0) */
  if (!og) ow = size;
  if (!size || size > (32u << 20) || !iw || !ow) return;
  uint8_t *line = malloc(iw > ow ? iw : ow);
  if (!line) return;
  /* o que se copia é um fluxo de `size` bytes: lê-se `iw` bytes e pula-se `ig`, grava-se `ow` bytes e pula-se `og`; as linhas de entrada e de saída não precisam ter o mesmo tamanho */
  uint32_t done = 0, ip = in, op = out, rin = iw, rout = ow;
  bool whole = !ig && !og; /* a saída é igual à entrada */
  while (done < size) {
    uint32_t k = size - done;
    if (k > rin) k = rin;
    if (k > rout) k = rout;
    if (!sys_read(n, ip, line, k)) whole = false;
    if (!sys_write(n, op, line, k)) whole = false;
    done += k; ip += k; op += k; rin -= k; rout -= k;
    if (!rin) { rin = iw; ip += ig; }
    if (!rout) { rout = ow; op += og; }
  }
  free(line);
  if (whole) mirror_copy(n, in, out, size);
}

/* tela 0 = superior (400x240), 1 = inferior (320x240) -> RGBA (R no byte baixo); devolve false se o jogo ainda não mandou exibir nada */
bool gpu_screen_rgba(N3DS *n, int screen, uint32_t *out) {
  if (screen < 0 || screen > 1 || !n->fb[screen].valid) return false;
  uint32_t w = screen == 0 ? 400 : 320, h = 240, stride = n->fb[screen].stride;
  int fmt = (int)(n->fb[screen].format & 7);
  if (fmt > 4) return false;
  int bpp = fmt_bpp(fmt);
  if (stride < h * (uint32_t)bpp) stride = h * bpp;
  uint8_t *col = malloc(h * bpp);
  if (!col) return false;
  for (uint32_t x = 0; x < w; x++) { /* cada coluna da tela é uma "linha" do framebuffer, de baixo para cima */
    if (!sys_read(n, n->fb[screen].addr_left + x * stride, col, h * bpp)) memset(col, 0, h * bpp);
    for (uint32_t y = 0; y < h; y++) out[y * w + x] = px_decode(col + (h - 1 - y) * bpp, fmt) | 0xFF000000u;
  }
  free(col);
  return true;
}
