#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utime.h>

#include "lang.h"
#include "paths.h"
#include "plat.h"
#include "shortcut.h"

static void seterr(char *err, size_t n, const char *fmt, ...) {
  if (!err || !n) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, n, fmt, ap);
  va_end(ap);
}

/* O Exec do .desktop: o valor passa por dois escapes, o da chave (\\ vira \) e o das aspas do Exec (dentro de aspas, \" \` \$ \\ viram o caractere). Então ", ` e $ saem como
 * \\ + caractere, e uma barra invertida sai como quatro. "%" é código de campo: o literal é "%%". */
static void exec_escape(const char *in, char *out, size_t n) {
  size_t k = 0;
  for (; *in && k + 6 < n; in++) {
    if (*in == '"' || *in == '`' || *in == '$') { out[k++] = '\\'; out[k++] = '\\'; out[k++] = *in; }
    else if (*in == '\\') { out[k++] = '\\'; out[k++] = '\\'; out[k++] = '\\'; out[k++] = '\\'; }
    else if (*in == '%') { out[k++] = '%'; out[k++] = '%'; }
    else out[k++] = *in;
  }
  out[k] = 0;
}

/* roda um programa (sem shell) e espera; a falha não importa (gio pode nem existir) */
static void run_quiet(const char *prog, const char *a1, const char *a2, const char *a3, const char *a4) {
  pid_t pid = fork();
  if (pid < 0) return;
  if (pid == 0) {
    int nul = open("/dev/null", O_RDWR);
    if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); }
    execlp(prog, prog, a1, a2, a3, a4, (char *)NULL);
    _exit(127);
  }
  waitpid(pid, NULL, 0);
}

