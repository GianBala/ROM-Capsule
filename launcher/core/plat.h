#pragma once
/* Arquivos com caminhos em UTF-8 em todos os sistemas. No Windows o fopen comum usa a página de código ANSI e quebra com "Pokémon" no caminho; aqui o caminho
 * UTF-8 vira UTF-16 e vai para as funções "wide". Tamanhos de 64 bits (a ROM de 3DS passa de 2 GiB). */
#include <stdint.h>
#include <stdio.h>

FILE *pkn_fopen(const char *utf8_path, const char *mode);
int pkn_file_size(const char *utf8_path, uint64_t *size);   /* 0 ok, -1 erro */
int pkn_read_at(FILE *f, uint64_t off, void *out, size_t n);  /* lê n bytes a partir de off (64 bits também no Windows); 0 ok, -1 não há tudo isso ou erro */
int pkn_remove(const char *utf8_path);                      /* 0 ok, -1 erro */
int pkn_replace(const char *tmp_path, const char *dst_path); /* renomeia tmp por cima de dst (troca atômica quando o sistema permite); 0 ok, -1 erro */
int pkn_make_executable(const char *utf8_path);             /* Linux/macOS: chmod 755 (o fopen cria 644 e o jogo não abriria); Windows: não faz nada; 0 ok, -1 erro */
int pkn_file_mtime(const char *utf8_path, int64_t *unix_time); /* data da última gravação, em segundos desde 1970; 0 ok, -1 erro */
int pkn_write_file_sync(const char *path, const void *data, size_t n); /* grava em path.tmp, espera chegar ao disco e troca: depois de 0, nem uma queda de energia desfaz; -1 erro (path fica como estava) */
int pkn_copy_file(const char *src, const char *dst);          /* copia para dst.tmp e troca; não preserva a data; 0 ok, -1 erro */
int pkn_is_dir(const char *utf8_path);                         /* 1 se é uma pasta que existe */
int pkn_rmdir(const char *utf8_dir);                           /* apaga a pasta SÓ se estiver vazia (nunca o que há dentro); 0 ok, -1 não apagou (não estava vazia ou não existe) */
int pkn_mkdir_p(const char *utf8_dir);                      /* cria a pasta e as que faltam acima dela; 0 ok (já existia também), -1 erro */
