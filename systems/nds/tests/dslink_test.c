/* Testes do link do DS (dslink.c; F2.1 do plano da conexão do DS): os cenários do link_test do Game Boy, do Color e do GBA (encontro por socket, lockstep, pausa, tempo
 * limite, mensagens inválidas, lixo aleatório) mais os da carga (quadros do Wi-Fi) e do identificador próprio.
 * Não precisa de jogo nem de janela: cada DsLink é usado direto, com sockets Unix de verdade. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "testcompat.h"

#include "game.h"
#include "dslink.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)

static char SOCK[108];
static int g_shm = 1; /* 1: os pares de teste aceitam o tempo pela memória compartilhada (produção); 0: só pelo socket */

/* espelho da página do tempo (DsShm em dslink.c): o teste lê e mexe nela de propósito; o slot 0 é do anfitrião, o 1 do outro lado */
typedef struct { uint32_t magic, version; uint64_t nonce; char pad[48]; struct { _Atomic uint64_t t, nev; _Atomic uint32_t want; char pad[44]; } s[2]; } ShmEspelho;
_Static_assert(sizeof(ShmEspelho) == 192, "espelho da página do tempo");

static void pump(DsLink *a, DsLink *b, int n) {
  for (int i = 0; i < n; i++) { dslink_poll(a, 0); dslink_poll(b, 0); }
}

#ifdef _WIN32
#include <windows.h>
static long long tms(void) { return (long long)GetTickCount64(); }
#else
#include <time.h>
#include <unistd.h>
static long long tms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000; }

/* para a varredura das sobras da página em /dev/shm: cria um arquivo (ou só ajusta o tempo de um que já existe) com a idade pedida, sem seguir links */
static void idade_do_arquivo(const char *p, long idade_s) {
  struct timespec ts[2];
  clock_gettime(CLOCK_REALTIME, &ts[0]);
  ts[0].tv_sec -= idade_s;
  ts[1] = ts[0];
  utimensat(AT_FDCWD, p, ts, AT_SYMLINK_NOFOLLOW);
}
static void faz_arquivo(const char *p, long idade_s) {
  unlink(p);
  int fd = open(p, O_CREAT | O_WRONLY | O_TRUNC, 0600);
  if (fd >= 0) close(fd);
  idade_do_arquivo(p, idade_s);
}
static int existe(const char *p) { struct stat st; return lstat(p, &st) == 0; }
#endif

static void pair(DsLink *a, DsLink *b) {
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  dslink_init(a, "teste", "Jogo A", 1, 2048);
  dslink_init(b, "teste", "Jogo B", 2, 2048);
  dslink_set_shm(a, g_shm); dslink_set_shm(b, g_shm);
  dslink_attach(a, sv[0], 0, true);
  dslink_attach(b, sv[1], 0, false);
  pump(a, b, 6);
}

static int raw_peer(DsLink *l) { /* o outro extremo do par, em estado cru, para mandar mensagens à mão */
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  dslink_init(l, "teste", "Jogo A", 1, 2048);
  dslink_attach(l, sv[0], 0, true);
  return sv[1];
}

static void raw_send(int fd, int type, uint64_t t, uint32_t a, uint32_t b) {
  DsLinkMsg m;
  memset(&m, 0, sizeof m);
  m.magic = DSLINK_MAGIC; m.type = (uint8_t)type; m.version = DSLINK_VERSION; m.t = t; m.a = a; m.b = b;
  snprintf(m.text, sizeof m.text, "Cru");
  if (send(fd, &m, sizeof m, MSG_NOSIGNAL) != (ssize_t)sizeof m) perror("raw_send");
}

static void raw_send_len(int fd, int type, uint64_t t, uint32_t len, const void *payload, size_t npayload, uint32_t magic) {
  unsigned char buf[sizeof(DsLinkMsg) + 64];
  DsLinkMsg m;
  memset(&m, 0, sizeof m);
  m.magic = magic; m.type = (uint8_t)type; m.version = DSLINK_VERSION; m.t = t; m.len = len;
  memcpy(buf, &m, sizeof m);
  if (npayload > 64) npayload = 64;
  if (npayload) memcpy(buf + sizeof m, payload, npayload);
  if (send(fd, buf, sizeof m + npayload, MSG_NOSIGNAL) != (ssize_t)(sizeof m + npayload)) perror("raw_send_len");
}

/* um segundo fio que publica o tempo de `l` depois de `ms`: a campainha só se prova com quem dorme e quem acorda em fios diferentes */
typedef struct { DsLink *l; unsigned ms; uint64_t t; } Pub;
#ifdef _WIN32
static DWORD WINAPI pub_fio(LPVOID p) { Pub *x = (Pub *)p; Sleep(x->ms); dslink_publish(x->l, x->t, true); return 0; }
#define FIO_T HANDLE
#define FIO_INICIA(h, x) ((h) = CreateThread(NULL, 0, pub_fio, (x), 0, NULL))
#define FIO_ESPERA(h) (WaitForSingleObject((h), INFINITE), CloseHandle(h))
#else
#include <pthread.h>
#include <unistd.h>
static void *pub_fio(void *p) { Pub *x = (Pub *)p; usleep(x->ms * 1000u); dslink_publish(x->l, x->t, true); return NULL; }
#define FIO_T pthread_t
#define FIO_INICIA(h, x) pthread_create(&(h), NULL, pub_fio, (x))
#define FIO_ESPERA(h) pthread_join((h), NULL)
#endif

