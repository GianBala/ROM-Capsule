#pragma once
/* Motor do Nintendo 3DS (aparelho antigo): dois núcleos ARM11 (ARMv6K + VFPv2), o sistema operacional em alto nível (HLE) e os serviços.
 * Todo o estado fica na struct N3DS (nada mutável em `static`). O motor não depende do SDL. Só a rodada 1 (CPU, memória, kernel, leitor de ROM,
 * serviços mínimos) está implementada: ainda não há GPU nem som (veja docs/sistemas/nintendo-3ds.md). */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "applet.h"
#include <stdio.h>

#define ARM11_HZ 268111856u
#define FRAME_CYCLES 4481136u /* ARM11_HZ / 59,83 quadros por segundo (a taxa das telas do 3DS) */
#define TOP_W 400
#define BOTTOM_W 320
#define SCREEN_H 240

/* bits do registrador de botões do HID (hid:USER) */
enum { KEY_A = 1 << 0, KEY_B = 1 << 1, KEY_SELECT = 1 << 2, KEY_START = 1 << 3, KEY_RIGHT = 1 << 4, KEY_LEFT = 1 << 5, KEY_UP = 1 << 6, KEY_DOWN = 1 << 7,
       KEY_R = 1 << 8, KEY_L = 1 << 9, KEY_X = 1 << 10, KEY_Y = 1 << 11,
       KEY_CPAD_RIGHT = 1 << 12, KEY_CPAD_LEFT = 1 << 13, KEY_CPAD_UP = 1 << 14, KEY_CPAD_DOWN = 1 << 15 }; /* as quatro últimas só existem para o teclado: inclinação total do círculo analógico */

/* ---------- memória ---------- */
#define PAGE_BITS 12
#define PAGE_SIZE 0x1000u
#define NPAGES (1u << 20)
#define FCRAM_SIZE (128u << 20)
#define VRAM_SIZE (6u << 20)
#define DSPRAM_SIZE (512u << 10)
#define VA_CODE 0x00100000u
#define VA_HEAP 0x08000000u
#define VA_STACK_TOP 0x10000000u
#define VA_LINEAR 0x14000000u     /* FCRAM[0] nos jogos que pedem um kernel anterior ao 2.44 (X, Y, Omega Ruby, Alpha Sapphire) */
#define VA_LINEAR_NEW 0x30000000u /* e nos que pedem o 2.44 ou mais novo (Sun, Moon, Ultra Sun, Ultra Moon) */
#define PA_FCRAM 0x20000000u      /* o endereço físico da FCRAM[0]: é o que a GPU e o DSP recebem */
#define VA_VRAM 0x1F000000u
#define VA_DSPRAM 0x1FF00000u
#define VA_CONFIG 0x1FF80000u
#define VA_SHARED 0x1FF81000u
#define VA_TLS 0x1FF82000u
#define KMEM_SIZE 0x20000u
#define TLS_SLOT 0x200u
enum { PERM_R = 1, PERM_W = 2, PERM_X = 4 };

/* ---------- CPU ---------- */
enum { FAULT_NONE = 0, FAULT_DATA, FAULT_PREFETCH, FAULT_UNDEF, FAULT_UNSUPPORTED };

typedef struct N3DS N3DS;
typedef struct Thread Thread;
/* quem é este console para os outros (uds.h); set = false: o console padrão, com tudo em zero */
typedef struct N3dsIdent { bool set; uint32_t console_id[2]; uint8_t mac[6]; uint32_t principal; uint64_t friend_code, seed; int profile; } N3dsIdent;

/* uma instrução ARM já decodificada (arm11_fast.inc): o tratador e a palavra, ou a distância até a entrada de destino nos desvios dentro da página */
typedef struct { int32_t fn; uint32_t insn; } FastOp;

typedef struct Cpu {
  uint32_t r[16];
  uint32_t cpsr;           /* N Z C V Q (31..27), GE (19..16), E (9), T (5); o modo é sempre o de usuário */
  union { uint32_t s[32]; uint64_t d[16]; } vfp; /* d[n] = s[2n] (parte baixa) e s[2n+1] */
  uint32_t fpscr;
  uint32_t tls;            /* TPIDRURO (CP15 c13 c0 3) */
  uint32_t excl_addr;      /* monitor exclusivo (LDREX/STREX) */
  bool excl_valid;
  bool yield;              /* o laço de execução deve devolver o controle ao agendador */
  int fault;               /* FAULT_*: o processo parou */
  uint32_t fault_addr, fault_pc;
  uint64_t instr;          /* ciclos gastos (estatística; a fatia que um SVC encerra conta inteira) */
  int64_t budget;          /* ciclos que ainda podem ser gastos nesta fatia */
  uint32_t fva;            /* página de código em cache: endereço virtual (base) e ponteiro no host */
  const uint8_t *fpage;
  FastOp *fast, *tip;      /* a cópia decodificada da página de fva; a próxima entrada, quando os tratadores não se encadeiam sozinhos */
  FastOp **dpg;
  uint8_t **rpg, **wpg;    /* as tabelas de páginas da máquina (cópia dos ponteiros: um acesso a menos por leitura e gravação) */
  N3DS *sys;
} Cpu;

