/* Montagem da máquina: processo do aplicativo a partir da ROM, páginas do kernel e o laço do quadro. */
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "compat.h"
#include "cam.h"
#include "n3ds.h"
#include "uds.h"

bool n3ds_init(N3DS *n) {
  memset(n, 0, sizeof *n);
  n->lock_fd = -1;
  if (!n3ds_mem_init(n)) return false;
  kernel_init(n);
  services_init(n);
  return uds_init(n);
}

void n3ds_free(N3DS *n) {
  uds_free(n);
  for (int i = 0; i < MAX_HANDLES; i++) if (n->handles[i]) { KObj *o = n->handles[i]; n->handles[i] = NULL; if (--o->refs == 0 && o->type != KT_THREAD) free(o); }
  { /* as referências dos ponteiros que o motor guarda (os handles já soltaram as deles acima) */
    KObj **ptrs[] = {&n->srv_notif_event, &n->apt_notif, &n->apt_resume, &n->apt_obj, &n->y2r_event, &n->gsp_event, &n->dsp_sem,
                     &n->hid_ev[0], &n->hid_ev[1], &n->hid_ev[2], &n->hid_ev[3], &n->hid_ev[4],
                     &n->dsp_pipe_ev[0], &n->dsp_pipe_ev[1], &n->dsp_pipe_ev[2], &n->dsp_pipe_ev[3]};
    for (size_t i = 0; i < sizeof ptrs / sizeof ptrs[0]; i++) if (*ptrs[i]) { if (--(*ptrs[i])->refs == 0) free(*ptrs[i]); *ptrs[i] = NULL; }
  }
  free(n->process_obj); n->process_obj = NULL; /* os dois que o próprio kernel segura (nunca viram handle, ou o handle foi fechado e sobrou a referência do kernel) */
  free(n->reslimit_obj); n->reslimit_obj = NULL;
  for (int i = 0; i < n->nhost_blocks; i++) free(n->host_blocks[i]);
  n->nhost_blocks = 0;
  for (int i = 0; i < MAX_THREADS; i++) if (n->thread[i].used && n->thread[i].obj) { free(n->thread[i].obj); n->thread[i].obj = NULL; }
  free(n->romfs_dm); free(n->romfs_fm);
  for (int i = 0; i < RO_MAX; i++) { free(n->ro[i].host); n->ro[i].host = NULL; } /* as imagens dos módulos carregados */
  rom_close(&n->rom);
  n3ds_mem_free(n);
  dsp_free(n);
  y2r_free(n);
  cam_free(n);
  fsstore_save(n);
  fsstore_free(n);
  if (n->lock_fd > 0) { close(n->lock_fd); n->lock_fd = -1; } /* solta a trava do save */
  free(n->sys_romfs[0]); free(n->sys_romfs[1]); free(n->sys_romfs[2]);
  pica_free(n);
  n->gsp_shm = NULL; n->font_host = NULL;
}

void n3ds_map_kernel_pages(N3DS *n) {
  mem_map(n, VA_CONFIG, n->kmem, PAGE_SIZE, PERM_R);
  mem_map(n, VA_SHARED, n->kmem + 0x1000, PAGE_SIZE, PERM_R);
  mem_map(n, VA_TLS, n->kmem + 0x2000, KMEM_SIZE - 0x2000, PERM_R | PERM_W);
  mem_map(n, VA_VRAM, n->vram, VRAM_SIZE, PERM_R | PERM_W);
  mem_map(n, VA_DSPRAM, n->dspram, DSPRAM_SIZE, PERM_R | PERM_W);
  /* página de configuração: o que os aplicativos leem em 0x1FF80000 (valores plausíveis; conferir nas fases de serviços) */
  sys_wr32(n, VA_CONFIG + 0x30, n->ncch.sys_mode);        /* tipo de memória do aplicativo */
  sys_wr32(n, VA_CONFIG + 0x40, n->app_region_size);      /* memória reservada ao aplicativo */
  /* o resto da página de configuração e da página compartilhada tem os valores que o Azahar entrega aos jogos (lidos da memória dele): versão do kernel,
   * identificador do módulo de sistema, regiões de memória do sistema e da base, versão do firmware, ganho do relógio (268.111.856 ticks por segundo) */
  static const struct { uint32_t off, val; } cfg[] = {{0x00, 0x023A0000}, {0x08, 0x00008002}, {0x0C, 0x00040130}, {0x10, 2}, {0x14, 0x00010001}, {0x18, 0xF450},
                                                      {0x44, 0x06400000}, {0x48, 0x02000000}, {0x60, 0x023A0000}, {0x64, 2}, {0x68, 0xF450}};
  for (size_t i = 0; i < sizeof cfg / sizeof cfg[0]; i++) sys_wr32(n, VA_CONFIG + cfg[i].off, cfg[i].val);
  sys_wr32(n, VA_SHARED + 0x00, 1); sys_wr32(n, VA_SHARED + 0x04, 1);
  sys_wr32(n, VA_SHARED + 0x58, 0);
  sys_wr32(n, VA_SHARED + 0x60, 0x7CBD2F34); sys_wr32(n, VA_SHARED + 0x64, 0x0203DAC2); sys_wr32(n, VA_SHARED + 0x84, 0x00011700);
  n3ds_set_clock(n, n->clock_offset, n->clock_set);
}