/* as seções que usam um par já conectado: rodam duas vezes, com o tempo pelo socket e pela página compartilhada, e têm de dar o mesmo resultado */
static void secoes_do_par(void) {
  puts("== sincronismo (lockstep)");
  {
    static DsLink a, b;
    pair(&a, &b);
    CHECK(dslink_connected(&a) && dslink_connected(&b) && a.window == 2048, "par de teste conectado, janela de 2048");
    CHECK(!dslink_blocked(&a, 0) && !dslink_blocked(&a, 2047), "no começo cada lado pode andar até W (o par ainda está em 0)");
    CHECK(dslink_blocked(&a, 2048), "no limite W sem notícias do par, para");
    dslink_publish(&b, 3000, true);
    pump(&a, &b, 2);
    CHECK(a.peer_t == 3000 && !dslink_blocked(&a, 5047) && dslink_blocked(&a, 5048), "o par informou 3000: o limite sobe para 3000 + W");
    dslink_publish(&b, 1000, true);
    pump(&a, &b, 2);
    CHECK(a.peer_t == 3000, "o tempo do par nunca anda para trás");
    uint64_t antes = a.sent_t;
    dslink_publish(&a, 500, false);
    CHECK(a.sent_t == antes, "sem passar W/2 desde o último aviso, não manda nada");
    dslink_publish(&a, 1500, false);
    CHECK(a.sent_t == 1500, "passou W/2: informa o tempo");
    CHECK(dslink_time(&a, 100) == 100 && dslink_time(&a, 0) == 0, "o tempo do link conta a partir da conexão");
    dslink_close(&a, NULL); dslink_close(&b, NULL);
  }

  puts("== o instante zero da ligação cai no começo do quadro de vídeo (align)");
  {
    static DsLink a, b;
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
    dslink_init(&a, "teste", "Jogo A", 1, 2048);
    dslink_init(&b, "teste", "Jogo B", 2, 2048);
    dslink_set_shm(&a, g_shm); dslink_set_shm(&b, g_shm);
    a.align = 3000; b.align = 700; /* quanto do quadro de vídeo já tinha passado em cada lado quando o HELLO foi lido */
    dslink_attach(&a, sv[0], 5000, true);
    dslink_attach(&b, sv[1], 9000, false);
    for (int i = 0; i < 6; i++) { dslink_poll(&a, 5000); dslink_poll(&b, 9000); }
    CHECK(dslink_connected(&a) && dslink_connected(&b), "align: o par conecta");
    CHECK(a.base == 2000 && b.base == 8300, "align: a base fica `align` ciclos antes do tempo local em que o HELLO foi lido (o começo do quadro de cada lado)");
    CHECK(dslink_time(&a, 5000) == 3000 && dslink_time(&b, 9000) == 700, "align: o tempo do link de cada lado começa no que já tinha passado do quadro");
    dslink_close(&a, NULL); dslink_close(&b, NULL);
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
    dslink_init(&a, "teste", "Jogo A", 1, 2048);
    dslink_init(&b, "teste", "Jogo B", 2, 2048);
    dslink_set_shm(&a, g_shm); dslink_set_shm(&b, g_shm);
    a.align = 9000; /* mais do que o tempo local: a base para em zero (nunca um tempo negativo) */
    dslink_attach(&a, sv[0], 5000, true);
    dslink_attach(&b, sv[1], 5000, false);
    for (int i = 0; i < 6; i++) { dslink_poll(&a, 5000); dslink_poll(&b, 5000); }
    CHECK(dslink_connected(&a) && a.base == 0 && dslink_time(&a, 5000) == 5000, "align: maior que o tempo local, a base fica em 0");
    dslink_close(&a, NULL); dslink_close(&b, NULL);
  }

  puts("== menu aberto (pausa) e tempo limite");
  {
    static DsLink a, b;
    pair(&a, &b);
    dslink_set_paused(&b, true, 0);
    pump(&a, &b, 2);
    CHECK(a.peer_paused, "o par avisa que abriu o menu");
    a.last_rx_ms -= 3 * DSLINK_TIMEOUT_MS;
    dslink_poll(&a, 0);
    CHECK(dslink_connected(&a), "com o par em pausa, o tempo limite não vale");
    dslink_set_paused(&b, false, 0);
    pump(&a, &b, 2);
    CHECK(!a.peer_paused, "RESUME tira a pausa");
    a.last_rx_ms -= 3 * DSLINK_TIMEOUT_MS;
    dslink_poll(&a, 0);
    CHECK(!dslink_connected(&a) && strstr(a.notice, "No response"), "10 s sem nenhuma mensagem do par: desconecta, com aviso");
    dslink_close(&b, NULL);
  }

  puts("== o outro jogo foi fechado (BYE)");
  {
    static DsLink a, b;
    pair(&a, &b);
    dslink_close(&b, NULL); /* b avisa BYE e fecha o socket */
    dslink_poll(&a, 0);
    CHECK(!dslink_connected(&a) && strstr(a.notice, "was closed"), "BYE: o outro jogo avisou que fechou, e o aviso diz isso (e não só \"conexão encerrada\")");
    dslink_close(&a, NULL);
  }

  puts("== espera pelo par (dslink_wait, com a espera ativa curta)");
  {
    static DsLink a, b;
    pair(&a, &b);
    long long t0 = tms();
    dslink_wait(&a, 150);
    long long vazio = tms() - t0;
    CHECK(vazio >= 100 && vazio < 1000, "sem nada a ler a espera dura o tempo pedido: a espera ativa são µs, depois ela bloqueia (e não gira para sempre nem volta na hora)");
    dslink_send(&b, DSLINK_DATA, 1, 0, 0, 0);
    t0 = tms();
    dslink_wait(&a, 150);
    CHECK(tms() - t0 < 100, "com o que ler já no socket, volta na hora");
    dslink_poll(&a, 0);
    t0 = tms();
    dslink_wait(&a, 0);
    CHECK(tms() - t0 < 100, "com 0 ms não espera nada");
    dslink_close(&b, NULL);
    dslink_close(&a, NULL);
  }

  puts("== idioma dos avisos e do título da janela");
  {
    static DsLink a, b;
    char st[120];
    pair(&a, &b);
    CHECK(a.lang == LANG_EN && !strcmp(dslink_status(&a, st, sizeof st), "connected to Jogo B"), "o título da conexão é em inglês por padrão: connected to Jogo B");
    a.lang = LANG_PT;
    CHECK(!strcmp(dslink_status(&a, st, sizeof st), "conectado com Jogo B"), "...e em português quando a língua é a do menu: conectado com Jogo B");
    dslink_set_paused(&b, true, 0);
    pump(&a, &b, 2);
    CHECK(!strcmp(dslink_status(&a, st, sizeof st), "conectado com Jogo B (menu aberto)"), "o par com o menu aberto, em português");
    a.lang = LANG_EN;
    CHECK(!strcmp(dslink_status(&a, st, sizeof st), "connected to Jogo B (menu open)"), "...e em inglês");
    dslink_set_paused(&b, false, 0);
    pump(&a, &b, 2);
    dslink_close(&b, NULL);
    pump(&a, &b, 4);
    CHECK(!dslink_connected(&a) && strstr(a.notice, "The other game was closed"), "o aviso de queda em inglês: The other game was closed");
    CHECK(strstr(dslink_status(&a, st, sizeof st), "another game") != NULL, "...e o título volta a procurar o outro jogo, em inglês");
    a.lang = LANG_PT;
    CHECK(strstr(dslink_status(&a, st, sizeof st), "outro jogo") != NULL && strstr(dslink_status(&a, st, sizeof st), "another") == NULL, "...e em português");
    pair(&a, &b);
    a.lang = LANG_PT;
    dslink_close(&b, NULL);
    pump(&a, &b, 4);
    CHECK(!dslink_connected(&a) && strstr(a.notice, "O outro jogo foi fechado"), "o mesmo aviso de queda em português: O outro jogo foi fechado");
    dslink_close(&a, NULL);
  }

  puts("== mensagens do aparelho");
  {
    static DsLink a, b;
    pair(&a, &b);
    for (int i = 0; i < 5; i++) dslink_send(&b, DSLINK_DATA + 3, 100 + i, (uint32_t)i, 0, 0);
    pump(&a, &b, 2);
    DsLinkMsg m;
    int ordem = 1;
    for (int i = 0; i < 5; i++) ordem &= dslink_pop(&a, &m, NULL) && m.a == (uint32_t)i && m.type == DSLINK_DATA + 3 && m.t == (uint64_t)(100 + i);
    CHECK(ordem && !dslink_pop(&a, &m, NULL), "as mensagens do aparelho chegam na ordem, na fila");
    CHECK(a.peer_t == 104, "elas também adiantam o tempo do par");
    for (int i = 0; i < DSLINK_QUEUE + 1; i++) dslink_send(&b, DSLINK_DATA, (uint64_t)i, 0, 0, 0);
    pump(&a, &b, 2);
    CHECK(!dslink_connected(&a) && strstr(a.notice, "queue full"), "fila cheia (o aparelho não consome): derruba a conexão em vez de perder evento");
    dslink_close(&b, NULL);
  }

}

