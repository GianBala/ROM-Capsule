#pragma once
/* O aparelho visto por main_single.c (frontend de uma tela): tipo, ciclo de um quadro, salvar, relógio e textos. Incluído depois de menu.h. */
#include <stdio.h>

#include "gb.h"
#include "halfstep.h"
#include "clock.h"
#include "menu.h"

typedef GB Machine;
#define M_MIN_W SCREEN_W /* tamanho mínimo da janela */
#define M_MIN_H SCREEN_H
#define M_ROM_EXT "gb"
#define M_FRAME_SECONDS ((double)T_PER_FRAME / 4194304.0)
#define M_USAGE_KEYS                                                                                              \
  "Esc (ou R3 no controle) abre o menu (remapear teclas/botoes, turbo). F11 = tela cheia.\n"                   \
  "padrao: setas, Z=A, X=B, Enter=Start, Backspace=Select, Tab=turbo; controle: d-pad/analogico,\n"              \
  "        botao da direita=A, de baixo=B, Start, Back=Select, gatilho direito=turbo\n"

static inline bool m_load(Machine *g, const char *rom, const char *sav) { return gb_load_at(g, rom, g_rom_range.offset, g_rom_range.size, sav); }
static inline void m_free(Machine *g) { gb_free(g); }
static inline void m_run_frame(Machine *g) { gb_run_frame(g); }
static inline void m_set_draw(Machine *g, bool on) { (void)g; (void)on; } /* o Game Boy é tão rápido que desenhar todo quadro não pesa */
/* O quadro extra: liga ou desliga, e a imagem a mostrar no lugar da do aparelho (NULL = a dele mesma) */
static inline void m_set_extra(Machine *g, bool on) {
  static Half half;
  if (on == (g->half != NULL)) return;
  half_reset(&half);
  g->half = on ? &half : NULL;
}
static inline const uint32_t *m_extra(const Machine *g) { return g->half && g->half->moved ? g->half->img : NULL; }
static inline double m_extra_late(const Machine *g) { return g->half ? half_late(g->half) : 0; } /* quanto, em quadros, ela sai depois da hora */
static inline bool m_extra_skip(const Machine *g) { return g->half && half_skip(g->half); }     /* a câmera dela é a da anterior, e ela não sai */
static inline uint64_t m_ticks(const Machine *g) { return g->dots; } /* tempo do aparelho, para a conexão entre janelas */
static inline void m_set_buttons(Machine *g, Buttons want) {
  for (int b = 0; b < 8; b++) {
    uint8_t m = 1 << b;
    if ((want ^ g->joy) & m) gb_set_joy(g, m, want & m);
  }
}
static inline void m_save(Machine *g) { (void)g; } /* o Game Boy grava o save por conta própria */
static inline bool m_save_dirty(const Machine *g) { (void)g; return false; }
static inline void m_report(const Machine *g, int frames) { fprintf(stderr, "ran %d frames, pc=%04X illegal_op=%02X\n", frames, g->pc, g->illegal_op); }

/* Jogos da 1ª geração não têm relógio: o item "Data e hora" nem aparece no menu. */
static inline int clock_menu_mode(Machine *g) { (void)g; return CLOCK_HIDDEN; }
static inline const char *clock_menu_note(Machine *g, int lang) { (void)g; (void)lang; return NULL; }
static inline void clock_engine_apply(Machine *g, const ClockCfg *old, const ClockCfg *now) { (void)g; (void)old; (void)now; }

/* textos e dados do teste de cartuchos (common/tests/input_test_gb.c): o motor do Game Boy só aceita MBC3 e MBC5 */
#define TEST_CART_TITLE "== cartucho MBC5 (Pokémon Yellow)"
#define TEST_REFUSED_CARTS {0x00, 0x01, 0x03, 0x05, 0x0F, 0x10, 0x20, 0xFC}
#define TEST_REFUSED_TEXT "tipos sem suporte (sem MBC, MBC1, MBC2, MBC3 com relógio, outros) são recusados"
