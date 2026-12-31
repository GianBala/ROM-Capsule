#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bandlimit.h"
#include "clock.h"
#include "wifi_mac.h"
#include "dslink.h"
#include "dsgroup.h"
#include "ds_net.h"
#include "wifi_lan.h"
#include "slot2.h"
#include "dlplay.h"

/* Tempo do emulador: ciclos do ARM9 (67,03 MHz). O barramento e o ARM7 andam a metade disso (33,51 MHz). */
enum { GX_RING = 8192 }; /* entradas da fila de tempo da FIFO de geometria (potência de 2) */
/* Infravermelho do cartucho (Pokémon HeartGold, SoulSilver, Black, White, Black 2 e White 2): o maior quadro que o dispositivo entrega numa leitura (o jogo descarta o que passa de 181),
 * quantos quadros ele guarda e quantos ciclos do ARM9 leva um byte no ar (10 bits, 8N1, a 115.200 bit/s: 67.027.964 * 10 / 115.200 = 5.818). */
enum { IR_MAXLEN = 181, IR_QN = 8, IR_CICLOS_BYTE = 5818 };
typedef void (*IrTx)(void *ctx, const uint8_t *d, unsigned n, int64_t t0); /* saída do infravermelho: o quadro que o jogo escreveu, no instante t0 do motor */
enum { SCREEN_W = 256, SCREEN_H = 192, LINE_CYCLES = 4260, LINES = 263, FRAME_CYCLES = LINE_CYCLES * LINES, ARM9_HZ = 67027964, HBLANK_AT = 3168 };
/* Botões (1 = apertado). X e Y ficam no registrador EXTKEYIN do ARM7. */
enum { KEY_A = 1 << 0, KEY_B = 1 << 1, KEY_SELECT = 1 << 2, KEY_START = 1 << 3, KEY_RIGHT = 1 << 4, KEY_LEFT = 1 << 5,
       KEY_UP = 1 << 6, KEY_DOWN = 1 << 7, KEY_R = 1 << 8, KEY_L = 1 << 9, KEY_X = 1 << 10, KEY_Y = 1 << 11 };
enum { MODE_USR = 0x10, MODE_FIQ = 0x11, MODE_IRQ = 0x12, MODE_SVC = 0x13, MODE_ABT = 0x17, MODE_UND = 0x1B, MODE_SYS = 0x1F };
enum { F_N = 1u << 31, F_Z = 1u << 30, F_C = 1u << 29, F_V = 1u << 28, F_Q = 1u << 27, F_I = 1u << 7, F_F = 1u << 6, F_T = 1u << 5 };
/* Bits do IE/IF */
enum { IRQ_VBLANK = 0, IRQ_HBLANK = 1, IRQ_VCOUNT = 2, IRQ_TIMER0 = 3, IRQ_DMA0 = 8, IRQ_KEYPAD = 12, IRQ_GBASLOT = 13, IRQ_IPCSYNC = 16,
       IRQ_IPCSEND = 17, IRQ_IPCRECV = 18, IRQ_CARDDONE = 19, IRQ_CARDIREQ = 20, IRQ_GXFIFO = 21, IRQ_LID = 22, IRQ_SPI = 23, IRQ_WIFI = 24 };

struct NDS;

/* ---------------- processador (ARM7TDMI e ARM946E-S) ---------------- */
typedef struct Cpu {
  uint32_t r[16];                 /* r[15] não é usado: o pc fica em `pc` (endereço da instrução em execução) */
  uint32_t pc, cpsr, spsr;
  uint32_t bank_sp[6], bank_lr[6], bank_spsr[6]; /* 0 usr/sys, 1 fiq, 2 irq, 3 svc, 4 abt, 5 und */
  uint32_t fiq_r8[5], usr_r8[5];
  bool is9, halted, irq_line, branched, retry, iw_active;
  uint32_t iw_flags;              /* IntrWait em andamento: bits esperados */
  int cyc;                        /* ciclos (do próprio processador) gastos pela instrução em andamento */
  int64_t time;                   /* tempo local em ciclos do ARM9 */
  int undefined_count;
  uint32_t last_undef_pc, last_undef_op;
  struct NDS *nds;
  /* só o ARM9: coprocessador 15 */
  uint32_t cp_ctrl, cp_itcm, cp_dtcm;
  uint32_t cp_dcache, cp_icache, cp_wbuf, cp_perm[4], cp_region[8]; /* unidade de proteção (c2, c3, c5, c6): só guardados e devolvidos na leitura; o tempo usa a cacheabilidade (timing.h) */
  uint32_t itcm_size, dtcm_base, dtcm_size; /* regiões virtuais já decodificadas (0 = desligada) */
  uint32_t itcm_rsize, dtcm_rsize;  /* o mesmo para leituras: no modo de carga (bits 17 e 19 do controle) só as escritas vão para a TCM */
  bool itcm_on, dtcm_on;
  uint32_t vec_base;              /* 0 ou 0xFFFF0000 */
  /* temporização do barramento (nds->bus_timing; timing.h): os acessos a dados da instrução em andamento */
  bool tmode, skipped;          /* skipped: a condição da instrução falhou */
  bool in_exec;                 /* dentro de uma instrução (uma escrita que dispara DMA troca o custo dela pela duração do DMA) */
  int64_t dma_stall;            /* duração do DMA disparado pela instrução em andamento, em ciclos do ARM9 */
  int64_t bios_cyc;             /* custo da chamada do BIOS (SWI) em andamento, em ciclos do ARM9 (0 = a instrução não é uma chamada) */
  bool seq7;                    /* ARM7: a próxima busca de instrução é sequencial (o último ciclo no barramento foi uma busca) */
  int nacc;
  struct { uint32_t a; uint8_t sz, wr; } acc[17];
} Cpu;

