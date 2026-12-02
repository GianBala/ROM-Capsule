#pragma once
/* O aparelho visto por main_single.c (frontend de uma tela): tipo, ciclo de um quadro, salvar, relógio e textos. Incluído depois de menu.h. */
#include <stdio.h>

#include "gba.h"
#include "clock.h"
#include "menu.h"

typedef GBA Machine;
#define M_MIN_W 320 /* o menu de remapeamento (11 ações) precisa de 306 pixels de altura */
#define M_MIN_H 312
#define M_ROM_EXT "gba"
#define M_FRAME_SECONDS ((double)FRAME_CYCLES / CPU_HZ)
#define M_USAGE_KEYS                                                                                              \
  "Esc abre o menu (remapear teclas/botoes, turbo, volume). F11 = tela cheia.\n"                                 \
  "padrao: setas, Z=A, X=B, A=L, S=R, Enter=Start, Backspace=Select, Tab=turbo; controle: d-pad/analogico,\n"    \
  "        botao da direita=A, de baixo=B, LB/RB=L/R, Start, Back=Select, gatilho direito=turbo\n"

static inline bool m_load(Machine *g, const char *rom, const char *sav) { return gba_load_at(g, rom, g_rom_range.offset, g_rom_range.size, sav); }
static inline void m_free(Machine *g) { gba_free(g); }
static inline void m_run_frame(Machine *g) { gba_run_frame(g); }
static inline void m_set_draw(Machine *g, bool on) { g->skip_draw = !on; } /* antes do quadro: false = não será apresentado, não precisa compor a imagem */
static inline uint64_t m_ticks(const Machine *g) { return g->cycles; } /* tempo do aparelho, para a conexão entre janelas */
static inline void m_set_buttons(Machine *g, Buttons want) { gba_set_keys(g, want); }
static inline void m_save(Machine *g) { gba_save(g); }
static inline bool m_save_dirty(const Machine *g) { return g->save_dirty; }
static inline void m_report(const Machine *g, int frames) { fprintf(stderr, "ran %d frames, pc=%08X cpsr=%08X undefined=%d\n", frames, g->pc, g->cpsr, g->undefined_count); }

/* Só Ruby, Sapphire e Emerald têm o chip de relógio; FireRed e LeafGreen não leem a hora. */
static inline int clock_menu_mode(Machine *g) { return g->has_rtc ? CLOCK_ON : CLOCK_NONE; }
static inline const char *clock_menu_note(Machine *g, int lang) { return rtc_can_align(g) ? TR(lang, "The game now shows this time", "O jogo passa a mostrar esse hor\xc3\xa1rio") : TR(lang, "The cartridge chip follows this time", "O chip do cartucho segue esse hor\xc3\xa1rio"); }
static inline void clock_engine_apply(Machine *g, const ClockCfg *old, const ClockCfg *now) { (void)old; g->clock = *now; }