int main(void) {
  snprintf(SOCK, sizeof SOCK, PN_TMP GAME_BIN "_dslink_test_%d.sock", (int)getpid());
  unlink(SOCK);

  puts("== encontro por socket");
  {
    static DsLink a, b, c;
    dslink_init(&a, "teste", "Jogo A", 1, 2048); dslink_set_path(&a, SOCK);
    dslink_init(&b, "teste", "Jogo B", 2, 2048); dslink_set_path(&b, SOCK);
    dslink_init(&c, "teste", "Jogo C", 3, 2048); dslink_set_path(&c, SOCK);
    dslink_enable(&a, true); dslink_poll(&a, 0);
    CHECK(a.state == DSLINK_LISTENING && a.lfd >= 0, "a primeira janela abre o ponto de encontro e fica esperando");
    struct stat st;
    CHECK(stat(SOCK, &st) == 0 && S_ISSOCK(st.st_mode), "o arquivo do socket existe");
    dslink_enable(&b, true); dslink_poll(&b, 0);
    pump(&a, &b, 8);
    CHECK(dslink_connected(&a) && dslink_connected(&b), "a segunda janela se conecta: as duas ficam conectadas");
    CHECK(!strcmp(a.peer_name, "Jogo B") && !strcmp(b.peer_name, "Jogo A") && a.peer_profile == 2 && b.peer_profile == 1, "cada uma sabe o nome e o perfil do outro");
    CHECK(a.host && !b.host, "quem abriu o ponto de encontro é o anfitrião (pai do cabo); quem se conectou é o outro");
    CHECK(a.notice_new && strstr(a.notice, "Connected to Jogo B"), "o aviso de conexão está pronto para a tela");
    dslink_enable(&c, true); dslink_poll(&c, 0);
    for (long long t0 = tms(); tms() - t0 < 40;) {} /* com o tempo pela página o anfitrião só olha o ponto de encontro a cada 20 ms */
    pump(&a, &c, 8); dslink_poll(&b, 0);
    CHECK(!dslink_connected(&c) && strstr(c.notice, "busy") && strstr(c.notice, "Jogo B"), "uma terceira janela recebe BUSY, com o nome de quem já está conectado");
    CHECK(dslink_connected(&a) && dslink_connected(&b), "...e o par original não é afetado");
    dslink_enable(&c, false);
    dslink_close(&b, NULL);
    pump(&a, &b, 4);
    CHECK(!dslink_connected(&a) && a.state == DSLINK_LISTENING, "quando o par sai, a que abriu o ponto de encontro volta a esperar");
    dslink_enable(&a, false);
    CHECK(stat(SOCK, &st) != 0, "desligar a conexão apaga o arquivo do socket");
    dslink_enable(&b, false);
  }

  puts("== caminho do ponto de encontro longo demais");
  {
    static DsLink a, b;
    char longo1[200], longo2[200];
    memset(longo1, 'x', sizeof longo1); memcpy(longo1, PN_TMP, strlen(PN_TMP)); longo1[sizeof longo1 - 1] = 0;
    memcpy(longo2, longo1, sizeof longo2); longo2[sizeof longo2 - 2] = 'y'; /* só o fim difere: truncado, os dois virariam o mesmo socket */
    dslink_init(&a, "teste", "Jogo A", 1, 2048); dslink_set_path(&a, longo1);
    dslink_init(&b, "teste", "Jogo B", 2, 2048); dslink_set_path(&b, longo2);
    dslink_enable(&a, true); dslink_poll(&a, 0);
    dslink_enable(&b, true); dslink_poll(&b, 0);
    CHECK(a.path_bad && b.path_bad && a.state == DSLINK_OFF && b.state == DSLINK_OFF && a.lfd < 0 && b.lfd < 0, "caminho que não cabe no sun_path (108 bytes) é recusado, em vez de truncado");
    CHECK(strstr(a.notice, "too long") && !dslink_connected(&a) && !dslink_connected(&b), "o aviso diz o motivo e as duas janelas não se conectam por engano");
    dslink_enable(&a, false); dslink_enable(&b, false);
    {
      static DsLink c;
      char p107[108], p108[109];
      memset(p107, 'p', 107); p107[107] = 0;
      memset(p108, 'p', 108); p108[108] = 0;
      dslink_init(&c, "teste", "Jogo C", 3, 2048);
      dslink_set_path(&c, p107);
      CHECK(!c.path_bad && strlen(c.path) == 107, "107 caracteres cabem no sun_path (108 com o zero final)");
      dslink_set_path(&c, p108);
      CHECK(c.path_bad && c.path[0] == 0, "108 caracteres já não cabem: recusado e sem caminho guardado");
    }
  }

#if PN_DIR_PERMS /* a pasta do ponto de encontro (XDG_RUNTIME_DIR, modo 0700) é do Linux; no Windows o link.c usa a pasta do perfil */
  puts("== pasta do ponto de encontro");
  {
    static DsLink a;
    char base[100], dir[140];
    snprintf(base, sizeof base, PN_TMP GAME_BIN "_xdg_%d", (int)getpid());
    snprintf(dir, sizeof dir, "%s/rom-capsule", base);
    mkdir(base, 0700);
    mkdir(dir, 0755); /* aberta para outros usuários: o ponto de encontro não pode ficar ali */
    setenv("XDG_RUNTIME_DIR", base, 1);
    dslink_init(&a, "teste", "Jogo A", 1, 2048);
    dslink_enable(&a, true); dslink_poll(&a, 0);
    CHECK(a.state == DSLINK_OFF && a.lfd < 0 && strstr(a.notice, "unsafe"), "pasta com permissão aberta (0755) é recusada: nenhum socket é criado ali");
    chmod(dir, 0700);
    dslink_init(&a, "teste", "Jogo A", 1, 2048);
    dslink_enable(&a, true); dslink_poll(&a, 0);
    CHECK(a.state == DSLINK_LISTENING && strstr(a.path, base) && strstr(a.path, "dslink-teste.sock"), "com a pasta só do usuário (0700), o ponto de encontro abre no XDG_RUNTIME_DIR");
    dslink_enable(&a, false);
    unsetenv("XDG_RUNTIME_DIR");
    rmdir(dir); rmdir(base);
  }

#else
  puts("ignorado: pasta do ponto de encontro com permissões POSIX (XDG_RUNTIME_DIR) não existe no Windows");
#endif

  puts("== arquivo velho do ponto de encontro");
  {
    static DsLink a;
    int s = socket(AF_UNIX, SOCK_SEQPACKET, 0);
    struct sockaddr_un ad;
    memset(&ad, 0, sizeof ad); ad.sun_family = AF_UNIX; snprintf(ad.sun_path, sizeof ad.sun_path, "%s", SOCK);
    bind(s, (struct sockaddr *)&ad, sizeof ad); PN_SOCK_CLOSE(s); /* sobra de uma janela que fechou sem limpar: o arquivo fica, ninguém escuta */
    dslink_init(&a, "teste", "Jogo A", 1, 2048); dslink_set_path(&a, SOCK);
    dslink_enable(&a, true); dslink_poll(&a, 0);
    CHECK(a.state == DSLINK_LISTENING, "um socket sem ninguém escutando é apagado e a janela vira a que espera");
    dslink_enable(&a, false);
  }

  g_shm = 0; puts("##### o tempo pelo socket (sem a página compartilhada)"); secoes_do_par();
  g_shm = 1; puts("##### o tempo pela memória compartilhada (como na produção)"); secoes_do_par();

  puts("== mensagens inválidas do outro lado");
  {
    static DsLink a;
    int fd = raw_peer(&a);
    raw_send(fd, DSLINK_HELLO, 0, 7, 0);
    dslink_poll(&a, 0);
    CHECK(dslink_connected(&a) && a.peer_profile == 7, "HELLO cru é aceito");
    raw_send(fd, DSLINK_HELLO, 0, 7, 0);
    dslink_poll(&a, 0);
    CHECK(!dslink_connected(&a), "HELLO repetido derruba a conexão");
    PN_SOCK_CLOSE(fd);
    dslink_close(&a, NULL);

    fd = raw_peer(&a);
    raw_send(fd, DSLINK_HELLO, 0, 1, 0);
    dslink_poll(&a, 0);
    char curto[10] = {1, 2, 3};
    send(fd, curto, sizeof curto, MSG_NOSIGNAL);
    dslink_poll(&a, 0);
#ifdef _WIN32
    /* SOCK_STREAM não preserva fronteiras: 10 bytes ficam à espera do resto da mensagem (o tempo limite de 10 s cobre o par que trava); completada com lixo, ela é inválida */
    CHECK(dslink_connected(&a), "(Windows, fluxo) mensagem curta espera o resto, sem derrubar a conexão");
    { char resto[sizeof(DsLinkMsg)]; memset(resto, 0xEE, sizeof resto); send(fd, resto, sizeof(DsLinkMsg) - sizeof curto, 0); dslink_poll(&a, 0); }
#endif
    CHECK(!dslink_connected(&a) && strstr(a.notice, "Invalid"), "mensagem truncada derruba a conexão");
    PN_SOCK_CLOSE(fd); dslink_close(&a, NULL);

    fd = raw_peer(&a);
    raw_send(fd, DSLINK_HELLO, 0, 1, 0);
    dslink_poll(&a, 0);
    char gigante[200];
    memset(gigante, 0x41, sizeof gigante);
    send(fd, gigante, sizeof gigante, MSG_NOSIGNAL);
    dslink_poll(&a, 0);
    CHECK(!dslink_connected(&a), "mensagem maior que o formato derruba a conexão");
    PN_SOCK_CLOSE(fd); dslink_close(&a, NULL);

    fd = raw_peer(&a);
    DsLinkMsg ruim;
    memset(&ruim, 0, sizeof ruim);
    ruim.magic = 0x12345678; ruim.type = DSLINK_HELLO; ruim.version = DSLINK_VERSION;
    send(fd, &ruim, sizeof ruim, MSG_NOSIGNAL);
    dslink_poll(&a, 0);
    CHECK(!dslink_connected(&a), "magia errada: recusada");
    PN_SOCK_CLOSE(fd); dslink_close(&a, NULL);

    fd = raw_peer(&a);
    raw_send(fd, DSLINK_HELLO, 0, 1, 0);
    raw_send(fd, 9, 0, 0, 0); /* tipo reservado, que não é do aparelho */
    dslink_poll(&a, 0);
    CHECK(!dslink_connected(&a), "tipo de mensagem desconhecido derruba a conexão");
    PN_SOCK_CLOSE(fd); dslink_close(&a, NULL);

    fd = raw_peer(&a);
    raw_send(fd, DSLINK_BYE, 0, 0, 0);
    dslink_poll(&a, 0);
    PN_SOCK_CLOSE(fd);
    CHECK(!dslink_connected(&a), "BYE antes do HELLO também só fecha");
    dslink_close(&a, NULL);
  }

  puts("== carga (quadros do Wi-Fi)");
  {
    static DsLink a, b;
    static uint8_t buf[DSLINK_MAX_PAYLOAD], got[DSLINK_MAX_PAYLOAD];
    pair(&a, &b);
    for (int i = 0; i < DSLINK_MAX_PAYLOAD; i++) buf[i] = (uint8_t)(i * 7 + 3);
    DsLinkMsg m;
    const uint32_t tam[] = {0, 1, 2, 100, 2376, DSLINK_MAX_PAYLOAD};
    int ok = 1;
    for (size_t k = 0; k < sizeof tam / sizeof *tam; k++) {
      ok &= dslink_send_payload(&b, DSLINK_DATA + 1, 200 + k, 11, 22, 33, buf, tam[k]);
      pump(&a, &b, 2);
      memset(got, 0, sizeof got);
      ok &= dslink_pop(&a, &m, got) && m.len == tam[k] && m.a == 11 && m.b == 22 && m.c == 33 && m.t == 200 + k && !memcmp(got, buf, tam[k]);
    }
    CHECK(ok, "cargas de 0, 1, 2, 100, 2.376 e 4.096 bytes chegam inteiras, com os argumentos e o tempo");
    CHECK(!dslink_send_payload(&b, DSLINK_DATA, 1, 0, 0, 0, buf, DSLINK_MAX_PAYLOAD + 1) && dslink_connected(&b), "carga de 4.097 bytes é recusada por quem manda, sem derrubar a conexão");
    CHECK(!dslink_send_payload(&b, DSLINK_TIME, 1, 0, 0, 0, buf, 8) && dslink_connected(&b), "carga numa mensagem de controle é recusada por quem manda");
    dslink_send_payload(&b, DSLINK_DATA, 300, 1, 0, 0, buf, 500);
    dslink_publish(&b, 400, true);
    dslink_send_payload(&b, DSLINK_DATA, 450, 2, 0, 0, buf + 9, 700);
    pump(&a, &b, 2);
    ok = dslink_pop(&a, &m, got) && m.a == 1 && m.len == 500 && !memcmp(got, buf, 500);
    ok &= dslink_pop(&a, &m, got) && m.a == 2 && m.len == 700 && !memcmp(got, buf + 9, 700);
    CHECK(ok && a.peer_t == 450 && !dslink_pop(&a, &m, got), "cargas intercaladas com o TIME chegam na ordem e o tempo do par anda");
    dslink_send_payload(&b, DSLINK_DATA, 500, 0, 0, 0, buf, 40);
    pump(&a, &b, 2);
    CHECK(dslink_pop(&a, &m, NULL) && m.len == 40 && !dslink_pop(&a, &m, NULL), "a carga pode ser descartada (data = NULL) e o próximo evento não se confunde");
    for (int i = 0; i < DSLINK_QUEUE + 1; i++) dslink_send_payload(&b, DSLINK_DATA, 600 + (uint64_t)i, 0, 0, 0, buf, 16);
    pump(&a, &b, 2);
    CHECK(!dslink_connected(&a) && strstr(a.notice, "queue full"), "fila cheia de eventos com carga: derruba a conexão em vez de perder evento");
    dslink_close(&b, NULL);

    static DsLink c;
    int fd = raw_peer(&c);
    raw_send(fd, DSLINK_HELLO, 0, 1, 0);
    dslink_poll(&c, 0);
    raw_send_len(fd, DSLINK_DATA, 5, DSLINK_MAX_PAYLOAD + 1, NULL, 0, DSLINK_MAGIC);
    dslink_poll(&c, 0);
    CHECK(!dslink_connected(&c) && strstr(c.notice, "Invalid"), "comprimento anunciado acima de 4.096 derruba a conexão");
    PN_SOCK_CLOSE(fd); dslink_close(&c, NULL);

    fd = raw_peer(&c);
    raw_send(fd, DSLINK_HELLO, 0, 1, 0);
    dslink_poll(&c, 0);
    raw_send_len(fd, DSLINK_TIME, 5, 4, buf, 4, DSLINK_MAGIC);
    dslink_poll(&c, 0);
    CHECK(!dslink_connected(&c), "carga numa mensagem de controle, vinda do outro lado, derruba a conexão");
    PN_SOCK_CLOSE(fd); dslink_close(&c, NULL);

    fd = raw_peer(&c);
    raw_send(fd, DSLINK_HELLO, 0, 1, 0);
    dslink_poll(&c, 0);
    raw_send_len(fd, DSLINK_DATA, 5, 0, NULL, 0, 0x4E4C4B50 /* "PKLN": o identificador do link do Game Boy, do Color e do GBA */);
    dslink_poll(&c, 0);
    CHECK(!dslink_connected(&c), "uma mensagem do link de GB, GBC e GBA (outro identificador) é recusada");
    PN_SOCK_CLOSE(fd); dslink_close(&c, NULL);
#ifndef _WIN32
    /* SEQPACKET entrega um registro por vez, então um registro com o tamanho diferente do anunciado é inválido na hora (no fluxo do Windows ele ficaria esperando o resto) */
    fd = raw_peer(&c);
    raw_send(fd, DSLINK_HELLO, 0, 1, 0);
    dslink_poll(&c, 0);
    raw_send_len(fd, DSLINK_DATA, 5, 60, buf, 30, DSLINK_MAGIC);
    dslink_poll(&c, 0);
    CHECK(!dslink_connected(&c), "registro menor que o comprimento anunciado derruba a conexão");
    PN_SOCK_CLOSE(fd); dslink_close(&c, NULL);
#endif
  }

  puts("== tempo pela memória compartilhada");
  {
    static DsLink a, b;
    g_shm = 1;
    pair(&a, &b);
    CHECK(a.shm_on && b.shm_on && a.shm && b.shm && !a.shm_offered, "o anfitrião oferece a página, o outro abre e responde: os dois passam a usar a página");
    CHECK(a.shm_name[0] == 0, "o arquivo da página (Linux) já foi apagado depois que o outro lado abriu");
    ShmEspelho *p = (ShmEspelho *)a.shm;
    char lixo[sizeof(DsLinkMsg) + 16];
    while (recv(a.fd, lixo, sizeof lixo, MSG_DONTWAIT) > 0) {} /* o que sobrou da negociação */
    dslink_publish(&b, 3000, true);
    CHECK(recv(a.fd, lixo, sizeof lixo, MSG_DONTWAIT) <= 0, "publicar o tempo não manda nada pelo socket");
    CHECK(atomic_load(&p->s[1].t) == 3000, "o tempo publicado está na página, no slot de quem publicou");
    dslink_poll(&a, 0);
    CHECK(a.peer_t == 3000 && !dslink_blocked(&a, 5047) && dslink_blocked(&a, 5048), "quem lê adota o tempo da página: o limite sobe para 3000 + W");
    dslink_publish(&b, 1000, true);
    dslink_poll(&a, 0);
    CHECK(a.peer_t == 3000, "o tempo do par nunca anda para trás");
    dslink_publish(&a, 100, false);
    CHECK(a.sent_t == 0, "na página o aviso só sai a cada W/4 (512), não a cada chamada");
    dslink_publish(&a, 600, false);
    CHECK(a.sent_t == 600 && atomic_load(&p->s[0].t) == 600, "passou W/4: informa o tempo na página");

    /* o evento do aparelho vai pelo socket, o tempo pela página: o tempo só vale depois de o evento ter sido lido */
    DsLinkMsg m;
    dslink_send(&b, DSLINK_DATA + 1, 4000, 7, 0, 0);
    dslink_publish(&b, 9000, true);
    dslink_poll(&a, 0);
    CHECK(a.peer_t == 9000 && dslink_pop(&a, &m, NULL) && m.a == 7, "um evento mandado antes do tempo está na fila quando o tempo é adotado");
    atomic_store(&p->s[1].nev, a.rx_events + 1); /* a página anuncia uma mensagem que ainda não chegou ao socket */
    atomic_store(&p->s[1].t, 20000);
    dslink_poll(&a, 0);
    CHECK(a.peer_t == 9000 && a.force_recv, "mensagem anunciada e ainda não lida: o tempo novo NÃO é adotado (senão passaria do instante do evento)");
    atomic_store(&p->s[1].nev, a.rx_events); /* chegou (ou foi um engano): o tempo vale */
    dslink_poll(&a, 0);
    CHECK(a.peer_t == 20000, "com tudo lido, o tempo da página é adotado");

    /* a espera: sem novidade dorme no socket com a campainha armada; com novidade volta na hora */
    long long t0 = tms();
    dslink_wait(&a, 150);
    CHECK(tms() - t0 >= 100 && tms() - t0 < 1000 && atomic_load(&p->s[0].want) == 0, "sem novidade a espera dura o tempo pedido e desarma a campainha ao acordar");
    dslink_publish(&b, 30000, true);
    t0 = tms();
    dslink_wait(&a, 150);
    CHECK(tms() - t0 < 100, "com o tempo do par já novo na página, volta na hora");
    dslink_poll(&a, 0);
    /* a campainha: quem publica e vê o par dormindo manda um TIME pelo socket, uma vez só */
    atomic_store(&p->s[0].want, 1);
    dslink_publish(&b, 40000, true);
    CHECK(recv(a.fd, lixo, sizeof lixo, MSG_DONTWAIT) >= (int)sizeof(DsLinkMsg) && atomic_load(&p->s[0].want) == 0, "o par dormia: quem publica toca a campainha e a desarma");
    dslink_publish(&b, 41000, true);
    CHECK(recv(a.fd, lixo, sizeof lixo, MSG_DONTWAIT) <= 0, "com a campainha desarmada, publicar de novo não manda nada");
    dslink_poll(&a, 0);
    CHECK(a.peer_t == 41000, "o tempo segue valendo depois da campainha");

    /* pausa e adeus continuam pelo socket e são vistos mesmo sem o tempo andar */
    dslink_set_paused(&b, true, 50000);
    dslink_poll(&a, 0);
    CHECK(a.peer_paused, "a pausa chega mesmo com o tempo parado (a contagem de mensagens da página avisa)");
    dslink_set_paused(&b, false, 50000);
    dslink_poll(&a, 0);
    CHECK(!a.peer_paused, "e a retomada também");
    dslink_close(&b, NULL);
    dslink_poll(&a, 0);
    CHECK(!dslink_connected(&a) && strstr(a.notice, "was closed") && a.shm == NULL && !a.shm_on, "o adeus chega e a página é solta");
    dslink_close(&a, NULL);
  }

  puts("== o tempo pela página: quem não sabe, recusa ou some");
  {
    static DsLink a, b;
    g_shm = 1;
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
    dslink_init(&a, "teste", "Jogo A", 1, 2048);
    dslink_init(&b, "teste", "Jogo B", 2, 2048);
    dslink_set_shm(&b, 0);
    dslink_attach(&a, sv[0], 0, true); dslink_attach(&b, sv[1], 0, false);
    pump(&a, &b, 8);
    CHECK(dslink_connected(&a) && dslink_connected(&b) && !a.shm_on && !b.shm_on && !a.shm && !b.shm && !a.shm_offered, "um lado que não aceita o canal: os dois seguem pelo socket, sem nada pendente");
    dslink_publish(&b, 3000, true);
    pump(&a, &b, 2);
    CHECK(a.peer_t == 3000, "e o tempo anda pelo socket como antes");
    dslink_close(&a, NULL); dslink_close(&b, NULL);

    DsLink *l = &a;
    int fd = raw_peer(l);
    raw_send(fd, DSLINK_HELLO, 0, 2, 0); /* um par antigo: HELLO com b = 0 não sabe usar a página */
    dslink_poll(l, 0);
    CHECK(dslink_connected(l) && !l->shm && !l->shm_offered, "um HELLO sem o bit da página: nenhuma oferta");
    dslink_close(l, NULL); PN_SOCK_CLOSE(fd);

    fd = raw_peer(l);
    raw_send(fd, DSLINK_HELLO, 0, 2, 1); /* sabe usar: o anfitrião oferece */
    dslink_poll(l, 0);
    CHECK(dslink_connected(l) && l->shm && l->shm_offered, "um HELLO com o bit da página: o anfitrião cria a página e oferece");
    uint64_t nonce = 0;
    DsLinkMsg om;
    while (recv(fd, (char *)&om, sizeof om, 0) == (int)sizeof om) if (om.type == DSLINK_SHM && om.a == 1) nonce = om.t; /* o nome da oferta */
    CHECK(nonce != 0, "a oferta chegou ao par, com o nome da página");
    raw_send(fd, DSLINK_SHM, nonce + 1, 2, 0); /* aceite com o nome trocado: não é resposta a esta oferta, é ignorado */
    dslink_poll(l, 0);
    CHECK(l->shm_offered && !l->shm_on, "um aceite com outro nome não liga o canal");
    raw_send(fd, DSLINK_SHM, nonce, 0, 0); /* recusa de verdade */
    dslink_poll(l, 0);
    CHECK(dslink_connected(l) && !l->shm && !l->shm_on && !l->shm_offered, "o par recusou: a página é solta e a conexão segue pelo socket");
    raw_send(fd, DSLINK_SHM, 1, 2, 0); /* aceite que ninguém pediu */
    raw_send(fd, DSLINK_SHM, 1, 1, 0); /* oferta a quem é anfitrião */
    dslink_poll(l, 0);
    CHECK(dslink_connected(l) && !l->shm && !l->shm_on, "aceite sem oferta e oferta ao anfitrião são ignorados, sem derrubar nem ligar o canal");
    dslink_close(l, NULL); PN_SOCK_CLOSE(fd);
  }

#ifndef _WIN32
  puts("== sobras da página em /dev/shm (anfitrião morto entre criar o arquivo e receber o aceite)");
  {
    struct stat sd;
    if (stat("/dev/shm", &sd) != 0 || !S_ISDIR(sd.st_mode)) puts("sem /dev/shm neste sistema: seção pulada");
    else {
      static DsLink a, b;
      g_shm = 1;
      unsigned uid = (unsigned)getuid();
      char velho1[96], velho2[96], recente[96], quase[96], outrouid[96], comprido[96], naohex[96], elo[96], pasta[96], estranho[96], alvo[96];
      snprintf(velho1, sizeof velho1, "/dev/shm/rom-capsule-dslink-%u-00000000deadbe01", uid);
      snprintf(velho2, sizeof velho2, "/dev/shm/rom-capsule-dslink-%u-00000000deadbe02", uid);
      snprintf(recente, sizeof recente, "/dev/shm/rom-capsule-dslink-%u-00000000deadbe03", uid);
      snprintf(quase, sizeof quase, "/dev/shm/rom-capsule-dslink-%u-00000000deadbe04", uid);
      snprintf(outrouid, sizeof outrouid, "/dev/shm/rom-capsule-dslink-%u-00000000deadbe05", uid + 1);
      snprintf(comprido, sizeof comprido, "/dev/shm/rom-capsule-dslink-%u-00000000deadbe06x", uid);
      snprintf(naohex, sizeof naohex, "/dev/shm/rom-capsule-dslink-%u-zzzzzzzzzzzzzzzz", uid);
      snprintf(elo, sizeof elo, "/dev/shm/rom-capsule-dslink-%u-00000000deadbe07", uid);
      snprintf(pasta, sizeof pasta, "/dev/shm/rom-capsule-dslink-%u-00000000deadbe08", uid);
      snprintf(estranho, sizeof estranho, "/dev/shm/rom-capsule-outra-coisa-%u", uid);
      snprintf(alvo, sizeof alvo, "/dev/shm/rom-capsule-teste-alvo-%u", uid);
      faz_arquivo(velho1, 120); faz_arquivo(velho2, 3600);
      faz_arquivo(recente, 0); faz_arquivo(quase, 20);
      faz_arquivo(outrouid, 3600); faz_arquivo(comprido, 3600); faz_arquivo(naohex, 3600);
      faz_arquivo(estranho, 3600); faz_arquivo(alvo, 3600);
      unlink(elo);
      if (symlink(alvo, elo) == 0) idade_do_arquivo(elo, 3600);
      rmdir(pasta);
      if (mkdir(pasta, 0700) == 0) idade_do_arquivo(pasta, 3600);

      pair(&a, &b);
      CHECK(a.shm_on && b.shm_on, "com sobras em /dev/shm a oferta e o aceite da página funcionam como sempre");
      CHECK(!existe(velho1) && !existe(velho2), "as páginas órfãs (nome desta ferramenta, do meu usuário, paradas há mais de 30 s) são varridas na oferta");
      CHECK(existe(recente) && existe(quase), "uma página recente (de outra janela abrindo agora) NÃO é apagada");
      CHECK(existe(outrouid), "uma página de outro usuário (outro uid no nome) não é tocada");
      CHECK(existe(comprido) && existe(naohex), "nome parecido mas que a ferramenta não gera (letra a mais, dígitos que não são hexadecimais) não é tocado");
      CHECK(existe(elo) && existe(alvo), "um link simbólico com o nome da página não é apagado, nem o arquivo para onde ele aponta");
      CHECK(existe(pasta), "uma pasta com o nome da página não é tocada");
      CHECK(existe(estranho), "arquivo de outro nome no mesmo prefixo geral não é tocado");
      dslink_close(&a, NULL); dslink_close(&b, NULL);
      unlink(recente); unlink(quase); unlink(outrouid); unlink(comprido); unlink(naohex); unlink(elo); rmdir(pasta); unlink(estranho); unlink(alvo);
    }
  }
#endif

  puts("== a campainha com dois fios e o par que some sem avisar");
  {
    static DsLink a, b;
    g_shm = 1;
    pair(&a, &b);
    char lixo[sizeof(DsLinkMsg) + 16];
    while (recv(a.fd, lixo, sizeof lixo, MSG_DONTWAIT) > 0) {}
    static Pub x;
    x.l = &b; x.ms = 80; x.t = 5000;
    FIO_T h;
    FIO_INICIA(h, &x);
    long long t0 = tms();
    while (a.peer_t < 5000 && tms() - t0 < 4000) { dslink_wait(&a, 2000); dslink_poll(&a, 0); }
    long long dt = tms() - t0;
    FIO_ESPERA(h);
    CHECK(a.peer_t == 5000 && dt < 1000, "o par publicou de outro fio: quem dormia no poll acorda pela campainha, bem antes dos 2000 ms pedidos");
    dslink_close(&a, NULL); dslink_close(&b, NULL);

    pair(&a, &b);
    PN_SOCK_CLOSE(b.fd); b.fd = -1; /* o outro jogo some (fechou o socket sem avisar, como um processo que morre) */
    for (long long t1 = tms(); tms() - t1 < 40;) {}
    dslink_poll(&a, 0);
    CHECK(!dslink_connected(&a) && a.shm == NULL, "mesmo com o tempo pela página, a conexão que some é notada pela leitura periódica do socket");
    dslink_close(&b, "fim"); dslink_close(&a, NULL);
  }

  puts("== lixo aleatório (fuzz com semente fixa)");
  {
    static DsLink a;
    uint64_t rs = 88172645463325252ull;
    int sobreviveu = 1;
    for (int rodada = 0; rodada < 300; rodada++) {
      int fd = raw_peer(&a);
      raw_send(fd, DSLINK_HELLO, 0, 1, 0);
      for (int k = 0; k < 20; k++) {
        union { DsLinkMsg m; uint8_t raw[2 * sizeof(DsLinkMsg)]; } u; /* o dobro do tamanho: dá para mandar mensagens maiores que o formato */
        for (size_t i = 0; i < sizeof u.raw; i++) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; u.raw[i] = (uint8_t)(rs >> 24); }
        if (rs & 1) { u.m.magic = DSLINK_MAGIC; u.m.version = DSLINK_VERSION; }
        if (rs & 2) u.m.type = (uint8_t)(rs % 40);
        size_t len = (rs & 4) ? sizeof u.m : (size_t)(rs % (sizeof u.raw + 1));
        send(fd, &u.m, len, MSG_NOSIGNAL | MSG_DONTWAIT);
      }
      dslink_poll(&a, (uint64_t)rodada * 100);
      DsLinkMsg out;
      while (dslink_pop(&a, &out, NULL)) {}
      if (a.qn < 0 || a.qn > DSLINK_QUEUE) sobreviveu = 0;
      PN_SOCK_CLOSE(fd);
      dslink_close(&a, NULL);
    }
    CHECK(sobreviveu, "300 rodadas de lixo: nenhuma derrubou o programa nem estragou a fila");
  }

  unlink(SOCK);
  printf(fails ? "\n%d FALHA(S)\n" : "\ntodos os testes passaram\n", fails);
  return fails != 0;
}
