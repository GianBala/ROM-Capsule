#pragma once
#include "settings.h"

/* itens da tela principal */
enum { MI_RESUME, MI_VOLUME, MI_SPEED, MI_MODE,
#if HAS_SCREENS
       MI_LAYOUT, MI_FILTER, MI_SWAP,
#endif
       MI_CLOCK,
#if HAS_LINK
       MI_LINK,
#endif
       MI_KEYS, MI_PAD, MI_RESET, MI_QUIT, MI_COUNT };
typedef enum { SCR_MAIN, SCR_KEYS, SCR_PAD, SCR_CLOCK } Screen;
typedef enum { MR_NONE, MR_RESUME, MR_QUIT, MR_CLOCK,
#if HAS_LINK
               MR_LINK
#endif
} MenuResult; /* MR_CLOCK: o relógio do console mudou (Settings.clock); o jogo precisa saber */
/* Item "Data e hora": escondido (jogos da 1ª geração), ativo, ou aparece mas sem efeito (o cartucho não tem relógio). */
enum { CLOCK_HIDDEN, CLOCK_ON, CLOCK_NONE };
/* Linhas da tela de data e hora; CK_DAY..CK_MINUTE seguem a ordem de CF_DAY..CF_MINUTE (clock.h) */
enum { CK_MODE, CK_DAY, CK_MONTH, CK_YEAR, CK_HOUR, CK_MINUTE, CK_APPLY, CK_BACK, CK_COUNT };

typedef struct {
  Screen scr;
  int sel;
  bool capturing; /* esperando a próxima tecla/botão para remapear a ação selecionada */
  char msg[64];
  bool volume_changed; /* o volume mudou: quem chamou deve tocar um bipe no volume novo (e zerar o aviso) */
  int stick[2];   /* analógico no menu (-1/0/+1 por eixo), para virar um "clique" */
  int clock_mode;           /* CLOCK_*: quem abre o menu diz se este jogo tem relógio */
#if HAS_LINK
  bool link_visible;        /* item da conexão com outro jogo (some nos testes e no modo sem janela) */
  const char *link_label;   /* nome do item: "Cabo link" ou "Comunicação local" */
#endif
  const char *clock_note;   /* dica da tela de data e hora, específica do jogo (NULL = sem dica) */
  bool draft_set;           /* rascunho da tela de data e hora: horário específico (true) ou relógio do PC */
  ClockFields draft;        /* ...e os campos, que só valem no horário específico */
  SDL_Texture *font;
} Menu;

bool menu_init(Menu *m, SDL_Renderer *ren);
void menu_free(Menu *m);
void menu_open(Menu *m);
/* Trata um evento com o menu aberto. Grava as configurações em cfg_path a cada mudança (se cfg_path != NULL). */
MenuResult menu_event(Menu *m, Settings *s, const SDL_Event *e, const char *cfg_path, bool pad_connected);
void menu_draw(SDL_Renderer *ren, const Menu *m, const Settings *s, bool pad_connected, int w, int h);
void hud_draw(SDL_Renderer *ren, const Menu *m, const char *text, int w, int h); /* indicador no canto da tela */
