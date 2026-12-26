#include "lang.h"
#include "spawn.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>

struct PknProc { HANDLE h; DWORD pid; };

static void seterr(char *err, size_t n, const char *fmt, ...) {
  if (!err || !n) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, n, fmt, ap);
  va_end(ap);
}

static wchar_t *widen(const char *s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
  if (n <= 0) return NULL;
  wchar_t *w = malloc((size_t)n * sizeof *w);
  if (w) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
  return w;
}

/* uma linha de comando que o CommandLineToArgvW (e o CRT do motor) lê de volta nos mesmos argumentos: aspas em volta se houver espaço ou aspas, e barras invertidas
 * dobradas só quando vêm antes de aspas */
static void append_arg(wchar_t **buf, size_t *len, size_t *cap, const wchar_t *a) {
  size_t need = wcslen(a) * 2 + 4;
  if (*len + need >= *cap) { *cap = (*len + need) * 2; *buf = realloc(*buf, *cap * sizeof **buf); }
  wchar_t *o = *buf + *len;
  int quote = !*a || wcspbrk(a, L" \t\n\v\"") != NULL;
  if (*len) *o++ = L' ';
  if (quote) *o++ = L'"';
  for (const wchar_t *p = a;; p++) {
    size_t bs = 0;
    while (*p == L'\\') { bs++; p++; }
    if (!*p) { for (size_t i = 0; i < bs * (quote ? 2 : 1); i++) *o++ = L'\\'; break; }
    if (*p == L'"') { for (size_t i = 0; i < bs * 2 + 1; i++) *o++ = L'\\'; *o++ = L'"'; }
    else { for (size_t i = 0; i < bs; i++) *o++ = L'\\'; *o++ = *p; }
  }
  if (quote) *o++ = L'"';
  *o = 0;
  *len = (size_t)(o - *buf);
}

PknProc *pkn_spawn(const char *exe, const char *const *args, const char *workdir, char *err, size_t errn) {
  wchar_t *wexe = widen(exe), *wdir = workdir ? widen(workdir) : NULL;
  size_t len = 0, cap = 256;
  wchar_t *cmd = malloc(cap * sizeof *cmd);
  if (!wexe || !cmd) { seterr(err, errn, PKN_T("sem memória", "out of memory")); free(wexe); free(wdir); free(cmd); return NULL; }
  cmd[0] = 0;
  append_arg(&cmd, &len, &cap, wexe);
  for (; args && *args; args++) {
    wchar_t *wa = widen(*args);
    if (!wa) continue;
    append_arg(&cmd, &len, &cap, wa);
    free(wa);
  }
  STARTUPINFOW si;
  PROCESS_INFORMATION pi;
  memset(&si, 0, sizeof si);
  si.cb = sizeof si;
  BOOL ok = CreateProcessW(wexe, cmd, NULL, NULL, FALSE, DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP, NULL, wdir, &si, &pi);
  DWORD le = GetLastError();
  free(wexe); free(wdir); free(cmd);
  if (!ok) { seterr(err, errn, PKN_T("não foi possível abrir o jogo (erro %lu do Windows)", "could not open the game (Windows error %lu)"), (unsigned long)le); return NULL; }
  CloseHandle(pi.hThread);
  AllowSetForegroundWindow(pi.dwProcessId); /* a janela dele pode vir para a frente mesmo que a deste programa já tenha saído */
  PknProc *p = malloc(sizeof *p);
  p->h = pi.hProcess; p->pid = pi.dwProcessId;
  return p;
}

int pkn_proc_wait(PknProc *p, unsigned timeout_ms, int *exit_code) {
  if (WaitForSingleObject(p->h, timeout_ms) != WAIT_OBJECT_0) return 0;
  DWORD c = 0;
  GetExitCodeProcess(p->h, &c);
  if (exit_code) *exit_code = (int)c;
  return 1;
}
void pkn_proc_kill(PknProc *p) { TerminateProcess(p->h, 1); }
long pkn_proc_pid(const PknProc *p) { return (long)p->pid; }
void pkn_proc_close(PknProc *p) { if (p) { CloseHandle(p->h); free(p); } }
void pkn_reap(void) {}

typedef struct { DWORD pid; HWND h; } Find;
static BOOL CALLBACK find_window(HWND h, LPARAM l) {
  Find *f = (Find *)l;
  DWORD pid = 0;
  GetWindowThreadProcessId(h, &pid);
  if (pid != f->pid || !IsWindowVisible(h)) return TRUE;
  f->h = h;
  return FALSE; /* a ordem é a da tela: a primeira é a de cima */
}

