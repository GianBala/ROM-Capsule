/* Kernel do 3DS em alto nível (HLE): objetos e handles, threads com agendador de dois núcleos, sincronização (evento, mutex, semáforo, timer,
 * árbitro de endereço), memória do processo e as chamadas de sistema (SVC). Só existe um processo (o aplicativo). Os números das SVC e a
 * disposição dos registradores seguem a documentação pública (3dbrew) e foram conferidos contra o uso nas 8 ROMs (diagnóstico svc_calls). */
#include <stdlib.h>
#include <string.h>

#include "memfast.h"
#include "n3ds.h"

/* códigos de resultado: macros e não enum, porque passam do intervalo de int */
#define RES_OK 0u
#define RES_TIMEOUT 0x09401BFEu
#define RES_INVALID_HANDLE 0xD8E007F7u
#define RES_OUT_OF_MEMORY 0xD86007F3u
#define RES_INVALID_ADDRESS 0xE0E01BF5u
#define RES_INVALID_ADDR_STATE 0xE0A01BF5u
#define RES_INVALID_ENUM 0xE0E01BEDu
#define RES_INVALID_SIZE 0xE0E01BF2u
#define RES_INVALID_COMBINATION 0xE0E01BEEu
#define RES_PORT_NOT_FOUND 0xD88007FAu
#define RES_NOT_IMPLEMENTED 0xD900182Fu
#define NEVER (~(uint64_t)0)
#define SLICE_CYCLES 4000

static uint64_t ns_to_ticks(int64_t ns) { return ns < 0 ? NEVER : (uint64_t)((double)ns * 0.268111856); }

KObj *kobj_new(N3DS *n, int type) {
  KObj *o = calloc(1, sizeof *o);
  if (o) { o->type = (uint8_t)type; o->refs = 1; memcpy(o->name, n->creator, sizeof o->name - 1); }
  return o;
}

uint32_t kobj_handle(N3DS *n, KObj *o) {
  for (int i = 1; i < MAX_HANDLES; i++) {
    if (!n->handles[i]) { n->handles[i] = o; o->refs++; return 0x1000u + (uint32_t)i; }
  }
  return 0;
}

KObj *kobj_get(N3DS *n, uint32_t h, int type) {
  if (h == 0xFFFF8000u) return n->running ? n->running->obj : NULL;
  if (h < 0x1000u || h >= 0x1000u + MAX_HANDLES) return NULL;
  KObj *o = n->handles[h - 0x1000u];
  if (!o || (type && o->type != type)) return NULL;
  return o;
}

static void kobj_unref(N3DS *n, KObj *o) {
  (void)n;
  if (--o->refs == 0 && o->type != KT_THREAD) free(o);
}

Thread *kernel_current(Cpu *c) {
  N3DS *n = c->sys;
  for (int i = 0; i < MAX_THREADS; i++) if (n->thread[i].used && &n->thread[i].cpu == c) return &n->thread[i];
  return NULL;
}

/* ---------- sincronização ---------- */
static bool obj_ready(const KObj *o, const Thread *t) {
  switch (o->type) {
  case KT_MUTEX: return !o->owner || o->owner == t;
  case KT_SEMAPHORE: return o->count > 0;
  case KT_EVENT: case KT_TIMER: case KT_THREAD: case KT_PROCESS: return o->signaled;
  default: return false;
  }
}

static void obj_take(KObj *o, Thread *t) {
  switch (o->type) {
  case KT_MUTEX: o->owner = t; o->lock_count++; o->signaled = false; break;
  case KT_SEMAPHORE: o->count--; break;
  case KT_EVENT: case KT_TIMER: if (o->reset == RESET_ONESHOT) o->signaled = false; break;
  default: break;
  }
}

static void wake(N3DS *n, Thread *t, uint32_t result, int index) {
  t->state = TS_READY;
  t->rr = ++n->rr_counter; /* a thread que acorda vai para o fim da fila da sua prioridade (rr é a posição na fila) */
  t->wake_at = NEVER;
  t->cpu.r[0] = result;
  t->cpu.r[1] = (uint32_t)index;
  t->nwait = 0;
  t->cpu.yield = false;
  n->woke = true;
}

/* passa uma thread que espera; na espera por todos, quem chama já viu que todos estão prontos */
static bool try_wait(N3DS *n, Thread *t) {
  if (t->state != TS_WAIT) return false;
  if (t->wait_all) {
    for (int i = 0; i < t->nwait; i++) obj_take(t->wait[i], t);
    wake(n, t, RES_OK, 0);
    return true;
  }
  for (int i = 0; i < t->nwait; i++) {
    if (obj_ready(t->wait[i], t)) { obj_take(t->wait[i], t); wake(n, t, RES_OK, i); return true; }
  }
  return false;
}

static void wake_waiters(N3DS *n) { /* repete até ninguém mais passar (um objeto "oneshot" libera uma thread só, a de maior prioridade) */
  for (;;) {
    Thread *best = NULL;
    for (int i = 0; i < MAX_THREADS; i++) {
      Thread *t = &n->thread[i];
      if (!t->used || t->state != TS_WAIT) continue;
      bool ok = false;
      if (t->wait_all) { ok = true; for (int k = 0; k < t->nwait; k++) if (!obj_ready(t->wait[k], t)) { ok = false; break; } }
      else for (int k = 0; k < t->nwait; k++) if (obj_ready(t->wait[k], t)) { ok = true; break; }
      if (ok && (!best || t->prio < best->prio || (t->prio == best->prio && t->rr < best->rr))) best = t;
    }
    if (!best || !try_wait(n, best)) return;
  }
}