/* Parar de executar esta thread: o laço do interpretador só olha o orçamento de ciclos (um campo, não três por instrução). */
#define CPU_STOP(c) ((c)->yield = true, (c)->budget = 0)
void cpu_reset(Cpu *c, N3DS *sys);
void cpu_run(Cpu *c, int64_t cycles); /* roda até gastar `cycles`, parar por falha ou pedir yield */
void cpu_run_simples(Cpu *c, int64_t cycles); /* o mesmo, sem a cópia decodificada: a referência dos testes */
void code_drop(N3DS *n, uint32_t pg);                       /* a página mudou de dono ou de permissão: descarta a cópia decodificada */
void code_written(N3DS *n, uint32_t va, uint32_t len);      /* escrita numa página com cópia decodificada (a faixa cabe na página) */
uint32_t cpu_pc(const Cpu *c);

/* ---------- objetos do kernel ---------- */
enum { KT_NONE = 0, KT_THREAD, KT_MUTEX, KT_SEMAPHORE, KT_EVENT, KT_TIMER, KT_SESSION, KT_SHMEM, KT_ARBITER, KT_PROCESS, KT_PORT, KT_RESLIMIT };
enum { RESET_ONESHOT = 0, RESET_STICKY = 1, RESET_PULSE = 2 };

typedef struct KObj {
  uint8_t type;
  uint32_t refs;
  bool signaled;       /* evento/timer/thread/mutex livre/semáforo com contagem */
  uint8_t reset;       /* eventos e timers: RESET_* */
  int32_t count, max;  /* semáforo */
  Thread *owner;       /* mutex */
  int lock_count;      /* mutex (recursivo) */
  uint64_t fire_at;    /* timer: instante do próximo disparo (ticks); 0 = parado */
  uint64_t interval;   /* timer: período (ticks) */
  int service;         /* sessão: índice do serviço (SVC_*) */
  uint32_t shm_def;    /* memória compartilhada criada pelo sistema: o endereço onde MapMemoryBlock com endereço 0 a coloca */
  uint32_t shm_off, shm_size, shm_va; /* memória compartilhada: deslocamento em FCRAM (shm_fc) ou buffer próprio, e onde está mapeada */
  uint8_t *shm_host;   /* buffer próprio (memória que não vem do FCRAM) */
  uint64_t f_off, f_size; /* sessão de arquivo (SVC_FSFILE): onde o arquivo está na imagem da ROM e o seu tamanho */
  bool host, hwrite;      /* sessão de arquivo ou de pasta de um archive gravável (fs_save.c): hnode = nó da árvore */
  int hnode, dir_pos;
  char hprefix[32], hpath[300];
  const uint8_t *f_data;  /* arquivo sintético na memória do host (títulos do sistema que não vêm nas ROMs): f_off não vale */
  Thread *thread;      /* KT_THREAD */
  char name[16];
  bool patient;        /* quem responde é outra janela: o tempo limite da espera ganha uma folga (ir.c) */
} KObj;

enum { TS_READY = 0, TS_WAIT, TS_SLEEP, TS_ARB, TS_DEAD };
#define MAX_WAIT 16

struct Thread {
  KObj *obj;
  Cpu cpu;
  int id, prio, core;           /* core: 0, 1 ou -1 (qualquer) */
  int state;
  uint32_t tls_va, stack_top, entry;
  uint64_t wake_at;             /* TS_WAIT/TS_SLEEP com tempo limite: instante (ticks); ~0 = sem limite */
  KObj *wait[MAX_WAIT];
  int nwait;
  bool wait_all;
  int wait_index;               /* resultado de WaitSynchronizationN (índice do objeto que liberou) */
  uint32_t wait_result;         /* código de retorno da espera: 0 ou timeout */
  uint32_t arb_addr;            /* TS_ARB: endereço aguardado */
  uint64_t rr;                  /* ordem de rodízio entre prioridades iguais */
  bool used;
};

