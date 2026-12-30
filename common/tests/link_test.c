/* Testes da camada de conexão entre janelas (link.c): encontro por socket, lockstep, pausa, tempo limite e mensagens inválidas.
 * Não precisa de jogo nem de janela: cada Link é usado direto, com sockets Unix de verdade. */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "testcompat.h"

#include "game.h"
#include "link.h"

static int fails;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FALHOU: %s\n", msg); fails++; } else printf("ok: %s\n", msg); } while (0)

static char SOCK[108];

static void pump(Link *a, Link *b, int n) {
  for (int i = 0; i < n; i++) { link_poll(a, 0); link_poll(b, 0); }
}

static void pair(Link *a, Link *b) {
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  link_init(a, "teste", "Jogo A", 1, 2048);
  link_init(b, "teste", "Jogo B", 2, 2048);
  link_attach(a, sv[0], 0, true);
  link_attach(b, sv[1], 0, false);
  pump(a, b, 6);
}

static int raw_peer(Link *l) { /* o outro extremo do par, em estado cru, para mandar mensagens à mão */
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  link_init(l, "teste", "Jogo A", 1, 2048);
  link_attach(l, sv[0], 0, true);
  return sv[1];
}

static void raw_send(int fd, int type, uint64_t t, uint32_t a, uint32_t b) {
  LinkMsg m;
  memset(&m, 0, sizeof m);
  m.magic = LINK_MAGIC; m.type = (uint8_t)type; m.version = LINK_VERSION; m.t = t; m.a = a; m.b = b;
  snprintf(m.text, sizeof m.text, "Cru");
  if (send(fd, &m, sizeof m, MSG_NOSIGNAL) != (ssize_t)sizeof m) perror("raw_send");
}

/* rede local, no próprio computador: a escuta na porta e b conecta nela (o papel vem do ambiente, lido a cada volta) */
static void lan_turn(Link *a, Link *b) {
  char h[16], c[16];
  int port = 21000 + (int)getpid() % 20000;
  snprintf(h, sizeof h, "H:%d", port); snprintf(c, sizeof c, "C:%d", port);
  if (a) { setenv("POKE_LAN_DIRECT", h, 1); link_poll(a, 0); }
  if (b) { setenv("POKE_LAN_DIRECT", c, 1); link_poll(b, 0); }
}

