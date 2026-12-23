#pragma once
/* Os eventos da janela, sem parar o jogo enquanto o usuário mexe nela.
 *
 * No Windows, segurar a barra de título (ou a borda, ou os botões da janela, ou abrir o menu do sistema) faz o DefWindowProc rodar um laço de mensagens próprio, dentro do
 * SDL_PollEvent, que só devolve quando o botão é solto: o jogo, que roda na mesma thread, congelava até lá. Aqui o SDL_PumpEvents roda numa fiber (uma segunda pilha da mesma
 * thread). Se ele fica preso num desses laços, a vez volta ao laço do jogo no meio dele, assim que a janela se move ou depois de 1 a 2 ms, e a próxima leitura de eventos o continua
 * de onde parou.
 *
 * Só com a leitura de eventos, uma vez por quadro, a janela andava a 40 ou 60 posições por segundo, aos saltos num monitor de 144 Hz: por isso as esperas do laço (pump_wait) e o meio
 * dos quadros demorados (pump_tick) também dão a vez à janela. Ali ela pode mudar de tamanho: quem desenha depois lê o tamanho de novo.
 *
 * O laço do jogo não muda (só troca SDL_PollEvent por pump_poll) e nunca é chamado de dentro de uma mensagem, então um quadro não começa dentro de outro. Fora do Windows, ou
 * antes de pump_init, pump_poll é o SDL_PollEvent. Só a thread da janela pode chamar estas funções, e, entre pump_init e pump_end, ninguém mais chama SDL_PollEvent nem
 * SDL_PumpEvents. */
#include <SDL.h>
#include <stdbool.h>

#ifdef _WIN32
bool pump_init(SDL_Window *win);  /* depois de criar a janela e o renderizador; false = não deu, e tudo segue como sem ele (o jogo para durante o arrasto) */
int pump_poll(SDL_Event *e);      /* como SDL_PollEvent */
void pump_wait(Uint32 ms);        /* como SDL_Delay, mas a janela presa acompanha o mouse durante a espera; os eventos ficam na fila para o próximo pump_poll */
void pump_tick(void);             /* sem esperar: se a janela está presa e o mouse se moveu, deixa-a acompanhar. Para o meio de um quadro demorado */
bool pump_held(void);             /* o Windows está num laço próprio agora (a janela está sendo arrastada, por exemplo)? */
void pump_release(void);          /* encerra esse laço (solta a janela), para abrir uma caixa de mensagem ou mudar para tela cheia; sem laço, não faz nada */
void pump_end(void);              /* antes de destruir a janela */
#else
static inline bool pump_init(SDL_Window *win) { (void)win; return true; }
static inline int pump_poll(SDL_Event *e) { return SDL_PollEvent(e); }
static inline void pump_wait(Uint32 ms) { SDL_Delay(ms); }
static inline void pump_tick(void) {}
static inline bool pump_held(void) { return false; }
static inline void pump_release(void) {}
static inline void pump_end(void) {}
#endif
