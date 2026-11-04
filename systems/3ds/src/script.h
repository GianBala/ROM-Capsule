#ifndef SCRIPT_H
#define SCRIPT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Roteiro de jogo para o --headless: uma lista de passos, cada um com a condição que o encerra (memória do jogo, um recorte da tela, tela parada) e o que apertar enquanto
 * espera. Mede até onde o jogo chega sem depender de número de quadro, que muda a cada ajuste de ritmo. O módulo não conhece o motor: lê memória e tela por uma fonte
 * (RotSource), então os testes usam uma fonte falsa. Formato do arquivo (uma diretiva por linha, "#" começa um comentário):
 *   passo NOME
 *   espera [nao] mem ENDERECO ==|!=|>=|<=|& VALOR [MASCARA]   (a memória do jogo; "&" quer todos os bits de VALOR ligados)
 *   espera [nao] tela REF.ppm X Y L A TOL                      (recorte da tela comparado com o do --shot REF.ppm; TOL = diferença média permitida por canal, 0 a 255)
 *   espera [nao] parada N | mudou | quadros N                   (tela igual por N quadros | tela diferente da do início do passo | N quadros no passo)
 *   aperta BOTAO [QUADROS]  |  toca X Y [QUADROS]               (no início do passo, 6 quadros por padrão)
 *   spam BOTAO PERIODO [QUADROS]                                (enquanto espera, aperta a cada PERIODO quadros)
 *   limite N                                                    (quadros até o passo falhar; 600 por padrão)
 *   captura ARQ.ppm                                             (grava a tela quando o passo termina)
 * O passo termina quando as ações pontuais acabaram e todas as condições valem. Cada passo roda sobre o quadro anterior: a condição olha o estado depois do último quadro. */

#define ROT_W 400
#define ROT_H 480 /* as duas telas empilhadas, como o --shot grava (a de baixo centralizada) */
#define ROT_MAX_STEPS 512
#define ROT_MAX_COND 8
#define ROT_DEFAULT_LIMIT 600
#define ROT_DEFAULT_HOLD 6

enum { ROT_RUNNING = 0, ROT_DONE = 1, ROT_FAILED = 2 };

typedef struct {
  uint32_t (*rd32)(void *u, uint32_t addr);
  void (*screen)(void *u, uint32_t *rgba);   /* ROT_W x ROT_H, um pixel por uint32: R no byte baixo, depois G e B (o formato do --shot) */
  void (*shot)(void *u, const char *path);   /* a captura de fim de passo */
  void *u;
} RotSource;

typedef struct { uint32_t keys; bool touch; int x, y; } RotInput;

typedef struct Script Script;

Script *script_parse(const char *text, const char *dir, uint32_t (*button)(const char *), char *err, size_t errn);
Script *script_load(const char *path, uint32_t (*button)(const char *), char *err, size_t errn);
int script_tick(Script *s, const RotSource *src, RotInput *in); /* chamar antes de cada quadro: ROT_RUNNING devolve a entrada do quadro */
int script_steps_done(const Script *s);
int script_steps_total(const Script *s);
int script_step_frames(const Script *s, int i);         /* quadros que o passo i levou, ou -1 se ele não terminou */
const char *script_fail_message(const Script *s); /* o porquê da falha (vazio se não falhou) */
void script_report(const Script *s, FILE *out);
void script_free(Script *s);

#endif
