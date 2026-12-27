/* Testes do motor sem janela e sem ROM de jogo, com cartuchos sintéticos: modo Color (bancos de VRAM e WRAM, paletas, atributos,
 * prioridade de sprites, HDMA, velocidade dupla), cartuchos (sem MBC, MBC1, MBC3, relógio) e saves. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "testcompat.h"
#include "tone.h"

#include "game.h"
#include "../src/gb.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)
#define W(a, v) gb_write(&g, a, v)
#define R(a) gb_read(&g, a)

static GB g;

/* ---- cabo link: dois motores no mesmo processo, ligados por um socketpair ---- */
#include <fcntl.h>
static GB LA, LB;
/* SB = byte; SC = modo; espera o bit 7 do SC cair; guarda o SB lido em C000; fica parado. */
#define SER_PROG(byte, sc) 0x3E, byte, 0xE0, 0x01, 0x3E, sc, 0xE0, 0x02, 0xF0, 0x02, 0xE6, 0x80, 0x20, 0xFA, 0xF0, 0x01, 0xEA, 0x00, 0xC0, 0x18, 0xFE
static const uint8_t SER_PROG_MASTER[] = {SER_PROG(0x42, 0x81)};
static const uint8_t SER_PROG_SLAVE[] = {SER_PROG(0x99, 0x80)};
static const uint8_t SER_PROG_IDLE[] = {0x3E, 0x99, 0xE0, 0x01, 0x18, 0xFE}; /* SB = 0x99 e para: nunca arma o escravo */
/* 64 transferências seguidas: o mestre manda 1 a 64 (repete o byte quando o escravo ainda não armou e a linha volta 0xFF) e guarda o que recebe a partir de 0xC100; o escravo arma de novo assim que acaba uma e devolve 0x80 | n */
static const uint8_t SER_PROG_MESTRE_64[] = {0x21, 0x00, 0xC1, 0x06, 0x01, 0x78, 0xE0, 0x01, 0x3E, 0x81, 0xE0, 0x02, 0xF0, 0x02, 0xE6, 0x80, 0x20, 0xFA, 0xF0, 0x01, 0xFE, 0xFF, 0x28, 0xED, 0x22, 0x04, 0x78, 0xFE, 0x41, 0x20, 0xE6, 0x18, 0xFE};
static const uint8_t SER_PROG_ESCRAVO_64[] = {0x21, 0x00, 0xC1, 0x06, 0x01, 0x78, 0xF6, 0x80, 0xE0, 0x01, 0x3E, 0x80, 0xE0, 0x02, 0xF0, 0x02, 0xE6, 0x80, 0x20, 0xFA, 0xF0, 0x01, 0x22, 0x04, 0x78, 0xFE, 0x41, 0x20, 0xE8, 0x18, 0xFE};

static void load_prog(GB *m, const uint8_t *code, size_t n, const char *tag) {
  char rom[160];
  snprintf(rom, sizeof rom, PN_TMP GAME_BIN "_link_%s_%d.gb", tag, (int)getpid());
  uint8_t *d = calloc(2, 0x4000);
  memcpy(d + 0x100, code, n);
  d[0x147] = 0x13;
  FILE *f = fopen(rom, "wb"); fwrite(d, 0x4000, 2, f); fclose(f); free(d);
  gb_free(m);
  memset(m, 0, sizeof *m);
  if (!gb_load(m, rom, "")) { puts("gb_load falhou"); exit(2); }
  remove(rom);
}

static void connect_pair(GB *a, GB *b) {
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  link_init(&a->link, GAME_GEN, "Jogo A", 1, GAME_LINK_WINDOW);
  link_init(&b->link, GAME_GEN, "Jogo B", 2, GAME_LINK_WINDOW);
  link_attach(&a->link, sv[0], 0, true);
  link_attach(&b->link, sv[1], 0, false);
  for (int i = 0; i < 6; i++) { link_poll(&a->link, a->dots); link_poll(&b->link, b->dots); }
}
static void run_pair(GB *a, GB *b, int rounds) { for (int i = 0; i < rounds; i++) { gb_run_frame(a); gb_run_frame(b); } }
static char ROMF[96], SAVF[96]; /* um par de arquivos por processo */

/* Carrega um cartucho sobre um arquivo de save que já existe (com `n` bytes de `data`; sem arquivo se data for NULL), no caminho `sav`. */
static bool load_over(int type, int banks, int ramcode, const char *sav, const uint8_t *data, size_t n) {
  uint8_t *d = calloc(banks, 0x4000);
  d[0x100] = 0x18; d[0x101] = 0xFE;
  d[0x147] = type; d[0x149] = ramcode;
  FILE *f = fopen(ROMF, "wb"); fwrite(d, 0x4000, banks, f); fclose(f); free(d);
  gb_free(&g);
  if (data) { f = fopen(sav, "wb"); fwrite(data, 1, n, f); fclose(f); }
  memset(&g, 0, sizeof g);
  return gb_load(&g, ROMF, sav);
}
static size_t file_bytes(const char *path, uint8_t *out, size_t max) {
  FILE *f = fopen(path, "rb");
  size_t n = f ? fread(out, 1, max, f) : 0;
  if (f) fclose(f);
  return n;
}

/* Cartucho de banks bancos de 16 KiB; o conteúdo em 0x200 de cada banco é o número dele. Em 0x100: JR -2 (a CPU fica parada ali). */
static void load(int type, int banks, int ramcode, bool cgb) {
  uint8_t *d = calloc(banks, 0x4000);
  for (int b = 0; b < banks; b++) { d[b * 0x4000 + 0x200] = b & 0xFF; d[b * 0x4000 + 0x201] = b >> 8; }
  d[0x100] = 0x18; d[0x101] = 0xFE;
  d[0x143] = cgb ? 0x80 : 0; d[0x147] = type; d[0x149] = ramcode;
  FILE *f = fopen(ROMF, "wb"); fwrite(d, 0x4000, banks, f); fclose(f); free(d);
  gb_free(&g); /* solta a trava do save do cartucho anterior (e grava o que estava pendente) */
  remove(SAVF);
  memset(&g, 0, sizeof g);
  if (!gb_load(&g, ROMF, SAVF)) { puts("gb_load falhou"); exit(2); }
}
static void put_code(int at, const uint8_t *code, int n) { memcpy(&g.rom[at], code, n); }
static int bank_at_4000(void) { return R(0x4200) | R(0x4201) << 8; }
static void run_frame(void) { gb_run_frame(&g); g.apu.nbuf = 0; }
static void set_bgpal(int pal, int col, unsigned rgb555) { W(0xFF68, 0x80 | (pal * 8 + col * 2)); W(0xFF69, rgb555 & 0xFF); W(0xFF69, rgb555 >> 8); }
static void set_objpal(int pal, int col, unsigned rgb555) { W(0xFF6A, 0x80 | (pal * 8 + col * 2)); W(0xFF6B, rgb555 & 0xFF); W(0xFF6B, rgb555 >> 8); }
static uint32_t px(int x, int y) { return g.fb[y * SCREEN_W + x]; }
static void tile_row(int bank, int tile, int row, uint8_t lo, uint8_t hi) { g.vram[bank * 0x2000 + tile * 16 + row * 2] = lo; g.vram[bank * 0x2000 + tile * 16 + row * 2 + 1] = hi; }
#define MAP(i, v) (g.vram[0x1800 + (i)] = (v))
#define ATTR(i, v) (g.vram[0x2000 + 0x1800 + (i)] = (v))
static void sprite(int i, int y, int x, int tile, int attr) { W(0xFE00 + i * 4, y); W(0xFE01 + i * 4, x); W(0xFE02 + i * 4, tile); W(0xFE03 + i * 4, attr); }

#include "halfstep.h"
#define HALF_COLORS (set_bgpal(0, 0, 0x7FFF), set_bgpal(0, 3, 0x001F), set_objpal(0, 3, 0x03E0))
#include "half_tests.h"

