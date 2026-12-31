#pragma once
/* Ritmo do jogo no frontend: o som é o relógio (a fila de sound.h), a apresentação do quadro segue o monitor no turbo e o som no turbo tem três modos.
 * Comum a todos os motores; o laço de cada um chama pace_present_due depois de rodar o quadro, pace_present_wait logo antes de apresentar e pace_audio no fim. */
#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>

#include "resample.h"
#include "settings.h"
#include "view.h"

typedef struct {
  SDL_AudioDeviceID dev;  /* 0 = sem som: o relógio do jogo é o do sistema */
  Resampler rs;
  Stretcher st;
  double frame_s;         /* duração de um quadro do jogo a 1x, em segundos */
  int rate;               /* taxa do som, em quadros estéreo por segundo */
  int unit;               /* quadros de som por quadro de vídeo a 1x: define quanto som fica na fila (cerca de 3 quadros, ~50 ms) */
  /* as atualizações do monitor: a de número k vai de grid + k * per a grid + (k + 1) * per, no relógio de SDL_GetPerformanceCounter */
  double present_hz, grid, per;
  double shown;           /* o número da última que recebeu (ou vai receber) um quadro */
  Uint64 looked;          /* quando o monitor foi consultado (pace_follow) */
  bool leads;             /* com a imagem sincronizada (view_vsync), cada uma entregue começa uma atualização (G-Sync, FreeSync), ou espera a seguinte se o monitor tem ritmo fixo: não há em que atualização cair, só a distância da anterior.
                           * Com mais quadros do que o monitor mostra, vale o ritmo máximo dele: contando da última imagem, um jogo a 239 quadros por segundo mostraria 120 em 144 Hz */
  double lead;            /* pace_present_even: da hora em que o quadro começa até a em que ele é apresentado */
  Uint64 due;             /* a hora em que o quadro que está rodando devia começar (0 = sem hora marcada) */
  Uint64 later;           /* pace_present_later: a hora de apresentar a imagem que já está pronta (0 = nenhuma) */
  Uint64 held;            /* o que este quadro já esperou pelo monitor: não é trabalho do motor */
  double prev_spd;
  bool audible;           /* há som tocando (false no turbo mudo e em "máx") */
  bool sched_on, drawn, next_draw; /* pace_draw_next decide com um quadro de antecedência quais quadros são desenhados; quem não foi desenhado não é apresentado */
  int prev_mode;
  double fill;            /* a fila de som pretendida, em quadros de jogo */
  double cushion;         /* o que se soma a ela a 1x: cresce a cada falta de som e diminui com o tempo sem faltar */
  double phase;           /* quanto a hora dos quadros anda deslocada, em quadros (positivo = mais tarde): dois jogos em rede acertam o ritmo assim (DS); sai da reserva de som, sem mudar a velocidade */
  bool beat;              /* o próximo quadro tem hora marcada (next) */
  double level;           /* fora de 1x: quanto a fila de som está acima da pretendida, em quadros, suavizado (o esticamento entrega o som em blocos) */
  int16_t hist[2 * STRETCH_H]; /* o último som entregue a 1x, para o turbo continuar a onda (hist_n: quantos quadros valem) */
  int hist_n;
  Uint64 freq, next;
  int win_w, win_h;       /* o último tamanho da janela (pace_window) e quando ele mudou (0 = nunca) */
  Uint64 resized;
  bool skipped;           /* o último quadro deixou de ser apresentado por causa disso */
  /* o que o motor rende de verdade: tempo de trabalho por quadro (motor, desenho, teclas; sem a espera do som), com esquecimento de uns 0,5 s */
  Uint64 t_after;         /* instante em que o último pace_audio terminou (0 = sem medida, como depois do menu) */
  double acc_work, acc_n; /* soma do trabalho em segundos e quantidade de quadros */
  double fast_work, fast_n; /* a mesma medida com um quarto da memória: numa cena que fica pesada de repente o som não pode esperar a média descer */
  double cost[2];         /* e o de um quadro que não é desenhado e o de um que é, em segundos (0 = sem medida): no DS o segundo custa de 2 a 6 vezes o primeiro */
  /* estatísticas, impressas no fim da sessão */
  unsigned long presented, frames, underruns, q_n;
  double q_sum, beat_sq;  /* e o quadrado do quanto cada quadro a 1x saiu da hora, em ms */
  unsigned long beat_n;
  Uint64 beat_last;
  unsigned long gaps;     /* as faltas de som já contadas */
  Uint32 q_max;
} Pace;

void pace_init(Pace *p, SDL_AudioDeviceID dev, double frame_s, int rate, double present_hz);
void pace_timer(void);  /* esperas de 1 ms de verdade no Windows, mesmo com a janela coberta ou sem janela (pace_thread já chama) */
void pace_thread(void); /* a thread que chama passa à frente dos outros programas (a do jogo e as que desenham para ele): com o computador ocupado, um quadro que espera a vez é som que falta */
void pace_timer(void);  /* esperas de 1 ms de verdade no Windows, mesmo com a janela coberta ou sem janela (pace_thread já chama) */
/* Recomeça o ritmo (depois do menu ou de um reinício do jogo): zera os reamostradores e o relógio, e limpa a fila de som. */
void pace_reset(Pace *p);
/* O tamanho da área de desenho, a cada volta do laço: enquanto ele muda (a borda sendo puxada), pace_present_due protege o som. */
void pace_window(Pace *p, int w, int h);
/* A janela está mudando de tamanho e o som está quase acabando? Cada tamanho novo custa 1 a 2 ms, além da superfície: o meio do quadro fica para o motor. */
bool pace_resize_short(const Pace *p);
/* As atualizações do monitor, de quanto em quanto tempo e a partir de quando. pace_follow as lê do monitor em que a janela está, duas vezes por segundo: ela pode ir para outro, e a taxa pode mudar.
 * pace_monitor é uma consulta: também liga a sincronia da imagem (view_vsync), se a janela está em foco (front) e o monitor dá conta de todos os quadros do jogo: num mais lento, ela atrasaria o jogo. */