void kobj_signal(N3DS *n, KObj *o) {
  o->signaled = true;
  if (o->type == KT_EVENT && o->reset == RESET_PULSE) { wake_waiters(n); o->signaled = false; return; }
  wake_waiters(n);
}

/* ---------- threads ---------- */
Thread *kernel_create_thread(N3DS *n, uint32_t entry, uint32_t arg, uint32_t stack_top, int prio, int core) {
  Thread *t = NULL;
  for (int i = 0; i < MAX_THREADS; i++) if (!n->thread[i].used) { t = &n->thread[i]; break; }
  /* sem lugar: a vaga de uma thread que terminou e cujo handle o jogo já fechou (só resta a referência do próprio kernel) volta a servir */
  for (int i = 0; i < MAX_THREADS && !t; i++) {
    Thread *d = &n->thread[i];
    if (d->used && d->state == TS_DEAD && (!d->obj || d->obj->refs <= 1)) { free(d->obj); d->obj = NULL; d->used = false; t = d; }
  }
  if (!t) return NULL;
  memset(t, 0, sizeof *t);
  t->used = true;
  t->id = ++n->next_tid;
  t->prio = prio;
  t->core = core;
  t->state = TS_READY;
  t->wake_at = NEVER;
  t->stack_top = stack_top;
  t->entry = entry;
  int slot = -1;
  for (int i = 0; i < (int)(sizeof n->tls_used); i++) if (!n->tls_used[i]) { slot = i; break; }
  if (slot < 0) { t->used = false; return NULL; }
  n->tls_used[slot] = 1;
  t->tls_va = VA_TLS + (uint32_t)slot * TLS_SLOT;
  memset(n->kmem + 0x2000 + (size_t)slot * TLS_SLOT, 0, TLS_SLOT);
  cpu_reset(&t->cpu, n);
  t->cpu.r[0] = arg;
  t->cpu.r[13] = stack_top;
  t->cpu.r[15] = entry & ~1u;
  if (entry & 1) t->cpu.cpsr |= 1u << 5;
  t->cpu.tls = t->tls_va;
  t->obj = kobj_new(n, KT_THREAD);
  if (t->obj) { t->obj->thread = t; snprintf(t->obj->name, sizeof t->obj->name, "thread%d", t->id); }
  t->rr = ++n->rr_counter;
  n->woke = true;
  return t;
}

static void thread_exit(N3DS *n, Thread *t) {
  if (n->trace_services) fprintf(stderr, "[saiu] t%d lr=%08X\n", t->id, t->cpu.r[14]);
  t->state = TS_DEAD;
  CPU_STOP(&t->cpu);
  for (int i = 1; i < MAX_HANDLES; i++) { /* o kernel solta os mutexes que a thread ainda segurava */
    KObj *o = n->handles[i];
    if (o && o->type == KT_MUTEX && o->owner == t) { o->owner = NULL; o->lock_count = 0; o->signaled = true; }
  }
  if (t->obj) kobj_signal(n, t->obj);
  int slot = (int)((t->tls_va - VA_TLS) / TLS_SLOT);
  if (slot >= 0 && slot < (int)sizeof n->tls_used) n->tls_used[slot] = 0;
  /* o processo termina quando a última thread sai */
  for (int i = 0; i < MAX_THREADS; i++) if (n->thread[i].used && n->thread[i].state != TS_DEAD) return;
  n->exited = true;
}

void kernel_init(N3DS *n) {
  memset(n->handles, 0, sizeof n->handles);
  n->now = 0;
  n->next_wake = NEVER;
  n->exited = n->reopen = false;
  n->process_obj = kobj_new(n, KT_PROCESS);
}

/* ---------- memória do processo ---------- */
static bool range_free(const N3DS *n, uint32_t va, uint32_t pages) {
  for (uint32_t i = 0; i < pages; i++) if (n->perm[(va >> PAGE_BITS) + i] & 0x80) return false;
  return true;
}

static void mem_protect(N3DS *n, uint32_t va, uint32_t pages, int perm) {
  for (uint32_t i = 0; i < pages; i++) {
    uint32_t pg = (va >> PAGE_BITS) + i;
    uint8_t *h = n->hpg[pg]; /* a página pode estar sem acesso (PROTECT com 0) e ainda assim mapeada: o Omega Ruby protege uma página do heap e depois a devolve */
    if (!h) continue;
    if (n->dpg[pg]) code_drop(n, pg);
    n->rpg[pg] = (perm & (PERM_R | PERM_X)) ? h : NULL;
    n->wpg[pg] = (perm & PERM_W) ? h : NULL;
    n->perm[pg] = (uint8_t)(perm | 0x80);
  }
}