int main(void) {
  snprintf(ROMF, sizeof ROMF, PN_TMP GAME_BIN "_engine_test_%d.gbc", (int)getpid());
  snprintf(SAVF, sizeof SAVF, PN_TMP GAME_BIN "_engine_test_%d.sav", (int)getpid());
  puts("== som sem chiado");
  {
    static GB q; /* só o som */
    apu_reset(&q);
    apu_write(&q, 0xFF24, 0x77); apu_write(&q, 0xFF25, 0x22);     /* volume 7/7, canal 2 dos dois lados */
    apu_write(&q, 0xFF16, 0x80); apu_write(&q, 0xFF17, 0xF0);     /* quadrada de 50%, volume 15 sem envelope */
    apu_write(&q, 0xFF18, 0xD6); apu_write(&q, 0xFF19, 0x86);     /* 1750 (439,8 Hz) e dispara */
    for (int i = 0; i < 4; i++) { q.apu.nbuf = 0; while (q.apu.nbuf < 2048) apu_tick(&q); } /* o nível contínuo do começo some */
    double amp, hiss = tone_residue(q.apu.buf + 400, 1800, 44100, 131072.0 / (2048 - 1750), &amp);
    if (getenv("TOM")) printf("GB quadrada %.1f amp %.0f\n", hiss, amp);
    CHECK(fabs(amp / (15 * 8 * 46200.0 / 480 * 0.6366 * 0.998) - 1) < 0.01, "a quadrada no volume 15 sai no nível de sempre");
    CHECK(hiss < -50, "...e limpa: fora do tom e dos múltiplos dele não sobra chiado");
    while (!q.apu.lev[0]) apu_tick(&q);
    apu_write(&q, 0xFF26, 0x00);
    apu_tick(&q);
    CHECK(q.apu.lev[0] == 0, "desligar o som no trecho alto da onda vale já no ciclo seguinte");
    q.apu.nbuf = 0; while (q.apu.nbuf < 2048) apu_tick(&q);
    q.apu.nbuf = 0; while (q.apu.nbuf < 2048) apu_tick(&q);
    q.apu.nbuf = 0; while (q.apu.nbuf < 2048) apu_tick(&q);
    bool mute = true; for (int i = 0; i < 2 * 2048; i++) if (q.apu.buf[i]) mute = false;
    CHECK(mute, "som desligado: silêncio completo");
  }

  puts("== arranque");
  load(0x00, 2, 0, true);
  CHECK(g.cgb && g.r[7] == 0x11, "cabeçalho com o bit 7 de 0x143: modo Color, A = 0x11 como a BIOS do Color deixa");
  load(0x00, 2, 0, false);
  CHECK(!g.cgb && g.r[7] == 0x01, "sem o bit: Game Boy original, A = 0x01");
  CHECK(R(0xFF4D) == 0xFF && R(0xFF4F) == 0xFF && R(0xFF68) == 0xFF && R(0xFF70) == 0xFF, "registradores do Color leem 0xFF no Game Boy original");
  W(0xFF4F, 1); W(0xFF70, 3);
  CHECK(g.vbk == 0 && g.svbk == 0, "...e a escrita neles é ignorada");

  /* DIV logo depois da BIOS do Color: o contador interno vale 0x1EAC (no Game Boy original, 0xABCC). Medido pelos testes de aparelho real do Gambatte (div/start_inc_*_cgb04c): o
   * programa "nop; jp 0x1000; 13 NOPs; ldh a,(04)" lê 0x1E e, com um NOP a mais (um ciclo de máquina), 0x1F */
  for (int nops = 13; nops <= 14; nops++) {
    load(0x00, 2, 0, true);
    uint8_t head[4] = {0x00, 0xC3, 0x00, 0x10}, body[32]; int n = 0;
    for (int i = 0; i < nops; i++) body[n++] = 0x00;
    body[n++] = 0xF0; body[n++] = 0x04; body[n++] = 0xEA; body[n++] = 0x00; body[n++] = 0xC0; body[n++] = 0x18; body[n++] = 0xFE; /* ldh a,(04) ; ld (C000),a ; jr -2 */
    put_code(0x100, head, 4); put_code(0x1000, body, n);
    run_frame();
    CHECK(R(0xC000) == (nops == 13 ? 0x1E : 0x1F), nops == 13 ? "Color: DIV lido logo depois do boot vale 0x1E (Gambatte div/start_inc_1_cgb04c)" : "Color: um ciclo de máquina depois, DIV vale 0x1F (Gambatte div/start_inc_2_cgb04c)");
  }

  puts("== bancos de VRAM e WRAM");
  load(0x00, 2, 0, true);
  W(0x8000, 0x11); W(0xFF4F, 1);
  CHECK(R(0xFF4F) == 0xFF, "VBK lê 0xFF com o banco 1 (bits altos sempre 1)");
  CHECK(R(0x8000) == 0x00, "banco 1 da VRAM é outro espaço");
  W(0x8000, 0x22); W(0xFF4F, 0);
  CHECK(R(0x8000) == 0x11 && R(0xFF4F) == 0xFE, "o banco 0 guardou o seu valor");
  for (int b = 1; b <= 7; b++) { W(0xFF70, b); W(0xD000, 0x40 + b); }
  W(0xFF70, 5); CHECK(R(0xD000) == 0x45 && R(0xFF70) == 0xFD, "WRAM: o banco 5 em D000 tem o que foi escrito nele");
  W(0xFF70, 0); CHECK(R(0xD000) == 0x41, "SVBK = 0 vale o banco 1");
  W(0xC123, 0x99); W(0xFF70, 6);
  CHECK(R(0xC123) == 0x99, "C000-CFFF é o banco 0 e não muda com o SVBK");
  CHECK(R(0xE123) == 0x99 && R(0xF000) == 0x46, "o eco (E000-FDFF) espelha C000-DDFF com o banco atual");
  W(0xFE00, 0xAB); CHECK(R(0xFE00) == 0xAB, "OAM continua igual");

  puts("== paletas");
  load(0x00, 2, 0, true);
  W(0xFF68, 0x82); W(0xFF69, 0x1F); W(0xFF69, 0x7C); W(0xFF69, 0xE0);
  CHECK(g.bgpal[2] == 0x1F && g.bgpal[3] == 0x7C && g.bgpal[4] == 0xE0, "BCPD com autoincremento grava em sequência");
  CHECK(R(0xFF68) == (0x80 | 5 | 0x40), "BCPS avançou para 5 (bit 6 lê 1)");
  W(0xFF68, 0x02); CHECK(R(0xFF69) == 0x1F && R(0xFF69) == 0x1F && (R(0xFF68) & 0x3F) == 2, "ler BCPD não avança o índice");
  W(0xFF69, 0x55); CHECK((R(0xFF68) & 0x3F) == 2 && g.bgpal[2] == 0x55, "sem autoincremento o índice fica parado");
  W(0xFF68, 0xBF); W(0xFF69, 0x12); CHECK((R(0xFF68) & 0xBF) == 0x80, "depois do índice 63 volta ao 0");
  W(0xFF6A, 0x80); W(0xFF6B, 0x34); W(0xFF6B, 0x12);
  CHECK(g.objpal[0] == 0x34 && g.objpal[1] == 0x12 && g.ocps == 0x82, "paleta de sprites (OCPS/OCPD) igual");
  CHECK(g.bgpal[0] == 0xFF && g.bgpal[1] == 0x7F && g.objpal[2] == 0xFF, "depois da BIOS as paletas estão brancas");

  puts("== tela no modo Color");
  load(0x00, 2, 0, true);
  set_bgpal(1, 0, 0x001F); set_bgpal(0, 1, 0x03E0); set_bgpal(2, 0, 0x0010); set_bgpal(0, 2, 0x7C00);
  ATTR(0, 1); /* mapa (0,0) vazio, paleta 1 */
  run_frame();
  CHECK(px(0, 0) == 0xFFFF0000 && px(8, 0) == 0xFFFFFFFF, "cor 0 da paleta 1 (RGB555 001F = vermelho); outro tile usa a paleta 0 (branco)");
  ATTR(0, 2); run_frame();
  CHECK(px(0, 0) == 0xFF840000, "5 bits viram 8 como (x << 3) | (x >> 2): 16 vira 132");
  tile_row(0, 1, 0, 0x80, 0x00); /* tile 1, linha 0: só o pixel da esquerda */
  MAP(0, 1); ATTR(0, 0); run_frame();
  CHECK(px(0, 0) == 0xFF00FF00 && px(1, 0) == 0xFFFFFFFF, "pixel de cor 1 da paleta 0 (verde) só na esquerda do tile");
  ATTR(0, 0x20); run_frame();
  CHECK(px(7, 0) == 0xFF00FF00 && px(0, 0) == 0xFFFFFFFF, "atributo bit 5: espelha em X");
  ATTR(0, 0x40); run_frame();
  CHECK(px(0, 7) == 0xFF00FF00 && px(0, 0) == 0xFFFFFFFF, "atributo bit 6: espelha em Y");
  tile_row(1, 1, 0, 0x00, 0x80); /* o mesmo tile 1 no banco 1: pixel de cor 2 */
  ATTR(0, 0x08); run_frame();
  CHECK(px(0, 0) == 0xFF0000FF, "atributo bit 3: os dados do tile vêm do banco 1 da VRAM");

  puts("== sprites no modo Color");
  load(0x00, 2, 0, true);
  set_objpal(0, 1, 0x001F); set_objpal(1, 1, 0x7C00);
  for (int r = 0; r < 8; r++) tile_row(0, 2, r, 0xFF, 0x00);
  W(0xFF40, 0x93);
  sprite(0, 16, 8 + 10, 2, 0); sprite(1, 16, 8 + 6, 2, 1);
  run_frame();
  CHECK(px(11, 0) == 0xFFFF0000 && px(7, 0) == 0xFF0000FF, "sobrepostos: vence o de menor índice na OAM, mesmo com X maior");
  load(0x00, 2, 0, false);
  W(0xFF48, 0x04); W(0xFF49, 0x0C); W(0xFF40, 0x93);
  for (int r = 0; r < 8; r++) tile_row(0, 2, r, 0xFF, 0x00);
  sprite(0, 16, 8 + 10, 2, 0); sprite(1, 16, 8 + 6, 2, 0x10);
  run_frame();
  CHECK(px(11, 0) == 0xFF000000 && px(7, 0) == 0xFF000000 && px(15, 0) == 0xFFAAAAAA, "Game Boy original: vence o de menor X (OBP1 aqui = preto; OBP0 = cinza)");

  load(0x00, 2, 0, true);
  set_objpal(0, 1, 0x001F); set_bgpal(0, 1, 0x03E0);
  for (int r = 0; r < 8; r++) { tile_row(0, 2, r, 0xFF, 0x00); tile_row(0, 1, r, 0xFF, 0x00); }
  MAP(0, 1); ATTR(0, 0x80);
  W(0xFF40, 0x93);
  sprite(0, 16, 8, 2, 0);
  run_frame();
  CHECK(px(0, 0) == 0xFF00FF00, "atributo de fundo bit 7: o fundo (cor != 0) fica na frente do sprite");
  W(0xFF40, 0x92); run_frame();
  CHECK(px(0, 0) == 0xFFFF0000, "bit 0 do LCDC desligado no Color: sprites sempre na frente");
  W(0xFF40, 0x93); ATTR(0, 0); sprite(0, 16, 8, 2, 0x80); run_frame();
  CHECK(px(0, 0) == 0xFF00FF00, "atributo do sprite bit 7: fundo (cor != 0) na frente");
  sprite(0, 16, 8 + 8, 2, 0x80); run_frame();
  CHECK(px(8, 0) == 0xFFFF0000, "onde o fundo é cor 0 o sprite aparece mesmo com o bit 7");

  puts("== HDMA");
  load(0x00, 2, 0, true);
  for (int i = 0; i < 48; i++) W(0xC000 + i, 0x10 + i);
  W(0xFF51, 0xC0); W(0xFF52, 0x0F); W(0xFF53, 0x60 | 0x00); W(0xFF54, 0x07); /* bits baixos/altos ignorados */
  W(0xFF55, 0x01); /* GDMA de 2 blocos */
  CHECK(g.stall == 16, "a CPU fica parada 8 ciclos de máquina por bloco");
  gb_stall(&g); /* os bytes passam enquanto a CPU espera */
  CHECK(R(0x8000) == 0x10 && R(0x801F) == 0x2F && R(0x8020) == 0, "GDMA copia 32 bytes de C000 para 8000 (endereços mascarados)");
  CHECK(R(0xFF55) == 0xFF, "terminou: FF55 lê 0xFF");
  W(0xFF4F, 1); W(0xFF51, 0xC0); W(0xFF52, 0x20); W(0xFF53, 0x00); W(0xFF54, 0x00); W(0xFF55, 0x00); gb_stall(&g);
  CHECK(R(0x8000) == 0x30 && g.vram[0x2000] == 0x30, "vai para o banco de VRAM selecionado");
  W(0xFF4F, 0);
  W(0xFF51, 0xC0); W(0xFF52, 0x00); W(0xFF53, 0x01); W(0xFF54, 0x00); /* destino 8100 */
  W(0xFF55, 0x83);        /* HDMA: 4 blocos, um por HBlank */
  CHECK(g.hdma_on && R(0xFF55) == 0x03 && R(0x8100) == 0, "HDMA de HBlank não copia na hora (fora do HBlank)");
  while (g.io[0x44] >= 100) gb_step(&g);
  while (g.io[0x44] < 2) gb_step(&g);
  CHECK(R(0xFF55) == 0x01 && R(0x8100) == 0x10 && R(0x8110) == 0x20 && R(0x8120) == 0, "um bloco por linha: depois de 2 linhas, 2 blocos e FF55 = 1");
  W(0xFF55, 0x00);
  CHECK(!g.hdma_on && R(0xFF55) == 0x80, "escrever 0 cancela; FF55 passa a ler 0x80 | o que foi escrito");
  while (g.io[0x44] < 6) gb_step(&g);
  CHECK(R(0x8120) == 0, "cancelada, não copia mais");

  load(0x00, 2, 0, true);
  for (int i = 0; i < 32; i++) W(0xC000 + i, 0x80 + i);
  W(0xFF51, 0xC0); W(0xFF52, 0x00); W(0xFF53, 0x00); W(0xFF54, 0x00);
  W(0xFF40, 0x11); /* tela desligada: conta como HBlank para o HDMA */
  W(0xFF55, 0x81); gb_stall(&g);
  CHECK(R(0x8000) == 0x80 && R(0x800F) == 0x8F && R(0x8010) == 0 && R(0xFF55) == 0x00, "HDMA começado com a tela desligada leva um bloco na hora (2 blocos pedidos, 1 falta)");
  W(0xFF55, 0x00);
  load(0x00, 2, 0, true);
  for (int i = 0; i < 16; i++) W(0xC000 + i, 0x90 + i);
  W(0xFF51, 0xC0); W(0xFF52, 0x00); W(0xFF53, 0x00); W(0xFF54, 0x00);
  while (g.io[0x44] >= 100) gb_step(&g);
  while (g.ppu_mode != 0) gb_step(&g);
  W(0xFF55, 0x80); gb_stall(&g);
  CHECK(R(0x8000) == 0x90 && R(0xFF55) == 0xFF, "começado em pleno HBlank, leva o bloco daquela linha na hora");

  load(0x00, 2, 0, true); /* origem na VRAM: o DMA não a lê e copia 0xFF (Gambatte dma_vram_read, medido em aparelho real) */
  for (int i = 0; i < 16; i++) W(0x9000 + i, 0x11 + i);
  W(0xFF51, 0x90); W(0xFF52, 0x00); W(0xFF53, 0x80); W(0xFF54, 0x00);
  W(0xFF55, 0x00); gb_stall(&g);
  CHECK(R(0x8000) == 0xFF && R(0x800F) == 0xFF && R(0x9000) == 0x11 && R(0xFF55) == 0xFF, "GDMA com origem na VRAM (9000) copia 0xFF e a origem fica como estava");

  load(0x00, 2, 0, true); /* HDMA1 a HDMA4 nunca escritos: valem 0xFF depois da BIOS (medido no mGBA), então a origem é FFF0 e o destino 9FF0 */
  for (int i = 0; i < 15; i++) W(0xFFF0 + i, 0x40 + i);
  W(0xFFFF, 0x4F);
  W(0xFF55, 0x00); gb_stall(&g);
  CHECK(R(0x9FF0) == 0x40 && R(0x9FFE) == 0x4E && R(0x9FFF) == 0x4F && R(0x8000) == 0, "GDMA sem origem nem destino programados copia FFF0-FFFF para 9FF0-9FFF (valor de repouso 0xFF)");

  /* passar de 9FFF: o bit 5 de HDMA3, ignorado no endereço inicial, decide (Gambatte dma_dst_wrap_1 e _2, de aparelho real) */
  load(0x00, 2, 0, true);
  for (int i = 0; i < 32; i++) W(0xC000 + i, 0x10 + i);
  W(0xFF51, 0xC0); W(0xFF52, 0x00); W(0xFF53, 0x1F); W(0xFF54, 0xF0); W(0xFF55, 0x01); gb_stall(&g);
  CHECK(R(0x9FF0) == 0x10 && R(0x9FFF) == 0x1F && R(0x8000) == 0x20 && R(0x800F) == 0x2F, "GDMA de 32 bytes até 9FF0 com o bit 5 de HDMA3 desligado: depois de 9FFF o destino volta para 8000");
  load(0x00, 2, 0, true);
  for (int i = 0; i < 32; i++) W(0xC000 + i, 0x10 + i);
  W(0xFF51, 0xC0); W(0xFF52, 0x00); W(0xFF53, 0x3F); W(0xFF54, 0xF0); W(0xFF55, 0x01); gb_stall(&g);
  CHECK(R(0x9FF0) == 0x10 && R(0x9FFF) == 0x1F && R(0x8000) == 0 && R(0x800F) == 0, "...com o bit 5 ligado, o que passa de 9FFF se perde e 8000 fica como estava");
  load(0x00, 2, 0, true);
  for (int i = 0; i < 32; i++) W(0xC000 + i, 0x10 + i);
  W(0xFF51, 0xC0); W(0xFF52, 0x00); W(0xFF55, 0x01); gb_stall(&g); /* destino em repouso: 9FF0 com HDMA3 = 0xFF */
  CHECK(R(0x9FF0) == 0x10 && R(0x8000) == 0 && R(0x800F) == 0, "HDMA3 em repouso (0xFF) tem o bit 5 ligado: 32 bytes a partir de 9FF0 também não voltam para 8000");

  load(0x00, 2, 0, true);
  for (int i = 0; i < 16; i++) W(0xC000 + i, 0xA0 + i);
  W(0xFF51, 0xC0); W(0xFF52, 0x00); W(0xFF53, 0x00); W(0xFF54, 0x00);
  while (g.io[0x44] >= 100) gb_step(&g);
  while (g.ppu_phase != 1) gb_step(&g);
  W(0xFF55, 0x00); gb_stall(&g);
  CHECK(R(0x8000) == 0 && R(0xFF55) == 0xFF, "GDMA durante o desenho (modo 3): os bytes que caem nele se perdem, como uma escrita da CPU");

  puts("== velocidade dupla");
  load(0x00, 2, 0, true);
  static const uint8_t two_stops[] = {0x10, 0x00, 0x10, 0x00, 0x18, 0xFE};
  put_code(0x100, two_stops, sizeof two_stops);
  gb_step(&g);
  CHECK(!g.dbl, "STOP sem a troca armada não muda a velocidade");
  g.pc = 0x102; W(0xFF4D, 1);
  CHECK(R(0xFF4D) == 0x7F, "KEY1 lê o bit 0 armado e o bit 7 da velocidade atual");
  int c = gb_step(&g);
  CHECK(g.dbl && R(0xFF4D) == 0xFE && c == 2051, "STOP armado troca para velocidade dupla: o STOP e uma pausa de 2050 ciclos de máquina (2051 no total)");
  g.pc = 0x102; W(0xFF4D, 1); gb_step(&g);
  CHECK(!g.dbl && R(0xFF4D) == 0x7E, "e uma segunda troca volta ao normal");
  g.pc = 0x104;
  run_frame(); uint64_t d0 = g.dots; run_frame();
  uint64_t normal = g.dots - d0;
  g.pc = 0x102; W(0xFF4D, 1); gb_step(&g);
  run_frame(); d0 = g.dots; run_frame();
  CHECK(g.dbl && llabs((long long)normal - T_PER_FRAME) <= 12 && llabs((long long)(g.dots - d0) - T_PER_FRAME) <= 12,
        "vídeo segue o relógio fixo: um quadro dura 70224 ciclos nas duas velocidades");
  int p = g.ppu_dot; gb_tick(&g, 1);
  CHECK(g.ppu_dot - p == 2, "um ciclo de máquina em velocidade dupla avança o vídeo 2 ciclos (4 na velocidade normal)");

  puts("== opcode ilegal");
  load(0x13, 2, 0x03, true);
  g.wram[0] = 0xD3; g.pc = 0xC000; g.ime = true; g.halted = false;
  cpu_step(&g); cpu_step(&g);
  CHECK(g.pc == 0xC000 && !g.ime && g.illegal_op == 0xD3, "opcode ilegal: o aparelho trava no mesmo endereço e desliga as interrupções");

  puts("== EI seguido de HALT");
  load(0x13, 2, 0x03, true);
  g.wram[0] = 0xFB; g.wram[1] = 0x76; g.wram[2] = 0x00;
  g.pc = 0xC000; g.ime = false; g.ei_delay = 0; g.halted = false; g.halt_bug = false; g.ie = 0x01; g.io[0x0F] = 0x01; g.sp = 0xDFF0;
  cpu_step(&g); cpu_step(&g);
  CHECK(!g.halted && !g.halt_bug && g.pc == 0xC002, "EI e HALT com interrupção pendente: o HALT não para nem repete o byte seguinte");
  cpu_step(&g);
  CHECK(g.pc == 0x0040 && g.wram[0x1FEE] == 0x02 && g.wram[0x1FEF] == 0xC0, "...e a interrupção é atendida logo depois do HALT, voltando para o byte seguinte a ele");

  /* sair do HALT por uma interrupção custa um ciclo de máquina a mais quando é a do timer (testes tima do Gambatte, de aparelho real): 6 contra 5 do VBlank */
  load(0x13, 2, 0x03, true);
  g.pc = 0xC000; g.ime = true; g.halted = true; g.ie = 0x04; g.io[0x0F] = 0x04; g.sp = 0xDFF0;
  { int c = cpu_step(&g); CHECK(c == 6 && g.pc == 0x0050, "saída do HALT pelo timer: 1 ciclo de máquina a mais que o despacho (6)"); }
  g.pc = 0xC000; g.ime = true; g.halted = true; g.ie = 0x01; g.io[0x0F] = 0x01; g.sp = 0xDFF0;
  { int c = cpu_step(&g); CHECK(c == 5 && g.pc == 0x0040, "saída do HALT pelo VBlank: só o despacho (5)"); }
  g.pc = 0xC000; g.ime = true; g.halted = true; g.ie = 0x05; g.io[0x0F] = 0x05; g.sp = 0xDFF0;
  { int c = cpu_step(&g); CHECK(c == 5 && g.pc == 0x0040, "com o VBlank e o timer pendentes, a prioridade é do VBlank e não há ciclo a mais"); }
  /* o STAT do modo 0 que sobe no último ponto de um passo (mode0_dot & 3 == 3) só vale no passo seguinte, e só sem IME (late_m0int_halt e m0irq_m0stat do Gambatte) */
  g.wram[0] = 0x00;
  g.pc = 0xC000; g.ime = false; g.halted = true; g.ie = 0x02; g.io[0x0F] = 0x02; g.ppu_mode0_dot = 252;
  { int c0 = cpu_step(&g);
    g.pc = 0xC000; g.ime = false; g.halted = true; g.ie = 0x02; g.io[0x0F] = 0x02; g.ppu_mode0_dot = 255;
    int c3 = cpu_step(&g); CHECK(c3 == c0 + 1, "saída do HALT pelo STAT sem IME com o fim do desenho no último ponto de um passo: 1 ciclo de máquina a mais");
    g.pc = 0xC000; g.ime = false; g.halted = true; g.ie = 0x02; g.io[0x0F] = 0x02; g.ppu_mode0_dot = 254;
    CHECK(cpu_step(&g) == c0, "...e no ponto 254 não há ciclo a mais"); }
  g.pc = 0xC000; g.ime = true; g.halted = true; g.ie = 0x02; g.io[0x0F] = 0x02; g.ppu_mode0_dot = 255; g.sp = 0xDFF0;
  { int c = cpu_step(&g); CHECK(c == 5 && g.pc == 0x0048, "com IME a saída do HALT pelo STAT não demora: só o despacho (5)"); }

  puts("== temporização por ciclo de máquina");
  load(0x00, 2, 0, true);
  {
    static const struct { const char *nome; uint8_t code[3]; uint8_t f; int ciclos; } I[] = {
        {"NOP", {0x00}, 0, 1}, {"LD BC,nn", {0x01, 0, 0xD0}, 0, 3}, {"INC BC", {0x03}, 0, 2}, {"ADD HL,BC", {0x09}, 0, 2}, {"LD (nn),SP", {0x08, 0, 0xD0}, 0, 5},
        {"JR e", {0x18, 2}, 0, 3}, {"JR NZ (salta)", {0x20, 2}, 0, 3}, {"JR NZ (não salta)", {0x20, 2}, FZ, 2},
        {"JP nn", {0xC3, 0x10, 0xC0}, 0, 4}, {"JP NZ (salta)", {0xC2, 0x10, 0xC0}, 0, 4}, {"JP NZ (não salta)", {0xC2, 0x10, 0xC0}, FZ, 3}, {"JP (HL)", {0xE9}, 0, 1},
        {"CALL nn", {0xCD, 0x10, 0xC0}, 0, 6}, {"CALL NZ (não salta)", {0xC4, 0x10, 0xC0}, FZ, 3},
        {"RET", {0xC9}, 0, 4}, {"RET NZ (salta)", {0xC0}, 0, 5}, {"RET NZ (não salta)", {0xC0}, FZ, 2}, {"RETI", {0xD9}, 0, 4}, {"RST 38", {0xFF}, 0, 4},
        {"PUSH BC", {0xC5}, 0, 4}, {"POP BC", {0xC1}, 0, 3}, {"ADD SP,e", {0xE8, 1}, 0, 4}, {"LD HL,SP+e", {0xF8, 1}, 0, 3}, {"LD SP,HL", {0xF9}, 0, 2},
        {"LD (HL),n", {0x36, 0}, 0, 3}, {"INC (HL)", {0x34}, 0, 3}, {"LDH (n),A", {0xE0, 0x80}, 0, 3}, {"LD (nn),A", {0xEA, 0, 0xD0}, 0, 4},
        {"RLC B", {0xCB, 0x00}, 0, 2}, {"BIT 0,(HL)", {0xCB, 0x46}, 0, 3}, {"RLC (HL)", {0xCB, 0x06}, 0, 4},
    };
    for (unsigned i = 0; i < sizeof I / sizeof *I; i++) {
      memcpy(g.wram, I[i].code, 3);
      g.pc = 0xC000; g.f = I[i].f; g.sp = 0xDFF0; g.ime = false; g.halted = false; g.r[4] = 0xD0; g.r[5] = 0;
      char msg[64]; snprintf(msg, sizeof msg, "%s leva %d ciclos de máquina", I[i].nome, I[i].ciclos);
      CHECK(gb_step(&g) == I[i].ciclos, msg);
    }
  }
  /* timer: o TIMA estoura para 0, lê 0 por um ciclo e só então recebe o TMA, com a interrupção; escrever no TIMA ainda no ciclo do 0 cancela tudo */
  load(0x00, 2, 0, true);
  g.io[0x40] = 0; g.io[0x0F] = 0;
  g.io[0x07] = 0x05; g.sysclk = 0x0C; g.io[0x05] = 0xFF; g.io[0x06] = 0x23;
  gb_tick(&g, 1);
  CHECK(R(0xFF05) == 0 && !(g.io[0x0F] & 4), "TIMA estoura: lê 0 por um ciclo e a interrupção ainda não saiu");
  gb_tick(&g, 1);
  CHECK(R(0xFF05) == 0x23 && (g.io[0x0F] & 4), "no ciclo seguinte recebe o TMA e pede a interrupção");
  W(0xFF05, 0x99); CHECK(R(0xFF05) == 0x23, "no ciclo da recarga uma escrita no TIMA é ignorada");
  W(0xFF06, 0x77); CHECK(R(0xFF05) == 0x77, "no ciclo da recarga o TIMA acompanha uma escrita no TMA");
  g.io[0x0F] = 0; g.io[0x05] = 0xFF; g.sysclk = 0x0C; g.tima_state = 0; gb_tick(&g, 1);
  W(0xFF05, 0x55); gb_tick(&g, 3);
  CHECK(R(0xFF05) == 0x55 && !(g.io[0x0F] & 4), "escrever no TIMA enquanto lê 0 cancela a recarga e a interrupção");
  g.io[0x05] = 0x10; g.sysclk = 0x08; W(0xFF04, 0);
  CHECK(R(0xFF05) == 0x11 && g.sysclk == 0, "zerar o DIV com o bit do timer em 1 derruba o sinal e conta um tique");
  g.io[0x05] = 0x20; g.sysclk = 0x08; W(0xFF07, 0x01);
  CHECK(R(0xFF05) == 0x21, "desligar o timer com o sinal em 1 também conta um tique");
  /* EI depois de EI: a interrupção entra logo depois do segundo, e um IE sobrescrito pelo próprio empilhamento cancela o despacho */
  load(0x00, 2, 0, true);
  g.io[0x40] = 0;
  static const uint8_t ei_ei[] = {0xFB, 0xFB, 0x00};
  memcpy(g.wram, ei_ei, sizeof ei_ei);
  g.pc = 0xC000; g.sp = 0xDFF0; g.ime = false; g.ie = 1; g.io[0x0F] = 1;
  gb_step(&g); int ime1 = g.ime; gb_step(&g); int ime2 = g.ime; gb_step(&g);
  CHECK(!ime1 && ime2 && g.pc == 0x0040, "EI; EI: o segundo EI não adia; o despacho vem logo depois dele");
  g.pc = 0x0200; g.sp = 0x0000; g.ime = true; g.ie = 1; g.io[0x0F] = 1;
  gb_step(&g);
  CHECK(g.pc == 0 && (g.io[0x0F] & 1) && g.ie == 0x02, "o byte alto do PC empilhado em IE apaga o pedido: despacho cancelado, PC = 0 e IF fica");
  /* DMA de OAM: o primeiro byte sai 2 ciclos depois da escrita, um por ciclo; no meio, a origem e a OAM não respondem e a HRAM sim */
  load(0x00, 2, 0, true);
  g.io[0x40] = 0;
  for (int i = 0; i < 0xA0; i++) { g.wram[0x100 + i] = 0x40 + i; g.oam[i] = 0; }
  g.hram[0] = 0x5A;
  W(0xFF46, 0xC1);
  gb_tick(&g, 2);
  CHECK(g.oam[0] == 0 && gb_cpu_read(&g, 0xC000) == 0xFF && gb_cpu_read(&g, 0xFE00) == 0xFF && gb_cpu_read(&g, 0xFF80) == 0x5A,
        "DMA de OAM: antes do primeiro byte, a WRAM e a OAM leem 0xFF e a HRAM responde");
  gb_cpu_write(&g, 0xC000, 0x11); CHECK(g.wram[0] != 0x11, "...e a escrita na origem se perde");
  gb_tick(&g, 1);
  CHECK(g.oam[0] == 0x40 && g.dma_left == 0x9F, "o primeiro byte sai no terceiro ciclo");
  gb_tick(&g, 158);
  CHECK(g.dma_left == 1 && gb_cpu_read(&g, 0xC000) == 0xFF, "no ciclo do último byte o barramento ainda está tomado");
  gb_tick(&g, 1);
  CHECK(g.dma_left == 0 && g.oam[0x9F] == 0x40 + 0x9F && gb_cpu_read(&g, 0xC000) == g.wram[0] && gb_cpu_read(&g, 0xFE00) == 0x40, "terminado, tudo volta a responder e a OAM tem os 160 bytes");
  load(0x00, 2, 0, true);
  g.io[0x40] = 0; g.rom[0x1234] = 0xAB;
  W(0xFF46, 0xC1);
  CHECK(gb_cpu_read(&g, 0x1234) == 0xAB, "no Color a WRAM tem o seu barramento: a ROM continua respondendo durante o DMA da WRAM");
  load(0x00, 2, 0, false);
  g.io[0x40] = 0; g.rom[0x1234] = 0xAB;
  W(0xFF46, 0xC1);
  CHECK(gb_cpu_read(&g, 0x1234) == 0xFF, "no original a ROM e a WRAM dividem o barramento: a ROM lê 0xFF durante o DMA da WRAM");
  /* vídeo: com a tela ligada, o modo 3 começa 75 pontos depois e dura 172 + (SCX & 7) pontos; nele a VRAM não responde, e a OAM só no HBlank e no VBlank */
  load(0x00, 2, 0, true);
  W(0xFF40, 0x00); g.vram[0] = 0x77; g.oam[0] = 0x66;
  W(0xFF40, 0x91);
  CHECK(g.ppu_dot == 3, "ligar a tela no Color em velocidade simples: a linha 0 começa no ponto 3");
  gb_tick(&g, 19);
  CHECK(g.ppu_mode == 0 && (R(0xFF41) & 3) == 0 && g.ppu_phase == 0, "ligar a tela: o STAT mostra o modo 0 até o desenho começar");
  CHECK(gb_cpu_read(&g, 0x8000) == 0x77 && gb_cpu_read(&g, 0xFE00) == 0xFF, "...mas a OAM já não responde (varredura)");
  gb_tick(&g, 1);
  CHECK(g.ppu_mode == 3 && gb_cpu_read(&g, 0x8000) == 0xFF && gb_cpu_read(&g, 0xFE00) == 0xFF, "80 pontos depois da escrita: modo 3, com a VRAM e a OAM fora");
  gb_cpu_write(&g, 0x8000, 0x11); CHECK(g.vram[0] == 0x77, "a escrita na VRAM no modo 3 se perde");
  gb_tick(&g, 42);
  CHECK(g.ppu_mode == 3, "o desenho dura 172 pontos");
  gb_tick(&g, 1);
  CHECK(g.ppu_mode == 0 && gb_cpu_read(&g, 0x8000) == 0x77 && gb_cpu_read(&g, 0xFE00) == 0x66, "...e o HBlank devolve a VRAM e a OAM");
  W(0xFF40, 0x00); W(0xFF43, 3); W(0xFF40, 0x91);
  gb_tick(&g, 62); CHECK(g.ppu_mode == 3, "SCX & 7 = 3 prolonga o desenho: ainda modo 3 um ciclo antes");
  gb_tick(&g, 1); CHECK(g.ppu_mode == 0, "...e o HBlank vem 3 pontos depois");
  g.dbl = true; W(0xFF40, 0x00); W(0xFF40, 0x91); CHECK(g.ppu_dot == 5, "velocidade dupla: a linha 0 começa no ponto 5"); g.dbl = false;
  W(0xFF40, 0x00); W(0xFF43, 0); W(0xFF40, 0x91);
  { /* o fim do desenho com SCX & 7 não segue a soma: um ponto antes com 4 e com 7, dois antes com 6 (Gambatte: m0irq_m0stat_scx4_2 e os *_scx6/7_m3stat_ds_1); só os 3 bits baixos valem */
    static const int fim[8] = {252, 253, 254, 255, 255, 257, 256, 258};
    for (int scx = 0; scx < 8; scx++) {
      W(0xFF40, 0x00); W(0xFF43, scx | 0x18); W(0xFF40, 0x91); gb_tick(&g, 20);
      char msg[96]; snprintf(msg, sizeof msg, "SCX & 7 = %d: o desenho acaba no ponto %d", scx, fim[scx]);
      CHECK(g.ppu_phase == 1 && g.ppu_mode0_dot == fim[scx], msg);
    }
    W(0xFF40, 0x00); W(0xFF43, 0); W(0xFF40, 0x91);
  }
  /* o que a CPU enxerga perto do fim do desenho (calibrado pelos testes de aparelho real do Gambatte: vram_m3, oam_access, m2int_m3stat, sprites; o intr_2_mode0_timing e o intr_2_oam_ok_timing
   * do Mooneye limitam o avanço a 3): a leitura acontece 3 pontos adiante do ponto em que o motor está, e a escrita vale no ponto do motor */
  W(0xFF40, 0x00); W(0xFF43, 0); W(0xFF40, 0x91);
  g.vram[0] = 0x55; g.oam[0] = 0x44; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252;
  g.ppu_dot = 248; CHECK((R(0xFF41) & 3) == 3 && gb_cpu_read(&g, 0x8000) == 0xFF && gb_cpu_read(&g, 0xFE00) == 0xFF, "4 pontos antes do fim do desenho: o STAT ainda mostra 3 e a VRAM e a OAM estão fora");
  g.ppu_dot = 249; CHECK((R(0xFF41) & 3) == 0 && gb_cpu_read(&g, 0x8000) == 0x55 && gb_cpu_read(&g, 0xFE00) == 0x44, "3 pontos antes: o STAT já mostra 0 e a leitura já vê a VRAM e a OAM");
  g.ppu_dot = 251; gb_cpu_write(&g, 0x8000, 0x11); CHECK(g.vram[0] == 0x55, "a escrita na VRAM ainda se perde 1 ponto antes do fim do desenho");
  g.ppu_dot = 252; gb_cpu_write(&g, 0x8000, 0x11); CHECK(g.vram[0] == 0x11, "...e vale no ponto do fim do desenho");
  /* uma escrita no STAT chega ao vídeo 1 ponto depois do ponto do motor; desligar o bit do modo 0 em velocidade simples demora 4 (um passo de máquina) */
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x08); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252;
  g.ppu_dot = 247; W(0xFF41, 0x00); CHECK(!(g.io[0x0F] & 2) && g.ppu_phase == 1, "STAT desligado 5 pontos antes do fim do desenho: a escrita chega a tempo e a interrupção do modo 0 não sai");
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x08); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252;
  g.ppu_dot = 248; W(0xFF41, 0x00); CHECK((g.io[0x0F] & 2) && g.ppu_phase == 2, "...e 4 pontos antes a escrita já chega tarde: a interrupção do modo 0 saiu, com o STAT de antes (disable_scx*_2 do Gambatte)");
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x00); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252;
  g.ppu_dot = 250; W(0xFF41, 0x08); CHECK(g.ppu_phase == 1 && !(g.io[0x0F] & 2), "LIGAR o bit do modo 0 não demora: a escrita 2 pontos antes ainda não vê o fim do desenho");
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x08); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252;
  g.dbl = true; g.ppu_dot = 250; W(0xFF41, 0x00); CHECK(!(g.io[0x0F] & 2) && g.ppu_phase == 1, "velocidade dupla: desligar 2 pontos antes ainda chega a tempo (só a velocidade simples demora 4)");
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x08); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252;
  g.ppu_dot = 251; W(0xFF41, 0x00); CHECK((g.io[0x0F] & 2) && g.ppu_phase == 2, "velocidade dupla: 1 ponto antes a escrita já enxerga o fim do desenho e a interrupção sai");
  g.dbl = false;

  g.dbl = true; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_dot = 251; CHECK((R(0xFF41) & 3) == 3 && gb_cpu_read(&g, 0x8000) == 0xFF, "velocidade dupla: a leitura acontece no ponto do motor; 1 ponto antes o STAT ainda mostra 3");
  g.ppu_dot = 252; CHECK((R(0xFF41) & 3) == 0 && gb_cpu_read(&g, 0x8000) == g.vram[0], "velocidade dupla: no ponto do fim do desenho o STAT mostra 0 e a VRAM aparece");
  g.dbl = false;
  /* escritas com latência (bateria Gambatte de aparelho real): a CPU escreve no começo do ciclo, mas LYC e HDMA5 só chegam ao vídeo um ciclo inteiro depois, e o STAT que desliga a fonte do LYC 3 pontos depois */
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x40); W(0xFF45, 11); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 2; g.ppu_mode = 0; g.ppu_ly = 10; g.io[0x44] = 10; g.ppu_dot = 455;
  gb_cpu_write(&g, 0xFF45, 0x50); CHECK((g.io[0x0F] & 2) && g.ppu_ly == 11 && g.io[0x45] == 0x50, "LYC escrito 1 ponto antes do fim da linha: a linha compara com o LYC de antes (lycdisable_ff45 do Gambatte) e o valor novo vale depois");
  gb_tick(&g, 1); CHECK(g.ppu_dot == 3 && g.pre_dots == 0, "...e o resto do ciclo anda só os pontos que faltam (4 menos a latência), sem andar duas vezes");
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x40); W(0xFF45, 11); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 2; g.ppu_mode = 0; g.ppu_ly = 10; g.io[0x44] = 10; g.ppu_dot = 455;
  g.dbl = true; gb_cpu_write(&g, 0xFF45, 0x50); CHECK(!(g.io[0x0F] & 2) && g.ppu_ly == 10 && g.io[0x45] == 0x50, "velocidade dupla: a escrita em LYC não tem latência (o vídeo só anda no fim do ciclo)"); g.dbl = false;
  gb_tick(&g, 1);
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x40); W(0xFF45, 11); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 2; g.ppu_mode = 0; g.ppu_ly = 10; g.io[0x44] = 10; g.ppu_dot = 453;
  gb_cpu_write(&g, 0xFF41, 0x00); CHECK((g.io[0x0F] & 2) && g.ppu_ly == 11, "STAT que desliga a fonte do LYC 3 pontos antes do fim da linha: a interrupção do LYC ainda sai (lycdisable_ff41 do Gambatte)");
  gb_tick(&g, 1);
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x40); W(0xFF45, 11); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 2; g.ppu_mode = 0; g.ppu_ly = 10; g.io[0x44] = 10; g.ppu_dot = 452;
  gb_cpu_write(&g, 0xFF41, 0x40); CHECK(!(g.io[0x0F] & 2) && g.ppu_ly == 10, "...e uma escrita no STAT que não desliga a fonte do LYC não tem latência: a linha ainda não acabou");
  gb_tick(&g, 1);
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x00); g.io[0x0F] = 0; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252; g.ppu_dot = 251; g.hdma_on = true; g.hdma_len = 3; g.hdma_left = 0;
  gb_cpu_write(&g, 0xFF55, 0x03); CHECK(g.hdma_left == 16 && !g.hdma_on && g.ppu_phase == 2,"HDMA5 cancelando a transferência de HBlank 1 ponto antes do fim do desenho: o bloco dessa linha já foi (hdma_late_disable do Gambatte)");
  gb_tick(&g, 1);
  g.hdma_on = false; g.hdma_left = 0;
  /* paletas do Color (BCPD/OCPD): no desenho a leitura dá 0xFF e a escrita se perde, mas o índice automático avança (os testes cgbpal_m3 do Gambatte; o mGBA também perde a escrita) */
  W(0xFF68, 0x80); W(0xFF69, 0x12); W(0xFF6A, 0x80); W(0xFF6B, 0x34);
  g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252; g.ppu_dot = 200;
  W(0xFF68, 0x80); CHECK(R(0xFF69) == 0xFF && R(0xFF6B) == 0xFF, "no desenho a leitura da paleta dá 0xFF");
  W(0xFF69, 0x56); CHECK(g.bgpal[0] == 0x12 && (g.bcps & 0x3F) == 1, "...a escrita se perde, mas o índice automático avança");
  W(0xFF6A, 0x80); W(0xFF6B, 0x78); CHECK(g.objpal[0] == 0x34 && (g.ocps & 0x3F) == 1, "...igual na paleta de sprites");
  g.ppu_phase = 2; g.ppu_mode = 0; g.ppu_dot = 260; W(0xFF68, 0x80);
  CHECK(R(0xFF69) == 0x12, "no HBlank a leitura volta"); W(0xFF69, 0x9A); CHECK(g.bgpal[0] == 0x9A, "...e a escrita também");
  g.ppu_phase = 0; g.ppu_mode = 2; g.ppu_dot = 76; W(0xFF68, 0x80); CHECK(R(0xFF69) == 0x9A, "3 pontos antes do desenho a paleta ainda responde");
  g.ppu_dot = 77; CHECK(R(0xFF69) == 0xFF, "...e a leitura já não responde a partir de 3 pontos antes do desenho começar");
  g.ppu_phase = 3; g.ppu_mode = 1; g.ppu_dot = 100; CHECK(R(0xFF69) == 0x9A, "no VBlank a paleta responde");
  W(0xFF40, 0x00); W(0xFF43, 0); W(0xFF40, 0x91);
  g.ppu_phase = 3; g.ppu_mode = 1; g.ppu_ly = 152; g.io[0x44] = 152; g.ppu_dot = 452;
  gb_tick(&g, 1); CHECK(R(0xFF44) == 153, "linha 153: LY lê 153...");
  gb_tick(&g, 1); CHECK(R(0xFF44) == 153, "...pelos 8 primeiros pontos");
  gb_tick(&g, 1); CHECK(R(0xFF44) == 0 && g.ppu_mode == 1, "...e depois lê 0 enquanto o VBlank ainda dura");
  gb_tick(&g, 112); CHECK(g.ppu_phase == 0 && g.ppu_mode == 2 && R(0xFF44) == 0, "a linha 0 começa 448 pontos depois");
  puts("== porta de infravermelho");
  load(0x00, 2, 0, true);
  W(0xFF56, 0xC1);
  CHECK((R(0xFF56) & 0xC1) == 0xC1 && (R(0xFF56) & 2) == 2, "RP guarda os bits 0, 6 e 7; sem outro aparelho o bit 1 lê 1 (nenhuma luz)");

  puts("== sem MBC e MBC1");
  load(0x00, 2, 0, false);
  W(0x2000, 1); W(0x4000, 3);
  CHECK(bank_at_4000() == 1, "sem MBC: nada muda de banco");
  load(0x03, 64, 0x03, false);
  CHECK(g.mbc == 1 && bank_at_4000() == 1, "tipo 0x03 é MBC1; liga no banco 1");
  W(0x2000, 0); CHECK(bank_at_4000() == 1, "MBC1: banco 0 vira 1");
  W(0x2000, 0x1F); W(0x4000, 1); CHECK(bank_at_4000() == 0x3F, "MBC1: 5 bits do registrador baixo + 2 do alto (aqui só 64 bancos)");
  W(0x6000, 1); CHECK(R(0x0200) == 0x20, "MBC1 modo 1: o banco alto também vale em 0000-3FFF");
  W(0x6000, 0); CHECK(R(0x0200) == 0, "MBC1 modo 0: 0000-3FFF é sempre o banco 0");
  W(0x0000, 0x0A); W(0x6000, 1); W(0x4000, 2); W(0xA000, 0x77); W(0x4000, 0); W(0xA000, 0x66); W(0x4000, 2);
  CHECK(R(0xA000) == 0x77, "MBC1 modo 1: o registrador alto escolhe o banco de RAM");

  puts("== MBC3 e MBC30");
  load(0x13, 128, 0x03, false);
  W(0x2000, 0); CHECK(bank_at_4000() == 1, "MBC3: banco 0 vira 1");
  W(0x2000, 0xC5); CHECK(bank_at_4000() == 0x45, "MBC3 de até 2 MiB: 7 bits");
  load(0x13, 256, 0x03, false);
  W(0x2000, 0xC5); CHECK(bank_at_4000() == 0xC5, "MBC30 (4 MiB): 8 bits");

  puts("== relógio do MBC3");
  load(0x10, 128, 0x03, true);
  g.rtc.wall = false; g.rtc.last = g.dots;
  CHECK(g.rtc.present, "tipo 0x10 tem relógio");
  W(0x0000, 0x0A);
  W(0x4000, 0x08); W(0xA000, 0xFF); W(0x4000, 0x09); W(0xA000, 0xFF); W(0x4000, 0x0A); W(0xA000, 0xFF); W(0x4000, 0x0B); W(0xA000, 0x12); W(0x4000, 0x0C); W(0xA000, 0xFF);
  W(0x6000, 0); W(0x6000, 1);
  W(0x4000, 0x08); int s = R(0xA000); W(0x4000, 0x09); int m = R(0xA000); W(0x4000, 0x0A); int h = R(0xA000);
  W(0x4000, 0x0B); int dl = R(0xA000); W(0x4000, 0x0C); int dh = R(0xA000);
  CHECK(s == 0x3F && m == 0x3F && h == 0x1F && dl == 0x12 && dh == 0xC1, "bits válidos: 6 (S, M), 5 (H), 8 (DL), bits 0, 6 e 7 (DH)");
  W(0x4000, 0x0C); W(0xA000, 0); W(0x4000, 0x09); W(0xA000, 59); W(0x4000, 0x0A); W(0xA000, 23); W(0x4000, 0x0B); W(0xA000, 255);
  W(0x4000, 0x08); W(0xA000, 58);
  g.dots += DOTS_PER_SEC / 2;
  W(0x6000, 0); W(0x6000, 1);
  CHECK(R(0xA000) == 58, "meio segundo depois o segundo ainda é 58");
  g.dots += DOTS_PER_SEC / 2;
  CHECK(R(0xA000) == 58, "sem travar (latch) de novo, o valor lido não muda");
  W(0x6000, 0); W(0x6000, 1);
  CHECK(R(0xA000) == 59, "0 e depois 1 em 6000 trava o relógio: 1 s depois, 59");
  g.dots += DOTS_PER_SEC;
  W(0x6000, 0); W(0x6000, 1);
  W(0x4000, 0x08); s = R(0xA000); W(0x4000, 0x09); m = R(0xA000); W(0x4000, 0x0A); h = R(0xA000); W(0x4000, 0x0B); dl = R(0xA000); W(0x4000, 0x0C); dh = R(0xA000);
  CHECK(s == 0 && m == 0 && h == 0 && dl == 0 && dh == 0x01, "59 s, 59 min, 23 h do dia 255 viram 00:00:00 do dia 256 (bit 8 do dia em DH)");
  W(0x4000, 0x0B); W(0xA000, 255); W(0x4000, 0x0C); W(0xA000, 0x01); W(0x4000, 0x0A); W(0xA000, 23); W(0x4000, 0x09); W(0xA000, 59); W(0x4000, 0x08); W(0xA000, 59);
  g.dots += DOTS_PER_SEC;
  W(0x6000, 0); W(0x6000, 1); W(0x4000, 0x0C);
  CHECK(R(0xA000) == 0x80, "dia 511, 23:59:59 + 1 s: estouro (bit 7 de DH) e dia 0");
  g.dots += 2 * DOTS_PER_SEC * 86400LL;
  W(0x6000, 0); W(0x6000, 1);
  CHECK(R(0xA000) == 0x80, "o estouro fica ligado até o jogo apagar");
  W(0x4000, 0x0C); W(0xA000, 0x40); W(0x4000, 0x08); W(0xA000, 10);
  g.dots += 5 * DOTS_PER_SEC;
  W(0x6000, 0); W(0x6000, 1);
  CHECK(R(0xA000) == 10, "parado (bit 6 de DH): o relógio não anda");

  load(0x10, 128, 0x03, true);
  g.rtc.wall = false; g.rtc.last = g.dots;
  W(0x0000, 0x0A);
  W(0x4000, 0x0A); W(0xA000, 5); W(0x4000, 0x09); W(0xA000, 62); W(0x4000, 0x08); W(0xA000, 63);
  g.dots += DOTS_PER_SEC;
  W(0x6000, 0); W(0x6000, 1);
  W(0x4000, 0x08); s = R(0xA000); W(0x4000, 0x09); m = R(0xA000);
  CHECK(s == 0 && m == 62, "segundos passam de 63 para 0 sem 'vai um' (o vai-um só vem do 59)");
  W(0x4000, 0x09); W(0xA000, 60); W(0x4000, 0x0A); W(0xA000, 24); W(0x4000, 0x08); W(0xA000, 59);
  g.dots += DOTS_PER_SEC;
  W(0x6000, 0); W(0x6000, 1);
  W(0x4000, 0x08); s = R(0xA000); W(0x4000, 0x09); m = R(0xA000); W(0x4000, 0x0A); h = R(0xA000);
  CHECK(s == 0 && m == 61 && h == 24, "minuto 60 com segundos em 59: o minuto sobe para 61 (hora fora da faixa continua sem 'vai um')");
  W(0x4000, 0x08); W(0xA000, 10);
  g.dots += DOTS_PER_SEC * 7 / 10;
  W(0x4000, 0x09); W(0xA000, 1); /* escrever os minutos não mexe na fração do segundo */
  g.dots += DOTS_PER_SEC * 4 / 10;
  W(0x6000, 0); W(0x6000, 1); W(0x4000, 0x08);
  CHECK(R(0xA000) == 11, "fração do segundo: 0,7 s + escrita em M + 0,4 s = passou 1 s");
  W(0x4000, 0x08); W(0xA000, 20);
  g.dots += DOTS_PER_SEC * 7 / 10;
  W(0xA000, 30); /* escrever os segundos zera a fração */
  g.dots += DOTS_PER_SEC * 4 / 10;
  W(0x6000, 0); W(0x6000, 1);
  CHECK(R(0xA000) == 30, "fração do segundo: 0,7 s + escrita em S + 0,4 s = ainda não passou 1 s");

  puts("== save com o relógio");
  {
    /* C15: o carimbo de 64 bits do rodapé com o bit alto ligado não pode virar um deslocamento com sinal que estoura (comportamento indefinido: só o UBSan vê);
     * um carimbo assim, no futuro ou negativo, é descartado e a sincronização recomeça de agora */
    load(0x10, 128, 0x03, true);
    uint8_t foot[48] = {0};
    foot[44] = 1; foot[47] = 0x80; /* 0x8000000000000001 */
    g.rtc.wall = true; g.rtc.last = 0;
    time_t antes = time(NULL);
    rtc_load_footer(&g, foot, sizeof foot);
    CHECK(g.rtc.last >= antes && g.rtc.last <= time(NULL), "rodapé de relógio com o bit alto do carimbo ligado: o carimbo é descartado e vale o instante de agora");
    foot[44] = 0; foot[45] = 0; foot[46] = 0; foot[47] = 0; foot[40] = 0x10; /* 16 s depois de 1970: passado válido, é mantido */
    rtc_load_footer(&g, foot, sizeof foot);
    CHECK(g.rtc.last == 16, "rodapé com um carimbo no passado: é mantido");
    g.rtc.wall = false;
  }
  load(0x10, 128, 0x03, true);
  g.rtc.last = time(NULL);
  W(0x0000, 0x0A);
  W(0x4000, 0x0C); W(0xA000, 0x00); W(0x4000, 0x08); W(0xA000, 5); W(0x4000, 0x09); W(0xA000, 2); W(0x4000, 0x0A); W(0xA000, 1); W(0x4000, 0x0B); W(0xA000, 7);
  W(0x4000, 0); W(0xA123, 0x5A);
  W(0x0000, 0x00); /* desligar a RAM grava o save */
  uint8_t sv[0x8000 + 64];
  FILE *f = fopen(SAVF, "rb"); size_t n = f ? fread(sv, 1, sizeof sv, f) : 0; if (f) fclose(f);
  CHECK(n == 0x8000 + 48 && sv[0x123] == 0x5A, "o save tem os 32 KiB da RAM mais 48 bytes do relógio");
  char tmpf[200]; snprintf(tmpf, sizeof tmpf, "%s.tmp", SAVF);
  FILE *tf = fopen(tmpf, "rb");
  CHECK(!tf && !g.sram_dirty && !g.rtc.dirty, "o save é gravado em arquivo temporário e trocado por rename(): nenhum .tmp sobra");
  if (tf) fclose(tf);
  W(0x0000, 0x0A); W(0xA124, 1); snprintf(g.sav_path, sizeof g.sav_path, "/nao/existe/pasta/x.sav"); W(0x0000, 0x00);
  CHECK(g.sram_dirty, "se não consegue gravar, o save continua pendente (nada é dado como gravado)");
  CHECK(g.save_failed && strstr(g.warn, "/nao/existe/pasta/x.sav") && strstr(g.warn, "No such file"), "o erro de gravação deixa um aviso para o usuário, com o caminho e o motivo");
  g.warn[0] = 0; /* a casca mostrou e apagou o aviso */
  W(0x0000, 0x0A); W(0x0000, 0x00);
  CHECK(g.save_failed && !g.warn[0], "uma segunda falha seguida não repete o aviso");
  snprintf(g.sav_path, sizeof g.sav_path, "%s", SAVF); W(0x0000, 0x0A); W(0xA124, 1); W(0x0000, 0x00);
  CHECK(!g.sram_dirty && !g.save_failed, "...e grava quando o problema passa, apagando a marca de falha");
  {
    char dir[200]; snprintf(dir, sizeof dir, "%s.d", SAVF); mkdir(dir, 0700); /* o .tmp grava, mas o rename para cima de uma pasta falha */
    W(0x0000, 0x0A); W(0xA124, 2); snprintf(g.sav_path, sizeof g.sav_path, "%s", dir); W(0x0000, 0x00);
    CHECK(g.sram_dirty, "se a gravação chega ao fim mas a troca por rename() falha, o save continua pendente");
    char tmp2[210]; snprintf(tmp2, sizeof tmp2, "%s.tmp", dir);
    CHECK(access(tmp2, F_OK) != 0, "...e o arquivo temporário não fica para trás");
    rmdir(dir); snprintf(g.sav_path, sizeof g.sav_path, "%s", SAVF); W(0x0000, 0x0A); W(0xA124, 1); W(0x0000, 0x00);
  }
  CHECK(sv[0x8000] >= 5 && sv[0x8000] <= 7 && sv[0x8004] == 2 && sv[0x8008] == 1 && sv[0x800C] == 7, "S, M, H, DL em 4 bytes cada (little-endian)");
  uint64_t ts = 0; for (int i = 7; i >= 0; i--) ts = ts << 8 | sv[0x8000 + 40 + i];
  CHECK(llabs((long long)ts - (long long)time(NULL)) <= 2, "no fim, a hora do computador (64 bits)");
  gb_free(&g);
  ts -= 3725; /* o save é de 1 h 2 min 5 s atrás */
  for (int i = 0; i < 8; i++) sv[0x8000 + 40 + i] = ts >> (8 * i);
  f = fopen(SAVF, "wb"); fwrite(sv, 1, 0x8000 + 48, f); fclose(f);
  memset(&g, 0, sizeof g);
  gb_load(&g, ROMF, SAVF);
  W(0x0000, 0x0A); W(0x6000, 0); W(0x6000, 1);
  W(0x4000, 0x0A); h = R(0xA000); W(0x4000, 0x09); m = R(0xA000); W(0x4000, 0x08); s = R(0xA000);
  CHECK(h == 2 && m == 4 && s >= sv[0x8000] + 5 && s <= sv[0x8000] + 9, "reabrir soma o tempo que passou desde o save (1:02:05 + 1:02:05 = 2:04:10)");
  W(0x4000, 0); CHECK(R(0xA123) == 0x5A, "a RAM volta do save");
  gb_free(&g);
  sv[0x8000 + 16] = 0x40; /* DH parado */
  f = fopen(SAVF, "wb"); fwrite(sv, 1, 0x8000 + 48, f); fclose(f);
  memset(&g, 0, sizeof g);
  gb_load(&g, ROMF, SAVF);
  W(0x0000, 0x0A); W(0x6000, 0); W(0x6000, 1); W(0x4000, 0x0A);
  CHECK(R(0xA000) == 1, "relógio parado no save não anda enquanto o jogo esteve fechado");
  gb_free(&g);
  load(0x13, 128, 0x03, true);
  W(0x0000, 0x0A); W(0xA000, 1); W(0x0000, 0);
  f = fopen(SAVF, "rb"); n = f ? fread(sv, 1, sizeof sv, f) : 0; if (f) fclose(f);
  CHECK(n == 0x8000, "cartucho sem relógio: o save continua só com a RAM");

  puts("== save de tamanho inesperado");
  {
    static uint8_t odd[0x8100], cp[0x8100], tmp[0x8100];
    for (size_t i = 0; i < sizeof odd; i++) odd[i] = (uint8_t)(i * 7 + 3);
    char orig[200], orig1[200], lk[200];
    snprintf(orig, sizeof orig, "%s.orig", SAVF); snprintf(orig1, sizeof orig1, "%s.orig1", SAVF);
    remove(orig); remove(orig1);
    CHECK(load_over(0x13, 128, 0x03, SAVF, odd, sizeof odd) && !g.rtc.present, "um save maior que a RAM do cartucho abre");
    CHECK(file_bytes(orig, cp, sizeof cp) == sizeof odd && !memcmp(cp, odd, sizeof odd), "o original é copiado para .orig antes de qualquer regravação");
    CHECK(strstr(g.warn, ".orig") && strstr(g.warn, "33024") && strstr(g.warn, "32768"), "o usuário é avisado, com o tamanho encontrado, o esperado e o nome da cópia");
    CHECK(g.sram[5] == odd[5] && g.sram[0x7FFF] == odd[0x7FFF], "o jogo usa o que cabe no tamanho certo");
    W(0x0000, 0x0A); W(0xA000, 0x42); W(0x0000, 0x00);
    CHECK(file_bytes(SAVF, tmp, sizeof tmp) == 0x8000 && tmp[0] == 0x42, "depois de salvar, o arquivo tem o tamanho certo");
    CHECK(file_bytes(orig, cp, sizeof cp) == sizeof odd && !memcmp(cp, odd, sizeof odd), "...e a cópia continua com o conteúdo original");
    CHECK(load_over(0x13, 128, 0x03, SAVF, odd, 0x4000), "um save menor que a RAM do cartucho abre");
    CHECK(file_bytes(orig1, cp, sizeof cp) == 0x4000 && file_bytes(orig, cp, sizeof cp) == sizeof odd, "uma segunda cópia vai para .orig1: nenhuma cópia anterior é sobrescrita");
    CHECK(load_over(0x13, 128, 0x03, SAVF, odd, 0x8000) && !g.warn[0], "um save do tamanho certo abre sem aviso");
    CHECK(load_over(0x13, 128, 0x03, SAVF, odd, 0) && !g.warn[0], "um arquivo vazio abre sem aviso (é um save novo)");
    /* com o relógio (Gold, Silver, Crystal) o arquivo traz um rodapé de 44 ou 48 bytes depois da RAM: os dois tamanhos são conhecidos */
    CHECK(load_over(0x10, 128, 0x03, SAVF, odd, 0x8000 + 48) && g.rtc.present && !g.warn[0], "com relógio, RAM mais 48 bytes de rodapé abre sem aviso");
    CHECK(load_over(0x10, 128, 0x03, SAVF, odd, 0x8000 + 44) && !g.warn[0], "com relógio, RAM mais 44 bytes de rodapé (o time() de 32 bits) abre sem aviso");
    CHECK(load_over(0x10, 128, 0x03, SAVF, odd, 0x8000) && !g.warn[0], "com relógio, só a RAM (save de antes do relógio) abre sem aviso");
    remove(orig); remove(orig1);
    CHECK(load_over(0x10, 128, 0x03, SAVF, odd, 0x8000 + 10) && strstr(g.warn, "32816") && access(orig, F_OK) == 0, "com relógio, um tamanho que não é nenhum desses é copiado, e o aviso diz que o esperado é a RAM mais 48");
    if (geteuid() != 0) {
      char dir[160], sav[200];
      snprintf(dir, sizeof dir, PN_TMP GAME_BIN "_ro_%d", (int)getpid());
      mkdir(dir, 0700);
      snprintf(sav, sizeof sav, "%s/x.sav", dir);
      FILE *fo = fopen(sav, "wb"); fwrite(odd, 1, sizeof odd, fo); fclose(fo);
      pn_dir_lock(dir); /* a pasta não aceita a cópia */
      CHECK(load_over(0x13, 128, 0x03, sav, NULL, 0) && !g.sav_path[0] && strstr(g.warn, "sem gravar"), "sem poder guardar a cópia, o jogo roda sem gravar e o usuário é avisado");
      CHECK(strstr(g.warn, "travar o save") && g.lock_fd < 0 && !g.lock_busy, "...e, sem poder criar a trava (pasta sem escrita), o aviso diz também que o save não foi travado (R2)");
      W(0x0000, 0x0A); W(0xA000, 0x43); W(0x0000, 0x00);
      CHECK(!g.save_failed && file_bytes(sav, tmp, sizeof tmp) == sizeof odd && !memcmp(tmp, odd, sizeof odd), "...e o arquivo original não é tocado");
      pn_dir_unlock(dir);
      snprintf(lk, sizeof lk, "%s/x.sav.lock", dir); remove(lk); remove(sav);
      rmdir(dir);
    }
    gb_free(&g);
    remove(orig); remove(orig1); remove(SAVF);
    snprintf(lk, sizeof lk, "%s.lock", SAVF); remove(lk);
  }

  puts("== ROMs recusadas na carga");
  {
    char bad[160];
    snprintf(bad, sizeof bad, PN_TMP GAME_BIN "_bad_%d.gb", (int)getpid());
    static GB t;
#define BAD_ROM(size, type, ramcode) do { uint8_t *d = calloc(1, size); d[0x147] = type; d[0x149] = ramcode; FILE *ff = fopen(bad, "wb"); fwrite(d, 1, size, ff); fclose(ff); free(d); } while (0)
    BAD_ROM(0x150, 0x13, 0x03);
    CHECK(!gb_load(&t, bad, "") && !t.rom && strstr(t.warn, bad), "uma ROM de 0x150 bytes (zero bancos) é recusada na carga, com aviso para o usuário");
    BAD_ROM(0x4000, 0x13, 0x03);
    CHECK(!gb_load(&t, bad, "") && !t.rom, "uma ROM de um banco só (16 KB) é recusada");
    BAD_ROM(3 * 0x4000, 0x13, 0x03);
    CHECK(!gb_load(&t, bad, "") && !t.rom && strstr(t.warn, "potência de 2"), "uma ROM com três bancos é recusada e a memória volta (nada vaza)");
    BAD_ROM(2 * 0x4000, 0x22, 0);
    CHECK(!gb_load(&t, bad, "") && !t.rom && strstr(t.warn, "0x22"), "um tipo de cartucho sem suporte é recusado, com o tipo no aviso, e a memória volta");
    remove(bad);
    CHECK(!gb_load(&t, bad, "") && strstr(t.warn, "não existe"), "uma ROM que não existe é recusada, com o motivo no aviso");
    BAD_ROM(2 * 0x4000, 0x13, 0); /* sem RAM de cartucho: sem arquivo de save nem de trava */
    CHECK(gb_load(&t, bad, "") && t.rom_banks == 2, "...e a menor ROM válida (dois bancos) abre");
    gb_free(&t);
    remove(bad);
#undef BAD_ROM
  }

  puts("== ROM dentro de outro arquivo (o executável com a ROM embutida)");
  {
    char emb[160];
    snprintf(emb, sizeof emb, PN_TMP GAME_BIN "_emb_%d.bin", (int)getpid());
    static GB t, u;
    enum { PRE = 1234, POST = 77, N = 2 * 0x4000 };
    static uint8_t rom[N], file[PRE + N + POST];
    for (int k = 0; k < N; k++) rom[k] = (uint8_t)(k * 7 + 3);
    rom[0x147] = 0x13; rom[0x149] = 0; /* sem RAM de cartucho: sem arquivo de save nem de trava */
    memset(file, 0xAB, sizeof file);
    memcpy(file + PRE, rom, N);
    FILE *ff = fopen(emb, "wb"); fwrite(file, 1, sizeof file, ff); fclose(ff);
    CHECK(gb_load_at(&t, emb, PRE, N, "") && t.rom_banks == 2 && !memcmp(t.rom, rom, N), "a ROM sai da faixa certa do arquivo, byte a byte");
    gb_free(&t);
    CHECK(!gb_load_at(&u, emb, PRE + 1, N + POST, "") && !u.rom && strstr(u.warn, emb), "uma faixa que passa do fim do arquivo é recusada, com aviso");
    CHECK(!gb_load_at(&u, emb, sizeof file + 5, 0, "") && !u.rom, "um deslocamento depois do fim do arquivo é recusado");
    remove(emb);
  }

  puts("== porta serial");
  load(0x00, 2, 0, true);
  W(0xFF01, 'O'); W(0xFF02, 0x81); W(0xFF01, 'K'); W(0xFF02, 0x81);
  CHECK(!strcmp(g.serial_log, "OK"), "os bytes enviados ficam num registro (é como as ROMs de teste dão o resultado)");

  puts("== HALT com IME desligado");
  load(0x00, 2, 0, true);
  static const uint8_t halt_code[] = {0x76, 0x3C, 0x18, 0xFE}; /* HALT; INC A; JR -2 */
  put_code(0x100, halt_code, sizeof halt_code);
  g.ie = 1; g.io[0x0F] = 1; g.ime = false; g.r[7] = 0;
  gb_step(&g); gb_step(&g);
  CHECK(g.r[7] == 1 && g.pc == 0x101, "interrupção pendente com IME desligado: HALT não pára, e o byte seguinte é lido sem avançar o PC");
  gb_step(&g);
  CHECK(g.r[7] == 2 && g.pc == 0x102, "...então ele é executado duas vezes (o 'halt bug')");

  puts("== relógio: diferença do menu (rtc_shift)");
  {
    load(0x10, 128, 0x03, true);
    g.rtc.wall = false; g.rtc.last = (int64_t)g.dots; g.rtc.sub = 0; /* o tempo só anda com os ciclos: o teste não depende do relógio do computador */
    W(0x0000, 0x0A);
#define RSET(s, m, h, d, dh) do { W(0x4000, 0x08); W(0xA000, s); W(0x4000, 0x09); W(0xA000, m); W(0x4000, 0x0A); W(0xA000, h); W(0x4000, 0x0B); W(0xA000, d); W(0x4000, 0x0C); W(0xA000, dh); } while (0)
#define RGET(reg) (W(0x6000, 0), W(0x6000, 1), W(0x4000, 0x08 + (reg)), R(0xA000))
    RSET(0, 30, 10, 5, 0);
    g.rtc.dirty = false;
    rtc_shift(&g, 7200);
    CHECK(RGET(2) == 12 && RGET(1) == 30 && RGET(0) == 0 && RGET(3) == 5, "+2 h: 10:30 vira 12:30, no mesmo dia");
    CHECK(g.rtc.dirty, "...e o relógio fica marcado para gravar no save");
    rtc_shift(&g, -3600);
    CHECK(RGET(2) == 11 && RGET(1) == 30, "-1 h: 12:30 vira 11:30");
    RSET(0, 0, 23, 5, 0);
    rtc_shift(&g, 7200);
    CHECK(RGET(2) == 1 && RGET(3) == 6, "+2 h às 23:00 do dia 5: 01:00 do dia 6");
    RSET(0, 30, 0, 6, 0);
    rtc_shift(&g, -3600);
    CHECK(RGET(2) == 23 && RGET(1) == 30 && RGET(3) == 5, "-1 h às 00:30 do dia 6: 23:30 do dia 5");
    RSET(0, 10, 0, 0, 0);
    rtc_shift(&g, -7200);
    CHECK(RGET(0) == 0 && RGET(1) == 0 && RGET(2) == 0 && RGET(3) == 0, "o contador não volta antes de 0");
    RSET(0, 0, 0, 5, 1); /* dia 261 (bit 8 ligado) */
    rtc_shift(&g, 10 * 86400);
    CHECK(RGET(3) == ((261 + 10) & 255) && (RGET(4) & 1) == 1, "+10 dias: o bit 8 do contador de dias acompanha");
    RSET(0, 0, 0, 7, 0);
    rtc_shift(&g, 0);
    CHECK(RGET(3) == 7, "diferença zero não muda nada");
    RSET(5, 5, 5, 5, 0x40); /* parado */
    rtc_shift(&g, 3600);
    CHECK(RGET(2) == 5 && RGET(0) == 5, "com o relógio parado (bit 6 de DH) a diferença é ignorada");
    W(0x0000, 0x00);
#undef RSET
#undef RGET
    load(0x13, 128, 0x03, true);
    rtc_shift(&g, 3600);
    CHECK(!g.rtc.present && !g.rtc.dirty, "cartucho sem relógio: rtc_shift não faz nada");
  }

  puts("== relógio: alinhamento com o console (rtc_align)");
  {
    /* o padrão de bytes do FixTime (banco 0 do jogo): início em D1DC..D1DF (dia, hora, minuto, segundo), contador em hRTC*, resultado em hHours... */
    static const uint8_t fixtime[] = {
      0xF0, 0x93, 0x4F, 0xFA, 0xDF, 0xD1, 0x81, 0xD6, 0x3C, 0x30, 0x02, 0xC6, 0x3C, 0xE0, 0x9A, 0x3F,
      0xF0, 0x92, 0x4F, 0xFA, 0xDE, 0xD1, 0x89, 0xD6, 0x3C, 0x30, 0x02, 0xC6, 0x3C, 0xE0, 0x98, 0x3F,
      0xF0, 0x91, 0x4F, 0xFA, 0xDD, 0xD1, 0x89, 0xD6, 0x18, 0x30, 0x02, 0xC6, 0x18, 0xE0, 0x96, 0x3F,
      0xF0, 0x90, 0x4F, 0xFA, 0xDC, 0xD1, 0x89, 0xEA, 0xF2, 0xD1, 0xC9};
    load(0x10, 128, 0x03, true);
    g.rtc.wall = false; g.rtc.last = (int64_t)g.dots; g.rtc.sub = 0;
    CHECK(!rtc_can_align(&g), "sem o código do FixTime no jogo, não há como alinhar (jogo de outra série)");
    load(0x10, 128, 0x03, true);
    g.rtc.wall = false; g.rtc.last = (int64_t)g.dots; g.rtc.sub = 0;
    put_code(0x300, fixtime, sizeof fixtime);
    CHECK(rtc_can_align(&g) && g.rtc.start_addr[0] == 0xD1DC && g.rtc.start_addr[1] == 0xD1DD && g.rtc.start_addr[2] == 0xD1DE && g.rtc.start_addr[3] == 0xD1DF,
          "acha onde o jogo guarda o início do relógio lendo o código dele");
    W(0x0000, 0x0A);
#define RSET(s, m, h, d, dh) do { W(0x4000, 0x08); W(0xA000, s); W(0x4000, 0x09); W(0xA000, m); W(0x4000, 0x0A); W(0xA000, h); W(0x4000, 0x0B); W(0xA000, d); W(0x4000, 0x0C); W(0xA000, dh); } while (0)
#define RGET2(i) (g.rtc.reg[(i)])
#define START(d, h, m, s) do { W(0xD1DC, d); W(0xD1DD, h); W(0xD1DE, m); W(0xD1DF, s); } while (0)
    ClockFields tf = {2026, 10, 18, 2, 16}; /* domingo */
    int64_t target = clock_from_fields(&tf) + 23, real = 1000000;
    g.clock_now = real;
    g.clock = (ClockCfg){true, target - real}; /* horário específico: não depende do fuso do computador que roda o teste */
    /* conta do jogo escrita à parte: segundo do dia e dia da semana a partir do contador e do início, com o vai um entre os campos */
#define GAME(dow, sod) do { int _s = g.wram[0x1000 + 0x1DF] + g.rtc.reg[0], _c = _s >= 60; _s -= _c * 60; int _m = g.wram[0x1000 + 0x1DE] + g.rtc.reg[1] + _c; _c = _m >= 60; _m -= _c * 60; \
      int _h = g.wram[0x1000 + 0x1DD] + g.rtc.reg[2] + _c; _c = _h >= 24; _h -= _c * 24; int _d = (g.wram[0x1000 + 0x1DC] + g.rtc.reg[3] + _c) & 255; dow = _d % 7; sod = _h * 3600 + _m * 60 + _s; } while (0)
    int dow, sod;
    RSET(41, 57, 6, 0, 0); START(0, 9, 59, 59); /* o Gold do usuário: o jogo mostrava 16:57:40, e o console 02:16:23 de domingo */
    g.rtc.last = (int64_t)g.dots; g.rtc.align_t = 0; rtc_align(&g);
    GAME(dow, sod);
    CHECK(dow == 0 && sod == 2 * 3600 + 16 * 60 + 23, "o relógio do jogo passa a mostrar o horário do console (domingo 02:16:23)");
    CHECK(g.rtc.dirty, "...e o contador corrigido fica marcado para gravar no save");
    g.rtc.dirty = false; g.rtc.align_t = 0; rtc_align(&g);
    CHECK(!g.rtc.dirty, "já alinhado: conferir de novo não mexe no contador");
    g.rtc.reg[0] = g.rtc.reg[0] < 59 ? g.rtc.reg[0] + 1 : g.rtc.reg[0] - 1; /* o jogo fica 1 s fora */
    g.rtc.dirty = false; g.rtc.align_t = 0; rtc_align(&g);
    CHECK(!g.rtc.dirty, "1 s de diferença está dentro da tolerância: não mexe (o segundo da conferência não é erro)");
    START(0, 9, 59, 59); RSET(42, 57, 6, 0, 0);
    g.rtc.last = (int64_t)g.dots; g.rtc.align_t = 0; rtc_align(&g); GAME(dow, sod);
    CHECK(dow == 0 && sod == 2 * 3600 + 16 * 60 + 23, "contador e início novos: alinha de novo ao console");
    RSET(0, 0, 10, 10, 0); START(5, 0, 0, 0); g.rtc.last = (int64_t)g.dots; /* o jogo mostra segunda 10:00, à frente do console (domingo 02:16:23) */
    g.rtc.align_t = 0; rtc_align(&g); GAME(dow, sod);
    CHECK(dow == 0 && sod == 2 * 3600 + 16 * 60 + 23 && g.rtc.reg[3] < 10, "jogo à frente: recua o contador pelo caminho mais curto (o dia do contador diminui)");
    RSET(0, 30, 23, 0, 0); START(0, 5, 0, 0); g.rtc.last = (int64_t)g.dots; /* 23:30 + 05:00 passa da meia-noite: o "vai um" chega ao dia */
    g.rtc.align_t = 0; rtc_align(&g); GAME(dow, sod);
    CHECK(dow == 0 && sod == 2 * 3600 + 16 * 60 + 23, "o 'vai um' da hora para o dia entra na conta do jogo");
    RSET(0, 0, 0, 0, 0); START(0, 9, 59, 59); g.rtc.last = (int64_t)g.dots; /* contador no zero e o jogo precisa voltar no tempo */
    g.rtc.align_t = 0; rtc_align(&g); GAME(dow, sod);
    CHECK(dow == 0 && sod == 2 * 3600 + 16 * 60 + 23, "o contador não volta antes de 0: avança o que falta da semana");
    g.clock = (ClockCfg){true, target + 3 * 86400 + 7200 - real}; /* quarta 04:16:23 */
    g.rtc.align_t = 0; rtc_align(&g); GAME(dow, sod);
    CHECK(dow == 3 && sod == 4 * 3600 + 16 * 60 + 23, "horário específico: o dia da semana também acompanha (quarta 04:16:23)");
    g.clock = (ClockCfg){true, target - real};
    START(0, 0, 0, 0); RSET(0, 0, 10, 3, 0); g.rtc.last = (int64_t)g.dots;
    g.rtc.align_t = 0; rtc_align(&g);
    CHECK(RGET2(2) == 10 && RGET2(3) == 3, "início todo zero: o jogo ainda não acertou o relógio, não mexe no contador");
    START(0, 9, 59, 59); RSET(0, 0, 10, 3, 0x40); /* parado */
    g.rtc.align_t = 0; rtc_align(&g);
    CHECK(RGET2(2) == 10 && RGET2(3) == 3, "relógio parado (bit 6 de DH): não mexe");
    W(0x0000, 0x00);