#define MAX_THREADS 64
#define MAX_HANDLES 1024
#define MAX_SERVICES 64

/* ---------- contêiner da ROM ---------- */
typedef struct RomSource {
  FILE *f;
  uint64_t base, size;
} RomSource;

bool rom_open(RomSource *r, const char *path, uint64_t offset, uint64_t size); /* size 0 = até o fim do arquivo */
bool rom_read(const RomSource *r, uint64_t pos, void *dst, size_t n);
void rom_close(RomSource *r);

typedef struct CodeSet {
  uint32_t addr, pages, size;
} CodeSet;

typedef struct Ncch {
  uint64_t ncch_off;            /* início da partição executável dentro da imagem */
  uint64_t title_id;
  char product[17];
  char app_name[9];
  uint32_t flags_b[8];
  bool code_compressed;
  CodeSet text, ro, data;
  uint32_t bss_size, stack_size;
  uint8_t sys_mode;             /* 0 = 64 MiB para o aplicativo, 2 = 72, 3 = 80, 4 = 96, 5 = 124 */
  uint8_t ideal_core, main_prio;
  uint16_t kernel_version;      /* a versão mínima do kernel que o jogo pede (maior << 8 | menor), nos descritores do ExHeader; 0 = não diz */
  uint32_t app_region_size;
  uint64_t exefs_off, exefs_size, romfs_off, romfs_size; /* dentro da imagem, em bytes */
  uint64_t romfs_l3_off;        /* início do nível 3 do RomFS (dentro da imagem) */
  uint64_t romfs_l3_size;       /* tamanho do nível 3: é o que o jogo vê como "o RomFS" */
  uint32_t romfs_dirmeta_off, romfs_dirmeta_size, romfs_filemeta_off, romfs_filemeta_size, romfs_data_off; /* relativos ao nível 3 */
  char services[34][9];         /* serviços que o ExHeader autoriza */
  int nservices;
  uint32_t save_size;           /* bytes de save que o jogo pede (ExHeader) */
} Ncch;

/* ---------- RomFS ---------- */
typedef struct RomfsEntry { uint64_t off, size; bool is_dir; } RomfsEntry;

/* ---------- a máquina ---------- */
typedef struct { uint32_t base, size; uint8_t *host; bool used, linked; } RoModule; /* host: a imagem do módulo, na memória do anfitrião (não consome o FCRAM da aplicação) */
#define RO_MAX 32

/* um comando de serviço (ou um svc, no serviço "svc"; ou um serviço que não existe, com o comando 0xFFFFFFFF) que o jogo chamou e o motor só responde com sucesso ou com erro, com a contagem */
typedef struct { char svc[20]; uint32_t cmd, count; } SvcMiss;

/* O espelho da GPU em alta resolução (hires_gl.c), só para a imagem da janela: o motor avisa o que fez com a memória de vídeo, e nada do que o espelho desenha volta para ele. */
typedef struct { const uint8_t *in, *out; uint32_t iw, ih, ow, oh; int ifmt, ofmt, sx, sy; bool in_tiled, out_tiled, flip, cut; } HrXfer; /* uma transferência de exibição; sx, sy: a redução; cut: o quadro extra desta cena não vale */
struct RQueue;
typedef struct {
  void (*list_begin)(void);
  void (*flush)(const struct RQueue *q); /* os desenhos de um alvo, antes de o motor os rasterizar */
  void (*list_end)(void);
  void (*fill)(const uint8_t *p, uint32_t len, uint32_t value, int width); /* depois do preenchimento; width: bytes por elemento */
  void (*transfer)(const HrXfer *x);     /* depois da transferência */
  void (*copy)(const uint8_t *in, const uint8_t *out, uint32_t len); /* depois de uma cópia de memória sem pulos (RequestDma, TextureCopy) */
} HrOps;

struct N3DS {
  /* memória */
  uint8_t **rpg, **wpg;          /* NPAGES ponteiros cada: NULL = sem acesso */
  uint8_t **hpg;                 /* o ponteiro do host de cada página mapeada, mesmo sem acesso (PROTECT com permissão 0): sem ele não há como devolver o acesso depois */
  FastOp **dpg;                  /* a cópia decodificada das páginas de código que já rodaram (essas ficam com wpg = NULL) */
  uint8_t *perm;                 /* PERM_* por página (mapeada ou não) */
  uint8_t *fcram, *vram, *dspram;
  uint8_t *kmem;                 /* páginas do kernel: configuração (0x1FF80000), página compartilhada (0x1FF81000) e TLS (0x1FF82000...) */
  uint8_t *fc_used;              /* bitmap de páginas do FCRAM ocupadas (1 byte por página, 0/1) */
  uint32_t app_region_size;
  uint32_t linear_base;          /* onde a memória linear do jogo começa: VA_LINEAR ou VA_LINEAR_NEW */
  uint32_t heap_brk;             /* bytes confirmados a partir de VA_HEAP */