/* ---------------- periféricos ---------------- */
typedef struct {
  uint32_t sad, dad, cnt;         /* registradores como o programa os escreveu */
  uint32_t s, d, n;               /* valores de trabalho */
  bool active;
} Dma;

typedef struct {
  uint16_t reload, cnt;
  uint32_t start_val;
  int64_t t0;                     /* instante em que o contador valia start_val */
  int shift;                      /* log2 do divisor do prescaler, em ciclos do ARM9 */
  bool on, cascade;
} Timer;

typedef struct { uint32_t q[16]; int rd, wr, cnt; uint32_t last; } Fifo;

enum { SAVE_NONE, SAVE_EEPROM_TINY, SAVE_EEPROM, SAVE_FLASH, SAVE_FRAM };

/* canais de som (ARM7) */
typedef struct {
  uint32_t cnt, sad, len;
  uint16_t tmr, pnt;
  bool on;
  int64_t acc;                    /* ciclos até a próxima amostra */
  uint32_t pos;                   /* posição no dado, em amostras */
  int32_t cur;                    /* amostra atual (16 bits com sinal) */
  int32_t adpcm_pred, adpcm_idx, adpcm_loop_pred, adpcm_loop_idx;
  uint32_t adpcm_hdr_done;
  bool key_on;                    /* o enable foi escrito: o canal começa (e lê a memória) no próximo passo do mixer */
  int start_delay;                /* passos de timer sem dado depois da partida: 2 no PCM, 10 no ADPCM (o cabeçalho conta como 8 amostras), 0 no PSG e no ruído */
  uint16_t lfsr;
  int psg_pos;
} SpuChan;

/* captura de som (SNDCAP0 grava o lado esquerdo da mistura, SNDCAP1 o direito): as amostras vão à memória de 4 palavras por vez */
typedef struct {
  uint8_t cnt;                    /* SNDCAPxCNT; o bit 7 vale enquanto grava */
  uint8_t fifo[16];
  uint32_t timer, pos, wpos, rpos, woff, level;
} SpuCap;

typedef struct {
  SpuChan ch[16];
  SpuCap cap[2];
  int64_t acc;                    /* ciclos até a próxima amostra de 32,7 kHz */
  double rs_phase;                /* reamostragem para 44100 Hz */
  Band band;                      /* as amostras da mistura a caminho da saída */
  float hp_l, hp_r;
  int16_t buf[2 * 4096];          /* amostras estéreo (44100 Hz) produzidas desde a última retirada */
  int nbuf;
  uint8_t raw[0x120];             /* registradores 0x04000400-0x0400051F como foram escritos */
} Spu;

/* Wi-Fi: sem rede, mas com o hardware que a biblioteca WM do ARM7 inicializa e confere */
typedef struct {
  uint16_t io[0x800];             /* registradores 0x000-0xFFF (16 bits) */
  uint16_t ram[0x1000];           /* RAM de 8 KB em 0x4000-0x5FFF */
  uint8_t bb[0x100];              /* chip de banda base */
  uint32_t rf[0x40];              /* chip de rádio */
  uint16_t random;
  int tstate;                     /* estado do transceptor (wifi.c, WS_*; 0 = recém-ligado) */
  int64_t t_ready;                /* ciclo do ARM9 em que o transceptor que está ligando fica pronto */
  uint64_t us_base;               /* contador de µs (W_US_COUNT): valia us_base no ciclo cyc_base; só anda com o relógio do chip e W_US_COUNTCNT.0 (ficha 3.b) */
  int64_t cyc_base;
  uint64_t last_ms;               /* (contador >> 10) já processado: a virada de "ms" do chip (1.024 µs) */
  uint64_t irq15_at;              /* µs do contador em que a IRQ15 está agendada (0 = nenhuma) */
  bool block14;                   /* W_US_COMPARE0.0: bloqueia a IRQ14 vinda de W_BEACON_COUNT até o comparador bater */
  int64_t cmd_us, cmd_cyc;        /* W_CMD_COUNT: µs restantes no ciclo cmd_cyc */
  WifiMac mac;                    /* transmissão, recepção, MP e beacon (wifi_mac.c) */
} Wifi;

/* pixel de camada do 2D (0 = transparente; senão OP | cor de 6 bits por canal) e o de um objeto na linha pré-desenhada */
typedef uint32_t Px;
typedef struct {
  Px c;
  uint8_t pri, flags;           /* flags: 1 semitransparente, 2 bitmap com alfa */
  uint8_t alpha;
  bool valid;                   /* opaco */
  bool mosaic;                  /* a camada do pixel recebe o mosaico de OBJ; vale também nos pontos transparentes dentro de um objeto */
} ObjPx;

/* ---------------- 3D ---------------- */
struct Vtx;
struct Poly;

