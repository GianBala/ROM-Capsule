#include "sessionlog.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app_version.h"

#ifdef _WIN32
#include <io.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

static bool g_active;

bool session_log_path(const char *save, char *out, size_t n) {
  if (!save || !*save || !out || n == 0) return false;
  size_t len = strlen(save);
  if (len >= 4 && !strcmp(save + len - 4, ".sav")) len -= 4;
  if (len + 5 > n) return false;
  memcpy(out, save, len);
  memcpy(out + len, ".log", 5);
  return true;
}

/* a saída de erros vai para algum lugar que alguém vê ou escolheu? No Windows, o executável de janela sem terminal nasce sem ela (descritor inválido); no Linux, um
 * terminal, um arquivo ou um cano contam, e o resto (o diário do sistema, /dev/null), que é o que um atalho da área de trabalho dá, não */
static bool stderr_kept(void) {
#ifdef _WIN32
  int fd = _fileno(stderr);
  if (fd < 0) return false;
  intptr_t h = _get_osfhandle(fd);
  return h != -1 && h != -2 && h != 0;
#else
  int fd = fileno(stderr);
  if (fd < 0) return false;
  if (isatty(fd)) return true;
  struct stat st;
  if (fstat(fd, &st) != 0) return false;
  return S_ISREG(st.st_mode) || S_ISFIFO(st.st_mode);
#endif
}

const char *session_log_start(const char *save, const char *game) {
  static char path[1200];
  if (stderr_kept() || !session_log_path(save, path, sizeof path)) return NULL;
  if (!freopen(path, "w", stderr)) return NULL;
  setvbuf(stderr, NULL, _IONBF, 0); /* sem buffer: o que foi escrito antes de uma queda fica no arquivo */
  g_active = true;
  time_t t = time(NULL);
  const struct tm *tm = localtime(&t);
  char when[32] = "";
  if (tm) strftime(when, sizeof when, "%Y-%m-%d %H:%M", tm);
  SDL_version v;
  SDL_GetVersion(&v);
  fprintf(stderr, "%s - %s - %s - %s - SDL %d.%d.%d\n", app_version(), game ? game : "?", when, SDL_GetPlatform(), v.major, v.minor, v.patch);
  return path;
}

void session_log_env(SDL_Renderer *ren) {
  if (!g_active) return;
  SDL_RendererInfo ri;
  const char *rn = ren && SDL_GetRendererInfo(ren, &ri) == 0 ? ri.name : "-";
  const char *vd = SDL_GetCurrentVideoDriver(), *ad = SDL_GetCurrentAudioDriver();
  fprintf(stderr, "video %s, renderer %s, audio %s\n", vd ? vd : "-", rn, ad ? ad : "-");
}
