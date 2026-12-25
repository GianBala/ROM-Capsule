#pragma once
/* O que os serviços usam para responder ao jogo (services.c, uds.c...). O comando está em cmd[0..63] e os buffers estáticos do jogo em cmd[64] (descritor), cmd[65] (endereço)... */
#include <stdlib.h>
#include "n3ds.h"

/* O motor guarda ponteiros para objetos que também estão na tabela de handles do jogo (eventos de interrupção, de notificação, do semáforo...). Cada ponteiro tem a sua referência: fechar o handle,
 * ou o jogo pedir o mesmo evento de novo, não pode liberar o objeto que o motor ainda vai sinalizar (o ASan achou o uso depois de liberar num fuzz do IPC). n3ds_free solta todas. */
static inline void kobj_keep(KObj **slot, KObj *o) {
  KObj *old = *slot;
  if (o) o->refs++;
  *slot = o;
  if (old && --old->refs == 0) free(old);
}

/* resposta padrão: só o código de resultado */
static inline void reply(uint32_t *cmd, uint32_t id, int normal, int translate, uint32_t res) {
  cmd[0] = (id << 16) | ((uint32_t)normal << 6) | (uint32_t)translate;
  cmd[1] = res;
}

/* entrega um handle copiado (descritor 0, depois o handle) em cmd[at], cmd[at + 1] */
static inline void put_handle(N3DS *n, uint32_t *cmd, int at, KObj *o) {
  cmd[at] = 0;
  cmd[at + 1] = kobj_handle(n, o);
  o->refs--; /* a tabela de handles é a dona */
}

static inline KObj *new_event(N3DS *n, int reset) {
  KObj *e = kobj_new(n, KT_EVENT);
  if (e) e->reset = (uint8_t)reset;
  return e;
}

void svc_miss(N3DS *n, const char *name, uint32_t cmd);
