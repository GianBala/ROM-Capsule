#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bandlimit.h"
#include "gb_lan.h"
#include "link.h"

enum { SCREEN_W = 160, SCREEN_H = 144, T_PER_FRAME = 70224 };
enum { JOY_RIGHT = 1, JOY_LEFT = 2, JOY_UP = 4, JOY_DOWN = 8, JOY_A = 16, JOY_B = 32, JOY_SELECT = 64, JOY_START = 128 };
enum { FZ = 0x80, FN = 0x40, FH = 0x20, FC = 0x10 };
#define APU_CGB 0              /* o som segue o Color (1) ou o Game Boy original (0) */
#define APU_DBL(g) 0  /* velocidade dupla: o sequenciador usa o bit 13 do DIV */

typedef struct {
  bool on, dac, len_en, env_run, env_dir, sweep_on, sweep_neg, sweep_used;
  int freq, shadow, len, vol, env_period, env_timer;
  int timer, pos, duty, level, sweep_period, sweep_shift, sweep_timer;
  int sample, age; /* canal 3: a amostra vigente e há quantos ciclos a onda leu a RAM pela última vez */
  uint16_t lfsr;
} Chan;

typedef struct {
  uint8_t regs[0x30]; /* FF10-FF3F; wave RAM is regs[0x20..0x2F] */
  Chan ch[4];
  bool power, skip;   /* skip: ao ligar o som com o bit do DIV alto, o primeiro passo do sequenciador é pulado */
  int frame;          /* último passo do sequenciador de quadros (0-7) */
  int sample_acc;
  bool dirty;                     /* a mistura pode ter mudado desde a última conferida */
  int lev[2];                     /* a mistura em vigor (esquerda, direita) */
  Band band;                      /* os degraus dela a caminho da saída */
  float hp[2];                    /* a saída anterior do passa-alta */
  int16_t buf[2 * 2048]; /* stereo samples produced since the last drain */
  int nbuf;
} APU;

/* Cabo link (serial.c): o estado de SB e SC num instante do tempo do link, para responder ao par pelo instante que ele pede. */
enum { SER_HIST = 16, SER_QN = 8 };
typedef struct { uint64_t t; uint8_t sb; bool armed; } SerState;
typedef struct { uint64_t t0, len; uint8_t in; } SerPending; /* uma partida do mestre que o escravo ainda não tratou */

typedef struct GB {
  uint8_t r[8]; /* B C D E H L (unused) A */
  uint8_t f;
  uint16_t sp, pc;
  bool ime, halted, halt_bug;
  int ei_delay;
  uint8_t illegal_op;

  uint8_t *rom;
  size_t rom_size;
  unsigned rom_banks, rom_bank;
  int mbc;            /* 3 = MBC3, 5 = MBC5 */
  bool mbc_rumble;    /* MBC5 com vibração: o bit 3 do banco de RAM não é banco */
  uint8_t *sram;
  size_t sram_size;
  unsigned ram_bank;
  bool ram_en, sram_dirty;
  char sav_path[1024];
  int lock_fd;        /* trava do save (-1 = sem trava) */
  Link link;                      /* conexão com outro jogo (link.h); link_init é chamado pela casca */
  bool link_waiting;              /* o motor parou porque o par ainda não chegou ao tempo que a janela W permite */
  bool lock_busy;     /* a carga falhou porque outra janela já usa este save */
  bool save_failed;   /* a última gravação do save falhou (volta a false quando uma der certo) */
  char warn[2400];     /* aviso para o usuário que a casca mostra e apaga (erro de gravação do save, arquivo de save de tamanho inesperado, ROM recusada) */

  uint8_t vram[0x2000], wram[0x2000], oam[0xA0], hram[0x7F], io[0x80], ie;
  uint8_t joy;
  uint16_t sysclk;
  int serial_cnt;
  int mc;             /* ciclos de máquina emulados (só cresce; cpu_step devolve a diferença) */
  uint8_t tima_state; /* estouro do TIMA: 0 normal, 1 = TIMA lê 0 e a recarga está pendente, 2 = acabou de recarregar (escritas no TIMA valem só em 0 e em 1) */
  uint16_t dma_src;   /* DMA de OAM (FF46): endereço do próximo byte */
  int dma_left, dma_wait; /* bytes que faltam (0 = parado) e ciclos de máquina até o primeiro byte */
  bool ser_linked, ser_master, ser_slave; /* cabo link (serial.c) */
  uint64_t ser_t0, ser_end, ser_slave_end, ser_polled;
  uint8_t ser_slave_in;
  SerState ser_hist[SER_HIST], ser_peer[SER_HIST];
  SerPending ser_q[SER_QN];
  int ser_qn;
  int ser_hn, ser_pn;
  LanSer lan;         /* PROTÓTIPO: o cabo pela rede local (gb_lan.inc) */
  uint64_t dots;      /* tempo emulado, em ciclos de 4,19 MHz (o relógio do link) */

  int ppu_dot, ppu_mode, win_line, frame_cycles;
  int ppu_ly, ppu_phase, ppu_mode0_dot; /* linha interna (0-153), fase da linha (0 varredura de OAM, 1 desenho, 2 HBlank, 3 VBlank) e o ponto em que o desenho acaba */
  bool lyc_flag;                       /* bit de coincidência do STAT, guardado (muda com a linha e com a escrita do LYC) */
  bool stat_line, frame_ready;
  uint32_t fb[SCREEN_W * SCREEN_H];
  struct Half *half;    /* o quadro extra (halfstep.h), da casca; NULL = desligado */
  uint32_t shade[3][4]; /* cores dos tons 0 a 3: fundo, sprites 0 e sprites 1 */
  APU apu;
} GB;

