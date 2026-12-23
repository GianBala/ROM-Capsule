#include "winpump.h"

#ifdef _WIN32
#include <SDL_syswm.h>
#include <windows.h>

enum {
  WM_BACK = WM_APP + 0x2F4D, /* o aviso para devolver a vez ao jogo; wParam = a entrada a que ele se refere */
  BACK_MS = 1,               /* de quanto em quanto tempo ele é mandado enquanto a vez é do laço do Windows */
  TURN_MS = 3,               /* quanto o laço do Windows pode ficar com a vez tratando a fila sem a janela se mover */
  IDLE_MS = 10               /* sem movimento do mouse, de quanto em quanto tempo o laço do Windows recebe a vez (o menu do sistema aberto, por exemplo) */
};

static struct {
  void *game, *pump;      /* as duas fibers: a do laço do jogo (a própria thread) e a do SDL_PumpEvents */
  HWND wnd;
  WNDPROC next;           /* o tratador da SDL */
  bool busy;              /* a fiber dos eventos parou no meio de um SDL_PumpEvents */
  SDL_TimerID back;       /* o temporizador dos avisos: ligado, há (ou pode haver) um laço do Windows em curso */
  bool moving;            /* esse laço é o que move ou redimensiona a janela */
  bool polled;            /* os eventos desta rodada de pump_poll já foram colhidos */
  Uint32 t_in, t_out;     /* quando a fiber dos eventos recebeu e devolveu a vez */
  int entry;              /* o número desta entrada na fiber dos eventos (nunca 0) */
  SDL_atomic_t inside;    /* esse número enquanto a vez é dela, 0 enquanto é do jogo (a thread do temporizador lê) */
  LPARAM key[256];        /* por tecla virtual, a mensagem com que ela foi apertada (0 = solta) */
} P;

static void yield(void) {
  if (GetCurrentFiber() != P.pump || !P.back) return; /* a mensagem veio por outro laço (uma caixa de mensagem aberta pelo jogo), ou o do Windows já acabou */
  SwitchToFiber(P.game);
}

/* Na thread de temporizadores da SDL. O WM_TIMER não serve: vem a cada 10 a 16 ms, e só com a fila vazia; uma mensagem enviada de outra thread passa na frente da fila. */
static Uint32 SDLCALL back_tick(Uint32 ms, void *wnd) {
  int entry = SDL_AtomicGet(&P.inside);
  if (entry) SendNotifyMessageW((HWND)wnd, WM_BACK, (WPARAM)entry, 0);
  return ms;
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

/* Há movimento do mouse (ou tecla) à espera do laço do Windows? */
enum { QS_WAITING = QS_MOUSE | QS_KEY | QS_POSTMESSAGE }; /* não QS_INPUT: ele inclui a entrada bruta (a SDL a usa nos controles), que fica marcada o tempo todo e daria a vez à toa */
static bool input_waiting(void) { return (HIWORD(GetQueueStatus(QS_WAITING)) & QS_WAITING) != 0; }

/* O aviso passa na frente da fila: se chega antes de o laço do Windows tratar o que há nela, espera-se um dos seguintes, senão esta entrada não teria servido para nada. */
static void back(int entry) {
  if (entry != P.entry) return; /* o de uma entrada anterior chegou tarde: a vez já tinha voltado */
  if (input_waiting() && SDL_GetTicks() - P.t_in < TURN_MS) return;
  yield();
}

/* O clique que move ou redimensiona a janela. Nos botões dela e com o botão direito, o Windows roda um laço que só olha o mouse: com a vez devolvida no meio, ele não via o botão ser
 * solto, e fechar, minimizar e o menu do título não respondiam. Ali o jogo espera, até o botão ser solto. */
static bool drags(WPARAM hit) { return hit == HTCAPTION || (hit >= HTLEFT && hit <= HTBOTTOMRIGHT); }

static LRESULT CALLBACK wnd_proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_BACK) { back((int)w); return 0; }
  /* antes de entrar num laço: o do arrasto começa já no botão apertado, meio segundo antes do WM_ENTERSIZEMOVE */
  if ((m == WM_SYSCOMMAND || m == WM_ENTERSIZEMOVE || m == WM_ENTERMENULOOP || (m == WM_NCLBUTTONDOWN && drags(w))) && GetCurrentFiber() == P.pump && !P.back)
    P.back = SDL_AddTimer(BACK_MS, back_tick, h);
  if (m == WM_NCLBUTTONDOWN && w == HTCAPTION && P.back) {
    /* com o botão apertado e o mouse parado, o Windows espera meio segundo para saber se é um clique ou um arrasto, sem tratar mais nada; um movimento, mesmo para o mesmo lugar, encerra a espera */
    POINT p;
    if (GetCursorPos(&p) && ScreenToClient(h, &p)) PostMessageW(h, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(p.x, p.y));
  }
  if (m == WM_KEYDOWN || m == WM_SYSKEYDOWN) P.key[w & 255] = l ? l : 1;
  else if (m == WM_KEYUP || m == WM_SYSKEYUP) P.key[w & 255] = 0;
  if (m == WM_ENTERSIZEMOVE) P.moving = true;
  else if (m == WM_EXITSIZEMOVE) P.moving = false;
  LRESULT r = CallWindowProcW(P.next, h, m, w, l);
  /* a janela já está no lugar novo (o WM_MOVING e o WM_SIZING vêm antes de ela se mover: devolver a vez ali a deixava uma leitura de eventos atrás do mouse) */
  if (m == WM_WINDOWPOSCHANGED && P.moving) yield();
  return r;
}

