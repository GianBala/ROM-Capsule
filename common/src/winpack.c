#ifdef _WIN32
#include "winpack.h"

#include <objbase.h>
#include <shlobj.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "game.h"

/* O que common/scripts/windows.sh acrescenta ao fim do .exe: [ROM][Trailer]. */
#define PACK_MAGIC "PKNPACK1"
typedef struct {
  char magic[8];
  uint64_t rom_size;
  char ext[8];  /* extensão da ROM, sem o ponto */
  char id[16];  /* início do SHA-256 da ROM: troca de ROM = arquivo extraído novo */
} Trailer;

static void fail(const char *fmt, ...) {
  char msg[1200];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);
  fprintf(stderr, "%s\n", msg);
  MessageBoxA(NULL, msg, GAME_NAME, MB_OK | MB_ICONERROR);
  exit(1);
}

/* O executável de janela (-mwindows) nasce sem saída; aberto de um terminal, usa o dele (se a saída foi redirecionada, deixa como está). */
static void attach_console(void) {
  HANDLE e = GetStdHandle(STD_ERROR_HANDLE), o = GetStdHandle(STD_OUTPUT_HANDLE);
  if ((e && e != INVALID_HANDLE_VALUE) || (o && o != INVALID_HANDLE_VALUE)) return;
  if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
  freopen("CONOUT$", "w", stdout);
  freopen("CONOUT$", "w", stderr);
}

static bool read_trailer(const char *exe, Trailer *t, uint64_t *rom_off) {
  FILE *f = fopen(exe, "rb");
  if (!f) return false;
  bool ok = _fseeki64(f, -(long long)sizeof *t, SEEK_END) == 0 && fread(t, sizeof *t, 1, f) == 1 && !memcmp(t->magic, PACK_MAGIC, 8);
  if (ok) {
    long long end = _ftelli64(f) - (long long)sizeof *t;
    ok = end >= 0 && (uint64_t)end >= t->rom_size;
    if (ok) *rom_off = (uint64_t)end - t->rom_size;
  }
  fclose(f);
  t->ext[sizeof t->ext - 1] = 0;
  t->id[sizeof t->id - 1] = 0;
  return ok;
}

static void make_dirs(const char *dir) { /* cria a pasta e as que faltam acima dela */
  char tmp[1100];
  snprintf(tmp, sizeof tmp, "%s", dir);
  for (char *p = tmp + 3; *p; p++) {
    if (*p != '\\') continue;
    *p = 0;
    CreateDirectoryA(tmp, NULL);
    *p = '\\';
  }
  CreateDirectoryA(tmp, NULL);
}

/* %APPDATA%\<DIR>\ é a pasta de SDL_GetPrefPath("", GAME_DIR): saves, perfis e settings.cfg ficam juntos (o ~/.local/share/<DIR> do Linux). */
static void data_dir(char *out, size_t n) {
  const char *a = getenv("APPDATA");
  if (!a || !*a) fail("Não foi possível achar a pasta %%APPDATA%%.");
  snprintf(out, n, "%s\\%s", a, GAME_DIR);
  make_dirs(out);
}

