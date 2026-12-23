/* Memória virtual do guest: tabelas de páginas de 4 KiB (leitura e escrita separadas), o FCRAM e a alocação de páginas. */
#include <stdlib.h>
#include <string.h>

#include "memfast.h"
#include "n3ds.h"

enum { MAPPED = 0x80 };

bool n3ds_mem_init(N3DS *n) {
  n->rpg = calloc(NPAGES, sizeof *n->rpg);
  n->wpg = calloc(NPAGES, sizeof *n->wpg);
  n->hpg = calloc(NPAGES, sizeof *n->hpg);
  n->dpg = calloc(NPAGES, sizeof *n->dpg);
  n->perm = calloc(NPAGES, 1);
  n->fcram = calloc(FCRAM_SIZE, 1);
  n->vram = calloc(VRAM_SIZE, 1);
  n->dspram = calloc(DSPRAM_SIZE, 1);
  n->fc_used = calloc(FCRAM_SIZE / PAGE_SIZE, 1);
  n->kmem = calloc(KMEM_SIZE, 1);
  if (!n->rpg || !n->wpg || !n->hpg || !n->dpg || !n->perm || !n->fcram || !n->vram || !n->dspram || !n->fc_used || !n->kmem) { n3ds_mem_free(n); return false; }
  n->app_region_size = 64u << 20;
  n->linear_base = VA_LINEAR;
  return true;
}

void n3ds_mem_free(N3DS *n) {
  if (n->dpg) for (uint32_t i = 0; i < NPAGES; i++) free(n->dpg[i]);
  free(n->dpg); n->dpg = NULL;
  free(n->rpg); free(n->wpg); free(n->hpg); free(n->perm); free(n->fcram); free(n->vram); free(n->dspram); free(n->fc_used); free(n->kmem);
  n->rpg = n->wpg = n->hpg = NULL; n->perm = n->fcram = n->vram = n->dspram = n->fc_used = n->kmem = NULL;
}

/* Diagnóstico: PN_WATCH="lo-hi[,lo-hi...]" (hexadecimal, até 4 faixas) imprime, na saída de erro, cada escrita que a CPU faz nessas faixas (quadro, thread, pc, lr, o byte escrito e o que
 * havia antes). Funciona tirando as páginas das faixas da tabela de escrita rápida, então o custo fora delas é zero e dentro delas é o caminho lento. As escritas do próprio sistema (sys_write,
 * as respostas dos serviços) não aparecem; em compensação, no começo de cada quadro cada faixa de até 256 bytes é comparada com a cópia que as escritas da CPU mantêm, e uma diferença é impressa
 * como "[watch] q... FORA DA CPU" (alteração feita pelo sistema, pela GPU, por DMA ou por ControlMemory, com o quadro em que apareceu). Serve para achar quem escreve numa flag; foi como se viu que o ponteiro
 * em 0x5D1144 do X só é escrito no quadro 2, e que o objeto da falha do X em 7527 é zerado fora da CPU. */
static struct { uint32_t lo, hi; } g_wr[4];
static uint8_t g_shadow[4][256];
static bool g_shadow_ok[4];
static int g_nwr = -1;
static uint8_t *g_whost[16];
static uint32_t g_wva[16];
static int g_nwh;
void mem_watch_apply(N3DS *n) {
  if (g_nwr < 0) {
    g_nwr = 0;
    const char *e = getenv("PN_WATCH");
    while (e && *e && g_nwr < 4) { unsigned lo, hi; if (sscanf(e, "%x-%x", &lo, &hi) != 2) break; g_wr[g_nwr].lo = lo; g_wr[g_nwr].hi = hi; g_nwr++; e = strchr(e, ','); if (e) e++; }
  }
  for (int r = 0; r < g_nwr; r++) for (uint32_t va = g_wr[r].lo & ~0xFFFu; va < g_wr[r].hi; va += 0x1000) {
    uint32_t pg = va >> PAGE_BITS;
    if (!n->wpg[pg]) continue;
    int k;
    for (k = 0; k < g_nwh; k++) if (g_wva[k] == va) break;
    if (k == g_nwh) { if (g_nwh >= 16) continue; g_wva[g_nwh++] = va; }
    g_whost[k] = n->wpg[pg];
    n->wpg[pg] = NULL;
  }
  for (int r = 0; r < g_nwr; r++) {
    uint32_t len = g_wr[r].hi - g_wr[r].lo;
    if (len > 256) continue;
    for (uint32_t i = 0; i < len; i++) {
      uint32_t a = g_wr[r].lo + i;
      const uint8_t *rp = n->rpg[a >> PAGE_BITS];
      if (!rp) continue;
      uint8_t real = rp[a & 0xFFF];
      if (g_shadow_ok[r] && real != g_shadow[r][i]) { fprintf(stderr, "[watch] q%llu FORA DA CPU [%08X] %02X -> %02X", (unsigned long long)n->frames, a, g_shadow[r][i], real); fputc(10, stderr); }
      g_shadow[r][i] = real;
    }
    g_shadow_ok[r] = true;
  }
}
static uint8_t *watch_host(uint32_t a) { for (int k = 0; k < g_nwh; k++) if (g_wva[k] == (a & ~0xFFFu)) return g_whost[k]; return NULL; }

