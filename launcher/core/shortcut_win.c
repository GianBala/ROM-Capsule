#ifdef _WIN32
#include <objbase.h>
#include <shlobj.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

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

static int wide(const char *s, wchar_t *w, int n) { return MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n); }
static int narrow(const wchar_t *w, char *s, size_t n) { return WideCharToMultiByte(CP_UTF8, 0, w, -1, s, (int)n, NULL, NULL); }

/* o IPersistFile exige caminho absoluto (e um atalho com alvo relativo não serve): completa relativo a partir da pasta atual */
static int absolute(const wchar_t *in, wchar_t *out, DWORD n) {
  DWORD r = GetFullPathNameW(in, n, out, NULL);
  return r > 0 && r < n;
}

/* COM pode já estar iniciado pela SDL com outro modelo: RPC_E_CHANGED_MODE é aceitável, só não se desfaz o que não se fez */
static int com_init(void) {
  HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
  if (hr == RPC_E_CHANGED_MODE) return 0;
  return SUCCEEDED(hr) ? 1 : -1;
}

int pkn_shortcut_create(const PknShortcut *s, PknShortcutWhere where, char *out_path, size_t n, char *err, size_t errn) {
  char dir[1500];
  if (where == PKN_SC_FOLDER) {
    if (!s->dir || !*s->dir || snprintf(dir, sizeof dir, "%s", s->dir) >= (int)sizeof dir) { seterr(err, errn, PKN_T("falta a pasta do atalho", "the shortcut folder is missing")); return -1; }
  } else if ((where == PKN_SC_DESKTOP ? pkn_path_desktop_dir(dir, sizeof dir) : pkn_path_menu_dir(dir, sizeof dir)) != 0) {
    seterr(err, errn, PKN_T("não foi possível achar a pasta do atalho (%s)", "could not find the shortcut folder (%s)"), where == PKN_SC_DESKTOP ? PKN_T("área de trabalho", "desktop") : PKN_T("menu Iniciar", "Start menu"));
    return -1;
  }
  if (pkn_mkdir_p(dir) != 0) { seterr(err, errn, PKN_T("não foi possível criar a pasta %s", "could not create the folder %s"), dir); return -1; }
  char lnk[1800];
  snprintf(lnk, sizeof lnk, "%s\\%s.lnk", dir, s->name);
  wchar_t wl0[1800], we0[1500], wl[1800], we[1500], wa[512], wd[512], wdir[1500];
  wide(lnk, wl0, 1800);
  wide(s->exe, we0, 1500);
  if (!absolute(wl0, wl, 1800) || !absolute(we0, we, 1500)) { seterr(err, errn, PKN_T("caminho do atalho longo demais", "shortcut path too long")); return -1; }
  wide(s->args ? s->args : "", wa, 512);
  wide(s->comment ? s->comment : s->name, wd, 512);
  wcscpy(wdir, we);
  wchar_t *cut = wcsrchr(wdir, L'\\');
  if (!cut) cut = wcsrchr(wdir, L'/');
  if (cut) *cut = 0;

  int ci = com_init();
  if (ci < 0) { seterr(err, errn, PKN_T("não foi possível iniciar o COM do Windows", "could not start Windows COM")); return -1; }
  IShellLinkW *sl = NULL;
  IPersistFile *pf = NULL;
  int rc = -1;
  if (SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&sl)) &&
      SUCCEEDED(sl->lpVtbl->QueryInterface(sl, &IID_IPersistFile, (void **)&pf))) {
    sl->lpVtbl->SetPath(sl, we);
    sl->lpVtbl->SetArguments(sl, wa);
    sl->lpVtbl->SetDescription(sl, wd);
    sl->lpVtbl->SetIconLocation(sl, we, 0); /* o ícone do próprio .exe (recurso embutido pelo winres.sh) */
    sl->lpVtbl->SetWorkingDirectory(sl, wdir);
    if (SUCCEEDED(pf->lpVtbl->Save(pf, wl, TRUE))) rc = 0;
    else seterr(err, errn, PKN_T("não foi possível gravar o atalho %s", "could not write the shortcut %s"), lnk);
  } else seterr(err, errn, PKN_T("não foi possível criar o atalho (COM)", "could not create the shortcut (COM)"));
  if (pf) pf->lpVtbl->Release(pf);
  if (sl) sl->lpVtbl->Release(sl);
  if (ci > 0) CoUninitialize();
  if (rc == 0 && out_path) snprintf(out_path, n, "%s", lnk);
  return rc;
}

int pkn_shortcut_remove(const char *path) {
  wchar_t w[1800];
  if (!wide(path, w, 1800)) return -1;
  if (DeleteFileW(w)) return 0;
  return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND ? 0 : -1;
}

int pkn_shortcut_read(const char *path, char *target, size_t tn, char *args, size_t an) {
  wchar_t wl0[1800], wl[1800], t[1500], a[512];
  wide(path, wl0, 1800);
  if (!absolute(wl0, wl, 1800)) return -1;
  int ci = com_init();
  if (ci < 0) return -1;
  IShellLinkW *sl = NULL;
  IPersistFile *pf = NULL;
  int rc = -1;
  if (SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&sl)) &&
      SUCCEEDED(sl->lpVtbl->QueryInterface(sl, &IID_IPersistFile, (void **)&pf)) && SUCCEEDED(pf->lpVtbl->Load(pf, wl, STGM_READ))) {
    t[0] = a[0] = 0;
    sl->lpVtbl->GetPath(sl, t, 1500, NULL, 0);
    sl->lpVtbl->GetArguments(sl, a, 512);
    if (narrow(t, target, tn) && narrow(a, args, an)) rc = 0;
  }
  if (pf) pf->lpVtbl->Release(pf);
  if (sl) sl->lpVtbl->Release(sl);
  if (ci > 0) CoUninitialize();
  return rc;
}
#endif
