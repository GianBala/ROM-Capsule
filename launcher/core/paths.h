#pragma once
/* As pastas do sistema que o launcher usa, em UTF-8, sem SDL. Windows: variáveis de ambiente e pastas conhecidas; Linux: XDG. Para os testes rodarem num "ambiente de areia" sem
 * encostar nas pastas do usuário, valem as variáveis APPDATA/LOCALAPPDATA (Windows), HOME/XDG_DATA_HOME/XDG_CONFIG_HOME (Linux) e, nos dois, PKN_DESKTOP_DIR e PKN_MENU_DIR
 * (a área de trabalho e a pasta dos atalhos do menu). Todas as funções devolvem 0 ou -1 (pasta desconhecida ou buffer pequeno demais). */
#include <stddef.h>

#ifdef _WIN32
#define PKN_SEP '\\'
#else
#define PKN_SEP '/'
#endif

int pkn_getenv(const char *name, char *out, size_t n);               /* valor em UTF-8; -1 se não existe ou é vazio */
void pkn_join(char *out, size_t n, const char *dir, const char *name); /* dir + separador + name */

int pkn_path_launcher_config_dir(char *out, size_t n);               /* onde o launcher guarda o launcher.ini: %APPDATA%\rom-capsule-launcher | ~/.config/rom-capsule-launcher */
int pkn_path_default_exe_dir(char *out, size_t n);                   /* onde ficam os executáveis montados no caminho padrão: %LOCALAPPDATA%\ROM-Capsule\games | ~/.local/share/rom-capsule/games */
int pkn_path_default_data_dir(const char *game_dir, char *out, size_t n); /* saves e configurações no caminho padrão: %APPDATA%\<DIR> | ~/.local/share/<DIR> (o mesmo que o motor usa) */
int pkn_path_default_rom_dir(const char *game_dir, char *out, size_t n);  /* onde builds de antes extraíam a ROM no caminho padrão (só para limpar as sobras): %LOCALAPPDATA%\<DIR> | ~/.local/share/<DIR> */
int pkn_path_link_sock(const char *name, char *out, size_t n);       /* um ponto de encontro do cabo link: <pasta>/link-<name>.sock, na mesma pasta que o motor usa (make_path em common/src/link.c).
                                                                      * Cria a pasta, porque o motor não a cria quando recebe o caminho (--link-sock); -1 também se ela não é só do usuário (Linux) ou
                                                                      * se o caminho passa de 107 bytes, o máximo de um socket */
int pkn_path_desktop_dir(char *out, size_t n);                       /* a área de trabalho */
int pkn_path_menu_dir(char *out, size_t n);                          /* Windows: Programas\ROM Capsule (menu Iniciar); Linux: ~/.local/share/applications */

/* ---- A pasta que o usuário escolhe para os arquivos do jogo (pathcheck.c) ---- */
#include <stdint.h>

typedef enum {
  PKN_PC_OK = 0,
  PKN_PC_EMPTY,         /* bloqueia: nenhuma pasta */
  PKN_PC_TOO_LONG,      /* bloqueia: mais de 200 caracteres (os atalhos e os buffers do motor não aguentam) */
  PKN_PC_NEEDS_ADMIN,   /* bloqueia: Program Files, /usr, /opt...: exige administrador */
  PKN_PC_NOT_WRITABLE,  /* bloqueia: não dá para gravar nela */
  PKN_PC_LOW_SPACE,     /* bloqueia: o espaço livre não chega */
  PKN_PC_CLOUD          /* só avisa: pasta sincronizada na nuvem (OneDrive, Dropbox...) */
} PknPathKind;

typedef struct {
  PknPathKind kind;
  int blocks;           /* 1 = não dá para usar esta pasta */
  uint64_t free_bytes;  /* espaço livre do volume (0 se não se soube) */
  char msg[320];        /* a frase pronta, em português ("" quando está tudo certo) */
} PknPathCheck;

/* Espaço livre do volume onde `path` está (sobe até uma pasta que exista). 0 ok, -1 erro. */
int pkn_disk_free(const char *path, uint64_t *free_bytes);

/* Confere a pasta sem criar nada nela (a escrita é testada na pasta existente mais próxima, com um arquivo que some em seguida). need_bytes = o que o jogo vai ocupar. */
void pkn_path_check(const char *dir, uint64_t need_bytes, PknPathCheck *out);

/* "file:///C:/Users/x/Pok%C3%A9mon" a partir de um caminho nativo: o que o SDL_OpenURL abre no explorador. 0 ok, -1 buffer pequeno demais. */
int pkn_file_url(const char *path, char *out, size_t n);

/* "16 MiB", "1,5 MiB", "786 KiB" (decimal com vírgula) */
void pkn_fmt_bytes(uint64_t n, char *out, size_t cap);