static bool map_segment(N3DS *n, uint32_t va, uint32_t pages, uint32_t code_pages, const uint8_t *src, int perm, char *err, size_t errn) {
  if (!pages) return true;
  long first = fcram_alloc_run(n, pages);
  if (first < 0) { snprintf(err, errn, "sem memória para o código do jogo"); return false; }
  uint8_t *host = n->fcram + (size_t)first * PAGE_SIZE;
  if (src && code_pages) memcpy(host, src, (size_t)code_pages * PAGE_SIZE);
  mem_map(n, va, host, pages * PAGE_SIZE, perm);
  return true;
}

bool ncch_load_process(N3DS *n, char *err, size_t errn) {
  Ncch *x = &n->ncch;
  uint32_t csz = 0;
  uint8_t *code = ncch_read_code(n, &csz, err, errn);
  if (!code) return false;
  uint32_t need = (x->text.pages + x->ro.pages + x->data.pages) * PAGE_SIZE;
  if (csz < need) { free(code); snprintf(err, errn, ".code menor que os segmentos do ExHeader"); return false; }
  n->app_region_size = x->app_region_size;
  n3ds_map_kernel_pages(n);
  uint32_t bss_pages = (x->bss_size + PAGE_SIZE - 1) >> PAGE_BITS;
  bool ok = map_segment(n, x->text.addr, x->text.pages, x->text.pages, code, PERM_R | PERM_X, err, errn) &&
            map_segment(n, x->ro.addr, x->ro.pages, x->ro.pages, code + (size_t)x->text.pages * PAGE_SIZE, PERM_R, err, errn) &&
            map_segment(n, x->data.addr, x->data.pages + bss_pages, x->data.pages, code + (size_t)(x->text.pages + x->ro.pages) * PAGE_SIZE, PERM_R | PERM_W, err, errn);
  free(code);
  if (!ok) return false;
  uint32_t stack_pages = (x->stack_size + PAGE_SIZE - 1) >> PAGE_BITS;
  if (!map_segment(n, VA_STACK_TOP - stack_pages * PAGE_SIZE, stack_pages, 0, NULL, PERM_R | PERM_W, err, errn)) return false;
  Thread *t = kernel_create_thread(n, x->text.addr, 0, VA_STACK_TOP, x->main_prio, x->ideal_core < 2 ? x->ideal_core : 0);
  if (!t) { snprintf(err, errn, "não foi possível criar a thread principal"); return false; }
  n->loaded = true;
  return true;
}

bool n3ds_load_at(N3DS *n, const char *rom, uint64_t offset, uint64_t size, char *err, size_t errn) {
  if (!ncch_parse(n, rom, offset, size, err, errn)) return false;
  return ncch_load_process(n, err, errn);
}

bool n3ds_load(N3DS *n, const char *rom, char *err, size_t errn) { return n3ds_load_at(n, rom, 0, 0, err, errn); }

void n3ds_set_keys(N3DS *n, uint32_t keys) { n->buttons = keys; }

void n3ds_set_input(N3DS *n, uint32_t keys, int cx, int cy, bool touch, int tx, int ty) {
  n->buttons = keys;
  n->circle_x = (int16_t)(cx < -156 ? -156 : cx > 156 ? 156 : cx);
  n->circle_y = (int16_t)(cy < -156 ? -156 : cy > 156 ? 156 : cy);
  n->touch_down = touch;
  n->touch_x = tx < 0 ? 0 : tx > 319 ? 319 : tx;
  n->touch_y = ty < 0 ? 0 : ty > 239 ? 239 : ty;
}

void n3ds_set_parallel(N3DS *n, void (*pf)(void (*fn)(void *, int), void *ctx, int count), int nthreads) {
  n->parallel_for = pf;
  n->nthreads = nthreads > 8 ? 8 : nthreads;
}

/* A data e a hora do console vivem na página compartilhada, em duas cópias (+0x20 e +0x40) que o contador em +0 escolhe pelo bit 0: milissegundos desde 1900-01-01, o tick do ARM11 em
 * que foram escritos (+8) e quantos ticks valem um segundo (+0x10). O jogo soma o tempo decorrido em ticks a esse valor. O console guarda a hora local, sem fuso. */
#define MS_1900 2208988800000ll
static uint8_t *clock_slot(const N3DS *n, uint32_t *sel) {
  uint8_t *p = n->kmem + 0x1000;
  memcpy(sel, p, 4);
  return p + 0x20 + (*sel & 1) * 0x20;
}