void pace_monitor(Pace *p, SDL_Window *win, bool front);
void pace_refresh(Pace *p, Refresh r);
void pace_follow(Pace *p, SDL_Window *win);
/* O quadro que acabou de rodar deve ser apresentado? Em 1x sempre (o ritmo é o do som), menos enquanto a janela muda de tamanho
 * com o som quase acabando: aí um quadro fica sem aparecer, e nunca dois seguidos. Fora de 1x,
 * quando o monitor ainda não tem quadro para a atualização em curso: com o jogo a mais quadros por segundo que o monitor, um por atualização; com menos, todos. */
bool pace_present_due(Pace *p, double spd);
/* Antes de rodar o quadro: ele será desenhado (e apresentado)? Se não, o motor pode pular a composição da imagem (m_set_draw) e pace_present_due devolve false.
 * Sempre que o jogo faz menos quadros por segundo que o monitor (e a 1x); com mais, o primeiro que acaba (agora mais o que o motor costuma gastar) em cada atualização.
 * A decisão de cada quadro é tomada no anterior, e *depois (se não for NULL) devolve a do quadro seguinte: o DS renderiza o 3D de um quadro no VBlank do anterior, no
 * mesmo instante de sempre, e precisa saber se vai ser visto. O que foi decidido vale, mesmo que o tempo tenha andado diferente do previsto. */
bool pace_draw_next(Pace *p, double spd, bool *depois);
/* Logo antes de SDL_RenderPresent: espera a atualização do monitor em que o quadro deve entrar, se a anterior já tem um. Sem isso, dois quadros que caem na mesma atualização deixam a seguinte
 * sem nenhum, e o movimento engasga. A espera é de uma atualização no máximo, e quase sempre nenhuma. */
void pace_present_wait(Pace *p, double spd);
/* Antes de pace_present_wait, com o quadro extra ligado: a 1x, apresenta todos os quadros à mesma distância da hora em que começaram. Um quadro com cena nova demora mais que o seguinte, e num
 * monitor que acompanha o jogo (G-Sync, FreeSync) essa diferença aparece: 14 ms para um e 20 ms para o outro, quando cada imagem tem um pedaço igual do movimento.
 * late: quanto depois disso esta imagem sai, em quadros: o passo da câmera que o jogo dá em menos imagens do que quadros é espalhado por todos eles (halfstep.h). */
void pace_present_even(Pace *p, double spd, double late);
/* O mesmo para um motor em que a cena nova pode passar de um quadro inteiro (no 3DS, 24 ms de 16,7, e o quadro seguinte 1 ms): esperar parado atrasaria o começo do quadro seguinte, o atraso
 * viraria dívida e o jogo andaria devagar. true = ainda não é hora, e o quadro seguinte já pode rodar: quem chama deixa a imagem pronta e a apresenta quando pace_later_due disser, consultada
 * no meio do quadro, ou antes de desenhar a próxima. false = pode apresentar (a espera curta já foi feita). */
bool pace_present_later(Pace *p, double spd);
bool pace_later_due(Pace *p);
/* A próxima imagem vai ser desenhada: há uma esperando? Então ela sai agora. O quadro que ficou pronto em 1 ms espera a hora dela, até a do quadro seguinte. */
bool pace_later_last(Pace *p);
/* Depois de rodar o quadro: entrega o som (buf, n quadros estéreo, no tempo do jogo) à fila no modo escolhido e espera o tempo do quadro.
 * A 1x a hora de cada quadro vem do relógio do sistema, corrigida aos poucos pela fila de som: a placa consome o som em blocos, e esperar a fila descer fazia os quadros saírem em intervalos de
 * 11 e 23 ms em vez de 16,7. Fora de 1x é igual, com o tempo do quadro dividido pela velocidade.
 * spd: velocidade (1 = normal, INFINITY = "máx", sem limite e sem som). */
void pace_audio(Pace *p, const Settings *cfg, double spd, const int16_t *buf, int n);
/* Quantos ms o quadro que está rodando ainda tem até a hora dele (0 = já passou): o que dá para esperar por outra coisa, como a imagem da placa de vídeo, sem atrasar o jogo. A 1x um quadro que
 * demorou tira o tempo dos seguintes, até o atraso ser recuperado. */
double pace_left(const Pace *p, double spd);
/* Velocidade que o motor consegue neste computador, em múltiplos do normal (quadros do jogo por quadro de tempo real se não houvesse espera nenhuma).
 * INFINITY enquanto não há medida. Se for menor que a pedida, o turbo não chega lá: pace_audio entrega o som na velocidade alcançada (sem faltar som)
 * e o indicador mostra o valor real. */
double pace_speed(const Pace *p);
/* Resumo da sessão para o stderr: quadros apresentados por segundo, vezes em que a fila de som secou e o tamanho médio e máximo da fila. */
void pace_stats(const Pace *p, double seconds, char *out, size_t n);
