/* Serviços do sistema (HLE): srv:, APT, GSP, HID e uma lista de serviços de mentira que respondem "sucesso" (a rodada 1 só precisa deixar o
 * jogo andar e registrar o que ele pede: n->svc_name e n->last_unsupported_*; a lista completa de comandos por serviço sai desse registro).
 * O formato do buffer de comando (cabeçalho = id << 16 | parâmetros normais << 6 | parâmetros de tradução) segue a documentação pública. */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "n3ds.h"
#include "cam.h"
#include "ac.h"
#include "frd.h"
#include "cecd.h"
#include "boss.h"
#include "http.h"
#include "ir.h"
#include "soc.h"
#include "svcutil.h"
#include "uds.h"

#define RES_OK 0u /* macros e não enum, porque os códigos passam do intervalo de int */
#define RES_SERVICE_NOT_FOUND 0xD8E06406u
#define RES_PORT_NOT_FOUND 0xD88007FAu

typedef struct { const char *name; int id; } ServiceDef;
static const ServiceDef DEFS[] = {
  {"srv:", SVC_SRV}, {"APT:U", SVC_APT}, {"APT:S", SVC_APT}, {"APT:A", SVC_APT}, {"gsp::Gpu", SVC_GSP}, {"hid:USER", SVC_HID}, {"hid:SPVR", SVC_HID},
  {"fs:USER", SVC_FS}, {"cfg:u", SVC_CFG}, {"cfg:i", SVC_CFG}, {"cfg:s", SVC_CFG}, {"ptm:u", SVC_PTM}, {"ptm:sysm", SVC_PTM}, {"dsp::DSP", SVC_DSP},
  {"ldr:ro", SVC_LDR},
  /* serviços que os jogos pedem no ExHeader e que, por ora, só respondem sucesso */
  {"ac:u", SVC_AC}, {"act:u", SVC_STUB}, {"am:app", SVC_STUB}, {"am:net", SVC_STUB}, {"boss:U", SVC_BOSS}, {"cam:u", SVC_CAM}, {"cecd:u", SVC_CEC},
  {"dlp:FKCL", SVC_STUB}, {"dlp:SRVR", SVC_STUB}, {"frd:u", SVC_FRD}, {"frd:a", SVC_FRD}, {"frd:n", SVC_FRD}, {"http:C", SVC_HTTP}, {"ir:USER", SVC_IR}, {"ir:u", SVC_STUB}, {"mic:u", SVC_STUB},
  {"ndm:u", SVC_STUB}, {"news:u", SVC_STUB}, {"nfc:u", SVC_STUB}, {"nim:aoc", SVC_STUB}, {"nwm::UDS", SVC_UDS}, {"qtm:u", SVC_STUB}, {"soc:U", SVC_SOC},
  {"ssl:C", SVC_STUB}, {"y2r:u", SVC_Y2R}, {"pxi:dev", SVC_STUB}, {"$hioFIO", SVC_STUB}, {"$hostio0", SVC_STUB}, {"$hostio1", SVC_STUB}, {"err:f", SVC_ERRF},
  {"csnd:SND", SVC_STUB}, {"gpio:CDC", SVC_STUB}, {"i2c:HID", SVC_STUB}, {"mcu::HWC", SVC_STUB}, {"ns:s", SVC_STUB}, {"pm:app", SVC_STUB}, {"ps:ps", SVC_STUB},
  {NULL, 0},
};

uint8_t *host_block_new(N3DS *n, size_t size) {
  if (n->nhost_blocks >= (int)(sizeof n->host_blocks / sizeof n->host_blocks[0])) return NULL;
  uint8_t *p = calloc(1, size);
  if (p) n->host_blocks[n->nhost_blocks++] = p;
  return p;
}

void services_init(N3DS *n) {
  n->nsvc_hits = 0;
  memset(n->svc_name, 0, sizeof n->svc_name);
}

static void count_service(N3DS *n, const char *name) {
  for (int i = 0; i < n->nsvc_hits; i++) if (!strcmp(n->svc_name[i].name, name)) { n->svc_name[i].calls++; return; }
  if (n->nsvc_hits < MAX_SERVICES) {
    snprintf(n->svc_name[n->nsvc_hits].name, sizeof n->svc_name[0].name, "%s", name);
    n->svc_name[n->nsvc_hits++].calls = 1;
  }
}

uint32_t service_connect(N3DS *n, const char *name, KObj **out) {
  for (const ServiceDef *d = DEFS; d->name; d++) {
    if (strcmp(d->name, name) != 0) continue;
    KObj *s = kobj_new(n, KT_SESSION);
    if (!s) return RES_PORT_NOT_FOUND;
    s->service = d->id;
    snprintf(s->name, sizeof s->name, "%s", d->name);
    *out = s;
    return RES_OK;
  }
  return RES_SERVICE_NOT_FOUND;
}

void svc_miss(N3DS *n, const char *name, uint32_t cmd) {
  for (int i = 0; i < n->nmiss; i++) if (n->miss[i].cmd == cmd && !strcmp(n->miss[i].svc, name)) { n->miss[i].count++; return; }
  if (n->nmiss == (int)(sizeof n->miss / sizeof n->miss[0])) return; /* a tabela cheia só deixa de anotar o que for novo */
  SvcMiss *m = &n->miss[n->nmiss++];
  snprintf(m->svc, sizeof m->svc, "%s", name);
  m->cmd = cmd;
  m->count = 1;
}

void svc_miss_report(const N3DS *n, FILE *f) {
  if (!n->nmiss) return;
  fprintf(f, "chamadas sem implementação (serviço, comando, vezes):\n");
  for (int i = 0; i < n->nmiss; i++) {
    if (n->miss[i].cmd == 0xFFFFFFFFu) fprintf(f, "  %-10s serviço que não existe: %u vezes\n", n->miss[i].svc, n->miss[i].count);
    else fprintf(f, "  %-10s cmd %04X: %u vezes\n", n->miss[i].svc, n->miss[i].cmd, n->miss[i].count);
  }
}

static void srv_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  switch (id) {
  case 0x0001: reply(cmd, id, 1, 0, RES_OK); return;                      /* RegisterClient */
  case 0x0002: { /* EnableNotification: devolve o semáforo de notificações */
    KObj *e = kobj_new(n, KT_SEMAPHORE);
    if (!e) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    e->max = 1;
    kobj_keep(&n->srv_notif_event, e);
    reply(cmd, id, 1, 2, RES_OK);
    put_handle(n, cmd, 2, e);
    return;
  }
  case 0x0005: { /* GetServiceHandle: nome em cmd[1..2], tamanho em cmd[3] */
    char name[9] = {0};
    memcpy(name, &cmd[1], 8);
    uint32_t len = cmd[3];
    if (len > 8) { reply(cmd, id, 1, 0, 0xD8E0B002); return; }
    name[len] = 0;
    KObj *ses = NULL;
    uint32_t r = service_connect(n, name, &ses);
    if (n->trace_services) fprintf(stderr, "[srv:] GetServiceHandle \"%s\" -> %s\n", name, r == RES_OK ? "ok" : "não encontrado");
    count_service(n, name);
    if (r != RES_OK) { reply(cmd, id, 1, 0, r); snprintf(n->last_unsupported_service, sizeof n->last_unsupported_service, "%s", name); svc_miss(n, name, 0xFFFFFFFFu); return; }
    reply(cmd, id, 1, 2, RES_OK);
    put_handle(n, cmd, 2, ses);
    return;
  }
  case 0x0009: reply(cmd, id, 1, 0, RES_OK); return;                      /* Subscribe */
  case 0x000B: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;          /* ReceiveNotification: nenhuma */
  default:
    svc_miss(c->sys, s->name, id);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
}

/* APT (o gerenciador de aplicativos): o que o aplicativo precisa para sair da partida. IDs de comando e formato das respostas da documentação
 * pública (3dbrew); onde um comando só responde "sucesso", o jogo mostrou na prática que não precisa mais (n->svc_name e o traço contam o que ele pede). */
enum { APPID_SYSAPPLET = 0x100, APPID_HOMEMENU = 0x101, APPID_APPLICATION = 0x300 };
enum { APTCMD_NONE = 0, APTCMD_WAKEUP = 1 };

/* A fonte do sistema (BCFNT, no bloco compartilhado a partir de +0x80) vem do firmware do console e não está nas ROMs. Aqui vai uma fonte válida e mínima
 * (três folhas A4 de 128x256, caracteres ASCII 0x20 a 0x7E, todos os glifos em branco): o suficiente para o jogo montar a tabela de
 * glifos sem acessar ponteiros nulos. O texto que depender dela fica em branco (documentado em docs/sistemas/nintendo-3ds.md).
 * As medidas (entrelinha, altura, largura, ascendente, célula e linha de base) são as da fonte do console: os jogos usam a fonte deles em par com esta, e a
 * altura do par, que entra na escala do texto, é a maior das duas (28 na fonte do X e do Y, 30 aqui). Com uma altura menor o texto saía 7% mais alto. */
