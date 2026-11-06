/* rast_ours ROM FAMÍLIA SEMENTE0 N SAÍDA: estado de vídeo da semente + programa raster (rastprog.h) no nosso motor; grava o quadro em SAÍDA/o_<semente>.ppm.
 * Variáveis: RASA (endereço, hex), RASK (multiplicador da linha), RASM (máscara), RASC (bits fixos), RASX (ciclos depois do começo de cada linha), RASWORD=1 (escrita de palavra). */
#include <stdio.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gba.h"
#include "ppufuzz.h"
#include "rastprog.h"
static GBA g;
void __real_ppu_render_line(GBA *g, int y);
static int trace;
/* RASTRACE=1: imprime (compile com -Wl,--wrap=ppu_render_line) o ponto de referência de BG2 antes de cada linha do último quadro */
void __wrap_ppu_render_line(GBA *g, int y) { if (trace) fprintf(stderr, "T %d %d %d\n", y, g->ref_x[0], g->ref_y[0]); __real_ppu_render_line(g, y); }
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) bus_write32(&g, a, v); else if (sz == 2) bus_write16(&g, a, (uint16_t)v); else bus_write8(&g, a, (uint8_t)v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  uint32_t addr = getenv("RASA") ? strtoul(getenv("RASA"), 0, 16) : 0x04000010, k = getenv("RASK") ? atoi(getenv("RASK")) : 4, x = getenv("RASX") ? atoi(getenv("RASX")) : 0;
  uint32_t m = getenv("RASM") ? strtoul(getenv("RASM"), 0, 0) : 0xFFFFFFFFu, c0 = getenv("RASC") ? strtoul(getenv("RASC"), 0, 0) : 0;
  uint32_t code[64]; int nw = rast_prog(code, getenv("RASWORD") ? RAST_WORD : 0);
  for (unsigned s = s0; s < s0 + n; s++) {
    memset(&g, 0, sizeof g);
    if (!gba_load(&g, rom, PN_TMP "rast_ours.sav")) return 2;
    for (int i = 0; i < 4; i++) { gba_run_frame(&g); g.apu.nbuf = 0; }
    ppufuzz(s, fam, emit, NULL);
    for (int i = 0; i < 16; i++) bus_write32(&g, 0x03000000 + 4 * i, 0xE1A00000); /* trenó de NOPs: partir 'ph' ciclos mais cedo muda a fase do laço em relação à linha */
    for (int i = 0; i < nw; i++) bus_write32(&g, 0x03000040 + 4 * i, code[i]);
    bus_write32(&g, RAST_PARAMS, addr); bus_write32(&g, RAST_PARAMS + 4, k); bus_write32(&g, RAST_PARAMS + 8, x);
    bus_write32(&g, RAST_PARAMS + 12, m); bus_write32(&g, RAST_PARAMS + 16, c0);
    cpu_set_cpsr(&g, 0x1F | 0xC0); for (int i = 0; i < 15; i++) g.r[i] = 0;
    g.pc = 0x03000040 - 4 * (getenv("RASPH_O") ? atoi(getenv("RASPH_O")) : 0); g.branched = false; g.halted = false; g.retry = false; g.extra_cycles = 0;
    for (int i = 0; i < 3; i++) { trace = getenv("RASTRACE") && i == 2; gba_run_frame(&g); g.apu.nbuf = 0; }
    char p[1024]; snprintf(p, sizeof p, "%s/o_%u.ppm", out, s); FILE *f = fopen(p, "wb"); fprintf(f, "P6\n240 160\n255\n");
    for (int i = 0; i < 240 * 160; i++) { uint32_t c = g.fb[i]; fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f); }
    fclose(f); gba_free(&g);
  }
  return 0;
}
