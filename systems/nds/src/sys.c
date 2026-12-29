#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compat.h"
#include <sys/stat.h>
#include <unistd.h>

#include "hires.h"
#include "nds.h"
#include "savefile.h"
#include "wifi_ar.h"
#ifdef DS_LINK_ENSAIO
#include "link_ensaio.h"
#endif
#include "timing.h"

/* Agenda de eventos, interrupções, DMA, temporizadores, IPC, divisão/raiz e a carga/partida da ROM. */

enum { SLICE = 128 };
#define EV_NONE INT64_MAX

void nds_event_set(NDS *n, int id, int64_t when) { n->ev[id] = when; }

/* ---------------- interrupções ---------------- */

void irq_update(NDS *n) {
  for (int cpu = 0; cpu < 2; cpu++) {
    Cpu *c = cpu ? &n->c7 : &n->c9;
    bool pend = (n->ie[cpu] & n->iflag[cpu]) != 0;
    c->irq_line = n->ime[cpu] && pend;
    if (pend && c->halted) { c->halted = false; if (c->time < n->now) c->time = n->now; }
  }
}

void nds_raise_irq(NDS *n, int cpu, int bit) {
  n->iflag[cpu] |= 1u << bit;
  irq_update(n);
}

void nds_halt(NDS *n, int cpu) {
  Cpu *c = cpu ? &n->c7 : &n->c9;
  if (!(n->ie[cpu] & n->iflag[cpu])) c->halted = true;
}

/* ---------------- entrada ---------------- */

/* a condição do KEYCNT: interrupção ligada e os botões escolhidos apertados (qualquer um, ou todos se o bit 15 estiver ligado) */
static bool keypad_cond(uint16_t cnt, uint16_t keys) {
  if (!(cnt & 0x4000)) return false;
  uint16_t sel = cnt & 0x3FF, k = keys & 0x3FF;
  return (cnt & 0x8000) ? (sel && (k & sel) == sel) : (k & sel) != 0;
}

/* a interrupção vem na borda: quando a condição passa de falsa para verdadeira, não a cada quadro em que ela continua verdadeira */
void keypad_irq_check(NDS *n, int cpu, uint16_t old_cnt, uint16_t old_keys) {
  if (keypad_cond(n->keycnt[cpu], n->keys) && !keypad_cond(old_cnt, old_keys)) nds_raise_irq(n, cpu, IRQ_KEYPAD);
}

void nds_set_keys(NDS *n, uint16_t keys) {
  uint16_t old = n->keys;
  n->keys = keys & 0xFFF;
  for (int cpu = 0; cpu < 2; cpu++) keypad_irq_check(n, cpu, n->keycnt[cpu], old);
}

void nds_set_touch(NDS *n, bool down, int x, int y) {
  n->pen = down;
  n->pen_x = x < 0 ? 0 : x > 255 ? 255 : x;
  n->pen_y = y < 0 ? 0 : y > 191 ? 191 : y;
}

/* ---------------- DMA ---------------- */

static void dma_run(NDS *n, int cpu, int ch, uint32_t max_units) {
  Dma *d = &n->dma[cpu][ch];
  Cpu *c = cpu ? &n->c7 : &n->c9;
  uint32_t cnt = d->cnt;
  int size = (cnt & (1u << 26)) ? 4 : 2;
  int sc = (cnt >> 23) & 3, dc = (cnt >> 21) & 3;
  uint32_t units = d->n < max_units ? d->n : max_units;
  uint32_t s = d->s, dd = d->d;
  uint32_t src0 = s, dst0 = dd;
  n->g3.in_dma = cpu == 0; /* as palavras que o DMA põe na FIFO de geometria não fazem o processador esperar (ele está parado enquanto o DMA roda) */
  for (uint32_t i = 0; i < units; i++) {
    uint32_t v = dma_rd(n, cpu, s, size);
    dma_wr(n, cpu, dd, v, size);
    if (sc == 0 || sc == 3) s += size; else if (sc == 1) s -= size;
    if (dc == 0 || dc == 3) dd += size; else if (dc == 1) dd -= size;
  }
  n->g3.in_dma = false;
  d->s = s;
  d->d = dd;
  d->n -= units;
  if (c->tmode) { /* temporização do barramento: a duração vem da tabela medida; escrita por instrução substitui o custo dela, evento adianta o relógio */
    int64_t dt = tm_dma(src0, dst0, size, sc, dc, units);
    if (c->in_exec) c->dma_stall += dt; else c->time += dt;
  } else c->time += (int64_t)units * 2;
  if (d->n) return;
  int timing = cpu == 0 ? (cnt >> 27) & 7 : (cnt >> 28) & 3;
  if (cnt & (1u << 30)) nds_raise_irq(n, cpu, IRQ_DMA0 + ch);
  if ((cnt & (1u << 25)) && timing != 0) { /* repetir: recarrega a contagem (e o destino, se pedido) */
    uint32_t mask = cpu == 0 ? 0x1FFFFF : (ch == 3 ? 0xFFFF : 0x3FFF);
    d->n = cnt & mask;
    if (!d->n) d->n = mask + 1;
    if (dc == 3) d->d = d->dad;
  } else {
    d->active = false;
    d->cnt &= ~(1u << 31);
  }
}

