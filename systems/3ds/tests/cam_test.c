/* cam_test: a câmera do 3DS (cam.c) e a leitura das imagens que vão à frente dela (picture.c), sem ROM. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cam.h"
#include "cam_data.h"
#include "picture.h"
#include "svcutil.h"

static int checks, fails;
#define CHECK(cond, ...) do { checks++; if (!(cond)) { fails++; printf("FALHOU (linha %d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t g_rnd = 7;
static uint32_t rnd(void) { g_rnd = g_rnd * 1103515245u + 12345u; return g_rnd >> 16; }

/* ---------- as imagens ---------- */
static int worst(const uint8_t *d, size_t len) { /* a maior diferença para a fórmula; -1 = não leu */
  int w = 0, h = 0, m = 0;
  uint32_t *p = picture_decode(d, len, &w, &h);
  if (!p || w != 20 || h != 18) { free(p); return -1; }
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    int want[3] = {12 * x, 14 * y, 6 * (x + y)};
    for (int k = 0; k < 3; k++) { int e = abs((int)(p[y * w + x] >> 8 * k & 255) - want[k]); if (e > m) m = e; }
    if (p[y * w + x] >> 24 != 255) m = 999;
  }
  free(p);
  return m;
}
static void test_pictures(void) {
  CHECK(worst(PNG_RGB, sizeof PNG_RGB) == 0, "PNG");
  CHECK(worst(PNG_LACE, sizeof PNG_LACE) == 0, "PNG entrelaçado: %d", worst(PNG_LACE, sizeof PNG_LACE));
  CHECK(worst(BMP24, sizeof BMP24) == 0, "BMP");
  int j = worst(JPG, sizeof JPG), jp = worst(JPG_PROG, sizeof JPG_PROG);
  CHECK(j >= 0 && j <= 6, "JPEG: %d", j);
  CHECK(jp >= 0 && jp <= 24, "JPEG progressivo, com a cor pela metade: %d", jp);
  int w, h;
  uint32_t *p = picture_decode(PNG_RGBA, sizeof PNG_RGBA, &w, &h);
  CHECK(p && p[20 * 5 + 3] == (0xFF000000u | 48 << 16 | 70 << 8 | 36) && p[20 * 5 + 15] == 0xFFFFFFFF, "o transparente vira branco");
  free(p);
  p = picture_decode(PNG_PAL1, sizeof PNG_PAL1, &w, &h);
  bool ok = p;
  for (int i = 0; p && i < 360; i++) ok &= p[i] == ((i % 20 / 3 + i / 20 / 3) % 2 ? 0xFFFFFFFF : 0xFF000000);
  CHECK(ok, "1 bit por pixel");
  free(p);
  p = picture_dib(BMP24 + 14, sizeof BMP24 - 14, &w, &h);
  CHECK(p && w == 20 && h == 18 && (p[21] & 0xFFFFFF) == (12u << 16 | 14 << 8 | 12), "o formato da área de transferência");
  free(p);
  uint8_t top[40 + 12 + 2 * 2 * 4] = {40, 0, 0, 0, 2, 0, 0, 0, 0xFE, 0xFF, 0xFF, 0xFF, 1, 0, 32, 0, 3}; /* 2x2, de cima para baixo, com máscaras */
  top[42] = 255; top[45] = 255; top[48] = 255; top[52] = 1; top[53] = 2; top[54] = 3;
  p = picture_dib(top, sizeof top, &w, &h);
  CHECK(p && w == 2 && h == 2 && p[0] == 0xFF010203, "máscaras, de cima para baixo: %08X", p ? (unsigned)p[0] : 0);
  free(p);
  CHECK(!picture_decode((const uint8_t *)"texto qualquer", 14, &w, &h) && !picture_load("nao/existe.png", &w, &h), "o que não é imagem");
  { /* um PNG de um ponto só, com os dados sem compressão: o tamanho vem duas vezes, e as duas têm de concordar */
    uint8_t one[] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R', 0, 0, 0, 1, 0, 0, 0, 1, 8, 0, 0, 0, 0, 0, 0, 0, 0,
                     0, 0, 0, 13, 'I', 'D', 'A', 'T', 0x78, 1, 1, 2, 0, 0xFD, 0xFF, 0, 0x42, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 'I', 'E', 'N', 'D', 0, 0, 0, 0};
    p = picture_decode(one, sizeof one, &w, &h); CHECK(p && w == 1 && h == 1 && p[0] == 0xFF424242, "sem compressão"); free(p);
    one[46] ^= 1; p = picture_decode(one, sizeof one, &w, &h); CHECK(!p, "os dois tamanhos não concordam"); free(p);
  }
  uint8_t huge[sizeof PNG_RGB];
  memcpy(huge, PNG_RGB, sizeof huge); huge[17] = 255;
  CHECK(!picture_decode(huge, sizeof huge, &w, &h), "grande demais");
  /* cortadas e estragadas: sem erro de memória (é o ASan que vê), e o que sair tem tamanho */
  const struct { const uint8_t *d; size_t n; } all[] = {{PNG_RGB, sizeof PNG_RGB}, {PNG_LACE, sizeof PNG_LACE}, {PNG_RGBA, sizeof PNG_RGBA}, {PNG_PAL1, sizeof PNG_PAL1}, {BMP24, sizeof BMP24}, {JPG, sizeof JPG}, {JPG_PROG, sizeof JPG_PROG}};
  int read = 0;
  for (int it = 0; it < 40000; it++) {
    int k = (int)(rnd() % 7);
    size_t n = rnd() % 4 ? all[k].n : rnd() % all[k].n;
    uint8_t *d = malloc(n ? n : 1);
    memcpy(d, all[k].d, n);
    for (uint32_t i = rnd() % 5; i && n; i--) d[rnd() % n] = (uint8_t)rnd();
    if (k < 4 && n > 24) d[16] = d[17] = d[20] = d[21] = 0; /* imagens enormes só gastam tempo */
    if (k == 4 && n > 26) d[20] = d[21] = d[24] = d[25] = 0;
    w = h = 0;
    if ((k < 5 || n < 200 || rnd() % 4 == 0) && (p = picture_decode(d, n, &w, &h))) { read++; ok &= w > 0 && h > 0; volatile uint32_t last = p[(size_t)w * (size_t)h - 1]; (void)last; free(p); }
    free(d);
  }
  CHECK(ok && read > 1000, "estragadas ao acaso: %d ainda lidas", read);
}