static void CALLBACK pump_main(void *arg) {
  (void)arg;
  for (;;) {
    SDL_PumpEvents();
    if (P.back) { SDL_RemoveTimer(P.back); P.back = 0; P.moving = false; release_keys(); }
    P.busy = false;
    SwitchToFiber(P.game);
  }
}

static void enter(void) {
  P.busy = true;
  if (++P.entry <= 0) P.entry = 1;
  P.t_in = SDL_GetTicks();
  SDL_AtomicSet(&P.inside, P.entry);
  SwitchToFiber(P.pump);
  SDL_AtomicSet(&P.inside, 0);
  P.t_out = SDL_GetTicks();
}

static void pump(void) {
  if (!P.busy) { enter(); if (!P.busy) return; }
  /* sem nada a tratar, o laço do Windows só devolve a vez no aviso seguinte (até uns 2 ms): não a cada quadro, para não segurar o turbo */
  else if (input_waiting() || SDL_GetTicks() - P.t_out >= IDLE_MS) enter();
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

void pump_tick(void) {
  if (P.busy && GetCurrentFiber() == P.game && SDL_GetTicks() != P.t_out && input_waiting()) enter();
}

void pump_wait(Uint32 ms) {
  if (!P.busy || GetCurrentFiber() != P.game) { SDL_Delay(ms); return; }
  Uint64 f = SDL_GetPerformanceFrequency(), end = SDL_GetPerformanceCounter() + f * ms / 1000, now;
  while (P.busy && (now = SDL_GetPerformanceCounter()) < end) {
    DWORD left = (DWORD)((end - now) * 1000 / f);
    if (MsgWaitForMultipleObjectsEx(0, NULL, left ? left : 1, QS_WAITING, MWMO_INPUTAVAILABLE) != WAIT_OBJECT_0) break;
    enter();
  }
}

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
  if (P.back) SDL_RemoveTimer(P.back);
  P.back = 0;
  DeleteFiber(P.pump);
  P.pump = NULL;
  ConvertFiberToThread();
  P.game = NULL;
}
#else
typedef int winpump_vazio; /* fora do Windows não há o que fazer (winpump.h) */
#endif