typedef struct {
  int32_t proj[16], pos[16], vec[16], tex[16];
  int32_t clip[16];
  bool clip_dirty;
  uint32_t mtx_count;             /* quantas matrizes de recorte já houve (quadro extra) */
  struct Mid *mid;                /* o quadro extra (gpu3d.c); NULL = desligado */
  int32_t pos_stack[32][16], vec_stack[32][16];
  int32_t proj_stack[16], tex_stack[16];
  int sp, proj_sp, tex_sp;        /* ponteiros das pilhas: 6 bits na de posição/vetor (32 entradas, a de índice 31 só existe como erro) e 1 bit nas de projeção e textura */
  int mode;
  /* comandos empacotados da FIFO */
  uint32_t pack;
  int pack_n, cur_cmd, need, pn;
  uint32_t cmd_param[32];
  /* escrita direta nas portas de comando */
  int dcmd, dpn;
  uint32_t dparam[32];
  /* atributos e estado do vértice (os valores são os do aparelho: cores de 5 bits, normais de 10, coordenadas de textura em 12.4) */
  uint32_t polyattr, polyattr_next, cur_polyattr, texparam, pltt_base;
  uint8_t mat_dif[3], mat_amb[3], mat_spe[3], mat_emi[3], light_color[4][3];
  bool use_shine;
  int16_t light_dir[4][3], normal[3];
  int32_t spec_recip[4];
  uint8_t shine[128];
  uint8_t vcol[3];
  int16_t cur_vtx[3], tc[2], raw_tc[2];
  int polymode, vnum_in_poly, consecutive;
  struct Vtx *tvtx;               /* quatro vértices de trabalho do polígono em montagem */
  struct Poly *last_strip;
  uint32_t viewport[6];
  uint32_t zero_dot_w;            /* limite de W do registrador 0x04000610 */
  uint32_t gxstat;
  bool swap_pending;
  /* SWAP_BUFFERS: a lista que acabou de ser montada espera o VBlank (a montagem seguinte já usa a outra bancada) */
  int sw_bank, sw_npoly, sw_nopaque;
  /* Tempo da FIFO de comandos (docs/sistemas/nintendo-ds.md, "FIFO de geometria"): os comandos continuam valendo na hora, mas o nível da FIFO, o bit de ocupado, a
   * interrupção, o DMA de modo 7 e a espera do processador seguem o relógio do motor de geometria. Cada entrada na fila (a FIFO de 256 e o PIPE de 4) guarda o
   * instante em que o motor a retira; INT64_MAX = o motor está parado pelo SWAP_BUFFERS e só sai do VBlank. Instantes em ciclos do ARM9. */
  int64_t gx_pop[GX_RING];
  uint16_t gx_tail[GX_RING];      /* ciclos que o motor continua ocupado depois de retirar a entrada (o resto do custo do comando) */
  uint8_t gx_flag[GX_RING];       /* 1: MTX_PUSH/MTX_POP; 2: BOX_TEST/POS_TEST/VEC_TEST */
  uint32_t gx_head, gx_cnt;
  int gx_pipe, gx_fifo;           /* quantas das gx_cnt entradas estão no PIPE e na FIFO */
  int64_t gx_free;                /* a partir de quando o motor pode retirar a próxima entrada */
  int64_t gx_clock;               /* instante das escritas feitas por um evento (DMA de modo 7); só vale com gx_clock_on */
  bool gx_halted, gx_clock_on, in_dma;
  int gx_pushpop, gx_tests;
  int gx_npend;                   /* comandos de pilha e de teste já retirados que ainda rodam: instante do fim e tipo */
  int64_t gx_pend_end[16];
  uint8_t gx_pend_flag[16];
  uint32_t flush_attr;            /* parâmetro do SWAP_BUFFERS: bit 0 ordenação manual, bit 1 buffer de W */
  uint32_t disp3dcnt;
  uint32_t clear_color, clear_depth, clear_off, fog_color, fog_offset;
  uint8_t fog_table[32];
  uint16_t toon[32];
  uint16_t edge[8];
  uint8_t alpha_ref;
  int32_t pos_result[4], vec_result[3];
  /* memória de vértices e de polígonos (duas bancadas): [cur] sendo montada, a outra é a que se renderiza */
  struct Vtx *vram[2];
  struct Poly *pram[2];
  int cur_bank, nvert, npoly, nopaque;
  struct Poly **rlist;            /* polígonos a renderizar, em ordem */
  int nrender;
  uint32_t rdisp, ralpha_ref, rclear_color, rclear_depth, rclear_off, rfog_color, rfog_offset;
  uint8_t rfog_table[32];
  uint16_t rtoon[32], redge[8];
} Gpu3D;

