#ifdef __linux__
#include "linuxpack.h"

#include <SDL.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "game.h"
#include "packrun.h"

static void fail(const char *fmt, ...) {
  char msg[1300];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  fprintf(stderr, "%s\n", msg);
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, GAME_NAME, msg, NULL); /* funciona antes do SDL_Init: quem abriu pelo ícone não vê o terminal */
  exit(1);
}

void linuxpack_init(int *argc, char ***argv) {
  char exe[PATH_MAX];
  ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
  if (n <= 0) return;
  exe[n] = 0;

  char err[1300];
  PknPackInfo info;
  int pk = pack_peek(exe, &info, err, sizeof err);
  if (pk == PKN_TRAILER_NONE) return; /* sem ROM embutida */
  if (pk != PKN_TRAILER_OK) fail("%s", err);

  /* o caminho padrão: ~/.local/share/<DIR>, a pasta de SDL_GetPrefPath e do AppImage; saves, configurações e a ROM extraída ficam juntos (como no AppImage, o save é
   * <ID>.sav). Com data_dir no trailer (pasta escolhida no launcher, ou "." = a do próprio executável) nada disso é usado. */
  char data[PATH_MAX] = "";
  if (!info.data_dir[0]) {
    const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    if (xdg && *xdg) snprintf(data, sizeof data, "%s/%s", xdg, GAME_DIR);
    else if (home && *home) snprintf(data, sizeof data, "%s/.local/share/%s", home, GAME_DIR);
    else fail("Não foi possível achar a sua pasta pessoal (HOME).");
  }
  PackEnv env = {exe, data, data, GAME_ID};
  if (pack_run(&env, argc, argv, NULL, err, sizeof err) != 0) fail("%s", err);
}
#endif
