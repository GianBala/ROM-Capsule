#pragma once
#include <stdbool.h>
#include <stdint.h>

/* O "ar" e o estado do MAC do Wi-Fi do DS (docs/analise-referencias-2026-10-18/ds-wifi/ficha-chip-wifi.md, seções 3.d a 3.g e 4).
 * Só dados: sem dependência do resto do motor, para o nds.h poder incluir este arquivo antes da struct Wifi.
 *
 * O chip (wifi.c, wifi_mac.c) não conhece o link. Ele fala com o ar por UM evento de saída (o quadro transmitido, WifiAirFrame, entregue pelo callback air_tx no instante t0 em que o preâmbulo
 * começa) e UM de entrada (wifi_air_rx: o mesmo registro, vindo do outro aparelho; o chip decide em t0 + preâmbulo se ouve). Sem callback, o quadro some, como um aparelho sozinho na sala. */

/* estados do transceptor (ficha 3.a): E0 recém-ligado, E1 desligado, E2 ligando, E3 recepção ociosa, E4 recebendo, E5 transmitindo, E6 esperando no ciclo multijogador (o pai, as respostas; o filho, a sua vez) */
enum { WS_E0, WS_E1, WS_E2, WS_E3, WS_E4, WS_E5, WS_E6 };

enum { WIFI_RXQ = 128 };                                         /* pela rede local, um computador que engasga até 100 ms deve ao programa os ciclos desse tempo (CMD e ACK, até seis por quadro) */
enum { WIFI_AIR_MAXLEN = 2400 };                                /* o maior quadro do transporte local do aparelho é 2.376 bytes */
enum { AIR_COMMON, AIR_BEACON, AIR_CMD, AIR_REPLY, AIR_ACK };   /* o tipo é só informativo (logs e testes): o receptor classifica pelo próprio quadro */
enum { TXK_LOC, TXK_BEACON, TXK_CMD, TXK_REPLY, TXK_ACK };      /* o que está sendo transmitido */

typedef struct {
  int64_t t0;               /* ciclo do ARM9 em que o preâmbulo começa */
  uint8_t channel;          /* 1 a 14; o canal 0 (desconhecido) nunca gera o evento */
  uint8_t rate;             /* 1 ou 2 (Mbit/s) */
  uint8_t kind;             /* AIR_* */
  uint16_t preamble_us;     /* 96 (curto, só a 2 Mbit/s) ou 192 */
  uint32_t dur_us;          /* duração no ar: preâmbulo + dados */
  uint16_t len;             /* bytes do quadro IEEE: cabeçalho + corpo + FCS (sem o TXHDR de 12 bytes) */
  int64_t atraso;           /* só na LAN (wifi_lan.h): quantos ciclos depois de t0 de quem mandou ele vale aqui; 0 entre janelas */
  int64_t espera;     /* LAN: quanto disso foi esperando o chip daqui ficar livre */
  uint32_t from;            /* os 24 bits baixos do MAC do emissor (0 no par de sempre): desempata quadros que começam no mesmo instante */
  uint8_t data[WIFI_AIR_MAXLEN];
} WifiAirFrame;

typedef void (*WifiAirTx)(void *ctx, const WifiAirFrame *f);
typedef bool (*WifiAirKnown)(void *ctx, int64_t t, bool poll);   /* todo quadro de outro aparelho com t0 <= t já chegou? poll = pode ler o link agora (fora da execução da CPU) */