  /* a ROM */
  RomSource rom;
  Ncch ncch;
  bool loaded;
  uint8_t *romfs_dm, *romfs_fm;  /* tabelas de metadados do RomFS (carregadas na primeira consulta) */

  /* kernel */
  uint64_t now;                  /* ticks do ARM11 desde o boot */
  KObj *handles[MAX_HANDLES];
  Thread thread[MAX_THREADS];
  Thread *cur[2];                /* thread em execução em cada núcleo */
  Thread *running;               /* thread cujo SVC está sendo tratado agora */
  int core;                      /* o núcleo que está rodando agora */
  uint8_t taken[MAX_THREADS];    /* núcleo + 1 que rodou a thread nesta fatia: ela não roda nos dois */
  bool woke, preempted;          /* a chamada de sistema acordou ou criou uma thread; a thread foi interrompida por outra de prioridade melhor */
  int64_t left;                  /* ciclos da fatia que restavam na última chamada de sistema */
  KObj *process_obj, *reslimit_obj;
  int active_timers;
  uint64_t next_wake;            /* menor instante de despertar/disparo conhecido (~0 = nenhum) */
  uint64_t rr_counter;
  int next_tid;
  bool exited, reopen; /* reopen: o jogo pediu ao sistema para abrir a si mesmo de novo quando sair */
  uint32_t exit_code;
  uint8_t tls_used[0x100];       /* slots de TLS (8 por página) */
  uint32_t shared_page_tick;

