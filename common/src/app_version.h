#pragma once
/* A versão do ROM Capsule (o arquivo VERSION da raiz) e a identificação da compilação (git describe, ou o BUILD_ID dado ao make), que o Makefile passa por -D.
 * Sem elas (um compilador chamado à mão), "dev". Aparece no menu do jogo (a ajuda de "Voltar ao jogo") e na primeira linha do log da sessão (sessionlog.c). */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifndef RC_VERSION
#define RC_VERSION "dev"
#endif
#ifndef RC_BUILD
#define RC_BUILD ""
#endif

/* "ROM Capsule <versão>", com a compilação entre parênteses quando ela não é a própria etiqueta da versão ("v" + versão): uma build de desenvolvimento se distingue da release */
static inline const char *version_text_of(char *buf, size_t n, const char *ver, const char *build) {
  char tag[64];
  snprintf(tag, sizeof tag, "v%s", ver);
  if (!build || !*build || !strcmp(build, tag)) snprintf(buf, n, "ROM Capsule %s", ver);
  else snprintf(buf, n, "ROM Capsule %s (%s)", ver, build);
  return buf;
}

static inline const char *app_version(void) {
  static char b[112];
  return b[0] ? b : version_text_of(b, sizeof b, RC_VERSION, RC_BUILD);
}
