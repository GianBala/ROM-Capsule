/* Testes do link do DS (dslink.c; F2.1 do plano da conexão do DS): os cenários do link_test do Game Boy, do Color e do GBA (encontro por socket, lockstep, pausa, tempo
 * limite, mensagens inválidas, lixo aleatório) mais os da carga (quadros do Wi-Fi) e do identificador próprio.
 * Não precisa de jogo nem de janela: cada DsLink é usado direto, com sockets Unix de verdade. */
#define _GNU_SOURCE
#include <fcntl.h>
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

static void pump(DsLink *a, DsLink *b, int n) {
  for (int i = 0; i < n; i++) { dslink_poll(a, 0); dslink_poll(b, 0); }
}

static void pair(DsLink *a, DsLink *b) {
  int sv[2];
  if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK, 0, sv) != 0) { perror("socketpair"); exit(2); }
  dslink_init(a, "teste", "Jogo A", 1, 2048);
  dslink_init(b, "teste", "Jogo B", 2, 2048);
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
    CHECK(a.notice_new && strstr(a.notice, "Conectado com Jogo B"), "o aviso de conexão está pronto para a tela");
    dslink_enable(&c, true); dslink_poll(&c, 0);
    pump(&a, &c, 8); dslink_poll(&b, 0);
    CHECK(!dslink_connected(&c) && strstr(c.notice, "ocupada") && strstr(c.notice, "Jogo B"), "uma terceira janela recebe BUSY, com o nome de quem já está conectado");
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
    CHECK(strstr(a.notice, "longo demais") && !dslink_connected(&a) && !dslink_connected(&b), "o aviso diz o motivo e as duas janelas não se conectam por engano");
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
    CHECK(a.state == DSLINK_OFF && a.lfd < 0 && strstr(a.notice, "insegura"), "pasta com permissão aberta (0755) é recusada: nenhum socket é criado ali");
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
    CHECK(!dslink_connected(&a) && strstr(a.notice, "Sem resposta"), "10 s sem nenhuma mensagem do par: desconecta, com aviso");
    dslink_close(&b, NULL);
  }

  puts("== o outro jogo foi fechado (BYE)");
  {
    static DsLink a, b;
    pair(&a, &b);
    dslink_close(&b, NULL); /* b avisa BYE e fecha o socket */
    dslink_poll(&a, 0);
    CHECK(!dslink_connected(&a) && strstr(a.notice, "foi fechado"), "BYE: o outro jogo avisou que fechou, e o aviso diz isso (e não só \"conexão encerrada\")");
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
    CHECK(!dslink_connected(&a) && strstr(a.notice, "fila cheia"), "fila cheia (o aparelho não consome): derruba a conexão em vez de perder evento");
    dslink_close(&b, NULL);
  }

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
    CHECK(!dslink_connected(&a) && strstr(a.notice, "inválida"), "mensagem truncada derruba a conexão");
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
    CHECK(!dslink_connected(&a) && strstr(a.notice, "fila cheia"), "fila cheia de eventos com carga: derruba a conexão em vez de perder evento");
    dslink_close(&b, NULL);

    static DsLink c;
    int fd = raw_peer(&c);
    raw_send(fd, DSLINK_HELLO, 0, 1, 0);
    dslink_poll(&c, 0);
    raw_send_len(fd, DSLINK_DATA, 5, DSLINK_MAX_PAYLOAD + 1, NULL, 0, DSLINK_MAGIC);
    dslink_poll(&c, 0);
    CHECK(!dslink_connected(&c) && strstr(c.notice, "inválida"), "comprimento anunciado acima de 4.096 derruba a conexão");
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
