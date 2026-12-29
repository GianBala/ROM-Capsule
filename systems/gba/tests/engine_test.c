/* Testes do motor GBA sem janela e sem ROM de jogo: memória, saves, DMA, temporizadores, BIOS, vídeo e áudio. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "testcompat.h"
#include "tone.h"

#include "game.h"
#include "gba.h"

static GBA g;

/* ---- cabo link: dois motores no mesmo processo, ligados por um socketpair ---- */
#include <fcntl.h>
static GBA SA, SB;
static void sio_load(GBA *m, const char *tag) {
  char rom[160];
  snprintf(rom, sizeof rom, PN_TMP GAME_BIN "_sio_%s_%d.gba", tag, (int)getpid());
  uint8_t img[0x400] = {0};
  img[0] = 0xFE; img[1] = 0xFF; img[2] = 0xFF; img[3] = 0xEA; /* B . : a CPU fica parada na primeira instrução */
  FILE *f = fopen(rom, "wb"); fwrite(img, 1, sizeof img, f); fclose(f);
  gba_free(m);
  if (!gba_load(m, rom, "")) { puts("gba_load falhou"); exit(2); }
  remove(rom);
}
static void sio_connect(GBA *a, GBA *b) {
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  link_init(&a->link, GAME_GEN, "Jogo A", 1, GAME_LINK_WINDOW);
  link_init(&b->link, GAME_GEN, "Jogo B", 2, GAME_LINK_WINDOW);
  link_attach(&a->link, sv[0], 0, true);
  link_attach(&b->link, sv[1], 0, false);
  for (int i = 0; i < 6; i++) { link_poll(&a->link, a->cycles); link_poll(&b->link, b->cycles); }
}
static void sio_run(GBA *a, GBA *b, int rounds) { for (int i = 0; i < rounds; i++) { gba_run_frame(a); gba_run_frame(b); } }
#define W16(m, off, v) bus_write16(m, 0x04000000 + (off), (v))
#define R16(m, off) bus_read16(m, 0x04000000 + (off))
static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)

static uint8_t rom[0x1000];
static uint8_t sv[0x20000];

static void reset(void) {
  memset(&g, 0, sizeof g);
  for (int i = 0; i < (int)sizeof rom; i++) rom[i] = i & 0xFF;
  g.rom = rom;
  g.rom_size = sizeof rom;
  waits_reset(&g);
  bios_init(&g);
  cpu_reset(&g);
}
static void use_save(int type) {
  g.save_type = type;
  g.save_size = type == SAVE_SRAM ? 0x8000 : type == SAVE_FLASH64 ? 0x10000 : 0x20000;
  memset(sv, 0xFF, sizeof sv);
  g.save = sv;
}
static uint16_t rd16(uint32_t a) { return bus_read16(&g, a); }
static uint32_t rd32(uint32_t a) { return bus_read32(&g, a); }
static void fl(uint8_t cmd) { /* sequência de comando da Flash */
  bus_write8(&g, 0x0E005555, 0xAA);
  bus_write8(&g, 0x0E002AAA, 0x55);
  bus_write8(&g, 0x0E005555, cmd);
}
static void flash_program(uint32_t a, uint8_t v) { fl(0xA0); bus_write8(&g, a, v); }
static void flash_sector_erase(uint32_t a) { fl(0x80); bus_write8(&g, 0x0E005555, 0xAA); bus_write8(&g, 0x0E002AAA, 0x55); bus_write8(&g, a, 0x30); }
static uint32_t px(int x, int y) { return g.fb[y * SCREEN_W + x]; }
/* Janela vertical: o fundo 0 é todo vermelho, o pano de fundo azul e a janela 0 vai de ponta a ponta e esconde o fundo 0 por dentro. Uma linha azul está dentro da janela e uma vermelha, fora. */
static void win_setup(uint16_t v0) {
  reset();
  g.pal[0] = 0x00; g.pal[1] = 0x7C; g.pal[2] = 0x1F; g.pal[3] = 0x00;
  memset(g.vram, 0x11, 32);
  bus_write16(&g, 0x04000008, 0x0800); bus_write16(&g, 0x04000040, 0x00F0); bus_write16(&g, 0x04000044, v0);
  bus_write16(&g, 0x04000048, 0); bus_write16(&g, 0x0400004A, 0x3F); bus_write16(&g, 0x04000000, 0x2100);
}
/* desenha as linhas 0 a 159 e o fim do quadro; com wline >= 0, escreve v1 em WIN0V antes de desenhar essa linha. rows: 'I' dentro, 'O' fora */
static void win_frame(int wline, uint16_t v1, char *rows) {
  for (int y = 0; y < 160; y++) {
    if (y == wline) bus_write16(&g, 0x04000044, v1);
    ppu_render_line(&g, y);
    rows[y] = px(100, y) == 0xFF0000FF ? 'I' : 'O';
  }
  rows[160] = 0;
  ppu_frame_end(&g);
}
/* Fundos ligados e desligados no meio do quadro (DISPCNT). O fundo 0 (modo 0) e o fundo 2 (modo 4, página 1) são todos vermelhos e o pano de fundo é azul; linhas "R" mostram
 * o fundo e linhas "B", só o pano de fundo. Começa no VBlank que antecede o quadro de teste; escritas com linha de 160 a 999 caem nesse VBlank, com linha >= 1000 no HBlank da linha (linha - 1000) e as outras, na linha dita, antes do HBlank. */
static void bg_scenario(uint16_t d0, int n, const int *line, const uint16_t *val, char *rows) {
  reset();
  g.pal[0] = 0x00; g.pal[1] = 0x7C; g.pal[2] = 0x1F; g.pal[3] = 0x00;
  memset(g.vram, 0x11, 32);               /* tile 0: tudo cor 1 */
  memset(g.vram + 0xA000, 1, 240 * 160);  /* modo 4, página 1: tudo cor 1 */
  bus_write16(&g, 0x04000008, 0x0800);    /* BG0CNT: tiles em 0, mapa no bloco 8 */
  bus_write16(&g, 0x04000020, 0x100); bus_write16(&g, 0x04000026, 0x100); /* BG2: matriz identidade */
  bus_write16(&g, 0x04000000, d0);
  g.vcount = 160; g.ppu_cycle = 0;
  bool done[4] = {0};
  while (g.vcount >= 160) {
    for (int k = 0; k < n; k++) if (!done[k] && line[k] >= 160 && line[k] < 1000 && g.vcount == line[k]) { bus_write16(&g, 0x04000000, val[k]); done[k] = true; }
    gba_advance(&g, 8);
  }
  while (g.vcount < 160) {
    for (int k = 0; k < n; k++) if (!done[k] && (line[k] >= 1000 ? g.vcount == line[k] - 1000 && g.flags_hblank : line[k] < 160 && g.vcount == line[k] && !g.flags_hblank)) { bus_write16(&g, 0x04000000, val[k]); done[k] = true; }
    gba_advance(&g, 8);
  }
  for (int y = 0; y < 160; y++) rows[y] = px(100, y) == 0xFF0000FF ? 'B' : 'R';
  rows[160] = 0;
}
/* confere as linhas contra "O0-9 I10-19 O20-159" (letra, primeira e última linha) */
static bool win_rows(const char *rows, const char *spec) {
  char want[161]; int n = 0;
  for (const char *s = spec; *s;) {
    char c = *s++; int a = 0, b = 0;
    while (*s >= '0' && *s <= '9') a = a * 10 + *s++ - '0';
    s++; /* '-' */
    while (*s >= '0' && *s <= '9') b = b * 10 + *s++ - '0';
    while (*s == ' ') s++;
    for (int y = a; y <= b && n < 160; y++) want[n++] = c;
  }
  want[n] = 0;
  return n == 160 && strcmp(rows, want) == 0;
}

static void gpio_w(uint32_t off, uint16_t v) { bus_write16(&g, 0x08000000 + off, v); }
static uint16_t gpio_r(uint32_t off) { return bus_read16(&g, 0x08000000 + off); }
/* As rotinas do jogo (SIIRTC_V001): comando e escrita saem do bit mais/menos significativo, a leitura do menos. */
static void rtc_begin(void) { gpio_w(0xC4, 1); gpio_w(0xC4, 1 | 4); gpio_w(0xC6, 7); }
static void rtc_end(void) { gpio_w(0xC4, 1); gpio_w(0xC4, 1); }
static void rtc_cmd(uint8_t v) {
  for (int i = 0; i < 8; i++) { int t = (v >> (7 - i)) & 1; gpio_w(0xC4, t << 1 | 4); gpio_w(0xC4, t << 1 | 4); gpio_w(0xC4, t << 1 | 4); gpio_w(0xC4, t << 1 | 1 | 4); }
}
static void rtc_wdata(uint8_t v) {
  for (int i = 0; i < 8; i++) { int t = (v >> i) & 1; gpio_w(0xC4, t << 1 | 4); gpio_w(0xC4, t << 1 | 4); gpio_w(0xC4, t << 1 | 4); gpio_w(0xC4, t << 1 | 1 | 4); }
}
static uint8_t rtc_rdata(void) {
  uint8_t v = 0;
  for (int i = 0; i < 8; i++) { for (int k = 0; k < 5; k++) gpio_w(0xC4, 4); gpio_w(0xC4, 1 | 4); v = (uint8_t)((v >> 1) | (((gpio_r(0xC4) & 2) >> 1) << 7)); }
  return v;
}
static void rtc_to_read(void) { gpio_w(0xC6, 1 | 4); } /* SIO passa a ser entrada */
static uint8_t rtc_status(void) { rtc_begin(); rtc_cmd(0x63); rtc_to_read(); uint8_t v = rtc_rdata(); rtc_end(); return v; }