/* ---------------- máquina ---------------- */
typedef struct NDS {
  Cpu c9, c7;
  int64_t now;                    /* tempo global (ciclos do ARM9) */
  int64_t ev[24];
  /* ---- memória ---- */
  uint8_t ram[0x400000], wram[0x8000], wram7[0x10000], itcm[0x8000], dtcm[0x4000];
  uint8_t bios9[0x8000], bios7[0x4000];
  uint8_t pal[0x800], oam[0x800];
  uint8_t vram[0xA4000];
  uint8_t vramcnt[9], wramcnt;
  /* tabelas de páginas da VRAM (16 KB por página) */
  uint8_t *pg_bga[32], *pg_bgb[8], *pg_obja[16], *pg_objb[8], *pg_lcdc[41], *pg_arm7[16];
  uint8_t *pg_tex[32];            /* 4 espaços de 128 KB, em páginas de 16 KB */
  uint8_t *pg_texpal[6];          /* 6 espaços de 16 KB */
  uint8_t *pg_bgxa[4], *pg_objxa, *pg_bgxb[4], *pg_objxb; /* paletas estendidas (8 KB por espaço) */
  uint8_t *rom;
  size_t rom_size;
  void *rom_map;       /* o mapeamento de onde `rom` sai: começa antes da ROM, no alinhamento de 64 KiB, quando ela está no meio de um arquivo; NULL se `rom` não veio de nds_load */
  size_t rom_map_len;
  uint8_t rom_hdr[0x200];
  char sav_path[1024];
  int lock_fd;                    /* trava do save (-1 = sem trava) */
  bool lock_busy;                 /* a carga falhou porque outra janela já usa este save */
  bool save_failed;               /* a última gravação do save falhou (volta a false quando uma der certo) */
  char warn[2400];                 /* aviso para o usuário que a casca mostra e apaga (erro de gravação do save, arquivo de save de tamanho inesperado, ROM recusada) */
  ClockCfg clock;                 /* relógio do console: do PC ou um horário específico que segue andando (clock.h) */
  int64_t clock_now;              /* se diferente de zero, é o "agora" (segundos desde 1970) em vez de time(): só os testes usam */
  bool clock_emu;                 /* o "agora" anda com o tempo emulado (POKE_CLOCK_EMU=1, só sem janela): duas execuções da mesma cena saem iguais (F0.3 do plano da conexão) */
  int64_t clock_emu_base;         /* segundos desde 1970 no instante 0 do tempo emulado */
  uint8_t profile;                /* perfil 1 a 4: muda o último byte do endereço MAC do aparelho (0 vale 1) */
  /* ---- entrada ---- */
  uint16_t keys;
  bool pen;
  int pen_x, pen_y;
  /* ---- interrupções, DMA, temporizadores ---- */
  uint32_t ie[2], iflag[2], ime[2];
  Dma dma[2][4];
  Timer timer[2][4];
  uint32_t dma_fill[4];
  Fifo fifo[2];                   /* [0] ARM9 -> ARM7, [1] ARM7 -> ARM9 */
  uint16_t fifocnt[2], ipcsync[2]; /* por processador (0 = ARM9, 1 = ARM7) */
  uint16_t exmem, dispstat[2], vcount_cmp[2];
  uint16_t keycnt[2];
  uint8_t postflg[2];
  uint16_t powcnt1, powcnt2;
  uint16_t rcnt;
  /* matemática */
  uint8_t bus_timing;   /* opção: temporização do barramento, das caches e do DMA como no melonDS (DS-27); desligada por padrão */
  uint16_t divcnt, sqrtcnt;
  uint64_t div_num, div_den, div_res, div_rem, sqrt_param;
  uint32_t sqrt_res;
  int64_t div_at, sqrt_at; /* instante (tempo do ARM9) em que a conta em andamento termina */
  /* ---- vídeo ---- */
  int line;                       /* VCOUNT */
  int64_t line_start;
  int vcount_next;                /* VCOUNT escrito por um dos processadores: o número da linha seguinte (o valor escrito + 1; 0 = nenhum, assim o motor zerado não tem escrita pendente); o jogo usa para alinhar o vídeo de dois aparelhos ligados (Wi-Fi, ficha 3.j) */
  bool frame_ready;
  bool skip_draw;   /* o quadro que vai rodar não será apresentado (nds_set_draw): o 2D só mantém o estado */
  bool defer_3d;    /* nds_set_draw está em uso: o 3D só é renderizado no VBlank que antecede um quadro desenhado (next_draw); sem ele g3_vblank renderiza sempre */
  bool next_draw;   /* o quadro seguinte será desenhado */
  bool fb3d_stale;  /* o 3D do VBlank anterior não foi renderizado (ninguém ia ver): um quadro desenhado agora precisa renderizá-lo antes */
  uint16_t cap_recent; /* quadros desde que a captura de tela esteve ligada, até 300: a captura grava a imagem na VRAM e o jogo a lê, então nesse tempo nada é pulado */
  bool reset_requested;           /* o jogo chamou o SWI 0 (SoftReset): quem roda o jogo reinicia a máquina */
  uint8_t win_active[2][2];       /* por motor e janela: bit 0 = faixa de linhas, bit 1 = faixa de colunas; o estado passa de uma linha e de um quadro para o seguinte */
  uint32_t mosaic_bg[2][4][256];  /* linha de cada fundo que o mosaico vertical repete nas linhas seguintes do bloco */
  uint8_t eng_io[2][0x70];
  uint32_t dispcapcnt;
  uint16_t dfifo[16], dfifo_line[256]; /* FIFO de exibição pela memória principal (DISP_MMEM_FIFO): 16 pixels circulares, e a linha que o controlador de vídeo amostrou dela */
  uint8_t dfifo_r, dfifo_w;
  bool dfifo_run;       /* decidido a cada linha: o modo de exibição 3, a captura ou um DMA de modo 4 usam a FIFO (o melonDS decide no começo do quadro) */
  uint32_t fb[2][SCREEN_W * SCREEN_H];   /* [0] = engine A, [1] = engine B (ARGB) */
  uint16_t line3d_valid;
  int32_t ref_x[2][2], ref_y[2][2];      /* pontos de referência internos (BG2, BG3) por engine */
  uint32_t dispcnt_prev[2][2];           /* DISPCNT das duas linhas anteriores, por motor: ligar camadas leva duas linhas para valer */
  uint32_t dispcnt_eff[2];               /* DISPCNT que a linha em desenho enxerga: camadas, OBJ e bloqueio de tela já com o atraso */
  ObjPx objline[2][SCREEN_W];            /* objetos da próxima linha: desenhados no HBlank da anterior, com o estado daquele instante */
  uint8_t objwin_line[2][SCREEN_W];
  bool obj_pre_en[2];                    /* OBJ ligado nas duas últimas linhas: só então o pré-desenho enxerga os objetos */
  uint8_t obj_mos_y[2];                  /* contador do mosaico vertical de OBJ e a linha onde o bloco atual começou */
  bool obj_mos_latch[2];
  uint32_t obj_mos_line[2];
  uint16_t mosaic_cnt;
  Gpu3D g3;
  uint32_t fb3d[SCREEN_W * SCREEN_H];    /* saída do 3D: 6 bits por canal (R | G << 8 | B << 16) e alfa de 5 bits em 0..31 no byte alto */
  bool fb3d_valid;
  uint8_t fb3d_due;                     /* o que g3_start tem a desenhar (G3_DUE_*), pedido por g3_vblank */
  struct Hires *hr;                      /* a imagem em alta resolução para a janela (hires.h); NULL = desligada. O motor só avisa: nada volta dela */
  /* ---- cartucho ---- */
  uint32_t romctrl, aux_spicnt;
  uint8_t romcmd[8];
  uint32_t card_pos, card_total, card_data;
  uint8_t aux_data;
  bool card_word_ready, card_busy;
  uint32_t card_q[2], card_prod; uint8_t card_qn; int64_t card_last; /* temporização do barramento: a fila de duas palavras que o cartucho vai produzindo no ritmo dele, quantos bytes já saíram e quando saiu a última */
  int card_cmd;
  uint32_t card_chip_id;
  int64_t card_next;
  uint8_t *save;
  size_t save_size;
  int save_type;
  bool save_dirty;
  Slot2 s2;                       /* cartucho de GBA no slot 2 (Pal Park): s2.rom == NULL = sem cartucho, o barramento vazio de sempre */
  int save_state, save_cmd, save_addr_bytes, save_addr_n;
  bool save_ir;      /* cartucho com transceptor de infravermelho (código do jogo começa com I): o SPI ganha um byte de comando na frente */
  int ir_phase;      /* 0 esperando o comando do infravermelho, 1 repassando para a memória de backup (0x00), 2 devolvendo o ID (0x08), 3 leitura (0x01), 4 escrita (0x02), 5 comando desconhecido */
  struct { uint8_t d[IR_MAXLEN]; uint8_t n; int64_t t; } ir_q[IR_QN]; /* quadros recebidos (o mais antigo em [0]) e o instante do motor a partir do qual a leitura os vê */
  int ir_qn;                      /* quantos quadros há na fila */
  uint8_t ir_tx[IR_MAXLEN];       /* os bytes do quadro que o jogo está escrevendo (comando 0x02); sai quando a transação termina */
  int ir_txn;                     /* quantos bytes já vieram (pode passar de IR_MAXLEN: o que passa é ignorado) */
  int ir_pos, ir_len;             /* na leitura (comando 0x01): quantos bytes já foram devolvidos e o comprimento do quadro que está sendo lido (0 = nada para ler) */
  IrTx ir_out; void *ir_ctx;      /* para onde vai o quadro escrito (NULL = ninguém ouve, o quadro some) */
  uint32_t save_addr;
  bool save_wren, save_hold;
  int save_jedec;
  /* ---- SPI do ARM7 ---- */
  uint16_t spicnt;
  uint8_t spi_pend, aux_pend;   /* byte já calculado de uma transferência de SPI em andamento (com a temporização do barramento) */
  uint8_t spidata;
  uint8_t fw[0x40000];
  uint32_t fw_addr; int fw_state, fw_cmd, fw_an; bool fw_wel;
  int tsc_ctrl, tsc_pos; uint16_t tsc_val;
  int pm_reg, pm_state; uint8_t pm_regs[8];
  /* RTC */
  uint8_t rtc_io, rtc_in; int rtc_bit, rtc_n, rtc_cmd, rtc_out_n;
  uint8_t rtc_out[8], rtc_status1, rtc_status2;
  bool rtc_cs, rtc_clk;
  uint8_t rtc_sio;
  uint8_t rtc_buf[8]; int rtc_len, rtc_pos;
  /* ---- som ---- */
  Spu spu;
  /* ---- diversos ---- */
  Wifi wifi;
  /* conexão com outro DS (dslink.h, wifi_ar.c): desligada (link.enabled = false) até o --link ou o menu */
  DsLink link;
  bool grp_on;         /* modo grupo (wifi_ar.c, nds_group_init): n->link é só o espelho e as ligações estão em n->grp */
  DsGroup grp;
  DlPlay dl;           /* o cliente do Download Play (--receber-download): enquanto dl_on, a máquina não roda jogo e os quadros do ar vão para ele (dlplay.h) */
  bool dl_on;
  DsNet lan;           /* a conexão pela rede local (ds_net.h): com lan.on, no lugar de grp */
  WifiLan wlan;        /* o sem fio local por uma rede de verdade (wifi_lan.h); desligado entre janelas */
  bool link_waiting;   /* o par ainda não chegou ao tempo que a janela permite: nds_run_frame voltou no meio do quadro */
  bool link_mac_sent;  /* o MAC já foi para o par nesta conexão */
  uint64_t link_poll_tick; /* sem par, tenta conectar no máximo uma vez a cada 2^20 ciclos */
#ifdef DS_LINK_ENSAIO
  void *ensaio;        /* F0.7: medida do custo do lockstep (link_ensaio.c); só existe nos executáveis de medida */
#endif
} NDS;