/* bus.c */
bool gb_load(GB *g, const char *rom_path, const char *sav_path);
/* a ROM é a faixa [rom_offset, rom_offset + rom_size) do arquivo (rom_size 0 = até o fim): o executável com a ROM embutida a lê dele mesmo, sem extrair (common/src/romsrc.h) */
bool gb_load_at(GB *g, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path);
void gb_save(GB *g);
void gb_free(GB *g);
uint8_t gb_read(GB *g, uint16_t a);
void gb_write(GB *g, uint16_t a, uint8_t v);
uint8_t gb_cpu_read(GB *g, uint16_t a);       /* o que a CPU vê: com o bloqueio da VRAM e da OAM pelo vídeo e os conflitos de barramento do DMA de OAM */
void gb_cpu_write(GB *g, uint16_t a, uint8_t v);
void gb_tick(GB *g, int mcycles);
void gb_run_frame(GB *g);
void gb_set_joy(GB *g, uint8_t mask, bool down);
/* serial.c */
void serial_sb_write(GB *g, uint8_t v);
void serial_sc_write(GB *g, uint8_t v);
void serial_frame_end(GB *g); /* rede local: informa o tempo ao outro jogo */
bool serial_link_step(GB *g); /* true: o par ainda não chegou ao tempo permitido, parar e tentar de novo */
/* cpu.c */
int cpu_step(GB *g);
/* ppu.c */
void ppu_tick(GB *g);
/* O desenho (modo 3) como o veem os acessos da CPU. Uma leitura acontece no fim do ciclo de máquina, 3 dos 4 pontos de vídeo dele, então enxerga o vídeo adiante do que o motor
 * já calculou; `off`, em pontos, é esse avanço (positivo: o desenho acaba mais cedo). A escrita vale no ponto do motor. Calibrado pelos testes de aparelho real do Gambatte (vram_m3,
 * oam_access, m2int_m3stat, sprites) sem quebrar o intr_2_mode0_timing e o intr_2_oam_ok_timing do Mooneye. */
enum { PPU_READ_DOTS = 3 };
static inline bool ppu_m3_seen(const GB *g, int off) { return (g->ppu_phase == 1 || g->ppu_phase == 2) && g->ppu_dot + off < g->ppu_mode0_dot; }
/* Os 2 bits de modo que o STAT mostra a uma leitura da CPU. */
static inline int ppu_stat_mode(const GB *g) { return (g->ppu_phase == 1 || g->ppu_phase == 2) ? (ppu_m3_seen(g, PPU_READ_DOTS) ? 3 : 0) : g->ppu_mode; }
/* Acessos à VRAM e à OAM. */
static inline bool ppu_vram_blocked(const GB *g, bool write) { return ppu_m3_seen(g, write ? 0 : PPU_READ_DOTS); }
static inline bool ppu_oam_blocked(const GB *g, bool write) { return g->ppu_phase == 0 || ppu_m3_seen(g, write ? 0 : PPU_READ_DOTS); }
void ppu_palette_init(GB *g);
void ppu_lcdc_write(GB *g, uint8_t old, uint8_t v);
void ppu_stat_write(GB *g, uint8_t v);
void ppu_lyc_write(GB *g, uint8_t v);
/* apu.c */
void apu_reset(GB *g);
void apu_tick(GB *g);
uint8_t apu_read(GB *g, uint16_t a);
void apu_write(GB *g, uint16_t a, uint8_t v);
void apu_div_event(GB *g);          /* o bit do DIV que clica o sequenciador de quadros caiu */
uint8_t apu_pcm(const GB *g, int which); /* PCM12 (0) e PCM34 (1) do Color */
