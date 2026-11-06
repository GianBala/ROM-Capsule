/* Roda ROMs de teste de terceiros (systems/gbc/scripts/fetch-gbc-tests.sh as baixa para build/gbc-tests/) no motor do Game Boy original, sem janela.
 * O motor só conhece MBC3 e MBC5, então cada ROM é copiada para um arquivo temporário com o tipo de cartucho trocado para MBC3 com RAM.
 * Duas formas de uma ROM dizer o resultado:
 *   FIB   executa LD B,B ao terminar, com B,C,D,E,H,L = 3,5,8,13,21,34 se passou (Mooneye);
 *   SHOT  a tela, depois de certo tempo, tem de ser igual à imagem de referência (hash FNV-1a dos pixels RGB da PNG do autor);
 *   SRAM  o resultado que as ROMs de som de Blargg deixam na RAM do cartucho: A000 = 0 e o texto "Passed" em A004.
 * Uso: gb_roms [--only TEXTO] */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "testcompat.h"

#include "game.h"
#include "../src/gb.h"

typedef enum { FIB, SHOT, SRAM } Kind;
typedef struct {
  const char *path;
  Kind kind;
  int seconds;   /* tempo emulado máximo */
  uint64_t hash; /* SHOT: hash da tela esperada */
} Test;

#define MN "build/gbc-tests/mooneye-test-suite/acceptance/"
static const Test TESTS[] = {
    {"build/gbc-tests/dmg-acid2/dmg-acid2.gb", SHOT, 5, 0x86DDCD28C5517AA0ULL},
    /* Blargg dmg_sound: o 10 (disparo da onda tocando) falha também no mGBA e fica de fora. */
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/01-registers.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/02-len ctr.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/03-trigger.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/04-sweep.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/05-sweep details.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/06-overflow on trigger.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/07-len sweep period sync.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/08-len ctr during power.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/09-wave read while on.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/11-regs after power.gb", SRAM, 40, 0},
    {"build/gbc-tests/blargg/dmg_sound/rom_singles/12-wave write while on.gb", SRAM, 40, 0},
    /* Mooneye (acceptance): os 60 que o motor passa (o mGBA passa 57 no original): temporização por ciclo de máquina de CALL, JP, RET, RST,
     * ADD SP,e; timer (borda do DIV, recarga do TIMA); DMA de OAM; EI; interrupções do STAT; bits não usados dos registradores. Os que
     * falham no mGBA também (outro modelo de aparelho, como dmg0, mgb e sgb, ou detalhes que nenhum dos dois cobre) ficam de fora. */
    {MN "add_sp_e_timing.gb", FIB, 3}, {MN "bits/mem_oam.gb", FIB, 3}, {MN "bits/reg_f.gb", FIB, 3}, {MN "bits/unused_hwio-GS.gb", FIB, 3},
    {MN "boot_div-dmgABCmgb.gb", FIB, 3}, {MN "boot_hwio-dmgABCmgb.gb", FIB, 3}, {MN "boot_regs-dmgABC.gb", FIB, 3},
    {MN "call_cc_timing.gb", FIB, 3}, {MN "call_cc_timing2.gb", FIB, 3}, {MN "call_timing.gb", FIB, 3}, {MN "call_timing2.gb", FIB, 3},
    {MN "di_timing-GS.gb", FIB, 3}, {MN "div_timing.gb", FIB, 3}, {MN "ei_sequence.gb", FIB, 3}, {MN "ei_timing.gb", FIB, 3},
    {MN "halt_ime0_ei.gb", FIB, 3}, {MN "halt_ime0_nointr_timing.gb", FIB, 3}, {MN "halt_ime1_timing.gb", FIB, 3},
    {MN "halt_ime1_timing2-GS.gb", FIB, 3}, {MN "if_ie_registers.gb", FIB, 3}, {MN "instr/daa.gb", FIB, 3},
    {MN "interrupts/ie_push.gb", FIB, 3}, {MN "intr_timing.gb", FIB, 3}, {MN "jp_cc_timing.gb", FIB, 3}, {MN "jp_timing.gb", FIB, 3},
    {MN "ld_hl_sp_e_timing.gb", FIB, 3}, {MN "oam_dma/basic.gb", FIB, 3}, {MN "oam_dma/reg_read.gb", FIB, 3},
    {MN "oam_dma/sources-GS.gb", FIB, 3}, {MN "oam_dma_restart.gb", FIB, 3}, {MN "oam_dma_timing.gb", FIB, 3}, {MN "pop_timing.gb", FIB, 3},
    {MN "ppu/intr_1_2_timing-GS.gb", FIB, 3}, {MN "ppu/intr_2_0_timing.gb", FIB, 3}, {MN "ppu/intr_2_mode0_timing.gb", FIB, 3},
    {MN "ppu/intr_2_mode3_timing.gb", FIB, 3}, {MN "ppu/intr_2_oam_ok_timing.gb", FIB, 3}, {MN "ppu/stat_irq_blocking.gb", FIB, 3},
    {MN "ppu/stat_lyc_onoff.gb", FIB, 3}, {MN "ppu/vblank_stat_intr-GS.gb", FIB, 3}, {MN "push_timing.gb", FIB, 3},
    {MN "rapid_di_ei.gb", FIB, 3}, {MN "ret_cc_timing.gb", FIB, 3}, {MN "ret_timing.gb", FIB, 3}, {MN "reti_intr_timing.gb", FIB, 3},
    {MN "reti_timing.gb", FIB, 3}, {MN "rst_timing.gb", FIB, 3}, {MN "timer/div_write.gb", FIB, 3}, {MN "timer/rapid_toggle.gb", FIB, 3},
    {MN "timer/tim00.gb", FIB, 3}, {MN "timer/tim00_div_trigger.gb", FIB, 3}, {MN "timer/tim01.gb", FIB, 3},
    {MN "timer/tim01_div_trigger.gb", FIB, 3}, {MN "timer/tim10.gb", FIB, 3}, {MN "timer/tim10_div_trigger.gb", FIB, 3},
    {MN "timer/tim11.gb", FIB, 3}, {MN "timer/tim11_div_trigger.gb", FIB, 3}, {MN "timer/tima_reload.gb", FIB, 3},
    {MN "timer/tima_write_reloading.gb", FIB, 3}, {MN "timer/tma_write_reloading.gb", FIB, 3},
};

