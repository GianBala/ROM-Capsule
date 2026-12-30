#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "clock.h"
#include "bandlimit.h"
#include "link.h"

enum { SCREEN_W = 240, SCREEN_H = 160, LINE_CYCLES = 1232, HDRAW_CYCLES = 1008, FRAME_CYCLES = 280896, CPU_HZ = 16777216 };
/* Bits do KEYINPUT (1 = apertado, na máscara que o resto do programa usa) */
enum { KEY_A = 1 << 0, KEY_B = 1 << 1, KEY_SELECT = 1 << 2, KEY_START = 1 << 3, KEY_RIGHT = 1 << 4,
       KEY_LEFT = 1 << 5, KEY_UP = 1 << 6, KEY_DOWN = 1 << 7, KEY_R = 1 << 8, KEY_L = 1 << 9 };
enum { MODE_USR = 0x10, MODE_FIQ = 0x11, MODE_IRQ = 0x12, MODE_SVC = 0x13, MODE_ABT = 0x17, MODE_UND = 0x1B, MODE_SYS = 0x1F };
enum { F_N = 1u << 31, F_Z = 1u << 30, F_C = 1u << 29, F_V = 1u << 28, F_I = 1u << 7, F_F = 1u << 6, F_T = 1u << 5 };
/* Bits do IE/IF */
enum { IRQ_VBLANK = 1 << 0, IRQ_HBLANK = 1 << 1, IRQ_VCOUNT = 1 << 2, IRQ_TIMER0 = 1 << 3, IRQ_SERIAL = 1 << 7,
       IRQ_DMA0 = 1 << 8, IRQ_KEYPAD = 1 << 12, IRQ_GAMEPAK = 1 << 13 };
/* Tipos de save */
enum { SAVE_NONE, SAVE_SRAM, SAVE_FLASH64, SAVE_FLASH128, SAVE_EEPROM };

typedef struct {
  uint32_t src, dst, count;       /* valores de trabalho (já travados) */
  uint32_t latch;                 /* o último dado transferido: fontes sem leitura (BIOS e endereços sem nada) devolvem isto */
  bool active;
} Dma;

typedef struct {
  uint16_t reload, counter;
  int acc;                        /* ciclos acumulados dentro de um passo do prescaler */
} Timer;

/* Canais de som do PSG: a mesma lógica do Game Boy, com o relógio 4x mais rápido */
typedef struct {
  bool on, dac, len_en, sweep_en, sweep_neg;
  int freq, shadow, len, vol, env_period, env_timer, env_dir;
  int timer, pos, duty, sweep_period, sweep_shift, sweep_timer;
  uint16_t lfsr;
} Chan;

typedef struct {
  Chan ch[4];
  uint8_t wave[2][16];            /* duas bancadas de 32 amostras de 4 bits */
  uint8_t regs[0x30];             /* registradores 0x60-0x8F como o programa os escreveu */
  bool master_on;
  int fs_timer, fs_step, cyc16, wave_pos;
  int64_t sample_acc;
  int8_t fifo[2][32];
  int fifo_rd[2], fifo_cnt[2];
  int8_t held[2];                 /* última amostra retirada de cada FIFO */
  bool dirty;                     /* a mistura pode ter mudado desde a última conferida */
  int lev[2];                     /* a mistura em vigor (esquerda, direita), em unidades de 9 bits */
  Band band;                      /* os degraus dela a caminho da saída */
  float hp[2];                    /* a saída anterior do passa-alta */
  int16_t buf[2 * 4096];          /* amostras estéreo produzidas desde a última retirada */
  int nbuf;
} APU;

/* Relógio de tempo real do cartucho (S-3511A), ligado por 3 pinos: SCK (bit 0), SIO (bit 1) e CS (bit 2). */
typedef struct {
  int phase;               /* 0 ocioso, 1 recebendo o comando, 2 entregando dados, 3 recebendo dados */
  int bits, byte, nbytes;  /* progresso da transferência */
  uint8_t cmd, in, pins, sio, status;
  uint8_t out[8];
} Rtc;

/* Cabo link (serial.c): o SIOMLT_SEND e o modo multijogador num instante do tempo do link, para responder ao par pelo instante que ele pede. */
enum { SIO_HIST = 16 };
typedef struct { uint64_t t; uint16_t send; bool multi; } SioState;