int main(void) {
  puts("== memória");
  reset();
  bus_write32(&g, 0x02000000, 0x11223344);
  CHECK(rd32(0x02040000) == 0x11223344, "EWRAM repete a cada 256 KiB");
  bus_write32(&g, 0x03000010, 0xAABBCCDD);
  CHECK(rd32(0x03008010) == 0xAABBCCDD && rd32(0x03FFFF10 - 0x7F10 + 0x10) == 0xAABBCCDD, "IWRAM repete a cada 32 KiB");
  bus_write16(&g, 0x05000002, 0x1234);
  CHECK(rd16(0x05000402) == 0x1234, "paleta repete a cada 1 KiB");
  bus_write16(&g, 0x06010000, 0xABCD);
  CHECK(rd16(0x06018000) == 0xABCD, "VRAM: os últimos 32 KiB repetem os de sprites");
  bus_write8(&g, 0x05000010, 0x7B);
  CHECK(rd16(0x05000010) == 0x7B7B, "byte na paleta vale para os dois lados");
  bus_write8(&g, 0x07000000, 0x55);
  CHECK(bus_read8(&g, 0x07000000) == 0, "OAM não aceita escrita de byte");
  bus_write8(&g, 0x06000001, 0x42);
  CHECK(rd16(0x06000000) == 0x4242, "byte na VRAM de fundos vale para os dois lados");
  bus_write8(&g, 0x06010000, 0x42);
  CHECK(bus_read8(&g, 0x06010000) == 0xCD, "byte na VRAM de sprites é ignorado");
  CHECK(bus_read8(&g, 0x08000005) == 5 && rd16(0x08000010) == 0x1110 && bus_read8(&g, 0x0A000005) == 5, "ROM e seus espelhos (WS0, WS1)");
  CHECK(rd16(0x08002000) == 0x1000 && rd32(0x08002000) == (0x1000u | 0x1001u << 16), "ROM além do arquivo: o barramento devolve o próprio endereço");
  bus_write16(&g, 0x04000200, 0x1234);
  CHECK(rd16(0x04000200) == 0x1234, "registrador IE grava e lê");

  puts("== save: SRAM e Flash");
  reset(); use_save(SAVE_SRAM);
  bus_write16(&g, 0x0E000011, 0xAABB);
  CHECK(bus_read8(&g, 0x0E000011) == 0xAA, "SRAM: escrita de 16 bits em endereço ímpar grava o byte alto, no endereço exato");
  bus_write16(&g, 0x0E000010, 0xAABB);
  CHECK(bus_read8(&g, 0x0E000010) == 0xBB && rd16(0x0E000010) == 0xBBBB && rd32(0x0E000010) == 0xBBBBBBBB, "SRAM: leituras de 16 e 32 bits repetem o byte");
  bus_write32(&g, 0x0E000023, 0xAABBCCDD);
  CHECK(bus_read8(&g, 0x0E000023) == 0xAA, "SRAM: escrita de 32 bits no 4º byte grava o byte alto");
  CHECK(bus_read8(&g, 0x0E008010) == 0xBB && bus_read8(&g, 0x0F000010) == 0xBB, "SRAM se repete a cada 32 KiB e na região 0F");

  reset(); use_save(SAVE_FLASH128);
  CHECK(bus_read8(&g, 0x0E000000) == 0xFF, "Flash nova: tudo 0xFF");
  fl(0x90);
  CHECK(bus_read8(&g, 0x0E000000) == 0x62 && bus_read8(&g, 0x0E000001) == 0x13, "Flash 128 KiB: identificação do chip (0x62, 0x13)");
  fl(0xF0);
  CHECK(bus_read8(&g, 0x0E000000) == 0xFF, "sair do modo de identificação");
  flash_program(0x0E000100, 0x42);
  CHECK(bus_read8(&g, 0x0E000100) == 0x42 && g.save_dirty, "gravar um byte depois do comando 0xA0");
  bus_write8(&g, 0x0E000101, 0x11);
  CHECK(bus_read8(&g, 0x0E000101) == 0xFF, "sem o comando de gravação, a escrita é ignorada");
  bus_write8(&g, 0x0E005555, 0xAA); bus_write8(&g, 0x0E002AAB, 0x55); bus_write8(&g, 0x0E005555, 0xA0); bus_write8(&g, 0x0E000102, 0x33);
  CHECK(bus_read8(&g, 0x0E000102) == 0xFF, "sequência de comando errada é ignorada");
  flash_program(0x0E000000, 0x00); flash_program(0x0E000FFF, 0x00); flash_program(0x0E001000, 0x77);
  flash_sector_erase(0x0E000000);
  CHECK(bus_read8(&g, 0x0E000000) == 0xFF && bus_read8(&g, 0x0E000FFF) == 0xFF && bus_read8(&g, 0x0E000100) == 0xFF, "apagar um setor limpa 4 KiB");
  CHECK(bus_read8(&g, 0x0E001000) == 0x77, "o setor vizinho não é tocado");
  fl(0x80); fl(0x10);
  CHECK(bus_read8(&g, 0x0E001000) == 0xFF, "apagar o chip inteiro");
  fl(0xB0); bus_write8(&g, 0x0E000000, 1);
  flash_program(0x0E000200, 0x99);
  fl(0xB0); bus_write8(&g, 0x0E000000, 0);
  CHECK(bus_read8(&g, 0x0E000200) == 0xFF, "troca de banco: o banco 0 não tem o byte do banco 1");
  fl(0xB0); bus_write8(&g, 0x0E000000, 1);
  CHECK(bus_read8(&g, 0x0E000200) == 0x99, "...e o banco 1 guardou o byte");
  reset(); use_save(SAVE_FLASH64);
  fl(0x90);
  CHECK(bus_read8(&g, 0x0E000000) == 0xC2 && bus_read8(&g, 0x0E000001) == 0x1C, "Flash 64 KiB: identificação (0xC2, 0x1C)");
  fl(0xF0); fl(0xB0); bus_write8(&g, 0x0E000000, 1);
  flash_program(0x0E000200, 0x55);
  CHECK(bus_read8(&g, 0x0E000200) == 0x55 && g.flash_bank == 0, "Flash 64 KiB não tem troca de banco");
  CHECK(save_detect((const uint8_t *)"xxxxxxxxFLASH1M_V103xx", 22) == SAVE_FLASH128 || save_detect((const uint8_t *)"xxxxxxxxFLASH1M_V103xx", 22) == SAVE_NONE, "detecção roda sem estourar");
  {
    static uint8_t blob[64];
    memset(blob, 0, sizeof blob);
    memcpy(blob + 16, "FLASH1M_V103", 12);
    CHECK(save_detect(blob, sizeof blob) == SAVE_FLASH128, "assinatura FLASH1M_V = Flash de 128 KiB");
    memset(blob, 0, sizeof blob); memcpy(blob + 8, "FLASH512_V130", 13);
    CHECK(save_detect(blob, sizeof blob) == SAVE_FLASH64, "assinatura FLASH512_V = Flash de 64 KiB");
    memset(blob, 0, sizeof blob); memcpy(blob + 8, "SRAM_V113", 9);
    CHECK(save_detect(blob, sizeof blob) == SAVE_SRAM, "assinatura SRAM_V = SRAM");
    memset(blob, 0, sizeof blob); memcpy(blob + 8, "EEPROM_V124", 11);
    CHECK(save_detect(blob, sizeof blob) == SAVE_EEPROM, "assinatura EEPROM_V = EEPROM (ainda sem suporte)");
    memset(blob, 0, sizeof blob);
    CHECK(save_detect(blob, sizeof blob) == SAVE_NONE, "sem assinatura = sem save");
  }

  puts("== DMA");
  reset();
  for (int i = 0; i < 8; i++) bus_write32(&g, 0x02000000 + 4 * i, 0x01020304 + i);
  bus_write32(&g, 0x040000D4, 0x02000000);
  bus_write32(&g, 0x040000D8, 0x03000000);
  bus_write32(&g, 0x040000DC, 4 | 0x84000000u); /* 4 palavras de 32 bits, ligado, imediato */
  CHECK(rd32(0x03000000) == 0x01020304 && rd32(0x0300000C) == 0x01020307 && rd32(0x03000010) == 0, "cópia imediata de 4 palavras");
  CHECK(!(g.io[0xDF] & 0x80) && g.extra_cycles > 0, "o canal se desliga sozinho e custa ciclos da CPU");
  bus_write32(&g, 0x040000D4, 0x02000010);
  bus_write32(&g, 0x040000D8, 0x03000100);
  bus_write32(&g, 0x040000DC, 3 | 0x80000000u); /* 3 meias-palavras */
  CHECK(rd16(0x03000100) == 0x0308 && rd16(0x03000102) == 0x0102 && rd16(0x03000104) == 0x0309 && rd16(0x03000106) == 0, "cópia de 16 bits (as duas metades de cada palavra)");
  bus_write32(&g, 0x02000020, 0xDEADBEEF);
  bus_write32(&g, 0x040000D4, 0x02000020);
  bus_write32(&g, 0x040000D8, 0x03000200);
  bus_write32(&g, 0x040000DC, 4 | (0x8400u | 0x0100u) << 16); /* origem fixa: preenche */
  CHECK(rd32(0x03000200) == 0xDEADBEEF && rd32(0x0300020C) == 0xDEADBEEF, "origem fixa preenche o destino");
  bus_write32(&g, 0x040000D4, 0x02000000);
  bus_write32(&g, 0x040000D8, 0x0300030C);
  bus_write32(&g, 0x040000DC, 4 | (0x8400u | 0x0020u) << 16); /* destino decrescente */
  CHECK(rd32(0x0300030C) == 0x01020304 && rd32(0x03000300) == 0x01020307, "destino decrescente inverte a ordem");
  g.io[0x203] = 0;
  bus_write32(&g, 0x040000D4, 0x02000000);
  bus_write32(&g, 0x040000D8, 0x03000400);
  bus_write32(&g, 0x040000DC, 1 | (0x8400u | 0x4000u) << 16);
  CHECK(g.io[0x203] & 0x08, "interrupção ao terminar (bit 14 do controle)");
  memset(g.iwram, 0, 0x1000);
  bus_write32(&g, 0x040000D4, 0x02000000);
  bus_write32(&g, 0x040000D8, 0x03000500);
  bus_write32(&g, 0x040000DC, 2 | (0x8400u | 0x1000u | 0x0200u) << 16); /* quando o VBlank chegar, repetindo */
  CHECK(rd32(0x03000500) == 0, "temporização VBlank: não roda ao ligar");
  dma_trigger(&g, 1);
  CHECK(rd32(0x03000500) == 0x01020304 && (g.io[0xDF] & 0x80), "...roda no VBlank e continua ligado (repetição)");
  dma_trigger(&g, 2);
  CHECK(rd32(0x03000508) == 0, "o HBlank não dispara um canal programado para o VBlank");
  dma_trigger(&g, 1);
  CHECK(rd32(0x03000508) == 0x01020306, "no VBlank seguinte roda de novo, e origem e destino continuaram de onde pararam");

  /* leitura do DMA: o aparelho só lê de EWRAM para cima; a ROM sempre avança; endereços desalinhados são alinhados */
  reset();
  for (int i = 0; i < 4; i++) bus_write32(&g, 0x02000000 + 4 * i, 0x11111111u * (i + 1));
  bus_write32(&g, 0x040000D4, 0x02000000); bus_write32(&g, 0x040000D8, 0x03000000); bus_write32(&g, 0x040000DC, 2 | 0x84000000u);
  bus_write32(&g, 0x040000D4, 0x00000100); bus_write32(&g, 0x040000D8, 0x03000010); bus_write32(&g, 0x040000DC, 2 | 0x84000000u);
  CHECK(rd32(0x03000010) == 0x22222222 && rd32(0x03000014) == 0x22222222, "fonte na BIOS: não há leitura, vale o último dado transferido");
  bus_write32(&g, 0x040000D4, 0x08000001); bus_write32(&g, 0x040000D8, 0x03000100); bus_write32(&g, 0x040000DC, 2 | (0x8400u | 0x0080u) << 16);
  CHECK(rd32(0x03000100) == 0x03020100 && rd32(0x03000104) == 0x07060504, "fonte na ROM com 'decrementar' avança do mesmo jeito (e o endereço desalinhado é alinhado)");
  bus_write32(&g, 0x040000D4, 0x02000002); bus_write32(&g, 0x040000D8, 0x03000203); bus_write32(&g, 0x040000DC, 1 | 0x84000000u);
  CHECK(rd32(0x03000200) == 0x11111111, "origem e destino de palavra são alinhados em 4");

  puts("== linha de vídeo");
  reset();
  gba_advance(&g, 1007);
  CHECK(!(rd16(0x04000004) & 2) && rd16(0x04000006) == 0, "HBlank: a linha tem 1007 ciclos de desenho");
  gba_advance(&g, 1);
  CHECK((rd16(0x04000004) & 2) && rd16(0x04000006) == 0, "...o flag sobe no ciclo 1008");
  gba_advance(&g, 224);
  CHECK(!(rd16(0x04000004) & 2) && rd16(0x04000006) == 1, "...e a linha seguinte começa no ciclo 1232");

  puts("== temporizadores");
  /* ler o contador devolve o valor de 2 ciclos antes (como o aparelho e a referência); o prescaler acompanha o relógio da máquina, então os passos caem em múltiplos do divisor */
  reset();
  bus_write16(&g, 0x04000100, 0xFFF0);
  bus_write16(&g, 0x04000102, 0x00C0);
  gba_advance(&g, 8);
  CHECK(rd16(0x04000100) == 0xFFF6, "prescaler 1: 8 ciclos = 8 passos, lidos com 2 ciclos de atraso");
  gba_advance(&g, 8);
  CHECK(rd16(0x04000100) == 0xFFEE && (g.io[0x202] & 0x08), "estouro: recarrega e levanta a interrupção do temporizador 0 (a leitura logo depois lê reload - 2)");
  reset();
  bus_write16(&g, 0x04000100, 0x0000);
  bus_write16(&g, 0x04000102, 0x0081); /* prescaler 64 */
  gba_advance(&g, 63);
  CHECK(rd16(0x04000100) == 0 && g.timer[0].counter == 0, "prescaler 64: 63 ciclos ainda não contam");
  gba_advance(&g, 1);
  CHECK(g.timer[0].counter == 1 && rd16(0x04000100) == 0, "prescaler 64: o 64º ciclo conta um, mas a leitura ainda mostra o valor anterior");
  gba_advance(&g, 2);
  CHECK(rd16(0x04000100) == 1, "...e 2 ciclos depois a leitura alcança");
  reset();
  gba_advance(&g, 100);
  bus_write16(&g, 0x04000102, 0x0082); /* prescaler 256, ligado no ciclo 100: o primeiro passo cai no ciclo 256, não 256 ciclos depois */
  gba_advance(&g, 155);
  CHECK(g.timer[0].counter == 0, "prescaler 256, ligado no ciclo 100: 155 ciclos depois ainda não contou");
  gba_advance(&g, 1);
  CHECK(g.timer[0].counter == 1, "...o passo cai no múltiplo de 256 do relógio da máquina");
  reset();
  bus_write16(&g, 0x04000102, 0x0083); /* prescaler 1024 */
  gba_advance(&g, 1023);
  CHECK(g.timer[0].counter == 0, "prescaler 1024: 1023 ciclos ainda não contam");
  gba_advance(&g, 1);
  CHECK(g.timer[0].counter == 1, "prescaler 1024: o 1024º ciclo conta um");
  reset();
  bus_write16(&g, 0x04000100, 0xFFFF);
  bus_write16(&g, 0x04000102, 0x0080);
  bus_write16(&g, 0x04000104, 0x0000);
  bus_write16(&g, 0x04000106, 0x0084); /* temporizador 1: em cascata */
  gba_advance(&g, 1);
  CHECK(rd16(0x04000104) == 1, "cascata: o estouro do 0 soma 1 no temporizador 1");
  reset();
  bus_write16(&g, 0x04000102, 0x0080);
  gba_advance(&g, 40);
  bus_write16(&g, 0x04000102, 0x0000);
  gba_advance(&g, 40);
  CHECK(g.timer[0].counter == 40, "desligado, o temporizador para");

  puts("== CPU");
  reset();
  cpu_set_cpsr(&g, 0x1F | F_T | F_Z); /* modo sistema, Thumb, Z ligado */
  g.pc = 0x03000010;
  bus_write16(&g, 0x03000010, 0xD0F8);   /* BEQ com deslocamento -8: o alvo é pc + 4 - 16 */
  cpu_step(&g);
  CHECK(g.pc == 0x03000004, "salto condicional Thumb para trás (deslocamento negativo)");
  g.pc = 0x03000010;
  cpu_set_cpsr(&g, 0x1F | F_T);
  cpu_step(&g);
  CHECK(g.pc == 0x03000012, "...e sem a condição segue para a próxima instrução");

  puts("== CPU: MSR");
  reset();
  cpu_set_cpsr(&g, 0x1F | F_I | F_F);
  g.pc = 0x03000000;
  bus_write32(&g, 0x03000000, 0xE328F4FF);   /* MSR CPSR_f, #0xFF000000 */
  cpu_step(&g);
  CHECK((g.cpsr & 0xF0000000u) == 0xF0000000u && (g.cpsr & 0x0FFFFF00u) == 0, "MSR grava só os quatro flags: os bits 8 a 27 do PSR não existem no ARM7TDMI");

  puts("== CPU: tempo das instruções (valores medidos no mGBA)");
  { /* o programa fica na ROM em 0x08000800; custo acumulado de n passos, com WAITCNT 0 (sem pré-busca) e 0x4317 (esperas 3/1 e pré-busca) */
    static const struct { const char *nome; bool thumb; uint32_t r1, r3; int n; uint32_t w[4]; int c0, c1; } T[] = {
      {"ADD x4 (ARM)", 0, 0, 0, 4, {0xE2800001, 0xE2800001, 0xE2800001}, 24, 16},
      {"LDR da IWRAM", 0, 0x03000100, 0, 2, {0xE5911000, 0xE2800001}, 16, 8},
      {"LDR da EWRAM", 0, 0x02000100, 0, 2, {0xE5911000, 0xE2800001}, 21, 8},
      {"LDR da ROM", 0, 0x08000100, 0, 2, {0xE5911000, 0xE2800001}, 23, 17},
      {"LDRB da VRAM", 0, 0x06000100, 0, 2, {0xE5D11000, 0xE2800001}, 16, 8},
      {"STR na paleta", 0, 0x05000100, 0, 2, {0xE5811000, 0xE2800001}, 16, 8},
      {"MUL", 0, 0, 0x12345678, 2, {0xE0010193, 0xE2800001}, 15, 8},
      {"LDM de 4 da IWRAM", 0, 0x03000100, 0, 2, {0xE89100F0, 0xE2800001}, 19, 8},
      {"STM de 3 para a EWRAM", 0, 0x02000100, 0, 2, {0xE8810007, 0xE2800001}, 32, 17},
      {"B", 0, 0, 0, 2, {0xEA000000, 0xE2800001}, 26, 18},
      {"LDR x4 da IWRAM", 0, 0x03000100, 0, 4, {0xE5910000, 0xE5910000, 0xE5910000, 0xE5910000}, 40, 16},
      {"ADD x4 (Thumb)", 1, 0, 0, 4, {0x30013001, 0x30013001}, 12, 8},
      {"LDR da EWRAM (Thumb)", 1, 0x02000100, 0, 2, {0x30016808}, 15, 4},
      {"LDR da IWRAM (Thumb)", 1, 0x03000100, 0, 2, {0x30016808}, 10, 4},
      {"LDR da ROM (Thumb)", 1, 0x08000100, 0, 2, {0x30016808}, 17, 13},
      {"MUL (Thumb)", 1, 0, 0x12345678, 2, {0x30014348}, 9, 4},
      {"PUSH e POP (Thumb)", 1, 0, 0, 3, {0xB4073001, 0xBC07}, 20, 6},
      {"B (Thumb)", 1, 0, 0, 2, {0xE0003001, 0x3001E7FF}, 14, 10},
    };
    for (unsigned k = 0; k < sizeof T / sizeof T[0]; k++) for (int w = 0; w < 2; w++) {
      reset();
      for (int i = 0; i < 4; i++) memcpy(rom + 0x800 + 4 * i, &T[k].w[i], 4);
      bus_write16(&g, 0x04000204, w ? 0x4317 : 0);
      cpu_set_cpsr(&g, 0x1F | (T[k].thumb ? F_T : 0));
      g.r[1] = T[k].r1; g.r[3] = T[k].r3;
      g.pc = 0x08000800;
      int total = 0;
      for (int i = 0; i < T[k].n; i++) { total += cpu_step(&g); }
      char msg[96]; snprintf(msg, sizeof msg, "%s com WAITCNT %s: %d ciclos", T[k].nome, w ? "0x4317" : "0", w ? T[k].c1 : T[k].c0);
      if (total != (w ? T[k].c1 : T[k].c0)) printf("obtido %d\n", total);
      CHECK(total == (w ? T[k].c1 : T[k].c0), msg);
    }
  }

  puts("== CPU: esperas por região e pelo WAITCNT (valores medidos no mGBA)");
  { /* dado na ROM com 8 esperas (N = 3), nas outras janelas da ROM e na SRAM, de 8, 16 e 32 bits, com esperas diferentes */
    static const struct { const char *nome; uint32_t instr; uint32_t r1; uint16_t waitcnt; int ciclos; } T[] = {
      {"LDR da ROM", 0xE5911000, 0x08000100, 0x000C, 31}, {"LDR da ROM (janela 2, A)", 0xE5911000, 0x0A000100, 0x000C, 29}, {"LDR da ROM (janela 3, C)", 0xE5911000, 0x0C000100, 0x000C, 33},
      {"LDR da SRAM", 0xE5911000, 0x0E000100, 0x0000, 20}, {"LDR da SRAM", 0xE5911000, 0x0E000100, 0x0003, 24}, {"LDRH da SRAM", 0xE1D100B0, 0x0E000100, 0x0003, 24},
      {"LDRB da SRAM", 0xE5D11000, 0x0E000100, 0x0003, 24},
    }; /* (a gravação na SRAM custa 1 ciclo a mais no mGBA, que conta duas vezes: defeito dele, de propósito diferente) */
    for (unsigned k = 0; k < sizeof T / sizeof T[0]; k++) {
      reset();
      uint32_t w[2] = {T[k].instr, 0xE2800001};
      memcpy(rom + 0x800, w, 8);
      bus_write16(&g, 0x04000204, T[k].waitcnt);
      cpu_set_cpsr(&g, 0x1F);
      g.r[1] = T[k].r1;
      g.pc = 0x08000800;
      int total = 0;
      for (int i = 0; i < 2; i++) total += cpu_step(&g);
      char msg[96]; snprintf(msg, sizeof msg, "%s com WAITCNT 0x%04X: %d ciclos", T[k].nome, T[k].waitcnt, T[k].ciclos);
      if (total != T[k].ciclos) printf("obtido %d\n", total);
      CHECK(total == T[k].ciclos, msg);
    }
  }

  puts("== CPU: acesso à VRAM durante o desenho (valores medidos no mGBA)");
  { /* a CPU espera um encaixe livre da busca do vídeo; depende dos fundos ligados e da posição na linha */
    static const struct { uint16_t dispcnt; uint32_t instr; int fase, ciclos; } T[] = {
      {0x0F00, 0xE5910000, 0, 4}, {0x0F00, 0xE5910000, 3, 8}, {0x0F00, 0xE5910000, 11, 16}, {0x0F00, 0xE5910000, 19, 9},
      {0x0501, 0xE1D100B0, 2, 6}, {0x0501, 0xE1D100B0, 3, 5}, {0x0501, 0xE1D100B0, 4, 4}, {0x0402, 0xE5D10000, 2, 5}, {0x0402, 0xE5D10000, 3, 4},
    };
    for (unsigned k = 0; k < sizeof T / sizeof T[0]; k++) {
      reset();
      bus_write16(&g, 0x04000000, T[k].dispcnt); bus_write16(&g, 0x04000008, 0x80);
      gba_advance(&g, 1232);
      gba_advance(&g, T[k].fase);
      bus_write32(&g, 0x03000000, T[k].instr);
      cpu_set_cpsr(&g, 0x1F | 0xC0);
      g.r[1] = 0x06000100; g.pc = 0x03000000;
      int total = cpu_step(&g);
      char msg[96]; snprintf(msg, sizeof msg, "modo/fundos %04X, instrução %08X, %d ciclos depois do início da linha: %d ciclos", T[k].dispcnt, T[k].instr, T[k].fase, T[k].ciclos);
      if (total != T[k].ciclos) printf("obtido %d\n", total);
      CHECK(total == T[k].ciclos, msg);
    }
  }

  puts("== BIOS: tempo das chamadas (valores medidos no mGBA)");
  { /* a chamada roda a partir da IWRAM: 1 da busca, 45 de entrada e saída e o que a rotina gasta */
    static const struct { const char *nome; int swi; uint32_t r0, r1, r2; int ciclos; } T[] = {
      {"Div 100 / 7 (4 passos de 13 ciclos)", 6, 100, 7, 0, 109},
      {"CpuSet: 3 palavras copiadas", 0x0B, 0x03001000, 0x03002000, 3 | 1u << 26, 119},
      {"CpuFastSet: preenche 16 palavras", 0x0C, 0x03001000, 0x03002000, 16 | 1u << 24, 130},
      {"Sqrt de 65536", 8, 65536, 0, 0, 227},
      {"ArcTan2(4096, 2048)", 0x0A, 4096, 2048, 0, 111},
      {"GetBiosChecksum (custo fixo)", 0x0D, 0, 0, 0, 46},
    };
    for (unsigned k = 0; k < sizeof T / sizeof T[0]; k++) {
      reset();
      bus_write32(&g, 0x03000000, 0xEF000000u | (uint32_t)T[k].swi << 16);
      cpu_set_cpsr(&g, 0x1F);
      g.r[0] = T[k].r0; g.r[1] = T[k].r1; g.r[2] = T[k].r2;
      g.pc = 0x03000000;
      int total = cpu_step(&g) + g.extra_cycles;
      char msg[96]; snprintf(msg, sizeof msg, "%s: %d ciclos", T[k].nome, T[k].ciclos);
      if (total != T[k].ciclos) printf("obtido %d\n", total);
      CHECK(total == T[k].ciclos, msg);
    }
  }

  puts("== chamada longa da BIOS (interrupções entram no meio, o tempo total não muda)");
  {
    /* programa: lê o TM1, chama a BIOS, lê o TM1 e o contador do tratador; o tratador do TM0 confirma a interrupção e conta uma entrada */
    static const uint32_t handler[] = {0xE3A01008, 0xE2802C02, 0xE1C210B2, 0xE3A03403, 0xE2833C0F, 0xE5930000, 0xE2800001, 0xE5830000, 0xE12FFF1E};
    struct { int tempo; uint32_t entradas; } r[3];
    const uint32_t swi_longa = 0xEF0C0000u; /* CpuFastSet, preenchendo 0xC00 palavras */
    for (int k = 0; k < 3; k++) { /* 0: sem interrupção, com a chamada; 1: com interrupção; 2: com o bit I ligado */
      reset();
      uint32_t prog[] = {0xE5983000, swi_longa, 0xE5984000, 0xE5995000, 0xEAFFFFFE};
      for (unsigned i = 0; i < sizeof prog / 4; i++) bus_write32(&g, 0x03000000 + 4 * i, prog[i]);
      for (unsigned i = 0; i < sizeof handler / 4; i++) bus_write32(&g, 0x03000400 + 4 * i, handler[i]);
      bus_write32(&g, 0x03007FFC, 0x03000400);
      W16(&g, 0x104, 0); W16(&g, 0x106, 0x80); /* TM1 livre, conta ciclos */
      if (k > 0) { W16(&g, 0x100, 0xFF00); W16(&g, 0x102, 0xC0); W16(&g, 0x200, 0x0008); W16(&g, 0x208, 1); } /* TM0 estoura a cada 256 ciclos e pede interrupção */
      cpu_set_cpsr(&g, k == 2 ? 0x9F : 0x1F);
      g.r[0] = 0x02000000; g.r[1] = 0x02001000; g.r[2] = 0x01000000u | 0xC00;
      g.r[8] = 0x04000104; g.r[9] = 0x03000F00;
      g.pc = 0x03000000;
      for (int q = 0; q < 2; q++) gba_run_frame(&g);
      r[k].tempo = (int)((g.r[4] - g.r[3]) & 0xFFFF);
      r[k].entradas = g.r[5];
    }
    reset(); /* o que a instrução custa sozinha */
    bus_write32(&g, 0x03000000, swi_longa); cpu_set_cpsr(&g, 0x1F);
    g.r[0] = 0x02000000; g.r[1] = 0x02001000; g.r[2] = 0x01000000u | 0xC00; g.pc = 0x03000000;
    int t_swi = cpu_step(&g) + g.extra_cycles;
    char msg[160];
    snprintf(msg, sizeof msg, "a chamada custa %d ciclos (mais que BIOS_BUSY_MIN) e o TM1 mede o mesmo intervalo que a instrução avulsa (%d)", t_swi, r[0].tempo);
    CHECK(t_swi > 2000 && r[0].tempo >= t_swi && r[0].tempo <= t_swi + 20, msg);
    CHECK(r[0].entradas == 0 && r[2].entradas == 0 && r[2].tempo == r[0].tempo, "sem interrupção, ou com o bit I ligado, a chamada não é interrompida e dura o mesmo");
    snprintf(msg, sizeof msg, "com o TM0 pedindo interrupção a cada 256 ciclos, o tratador roda %u vezes antes de a chamada voltar (uma por 256 ciclos do intervalo medido)", r[1].entradas);
    CHECK(r[1].entradas + 2 >= (uint32_t)(r[1].tempo / 256) && r[1].entradas <= (uint32_t)(r[1].tempo / 256) + 2, msg); /* uma a cada 256 ciclos do tempo todo, incluindo o dos tratadores */
    CHECK(r[1].tempo > t_swi && r[1].tempo < t_swi + (int)r[1].entradas * 120, "...e o tempo gasto nos tratadores soma ao da chamada, sem perder nem repetir o resto");
  }

  puts("== chamada longa da BIOS dentro de um tratador (a interrompida espera, sem deixar interrupção de lado)");
  {
    /* O tratador do TM2 passa ao modo System com as interrupções ligadas, como o dos jogos, e faz outra chamada pela mesma rotina (0x03000200): as duas voltam ao
     * mesmo pc com o mesmo cpsr. O TM0 pede interrupção a cada 4.096 ciclos, bem menos que o resto da chamada de fora, e o tratador conta as entradas. */
    static const uint32_t rotina[] = {0xEF0C0000, 0xE12FFF1E};             /* CpuFastSet; bx lr */
    static const uint32_t prog[] = {0xE5983000, 0xEB00007D, 0xE5984000, 0xE5995000, 0xEAFFFFFE}; /* r3 = TM1; bl rotina; r4 = TM1; r5 = entradas; fim */
    static const uint32_t handler[] = {
      0xE3A01301, 0xE2811C02, 0xE1D100B2, 0xE1C100B2,                      /* r0 = IF; confirma */
      0xE3A03403, 0xE2833C0F,                                              /* r3 = 0x03000F00 */
      0xE3100008, 0x15932000, 0x12822001, 0x15832000,                      /* TM0: conta uma entrada */
      0xE3100020, 0x012FFF1E,                                              /* sem TM2: volta */
      0xE3A02301, 0xE2822C01, 0xE3A00000, 0xE1C200BA,                      /* desliga o TM2 (uma vez só) */
      0xE92D4000, 0xE14F0000, 0xE92D0001, 0xE329F01F, 0xE92D4008,          /* guarda lr e spsr; modo System, interrupções ligadas; guarda r3 e lr */
      0xE3A00402, 0xE2800902, 0xE1A01000, 0xE3A02401, 0xE2822C01,          /* preenche 0x100 palavras em 0x02008000 */
      0xE1D8C0B0, 0xEBFFFF63, 0xE1D800B0, 0xE040000C,                      /* r0 = TM1 depois - TM1 antes da chamada */
      0xE8BD4008, 0xE5830004, 0xE321F092, 0xE8BD0001, 0xE16FF000, 0xE8BD4000, 0xE12FFF1E};
    int custo[2];
    for (int k = 0; k < 2; k++) { /* o que cada chamada custa sozinha: a de fora e a de dentro */
      reset();
      bus_write32(&g, 0x03000000, rotina[0]); cpu_set_cpsr(&g, 0x1F);
      g.r[0] = 0x02000000; g.r[1] = 0x02001000; g.r[2] = 0x01000000u | (k ? 0x100 : 0x1800); g.pc = 0x03000000;
      custo[k] = cpu_step(&g) + g.extra_cycles;
    }
    reset();
    for (unsigned i = 0; i < sizeof prog / 4; i++) bus_write32(&g, 0x03000000 + 4 * i, prog[i]);
    for (unsigned i = 0; i < sizeof rotina / 4; i++) bus_write32(&g, 0x03000200 + 4 * i, rotina[i]);
    for (unsigned i = 0; i < sizeof handler / 4; i++) bus_write32(&g, 0x03000400 + 4 * i, handler[i]);
    bus_write32(&g, 0x03007FFC, 0x03000400);
    W16(&g, 0x104, 0); W16(&g, 0x106, 0x80);           /* TM1 livre, conta ciclos */
    W16(&g, 0x100, 0xF000); W16(&g, 0x102, 0xC0);      /* TM0: a cada 4.096 */
    W16(&g, 0x108, 0xF700); W16(&g, 0x10A, 0xC0);      /* TM2: uma vez, no começo da chamada de fora */
    W16(&g, 0x200, 0x0028); W16(&g, 0x208, 1);
    cpu_set_cpsr(&g, 0x1F);
    g.r[0] = 0x02000000; g.r[1] = 0x02001000; g.r[2] = 0x01000000u | 0x1800; g.r[8] = 0x04000104; g.r[9] = 0x03000F00;
    g.pc = 0x03000000;
    for (int q = 0; q < 2 && g.pc != 0x03000010; q++) gba_run_frame(&g);
    int tempo = (int)((g.r[4] - g.r[3]) & 0xFFFF), entradas = (int)g.r[5], dentro = (int)bus_read32(&g, 0x03000F04);
    char msg[200];
    snprintf(msg, sizeof msg, "a chamada de fora custa %d ciclos, a de dentro %d, e as duas são longas", custo[0], custo[1]);
    CHECK(custo[0] > 30000 && custo[1] > 1024 && g.pc == 0x03000010 && g.bios_n == 0, msg);
    snprintf(msg, sizeof msg, "com o TM0 pedindo interrupção a cada 4.096 ciclos, o tratador entra %d vezes em %d ciclos: nenhuma se perde", entradas, tempo);
    CHECK(entradas >= tempo / 4096 && entradas <= tempo / 4096 + 1, msg);
    snprintf(msg, sizeof msg, "a chamada de dentro volta em %d ciclos: não espera pelo resto da que o tratador interrompeu", dentro);
    CHECK(dentro >= custo[1] && dentro < custo[1] + 400, msg);
    snprintf(msg, sizeof msg, "as duas somam %d ciclos, sem perder nem repetir tempo", tempo);
    CHECK(tempo > custo[0] + custo[1] && tempo < custo[0] + custo[1] + 300 + entradas * 120, msg);

    /* tantas chamadas largadas no meio que a pilha enche: a mais velha sai, e o resto dela é gasto */
    int t[2];
    for (int k = 0; k < 2; k++) {
      reset();
      for (unsigned i = 0; i < sizeof prog / 4; i++) bus_write32(&g, 0x03000000 + 4 * i, prog[i]);
      for (unsigned i = 0; i < sizeof rotina / 4; i++) bus_write32(&g, 0x03000200 + 4 * i, rotina[i]);
      W16(&g, 0x104, 0); W16(&g, 0x106, 0x80);
      cpu_set_cpsr(&g, 0x1F);
      g.r[0] = 0x02000000; g.r[1] = 0x02001000; g.r[2] = 0x01000100u; g.r[8] = 0x04000104; g.r[9] = 0x03000F00; g.pc = 0x03000000;
      if (k) for (g.bios_n = 0; g.bios_n < BIOS_NEST; g.bios_n++) g.bios_call[g.bios_n] = (BiosCall){g.bios_n ? 7000 : 5000, 0x08000000, 0x1F, 0};
      gba_run_frame(&g);
      t[k] = (int)((g.r[4] - g.r[3]) & 0xFFFF);
    }
    CHECK(t[1] == t[0] + 5000 && g.bios_n == BIOS_NEST - 1 && g.bios_call[0].left == 7000, "com a pilha cheia, a chamada mais velha sai e o resto dela é gasto uma vez");
    bus_write32(&g, 0x03000000, 0xEF000000u); g.pc = 0x03000000;
    cpu_step(&g);
    CHECK(g.bios_n == 0, "o SoftReset larga as chamadas que estavam em curso");
  }

  puts("== barramento sem nada (open bus)");
  reset();
  cpu_set_cpsr(&g, 0x1F | F_I | F_F);
  g.pc = 0x03000000;
  bus_write32(&g, 0x03000008, 0xDEADBEEF);
  CHECK(bus_read32(&g, 0x01000000) == 0xDEADBEEF && bus_read32(&g, 0x10000000) == 0xDEADBEEF && bus_read32(&g, 0x00004000) == 0xDEADBEEF, "endereço sem nada (ARM): devolve a palavra em pc + 8, a pré-busca");
  CHECK(bus_read16(&g, 0x01000002) == 0xDEAD && bus_read8(&g, 0x01000001) == 0xBE, "...e as leituras de 16 e 8 bits pegam a parte certa");
  cpu_set_cpsr(&g, 0x1F | F_I | F_F | F_T);
  bus_write16(&g, 0x03000002, 0x2222); bus_write16(&g, 0x03000004, 0x1111);
  CHECK(bus_read32(&g, 0x01000000) == 0x22221111u, "em Thumb dentro da IWRAM (pc alinhado em 4) são as duas metades em pc + 4 e pc + 2");
  g.pc = 0x02000000;
  bus_write16(&g, 0x02000004, 0x5678);
  CHECK(bus_read32(&g, 0x01000000) == 0x56785678u, "em Thumb na EWRAM é a metade em pc + 4 repetida");
  cpu_set_cpsr(&g, 0x1F | F_I | F_F);
  g.pc = 0x03000000;
  bus_write32(&g, 0x03000100, 0x12345678);
  bus_write32(&g, 0x040000D4, 0x03000100); bus_write32(&g, 0x040000D8, 0x03000200); bus_write16(&g, 0x040000DC, 1); bus_write16(&g, 0x040000DE, 0x8400); /* DMA3, uma palavra, imediato */
  g.pc += 4;
  CHECK(bus_read32(&g, 0x10000000) == 0x12345678, "na instrução logo depois da que disparou o DMA, um endereço sem nada devolve o último dado transferido");
  g.pc = 0x03000000;

  puts("== registradores de E/S: leitura");
  bus_write16(&g, 0x04000010, 0x1234);       /* BG0HOFS só de escrita */
  CHECK(bus_read16(&g, 0x04000010) == 0xBEEF, "registrador só de escrita lê o que está no barramento, não o que foi gravado");
  CHECK(bus_read16(&g, 0x04000066) == 0 && bus_read16(&g, 0x040000B8) == 0, "registradores sem leitura (DMAxCNT_L e os vãos do som) leem zero");
  bus_write16(&g, 0x04000000, 0xFFFF);
  CHECK(bus_read16(&g, 0x04000000) == 0xFFF7, "DISPCNT: o bit 3 não existe");
  bus_write16(&g, 0x04000008, 0xFFFF);
  CHECK(bus_read16(&g, 0x04000008) == 0xDFFF, "BG0CNT: o bit 13 não existe");
  bus_write16(&g, 0x04000048, 0xFFFF);
  CHECK(bus_read16(&g, 0x04000048) == 0x3F3F, "WININ guarda 6 bits por janela");
  bus_write16(&g, 0x04000102, 0xFFFF);
  CHECK(bus_read16(&g, 0x04000102) == 0x00C7, "TM0CNT_H: só os bits 0-2, 6 e 7");

  puts("== VRAM nos modos de bitmap");
  reset();
  bus_write16(&g, 0x04000000, 0x0000);
  bus_write16(&g, 0x06010000, 0xABCD);
  CHECK(bus_read16(&g, 0x06018000) == 0xABCD, "modo 0: 0x06018000 espelha 0x06010000");
  bus_write16(&g, 0x04000000, 0x0003);
  CHECK(bus_read16(&g, 0x06018000) == 0 && bus_read16(&g, 0x0601C000) == bus_read16(&g, 0x06014000), "modo 3: 0x18000 a 0x1BFFF não respondem (leem zero) e o resto do espelho segue o da área de sprites");
  bus_write16(&g, 0x06018000, 0x1111);
  CHECK(bus_read16(&g, 0x06010000) == 0xABCD, "...e a escrita ali se perde");

  puts("== chamadas do BIOS");
  reset();
  g.r[0] = 7; g.r[1] = 2; bios_swi(&g, 6);
  CHECK(g.r[0] == 3 && g.r[1] == 1 && g.r[3] == 3, "Div 7/2 = 3 resto 1");
  g.r[0] = (uint32_t)-7; g.r[1] = 2; bios_swi(&g, 6);
  CHECK((int32_t)g.r[0] == -3 && (int32_t)g.r[1] == -1 && g.r[3] == 3, "Div -7/2 = -3 resto -1");
  g.r[0] = 2; g.r[1] = 7; bios_swi(&g, 7);
  CHECK(g.r[0] == 3, "DivArm tem os argumentos trocados");
  g.r[0] = 1000000; bios_swi(&g, 8);
  CHECK(g.r[0] == 1000, "Sqrt(1000000) = 1000");
  g.r[0] = 99; bios_swi(&g, 8);
  CHECK(g.r[0] == 9, "Sqrt(99) = 9");
  g.r[0] = 0xFFFFFFFF; bios_swi(&g, 8);
  CHECK(g.r[0] == 65535, "Sqrt(0xFFFFFFFF) = 65535");
  bios_swi(&g, 0x0D);
  CHECK(g.r[0] == 0xBAAE187F, "checksum do BIOS");
  /* ObjAffineSet e BgAffineSet como o mGBA (N5-20): float de 32 bits e cada resultado vezes 256 truncado em direção a zero */
  bus_write16(&g, 0x03001000, 0x0180); bus_write16(&g, 0x03001002, 0x0100); bus_write16(&g, 0x03001004, 0x2000); /* sx 1,5; sy 1,0; ângulo de 45 graus */
  g.r[0] = 0x03001000; g.r[1] = 0x03001100; g.r[2] = 1; g.r[3] = 2; bios_swi(&g, 0x0F);
  CHECK((int16_t)rd16(0x03001100) == 271 && (int16_t)rd16(0x03001102) == -271 && (int16_t)rd16(0x03001104) == 181 && (int16_t)rd16(0x03001106) == 181,
        "ObjAffineSet a 45 graus trunca em direção a zero (271, -271, 181, 181): não arredonda (272) nem usa o piso (-272)");
  bus_write16(&g, 0x03001000, 0x0100); bus_write16(&g, 0x03001002, 0x0100); bus_write16(&g, 0x03001004, 0x4000); /* ângulo de 90 graus */
  g.r[0] = 0x03001000; g.r[1] = 0x03001100; g.r[2] = 1; g.r[3] = 2; bios_swi(&g, 0x0F);
  CHECK(rd16(0x03001100) == 0 && (int16_t)rd16(0x03001102) == -256 && (int16_t)rd16(0x03001104) == 256 && rd16(0x03001106) == 0,
        "ObjAffineSet a 90 graus: o cosseno de float (-4e-8) trunca para 0, não para -1");
  bus_write32(&g, 0x03001000, 55292); bus_write32(&g, 0x03001004, 36768); bus_write16(&g, 0x03001008, 197); bus_write16(&g, 0x0300100A, 244);
  bus_write16(&g, 0x0300100C, (uint16_t)-13559); bus_write16(&g, 0x0300100E, 919); bus_write16(&g, 0x03001010, 9117);
  g.r[0] = 0x03001000; g.r[1] = 0x03001100; g.r[2] = 1; bios_swi(&g, 0x0E);
  CHECK((int16_t)rd16(0x03001100) == -8856 && (int16_t)rd16(0x03001102) == 10266 && (int16_t)rd16(0x03001104) == 695 && (int16_t)rd16(0x03001106) == 600,
        "BgAffineSet: pa a pd do vetor medido no mGBA (-8856, 10266, 695, 600)");
  CHECK((int32_t)rd32(0x03001108) == -705149 && (int32_t)rd32(0x0300110C) == -246784,
        "BgAffineSet: o deslocamento inicial sai dos coeficientes sem truncar (-705149 e -246784 do mGBA; com os truncados seria -704980)");
  for (int i = 0; i < 4; i++) bus_write32(&g, 0x02000000 + 4 * i, 0x10000000 + i);
  g.r[0] = 0x02000000; g.r[1] = 0x03000000; g.r[2] = 4 | 1u << 26; bios_swi(&g, 0x0B);
  CHECK(rd32(0x03000000) == 0x10000000 && rd32(0x0300000C) == 0x10000003, "CpuSet copia palavras");
  g.r[0] = 0x02000008; g.r[1] = 0x03000100; g.r[2] = 5 | 1u << 24 | 1u << 26; bios_swi(&g, 0x0B);
  CHECK(rd32(0x03000100) == 0x10000002 && rd32(0x03000110) == 0x10000002, "CpuSet preenche com a primeira palavra");
  g.r[0] = 0x02000000; g.r[1] = 0x03000200; g.r[2] = 4; bios_swi(&g, 0x0B);
  CHECK(rd16(0x03000200) == 0x0000 && rd16(0x03000202) == 0x1000 && rd16(0x03000206) == 0x1000, "CpuSet de 16 bits copia meias-palavras");
  for (int i = 0; i < 8; i++) bus_write32(&g, 0x02000100 + 4 * i, 0x20000000 + i);
  g.r[0] = 0x02000100; g.r[1] = 0x03000300; g.r[2] = 8; bios_swi(&g, 0x0C);
  CHECK(rd32(0x03000300) == 0x20000000 && rd32(0x0300031C) == 0x20000007, "CpuFastSet copia 8 palavras");
  {
    static const uint8_t lz[] = {0x10, 0x09, 0x00, 0x00, 0x10, 'a', 'b', 'c', 0x30, 0x02}; /* "abc" + cópia de 6 a distância 3 */
    for (size_t i = 0; i < sizeof lz; i++) bus_write8(&g, 0x02000200 + i, lz[i]);
    g.r[0] = 0x02000200; g.r[1] = 0x03000400; bios_swi(&g, 0x11);
    CHECK(!memcmp(g.iwram + 0x400, "abcabcabc", 9), "LZ77 descomprime com referência para trás");
    g.r[0] = 0x02000200; g.r[1] = 0x06000000; bios_swi(&g, 0x12);
    CHECK(!memcmp(g.vram, "abcabcab", 8) && g.vram[8] != 'c', "LZ77 para a VRAM: meias-palavras; o byte final em endereço par fica sem gravar");
    static const uint8_t rl[] = {0x30, 0x06, 0x00, 0x00, 0x81, 0x55, 0x01, 0xAA, 0xBB}; /* 4x 0x55 e 2 bytes brutos */
    for (size_t i = 0; i < sizeof rl; i++) bus_write8(&g, 0x02000300 + i, rl[i]);
    g.r[0] = 0x02000300; g.r[1] = 0x03000500; bios_swi(&g, 0x14);
    CHECK(g.iwram[0x500] == 0x55 && g.iwram[0x503] == 0x55 && g.iwram[0x504] == 0xAA && g.iwram[0x505] == 0xBB, "RLUnComp: repetição e bytes brutos");
    CHECK(g.iwram[0x506] == 0 && g.iwram[0x507] == 0, "RLUnComp: completa a saída com zeros até múltiplo de 4 (a BIOS grava palavras)");
    /* LZ77 para a VRAM: a referência a distância 1 lê o byte ainda pendente, que ficou com o conteúdo antigo da memória */
    static const uint8_t lz1[] = {0x10, 0x04, 0x00, 0x00, 0x40, 'a', 0x00, 0x00}; /* 'a' e cópia de 3 a distância 1 */
    for (size_t i = 0; i < sizeof lz1; i++) bus_write8(&g, 0x02000380 + i, lz1[i]);
    bus_write16(&g, 0x06000000, 0x3344); bus_write16(&g, 0x06000002, 0);
    g.r[0] = 0x02000380; g.r[1] = 0x06000000; bios_swi(&g, 0x12);
    CHECK(g.vram[0] == 'a' && g.vram[1] == 0x44 && g.vram[2] == 0x44 && g.vram[3] == 0x00, "LZ77 VRAM: distância 1 lê o byte pendente da memória, não do que está sendo montado");
    /* Huffman de 8 bits, duas folhas (0x11 = bit 0, 0x22 = bit 1); a saída sai em blocos inteiros de 32 bits */
    static const uint8_t hf[] = {0x28, 0x05, 0x00, 0x00, 0x01, 0xC0, 0x11, 0x22, 0x00, 0x00, 0x00, 0x60};
    for (size_t i = 0; i < sizeof hf; i++) bus_write8(&g, 0x02000300 + i, hf[i]);
    memset(g.iwram + 0x600, 0xEE, 16);
    g.r[0] = 0x02000300; g.r[1] = 0x03000600; bios_swi(&g, 0x13);
    static const uint8_t hx[] = {0x11, 0x22, 0x22, 0x11, 0x11, 0x11, 0x11, 0x11, 0xEE};
    CHECK(!memcmp(g.iwram + 0x600, hx, sizeof hx), "Huffman: bits da esquerda para a direita, tamanho 5 grava 2 blocos de 32 bits");
  }
  /* entradas inválidas: sem estes limites os laços não terminavam */
  for (int i = 0; i < 16; i++) bus_write8(&g, 0x02000900 + i, 0xAA);
  bus_write16(&g, 0x02000F00, 4); bus_write8(&g, 0x02000F02, 0); bus_write8(&g, 0x02000F03, 8); bus_write32(&g, 0x02000F04, 0);
  memset(g.iwram + 0x900, 0xEE, 8);
  g.r[0] = 0x02000900; g.r[1] = 0x03000900; g.r[2] = 0x02000F00; bios_swi(&g, 0x10);
  CHECK(g.iwram[0x900] == 0xEE, "BitUnPack com largura de origem 0 volta sem travar e sem escrever");
  bus_write16(&g, 0x02000F00, 16); bus_write8(&g, 0x02000F02, 8); bus_write8(&g, 0x02000F03, 3); /* 16 bytes de 3 bits dariam uma palavra de saída */
  g.r[0] = 0x02000900; g.r[1] = 0x03000900; g.r[2] = 0x02000F00; bios_swi(&g, 0x10);
  CHECK(g.iwram[0x900] == 0xEE, "BitUnPack com largura de destino 3 (que o BIOS não aceita) volta sem escrever");
  bus_write32(&g, 0x02000A00, 0x00000028 | (1u << 8)); /* Huffman: 8 bits por dado, 1 byte de saída */
  bus_write8(&g, 0x02000A04, 1);                       /* árvore de 4 bytes, todos zero: nenhuma folha */
  g.r[0] = 0x02000A00; g.r[1] = 0x03000A00; bios_swi(&g, 0x13);
  CHECK(g.r[0] - 0x02000A00 < 400, "Huffman cuja árvore não tem folha alcançável desiste logo (poucas palavras lidas) em vez de varrer a memória");
  g.r[0] = 0x80000000; g.r[1] = 1; bios_swi(&g, 6);
  CHECK(g.r[0] == 0x80000000 && g.r[1] == 0 && g.r[3] == 0x80000000, "Div de INT32_MIN por 1: o valor absoluto 0x80000000 sem negação com sinal");
  bus_write16(&g, 0x02000400, 0x100); bus_write16(&g, 0x02000402, 0x100); bus_write16(&g, 0x02000404, 0);
  g.r[0] = 0x02000400; g.r[1] = 0x03000600; g.r[2] = 1; g.r[3] = 2; bios_swi(&g, 0x0F);
  CHECK(rd16(0x03000600) == 0x100 && rd16(0x03000602) == 0 && rd16(0x03000604) == 0 && rd16(0x03000606) == 0x100, "ObjAffineSet identidade: pa=pd=1");
  bus_write32(&g, 0x02000500, 0); bus_write32(&g, 0x02000504, 0);
  bus_write16(&g, 0x02000508, 0); bus_write16(&g, 0x0200050A, 0); bus_write16(&g, 0x0200050C, 0x100); bus_write16(&g, 0x0200050E, 0x100); bus_write16(&g, 0x02000510, 0);
  g.r[0] = 0x02000500; g.r[1] = 0x03000700; g.r[2] = 1; bios_swi(&g, 0x0E);
  CHECK(rd16(0x03000700) == 0x100 && rd16(0x03000706) == 0x100 && rd32(0x03000708) == 0 && rd32(0x0300070C) == 0, "BgAffineSet identidade");
  g.iwram[0x7FF8] = 0;
  g.r[0] = 1; g.r[1] = 1;
  CHECK(!bios_swi(&g, 4) && g.halted && g.io[0x208] == 1, "IntrWait sem a interrupção: para a CPU e pede para repetir a instrução");
  g.iwram[0x7FF8] = 1;
  CHECK(bios_swi(&g, 4) && g.iwram[0x7FF8] == 0 && !g.intrwait, "IntrWait: com a interrupção, volta e apaga a flag");
  g.halted = false; g.iwram[0x7FF8] = 0;
  CHECK(!bios_swi(&g, 5) && g.halted, "VBlankIntrWait espera o VBlank");
  g.iwram[0x7FF8] = 1;
  CHECK(bios_swi(&g, 5), "...e volta quando ele chega");
  g.halted = false; bios_swi(&g, 2);
  CHECK(g.halted, "Halt para a CPU");

  /* RegisterRamReset com o bit de vídeo: matrizes de BG2 e BG3 em identidade (PA = PD = 0x100), o resto zero */
  reset();
  memset(g.io + 0x20, 0x55, 0x20);
  g.r[0] = 0x80; bios_swi(&g, 1);
  {
    #define IO16(m, o) ((m).io[(o)] | (m).io[(o) + 1] << 8)
    CHECK(IO16(g, 0x20) == 0x100 && IO16(g, 0x26) == 0x100 && IO16(g, 0x30) == 0x100 && IO16(g, 0x36) == 0x100 &&
          IO16(g, 0x22) == 0 && IO16(g, 0x24) == 0 && IO16(g, 0x32) == 0 && IO16(g, 0x34) == 0, "RegisterRamReset: matrizes de BG2 e BG3 em identidade, o resto do vídeo zerado");
  }
  /* RegisterRamReset por bit e SoftReset, como no mGBA com o mesmo estado sujo (cpu/gba/rst_gba_*) */
  reset();
  bus_write16(&g, 0x04000000, 0x1F40);
  g.r[0] = 0x01; bios_swi(&g, 1);
  CHECK(R16(&g, 0) == 0x0080, "RegisterRamReset sempre deixa o vídeo em branco forçado (DISPCNT = 0x0080), mesmo sem o bit de registradores");
  reset();
  bus_write16(&g, 0x04000134, 0x4140); bus_write16(&g, 0x0400012A, 0x1234); bus_write16(&g, 0x04000120, 0x5678);
  g.r[0] = 0x20; bios_swi(&g, 1);
  CHECK(R16(&g, 0x134) == 0x8000 && g.io[0x128] == 0x04 && R16(&g, 0x120) == 0, "RegisterRamReset, bit da porta serial: RCNT = 0x8000 (uso geral), SIOCNT = 0x0004 (guardado; a leitura do bit SI é outro assunto), SIOMULTI0 zerado");
  reset();
  apu_write8(&g, 0x84, 0x80); apu_write8(&g, 0x90, 0x77); apu_write8(&g, 0x9F, 0x55);
  g.r[0] = 0x40; bios_swi(&g, 1);
  CHECK(apu_read8(&g, 0x90) == 0 && apu_read8(&g, 0x9F) == 0 && apu_read8(&g, 0x84) == 0, "RegisterRamReset, bit do som: a RAM de onda também é apagada e o som mestre desliga");
  reset();
  bus_write16(&g, 0x04000100, 0xFFF0); bus_write16(&g, 0x04000102, 0x0080); /* o temporizador 0 ligado */
  bus_write16(&g, 0x040000BA, 0x0001); bus_write16(&g, 0x04000200, 0x3FFF); bus_write16(&g, 0x04000208, 1); bus_write16(&g, 0x04000204, 0x4317);
  g.r[0] = 0x80; bios_swi(&g, 1);
  CHECK(R16(&g, 0x102) == 0 && !(g.io[0x103] & 0x80) && R16(&g, 0xBA) == 0, "RegisterRamReset, bit dos demais registradores: os temporizadores e os canais de DMA são zerados (desligados)");
  CHECK(R16(&g, 0x200) == 0 && R16(&g, 0x208) == 0 && g.io[0x204] == 0 && g.io[0x205] == 0, "...e também o IE, o IME e o WAITCNT");
  reset();
  g.iwram[0x7FFA] = 1; g.iwram[0x7E10] = 0x77;
  g.r[0] = 0; bios_swi(&g, 0);
  CHECK(g.pc == 0x02000000 && g.iwram[0x7FFA] == 0 && g.iwram[0x7E10] == 0, "SoftReset: o seletor em 0x03007FFA é lido antes de apagar os 0x200 bytes do fim da IWRAM: diferente de zero volta à EWRAM");
  reset();
  g.iwram[0x7FFA] = 0;
  bios_swi(&g, 0);
  CHECK(g.pc == 0x08000000, "SoftReset com o seletor zerado volta ao começo da ROM");
  puts("== vídeo");
  sio_load(&SA, "matriz");
  CHECK(IO16(SA, 0x20) == 0x100 && IO16(SA, 0x26) == 0x100 && IO16(SA, 0x30) == 0x100 && IO16(SA, 0x36) == 0x100 && IO16(SA, 0x22) == 0 && IO16(SA, 0x24) == 0,
        "ao carregar o jogo, as matrizes de BG2 e BG3 já estão em identidade (FireRed e LeafGreen dependem disso na conversa com o Oak)");
  reset();
  g.io[0] = 0x80;
  ppu_render_line(&g, 5);
  CHECK(px(0, 5) == 0xFFFFFFFF && px(239, 5) == 0xFFFFFFFF, "branco forçado");
  reset();
  g.io[0] = 0x03; g.io[1] = 0x04; /* modo 3, fundo 2 */
  g.io[0x21] = 0x01; g.io[0x27] = 0x01; /* matriz identidade (PA = PD = 0x100), como o BIOS deixa */
  g.ref_y[0] = 3 << 8;                  /* a linha 3 parte do ponto de referência já avançado três linhas */
  g.vram[(3 * 240 + 5) * 2] = 0x00; g.vram[(3 * 240 + 5) * 2 + 1] = 0x7C; /* azul máximo */
  ppu_render_line(&g, 3);
  CHECK(px(5, 3) == 0xFF0000FF && px(6, 3) == 0xFF000000, "modo 3: pixel de 15 bits");
  reset();
  g.io[0] = 0x03; g.io[1] = 0x04; /* modo 3 com a matriz do fundo 2: PA = 2 (cada pixel da tela pula dois da imagem) */
  g.io[0x20] = 0x00; g.io[0x21] = 0x02; g.io[0x26] = 0x00; g.io[0x27] = 0x01;
  g.vram[(0 * 240 + 4) * 2] = 0x1F; g.vram[(0 * 240 + 4) * 2 + 1] = 0x00; /* vermelho no pixel 4 */
  g.vram[(0 * 240 + 6) * 2] = 0x00; g.vram[(0 * 240 + 6) * 2 + 1] = 0x7C; /* azul no pixel 6 */
  ppu_render_line(&g, 0);
  CHECK(px(2, 0) == 0xFFFF0000 && px(3, 0) == 0xFF0000FF && px(200, 0) == 0xFF000000, "modo 3: o fundo 2 passa pela matriz (PA = 2 pula pixels) e o que cai fora da imagem é transparente");
  g.ref_x[0] = 4 << 8; g.ref_y[0] = 0;       /* ponto de referência: a imagem começa no pixel 4 */
  ppu_render_line(&g, 0);
  CHECK(px(0, 0) == 0xFFFF0000 && px(1, 0) == 0xFF0000FF, "modo 3: o ponto de referência desloca a imagem");
  g.io[0] = 0x04; g.vram[0xA000 + 6] = 5; g.pal[10] = 0x1F; g.pal[11] = 0x00; /* modo 4, página 1 */
  g.io[0] = 0x14; g.ref_x[0] = 0; g.ref_y[0] = 0; ppu_render_line(&g, 0);
  CHECK(px(3, 0) == 0xFFFF0000 && px(2, 0) == 0xFF000000, "modo 4: página 1 pela matriz (índice 0 é transparente)");
  /* fundo ligado ou desligado no meio do quadro (DISPCNT): aparece 3 linhas depois (2 no modo 4), some na hora, e ligar de novo logo depois de desligar vale já.
   * Todos os cenários foram medidos no mGBA (docs/analise-referencias-2026-10-18/gba/bgen.h, com o cache de linhas dele desligado). */
  { static const struct { const char *nome; uint16_t d0; int n; int linha[4]; uint16_t v[4]; const char *rows; } bgc[] = {
    {"modo 0, BG0 ligado o tempo todo", 0x0100, 0, {0, 0, 0, 0}, {0, 0, 0, 0}, "R0-159"},
    {"modo 0, liga o BG0 na linha 15", 0x0000, 1, {15, 0, 0, 0}, {0x0100, 0, 0, 0}, "B0-17 R18-159"},
    {"modo 0, liga o BG0 na linha 0", 0x0000, 1, {0, 0, 0, 0}, {0x0100, 0, 0, 0}, "R0-159"},
    {"modo 0, liga o BG0 no VBlank", 0x0000, 1, {170, 0, 0, 0}, {0x0100, 0, 0, 0}, "R0-159"},
    {"modo 0, desliga o BG0 na linha 15", 0x0100, 1, {15, 0, 0, 0}, {0x0000, 0, 0, 0}, "R0-14 B15-159"},
    {"modo 0, desliga na 15 e liga na 17", 0x0100, 2, {15, 17, 0, 0}, {0x0000, 0x0100, 0, 0}, "R0-14 B15-19 R20-159"},
    {"modo 0, desliga na 15 e liga na 30", 0x0100, 2, {15, 30, 0, 0}, {0x0000, 0x0100, 0, 0}, "R0-14 B15-32 R33-159"},
    {"modo 0, liga na 15, desliga na 16, liga na 17", 0x0000, 3, {15, 16, 17, 0}, {0x0100, 0x0000, 0x0100, 0}, "B0-19 R20-159"},
    {"modo 0, liga na 15 e desliga na 16", 0x0000, 2, {15, 16, 0, 0}, {0x0100, 0x0000, 0, 0}, "B0-159"},
    {"modo 0, liga na 15 e desliga na 18", 0x0000, 2, {15, 18, 0, 0}, {0x0100, 0x0000, 0, 0}, "B0-159"},
    {"modo 0, liga na 15, desliga na 19, liga na 40", 0x0000, 3, {15, 19, 40, 0}, {0x0100, 0x0000, 0x0100, 0}, "B0-17 R18-18 B19-42 R43-159"},
    {"modo 0, liga o BG0 na linha 100", 0x0000, 1, {100, 0, 0, 0}, {0x0100, 0, 0, 0}, "B0-102 R103-159"},
    {"modo 0, liga o BG0 na linha 158", 0x0000, 1, {158, 0, 0, 0}, {0x0100, 0, 0, 0}, "B0-159"},
    {"modo 0, liga o BG0 na linha 159", 0x0000, 1, {159, 0, 0, 0}, {0x0100, 0, 0, 0}, "B0-159"},
    {"modo 0, desliga na VBlank", 0x0100, 1, {170, 0, 0, 0}, {0x0000, 0, 0, 0}, "B0-159"},
    {"modo 0, liga o BG0 no HBlank da linha 15", 0x0000, 1, {1015, 0, 0, 0}, {0x0100, 0, 0, 0}, "B0-18 R19-159"},
    {"modo 0, desliga o BG0 no HBlank da linha 15", 0x0100, 1, {1015, 0, 0, 0}, {0x0000, 0, 0, 0}, "R0-15 B16-159"},
    {"modo 0, desliga na 15 e liga no HBlank da 16", 0x0100, 2, {15, 1016, 0, 0}, {0x0000, 0x0100, 0, 0}, "R0-14 B15-19 R20-159"},
    {"modo 0, desliga na 15 e liga na 16", 0x0100, 2, {15, 16, 0, 0}, {0x0000, 0x0100, 0, 0}, "R0-14 B15-15 R16-159"},
    {"modo 0, desliga na 15 e liga no HBlank da 15", 0x0100, 2, {15, 1015, 0, 0}, {0x0000, 0x0100, 0, 0}, "R0-14 B15-15 R16-159"},
    {"modo 0, liga o BG0 no HBlank da linha 0", 0x0000, 1, {1000, 0, 0, 0}, {0x0100, 0, 0, 0}, "B0-3 R4-159"},
    {"modo 4, BG2 ligado o tempo todo", 0x0414, 0, {0, 0, 0, 0}, {0, 0, 0, 0}, "R0-159"},
    {"modo 4, liga o BG2 na linha 15", 0x0014, 1, {15, 0, 0, 0}, {0x0414, 0, 0, 0}, "B0-16 R17-159"},
    {"modo 4, liga o BG2 no VBlank", 0x0014, 1, {170, 0, 0, 0}, {0x0414, 0, 0, 0}, "R0-159"},
    {"modo 4, desliga o BG2 na linha 15", 0x0414, 1, {15, 0, 0, 0}, {0x0014, 0, 0, 0}, "R0-14 B15-159"},
    {"modo 4, desliga na 15 e liga na 17", 0x0414, 2, {15, 17, 0, 0}, {0x0014, 0x0414, 0, 0}, "R0-14 B15-18 R19-159"},
    {"modo 4, liga na 15, desliga na 16, liga na 17", 0x0014, 3, {15, 16, 17, 0}, {0x0414, 0x0014, 0x0414, 0}, "B0-18 R19-159"},
    };
    char r[161];
    for (unsigned i = 0; i < sizeof bgc / sizeof *bgc; i++) {
      bg_scenario(bgc[i].d0, bgc[i].n, bgc[i].linha, bgc[i].v, r);
      CHECK(win_rows(r, bgc[i].rows), bgc[i].nome);
    }
    /* o ponto de referência do BG2 só anda nas linhas em que o fundo aparece: ligado na linha 15 do modo 4 aparece na 17 (143 linhas: 143 * 0x100), ligado no VBlank anda nas 160
     * e desligado na 15 anda nas 15 que ficaram */
    int l13[4] = {158}; uint16_t v13[4] = {0x0100};
    bg_scenario(0x0000, 1, l13, v13, r);
    CHECK(g.bg_wait[0] == 0 && (g.io[1] & 1), "fundo ligado nas últimas linhas: a espera acaba no fim do quadro e ele aparece inteiro no quadro seguinte");
    int l16[4] = {15}; uint16_t v16[4] = {0x0414};
    bg_scenario(0x0014, 1, l16, v16, r);
    CHECK(g.ref_y[0] == 143 * 0x100, "BG2 ligado na linha 15 (modo 4): o ponto de referência só anda depois que o fundo aparece");
    int l17[4] = {170}; bg_scenario(0x0014, 1, l17, v16, r);
    CHECK(g.ref_y[0] == 160 * 0x100, "BG2 ligado no VBlank: o ponto de referência anda nas 160 linhas");
    int l18[4] = {15}; uint16_t v18[4] = {0x0014}; bg_scenario(0x0414, 1, l18, v18, r);
    CHECK(g.ref_y[0] == 15 * 0x100, "BG2 desligado na linha 15: o ponto de referência pára de andar");
  }
  /* trinco da janela vertical (WINxV): liga em y == Y1 e desliga em y == Y2 a cada linha desenhada; uma troca no meio do quadro vale só quando a nova Y1 ou Y2 chega.
   * Todos os cenários foram medidos no mGBA (docs/analise-referencias-2026-10-18/gba/winv.h): linhas "I" dentro e "O" fora. */
  { char r[161];
    win_setup(0x0A14); win_frame(-1, 0, r);
    CHECK(win_rows(r, "O0-9 I10-19 O20-159"), "janela vertical (10,20) estável: dentro nas linhas 10 a 19");
    win_setup(0x0A14); win_frame(-1, 0, r); win_frame(15, 0x1E28, r);
    CHECK(win_rows(r, "O0-9 I10-39 O40-159"), "janela (10,20) trocada na linha 15 por (30,40): continua ligada até a linha 40 (a Y2 nova)");
    win_setup(0x0A14); win_frame(-1, 0, r); win_frame(15, 0x050C, r);
    CHECK(win_rows(r, "O0-9 I10-159"), "janela trocada na linha 15 por (5,12): as linhas 5 e 12 já passaram, então ela não desliga mais neste quadro");
    win_setup(0x0A14); win_frame(-1, 0, r); win_frame(50, 0x3C46, r);
    CHECK(win_rows(r, "O0-9 I10-19 O20-59 I60-69 O70-159"), "janela trocada na linha 50 por (60,70), com a antiga já desligada: só a nova vale");
    win_setup(0x0A14); win_frame(-1, 0, r); win_frame(15, 0x0000, r);
    CHECK(win_rows(r, "O0-9 I10-159"), "janela trocada na linha 15 por (0,0): fica ligada até o fim do quadro");
    win_setup(0x6432); win_frame(-1, 0, r);
    CHECK(win_rows(r, "O0-99 I100-159"), "Y1 > Y2 (100,50) no primeiro quadro: a janela só liga na linha 100");
    win_frame(-1, 0, r);
    CHECK(win_rows(r, "I0-49 O50-99 I100-159"), "Y1 > Y2 (100,50) no quadro seguinte: segue ligada pela virada do quadro até a linha 50");
    win_setup(0x8CC8); win_frame(-1, 0, r); win_frame(-1, 0, r);
    CHECK(win_rows(r, "O0-139 I140-159"), "Y2 além da tela (140,200): desliga no VBlank e o quadro seguinte começa fora");
    win_setup(0xAA14); win_frame(-1, 0, r); win_frame(-1, 0, r);
    CHECK(win_rows(r, "I0-19 O20-159"), "Y1 no VBlank (170,20): liga no VBlank e o quadro seguinte começa dentro até a linha 20");
    win_setup(0x1E1E); win_frame(-1, 0, r);
    CHECK(win_rows(r, "O0-159"), "Y1 = Y2 (30,30): liga e desliga na mesma linha, nunca fica dentro");
    /* o fim do quadro vem do relógio do motor (gba_advance chama ppu_frame_end quando o VCOUNT chega a 160) */
    win_setup(0x8CC8); for (int i = 0; i < 161; i++) gba_advance(&g, 1232);
    CHECK(!g.win_on[0], "pelo relógio: ao entrar no VBlank, a janela com Y2 além da tela (140,200) desliga");
    win_setup(0xAA14); for (int i = 0; i < 161; i++) gba_advance(&g, 1232);
    CHECK(g.win_on[0], "pelo relógio: ao entrar no VBlank, a janela com Y1 no VBlank (170,20) liga para o quadro seguinte");
  }
  /* escrever em BG2X recarrega só o contador X e escrever em BG2Y só o Y: o outro guarda o que as linhas já desenhadas somaram (PB e PD). Medido no mGBA com um programa
   * que reescreve BG2X em toda linha: o sy do fundo continua somando PD a cada linha (antes, a escrita em X devolvia o Y ao valor do registrador) */
  for (int bg = 2; bg <= 3; bg++) {
    uint32_t m = bg == 2 ? 0x04000020 : 0x04000030, rx = m + 8, ry = m + 12;
    int i = bg - 2;
    reset();
    g.io[0] = bg == 2 ? 0x01 : 0x02; g.io[1] = bg == 2 ? 0x04 : 0x08; /* modo 1 com o fundo 2, ou modo 2 com o fundo 3 */
    bus_write16(&g, m + 2, 0x20); bus_write16(&g, m + 6, 0x113);       /* PB e PD */
    bus_write32(&g, rx, 0x2000); bus_write32(&g, ry, 0x1000);
    ppu_render_line(&g, 0);
    CHECK(g.ref_x[i] == 0x2020 && g.ref_y[i] == 0x1113, bg == 2 ? "BG2: cada linha desenhada soma PB e PD ao ponto de referência" : "BG3: cada linha desenhada soma PB e PD ao ponto de referência");
    bus_write32(&g, rx, 0x3000);
    CHECK(g.ref_x[i] == 0x3000 && g.ref_y[i] == 0x1113, bg == 2 ? "BG2: escrever em BG2X recarrega o X e deixa o Y acumulado" : "BG3: escrever em BG3X recarrega o X e deixa o Y acumulado");
    ppu_render_line(&g, 1);
    bus_write32(&g, ry, 0x5000);
    CHECK(g.ref_y[i] == 0x5000 && g.ref_x[i] == 0x3020, bg == 2 ? "BG2: escrever em BG2Y recarrega o Y e deixa o X acumulado" : "BG3: escrever em BG3Y recarrega o Y e deixa o X acumulado");
    bus_write16(&g, rx, 0x4000);
    CHECK(g.ref_x[i] == 0x4000 && g.ref_y[i] == 0x5000, bg == 2 ? "BG2: escrita de meia palavra em BG2X só mexe no X" : "BG3: escrita de meia palavra em BG3X só mexe no X");
  }
  /* pular o desenho (turbo): a imagem de um quadro que ninguém vai ver não é composta, mas o que o desenho deixa de estado (trinco da janela, ponto de referência dos fundos afins,
   * espera dos fundos) tem de ser o mesmo, e o quadro desenhado depois tem de sair igual. Cena: modo 1 com o BG2 afim e a janela 0, o BG2 desligado e ligado no meio do quadro */
  {
    static uint32_t fb_quadro[SCREEN_W * SCREEN_H];
    int32_t est[2][16];
    int sujo[2] = {0, 0};
    for (int pulando = 0; pulando < 2; pulando++) {
      reset();
      g.pal[0] = 0x00; g.pal[2] = 0x1F; g.pal[3] = 0x00;
      memset(g.vram, 0x11, 0x4000);
      bus_write16(&g, 0x04000000, 0x2401);                                                  /* modo 1, BG2, janela 0 */
      bus_write16(&g, 0x0400000C, 0x0000);
      bus_write16(&g, 0x04000022, 0x20); bus_write16(&g, 0x04000026, 0x113);               /* PB e PD */
      bus_write32(&g, 0x04000028, 0x2000); bus_write32(&g, 0x0400002C, 0x1000);
      bus_write16(&g, 0x04000040, 0x1060); bus_write16(&g, 0x04000044, 0x0A64);            /* janela 0: colunas 16 a 96, linhas 10 a 100 */
      bus_write16(&g, 0x04000048, 0x3F); bus_write16(&g, 0x0400004A, 0x3B);
      for (int f = 0; f < 3; f++) {
        g.skip_draw = pulando && f < 2;
        for (int y = 0; y < 160; y++) {
          g.vcount = y; g.flags_hblank = false;                                            /* a espera do fundo ligado no meio do quadro depende da linha da escrita */
          if (f == 0 && y == 50) bus_write16(&g, 0x04000000, 0x2001);                      /* BG2 desligado na linha 50 */
          if (f == 0 && y == 60) bus_write16(&g, 0x04000000, 0x2401);                      /* e ligado de novo na 60: volta com atraso */
          if (f == 1 && y == 30) bus_write16(&g, 0x04000044, 0x1E50);                      /* troca a janela no meio do quadro */
          ppu_render_line(&g, y);
        }
        ppu_frame_end(&g);
        if (f == 0 && pulando) { for (int i = 0; i < SCREEN_W * SCREEN_H; i++) sujo[1] += g.fb[i] != 0; }
        if (f == 0 && !pulando) { for (int i = 0; i < SCREEN_W * SCREEN_H; i++) sujo[0] += g.fb[i] != 0; }
        if (f == 1) {
          int k = 0;
          est[pulando][k++] = g.ref_x[0]; est[pulando][k++] = g.ref_y[0]; est[pulando][k++] = g.ref_x[1]; est[pulando][k++] = g.ref_y[1];
          est[pulando][k++] = g.win_on[0]; est[pulando][k++] = g.win_on[1];
          for (int b = 0; b < 4; b++) { est[pulando][k++] = g.bg_wait[b]; est[pulando][k++] = g.bg_reen[b]; }
        }
        if (f == 2 && pulando == 0) memcpy(fb_quadro, g.fb, sizeof fb_quadro);
      }
      if (pulando) CHECK(memcmp(fb_quadro, g.fb, sizeof fb_quadro) == 0, "pular o desenho: o quadro desenhado depois de dois pulados sai igual ao de quem desenhou todos");
    }
    CHECK(sujo[0] > 0 && sujo[1] == 0, "pular o desenho: o quadro pulado não é composto (a imagem fica como estava)");
    CHECK(memcmp(est[0], est[1], sizeof est[0]) == 0, "pular o desenho: ponto de referência, trinco da janela e espera dos fundos ficam como se o quadro tivesse sido desenhado");
    CHECK(est[0][1] != 0 && est[0][2] == 0, "...e a cena de fato move o ponto de referência do BG2 (o teste não é vazio)");
  }
  /* os fundos só leem dado de tile nos 64 KB de baixo da VRAM; o mapa, porém, lê a VRAM inteira */
  reset();
  g.io[1] = 0x01; g.io[8] = 0x0C;          /* modo 0, fundo 0, tiles em 0xC000 */
  g.pal[2] = 0x1F; g.pal[3] = 0x00;        /* cor 1 = vermelho */
  g.vram[0] = 0xFF; g.vram[1] = 0x03;      /* mapa (0,0) = tile 0x3FF: 0xC000 + 0x3FF * 32 = 0x13FE0, na VRAM de sprites */
  g.vram[0x13FE0] = 0x11;
  ppu_render_line(&g, 0);
  CHECK(px(0, 0) == 0xFF000000, "tile de fundo em 0x10000 ou mais (VRAM de sprites): lê zero, fica transparente");
  g.io[9] = 0x5F; g.io[0x10] = 0; g.io[0x11] = 1; /* mapa no bloco 31 com 512 de largura, rolado 256: o 2º bloco do mapa começa em 0x10000 */
  g.io[8] = 0x00;
  g.vram[0] = 0; g.vram[1] = 0; g.vram[32] = 0x11; g.vram[0x10000] = 0x01; /* mapa (32,0) = tile 1, nos 64 KB de cima */
  ppu_render_line(&g, 0);
  CHECK(px(0, 0) == 0xFFFF0000, "o mapa de um fundo que passa de 0x10000 lê a VRAM de sprites");
  reset();
  g.io[1] = 0x01; /* modo 0, fundo 0 */
  g.vram[32] = 0x01;                       /* tile 1, linha 0: pixel 0 usa a cor 1 */
  g.vram[0] = 0x01;                        /* mapa: posição (0,0) = tile 1 */
  g.pal[2] = 0x1F; g.pal[3] = 0x00;        /* cor 1 = vermelho */
  ppu_render_line(&g, 0);
  CHECK(px(0, 0) == 0xFFFF0000 && px(1, 0) == 0xFF000000, "modo 0: um tile de 16 cores, com a cor 0 transparente");
  g.vram[1] = 0x04;                        /* inverter na horizontal */
  ppu_render_line(&g, 0);
  CHECK(px(7, 0) == 0xFFFF0000 && px(0, 0) == 0xFF000000, "inversão horizontal do tile");
  g.vram[1] = 0x00;
  g.io[0x10] = 255;                        /* rolagem horizontal de 255: o fundo tem 256 de largura e dá a volta */
  ppu_render_line(&g, 0);
  CHECK(px(1, 0) == 0xFFFF0000 && px(0, 0) == 0xFF000000 && px(2, 0) == 0xFF000000, "rolagem do fundo (com a volta pela borda)");
  g.io[0x10] = 0;
  /* mistura (alpha) entre o fundo 0 (primeiro alvo) e a cor de fundo (segundo alvo) */
  g.pal[0] = 0x00; g.pal[1] = 0x7C;        /* cor de fundo azul */
  g.io[0x50] = 0x41; g.io[0x51] = 0x20;    /* efeito alpha, 1º alvo = fundo 0, 2º alvo = cor de fundo */
  g.io[0x52] = 8; g.io[0x53] = 8;          /* coeficientes 8/16 e 8/16 */
  ppu_render_line(&g, 0);
  CHECK(px(0, 0) == 0xFF7B007B, "alpha: 50% vermelho + 50% azul");
  CHECK(px(1, 0) == 0xFF0000FF, "alpha só mistura onde o 1º alvo é a camada de cima");
  g.io[0x50] = 0xC1; g.io[0x51] = 0x00; g.io[0x54] = 16; /* escurecer ao máximo */
  ppu_render_line(&g, 0);
  CHECK(px(0, 0) == 0xFF000000, "escurecer a 100% = preto");
  g.io[0x50] = 0x81; g.io[0x54] = 16;      /* clarear ao máximo */
  ppu_render_line(&g, 0);
  CHECK(px(0, 0) == 0xFFFFFFFF, "clarear a 100% = branco");
  g.io[0x50] = 0; g.io[0x51] = 0;
  /* janela 0: dentro, o fundo 0 não aparece; fora, aparece */
  g.vram[32 + 3] = 0x10;                   /* pixel 7 da linha 0 também colorido */
  g.io[1] = 0x21;                          /* fundo 0 + janela 0 */
  g.io[0x40] = 4; g.io[0x41] = 0;          /* janela 0: x de 0 a 4 */
  g.io[0x44] = 160; g.io[0x45] = 0;        /* y de 0 a 160 */
  g.io[0x48] = 0x00; g.io[0x4A] = 0x01;    /* dentro: nada; fora: fundo 0 */
  ppu_render_line(&g, 0);
  CHECK(px(0, 0) == 0xFF0000FF && px(7, 0) == 0xFFFF0000, "janela: o fundo some dentro dela e aparece fora");
  g.io[1] = 0x01;
  /* sprite 8x8 em (20,10) */
  reset();
  g.io[0] = 0x40; g.io[1] = 0x10;          /* modo 0, sprites, mapeamento 1D */
  g.oam[0] = 10; g.oam[1] = 0; g.oam[2] = 20; g.oam[3] = 0; g.oam[4] = 0; g.oam[5] = 0;
  for (int i = 1; i < 128; i++) g.oam[i * 8 + 1] = 0x02; /* os outros: desligados */
  g.vram[0x10000] = 0x01;
  g.pal[0x200 + 2] = 0xE0; g.pal[0x200 + 3] = 0x03; /* cor 1 de sprite = verde */
  ppu_render_line(&g, 10);
  CHECK(px(20, 10) == 0xFF00FF00 && px(21, 10) == 0xFF000000, "sprite 8x8 com o primeiro pixel opaco");
  ppu_render_line(&g, 9);
  CHECK(px(20, 9) == 0xFF000000, "o sprite não aparece acima da sua linha");
  g.oam[2] = 0xFE; g.oam[3] = 0x01;       /* x = 510: -2 */
  g.vram[0x10000 + 1] = 0x01;              /* pixels 2 e 3 coloridos */
  ppu_render_line(&g, 10);
  CHECK(px(0, 10) == 0xFF00FF00 && px(1, 10) == 0xFF000000, "sprite parcialmente fora da tela pela esquerda");
  { /* regras de sprite que os jogos exercitam menos: tudo isto bate com o mGBA no teste diferencial */
#define OFF_ALL(from) for (int i = (from); i < 128; i++) g.oam[i * 8 + 1] = 0x02
#define GREEN(x, y) (px((x), (y)) == 0xFF00FF00)
    reset();
    g.io[0] = 0x00; g.io[1] = 0x10;          /* modo 0, sprites, mapeamento 2D */
    OFF_ALL(1);
    g.pal[0x200 + 2] = 0xE0; g.pal[0x200 + 3] = 0x03;
    g.oam[0] = 10; g.oam[1] = 0x40; g.oam[2] = 20; g.oam[4] = 31; /* 16x8, tile 31 */
    g.vram[0x10000] = 0x01;                  /* tile 0: a coluna 31 + 1 dá a volta para a coluna 0 da MESMA linha de tiles */
    ppu_render_line(&g, 10);
    CHECK(GREEN(28, 10) && !GREEN(20, 10), "mapeamento 2D: a coluna do tile dá a volta dentro das 32 colunas");
    reset();
    g.io[0] = 0x00; g.io[1] = 0x10; OFF_ALL(1);
    g.pal[0x200 + 2] = 0xE0; g.pal[0x200 + 3] = 0x03;
    g.oam[0] = 10; g.oam[1] = 0x20; g.oam[2] = 20; g.oam[4] = 3; /* 256 cores, tile 3 */
    g.vram[0x10000 + 2 * 32] = 0x01;
    ppu_render_line(&g, 10);
    CHECK(GREEN(20, 10), "256 cores em 2D: o bit 0 do número do tile é ignorado (o tile 3 lê o 2)");
    for (int hblank_free = 0; hblank_free < 2; hblank_free++) { /* orçamento de ciclos: 1210 (954 com o bit 5) */
      reset();
      g.io[0] = 0x40 | (hblank_free ? 0x20 : 0); g.io[1] = 0x10; OFF_ALL(6);
      g.pal[0x200 + 2] = 0xE0; g.pal[0x200 + 3] = 0x03;
      g.vram[0x10000 + 36 * 32] = 0x01;      /* o centro (32,32) do sprite afim de 64x64 */
      g.vram[0x10000 + 32] = 0x01;
      for (int i = 0; i < 5; i++) { /* cinco afins duplos de 64x64, 264 ciclos cada; matriz zerada: o sprite inteiro mostra o texel central */
        g.oam[i * 8] = 0; g.oam[i * 8 + 1] = 0x03; g.oam[i * 8 + 2] = i < 4 ? 0 : 100; g.oam[i * 8 + 3] = 0xC0;
      }
      g.oam[5 * 8] = 64; g.oam[5 * 8 + 1] = 0; g.oam[5 * 8 + 2] = 232; g.oam[5 * 8 + 4] = 1; /* 8x8 depois deles */
      ppu_render_line(&g, 64);
      CHECK(GREEN(60, 64), "o orçamento de ciclos cobre os primeiros sprites afins");
      CHECK(GREEN(180, 64) == !hblank_free, hblank_free ? "com o bit 5 (954 ciclos), o 5º sprite afim já não cabe" : "sem o bit 5 (1210 ciclos), o 5º sprite afim cabe");
      CHECK(!GREEN(232, 64), "esgotado o orçamento, o resto da OAM não é desenhado");
    }
    reset();
    g.io[0] = 0x03; g.io[1] = 0x10; OFF_ALL(1); /* modo 3, sem fundo 2: só sprites */
    g.pal[0x200 + 2] = 0xE0; g.pal[0x200 + 3] = 0x03;
    g.oam[0] = 10; g.oam[2] = 20; g.oam[4] = 5;
    g.vram[0x10000 + 5 * 32] = 0x01; g.vram[0x14000] = 0x01;
    ppu_render_line(&g, 10);
    CHECK(!GREEN(20, 10), "modo bitmap: sprite com tile abaixo de 512 não aparece");
    g.oam[4] = 0x00; g.oam[5] = 0x02;        /* tile 512 */
    ppu_render_line(&g, 10);
    CHECK(GREEN(20, 10), "modo bitmap: o tile 512 lê a VRAM de sprites a partir de 0x10000 + 512 * 32");
    reset();
    g.io[0] = 0x40; g.io[1] = 0x11; OFF_ALL(2); /* fundo 0 e sprites */
    g.vram[32] = 0x01; g.vram[0] = 0x01; g.pal[2] = 0x1F; g.pal[3] = 0x00; /* fundo 0: pixel (0,0) vermelho, prioridade 0 */
    g.pal[0x200 + 2] = 0xE0; g.pal[0x200 + 3] = 0x03;
    g.oam[0] = 0; g.oam[4] = 2; g.oam[5] = 0x04; g.vram[0x10000 + 2 * 32] = 0x01;  /* sprite 0: verde, prioridade 1 */
    g.oam[8] = 0; g.oam[12] = 3;             /* sprite 1: transparente neste pixel, prioridade 0 */
    ppu_render_line(&g, 0);
    CHECK(GREEN(0, 0), "pixel transparente de sprite de prioridade maior rebaixa o número de prioridade do que já estava ali");
    reset();
    g.io[0] = 0x40; g.io[1] = 0x10; OFF_ALL(1);
    g.pal[0x200 + 2] = 0xE0; g.pal[0x200 + 3] = 0x03;
    g.oam[0] = 10; g.oam[1] = 0x10; g.oam[2] = 20; g.vram[0x10000] = 0x01; /* mosaico ligado no sprite */
    g.io[0x4D] = 0x01;                       /* mosaico de sprite: 2 pixels na horizontal */
    ppu_render_line(&g, 10);
    CHECK(GREEN(20, 10) && GREEN(21, 10) && !GREEN(22, 10), "mosaico de sprite: o bloco de 2 pixels repete o primeiro");
    reset();
    g.pal[0] = 0x00; g.pal[1] = 0x7C;        /* só a cor de fundo (azul), alpha com ela mesma nos dois alvos */
    g.io[0x50] = 0x60; g.io[0x51] = 0x20; g.io[0x52] = 16; g.io[0x53] = 16;
    ppu_render_line(&g, 0);
    CHECK(px(0, 0) == 0xFF0000FF, "alpha: a cor de fundo no topo não tem camada abaixo e não se mistura consigo mesma");
#undef OFF_ALL
#undef GREEN
  }


  puts("== relógio do cartucho (RTC)");
  reset();
  g.has_rtc = true; rtc_reset(&g); g.clock = (ClockCfg){true, 0}; g.clock_now = 1709211909; /* 2024-02-29 13:05:09, uma quinta-feira */
  CHECK(gpio_r(0xC4) == 0xC5C4, "com o GPIO desabilitado, o endereço lê a ROM de verdade");
  gpio_w(0xC8, 1);
  CHECK(gpio_r(0xC8) == 1, "habilitar a leitura do GPIO");
  gpio_w(0xC6, 7);
  CHECK(gpio_r(0xC6) == 7, "registrador de direção");
  CHECK(rtc_status() == 0x40, "status: modo de 24 horas, sem falha de energia");
  rtc_begin(); rtc_cmd(0x65); rtc_to_read();
  uint8_t dt[7]; for (int i = 0; i < 7; i++) dt[i] = rtc_rdata();
  rtc_end();
  CHECK(dt[0] == 0x24 && dt[1] == 0x02 && dt[2] == 0x29 && dt[3] == 0x04, "data e hora: ano 24, mês 02, dia 29, quinta-feira (4), em BCD");
  CHECK(dt[4] == 0x13 && dt[5] == 0x05 && dt[6] == 0x09, "...e 13:05:09");
  rtc_begin(); rtc_cmd(0x67); rtc_to_read();
  uint8_t tm3[3]; for (int i = 0; i < 3; i++) tm3[i] = rtc_rdata();
  rtc_end();
  CHECK(tm3[0] == 0x13 && tm3[1] == 0x05 && tm3[2] == 0x09, "comando só de hora: 13:05:09");
  g.clock_now += 3600 * 10 + 59 * 60 + 51;                /* + 10h59m51s = 00:05:00 do dia seguinte */
  rtc_begin(); rtc_cmd(0x65); rtc_to_read();
  for (int i = 0; i < 7; i++) dt[i] = rtc_rdata();
  rtc_end();
  CHECK(dt[2] == 0x01 && dt[1] == 0x03 && dt[3] == 0x05 && dt[4] == 0x00 && dt[5] == 0x05 && dt[6] == 0x00, "a hora anda: virou o dia, o mês (ano bissexto) e a semana");
  rtc_begin(); rtc_cmd(0x62); rtc_wdata(0x6A); rtc_end();
  CHECK(rtc_status() == 0x6A, "escrever o status e ler de volta");
  rtc_begin(); rtc_cmd(0x62); rtc_wdata(0xFF); rtc_end();
  CHECK(rtc_status() == 0x6A, "só os bits de configuração do status são gravados (o de falha de energia não)");
  rtc_begin(); rtc_cmd(0x60); rtc_end();
  CHECK(rtc_status() == 0x40, "o reset volta o status ao padrão");
  rtc_begin(); rtc_cmd(0x65); rtc_to_read();
  uint8_t first = rtc_rdata(); (void)rtc_rdata();
  rtc_end();
  rtc_begin(); rtc_cmd(0x65); rtc_to_read();
  CHECK(rtc_rdata() == first, "baixar CS no meio da leitura aborta; a próxima transferência recomeça do primeiro byte");
  rtc_end();
  rtc_begin(); rtc_cmd(0x15); rtc_to_read();
  CHECK(rtc_rdata() == 0, "comando inválido (nibble alto diferente de 6) é ignorado");
  rtc_end();
  CHECK(rtc_status() == 0x40, "...e o chip continua respondendo normalmente depois");
  {
    g.clock = (ClockCfg){true, 5 * 3600}; g.clock_now = 1709211909; /* horário específico: 5 h à frente de 13:05:09 */
    rtc_begin(); rtc_cmd(0x65); rtc_to_read();
    for (int i = 0; i < 7; i++) dt[i] = rtc_rdata();
    rtc_end();
    CHECK(dt[2] == 0x29 && dt[4] == 0x18 && dt[5] == 0x05 && dt[6] == 0x09, "horário específico: o jogo lê o tempo real mais o deslocamento (18:05:09)");
    g.clock = (ClockCfg){true, 12 * 3600};
    rtc_begin(); rtc_cmd(0x65); rtc_to_read();
    for (int i = 0; i < 7; i++) dt[i] = rtc_rdata();
    rtc_end();
    CHECK(dt[2] == 0x01 && dt[1] == 0x03 && dt[4] == 0x01 && dt[3] == 0x05, "+12 h passa da meia-noite: 1º de março de 2024, uma sexta-feira, 01:05");
    g.clock = (ClockCfg){true, -13 * 3600 - 5 * 60 - 9}; /* 00:00:00 */
    rtc_begin(); rtc_cmd(0x67); rtc_to_read();
    for (int i = 0; i < 3; i++) tm3[i] = rtc_rdata();
    rtc_end();
    CHECK(tm3[0] == 0 && tm3[1] == 0 && tm3[2] == 0, "deslocamento negativo: meia-noite em ponto");
    setenv("TZ", "UTC+3", 1); tzset();
    g.clock = (ClockCfg){false, 0}; /* relógio do PC: hora local (UTC-3) */
    rtc_begin(); rtc_cmd(0x65); rtc_to_read();
    for (int i = 0; i < 7; i++) dt[i] = rtc_rdata();
    rtc_end();
    unsetenv("TZ"); tzset();
    CHECK(dt[4] == 0x10 && dt[5] == 0x05 && dt[6] == 0x09, "relógio do PC: a hora local do computador (13:05:09 UTC vira 10:05:09 em UTC-3)");
  }
  puts("== relógio: alinhamento com o jogo (deslocamento do save)");
  {
#define RDATE(buf) do { rtc_begin(); rtc_cmd(0x65); rtc_to_read(); for (int _i = 0; _i < 7; _i++) (buf)[_i] = rtc_rdata(); rtc_end(); } while (0)
#define P16(o, v) do { rom[(o)] = (v) & 0xFF; rom[(o) + 1] = (v) >> 8; } while (0)
#define P32(o, v) do { P16(o, (v) & 0xFFFF); P16((o) + 2, (uint32_t)(v) >> 16); } while (0)
    /* RtcCalcLocalTime de Ruby e Sapphire: push {r4,lr}; ldr r4,=sRtc; mov r0,r4; bl; ldr r1,=gLocalTime; ldr r2,=offset; mov r0,r4; bl; pop... */
    reset();
    g.has_rtc = true; rtc_reset(&g); g.clock = (ClockCfg){true, 0}; g.clock_now = 1709211909; /* 2024-02-29 13:05:09 */
    gpio_w(0xC8, 1);
    uint8_t dt[7];
    rtc_scan_game(&g);
    CHECK(!rtc_can_align(&g), "sem a função RtcCalcLocalTime na ROM, não há como alinhar");
    static const uint16_t rs[] = {0xB510, 0x4C06, 0x1C20, 0xF7FF, 0xFE79, 0x4905, 0x4A05, 0x1C20, 0xF7FF, 0xFFB4, 0xBC10, 0xBC01, 0x4700, 0x0000};
    for (size_t i = 0; i < sizeof rs / sizeof *rs; i++) P16(0x100 + 2 * i, rs[i]);
    P32(0x11C, 0x03000460); P32(0x120, 0x03004038); P32(0x124, 0x02024F3C);
    rtc_scan_game(&g);
    CHECK(rtc_can_align(&g) && g.rtc_off_kind == 1 && g.rtc_off_addr == 0x02024F3C, "Ruby/Sapphire: acha o deslocamento do relógio lendo o código do jogo");
    RDATE(dt);
    CHECK(dt[0] == 0x24 && dt[2] == 0x29 && dt[4] == 0x13 && dt[5] == 0x05 && dt[6] == 0x09, "deslocamento zero (jogo novo): o chip mostra o horário do console");
    uint8_t *off = g.ewram + 0x24F3C;
    off[0] = 0x3B; off[1] = 0x26; off[2] = 13; off[3] = 26; off[4] = 28; /* 9787 dias, 13:26:28, como no save do Ruby que o usuário tinha */
    RDATE(dt);
    CHECK(dt[0] == 0x50 && dt[1] == 0x12 && dt[2] == 0x17 && dt[3] == 0x06 && dt[4] == 0x02 && dt[5] == 0x31 && dt[6] == 0x37,
          "com o deslocamento do save, o chip mostra console + deslocamento (2050-12-17 02:31:37), e o jogo (chip - deslocamento) mostra o console");
    off[0] = 0xFB; off[1] = 0xFF; off[2] = 0xFD; off[3] = 0xFF; off[4] = 0xFF; /* -5 dias, -3 h, -1 min, -1 s: campos negativos */
    RDATE(dt);
    CHECK(dt[0] == 0x24 && dt[1] == 0x02 && dt[2] == 0x24 && dt[4] == 0x10 && dt[5] == 0x04 && dt[6] == 0x08, "deslocamento negativo (campos com sinal): 2024-02-24 10:04:08");
    off[0] = 0xFF; off[1] = 0x7F; /* 32767 dias: passaria de 2099 */
    RDATE(dt);
    CHECK(dt[0] == 0x24 && dt[4] == 0x13 && dt[5] == 0x05, "se console + deslocamento sairia da faixa do chip (2000-2099), mostra só o console");
    /* RtcCalcLocalTime do Emerald: o deslocamento fica em *gSaveBlock2Ptr + 0x98 */
    reset();
    g.has_rtc = true; rtc_reset(&g); g.clock = (ClockCfg){true, 0}; g.clock_now = 1709211909;
    gpio_w(0xC8, 1);
    static const uint16_t em[] = {0xB510, 0x4C07, 0x1C20, 0xF7FF, 0xFE7B, 0x4906, 0x4806, 0x6802, 0x3298, 0x1C20, 0xF7FF, 0xFFB2, 0xBC10, 0xBC01, 0x4700, 0x0000};
    for (size_t i = 0; i < sizeof em / sizeof *em; i++) P16(0x200 + 2 * i, em[i]);
    P32(0x220, 0x03000DC0); P32(0x224, 0x03005CF8); P32(0x228, 0x03005D90);
    rtc_scan_game(&g);
    CHECK(g.rtc_off_kind == 2 && g.rtc_off_addr == 0x03005D90, "Emerald: acha o ponteiro do SaveBlock2 lendo o código do jogo");
    RDATE(dt);
    CHECK(dt[0] == 0x24 && dt[4] == 0x13, "o SaveBlock2 ainda não existe (ponteiro nulo): só o horário do console");
    g.iwram[0x5D90] = 0x00; g.iwram[0x5D91] = 0x40; g.iwram[0x5D92] = 0x02; g.iwram[0x5D93] = 0x02; /* ponteiro = 0x02024000 */
    uint8_t *eo = g.ewram + 0x24098;
    eo[0] = 1; eo[1] = 0; eo[2] = 2; eo[3] = 0; eo[4] = 0; /* 1 dia e 2 h */
    RDATE(dt);
    CHECK(dt[2] == 0x01 && dt[1] == 0x03 && dt[4] == 0x15 && dt[5] == 0x05, "com o ponteiro válido, soma o deslocamento (+1 dia, +2 h: 1º de março, 15:05)");
    g.iwram[0x5D90] = 0x66; g.iwram[0x5D91] = 0xFF; g.iwram[0x5D92] = 0xFF; g.iwram[0x5D93] = 0xFF; /* ponteiro 0xFFFFFF66: mais 0x98 dá a volta e cairia em 0xFFFFFFFE */
    RDATE(dt);
    CHECK(dt[2] == 0x29 && dt[4] == 0x13, "um ponteiro que dá a volta ao somar 0x98 é recusado: só o horário do console, sem ler fora da memória");
    g.iwram[0x5D90] = 0x00; g.iwram[0x5D91] = 0x00; g.iwram[0x5D92] = 0x04; g.iwram[0x5D93] = 0x02; /* ponteiro 0x02040000: o deslocamento ficaria fora da EWRAM */
    RDATE(dt);
    CHECK(dt[2] == 0x29 && dt[4] == 0x13, "um ponteiro para depois do fim da EWRAM também é recusado");
    reset();
    g.has_rtc = false;
    rtc_scan_game(&g);
    CHECK(!rtc_can_align(&g), "sem relógio no cartucho (FireRed, LeafGreen) não há o que alinhar");
#undef RDATE
#undef P16
#undef P32
  }
  reset(); g.has_rtc = false;
  gpio_w(0xC8, 1); gpio_w(0xC4, 5);
  CHECK(gpio_r(0xC4) == 0xC5C4 && gpio_r(0xC8) == 0xC9C8, "sem relógio no cartucho (FireRed, LeafGreen) o endereço continua sendo ROM");
  {
    static uint8_t blob[64];
    memset(blob, 0, sizeof blob); memcpy(blob + 8, "SIIRTC_V001", 11);
    CHECK(save_detect(blob, sizeof blob) == SAVE_NONE, "a assinatura do relógio não é confundida com a de save");
  }

  puts("== áudio");
  reset();
  g.io[0x84] = 0x80;
  apu_write8(&g, 0x84, 0x80);
  apu_write8(&g, 0x82, 0x04); apu_write8(&g, 0x83, 0x03); /* canal A: 100%, esquerda e direita, temporizador 0 */
  for (int i = 0; i < 2; i++) bus_write32(&g, 0x040000A0, 0x00004040); /* 4 amostras (0x40, 0x40, 0, 0) x2 */
  CHECK(g.apu.fifo_cnt[0] == 8, "palavras escritas no FIFO A entram na fila");
  apu_timer_overflow(&g, 0);
  CHECK(g.apu.held[0] == 0x40 && g.apu.fifo_cnt[0] == 7, "o estouro do temporizador retira uma amostra");
  apu_timer_overflow(&g, 1);
  CHECK(g.apu.fifo_cnt[0] == 7, "o temporizador errado não retira");
  apu_write8(&g, 0x83, 0x0B); /* bit 3 = zerar o FIFO A */
  CHECK(g.apu.fifo_cnt[0] == 0, "zerar o FIFO");
  g.apu.held[0] = 64;
  apu_step(&g, 100000);
  CHECK(abs(g.apu.nbuf - 263) <= 1, "uma amostra a cada 380,4 ciclos (100000 ciclos = 263 amostras)");
  /* a mistura é em unidades de 9 bits, como o mGBA: o byte do FIFO entra x 4 (volume cheio) e cada unidade vale 48 no 16 bits */
  /* o degrau sai espalhado por 64 amostras, centrado na 31ª, e daí o passa-alta come 0,4% por amostra: na 71ª sobram 85% */
  const double left = pow(0.996, 40);
  CHECK(abs(g.apu.buf[142] - (int)(12288 * left)) < 60 && g.apu.buf[142] == g.apu.buf[143], "amostra digital a 100% de volume: 64 x 4 unidades x 48 = 12288");
  reset();
  apu_reset(&g);
  apu_write8(&g, 0x84, 0x80);
  apu_write8(&g, 0x82, 0x0C); apu_write8(&g, 0x83, 0x33);        /* A e B a 100%, nos dois lados */
  g.apu.held[0] = g.apu.held[1] = 127;
  apu_step(&g, 40000);
  CHECK(abs(g.apu.buf[142] - (int)(24528 * left)) < 120, "dois canais de PCM cheios somam 1016 unidades e saem presos nas 511 do 9 bits (x 48 = 24528)");
  reset();
  apu_reset(&g);
  apu_write8(&g, 0x84, 0x80);
  apu_write8(&g, 0x80, 0x77); apu_write8(&g, 0x81, 0x22);        /* volume mestre 7/7, canal 2 nos dois lados */
  apu_write8(&g, 0x82, 0x02);                                      /* PSG a 100% */
  apu_write8(&g, 0x68, 0x80); apu_write8(&g, 0x69, 0xF0);          /* quadrada de 50%, volume 15 sem envelope */
  apu_write8(&g, 0x6C, 0xD6); apu_write8(&g, 0x6D, 0x86);          /* 1750 (440 Hz) e dispara */
  apu_step(&g, 1000000);                                           /* o nível contínuo do começo some */
  g.apu.nbuf = 0;
  apu_step(&g, 1000000);
  double amp, hiss = tone_residue(g.apu.buf, g.apu.nbuf, 44100, 131072.0 / (2048 - 1750), &amp); /* o tom de uma quadrada tem 2/pi do degrau dela */
  CHECK(fabs(amp / (11520 * 0.6366 * 0.998) - 1) < 0.01, "canal de onda no volume 15, mestre 7/7, PSG 100%: 15 x 8 x 8 >> 2 = 240 unidades x 48 = 11520 de degrau");
  if (getenv("TOM")) printf("GBA quadrada %.1f\n", hiss);
  CHECK(hiss < -55, "a quadrada sai limpa: fora do tom e dos múltiplos dele não sobra chiado");
  /* música: amostras de 8 bits a cada 1.254 ciclos pelo temporizador 0, com a CPU parada (passos longos) */
  reset();
  apu_reset(&g);
  apu_write8(&g, 0x84, 0x80); apu_write8(&g, 0x82, 0x04); apu_write8(&g, 0x83, 0x03);
  bus_write16(&g, 0x04000100, (uint16_t)(65536 - 1254)); bus_write16(&g, 0x04000102, 0x80);
  g.apu.nbuf = 0;
  for (int i = 0, k = 0, at = 0; g.apu.nbuf < 4000; i++) {
    while (g.apu.fifo_cnt[0] <= 16) { uint32_t w = 0; for (int b = 0; b < 4; b++, at = (at + 1) & 15) w |= (uint32_t)(uint8_t)(int8_t)lrint(100 * sin(at * 6.283185307179586 / 16)) << (8 * b); apu_fifo_push(&g, 0, w); }
    static const int halt[3] = {512, 496, 224};
    gba_advance(&g, halt[k]); k = (k + 1) % 3;
  }
  hiss = tone_residue(g.apu.buf + 400, 3700, 44100, 16777216.0 / 1254 / 16, &amp);
  if (getenv("TOM")) printf("GBA musica %.1f\n", hiss);
  CHECK(hiss < -55, "a música sai limpa mesmo com a CPU parada: cada amostra troca no instante do estouro do temporizador, e não no começo do passo");
  apu_ram_reset(&g);
  CHECK(apu_read8(&g, 0x84) == 0 && apu_read8(&g, 0x80) == 0 && apu_read8(&g, 0x89) == 0x02 && apu_read8(&g, 0x88) == 0, "RegisterRamReset do som: registradores zerados, som desligado e SOUNDBIAS = 0x200");
  /* o FIFO pede mais dados ao DMA quando esvazia: é por aqui que a música do jogo chega */
  reset();
  apu_write8(&g, 0x84, 0x80);
  apu_write8(&g, 0x82, 0x04); apu_write8(&g, 0x83, 0x03);        /* canal A, temporizador 0 */
  for (int i = 0; i < 4; i++) bus_write32(&g, 0x02000000 + 4 * i, 0x04030201 + 0x04040404u * i);
  bus_write32(&g, 0x040000BC, 0x02000000);                         /* DMA 1: origem */
  bus_write32(&g, 0x040000C0, 0x040000A0);                         /* destino: FIFO A */
  bus_write32(&g, 0x040000C4, 4 | 0xB640u << 16);                  /* ligado, som (especial), 32 bits, repetindo, destino fixo */
  CHECK(g.apu.fifo_cnt[0] == 0, "DMA de som: não transfere ao ser ligado");
  apu_timer_overflow(&g, 0);
  CHECK(g.apu.fifo_cnt[0] == 16, "FIFO com menos da metade: o estouro do temporizador faz o DMA trazer 16 bytes");
  CHECK((g.io[0xC7] & 0x80) && g.apu.fifo[0][0] == 1 && g.apu.fifo[0][15] == 16, "...na ordem certa, e o canal continua ligado");
  apu_timer_overflow(&g, 0);
  CHECK(g.apu.fifo_cnt[0] == 31 || g.apu.fifo_cnt[0] == 32 || g.apu.fifo_cnt[0] == 15, "com a fila entre 16 e 32 o ciclo segue sem estourar a capacidade");
  reset();
  apu_reset(&g);
  apu_write8(&g, 0x84, 0x80);                   /* som ligado (sem o mestre os canais não andam) */
  apu_write8(&g, 0x70, 0x80); apu_write8(&g, 0x73, 0x20); apu_write8(&g, 0x74, 0xFF); apu_write8(&g, 0x75, 0x87); /* canal de onda ligado, volume 100%, frequência alta, dispara */
  for (int i = 0; i < 40; i++) { apu_step(&g, 100000); g.apu.nbuf = 0; }
  CHECK(g.apu.wave_pos > 0 && g.apu.wave_pos < 64, "a posição do canal de onda anda e dá a volta (um contador que só cresce estouraria um int)");
  reset();
  apu_write8(&g, 0x84, 0x80);
  apu_write8(&g, 0x82, 0x04); apu_write8(&g, 0x83, 0x03);
  apu_write8(&g, 0x84, 0x00);
  g.apu.nbuf = 0;
  apu_step(&g, 100000);
  int all0 = 1; for (int i = 0; i < g.apu.nbuf * 2; i++) if (g.apu.buf[i]) all0 = 0;
  CHECK(all0 && g.apu.nbuf > 200, "som mestre desligado: silêncio");
  reset();
  apu_write8(&g, 0x84, 0x80);
  apu_write8(&g, 0x80, 0x77); apu_write8(&g, 0x81, 0x11); apu_write8(&g, 0x82, 0x02);
  apu_write8(&g, 0x62, 0x80); apu_write8(&g, 0x63, 0xF0); /* canal 1: pulso, volume 15 */
  apu_write8(&g, 0x64, 0x00); apu_write8(&g, 0x65, 0x84); /* frequência 0x400 e dispara */
  CHECK(apu_read8(&g, 0x84) & 1, "canal 1 ligado depois de disparar");
  apu_step(&g, 40000);
  int mx = 0; for (int i = 0; i < g.apu.nbuf * 2; i++) if (abs(g.apu.buf[i]) > mx) mx = abs(g.apu.buf[i]);
  CHECK(mx > 1000, "o canal de pulso produz som");
  apu_write8(&g, 0x65, 0x00);
  apu_write8(&g, 0x63, 0x00);
  CHECK(!(apu_read8(&g, 0x84) & 1), "desligar o DAC desliga o canal");

  puts("== cabo link (SIO multijogador, dois motores no mesmo processo)");
  {
    enum { MULTI = 0x2000, BAUD115 = 3, IRQ = 0x4000, START = 0x80 };
    sio_load(&SA, "a"); sio_load(&SB, "b");
    sio_connect(&SA, &SB);
    CHECK(link_connected(&SA.link) && link_connected(&SB.link), "os dois motores se conectam");
    W16(&SA, 0x134, 0); W16(&SB, 0x134, 0);
    W16(&SA, 0x128, MULTI | BAUD115 | IRQ); W16(&SB, 0x128, MULTI | BAUD115 | IRQ);
    W16(&SA, 0x12A, 0xAAAA); W16(&SB, 0x12A, 0x5555);
    sio_run(&SA, &SB, 6);
    CHECK((R16(&SA, 0x128) & 0x0C) == 0x08 && (R16(&SB, 0x128) & 0x0C) == 0x0C, "em multijogador os dois veem SD = 1 (todos prontos); SI = 0 no pai e 1 no filho");
    W16(&SA, 0x128, MULTI | BAUD115 | IRQ | START);
    sio_run(&SA, &SB, 60);
    CHECK(R16(&SA, 0x120) == 0xAAAA && R16(&SA, 0x122) == 0x5555 && R16(&SB, 0x120) == 0xAAAA && R16(&SB, 0x122) == 0x5555, "pai e filho trocam os valores: SIOMULTI0 = do pai (0xAAAA) e SIOMULTI1 = do filho (0x5555) nos dois");
    CHECK(R16(&SA, 0x124) == 0xFFFF && R16(&SA, 0x126) == 0xFFFF, "SIOMULTI2 e 3 ficam em 0xFFFF (ninguém ali)");
    CHECK(!(R16(&SA, 0x128) & START) && !(R16(&SB, 0x128) & START), "o bit de em andamento cai nos dois no fim");
    CHECK((R16(&SA, 0x202) & 0x80) && (R16(&SB, 0x202) & 0x80), "os dois recebem a interrupção serial (a transferência pediu)");
    CHECK(((R16(&SB, 0x128) >> 4) & 3) == 1 && ((R16(&SA, 0x128) >> 4) & 3) == 0, "depois da primeira transferência o filho se enxerga como aparelho 1 e o pai como 0");

    /* o filho não inicia nada */
    W16(&SB, 0x128, MULTI | BAUD115 | IRQ | START);
    sio_run(&SA, &SB, 10);
    CHECK(!(R16(&SB, 0x128) & START), "o bit 7 do filho é só de leitura: escrever 1 não inicia transferência");

    /* o filho fora do modo multijogador não responde */
    sio_load(&SA, "a"); sio_load(&SB, "b");
    sio_connect(&SA, &SB);
    W16(&SA, 0x134, 0); W16(&SA, 0x128, MULTI | BAUD115); W16(&SA, 0x12A, 0x1234);
    sio_run(&SA, &SB, 6);
    CHECK(!(R16(&SA, 0x128) & 8), "com o outro fora do modo multijogador, SD fica em 0 (não está pronto)");
    W16(&SA, 0x128, MULTI | BAUD115 | START);
    sio_run(&SA, &SB, 60);
    CHECK(R16(&SA, 0x120) == 0x1234 && R16(&SA, 0x122) == 0xFFFF, "...e se o pai transfere assim mesmo, o filho que não está lá responde 0xFFFF");

    /* cabo puxado no meio da transferência */
    sio_load(&SA, "a"); sio_load(&SB, "b");
    sio_connect(&SA, &SB);
    W16(&SA, 0x134, 0); W16(&SB, 0x134, 0);
    W16(&SA, 0x128, MULTI | BAUD115); W16(&SB, 0x128, MULTI | BAUD115);
    W16(&SA, 0x12A, 0x7777); W16(&SB, 0x12A, 0x8888);
    sio_run(&SA, &SB, 6);
    W16(&SA, 0x128, MULTI | BAUD115 | START);
    sio_run(&SA, &SB, 1);
    CHECK(R16(&SA, 0x128) & START, "no meio da transferência o pai está em andamento");
    link_close(&SB.link, NULL);
    for (int i = 0; i < 40; i++) gba_run_frame(&SA);
    CHECK(!(R16(&SA, 0x128) & START) && R16(&SA, 0x120) == 0x7777 && R16(&SA, 0x122) == 0xFFFF && !link_connected(&SA.link),
          "cabo puxado: o pai termina como sem par (o próprio valor e 0xFFFF) e não trava");

    /* sem conexão nenhuma */
    sio_load(&SA, "a");
    W16(&SA, 0x134, 0); W16(&SA, 0x128, MULTI | BAUD115 | IRQ); W16(&SA, 0x12A, 0x4242);
    CHECK(!(R16(&SA, 0x128) & 8), "sem par, SD fica em 0: o jogo entende que não há ninguém no cabo");
    W16(&SA, 0x128, MULTI | BAUD115 | IRQ | START);
    for (int i = 0; i < 3; i++) gba_run_frame(&SA);
    CHECK(!(R16(&SA, 0x128) & START) && R16(&SA, 0x120) == 0x4242 && R16(&SA, 0x122) == 0xFFFF && (R16(&SA, 0x202) & 0x80), "pai sem par: a transferência termina sozinha, com 0xFFFF do outro lado e interrupção");
    W16(&SA, 0x202, 0x80);
    W16(&SA, 0x134, 0); W16(&SA, 0x128, 0x1000 | 0x4000 | 1 | START); /* normal 32 bits, relógio interno, 256 kHz */
    for (int i = 0; i < 3; i++) gba_run_frame(&SA);
    CHECK(!(R16(&SA, 0x128) & START) && R16(&SA, 0x120) == 0xFFFF && R16(&SA, 0x122) == 0xFFFF && (R16(&SA, 0x202) & 0x80), "modo normal de 32 bits com relógio interno e sem par: os bits que entram são todos 1");
    W16(&SA, 0x202, 0x80);
    W16(&SA, 0x128, 0x1000 | 0x4000 | START); /* relógio externo: ninguém bate o relógio */
    for (int i = 0; i < 3; i++) gba_run_frame(&SA);
    CHECK((R16(&SA, 0x128) & START) && !(R16(&SA, 0x202) & 0x80), "relógio externo sem par: a transferência nunca termina (o jogo usa o tempo limite dele)");
    W16(&SA, 0x128, 0x1000 | 0x4000);
    CHECK(!(R16(&SA, 0x128) & START), "o jogo cancela escrevendo o bit 7 em 0");
    gba_free(&SA); gba_free(&SB);
  }

  puts("== trava e gravação do save (gba_load de verdade)");
  {
    static GBA a, b;
    char romf[96], savf[96], outro[120], lk[140];
    snprintf(romf, sizeof romf, PN_TMP GAME_BIN "_engine_%d.gba", (int)getpid());
    snprintf(savf, sizeof savf, PN_TMP GAME_BIN "_engine_%d.sav", (int)getpid());
    uint8_t img[0x400] = {0};
    memcpy(img + 0x100, "SRAM_V113", 9); /* a assinatura da biblioteca de save do jogo */
    FILE *f = fopen(romf, "wb"); fwrite(img, 1, sizeof img, f); fclose(f);
    CHECK(gba_load(&a, romf, savf) && a.save_size == 0x8000, "ROM com assinatura SRAM abre com 32 KiB de save");
    CHECK(!gba_load(&b, romf, savf) && b.lock_busy, "a segunda janela com o mesmo save é recusada e marcada como ocupada");
    snprintf(outro, sizeof outro, "%s.perfil2", savf);
    CHECK(gba_load(&b, romf, outro) && !b.lock_busy, "um save de outro perfil abre ao mesmo tempo");
    gba_free(&b);
    a.save[5] = 0x77; a.save_dirty = true;
    gba_save(&a);
    uint8_t lido[0x8000] = {0};
    f = fopen(savf, "rb"); size_t n = f ? fread(lido, 1, sizeof lido, f) : 0; if (f) fclose(f);
    CHECK(n == 0x8000 && lido[5] == 0x77 && !a.save_dirty, "gba_save grava o save inteiro");
    snprintf(lk, sizeof lk, "%s.tmp", savf);
    CHECK(access(lk, F_OK) != 0, "o save é gravado em arquivo temporário e trocado por rename(): nenhum .tmp sobra");
    snprintf(a.sav_path, sizeof a.sav_path, "/nao/existe/pasta/x.sav");
    a.save[6] = 1; a.save_dirty = true;
    gba_save(&a);
    CHECK(a.save_dirty, "se não consegue gravar, o save continua pendente");
    CHECK(a.save_failed && strstr(a.warn, "/nao/existe/pasta/x.sav") && strstr(a.warn, "No such file"), "o erro de gravação deixa um aviso para o usuário, com o caminho e o motivo");
    a.warn[0] = 0; /* a casca mostrou e apagou o aviso */
    gba_save(&a);
    CHECK(a.save_failed && !a.warn[0], "uma segunda falha seguida não repete o aviso");
    char dir[120]; snprintf(dir, sizeof dir, "%s.d", savf); mkdir(dir, 0700); /* o .tmp grava, mas o rename para cima de uma pasta falha */
    snprintf(a.sav_path, sizeof a.sav_path, "%s", dir);
    gba_save(&a);
    CHECK(a.save_dirty, "se a gravação chega ao fim mas a troca por rename() falha, o save continua pendente");
    char tmp2[130]; snprintf(tmp2, sizeof tmp2, "%s.tmp", dir);
    CHECK(access(tmp2, F_OK) != 0, "...e o arquivo temporário não fica para trás");
    rmdir(dir);
    snprintf(a.sav_path, sizeof a.sav_path, "%s", savf);
    gba_save(&a);
    CHECK(!a.save_dirty && !a.save_failed, "uma gravação que dá certo apaga a marca de falha");
    gba_free(&a);
    CHECK(gba_load(&b, romf, savf) && b.save[5] == 0x77, "com a primeira janela fechada, o save volta com o que foi gravado");
    gba_free(&b);
    remove(romf); remove(savf); remove(outro);
    snprintf(lk, sizeof lk, "%s.lock", savf); remove(lk);
    snprintf(lk, sizeof lk, "%s.lock", outro); remove(lk);
  }

  puts("== ROMs recusadas na carga");
  {
    char bad[160];
    snprintf(bad, sizeof bad, PN_TMP GAME_BIN "_bad_%d.gba", (int)getpid());
    static GBA t;
    uint8_t d[0x400] = {0};
    FILE *ff = fopen(bad, "wb"); fwrite(d, 1, 0x40, ff); fclose(ff);
    CHECK(!gba_load(&t, bad, "") && !t.rom && strstr(t.warn, bad), "uma ROM menor que o cabeçalho é recusada na carga, com aviso para o usuário");
    memcpy(d + 0x100, "EEPROM_V124", 11);
    ff = fopen(bad, "wb"); fwrite(d, 1, sizeof d, ff); fclose(ff);
    CHECK(!gba_load(&t, bad, "") && !t.rom && strstr(t.warn, "EEPROM"), "uma ROM com save em EEPROM é recusada, com o motivo no aviso, e a memória volta (nada vaza)");
    remove(bad);
    CHECK(!gba_load(&t, bad, "") && strstr(t.warn, "não existe"), "uma ROM que não existe é recusada, com o motivo no aviso");
  }

  puts("== ROM dentro de outro arquivo (o executável com a ROM embutida)");
  {
    char emb[160];
    snprintf(emb, sizeof emb, PN_TMP GAME_BIN "_emb_%d.bin", (int)getpid());
    static GBA t, u;
    enum { PRE = 1234, POST = 77, N = 0x400 };
    static uint8_t rom[N], file[PRE + N + POST];
    for (int k = 0; k < N; k++) rom[k] = (uint8_t)(k % 61 + 1);
    memset(file, 0xAB, sizeof file);
    memcpy(file + PRE, rom, N);
    FILE *ff = fopen(emb, "wb"); fwrite(file, 1, sizeof file, ff); fclose(ff);
    CHECK(gba_load_at(&t, emb, PRE, N, "") && t.rom_size == N && !memcmp(t.rom, rom, N), "a ROM sai da faixa certa do arquivo, byte a byte");
    gba_free(&t);
    CHECK(!gba_load_at(&u, emb, PRE + 1, N + POST, "") && !u.rom && strstr(u.warn, emb), "uma faixa que passa do fim do arquivo é recusada, com aviso");
    CHECK(!gba_load_at(&u, emb, sizeof file + 5, 0, "") && !u.rom, "um deslocamento depois do fim do arquivo é recusado");
    remove(emb);
  }

  puts("== save de tamanho inesperado");
  {
    static GBA a;
    static uint8_t odd[0x8100], cp[0x8100], tmp[0x8100];
    for (size_t i = 0; i < sizeof odd; i++) odd[i] = (uint8_t)(i * 7 + 3);
    char romf[96], savf[96], orig[120], orig1[120], lk[240];
    snprintf(romf, sizeof romf, PN_TMP GAME_BIN "_odd_%d.gba", (int)getpid());
    snprintf(savf, sizeof savf, PN_TMP GAME_BIN "_odd_%d.sav", (int)getpid());
    snprintf(orig, sizeof orig, "%s.orig", savf); snprintf(orig1, sizeof orig1, "%s.orig1", savf);
    uint8_t img[0x400] = {0};
    memcpy(img + 0x100, "SRAM_V113", 9);
    FILE *f = fopen(romf, "wb"); fwrite(img, 1, sizeof img, f); fclose(f);
#define ODD_LOAD(data, n) (gba_free(&a), f = fopen(savf, "wb"), fwrite(data, 1, n, f), fclose(f), gba_load(&a, romf, savf))
#define BYTES(path, buf) ({ FILE *ff = fopen(path, "rb"); size_t nn = ff ? fread(buf, 1, sizeof buf, ff) : 0; if (ff) fclose(ff); nn; })
    remove(orig); remove(orig1);
    CHECK(ODD_LOAD(odd, sizeof odd), "um save maior que a RAM do cartucho abre");
    CHECK(BYTES(orig, cp) == sizeof odd && !memcmp(cp, odd, sizeof odd), "o original é copiado para .orig antes de qualquer regravação");
    CHECK(strstr(a.warn, ".orig") && strstr(a.warn, "33024") && strstr(a.warn, "32768"), "o usuário é avisado, com o tamanho encontrado, o esperado e o nome da cópia");
    CHECK(a.save[5] == odd[5] && a.save[0x7FFF] == odd[0x7FFF], "o jogo usa o que cabe no tamanho certo");
    CHECK(BYTES(savf, tmp) == sizeof odd, "o arquivo só muda quando o jogo salva");
    a.save[0] = 0x42; a.save_dirty = true; gba_save(&a);
    CHECK(BYTES(savf, tmp) == 0x8000 && tmp[0] == 0x42, "depois de salvar, o arquivo tem o tamanho certo");
    CHECK(BYTES(orig, cp) == sizeof odd && !memcmp(cp, odd, sizeof odd), "...e a cópia continua com o conteúdo original");
    CHECK(ODD_LOAD(odd, 0x4000), "um save menor que a RAM do cartucho abre");
    CHECK(BYTES(orig1, cp) == 0x4000 && BYTES(orig, cp) == sizeof odd, "uma segunda cópia vai para .orig1: nenhuma cópia anterior é sobrescrita");
    CHECK(ODD_LOAD(odd, 0x8000) && !a.warn[0], "um save do tamanho certo abre sem aviso");
    CHECK(ODD_LOAD(odd, 0) && !a.warn[0], "um arquivo vazio abre sem aviso (é um save novo)");
    if (geteuid() != 0) {
      char dir[160], sav[200];
      snprintf(dir, sizeof dir, PN_TMP GAME_BIN "_ro_%d", (int)getpid());
      mkdir(dir, 0700);
      snprintf(sav, sizeof sav, "%s/x.sav", dir);
      f = fopen(sav, "wb"); fwrite(odd, 1, sizeof odd, f); fclose(f);
      pn_dir_lock(dir); /* a pasta não aceita a cópia */
      gba_free(&a);
      CHECK(gba_load(&a, romf, sav) && !a.sav_path[0] && strstr(a.warn, "sem gravar"), "sem poder guardar a cópia, o jogo roda sem gravar e o usuário é avisado");
      CHECK(strstr(a.warn, "travar o save") && a.lock_fd < 0 && !a.lock_busy, "...e, sem poder criar a trava (pasta sem escrita), o aviso diz também que o save não foi travado (R2)");
      a.save[0] = 0x43; a.save_dirty = true; gba_save(&a);
      CHECK(!a.save_failed && !a.save_dirty && BYTES(sav, tmp) == sizeof odd && !memcmp(tmp, odd, sizeof odd), "...e o arquivo original não é tocado");
      pn_dir_unlock(dir);
      snprintf(lk, sizeof lk, "%s/x.sav.lock", dir); remove(lk); remove(sav);
      rmdir(dir);
    }
    gba_free(&a);
#undef ODD_LOAD
#undef BYTES
    remove(romf); remove(orig); remove(orig1); remove(savf);
    snprintf(lk, sizeof lk, "%s.lock", savf); remove(lk);
  }

  printf(fails ? "\n%d FALHA(S)\n" : "\ntodos os testes passaram\n", fails);
  return fails != 0;
}
