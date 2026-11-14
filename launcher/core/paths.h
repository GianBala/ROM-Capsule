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

int pkn_path_launcher_config_dir(char *out, size_t n);               /* onde o launcher guarda o launcher.ini: %APPDATA%\pokemon-native-launcher | ~/.config/pokemon-native-launcher */
int pkn_path_default_exe_dir(char *out, size_t n);                   /* onde ficam os executáveis montados no caminho padrão: %LOCALAPPDATA%\Pokemon-Native\jogos | ~/.local/share/pokemon-native/jogos */
int pkn_path_default_data_dir(const char *game_dir, char *out, size_t n); /* saves e configurações no caminho padrão: %APPDATA%\<DIR> | ~/.local/share/<DIR> (o mesmo que o motor usa) */
int pkn_path_default_rom_dir(const char *game_dir, char *out, size_t n);  /* a ROM extraída no caminho padrão: %LOCALAPPDATA%\<DIR> | ~/.local/share/<DIR> */
int pkn_path_desktop_dir(char *out, size_t n);                       /* a área de trabalho */
int pkn_path_menu_dir(char *out, size_t n);                          /* Windows: Programas\Pokémon Native (menu Iniciar); Linux: ~/.local/share/applications */