static uint32_t build_min_bcfnt(uint8_t *f, uint32_t base) { /* base: o endereço virtual da fonte; devolve o tamanho dela */
  #define W8(o, v) (f[(o)] = (uint8_t)(v))
  #define W16(o, v) do { f[(o)] = (uint8_t)(v); f[(o) + 1] = (uint8_t)((v) >> 8); } while (0)
  #define W32(o, v) do { for (int k_ = 0; k_ < 4; k_++) f[(o) + k_] = (uint8_t)((uint32_t)(v) >> (8 * k_)); } while (0)
  enum { CELL_W = 24, CELL_H = 30, BASE = 25, COLS = 5, ROWS = 8, NSHEET = 3, TGLP = 0x34, SHEET = 0x80, SHEET_BYTES = 128 * 256 / 2, CWDH = SHEET + NSHEET * SHEET_BYTES, NCH = 0x7E - 0x20 + 1, CWDH_SIZE = 16 + NCH * 3 + 1, CMAP = CWDH + ((CWDH_SIZE + 3) & ~3), FILE_SIZE = CMAP + 0x18 };
  memcpy(f, "CFNU", 4); W16(4, 0xFEFF); W16(6, 0x14); W32(8, 0x03000000); W32(12, FILE_SIZE); W32(16, 4);
  memcpy(f + 0x14, "FINF", 4); W32(0x18, 0x20);
  W8(0x1C, 1); W8(0x1D, 30); W16(0x1E, 0); W8(0x20, 0); W8(0x21, CELL_W); W8(0x22, CELL_W); W8(0x23, 1);   /* tipo, entrelinha, glifo alternativo, largura padrão, codificação */
  W32(0x24, base + TGLP + 8); W32(0x28, base + CWDH + 8); W32(0x2C, base + CMAP + 8);   /* ponteiros absolutos: a fonte já vem relocada */
  W8(0x30, 30); W8(0x31, 25); W8(0x32, 25); W8(0x33, 0);                                          /* altura, largura, ascendente */
  memcpy(f + TGLP, "TGLP", 4); W32(TGLP + 4, CWDH - TGLP);
  W8(TGLP + 8, CELL_W); W8(TGLP + 9, CELL_H); W8(TGLP + 10, BASE); W8(TGLP + 11, CELL_W);        /* célula, linha de base, largura máxima */
  W32(TGLP + 12, SHEET_BYTES); W16(TGLP + 16, NSHEET); W16(TGLP + 18, 11);                        /* as folhas, formato A4 */
  W16(TGLP + 20, COLS); W16(TGLP + 22, ROWS); W16(TGLP + 24, 128); W16(TGLP + 26, 256); W32(TGLP + 28, base + SHEET);
  memcpy(f + CWDH, "CWDH", 4); W32(CWDH + 4, (CWDH_SIZE + 3) & ~3); W16(CWDH + 8, 0); W16(CWDH + 10, NCH - 1); W32(CWDH + 12, 0);
  for (int i = 0; i < NCH; i++) { W8(CWDH + 16 + 3 * i, 0); W8(CWDH + 17 + 3 * i, 12); W8(CWDH + 18 + 3 * i, 13); }
  memcpy(f + CMAP, "CMAP", 4); W32(CMAP + 4, 0x18); W16(CMAP + 8, 0x20); W16(CMAP + 10, 0x7E); W16(CMAP + 12, 0); W16(CMAP + 14, 0); W32(CMAP + 16, 0); W16(CMAP + 20, 0);
  #undef W8
  #undef W16
  #undef W32
  return FILE_SIZE;
}

static void apt_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  switch (id) {
  case 0x0001: { /* GetLockHandle: o mutex que protege o estado do APT */
    KObj *m = kobj_new(n, KT_MUTEX);
    if (!m) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    m->signaled = true;
    reply(cmd, id, 3, 2, RES_OK);
    cmd[2] = 0; cmd[3] = 0; /* atributos do applet e estado do botão de força */
    put_handle(n, cmd, 4, m);
    return;
  }
  case 0x0002: { /* Initialize(appid, atributos): devolve o evento de notificação e o de retomada */
    KObj *e1 = new_event(n, RESET_ONESHOT), *e2 = new_event(n, RESET_ONESHOT);
    if (!e1 || !e2) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    kobj_keep(&n->apt_notif, e1);
    kobj_keep(&n->apt_resume, e2);
    reply(cmd, id, 1, 3, RES_OK);
    cmd[2] = 0x04000000; /* dois handles copiados */
    cmd[3] = kobj_handle(n, e1); e1->refs--;
    cmd[4] = kobj_handle(n, e2); e2->refs--;
    return;
  }
  case 0x0003: /* Enable: o aplicativo está pronto; o menu HOME manda o "acordar" e o evento de retomada dispara */
    n->apt_signal = APTCMD_WAKEUP;
    n->apt_sender = APPID_HOMEMENU;
    if (n->apt_resume) kobj_signal(n, n->apt_resume);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x0031: /* PrepareToDoApplicationJump(modo, título de 64 bits, mídia): modo 2 = o próprio jogo. É assim que a geração 7 volta do Mystery Gift à abertura */
    n->reopen = cmd[1] == 2 || (cmd[2] | (uint64_t)cmd[3] << 32) == n->ncch.title_id;
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x0032: reply(cmd, id, 1, 0, RES_OK); return; /* DoApplicationJump: o jogo sai em seguida, e main.c o liga de novo */
  case 0x0044: { /* GetSharedFont: o bloco da fonte do sistema (0x332000 bytes, na FCRAM logo depois da região do aplicativo: a GPU lê a folha de glifos pelo endereço físico). A fonte vem do firmware do console e não está nas ROMs: o bloco
                  * é entregue zerado (os jogos que a lerem precisam de outra solução; fica registrado em docs/sistemas/nintendo-3ds.md) */
    KObj *m = kobj_new(n, KT_SHMEM);
    if (!m) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    m->shm_size = 0x332000;
    if (!n->font_host) {
      n->font_host = n->app_region_size + m->shm_size <= FCRAM_SIZE ? n->fcram + n->app_region_size : NULL;
      if (n->font_host) { /* cabeçalho do bloco: estado 2 = carregada (os jogos esperam isso), região e tamanho dos dados da fonte (sem dados: ver acima) */
        uint32_t hdr[3] = {2, 1, 0};
        memcpy(n->font_host, hdr, sizeof hdr);
        hdr[0] = build_min_bcfnt(n->font_host + 0x80, VA_LINEAR + n->app_region_size + 0x80);
        memcpy(n->font_host + 8, hdr, 4);
      }
    }
    m->shm_host = n->font_host;
    m->shm_def = VA_LINEAR + n->app_region_size; /* o bloco do sistema fica sempre na faixa antiga, seja qual for a do jogo */
    if (!m->shm_host) { free(m); reply(cmd, id, 1, 0, 0xD86007F3); return; }
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = m->shm_def;
    cmd[3] = 0x10;
    cmd[4] = kobj_handle(n, m);
    m->refs--;
    return;
  }
  case 0x000B: /* InquireNotification(appid): a notificação pendente, ou nenhuma */
    reply(cmd, id, 2, 0, RES_OK);
    cmd[2] = n->apt_notification;
    n->apt_notification = 0;
    return;
  case 0x000D: case 0x000E: { /* ReceiveParameter / GlanceParameter(appid, tamanho): [resultado, remetente, comando, tamanho, 0x10, handle, buffer estático] */
    uint32_t cap = cmd[2];
    reply(cmd, id, 4, 4, RES_OK);
    cmd[2] = n->apt_sender;
    cmd[3] = (uint32_t)n->apt_signal;
    cmd[4] = n->apt_signal ? n->apt_len : 0;
    cmd[5] = 0x10; cmd[6] = 0; cmd[7] = 0; cmd[8] = 0;
    if (!n->apt_signal) return;
    if (n->apt_len && cmd[65]) {
      uint32_t len = n->apt_len < cap ? n->apt_len : cap;
      sys_write(n, cmd[65], n->apt_buf, len);
      cmd[7] = len << 14 | 2; cmd[8] = cmd[65];
    }
    if (n->apt_obj) cmd[6] = kobj_handle(n, n->apt_obj);
    if (id == 0x000D) { n->apt_signal = APTCMD_NONE; n->apt_len = 0; kobj_keep(&n->apt_obj, NULL); } /* Receive consome; Glance só olha */
    return;
  }
  default:
    if (applet_request(n, cmd)) return;
    svc_miss(c->sys, s->name, id);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
}

/* Memória compartilhada do GSP (documentação pública, 3dbrew): a fila de interrupções do cliente 0 fica em +0x00 (índice atual, quantidade, erro,
 * 0x34 interrupções a partir de +0xC) e a fila de comandos GX em +0x800 (índice atual, quantidade pendente, e 15 comandos de 0x20 bytes a partir de +0x20).
 * Ainda não há GPU: os comandos GX só geram as interrupções que o jogo espera (o desenho em si é a fase 4). A GPU de verdade termina depois de um tempo,
 * então a interrupção não sai no meio do comando: fica pendente até o fim do quadro (se saísse na hora, o tratador de prioridade alta rodaria antes do
 * jogo terminar de montar as próprias estruturas e acessaria um objeto ainda nulo). */
enum { GSPINT_PSC0 = 0, GSPINT_PSC1 = 1, GSPINT_VBLANK0 = 2, GSPINT_VBLANK1 = 3, GSPINT_PPF = 4, GSPINT_P3D = 5, GSPINT_DMA = 6 };
enum { GSPQ_MAX = 0x34, GXQ_OFFSET = 0x800, GXQ_SLOTS = 15, GSP_DELAY_CYCLES = 1 }; /* a interrupção sai no próximo ponto de agendamento depois do comando (como no Citra); atrasar mais (de 4.000 a 400.000 ciclos) fazia o Omega Ruby travar quando o jogador pulava o vídeo de abertura */

static void gsp_signal(N3DS *n, uint32_t irq) {
  if (!n->gsp_shm || !n->gsp_event) return; /* ninguém registrou a fila de interrupções */
  uint8_t *q = n->gsp_shm;
  if (q[1] >= GSPQ_MAX) { q[2] = 1; return; } /* fila cheia: o jogo perde a interrupção e fica sabendo pelo erro */
  q[0xC + (q[0] + q[1]) % GSPQ_MAX] = (uint8_t)irq;
  q[1]++;
  kobj_signal(n, n->gsp_event);
}