void dma_ctrl_write(NDS *n, int cpu, int ch) {
  Dma *d = &n->dma[cpu][ch];
  uint32_t cnt = d->cnt;
  if (!(cnt & (1u << 31))) { d->active = false; return; }
  if (d->active) return; /* já em andamento: só atualiza os campos */
  d->active = true;
  d->s = d->sad;
  d->d = d->dad;
  uint32_t mask = cpu == 0 ? 0x1FFFFF : (ch == 3 ? 0xFFFF : 0x3FFF);
  d->n = cnt & mask;
  if (!d->n) d->n = mask + 1;
  int timing = cpu == 0 ? (cnt >> 27) & 7 : (cnt >> 28) & 3;
  if (timing == 0) dma_run(n, cpu, ch, 0xFFFFFFFF);
  else if (cpu == 0 && timing == 7) g3_dma7_try(n); /* só transfere com a FIFO de geometria abaixo de metade, 112 palavras por vez */
}

/* o DMA de modo 7 (FIFO de geometria) em andamento, e um pedido seu: até 112 palavras em cada canal */
bool nds_dma7_active(const NDS *n) {
  for (int ch = 0; ch < 4; ch++) {
    const Dma *d = &n->dma[0][ch];
    if (d->active && ((d->cnt >> 27) & 7) == 7) return true;
  }
  return false;
}

void nds_dma7_burst(NDS *n) { dma_trigger(n, 0, 7); }

void dma_trigger(NDS *n, int cpu, int timing) {
  for (int ch = 0; ch < 4; ch++) {
    Dma *d = &n->dma[cpu][ch];
    if (!d->active) continue;
    int t = cpu == 0 ? (d->cnt >> 27) & 7 : (d->cnt >> 28) & 3;
    if (t != timing) continue;
    bool cart = (cpu == 0 && t == 5) || (cpu == 1 && t == 2);
    dma_run(n, cpu, ch, cart ? 1 : (cpu == 0 && t == 7) ? 112 : 0xFFFFFFFF);
  }
}

/* ---------------- temporizadores ---------------- */

static const int PRESCALE[4] = {1, 7, 9, 11}; /* log2 do divisor em ciclos do ARM9 (o relógio do barramento é metade) */

static int64_t timer_overflow_time(const Timer *tm) {
  return tm->t0 + ((int64_t)(0x10000 - tm->start_val) << tm->shift);
}

static void timer_schedule(NDS *n, int cpu, int t) {
  Timer *tm = &n->timer[cpu][t];
  int id = (cpu ? EV_TIMER7 : EV_TIMER9) + t;
  n->ev[id] = (tm->on && !tm->cascade) ? timer_overflow_time(tm) : EV_NONE;
}

uint16_t timer_read(NDS *n, int cpu, int t) {
  Timer *tm = &n->timer[cpu][t];
  if (!tm->on || tm->cascade) return (uint16_t)tm->start_val;
  int64_t now = cpu ? n->c7.time : n->c9.time;
  int64_t v = tm->start_val + ((now - tm->t0) >> tm->shift);
  return (uint16_t)(v > 0xFFFF ? 0xFFFF : v);
}

void timer_write_reload(NDS *n, int cpu, int t, uint16_t v) { n->timer[cpu][t].reload = v; }

void timer_write_ctrl(NDS *n, int cpu, int t, uint16_t v) {
  Timer *tm = &n->timer[cpu][t];
  int64_t now = cpu ? n->c7.time : n->c9.time;
  if (tm->on && !tm->cascade) tm->start_val = timer_read(n, cpu, t);
  bool was = tm->on;
  tm->cnt = v & 0xC7;
  tm->shift = PRESCALE[v & 3];
  tm->cascade = (v & 4) && t > 0;
  tm->on = (v & 0x80) != 0;
  if (tm->on && !was) tm->start_val = tm->reload;
  tm->t0 = now;
  timer_schedule(n, cpu, t);
}

static void timer_overflow(NDS *n, int cpu, int t, int64_t when) {
  Timer *tm = &n->timer[cpu][t];
  tm->start_val = tm->reload;
  tm->t0 = when;
  if (tm->cnt & 0x40) nds_raise_irq(n, cpu, IRQ_TIMER0 + t);
  if (t < 3) {
    Timer *nx = &n->timer[cpu][t + 1];
    if (nx->on && nx->cascade) {
      if (++nx->start_val > 0xFFFF) timer_overflow(n, cpu, t + 1, when);
    }
  }
  timer_schedule(n, cpu, t);
}

/* ---------------- IPC ---------------- */

void ipc_sync_write(NDS *n, int cpu, uint16_t v) {
  n->ipcsync[cpu] = (n->ipcsync[cpu] & ~0x4F00) | (v & 0x4F00);
  if ((v & 0x2000) && (n->ipcsync[cpu ^ 1] & 0x4000)) nds_raise_irq(n, cpu ^ 1, IRQ_IPCSYNC);
}

void ipc_fifocnt_write(NDS *n, int cpu, uint16_t v) {
  uint16_t old = n->fifocnt[cpu];
  Fifo *send = &n->fifo[cpu], *recv = &n->fifo[cpu ^ 1];
  if (v & 8) { /* esvazia a fila de envio */
    send->rd = send->wr = send->cnt = 0;
    if (n->fifocnt[cpu] & 4) nds_raise_irq(n, cpu, IRQ_IPCSEND);
  }
  if (v & 0x4000) n->fifocnt[cpu] &= ~0x4000;
  n->fifocnt[cpu] = (n->fifocnt[cpu] & ~0x8404) | (v & 0x8404);
  if (!(old & 4) && (v & 4) && send->cnt == 0) nds_raise_irq(n, cpu, IRQ_IPCSEND);
  if (!(old & 0x400) && (v & 0x400) && recv->cnt > 0) nds_raise_irq(n, cpu, IRQ_IPCRECV);
}

