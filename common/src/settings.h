#pragma once
#include <SDL.h>

#include "clock.h"
#include "lang.h"
#include "machine.h"
#include <stdbool.h>
#include <stddef.h>

#ifndef HAS_SLOT2
#define HAS_SLOT2 0 /* só o DS liga: cartucho de GBA no slot 2 (Pal Park) e recepção do Poké Transfer; itens no menu e opções no arquivo de configurações */
#endif
#ifndef HAS_HIRES
#define HAS_HIRES 0 /* o DS e o 3DS ligam: os gráficos em 3D numa resolução maior que a do aparelho */
#endif
#ifndef HAS_EXTRA
#define HAS_EXTRA 0 /* o quadro extra: ligam os aparelhos cujos jogos entregam 30 imagens por segundo (GB, GBC, DS e 3DS); o GBA já entrega 60 */
#endif
#define SLOT2_PATH_MAX 400 /* tamanho dos caminhos guardados nas configurações (com o fim do texto) */

/* Ações remapeáveis: os botões do aparelho (BUTTONS, em machine.h) + o turbo. Esc (menu) e F11 (tela cheia) são fixos.
 * ACT_MENU (abrir e fechar o menu) só existe no controle: o teclado tem o Esc. */
#define ACT_ENUM(a, ...) ACT_##a,
enum { BUTTONS(ACT_ENUM) ACT_TURBO, ACT_COUNT, ACT_MENU = ACT_COUNT, PAD_ACT_COUNT };
#if HAS_SCREENS
enum { LAYOUT_VERTICAL, LAYOUT_HORIZONTAL, LAYOUT_LARGE, LAYOUT_COUNT }; /* LAYOUT_LARGE: uma tela grande e a outra pela metade ao lado */
#endif
/* Como a imagem ocupa a janela: preencher (a maior escala fracionária que cabe), só múltiplos inteiros, ou inteira quando a perda for pequena (layout.h). */
typedef enum { SCALE_FILL, SCALE_INTEGER, SCALE_MIXED, SCALE_COUNT } ScaleMode;
/* Filtro da ampliação: vizinho mais próximo, linear, ou "nítido suave" (ampliação inteira nítida e depois linear até o tamanho final; view.h). */
typedef enum { FILTER_SHARP, FILTER_SMOOTH, FILTER_SHARP_BILINEAR, FILTER_COUNT } FilterMode;
#if HAS_HIRES
enum { RESOLUTION_COUNT = 7 };
extern const int RESOLUTIONS[RESOLUTION_COUNT]; /* os valores que o menu oferece */
#endif
/* Som com o jogo em velocidade diferente de 1x: tom acompanha a velocidade, tom mantido (esticamento no tempo) ou mudo. */
typedef enum { TURBO_AUDIO_PITCH, TURBO_AUDIO_KEEP, TURBO_AUDIO_MUTE, TURBO_AUDIO_COUNT } TurboAudio;
/* Tamanho das letras do menu: o normal acompanha a janela; pequeno e grande andam um degrau abaixo e um acima (o grande rola a lista se a altura não bastar). */
typedef enum { MENU_SIZE_SMALL, MENU_SIZE_NORMAL, MENU_SIZE_LARGE, MENU_SIZE_COUNT } MenuSize;
/* O tamanho em que a janela abre: o de sempre do aparelho, o que ela tinha ao ser fechada, uma fração da tela (WINDOW_PCT, layout.h), maximizada ou em tela cheia. Quem escolhe é o launcher (--janela). */
typedef enum { WINDOW_DEFAULT, WINDOW_LAST, WINDOW_SMALL, WINDOW_MEDIUM, WINDOW_LARGE, WINDOW_MAXIMIZED, WINDOW_FULLSCREEN, WINDOW_COUNT } WindowMode;
typedef enum { WSTATE_NORMAL, WSTATE_MAXIMIZED, WSTATE_FULLSCREEN, WSTATE_COUNT } WindowState;
/* Idioma da interface: o jogador troca no item "Language"/"Idioma" do menu (lang.h). */
/* Entrada de controle: um SDL_GameControllerButton, ou um dos gatilhos (que no SDL são eixos). */
enum { PAD_NONE = -1, PAD_LTRIG = 100, PAD_RTRIG = 101 };

