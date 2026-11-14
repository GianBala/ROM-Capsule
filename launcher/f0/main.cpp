// F0 do launcher: teste de viabilidade. Uma janela SDL3 + Dear ImGui com "Escolher ROM" e "Escolher pasta" (diálogos nativos), tudo estático.
// É descartável: a interface de verdade vem na F6 (launcher/ui/). Serve para provar, em cada sistema, que:
//   1. o executável abre sem nada instalado (só as bibliotecas que todo Windows 10+ ou desktop Linux tem);
//   2. o SDL3 abre o diálogo de arquivos nativo (Windows: IFileDialog; Linux: portal XDG, reserva zenity) e devolve o caminho com acentos;
//   3. quanto pesa o arquivo único.
// Opções de linha de comando (para testar sem apertar nada): --frames N (sai depois de N quadros), --testar-dialogo (pede o diálogo de arquivo e
// registra se o SDL conseguiu abri-lo), --testar-pasta (idem para a pasta). O resultado vai para f0.log na pasta atual (o executável de janela não tem terminal).
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include "imgui.h"
#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"

namespace {

struct Escolha {
  std::mutex m;
  std::string rom, pasta, aviso;
  bool rom_aberto = false, pasta_aberto = false;  // um diálogo por vez de cada tipo
  bool dialogo_respondeu_na_hora = false;
};
Escolha g_esc;
FILE *g_log = nullptr;

void log(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  if (g_log) { vfprintf(g_log, fmt, ap); fputc('\n', g_log); fflush(g_log); }
  va_end(ap);
}

// o SDL chama isto de outra thread quando o usuário escolhe, cancela ou quando não há diálogo disponível (lista nula)
void SDLCALL ao_escolher(void *usr, const char *const *lista, int /*filtro*/) {
  bool e_rom = usr != nullptr;
  std::lock_guard<std::mutex> l(g_esc.m);
  (e_rom ? g_esc.rom_aberto : g_esc.pasta_aberto) = false;
  if (!lista) {
    g_esc.aviso = std::string("O SDL não conseguiu abrir o diálogo: ") + SDL_GetError();
    log("dialogo %s: ERRO: %s", e_rom ? "rom" : "pasta", SDL_GetError());
    return;
  }
  if (!*lista) { g_esc.aviso = "Cancelado."; log("dialogo %s: cancelado", e_rom ? "rom" : "pasta"); return; }
  (e_rom ? g_esc.rom : g_esc.pasta) = *lista;
  g_esc.aviso.clear();
  log("dialogo %s: escolhido: %s", e_rom ? "rom" : "pasta", *lista);
}

void pedir_rom(SDL_Window *w) {
  {
    std::lock_guard<std::mutex> l(g_esc.m);
    if (g_esc.rom_aberto) return;
    g_esc.rom_aberto = true;
  }
  static const SDL_DialogFileFilter filtros[] = {{"ROMs de Pokémon", "gb;gbc;gba;nds;3ds"}, {"Todos os arquivos", "*"}};
  log("[%llu ms] chamando SDL_ShowOpenFileDialog", (unsigned long long)SDL_GetTicks());
  SDL_ShowOpenFileDialog(ao_escolher, (void *)1, w, filtros, 2, nullptr, false);
  log("[%llu ms] SDL_ShowOpenFileDialog voltou", (unsigned long long)SDL_GetTicks());
}
void pedir_pasta(SDL_Window *w) {
  {
    std::lock_guard<std::mutex> l(g_esc.m);
    if (g_esc.pasta_aberto) return;
    g_esc.pasta_aberto = true;
  }
  log("[%llu ms] chamando SDL_ShowOpenFolderDialog", (unsigned long long)SDL_GetTicks());
  SDL_ShowOpenFolderDialog(ao_escolher, nullptr, w, nullptr, false);
  log("[%llu ms] SDL_ShowOpenFolderDialog voltou", (unsigned long long)SDL_GetTicks());
}

}  // namespace

