#pragma once
/* Formato do que se acrescenta ao fim do executável de um jogo para embutir a ROM (o equivalente do AppImage). Compartilhado pelo launcher (que monta),
 * pelo winpack.c / linuxpack.c (que leem) e pelos testes. A referência byte a byte do v1 é o bloco Python de common/scripts/windows.sh.
 *
 *   v1: [executável][ROM][ "PKNPACK1" | u64 rom_size | ext[8] | id[16] ]                                              40 bytes
 *   v2: [executável][ROM][conf][ "PKNPACK2" | u64 rom_size | ext[8] | id[16] | u32 conf_len | u32 flags ]            48 bytes
 *
 * Tudo em little-endian. `ext` é a extensão da ROM sem o ponto (NUL no fim); `id` são os 15 primeiros dígitos hexadecimais do SHA-256 da ROM (no 3DS, do cabeçalho de
 * 16 KiB seguido do tamanho em u64) mais um NUL: se a ROM muda, o id muda (o launcher o usa para saber se a build está desatualizada). `conf` são linhas UTF-8 "chave=valor\n" (chaves
 * desconhecidas são ignoradas); por ora existe `data_dir=<pasta absoluta ou ".">`. A ROM começa em (fim - tamanho do trailer - conf_len - rom_size). */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define PKN_MAGIC_V1 "PKNPACK1"
#define PKN_MAGIC_V2 "PKNPACK2"
#define PKN_TRAILER_V1_SIZE 40
#define PKN_TRAILER_V2_SIZE 48
#define PKN_CONF_MAX 4096 /* maior conf aceita na leitura */

/* flags do v2 */
#define PKN_FLAG_NO_SIDE_LNK 0x1u            /* não criar "<Nome>.lnk" ao lado do .exe (quem cuida dos atalhos é o launcher) */
#define PKN_FLAG_NO_DESKTOP_INTEGRATION 0x2u /* não mexer nos atalhos nem nos ícones do desktop */
#define PKN_FLAG_SUBFOLDERS 0x4u             /* com data_dir: os saves ficam em <pasta>/saves (o settings.cfg na própria pasta; a ROM não se extrai, ela é lida de dentro do executável); sem a flag, tudo direto na pasta */

/* O que se lê do fim de um executável com ROM embutida. */
typedef struct {
  int version;                 /* 1 ou 2 */
  uint64_t rom_size, rom_offset, file_size;
  char ext[8];
  char id[16];
  uint32_t flags;              /* v2 */
  char data_dir[PKN_CONF_MAX]; /* v2: valor de data_dir na conf; vazio se não houver (caminho padrão do sistema) */
} PknPackInfo;

enum { PKN_TRAILER_OK = 0, PKN_TRAILER_NONE = 1, PKN_TRAILER_BAD = -1 };

/* Lê o trailer de `f` (arquivo aberto em "rb", com `file_size` bytes). PKN_TRAILER_OK, PKN_TRAILER_NONE (o arquivo não tem ROM embutida: motor puro) ou
 * PKN_TRAILER_BAD (trailer com os selos certos mas números impossíveis; `err` recebe a mensagem). Implementado em packfmt.c; só usa a libc. */
int pkn_trailer_read(FILE *f, uint64_t file_size, PknPackInfo *info, char *err, size_t errn);