/* PROTÓTIPO: o cabo pela rede local (serial.c: lan_step). */
enum { LAN_SIO_Q = 256, LAN_RING = 128, LAN_DMAX = 6 };
typedef struct {
  uint64_t next;           /* até este ciclo não há nada a fazer */
  uint64_t pub;            /* anfitrião: quando informou o próprio tempo pela última vez */
  uint32_t seq;            /* número da transferência */
  bool need;               /* anfitrião: o outro jogo está no modo multijogador e participa da transferência em curso */
  bool aligned;            /* filho: o meu tempo está preso ao do anfitrião */
  bool had_off;            /* filho: off já foi medido */
  uint64_t off, peer_t;    /* filho: o meu tempo menos o dele; até onde sei que ele não começou outra */
  struct { uint64_t t0; uint32_t seq, len, src; uint16_t send; } q[LAN_SIO_Q]; /* filho: partidas recebidas */
  int qn;
  /* a folga (serial.c: lan_plan): os blocos de 9 palavras do protocolo dos jogos são entregues aos DOIS lados com o mesmo atraso de `d` blocos */
  struct { uint32_t seq; uint16_t m, c; bool have; } ring[LAN_RING]; /* as últimas transferências: a palavra do pai e a do filho */
  uint64_t last_end;       /* filho: quando terminou a última transferência */
  uint32_t src;            /* de onde sai a transferência em curso (LAN_NOW...) */
  uint64_t blk_t;          /* pai: quando começou a última transferência */
  int blk_i, conf, d, want; /* palavra do bloco; blocos seguidos reconhecidos; folga em uso; folga desejada */
  bool blk_zero, blk_good, armed; /* bloco vazio; o anterior serve de referência; o jogo está com o cabo aberto */
  uint16_t blk_sum, blk_prev; /* soma do que foi entregue neste bloco e no anterior: é a palavra 0 do bloco seguinte */
  double conf_us; int bad; uint64_t bad_t, t_wait;
  uint32_t lost;           /* medida: interrupções do cabo perdidas */
  uint32_t echo_bad, resets; /* medidas: palavra de conferência diferente nos dois lados; vezes em que a folga foi desfeita */
  uint64_t late_max;       /* medida: o pior atraso (ciclos) com que o filho atendeu uma partida */
  /* medidas (relógio real) */
  uint64_t wait_us, wait_max, frame_wait, wait0, nx; /* esperando o outro: total, o pior quadro, o quadro em curso, desde quando; transferências */
  uint64_t last, near_t;    /* a última transferência que valeu; onde o filho está, no tempo do pai (ele o informa a cada quadro) */
  bool near_ok;
} LanSio;

/* Uma chamada longa da BIOS cujo custo ainda corre: o que falta dele e onde a CPU a espera. O sp entra porque os jogos chamam a BIOS por uma rotina comum:
 * a chamada de um tratador em modo System pode voltar ao mesmo pc, com o mesmo cpsr, que a chamada que ele interrompeu; a pilha é que é outra. */
typedef struct { int left; uint32_t pc, cpsr, sp; } BiosCall;
enum { BIOS_NEST = 8 };