static uint64_t screen_hash(const GB *g) {
  uint64_t h = 0xcbf29ce484222325ULL;
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++)
    for (int s = 16; s >= 0; s -= 8) h = (h ^ ((g->fb[i] >> s) & 0xFF)) * 0x100000001b3ULL;
  return h;
}

static const char *tmp_path(const char *suffix) {
  static char p[2][96];
  int i = suffix[1] == 's';
  if (!p[i][0]) snprintf(p[i], sizeof p[i], PN_TMP GAME_BIN "_roms_%d.%s", (int)getpid(), suffix);
  return p[i];
}

/* Copia a ROM trocando o tipo (0x147) para MBC3 com RAM e a RAM (0x149) para 8 KiB se faltar. */
static bool patched_copy(const char *src, const char *dst) {
  FILE *f = fopen(src, "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  fseek(f, 0, SEEK_SET);
  uint8_t *d = malloc(n);
  bool ok = d && fread(d, 1, n, f) == (size_t)n && n >= 0x150 && !(n & (n - 1));
  fclose(f);
  if (ok) {
    d[0x147] = 0x13;
    if (!d[0x149]) d[0x149] = 0x03;
    f = fopen(dst, "wb");
    ok = f && fwrite(d, 1, n, f) == (size_t)n;
    if (f) fclose(f);
  }
  free(d);
  return ok;
}

static bool run(const Test *t, char *why, size_t why_n) {
  static GB g;
  const char *rom = tmp_path("gb"), *sav = tmp_path("sav");
  if (!patched_copy(t->path, rom) || !gb_load(&g, rom, sav)) { snprintf(why, why_n, "não carregou"); return false; }
  int frames = t->seconds * 60 + t->seconds * 60 / 120; /* 59,73 quadros por segundo */
  bool ok = false;
  snprintf(why, why_n, "tempo esgotado");
  if (t->kind == FIB) {
    for (uint64_t limit = g.dots + (uint64_t)frames * T_PER_FRAME; g.dots < limit;) {
      if (gb_read(&g, g.pc) != 0x40) { cpu_step(&g); continue; }
      ok = g.r[0] == 3 && g.r[1] == 5 && g.r[2] == 8 && g.r[3] == 13 && g.r[4] == 21 && g.r[5] == 34;
      snprintf(why, why_n, "B,C,D,E,H,L = %02X %02X %02X %02X %02X %02X", g.r[0], g.r[1], g.r[2], g.r[3], g.r[4], g.r[5]);
      break;
    }
  } else {
    for (int f = 0; f < frames; f++) {
      gb_run_frame(&g);
      g.apu.nbuf = 0;
    }
    if (t->kind == SRAM) {
      ok = g.sram && g.sram[0] == 0 && memmem(g.sram + 4, g.sram_size - 4, "Passed", 6);
      snprintf(why, why_n, "A000 = %02X, texto: %.40s", g.sram ? g.sram[0] : 0xEE, g.sram ? (const char *)g.sram + 4 : "(sem RAM)");
      gb_free(&g);
      return ok;
    }
    uint64_t h = screen_hash(&g);
    ok = h == t->hash;
    snprintf(why, why_n, "tela %016llX, esperada %016llX", (unsigned long long)h, (unsigned long long)t->hash);
  }
  gb_free(&g);
  return ok;
}

int main(int argc, char **argv) {
  setenv("POKE_DMG_GRAY", "1", 1); /* as impressões digitais das telas das ROMs de teste são em tons de cinza */
  const char *only = NULL;
  for (int i = 1; i < argc; i++)
    if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
  int fails = 0, ran = 0;
  for (size_t i = 0; i < sizeof TESTS / sizeof *TESTS; i++) {
    const Test *t = &TESTS[i];
    if (only && !strstr(t->path, only)) continue;
    char why[320];
    bool ok = run(t, why, sizeof why);
    printf("%s %2zu %s: %s\n", ok ? "ok:      " : "FALHOU:  ", i, t->path + strlen("build/gbc-tests/"), ok ? "" : why);
    ran++;
    fails += !ok;
  }
  remove(tmp_path("gb"));
  remove(tmp_path("sav"));
  printf("%d de %d testes de ROM passaram\n", ran - fails, ran);
  return fails != 0;
}
