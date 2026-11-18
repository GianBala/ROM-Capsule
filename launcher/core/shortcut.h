#pragma once
/* Atalhos do jogo na área de trabalho e no menu (Windows: .lnk por COM, Linux: .desktop). Sem SDL. As pastas vêm de paths.c (com PKN_DESKTOP_DIR e PKN_MENU_DIR para os testes). */
#include <stddef.h>

typedef struct {
  const char *name;      /* "Pokémon Red": o nome do atalho (e, no Windows, do arquivo) */
  const char *id;        /* "pokemon-red": o ID da janela (StartupWMClass), o nome do .desktop e do ícone no Linux */
  const char *exe;       /* caminho absoluto do executável do jogo */
  const char *args;      /* "--perfil auto", ou NULL */
  const char *comment;   /* a descrição */
  const void *icon_png;  /* Linux: o PNG 256x256 do jogo (vai para o tema hicolor); Windows: ignorado, o ícone é o do .exe */
  size_t icon_len;
  const char *dir;       /* PKN_SC_FOLDER: a pasta onde o atalho fica (a do jogo); nos outros é ignorado */
} PknShortcut;

typedef enum { PKN_SC_DESKTOP = 0, PKN_SC_MENU = 1, PKN_SC_FOLDER = 2 } PknShortcutWhere; /* FOLDER: na pasta de `dir`, ao lado do executável do jogo */

/* Cria (ou atualiza) o atalho. 0 ok (out_path recebe o arquivo criado), -1 com a mensagem em err. */
int pkn_shortcut_create(const PknShortcut *s, PknShortcutWhere where, char *out_path, size_t n, char *err, size_t errn);

/* Apaga o atalho. 0 ok (também se já não existia). No Linux só apaga o arquivo; o ícone do hicolor fica (é de todos os atalhos do jogo). */
int pkn_shortcut_remove(const char *path);

/* Lê o atalho de volta: o programa que ele abre e os argumentos. 0 ok, -1 erro. (Os testes provam o que foi gravado.) */
int pkn_shortcut_read(const char *path, char *target, size_t tn, char *args, size_t an);
