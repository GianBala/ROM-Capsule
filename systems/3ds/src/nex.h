#pragma once
/* O servidor de jogos (NEX) que os jogos do 3DS procuram para o GTS, o Wonder Trade e o Battle Spot. Ele mora dentro do programa: cada janela atende o seu próprio jogo, e o que é de
 * todos (nexgame.c) fica no meio comum entre as janelas. nex.c cuida do transporte (PRUDP), da entrada (o bilhete) e da chamada dos métodos (RMC). */
#include "n3ds.h"

#define NEX_AUTH_HOST "10.0.0.1" /* o mesmo de SOC_SERVER_IP, em texto: é assim que o jogo o recebe */
enum { NEX_AUTH_PORT = 60000, NEX_GAME_PORT = 60001, NEX_REPLY_MAX = 65536 };

void nex_input(N3DS *n, uint32_t ip, uint16_t port, uint16_t from, const uint8_t *d, uint32_t len); /* um datagrama do jogo para o servidor */
void nex_tick(N3DS *n);
void nex_free(N3DS *n);
void nex_password(const N3DS *n, char out[17]);               /* a senha da conta deste console: o jogo a pede ao serviço frd:u para abrir o bilhete */
uint64_t nex_time(const N3DS *n);                             /* a hora do console no formato do NEX */

/* leitura e escrita dos dados dos métodos */
typedef struct { const uint8_t *p; uint32_t n, at; bool bad; } Rd;
typedef struct { uint8_t *p; uint32_t n, cap; bool full; } Wr;
uint8_t rd8(Rd *r); uint16_t rd16(Rd *r); uint32_t rd32(Rd *r); uint64_t rd64(Rd *r);
const uint8_t *rd_bytes(Rd *r, uint32_t n);                   /* NULL = não cabe */
const uint8_t *rd_buf(Rd *r, uint32_t *n);                    /* tamanho de 32 bits e os bytes */
const uint8_t *rd_qbuf(Rd *r, uint32_t *n);                   /* tamanho de 16 bits e os bytes; também serve para um texto */
void wr8(Wr *w, uint32_t v); void wr16(Wr *w, uint32_t v); void wr32(Wr *w, uint32_t v); void wr64(Wr *w, uint64_t v);
void wr_bytes(Wr *w, const void *d, uint32_t n);
void wr_buf(Wr *w, const void *d, uint32_t n); void wr_qbuf(Wr *w, const void *d, uint32_t n); void wr_str(Wr *w, const char *s);

/* as estruturas: a partir do NEX 3.5 cada uma leva a revisão e o tamanho na frente; o servidor descobre qual é o caso pela ficha de entrada do jogo */
bool nex_headers(const N3DS *n);
uint32_t rd_begin(const N3DS *n, Rd *r); void rd_end(Rd *r, uint32_t end); /* devolve onde a estrutura acaba (0 = sem cabeçalho); rd_end pula o que não foi lido */
uint32_t wr_begin(const N3DS *n, Wr *w, uint32_t rev); void wr_end(Wr *w, uint32_t at);
uint32_t nex_random(N3DS *n);
bool nexgame_translate(N3DS *n, int seat, uint8_t key[32], bool *known); /* este jogo e o do outro lugar falam em formatos diferentes? known: já dá para saber (estão numa sala); key: a chave dela */
void nexp2p_send(N3DS *n, int seat, uint16_t from, uint16_t to, uint8_t *d, uint32_t len); /* um datagrama que sai para outra janela; muda no lugar, se for o caso (nexp2p.c) */
void nexp2p_heard(N3DS *n, int seat, uint16_t from, uint16_t to, const uint8_t *d, uint32_t len);  /* um que chega de outra janela */
void nexp2p_free(N3DS *n);
void nexgame_free(N3DS *n);
void nexgame_leave(N3DS *n);                                  /* o jogo saiu do servidor */
void nexgame_tick(N3DS *n);
#define NEX_WAIT 0xFFFFFFFFu                                  /* nexgame_call: ainda não dá para responder; chame outra vez com o mesmo pedido (só a troca do GTS com outro computador) */
bool nexgame_ready(N3DS *n);                                 /* o servidor pode atender agora? pela rede local, a área comum pode estar com outro aparelho */
void nexgame_station(N3DS *n, const char *url);              /* o endereço em que os outros jogos acham este */
void nexgame_message(N3DS *n, int from, const uint8_t *d, uint32_t len);

/* os métodos dos jogos (nexgame.c). Devolve o código de erro do NEX, ou 0 com a resposta em w */
uint32_t nexgame_call(N3DS *n, uint32_t proto, uint32_t method, Rd *r, Wr *w);
void nex_push(N3DS *n, uint32_t proto, uint32_t method, const Wr *body); /* o servidor chama o jogo (avisos) */
