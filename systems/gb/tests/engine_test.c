/* Testes do motor sem janela e sem ROM de jogo, com cartuchos sintéticos: save (gravação atômica, trava entre janelas). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "game.h"
#include "../src/gb.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)
#define W(a, v) gb_write(&g, a, v)
#define R(a) gb_read(&g, a)

static GB g;

/* ---- cabo link: dois motores no mesmo processo, ligados por um socketpair ---- */
#include <fcntl.h>
#include <sys/socket.h>
static GB LA, LB;
/* SB = byte; SC = modo; espera o bit 7 do SC cair; guarda o SB lido em C000; fica parado. */
#define SER_PROG(byte, sc) 0x3E, byte, 0xE0, 0x01, 0x3E, sc, 0xE0, 0x02, 0xF0, 0x02, 0xE6, 0x80, 0x20, 0xFA, 0xF0, 0x01, 0xEA, 0x00, 0xC0, 0x18, 0xFE
static const uint8_t SER_PROG_MASTER[] = {SER_PROG(0x42, 0x81)};
static const uint8_t SER_PROG_SLAVE[] = {SER_PROG(0x99, 0x80)};
static const uint8_t SER_PROG_IDLE[] = {0x3E, 0x99, 0xE0, 0x01, 0x18, 0xFE}; /* SB = 0x99 e para: nunca arma o escravo */

static void load_prog(GB *m, const uint8_t *code, size_t n, const char *tag) {
  char rom[160];
  snprintf(rom, sizeof rom, "/tmp/" GAME_BIN "_link_%s_%d.gb", tag, (int)getpid());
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

int main(void) {
  snprintf(ROMF, sizeof ROMF, "/tmp/" GAME_BIN "_engine_test_%d.gb", (int)getpid());
  snprintf(SAVF, sizeof SAVF, "/tmp/" GAME_BIN "_engine_test_%d.sav", (int)getpid());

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
  snprintf(g.sav_path, sizeof g.sav_path, "%s", SAVF); gb_save(&g);
  CHECK(!g.sram_dirty, "...e grava quando o problema passa");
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

    load_prog(&LA, SER_PROG_MASTER, sizeof SER_PROG_MASTER, "a");
    load_prog(&LB, SER_PROG_SLAVE, sizeof SER_PROG_SLAVE, "b");
    connect_pair(&LA, &LB);
    gb_run_frame(&LA); gb_run_frame(&LB);               /* a transferência começou, mas ainda não terminou */
    CHECK(LA.ser_master && LA.wram[0] == 0, "no meio da transferência o mestre ainda espera");
    link_close(&LB.link, NULL);                          /* o cabo é puxado */
    for (int i = 0; i < 8; i++) gb_run_frame(&LA);
    CHECK(LA.wram[0] == 0xFF && !LA.ser_master && !link_connected(&LA.link), "cabo puxado no meio: o mestre termina como sem par (0xFF) e não trava");
    CHECK(strstr(LA.link.notice, "encerrada") || strstr(LA.link.notice, "fechado"), "...com um aviso para a tela");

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