  /* serviços */
  int nsvc_hits;
  struct { char name[9]; uint32_t calls; } svc_name[MAX_SERVICES];
  uint32_t svc_calls[0x100];     /* quantas vezes cada SVC foi chamado (diagnóstico) */
  KObj *srv_notif_event;
  uint8_t fs_arch[16];           /* arquivos abertos por fs:USER: tipo do archive de cada handle (FS_ARCH_*) */
  KObj *apt_notif, *apt_resume;  /* os dois eventos que APT:Initialize entrega ao aplicativo */
  int apt_signal;                /* parâmetro à espera do aplicativo (APTCMD_*; 0 = nenhum) */
  uint32_t apt_sender;           /* quem o enviou (APPID_*) */
  uint32_t apt_notification;     /* notificação pendente (0 = nenhuma) */
  uint8_t apt_buf[APPLET_PARAM]; /* os dados do parâmetro à espera */
  uint32_t apt_len;
  KObj *apt_obj;                 /* e o objeto que vai com ele */
  Applet applet;                 /* o miniaplicativo do sistema aberto por cima do jogo */
  void *y2r;                     /* o conversor de cor (y2r.c) */
  KObj *y2r_event;               /* evento de fim de transferência do conversor */
  struct Dsp *dsp;               /* o DSP em alto nível (dsp.c) */
  bool dsp_on;                   /* o jogo inicializou o pipe de áudio */
  uint64_t audio_next;           /* ciclos até o próximo quadro de áudio (160 amostras) */
  uint8_t *host_blocks[64];      /* memória compartilhada criada pelo sistema (GSP, HID, fonte...): fica viva até o fim, mesmo que o jogo feche o handle com ela mapeada */
  int nhost_blocks;
  uint8_t *font_host;            /* o bloco da fonte compartilhada (criado na primeira chamada) */
  uint8_t *gsp_shm;              /* memória compartilhada do GSP (informação dos framebuffers) */
  KObj *gsp_event;               /* evento de interrupção do GSP (VBlank) */
  struct { uint32_t addr_left, addr_right, stride, format; uint8_t valid; } fb[2]; /* o framebuffer que o jogo mandou exibir em cada tela (0 = superior, 1 = inferior) */
  KObj *hid_ev[5];               /* eventos de GetIPCHandles: pad 1, pad 2 (toque), acelerômetro, giroscópio, pad de depuração */
  uint8_t *hid_shm;              /* memória compartilhada do HID */
  RoModule ro[RO_MAX];           /* módulos CRO carregados por ldr:ro (e o estático) */
  RoModule *ro_crs;              /* o módulo estático (CRS), o próprio executável do jogo */
  void (*parallel_for)(void (*fn)(void *, int), void *ctx, int count); /* o frontend pode oferecer um laço paralelo: fn(ctx, i) para i em [0, count) em threads */
  int nthreads;                  /* quantas threads o laço paralelo usa (0 ou 1 = a rasterização roda na thread do motor) */
  bool trace_gpu;                /* imprime cada escrita de registrador da GPU */
  char creator[16];              /* quem está executando (SVC ou serviço): dá nome aos objetos criados, só para depuração */
  uint8_t *sys_romfs[3];         /* os RomFS sintéticos dos títulos do sistema (lista de palavras proibidas, lista de países, certificados) */
  uint32_t sys_romfs_size[3];
  struct FsStore *fs;            /* a árvore dos archives graváveis (saves) */
  char save_path[512];           /* arquivo onde ela é gravada (vazio = só em memória) */
  int lock_fd;                   /* trava do save (-1 = sem trava) */
  struct Uds *uds;               /* a rede local (uds.c) */
  struct Ir *ir;                 /* o infravermelho (ir.c) */
  struct Frd *frd;               /* a lista de amigos (frd.c) */
  struct Http *http;             /* as páginas (http.c) */
  struct Boss *boss;             /* o SpotPass (boss.c) */
  struct Soc *soc;               /* os sockets (soc.c) */
  struct Nex *nex;               /* o servidor de jogos (nex.c) */
  char gts_path[600];            /* o depósito do GTS (gts.h); vazio = só em memória */
  struct Depot *depot;           /* os armários entre computadores (depot.c) */
  void *gts_store;               /* o depósito do GTS, quando não há arquivo */
  void *videos;                  /* os vídeos de batalha, quando não há arquivo (video.c) */
  struct NexGame *nexgame;       /* o que os métodos guardam (nexgame.c) */
  struct NexP2p *nexp2p;         /* a tradução da conversa direta entre os jogos (nexp2p.c) */
  struct Cec *cec;               /* o StreetPass (cecd.c) */
  struct Cam *cam;               /* as câmeras (cam.c) */
  N3dsIdent ident;
  bool lock_busy;                /* o save já está aberto em outra janela */
  unsigned save_pause_ms;        /* só para teste (--save-lento MS[:DEPOIS]): espera entre o arquivo temporário pronto e a troca pelo save, para o teste de queda de energia matar o processo aí */
  unsigned save_pause_after;     /* a espera só vale a partir da gravação seguinte a esta quantidade (as primeiras deixam um save intermediário íntegro no disco) */
  unsigned save_count;           /* gravações concluídas (só conta com a espera ligada) */
  void (*delay_ms)(unsigned ms); /* a espera em si (o motor não conhece o SDL); NULL = sem espera */
  char fs_prefix[16][32];        /* prefixo de cada archive gravável aberto em fs_arch */
  const HrOps *hr;               /* NULL = só a resolução do aparelho */
  uint8_t hr_extra;              /* o quadro extra (pica_mid.h), a pedido do espelho: 0 = desligado, 1 = só guarda as cenas, 2 = também monta a do meio */
  struct Pica *gpu;              /* estado da GPU em software (criado na primeira lista de comandos) */
  uint8_t gsp_pend[8];           /* interrupções dos comandos GX já executados, entregues pouco depois (a GPU de verdade é assíncrona) */
  uint64_t gsp_due;              /* instante (em ciclos) em que as interrupções pendentes saem; 0 = nenhuma agendada */
  KObj *dsp_sem;                 /* evento do semáforo do DSP (GetSemaphoreEventHandle) */
  KObj *dsp_pipe_ev[4];          /* eventos de interrupção registrados por RegisterInterruptEvents (canal do pipe 0 a 3) */
  uint8_t dsp_pipe[64];          /* o que o "DSP" devolve ao ler o pipe do protocolo de áudio (canal 2) */
  uint32_t dsp_pipe_len, dsp_pipe_pos;
  uint8_t dsp_pipe3[32];         /* a resposta do "decodificador AAC" (canal 3, o pipe binário): uma mensagem de 0x20 bytes */
  uint32_t dsp_pipe3_len, dsp_pipe3_pos;
  uint32_t buttons;
  int16_t circle_x, circle_y;
  int64_t clock_offset;          /* o relógio do console: segundos somados ao do PC quando clock_set */
  bool clock_set;
  uint64_t clk_tick; int64_t clk_host; /* o último n3ds_clock_sync: o tick do console e o instante do PC (ms; 0 = nenhum) */
  bool touch_down;
  int touch_x, touch_y;

