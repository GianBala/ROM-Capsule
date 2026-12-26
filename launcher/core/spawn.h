#pragma once
/* Abre o jogo como um processo à parte: fechar o launcher não fecha o jogo. Sem SDL. Windows: CreateProcessW; Linux: fork + setsid + execv (o erro do exec volta por um cano). */
#include <stddef.h>

typedef struct PknProc PknProc;

/* `args` são os argumentos DEPOIS do nome do programa, terminados em NULL (podem ter espaços e acentos). NULL em caso de erro, com a mensagem em err. */
PknProc *pkn_spawn(const char *exe, const char *const *args, const char *workdir, char *err, size_t errn);

/* Espera até timeout_ms. 1 = o processo já saiu (exit_code recebe o código), 0 = continua rodando. */
int pkn_proc_wait(PknProc *p, unsigned timeout_ms, int *exit_code);
void pkn_proc_kill(PknProc *p);
long pkn_proc_pid(const PknProc *p);

/* As janelas dos n processos já apareceram? 0 = falta alguma; 1 = todas apareceram e, se quem está em uso é este programa ou um deles, elas passam para a frente das dos outros
 * programas, a de p[0] por cima (se a pessoa já foi para outro programa, ficam onde estão); -1 = este sistema não deixa saber (Linux). */
int pkn_procs_front(PknProc *const *p, int n);

/* Larga o processo (ele continua rodando; no Linux, se ainda estiver vivo, passa para a lista que pkn_reap recolhe) e libera o objeto. */
void pkn_proc_close(PknProc *p);

/* Linux: recolhe os filhos largados que já terminaram (sem isso viram zumbis até o launcher fechar). A interface chama a cada quadro. No Windows não faz nada. */
void pkn_reap(void);
