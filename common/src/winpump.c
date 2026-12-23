#include "winpump.h"

#ifdef _WIN32
#include <SDL_syswm.h>
#include <windows.h>

enum {
  TIMER_ID = 0x524F4D43,  /* qualquer número que a SDL não use (o dela é um endereço) */
  TIMER_MS = 10,          /* o menor que o Windows aceita */
  SLICE_MS = 3,           /* com a janela em movimento, quanto o laço do Windows roda antes de devolver a vez: um mouse de 1000 Hz não deixa a fila esvaziar, e o temporizador só vem com ela vazia */
  LOST_MS = 100           /* sem sinal do temporizador por este tempo, entra no laço do Windows assim mesmo */
};

static struct {
  void *game, *pump;      /* as duas fibers: a do laço do jogo (a própria thread) e a do SDL_PumpEvents */
  HWND wnd;
  WNDPROC next;           /* o tratador da SDL */
  bool busy;              /* a fiber dos eventos parou no meio de um SDL_PumpEvents */
  bool timer;             /* o temporizador está ligado: há (ou pode haver) um laço do Windows em curso */
  bool polled;            /* os eventos desta rodada de pump_poll já foram colhidos */
  Uint32 t_in, t_out;     /* quando a fiber dos eventos recebeu e devolveu a vez */
  LPARAM key[256];        /* por tecla virtual, a mensagem com que ela foi apertada (0 = solta) */
} P;

static void yield(void) {
  if (GetCurrentFiber() != P.pump || !P.timer) return; /* a mensagem veio por outro laço (uma caixa de mensagem aberta pelo jogo), ou o do Windows já acabou */
  P.t_out = SDL_GetTicks();
  SwitchToFiber(P.game);
}

/* O laço do Windows engole algumas teclas soltas durante o arrasto (as setas, por exemplo), e a SDL as daria por apertadas para sempre: quem não está mais apertada é solta aqui. */
static void release_keys(void) {
  for (int vk = 1; vk < 256; vk++)
    if (P.key[vk] && !(GetAsyncKeyState(vk) & 0x8000)) {
      LPARAM l = P.key[vk] | (LPARAM)0xC0000000;
      P.key[vk] = 0;
      CallWindowProcW(P.next, P.wnd, WM_KEYUP, (WPARAM)vk, l);
    }
}

static LRESULT CALLBACK wnd_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_TIMER && w == TIMER_ID) { yield(); return 0; }
  /* antes de entrar num laço: o do clique começa já no botão apertado, meio segundo antes do WM_ENTERSIZEMOVE */
  if ((m == WM_NCLBUTTONDOWN || m == WM_NCRBUTTONDOWN || m == WM_SYSCOMMAND || m == WM_ENTERSIZEMOVE || m == WM_ENTERMENULOOP) && GetCurrentFiber() == P.pump && !P.timer)
    P.timer = SetTimer(h, TIMER_ID, TIMER_MS, NULL) != 0;
  if (m == WM_NCLBUTTONDOWN && w == HTCAPTION && P.timer) {
    /* com o botão apertado e o mouse parado, o Windows espera meio segundo para saber se é um clique ou um arrasto, sem tratar mais nada; um movimento, mesmo para o mesmo lugar, encerra a espera */
    POINT p;
    if (GetCursorPos(&p) && ScreenToClient(h, &p)) PostMessageW(h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(p.x, p.y));
  }
  if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) P.key[w & 255] = l ? l : 1;
  else if (m == WM_KEYUP || m == WM_SYSKEYUP) P.key[w & 255] = 0;
  LRESULT r = CallWindowProcW(P.next, h, m, w, l);
  if ((m == WM_MOVING || m == WM_SIZING) && SDL_GetTicks() - P.t_in >= SLICE_MS) yield();
  return r;
}

static void CALLBACK pump_main(void *arg) {
  (void)arg;
  for (;;) {
    SDL_PumpEvents();
    if (P.timer) { KillTimer(P.wnd, TIMER_ID); P.timer = false; release_keys(); }
    P.busy = false;
    SwitchToFiber(P.game);
  }
}

static void enter(void) {
  P.busy = true;
  P.t_in = SDL_GetTicks();
  SwitchToFiber(P.pump);
}

static void pump(void) {
  if (!P.busy) { enter(); if (!P.busy) return; }
  /* só entra com o temporizador já vencido, para nunca esperar por ele: o laço do Windows trata o que houver na fila e devolve a vez em seguida */
  else if ((HIWORD(GetQueueStatus(QS_ALLINPUT)) & QS_TIMER) || SDL_GetTicks() - P.t_out >= LOST_MS) enter();
  if (P.busy) { release_keys(); SDL_JoystickUpdate(); } /* a SDL lê os controles no fim do SDL_PumpEvents, que ainda não acabou */
}

bool pump_init(SDL_Window *win) {
  SDL_SysWMinfo info;
  SDL_VERSION(&info.version);
  if (P.game || !SDL_GetWindowWMInfo(win, &info) || info.subsystem != SDL_SYSWM_WINDOWS) return false;
  SDL_memset(&P, 0, sizeof P);
  P.wnd = info.info.win.window;
  P.game = ConvertThreadToFiberEx(NULL, FIBER_FLAG_FLOAT_SWITCH);
  if (!P.game) return false;
  P.pump = CreateFiberEx(0, 1 << 20, FIBER_FLAG_FLOAT_SWITCH, pump_main, NULL);
  if (P.pump) P.next = (WNDPROC)SetWindowLongPtrW(P.wnd, GWLP_WNDPROC, (LONG_PTR)wnd_proc);
  if (P.next) return true;
  if (P.pump) DeleteFiber(P.pump);
  ConvertFiberToThread();
  P.game = P.pump = NULL;
  return false;
}

int pump_poll(SDL_Event *e) {
  if (!P.pump) return SDL_PollEvent(e);
  if (!P.polled) { P.polled = true; pump(); }
  if (SDL_PeepEvents(e, 1, SDL_GETEVENT, SDL_FIRSTEVENT, SDL_LASTEVENT) > 0) return 1;
  P.polled = false;
  return 0;
}

bool pump_held(void) { return P.busy; }

void pump_release(void) {
  for (int i = 0; i < 50 && P.busy && GetCurrentFiber() == P.game; i++) {
    SendMessageW(P.wnd, WM_CANCELMODE, 0, 0);
    enter();
  }
}

void pump_end(void) {
  if (!P.pump) return;
  pump_release();
  SetWindowLongPtrW(P.wnd, GWLP_WNDPROC, (LONG_PTR)P.next);
  if (P.timer) KillTimer(P.wnd, TIMER_ID);
  DeleteFiber(P.pump);
  P.pump = NULL;
  ConvertFiberToThread();
  P.game = NULL;
}
#else
typedef int winpump_vazio; /* fora do Windows não há o que fazer (winpump.h) */
#endif