#undef RSET
#undef START
#undef GAME
#undef RGET2
  }

  puts("== cabo link (dois motores no mesmo processo)");
  {
    load_prog(&LA, SER_PROG_MASTER, sizeof SER_PROG_MASTER, "a");
    load_prog(&LB, SER_PROG_SLAVE, sizeof SER_PROG_SLAVE, "b");
    connect_pair(&LA, &LB);
    CHECK(link_connected(&LA.link) && link_connected(&LB.link), "os dois motores se conectam pelo socketpair");
    run_pair(&LA, &LB, 12);
    CHECK(LA.wram[0] == 0x99 && LB.wram[0] == 0x42, "mestre e escravo trocam os bytes: o mestre recebe 0x99 e o escravo 0x42");
    CHECK((LA.io[0x0F] & 8) && (LB.io[0x0F] & 8), "os dois recebem a interrupção serial");
    CHECK(!(LA.io[2] & 0x80) && !(LB.io[2] & 0x80), "o bit 7 do SC cai nos dois no fim da transferência");
    uint64_t ta = link_time(&LA.link, LA.dots), tb = link_time(&LB.link, LB.dots);
    CHECK((ta > tb ? ta - tb : tb - ta) <= 3 * LA.link.window, "o lockstep mantém os dois a no máximo uma janela e pouco de distância");
    CHECK(!LA.ser_master && !LB.ser_slave, "nenhuma transferência fica pendente");

    load_prog(&LA, SER_PROG_MASTER, sizeof SER_PROG_MASTER, "a");
    load_prog(&LB, SER_PROG_IDLE, sizeof SER_PROG_IDLE, "b");
    connect_pair(&LA, &LB);
    run_pair(&LA, &LB, 12);
    CHECK(LA.wram[0] == 0xFF, "escravo desarmado: o mestre recebe 0xFF (linha no nível alto)");
    CHECK(LB.io[1] == 0x99 && !(LB.io[0x0F] & 8), "...e o outro lado não recebe nada nem interrupção");

    load_prog(&LA, SER_PROG_MASTER, sizeof SER_PROG_MASTER, "a");
    load_prog(&LB, SER_PROG_MASTER, sizeof SER_PROG_MASTER, "b");
    connect_pair(&LA, &LB);
    run_pair(&LA, &LB, 12);
    CHECK(LA.wram[0] == 0xFF && LB.wram[0] == 0xFF, "dois mestres ao mesmo tempo: nenhum troca nada (os dois recebem 0xFF)");

    load_prog(&LA, SER_PROG_MESTRE_64, sizeof SER_PROG_MESTRE_64, "a");
    load_prog(&LB, SER_PROG_ESCRAVO_64, sizeof SER_PROG_ESCRAVO_64, "b");
    connect_pair(&LA, &LB);
    run_pair(&LA, &LB, 400);
    {
      int perdidos = 0;
      for (int i = 0; i < 64; i++) perdidos += LB.wram[0x100 + i] != i + 1 || LA.wram[0x100 + i] != 0x81 + i;
      char msg[120]; snprintf(msg, sizeof msg, "64 transferências seguidas: o escravo recebe 1 a 64 e o mestre 0x81 a 0xC0, na ordem (%d fora do lugar)", perdidos);
      CHECK(perdidos == 0, msg);
    }

    load_prog(&LA, SER_PROG_MASTER, sizeof SER_PROG_MASTER, "a");
    load_prog(&LB, SER_PROG_SLAVE, sizeof SER_PROG_SLAVE, "b");
    connect_pair(&LA, &LB);
    gb_run_frame(&LA); gb_run_frame(&LB);               /* a transferência começou, mas ainda não terminou */
    CHECK(LA.ser_master && LA.wram[0] == 0, "no meio da transferência o mestre ainda espera");
    link_close(&LB.link, NULL);                          /* o cabo é puxado */
    for (int i = 0; i < 8; i++) gb_run_frame(&LA);
    CHECK(LA.wram[0] == 0xFF && !LA.ser_master && !link_connected(&LA.link), "cabo puxado no meio: o mestre termina como sem par (0xFF) e não trava");
    CHECK(strstr(LA.link.notice, "closed"), "...com um aviso para a tela");

    load_prog(&LA, SER_PROG_IDLE, sizeof SER_PROG_IDLE, "a");
    load_prog(&LB, SER_PROG_IDLE, sizeof SER_PROG_IDLE, "b");
    connect_pair(&LA, &LB);
    uint64_t t0 = LA.dots;
    run_pair(&LA, &LB, 800); /* sem processos separados, cada chamada anda uma janela W e devolve a vez ao outro */
    CHECK(LA.dots - t0 > 20 * T_PER_FRAME && LB.dots > 20 * T_PER_FRAME, "dois jogos parados rodam conectados por mais de 20 quadros sem travar");
    LB.link.window = LA.link.window;
    gb_run_frame(&LA); gb_run_frame(&LA); gb_run_frame(&LA); /* só o A anda: o B não responde */
    CHECK(LA.link_waiting, "se o par para de responder, este lado espera na janela (link_waiting) em vez de correr sozinho");
    link_close(&LA.link, NULL); link_close(&LB.link, NULL);
    gb_free(&LA); gb_free(&LB);
  }

  puts("== trava do save (duas janelas)");
  load(0x13, 128, 0x03, true);
  {
    static GB b;
    CHECK(!gb_load(&b, ROMF, SAVF) && b.lock_busy, "a segunda janela com o mesmo save é recusada e marcada como ocupada");
    char outro[200];
    snprintf(outro, sizeof outro, "%s.perfil2", SAVF);
    CHECK(gb_load(&b, ROMF, outro) && !b.lock_busy, "um save de outro perfil abre ao mesmo tempo");
    gb_free(&b);
    remove(outro);
    snprintf(outro, sizeof outro, "%s.perfil2.lock", SAVF);
    remove(outro);
  }
  gb_free(&g);
  {
    static GB b;
    CHECK(gb_load(&b, ROMF, SAVF) && !b.lock_busy, "com a primeira janela fechada, o save fica livre");
    gb_free(&b);
  }
  {
    char lk[200];
    snprintf(lk, sizeof lk, "%s.lock", SAVF);
    remove(lk);
  }

  load(0x00, 2, 0, true);
  half_tests();

  remove(ROMF); remove(SAVF);
  printf("\n%s: %d falha(s)\n", fails ? "FALHOU" : "tudo certo", fails);
  return fails != 0;
}
