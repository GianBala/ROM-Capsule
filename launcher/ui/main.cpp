// O launcher do ROM Capsule: janela SDL3 + Dear ImGui. A lógica está em app.cpp, o desenho em view.cpp; este arquivo só abre a janela, carrega as fontes embutidas
// e roda o laço de eventos.
//   --selftest PASTA       autoteste sem janela (ver selftest.hpp); sai com 0 se tudo passou
//   --screenshots PASTA    o mesmo, gravando as capturas de tela em PASTA
//   --frames N             sai depois de N quadros (teste de fumaça da janela de verdade)
//   --capturar ARQ.png     abre a janela de verdade, grava o que o renderizador desenhou (20 quadros) e sai
//   --abrir-pasta DIR      abre a pasta no gerenciador de arquivos e sai com 0 (diagnóstico do "Explorar arquivos")
//   --navegador-interno    usa sempre o navegador de arquivos do próprio launcher (em vez do diálogo do sistema)
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "app.hpp"
#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"
#include "fonts.hpp"
#include "imgui.h"
#include "openfolder.hpp"
#include "selftest.hpp"
#include "theme.hpp"
#include "view.hpp"

int main(int argc, char **argv) {
  const char *selftest = nullptr;
  bool shots = false, builtin = false;
  int max_frames = 0, nframes = 0;
  const char *capturar = nullptr;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--selftest") && i + 1 < argc) selftest = argv[++i];
    else if (!strcmp(argv[i], "--screenshots") && i + 1 < argc) { selftest = argv[++i]; shots = true; }
    else if (!strcmp(argv[i], "--navegador-interno")) builtin = true;
    else if (!strcmp(argv[i], "--frames") && i + 1 < argc) max_frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--capturar") && i + 1 < argc) { capturar = argv[++i]; if (!max_frames) max_frames = 20; }
  }
  if (selftest) return run_selftest(selftest, shots);
  for (int i = 1; i + 1 < argc; i++)
    if (!strcmp(argv[i], "--abrir-pasta")) return open_folder(argv[i + 1]) ? 0 : 1;  // diagnóstico do "Explorar arquivos": abre a pasta e sai

  SDL_SetHint(SDL_HINT_APP_NAME, "ROM Capsule");
  SDL_SetHint(SDL_HINT_APP_ID, "rom-capsule-launcher");  // a classe da janela no X11 e o app_id no Wayland: casam com o StartupWMClass do .desktop
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    fprintf(stderr, "SDL_Init falhou: %s\n", SDL_GetError());
    return 1;
  }
  float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
  if (scale < 0.5f) scale = 1.0f;
  SDL_Window *win = SDL_CreateWindow("ROM Capsule", (int)(1320 * scale), (int)(780 * scale), SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!win) {
    fprintf(stderr, "SDL_CreateWindow falhou: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetWindowMinimumSize(win, (int)(1080 * scale), (int)(660 * scale));
  SDL_Renderer *ren = SDL_CreateRenderer(win, nullptr);
  if (!ren) {
    fprintf(stderr, "SDL_CreateRenderer falhou: %s\n", SDL_GetError());
    return 1;
  }
  SDL_SetRenderVSync(ren, 1);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  ImGui_ImplSDL3_InitForSDLRenderer(win, ren);
  ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual, nullptr, 0);  // quem lê o controle é a View (pad.hpp)
  ImGui_ImplSDLRenderer3_Init(ren);
  load_fonts(true);
  theme_apply(false, scale);

  int draw_left = 3;
  {  // o App e a View (que guarda texturas do renderizador) morrem antes do renderizador
  App app;
  char err[400] = "";
  if (!app.init(err, sizeof err)) {
    std::string m = std::string("O launcher está incompleto ou corrompido: ") + err;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ROM Capsule", m.c_str(), win);
  }
  app.window_hook = [&](bool minimize) { if (minimize) SDL_MinimizeWindow(win); else if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) SDL_RestoreWindow(win); };  // já de volta à tela, por quem o usa: restaurar desfaria a janela maximizada
  app.changed = [&] { draw_left = 3; };
  View view(app, win, ren);
  view.force_builtin = builtin;
  if (SDL_Surface *ic = view.window_icon()) { SDL_SetWindowIcon(win, ic); SDL_DestroySurface(ic); }

  bool running = true, pad_started = false;
  Uint64 drawn = 0;
  while (running) {
    SDL_Event ev;
    bool got;
    if (max_frames) draw_left = 3;
    bool idle = draw_left <= 0 && !view.animating();
    if (idle && !pad_started) { pad_started = true; view.pad.init(); }  // só com a janela já desenhada: procurar os controles não pode atrasar a abertura
    if (idle) got = SDL_WaitEventTimeout(&ev, view.pad.present() ? 16 : app.waiting_window() ? 50 : 200);  // parado: dorme, mas acorda para os perfis, os avisos e o controle
    else got = SDL_PollEvent(&ev);
    while (got) {
      ImGui_ImplSDL3_ProcessEvent(&ev);
      switch (ev.type) {
        case SDL_EVENT_QUIT: running = false; break;
        case SDL_EVENT_KEY_DOWN: view.on_key(); break;
        case SDL_EVENT_DROP_BEGIN: view.on_drop_begin(); break;
        case SDL_EVENT_DROP_COMPLETE: view.on_drop_end(); break;
        case SDL_EVENT_DROP_FILE: if (ev.drop.data) view.on_drop(ev.drop.data); break;
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: theme_apply(theme().dark, SDL_GetWindowDisplayScale(win)); break;
        default: break;
      }
      draw_left = 3;
      got = SDL_PollEvent(&ev);
    }
    if (view.pad.update((SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS) != 0)) draw_left = 3;
    if (idle && draw_left <= 0 && SDL_GetTicks() - drawn < (app.waiting_window() ? 40 : 190)) continue;  // só acordou para ler o controle
    drawn = SDL_GetTicks();
    app.poll((double)drawn / 1000.0);
    if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) { SDL_Delay(100); continue; }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    view.pad_frame();
    ImGui::NewFrame();
    view.frame();
    ImGui::Render();
    SDL_SetRenderDrawColor(ren, 20, 24, 32, 255);
    SDL_RenderClear(ren);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), ren);
    if (capturar && nframes + 1 >= max_frames) save_renderer_png(ren, capturar);  // o último quadro, como o usuário o vê
    SDL_RenderPresent(ren);
    draw_left--;
    if (max_frames && ++nframes >= max_frames) running = false;
  }
  app.save_state();
  if (app.opening()) SDL_HideWindow(win);  // o App espera o jogo pedido abrir antes de sair
  }
  ImGui_ImplSDLRenderer3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
