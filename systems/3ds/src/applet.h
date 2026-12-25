#pragma once
/* Os miniaplicativos do sistema que o jogo abre por cima dele (o aviso de erro, o teclado...): vêm do firmware do console, então aqui eles são refeitos em alto nível. */
#include <stdbool.h>
#include <stdint.h>

enum { APPLET_PARAM = 0x1000 };
typedef struct {
  uint32_t id;                   /* o miniaplicativo registrado (APPID_*; 0 = nenhum) */
  bool showing;                  /* o aviso está na tela, esperando o jogador */
  bool hold;                     /* os botões ainda são dele até o jogador soltar tudo */
  uint32_t prev;                 /* o que estava apertado no quadro anterior */
  uint32_t len;                  /* o parâmetro que o jogo entregou, devolvido com a resposta */
  uint8_t param[APPLET_PARAM];
  char text[1024];               /* o texto do aviso, em UTF-8 */
} Applet;

struct N3DS;
struct Cpu;
bool applet_request(struct N3DS *n, uint32_t *cmd);  /* os comandos do APT que tratam deles; false = não é um deles */
void applet_tick(struct N3DS *n);                    /* uma vez por quadro: o jogador fecha o aviso com A, B, START ou um toque */
bool applet_owns_input(const struct N3DS *n);        /* o jogo não vê os botões enquanto o aviso está na tela */
const char *n3ds_applet_text(const struct N3DS *n);  /* o texto do aviso na tela, ou NULL */
