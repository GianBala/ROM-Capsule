#pragma once
/* Transferência de Pokémon entre dois jogos, com os dois fechados. Cada CAMINHO (PknRoute) diz de que geração para qual, quem pode ir, o que o destino precisa ter e como converter;
 * o resto (abrir os lados, a lista do que vai, a gravação segura) é igual em todos. Os caminhos: gerações 1 e 2, nos dois sentidos (Time Capsule), 3 para 4 (Pal Park), 4 para 5 (Poké Transfer), 5 para 6 e 7 (Poké Transporter),
 * 6 para 7 (Pokémon Bank) e, em todas, entre jogos da mesma geração.
 *
 * A gravação (pkn_transfer_commit) nunca perde um Pokémon: com os dois perfis travados, copia os dois saves, grava o do destino, relê do disco e confere cada Pokémon, e só então o
 * tira da origem. Uma queda no meio pode deixar uma cópia nos dois jogos, nunca em nenhum. */
#include <stddef.h>
#include <stdint.h>

#include "pkmconv.h"
#include "pkmrom.h"
#include "pkmsave.h"

typedef struct { /* um dos dois jogos da tela */
  char path[1024];       /* o .sav do perfil */
  PknSave save;
  PknSaveStatus status;
  const PknTables *tab;  /* da ROM do jogo; de quem chama, tem de viver mais que o lado */
  uint8_t hash[32];      /* SHA-256 do arquivo quando foi aberto: se ele mudou, a gravação para */
} PknSide;
PknSaveStatus pkn_side_open(PknSide *s, const char *path, const PknTables *tab);
void pkn_side_close(PknSide *s);

typedef enum {
  PKN_WHY_OK = 0,
  PKN_WHY_EMPTY,      /* não há Pokémon na vaga */
  PKN_WHY_BAD,        /* os dados dele estão estragados */
  PKN_WHY_EGG,
  PKN_WHY_FUSED,      /* Kyurem Black ou White, ou o Necrozma com o Solgaleo ou a Lunala */
  PKN_WHY_UNKNOWN,    /* espécie ou golpe que o destino não conhece */
  PKN_WHY_BAG_FULL,   /* o item que ele segura não cabe na mochila da origem */
  PKN_WHY_BOX_TAKEN,  /* a vaga de destino está ocupada */
  PKN_WHY_NO_DEX,     /* o destino ainda não recebeu a Pokédex */
  PKN_WHY_NO_NATIONAL, /* nem a Pokédex Nacional, que o Pal Park e o Poké Transfer exigem */
  PKN_WHY_MOVE,       /* sabe um golpe de HM */
  PKN_WHY_ITEM,       /* segura um item que não existe na geração seguinte */
  PKN_WHY_MAIL,       /* segura uma carta */
  PKN_WHY_MEW,        /* só o de distribuição vai para a geração 7 */
  PKN_WHY_CELEBI,     /* abaixo do nível 30 */
  PKN_WHY_ODD_EGG,    /* sabe o golpe do Odd Egg do Crystal */
  PKN_WHY_PICHU,      /* o de orelha espetada não sai do HeartGold e do SoulSilver */
  PKN_WHY_COSPLAY,    /* a Pikachu fantasiada não sai do Omega Ruby e do Alpha Sapphire */
  PKN_WHY_FORM,       /* uma forma que o destino não conhece */
  PKN_WHY_NATIONAL    /* este Pokémon não é da região do destino, que ainda não tem a Pokédex Nacional */
} PknWhy;

typedef struct PknRoute {
  int from_gen; unsigned to_gens;                                                    /* to_gens: bit N = geração N */
  int item_back;                                                                     /* o item que ele segura: 0 vai com ele, convertido; 1 volta para a mochila de origem; 2 vai se existir no destino, e senão volta */
  PknWhy (*ready)(const PknSide *to);                                                /* o que o destino precisa ter alcançado: uma regra por caminho, fácil de mudar */
  PknWhy (*allowed)(const PknSide *from, const PknSide *to, const uint8_t *mon);     /* quem pode ir (mon em claro) */
  int (*convert)(const PknSide *from, const PknSide *to, const uint8_t *mon, uint8_t *out);
} PknRoute;
const PknRoute *pkn_route(PknGroup from, PknGroup to); /* NULL = não há caminho */
int pkn_item_returns(const PknRoute *rt, int item); /* este item (número da origem) volta para a mochila? */

typedef struct { int from_box, from_slot, to_box, to_slot; } PknMove;
#define PKN_MOVES_MAX 960

/* Este Pokémon pode ir? Confere tudo menos a vaga de destino e a mochila, que dependem do resto da lista. */
PknWhy pkn_transfer_check(const PknSide *from, const PknSide *to, int box, int slot);
/* A lista inteira cabe? Devolve o primeiro motivo e o índice em *bad (-1 se está tudo certo). */
PknWhy pkn_transfer_check_all(const PknSide *from, const PknSide *to, const PknMove *mv, int n, int *bad);
PknWhy pkn_transfer_ready(const PknSide *from, const PknSide *to); /* o que falta no destino, seja quem for o Pokémon */
/* Como este Pokémon é e como ficaria no destino. 0 ok, -1 se não dá para converter. */
int pkn_transfer_preview(const PknSide *from, const PknSide *to, int box, int slot, PknMonInfo *before, PknMonInfo *after);
const char *pkn_why_text(PknWhy w); /* a frase para o usuário, no idioma de agora */

typedef enum {
  PKN_TR_OK = 0,
  PKN_TR_REFUSED,      /* algum envio não pode ser feito (why, bad) */
  PKN_TR_OPEN,         /* um dos perfis está aberto */
  PKN_TR_CHANGED,      /* um dos saves mudou desde que a tela o leu */
  PKN_TR_IO,           /* não deu para gravar: os dois saves ficaram como estavam */
  PKN_TR_DUPLICATED,   /* o destino foi gravado e a origem não, nem deu para desfazer: os Pokémon estão nos dois */
  PKN_TR_DAMAGED       /* o destino não ficou como devia nem deu para desfazer: a origem está inteira, e o destino de antes está em backup_to */
} PknTransferStatus;
typedef struct { PknWhy why; int bad; char backup_from[1100], backup_to[1100]; } PknTransferResult;
/* Os passos, na ordem; `step` é chamado ANTES de cada um. Só os testes o usam: != 0 simula a queda naquele ponto (a função para sem arrumar nada). */
enum { PKN_STEP_BACKUP = 1, PKN_STEP_WRITE_TO, PKN_STEP_VERIFY_TO, PKN_STEP_WRITE_FROM, PKN_STEP_VERIFY_FROM, PKN_STEP_DONE };
typedef int (*PknStep)(void *user, int step);
PknTransferStatus pkn_transfer_commit(PknSide *from, PknSide *to, const PknMove *mv, int n, PknTransferResult *r, PknStep step, void *user);
const char *pkn_transfer_text(PknTransferStatus s);