/* mem.c */
bool nds_load(NDS *n, const char *rom_path, const char *sav_path);
bool nds_load_profile(NDS *n, const char *rom_path, const char *sav_path, int profile); /* como nds_load, com o perfil de 1 a 4 */
/* como nds_load_profile, com a ROM na faixa [rom_offset, rom_offset + rom_size) do arquivo (rom_size 0 = até o fim): o executável com a ROM embutida a lê dele mesmo (common/src/romsrc.h) */
bool nds_load_profile_at(NDS *n, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path, int profile);
void nds_save(NDS *n);
bool nds_slot2_attach(NDS *n, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path); /* põe o cartucho de GBA no slot 2 (depois de nds_load); false: o motivo fica em n->warn */
void nds_free(NDS *n);
uint32_t bus9_rd8(NDS *n, uint32_t a);
uint32_t bus9_rd16(NDS *n, uint32_t a);
uint32_t bus9_rd32(NDS *n, uint32_t a);
void bus9_wr8(NDS *n, uint32_t a, uint32_t v);
void bus9_wr16(NDS *n, uint32_t a, uint32_t v);
void bus9_wr32(NDS *n, uint32_t a, uint32_t v);
uint32_t bus7_rd8(NDS *n, uint32_t a);
uint32_t bus7_rd16(NDS *n, uint32_t a);
uint32_t bus7_rd32(NDS *n, uint32_t a);
void bus7_wr8(NDS *n, uint32_t a, uint32_t v);
void bus7_wr16(NDS *n, uint32_t a, uint32_t v);
void bus7_wr32(NDS *n, uint32_t a, uint32_t v);
uint32_t dma_rd(NDS *n, int cpu, uint32_t a, int size); /* acesso de DMA: sem TCM */
void dma_wr(NDS *n, int cpu, uint32_t a, uint32_t v, int size);
void vram_remap(NDS *n);
uint32_t nds_fetch32(Cpu *c, uint32_t a);
uint32_t nds_fetch16(Cpu *c, uint32_t a);
/* sys.c */
void nds_run_frame(NDS *n);
#ifdef POKE_LINKSTAT
void lp_enter(NDS *n); void lp_leave(NDS *n); void lp_line(NDS *n); /* lineprof.c: custo por linha de vídeo (só em build de ensaio) */
#define LP_ENTER(n) lp_enter(n)
#define LP_LEAVE(n) lp_leave(n)
#define LP_LINE(n) lp_line(n)
#else
#define LP_ENTER(n) ((void)0)
#define LP_LEAVE(n) ((void)0)
#define LP_LINE(n) ((void)0)
#endif
void nds_ev_line(NDS *n, int64_t when);   /* sys.c: o começo de uma linha de vídeo (o motor chama pela agenda; o teste do VCOUNT, direto) */
/* Antes de nds_run_frame: on = false: o quadro não será apresentado (o turbo só mostra o que o monitor mostraria), então não precisa compor a imagem; next: o seguinte será
 * (o 3D dele é renderizado no VBlank deste, no mesmo instante de sempre, antes do DMA de VBlank). O resultado do jogo não muda: o 2D guarda o estado que o desenho deixa
 * (janelas, pontos de referência) e o 3D que ninguém verá não é renderizado. */
