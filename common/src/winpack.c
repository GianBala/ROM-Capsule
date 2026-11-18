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
#include "packrun.h"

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
 * não são mantidos, os três são apagados de lá, na integração e na remoção, para não ficarem órfãos. Sem poder escrever na pasta do .exe não há atalho (o jogo abre do mesmo jeito).
 * Executáveis montados pelo launcher trazem flags no trailer (v2): NO_DESKTOP_INTEGRATION não mexe em nada; NO_SIDE_LNK só não cria o atalho ao lado do .exe (o launcher cria os dele,
 * na área de trabalho e no menu Iniciar, numa subpasta que esta limpeza não toca). */
static void integrate_shortcut(const char *exe, bool remove, uint32_t flags) {
  if (flags & PKN_FLAG_NO_DESKTOP_INTEGRATION) return;
  const char *ad = getenv("APPDATA");
  if (ad && *ad) {
    char menu[1100];
    snprintf(menu, sizeof menu, "%s\\Microsoft\\Windows\\Start Menu\\Programs", ad);
    delete_lnk(menu, "");
    delete_lnk(menu, " (perfil 2)");
    delete_lnk(menu, " (troca)");
  }
  if (flags & PKN_FLAG_NO_SIDE_LNK) return;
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

/* o valor de uma variável de ambiente em UTF-8 (vazio se não existir) */
static void env_utf8(const wchar_t *name, char *out, size_t n) {
  wchar_t w[1100];
  DWORD len = GetEnvironmentVariableW(name, w, 1100);
  out[0] = 0;
  if (len == 0 || len >= 1100) return;
  if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)n, NULL, NULL)) out[0] = 0;
}

void winpack_init(int *argc, char ***argv) {
  attach_console();
  wchar_t wexe[1100];
  DWORD len = GetModuleFileNameW(NULL, wexe, 1100);
  char exe[1500];
  if (len == 0 || len >= 1100 || !WideCharToMultiByte(CP_UTF8, 0, wexe, -1, exe, sizeof exe, NULL, NULL)) return;

  char err[1300];
  PknPackInfo info;
  int pk = pack_peek(exe, &info, err, sizeof err);
  if (pk == PKN_TRAILER_NONE) return; /* sem ROM embutida: o executável de desenvolvimento recebe a ROM na linha de comando */
  if (pk != PKN_TRAILER_OK) fail("%s", err);

  bool only_integrate = false, undo = false;
  for (int i = 1; i < *argc; i++) {
    if (!strcmp((*argv)[i], "--integrate")) only_integrate = true;
    if (!strcmp((*argv)[i], "--unintegrate")) undo = true;
  }
  if (undo) { integrate_shortcut(exe, true, info.flags); exit(0); }
  integrate_shortcut(exe, false, info.flags);
  if (only_integrate) exit(0);

  /* as pastas do caminho padrão: saves e configurações em %APPDATA%\<DIR> (a mesma de SDL_GetPrefPath, o ~/.local/share/<DIR> do Linux); a pasta
   * %LOCALAPPDATA%\<DIR> é só onde versões anteriores extraíam a ROM (o packrun.c apaga o que sobrou). Com data_dir no trailer (pasta escolhida no launcher) nada disso é usado. */
  char data[1200] = "", romd[1200] = "";
  if (!info.data_dir[0]) {
    char ad[1100], la[1100];
    env_utf8(L"APPDATA", ad, sizeof ad);
    env_utf8(L"LOCALAPPDATA", la, sizeof la);
    if (!ad[0]) fail("Não foi possível achar a pasta %%APPDATA%%.");
    if (!la[0] && strcmp(info.ext, "3ds")) fail("Não foi possível achar a pasta %%LOCALAPPDATA%%.");
    snprintf(data, sizeof data, "%s\\%s", ad, GAME_DIR);
    snprintf(romd, sizeof romd, "%s\\%s", la, GAME_DIR);
  }
  PackEnv env = {exe, data, romd, GAME_ID, GAME_NAME};
  if (pack_run(&env, argc, argv, NULL, err, sizeof err) != 0) fail("%s", err);
}
#endif
