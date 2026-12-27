#pragma once
#include "settings.h"

/* itens da tela principal */
enum { MI_RESUME, MI_VOLUME, MI_TURBO, MI_VIDEO,
       MI_LANG,
       MI_CLOCK,
#if HAS_LINK
       MI_LINK,
#endif
#if HAS_SLOT2
       MI_SLOT2, MI_DLRX,
#endif
       MI_KEYS, MI_PAD, MI_RESET, MI_RESTART, MI_QUIT, MI_COUNT };
/* itens da tela "Turbo" */
enum { TI_SPEED, TI_MODE, TI_AUDIO, TI_BACK, TI_COUNT };
/* itens da tela "Tela e imagem" */
enum {
#if HAS_SCREENS
  VI_LAYOUT, VI_SWAP,
#endif
  VI_SCALE, VI_FILTER,
#if HAS_HIRES
  VI_RES, VI_SMOOTH,
#endif
#if HAS_EXTRA
  VI_EXTRA,
#endif
  VI_MENU_SIZE, VI_BACK, VI_COUNT };
#if HAS_HIRES
#define EXTRA_OFF(m) ((m)->hires_off) /* no DS e no 3DS o quadro extra é desenhado pela alta resolução */
#else
#define EXTRA_OFF(m) false
#endif
typedef enum { SCR_MAIN, SCR_KEYS, SCR_PAD, SCR_CLOCK, SCR_VIDEO, SCR_TURBO } Screen;
typedef enum { MR_NONE, MR_RESUME, MR_QUIT, MR_RESTART, MR_CLOCK
#if HAS_LINK
               , MR_LINK
#endif
#if HAS_SLOT2
               , MR_SLOT2, MR_DLRX
#endif
} MenuResult; /* MR_CLOCK: o relógio do console mudou (Settings.clock); o jogo precisa saber. MR_RESTART: "Reiniciar o jogo": quem abriu o menu liga o aparelho de novo sem fechar a janela */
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
  bool restart_visible;     /* item "Reiniciar o jogo" (só aparece onde o frontend sabe ligar o aparelho de novo) */
#if HAS_LINK
  bool link_visible;        /* item da conexão com outro jogo (some nos testes e no modo sem janela) */
  const char *link_label;   /* nome do item em inglês (NULL = "Link cable"); o jogo diz o do DS: "Local wireless" */
  const char *link_label_pt;/* ...e em português (NULL = o mesmo texto de link_label, ou "Cabo link") */
#endif
#if HAS_SLOT2
  bool slot2_visible;       /* itens do cartucho de GBA e do Poké Transfer (some nos testes e no modo sem janela) */
  const char *const *slot2_names; /* os cartuchos de GBA que o menu oferece (nomes para mostrar; quem abre o menu preenche antes de menu_open) */
  int slot2_n;              /* quantos */
  int slot2_cur;            /* o escolhido: de 0 a slot2_n - 1, ou -1 = nenhum; MR_SLOT2 diz que mudou, e quem abriu o menu põe o caminho em Settings.slot2 e reinicia o jogo */
#endif
  const char *clock_note;   /* dica da tela de data e hora, específica do jogo, em inglês (NULL = a dica padrão) */
  const char *clock_note_pt;/* ...e em português (NULL = a mesma de clock_note) */
#if HAS_HIRES
  bool hires_off;           /* a alta resolução não pode ligar neste computador (o motivo está em HIRES_OFF_EN, machine.h): os dois itens dizem isso e não mudam nada */
#endif
  bool draft_set;           /* rascunho da tela de data e hora: horário específico (true) ou relógio do PC */
  ClockFields draft;        /* ...e os campos, que só valem no horário específico */
  SDL_Texture *font;
  /* rolagem, mouse e repetição: o desenho grava onde pôs as linhas, e o evento do mouse usa isso */
  int scroll;               /* primeira linha visível quando a lista não cabe na janela */
  int vis_rows;             /* quantas linhas cabem (a última medida pelo desenho) */
  int n_rows;               /* quantas linhas a tela tem */
  int cols;                 /* quantas colunas (células de 8 pixels) o painel ocupou: cresce com a maior linha */
  int hit_x, hit_y, hit_w, hit_h; /* a área das linhas, em pixels do renderizador; hit_h é a altura de uma linha */
  double px_x, px_y;        /* pixels do renderizador por pixel de janela (o mouse chega em pixels de janela) */
  int held;                 /* direção segurada no controle (para repetir), 0 = nenhuma */
  bool held_axis;           /* ...e se vem do analógico (true) ou do d-pad */
  Uint32 held_since, held_last;
} Menu;

bool menu_init(Menu *m, SDL_Renderer *ren);
void menu_free(Menu *m);
void menu_open(Menu *m);
/* Trata um evento com o menu aberto. Grava as configurações em cfg_path a cada mudança (se cfg_path != NULL). */
MenuResult menu_event(Menu *m, Settings *s, const SDL_Event *e, const char *cfg_path, bool pad_connected);
/* Chamar a cada volta do laço com o menu aberto: repete a direção segurada no controle (o d-pad não repete sozinho). now = SDL_GetTicks(). */
MenuResult menu_update(Menu *m, Settings *s, Uint32 now, const char *cfg_path, bool pad_connected);
void menu_draw(SDL_Renderer *ren, Menu *m, const Settings *s, bool pad_connected, int w, int h);
void hud_draw(SDL_Renderer *ren, const Menu *m, const char *text, int w, int h); /* indicador no canto da tela */
void notice_draw(SDL_Renderer *ren, const Menu *m, const char *text, const char *hint, int w, int h); /* aviso no meio da tela */
/* Texto do menu (UTF-8, fonte Latin-1 de 8 pixels): largura em células e cópia que cabe em max_cells, terminando em "..." se foi cortada. */
int menu_text_cells(const char *s);
void menu_fit_text(char *dst, size_t dn, const char *src, int max_cells);
/* Nome e valor de uma linha dentro de usable células: com folga de 2 entre os dois; se não couber, encurta o nome (até 4 células) e depois o valor. */
void menu_fit_row(const char *label, const char *value, int usable, char *lo, size_t ln, char *vo, size_t vn);
/* Quantos pixels do renderizador vale um pixel de janela (tela de alta densidade): o mouse do menu precisa disso. */
void menu_pointer_scale(Menu *m, double px_x, double px_y);
/* O texto (nome e valor) da linha `row` da tela atual na língua de s->lang; false se não existe. Para os testes lerem o menu sem desenhar. */
bool menu_row_text(const Menu *m, const Settings *s, int row, char *label, size_t ln, char *value, size_t vn);
const char *menu_title(const Menu *m, int lang); /* o título do painel da tela atual */
const char *menu_help(const Menu *m, int lang);  /* a frase do rodapé para o item selecionado (NULL = nenhuma) */
