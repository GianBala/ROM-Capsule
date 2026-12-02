#pragma once
#include "lang.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Conexão entre duas janelas de jogos da mesma geração, por um socket Unix local (nada de rede). Uma das janelas abre o ponto de encontro
 * ($XDG_RUNTIME_DIR/rom-capsule/link-<geração>.sock; no Windows, %LOCALAPPDATA%\rom-capsule\link-<geração>.sock) e a outra se conecta; só aceita o
 * mesmo usuário e um único par.
 *
 * Sincronismo em passos travados (lockstep): as duas máquinas contam o tempo na mesma unidade (ciclos) a partir do instante da conexão e
 * cada uma só avança enquanto seu tempo for menor que o último tempo informado pelo par mais a janela W. Um evento do aparelho (por
 * exemplo, o mestre começar a transferir um byte) demora mais que W para chegar ao outro lado, então quem recebe nunca já passou do
 * instante em que o evento precisa valer. */

enum { LINK_MAGIC = 0x4E4C4B50 /* "PKLN" */, LINK_VERSION = 1 };
/* tipos de mensagem; a partir de LINK_DATA são do aparelho (serial, SIO, infravermelho...) e vão para a fila do dispositivo */
enum { LINK_HELLO = 1, LINK_TIME, LINK_PAUSE, LINK_RESUME, LINK_BYE, LINK_BUSY, LINK_DATA = 16 };
enum { LINK_QUEUE = 64, LINK_TIMEOUT_MS = 10000 };

/* A mensagem do fio: tamanho fixo (SOCK_SEQPACKET preserva as fronteiras; no Windows, que só tem fluxo, o link.c junta os bytes até completar uma); qualquer outro tamanho derruba a conexão. */
typedef struct {
  uint32_t magic;
  uint8_t type, version, pad[2];
  uint64_t t;           /* tempo do link em que o evento vale (ciclos desde a conexão) */
  uint32_t a, b, c;     /* argumentos do evento */
  char text[32];        /* HELLO: nome do jogo; BUSY: nome do jogo do par que já está conectado */
} LinkMsg;

typedef enum { LINK_OFF, LINK_LISTENING, LINK_CONNECTED } LinkState;

typedef struct Link {
  LinkState state;
  bool enabled;          /* o usuário ligou a conexão (menu, --link) */
  bool host;             /* esta janela abriu o ponto de encontro (é o "pai" do cabo na GBA); a que se conectou é o filho */
  int fd, lfd;           /* par e socket de escuta (-1 = nenhum) */
  char path[108], gen[16], name[32];
  int profile;
  char peer_name[32];
  int peer_profile;
  bool hello_sent, peer_hello;
  uint64_t base;         /* tempo local no instante da conexão: o tempo 0 do link */
  uint64_t window;       /* W */
  uint64_t peer_t;       /* último tempo do link informado pelo par */
  uint64_t sent_t;       /* último tempo que eu informei */
  bool peer_paused, paused;
  int64_t last_rx_ms;
  int64_t retry_ms;      /* quando tentar de novo se nada conectou */
  LinkMsg q[LINK_QUEUE];
  int qh, qn;            /* fila de mensagens do aparelho recebidas */
  char notice[96];       /* aviso para a tela ("Connected to ...", "Connection lost"); a casca mostra e zera */
  bool notice_new;
  int lang;              /* LANG_EN (padrão) ou LANG_PT: a língua dos avisos e do título da janela; a casca põe a do menu a cada volta do laço */
  bool no_net;           /* Windows: o Winsock não iniciou */
} Link;

void link_init(Link *l, const char *gen, const char *game_name, int profile, uint64_t window);
void link_enable(Link *l, bool on);                        /* liga/desliga; ligado, tenta conectar (ou abrir o ponto de encontro) */
void link_set_path(Link *l, const char *path);             /* --link-sock: outro ponto de encontro (testes) */
bool link_attach(Link *l, int fd, uint64_t local_now, bool host); /* usa um par já conectado (testes); troca o HELLO como de costume */
void link_poll(Link *l, uint64_t local_now);               /* sem bloquear: aceita, lê mensagens, confere o tempo limite */
void link_wait(Link *l, int ms);                           /* espera até ms por algo do par (poll) */
void link_close(Link *l, const char *why);                 /* derruba a conexão (why != NULL vira aviso) */
bool link_send(Link *l, int type, uint64_t t, uint32_t a, uint32_t b, uint32_t c);
bool link_pop(Link *l, LinkMsg *m);                        /* próxima mensagem do aparelho */

static inline bool link_connected(const Link *l) { return l->state == LINK_CONNECTED; }
uint64_t link_time(const Link *l, uint64_t local_now);     /* tempo local em tempo do link */
bool link_blocked(const Link *l, uint64_t local_now);      /* já chegou ao limite que o par permite? */
void link_publish(Link *l, uint64_t local_now, bool force);/* informa meu tempo (a cada W/2, ou na hora com force) */
void link_set_paused(Link *l, bool paused, uint64_t local_now); /* menu aberto: o par espera e não conta o tempo limite */
const char *link_status(const Link *l, char *buf, size_t n);    /* texto curto para o título da janela */