int pkn_shortcut_create(const PknShortcut *s, PknShortcutWhere where, char *out_path, size_t n, char *err, size_t errn) {
  char dir[1500];
  if (where == PKN_SC_FOLDER) {
    if (!s->dir || !*s->dir || snprintf(dir, sizeof dir, "%s", s->dir) >= (int)sizeof dir) { seterr(err, errn, PKN_T("falta a pasta do atalho", "the shortcut folder is missing")); return -1; }
  } else if ((where == PKN_SC_DESKTOP ? pkn_path_desktop_dir(dir, sizeof dir) : pkn_path_menu_dir(dir, sizeof dir)) != 0) {
    seterr(err, errn, PKN_T("não foi possível achar a pasta do atalho (%s)", "could not find the shortcut folder (%s)"), where == PKN_SC_DESKTOP ? PKN_T("área de trabalho", "desktop") : PKN_T("menu de aplicativos", "applications menu"));
    return -1;
  }
  if (pkn_mkdir_p(dir) != 0) { seterr(err, errn, PKN_T("não foi possível criar a pasta %s", "could not create the folder %s"), dir); return -1; }

  /* o ícone no tema hicolor: Icon=<id> acha o PNG daí, no menu e na barra de tarefas */
  if (s->icon_png && s->icon_len) {
    char base[1600], icons[1800], png[2000];
    char data[1500];
    if (pkn_getenv("XDG_DATA_HOME", data, sizeof data) != 0) {
      char home[1400];
      if (pkn_getenv("HOME", home, sizeof home) == 0) snprintf(data, sizeof data, "%s/.local/share", home); else data[0] = 0;
    }
    if (data[0]) {
      snprintf(base, sizeof base, "%s/icons/hicolor", data);
      snprintf(icons, sizeof icons, "%s/256x256/apps", base);
      snprintf(png, sizeof png, "%s/%s.png", icons, s->id);
      if (pkn_mkdir_p(icons) == 0) {
        FILE *f = pkn_fopen(png, "rb");
        int igual = 0;
        if (f) { /* só regrava se mudou (e só então avisa o cache de ícones) */
          unsigned char *cur = malloc(s->icon_len + 1);
          igual = cur && fread(cur, 1, s->icon_len + 1, f) == s->icon_len && !memcmp(cur, s->icon_png, s->icon_len);
          free(cur);
          fclose(f);
        }
        if (!igual) {
          f = pkn_fopen(png, "wb");
          if (f) { fwrite(s->icon_png, 1, s->icon_len, f); fclose(f); }
          utime(base, NULL); /* um icon-theme.cache antigo só é ignorado se a pasta for mais nova que ele */
        }
      }
    }
  }

  char exe_esc[3300], file[1800], tmp[1900];
  exec_escape(s->exe, exe_esc, sizeof exe_esc);
  snprintf(file, sizeof file, "%s/%s.desktop", dir, where == PKN_SC_FOLDER ? s->name : s->id); /* na pasta do jogo o nome legível ("Pokémon Red.desktop"); nos menus o id */
  snprintf(tmp, sizeof tmp, "%s.new", file);
  FILE *f = pkn_fopen(tmp, "wb");
  if (!f) { seterr(err, errn, PKN_T("não foi possível gravar %s", "could not write %s"), file); return -1; }
  const char *args = s->args && *s->args ? s->args : "";
  fprintf(f, "[Desktop Entry]\nType=Application\nName=%s\nComment=%s\nExec=\"%s\"%s%s\nIcon=%s\nCategories=Game;\nTerminal=false\nStartupWMClass=%s\n"
             "Actions=perfil1;perfil2;perfil3;perfil4;\n",
          s->name, s->comment ? s->comment : s->name, exe_esc, *args ? " " : "", args, s->id, s->id);
  for (int p = 1; p <= 4; p++) fprintf(f, "\n[Desktop Action perfil%d]\nName=Abrir o perfil %d\nExec=\"%s\" --perfil %d\n", p, p, exe_esc, p);
  int ok = fclose(f) == 0 && chmod(tmp, 0755) == 0 && pkn_replace(tmp, file) == 0;
  if (!ok) { pkn_remove(tmp); seterr(err, errn, PKN_T("não foi possível gravar %s", "could not write %s"), file); return -1; }
  if (where != PKN_SC_MENU) run_quiet("gio", "set", file, "metadata::trusted", "true"); /* o GNOME só deixa abrir o atalho da área de trabalho depois disto; no KDE basta o bit de execução */
  if (out_path) snprintf(out_path, n, "%s", file);
  return 0;
}

int pkn_shortcut_remove(const char *path) { return (remove(path) == 0 || errno == ENOENT) ? 0 : -1; }

/* lê a primeira linha Exec= (a do programa, não a das ações), desfazendo os dois escapes */
int pkn_shortcut_read(const char *path, char *target, size_t tn, char *args, size_t an) {
  FILE *f = pkn_fopen(path, "rb");
  if (!f) return -1;
  char line[4096];
  int rc = -1;
  while (fgets(line, sizeof line, f)) {
    if (strncmp(line, "Exec=", 5) != 0) continue;
    char *p = line + 5;
    size_t k = 0;
    if (*p == '"') {
      p++;
      while (*p && *p != '"' && k + 1 < tn) {
        if (*p == '\\' && p[1] == '\\') { p += 2; if (*p == '\\' && p[1] == '\\') { target[k++] = '\\'; p += 2; } else if (*p) target[k++] = *p++; continue; } /* \\ + c  ->  c ; \\\\  ->  \ */
        if (*p == '%' && p[1] == '%') { target[k++] = '%'; p += 2; continue; }
        target[k++] = *p++;
      }
      if (*p == '"') p++;
    }
    target[k] = 0;
    while (*p == ' ') p++;
    size_t m = strlen(p);
    while (m && (p[m - 1] == '\n' || p[m - 1] == '\r')) p[--m] = 0;
    snprintf(args, an, "%s", p);
    rc = 0;
    break;
  }
  fclose(f);
  return rc;
}
#endif
