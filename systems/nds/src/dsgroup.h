#pragma once
#include "dslink.h"

/* Até 4 janelas do DS no mesmo PC (docs/plano-ate-4-janelas-ds-2026-12-01.md, F2). Uma malha de pares: cada janela tem um LUGAR (0 a 3) e uma ligação (um DsLink, o mesmo de um par, já
 * testado) com cada um dos outros lugares. O ponto de encontro do par de lugares (a, b) é <prefixo>-<a><b>.sock: quem chegar primeiro escuta, o outro conecta, como sempre. O lugar se pega com uma trava
 * (flock no Linux, mutex nomeado no Windows) que cai sozinha se a janela morrer; sem lugar livre é "grupo cheio".
 *
 * Linha do tempo única: o grupo tem UM tempo T = tempo local - base, com uma base por janela. Dois sozinhos que se ligam começam em T = 0 no instante da ligação, como no par de sempre (o que
 * abriu o ponto de encontro dá o identificador do grupo, DSGROUP_MSG_FORM). Quem chega a um grupo já formado ENTRA: adota o tempo que o membro informou (DSGROUP_MSG_HELLO) e avisa
 * (DSGROUP_MSG_JOINED); até lá o membro fica parado, porque a ligação nova tem tempo 0 do outro lado e o limite dele (peer_t + W) é o presente. O tempo adotado NÃO se arredonda ao quadro
 * (adiantaria quem entra em até um quadro, e os quadros dos outros chegariam atrasados): quem entra roda sozinha (GS_ALIGN, o grupo parado, no máximo um quadro) até o alinhamento ao quadro dela
 * ter a fase do tempo do grupo, e só então entra, com o tempo do membro (a menos de uma fatia).
 * Dois grupos já formados que se encontram não se juntam: o de identificador maior se desfaz e entra no outro.
 *
 * Limite de avanço = o menor entre as ligações (dsgroup_limit); o quadro do ar vai a todas as ligações que já entraram (GS_UP); a ordem de entrega vem do tempo e do emissor (wifi_mac.c). */

enum { DSGROUP_SEATS = 4, DSGROUP_MSG_HELLO = DSLINK_DATA + 8, DSGROUP_MSG_FORM = DSLINK_DATA + 9, DSGROUP_MSG_JOINED = DSLINK_DATA + 10 };
enum { GS_DOWN, GS_WAIT, GS_JOINING, GS_ALIGN, GS_UP }; /* por ligação: sem conexão; conectada e esperando o HELLO do outro; o outro está entrando; eu estou entrando e rodando sozinha até a fase do quadro bater; já no grupo */

typedef struct DsGroup {
  bool enabled;
  int seat;                    /* 0 a 3; -1 = sem lugar (ainda, ou grupo cheio) */
  char prefix[96];             /* ponto de encontro: <prefixo>-<a><b>.sock por par de lugares, <prefixo>-seat<k>.lock pelo lugar */
  char gen[16], name[32];
  int profile, lang;
  uint64_t window, frame;      /* W; ciclos de um quadro de vídeo */
  int lock_fd;                 /* Linux: o arquivo da trava do lugar */
  void *lock;                  /* Windows: o mutex do lugar */
  int64_t retry_ms;            /* quando tentar pegar um lugar de novo */
  uint32_t gid;                /* identificador do grupo; 0 = sozinha */
  int join_seat;               /* a ligação por onde estou entrando (GS_ALIGN); -1 = nenhuma */
  uint32_t join_gid;           /* o grupo em que entro e o tempo dele quando o membro informou */
  uint64_t join_t, join_until; /* join_until: o tempo local em que o meu alinhamento ao quadro chega à fase do grupo */
  uint64_t base;               /* tempo local do instante 0 do grupo; só vale com gid != 0 (a conta é módulo 2^64: pode ser "negativo" para quem entrou tarde) */
  uint64_t now, align;         /* o tempo local e o alinhamento ao quadro da última chamada */
  uint8_t st[DSGROUP_SEATS];
  int64_t conflito_ms[DSGROUP_SEATS]; /* o grupo desta ligação perdeu o desempate com o meu: até quando esperar o outro lado se desfazer antes de fechar a ligação (0 = não há) */
  uint32_t mac24[DSGROUP_SEATS]; /* os 24 bits baixos do MAC de cada vizinho (desempate da ordem de entrega) */
  bool mac_sent[DSGROUP_SEATS];
  bool paused, full_noted;
  char notice[96];             /* avisos do grupo (a casca os mostra); os das ligações que são só "aguardando" não entram */
  bool notice_new;
  DsLink peer[DSGROUP_SEATS];  /* peer[j] = a ligação com o lugar j (a do próprio lugar não é usada) */
} DsGroup;

void dsgroup_init(DsGroup *g, const char *gen, const char *game_name, int profile, uint64_t window, uint64_t frame, const char *sock);
void dsgroup_enable(DsGroup *g, bool on);                      /* liga (pega um lugar na próxima dsgroup_poll) ou desliga e solta tudo */
void dsgroup_set_seat(DsGroup *g, int seat);                   /* testes: escolhe o lugar sem a trava */
bool dsgroup_attach(DsGroup *g, int j, int fd, bool host);     /* testes: usa um par já conectado como a ligação com o lugar j */
void dsgroup_poll(DsGroup *g, uint64_t local_now, uint64_t align); /* sem bloquear: lugar, conexões, mensagens de controle, quedas */
bool dsgroup_pop(DsGroup *g, uint64_t local_now, uint64_t align, int *seat, bool *up, DsLinkMsg *m, uint8_t *data); /* o próximo evento do aparelho de qualquer ligação (as mensagens do grupo são tratadas aqui) */
int dsgroup_nup(const DsGroup *g);                             /* ligações já no grupo */
bool dsgroup_any(const DsGroup *g);                            /* alguma ligação conectada (até as que ainda estão entrando) */
uint64_t dsgroup_limit(const DsGroup *g, uint64_t local_now);  /* o menor limite entre as ligações conectadas: a que ainda não deu o HELLO segura no presente */
void dsgroup_publish(DsGroup *g, uint64_t local_now, bool force);
void dsgroup_set_paused(DsGroup *g, bool paused, uint64_t local_now);
void dsgroup_wait(DsGroup *g, int ms);                         /* espera na ligação que decide o limite */
void dsgroup_close(DsGroup *g, const char *why);               /* derruba tudo e solta o lugar */
void dsgroup_mirror(DsGroup *g, DsLink *m);                    /* resume o grupo num DsLink (o espelho que a casca lê: estado, nomes, pausa, aviso) */
