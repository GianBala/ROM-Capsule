#pragma once
/* Identificação de ROM pelo CONTEÚDO (nome e extensão do arquivo não contam): sistema, código do jogo no cabeçalho, checksums, tamanho e SHA-1.
 * Sem SDL, sem C++, testável com cabeçalhos sintéticos. Os resultados e as mensagens seguem a seção D do launcher/PLANO.md. */
#include <stddef.h>
#include <stdint.h>

#include "catalog.h"
#include "pack.h"

typedef enum { PKN_FAM_NONE = 0, PKN_FAM_GB, PKN_FAM_GBA, PKN_FAM_NDS, PKN_FAM_3DS } PknFamily;

typedef enum {
  PKN_ROM_VERIFIED,   /* o jogo certo e o SHA-1 é de uma cópia verificada */
  PKN_ROM_RECOGNIZED, /* o jogo certo, mas outra região ou revisão (SHA-1 desconhecido): aceita com aviso */
  PKN_ROM_OTHER_GAME, /* a ROM é de outro jogo do catálogo: bloqueia */
  PKN_ROM_UNKNOWN,    /* cabeçalho válido, mas o código não está no catálogo (ou nem é ROM): bloqueia */
  PKN_ROM_DAMAGED,    /* checksum errado, tamanho que não bate, truncada: bloqueia */
  PKN_ROM_ARCHIVE,    /* .zip, .7z ou .rar: bloqueia */
  PKN_ROM_ENCRYPTED,  /* imagem de 3DS criptografada: bloqueia (o motor não tem chaves) */
  PKN_ROM_UNREADABLE  /* não foi possível ler o arquivo */
} PknRomVerdict;

typedef struct {
  PknRomVerdict verdict;
  PknFamily family;
  int game;                /* índice em `games` do jogo que a ROM é (VERIFIED, RECOGNIZED, OTHER_GAME); -1 nos demais */
  char code[24];           /* o código lido do cabeçalho, imprimível ("BPRE", "POKEMON RED") */
  uint8_t raw[16];         /* os bytes do código, sem tratamento (o título do Crystal tem um NUL no meio) */
  int raw_len;
  uint64_t size;           /* tamanho do arquivo */
  uint64_t expected_size;  /* DAMAGED por tamanho: o que o cabeçalho diz (0 se não se aplica) */
  char sha1[41];           /* só calculado quando a ROM passa pelo cabeçalho e o código está no catálogo */
  char detail[256];        /* a frase pronta para mostrar ao usuário, em português */
} PknRomId;

/* Quantos bytes do começo do arquivo bastam: a primeira partição de uma imagem de 3DS começa em 0x4000, e o código do jogo está no cabeçalho dela. */
#define PKN_ROM_HDR_N 0x4200

/* Só o cabeçalho (os primeiros PKN_ROM_HDR_N bytes bastam; `size` é o tamanho do arquivo inteiro). Preenche family, code, raw, size e, se a ROM está
 * danificada ou é um arquivo compactado, verdict e detail. Devolve 1 quando o cabeçalho é aceitável e falta casar com o catálogo, 0 se já há veredito. */
int pkn_rom_header(const uint8_t *hdr, size_t n, uint64_t size, PknRomId *out);

/* Índice do jogo de `games` cujo rom_code é prefixo de `raw` na família dada, ou -1. */
int pkn_rom_match(const PknGame *games, int ngames, PknFamily fam, const uint8_t *raw, int raw_len);

/* Identifica a ROM em `path`. `selected` é o índice do jogo escolhido na tela (-1 = qualquer). Devolve PKN_OK (veredito em out, inclusive UNREADABLE)
 * ou PKN_CANCELED (a leitura do SHA-1 foi cancelada pelo progress). */
int pkn_identify_rom(const PknGame *games, int ngames, int selected, const char *path, PknRomId *out, PknProgress progress, void *user);

/* A frase do veredito de uma ROM aceita (VERIFIED ou RECOGNIZED) no idioma de agora: serve para refazer o texto sem reler a ROM (ao reabrir o launcher e ao trocar de idioma). */
void pkn_rom_detail(const PknGame *games, int game, PknRomVerdict verdict, const char *code, char *out, size_t n);
const char *pkn_verdict_name(PknRomVerdict v); /* "VERIFIED", ... (para logs e testes) */