void ipc_fifo_send(NDS *n, int cpu, uint32_t v) {
  if (!(n->fifocnt[cpu] & 0x8000)) return;
  Fifo *f = &n->fifo[cpu];
  if (f->cnt >= 16) { n->fifocnt[cpu] |= 0x4000; return; }
  f->q[f->wr] = v;
  f->wr = (f->wr + 1) & 15;
  f->cnt++;
#ifdef POKE_TRACE
  { /* Registro das palavras enviadas pela FIFO IPC (PXI) em arquivo: POKE_PXI_LOG="arquivo:max" (só em -DPOKE_TRACE). Linha: núcleo que enviou, tempo desse núcleo, palavra. */
    static FILE *fp; static int tried; static long left;
    if (!tried) { tried = 1; const char *e = getenv("POKE_PXI_LOG"); char path[300] = ""; long mx = 0; if (e && sscanf(e, "%299[^|]|%ld", path, &mx) == 2) { fp = fopen(path, "w"); left = mx; } }
    if (fp && left > 0) { left--; fprintf(fp, "%d t=%lld v=%08X" "\n", cpu, (long long)(cpu ? n->c7.time : n->c9.time), v); fflush(fp); }
  }
#endif
  if (f->cnt == 1 && (n->fifocnt[cpu ^ 1] & 0x400)) nds_raise_irq(n, cpu ^ 1, IRQ_IPCRECV);
}

uint32_t ipc_fifo_recv(NDS *n, int cpu) {
  Fifo *f = &n->fifo[cpu ^ 1];
  if (!(n->fifocnt[cpu] & 0x8000)) return f->cnt ? f->q[f->rd] : f->last;
  if (f->cnt == 0) { n->fifocnt[cpu] |= 0x4000; return f->last; }
  uint32_t v = f->q[f->rd];
  f->last = v;
  f->rd = (f->rd + 1) & 15;
  f->cnt--;
  if (f->cnt == 0 && (n->fifocnt[cpu ^ 1] & 4)) nds_raise_irq(n, cpu ^ 1, IRQ_IPCSEND);
  return v;
}

/* ---------------- divisão e raiz quadrada ---------------- */

static void div_done(NDS *n) {
  int mode = n->divcnt & 3;
  int64_t num, den;
  if (mode == 0) { num = (int32_t)n->div_num; den = (int32_t)n->div_den; }
  else if (mode == 1) { num = (int64_t)n->div_num; den = (int32_t)n->div_den; }
  else { num = (int64_t)n->div_num; den = (int64_t)n->div_den; }
  n->divcnt &= ~0xC000; /* a conta acabou: o bit de ocupado cai e o de erro é refeito */
  int64_t q, r;
  if (den == 0) {
    /* comportamento do divisor segundo a documentação e outros emuladores (não conferido num aparelho): o flag de erro só liga com o divisor
     * de 64 bits inteiro zerado; no modo de 32 bits a palavra alta do quociente vem invertida */
    q = num < 0 ? 1 : -1;
    r = num;
    if (mode == 0) q ^= (int64_t)0xFFFFFFFF00000000ull;
  } else if (num == INT64_MIN && den == -1) {
    q = INT64_MIN; r = 0;
  } else if (mode == 0 && num == INT32_MIN && den == -1) {
    q = 0x80000000LL; r = 0;
  } else {
    q = num / den;
    r = num % den;
  }
  n->div_res = (uint64_t)q;
  n->div_rem = (uint64_t)r;
  if (n->div_den == 0) n->divcnt |= 0x4000; /* o flag de divisão por zero olha o divisor de 64 bits inteiro, qualquer que seja o modo */
}

/* Uma escrita no controle ou em um operando liga o bit de ocupado e (re)começa a espera: 18 ciclos do barramento (36 do ARM9) no modo de 32 bits e 34 (68) nos outros; o resultado só aparece
 * ao fim dela (como no melonDS). Quem lê os registradores (div_sync) completa a conta se o tempo do ARM9 já passou. */
void div_start(NDS *n) {
  n->divcnt |= 0x8000;
  n->div_at = n->c9.time + ((n->divcnt & 3) == 0 ? 36 : 68);
}

void div_sync(NDS *n) {
  if ((n->divcnt & 0x8000) && n->c9.time >= n->div_at) div_done(n);
}

static void sqrt_done(NDS *n) {
  n->sqrtcnt &= ~0x8000;
  uint64_t v = (n->sqrtcnt & 1) ? n->sqrt_param : (uint32_t)n->sqrt_param;
  uint64_t r = 0, bit = 1ull << 62;
  while (bit > v) bit >>= 2;
  while (bit) {
    if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
    else r >>= 1;
    bit >>= 2;
  }
  n->sqrt_res = (uint32_t)r;
}

/* A raiz espera 13 ciclos do barramento (26 do ARM9) depois de uma escrita no controle ou no operando. */
void sqrt_start(NDS *n) {
  n->sqrtcnt |= 0x8000;
  n->sqrt_at = n->c9.time + 26;
}

