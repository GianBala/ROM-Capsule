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
#define M_ROM_EXT "gbc"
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

/* O MBC3 não guarda a data e o jogo soma ao contador o próprio "início": o motor confere o relógio do jogo (dia da semana e hora) com o do
 * console e corrige o contador quando diferem (rtc.c). A data (dia, mês, ano) não existe na 2ª geração; só o dia da semana vale. */
static inline int clock_menu_mode(Machine *g) { return rtc_can_align(g) ? CLOCK_ON : CLOCK_NONE; }
static inline const char *clock_menu_note(Machine *g, int lang) { (void)g; return TR(lang, "Sets the weekday and the time of the game", "Acerta o dia da semana e a hora do jogo"); }
static inline void clock_engine_apply(Machine *g, const ClockCfg *old, const ClockCfg *now) {
  (void)old;
  g->clock = *now;
  g->rtc.align_t = 0; /* confere já na próxima leitura da hora pelo jogo */
}

/* textos e dados do teste de cartuchos (common/tests/input_test_gb.c): o motor do Color aceita sem MBC, MBC1, MBC3 e MBC5 */
#define TEST_CART_TITLE "== cartuchos MBC5 e MBC3"
#define TEST_REFUSED_CARTS {0x05, 0x06, 0x08, 0x20, 0x22, 0xFC, 0xFE, 0xFF}
#define TEST_REFUSED_TEXT "tipos sem suporte (MBC2, sem MBC com RAM, MBC6, MBC7, câmera, HuC) são recusados"