void mem_map(N3DS *n, uint32_t va, uint8_t *host, uint32_t len, int perm) {
  uint32_t pages = (len + PAGE_SIZE - 1) >> PAGE_BITS, first = va >> PAGE_BITS;
  for (uint32_t i = 0; i < pages && first + i < NPAGES; i++) {
    uint8_t *h = host + (size_t)i * PAGE_SIZE;
    if (n->dpg[first + i]) code_drop(n, first + i);
    n->rpg[first + i] = (perm & (PERM_R | PERM_X)) ? h : NULL;
    n->wpg[first + i] = (perm & PERM_W) ? h : NULL;
    n->hpg[first + i] = h;
    n->perm[first + i] = (uint8_t)(perm | MAPPED);
  }
}

void mem_unmap(N3DS *n, uint32_t va, uint32_t len) {
  uint32_t pages = (len + PAGE_SIZE - 1) >> PAGE_BITS, first = va >> PAGE_BITS;
  for (uint32_t i = 0; i < pages && first + i < NPAGES; i++) { if (n->dpg[first + i]) code_drop(n, first + i); n->rpg[first + i] = n->wpg[first + i] = n->hpg[first + i] = NULL; n->perm[first + i] = 0; }
}

bool mem_is_mapped(const N3DS *n, uint32_t va) { return n->perm[va >> PAGE_BITS] & MAPPED; }

long fcram_alloc_run(N3DS *n, uint32_t pages) {
  uint32_t total = n->app_region_size / PAGE_SIZE, run = 0;
  for (uint32_t i = 0; i < total; i++) {
    run = n->fc_used[i] ? 0 : run + 1;
    if (run == pages) {
      uint32_t first = i + 1 - pages;
      memset(n->fc_used + first, 1, pages);
      memset(n->fcram + (size_t)first * PAGE_SIZE, 0, (size_t)pages * PAGE_SIZE); /* o kernel entrega memória zerada */
      return (long)first;
    }
  }
  return -1;
}

void fcram_free_run(N3DS *n, uint32_t first, uint32_t pages) { memset(n->fc_used + first, 0, pages); }

uint32_t fcram_free_pages(const N3DS *n) {
  uint32_t total = n->app_region_size / PAGE_SIZE, f = 0;
  for (uint32_t i = 0; i < total; i++) f += !n->fc_used[i];
  return f;
}

static void fault(Cpu *c, int kind, uint32_t a) {
  if (c->fault) return;
  c->fault = kind;
  c->budget = 0;
  c->fault_addr = a;
  c->fault_pc = c->r[15];
}

uint8_t mem_rd8(Cpu *c, uint32_t a) {
  const uint8_t *p = c->sys->rpg[a >> PAGE_BITS];
  if (!p) { fault(c, FAULT_DATA, a); return 0; }
  return p[a & 0xFFF];
}
/* a página que a CPU pode escrever: a da tabela rápida, ou a que saiu dela por ter código decodificado (arm11_fast.inc) */
static uint8_t *wr_page(N3DS *n, uint32_t a) {
  uint32_t pg = a >> PAGE_BITS;
  return n->wpg[pg] ? n->wpg[pg] : n->dpg[pg] && (n->perm[pg] & PERM_W) ? n->hpg[pg] : NULL;
}
void mem_wr8(Cpu *c, uint32_t a, uint8_t v) {
  uint8_t *p = wr_page(c->sys, a);
  if (!p && g_nwh) {
    p = watch_host(a);
    for (int r = 0; p && r < g_nwr; r++) if (a >= g_wr[r].lo && a < g_wr[r].hi) {
      fprintf(stderr, "[watch] q%llu t%d pc=%08X lr=%08X [%08X] <- %02X (antes %02X)", (unsigned long long)c->sys->frames, c->sys->running ? c->sys->running->id : 0, c->r[15], c->r[14], a, v, p[a & 0xFFF]);
      fputc(10, stderr);
      if (a - g_wr[r].lo < sizeof g_shadow[r]) g_shadow[r][a - g_wr[r].lo] = v;
    }
  }
  if (!p) { fault(c, FAULT_DATA, a); return; }
  p[a & 0xFFF] = v;
  if (c->sys->dpg[a >> PAGE_BITS]) code_written(c->sys, a, 1);
}

