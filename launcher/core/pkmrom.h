#pragma once
/* O que a transferência de Pokémon lê da ROM do usuário, sempre na hora: dados das espécies, PP dos golpes, nomes, tabela de formas da Pokédex e a chave que assina os saves da
 * geração 7. Nada disso está no repositório nem no instalador. Abre tanto a ROM solta quanto o executável montado pelo launcher (a ROM embutida, achada pelo trailer).
 * Toda leitura confere os limites: uma ROM estragada dá erro, nunca lê fora do buffer (launcher/tests/pkm_test.c). */
#include <stddef.h>
#include <stdint.h>

typedef enum { PKN_G_NONE = 0, PKN_G_RS, PKN_G_E, PKN_G_FRLG, PKN_G_DP, PKN_G_PT, PKN_G_HGSS, PKN_G_BW, PKN_G_B2W2, PKN_G_XY, PKN_G_ORAS, PKN_G_SM, PKN_G_USUM,
               PKN_G_RB, PKN_G_Y, PKN_G_GS, PKN_G_C } PknGroup; /* os de Game Boy vêm no fim: o número não segue a geração */
int pkn_group_gen(PknGroup g); /* 1 a 7 (0 = nenhum) */
PknGroup pkn_group_of_game(const char *game_id); /* "pokemon-black" -> PKN_G_BW; PKN_G_NONE para os jogos que a transferência ainda não conhece */

typedef struct { uint8_t *d; size_t n; } PknBuf;
void pkn_buf_free(PknBuf *b);

typedef struct { uint8_t *d; size_t n; int count; uint32_t (*at)[2]; } PknPack; /* um NARC (DS) ou GARC (3DS) aberto: at[i] = início e tamanho do arquivo i dentro de d */
void pkn_pack_free(PknPack *p);

typedef struct PknRom PknRom;
PknRom *pkn_rom_open(const char *path, char *err, size_t errn); /* NULL se não abre ou não é de um dos jogos de Game Boy, GBA, DS e 3DS */
void pkn_rom_close(PknRom *r);
PknGroup pkn_rom_group(const PknRom *r);
const char *pkn_rom_code_str(const PknRom *r);                   /* o código do cabeçalho ("IRBO", "CTR-P-EKJA") */
int pkn_rom_file(PknRom *r, const char *path, PknBuf *out);      /* um arquivo do sistema de arquivos da ROM ("a/0/0/7"); 0 ok, -1 erro */
int pkn_rom_pack(PknRom *r, const char *path, PknPack *out);     /* o mesmo, já aberto como pacote */
typedef struct { char *path; uint64_t size, (*at)[2]; int count; } PknIndex; /* os pacotes grandes demais para a memória: at[i] = início e tamanho do arquivo i no próprio arquivo da ROM */
int pkn_rom_index(PknRom *r, const char *path, PknIndex *out);
int pkn_rom_index_at(PknRom *r, const uint32_t (*at)[2], int count, PknIndex *out); /* o mesmo, com uma lista de endereços da ROM (GBA) */
int pkn_index_read(const PknIndex *x, int i, PknBuf *out);       /* abre a ROM, lê o arquivo i e fecha: assim ela não fica presa enquanto o launcher está aberto. Pode ser chamada de várias threads */
void pkn_index_free(PknIndex *x);
int pkn_rom_code(PknRom *r, PknBuf *out);                        /* o código principal, descomprimido; no Game Boy e no GBA, a ROM inteira */
int pkn_rom_overlay(PknRom *r, int i, PknBuf *out);              /* DS: a parte i do código carregada à parte, descomprimida; -1 se não existe */

int pkn_lz11(const uint8_t *d, size_t n, PknBuf *out);           /* 0 ok, -1 dados inválidos */
int pkn_blz(const uint8_t *d, size_t n, PknBuf *out);            /* compressão "de trás para a frente" do código do DS e do 3DS */

/* Os tipos, com os números das gerações 6 e 7. As de antes têm outros, e pkn_type_of os traduz. */
enum { PKN_TYPE_NORMAL = 0, PKN_TYPE_FIGHTING, PKN_TYPE_FLYING, PKN_TYPE_POISON, PKN_TYPE_GROUND, PKN_TYPE_ROCK, PKN_TYPE_BUG, PKN_TYPE_GHOST, PKN_TYPE_STEEL, PKN_TYPE_FIRE, PKN_TYPE_WATER, PKN_TYPE_GRASS,
  PKN_TYPE_ELECTRIC, PKN_TYPE_PSYCHIC, PKN_TYPE_ICE, PKN_TYPE_DRAGON, PKN_TYPE_DARK, PKN_TYPE_FAIRY, PKN_TYPE_NONE /* o "???" do Curse até a geração 4 */, PKN_TYPES };