int main(int argc, char **argv) {
  const Uint64 t0 = SDL_GetTicks();
  int max_frames = 0;
  bool testar_dialogo = false, testar_pasta = false;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--frames") && i + 1 < argc) max_frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--testar-dialogo")) testar_dialogo = true;
    else if (!strcmp(argv[i], "--testar-pasta")) testar_pasta = true;
  }
  g_log = fopen("f0.log", "w");
  log("SDL %d.%d.%d (compilada) / %d (em execucao)", SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION, SDL_GetVersion());
  log("Dear ImGui %s", IMGUI_VERSION);

  if (!SDL_Init(SDL_INIT_VIDEO)) { log("SDL_Init falhou: %s", SDL_GetError()); return 1; }
  log("driver de video: %s", SDL_GetCurrentVideoDriver());

  SDL_Window *win = SDL_CreateWindow("Pokémon Native · F0 (viabilidade)", 900, 560, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!win) { log("SDL_CreateWindow falhou: %s", SDL_GetError()); return 1; }
  SDL_Renderer *ren = SDL_CreateRenderer(win, nullptr);
  if (!ren) { log("SDL_CreateRenderer falhou: %s", SDL_GetError()); return 1; }
  SDL_SetRenderVSync(ren, 1);
  log("renderizador: %s", SDL_GetRendererName(ren));
  const float escala = SDL_GetWindowDisplayScale(win);
  log("escala do monitor: %.2f", escala);

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  ImGui::StyleColorsDark();
  ImGuiStyle &st = ImGui::GetStyle();
  st.FrameRounding = 6.0f;
  st.ScaleAllSizes(escala);
  st.FontScaleDpi = escala;
  ImGui_ImplSDL3_InitForSDLRenderer(win, ren);
  ImGui_ImplSDLRenderer3_Init(ren);

  bool rodando = true;
  int quadros = 0;
  bool pediu_testes = false;
  while (rodando) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      ImGui_ImplSDL3_ProcessEvent(&ev);
      if (ev.type == SDL_EVENT_QUIT) rodando = false;
      if (ev.type == SDL_EVENT_DROP_FILE) { std::lock_guard<std::mutex> l(g_esc.m); g_esc.rom = ev.drop.data; log("solto na janela: %s", ev.drop.data); }
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("F0", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::Text("Launcher Pokemon Native - F0: teste de viabilidade");
    ImGui::Separator();
    ImGui::Text("SDL %d | driver de video: %s | renderizador: %s", SDL_GetVersion(), SDL_GetCurrentVideoDriver(), SDL_GetRendererName(ren));
    ImGui::Spacing();
    if (ImGui::Button("Escolher ROM...")) pedir_rom(win);
    ImGui::SameLine();
    if (ImGui::Button("Escolher pasta...")) pedir_pasta(win);
    {
      std::lock_guard<std::mutex> l(g_esc.m);
      ImGui::Spacing();
      ImGui::TextWrapped("ROM: %s", g_esc.rom.empty() ? "(nenhuma)" : g_esc.rom.c_str());
      ImGui::TextWrapped("Pasta: %s", g_esc.pasta.empty() ? "(nenhuma)" : g_esc.pasta.c_str());
      if (!g_esc.aviso.empty()) ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.3f, 1.0f), "%s", g_esc.aviso.c_str());
    }
    ImGui::Spacing();
    ImGui::TextDisabled("Dica: tambem da para arrastar um arquivo para esta janela. Quadro %d, %.1f FPS", quadros, io.Framerate);
    ImGui::End();

    ImGui::Render();
    SDL_SetRenderDrawColor(ren, 22, 24, 29, 255);
    SDL_RenderClear(ren);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), ren);
    SDL_RenderPresent(ren);

    if (quadros == 0) log("primeiro quadro apos %llu ms", (unsigned long long)(SDL_GetTicks() - t0));
    quadros++;
    if (!pediu_testes && quadros == 5) {
      pediu_testes = true;
      if (testar_dialogo) pedir_rom(win);
      if (testar_pasta) pedir_pasta(win);
    }
    if (max_frames && quadros >= max_frames) rodando = false;
  }

  log("[%llu ms] quadros desenhados: %d (saiu do laco)", (unsigned long long)SDL_GetTicks(), quadros);
  ImGui_ImplSDLRenderer3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
  SDL_DestroyRenderer(ren);
  SDL_DestroyWindow(win);
  log("[%llu ms] chamando SDL_Quit", (unsigned long long)SDL_GetTicks());
  SDL_Quit();
  log("[%llu ms] SDL_Quit voltou", (unsigned long long)SDL_GetTicks());
  if (g_log) fclose(g_log);
  return 0;
}