  /* diagnóstico */
  char warn[512];
  bool trace_services;           /* imprime cada pedido de serviço (stderr) */
  bool trace_net;                /* só os da rede local, sem os de dados, com o quadro */
  uint32_t last_unsupported_svc;
  char last_unsupported_service[24];
  uint32_t last_unsupported_cmd;
  uint8_t cfg_lang;              /* idioma do console (bloco 0x000A0002 do cfg:u); vale só se cfg_lang_set (o padrão é o inglês) */
  bool cfg_lang_set;
  SvcMiss miss[96];              /* tudo o que o jogo chamou e o motor não implementa (veja svc_miss) */
  int nmiss;
  uint64_t frames;
  uint64_t (*clock_ns)(void);    /* só com --tempos: o relógio monotônico do anfitrião (o motor não conhece o SDL) */
  void (*breathe)(void);         /* chamada de 3 a 4 vezes por quadro, entre dois trechos: a janela arrastada acompanha o mouse (winpump.h); NULL = nada. Não mexe na máquina */
  void (*between)(void);         /* chamada muitas vezes por quadro, entre dois desenhos: a imagem que espera a hora de aparecer (pace_present_later); NULL = nada. Não mexe na máquina */
  uint64_t prof_gpu_ns, prof_dsp_ns; /* tempo acumulado nos comandos GX e no DSP; o resto do quadro é CPU e serviços */
  uint64_t prof_pica_ns[5];          /* dentro dos desenhos: preparo de texturas e luz, vértices e montagem, rasterização (parede), soma dos tempos das faixas e soma da faixa mais lenta de cada desenho */
  uint64_t prof_gx_ns[5];            /* o tempo dos comandos GX por tipo: DMA, lista de comandos, preenchimento, transferência de exibição e cópia de textura */
};

/* memória (mem.c) */
bool n3ds_mem_init(N3DS *n);
void n3ds_mem_free(N3DS *n);
void mem_map(N3DS *n, uint32_t va, uint8_t *host, uint32_t len, int perm); /* mapeia páginas inteiras sobre o buffer do host */
void mem_unmap(N3DS *n, uint32_t va, uint32_t len);
bool mem_is_mapped(const N3DS *n, uint32_t va);
long fcram_alloc_run(N3DS *n, uint32_t pages); /* primeira faixa contígua livre da região do aplicativo: índice da 1ª página, ou -1 */
void fcram_free_run(N3DS *n, uint32_t first_page, uint32_t pages);
uint32_t fcram_free_pages(const N3DS *n);
uint8_t mem_rd8(Cpu *c, uint32_t a);
uint16_t mem_rd16(Cpu *c, uint32_t a);
uint32_t mem_rd32(Cpu *c, uint32_t a);
void mem_wr8(Cpu *c, uint32_t a, uint8_t v);
void mem_wr16(Cpu *c, uint32_t a, uint16_t v);
void mem_wr32(Cpu *c, uint32_t a, uint32_t v);
/* acesso do sistema (serviços, carregador), sem falha de CPU: false se a faixa não está mapeada */
bool sys_read(N3DS *n, uint32_t va, void *dst, uint32_t len);
bool sys_write(N3DS *n, uint32_t va, const void *src, uint32_t len);
uint32_t sys_rd32(N3DS *n, uint32_t va);
void sys_wr32(N3DS *n, uint32_t va, uint32_t v);

/* carregador (loader.c) */
bool ncch_parse(N3DS *n, const char *path, uint64_t offset, uint64_t size, char *err, size_t errn); /* abre a ROM e lê os cabeçalhos; recusa imagens criptografadas */
uint8_t *ncch_read_code(N3DS *n, uint32_t *size_out, char *err, size_t errn); /* ExeFS ".code" já descomprimido (malloc) */
bool ncch_load_process(N3DS *n, char *err, size_t errn);                       /* mapeia código, pilha e cria a thread principal */
bool lz_backward_decompress(const uint8_t *in, uint32_t n, uint8_t **out, uint32_t *outn);
bool romfs_lookup(N3DS *n, const char *path, RomfsEntry *e); /* "/a/b/c" */
bool romfs_read(N3DS *n, const RomfsEntry *e, uint64_t pos, void *dst, size_t len);
int romfs_count(N3DS *n, uint32_t *total_bytes); /* percorre toda a árvore: número de arquivos e bytes (diagnóstico/teste) */