int pkn_type_of(int gen, int raw);

#define PKN_NAME_MAX 12
enum { PKN_POCKET_ITEMS = 0, PKN_POCKET_MEDICINE = 1, PKN_POCKET_TM = 2, PKN_POCKET_BERRIES = 3, PKN_POCKET_KEY = 4, PKN_POCKETS = 5 }; /* os números são os da ROM */
#define PKN_LANGS 9 /* índice = o idioma gravado no Pokémon: 1 japonês, 2 inglês, 3 francês, 4 italiano, 5 alemão, 7 espanhol, 8 coreano */
typedef struct {
  PknGroup group;
  uint8_t *personal; int nper, per_size;             /* dados por espécie e forma */
  uint8_t *pocket; int nitems;                       /* geração 2, DS e geração 6: o bolso da mochila de cada item (PKN_POCKET_*; na 2, 1 comum, 2 importante, 3 bola e 4 TM) */
  uint8_t *pp; int nmoves;                           /* PP de cada golpe (gerações 3 a 7) */
  uint8_t *move_type; int nmove_type;                /* o tipo de cada golpe (PKN_TYPE_*), em todas as gerações */
  uint16_t (*item_icon)[2];                          /* geração 4: o arquivo da imagem e o da paleta de cada item (nitems linhas) */
  uint16_t (*names[PKN_LANGS])[PKN_NAME_MAX + 1];    /* 3DS: nome da espécie por idioma, em UTF-16 terminado em 0 */
  int nspecies, max_species;                         /* linhas de `names`; a última espécie que o jogo conhece */
  uint16_t form_first[1024]; uint8_t form_count[1024]; /* 3DS: a posição de cada forma nas listas da Pokédex (count 0 = espécie sem formas) */
  uint8_t sign_pub[0x7E], sign_n[96], sign_d[96];    /* geração 7: a chave que o jogo usa para assinar o save, big-endian */
  int has_sign;
  int version;                        /* gerações 1 e 2: o número do jogo de origem na geração 7; 3: o que os próprios jogos gravam */
  int lang;                                          /* o idioma da ROM, com o número gravado nos Pokémon (gerações 1 a 4) */
  /* gerações 1 a 3 */
  uint16_t *national, internal[387];                 /* o número da Pokédex Nacional de cada número interno (nper linhas) e o contrário */
  uint8_t (*raw_name)[11];                           /* o nome de cada espécie como o jogo o escreve, por número interno */
  int deoxys_form;                                   /* no GBA a forma do Deoxys não está nele: é a do cartucho */
  /* geração 2 (o item que a Time Capsule põe no lugar de cada byte de captura) e 4 (o que o Pal Park usa) */
  uint16_t *item_from3; int nfrom3;                  /* o item de cada número da outra geração */
  uint16_t letters[247][2];                          /* cada letra do GBA nas letras do DS: em japonês e nos outros idiomas */
  uint16_t no_move[8], no_item[256]; int nno_item;   /* os golpes e os itens (números do GBA) que não passam */
  /* geração 5: o que o Poké Transfer usa */
  uint16_t *charset; int ncharset;                   /* cada letra da geração 4 em UTF-16; 0 = não tem */
} PknTables;
/* 0 ok; -1 com err preenchido */
int pkn_tables_load(PknRom *r, PknTables *t, char *err, size_t errn);
void pkn_tables_free(PknTables *t);
int pkn_lz10(const uint8_t *d, size_t n, uint8_t *out, size_t need); /* enche `out` até `need`; -1 se os dados acabam antes */
void pkn_types(const PknTables *t, int species, int form, int out[2]); /* os tipos da espécie; quem tem um só repete */
int pkn_load_move_types(PknTables *t, const uint8_t *rows, int n, int step, int at); /* a linha 0 em `rows`; o tipo no byte `at` de cada uma */
const uint8_t *pkn_personal(const PknTables *t, int species, int form); /* NULL se a espécie não existe neste jogo */
