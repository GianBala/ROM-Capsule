/* frames_poke ROM --save ARQ --frames N [--press F:BOTÃO[:DUR]]... [--shot F:ARQ.ppm]... [--poke F:ENDEREÇO:VALOR]... [--setbit F:ENDEREÇO:BIT]... [--peek F:ENDEREÇO:N]... [--gravar]
 * Como o frames_ours (1 quadro por quadro mesmo com o LCD desligado), e mais: escreve na RAM do jogo no começo do quadro F (--poke grava um byte, --setbit liga um bit; ENDEREÇO em
 * hexadecimal, 0xC000 a 0xDFFF como a CPU vê, ou 0x10000 + banco * 0x1000 + deslocamento para o índice cru da RAM de trabalho, banco 0 a 7 no Color), imprime bytes da RAM depois do quadro F
 * (--peek, até 160) e, com --gravar, grava o save no fim (gb_save, na cópia dada em --save).
 * Serve para montar saves de teste que o jogo não deixa montar sozinho (por exemplo, ligar um evento ou disparar o aviso de voo do próprio jogo) e depois salvá-los pelo menu, como em
 * qualquer jogo. Só ferramenta: não faz parte do produto. Compile com -DFR_DMG para o motor do Game Boy original e com -Wl,--wrap=time. NUNCA aponte --save para um save real. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
#include "gb.h"
#include <time.h>
#ifdef _WIN32
#define setenv(k, v, o) _putenv_s(k, v)
#endif
static GB g;
time_t __wrap_time(time_t *t) { if (t) *t = 1700000000; return 1700000000; }
typedef struct { int f, hold, mask; } Press;
typedef struct { int f; const char *path; } Shot;
typedef struct { int f, addr, val, op; } Poke; /* op 0 = grava, 1 = liga o bit `val` */
typedef struct { int f, addr, n; } Peek;
/* Endereço de trabalho: 0xC000 a 0xDFFF é o que a CPU vê (nos motores com bancos, o D000 a DFFF é o banco 1); 0x10000 + banco * 0x1000 + deslocamento é o índice cru da RAM de trabalho (banco 0 a 7),
 * para achar dados da segunda geração, que o Color põe em outros bancos. */
static uint8_t *wp(int addr) { return addr >= 0x10000 ? &g.wram[addr - 0x10000] : &g.wram[addr - 0xC000]; }
static int keymask(const char *n) { static const struct { const char *n; int m; } K[] = {{"a", JOY_A}, {"b", JOY_B}, {"select", JOY_SELECT}, {"start", JOY_START}, {"right", JOY_RIGHT}, {"left", JOY_LEFT}, {"up", JOY_UP}, {"down", JOY_DOWN}};
  for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (!strcmp(K[i].n, n)) return K[i].m; return 0; }
int main(int argc, char **argv) {
  setenv("POKE_DMG_GRAY", "1", 1);
  const char *rom = argv[1], *save = NULL; int frames = 0, np = 0, ns = 0, nk = 0, ne = 0, gravar = 0;
  static Press press[1024]; static Shot shot[256]; static Poke poke[1024]; static Peek peek[160];
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--save")) save = argv[++i]; else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--gravar")) gravar = 1;
    else if (!strcmp(argv[i], "--press")) { char name[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h); press[np++] = (Press){f, h, keymask(name)}; }
    else if (!strcmp(argv[i], "--shot")) { char *a = argv[++i], *c = strchr(a, ':'); *c = 0; shot[ns++] = (Shot){atoi(a), c + 1}; }
    else if (!strcmp(argv[i], "--poke") || !strcmp(argv[i], "--setbit")) { int op = argv[i][2] == 's'; int f, ad, v; sscanf(argv[++i], "%d:%x:%x", &f, &ad, &v); poke[nk++] = (Poke){f, ad, v, op}; }
    else if (!strcmp(argv[i], "--peek")) { int f, ad, n; sscanf(argv[++i], "%d:%x:%d", &f, &ad, &n); peek[ne++] = (Peek){f, ad, n}; }
  }
  if (!gb_load(&g, rom, save)) return 2;
  for (int frame = 0; frame < frames; frame++) {
    int keys = 0; for (int i = 0; i < np; i++) if (frame >= press[i].f && frame < press[i].f + press[i].hold) keys |= press[i].mask;
    for (int b = 0; b < 8; b++) { int m = 1 << b; if (((keys ^ g.joy) & m)) gb_set_joy(&g, m, keys & m); }
    for (int i = 0; i < nk; i++) if (poke[i].f == frame && ((poke[i].addr >= 0xC000 && poke[i].addr < 0xE000) || (poke[i].addr >= 0x10000 && poke[i].addr < 0x18000))) {
      uint8_t *p = wp(poke[i].addr); if (poke[i].op) *p |= (uint8_t)(1 << poke[i].val); else *p = (uint8_t)poke[i].val; }
    g.frame_ready = false; g.frame_cycles = 0;
#ifdef FR_DMG
    while (!g.frame_ready && g.frame_cycles < T_PER_FRAME) cpu_step(&g);
#else
    while (!g.frame_ready && g.frame_cycles < T_PER_FRAME) gb_step(&g);
#endif
    g.apu.nbuf = 0;
    for (int i = 0; i < ne; i++) if (peek[i].f == frame) { printf("quadro %d @%04X:", frame, peek[i].addr); for (int k = 0; k < peek[i].n; k++) printf(" %02X", wp(peek[i].addr)[k]); printf("%c", 10); }
    for (int i = 0; i < ns; i++) if (shot[i].f == frame) { FILE *f = fopen(shot[i].path, "wb"); fprintf(f, "P6%c160 144%c255%c", 10, 10, 10); for (int p = 0; p < 160 * 144; p++) { uint32_t c = g.fb[p]; fputc(c >> 16, f); fputc(c >> 8, f); fputc(c, f); } fclose(f); }
  }
  if (gravar) gb_save(&g);
  return 0;
}