static void gsp_run_commands(N3DS *n) {
  if (!n->gsp_shm) return;
  uint8_t *q = n->gsp_shm + GXQ_OFFSET;
  while (q[1] > 0) {
    const uint8_t *g = q + 0x20 + 0x20 * (q[0] % GXQ_SLOTS);
    if (n->trace_services) {
      const uint32_t *w = (const uint32_t *)g;
      fprintf(stderr, "[gx] comando %u: %08X %08X %08X %08X %08X %08X %08X\n", g[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
    }
    uint64_t t0 = n->clock_ns ? n->clock_ns() : 0;
    switch (g[0]) {
    case 0: gpu_dma(n, (const uint32_t *)g); break;
    case 1: pica_process_list(n, ((const uint32_t *)g)[1], ((const uint32_t *)g)[2]); break;
    case 2: gpu_memory_fill(n, (const uint32_t *)g); break;
    case 3: gpu_display_transfer(n, (const uint32_t *)g); break;
    case 4: gpu_texture_copy(n, (const uint32_t *)g); break;
    default: break;
    }
    if (n->clock_ns) { uint64_t dt = n->clock_ns() - t0; n->prof_gpu_ns += dt; if (g[0] < 5) n->prof_gx_ns[g[0]] += dt; }
    switch (g[0]) {
    case 0: n->gsp_pend[GSPINT_DMA]++; break;                                  /* RequestDma */
    case 1: n->gsp_pend[GSPINT_P3D]++; break;                                  /* ProcessCommandList */
    case 2: n->gsp_pend[GSPINT_PSC0]++; n->gsp_pend[GSPINT_PSC1]++; break;     /* MemoryFill: duas áreas */
    case 3: case 4: n->gsp_pend[GSPINT_PPF]++; break;                          /* DisplayTransfer, TextureCopy */
    default: break;                                                            /* FlushCacheRegions e desconhecidos: sem interrupção */
    }
    q[0] = (uint8_t)((q[0] + 1) % GXQ_SLOTS);
    q[1]--;
  }
  if (!n->gsp_due) n->gsp_due = n->now + GSP_DELAY_CYCLES; /* a GPU termina um pouco depois, não no instante do comando */
}

static void gsp_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  switch (id) {
  case 0x0013: { /* RegisterInterruptRelayQueue(flags, evento): devolve o índice da thread e a memória compartilhada do GSP */
    KObj *ev = kobj_get(n, cmd[3], KT_EVENT);
    kobj_keep(&n->gsp_event, ev);
    KObj *m = kobj_new(n, KT_SHMEM);
    if (!m) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    m->shm_host = host_block_new(n, PAGE_SIZE);
    m->shm_size = PAGE_SIZE;
    n->gsp_shm = m->shm_host;
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = 0; /* índice da thread */
    put_handle(n, cmd, 3, m);
    return;
  }
  case 0x0018: /* ImportDisplayCaptureInfo: onde estão as duas telas, para o jogo guardar uma cópia antes de abrir um miniaplicativo */
    reply(cmd, id, 9, 0, RES_OK);
    for (int k = 0; k < 2; k++) { cmd[2 + 4 * k] = n->fb[k].addr_left; cmd[3 + 4 * k] = n->fb[k].addr_right; cmd[4 + 4 * k] = n->fb[k].format; cmd[5 + 4 * k] = n->fb[k].stride; }
    return;
  case 0x000C: { /* TriggerCmdReqQueue: o jogo enfileirou comandos GX na memória compartilhada; roda todos os pendentes */
    gsp_run_commands(n);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  default:
    svc_miss(c->sys, s->name, id);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
}

static void hid_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  if (id == 0x000A) { /* GetIPCHandles: memória compartilhada e 5 eventos */
    KObj *m = kobj_new(n, KT_SHMEM);
    if (!m) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    m->shm_host = host_block_new(n, PAGE_SIZE);
    m->shm_size = PAGE_SIZE;
    n->hid_shm = m->shm_host;
    reply(cmd, id, 1, 7, RES_OK);
    cmd[2] = 0x14000000; /* seis handles copiados */
    cmd[3] = kobj_handle(n, m); m->refs--;
    for (int i = 0; i < 5; i++) { KObj *e = new_event(n, RESET_ONESHOT); kobj_keep(&n->hid_ev[i], e); cmd[4 + i] = e ? kobj_handle(n, e) : 0; if (e) e->refs--; }
    return;
  }
  reply(cmd, id, 1, 0, RES_OK);
}

/* dsp::DSP: só o que o jogo precisa para ligar o áudio. Não há DSP de verdade: o componente "carrega" sem ser lido, os eventos são guardados e o pipe 2
 * (o protocolo de áudio) devolve a lista fixa de endereços das estruturas na RAM do DSP (valores medidos no traço do Citra com o Pokémon Sun).
 * A mistura, a partir dessas estruturas, é a de dsp.c. */
static const uint16_t DSP_PIPE2_BOOT[16] = {0x000F, 0xBFFF, 0x9E92, 0x8680, 0xA792, 0x9430, 0x8400, 0x8540, 0x9492, 0x8710, 0x8410, 0xA912, 0xAA12, 0xAAD2, 0xAC52, 0xAC5C};

static void dsp_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  switch (id) {
  case 0x0001: reply(cmd, id, 2, 0, RES_OK); cmd[2] = n->dsp_on ? 0 : 1; return; /* RecvData(registrador 0): o jogo pede o desligamento do DSP e lê isto até ele dizer que desligou (1 = desligado) */
  case 0x0002: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 1; return;                   /* RecvDataIsReady: sempre pronto */
  case 0x0011: { /* LoadComponent(tamanho, máscara de programa, máscara de dados, descritor, endereço): [res, carregado, o buffer de volta] */
    uint32_t desc = cmd[4], at = cmd[5];
    dsp_load_component(n, at, cmd[1]);
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = 1; cmd[3] = desc; cmd[4] = at;
    return;
  }
  case 0x0015: { /* RegisterInterruptEvents(interrupção, canal, evento) */
    uint32_t ch = cmd[2];
    KObj *ev = kobj_get(n, cmd[4], KT_EVENT);
    if (ch < 4) kobj_keep(&n->dsp_pipe_ev[ch], ev);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  case 0x0016: { /* GetSemaphoreEventHandle */
    if (!n->dsp_sem) n->dsp_sem = new_event(n, RESET_ONESHOT);
    reply(cmd, id, 1, 2, RES_OK);
    if (n->dsp_sem) { cmd[2] = 0; cmd[3] = kobj_handle(n, n->dsp_sem); } /* o motor guarda o ponteiro: a referência dele fica e cada handle ganha a sua (com put_handle, que passa a do criador para o handle, fechar um deles liberava o evento e deixava os outros e o ponteiro soltos) */
    return;
  }
  case 0x000D: /* WriteProcessPipe(canal, tamanho, buffer): no canal 2 (o protocolo de áudio) o primeiro comando liga o DSP e o jogo passa a ler a lista de endereços */
    if (cmd[1] == 2) {
      uint16_t c16 = 0;
      sys_read(n, cmd[4], &c16, 2);
      if (n->trace_services) fprintf(stderr, "[dsp] pipe 2: comando %u", c16), fputc(10, stderr);
      if (c16 == 1) n->dsp_on = false;          /* desligar */
      else if (!n->dsp_on) {                    /* inicializar (e acordar) */
        memcpy(n->dsp_pipe, DSP_PIPE2_BOOT, sizeof DSP_PIPE2_BOOT);
        n->dsp_pipe_len = sizeof DSP_PIPE2_BOOT; n->dsp_pipe_pos = 0;
        n->dsp_on = true;
        if (n->dsp_pipe_ev[2]) kobj_signal(n, n->dsp_pipe_ev[2]); /* a resposta está pronta: interrupção do pipe */
      }
    }
    else if (cmd[1] == 3 && cmd[2] >= 8 && cmd[2] <= sizeof n->dsp_pipe3) { /* canal 3: o pedido ao decodificador AAC (mensagem de 0x20 bytes) */
      uint8_t req[32] = {0};
      sys_read(n, cmd[4], req, cmd[2]);
      if (n->trace_services) { fprintf(stderr, "[dsp] pipe 3: pedido"); for (uint32_t i = 0; i < cmd[2]; i += 4) { uint32_t w; memcpy(&w, req + i, 4); fprintf(stderr, " %08X", w); } fputc(10, stderr); }
      dsp_aac_request(n, req, n->dsp_pipe3);
      n->dsp_pipe3_len = cmd[2]; n->dsp_pipe3_pos = 0;
      if (n->dsp_pipe_ev[3]) kobj_signal(n, n->dsp_pipe_ev[3]);
    }
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x000F: { /* GetPipeReadableSize(canal, par): o canal é lido antes de reply(), que sobrescreve cmd[1] */
    uint32_t avail = cmd[1] == 3 ? n->dsp_pipe3_len - n->dsp_pipe3_pos : n->dsp_pipe_len - n->dsp_pipe_pos;
    reply(cmd, id, 2, 0, RES_OK);
    cmd[2] = avail;
    return;
  }
  case 0x000E: case 0x0010: { /* ReadPipe / ReadPipeIfPossible(canal, par, tamanho de 16 bits): os dados vão para o buffer estático (descritor e endereço em cmd[64], cmd[65]) */
    bool p3 = cmd[1] == 3;
    uint32_t want = cmd[3] & 0xFFFF, avail = p3 ? n->dsp_pipe3_len - n->dsp_pipe3_pos : n->dsp_pipe_len - n->dsp_pipe_pos, take = want < avail ? want : avail;
    if (take && cmd[65]) sys_write(n, cmd[65], p3 ? n->dsp_pipe3 + n->dsp_pipe3_pos : n->dsp_pipe + n->dsp_pipe_pos, take);
    if (p3) n->dsp_pipe3_pos += take; else n->dsp_pipe_pos += take;
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = take;
    cmd[3] = (take << 14) | 2; /* o descritor do buffer estático volta com o tamanho lido */
    cmd[4] = cmd[65];
    return;
  }
  case 0x000C: /* ConvertProcessAddressFromDspDram(endereço em palavras de 16 bits) */
  { uint32_t w = cmd[1];
    reply(cmd, id, 2, 0, RES_OK);
    cmd[2] = (w << 1) + VA_DSPRAM + 0x40000;
  }
    return;
  default:
    svc_miss(c->sys, s->name, id);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
}

/* fs:USER e as sessões de arquivo. Por ora só leitura do RomFS (archive 3) e do próprio NCCH (archive 0x2345678A: o RomFS inteiro e os arquivos do ExeFS);
 * o save e os dados extras entram na fase do frontend. IDs, argumentos e respostas da documentação pública (3dbrew); o erro de arquivo inexistente
 * (0xC8804464) não foi conferido. */
enum { FS_ARCH_NONE = 0, FS_ARCH_ROMFS = 1, FS_ARCH_SELFNCCH = 2, FS_ARCH_HOST = 3 };
#define FS_ERR_INVALID 0xE0E046BEu
enum { ARCHIVE_ROMFS = 3, ARCHIVE_SELFNCCH = 0x2345678A };
#define RES_FS_NOT_FOUND 0xC8804464u
#define RES_FS_INVALID_ARG 0xE0E046BEu

static uint32_t le32p(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

/* Os jogos de 6ª geração abrem, pelo archive de NCCH, arquivos de títulos do sistema que moram na NAND do console (lista de palavras proibidas, lista de
 * países...) e não vêm nas ROMs. O Citra entrega substitutos embutidos; aqui cada título ganha um RomFS de nível 3 sintético com os arquivos que os
 * jogos procuram (os nomes saíram do que eles pedem). O conteúdo é o mínimo que o jogo aceita: listas sem entradas e, no lugar dos certificados que eles entregam ao http:C antes de
 * enviar ou baixar um vídeo de batalha, um texto qualquer: nada sai deste computador e ninguém os confere. */
static uint8_t *lz10_store(const uint8_t *src, uint32_t n, uint32_t *out_size) { /* formato LZ77 do GBA/DS (tipo 0x10) só com literais */
  uint32_t blocks = (n + 7) / 8;
  uint8_t *o = calloc(1, 4 + n + blocks + 4);
  if (!o) return NULL;
  o[0] = 0x10; o[1] = (uint8_t)n; o[2] = (uint8_t)(n >> 8); o[3] = (uint8_t)(n >> 16);
  uint32_t w = 4;
  for (uint32_t i = 0; i < n; i += 8) { o[w++] = 0; for (uint32_t k = 0; k < 8 && i + k < n; k++) o[w++] = src[i + k]; }
  *out_size = (w + 3) & ~3u;
  return o;
}

static const uint8_t *sys_romfs(N3DS *n, uint32_t title_low, uint32_t *size) {
  int slot = title_low == 0x00010402 ? 1 : title_low == 0x00010602 ? 2 : 0;
  if (slot == 2 && !n->sys_romfs[2]) {
    static const uint8_t none[] = "sem certificado";
    RomfsSrc files[4] = {{"/CACERT_PUBLIC_CA_5.der", none, sizeof none}, {"/CACERT_PUBLIC_CA_6.der", none, sizeof none}, {"/CACERT_PUBLIC_CA_7.der", none, sizeof none}, {"/CACERT_PUBLIC_CA_8.der", none, sizeof none}};
    n->sys_romfs[2] = romfs_build(files, 4, &n->sys_romfs_size[2]);
  }
  if (!n->sys_romfs[slot]) {
    uint8_t zeros[0x40] = {0};
    uint32_t lz_size = 0;
    uint8_t *lz = lz10_store(zeros, sizeof zeros, &lz_size);
    /* uma cópia por região: o jogo pede a da região do console ("__area:" é trocado por JP, US, EU, AU, CN, KR ou TW) */
    RomfsSrc files[7] = {{"/JP/country_LZ.bin", lz, lz_size}, {"/US/country_LZ.bin", lz, lz_size}, {"/EU/country_LZ.bin", lz, lz_size},
                         {"/AU/country_LZ.bin", lz, lz_size}, {"/CN/country_LZ.bin", lz, lz_size}, {"/KR/country_LZ.bin", lz, lz_size}, {"/TW/country_LZ.bin", lz, lz_size}};
    n->sys_romfs[slot] = romfs_build(files, slot == 1 && lz ? 7 : 0, &n->sys_romfs_size[slot]);
    free(lz);
  }
  *size = n->sys_romfs_size[slot];
  return n->sys_romfs[slot];
}

/* abre um arquivo do archive `kind`; `path` é o texto (ASCII) ou os 12 bytes binários do SelfNCCH */
static uint32_t fs_open_in(N3DS *n, int kind, const uint8_t *path, uint32_t len, uint32_t path_type, KObj **out) {
  uint64_t off = 0, size = 0;
  if (kind == FS_ARCH_ROMFS) {
    char p[256];
    uint32_t k = len < 255 ? len : 255;
    memcpy(p, path, k);
    p[k] = 0;
    RomfsEntry e;
    if (path_type == 2 && len >= 12 && le32p(path) == 2) return fs_open_in(n, FS_ARCH_SELFNCCH, path, len, path_type, out); /* um arquivo do ExeFS: os jogos leem o "icon", que diz a versão do contrato de uso que o StreetPass pede */
    if (path_type == 2) { /* binário: o RomFS inteiro, sem os níveis de hash (o deslocamento 0 é o cabeçalho do nível 3) */
      if (!n->ncch.romfs_l3_size) return RES_FS_NOT_FOUND;
      off = n->ncch.romfs_l3_off;
      size = n->ncch.romfs_l3_size;
    } else if (path_type == 3 && romfs_lookup(n, p, &e) && !e.is_dir) { /* ASCII: um arquivo da árvore */
      off = e.off;
      size = e.size;
    } else return RES_FS_NOT_FOUND;
  } else if (kind == FS_ARCH_SELFNCCH) {
    if (len < 12) return RES_FS_INVALID_ARG;
    uint32_t type = le32p(path);
    if (type == 0) { /* RomFS inteiro, sem os níveis de hash */
      if (!n->ncch.romfs_l3_size) return RES_FS_NOT_FOUND;
      off = n->ncch.romfs_l3_off;
      size = n->ncch.romfs_l3_size;
    } else if (type == 2) { /* arquivo do ExeFS, pelo nome de 8 caracteres */
      uint8_t h[0x200];
      if (!n->ncch.exefs_size || !rom_read(&n->rom, n->ncch.ncch_off + n->ncch.exefs_off, h, sizeof h)) return RES_FS_NOT_FOUND;
      bool found = false;
      for (int i = 0; i < 10 && !found; i++) {
        if (!memcmp(h + 16 * i, path + 4, 8) && h[16 * i]) {
          off = n->ncch.ncch_off + n->ncch.exefs_off + 0x200 + le32p(h + 16 * i + 8);
          size = le32p(h + 16 * i + 12);
          found = true;
        }
      }
      if (!found) return RES_FS_NOT_FOUND;
    } else return RES_FS_NOT_FOUND;
  } else return RES_FS_NOT_FOUND;
  KObj *f = kobj_new(n, KT_SESSION);
  if (!f) return 0xD86007F3;
  f->service = SVC_FSFILE;
  snprintf(f->name, sizeof f->name, "fs:file");
  f->f_off = off;
  f->f_size = size;
  *out = f;
  return RES_OK;
}

static int archive_kind(uint32_t id) { return id == ARCHIVE_ROMFS ? FS_ARCH_ROMFS : id == ARCHIVE_SELFNCCH ? FS_ARCH_SELFNCCH : FS_ARCH_NONE; }

static void fs_reply_file(N3DS *n, uint32_t *cmd, uint32_t id, uint32_t res, KObj *f) {
  if (res != RES_OK) { reply(cmd, id, 1, 0, res); return; }
  reply(cmd, id, 1, 2, RES_OK);
  cmd[2] = 0x10; /* handle movido */
  cmd[3] = kobj_handle(n, f);
  f->refs--;
}

/* ---- archives graváveis (SaveData, ExtSaveData, SDMC): o caminho chega em ASCII (tipo 3), UTF-16 (tipo 4) ou binário (tipo 2) */
static void path_to_ascii(const uint8_t *p, uint32_t len, uint32_t type, char *out, size_t cap) {
  size_t k = 0;
  if (type == 4) { for (uint32_t i = 0; i + 1 < len && k + 1 < cap; i += 2) { uint16_t c = (uint16_t)(p[i] | (p[i + 1] << 8)); if (!c) break; out[k++] = c < 128 ? (char)c : '?'; } }
  else { for (uint32_t i = 0; i < len && k + 1 < cap && p[i]; i++) out[k++] = (char)p[i]; }
  out[k] = 0;
}

static const char *host_prefix(N3DS *n, uint32_t lo_handle) { return lo_handle >= 1 && lo_handle <= 16 && n->fs_arch[lo_handle - 1] == FS_ARCH_HOST ? n->fs_prefix[lo_handle - 1] : NULL; }

static uint32_t read_path(N3DS *n, uint32_t ptr, uint32_t size, uint32_t type, char *out, size_t cap) {
  uint8_t raw[512] = {0};
  if (size > sizeof raw) size = sizeof raw;
  if (size) sys_read(n, ptr, raw, size);
  path_to_ascii(raw, size, type, out, cap);
  return size;
}

static KObj *new_host_file(N3DS *n, int node, bool writable) {
  KObj *f = kobj_new(n, KT_SESSION);
  if (!f) return NULL;
  f->service = SVC_FSFILE;
  snprintf(f->name, sizeof f->name, "fs:file");
  f->host = 1; f->hnode = node; f->hwrite = writable;
  f->f_size = fsstore_size(n, node);
  return f;
}

/* os comandos que mexem nos archives graváveis; devolve true se tratou */
static bool fs_host_request(N3DS *n, uint32_t id, uint32_t *cmd) {
  char path[300], path2[300];
  uint32_t err = 0;
  switch (id) {
  case 0x080C: { /* OpenArchive(id, tipo e tamanho do caminho, caminho) */
    if (!fsstore_is_archive(cmd[1])) return false;
    uint8_t raw[32] = {0};
    uint32_t sz = cmd[3] < sizeof raw ? cmd[3] : (uint32_t)sizeof raw;
    if (sz) sys_read(n, cmd[5], raw, sz);
    int slot = 0;
    for (int i = 0; i < 16; i++) if (!n->fs_arch[i]) { slot = i + 1; break; }
    if (!slot) { reply(cmd, id, 1, 0, 0xD86007F3); return true; }
    char prefix[32];
    err = fsstore_open_archive(n, cmd[1], raw, sz, prefix, sizeof prefix);
    if (err) { reply(cmd, id, 1, 0, err); return true; }
    n->fs_arch[slot - 1] = FS_ARCH_HOST;
    snprintf(n->fs_prefix[slot - 1], sizeof n->fs_prefix[0], "%s", prefix);
    reply(cmd, id, 3, 0, RES_OK);
    cmd[2] = (uint32_t)slot; cmd[3] = 0;
    return true;
  }
  case 0x0802: { /* OpenFile(transação, archive (2 palavras), tipo, tamanho, flags, atributos, caminho) */
    const char *pre = host_prefix(n, cmd[2]);
    if (!pre) return false;
    read_path(n, cmd[9], cmd[5], cmd[4], path, sizeof path);
    int node = fsstore_open_file(n, pre, path, cmd[6], &err);
    if (node < 0) { reply(cmd, id, 1, 0, err); return true; }
    KObj *f = new_host_file(n, node, (cmd[6] & 6) != 0);
    fs_reply_file(n, cmd, id, f ? RES_OK : 0xD86007F3, f);
    return true;
  }
  case 0x0803: { /* OpenFileDirectly(transação, archive, tipo e tamanho do caminho do archive, tipo e tamanho do caminho do arquivo, flags, atributos) */
    if (!fsstore_is_archive(cmd[2])) return false;
    uint8_t raw[32] = {0};
    uint32_t sz = cmd[4] < sizeof raw ? cmd[4] : (uint32_t)sizeof raw;
    if (sz) sys_read(n, cmd[10], raw, sz);
    char prefix[32];
    err = fsstore_open_archive(n, cmd[2], raw, sz, prefix, sizeof prefix);
    if (err) { reply(cmd, id, 1, 0, err); return true; }
    read_path(n, cmd[12], cmd[6], cmd[5], path, sizeof path);
    int node = fsstore_open_file(n, prefix, path, cmd[7], &err);
    if (node < 0) { reply(cmd, id, 1, 0, err); return true; }
    KObj *f = new_host_file(n, node, (cmd[7] & 6) != 0);
    fs_reply_file(n, cmd, id, f ? RES_OK : 0xD86007F3, f);
    return true;
  }
  case 0x0804: case 0x0806: case 0x0807: { /* DeleteFile, DeleteDirectory, DeleteDirectoryRecursively(transação, archive, tipo, tamanho, caminho) */
    const char *pre = host_prefix(n, cmd[2]);
    if (!pre) return false;
    read_path(n, cmd[7], cmd[5], cmd[4], path, sizeof path);
    reply(cmd, id, 1, 0, fsstore_delete(n, pre, path, id != 0x0804, id == 0x0807));
    return true;
  }
  case 0x0805: case 0x080A: { /* RenameFile, RenameDirectory(transação, archive e caminho de origem, archive e caminho de destino) */
    const char *pre = host_prefix(n, cmd[2]);
    if (!pre) return false;
    read_path(n, cmd[11], cmd[5], cmd[4], path, sizeof path);
    read_path(n, cmd[13], cmd[9], cmd[8], path2, sizeof path2);
    reply(cmd, id, 1, 0, fsstore_rename(n, pre, path, path2, id == 0x080A));
    return true;
  }
  case 0x0808: { /* CreateFile(transação, archive, tipo, tamanho do caminho, atributos, tamanho do arquivo (64 bits), caminho) */
    const char *pre = host_prefix(n, cmd[2]);
    if (!pre) return false;
    read_path(n, cmd[10], cmd[5], cmd[4], path, sizeof path);
    reply(cmd, id, 1, 0, cmd[8] ? FS_ERR_INVALID : fsstore_create_file(n, pre, path, cmd[7]));
    return true;
  }
  case 0x0809: { /* CreateDirectory(transação, archive, tipo, tamanho do caminho, atributos, caminho) */
    const char *pre = host_prefix(n, cmd[2]);
    if (!pre) return false;
    read_path(n, cmd[8], cmd[5], cmd[4], path, sizeof path);
    reply(cmd, id, 1, 0, fsstore_create_dir(n, pre, path));
    return true;
  }
  case 0x080B: { /* OpenDirectory(archive, tipo, tamanho do caminho, caminho) */
    const char *pre = host_prefix(n, cmd[1]);
    if (!pre) return false;
    read_path(n, cmd[6], cmd[4], cmd[3], path, sizeof path);
    if (n->trace_services) fprintf(stderr, "[fs] pasta %s%s%s\n", pre, path, fsstore_has_dir(n, pre, path) ? "" : " (não existe)");
    if (!fsstore_has_dir(n, pre, path)) { reply(cmd, id, 1, 0, pre[0] == '9' ? 0xC8804478u : 0xC8804471u); return true; } /* no cartão SD, "não encontrado"; num save, "caminho não encontrado" */
    KObj *d = kobj_new(n, KT_SESSION);
    if (!d) { reply(cmd, id, 1, 0, 0xD86007F3); return true; }
    d->service = SVC_FSDIR;
    snprintf(d->name, sizeof d->name, "fs:dir");
    d->host = 1; d->dir_pos = 0;
    snprintf(d->hprefix, sizeof d->hprefix, "%s", pre);
    snprintf(d->hpath, sizeof d->hpath, "%s", path);
    fs_reply_file(n, cmd, id, RES_OK, d);
    return true;
  }
  case 0x084C: { /* FormatSaveData(id do archive, tipo e tamanho do caminho, blocos, pastas, arquivos, buckets...) */
    uint8_t raw[32] = {0};
    uint32_t sz = cmd[3] < sizeof raw ? cmd[3] : (uint32_t)sizeof raw;
    if (sz) sys_read(n, cmd[11], raw, sz);
    reply(cmd, id, 1, 0, fsstore_format(n, cmd[1], raw, sz, cmd[5], cmd[6]));
    return true;
  }
  case 0x080F: reply(cmd, id, 1, 0, fsstore_format(n, 4, NULL, 0, cmd[2], cmd[3])); return true; /* FormatThisUserSaveData */
  case 0x0851: { /* CreateExtSaveData(informação (tipo de mídia, id de 64 bits), pastas, arquivos, limite de tamanho, ícone) */
    uint8_t raw[12] = {0};
    memcpy(raw, &cmd[1], 4); memcpy(raw + 4, &cmd[2], 4); memcpy(raw + 8, &cmd[3], 4);
    reply(cmd, id, 1, 0, fsstore_format(n, 6, raw, 12, cmd[5], cmd[6]));
    return true;
  }
  case 0x0852: { /* DeleteExtSaveData */
    uint8_t raw[12] = {0};
    memcpy(raw, &cmd[1], 4); memcpy(raw + 4, &cmd[2], 4); memcpy(raw + 8, &cmd[3], 4);
    reply(cmd, id, 1, 0, fsstore_delete_archive(n, 6, raw, 12));
    return true;
  }
  case 0x0845: { /* GetFormatInfo(id do archive, tipo e tamanho do caminho, caminho): só existe se o archive foi formatado */
    if (!fsstore_is_archive(cmd[1])) return false;
    uint8_t raw[32] = {0};
    uint32_t sz = cmd[3] < sizeof raw ? cmd[3] : (uint32_t)sizeof raw;
    if (sz) sys_read(n, cmd[5], raw, sz);
    char prefix[32];
    err = fsstore_open_archive(n, cmd[1], raw, sz, prefix, sizeof prefix);
    if (err) { reply(cmd, id, 1, 0, err); return true; }
    uint32_t fi[3] = {0x80000, 100, 100};
    fsstore_format_info(n, prefix, fi);
    reply(cmd, id, 5, 0, RES_OK);
    cmd[2] = fi[0]; cmd[3] = fi[1]; cmd[4] = fi[2]; cmd[5] = 1; /* tamanho total, pastas, arquivos, dados duplicados */
    return true;
  }
  case 0x0849: reply(cmd, id, 5, 0, RES_OK); cmd[2] = 512; cmd[3] = 4096; cmd[4] = 0x10000; cmd[5] = 0x8000; return true; /* GetArchiveResource */
  default: return false;
  }
}

/* sessão de arquivo de um archive gravável */
static bool fsfile_host_request(N3DS *n, KObj *s, uint32_t id, uint32_t *cmd) {
  if (!s->host) return false;
  switch (id) {
  case 0x0802: { /* Read */
    uint64_t pos = cmd[1] | ((uint64_t)cmd[2] << 32);
    uint32_t want = cmd[3], dst = cmd[5], desc = cmd[4], got = 0;
    uint8_t *tmp = malloc(want ? want : 1);
    if (!tmp) { reply(cmd, id, 1, 0, 0xD86007F3); return true; }
    fsstore_read(n, s->hnode, pos, tmp, want, &got);
    if (got) sys_write(n, dst, tmp, got);
    free(tmp);
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = got; cmd[3] = desc; cmd[4] = dst;
    return true;
  }
  case 0x0803: { /* Write(deslocamento de 64 bits, tamanho, opção de descarga, buffer) */
    uint64_t pos = cmd[1] | ((uint64_t)cmd[2] << 32);
    uint32_t size = cmd[3], desc = cmd[5], src = cmd[6], wrote = 0, res = RES_OK;
    if (!s->hwrite) { reply(cmd, id, 1, 0, 0xC8804464u); return true; }
    uint8_t *tmp = malloc(size ? size : 1);
    if (!tmp) { reply(cmd, id, 1, 0, 0xD86007F3); return true; }
    if (sys_read(n, src, tmp, size)) res = fsstore_write(n, s->hnode, pos, tmp, size, &wrote); else res = 0xE0E046BEu;
    free(tmp);
    if (cmd[4]) fsstore_flush(n);
    reply(cmd, id, 2, 2, res);
    cmd[2] = wrote; cmd[3] = desc; cmd[4] = src;
    return true;
  }
  case 0x0804: reply(cmd, id, 3, 0, RES_OK); { uint64_t sz = fsstore_size(n, s->hnode); cmd[2] = (uint32_t)sz; cmd[3] = (uint32_t)(sz >> 32); } return true; /* GetSize */
  case 0x0805: reply(cmd, id, 1, 0, s->hwrite ? fsstore_set_size(n, s->hnode, cmd[1] | ((uint64_t)cmd[2] << 32)) : 0xC8804464u); return true; /* SetSize */
  case 0x0808: fsstore_flush(n); reply(cmd, id, 1, 0, RES_OK); return true; /* Close */
  case 0x0809: fsstore_flush(n); reply(cmd, id, 1, 0, RES_OK); return true; /* Flush */
  default: return false;
  }
}

/* sessão de pasta: Read(quantidade, buffer) devolve entradas de 0x228 bytes (nome em UTF-16 no início, nome curto 8.3 em +0x20C, 1 em +0x21A, os
 * atributos em +0x21C (pasta, oculto, arquivo, só leitura: um byte cada) e o tamanho de 64 bits em +0x220) */
static void fsdir_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  if (id == 0x0801) {
    uint32_t count = cmd[1], desc = cmd[2], dst = cmd[3], done = 0;
    for (; done < count; done++) {
      char name[260];
      bool is_dir = false;
      uint64_t size = 0;
      if (fsstore_list(n, s->hprefix, s->hpath, s->dir_pos, name, sizeof name, &is_dir, &size) != 1) break;
      uint8_t ent[0x228];
      memset(ent, 0, sizeof ent);
      for (int i = 0; name[i] && i < 0x105; i++) { ent[2 * i] = (uint8_t)name[i]; }
      const char *ext = is_dir ? NULL : strrchr(name, '.');
      size_t stem = ext ? (size_t)(ext - name) : strlen(name);
      for (size_t i = 0; i < stem && i < 8; i++) ent[0x20C + i] = (uint8_t)toupper((unsigned char)name[i]);
      for (int i = 0; ext && ext[1 + i] && i < 3; i++) ent[0x216 + i] = (uint8_t)toupper((unsigned char)ext[1 + i]);
      ent[0x21A] = 1; ent[0x21C] = is_dir; ent[0x21E] = !is_dir;
      memcpy(ent + 0x220, &size, 8);
      sys_write(n, dst + done * 0x228, ent, sizeof ent);
      s->dir_pos++;
    }
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = done; cmd[3] = desc; cmd[4] = dst;
    return;
  }
  reply(cmd, id, 1, 0, RES_OK); /* Close */
}

static void fs_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  if (fs_host_request(n, id, cmd)) return;
  switch (id) {
  case 0x0803: { /* OpenFileDirectly(transação, archive, tipo e tamanho do caminho do archive, tipo e tamanho do caminho do arquivo, flags, atributos) */
    uint8_t path[256] = {0};
    uint32_t plen = cmd[6] < 255 ? cmd[6] : 255;
    sys_read(n, cmd[12], path, plen);
    if (n->trace_services) {
      fprintf(stderr, "[fs:USER] OpenFileDirectly archive=%08X tipo=%u caminho:", cmd[2], cmd[5]);
      for (uint32_t i = 0; i < plen; i++) fprintf(stderr, " %02X", path[i]);
      fprintf(stderr, "\n");
    }
    KObj *f = NULL;
    uint32_t r;
    uint8_t apath[32] = {0};
    uint32_t alen = cmd[4] < 32 ? cmd[4] : 32;
    if (cmd[2] == ARCHIVE_SELFNCCH && alen >= 8) sys_read(n, cmd[10], apath, alen);
    if (n->trace_services && cmd[2] == ARCHIVE_SELFNCCH) {
      fprintf(stderr, "[fs:USER]   archive do título:");
      for (uint32_t i = 0; i < alen; i++) fprintf(stderr, " %02X", apath[i]);
      fprintf(stderr, "\n");
    }
    bool sysfile = cmd[2] == ARCHIVE_SELFNCCH && alen >= 8 && (le32p(apath + 4) >> 16) == 0x0004 && (le32p(apath + 4) & 0xFFFF) != 0;
    if (sysfile) {
      /* título do sistema (categoria 0x0004xxxx com xxxx != 0): arquivo sintético */
      f = kobj_new(n, KT_SESSION);
      if (!f) r = 0xD86007F3;
      else { f->service = SVC_FSFILE; snprintf(f->name, sizeof f->name, "fs:file"); { uint32_t sz = 0; f->f_data = sys_romfs(n, le32p(apath), &sz); f->f_size = sz; } r = RES_OK; }
    } else r = fs_open_in(n, archive_kind(cmd[2]), path, plen, cmd[5], &f);
    fs_reply_file(n, cmd, id, r, f);
    return;
  }
  case 0x080C: { /* OpenArchive(archive, tipo e tamanho do caminho): devolve um handle de 64 bits */
    int kind = archive_kind(cmd[1]);
    if (n->trace_services) fprintf(stderr, "[fs:USER] OpenArchive %08X\n", cmd[1]);
    if (!kind) { reply(cmd, id, 1, 0, RES_FS_NOT_FOUND); return; }
    int slot = 0;
    for (int i = 0; i < 16; i++) if (!n->fs_arch[i]) { slot = i + 1; break; }
    if (!slot) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    n->fs_arch[slot - 1] = (uint8_t)kind;
    reply(cmd, id, 3, 0, RES_OK);
    cmd[2] = (uint32_t)slot;
    cmd[3] = 0;
    return;
  }
  case 0x0802: { /* OpenFile(transação, archive (2 palavras), tipo e tamanho do caminho, flags, atributos) com o caminho num buffer estático */
    uint32_t slot = cmd[2];
    uint8_t path[256] = {0};
    uint32_t plen = cmd[5] < 255 ? cmd[5] : 255;
    sys_read(n, cmd[9], path, plen);
    if (n->trace_services) fprintf(stderr, "[fs:USER] OpenFile archive=%u tipo=%u \"%.*s\"\n", slot, cmd[4], (int)plen, path);
    KObj *f = NULL;
    uint32_t r = slot >= 1 && slot <= 16 && n->fs_arch[slot - 1] ? fs_open_in(n, n->fs_arch[slot - 1], path, plen, cmd[4], &f) : RES_FS_INVALID_ARG;
    fs_reply_file(n, cmd, id, r, f);
    return;
  }
  case 0x080E: { /* CloseArchive */
    uint32_t slot = cmd[1];
    if (slot >= 1 && slot <= 16) n->fs_arch[slot - 1] = FS_ARCH_NONE;
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  case 0x0863: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return; /* GetPriority */
  case 0x0817: case 0x0818: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 1; return; /* IsSdmcDetected, IsSdmcWritable: o cartão SD existe (os jogos de 7ª geração se recusam a abrir sem ele) */
  default:
    svc_miss(c->sys, s->name, id);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
}

/* A leitura do cartucho leva tempo, e a thread que pediu dorme até ela acabar: 0,6 ms por pedido mais 95 ns por byte (uns 10 MB/s), a média medida em consoles
 * O3DS e O2DS (https://gist.github.com/B3n30/ac40eac20603f519ff106107f4ac9182). Sem isso, a thread do Ultra Sun que carrega uma cena lia 15 arquivos (4,9 MB) de
 * uma vez, a que os descomprime e libera a memória, de prioridade pior, não rodava nunca, e o jogo parava por falta de memória (Photo Club e Hall da Fama). */
enum { READ_NS = 600000, READ_NS_BYTE = 95 };
static void read_takes_time(N3DS *n, uint32_t bytes) {
  if (n->running) kernel_sleep_ns(n, n->running, READ_NS + (int64_t)bytes * READ_NS_BYTE);
}

static void fsfile_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  if (fsfile_host_request(n, s, id, cmd)) return;
  if (id == 0x080C) { /* OpenLinkFile: um segundo handle para o mesmo arquivo, com posição própria */
    KObj *d = kobj_new(n, KT_SESSION);
    if (!d) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    d->service = SVC_FSFILE;
    snprintf(d->name, sizeof d->name, "fs:file");
    d->f_off = s->f_off; d->f_size = s->f_size; d->f_data = s->f_data; d->host = s->host; d->hwrite = s->hwrite; d->hnode = s->hnode;
    fs_reply_file(n, cmd, id, RES_OK, d);
    return;
  }
  switch (id) {
  case 0x0802: { /* Read(deslocamento de 64 bits, tamanho, buffer): devolve quantos bytes leu */
    uint64_t pos = cmd[1] | ((uint64_t)cmd[2] << 32);
    uint32_t want = cmd[3], dst = cmd[5], desc = cmd[4], done = 0;
    if (n->trace_services) fprintf(stderr, "[fs:file] Read off=%llX pos=%llX tam=%X destino=%08X arquivo=%llX/%llX\n", (unsigned long long)s->f_off, (unsigned long long)pos, want, dst, (unsigned long long)s->f_off, (unsigned long long)s->f_size);
    if (pos > s->f_size) want = 0;
    else if (want > s->f_size - pos) want = (uint32_t)(s->f_size - pos);
    static uint8_t tmp[1 << 16];
    while (done < want) {
      uint32_t k = want - done < sizeof tmp ? want - done : (uint32_t)sizeof tmp;
      if (s->f_data) memcpy(tmp, s->f_data + pos + done, k);
      else if (!rom_read(&n->rom, s->f_off + pos + done, tmp, k)) break;
      if (!sys_write(n, dst + done, tmp, k)) break;
      done += k;
    }
    if (n->trace_services && done != cmd[3]) fprintf(stderr, "[fs:file] Read INCOMPLETA pedido=%X lido=%X\n", cmd[3], done);
    reply(cmd, id, 2, 2, done == want ? RES_OK : 0xE0E046BEu);
    cmd[2] = done;
    cmd[3] = desc;
    cmd[4] = dst;
    read_takes_time(n, done);
    return;
  }
  case 0x0804: if (n->trace_services) fprintf(stderr, "[fs:file] GetSize de arquivo off=%llX -> %llX\n", (unsigned long long)s->f_off, (unsigned long long)s->f_size); reply(cmd, id, 3, 0, RES_OK); cmd[2] = (uint32_t)s->f_size; cmd[3] = (uint32_t)(s->f_size >> 32); return; /* GetSize */
  default: svc_miss(c->sys, s->name, id); reply(cmd, id, 1, 0, RES_OK); return; /* Close, Flush, SetPriority... */
  }
}

/* cfg:u: os blocos de configuração do console. Os valores são os de um console americano em inglês (as ROMs deste projeto são todas dos EUA); os
 * IDs de comando e de bloco são da documentação pública (3dbrew). O que o jogo pede e não está aqui devolve zeros. */
enum { CFG_BLK_STEREO = 0x00050005, CFG_BLK_LANGUAGE = 0x000A0002, CFG_LANG_ENGLISH = 1, CFG_REGION_USA = 2 };

/* --lang: o idioma do console por código curto (a ordem é a dos valores do bloco: 0 japonês, 1 inglês, 2 francês, 3 alemão, 4 italiano, 5 espanhol, 6 chinês simplificado, 7 coreano,
 * 8 holandês, 9 português, 10 russo, 11 chinês tradicional); o jogo que não tem o idioma escolhe outro sozinho */
bool n3ds_set_language(N3DS *n, const char *code) {
  static const char *const L[12] = {"ja", "en", "fr", "de", "it", "es", "zh", "ko", "nl", "pt", "ru", "tw"};
  char c[3] = {0, 0, 0};
  for (int i = 0; i < 2 && code && code[i]; i++) c[i] = (char)(code[i] >= 'A' && code[i] <= 'Z' ? code[i] + 32 : code[i]);
  if (!code || strlen(code) != 2) return false;
  for (int i = 0; i < 12; i++) if (!strcmp(c, L[i])) { n->cfg_lang = (uint8_t)i; n->cfg_lang_set = true; return true; }
  return false;
}

/* A região do console segue o idioma pedido por --lang: um console americano não fica em japonês, coreano ou chinês, e os jogos de várias línguas conferem a região junto com o idioma.
 * Valores de SecureInfoGetRegion: 0 Japão, 1 Américas, 2 Europa, 3 Austrália, 4 China, 5 Coreia, 6 Taiwan. Sem --lang (ou em inglês, francês, espanhol e português) é a das Américas. */
static uint8_t cfg_region(const N3DS *n) {
  if (!n->cfg_lang_set) return 1;
  switch (n->cfg_lang) {
  case 0: return 0;                 /* ja */
  case 3: case 4: case 8: case 10: return 2; /* de, it, nl, ru */
  case 6: return 4;                 /* zh */
  case 7: return 5;                 /* ko */
  case 11: return 6;                /* tw */
  default: return 1;
  }
}

static void cfg_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  switch (id) {
  case 0x0001: { /* GetConfigInfoBlk2(tamanho, bloco) com o destino num buffer mapeado (cmd[3] = descritor, cmd[4] = endereço) */
    uint32_t size = cmd[1], blk = cmd[2], dst = cmd[4];
    static uint8_t buf[0x1000];
    memset(buf, 0, sizeof buf);
    if (size > sizeof buf) { reply(cmd, id, 1, 0, 0xE0E01BF2u); return; }
    if (blk == CFG_BLK_LANGUAGE && size >= 1) buf[0] = n->cfg_lang_set ? n->cfg_lang : CFG_LANG_ENGLISH;
    if (blk == CFG_BLK_STEREO && size >= 32) { /* ajustes da tela estereoscópica: 8 floats (62, 289, 76,6, 46,08, 10, 5, 55,58, 21,57), o que o console de referência devolve; os jogos dividem por eles na câmera */
      static const uint32_t stereo[8] = {0x42780000, 0x43908000, 0x4299999A, 0x423851EC, 0x41200000, 0x40A00000, 0x425E51EC, 0x41AC8F5C};
      memcpy(buf, stereo, sizeof stereo);
    }
    { /* os demais blocos que o console de referência traz no arquivo de configuração (cfg do Azahar): país, nome, aniversário, modo de som... */
      static const struct { uint32_t id; uint16_t n; uint8_t d[40]; } T[] = {
        {0x00070001, 1, {0x01}}, {0x000B0000, 4, {0x00, 0x00, 0x02, 0x31}} /* 2 bytes sem uso, estado e país (49: Estados Unidos) */, {0x000D0000, 4, {0x7F, 0x7F, 0x7F, 0x7F}} /* a versão do contrato de uso já aceita (os dois primeiros bytes): sem ela os jogos recusam o StreetPass e a internet */, {0x000A0001, 2, {0x07, 0x0B}},
        {0x00090002, 4, {0x00, 0x00, 0xCD, 0xFB}}, {0x00050001, 2, {0x02, 0x00}},
        {0x000B0001, 28, {0x55, 0x00, 0x6E, 0x00, 0x69, 0x00, 0x74, 0x00, 0x65, 0x00, 0x64, 0x00, 0x20, 0x00, 0x53, 0x00, 0x74, 0x00, 0x61, 0x00, 0x74, 0x00, 0x65, 0x00, 0x73, 0x00}}, {0x000B0002, 28, {0x57, 0x00, 0x61, 0x00, 0x73, 0x00, 0x68, 0x00, 0x69, 0x00, 0x6E, 0x00, 0x67, 0x00, 0x74, 0x00, 0x6F, 0x00, 0x6E, 0x00, 0x20, 0x00, 0x44, 0x00, 0x43, 0x00}},
        {0x000A0000, 14, {0x50, 0x00, 0x4C, 0x00, 0x41, 0x00, 0x59, 0x00, 0x45, 0x00, 0x52, 0x00}},
      };
      for (size_t k = 0; k < sizeof T / sizeof T[0]; k++) if (T[k].id == blk) { memcpy(buf, T[k].d, T[k].n < size ? T[k].n : size); break; }
      if (n->ident.set && (blk == 0x00090000 || blk == 0x00090001) && size >= 8) memcpy(buf, n->ident.console_id, 8); /* o número do aparelho */
      if (n->ident.set && blk == 0x000A0000 && size >= 2 * FRD_NAME) { uint16_t name[FRD_NAME]; frd_my_name(n, name); memset(buf, 0, 2 * FRD_NAME); memcpy(buf, name, 2 * FRD_NAME - 2); } /* o nome do console */
    }
    if (n->trace_services) fprintf(stderr, "[cfg:u] bloco %08X, %u bytes\n", blk, size);
    sys_write(n, dst, buf, size);
    reply(cmd, id, 1, 2, RES_OK);
    cmd[2] = cmd[3];
    cmd[3] = dst;
    return;
  }
  case 0x0002: reply(cmd, id, 2, 0, RES_OK); cmd[2] = cfg_region(n); return;      /* SecureInfoGetRegion */
  case 0x0003: { /* GenHashConsoleUnique(sal): um número de 64 bits só deste aparelho e deste sal; o console padrão responde zero */
    uint32_t in[3] = {n->ident.console_id[0], n->ident.console_id[1], cmd[1]};
    uint8_t h[20] = {0};
    if (n->ident.set) n3ds_sha1(in, sizeof in, h);
    reply(cmd, id, 3, 0, RES_OK);
    memcpy(&cmd[2], h, 8);
    return;
  }
  case 0x0004: reply(cmd, id, 2, 0, RES_OK); cmd[2] = cfg_region(n) == 1; return; /* GetRegionCanadaUSA: só nas Américas */
  case 0x0005: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;                  /* GetSystemModel: 3DS comum */
  case 0x0006: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 1; return;                  /* GetModelNintendo2DS: 1 = não é um 2DS */
  default: svc_miss(c->sys, s->name, id); reply(cmd, id, 1, 0, RES_OK); return;
  }
}

/* ptm:u (estado do aparelho e pedômetro). O stub genérico devolvia só o código de resultado e deixava os parâmetros de saída com o lixo da pilha do jogo; o Omega Ruby pede o histórico
 * de passos das últimas 24 horas (comando 0x0B: horas, hora inicial em 64 bits e um buffer mapeado de escrita com um u16 por hora) e a resposta mudava com o que havia na pilha. */
/* err:f: o jogo (ou o sistema) lançou um erro fatal. O comando 1 (Throw) manda uma estrutura ErrInfo num buffer estático: tipo (byte 0), código de resultado (4), endereço do programa (8) e, a partir do 0x28, uma mensagem.
 * Não há tela de erro aqui: o conteúdo vai para o aviso do motor e para a saída de erro, que é o que diz por que o jogo parou; a resposta é sucesso, como antes. */
static void errf_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  if (id == 0x0001) {
    uint32_t size = cmd[1] >> 14, ptr = cmd[2];
    uint8_t b[0x120] = {0};
    if (size > sizeof b) size = sizeof b;
    if (!sys_read(n, ptr, b, size)) size = 0;
    char txt[0x100];
    int k = 0;
    for (uint32_t i = 0x28; i < size && k < (int)sizeof txt - 1; i++) txt[k++] = (b[i] >= 32 && b[i] < 127) ? (char)b[i] : '.';
    txt[k] = 0;
    snprintf(n->warn, sizeof n->warn, "O jogo chamou err:f (erro fatal): tipo=%u resultado=%08X pc=%08X texto=\"%.200s\"; comando=%08X %08X %08X %08X, buffer de %u bytes em %08X, quadro %llu.", b[0], le32p(b + 4), le32p(b + 8), txt, cmd[0], cmd[1], cmd[2], cmd[3], size, ptr, (unsigned long long)n->frames);
    fprintf(stderr, "%s", n->warn);
    fputc(10, stderr);
    { /* o caminho até aqui: o lr e os endereços de código que aparecem no alto da pilha (de 0x100000 a 0x700000) */
      fprintf(stderr, "[err:f] lr=%08X sp=%08X pilha:", c->r[14], c->r[13]);
      for (uint32_t i = 0, achados = 0; i < 96 && achados < 14; i++) {
        uint32_t v = 0;
        if (!sys_read(n, c->r[13] + 4 * i, &v, 4)) break;
        if (v >= 0x100000 && v < 0x700000) { fprintf(stderr, " %08X", v); achados++; }
      }
      fputc(10, stderr);
    }
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  svc_miss(n, s->name, id);
  reply(cmd, id, 1, 0, RES_OK);
}

static void ptm_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  switch (id) {
  case 0x0005: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;   /* GetAdapterState: sem carregador na tomada */
  case 0x0006: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 1; return;   /* GetShellState: tampa aberta */
  case 0x0007: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 5; return;   /* GetBatteryLevel: cheia (0 a 5) */
  case 0x0008: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;   /* GetBatteryChargeState: não está carregando */
  case 0x0009: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;   /* GetPedometerState: desligado */
  case 0x000B: { /* GetStepHistory: nenhum passo em nenhuma hora (o tamanho do buffer vem no descritor) */
    uint32_t desc = cmd[4], dst = cmd[5], size = desc >> 4;
    static const uint8_t zeros[0x400];
    if (size > sizeof zeros) size = sizeof zeros;
    if (size) sys_write(n, dst, zeros, size);
    reply(cmd, id, 1, 2, RES_OK);
    cmd[2] = desc; cmd[3] = dst;
    return;
  }
  case 0x000C: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;   /* GetTotalStepCount */
  default: n->last_unsupported_cmd = id; snprintf(n->last_unsupported_service, sizeof n->last_unsupported_service, "%s", s->name); svc_miss(n, s->name, id); reply(cmd, id, 1, 0, RES_OK); return;
  }
}

void service_request(Cpu *c, KObj *session, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  if (n->trace_services) {
    fprintf(stderr, "[%s] cmd %04X (%u normais, %u de tradução)", session->name, id, (cmd[0] >> 6) & 63, cmd[0] & 63);
    for (uint32_t i = 0; i < ((cmd[0] >> 6) & 63) + (cmd[0] & 63) && i < 12; i++) fprintf(stderr, " %08X", cmd[1 + i]);
    fprintf(stderr, "\n");
  } else if (n->trace_net && session->service == SVC_IR) {
    fprintf(stderr, "[ir] %u comando %04X %08X %08X %08X\n", (unsigned)n->frames, id, cmd[1], cmd[2], cmd[3]);
  } else if (n->trace_net && (session->service == SVC_CEC || session->service == SVC_CAM || session->service == SVC_FRD || session->service == SVC_AC)) {
    fprintf(stderr, "[%s] %u comando %04X", session->service == SVC_CEC ? "cec" : session->service == SVC_CAM ? "cam" : session->service == SVC_AC ? "ac" : "frd", (unsigned)n->frames, id);
    for (int i = 1; i < 9; i++) fprintf(stderr, " %08X", cmd[i]);
    fputc('\n', stderr);
  } else if (n->trace_net && session->service == SVC_UDS && id != 0x14 && id != 0x17 && id != 0x1F && id != 0x0B) {
    fprintf(stderr, "[uds] %llu comando %04X", (unsigned long long)n->frames, id);
    for (int i = 1; i < 6; i++) fprintf(stderr, " %08X", cmd[i]);
    fputc('\n', stderr);
  }
  if (session->service != SVC_SRV) count_service(n, session->name);
  snprintf(n->creator, sizeof n->creator, "%.15s", session->name);
  switch (session->service) {
  case SVC_SRV: srv_request(c, session, cmd); break;
  case SVC_APT: apt_request(c, session, cmd); break;
  case SVC_GSP: gsp_request(c, session, cmd); break;
  case SVC_HID: hid_request(c, session, cmd); break;
  case SVC_DSP: dsp_request(c, session, cmd); break;
  case SVC_FRD: frd_request(c, session, cmd); break;
  case SVC_AC: ac_request(c, session, cmd); break;
  case SVC_SOC: soc_request(c, session, cmd); break;
  case SVC_HTTP: http_request(c, session, cmd); break;
  case SVC_BOSS: boss_request(c, session, cmd); break;
  case SVC_UDS: uds_request(c, session, cmd); break;
  case SVC_CEC: cecd_request(c, session, cmd); break;
  case SVC_CAM: cam_request(c, session, cmd); break;
  case SVC_IR: ir_request(c, session, cmd); break;
  case SVC_Y2R: y2r_request(c, session, cmd); break;
  case SVC_ERRF: errf_request(c, session, cmd); break;
  case SVC_FS: fs_request(c, session, cmd); break;
  case SVC_CFG: cfg_request(c, session, cmd); break;
  case SVC_PTM: ptm_request(c, session, cmd); break;
  case SVC_FSFILE: fsfile_request(c, session, cmd); break;
  case SVC_FSDIR: fsdir_request(c, session, cmd); break;
  case SVC_LDR: ldr_request(c, session, cmd); break;
  default:
    n->last_unsupported_cmd = id;
    snprintf(n->last_unsupported_service, sizeof n->last_unsupported_service, "%s", session->name);
    svc_miss(n, session->name, id);
    reply(cmd, id, 1, 0, RES_OK);
    break;
  }
  if (n->trace_services) fprintf(stderr, "  -> resultado %08X", cmd[1]), fputc(10, stderr);
}

/* No VBlank o GSP aplica a atualização de framebuffer que o jogo deixou na memória compartilhada (+0x200 a tela superior, +0x240 a inferior: índice da
 * entrada ativa, flag "sujo" que o jogo põe e o GSP limpa, e duas entradas de 0x1C bytes: endereço esquerdo e direito, passo, formato). O jogo espera a
 * flag voltar a zero para trocar de quadro; sem isso ele não sai da espera do VBlank. */
static void gsp_apply_framebuffers(N3DS *n) {
  if (!n->gsp_shm) return;
  for (int s = 0; s < 2; s++) {
    uint8_t *u = n->gsp_shm + 0x200 + 0x40 * s;
    if (!u[1]) continue;
    const uint32_t *e = (const uint32_t *)(u + 4 + 0x1C * (u[0] & 1));
    n->fb[s].addr_left = e[1]; n->fb[s].addr_right = e[2]; n->fb[s].stride = e[3]; n->fb[s].format = e[4]; n->fb[s].valid = 1;
    u[1] = 0;
  }
}

/* O HID de verdade atualiza a memória compartilhada umas 200 vezes por segundo e dispara os eventos de pad e de toque; aqui é uma vez por quadro.
 * Pad (em +0x00): marcas de tempo, índice da entrada mais recente (0 a 7) e 8 entradas de 0x10 bytes a partir de +0x28 (estado, botões que entraram e
 * saíram, círculo analógico). Toque (em +0xA8): índice em +0xB8 e 8 entradas de 8 bytes a partir de +0xC8 (x, y e a validade). */
static void hid_tick(N3DS *n) {
  if (!n->hid_shm) return;
  uint8_t *m = n->hid_shm;
  uint32_t idx = (le32p(m + 0x10) + 1) & 7, prev_idx = (idx + 7) & 7;
  bool off = applet_owns_input(n);
  uint32_t cur = off ? 0 : n->buttons & 0xFFF;
  if (off) n->circle_x = n->circle_y = 0;
  if (n->circle_x > 40) cur |= 1u << 28;
  if (n->circle_x < -40) cur |= 1u << 29;
  if (n->circle_y > 40) cur |= 1u << 30;
  if (n->circle_y < -40) cur |= 1u << 31;
  uint32_t prev = le32p(m + 0x28 + 0x10 * prev_idx), add = cur & ~prev, rem = prev & ~cur;
  uint8_t *e = m + 0x28 + 0x10 * idx;
  memcpy(e, &cur, 4); memcpy(e + 4, &add, 4); memcpy(e + 8, &rem, 4);
  memcpy(e + 12, &n->circle_x, 2); memcpy(e + 14, &n->circle_y, 2);
  uint64_t now = n->now;
  if (!idx) { memcpy(m + 8, m, 8); memcpy(m, &now, 8); }
  memcpy(m + 0x10, &idx, 4);
  uint32_t tidx = (le32p(m + 0xB8) + 1) & 7;
  uint8_t *t = m + 0xC8 + 8 * tidx;
  uint16_t tx = (uint16_t)n->touch_x, ty = (uint16_t)n->touch_y;
  uint32_t valid = n->touch_down && !off ? 1 : 0;
  memcpy(t, &tx, 2); memcpy(t + 2, &ty, 2); memcpy(t + 4, &valid, 4);
  if (!tidx) { memcpy(m + 0xA8 + 8, m + 0xA8, 8); memcpy(m + 0xA8, &now, 8); }
  memcpy(m + 0xB8, &tidx, 4);
  if (n->hid_ev[0]) kobj_signal(n, n->hid_ev[0]);
  if (n->hid_ev[1]) kobj_signal(n, n->hid_ev[1]);
}

void services_gsp_deliver(N3DS *n) {
  n->gsp_due = 0;
  for (uint32_t i = 0; i < 8; i++) while (n->gsp_pend[i]) { n->gsp_pend[i]--; gsp_signal(n, i); }
}

void services_vblank(N3DS *n) {
  applet_tick(n);
  cam_tick(n);
  hid_tick(n);
  gsp_apply_framebuffers(n);
  services_gsp_deliver(n);
  gsp_signal(n, GSPINT_VBLANK0);
  gsp_signal(n, GSPINT_VBLANK1);
}
