/* Testes do motor sem janela e sem ROM de jogo, com cartuchos sintéticos: save (gravação atômica, trava entre janelas) e temporização por
 * ciclo de máquina (CPU, timer, DMA de OAM, STAT). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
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

/* Carrega um cartucho sobre um arquivo de save que já existe (com `n` bytes de `data`, ou sem arquivo se data for NULL), no caminho `sav`. */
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

/* Cartucho de banks bancos de 16 KiB; em 0x100: JR -2 (a CPU fica parada ali). */
static void load(int type, int banks, int ramcode) {
  uint8_t *d = calloc(banks, 0x4000);
  d[0x100] = 0x18; d[0x101] = 0xFE;
  d[0x147] = type; d[0x149] = ramcode;
  FILE *f = fopen(ROMF, "wb"); fwrite(d, 0x4000, banks, f); fclose(f); free(d);
  gb_free(&g); /* solta a trava do save do cartucho anterior (e grava o que estava pendente) */
  remove(SAVF);
  memset(&g, 0, sizeof g);
  if (!gb_load(&g, ROMF, SAVF)) { puts("gb_load falhou"); exit(2); }
}

#include "halfstep.h"
#include "half_tests.h"

int main(void) {
  snprintf(ROMF, sizeof ROMF, PN_TMP GAME_BIN "_engine_test_%d.gb", (int)getpid());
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

  load(0x13, 128, 0x03);
  half_tests();

  puts("== save");
  load(0x13, 128, 0x03);
  W(0x0000, 0x0A); W(0xA123, 0x5A);
  CHECK(g.sram_dirty, "escrever na RAM do cartucho marca o save como pendente");
  gb_save(&g);
  uint8_t sv[0x8000 + 8];
  FILE *f = fopen(SAVF, "rb"); size_t n = f ? fread(sv, 1, sizeof sv, f) : 0; if (f) fclose(f);
  CHECK(n == 0x8000 && sv[0x123] == 0x5A && !g.sram_dirty, "gb_save grava os 32 KiB da RAM");
  char tmpf[200]; snprintf(tmpf, sizeof tmpf, "%s.tmp", SAVF);
  CHECK(access(tmpf, F_OK) != 0, "o save é gravado em arquivo temporário e trocado por rename(): nenhum .tmp sobra");
  W(0xA124, 1); snprintf(g.sav_path, sizeof g.sav_path, "/nao/existe/pasta/x.sav"); gb_save(&g);
  CHECK(g.sram_dirty, "se não consegue gravar, o save continua pendente (nada é dado como gravado)");
  CHECK(g.save_failed && strstr(g.warn, "/nao/existe/pasta/x.sav") && strstr(g.warn, "No such file"), "o erro de gravação deixa um aviso para o usuário, com o caminho e o motivo");
  g.warn[0] = 0; /* a casca mostrou e apagou o aviso */
  gb_save(&g);
  CHECK(g.save_failed && !g.warn[0], "uma segunda falha seguida não repete o aviso");
  snprintf(g.sav_path, sizeof g.sav_path, "%s", SAVF); gb_save(&g);
  CHECK(!g.sram_dirty && !g.save_failed, "...e grava quando o problema passa, apagando a marca de falha");
  {
    char dir[200]; snprintf(dir, sizeof dir, "%s.d", SAVF); mkdir(dir, 0700); /* o .tmp grava, mas o rename para cima de uma pasta falha */
    W(0xA125, 2); snprintf(g.sav_path, sizeof g.sav_path, "%s", dir); gb_save(&g);
    CHECK(g.sram_dirty, "se a gravação chega ao fim mas a troca por rename() falha, o save continua pendente");
    char tmp2[210]; snprintf(tmp2, sizeof tmp2, "%s.tmp", dir);
    CHECK(access(tmp2, F_OK) != 0, "...e o arquivo temporário não fica para trás");
    rmdir(dir); snprintf(g.sav_path, sizeof g.sav_path, "%s", SAVF); gb_save(&g);
  }
  gb_free(&g);
  memset(&g, 0, sizeof g);
  CHECK(gb_load(&g, ROMF, SAVF), "recarregar com o save existente");
  W(0x0000, 0x0A);
  CHECK(R(0xA123) == 0x5A && R(0xA124) == 1, "a RAM volta do save");

  puts("== save de tamanho inesperado");
  {
    static uint8_t odd[0x8100], cp[0x8100], tmp[0x8100];
    for (size_t i = 0; i < sizeof odd; i++) odd[i] = (uint8_t)(i * 7 + 3);
    char orig[200], orig1[200], lk[200];
    snprintf(orig, sizeof orig, "%s.orig", SAVF); snprintf(orig1, sizeof orig1, "%s.orig1", SAVF);
    remove(orig); remove(orig1);
    CHECK(load_over(0x13, 128, 0x03, SAVF, odd, sizeof odd), "um save maior que a RAM do cartucho abre");
    CHECK(file_bytes(orig, cp, sizeof cp) == sizeof odd && !memcmp(cp, odd, sizeof odd), "o original é copiado para .orig antes de qualquer regravação");
    CHECK(strstr(g.warn, ".orig") && strstr(g.warn, "33024") && strstr(g.warn, "32768"), "o usuário é avisado, com o tamanho encontrado, o esperado e o nome da cópia");
    CHECK(g.sram[5] == odd[5] && g.sram[0x7FFF] == odd[0x7FFF], "o jogo usa o que cabe no tamanho certo");
    CHECK(file_bytes(SAVF, tmp, sizeof tmp) == sizeof odd, "o arquivo só muda quando o jogo salva");
    W(0x0000, 0x0A); W(0xA000, 0x42); W(0x0000, 0x00);
    CHECK(file_bytes(SAVF, tmp, sizeof tmp) == 0x8000 && tmp[0] == 0x42, "depois de salvar, o arquivo tem o tamanho certo");
    CHECK(file_bytes(orig, cp, sizeof cp) == sizeof odd && !memcmp(cp, odd, sizeof odd), "...e a cópia continua com o conteúdo original");
    CHECK(load_over(0x13, 128, 0x03, SAVF, odd, 0x4000), "um save menor que a RAM do cartucho abre");
    CHECK(file_bytes(orig1, cp, sizeof cp) == 0x4000 && !memcmp(cp, odd, 0x4000), "uma segunda cópia vai para .orig1: nenhuma cópia anterior é sobrescrita");
    CHECK(file_bytes(orig, cp, sizeof cp) == sizeof odd, "...e a primeira continua como estava");
    CHECK(load_over(0x13, 128, 0x03, SAVF, odd, 0x8000) && !g.warn[0], "um save do tamanho certo abre sem aviso");
    CHECK(load_over(0x13, 128, 0x03, SAVF, odd, 0) && !g.warn[0], "um arquivo vazio abre sem aviso (é um save novo)");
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
    BAD_ROM(2 * 0x4000, 0x00, 0);
    CHECK(!gb_load(&t, bad, "") && !t.rom && strstr(t.warn, "0x00"), "um tipo de cartucho sem suporte é recusado, com o tipo no aviso, e a memória volta");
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

  puts("== opcode ilegal");
  load(0x13, 2, 0x03);
  g.wram[0] = 0xD3; g.pc = 0xC000; g.ime = true; g.halted = false;
  cpu_step(&g); cpu_step(&g);
  CHECK(g.pc == 0xC000 && !g.ime && g.illegal_op == 0xD3, "opcode ilegal: o aparelho trava no mesmo endereço e desliga as interrupções");

  puts("== EI seguido de HALT");
  load(0x13, 2, 0x03);
  g.wram[0] = 0xFB; g.wram[1] = 0x76; g.wram[2] = 0x00;
  g.pc = 0xC000; g.ime = false; g.ei_delay = 0; g.halted = false; g.halt_bug = false; g.ie = 0x01; g.io[0x0F] = 0x01; g.sp = 0xDFF0;
  cpu_step(&g); cpu_step(&g);
  CHECK(!g.halted && !g.halt_bug && g.pc == 0xC002, "EI e HALT com interrupção pendente: o HALT não para nem repete o byte seguinte");
  cpu_step(&g);
  CHECK(g.pc == 0x0040 && g.wram[0x1FEE] == 0x02 && g.wram[0x1FEF] == 0xC0, "...e a interrupção é atendida logo depois do HALT, voltando para o byte seguinte a ele");

  /* sair do HALT por uma interrupção custa um ciclo de máquina a mais quando é a do timer (testes tima do Gambatte, de aparelho real): 6 contra 5 do VBlank */
  load(0x13, 2, 0x03);
  g.pc = 0xC000; g.ime = true; g.halted = true; g.ie = 0x04; g.io[0x0F] = 0x04; g.sp = 0xDFF0;
  { int c = cpu_step(&g); CHECK(c == 6 && g.pc == 0x0050, "saída do HALT pelo timer: 1 ciclo de máquina a mais que o despacho (6)"); }
  g.pc = 0xC000; g.ime = true; g.halted = true; g.ie = 0x01; g.io[0x0F] = 0x01; g.sp = 0xDFF0;
  { int c = cpu_step(&g); CHECK(c == 5 && g.pc == 0x0040, "saída do HALT pelo VBlank: só o despacho (5)"); }
  g.pc = 0xC000; g.ime = true; g.halted = true; g.ie = 0x05; g.io[0x0F] = 0x05; g.sp = 0xDFF0;
  { int c = cpu_step(&g); CHECK(c == 5 && g.pc == 0x0040, "com o VBlank e o timer pendentes, a prioridade é do VBlank e não há ciclo a mais"); }

  puts("== temporização por ciclo de máquina");
  load(0x13, 2, 0x03);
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
      CHECK(cpu_step(&g) == I[i].ciclos, msg);
    }
  }
  /* timer: o TIMA estoura para 0, lê 0 por um ciclo e só então recebe o TMA, com a interrupção; escrever no TIMA ainda no ciclo do 0 cancela tudo */
  load(0x13, 2, 0x03);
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
  load(0x13, 2, 0x03);
  g.io[0x40] = 0;
  static const uint8_t ei_ei[] = {0xFB, 0xFB, 0x00};
  memcpy(g.wram, ei_ei, sizeof ei_ei);
  g.pc = 0xC000; g.sp = 0xDFF0; g.ime = false; g.ie = 1; g.io[0x0F] = 1;
  cpu_step(&g); int ime1 = g.ime; cpu_step(&g); int ime2 = g.ime; cpu_step(&g);
  CHECK(!ime1 && ime2 && g.pc == 0x0040, "EI; EI: o segundo EI não adia; o despacho vem logo depois dele");
  g.pc = 0x0200; g.sp = 0x0000; g.ime = true; g.ie = 1; g.io[0x0F] = 1;
  cpu_step(&g);
  CHECK(g.pc == 0 && (g.io[0x0F] & 1) && g.ie == 0x02, "o byte alto do PC empilhado em IE apaga o pedido: despacho cancelado, PC = 0 e IF fica");
  /* DMA de OAM: o primeiro byte sai 2 ciclos depois da escrita, um por ciclo; no meio, a origem e a OAM não respondem e a HRAM sim */
  load(0x13, 2, 0x03);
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
  load(0x13, 2, 0x03);
  g.io[0x40] = 0; g.rom[0x1234] = 0xAB;
  W(0xFF46, 0xC1);
  CHECK(gb_cpu_read(&g, 0x1234) == 0xFF, "no original a ROM e a WRAM dividem o barramento: a ROM lê 0xFF durante o DMA da WRAM");
  /* vídeo: com a tela ligada, o modo 3 começa 75 pontos depois e dura 172 + (SCX & 7) pontos; nele a VRAM não responde, e a OAM só no HBlank e no VBlank */
  load(0x13, 2, 0x03);
  W(0xFF40, 0x00); g.vram[0] = 0x77; g.oam[0] = 0x66;
  W(0xFF40, 0x91);
  CHECK(g.ppu_dot == 3, "ligar a tela: a linha 0 começa no ponto 3");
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
  /* o que a CPU enxerga perto do fim do desenho (calibrado pelos testes de aparelho real do Gambatte: vram_m3, oam_access, m2int_m3stat, sprites; o intr_2_mode0_timing e o intr_2_oam_ok_timing
   * do Mooneye limitam o avanço a 3): a leitura acontece 3 pontos adiante do ponto em que o motor está, e a escrita vale no ponto do motor */
  W(0xFF40, 0x00); W(0xFF43, 0); W(0xFF40, 0x91);
  g.vram[0] = 0x55; g.oam[0] = 0x44; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252;
  g.ppu_dot = 248; CHECK((R(0xFF41) & 3) == 3 && gb_cpu_read(&g, 0x8000) == 0xFF && gb_cpu_read(&g, 0xFE00) == 0xFF, "4 pontos antes do fim do desenho: o STAT ainda mostra 3 e a VRAM e a OAM estão fora");
  g.ppu_dot = 249; CHECK((R(0xFF41) & 3) == 0 && gb_cpu_read(&g, 0x8000) == 0x55 && gb_cpu_read(&g, 0xFE00) == 0x44, "3 pontos antes: o STAT já mostra 0 e a leitura já vê a VRAM e a OAM");
  g.ppu_dot = 251; gb_cpu_write(&g, 0x8000, 0x11); CHECK(g.vram[0] == 0x55, "a escrita na VRAM ainda se perde 1 ponto antes do fim do desenho");
  g.ppu_dot = 252; gb_cpu_write(&g, 0x8000, 0x11); CHECK(g.vram[0] == 0x11, "...e vale no ponto do fim do desenho");
  /* uma escrita no STAT chega ao vídeo 2 ponto(s) depois do ponto do motor: desligar a interrupção do modo 0 logo antes do fim do desenho chega tarde */
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x08); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252;
  g.ppu_dot = 249; W(0xFF41, 0x00); CHECK(!(g.io[0x0F] & 2) && g.ppu_phase == 1, "STAT desligado 3 ponto(s) antes de a escrita enxergar o fim do desenho: a interrupção do modo 0 não sai");
  W(0xFF40, 0x00); W(0xFF40, 0x91); W(0xFF41, 0x08); g.io[0x0F] = 0; g.lyc_flag = false; g.ppu_phase = 1; g.ppu_mode = 3; g.ppu_mode0_dot = 252;
  g.ppu_dot = 250; W(0xFF41, 0x00); CHECK((g.io[0x0F] & 2) && g.ppu_phase == 2, "...e 2 ponto(s) depois a escrita já enxerga o fim do desenho: a interrupção do modo 0 já saiu, com o STAT de antes");


  W(0xFF40, 0x00); W(0xFF43, 0); W(0xFF40, 0x91);
  g.ppu_phase = 3; g.ppu_mode = 1; g.ppu_ly = 152; g.io[0x44] = 152; g.ppu_dot = 452;
  gb_tick(&g, 1); CHECK(R(0xFF44) == 153, "linha 153: LY lê 153...");
  gb_tick(&g, 1); CHECK(R(0xFF44) == 153, "...pelos 8 primeiros pontos");
  gb_tick(&g, 1); CHECK(R(0xFF44) == 0 && g.ppu_mode == 1, "...e depois lê 0 enquanto o VBlank ainda dura");
  gb_tick(&g, 112); CHECK(g.ppu_phase == 0 && g.ppu_mode == 2 && R(0xFF44) == 0, "a linha 0 começa 448 pontos depois");
  /* cores: o jogo de referência dos testes (Red) pinta o fundo e os sprites 1 de rosa e vinho e os sprites 0 de verde; fundo, sprites 0 e sprites 1 têm cada um a sua paleta */
  {
    static GB cg;
    static const uint8_t IDLE[] = {0x18, 0xFE};
    load_prog(&cg, IDLE, sizeof IDLE, "cor");
    CHECK(cg.shade[0][0] == 0xFFFFFFFF && cg.shade[0][1] == 0xFFFF8484 && cg.shade[0][2] == 0xFF943939 && cg.shade[0][3] == 0xFF000000, "o GAME_DMG_PAL do jogo vira as cores do fundo (RGB555 de 5 para 8 bits)");
    CHECK(cg.shade[1][1] == 0xFF7BFF31 && cg.shade[1][2] == 0xFF008400 && cg.shade[2][1] == 0xFFFF8484 && cg.shade[2][2] == 0xFF943939, "...e dos sprites 0 e 1");
    for (int p = 0; p < 3; p++) for (int i = 0; i < 4; i++) cg.shade[p][i] = 0xFF000000u | (p + 1) << 16 | i; /* paletas distintas, para ver qual o desenho escolhe */
    memset(cg.vram, 0xFF, 16); cg.oam[0] = 16; cg.oam[1] = 8; cg.oam[2] = 0; cg.oam[3] = 0;
    gb_write(&cg, 0xFF40, 0x00); gb_write(&cg, 0xFF47, 0xE4); gb_write(&cg, 0xFF48, 0xE4); gb_write(&cg, 0xFF49, 0xE4); gb_write(&cg, 0xFF40, 0x93);
    gb_run_frame(&cg); gb_run_frame(&cg);
    CHECK(cg.fb[0] == cg.shade[1][3], "um sprite com a paleta OBP0 sai na paleta de sprites 0");
    cg.oam[3] = 0x10; gb_run_frame(&cg); gb_run_frame(&cg);
    CHECK(cg.fb[0] == cg.shade[2][3], "um sprite com a paleta OBP1 sai na paleta de sprites 1");
    cg.oam[0] = 0; gb_run_frame(&cg); gb_run_frame(&cg);
    CHECK(cg.fb[0] == cg.shade[0][3], "sem sprite, o fundo sai na paleta do fundo (o tile 0 é todo de tom 3)");
    gb_free(&cg);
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
    GB vazio;
    memset(&vazio, 0, sizeof vazio);
    gb_free(&vazio);
    CHECK(vazio.lock_fd == -1, "liberar uma máquina que nunca foi carregada não mexe em descritor nenhum");
  }
  remove(ROMF); remove(SAVF);
  { char lk[200]; snprintf(lk, sizeof lk, "%s.lock", SAVF); remove(lk); }
  printf("\n%s: %d falha(s)\n", fails ? "FALHOU" : "tudo certo", fails);
  return fails != 0;
}
