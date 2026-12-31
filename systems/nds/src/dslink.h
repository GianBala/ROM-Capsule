#pragma once
#include "lang.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Conexão entre duas janelas do Nintendo DS (docs/plano-conexao-ds-2026-11-17.md, seção 4.3, decisão D10). É o link do DS, separado do common/src/link.c do Game Boy, do Color
 * e do GBA, que não é tocado: o DS precisa levar quadros do Wi-Fi (centenas de bytes) e o LinkMsg de 64 bytes e a fila de 64 mensagens do link.c não comportam isso.
 *
 * O desenho é o do link.c: um socket Unix local (nada de rede) por geração, um único par, passos travados (lockstep): as duas máquinas contam o tempo na mesma unidade
 * (ciclos do ARM9) a partir do instante da conexão e cada uma só avança enquanto o seu tempo for menor que o último tempo informado pelo par mais a janela W. Um evento do
 * aparelho (a transmissão de um quadro) demora pelo menos 2W para valer do outro lado, então quem recebe nunca já passou do instante em que o evento precisa valer.
 *
 * O que muda: (1) o identificador da mensagem é o próprio ("PKDS"), então um DS nunca conversa com um Game Boy, um Color ou um GBA, nem com um --link-sock comum;
 * (2) a mensagem tem um cabeçalho fixo de 64 bytes e pode vir seguida de `len` bytes de carga (0 a 4.096): no Linux (SEQPACKET) é um registro só de 64 + len bytes; no
 * Windows (fluxo) o receptor junta o cabeçalho e depois os `len` bytes; (3) a fila guarda a carga junto de cada evento.
 *
 * O TEMPO não vai pelo socket quando os dois lados sabem usar memória compartilhada (HELLO.b bit 0): quem abriu o ponto de encontro cria uma página pequena, oferece o nome
 * por uma mensagem DSLINK_SHM e, depois da resposta, cada lado publica o próprio tempo ali (uma escrita atômica, sem chamada de sistema) e lê o do outro. O socket fica só
 * para os eventos do aparelho, a pausa e o adeus, e para uma campainha (TIME) que acorda quem dorme à espera do par. Com menos de 2 CPUs ou sem a página, tudo continua
 * como antes, pelo socket. O resultado da emulação não depende de QUANDO o tempo do par chega (as fatias são inteiras), então o canal não muda nenhum resultado. */

enum { DSLINK_MAGIC = 0x53444B50 /* "PKDS" */, DSLINK_VERSION = 1 };
/* tipos de mensagem; a partir de DSLINK_DATA são do aparelho (quadros do Wi-Fi...) e vão para a fila do dispositivo */
enum { DSLINK_HELLO = 1, DSLINK_TIME, DSLINK_PAUSE, DSLINK_RESUME, DSLINK_BYE, DSLINK_BUSY, DSLINK_SHM, DSLINK_DATA = 16 };
enum { DSLINK_QUEUE = 64, DSLINK_MAX_PAYLOAD = 4096, DSLINK_TIMEOUT_MS = 10000 };

/* O cabeçalho do fio: tamanho fixo de 64 bytes. Só as mensagens do aparelho (DSLINK_DATA em diante) têm carga; as de controle vêm com len = 0, ou a conexão cai. */
typedef struct {
  uint32_t magic;
  uint8_t type, version, pad[2];
  uint64_t t;           /* tempo do link em que o evento vale (ciclos do ARM9 desde a conexão) */
  uint32_t a, b, c;     /* argumentos do evento */
  uint32_t len;         /* bytes de carga depois do cabeçalho: 0 a DSLINK_MAX_PAYLOAD */
  char text[32];        /* HELLO: nome do jogo; BUSY: nome do jogo do par que já está conectado */
} DsLinkMsg;

typedef enum { DSLINK_OFF, DSLINK_LISTENING, DSLINK_CONNECTED } DsLinkState;

