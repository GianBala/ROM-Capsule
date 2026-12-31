#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "wifi_mac.h"

/* O cliente do Download Play (wireless multiboot) do Nintendo DS, no nível do quadro do ar: o papel que o firmware tem quando o jogador escolhe "DS Download Play" no menu do aparelho
 * (docs/plano-conexao-ds-2026-11-17.md, F6). Código nosso, escrito do GBATEK ("DS Wifi Nintendo Beacons" e "DS Wifi Nintendo DS Download Play") e do que o próprio chip já modela do
 * lado do filho (wifi_mac.c); o Poké Transfer da geração 5 é quem distribui o programa filho, e o jogo real é o oráculo.
 *
 * Só dados e quadros: sem dependência do resto do motor (os testes alimentam quadros montados à mão e leem os que saem). A máquina não roda jogo nenhum enquanto o cliente trabalha:
 * ele escuta os beacons que chegam do ar, escolhe o distribuidor, autentica, associa, responde aos comandos de multijogador (NameRequest, RSA, pacotes de dados, Final) no instante em
 * que o chip de um filho responderia (o fim do CMD mais 16 µs, mais (10 + Tc) µs por filho de AID menor) e junta o programa. A assinatura RSA não é conferida (o aparelho confere; aqui o
 * distribuidor é o jogo que o usuário escolheu). Tudo em ciclos do ARM9 (`t0` dos quadros), como o ar do chip. */

enum { DL_SCAN, DL_AUTH, DL_ASSOC, DL_RUN, DL_DONE, DL_FAIL };   /* escuta; esperando a resposta da autenticação; da associação; recebendo (nomes, RSA, pacotes, final); terminou; desistiu */

enum { DL_MAX_BIN = 4u << 20 };       /* o maior binário aceito (ARM9 ou ARM7): a memória principal inteira */

typedef struct {
  uint32_t entry9, entry7;
  uint32_t hdr_tmp, hdr_dest, hdr_size;
  uint32_t a9_tmp, a9_dest, a9_size;
  uint32_t a7_tmp, a7_dest, a7_size;
} DlRsa;

typedef struct {                       /* o que o beacon do distribuidor diz (e o que o programa baixado vê em 0x027FFC40 e seguintes) */
  uint8_t bssid[6];
  uint8_t channel;
  uint8_t attr;                        /* o "tipo do beacon": bit 0 aceita entrada, bit 1 multiboot */
  uint16_t capab, interval, listen;    /* capacidade, intervalo em TU, intervalo de escuta (o período do TIM) */
  uint32_t ggid;                       /* o "Game ID" do beacon */
  uint16_t tgid;                       /* o código de fluxo aleatório */
  uint16_t cmd_size, reply_size;       /* tamanho dos dados do CMD e da resposta, em bytes */
  uint16_t preamble_us;                /* o preâmbulo com que o distribuidor transmite: o cliente usa o mesmo */
  uint8_t rssi;
} DlHost;

typedef struct {
  int state;
  /* o cliente */
  uint8_t mac[6];
  uint8_t name[20];                    /* o nome do usuário (até 10 caracteres UCS-2), das configurações do firmware */
  unsigned name_len, color;
  WifiAirTx tx; void *tx_ctx;
  uint16_t seq;                        /* o próximo número de sequência (12 bits) */
  /* o distribuidor */
  DlHost host;
  bool have_host;
  uint16_t snippets;                   /* os trechos de propaganda vistos (bit n = trecho n) */
  uint8_t ad[0x358];                   /* a propaganda remontada: ícone, cor favorita, nome, nome do jogo e descrição */
  unsigned beacons;                    /* beacons do distribuidor escolhido já vistos */
  int64_t beacon_end;                  /* o fim do último beacon dele */
  unsigned step_beacons, tries;        /* beacons vistos desde o último pedido; pedidos feitos neste passo */
  uint16_t aid;
  /* o download */
  DlRsa rsa; bool have_rsa;
  uint8_t hdr[0x200];                  /* o cabeçalho do programa baixado (hdr_size bytes) */
  uint8_t *img9, *img7;
  uint8_t *got;                        /* um byte por pacote: já chegou */
  unsigned psize, n_hdr, n9, n7, n_packets, n_got, next_wanted;
  bool adianta; unsigned pedir;        /* pela rede local (wifi_ar.c): pedir a cada comando um pacote ainda não pedido, sem esperar o anterior; o próximo da volta */
  unsigned name_snip;                  /* o próximo trecho do nome a responder (0 a 4) */
  uint8_t last_cmd;
  bool final_seen;
  /* contadores (testes e registro) */
  unsigned cmds, replies, dup_packets;
} DlPlay;

void dlplay_init(DlPlay *d, const uint8_t mac[6], const uint8_t name_ucs2[20], unsigned name_len, unsigned color, WifiAirTx tx, void *tx_ctx);
void dlplay_free(DlPlay *d);
void dlplay_rx(DlPlay *d, const WifiAirFrame *f);   /* um quadro chegou do ar (f->t0 = o começo do preâmbulo, em ciclos do ARM9) */
bool dlplay_done(const DlPlay *d);                  /* o programa inteiro chegou e o distribuidor foi avisado */
bool dlplay_failed(const DlPlay *d);
const char *dlplay_state_name(const DlPlay *d);
/* os bytes do programa recebido: cabeçalho (hdr_size bytes), ARM9 e ARM7, com os destinos e as entradas do quadro RSA; só valem com dlplay_done */
const uint8_t *dlplay_header(const DlPlay *d);
const uint8_t *dlplay_arm9(const DlPlay *d);
const uint8_t *dlplay_arm7(const DlPlay *d);
/* a soma de verificação dos trechos de propaganda do beacon (GBATEK): sobre [22h..87h] do elemento do fabricante, as meias-palavras somadas e invertidas */
uint16_t dlplay_snippet_sum(const uint8_t *vendor_ie_body);
uint32_t dlplay_crc32(const uint8_t *p, unsigned n);   /* o FCS do quadro IEEE */
