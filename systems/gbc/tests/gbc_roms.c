/* Roda ROMs de teste conhecidas (scripts/fetch-gbc-tests.sh as baixa para build/gbc-tests/) no motor, sem janela, e confere o resultado.
 * Três jeitos de uma ROM dizer o resultado:
 *   SERIAL  imprime pela porta serial e termina com "Passed" ou "Failed" (Blargg);
 *   FIB     executa LD B,B ao terminar, com B,C,D,E,H,L = 3,5,8,13,21,34 se passou (Mooneye, SameSuite);
 *   SHOT    a tela, depois de certo tempo, tem de ser igual à imagem de referência (hash FNV-1a dos pixels RGB da PNG do autor);
 *   SRAM    o resultado que as ROMs de som de Blargg deixam na RAM do cartucho: A000 = 0 e o texto "Passed" em A004.
 * Uso: gbc_roms [--only TEXTO] [--dump PASTA]   (--dump grava a tela final de cada teste, um .ppm por teste, em PASTA) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "testcompat.h"

#include "game.h"
#include "../src/gb.h"

typedef enum { SERIAL, FIB, SHOT, SRAM } Kind;
typedef struct { int frame, hold; uint8_t mask; } Key;
typedef struct {
  const char *path;
  Kind kind;
  int seconds;         /* tempo emulado máximo */
  uint64_t hash;       /* SHOT: hash da tela esperada */
  Key keys[4];         /* SHOT: teclas apertadas (frame, duração) */
  bool rtc_by_cycles;  /* relógio do cartucho contando os ciclos emulados, não a hora do computador */
} Test;

#define BL "build/gbc-tests/blargg/"
#define SS "build/gbc-tests/same-suite/dma/"
#define MN "build/gbc-tests/mooneye-test-suite/acceptance/"
static const Test TESTS[] = {
    {BL "cpu_instrs/individual/01-special.gb", SERIAL, 20},
    {BL "cpu_instrs/individual/02-interrupts.gb", SERIAL, 20},
    {BL "cpu_instrs/individual/03-op sp,hl.gb", SERIAL, 20},
    {BL "cpu_instrs/individual/04-op r,imm.gb", SERIAL, 20},
    {BL "cpu_instrs/individual/05-op rp.gb", SERIAL, 20},
    {BL "cpu_instrs/individual/06-ld r,r.gb", SERIAL, 20},
    {BL "cpu_instrs/individual/07-jr,jp,call,ret,rst.gb", SERIAL, 20},
    {BL "cpu_instrs/individual/08-misc instrs.gb", SERIAL, 20},
    {BL "cpu_instrs/individual/09-op r,r.gb", SERIAL, 30},
    {BL "cpu_instrs/individual/10-bit ops.gb", SERIAL, 30},
    {BL "cpu_instrs/individual/11-op a,(hl).gb", SERIAL, 40},
    {BL "instr_timing/instr_timing.gb", SERIAL, 10},
    {BL "cgb_sound/rom_singles/01-registers.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/02-len ctr.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/03-trigger.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/04-sweep.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/05-sweep details.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/06-overflow on trigger.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/07-len sweep period sync.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/08-len ctr during power.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/09-wave read while on.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/10-wave trigger while on.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/11-regs after power.gb", SRAM, 40},
    {BL "cgb_sound/rom_singles/12-wave.gb", SRAM, 40},
    {BL "halt_bug.gb", SHOT, 5, 0x303CA999A88CFF5CULL},
    {"build/gbc-tests/cgb-acid2/cgb-acid2.gbc", SHOT, 5, 0x746C181DBC689B42ULL},
    {"build/gbc-tests/dmg-acid2/dmg-acid2.gb", SHOT, 5, 0x86DDCD28C5517AA0ULL},
    {"build/gbc-tests/mbc3-tester/mbc3-tester.gb", SHOT, 20, 0x2D0E4898ECBFC9D9ULL},
    {"build/gbc-tests/rtc3test/rtc3test.gb", SHOT, 20, 0xB1B131F42DB61923ULL, {{60, 10, JOY_A}}, true},
    {"build/gbc-tests/rtc3test/rtc3test.gb", SHOT, 14, 0x4720B3BA117B3D24ULL, {{60, 10, JOY_DOWN}, {90, 10, JOY_A}}, true},
    {"build/gbc-tests/rtc3test/rtc3test.gb", SHOT, 32, 0x66E2F4ABAD444677ULL, {{60, 10, JOY_DOWN}, {80, 10, JOY_DOWN}, {100, 10, JOY_A}}, true},
    {SS "gbc_dma_cont.gb", FIB, 5},
    {SS "gdma_addr_mask.gb", FIB, 5},
    {SS "hdma_lcd_off.gb", FIB, 5},
    {SS "hdma_mode0.gb", FIB, 5},
    /* Mooneye (acceptance): os 60 que o motor passa (o mGBA passa 55 no Color e 57 no original): temporização por ciclo de máquina de CALL, JP, RET, RST,
     * ADD SP,e; timer (borda do DIV, recarga do TIMA); DMA de OAM; EI; interrupções do STAT. Os que falham no mGBA também (outro modelo
     * de aparelho, como dmg0, mgb e sgb, ou detalhes que nenhum dos dois cobre) ficam de fora. */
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

static void write_ppm(const GB *g, const char *path) {
  FILE *f = fopen(path, "wb");
  if (!f) return;
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) fprintf(f, "%c%c%c", (g->fb[i] >> 16) & 0xFF, (g->fb[i] >> 8) & 0xFF, g->fb[i] & 0xFF);
  fclose(f);
}