static int64_t clock_zone(const N3DS *n, int64_t host_now) {
  long off = 0;
  if (n->clock_set) return n->clock_offset;
  return pn_gmtoff((time_t)host_now, &off) ? off : 0;
}

void n3ds_set_clock_at(N3DS *n, int64_t offset, bool set, int64_t host_now) {
  n->clock_offset = offset; n->clock_set = set;
  n->clk_host = 0;
  if (!n->kmem) return;
  uint32_t sel;
  uint8_t *p = clock_slot(n, &sel);
  uint64_t ms = (uint64_t)((host_now + clock_zone(n, host_now)) * 1000 + MS_1900), tick = n->now, hz = ARM11_HZ;
  memcpy(p, &ms, 8); memcpy(p + 8, &tick, 8); memcpy(p + 16, &hz, 8);
}

void n3ds_set_clock(N3DS *n, int64_t offset, bool set) { n3ds_set_clock_at(n, offset, set, (int64_t)time(NULL)); }

int64_t n3ds_clock_now(const N3DS *n) {
  uint32_t sel;
  const uint8_t *p = clock_slot(n, &sel);
  uint64_t ms, tick, hz;
  memcpy(&ms, p, 8); memcpy(&tick, p + 8, 8); memcpy(&hz, p + 16, 8);
  return (int64_t)ms - MS_1900 + (int64_t)((double)(n->now - tick) * 1000.0 / (double)(hz ? hz : ARM11_HZ));
}

/* O relógio do jogo anda em ticks do console: a 4x ele adiantaria 3 s por segundo, e com o menu aberto pararia. Atrasado, ele pula para a hora certa. Adiantado, nunca volta (o jogo pode
 * comparar duas leituras): o valor segue de onde está e os ticks passam a valer menos, até a hora do PC o alcançar. A cópia nova é a que o jogo não está lendo. */
void n3ds_clock_sync(N3DS *n, int64_t host_ms) {
  enum { EVERY = ARM11_HZ / 4, TOL_MS = 40, HARD_MS = 10000, SLOW_MAX = 7 };
  if (!n->kmem) return;
  if (n->clk_host && n->now - n->clk_tick < EVERY) return;
  int64_t want = host_ms + clock_zone(n, host_ms / 1000) * 1000, have = n3ds_clock_now(n), e = want - have;
  double span = (double)(n->now - n->clk_tick) * 1000.0 / ARM11_HZ, real = (double)(host_ms - n->clk_host);
  bool first = !n->clk_host;
  n->clk_tick = n->now; n->clk_host = host_ms;
  uint32_t sel;
  uint8_t *p = clock_slot(n, &sel);
  uint64_t old, hz = ARM11_HZ, tick = n->now, ms;
  memcpy(&old, p + 16, 8);
  if (e > -TOL_MS && e < TOL_MS && old == hz) return;
  if (e >= 0 || e < -HARD_MS) ms = (uint64_t)(want + MS_1900);
  else { /* rate: quanto do tempo do jogo conta como tempo de relógio até a próxima vez */
    double rate = (first || span <= 0 ? 1.0 : real / span) + (double)e / 250.0;
    ms = (uint64_t)(have + MS_1900);
    hz = (uint64_t)(ARM11_HZ / (rate < 1.0 / SLOW_MAX ? 1.0 / SLOW_MAX : rate > 1.0 ? 1.0 : rate));
  }
  p = n->kmem + 0x1000 + 0x20 + (~sel & 1) * 0x20;
  memcpy(p, &ms, 8); memcpy(p + 8, &tick, 8); memcpy(p + 16, &hz, 8); memset(p + 24, 0, 8);
  sel++;
  memcpy(n->kmem + 0x1000, &sel, 4);
}

void mem_watch_apply(N3DS *n);
void n3ds_run_frame(N3DS *n) {
  mem_watch_apply(n);
  /* o quadro é cortado nos instantes dos quadros de áudio do DSP (a cada 160 amostras) */
  uint64_t left = FRAME_CYCLES;
  while (left) {
    if (!n->audio_next) n->audio_next = AUDIO_TICK_CYCLES;
    uint64_t slice = left < n->audio_next ? left : n->audio_next;
    kernel_run(n, slice);
    n->audio_next -= slice;
    left -= slice;
    if (n->breathe) n->breathe();
    if (n->between) n->between();
    if (!n->audio_next) {
      uds_tick(n);
      uint64_t t0 = n->clock_ns ? n->clock_ns() : 0;
      dsp_tick(n);
      if (n->clock_ns) n->prof_dsp_ns += n->clock_ns() - t0;
    }
  }
  services_vblank(n);
  n->frames++;
  if (n->trace_services) fprintf(stderr, "[quadro] %llu\n", (unsigned long long)n->frames);
}
