#pragma once
#include <stdbool.h>
#include <stdint.h>

/* A conexão do DS com outros computadores da rede local, no lugar das janelas do mesmo PC (dsgroup.h). O transporte é a malha de common/src/air.h, a mesma do 3DS: descoberta, até 4 lugares, uma
 * conexão por par que continua de onde parou depois de uma queda. Aqui ficam as mensagens do aparelho e o tempo.
 *
 * Cada aparelho anda no próprio relógio: nenhum espera o outro a cada quadro, e por isso a rede não tira quadros do jogo (wifi_lan.h diz como o ciclo multijogador aguenta o atraso). Só se espera
 * quando os dois estão numa conversa (`session`) e um ficou para trás: a rede caiu, ou o outro abriu o menu. Sem isso o jogo daria a conexão por perdida.
 *
 * O instante de cada mensagem vem no relógio de quem mandou. `off` leva um relógio ao outro: é a menor diferença vista entre os dois, e na conversa só muda aos poucos, porque o jogo do filho acerta a
 * linha do vídeo pelo relógio do pai. */

enum { DSNET_SEATS = 4, DSNET_DATA = 2560 };

typedef struct { int type; int64_t t; uint32_t a, b, c, len; } DsNetMsg; /* t: já no relógio daqui */

typedef struct DsNet {
  bool on;                    /* este aparelho usa a rede local (dsnet_use); fica assim mesmo com a conexão desligada no menu */
  bool paused, frozen;        /* frozen: esperando alguém da conversa */
  struct Air *air;            /* NULL = desligada */
  char name[32], gen[16], tag[108];
  int profile, lang;
  uint8_t mac[6];
  int64_t now, mean;          /* mean: o relógio do jogo menos o do sistema, na média (o jogo faz um quadro inteiro em 4 ms e dorme 12) */
  bool mean_ok;
  int64_t step_us, trouble_us;
  uint64_t tick;
  struct {
    uint32_t session;
    uint64_t walk;            /* a última notícia do relógio dele, e quando chegou */
    int64_t walk_us, off, least, talk; /* least: a menor diferença desta rodada de medidas; talk: até quando (no relógio daqui) os dois estão em conversa */
    int64_t knot_us;          /* desde quando a espera por ele dá a volta e chega a mim */
    int n, away;              /* away: quantas medidas seguidas vieram longe demais de off */
    uint8_t untied;           /* quantos nós ele já desfez comigo */
    bool off_ok, mac_ok, clash;
    uint8_t mac[6];
    char name[40];
  } peer[DSNET_SEATS];
  char notice[128];
  bool notice_new;
  uint8_t mine[DSNET_SEATS];  /* quantos nós desfiz com cada lugar */
  uint8_t waiting;            /* por quais lugares este aparelho espera agora */
  unsigned knots;
  unsigned frozen_ms, sent, got, lost; /* para os testes e o diagnóstico */
  int64_t frozen_us;
} DsNet;

void dsnet_use(bool on, const char *ip);                              /* antes de dsnet_init: --lan, --lan-ip */
bool dsnet_wanted(void);
int64_t dsnet_us(void);                                               /* o relógio deste computador, em µs */
uint32_t dsnet_machine(void);                                          /* um número deste computador, sempre o mesmo: dois aparelhos com o mesmo jogo e perfil precisam de endereços diferentes */
void dsnet_init(DsNet *d, const char *gen, const char *tag, const char *name, int profile, const uint8_t mac[6]);
void dsnet_enable(DsNet *d, bool on);
void dsnet_pause(DsNet *d, bool paused);
void dsnet_poll(DsNet *d, int64_t now, bool full);                     /* full = também o que não é urgente (uma vez por quadro basta) */
bool dsnet_pop(DsNet *d, int *seat, DsNetMsg *m, uint8_t *data);       /* data: DSNET_DATA bytes */
void dsnet_send(DsNet *d, int type, int64_t t, uint32_t a, uint32_t b, uint32_t c, const void *data, uint32_t n); /* a todos */
void dsnet_talk(DsNet *d, int seat, int64_t now);                      /* chegou algo do ciclo multijogador que é para este aparelho */
bool dsnet_hold(DsNet *d, int64_t now, bool cheia);                    /* esperar? cheia: não cabe mais nada na fila do chip, então a notícia do outro não chegaria */
void dsnet_sleep(DsNet *d);                                            /* um instante, atendendo a rede */
int dsnet_count(const DsNet *d);
int dsnet_status(DsNet *d, char *names, unsigned n, bool *paused);     /* quantos, os nomes deles e se alguém está no menu; também põe os avisos */