void sqrt_sync(NDS *n) {
  if ((n->sqrtcnt & 0x8000) && n->c9.time >= n->sqrt_at) sqrt_done(n);
}

/* ---------------- linhas de vídeo ---------------- */

static void dispstat_line(NDS *n) {
  for (int cpu = 0; cpu < 2; cpu++) {
    uint16_t *ds = &n->dispstat[cpu];
    uint16_t cmp = (uint16_t)(((*ds >> 8) & 0xFF) | ((*ds & 0x80) << 1));
    bool match = n->line == cmp;
    *ds = (*ds & ~7) | (n->line >= 192 && n->line != 262 ? 1 : 0) | (match ? 4 : 0);
    if (match && (*ds & 0x20)) nds_raise_irq(n, cpu, IRQ_VCOUNT);
  }
}

/* ---------------- FIFO de exibição pela memória principal ---------------- */

/* DISP_MMEM_FIFO (0x04000068, só o motor A): guarda dois pixels de 15 bits por escrita de 32 bits e o ponteiro de escrita anda de 2 em 2 (como no melonDS: a escrita de 16 bits na parte
 * baixa guarda sem andar, a da parte alta guarda e anda; de 8 bits repete o byte nos dois lados do pixel). */
void dfifo_write(NDS *n, uint32_t v, uint32_t mask) {
  uint8_t w = n->dfifo_w;
  if (mask == 0xFFFFFFFFu) { n->dfifo[w] = (uint16_t)v; n->dfifo[w + 1] = (uint16_t)(v >> 16); n->dfifo_w = (w + 2) & 15; }
  else if (mask == 0xFFFFu) n->dfifo[w] = (uint16_t)v;
  else if (mask == 0xFFFF0000u) { n->dfifo[w + 1] = (uint16_t)(v >> 16); n->dfifo_w = (w + 2) & 15; }
  else if (mask == 0xFFu) n->dfifo[w] = (uint16_t)((v & 0xFF) * 0x0101);
  else if (mask == 0xFF0000u) n->dfifo[w + 1] = (uint16_t)(((v >> 16) & 0xFF) * 0x0101);
  else if (mask == 0xFF000000u) n->dfifo_w = (w + 2) & 15;
}

static bool dma_in_mode(const NDS *n, int cpu, int timing) {
  for (int ch = 0; ch < 4; ch++) {
    const Dma *d = &n->dma[cpu][ch];
    if (d->active && (int)(cpu == 0 ? (d->cnt >> 27) & 7 : (d->cnt >> 28) & 3) == timing) return true;
  }
  return false;
}

static void dfifo_sample(NDS *n, int offset, int num) {
  for (int i = 0; i < num; i++) { n->dfifo_line[offset + i] = n->dfifo[n->dfifo_r]; n->dfifo_r = (n->dfifo_r + 1) & 15; }
}

/* O controlador de vídeo lê a FIFO a cada linha visível, 8 pixels por vez, e a cada 8 pixels pede o DMA de modo 4 (a leitura anda 3 pixels atrás do pedido); a FIFO nunca esvazia: sem escrita nova,
 * o conteúdo se repete a cada 16 pixels. */
static void dfifo_line(NDS *n) {
  for (int x = 0; x <= 256; x += 8) {
    if (x > 0) dfifo_sample(n, x == 8 ? 0 : x - 11, x == 8 ? 5 : 8);
    if (x < 256) dma_trigger(n, 0, 4); else dfifo_sample(n, 253, 3);
  }
}

void nds_ev_line(NDS *n, int64_t when) {   /* o começo de uma linha de vídeo (público para o teste do VCOUNT) */
  n->line_start = when;
  if (n->vcount_next) {
#ifdef POKE_TRACE
    static int vsem = -1; if (vsem < 0) { const char *e = getenv("POKE_VCOUNT_SEM"); vsem = e && *e ? atoi(e) : 0; }
    n->line = vsem == 2 ? (n->line + 1) % LINES : (vsem == 1 ? n->vcount_next - 1 : n->vcount_next) % LINES;   /* 2 = ignora a escrita */   /* experimento: 1 = a linha seguinte tem o valor escrito (leitura do melonDS), 0 = o valor escrito + 1 */
#else
    n->line = n->vcount_next % LINES;
#endif
    n->vcount_next = 0;
  }   /* VCOUNT escrito: no começo da linha seguinte a contagem passa a ser o valor escrito e segue dali (a linha seguinte é o valor + 1; escrever o valor atual não muda nada) */
  else n->line = (n->line + 1) % LINES;
  LP_LINE(n);
  n->ev[EV_LINE] = when + LINE_CYCLES;
  n->ev[EV_HBLANK] = when + HBLANK_AT;
  if (n->line == G3_START || (n->fb3d_due && n->line < SCREEN_H)) g3_start(n); /* o jogo que escreve no VCOUNT pode pular a linha */
  dispstat_line(n);
  uint32_t dispcnt_a; memcpy(&dispcnt_a, n->eng_io[0], 4);
  if (n->line < SCREEN_H) n->dfifo_run = ((dispcnt_a >> 16) & 3) == 3 || ((n->dispcapcnt & (1u << 25)) && ((n->dispcapcnt >> 29) & 3) != 0) || dma_in_mode(n, 0, 4);
  if (n->line < SCREEN_H && n->dfifo_run) dfifo_line(n);
  if (n->line == SCREEN_H) {
    n->dfifo_r = n->dfifo_w = 0;
    ppu_vblank(n);
    hires_frame(n); /* antes de o 3D trocar de cena: o quadro que terminou mostra a anterior */
    g3_vblank(n);
    for (int cpu = 0; cpu < 2; cpu++) {
      if (n->dispstat[cpu] & 8) nds_raise_irq(n, cpu, IRQ_VBLANK);
      dma_trigger(n, cpu, 1);
    }
    n->frame_ready = true;
  }
}