enum { STICK_DEAD = 16000 }; /* zona do analógico/gatilho, de 32767 */

typedef struct {
  SDL_Scancode key[ACT_COUNT];
  int pad[PAD_ACT_COUNT];
  double turbo_speed; /* multiplicador do turbo (pode ser < 1 para câmera lenta); 0 = o mais rápido possível, sem som */
  bool turbo_toggle;  /* false: o turbo vale enquanto o botão está apertado; true: cada clique alterna */
  int volume;         /* volume do jogo, de 0 a 100 */
  ClockCfg clock;     /* relógio do console: do PC ou um horário específico que segue andando (clock.h) */
#if HAS_LINK
  bool link;          /* conexão com outro jogo da mesma geração ligada (link.h) */
#endif
#if HAS_SLOT2
  char slot2[SLOT2_PATH_MAX];     /* o cartucho de GBA do slot 2: caminho do .gba (vazio = nenhum); o jogo o vê depois de um reinício */
  char slot2_dir[SLOT2_PATH_MAX]; /* a pasta onde o menu procura os .gba (vazio = a pasta GameBoyAdvance ao lado da pasta da ROM) */
  bool dl_receive;                /* SÓ NESTA SESSÃO (não vai para o arquivo): esta janela é o outro aparelho do Poké Transfer (Download Play) */
#endif
#if HAS_SCREENS
  int layout;         /* telas uma sobre a outra, lado a lado ou uma grande e a outra pequena */
  bool swap;          /* inverte qual tela vai em cima (além da inversão que o próprio jogo pede); a tela de toque vai junto */
#endif
  ScaleMode scale;    /* como a imagem ocupa a janela */
  FilterMode filter;  /* filtro da ampliação */
#if HAS_HIRES
  int resolution;     /* quantas vezes a resolução do aparelho (RESOLUTIONS); 0 = automática, pelo tamanho da janela */
  bool smooth_edges;  /* desenha no dobro da resolução em cada eixo e reduz: bordas sem serrilhado */
#endif
#if HAS_EXTRA
  bool extra_frame;   /* uma imagem a mais entre duas do jogo */
#endif
  int turbo_audio;    /* TurboAudio */
  int menu_size;      /* MenuSize */
  int window;         /* WindowMode */
  int win_w, win_h;   /* o tamanho da janela (fora de maximizada e de tela cheia) quando foi fechada da última vez; 0 = ainda não se sabe */
  int win_state;      /* e como ela estava (WindowState) */
  int lang;           /* LANG_EN ou LANG_PT: a língua do menu */
  bool clock_temp;    /* --clock: o relógio vale só nesta sessão; settings_save grava clock_keep no lugar de clock */
  ClockCfg clock_keep;
} Settings;

void settings_defaults(Settings *s);
bool settings_load(Settings *s, const char *path); /* false se não der para ler; campos ausentes ficam como estão */
bool settings_save(const Settings *s, const char *path);

/* Remapeia uma ação. Se a entrada já era de outra ação, as duas trocam. false = entrada reservada. */
bool bind_key(Settings *s, int act, SDL_Scancode sc);
bool bind_pad(Settings *s, int act, int code);

void volume_step(Settings *s, int dir); /* dir = +1 / -1, de 10 em 10, entre 0 e 100 */
float volume_gain(int volume);          /* ganho de amplitude: curva de volume (nível²), 100 -> 1.0, 0 -> 0 */
void turbo_speed_step(Settings *s, int dir); /* dir = +1 / -1 pelos degraus fixos; o último é "máx" */
void turbo_speed_label(double speed, char *out, size_t n, int lang);
const char *act_name(int act);
const char *act_label(int act, int lang); /* o nome da ação na língua do menu (act_name é o texto em português do machine.h) */
const char *lang_name(int lang);          /* "English" ou "Português", cada um na sua língua */
void key_label(SDL_Scancode sc, char *out, size_t n);
void pad_label(int code, char *out, size_t n, int lang);
