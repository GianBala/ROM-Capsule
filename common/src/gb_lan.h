#pragma once
/* PROTÓTIPO: o cabo do Game Boy pela rede local (gb_lan.inc, incluído pelo serial.c do gb e do gbc). */
#include <stdbool.h>
#include <stdint.h>

enum { SER_LAN_Q = 16 };
typedef struct {
  uint64_t next;            /* até este ciclo não há nada a fazer */
  bool lead;                /* comando o cabo: a última transferência que valeu começou aqui */
  bool aligned;             /* o outro comanda: o meu tempo está preso ao dele */
  bool had_off;             /* off já foi medido */
  uint64_t off, peer_t;     /* o meu tempo menos o dele; até onde sei que ele não começou outra */
  uint64_t last;            /* a última transferência que valeu (tempo meu) */
  uint64_t near_t;          /* onde o outro está, no meu tempo (só quem comanda usa: o outro lado o informa a cada quadro) */
  uint64_t said;            /* o último tempo que informei */
  bool near_ok, used;       /* near_t vale; já houve alguma transferência */
  uint32_t seq;             /* número da minha transferência */
  bool have, armed;         /* a resposta dela chegou; o outro jogo estava à espera de um byte */
  uint8_t in;
  struct { uint64_t t0; uint32_t seq, len, pos; uint8_t v; } q[SER_LAN_Q]; /* partidas do outro ainda não tratadas */
  int qn;
  /* medidas (relógio real); os nomes são os do GBA, que a casca comum mostra */
  uint64_t frame_wait, wait0, nx;
  int d;
  uint32_t resets, echo_bad;
} LanSer;