/* A linha é desenhada no começo do HBlank (como no aparelho, o que o jogo escrever antes disso vale para ela) e só depois dispara o DMA de HBlank. */
static void ev_hblank(NDS *n) {
  n->ev[EV_HBLANK] = EV_NONE;
  for (int cpu = 0; cpu < 2; cpu++) {
    n->dispstat[cpu] |= 2;
    if (n->dispstat[cpu] & 0x10) nds_raise_irq(n, cpu, IRQ_HBLANK);
  }
  ppu_latch_dispcnt(n);
  ppu_update_windows(n, n->line);
  if (n->line < SCREEN_H) ppu_render_line(n, n->line);
  if (!ppu_skipping(n)) { /* quadro sem imagem: os objetos da próxima linha também não são desenhados */
    if (n->line < SCREEN_H - 1) ppu_prerender_objs(n, n->line + 1);
    else if (n->line == LINES - 1) ppu_prerender_objs(n, 0);
  }
  if (n->line < SCREEN_H) dma_trigger(n, 0, 2);
}

/* fim de uma transferência de SPI com a temporização do barramento: o byte recebido aparece, o bit de ocupado cai e a interrupção sai */
void spi_done(NDS *n) {
  n->spidata = n->spi_pend; n->spicnt &= ~0x80;
  if (n->spicnt & 0x4000) nds_raise_irq(n, 1, IRQ_SPI);
}
void auxspi_done(NDS *n) { n->aux_data = n->aux_pend; n->aux_spicnt &= ~0x80; }

static void dispatch(NDS *n, int id, int64_t when) {
  if (id == EV_LINE) nds_ev_line(n, when);
  else if (id == EV_HBLANK) ev_hblank(n);
  else if (id >= EV_TIMER9 && id < EV_TIMER9 + 4) timer_overflow(n, 0, id - EV_TIMER9, when);
  else if (id >= EV_TIMER7 && id < EV_TIMER7 + 4) timer_overflow(n, 1, id - EV_TIMER7, when);
  else if (id == EV_SPU) spu_tick(n, when);
  else if (id == EV_CART) cart_event_at(n, when);
  else if (id == EV_SPI) spi_done(n);
  else if (id == EV_AUXSPI) auxspi_done(n);
  else if (id == EV_WIFI) wifi_event(n, when);
  else if (id == EV_GX) g3_event(n, when);
}

/* os eventos vencidos (até now), em ordem de tempo; para se um deles pediu para esperar as outras janelas (a decisão de transmitir do chip, wifi_mac.c): ele fica pendente e é despachado na volta */
static inline int64_t next_event(const NDS *n) {
  int64_t t = EV_NONE;
  for (int i = 0; i < EV_COUNT; i++) t = n->ev[i] < t ? n->ev[i] : t;
  return t;
}
static void dispatch_due(NDS *n) {
  for (;;) {
    if (n->link_waiting) return;
    int best = -1;
    int64_t bt = EV_NONE;
    for (int i = 0; i < EV_COUNT; i++) if (n->ev[i] <= n->now && n->ev[i] < bt) { bt = n->ev[i]; best = i; }
    if (best < 0) return;
    n->ev[best] = EV_NONE;
    dispatch(n, best, bt);
  }
}

static void run_slice(NDS *n) {
  if (n->dl_on && dlplay_done(&n->dl)) nds_boot_download(n);   /* terminou o Download Play: dá a partida no programa recebido (sys.c) */
  int64_t next = next_event(n);
  if (next <= n->now) { dispatch_due(n); next = next_event(n); } /* o que ficou de uma espera do chip: antes de rodar as CPUs, como se não tivesse havido espera */
  if (n->link_waiting) return;
  int64_t target = n->now + SLICE;
  if (next < target || (n->c9.halted && n->c7.halted && next != EV_NONE)) target = next; /* com os dois processadores parados só um evento muda alguma coisa: vai direto a ele */
  if (target <= n->now) target = n->now + 1;
  if (n->link.enabled) { target = nds_link_limit(n, target); if (target <= n->now) return; } /* conectado: não passa do tempo do par + W (wifi_ar.c) */
#ifdef DS_LINK_ENSAIO
  if (n->ensaio) { target = ensaio_limit(n, target); if (target <= n->now) return; } /* F0.7: no limite do par (link_ensaio.h) */
#endif
  cpu_run(&n->c9, target);
  cpu_run(&n->c7, target);
  n->now = target;
  if (next_event(n) <= target) dispatch_due(n);
}

void nds_set_draw(NDS *n, bool on, bool next) {
  n->defer_3d = true;
  n->skip_draw = !on;
  n->next_draw = next;
}