/* A ROM sai do .exe uma vez para %LOCALAPPDATA%\<DIR>\rom-<id>.<ext> (os 137 MiB da maior não vão para a pasta Roaming); nas próximas execuções só confere o tamanho. */
static void ensure_rom(const char *exe, const Trailer *t, uint64_t off, char *rom, size_t n) {
  const char *la = getenv("LOCALAPPDATA");
  if (!la || !*la) fail("Não foi possível achar a pasta %%LOCALAPPDATA%%.");
  char dir[1100], tmp[1300];
  snprintf(dir, sizeof dir, "%s\\%s", la, GAME_DIR);
  make_dirs(dir);
  snprintf(rom, n, "%s\\rom-%s.%s", dir, t->id, t->ext);
  WIN32_FILE_ATTRIBUTE_DATA info;
  if (GetFileAttributesExA(rom, GetFileExInfoStandard, &info) && (((uint64_t)info.nFileSizeHigh << 32) | info.nFileSizeLow) == t->rom_size) return;

  snprintf(tmp, sizeof tmp, "%s.tmp", rom);
  FILE *in = fopen(exe, "rb"), *out = in ? fopen(tmp, "wb") : NULL;
  if (!in || !out) {
    if (in) fclose(in);
    fail("Não foi possível extrair a ROM para %s.", dir);
  }
  static unsigned char buf[1 << 20];
  uint64_t left = t->rom_size;
  bool ok = _fseeki64(in, (long long)off, SEEK_SET) == 0;
  while (ok && left) {
    size_t want = left < sizeof buf ? (size_t)left : sizeof buf;
    ok = fread(buf, 1, want, in) == want && fwrite(buf, 1, want, out) == want;
    left -= want;
  }
  ok = fclose(out) == 0 && ok;
  fclose(in);
  if (!ok || !MoveFileExA(tmp, rom, MOVEFILE_REPLACE_EXISTING)) {
    DeleteFileA(tmp);
    fail("Não foi possível extrair a ROM para %s.\n\nConfira o espaço em disco.", dir);
  }

  char pat[1200]; /* ROMs de versões anteriores deste .exe */
  snprintf(pat, sizeof pat, "%s\\rom-*", dir);
  WIN32_FIND_DATAA fd;
  HANDLE h = FindFirstFileA(pat, &fd);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    char p[1500];
    snprintf(p, sizeof p, "%s\\%s", dir, fd.cFileName);
    if (_stricmp(p, rom) != 0) DeleteFileA(p);
  } while (FindNextFileA(h, &fd));
  FindClose(h);
}

static void wide(const char *s, wchar_t *w, int n) { MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n); }

/* Cria (ou atualiza, se o .exe mudou de lugar ou o argumento mudou) um atalho. */
static void shortcut(const wchar_t *lnk, const wchar_t *exe, const wchar_t *args, const wchar_t *desc) {
  IShellLinkW *sl = NULL;
  IPersistFile *pf = NULL;
  if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&sl))) return;
  if (SUCCEEDED(sl->lpVtbl->QueryInterface(sl, &IID_IPersistFile, (void **)&pf))) {
    wchar_t cur[MAX_PATH] = L"", cur_args[256] = L"";
    if (GetFileAttributesW(lnk) != INVALID_FILE_ATTRIBUTES && SUCCEEDED(pf->lpVtbl->Load(pf, lnk, STGM_READ))) {
      sl->lpVtbl->GetPath(sl, cur, MAX_PATH, NULL, 0);
      sl->lpVtbl->GetArguments(sl, cur_args, 256);
    }
    if (_wcsicmp(cur, exe) != 0 || wcscmp(cur_args, args) != 0) {
      sl->lpVtbl->SetPath(sl, exe);
      sl->lpVtbl->SetArguments(sl, args);
      sl->lpVtbl->SetDescription(sl, desc);
      sl->lpVtbl->SetIconLocation(sl, exe, 0);
      pf->lpVtbl->Save(pf, lnk, TRUE);
    }
    pf->lpVtbl->Release(pf);
  }
  sl->lpVtbl->Release(sl);
}

static void delete_lnk(const char *dir, const char *suffix) {
  char p[1300];
  wchar_t w[1300];
  snprintf(p, sizeof p, "%s\\%s%s.lnk", dir, GAME_NAME, suffix);
  wide(p, w, 1300);
  DeleteFileW(w);
}

/* O atalho, um só, "<Nome>.lnk": fica na mesma pasta do .exe (a dist\ de quem usa o que o windows.sh gera) e abre no primeiro perfil livre (--perfil auto): o primeiro clique
 * cai no perfil 1 e o segundo, com o primeiro ainda aberto, no 2. Versões anteriores o criavam no menu Iniciar, com "<Nome> (perfil 2)" e "<Nome> (troca)" ao lado: como já
 * não são mantidos, os três são apagados de lá, na integração e na remoção, para não ficarem órfãos. Sem poder escrever na pasta do .exe não há atalho (o jogo abre do mesmo jeito). */
