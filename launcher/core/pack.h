#pragma once
/* Monta e lê o executável de um jogo com a ROM embutida (formato em common/src/packfmt.h). Sem SDL, sem C++, sem compilador na máquina do usuário:
 * "criar build" é copiar o motor, copiar a ROM (calculando o SHA-256) e gravar o trailer. */
#include <stddef.h>
#include <stdint.h>

#include "../../common/src/packfmt.h"

typedef int (*PknProgress)(void *user, uint64_t done, uint64_t total); /* devolve != 0 para cancelar */

typedef struct {
  const char *stub_path; /* o motor do jogo, sem ROM */
  const char *rom_path;
  const char *ext;       /* extensão canônica da ROM do catálogo, minúscula e sem ponto ("gb", "nds", "3ds"); não é a do arquivo que o usuário escolheu */
  const char *out_path;  /* o executável final; é gravado em "<out>.tmp" e renomeado por cima, então nunca fica um arquivo pela metade */
  int format;            /* 1 ou 2 */
  const char *data_dir;  /* v2: pasta dos dados ("." = a do próprio executável, modo portátil); NULL = o caminho padrão do sistema */
  uint32_t flags;        /* v2: PKN_FLAG_* */
  PknProgress progress;  /* opcional; chamado a cada 1 MiB */
  void *user;
} PknBuildOpts;

typedef struct {
  uint64_t rom_size;  /* o que foi embutido (no 3DS, a imagem cortada na última partição) */
  char ext[8];
  char id[16];        /* o mesmo id que vai no trailer */
  uint64_t exe_size;  /* tamanho do arquivo final */
} PknBuildResult;

enum { PKN_OK = 0, PKN_CANCELED = 1, PKN_ERR = -1 };

/* PKN_OK, PKN_CANCELED (nada fica no disco) ou PKN_ERR (err recebe a mensagem, em português). */
int pkn_build(const PknBuildOpts *o, PknBuildResult *r, char *err, size_t errn);

/* PknPackInfo e o leitor do trailer vivem em common/src/packfmt.[ch] (os motores dos jogos leem pelo mesmo código).
 * PKN_OK (info preenchido), 1 = o arquivo não tem ROM embutida (motor puro), PKN_ERR = erro de leitura ou trailer inconsistente. */
int pkn_read_trailer(const char *path, PknPackInfo *info, char *err, size_t errn);

/* SHA-1 e SHA-256 de um arquivo inteiro, em dígitos hexadecimais (40+1 e 64+1 bytes). */
int pkn_hash_file(const char *path, char sha1_hex[41], char sha256_hex[65], PknProgress progress, void *user, char *err, size_t errn);
