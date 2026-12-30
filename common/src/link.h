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

enum { LINK_MAGIC = 0x4E4C4B50 /* "PKLN" */, LINK_VERSION = 1, LAN_VERSION = 103 /* protótipo de rede local */ };
/* tipos de mensagem; a partir de LINK_DATA são do aparelho (serial, SIO, infravermelho...) e vão para a fila do dispositivo */
enum { LINK_HELLO = 1, LINK_TIME, LINK_PAUSE, LINK_RESUME, LINK_BYE, LINK_BUSY, LINK_BEAT, LINK_BACK /* rede local: retoma a sessão {a: sessão, b: mensagens recebidas} */, LINK_DATA = 16 };
enum { LINK_QUEUE = 64, LAN_QUEUE = 512 /* pela rede as mensagens chegam em blocos */, LINK_TIMEOUT_MS = 10000 };
/* rede local: sem notícia por LAN_QUIET_MS, a conexão é refeita (o TCP, depois de uma falha, demora tanto quanto ela para voltar); a sessão espera LAN_LOST_MS, ou LAN_GONE_MS se quem a refaz a fechou e não volta */
enum { LAN_HIST = 8192, LAN_QUIET_MS = 2500, LAN_LOST_MS = 60000, LAN_GONE_MS = 10000 };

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
  LinkMsg q[LAN_QUEUE];
  int qh, qn;            /* fila de mensagens do aparelho recebidas */
  char notice[96];       /* aviso para a tela ("Connected to ...", "Connection lost"); a casca mostra e zera */
  bool notice_new;
  int lang;              /* LANG_EN (padrão) ou LANG_PT: a língua dos avisos e do título da janela; a casca põe a do menu a cada volta do laço */
  bool no_net;           /* Windows: o Winsock não iniciou */
  /* PROTÓTIPO de rede local (link_lan.c): os dois jogos se acham por anúncios UDP e conversam por TCP; o sincronismo é do aparelho (serial.c do GBA), não o de passos travados */
  bool lan;              /* conecta pela rede local em vez do socket da máquina */
  bool lan_held;         /* o motor está parado à espera do outro lado (só então vale o aviso "menu aberto") */
  int ufd, cfd;          /* anúncios; conexão TCP em andamento */
  uint32_t lan_id;       /* sorteado: o de número menor é quem conecta */
  uint16_t lan_port;     /* a porta TCP em que esta janela escuta */
  char lan_ip[48];       /* endereço digitado (--lan-ip): recebe o anúncio direto, para redes que não repassam difusão */
  int64_t lan_ann_ms, lan_conn_ms, lan_beat_ms, lan_skip_ms;
  uint32_t lan_own[32];  /* os endereços deste computador: os jogos dele não contam (senão, com vários abertos, dois da mesma máquina se conectariam); POKE_LAN_LOCAL=1 os aceita */
  int lan_own_n;
  bool cork;             /* junta as mensagens do aparelho num pacote só (link_flush o manda): por Wi-Fi, 30 pacotes por quadro atrasam uns aos outros */
  int rx_n, prx_n;       /* bytes de uma mensagem ainda incompleta em rx e prx */
  LinkMsg rx, prx;
  /* a sessão sobrevive a uma falha da rede: tudo o que foi mandado fica em hist, e a conexão nova recomeça do que o outro lado recebeu */
  LinkMsg *hist;         /* as últimas LAN_HIST mensagens; a de número n está em n % LAN_HIST */
  uint32_t tx_seq, tx_next, rx_seq; /* criadas; a próxima a sair; recebidas */
  size_t tx_off;         /* bytes da próxima que já saíram */
  uint32_t ses, ses_mine; /* a sessão: os dois números sorteados juntos */
  uint32_t peer_ip;      /* onde o anfitrião escuta (quem conectou é que refaz a conexão) */
  uint16_t peer_port;
  int pfd;               /* conexão que chegou com a sessão aberta: pode ser o outro lado voltando */
  bool resuming;         /* reconectei e espero o LINK_BACK dele */
  int64_t pfd_ms, back_ms, susp_ms, susp_lim, poll_ms; /* poll_ms: a última vez que olhei a rede; susp_ms: desde quando a sessão está sem conexão (0 = não está) */
  uint64_t lan_lat_us;   /* ensaio: atraso acrescentado a cada mensagem recebida (POKE_LAN_LAT_US) */
  uint64_t lan_jit_us;   /* ensaio: oscilação máxima somada a ele (POKE_LAN_JIT_US) */
  struct LanLate *late;  /* ensaio: as mensagens atrasadas */
} Link;

void link_init(Link *l, const char *gen, const char *game_name, int profile, uint64_t window);
void link_enable(Link *l, bool on);                        /* liga/desliga; ligado, tenta conectar (ou abrir o ponto de encontro) */
void link_flush(Link *l);                                     /* manda o que cork juntou */
void link_set_lan(Link *l, const char *ip);                 /* antes de link_enable: usa a rede local; ip = endereço do outro computador, ou NULL para só anunciar */
void link_set_path(Link *l, const char *path);             /* --link-sock: outro ponto de encontro (testes) */
bool link_attach(Link *l, int fd, uint64_t local_now, bool host); /* usa um par já conectado (testes); troca o HELLO como de costume */
void link_poll(Link *l, uint64_t local_now);               /* sem bloquear: aceita, lê mensagens, confere o tempo limite */
void link_wait(Link *l, int ms);                           /* espera até ms por algo do par (poll) */
void link_close(Link *l, const char *why);                 /* derruba a conexão (why != NULL vira aviso) */
bool link_send(Link *l, int type, uint64_t t, uint32_t a, uint32_t b, uint32_t c);
bool link_pop(Link *l, LinkMsg *m);                        /* próxima mensagem do aparelho */

uint64_t link_us(void);                                     /* relógio real em µs */
static inline bool link_connected(const Link *l) { return l->state == LINK_CONNECTED; }
uint64_t link_time(const Link *l, uint64_t local_now);     /* tempo local em tempo do link */
bool link_blocked(const Link *l, uint64_t local_now);      /* já chegou ao limite que o par permite? */
void link_publish(Link *l, uint64_t local_now, bool force);/* informa meu tempo (a cada W/2, ou na hora com force) */
void link_set_paused(Link *l, bool paused, uint64_t local_now); /* menu aberto: o par espera e não conta o tempo limite */
const char *link_status(const Link *l, char *buf, size_t n);    /* texto curto para o título da janela */