void nds_set_draw(NDS *n, bool on, bool next);
/* Pulando o desenho deste quadro? (a captura de tela, ligada agora ou há pouco, impede) */
static inline bool ppu_skipping(const NDS *n) { return n->skip_draw && !n->cap_recent && !(n->dispcapcnt & 0x80000000u); }
void nds_set_keys(NDS *n, uint16_t keys);
void keypad_irq_check(NDS *n, int cpu, uint16_t old_cnt, uint16_t old_keys);
void nds_set_touch(NDS *n, bool down, int x, int y);
void nds_raise_irq(NDS *n, int cpu, int bit);
void irq_update(NDS *n);
void nds_boot(NDS *n);
void nds_boot_download(NDS *n);   /* sys.c: o cliente do Download Play terminou: carrega o programa recebido e dá a partida nele (com o cartão do slot 1 onde está) */
void nds_event_set(NDS *n, int id, int64_t when);
void dma_ctrl_write(NDS *n, int cpu, int ch);
void dma_trigger(NDS *n, int cpu, int timing);
void timer_write_ctrl(NDS *n, int cpu, int t, uint16_t v);
uint16_t timer_read(NDS *n, int cpu, int t);
void timer_write_reload(NDS *n, int cpu, int t, uint16_t v);
uint32_t ipc_fifo_recv(NDS *n, int cpu);
void ipc_fifo_send(NDS *n, int cpu, uint32_t v);
void ipc_fifocnt_write(NDS *n, int cpu, uint16_t v);
void ipc_sync_write(NDS *n, int cpu, uint16_t v);
void div_start(NDS *n);
void dfifo_write(NDS *n, uint32_t v, uint32_t mask);
void div_sync(NDS *n);
void sqrt_sync(NDS *n);
void sqrt_start(NDS *n);
void nds_halt(NDS *n, int cpu);
uint16_t nds_crc16(const uint8_t *p, size_t len, uint16_t init);
/* cpu.c */
void cpu_reset(Cpu *c, NDS *n, bool is9);
void cpu_run(Cpu *c, int64_t until);
void cpu_set_mode(Cpu *c, uint32_t mode);
void cpu_set_cpsr(Cpu *c, uint32_t v);
void cpu9_cp15_changed(Cpu *c);
uint32_t cp15_read(Cpu *c, int opc1, int crn, int crm, int opc2);
void cp15_write(Cpu *c, int opc1, int crn, int crm, int opc2, uint32_t v);
/* bios.c */
bool bios_swi(Cpu *c, int num);
void bios_init(NDS *n);
/* cart.c */
void cart_init(NDS *n);
void cart_romctrl_write(NDS *n, uint32_t v);
uint32_t cart_data_read(NDS *n);
void spi_done(NDS *n);
void auxspi_done(NDS *n);
void cart_event(NDS *n);
void cart_event_at(NDS *n, int64_t when);
uint8_t auxspi_data(NDS *n, uint8_t v);
void auxspi_ctrl(NDS *n, uint16_t v);
uint8_t spi_write(NDS *n, uint8_t v, int device, bool hold);
void rtc_write(NDS *n, uint16_t v);
uint16_t rtc_read(NDS *n);
void fw_init(NDS *n);
uint8_t nds_mac_game_byte(const uint8_t *hdr); /* o byte do jogo no MAC (cart.c): cada jogo tem o seu */
uint32_t cart_chip_id(uint64_t rom_size);
void save_flush(NDS *n);
/* ppu.c */
void ppu_render_line(NDS *n, int y);
void ppu_latch_dispcnt(NDS *n);              /* uma vez por linha, antes de desenhá-la */
void ppu_prerender_objs(NDS *n, int y);      /* desenha os objetos da linha y (no HBlank da anterior) */
void ppu_update_windows(NDS *n, int line); /* no começo de cada linha, também nas de VBlank */
void ppu_vblank(NDS *n);
/* gpu3d.c */
bool g3_init(NDS *n); /* false se faltou memória (o 3D fica liberado) */
void g3_free(NDS *n);
void g3_fifo_write(NDS *n, uint32_t v);
void g3_cmd_write(NDS *n, int cmd, uint32_t v);
uint32_t g3_read(NDS *n, uint32_t a);
void g3_write(NDS *n, uint32_t a, uint32_t v, uint32_t mask);
void g3_vblank(NDS *n);                /* linha 192: a lista e os registradores do quadro seguinte ficam valendo */
enum { G3_START = 214, G3_DUE_ALL = 1, G3_DUE_HIRES = 2 };
void g3_start(NDS *n);                 /* linha G3_START: desenha */
void g3_event(NDS *n, int64_t when); /* EV_GX: a FIFO cruzou um limite que o jogo espera (interrupção ou DMA de modo 7) */
void g3_irq_check(NDS *n);
void g3_irq_acked(NDS *n); /* o jogo limpou o pedido da FIFO: a próxima retirada que reabastece o PIPE pode pedir de novo */
void g3_dma7_try(NDS *n);
bool nds_dma7_active(const NDS *n);
void nds_dma7_burst(NDS *n);
void g3_render(NDS *n);
/* Um laço paralelo para o desenho do 3D (faixas de linhas): chama fn(ctx, i) para i de 0 a count - 1, em qualquer ordem e em qualquer thread, e volta quando todas terminaram. NULL: na thread do motor.
 * Vale para o processo, como os buffers do desenho. */