int pkn_procs_front(PknProc *const *p, int n) {
  DWORD front = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &front);
  int ours = !front || front == GetCurrentProcessId();
  for (int i = 0; i < n; i++) {
    Find f = {p[i]->pid, NULL};
    EnumWindows(find_window, (LPARAM)&f);
    if (!f.h) return 0;
    if (p[i]->pid == front) ours = n > 1; /* sozinho, já está na frente */
  }
  for (int i = n - 1; ours && i >= 0; i--) {
    Find f = {p[i]->pid, NULL};
    EnumWindows(find_window, (LPARAM)&f);
    if (f.h) SetForegroundWindow(f.h);
  }
  return 1;
}

#else /* Linux */
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

struct PknProc { pid_t pid; int done, code; };

static void seterr(char *err, size_t n, const char *fmt, ...) {
  if (!err || !n) return;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(err, n, fmt, ap);
  va_end(ap);
}

#define MAX_ORFAOS 64
static pid_t g_orfaos[MAX_ORFAOS];
static int g_norfaos;

PknProc *pkn_spawn(const char *exe, const char *const *args, const char *workdir, char *err, size_t errn) {
  size_t n = 0;
  for (const char *const *a = args; a && *a; a++) n++;
  char **argv = malloc((n + 2) * sizeof *argv);
  if (!argv) { seterr(err, errn, PKN_T("sem memória", "out of memory")); return NULL; }
  argv[0] = (char *)exe;
  for (size_t i = 0; i < n; i++) argv[i + 1] = (char *)args[i];
  argv[n + 1] = NULL;
  int fd[2];
  if (pipe(fd) != 0) { free(argv); seterr(err, errn, PKN_T("não foi possível criar o cano de erro", "could not create the error pipe")); return NULL; }
  fcntl(fd[1], F_SETFD, FD_CLOEXEC); /* se o exec der certo, o cano fecha sem escrever nada */
  pid_t pid = fork();
  if (pid < 0) { close(fd[0]); close(fd[1]); free(argv); seterr(err, errn, PKN_T("não foi possível criar o processo", "could not create the process")); return NULL; }
  if (pid == 0) {
    setsid(); /* sessão própria: fechar o launcher (ou o terminal dele) não derruba o jogo */
    int nul = open("/dev/null", O_RDWR);
    if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); if (nul > 2) close(nul); }
    if (workdir && chdir(workdir) != 0) { int e = errno; (void)!write(fd[1], &e, sizeof e); _exit(127); }
    execv(exe, argv);
    int e = errno;
    (void)!write(fd[1], &e, sizeof e);
    _exit(127);
  }
  close(fd[1]);
  int e = 0;
  ssize_t r;
  do r = read(fd[0], &e, sizeof e); while (r < 0 && errno == EINTR);
  close(fd[0]);
  free(argv);
  if (r == (ssize_t)sizeof e) {
    waitpid(pid, NULL, 0);
    seterr(err, errn, PKN_T("não foi possível abrir o jogo (%s)", "could not open the game (%s)"), strerror(e));
    return NULL;
  }
  PknProc *p = calloc(1, sizeof *p);
  p->pid = pid;
  return p;
}

static void poll_proc(PknProc *p) {
  if (p->done) return;
  int st;
  pid_t r = waitpid(p->pid, &st, WNOHANG);
  if (r == p->pid) { p->done = 1; p->code = WIFEXITED(st) ? WEXITSTATUS(st) : 128 + (WIFSIGNALED(st) ? WTERMSIG(st) : 0); }
}

int pkn_proc_wait(PknProc *p, unsigned timeout_ms, int *exit_code) {
  struct timespec ts = {0, 5 * 1000 * 1000};
  for (unsigned waited = 0;; waited += 5) {
    poll_proc(p);
    if (p->done) { if (exit_code) *exit_code = p->code; return 1; }
    if (waited >= timeout_ms) return 0;
    nanosleep(&ts, NULL);
  }
}
int pkn_procs_front(PknProc *const *p, int n) { (void)p; (void)n; return -1; }
void pkn_proc_kill(PknProc *p) { if (!p->done) kill(p->pid, SIGKILL); }
long pkn_proc_pid(const PknProc *p) { return (long)p->pid; }

void pkn_proc_close(PknProc *p) {
  if (!p) return;
  poll_proc(p);
  if (!p->done && g_norfaos < MAX_ORFAOS) g_orfaos[g_norfaos++] = p->pid;
  free(p);
}

void pkn_reap(void) {
  for (int i = 0; i < g_norfaos;) {
    if (waitpid(g_orfaos[i], NULL, WNOHANG) == g_orfaos[i]) g_orfaos[i] = g_orfaos[--g_norfaos]; else i++;
  }
}
#endif