/* estado do MAC: transmissão, recepção, beacon e multijogador (os passos 7 a 12 da ficha; cada passo acrescenta o seu). Tudo zerado = ocioso. */
typedef struct {
  WifiAirTx air_tx;         /* saída para o ar (NULL = o quadro some) */
  void *air_ctx;
  WifiAirKnown air_known;   /* até onde o ar é conhecido (NULL = tudo: sem link, como nos testes) */
  uint16_t seqno;           /* W_TX_SEQNO: 12 bits */
  bool off_pending;         /* pediram para desligar o transceptor com um quadro em curso: desliga quando ele terminar (ficha 3.a, T8) */
  /* transmissão em curso */
  int tx_phase;             /* 0 ociosa, 1 preâmbulo, 2 dados */
  int tx_kind;              /* TXK_* */
  int tx_loc;               /* 0 a 2: LOC1 a LOC3 */
  int64_t tx_t_data, tx_t_end;   /* ciclos do ARM9: fim do preâmbulo (IRQ07) e fim do quadro */
  uint32_t tx_hdr;          /* deslocamento, em bytes, do TXHDR na RAM do chip */
  uint16_t tx_len;          /* comprimento do quadro IEEE */
  bool tx_ram;              /* o quadro está na RAM do chip (senão o chip o gerou: ACK do CMD e resposta vazia, em synth) */
  bool tx_seq;              /* este quadro leva o número de sequência do chip */
  uint16_t tx_seq_val;
  uint64_t tx_stamp;        /* o carimbo de tempo do beacon (W_US_COUNT no fim do preâmbulo) */
  uint8_t synth[40];
  bool beacon_pending;      /* a IRQ14 pediu um beacon que ainda não pôde sair */
  /* multijogador, pai */
  bool mp_parent;           /* há um ciclo em curso (do CMD até o ACK) */
  bool mp_two;              /* a taxa do CMD */
  bool cmd_wait;            /* o CMD não cabe em W_CMD_COUNT: espera esgotar para falhar */
  bool cmd_fail_on, mp_ack_on;
  int64_t cmd_fail_at, mp_tc, mp_ta;   /* instante da falha, fim do CMD, começo do ACK */
  uint16_t mp_mask, mp_replied, mp_T;   /* filhos pedidos (bit n = AID n), filhos que responderam, tempo por filho */
  uint32_t mp_hdr;          /* o TXHDR do CMD */
  /* multijogador, filho */
  bool rep_on, rep_empty;   /* a resposta está agendada; é a vazia */
  int64_t rep_at;
  uint32_t rep_hdr;
  uint16_t rep_len;
  /* recepção: quadros que chegaram do ar e ainda não começaram a ser ouvidos (ordenados por início), e o que está sendo recebido */
  struct { WifiAirFrame f; int64_t tr, tf; } rxq[WIFI_RXQ];
  int rxq_n;
  unsigned rxq_max, rxq_lost; /* o máximo que a fila já teve e quantos quadros se perderam por ela estar cheia */
  bool rx_on;               /* recebendo um quadro (E4) */
  int rx_back;              /* o estado a que voltar quando a recepção acabar (E3 ou E6) */
  int64_t rx_tf;            /* ciclo do ARM9 do fim da recepção em curso */
  WifiAirFrame rx_f;        /* o quadro em curso */
  bool cmd_seen;            /* já chegou um CMD: o controle de sequência dele está em cmd_seq (um CMD repetido não é guardado) */
  uint16_t cmd_seq;
  /* acesso ao meio (wifi_mac.c, meio_ocupado_ate): uma transmissão pedida com o meio ocupado espera o fim dele, um DIFS e um recuo */
  bool cca_on;              /* esperando o meio ficar livre: em cca_at o chip tenta de novo */
  int64_t cca_at;
  bool dec_on;              /* uma transmissão pedida em dec_at espera o ar ser conhecido até dec_at - LAT para decidir (o laço espera as outras janelas) */
  int64_t dec_at;
  int64_t nav_until;        /* NAV: o fim do quadro de outro aparelho mais o campo Duração dele */
  int64_t ar_until;         /* um quadro no ar que o chip não ouviu (estava transmitindo, por exemplo) ocupa o meio até o fim dele */
  uint32_t bo;              /* estado do recuo: pseudoaleatório, semeado pelo MAC (determinístico) */
} WifiMac;