typedef struct GBA {
  /* ---- CPU ---- */
  uint32_t r[16];                 /* r[15] não é usado: o pc fica em `pc` (endereço da instrução em execução) */
  uint32_t pc, cpsr, spsr;
  uint32_t bank_sp[6], bank_lr[6], bank_spsr[6]; /* 0 usr/sys, 1 fiq, 2 irq, 3 svc, 4 abt, 5 und */
  uint32_t fiq_r8[5], usr_r8[5];
  bool halted, branched, retry, intrwait;   /* branched: a instrução escreveu no pc; retry: repetir a instrução (SWI esperando) */
  int cyc;                        /* ciclos gastos pela instrução em andamento */
  uint64_t cycles;                /* tempo emulado em ciclos de 16,78 MHz (o relógio do link) */
  bool sio_linked, sio_parent, sio_child, sio_had_xfer, sio_last_multi; /* cabo link (serial.c) */
  uint64_t sio_t0, sio_end, sio_polled, sio_nolink_end;
  uint16_t sio_parent_send, sio_child_send, sio_last_send;
  SioState sio_hist[SIO_HIST], sio_peer[SIO_HIST];
  int sio_hn, sio_pn;
  LanSio lan;                     /* PROTÓTIPO: o cabo pela rede local (serial.c) */
  int extra_cycles;               /* DMA e afins que roubam tempo da CPU */
  int bios_extra;                 /* a parte de extra_cycles que é o custo de uma chamada da BIOS (o laço de quadros a separa: ver bios_busy) */
  BiosCall bios_call[BIOS_NEST];  /* as chamadas longas em curso, a de dentro por último: um tratador que interrompe uma pode fazer outra (bus.c: gba_run_frame) */
  int bios_n;
  uint32_t dma_bus, dma_bus_pc;   /* o barramento durante o DMA e, para a instrução seguinte à que o disparou (dma_bus_pc), nas leituras sem nada */
  bool in_dma;
  uint32_t last_prefetch_pc;      /* até onde o buffer de pré-busca da ROM já buscou (cpu.c: prefetch_stall) */
  int fetch_s, fetch_n;           /* espera S e N da busca da instrução em andamento (região do pc, 16 ou 32 bits) */
  uint32_t bios_open;             /* o que ler o BIOS de fora devolve: a última instrução que o BIOS buscou */
  uint32_t last_data_end;
  int undefined_count;

  /* ---- memória ---- */
  uint8_t bios[0x4000], ewram[0x40000], iwram[0x8000], io[0x400], pal[0x400], vram[0x18000], oam[0x400];
  uint8_t *rom;
  size_t rom_size;
  uint8_t *save;
  size_t save_size;
  int save_type;
  bool save_dirty;
  char sav_path[1024];
  int lock_fd;        /* trava do save (-1 = sem trava) */
  Link link;                      /* conexão com outro jogo (link.h); link_init é chamado pela casca */
  bool link_waiting;              /* o motor parou porque o par ainda não chegou ao tempo que a janela W permite */
  bool lock_busy;     /* a carga falhou porque outra janela já usa este save */
  bool save_failed;   /* a última gravação do save falhou (volta a false quando uma der certo) */
  char warn[2400];     /* aviso para o usuário que a casca mostra e apaga (erro de gravação do save, arquivo de save de tamanho inesperado, ROM recusada) */
  /* máquina de estados da Flash */
  int flash_state, flash_bank;
  bool flash_id_mode, flash_erase_armed, flash_write_armed, flash_bank_armed;

  /* ---- periféricos ---- */
  Dma dma[4];
  Timer timer[4];
  uint16_t keys;                  /* teclas apertadas (bit = 1 apertado) */
  int ppu_cycle, vcount;
  bool frame_ready, flags_hblank;
  unsigned vstall_mask;           /* quais buscas do vídeo disputam a VRAM com a CPU na linha em desenho (bus.c: stall_mask); zero no HBlank e na tela em branco forçado */
  uint8_t ws_n16[16], ws_s16[16], ws_n32[16], ws_s32[16]; /* esperas (ciclos além de 1) por região, 16 e 32 bits, N e S; a ROM e a SRAM seguem o WAITCNT */
  bool prefetch;
  int32_t ref_x[2], ref_y[2];     /* pontos de referência internos dos fundos afins (BG2 e BG3) */
  bool win_on[2];                 /* trinco vertical das janelas 0 e 1: liga em y == Y1 e desliga em y == Y2 (ppu.c) */
  uint8_t bg_wait[4], bg_reen[4]; /* fundo ligado no meio do quadro: linhas até aparecer; fundo desligado: linhas em que ligar de novo vale já (ppu.c: bg_vis) */
  bool skip_draw;                 /* o quadro que vai rodar não será apresentado (o turbo só mostra o que o monitor mostraria): ppu_render_line só mantém o estado do vídeo e não compõe a imagem */
  uint32_t fb[SCREEN_W * SCREEN_H];
  APU apu;
  uint16_t rtc_gpio[3];           /* dados, direção e controle do GPIO do cartucho (0x080000C4, C6 e C8) */
  bool has_rtc;                   /* a ROM traz a biblioteca do relógio (Ruby, Sapphire, Emerald) */
  int rtc_off_kind;               /* 0 = não achamos a conta do relógio do jogo; 1 = o deslocamento tem endereço fixo; 2 = fica em *ponteiro + 0x98 (Emerald) */
  uint32_t rtc_off_addr;          /* o endereço do deslocamento (tipo 1) ou do ponteiro para o SaveBlock2 (tipo 2) */
  Rtc rtc;
  ClockCfg clock;                 /* relógio do console: do PC ou um horário específico que segue andando (clock.h) */
  int64_t clock_now;              /* se diferente de zero, é o "agora" (segundos desde 1970) em vez de time(): só os testes usam */
} GBA;

