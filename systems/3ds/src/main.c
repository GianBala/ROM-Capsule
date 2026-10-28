/* Linha de comando do 3DS. Rodada 1 do motor: só o modo sem janela (--headless); a janela chega com o frontend (fase 6) e a imagem com a GPU (fase 4).
 * As opções que os scripts de empacotamento e de teste passam aos outros sistemas (--save, --config, --perfil, --scale, --clock) são aceitas e
 * ainda não têm efeito, para o AppImage e o .exe abrirem sem erro de uso. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "frontend.h"
#include "game.h"
#include "n3ds.h"
#include "winpack.h"

static void usage(void) {
  fprintf(stderr,
          "uso: %s <rom.3ds> [--headless] [--frames N] [--trace] [--press F:botao[:H]]\n"
          "  --headless: roda sem janela (por enquanto é o único modo: o motor ainda não tem GPU nem som)\n"
          "  --trace: imprime cada pedido de serviço do sistema\n"
          "  --save, --config, --perfil, --scale, --clock: aceitas, sem efeito nesta etapa\n",
          GAME_BIN);
}

int main(int argc, char **argv) {
#ifdef _WIN32
  winpack_init(&argc, &argv);
#endif
  const char *rom = NULL;
  int frames = 0;
  bool hl = false, trace = false;
  struct { int frame, hold; uint32_t mask; } press[256];
  int np = 0;
  for (int i = 1; i < argc; i++) {
    const char *a = argv[i];
    if (!strcmp(a, "--headless")) hl = true;
    else if (!strcmp(a, "--trace")) trace = true;
    else if (!strcmp(a, "--frames") && i + 1 < argc) frames = atoi(argv[++i]);
    else if ((!strcmp(a, "--save") || !strcmp(a, "--config") || !strcmp(a, "--perfil") || !strcmp(a, "--scale") || !strcmp(a, "--clock")) && i + 1 < argc) i++;
    else if (!strcmp(a, "--press") && i + 1 < argc && np < 256) {
      int f = 0, h = 5;
      char name[16] = {0};
      if (sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h) < 2) { usage(); return 2; }
      Buttons m = button_by_name(name);
      if (!m) { fprintf(stderr, "botão desconhecido: %s\n", name); return 2; }
      press[np].frame = f; press[np].hold = h; press[np].mask = m; np++;
    } else if (!strcmp(a, "--shot") && i + 1 < argc) {
      fprintf(stderr, "--shot: o motor do 3DS ainda não gera imagem (a GPU é a fase 4)\n");
      return 2;
    } else if (a[0] != '-' && !rom) rom = a;
    else { usage(); return 2; }
  }
  if (!rom) { usage(); return 2; }
  if (!hl) { fprintf(stderr, "%s: a janela do 3DS ainda não existe (fase 6); use --headless\n", GAME_NAME); return 1; }

  static N3DS n;
  char err[300] = "";
  if (!n3ds_init(&n)) { fprintf(stderr, "sem memória\n"); return 1; }
  n.trace_services = trace;
  if (!n3ds_load(&n, rom, err, sizeof err)) { fprintf(stderr, "error: %s: %s\n", rom, err); n3ds_free(&n); return 1; }
  uint32_t keys = 0;
  for (int f = 0; f < frames && !n.exited; f++) {
    for (int i = 0; i < np; i++) {
      if (f == press[i].frame) keys |= press[i].mask;
      if (f == press[i].frame + press[i].hold) keys &= ~press[i].mask;
    }
    n3ds_set_keys(&n, keys);
    n3ds_run_frame(&n);
  }
  uint32_t pc = n.thread[0].used ? n.thread[0].cpu.r[15] : 0;
  fprintf(stderr, "ran %llu frames, pc=%08X exited=%d\n", (unsigned long long)n.frames, pc, n.exited ? 1 : 0);
  int rc = 0;
  if (n.warn[0]) { fprintf(stderr, "%s\n", n.warn); rc = 1; }
  n3ds_free(&n);
  return rc;
}