static void integrate_shortcut(const char *exe, bool remove) {
  const char *ad = getenv("APPDATA");
  if (ad && *ad) {
    char menu[1100];
    snprintf(menu, sizeof menu, "%s\\Microsoft\\Windows\\Start Menu\\Programs", ad);
    delete_lnk(menu, "");
    delete_lnk(menu, " (perfil 2)");
    delete_lnk(menu, " (troca)");
  }
  const char *slash = strrchr(exe, '\\'), *fwd = strrchr(exe, '/');
  if (fwd > slash) slash = fwd;
  if (!slash) return;
  char lnk[1300];
  snprintf(lnk, sizeof lnk, "%.*s\\%s.lnk", (int)(slash - exe), exe, GAME_NAME);
  wchar_t wl[1300], we[1100];
  wide(lnk, wl, 1300);
  if (remove) { DeleteFileW(wl); return; }
  wide(exe, we, 1100);
  if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) return;
  wchar_t d1[200];
  wide(GAME_NAME " rodando nativo (abre no primeiro save livre: abra duas vezes para trocar entre duas janelas)", d1, 200);
  shortcut(wl, we, L"--perfil auto", d1);
  CoUninitialize();
}

void winpack_init(int *argc, char ***argv) {
  attach_console();
  char exe[1100];
  DWORD len = GetModuleFileNameA(NULL, exe, sizeof exe);
  if (len == 0 || len >= sizeof exe) return;
  Trailer t;
  uint64_t off = 0;
  if (!read_trailer(exe, &t, &off)) return; /* sem ROM embutida: o executável de desenvolvimento recebe a ROM na linha de comando */

  bool only_integrate = false, undo = false;
  for (int i = 1; i < *argc; i++) {
    if (!strcmp((*argv)[i], "--integrate")) only_integrate = true;
    if (!strcmp((*argv)[i], "--unintegrate")) undo = true;
  }
  if (undo) { integrate_shortcut(exe, true); exit(0); }
  integrate_shortcut(exe, false);
  if (only_integrate) exit(0);

  char rom[1200], dir[1100], sav[1200];
  data_dir(dir, sizeof dir);
  snprintf(sav, sizeof sav, "%s\\%s.sav", dir, GAME_ID);
  if (!strcmp(t.ext, "3ds")) { /* ROM de 3DS (2 a 4 GiB): não se extrai nada, o motor lê direto de dentro do .exe, a partir do deslocamento onde a ROM começa */
    char off_s[32], size_s[32];
    snprintf(off_s, sizeof off_s, "%llu", (unsigned long long)off);
    snprintf(size_s, sizeof size_s, "%llu", (unsigned long long)t.rom_size);
    char **nv3 = malloc(sizeof(char *) * ((size_t)*argc + 8));
    if (!nv3) fail("Memória insuficiente.");
    int k = 0;
    nv3[k++] = (*argv)[0];
    nv3[k++] = _strdup(exe);
    nv3[k++] = "--rom-offset"; nv3[k++] = _strdup(off_s);
    nv3[k++] = "--rom-size"; nv3[k++] = _strdup(size_s);
    nv3[k++] = "--save"; nv3[k++] = _strdup(sav);
    for (int i = 1; i < *argc; i++) nv3[k++] = (*argv)[i];
    nv3[k] = NULL;
    *argv = nv3;
    *argc = k;
    return;
  }
  ensure_rom(exe, &t, off, rom, sizeof rom);

  char **nv = malloc(sizeof(char *) * ((size_t)*argc + 4));
  if (!nv) fail("Memória insuficiente.");
  int n = 0;
  nv[n++] = (*argv)[0];
  nv[n++] = _strdup(rom);
  nv[n++] = "--save";
  nv[n++] = _strdup(sav);
  for (int i = 1; i < *argc; i++) nv[n++] = (*argv)[i];
  nv[n] = NULL;
  *argv = nv;
  *argc = n;
}
#endif