static void run_frame_core(NDS *n);
void nds_run_frame(NDS *n) { LP_ENTER(n); run_frame_core(n); LP_LEAVE(n); }
static void run_frame_core(NDS *n) {
  n->frame_ready = false;
  if (n->fb3d_stale && !n->skip_draw) n->fb3d_due = G3_DUE_ALL; /* quadro desenhado depois de um 3D pulado (depois de uma pausa, por exemplo) */
  if (n->line < SCREEN_H || n->line >= G3_START) g3_start(n); /* de volta no meio de um quadro: a linha de desenhar já passou */
  n->link_waiting = false;
  while (!n->frame_ready && !n->reset_requested) { run_slice(n); if (n->link_waiting) break; } /* no limite do par: volta no meio do quadro; o laço espera o par e chama de novo */
  if (n->frame_ready) n->link_waiting = false;  /* o quadro fechou e depois um evento pediu espera (a decisão de transmitir): vale o quadro; o evento é despachado no começo do próximo, antes das CPUs */
}

/* ---------------- ROM, partida direta e liberação ---------------- */

static uint16_t crc16(const uint8_t *p, size_t len, uint16_t crc) {
  static const uint16_t t[8] = {0xC0C1, 0xC181, 0xC301, 0xC601, 0xCC01, 0xD801, 0xF001, 0xA001};
  for (size_t i = 0; i < len; i++) {
    crc ^= p[i];
    for (int j = 0; j < 8; j++) crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
  (void)t;
  return crc;
}

uint16_t nds_crc16(const uint8_t *p, size_t len, uint16_t init) { return crc16(p, len, init); }

/* o BIOS escreve cada binário pelo barramento do próprio processador: o do ARM7 pode ir para a WRAM dele (ex.: 0x037F8000) */
static void load_binary(NDS *n, bool arm9, uint32_t rom_off, uint32_t addr, uint32_t size) {
  for (uint32_t i = 0; i < size; i++) {
    uint32_t b = rom_off + i < n->rom_size ? n->rom[rom_off + i] : 0;
    if (arm9) bus9_wr8(n, addr + i, b); else bus7_wr8(n, addr + i, b);
  }
}

static uint32_t rd32le(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static void boot_set_cpus(NDS *n, uint32_t a9_entry, uint32_t a7_entry);

void nds_boot(NDS *n) {
  const uint8_t *h = n->rom_hdr;
  uint32_t a9_rom = rd32le(h + 0x20), a9_entry = rd32le(h + 0x24), a9_ram = rd32le(h + 0x28), a9_size = rd32le(h + 0x2C);
  uint32_t a7_rom = rd32le(h + 0x30), a7_entry = rd32le(h + 0x34), a7_ram = rd32le(h + 0x38), a7_size = rd32le(h + 0x3C);
  cpu_reset(&n->c9, n, true);
  cpu_reset(&n->c7, n, false);
  bios_init(n);
  n->wramcnt = 3; /* o BIOS entrega os 32 KB compartilhados ao ARM7: os jogos usam 0x037F8000 como memória do ARM7, separada da WRAM própria dele */
  load_binary(n, true, a9_rom, a9_ram, a9_size);
  load_binary(n, false, a7_rom, a7_ram, a7_size);
  /* cabeçalho e dados que o BIOS deixa na memória principal (espelhada em 0x027FFxxx) */
  memcpy(&n->ram[0x3FFE00], h, 0x170);
  uint32_t id = n->card_chip_id;
  memcpy(&n->ram[0x3FF800], &id, 4);
  memcpy(&n->ram[0x3FF804], &id, 4);
  memcpy(&n->ram[0x3FF808], h + 0x15E, 2);
  memcpy(&n->ram[0x3FF80A], h + 0x6C, 2);
  n->ram[0x3FF850] = 0x35; n->ram[0x3FF851] = 0x58;
  n->ram[0x3FF880] = 7; n->ram[0x3FF884] = 6;
  { uint32_t user_off = (uint32_t)(n->fw[0x20] | n->fw[0x21] << 8) << 3; /* onde as configurações do usuário estão no firmware */
    memcpy(&n->ram[0x3FF868], &user_off, 4);
    memcpy(&n->ram[0x3FF874], &n->fw[0x26], 2); /* CRC16 dos dados/gráficos */
    memcpy(&n->ram[0x3FF876], &n->fw[0x04], 2); } /* CRC16 do código da interface e do Wi-Fi */
  memcpy(&n->ram[0x3FFC00], &id, 4);
  memcpy(&n->ram[0x3FFC04], &id, 4);
  memcpy(&n->ram[0x3FFC08], h + 0x15E, 2);
  memcpy(&n->ram[0x3FFC0A], h + 0x6C, 2);
  n->ram[0x3FFC10] = 0x35; n->ram[0x3FFC11] = 0x58;
  n->ram[0x3FFC30] = 0xFF; n->ram[0x3FFC31] = 0xFF;
  n->ram[0x3FFC40] = 1;
  memcpy(&n->ram[0x3FFC80], &n->fw[0x3FE00], 0x70);

  boot_set_cpus(n, a9_entry, a7_entry);

  n->rtc_status1 = 0x02; /* modo de 24 horas */
  n->rcnt = 0x8000; /* valor inicial do RCNT depois do boot direto, como na referência */
  n->exmem = 0xE880;
  n->powcnt1 = 0x820F;
  n->powcnt2 = 1;
  n->postflg[0] = n->postflg[1] = 1;
  n->fifocnt[0] = n->fifocnt[1] = 0;
  n->line = 0;
#ifdef POKE_TRACE
  { const char *e = getenv("POKE_LINE_OFFSET"); if (e && *e) n->line = atoi(e) % LINES; }   /* experimento (só -DPOKE_TRACE): começa o vídeo desta máquina em outra linha, para ver o efeito da fase entre duas janelas */
#endif
  n->line_start = 0;
  n->vcount_next = 0;
  n->obj_mos_latch[0] = n->obj_mos_latch[1] = true;
  n->now = 0;
  for (int i = 0; i < EV_COUNT; i++) n->ev[i] = EV_NONE;
  n->ev[EV_LINE] = LINE_CYCLES;
  n->ev[EV_HBLANK] = HBLANK_AT;
  spu_reset(n);
  wifi_reset(n);
  vram_remap(n);
  irq_update(n);
}

/* os registradores e o modo dos dois processadores como o firmware os entrega a um programa (a mesma partida do jogo da cartão e do programa baixado) */
static void boot_set_cpus(NDS *n, uint32_t a9_entry, uint32_t a7_entry) {
  Cpu *c = &n->c9;
  c->cp_dtcm = 0x0300000A; c->cp_itcm = 0x20; /* DTCM de 16 KB em 0x03000000, ITCM de 32 MB: o estado em que o firmware entrega o jogo */
  c->cp_ctrl = 0x00052078; /* TCM e vetores altos ligados, caches e MPU desligados */
  cpu9_cp15_changed(c);
  c->cpsr = MODE_SYS | F_I | F_F;
  c->r[12] = c->r[14] = a9_entry;
  c->r[13] = 0x03002F7C;
  c->bank_sp[2] = 0x03003F80;
  c->bank_sp[3] = 0x03003FC0;
  c->pc = a9_entry;
  c = &n->c7;
  c->cpsr = MODE_SYS | F_I | F_F;
  c->r[12] = c->r[14] = a7_entry;
  c->r[13] = 0x0380FD80;
  c->bank_sp[2] = 0x0380FF80;
  c->bank_sp[3] = 0x0380FFC0;
  c->pc = a7_entry;
}

/* O cliente do Download Play terminou (dlplay.c): o programa baixado entra na memória como o firmware o deixaria e os dois processadores partem dele. O tempo, os eventos e o chip de Wi-Fi seguem
 * como estão (a ligação com o distribuidor não pode ver o relógio voltar atrás), e o cartão do slot 1 continua o do jogo desta janela: o programa baixado lê dele o que for transferir. */
void nds_boot_download(NDS *n) {
  DlPlay *d = &n->dl;
  const DlRsa *r = &d->rsa;
  n->dl_on = false;
  for (uint32_t i = 0; i < r->hdr_size; i++) bus9_wr8(n, r->hdr_dest + i, d->hdr[i]);
  for (uint32_t i = 0; i < r->a9_size; i++) bus9_wr8(n, r->a9_dest + i, d->img9[i]);
  for (uint32_t i = 0; i < r->a7_size; i++) bus7_wr8(n, r->a7_dest + i, d->img7[i]);
  /* O cabeçalho do cartão que está no slot 1: o programa baixado precisa vê-lo em 0x027FFA80 (é dali que ele confere o código do jogo). O crt0 do ARM7 dele, quando o indicador de partida é 2, copia
   * 0x160 bytes de uma área de passagem que o firmware deixa, 0x027FE940, para 0x027FFA80 (e mais 0x20 bytes de 0x027FE904 para 0x027FFBE0). Descoberto desmontando o filho do Poké Transfer: sem isso
   * ele copiava zeros e dizia "No compatible Game Card". A área de 0x20 bytes fica zerada (não se sabe o que o firmware põe ali; o programa não reclamou). */
  memcpy(&n->ram[0x3FE940], n->rom_hdr, 0x160);
  memcpy(&n->ram[0x3FFA80], n->rom_hdr, 0x160);      /* e já no destino, para o caso de um programa que não passe pela cópia */
  /* o que o Download Play deixa em 0x027FFC40 (GBATEK): o programa usa para achar o distribuidor de novo */
  uint8_t *p = &n->ram[0x3FFC40];
  memset(p, 0, 0x40);
  p[0] = 2;                                           /* iniciado pelo Download Play, pelo Wi-Fi */
  p[2] = 0x60;                                        /* tamanho do beacon */
  p[4] = d->host.rssi;
  memcpy(p + 6, d->host.bssid, 6);
  p[0x0C] = 0x20;                                     /* tamanho do SSID */
  memcpy(p + 0x0E, &d->host.ggid, 4); memcpy(p + 0x12, &d->host.tgid, 2);
  memcpy(p + 0x2E, &d->host.capab, 2); p[0x30] = 3; p[0x32] = 3;
  memcpy(p + 0x34, &d->host.interval, 2); p[0x36] = (uint8_t)d->host.listen; p[0x38] = d->host.channel;
  boot_set_cpus(n, r->entry9, r->entry7);
  n->c9.halted = n->c7.halted = false;
  n->c9.time = n->c7.time = n->now;
  irq_update(n);
}

/* Dois processos com o mesmo save se atropelam: o que gravar por último apaga o progresso do outro. Uma trava (flock) num arquivo
 * ao lado do save deixa só um por vez; se a trava não puder ser criada ou o sistema de arquivos não suportar, segue sem ela. */
static bool save_lock(NDS *n) {
  n->lock_fd = -1;
  if (!n->sav_path[0]) return true;
  char lp[1100];
  snprintf(lp, sizeof lp, "%s.lock", n->sav_path);
  int fd = open(lp, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
  if (fd < 0) { savefile_lock_failed(n->warn, sizeof n->warn, n->sav_path, errno); return true; }
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
    int e = errno; bool busy = e == EWOULDBLOCK;
    close(fd);
    if (busy) {
      n->lock_busy = true;
      fprintf(stderr, "%s: outra janela deste jogo já está usando este save; feche-a ou abra esta com --perfil 2\n", n->sav_path);
    }
    if (!busy) savefile_lock_failed(n->warn, sizeof n->warn, n->sav_path, e);
    return !busy;
  }
  n->lock_fd = fd;
  return true;
}

bool nds_load(NDS *n, const char *rom_path, const char *sav_path) { return nds_load_profile(n, rom_path, sav_path, 1); }

bool nds_load_profile(NDS *n, const char *rom_path, const char *sav_path, int profile) { return nds_load_profile_at(n, rom_path, 0, 0, sav_path, profile); }

static void rom_unmap(NDS *n) {
  if (n->rom_map) munmap(n->rom_map, n->rom_map_len);
  n->rom_map = NULL;
  n->rom_map_len = 0;
  n->rom = NULL;
}

bool nds_load_profile_at(NDS *n, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path, int profile) {
  memset(n, 0, sizeof *n);
  n->lock_fd = -1;
  n->profile = (uint8_t)(profile >= 1 && profile <= 4 ? profile : 1);
  { const char *tm = getenv("POKE_DS_TIMING"); n->bus_timing = tm && tm[0] == '1'; } /* opção (DS-27): tempo do barramento, das caches e do DMA como no melonDS; desligada por padrão */
  int fd = open(rom_path, O_RDONLY);
  if (fd < 0) { perror(rom_path); return false; }
  struct stat st;
  uint64_t total = fstat(fd, &st) == 0 ? (uint64_t)st.st_size : 0;
  uint64_t len = rom_size ? rom_size : (total > rom_offset ? total - rom_offset : 0);
  if (len < 0x4000 || rom_offset > total || len > total - rom_offset) { fprintf(stderr, "%s: ROM inválida\n", rom_path); close(fd); return false; }
  n->rom_size = (size_t)len;
  /* a ROM pode estar no meio do arquivo (o executável com ela embutida): o mapeamento começa no alinhamento de 64 KiB, que serve ao Linux e ao Windows, e `rom` aponta para o primeiro byte dela */
  uint64_t base = rom_offset & ~(uint64_t)0xFFFF;
  size_t delta = (size_t)(rom_offset - base);
  void *map = mmap(NULL, delta + n->rom_size, PROT_READ, MAP_PRIVATE, fd, (long long)base);
  close(fd);
  if (map == MAP_FAILED) { perror("mmap"); return false; }
  n->rom_map = map;
  n->rom_map_len = delta + n->rom_size;
  n->rom = (uint8_t *)map + delta;
  memcpy(n->rom_hdr, n->rom, 0x200);
  uint32_t a9_size = rd32le(n->rom_hdr + 0x2C), a9_rom = rd32le(n->rom_hdr + 0x20);
  uint32_t a7_size = rd32le(n->rom_hdr + 0x3C), a7_rom = rd32le(n->rom_hdr + 0x30);
  if ((uint64_t)a9_rom + a9_size > n->rom_size || a9_size == 0 || (uint64_t)a7_rom + a7_size > n->rom_size) { /* os dois binários têm de caber no arquivo */
    fprintf(stderr, "%s: não parece uma ROM de Nintendo DS\n", rom_path);
    snprintf(n->warn, sizeof n->warn, "Não foi possível abrir %s.\n\nO arquivo não parece uma ROM de Nintendo DS (o cabeçalho aponta o código do ARM9 ou do ARM7 para fora do arquivo).", rom_path);
    rom_unmap(n);
    return false;
  }
  snprintf(n->sav_path, sizeof n->sav_path, "%s", sav_path);
  if (!save_lock(n)) {
    rom_unmap(n);
    return false;
  }
  if (!g3_init(n)) {
    fprintf(stderr, "%s: memória insuficiente\n", rom_path);
    snprintf(n->warn, sizeof n->warn, "Não foi possível abrir %s.\n\nMemória insuficiente para o 3D.", rom_path);
    nds_free(n);
    return false;
  }
  fw_init(n);
  cart_init(n);
  nds_boot(n);
  return true;
}

void nds_save(NDS *n) { save_flush(n); slot2_flush(&n->s2); }

/* Põe um cartucho de GBA (ROM e Flash de 128 KiB do save) no slot 2. Chamada depois de nds_load: a carga zera a máquina, então um reinício também refaz isto. false: o motivo vai para n->warn. */
bool nds_slot2_attach(NDS *n, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path) {
  bool ok = slot2_load(&n->s2, rom_path, rom_offset, rom_size, sav_path);
  if (n->s2.warn[0]) savefile_warn_addf(n->warn, sizeof n->warn, "%s", n->s2.warn);
  return ok;
}

void nds_free(NDS *n) {
  dlplay_free(&n->dl);
  save_flush(n);
  slot2_flush(&n->s2);
  slot2_free(&n->s2);
  g3_free(n);
  rom_unmap(n);
  free(n->save);
  if (n->lock_fd > 0) close(n->lock_fd); /* 0 é o estado de uma máquina que nunca foi carregada */
  n->save = NULL;
  n->lock_fd = -1;
}