/* ---------- o serviço ---------- */
enum { MEM = 0x08000000, MEMN = 0x100000, TO = MEM + 0x1000 };
static N3DS *n; static uint8_t *mem; static KObj *ses; static uint32_t cmd[80];
static uint32_t *call_(uint32_t head, const uint32_t *a, int k) {
  cmd[0] = head; memcpy(&cmd[1], a, (size_t)k * 4);
  n->running = &n->thread[0];
  service_request(&n->thread[0].cpu, ses, cmd);
  n->running = NULL;
  return cmd;
}
#define CALL(id, ...) call_((uint32_t)(id) << 16, (const uint32_t[]){__VA_ARGS__}, (int)(sizeof((const uint32_t[]){__VA_ARGS__}) / 4))
static bool took(uint32_t h) { KObj *o = kobj_get(n, h, KT_EVENT); bool s = o && o->signaled; if (o) o->signaled = false; return s; }
static void ms(int k) { n->now += (uint64_t)k * (ARM11_HZ / 1000); cam_tick(n); }
static uint16_t px(int x, int y, int w) { const uint8_t *p = mem + (TO - MEM) + 2 * (y * w + x); return (uint16_t)(p[0] | p[1] << 8); }

/* ---------- achar o QR Code ---------- */
static void draw_code(uint32_t *p, int w, int h, float cx, float cy, float side, int mods, float turn, uint32_t bg) { /* as três marcas e um miolo qualquer, girados */
  float c = cosf(turn), s = sinf(turn), u = side / (float)mods;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    float dx = (float)x + 0.5f - cx, dy = (float)y + 0.5f - cy;
    int a = (int)floorf((dx * c + dy * s) / u + (float)mods / 2), b = (int)floorf((-dx * s + dy * c) / u + (float)mods / 2);
    if (a < -3 || b < -3 || a >= mods + 3 || b >= mods + 3) { p[y * w + x] = bg; continue; }
    bool dark = false;
    if (a >= 0 && b >= 0 && a < mods && b < mods) {
      int ma = a > mods / 2 ? mods - 1 - a : a, mb = b > mods / 2 ? mods - 1 - b : b;
      if (ma < 8 && mb < 8 && !(a > mods / 2 && b > mods / 2)) { int r = abs(ma - 3) > abs(mb - 3) ? abs(ma - 3) : abs(mb - 3); dark = r < 2 || r == 3; }
      else { uint32_t z = (uint32_t)(a * 131 + b) * 2654435761u; z ^= z >> 15; z *= 2246822519u; dark = z >> 17 & 1; } /* embaralhado: um desenho regular imitaria as marcas */
    }
    p[y * w + x] = dark ? 0xFF202020 : 0xFFF0F0F0;
  }
}
static void test_code(void) {
  static uint32_t p[640 * 480];
  static const struct { int mods; float cx, cy, side, turn; uint32_t bg; } T[] = {
    {21, 100, 90, 84, 0, 0xFFFFFFFF}, {25, 300, 240, 250, 0, 0xFF000000}, {81, 480, 300, 162, 0, 0xFF3070C0}, {81, 320, 240, 405, 0, 0xFFC09060}, {45, 200, 250, 270, 0.12f, 0xFF808080}, {25, 320, 240, 200, 0.7854f, 0xFF404040}, {33, 320, 240, 330, 3.1416f, 0xFFFFFFFF}};
  for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) {
    float b[4] = {0}; int m = 0;
    draw_code(p, 640, 480, T[i].cx, T[i].cy, T[i].side, T[i].mods, T[i].turn, T[i].bg);
    bool ok = picture_code(p, 640, 480, &b[0], &b[1], &b[2], &b[3], &m);
    float half = T[i].side / 2 * (fabsf(cosf(T[i].turn)) + fabsf(sinf(T[i].turn)));
    bool in = ok && fabsf(b[0] - (T[i].cx - half)) < 4 && fabsf(b[1] - (T[i].cy - half)) < 4 && fabsf(b[2] - (T[i].cx + half)) < 4 && fabsf(b[3] - (T[i].cy + half)) < 4;
    CHECK(in && abs(m - T[i].mods) <= (T[i].turn != 0 ? 4 : 0), "código %d: %d %.1f %.1f %.1f %.1f, %d módulos", (int)i, ok, b[0], b[1], b[2], b[3], m);
  }
  float b[4]; int m, wrong = 0;
  for (int it = 0; it < 60; it++) { /* imagens sem código, até as minúsculas: nada achado, nada lido fora */
    int w = it < 30 ? 1 + it : 640, h = it < 30 ? 1 + it * 7 % 31 : 480;
    for (int i = 0; i < w * h; i++) p[i] = it % 3 == 0 ? rnd() << 16 ^ rnd() : it % 3 == 1 ? ((uint32_t)(i % w * 255 / w) * 0x010101u) : ((i / (it + 1)) & 1 ? 0 : 0xFFFFFF);
    wrong += picture_code(p, w, h, &b[0], &b[1], &b[2], &b[3], &m);
  }
  CHECK(!wrong, "sem código, nada: %d", wrong);
}

