#pragma once
/* O que a transferência de Pokémon lê da ROM do usuário, sempre na hora: dados das espécies, PP dos golpes, nomes, tabela de formas da Pokédex e a chave que assina os saves da
 * geração 7. Nada disso está no repositório nem no instalador. Abre tanto a ROM solta quanto o executável montado pelo launcher (a ROM embutida, achada pelo trailer).
 * Toda leitura confere os limites: uma ROM estragada dá erro, nunca lê fora do buffer (launcher/tests/pkm_test.c). */
#include <stddef.h>
#include <stdint.h>

typedef enum { PKN_G_NONE = 0, PKN_G_BW, PKN_G_B2W2, PKN_G_XY, PKN_G_ORAS, PKN_G_SM, PKN_G_USUM } PknGroup;
int pkn_group_gen(PknGroup g); /* 5, 6, 7 (0 = nenhum) */
PknGroup pkn_group_of_game(const char *game_id); /* "pokemon-black" -> PKN_G_BW; PKN_G_NONE para os jogos que a transferência ainda não conhece */

typedef struct { uint8_t *d; size_t n; } PknBuf;
void pkn_buf_free(PknBuf *b);

typedef struct { uint8_t *d; size_t n; int count; uint32_t (*at)[2]; } PknPack; /* um NARC (DS) ou GARC (3DS) aberto: at[i] = início e tamanho do arquivo i dentro de d */
void pkn_pack_free(PknPack *p);

typedef struct PknRom PknRom;
PknRom *pkn_rom_open(const char *path, char *err, size_t errn); /* NULL se não abre ou não é de um dos 12 jogos de DS (geração 5) e 3DS */
void pkn_rom_close(PknRom *r);
PknGroup pkn_rom_group(const PknRom *r);
const char *pkn_rom_code_str(const PknRom *r);                   /* o código do cabeçalho ("IRBO", "CTR-P-EKJA") */
int pkn_rom_file(PknRom *r, const char *path, PknBuf *out);      /* um arquivo do sistema de arquivos da ROM ("a/0/0/7"); 0 ok, -1 erro */
int pkn_rom_pack(PknRom *r, const char *path, PknPack *out);     /* o mesmo, já aberto como pacote */
int pkn_rom_code(PknRom *r, PknBuf *out);                        /* o código principal, descomprimido */

int pkn_lz11(const uint8_t *d, size_t n, PknBuf *out);           /* 0 ok, -1 dados inválidos */
int pkn_blz(const uint8_t *d, size_t n, PknBuf *out);            /* compressão "de trás para a frente" do código do DS e do 3DS */

#define PKN_NAME_MAX 12
enum { PKN_POCKET_ITEMS = 0, PKN_POCKET_MEDICINE = 1, PKN_POCKET_TM = 2, PKN_POCKET_BERRIES = 3, PKN_POCKET_KEY = 4, PKN_POCKETS = 5 }; /* os números são os da ROM */
#define PKN_LANGS 9 /* índice = o idioma gravado no Pokémon: 1 japonês, 2 inglês, 3 francês, 4 italiano, 5 alemão, 7 espanhol, 8 coreano */
typedef struct {
  PknGroup group;
  uint8_t *personal; int nper, per_size;             /* dados por espécie e forma */
  uint8_t *pocket; int nitems;                       /* DS: o bolso da mochila de cada item (PKN_POCKET_*) */
  uint8_t *pp; int nmoves;                           /* 3DS: PP de cada golpe */
  uint16_t (*names[PKN_LANGS])[PKN_NAME_MAX + 1];    /* 3DS: nome da espécie por idioma, em UTF-16 terminado em 0 */
  int nspecies, max_species;                         /* linhas de `names`; a última espécie que o jogo conhece */
  uint16_t form_first[1024]; uint8_t form_count[1024]; /* 3DS: a posição de cada forma nas listas da Pokédex (count 0 = espécie sem formas) */
  uint8_t sign_pub[0x7E], sign_n[96], sign_d[96];    /* geração 7: a chave que o jogo usa para assinar o save, big-endian */
  int has_sign;
} PknTables;
/* 0 ok; -1 com err preenchido */
int pkn_tables_load(PknRom *r, PknTables *t, char *err, size_t errn);
void pkn_tables_free(PknTables *t);
const uint8_t *pkn_personal(const PknTables *t, int species, int form); /* NULL se a espécie não existe neste jogo */