typedef struct DsLink {
  DsLinkState state;
  bool enabled;          /* o usuário ligou a conexão (menu, --link) */
  bool host;             /* esta janela abriu o ponto de encontro; a que se conectou é a outra */
  int fd, lfd;           /* par e socket de escuta (-1 = nenhum) */
  char path[108], gen[16], name[32];
  int profile;
  char peer_name[104];
  int peer_profile;
  bool hello_sent, peer_hello;
  uint64_t base;         /* tempo local no instante da conexão: o tempo 0 do link */
  uint64_t window;       /* W */
  uint64_t peer_t;       /* último tempo do link informado pelo par */
  uint64_t sent_t;       /* último tempo que eu informei */
  bool peer_paused, paused;
  int64_t last_rx_ms;
  int64_t retry_ms;      /* quando tentar de novo se nada conectou */
  struct { DsLinkMsg m; uint8_t data[DSLINK_MAX_PAYLOAD]; } q[DSLINK_QUEUE]; /* eventos do aparelho recebidos, cada um com a sua carga */
  int qh, qn;
  char notice[96];       /* aviso para a tela ("Connected to ...", "Connection lost"); a casca mostra e zera */
  bool notice_new;
  int lang;              /* LANG_EN (padrão) ou LANG_PT: a língua dos avisos e do título da janela; a casca põe a do menu a cada volta do laço */
  /* canal do tempo por memória compartilhada (dslink.c) */
  void *shm, *shm_h;     /* a página (DsShm) e, no Windows, o HANDLE do mapa */
  char shm_name[96];     /* Linux, só quem criou: o arquivo a apagar assim que o outro lado abre */
  bool shm_allow;        /* este lado aceita o canal (padrão sim; dslink_set_shm(false) para os testes do caminho pelo socket) */
  bool shm_offered;      /* quem criou: ofereceu e espera a resposta */
  bool shm_on;           /* os dois lados publicam o tempo na página */
  bool force_recv;       /* a próxima dslink_poll lê o socket de qualquer jeito */
  uint64_t tx_events, rx_events; /* mensagens do aparelho, pausa e adeus mandadas/recebidas desde a conexão: o par só adota o tempo da página depois de ler as que ela anuncia */
  int64_t last_sock_ms;  /* quando o socket foi lido pela última vez (o resto do tempo só a página) */
  bool no_net;           /* Windows: o Winsock não iniciou */
  uint64_t align;        /* quanto do quadro de vídeo já passou no tempo local de quem chama (a distância até o último VCOUNT 0); o instante zero da ligação cai no começo desse quadro, e as duas janelas ficam com o LCD em fase */
  bool path_bad;         /* --link-sock longo demais para o sun_path: recusado, nunca truncado (duas janelas com caminhos diferentes acabariam no mesmo socket) */
} DsLink;

void dslink_init(DsLink *l, const char *gen, const char *game_name, int profile, uint64_t window);
void dslink_set_shm(DsLink *l, bool allow);                    /* aceita (padrão) ou recusa o canal do tempo por memória compartilhada; vale antes de conectar */
void dslink_enable(DsLink *l, bool on);                        /* liga/desliga; ligado, tenta conectar (ou abrir o ponto de encontro) */
void dslink_set_path(DsLink *l, const char *path);             /* --link-sock: outro ponto de encontro (testes) */
bool dslink_default_path(const char *gen, char *out, size_t n); /* o ponto de encontro padrão da geração (a pasta só do usuário, criada se faltar): <pasta>/dslink-<gen>.sock; false se a pasta não é segura */
bool dslink_attach(DsLink *l, int fd, uint64_t local_now, bool host); /* usa um par já conectado (testes); troca o HELLO como de costume */
void dslink_poll(DsLink *l, uint64_t local_now);               /* sem bloquear: aceita, lê mensagens, confere o tempo limite */
void dslink_wait(DsLink *l, int ms);                           /* espera até ms por algo do par (poll) */
#if defined(POKE_TRACE) || defined(POKE_LINKSTAT)
unsigned long long dslink_stat_sleeps(void);                   /* só em build de ensaio: esperas que dormiram no poll desde o início */
unsigned long long dslink_stat_lost(void);                     /* ... e quantos desses estouros tinham o par já publicado (campainha perdida) */
unsigned long long dslink_stat_timeouts(void);                 /* ... e quantos polls acabaram por tempo, sem a campainha */
unsigned long long dslink_stat_sleep_us(void);                 /* ... e os µs gastos dentro do poll */
#endif
void dslink_close(DsLink *l, const char *why);                 /* derruba a conexão (why != NULL vira aviso) */
bool dslink_send(DsLink *l, int type, uint64_t t, uint32_t a, uint32_t b, uint32_t c);                                  /* sem carga */
bool dslink_send_payload(DsLink *l, int type, uint64_t t, uint32_t a, uint32_t b, uint32_t c, const void *data, uint32_t n); /* só tipos do aparelho; n de 0 a DSLINK_MAX_PAYLOAD */
/* Próximo evento do aparelho. A carga (len bytes) é copiada para data, que precisa ter DSLINK_MAX_PAYLOAD bytes (ou NULL para descartá-la). */
bool dslink_pop(DsLink *l, DsLinkMsg *m, uint8_t *data);

static inline bool dslink_connected(const DsLink *l) { return l->state == DSLINK_CONNECTED; }
uint64_t dslink_time(const DsLink *l, uint64_t local_now);     /* tempo local em tempo do link */
bool dslink_blocked(const DsLink *l, uint64_t local_now);      /* já chegou ao limite que o par permite? */
uint64_t dslink_limit(const DsLink *l);                        /* o tempo local até onde o par permite avançar (base + peer_t + W); só vale conectado */
void dslink_publish(DsLink *l, uint64_t local_now, bool force);/* informa meu tempo (a cada W/2, ou na hora com force) */
void dslink_set_paused(DsLink *l, bool paused, uint64_t local_now); /* menu aberto: o par espera e não conta o tempo limite */
const char *dslink_status(const DsLink *l, char *buf, size_t n);    /* texto curto para o título da janela */