/* bus.c */
bool gba_load(GBA *g, const char *rom_path, const char *sav_path);
/* a ROM é a faixa [rom_offset, rom_offset + rom_size) do arquivo (rom_size 0 = até o fim): o executável com a ROM embutida a lê dele mesmo, sem extrair (common/src/romsrc.h) */
bool gba_load_at(GBA *g, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path);
void gba_save(GBA *g);
void gba_free(GBA *g);
void gba_run_frame(GBA *g);
void gba_advance(GBA *g, int cycles);
void gba_set_keys(GBA *g, uint16_t pressed);
void gba_raise_irq(GBA *g, uint16_t bits);
uint32_t bus_read8(GBA *g, uint32_t a);
uint32_t bus_read16(GBA *g, uint32_t a);
uint32_t bus_read32(GBA *g, uint32_t a);
void bus_write8(GBA *g, uint32_t a, uint8_t v);
void bus_write16(GBA *g, uint32_t a, uint16_t v);
void bus_write32(GBA *g, uint32_t a, uint32_t v);
int bus_cost(GBA *g, uint32_t a, int bytes, bool seq); /* ciclos de um acesso (DMA) */
void waits_reset(GBA *g);
void dma_trigger(GBA *g, int timing);                  /* 1 = VBlank, 2 = HBlank */
void dma_sound(GBA *g, int fifo);                      /* o FIFO A (0) ou B (1) pediu mais amostras */
/* cpu.c */
int cpu_step(GBA *g);
int cpu_prefetch_stall(GBA *g, int wait); /* parte da espera de um acesso fora da ROM que o buffer de pré-busca absorve (cpu.c) */
void cpu_reset(GBA *g);
void cpu_irq(GBA *g);
bool cpu_irq_pending(GBA *g); /* uma interrupção pode entrar agora (IME, IE & IF e o bit I do CPSR) */
void cpu_set_mode(GBA *g, uint32_t mode);
void cpu_set_cpsr(GBA *g, uint32_t v);
/* ppu.c */
void ppu_render_line(GBA *g, int y);
void ppu_frame_end(GBA *g);
void ppu_dispcnt_hi(GBA *g, uint8_t old_hi, uint8_t new_hi);
/* apu.c */
void apu_reset(GBA *g);
void apu_ram_reset(GBA *g);
void apu_step(GBA *g, int cycles);
uint8_t apu_read8(GBA *g, uint32_t off);
void apu_write8(GBA *g, uint32_t off, uint8_t v);
void apu_fifo_push(GBA *g, int which, uint32_t word);
void apu_timer_overflow(GBA *g, int timer);
/* bios.c */
bool bios_swi(GBA *g, int num); /* false = repetir a instrução (esperando uma interrupção) */
void bios_init(GBA *g);
/* serial.c */
uint8_t sio_read_cnt(GBA *g);  /* SIOCNT (byte baixo) como o jogo lê */
void sio_written(GBA *g);       /* depois de uma escrita nos registradores 0x120-0x135 */
void sio_nolink_done(GBA *g);   /* fim de uma transferência sem par */
void sio_frame_end(GBA *g);     /* rede local: manda o que o quadro juntou */
bool sio_link_step(GBA *g);     /* true: o par ainda não chegou ao tempo permitido, parar e tentar de novo */
/* rtc.c */
void rtc_reset(GBA *g);
void rtc_scan_game(GBA *g);                              /* acha, no código do jogo, onde ele guarda o deslocamento entre o relógio do cartucho e o dele */
bool rtc_can_align(const GBA *g);
uint16_t rtc_gpio_read16(GBA *g, uint32_t off);        /* off = 0xC4, 0xC6 ou 0xC8 */
void rtc_gpio_write16(GBA *g, uint32_t off, uint16_t v);
/* save.c */
uint8_t save_read8(GBA *g, uint32_t addr);
void save_write8(GBA *g, uint32_t addr, uint8_t v);
int save_detect(const uint8_t *rom, size_t size);
