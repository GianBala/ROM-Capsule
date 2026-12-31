#pragma once
/* (Também é a rede local do DS: systems/nds/src/ds_net.c usa só a parte de air_lan.inc.)
 * O "ar" entre as janelas do 3DS no mesmo PC: uma região de memória compartilhada com 4 lugares, um por janela. Nada passa pela rede.
 * Cada lugar tem quadros de aviso (o anúncio de rede local, o infravermelho...), que os outros leem quando quiserem, e uma fila de mensagens por vizinho (um só escreve, um só lê).
 * O lugar se pega com uma trava que o sistema solta sozinho se a janela morrer. Os tempos das janelas não andam travados como no DS: aqui o jogo entrega pacotes prontos ao sistema e
 * espera por eles, então basta que uma não se adiante demais (n3ds_net_wait, em uds.c). */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { AIR_SEATS = 4, AIR_MSG_MAX = 2592, AIR_BOARD_MAX = 1024, AIR_COMMON = 1 << 17 };
enum { AIR_BEACON = 0, AIR_IR, AIR_CEC, AIR_FRD, AIR_BOARDS };

typedef struct Air Air;
Air *air_open(const char *gen, const char *tag, const char *name, int profile); /* gen: só as janelas do mesmo grupo se veem; tag: outro ponto de encontro (testes), ou NULL */
void air_close(Air *a);
void air_use_lan(bool on, const char *ip);        /* antes de air_open: os outros estão em outros computadores da rede local (air_lan.inc); ip: procura direto naquele endereço, ou NULL */
void air_lan_cut(int ms);                         /* ensaios: tira o cabo de rede deste computador por esse tempo */
void air_idle(Air *a);                            /* o jogo está parado (menu aberto): só mantém a conexão da rede viva */
int air_seat(const Air *a);                       /* 0 a 3; -1 = as quatro vagas estão tomadas (tenta de novo sozinho) */
void air_poll(Air *a, uint64_t now);              /* a cada tique: o tempo desta janela, a vaga e quem morreu */
void air_set_paused(Air *a, bool paused);
bool air_present(const Air *a, int seat);         /* há outra janela viva nesse lugar */
int air_count(const Air *a);                      /* quantas outras janelas */
uint32_t air_session(const Air *a, int seat);     /* muda quando outra janela ocupa o lugar; 0 = vazio */
bool air_paused(const Air *a, int seat);
/* O avanço de cada janela mora na memória comum e é um número só. Se cada uma guardasse a sua conta sobre as outras, as contas discordariam e quatro janelas podiam esperar em círculo para sempre;
 * assim a mais atrasada de todas nunca espera. */
int64_t air_lead(const Air *a, int seat);         /* quanto esta janela está à frente daquela, em ciclos do ARM11 (negativo = atrás) */
void air_align(Air *a, int seat);                 /* esta passa a contar do mesmo ponto que aquela (ao entrar na rede dela) */
uint64_t air_walk(const Air *a, int seat);        /* o último tempo que se conhece daquela janela, como ela o deu a air_poll */
const char *air_name(const Air *a, int seat, int *profile);
bool air_room(const Air *a, int seat, uint32_t n); /* cabe uma mensagem de n bytes? */
bool air_idle_to(Air *a, int seat);               /* pela rede: a fila para ele está quase vazia? (o que não tem pressa só usa a sobra) */
bool air_send(Air *a, int seat, uint32_t type, const void *data, uint32_t n);
bool air_recv(Air *a, int *seat, uint32_t *type, uint8_t *data, uint32_t *n); /* data: AIR_MSG_MAX bytes */
void air_publish(Air *a, int board, const void *data, uint32_t n);            /* n = 0: retira o aviso */
void *air_lock(Air *a);                           /* a área comum (AIR_COMMON bytes, zerada quando a primeira janela chega), só para esta janela até air_unlock; NULL = sem vaga ou ocupada demais */
void air_unlock(Air *a);
bool air_area(Air *a);                            /* air_lock daria certo agora? Pela rede a área tem um dono por vez: se é outro, pede a ele e devolve false; tente de novo no próximo passo */
const void *air_look(Air *a);                     /* pela rede: a última versão que se conhece da área, só para ler; NULL entre janelas (use air_lock) */
bool air_is_lan(const Air *a);
enum { AIR_FINE, AIR_DOWN, AIR_ODD };              /* a rede vai bem; caiu a conexão com alguém, que ainda pode voltar; há um jogo na rede, mas de outra versão do programa */
int air_trouble(const Air *a);
void air_debug(Air *a);                           /* ensaio: escreve o estado da conexão pela rede */
uint32_t air_my_session(const Air *a);
uint32_t air_read(const Air *a, int seat, int board, uint8_t *data);          /* o tamanho, ou 0; data: AIR_BOARD_MAX bytes */