void g3_set_parallel(void (*run)(void (*fn)(void *, int), void *ctx, int count));
void g3_extra(NDS *n, bool on); /* o quadro extra entre duas cenas, na imagem em alta resolução */
/* spu.c */
void wifi_reset(NDS *n);
void wifi_power_changed(NDS *n, uint16_t old_powcnt2); /* chamado depois de escrever POWCNT2: o relógio do chip anda ou para; old_powcnt2 = o valor de antes */
void wifi_event(NDS *n, int64_t when);
void wifi_resched(NDS *n, int64_t agora);                 /* recalcula o EV_WIFI (o menor dos instantes pendentes do chip) */
void wifi_tr_state(Wifi *w, int st);                      /* wifi.c: o estado do transceptor e os registradores que o mostram */
void wifi_mac_kick(NDS *n, int64_t agora);                /* wifi_mac.c: começa a próxima transmissão pendente, se o transceptor estiver livre */
void wifi_mac_event(NDS *n, int64_t quando);              /* wifi_mac.c: as fases da transmissão em curso */
int64_t wifi_mac_next(const Wifi *w);                     /* wifi_mac.c: o próximo instante do MAC (INT64_MAX = nenhum) */
void wifi_air_set(NDS *n, WifiAirTx tx, void *ctx);       /* liga a saída do ar (NULL = o quadro some) */
void wifi_air_set_known(NDS *n, WifiAirKnown fn);         /* liga a consulta de até onde o ar é conhecido (wifi_ar.c; NULL = tudo) */
void nds_ir_set(NDS *n, IrTx tx, void *ctx);              /* cart.c: liga a saída do infravermelho (NULL = o quadro some) */
void nds_ir_rx(NDS *n, int64_t quando, const uint8_t *d, unsigned len); /* cart.c: um quadro chegou pelo infravermelho; a leitura o vê a partir de `quando` (fila cheia: o mais antigo se perde) */
void wifi_mac_beacon(NDS *n, int64_t t);                  /* wifi_mac.c: a IRQ14 saiu em t; se W_TXBUF_BEACON.15, o beacon começa (ou espera o transceptor ficar livre) */
uint16_t wifi_cmd_count(const NDS *n);                    /* wifi.c: W_CMD_COUNT, em passos de 10 µs, no tempo do ARM7 */
uint16_t wifi_cmd_count_at(const NDS *n, int64_t t);      /* wifi.c: W_CMD_COUNT no ciclo t do ARM9 */
uint64_t wifi_us_get(const NDS *n, int64_t t);            /* wifi.c: o contador de µs (W_US_COUNT) no ciclo t */
void wifi_us_set(NDS *n, uint64_t us, int64_t at);        /* wifi.c: acerta o contador de µs */
uint8_t wifi_channel(const NDS *n);                       /* wifi.c: o canal deduzido do que a WM programou no rádio (1 a 14; 0 = desconhecido, nada vai ao ar nem se ouve) */
/* wifi_lan.c */
void wifi_lan_set(NDS *n, bool on);
void wifi_lan_reply_rx(NDS *n, unsigned aid, const uint8_t *d, unsigned len, uint8_t rate, bool estado, uint16_t ciclo);
bool wifi_lan_falta(NDS *n, unsigned mask, int64_t t);
void wifi_lan_respostas(NDS *n, unsigned mask, unsigned T, int64_t t0, int64_t tc);
void wifi_lan_gestao(NDS *n, const uint8_t *d, unsigned len, bool saindo);
void wifi_lan_ouvi(NDS *n, unsigned folga);
void wifi_lan_escrevi(NDS *n);
bool wifi_lan_dorme(NDS *n);
int64_t wifi_lan_quando(NDS *n, int seat, int64_t t, int64_t dur, bool ciclo);
void nds_lan_reply1(NDS *n, unsigned aid, const uint8_t *d, unsigned len, uint8_t rate, int64_t t); /* wifi_ar.c: manda ao grupo a resposta que o programa acabou de deixar pronta */
void wifi_mac_reply1(NDS *n, int64_t t);                  /* wifi_mac.c: o programa escreveu W_TXBUF_REPLY1 */
void wifi_air_rx(NDS *n, const WifiAirFrame *f);          /* o ar entrega ao chip um quadro de outro aparelho (o chip decide em t0 + preâmbulo se o ouve) */
void wifi_raise(NDS *n, uint16_t bits); /* liga bits de W_IF e levanta a linha IRQ_WIFI do ARM7 na borda de (W_IF & W_IE): passo 2 da ficha do chip */
/* F0.5 (docs/plano-conexao-ds-2026-11-17.md): inventário do uso do Wi-Fi pelos jogos; só com POKE_WIFI_LOG=1 (g_wifilog vale depois de wifi_reset). */
extern bool g_wifilog;
void wifi_log_swi(int cpu, int num);
void wifi_log_io_write(int cpu, uint32_t off, int size);
void wifi_log_dump(NDS *n);
void wifi_logf(const NDS *n, int64_t t, const char *fmt, ...);   /* POKE_WIFI_LOG=1: uma linha de depuração do chip */
void wifi_log_air(const NDS *n, char dir, int64_t t, int ch, int rate, int kind, const uint8_t *d, unsigned len, int code);   /* POKE_WIFI_LOG=1: o tráfego do ar */
uint16_t wifi_read(NDS *n, uint32_t a);
void wifi_write(NDS *n, uint32_t a, uint16_t v);

void spu_reset(NDS *n);
void spu_tick(NDS *n, int64_t when);
uint32_t spu_read(NDS *n, uint32_t off, int size);
void spu_write(NDS *n, uint32_t off, uint32_t v, int size);

/* ids dos eventos */
enum { EV_LINE, EV_HBLANK, EV_TIMER9, EV_TIMER7 = EV_TIMER9 + 4, EV_SPU = EV_TIMER7 + 4, EV_CART, EV_GX, EV_SPI, EV_AUXSPI, EV_WIFI, EV_COUNT };