static uint32_t svc_control_memory(Cpu *c) {
  N3DS *n = c->sys;
  uint32_t op = c->r[0] & 0xFF, linear = c->r[0] & 0x10000, a0 = c->r[1], a1 = c->r[2], size = c->r[3], perm = c->r[4] & 7;
  uint32_t pages = (size + PAGE_SIZE - 1) >> PAGE_BITS;
  c->fva = 1;
  if ((a0 & 0xFFF) || (a1 & 0xFFF) || (size & 0xFFF)) return RES_INVALID_ADDRESS;
  switch (op) {
  case 3: { /* COMMIT */
    if (!pages) { c->r[1] = a0; return RES_OK; }
    long first = fcram_alloc_run(n, pages);
    if (first < 0) return RES_OUT_OF_MEMORY;
    uint32_t va = linear ? n->linear_base + (uint32_t)first * PAGE_SIZE : a0;
    if (!linear && (!va || !range_free(n, va, pages))) { fcram_free_run(n, (uint32_t)first, pages); return RES_INVALID_ADDR_STATE; }
    if (linear && !range_free(n, va, pages)) { fcram_free_run(n, (uint32_t)first, pages); return RES_INVALID_ADDR_STATE; }
    mem_map(n, va, n->fcram + (size_t)first * PAGE_SIZE, pages * PAGE_SIZE, perm ? (int)perm : PERM_R | PERM_W);
    if (va >= VA_HEAP && va < VA_HEAP + (96u << 20) && va + size - VA_HEAP > n->heap_brk) n->heap_brk = va + size - VA_HEAP;
    c->r[1] = va;
    return RES_OK;
  }
  case 1: { /* FREE */
    for (uint32_t i = 0; i < pages; i++) {
      uint32_t pg = (a0 >> PAGE_BITS) + i;
      uint8_t *h = n->hpg[pg];
      if (h && h >= n->fcram && h < n->fcram + FCRAM_SIZE) fcram_free_run(n, (uint32_t)((h - n->fcram) >> PAGE_BITS), 1);
      mem_unmap(n, (pg << PAGE_BITS), PAGE_SIZE);
    }
    c->r[1] = a0;
    return RES_OK;
  }
  case 4: { /* MAP: a1 (origem) aparece também em a0 */
    for (uint32_t i = 0; i < pages; i++) {
      uint8_t *h = n->hpg[(a1 >> PAGE_BITS) + i];
      if (!h) return RES_INVALID_ADDR_STATE;
    }
    for (uint32_t i = 0; i < pages; i++) {
      uint8_t *h = n->hpg[(a1 >> PAGE_BITS) + i];
      mem_map(n, a0 + i * PAGE_SIZE, h, PAGE_SIZE, perm ? (int)perm : PERM_R | PERM_W);
    }
    return RES_OK;
  }
  case 5: mem_unmap(n, a0, pages * PAGE_SIZE); return RES_OK; /* UNMAP */
  case 6: mem_protect(n, a0, pages, (int)perm); return RES_OK; /* PROTECT */
  default: return RES_INVALID_ENUM;
  }
}

/* ---------- tempo e agendamento ---------- */
static void timers_fire(N3DS *n) {
  if (!n->active_timers) return;
  int active = 0;
  for (int i = 1; i < MAX_HANDLES; i++) {
    KObj *o = n->handles[i];
    if (!o || o->type != KT_TIMER || !o->fire_at) continue;
    if (o->fire_at <= n->now) {
      kobj_signal(n, o);
      if (o->interval) { while (o->fire_at <= n->now) o->fire_at += o->interval; } else o->fire_at = 0;
    }
    if (o->fire_at) active++;
  }
  n->active_timers = active;
}

void kernel_sleep(N3DS *n, Thread *t) {
  (void)n;
  t->state = TS_SLEEP;
  t->wake_at = NEVER;
  CPU_STOP(&t->cpu);
}
void kernel_sleep_ns(N3DS *n, Thread *t, int64_t ns) {
  kernel_sleep(n, t);
  t->wake_at = n->now + ns_to_ticks(ns);
}
void kernel_wake(N3DS *n, Thread *t) { if (t->used && t->state == TS_SLEEP) wake(n, t, RES_OK, 0); }

static void wake_timeouts(N3DS *n) {
  for (int i = 0; i < MAX_THREADS; i++) {
    Thread *t = &n->thread[i];
    if (!t->used || t->wake_at == NEVER || t->wake_at > n->now) continue;
    if (t->state == TS_SLEEP) wake(n, t, RES_OK, 0);
    else if (t->state == TS_WAIT || t->state == TS_ARB) wake(n, t, RES_TIMEOUT, 0);
  }
}

static Thread *pick(N3DS *n, int core) {
  Thread *best = NULL;
  for (int i = 0; i < MAX_THREADS; i++) {
    Thread *t = &n->thread[i];
    if (!t->used || t->state != TS_READY || (n->taken[i] && n->taken[i] != core + 1)) continue;
    if (t->core >= 0 && t->core != core) continue;
    if (!best || t->prio < best->prio || (t->prio == best->prio && t->rr < best->rr)) best = t;
  }
  return best;
}

static uint64_t earliest_event(N3DS *n) {
  uint64_t e = NEVER;
  for (int i = 0; i < MAX_THREADS; i++) {
    const Thread *t = &n->thread[i];
    if (t->used && (t->state == TS_SLEEP || t->state == TS_WAIT || t->state == TS_ARB) && t->wake_at < e) e = t->wake_at;
  }
  if (n->gsp_due && n->gsp_due < e) e = n->gsp_due;
  if (n->active_timers) for (int i = 1; i < MAX_HANDLES; i++) { const KObj *o = n->handles[i]; if (o && o->type == KT_TIMER && o->fire_at && o->fire_at < e) e = o->fire_at; }
  return e;
}

