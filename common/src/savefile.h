#pragma once
/* Arquivos de save dos quatro motores: o que não depende do aparelho (tamanho do arquivo e cópia de segurança). */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* Tamanho de um arquivo aberto para leitura; -1 se não der para saber. */
static inline long savefile_size(FILE *f) {
  if (fseek(f, 0, SEEK_END) != 0) return -1;
  long n = ftell(f);
  return fseek(f, 0, SEEK_SET) == 0 ? n : -1;
}

/* Um save de tamanho que o motor não usa vai ser regravado com o tamanho certo; antes disso o conteúdo original é copiado para <save>.orig (ou .orig1, .orig2...,
 * sem nunca sobrescrever uma cópia anterior). Devolve true e o nome da cópia em out; false se nem a cópia foi possível. */
static inline bool savefile_keep_copy(const char *path, char *out, size_t outn) {
  int i = 0;
  for (; i < 100; i++) {
    if (i) snprintf(out, outn, "%s.orig%d", path, i);
    else snprintf(out, outn, "%s.orig", path);
    if (access(out, F_OK) != 0) break;
  }
  if (i == 100) return false;
  FILE *in = fopen(path, "rb"), *to = in ? fopen(out, "wb") : NULL;
  bool ok = in && to;
  char buf[4096];
  size_t n;
  while (ok && (n = fread(buf, 1, sizeof buf, in)) > 0) ok = fwrite(buf, 1, n, to) == n;
  ok = ok && !ferror(in);
  if (in) fclose(in);
  if (to) { ok = fflush(to) == 0 && fsync(fileno(to)) == 0 && ok; ok = fclose(to) == 0 && ok; }
  if (!ok) remove(out);
  return ok;
}
