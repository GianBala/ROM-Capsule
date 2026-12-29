#pragma once
/* Parte do frontend (janela SDL) que não depende do aparelho; o resto fica em main_single.c (Game Boy, GBC e GBA) e em systems/nds/src/main.c. */
#include <SDL.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "machine.h"
#include "settings.h"

extern const Buttons ACT_MASK[ACT_COUNT]; /* máscara do aparelho de cada ação (0 para o turbo) */
Buttons button_by_name(const char *name);  /* --press: "a", "start"... -> máscara; 0 se o aparelho não tem o botão */
int key_action(const Settings *s, SDL_Scancode k); /* ação do teclado para uma tecla, ou -1 */

/* Controles (SDL_GameController). Teclado e controles somam o estado. */
enum { MAX_PADS = 4 };
void pad_add(int device_index);
void pad_remove(SDL_JoystickID id);
int pad_count(void);
SDL_GameController *pad_at(int i); /* o controle aberto no lugar i (0 a MAX_PADS-1), ou NULL */
void pads_close(void);
Buttons pad_poll(const Settings *s, bool *turbo); /* botões apertados em qualquer controle; *turbo = entrada do turbo */
/* O botão ou gatilho que este evento acabou de apertar (como em Settings.pad), ou PAD_NONE. O gatilho é um eixo e manda um evento por posição: só a passagem
 * pela zona morta conta. Guarda o estado dos gatilhos, então todo evento de controle passa por aqui uma vez: pelo laço do jogo ou, com o menu aberto, por menu_event. */
int pad_press(const SDL_Event *e);
bool pad_opens_menu(const Settings *s, const SDL_Event *e); /* o evento apertou o botão do menu? (chama pad_press) */

bool turbo_update(bool toggle, bool down, bool *was_down, bool on);
double speed_factor(const Settings *s, bool turbo_on); /* 1 sem turbo, INFINITY = sem limite */
void speed_hud(double spd, char *out, size_t n, int lang);
/* O mesmo indicador, com a verdade: got = o que o motor alcança neste computador (pace_speed). Se for menos que o pedido: ">> 2.1x (pedido 4.0x)"; em "Máx": ">> Máx (38.2x)" (em inglês "requested" e "Max"). */
void speed_hud_real(double spd, double got, char *out, size_t n, int lang);
void apply_volume(int16_t *buf, int frames, int volume);
int make_beep(int16_t *out, int max_frames, int volume); /* bipe de 100 ms no volume escolhido; devolve os quadros estéreo escritos */

/* Inicia o SDL (vídeo, eventos e controles). O áudio entra à parte: sem som o jogo abre mudo, em vez de nem abrir. */
bool sdl_start(void);
/* --scale N: o número limitado a MAX_SCALE (0 se não for número ou for negativo); mais que isso estoura a conta do tamanho da janela. */
enum { MAX_SCALE = 32 };
int scale_arg(const char *s);

/* Perfil (--perfil N): cada perfil tem o seu save. */
extern int g_profile;
void profile_path(char *out, size_t n, const char *path, int profile);
/* --perfil N|auto: N de 1 a 4, ou "auto" (começa no 1 e segue para o próximo livre; *automatic = true). false se o texto não é nenhum dos dois. */
bool parse_profile_arg(const char *a, int *profile, bool *automatic);
const char *window_title(void);
void busy_message(int profile); /* o save já está aberto em outra janela */
/* A carga com este perfil foi recusada porque o save está aberto em outra janela. Devolve o perfil a tentar agora (só com automatic, e só até o 4), avisando no
 * terminal; ou 0 para desistir, depois de mostrar o aviso (numa caixa, a menos que headless). */
int profile_after_busy(int profile, bool automatic, bool headless);
void warn_message(char *warn);  /* mostra o aviso do motor (erro de gravação do save...) numa caixa de mensagem e o apaga; não faz nada se estiver vazio */
const char *default_config_path(char *buf, size_t n);

/* --speed N|max: roda o jogo sempre nessa velocidade (como um turbo que não desliga), só nesta sessão; serve para medir o turbo sem mexer no teclado. */
extern bool g_speed_cli_on;
extern double g_speed_cli;
bool parse_speed_arg(const char *a);

/* --janela padrao|ultimo|pequena|media|grande|maximizada|cheia: o tamanho em que a janela abre. O launcher passa a escolha, e ela fica nas configurações: vale também para quem abre pelo atalho. */
extern int g_window_cli; /* WindowMode; -1 = não veio */
bool parse_window_arg(const char *a);
void window_choice(Settings *cfg, const char *path); /* aplica --janela às configurações já lidas de path e, se mudou, grava */
/* Põe a janela (criada oculta) no tamanho de cfg->window, no centro da área útil, e a mostra. lw x lh é a imagem do aparelho em 1x e mw x mh, a janela mínima. */
void window_open(SDL_Window *win, const Settings *cfg, int lw, int lh, int mw, int mh);
/* A disposição das telas mudou: o tamanho da fração escolhida na proporção nova. false = cfg->window não é uma fração (o chamador decide o tamanho). */
bool window_refit(SDL_Window *win, const Settings *cfg, int lw, int lh, int mw, int mh);
/* O tamanho da janela enquanto o jogo roda: window_track a cada volta do laço, e window_remember, ao fechar, o grava nas configurações (só ele: o resto do arquivo pode ter mudado em outra
 * janela do mesmo jogo). Um tamanho só conta depois de parado por um instante: ao maximizar, o sistema pode avisar o tamanho novo antes do estado novo. */
typedef struct { int w, h, state, cand_w, cand_h, cand_state; Uint32 since; } WindowTrack;
void window_track(WindowTrack *t, SDL_Window *win, Uint32 now);
void window_remember(const WindowTrack *t, const Settings *cfg, const char *path);

/* --grupo I/N: esta é a janela I (de 1 a N; *i recebe de 0 a N-1) de um grupo de N janelas (2 a 4) lado a lado. false, já com a mensagem, se o texto não vale. */
bool parse_group_arg(const char *a, int *i, int *n);
/* Põe a janela (criada oculta) no lugar dela no grupo. Nos aparelhos de uma tela, com o tamanho escolhido em cfg->window, se couber (def_w x def_h: o padrão; o resto como em window_open). */
#if HAS_SCREENS
void group_place(SDL_Window *win, const Settings *cfg, int i, int n);
#else
void group_place(SDL_Window *win, const Settings *cfg, int i, int n, int lw, int lh, int mw, int mh, int def_w, int def_h);
#endif


/* --clock AAAA-MM-DDTHH:MM: relógio do console só nesta sessão. */
extern bool g_clock_cli;
extern int64_t g_clock_cli_target;
bool parse_clock_arg(const char *a, int64_t *naive);