int main(void) {
  snprintf(SOCK, sizeof SOCK, PN_TMP GAME_BIN "_link_test_%d.sock", (int)getpid());
  unlink(SOCK);

  puts("== encontro por socket");
  {
    static Link a, b, c;
    link_init(&a, "teste", "Jogo A", 1, 2048); link_set_path(&a, SOCK);
    link_init(&b, "teste", "Jogo B", 2, 2048); link_set_path(&b, SOCK);
    link_init(&c, "teste", "Jogo C", 3, 2048); link_set_path(&c, SOCK);
    link_enable(&a, true); link_poll(&a, 0);
    CHECK(a.state == LINK_LISTENING && a.lfd >= 0, "a primeira janela abre o ponto de encontro e fica esperando");
    struct stat st;
    CHECK(stat(SOCK, &st) == 0 && S_ISSOCK(st.st_mode), "o arquivo do socket existe");
    link_enable(&b, true); link_poll(&b, 0);
    pump(&a, &b, 8);
    CHECK(link_connected(&a) && link_connected(&b), "a segunda janela se conecta: as duas ficam conectadas");
    CHECK(!strcmp(a.peer_name, "Jogo B") && !strcmp(b.peer_name, "Jogo A") && a.peer_profile == 2 && b.peer_profile == 1, "cada uma sabe o nome e o perfil do outro");
    CHECK(a.host && !b.host, "quem abriu o ponto de encontro é o anfitrião (pai do cabo); quem se conectou é o outro");
    CHECK(a.notice_new && strstr(a.notice, "Connected to Jogo B"), "o aviso de conexão está pronto para a tela");
    link_enable(&c, true); link_poll(&c, 0);
    pump(&a, &c, 8); link_poll(&b, 0);
    CHECK(!link_connected(&c) && strstr(c.notice, "busy") && strstr(c.notice, "Jogo B"), "uma terceira janela recebe BUSY, com o nome de quem já está conectado");
    CHECK(link_connected(&a) && link_connected(&b), "...e o par original não é afetado");
    link_enable(&c, false);
    link_close(&b, NULL);
    pump(&a, &b, 4);
    CHECK(!link_connected(&a) && a.state == LINK_LISTENING, "quando o par sai, a que abriu o ponto de encontro volta a esperar");
    link_enable(&a, false);
    CHECK(stat(SOCK, &st) != 0, "desligar a conexão apaga o arquivo do socket");
    link_enable(&b, false);
  }

#if PN_DIR_PERMS /* a pasta do ponto de encontro (XDG_RUNTIME_DIR, modo 0700) é do Linux; no Windows o link.c usa a pasta do perfil */
  puts("== pasta do ponto de encontro");
  {
    static Link a;
    char base[100], dir[140];
    snprintf(base, sizeof base, PN_TMP GAME_BIN "_xdg_%d", (int)getpid());
    snprintf(dir, sizeof dir, "%s/rom-capsule", base);
    mkdir(base, 0700);
    mkdir(dir, 0755); /* aberta para outros usuários: o ponto de encontro não pode ficar ali */
    setenv("XDG_RUNTIME_DIR", base, 1);
    link_init(&a, "teste", "Jogo A", 1, 2048);
    link_enable(&a, true); link_poll(&a, 0);
    CHECK(a.state == LINK_OFF && a.lfd < 0 && strstr(a.notice, "unsafe"), "pasta com permissão aberta (0755) é recusada: nenhum socket é criado ali");
    chmod(dir, 0700);
    link_init(&a, "teste", "Jogo A", 1, 2048);
    link_enable(&a, true); link_poll(&a, 0);
    CHECK(a.state == LINK_LISTENING && strstr(a.path, base) && strstr(a.path, "link-teste.sock"), "com a pasta só do usuário (0700), o ponto de encontro abre no XDG_RUNTIME_DIR");
    link_enable(&a, false);
    unsetenv("XDG_RUNTIME_DIR");
    rmdir(dir); rmdir(base);
  }

#else
  puts("ignorado: pasta do ponto de encontro com permissões POSIX (XDG_RUNTIME_DIR) não existe no Windows");
#endif

  puts("== arquivo velho do ponto de encontro");
  {
    static Link a;
    int s = socket(AF_UNIX, SOCK_SEQPACKET, 0);
    struct sockaddr_un ad;
    memset(&ad, 0, sizeof ad); ad.sun_family = AF_UNIX; snprintf(ad.sun_path, sizeof ad.sun_path, "%s", SOCK);
    bind(s, (struct sockaddr *)&ad, sizeof ad); PN_SOCK_CLOSE(s); /* sobra de uma janela que fechou sem limpar: o arquivo fica, ninguém escuta */
    link_init(&a, "teste", "Jogo A", 1, 2048); link_set_path(&a, SOCK);
    link_enable(&a, true); link_poll(&a, 0);
    CHECK(a.state == LINK_LISTENING, "um socket sem ninguém escutando é apagado e a janela vira a que espera");
    link_enable(&a, false);
  }

  puts("== sincronismo (lockstep)");
  {
    static Link a, b;
    pair(&a, &b);
    CHECK(link_connected(&a) && link_connected(&b) && a.window == 2048, "par de teste conectado, janela de 2048");
    CHECK(!link_blocked(&a, 0) && !link_blocked(&a, 2047), "no começo cada lado pode andar até W (o par ainda está em 0)");
    CHECK(link_blocked(&a, 2048), "no limite W sem notícias do par, para");
    link_publish(&b, 3000, true);
    pump(&a, &b, 2);
    CHECK(a.peer_t == 3000 && !link_blocked(&a, 5047) && link_blocked(&a, 5048), "o par informou 3000: o limite sobe para 3000 + W");
    link_publish(&b, 1000, true);
    pump(&a, &b, 2);
    CHECK(a.peer_t == 3000, "o tempo do par nunca anda para trás");
    uint64_t antes = a.sent_t;
    link_publish(&a, 500, false);
    CHECK(a.sent_t == antes, "sem passar W/2 desde o último aviso, não manda nada");
    link_publish(&a, 1500, false);
    CHECK(a.sent_t == 1500, "passou W/2: informa o tempo");
    CHECK(link_time(&a, 100) == 100 && link_time(&a, 0) == 0, "o tempo do link conta a partir da conexão");
    link_close(&a, NULL); link_close(&b, NULL);
  }

  puts("== menu aberto (pausa) e tempo limite");
  {
    static Link a, b;
    pair(&a, &b);
    link_set_paused(&b, true, 0);
    pump(&a, &b, 2);
    CHECK(a.peer_paused, "o par avisa que abriu o menu");
    a.last_rx_ms -= 3 * LINK_TIMEOUT_MS;
    link_poll(&a, 0);
    CHECK(link_connected(&a), "com o par em pausa, o tempo limite não vale");
    link_set_paused(&b, false, 0);
    pump(&a, &b, 2);
    CHECK(!a.peer_paused, "RESUME tira a pausa");
    a.last_rx_ms -= 3 * LINK_TIMEOUT_MS;
    link_poll(&a, 0);
    CHECK(!link_connected(&a) && strstr(a.notice, "No response"), "10 s sem nenhuma mensagem do par: desconecta, com aviso");
    link_close(&b, NULL);
  }

  puts("== idioma dos avisos e do título da janela");
  {
    static Link a, b;
    char st[120];
    pair(&a, &b);
    CHECK(a.lang == LANG_EN && !strcmp(link_status(&a, st, sizeof st), "connected to Jogo B"), "o título da conexão é em inglês por padrão: connected to Jogo B");
    a.lang = LANG_PT;
    CHECK(!strcmp(link_status(&a, st, sizeof st), "conectado com Jogo B"), "...e em português quando a língua é a do menu: conectado com Jogo B");
    link_set_paused(&b, true, 0);
    pump(&a, &b, 2);
    CHECK(!strcmp(link_status(&a, st, sizeof st), "conectado com Jogo B (menu aberto)"), "o par com o menu aberto, em português");
    a.lang = LANG_EN;
    CHECK(!strcmp(link_status(&a, st, sizeof st), "connected to Jogo B (menu open)"), "...e em inglês");
    link_set_paused(&b, false, 0);
    pump(&a, &b, 2);
    link_close(&b, NULL);
    pump(&a, &b, 4);
    CHECK(!link_connected(&a) && strstr(a.notice, "The other game was closed"), "o aviso de queda em inglês: The other game was closed");
    CHECK(strstr(link_status(&a, st, sizeof st), "another game") != NULL, "...e o título volta a procurar o outro jogo, em inglês");
    a.lang = LANG_PT;
    CHECK(strstr(link_status(&a, st, sizeof st), "outro jogo") != NULL && strstr(link_status(&a, st, sizeof st), "another") == NULL, "...e em português");
    pair(&a, &b);
    a.lang = LANG_PT;
    link_close(&b, NULL);
    pump(&a, &b, 4);
    CHECK(!link_connected(&a) && strstr(a.notice, "O outro jogo foi fechado"), "o mesmo aviso de queda em português: O outro jogo foi fechado");
    link_close(&a, NULL);
  }

  puts("== mensagens do aparelho");
  {
    static Link a, b;
    pair(&a, &b);
    for (int i = 0; i < 5; i++) link_send(&b, LINK_DATA + 3, 100 + i, (uint32_t)i, 0, 0);
    pump(&a, &b, 2);
    LinkMsg m;
    int ordem = 1;
    for (int i = 0; i < 5; i++) ordem &= link_pop(&a, &m) && m.a == (uint32_t)i && m.type == LINK_DATA + 3 && m.t == (uint64_t)(100 + i);
    CHECK(ordem && !link_pop(&a, &m), "as mensagens do aparelho chegam na ordem, na fila");
    CHECK(a.peer_t == 104, "elas também adiantam o tempo do par");
    for (int i = 0; i < LINK_QUEUE + 1; i++) link_send(&b, LINK_DATA, (uint64_t)i, 0, 0, 0);
    pump(&a, &b, 2);
    CHECK(!link_connected(&a) && strstr(a.notice, "queue full"), "fila cheia (o aparelho não consome): derruba a conexão em vez de perder evento");
    link_close(&b, NULL);
  }

  puts("== mensagens inválidas do outro lado");
  {
    static Link a;
    int fd = raw_peer(&a);
    raw_send(fd, LINK_HELLO, 0, 7, 0);
    link_poll(&a, 0);
    CHECK(link_connected(&a) && a.peer_profile == 7, "HELLO cru é aceito");
    raw_send(fd, LINK_HELLO, 0, 7, 0);
    link_poll(&a, 0);
    CHECK(!link_connected(&a), "HELLO repetido derruba a conexão");
    PN_SOCK_CLOSE(fd);
    link_close(&a, NULL);

    fd = raw_peer(&a);
    raw_send(fd, LINK_HELLO, 0, 1, 0);
    link_poll(&a, 0);
    char curto[10] = {1, 2, 3};
    send(fd, curto, sizeof curto, MSG_NOSIGNAL);
    link_poll(&a, 0);
#ifdef _WIN32
    /* SOCK_STREAM não preserva fronteiras: 10 bytes ficam à espera do resto da mensagem (o tempo limite de 10 s cobre o par que trava); completada com lixo, ela é inválida */
    CHECK(link_connected(&a), "(Windows, fluxo) mensagem curta espera o resto, sem derrubar a conexão");
    { char resto[sizeof(LinkMsg)]; memset(resto, 0xEE, sizeof resto); send(fd, resto, sizeof(LinkMsg) - sizeof curto, 0); link_poll(&a, 0); }
#endif
    CHECK(!link_connected(&a) && strstr(a.notice, "Invalid"), "mensagem truncada derruba a conexão");
    PN_SOCK_CLOSE(fd); link_close(&a, NULL);

    fd = raw_peer(&a);
    raw_send(fd, LINK_HELLO, 0, 1, 0);
    link_poll(&a, 0);
    char gigante[200];
    memset(gigante, 0x41, sizeof gigante);
    send(fd, gigante, sizeof gigante, MSG_NOSIGNAL);
    link_poll(&a, 0);
    CHECK(!link_connected(&a), "mensagem maior que o formato derruba a conexão");
    PN_SOCK_CLOSE(fd); link_close(&a, NULL);

    fd = raw_peer(&a);
    LinkMsg ruim;
    memset(&ruim, 0, sizeof ruim);
    ruim.magic = 0x12345678; ruim.type = LINK_HELLO; ruim.version = LINK_VERSION;
    send(fd, &ruim, sizeof ruim, MSG_NOSIGNAL);
    link_poll(&a, 0);
    CHECK(!link_connected(&a), "magia errada: recusada");
    PN_SOCK_CLOSE(fd); link_close(&a, NULL);

    fd = raw_peer(&a);
    raw_send(fd, LINK_HELLO, 0, 1, 0);
    raw_send(fd, 9, 0, 0, 0); /* tipo reservado, que não é do aparelho */
    link_poll(&a, 0);
    CHECK(!link_connected(&a), "tipo de mensagem desconhecido derruba a conexão");
    PN_SOCK_CLOSE(fd); link_close(&a, NULL);

    fd = raw_peer(&a);
    raw_send(fd, LINK_BYE, 0, 0, 0);
    link_poll(&a, 0);
    PN_SOCK_CLOSE(fd);
    CHECK(!link_connected(&a), "BYE antes do HELLO também só fecha");
    link_close(&a, NULL);
  }

  puts("== lixo aleatório (fuzz com semente fixa)");
  {
    static Link a;
    uint64_t rs = 88172645463325252ull;
    int sobreviveu = 1;
    for (int rodada = 0; rodada < 300; rodada++) {
      int fd = raw_peer(&a);
      raw_send(fd, LINK_HELLO, 0, 1, 0);
      for (int k = 0; k < 20; k++) {
        union { LinkMsg m; uint8_t raw[2 * sizeof(LinkMsg)]; } u; /* o dobro do tamanho: dá para mandar mensagens maiores que o formato */
        for (size_t i = 0; i < sizeof u.raw; i++) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; u.raw[i] = (uint8_t)(rs >> 24); }
        if (rs & 1) { u.m.magic = LINK_MAGIC; u.m.version = LINK_VERSION; }
        if (rs & 2) u.m.type = (uint8_t)(rs % 40);
        size_t len = (rs & 4) ? sizeof u.m : (size_t)(rs % (sizeof u.raw + 1));
        send(fd, &u.m, len, MSG_NOSIGNAL | MSG_DONTWAIT);
      }
      link_poll(&a, (uint64_t)rodada * 100);
      LinkMsg out;
      while (link_pop(&a, &out)) {}
      if (a.qn < 0 || a.qn > LINK_QUEUE) sobreviveu = 0;
      PN_SOCK_CLOSE(fd);
      link_close(&a, NULL);
    }
    CHECK(sobreviveu, "300 rodadas de lixo: nenhuma derrubou o programa nem estragou a fila");
  }

  puts("== rede local: a sessão sobrevive a quedas com o cabo aberto e parado");
  {
    static Link a, b;
    link_init(&a, "teste", "Jogo A", 1, 2048); link_set_lan(&a, NULL); link_enable(&a, true); lan_turn(&a, NULL);
    link_init(&b, "teste", "Jogo B", 2, 2048); link_set_lan(&b, NULL); link_enable(&b, true);
    for (int i = 0; i < 1000 && !(link_connected(&a) && link_connected(&b)); i++) { lan_turn(&a, &b); link_wait(&a, 2); }
    CHECK(link_connected(&a) && link_connected(&b) && a.host && !b.host, "as duas janelas se ligam por TCP");
    uint64_t t = 0;
    uint32_t dados = 0, lidos = 0;
    int ordem = 1, voltas = 0;
    for (int q = 0; q < 3; q++) { /* três quedas seguidas; entre elas, avisos que saem e o outro não lê */
      for (int i = 0; i < 6000; i++) link_send(&a, LINK_TIME, ++t, 0, 0, 0);
      PN_SOCK_CLOSE(b.fd); b.fd = -1; b.rx_n = 0; b.susp_ms = 1; b.susp_lim = INT64_MAX; /* a rede some: b fecha a conexão muda, como faz depois de LAN_QUIET_MS */
      for (int i = 0; i < 100 && !a.susp_ms; i++) { lan_turn(&a, NULL); link_wait(&a, 2); }
      for (int i = 0; i < 20000; i++) {
        link_send(&a, LINK_TIME, ++t, 0, 0, 0);
        if (i % 5000 == 2500) link_send(&a, LINK_DATA, t, ++dados, 0, 0);
      }
      for (int i = 0; i < 2000 && link_connected(&a) && (a.susp_ms || b.susp_ms); i++) { lan_turn(&a, &b); link_wait(&a, 1); }
      if (link_connected(&a) && !a.susp_ms && !b.susp_ms) voltas++;
    }
    for (int i = 0; i < 500 && b.peer_t < t; i++) { lan_turn(&a, &b); link_wait(&b, 2); }
    LinkMsg m;
    while (link_pop(&b, &m)) if (m.a != ++lidos) ordem = 0;
    CHECK(voltas == 3 && link_connected(&a) && link_connected(&b), "três quedas com 26 mil avisos de horário cada: a conexão volta em todas");
    CHECK(ordem && lidos == dados && dados == 12, "nenhum evento do aparelho se perde, se repete ou troca de lugar");
    CHECK(b.peer_t == t, "o último horário chega");
    for (int q = 0; q < 4; q++) { /* a rede volta e cai de novo antes de b ler o que a mandou */
      for (int i = 0; i < 6000; i++) link_send(&a, LINK_TIME, ++t, 0, 0, 0);
      link_send(&a, LINK_DATA, t, ++dados, 0, 0);
      PN_SOCK_CLOSE(b.fd); b.fd = -1; b.rx_n = 0; b.resuming = false; b.susp_ms = 1; b.susp_lim = INT64_MAX;
      for (int i = 0; i < 100 && !a.susp_ms; i++) { lan_turn(&a, NULL); link_wait(&a, 2); }
      for (int i = 0; i < 2000 && a.susp_ms && b.fd < 0; i++) { lan_turn(NULL, &b); link_wait(&a, 1); }
      for (int i = 0; i < 100 && a.susp_ms; i++) { lan_turn(&a, NULL); link_wait(&a, 1); }
    }
    for (int i = 0; i < 1000 && link_connected(&a) && b.peer_t < t; i++) { lan_turn(&a, &b); link_wait(&b, 2); }
    while (link_pop(&b, &m)) if (m.a != ++lidos) ordem = 0;
    CHECK(link_connected(&a) && link_connected(&b) && ordem && lidos == dados && dados == 16 && b.peer_t == t, "quatro quedas seguidas, sem tempo de ler entre elas: a conexão volta e nada se perde");
    link_enable(&a, false); link_enable(&b, false);
  }

  unlink(SOCK);
  printf(fails ? "\n%d FALHA(S)\n" : "\ntodos os testes passaram\n", fails);
  return fails != 0;
}