void kernel_run(N3DS *n, uint64_t cycles) {
  uint64_t end = n->now + cycles;
  while (n->now < end && !n->exited) {
    if (n->between) n->between(); /* a fatia inteira leva até 5 ms, e a imagem que espera a hora dela não pode esperar tudo isso */
    if (n->gsp_due && n->now >= n->gsp_due) services_gsp_deliver(n);
    timers_fire(n);
    wake_timeouts(n);
    memset(n->taken, 0, sizeof n->taken);
    bool ran = false;
    uint64_t slice = end - n->now < SLICE_CYCLES ? end - n->now : SLICE_CYCLES;
    if (n->gsp_due > n->now && n->gsp_due - n->now < slice) slice = n->gsp_due - n->now;
    for (int core = 0; core < 2; core++) {
      n->core = core;
      n->preempted = false;
      Thread *t;
      for (int64_t left = (int64_t)slice; left > 0 && (t = pick(n, core)); left = t->cpu.yield ? n->left : 0) {
        n->taken[t - n->thread] = (uint8_t)(core + 1);
        n->cur[core] = t;
        t->cpu.yield = false;
        t->cpu.fva = 1;
        t->cpu.excl_valid = false;
        n->running = t;
        cpu_run(&t->cpu, left);
        n->running = NULL;
        /* Sem rodízio por fatia: a thread que continua pronta mantém o lugar na frente da fila da sua prioridade e só cede a uma de prioridade melhor, ou quando espera, dorme zero ou sai.
         * É assim no Azahar (que não divide o tempo entre threads de mesma prioridade) e o X depende disso: com rodízio, a thread de polling é revezada com as irmãs e a abertura trava. */
        ran = true;
        if (t->cpu.fault) {
          static const char *K[] = {"", "acesso a memória inválido", "busca de instrução em página inválida", "instrução indefinida", "instrução não suportada"};
          snprintf(n->warn, sizeof n->warn, "O jogo parou: %s em pc=%08X (endereço %08X) na thread %d.", K[t->cpu.fault], t->cpu.fault_pc, t->cpu.fault_addr, t->id);
          n->exited = true;
          return;
        }
        if (!n->preempted || n->exited) break; /* quem espera sem ter sido interrompida gasta a fatia inteira; depois de uma interrupção, o que restou dela é de quem continua */
      }
    }
    if (ran) n->now += slice;
    else { /* ninguém pode rodar: o tempo salta até o próximo despertar ou até o fim do quadro */
      uint64_t e = earliest_event(n);
      n->now = e < end ? (e > n->now ? e : n->now + 1) : end;
    }
  }
}

/* ---------- SVC ---------- */
static void block_on(N3DS *n, Thread *t, KObj **objs, int count, bool all, int64_t timeout_ns) {
  t->state = TS_WAIT;
  t->nwait = count;
  t->wait_all = all;
  memcpy(t->wait, objs, sizeof(KObj *) * (size_t)count);
  t->wake_at = timeout_ns < 0 ? NEVER : n->now + ns_to_ticks(timeout_ns);
  CPU_STOP(&t->cpu);
}

static uint32_t svc_wait(Cpu *c, Thread *t, uint32_t handles_va, int count, bool all, int64_t timeout_ns, bool single_handle_in_r0) {
  N3DS *n = c->sys;
  KObj *objs[MAX_WAIT];
  if (count < 0 || count > MAX_WAIT) return RES_INVALID_SIZE;
  for (int i = 0; i < count; i++) {
    uint32_t h = single_handle_in_r0 ? handles_va : sys_rd32(n, handles_va + 4u * i);
    objs[i] = kobj_get(n, h, 0);
    if (!objs[i]) return RES_INVALID_HANDLE;
  }
  if (count == 0) return RES_OK;
  /* já passa? */
  if (all) {
    bool ok = true;
    for (int i = 0; i < count; i++) if (!obj_ready(objs[i], t)) ok = false;
    if (ok) { for (int i = 0; i < count; i++) obj_take(objs[i], t); c->r[1] = 0; return RES_OK; }
  } else {
    for (int i = 0; i < count; i++) if (obj_ready(objs[i], t)) { obj_take(objs[i], t); c->r[1] = (uint32_t)i; return RES_OK; }
  }
  if (timeout_ns == 0) return RES_TIMEOUT;
  /* os limites do infravermelho são de poucos milésimos, o tempo da luz mais uma sobra; a outra janela pode estar alguns quadros atrás */
  if (timeout_ns > 0 && timeout_ns < 1000000000) for (int i = 0; i < count; i++) if (objs[i]->patient) { timeout_ns += 500000000; break; }
  block_on(n, t, objs, count, all, timeout_ns);
  return 0xFFFFFFFFu; /* o resultado vem quando a thread acordar */
}