/* kernel (kernel.c) */
void kernel_init(N3DS *n);
Thread *kernel_create_thread(N3DS *n, uint32_t entry, uint32_t arg, uint32_t stack_top, int prio, int core);
bool n3ds_set_language(N3DS *n, const char *code);               /* services.c: ja en fr de it es zh ko nl pt ru tw; false se o código não existe */
void svc_miss(N3DS *n, const char *name, uint32_t cmd);          /* services.c: anota uma chamada sem implementação */
void svc_miss_report(const N3DS *n, FILE *f);                    /* a lista, uma linha por serviço e comando, com a contagem */
void kernel_run(N3DS *n, uint64_t cycles); /* avança o tempo e executa os núcleos */
void kernel_svc(Cpu *c, uint32_t num);
KObj *kobj_new(N3DS *n, int type);
uint32_t kobj_handle(N3DS *n, KObj *o);   /* insere na tabela e devolve o handle */
KObj *kobj_get(N3DS *n, uint32_t handle, int type);
void kobj_signal(N3DS *n, KObj *o);
void kernel_sleep(N3DS *n, Thread *t);    /* a thread do pedido em andamento dorme até kernel_wake: é como um serviço deixa a resposta para depois */
void kernel_sleep_ns(N3DS *n, Thread *t, int64_t ns); /* idem, e ela acorda sozinha depois desse tempo */
void kernel_wake(N3DS *n, Thread *t);
Thread *kernel_current(Cpu *c);

/* serviços (services.c) */
enum { SVC_NONE = 0, SVC_SRV, SVC_APT, SVC_GSP, SVC_HID, SVC_FS, SVC_CFG, SVC_PTM, SVC_DSP, SVC_LDR, SVC_STUB, SVC_FSFILE, SVC_IR, SVC_CEC, SVC_CAM, SVC_FRD, SVC_AC, SVC_SOC, SVC_HTTP, SVC_BOSS, SVC_FSDIR, SVC_Y2R, SVC_ERRF, SVC_UDS, SVC_COUNT };
void services_init(N3DS *n);
void y2r_request(Cpu *c, KObj *s, uint32_t *cmd); void y2r_free(N3DS *n); /* y2r.c */
void dsp_tick(N3DS *n); void dsp_load_component(N3DS *n, uint32_t addr, uint32_t size); void dsp_free(N3DS *n); void dsp_report(const N3DS *n, FILE *f); /* dsp.c */
#define AUDIO_TICK_CYCLES 1310703u /* ARM11_HZ * 160 / 32728,5 */
typedef struct { const char *path; const uint8_t *data; uint64_t size; } RomfsSrc; /* romfs_build.c */
uint8_t *romfs_build(const RomfsSrc *files, int count, uint32_t *size_out);
/* fs_save.c: os archives graváveis */
typedef struct FsStore FsStore;
enum { FSK_SAVE = 1, FSK_EXT, FSK_SYSSAVE, FSK_SDMC };
bool n3ds_set_save_path(N3DS *n, const char *path); /* false se outra janela já usa o save */
void fsstore_save(N3DS *n); void fsstore_load(N3DS *n); void fsstore_free(N3DS *n); void fsstore_flush(N3DS *n);
bool fsstore_is_archive(uint32_t id);
uint32_t fsstore_open_archive(N3DS *n, uint32_t id, const uint8_t *path, uint32_t len, char *prefix, size_t cap);
uint32_t fsstore_format(N3DS *n, uint32_t id, const uint8_t *path, uint32_t len, uint32_t dirs, uint32_t files);
bool fsstore_format_info(N3DS *n, const char *prefix, uint32_t out[3]);
uint32_t fsstore_delete_archive(N3DS *n, uint32_t id, const uint8_t *path, uint32_t len);
uint32_t fsstore_create_file(N3DS *n, const char *prefix, const char *path, uint64_t size);
uint32_t fsstore_create_dir(N3DS *n, const char *prefix, const char *path);
bool fsstore_has_dir(N3DS *n, const char *prefix, const char *path);
uint32_t fsstore_delete(N3DS *n, const char *prefix, const char *path, bool want_dir, bool recursive);
int fsstore_open_file(N3DS *n, const char *prefix, const char *path, uint32_t flags, uint32_t *err);
uint64_t fsstore_size(N3DS *n, int idx);
uint32_t fsstore_read(N3DS *n, int idx, uint64_t off, uint8_t *dst, uint32_t len, uint32_t *got);
uint32_t fsstore_write(N3DS *n, int idx, uint64_t off, const uint8_t *src, uint32_t len, uint32_t *wrote);
uint32_t fsstore_set_size(N3DS *n, int idx, uint64_t size);
const uint8_t *fsstore_photo(N3DS *n, const char **name, size_t *size); /* a próxima foto que o jogo acabou de gravar no cartão SD, uma vez cada; NULL = nenhuma */
uint32_t fsstore_rename(N3DS *n, const char *prefix, const char *from, const char *to, bool dir);
int fsstore_list(N3DS *n, const char *prefix, const char *path, int which, char *name, size_t cap, bool *is_dir, uint64_t *size);
void pica_process_list(N3DS *n, uint32_t va, uint32_t size); /* pica.c */
void pica_free(N3DS *n);
void pica_mid_screen(N3DS *n, int screen); /* o quadro extra: a imagem de uma tela ficou pronta (0 = de cima) */
bool pica_mid_cut(const N3DS *n);           /* a última cena não continua a anterior: não há meio entre as duas */
void pica_stat_reset(N3DS *n);
uint64_t pica_stat(const N3DS *n, int which); /* 0: fragmentos desenhados, 1: desenhos (totais da execução, para o --tempos) */
void gpu_memory_fill(N3DS *n, const uint32_t *w);      /* gpu.c: w = o comando GX inteiro (w[0] = id) */
void gpu_display_transfer(N3DS *n, const uint32_t *w);
void gpu_texture_copy(N3DS *n, const uint32_t *w);
void gpu_dma(N3DS *n, const uint32_t *w);
bool gpu_screen_rgba(N3DS *n, int screen, uint32_t *out);
const uint8_t *gpu_screen_src(N3DS *n, int screen, uint32_t *stride, int *fmt);
void ldr_request(Cpu *c, KObj *s, uint32_t *cmd); /* ro.c */
uint8_t *host_block_new(N3DS *n, size_t size);
uint32_t service_connect(N3DS *n, const char *name, KObj **session_out);
#define IPC_WORDS 80 /* o comando de um serviço: 64 palavras e as 16 dos buffers estáticos do TLS; quem chama service_request passa todas, porque os serviços leem de cmd[64] em diante */
void service_request(Cpu *c, KObj *session, uint32_t *cmd); /* cmd = buffer de comando no TLS (já copiado para o host); a resposta volta nele */
void services_vblank(N3DS *n);
void services_gsp_deliver(N3DS *n); /* entrega as interrupções dos comandos GX pendentes */