static void test_service(void) {
  n = calloc(1, sizeof *n); mem = calloc(1, MEMN);
  if (!n || !mem || !n3ds_init(n)) { printf("sem memória\n"); exit(2); }
  n3ds_map_kernel_pages(n);
  mem_map(n, MEM, mem, MEMN, PERM_R | PERM_W);
  n->thread[0].used = true; n->thread[0].tls_va = VA_TLS; n->thread[0].cpu.sys = n;
  if (service_connect(n, "cam:u", &ses)) { printf("sem o cam:u\n"); exit(2); }
  CHECK(!n3ds_cam_on(n) && !n3ds_cam_has(n), "desligada");
  CALL(0x39, 0);
  CHECK(!cmd[1], "liga o driver");
  /* os eventos: válidos (era a falta deles que parava o X), os mesmos a cada pedido, um por porta */
  uint32_t v0 = CALL(5, 1)[3], v1 = CALL(5, 2)[3], v2 = CALL(5, 1)[3], er = CALL(6, 1)[3];
  CHECK(v0 && v1 && er && kobj_get(n, v0, KT_EVENT) == kobj_get(n, v2, KT_EVENT) && kobj_get(n, v0, KT_EVENT) != kobj_get(n, v1, KT_EVENT), "eventos");
  CHECK(CALL(5, 3)[1] == 0xE0E053ED && CALL(1, 4)[1] == 0xE0E053ED && CALL(0x13, 3)[1] == 0xE0E053ED, "porta ou câmera errada");
  /* os limites da transferência */
  CHECK(!CALL(0x0A, 640, 480)[1] && cmd[2] == 4 && CALL(0x0A, 400, 240)[1] == 0xE0E053FD, "linhas: nenhuma quantidade de linhas de 800 bytes dá um múltiplo de 256");
  CHECK(!CALL(0x0D, 512, 384)[1] && cmd[2] == 4096 && !CALL(0x0D, 400, 240)[1] && cmd[2] == 3840, "bytes: %u", (unsigned)cmd[2]);
  CHECK(CALL(0x0D, 333, 1)[1] == 0xE0E053FD && CALL(0x0A, 0, 0)[1] == 0xE0E053FD, "tamanho impossível");
  CALL(0x0B, 3, 3840, 400, 240);
  CHECK(CALL(0x0C, 2)[2] == 3840, "guarda o tamanho");
  /* a imagem: metade vermelha, metade azul */
  uint32_t pic[200 * 100];
  for (int i = 0; i < 200 * 100; i++) pic[i] = i % 200 < 100 ? 0xFF0000FF : 0xFFFF0000;
  CHECK(n3ds_cam_picture(n, pic, 200, 100) && n3ds_cam_has(n), "imagem");
  CALL(0x13, 1); CALL(0x1F, 1, 7, 1); CALL(0x25, 1, 1, 1); CALL(0x20, 1, 8); /* fora direita, 400x240, RGB565, 30 por segundo */
  CHECK(CALL(0x3B, 0)[2] == 1, "câmera ligada");
  uint32_t done = CALL(7, TO, 1, 400 * 240 * 2, 3840, 0, 0)[3];
  CHECK(done && !CALL(8, 1)[2], "pedido antes de filmar: espera");
  ms(100); CHECK(!took(done), "ainda não filma");
  CALL(1, 1);
  CHECK(n3ds_cam_on(n) && CALL(3, 1)[2] == 1 && CALL(3, 3)[2] == 0, "filmando");
  took(v0); ms(20); CHECK(!took(done), "o quadro leva o tempo dele");
  ms(20); CHECK(took(done) && took(v0) && !took(v1) && CALL(8, 1)[2] == 1, "chegou");
  CHECK(px(150, 120, 400) == 0xF800 && px(250, 120, 400) == 0x001F && px(200, 2, 400) == 0xEF5D && px(399, 239, 400) == 0xEF5D, "a imagem no centro, sobre o fundo claro: %04X %04X %04X", px(150, 120, 400), px(250, 120, 400), px(200, 2, 400));
  CHECK(mem[(TO - MEM) + 400 * 240 * 2] == 0, "nem um byte a mais");
  /* espelho, recorte, YUV e o contexto B */
  CALL(0x1D, 1, 1, 1); CALL(0x0E, 1, 1); CALL(0x12, 1, 256, 192, 400, 240);
  CHECK(CALL(0x11, 1)[2] == 72 && cmd[3] == 24 && cmd[4] == 328 && cmd[5] == 216, "recorte no centro");
  memset(mem, 0x5A, MEMN); done = CALL(7, TO, 1, 256 * 192 * 2, 256, 0, 0)[3]; ms(40);
  CHECK(took(done) && px(100, 96, 256) == 0x001F && px(156, 96, 256) == 0xF800 && mem[(TO - MEM) + 256 * 192 * 2] == 0x5A, "espelhada e recortada");
  CALL(0x0E, 1, 0); CALL(0x1F, 1, 2, 2); CALL(0x14, 1, 2); /* contexto B: 160x120, YUV */
  done = CALL(7, TO, 1, 160 * 120 * 2, 256, 0, 0)[3]; ms(40);
  const uint8_t *y = mem + (TO - MEM) + 2 * (60 * 160 + 60);
  CHECK(took(done) && abs(y[0] - 77) < 2 && abs(y[1] - 85) < 2 && y[3] == 255 && y[2] == y[0], "vermelho em YUV: %d %d %d", y[0], y[1], y[3]);
  CHECK(CALL(0x14, 1, 3)[1] == 0xE0E053ED && CALL(0x1F, 1, 8, 1)[1] == 0xE0E053ED && CALL(0x1E, 1, 700, 1, 0, 0, 1, 1, 1)[1] == 0xE0E053FD, "opções que não existem");
  for (int i = 0; i < 200 * 100; i++) pic[i] = i / 200 < 50 ? 0xFF0000FF : 0xFFFF0000; /* vermelho em cima, azul embaixo */
  n3ds_cam_picture(n, pic, 200, 100);
  CALL(0x14, 1, 1); CALL(0x1F, 1, 7, 1); CALL(0x25, 1, 1, 1); CALL(0x0E, 1, 0);
  for (int f = 0; f < 2; f++) {
    CALL(0x1D, 1, f ? 2 : 0, 1); done = CALL(7, TO, 1, 400 * 240 * 2, 3840, 0, 0)[3]; ms(40);
    CHECK(took(done) && px(200, 80, 400) == (f ? 0x001F : 0xF800) && px(200, 160, 400) == (f ? 0xF800 : 0x001F), "%s: %04X %04X", f ? "de cabeça para baixo" : "de pé", px(200, 80, 400), px(200, 160, 400));
  }
  /* um cartão com o QR Code no canto, visto por um jogo que só usa o miolo do sensor (ORAS): o código aparece inteiro e no centro */
  static uint32_t card[400 * 240];
  draw_code(card, 400, 240, 295, 105, 162, 81, 0, 0xFF5080B0);
  n3ds_cam_picture(n, card, 400, 240);
  CALL(0x14, 1, 1); CALL(0x1F, 1, 0, 1); CALL(0x25, 1, 1, 1); CALL(0x1D, 1, 0, 1); CALL(0x0E, 1, 1); CALL(0x12, 1, 400, 240, 640, 480);
  done = CALL(7, TO, 1, 400 * 240 * 2, 3840, 0, 0)[3]; ms(100);
  static uint32_t seen[400 * 240];
  for (int i = 0; i < 400 * 240; i++) seen[i] = px(i % 400, i / 400, 400) >> 5 & 32 ? 0xFFFFFFFF : 0xFF000000;
  float b[4] = {0}; int mods = 0;
  bool found = picture_code(seen, 400, 240, &b[0], &b[1], &b[2], &b[3], &mods);
  CHECK(took(done) && found && mods == 81 && fabsf(b[0] + b[2] - 400) < 4 && fabsf(b[1] + b[3] - 240) < 4 && b[3] - b[1] > 200 && b[3] - b[1] < 230, "enquadrado: %d %.1f %.1f %.1f %.1f %d", found, b[0], b[1], b[2], b[3], mods);
  /* memória ruim, e parar no meio */
  done = CALL(7, 0x100, 1, 0xFFFFFFFF, 256, 0, 0)[3]; ms(40);
  CHECK(took(done), "destino inválido não trava nem escreve");
  done = CALL(7, TO, 1, 1000, 256, 0, 0)[3]; CALL(2, 1); ms(100);
  CHECK(!took(done) && !n3ds_cam_on(n), "parada, não entrega");
  n3ds_cam_picture(n, NULL, 0, 0);
  CHECK(!n3ds_cam_has(n), "imagem retirada");
  for (int i = 1; i < MAX_HANDLES; i++) if (n->handles[i] && n->handles[i]->type == KT_EVENT) { KObj *o = n->handles[i]; n->handles[i] = NULL; if (!--o->refs) free(o); } /* o jogo fecha os eventos */
  CALL(0x13, 5); CALL(1, 3); ms(200);
  CHECK(1, "com os eventos fechados pelo jogo");
  n3ds_cam_picture(n, pic, 200, 100);
  for (int it = 0; it < 200000; it++) {
    for (int i = 1; i < 66; i++) cmd[i] = rnd() % 3 == 0 ? rnd() % 5 : rnd() % 3 == 0 ? rnd() << 16 | rnd() : rnd() % 2 ? rnd() % 700 : MEM + rnd() % (MEMN + 64);
    cmd[0] = (rnd() % 0x40) << 16;
    if (cmd[0] >> 16 == 7) cmd[3] = rnd() % 5000;
    n->running = &n->thread[0]; service_request(&n->thread[0].cpu, ses, cmd); n->running = NULL;
    if (!(rnd() % 50)) ms((int)(rnd() % 100));
    if (!(it % 200)) for (int i = 1; i < MAX_HANDLES; i++) if (n->handles[i] && n->handles[i]->type == KT_EVENT) { KObj *o = n->handles[i]; n->handles[i] = NULL; if (!--o->refs) free(o); }
  }
  CHECK(1, "comandos ao acaso");
  if (--ses->refs == 0) free(ses);
  n->thread[0].used = false;
  n3ds_free(n); free(n); free(mem);
}

int main(void) {
  test_pictures();
  test_code();
  test_service();
  printf("cam_test: %d verificações, %d falhas\n", checks, fails);
  return fails != 0;
}