static void svc(Cpu *c, uint32_t num) {
  N3DS *n = c->sys;
  Thread *t = n->running;
  uint32_t res = RES_OK;
  c->fva = 1; /* o SVC pode ter mudado o mapa de memória */
  if (num < 0x100) n->svc_calls[num]++;
  snprintf(n->creator, sizeof n->creator, "svc%02X", num);
  switch (num) {
  case 0x01: {
    uint32_t a_op = c->r[0], a_a0 = c->r[1], a_a1 = c->r[2], a_sz = c->r[3], a_pm = c->r[4];
    res = svc_control_memory(c);
    if (n->trace_services) { fprintf(stderr, "[mem] t%d ControlMemory op=%u%s a0=%08X a1=%08X tamanho=%08X perm=%u -> r1=%08X res=%08X", t->id, a_op & 0xFF, (a_op & 0x10000) ? " linear" : "", a_a0, a_a1, a_sz, a_pm & 7, c->r[1], res); fputc(10, stderr); }
    break;
  }
  case 0x02: { /* QueryMemory: r2 = endereço; devolve base, tamanho, permissão, estado, flags */
    uint32_t a = c->r[2] & ~0xFFFu, pg = a >> PAGE_BITS;
    uint8_t p = n->perm[pg];
    uint32_t lo = pg, hi = pg;
    while (lo > 0 && n->perm[lo - 1] == p) lo--;
    while (hi + 1 < NPAGES && n->perm[hi + 1] == p) hi++;
    c->r[1] = lo << PAGE_BITS; c->r[2] = (hi - lo + 1) << PAGE_BITS; c->r[3] = p & 7; c->r[4] = (p & 0x80) ? 3 : 0; c->r[5] = 0;
    break;
  }
  case 0x03: n->exited = true; CPU_STOP(c); break; /* ExitProcess */
  case 0x08: { /* CreateThread: r0 = prioridade, r1 = entrada, r2 = argumento, r3 = topo da pilha, r4 = núcleo */
    int core = (int32_t)c->r[4];
    if (core == -2) core = 0; else if (core < 0 || core > 1) core = -1; /* -2 = o núcleo do processo; -1 = qualquer */
    Thread *nt = kernel_create_thread(n, c->r[1], c->r[2], c->r[3], (int)c->r[0], core);
    if (n->trace_services && nt) fprintf(stderr, "[thread] t%d criada por t%d: prio %d, entrada %08X, nucleo pedido %d (usado %d)\n", nt->id, t->id, (int)c->r[0], c->r[1], (int)c->r[4], core);
    if (!nt || !nt->obj) { res = RES_OUT_OF_MEMORY; break; }
    c->r[1] = kobj_handle(n, nt->obj);
    break;
  }
  case 0x09: thread_exit(n, t); return; /* ExitThread */
  case 0x0A: { /* SleepThread: r0:r1 = nanossegundos */
    int64_t ns = (int64_t)((uint64_t)c->r[0] | ((uint64_t)c->r[1] << 32));
    if (n->trace_services) fprintf(stderr, "[sleep] t%d lr=%08X pc=%08X ns=%lld\n", t->id, c->r[14], c->r[15], (long long)ns);
    if (ns <= 0) { t->rr = ++n->rr_counter; CPU_STOP(c); break; }
    t->state = TS_SLEEP;
    t->wake_at = n->now + ns_to_ticks(ns);
    CPU_STOP(c);
    break;
  }
  case 0x0B: { KObj *o = kobj_get(n, c->r[1], KT_THREAD); if (!o) { res = RES_INVALID_HANDLE; break; } c->r[1] = (uint32_t)o->thread->prio; break; }
  case 0x0C: { KObj *o = kobj_get(n, c->r[0], KT_THREAD); if (!o) { res = RES_INVALID_HANDLE; break; } o->thread->prio = (int)c->r[1]; CPU_STOP(c); break; }
  case 0x0F: { KObj *o = kobj_get(n, c->r[1], KT_THREAD); if (!o) { res = RES_INVALID_HANDLE; break; } c->r[1] = (uint32_t)(o->thread->core < 0 ? 0 : o->thread->core); break; }
  case 0x11: c->r[0] = 0; return; /* GetCurrentProcessorNumber: devolve o número na própria r0 */
  case 0x13: { /* CreateMutex: r1 = começa travado */
    KObj *o = kobj_new(n, KT_MUTEX);
    if (!o) { res = RES_OUT_OF_MEMORY; break; }
    if (c->r[1]) { o->owner = t; o->lock_count = 1; } else o->signaled = true;
    c->r[1] = kobj_handle(n, o); o->refs--;
    break;
  }
  case 0x14: { /* ReleaseMutex */
    KObj *o = kobj_get(n, c->r[0], KT_MUTEX);
    if (!o) { res = RES_INVALID_HANDLE; break; }
    if (o->owner != t) { res = 0xD8E0182F; break; }
    if (--o->lock_count == 0) { o->owner = NULL; o->signaled = true; wake_waiters(n); }
    break;
  }
  case 0x15: { /* CreateSemaphore: r1 = inicial, r2 = máximo */
    KObj *o = kobj_new(n, KT_SEMAPHORE);
    if (!o) { res = RES_OUT_OF_MEMORY; break; }
    o->count = (int32_t)c->r[1]; o->max = (int32_t)c->r[2];
    c->r[1] = kobj_handle(n, o); o->refs--;
    break;
  }
  case 0x16: { /* ReleaseSemaphore: r1 = handle, r2 = quantidade; devolve a contagem anterior */
    KObj *o = kobj_get(n, c->r[1], KT_SEMAPHORE);
    if (!o) { res = RES_INVALID_HANDLE; break; }
    int32_t add = (int32_t)c->r[2];
    if (o->count + add > o->max) { res = 0xD8E0182F; break; }
    c->r[1] = (uint32_t)o->count;
    o->count += add;
    wake_waiters(n);
    break;
  }
  case 0x17: { /* CreateEvent */
    KObj *o = kobj_new(n, KT_EVENT);
    if (!o) { res = RES_OUT_OF_MEMORY; break; }
    o->reset = (uint8_t)c->r[1];
    c->r[1] = kobj_handle(n, o); o->refs--;
    break;
  }
  case 0x18: { KObj *o = kobj_get(n, c->r[0], KT_EVENT); if (!o) { res = RES_INVALID_HANDLE; break; } if (n->trace_services) fprintf(stderr, "[sinal] t%d evento %p lr=%08X\n", t ? t->id : 0, (void *)o, c->r[14]); kobj_signal(n, o); break; }
  case 0x19: { KObj *o = kobj_get(n, c->r[0], KT_EVENT); if (!o) { res = RES_INVALID_HANDLE; break; } o->signaled = false; break; }
  case 0x1A: { /* CreateTimer */
    KObj *o = kobj_new(n, KT_TIMER);
    if (!o) { res = RES_OUT_OF_MEMORY; break; }
    o->reset = (uint8_t)c->r[1];
    c->r[1] = kobj_handle(n, o); o->refs--;
    break;
  }
  case 0x1B: { /* SetTimer: r0 = handle, r2:r3 = inicial, r1:r4 = intervalo (ns) */
    KObj *o = kobj_get(n, c->r[0], KT_TIMER);
    if (!o) { res = RES_INVALID_HANDLE; break; }
    int64_t init = (int64_t)((uint64_t)c->r[2] | ((uint64_t)c->r[3] << 32)), inter = (int64_t)((uint64_t)c->r[1] | ((uint64_t)c->r[4] << 32));
    o->signaled = false;
    o->fire_at = n->now + ns_to_ticks(init < 1 ? 1 : init);
    o->interval = inter > 0 ? ns_to_ticks(inter) : 0;
    n->active_timers++;
    break;
  }
  case 0x1C: { KObj *o = kobj_get(n, c->r[0], KT_TIMER); if (!o) { res = RES_INVALID_HANDLE; break; } o->fire_at = 0; break; }
  case 0x1D: { KObj *o = kobj_get(n, c->r[0], KT_TIMER); if (!o) { res = RES_INVALID_HANDLE; break; } o->signaled = false; break; }
  case 0x1E: { /* CreateMemoryBlock, na ABI do kernel: r0 = permissão dos outros, r1 = endereço, r2 = tamanho, r3 = a permissão do processo (o wrapper svcCreateMemoryBlock da libctru
                * guarda o ponteiro de saída e devolve o handle em r1). O motor lia r0 como endereço e r1 como tamanho: o Omega Ruby (endereço 0x08827000, 0x14000 bytes) virava um bloco de
                * 142 MB e o erro "sem memória" (0xD86007F3) parava o jogo no quadro 9.330. */
    uint32_t addr = c->r[1], size = c->r[2], myperm = c->r[3] & 7;
    if (n->trace_services) { /* o endereço, o tamanho e a memória que sobra (e o maior trecho contínuo livre) */
      uint32_t total = n->app_region_size / PAGE_SIZE, run = 0, melhor = 0;
      for (uint32_t i = 0; i < total; i++) { run = n->fc_used[i] ? 0 : run + 1; if (run > melhor) melhor = run; }
      fprintf(stderr, "[svc] CreateMemoryBlock endereço=%08X tamanho=%08X permissões=%u (processo) e %u (outros); FCRAM livre: %u páginas, maior trecho contínuo %u", addr, size, myperm, c->r[0], fcram_free_pages(n), melhor);
      fputc(10, stderr);
    }
    KObj *o = kobj_new(n, KT_SHMEM);
    if (!o) { res = RES_OUT_OF_MEMORY; break; }
    uint32_t pages = (size + PAGE_SIZE - 1) >> PAGE_BITS;
    /* Com um endereço, o bloco é a memória que o processo já tem ali (o conteúdo fica e nada novo é consumido); só sem endereço, ou se o intervalo não está mapeado de forma contínua,
     * é que se pega memória nova. O motor sempre pegava páginas novas do FCRAM e trocava a memória do jogo por páginas zeradas: o Omega Ruby, com o FCRAM quase cheio, não achava 20 páginas
     * seguidas para um bloco de 80 KiB e lançava o erro fatal "sem memória" (0xD86007F3) no quadro 9.330. */
    uint8_t *existente = NULL;
    if (addr && pages) {
      uint32_t pg0 = addr >> PAGE_BITS;
      existente = n->hpg[pg0];
      for (uint32_t i = 1; existente && i < pages; i++) if (n->hpg[pg0 + i] != existente + (size_t)i * PAGE_SIZE) existente = NULL;
    }
    if (existente) {
      o->shm_host = existente; o->shm_size = pages * PAGE_SIZE; o->shm_va = addr;
    } else {
      long first = fcram_alloc_run(n, pages);
      if (first < 0) { free(o); res = RES_OUT_OF_MEMORY; break; }
      o->shm_off = (uint32_t)first * PAGE_SIZE; o->shm_size = pages * PAGE_SIZE;
      if (addr) { o->shm_va = addr; mem_map(n, addr, n->fcram + o->shm_off, o->shm_size, myperm ? (int)myperm : PERM_R | PERM_W); }
    }
    c->r[1] = kobj_handle(n, o); o->refs--;
    break;
  }
  case 0x1F: { /* MapMemoryBlock: r0 = handle, r1 = endereço, r2 = permissão do processo */
    KObj *o = kobj_get(n, c->r[0], KT_SHMEM);
    if (!o) { res = RES_INVALID_HANDLE; break; }
    uint8_t *host = o->shm_host ? o->shm_host : n->fcram + o->shm_off;
    uint32_t va = c->r[1] ? c->r[1] : o->shm_def; /* endereço 0 = o padrão do bloco (HID, fonte compartilhada...) */
    if (!va) { res = RES_INVALID_ADDRESS; break; }
    if (n->trace_services) fprintf(stderr, "[svc] MapMemoryBlock handle=%08X endereço=%08X permissão=%u tamanho=%08X\n", c->r[0], va, c->r[2], o->shm_size);
    mem_map(n, va, host, o->shm_size, (int)(c->r[2] & 7) ? (int)(c->r[2] & 7) : PERM_R | PERM_W);
    o->shm_va = va;
    break;
  }
  case 0x20: { KObj *o = kobj_get(n, c->r[0], KT_SHMEM); if (!o) { res = RES_INVALID_HANDLE; break; } mem_unmap(n, c->r[1], o->shm_size); o->shm_va = 0; break; }
  case 0x21: { KObj *o = kobj_new(n, KT_ARBITER); if (!o) { res = RES_OUT_OF_MEMORY; break; } c->r[1] = kobj_handle(n, o); o->refs--; break; }
  case 0x22: { /* ArbitrateAddress: r0 = handle, r1 = endereço, r2 = tipo, r3 = valor, r4:r5 = tempo limite */
    uint32_t addr = c->r[1], type = c->r[2];
    int32_t value = (int32_t)c->r[3];
    int64_t to = (int64_t)((uint64_t)c->r[4] | ((uint64_t)c->r[5] << 32));
    if (!kobj_get(n, c->r[0], KT_ARBITER)) { res = RES_INVALID_HANDLE; break; }
    if (n->trace_services) fprintf(stderr, "[arb] t%d pc=%08X lr=%08X addr=%08X tipo=%u valor=%d (atual %d)\n", t->id, c->r[15], c->r[14], addr, type, value, (int32_t)sys_rd32(n, addr));
    if (type == 0) { /* SIGNAL: acorda até `value` threads (-1 = todas), por prioridade */
      int left = value;
      for (;;) {
        Thread *best = NULL;
        for (int i = 0; i < MAX_THREADS; i++) {
          Thread *w = &n->thread[i];
          if (w->used && w->state == TS_ARB && w->arb_addr == addr && (!best || w->prio < best->prio || (w->prio == best->prio && w->rr < best->rr))) best = w;
        }
        if (!best || left == 0) break;
        wake(n, best, RES_OK, 0);
        if (left > 0) left--;
      }
      break;
    }
    if (type > 4) { res = RES_INVALID_ENUM; break; }
    int32_t cur = (int32_t)sys_rd32(n, addr);
    if (cur >= value) break;
    if (type == 2 || type == 4) sys_wr32(n, addr, (uint32_t)(cur - 1));
    if ((type == 3 || type == 4) && to == 0) { res = RES_TIMEOUT; break; }
    t->state = TS_ARB;
    t->arb_addr = addr;
    t->wake_at = (type >= 3 && to >= 0) ? n->now + ns_to_ticks(to) : NEVER;
    CPU_STOP(c);
    return; /* o resultado (0 ou timeout) vem quando acordar */
  }
  case 0x23: { /* CloseHandle */
    uint32_t h = c->r[0];
    if (h < 0x1000u || h >= 0x1000u + MAX_HANDLES || !n->handles[h - 0x1000u]) { res = RES_INVALID_HANDLE; break; }
    KObj *o = n->handles[h - 0x1000u];
    n->handles[h - 0x1000u] = NULL;
    kobj_unref(n, o);
    break;
  }
  case 0x24: { /* WaitSynchronization1: r0 = handle, r2:r3 = tempo limite */
    int64_t to = (int64_t)((uint64_t)c->r[2] | ((uint64_t)c->r[3] << 32));
    res = svc_wait(c, t, c->r[0], 1, false, to, true);
    if (res == 0xFFFFFFFFu) return;
    break;
  }
  case 0x25: { /* WaitSynchronizationN: r0:r4 = tempo limite, r1 = lista, r2 = quantidade, r3 = todos */
    int64_t to = (int64_t)((uint64_t)c->r[0] | ((uint64_t)c->r[4] << 32));
    res = svc_wait(c, t, c->r[1], (int)c->r[2], c->r[3] != 0, to, false);
    if (res == 0xFFFFFFFFu) return;
    break;
  }
  case 0x27: { /* DuplicateHandle: r1 = handle (0xFFFF8001 = o processo atual) */
    KObj *o = c->r[1] == 0xFFFF8001u ? n->process_obj : kobj_get(n, c->r[1], 0);
    if (!o) { res = RES_INVALID_HANDLE; break; }
    c->r[1] = kobj_handle(n, o);
    if (!c->r[1]) res = RES_OUT_OF_MEMORY;
    break;
  }
  case 0x2A: { /* GetSystemInfo(tipo, parâmetro): 0 = memória em uso (0 todas as regiões, 1 a do aplicativo), 26 = processos que o kernel abriu sozinho; o resto vale 0 */
    uint32_t type = c->r[1], param = c->r[2];
    c->r[1] = type == 0 && param <= 1 ? n->app_region_size - fcram_free_pages(n) * PAGE_SIZE : type == 26 ? 5 : 0;
    c->r[2] = 0;
    break;
  }
  case 0x2B: { /* GetProcessInfo(processo, tipo): 0 e 2 = memória em uso; 20 = o que somar a um endereço da memória linear para ter o físico (é com isto que o SDK calcula os endereços
                * que entrega à GPU e ao DSP; respondido com 0, o jogo entregava endereços virtuais, que na faixa 0x18000000 se confundem com a VRAM: no Ultra Sun o quarto perdia móveis e jogador) */
    uint32_t type = c->r[2];
    c->r[1] = type == 20 ? PA_FCRAM - n->linear_base : type == 0 || type == 2 ? n->app_region_size - fcram_free_pages(n) * PAGE_SIZE : 0;
    c->r[2] = 0;
    break;
  }
  case 0x28: c->r[0] = (uint32_t)n->now; c->r[1] = (uint32_t)(n->now >> 32); return; /* GetSystemTick */
  case 0x2D: { /* ConnectToPort: r1 = nome do porto */
    char name[12] = {0};
    sys_read(n, c->r[1], name, 11);
    KObj *s = NULL;
    res = service_connect(n, name, &s);
    if (res == RES_OK) { c->r[1] = kobj_handle(n, s); s->refs--; }
    break;
  }
  case 0x32: { /* SendSyncRequest: r0 = handle da sessão; o comando está em TLS + 0x80 */
    KObj *s = kobj_get(n, c->r[0], KT_SESSION);
    if (!s) { res = RES_INVALID_HANDLE; break; }
    uint32_t cmd[IPC_WORDS]; /* 64 palavras do comando + os 16 dos buffers estáticos (TLS + 0x180): cmd[64] = descritor, cmd[65] = endereço... */
    sys_read(n, t->tls_va + 0x80, cmd, sizeof cmd);
    service_request(c, s, cmd);
    sys_write(n, t->tls_va + 0x80, cmd, 64 * sizeof cmd[0]);
    break;
  }
  case 0x35: c->r[1] = 0x20; break;                                      /* GetProcessId */
  case 0x37: { KObj *o = kobj_get(n, c->r[1], KT_THREAD); c->r[1] = o ? (uint32_t)o->thread->id : 0; if (!o) res = RES_INVALID_HANDLE; break; } /* GetThreadId */
  case 0x38: { /* GetResourceLimit: devolve um handle para os limites do processo */
    if (!n->reslimit_obj) { n->reslimit_obj = kobj_new(n, KT_RESLIMIT); if (!n->reslimit_obj) { res = RES_OUT_OF_MEMORY; break; } }
    c->r[1] = kobj_handle(n, n->reslimit_obj);
    break;
  }
  case 0x39: case 0x3A: { /* GetResourceLimitLimitValues / CurrentValues: r0 = valores (s64), r1 = handle, r2 = tipos, r3 = quantidade */
    /* os jogos dimensionam os próprios heaps pelo limite de memória e pelo que já foi usado: 0x10000 para tudo fazia o jogo achar que o aparelho quase não tem memória */
    for (uint32_t i = 0; i < c->r[3] && i < 16; i++) {
      uint32_t type = sys_rd32(n, c->r[2] + 4 * i);
      int count = 0;
      if (num == 0x3A) {
        static const uint8_t KOBJ[10] = {0, 0, 0, KT_EVENT, KT_MUTEX, KT_SEMAPHORE, KT_TIMER, KT_SHMEM, KT_ARBITER, 0};
        if (type == 2) { for (int k = 0; k < MAX_THREADS; k++) if (n->thread[k].used && n->thread[k].state != TS_DEAD) count++; }
        else if (type >= 3 && type <= 8) { for (int k = 1; k < MAX_HANDLES; k++) if (n->handles[k] && n->handles[k]->type == KOBJ[type]) count++; }
      }
      /* tipos: 0 prioridade, 1 memória, 2 threads, 3 eventos, 4 mutexes, 5 semáforos, 6 timers, 7 memória compartilhada, 8 árbitros, 9 tempo de CPU */
      static const uint64_t LIM[10] = {0x18, 0, 0x20, 0x20, 0x20, 8, 8, 0x10, 2, 0};
      uint64_t v;
      if (type == 1) v = num == 0x39 ? n->app_region_size : 0;
      else if (type < 10) v = num == 0x39 ? LIM[type] : (type == 0 ? 0x18 : (uint64_t)count);
      else v = 0;
      if (n->trace_services) fprintf(stderr, "[svc] ResourceLimit%s tipo=%u -> %llX\n", num == 0x39 ? "Limite" : "Atual", type, (unsigned long long)v);
      sys_write(n, c->r[0] + 8 * i, &v, 8);
    }
    break;
  }
  case 0x3C: { /* Break */
    snprintf(n->warn, sizeof n->warn, "O jogo chamou svcBreak (motivo %u) em pc=%08X na thread %d.", c->r[0], c->r[15] - 4, t ? t->id : 0);
    n->exited = true;
    CPU_STOP(c);
    break;
  }
  case 0x3D: { /* OutputDebugString: r0 = texto, r1 = tamanho */
    char buf[256];
    uint32_t len = c->r[1] < 255 ? c->r[1] : 255;
    if (sys_read(n, c->r[0], buf, len)) { buf[len] = 0; if (n->trace_services) fprintf(stderr, "[debug] %s\n", buf); }
    break;
  }
  default:
    n->last_unsupported_svc = num;
    svc_miss(n, "svc", num);
    res = RES_NOT_IMPLEMENTED;
    break;
  }
  c->r[0] = res;
}

/* Uma thread de prioridade melhor que acorda assume o núcleo na hora, no meio da fatia, como no kernel do console (o Azahar também reagenda ao fim da chamada). O jogo conta com isso: ele manda
 * um trabalho a uma thread melhor e pergunta logo em seguida se já acabou. Se a troca só viesse no fim da fatia, dois pedidos seguidos teriam respostas diferentes conforme o ponto em que ela
 * caísse; no Ultra Moon, o encerramento da tela de troca consultava um objeto já liberado e o jogo parava. */
void kernel_svc(Cpu *c, uint32_t num) {
  N3DS *n = c->sys;
  Thread *t = n->running;
  int64_t left = c->budget;
  n->woke = false;
  svc(c, num);
  n->left = left;
  if (!n->woke || !t || t->state != TS_READY || c->yield) return;
  Thread *b = pick(n, n->core);
  if (b && b->prio < t->prio) {
    n->preempted = true;
    CPU_STOP(c);
  }
}