static void keys_at(GB *g, const Test *t, int frame) {
  for (int i = 0; i < 4 && t->keys[i].mask; i++) {
    if (frame == t->keys[i].frame) gb_set_joy(g, t->keys[i].mask, true);
    if (frame == t->keys[i].frame + t->keys[i].hold) gb_set_joy(g, t->keys[i].mask, false);
  }
}

static const char *sav_path(void) {
  static char p[96];
  if (!p[0]) snprintf(p, sizeof p, PN_TMP GAME_BIN "_roms_%d.sav", (int)getpid());
  return p;
}

static bool run(const Test *t, int idx, const char *dump, char *why, size_t why_n) {
  static GB g;
  if (!gb_load(&g, t->path, sav_path())) { snprintf(why, why_n, "não carregou"); return false; }
  g.rtc.wall = !t->rtc_by_cycles;
  g.rtc.last = t->rtc_by_cycles ? 0 : g.rtc.last;
  int frames = t->seconds * 60 + t->seconds * 60 / 120; /* 59,73 quadros por segundo */
  bool ok = false;
  snprintf(why, why_n, "tempo esgotado");
  if (t->kind == FIB) {
    for (uint64_t limit = g.dots + (uint64_t)frames * T_PER_FRAME; g.dots < limit;) {
      if (gb_read(&g, g.pc) != 0x40) { gb_step(&g); continue; }
      ok = g.r[0] == 3 && g.r[1] == 5 && g.r[2] == 8 && g.r[3] == 13 && g.r[4] == 21 && g.r[5] == 34;
      snprintf(why, why_n, "B,C,D,E,H,L = %02X %02X %02X %02X %02X %02X", g.r[0], g.r[1], g.r[2], g.r[3], g.r[4], g.r[5]);
      break;
    }
  } else {
    for (int f = 0; f < frames; f++) {
      keys_at(&g, t, f);
      gb_run_frame(&g);
      g.apu.nbuf = 0;
      if (t->kind == SERIAL && (strstr(g.serial_log, "Passed") || strstr(g.serial_log, "Failed"))) break;
    }
    if (t->kind == SRAM) {
      ok = g.sram && g.sram[0] == 0 && memmem(g.sram + 4, g.sram_size - 4, "Passed", 6);
      snprintf(why, why_n, "A000 = %02X, texto: %.40s", g.sram ? g.sram[0] : 0xEE, g.sram ? (const char *)g.sram + 4 : "(sem RAM)");
    } else if (t->kind == SERIAL) {
      ok = strstr(g.serial_log, "Passed") != NULL;
      snprintf(why, why_n, "serial: %s", g.serial_n ? (g.serial_n > 60 ? g.serial_log + g.serial_n - 60 : g.serial_log) : "(vazio)");
    } else {
      uint64_t h = screen_hash(&g);
      ok = h == t->hash;
      snprintf(why, why_n, "tela %016llX, esperada %016llX", (unsigned long long)h, (unsigned long long)t->hash);
    }
  }
  if (dump) {
    char p[1100];
    snprintf(p, sizeof p, "%s/%02d.ppm", dump, idx);
    write_ppm(&g, p);
  }
  gb_free(&g);
  return ok;
}

int main(int argc, char **argv) {
  const char *only = NULL, *dump = NULL;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
    else if (!strcmp(argv[i], "--dump") && i + 1 < argc) dump = argv[++i];
  }
  int fails = 0, ran = 0;
  for (size_t i = 0; i < sizeof TESTS / sizeof *TESTS; i++) {
    const Test *t = &TESTS[i];
    if (only && !strstr(t->path, only)) continue;
    char why[320];
    bool ok = run(t, (int)i, dump, why, sizeof why);
    printf("%s %2zu %s: %s\n", ok ? "ok:      " : "FALHOU:  ", i, t->path + strlen("build/gbc-tests/"), ok ? "" : why);
    ran++;
    fails += !ok;
  }
  remove(sav_path());
  printf("%d de %d testes de ROM passaram\n", ran - fails, ran);
  return fails != 0;
}