/* sistema (sys.c) */
bool n3ds_init(N3DS *n);
bool uds_init(N3DS *n);                            /* uds.c */
void n3ds_free(N3DS *n);
bool n3ds_load(N3DS *n, const char *rom, char *err, size_t errn);
bool n3ds_load_at(N3DS *n, const char *rom, uint64_t offset, uint64_t size, char *err, size_t errn); /* a imagem começa em `offset` do arquivo e tem `size` bytes (0 = até o fim): o .exe do Windows traz a ROM no fim dele */
void n3ds_map_kernel_pages(N3DS *n);                /* página de configuração, página compartilhada e as páginas de TLS */
void n3ds_run_frame(N3DS *n);
void n3ds_set_keys(N3DS *n, uint32_t keys);
/* o pipe binário do DSP (canal 3): responde ao pedido de 0x20 bytes do "decodificador AAC" (dsp.c) */
void dsp_aac_request(N3DS *n, const uint8_t req[32], uint8_t resp[32]);
void n3ds_set_parallel(N3DS *n, void (*pf)(void (*fn)(void *, int), void *ctx, int count), int nthreads);
void n3ds_set_input(N3DS *n, uint32_t keys, int cx, int cy, bool touch, int tx, int ty); /* botões, círculo analógico (-156 a 156) e toque (0-319, 0-239) */
void n3ds_set_clock_at(N3DS *n, int64_t offset, bool set, int64_t host_now); /* igual, com o instante do PC dado: quem calculou `offset` a partir dele usa o mesmo instante e o segundo não pode virar no meio */
void n3ds_set_clock(N3DS *n, int64_t offset, bool set);   /* o relógio do console: a hora local do PC ou o tempo real (UTC) mais `offset` segundos */
void n3ds_clock_sync(N3DS *n, int64_t host_ms);           /* a cada quadro, com janela: mantém o relógio do jogo no do PC quando o jogo não anda no tempo real (turbo, menu aberto); host_ms: ms desde 1970, UTC */
int64_t n3ds_clock_now(const N3DS *n);                    /* a hora que o jogo lê agora, em ms desde 1970 (sem fuso) */
int n3ds_take_audio(N3DS *n, int16_t *out, int max_frames); /* quadros estéreo de som gerados desde a última chamada (0 enquanto o DSP não gera som) */