/* Acessos que cruzam a página (ou caem em página sem acesso): byte a byte. O ARMv6 do 3DS aceita acesso desalinhado em LDR/STR/LDRH/STRH. */
uint32_t mem_rd32_slow(Cpu *c, uint32_t a) {
  uint32_t v = 0;
  for (int i = 0; i < 4; i++) v |= (uint32_t)mem_rd8(c, a + i) << (8 * i);
  return v;
}
uint16_t mem_rd16_slow(Cpu *c, uint32_t a) { return (uint16_t)(mem_rd8(c, a) | (mem_rd8(c, a + 1) << 8)); }
void mem_wr32_slow(Cpu *c, uint32_t a, uint32_t v) {
  for (int i = 0; i < 4; i++) {
    if (!wr_page(c->sys, a + i) && !(g_nwh && watch_host(a + i))) { fault(c, FAULT_DATA, a + i); return; } /* nada é gravado se um dos bytes não pode */
  }
  for (int i = 0; i < 4; i++) mem_wr8(c, a + i, (uint8_t)(v >> (8 * i)));
}
void mem_wr16_slow(Cpu *c, uint32_t a, uint16_t v) {
  if ((!wr_page(c->sys, a) && !(g_nwh && watch_host(a))) || (!wr_page(c->sys, a + 1) && !(g_nwh && watch_host(a + 1)))) { fault(c, FAULT_DATA, a); return; }
  mem_wr8(c, a, (uint8_t)v);
  mem_wr8(c, a + 1, (uint8_t)(v >> 8));
}
uint32_t mem_rd32(Cpu *c, uint32_t a) { return fast_rd32(c, a); }
uint16_t mem_rd16(Cpu *c, uint32_t a) { return fast_rd16(c, a); }
void mem_wr32(Cpu *c, uint32_t a, uint32_t v) { fast_wr32(c, a, v); }
void mem_wr16(Cpu *c, uint32_t a, uint16_t v) { fast_wr16(c, a, v); }

bool sys_read(N3DS *n, uint32_t va, void *dst, uint32_t len) {
  uint8_t *o = dst;
  while (len) {
    const uint8_t *p = n->rpg[va >> PAGE_BITS];
    uint32_t k = PAGE_SIZE - (va & 0xFFF);
    if (!p) return false;
    if (k > len) k = len;
    memcpy(o, p + (va & 0xFFF), k);
    o += k; va += k; len -= k;
  }
  return true;
}

bool sys_write(N3DS *n, uint32_t va, const void *src, uint32_t len) {
  const uint8_t *s = src;
  while (len) {
    uint8_t *p = (uint8_t *)n->rpg[va >> PAGE_BITS]; /* o sistema grava também em páginas que o processo só lê (página compartilhada, memória do HID) */
    uint32_t k = PAGE_SIZE - (va & 0xFFF);
    if (!p) return false;
    if (k > len) k = len;
    for (int r = 0; r < g_nwr; r++) if (va < g_wr[r].hi && va + k > g_wr[r].lo) { /* PN_WATCH: a escrita do sistema (resposta de serviço, GPU, DMA) que toca uma faixa vigiada */
      fprintf(stderr, "[watch] q%llu sys_write (%s) [%08X, +%u bytes] primeiro byte %02X", (unsigned long long)n->frames, n->creator, va, k, s[0]);
      fputc(10, stderr);
    }
    memcpy(p + (va & 0xFFF), s, k);
    if (n->dpg[va >> PAGE_BITS]) code_written(n, va, k);
    s += k; va += k; len -= k;
  }
  return true;
}

uint32_t sys_rd32(N3DS *n, uint32_t va) { uint32_t v = 0; sys_read(n, va, &v, 4); return v; }
void sys_wr32(N3DS *n, uint32_t va, uint32_t v) { sys_write(n, va, &v, 4); }
