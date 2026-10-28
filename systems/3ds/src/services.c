/* Serviços do sistema (HLE): srv:, APT, GSP, HID e uma lista de serviços de mentira que respondem "sucesso" (a rodada 1 só precisa deixar o
 * jogo andar e registrar o que ele pede: n->svc_name e n->last_unsupported_*; a lista completa de comandos por serviço sai desse registro).
 * O formato do buffer de comando (cabeçalho = id << 16 | parâmetros normais << 6 | parâmetros de tradução) segue a documentação pública. */
#include <stdlib.h>
#include <string.h>

#include "n3ds.h"

enum { RES_OK = 0, RES_SERVICE_NOT_FOUND = 0xD8E06406, RES_PORT_NOT_FOUND = 0xD88007FA };

typedef struct { const char *name; int id; } ServiceDef;
static const ServiceDef DEFS[] = {
  {"srv:", SVC_SRV}, {"APT:U", SVC_APT}, {"APT:S", SVC_APT}, {"APT:A", SVC_APT}, {"gsp::Gpu", SVC_GSP}, {"hid:USER", SVC_HID}, {"hid:SPVR", SVC_HID},
  {"fs:USER", SVC_FS}, {"cfg:u", SVC_CFG}, {"cfg:i", SVC_CFG}, {"cfg:s", SVC_CFG}, {"ptm:u", SVC_PTM}, {"ptm:sysm", SVC_PTM}, {"dsp::DSP", SVC_DSP},
  {"ldr:ro", SVC_LDR},
  /* serviços que os jogos pedem no ExHeader e que, por ora, só respondem sucesso */
  {"ac:u", SVC_STUB}, {"act:u", SVC_STUB}, {"am:app", SVC_STUB}, {"am:net", SVC_STUB}, {"boss:U", SVC_STUB}, {"cam:u", SVC_STUB}, {"cecd:u", SVC_STUB},
  {"dlp:FKCL", SVC_STUB}, {"dlp:SRVR", SVC_STUB}, {"frd:u", SVC_FRD}, {"frd:a", SVC_FRD}, {"frd:n", SVC_FRD}, {"http:C", SVC_STUB}, {"ir:USER", SVC_STUB}, {"ir:u", SVC_STUB}, {"mic:u", SVC_STUB},
  {"ndm:u", SVC_STUB}, {"news:u", SVC_STUB}, {"nfc:u", SVC_STUB}, {"nim:aoc", SVC_STUB}, {"nwm::UDS", SVC_STUB}, {"qtm:u", SVC_STUB}, {"soc:U", SVC_STUB},
  {"ssl:C", SVC_STUB}, {"y2r:u", SVC_STUB}, {"pxi:dev", SVC_STUB}, {"$hioFIO", SVC_STUB}, {"$hostio0", SVC_STUB}, {"$hostio1", SVC_STUB}, {"err:f", SVC_STUB},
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

/* resposta padrão: só o código de resultado */
static void reply(uint32_t *cmd, uint32_t id, int normal, int translate, uint32_t res) {
  cmd[0] = (id << 16) | ((uint32_t)normal << 6) | (uint32_t)translate;
  cmd[1] = res;
}

/* entrega um handle copiado (descritor 0, depois o handle) em cmd[at], cmd[at + 1] */
static void put_handle(N3DS *n, uint32_t *cmd, int at, KObj *o) {
  cmd[at] = 0;
  cmd[at + 1] = kobj_handle(n, o);
  o->refs--; /* a tabela de handles é a dona */
}

static KObj *new_event(N3DS *n, int reset) {
  KObj *e = kobj_new(n, KT_EVENT);
  if (e) e->reset = (uint8_t)reset;
  return e;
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
    n->srv_notif_event = e;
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
    if (r != RES_OK) { reply(cmd, id, 1, 0, r); snprintf(n->last_unsupported_service, sizeof n->last_unsupported_service, "%s", name); return; }
    reply(cmd, id, 1, 2, RES_OK);
    put_handle(n, cmd, 2, ses);
    return;
  }
  case 0x0009: reply(cmd, id, 1, 0, RES_OK); return;                      /* Subscribe */
  case 0x000B: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;          /* ReceiveNotification: nenhuma */
  default:
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
}

/* APT (o gerenciador de aplicativos): o que o aplicativo precisa para sair da partida. IDs de comando e formato das respostas da documentação
 * pública (3dbrew); onde um comando só responde "sucesso", o jogo mostrou na prática que não precisa mais (n->svc_name e o traço contam o que ele pede). */
enum { APPID_SYSAPPLET = 0x100, APPID_HOMEMENU = 0x101, APPID_APPLICATION = 0x300 };
enum { APTCMD_NONE = 0, APTCMD_WAKEUP = 1 };

/* A fonte do sistema (BCFNT, no bloco compartilhado a partir de +0x80) vem do firmware do console e não está nas ROMs. Aqui vai uma fonte válida e mínima
 * (uma folha A4 de 128x128 com células de 16x16, caracteres ASCII 0x20 a 0x7E, todos os glifos em branco): o suficiente para o jogo montar a tabela de
 * glifos sem acessar ponteiros nulos. O texto que depender dela fica em branco (documentado em docs/sistemas/nintendo-3ds.md). */
static void build_min_bcfnt(uint8_t *f) {
  #define W8(o, v) (f[(o)] = (uint8_t)(v))
  #define W16(o, v) do { f[(o)] = (uint8_t)(v); f[(o) + 1] = (uint8_t)((v) >> 8); } while (0)
  #define W32(o, v) do { for (int k_ = 0; k_ < 4; k_++) f[(o) + k_] = (uint8_t)((uint32_t)(v) >> (8 * k_)); } while (0)
  enum { FONT_BASE = 0x18000080, TGLP = 0x34, SHEET = 0x80, SHEET_BYTES = 128 * 128 / 2, CWDH = SHEET + SHEET_BYTES, NCH = 0x7E - 0x20 + 1, CWDH_SIZE = 16 + NCH * 3 + 1, CMAP = CWDH + ((CWDH_SIZE + 3) & ~3), FILE_SIZE = CMAP + 0x18 };
  memcpy(f, "CFNU", 4); W16(4, 0xFEFF); W16(6, 0x14); W32(8, 0x03000000); W32(12, FILE_SIZE); W32(16, 4);
  memcpy(f + 0x14, "FINF", 4); W32(0x18, 0x20);
  W8(0x1C, 1); W8(0x1D, 16); W16(0x1E, 0); W8(0x20, 0); W8(0x21, 8); W8(0x22, 9); W8(0x23, 1);   /* tipo, entrelinha, glifo alternativo, largura padrão, codificação */
  W32(0x24, FONT_BASE + TGLP + 8); W32(0x28, FONT_BASE + CWDH + 8); W32(0x2C, FONT_BASE + CMAP + 8);   /* ponteiros absolutos: a fonte já vem relocada */
  W8(0x30, 16); W8(0x31, 16); W8(0x32, 13); W8(0x33, 0);                                          /* altura, largura, ascendente */
  memcpy(f + TGLP, "TGLP", 4); W32(TGLP + 4, CWDH - TGLP);
  W8(TGLP + 8, 16); W8(TGLP + 9, 16); W8(TGLP + 10, 13); W8(TGLP + 11, 9);                        /* célula, linha de base, largura máxima */
  W32(TGLP + 12, SHEET_BYTES); W16(TGLP + 16, 1); W16(TGLP + 18, 11);                             /* uma folha, formato A4 */
  W16(TGLP + 20, 8); W16(TGLP + 22, 8); W16(TGLP + 24, 128); W16(TGLP + 26, 128); W32(TGLP + 28, FONT_BASE + SHEET);
  memcpy(f + CWDH, "CWDH", 4); W32(CWDH + 4, (CWDH_SIZE + 3) & ~3); W16(CWDH + 8, 0); W16(CWDH + 10, NCH - 1); W32(CWDH + 12, 0);
  for (int i = 0; i < NCH; i++) { W8(CWDH + 16 + 3 * i, 0); W8(CWDH + 17 + 3 * i, 8); W8(CWDH + 18 + 3 * i, 9); }
  memcpy(f + CMAP, "CMAP", 4); W32(CMAP + 4, 0x18); W16(CMAP + 8, 0x20); W16(CMAP + 10, 0x7E); W16(CMAP + 12, 0); W16(CMAP + 14, 0); W32(CMAP + 16, 0); W16(CMAP + 20, 0);
  #undef W8
  #undef W16
  #undef W32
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
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = 0; /* atributos */
    put_handle(n, cmd, 3, m);
    return;
  }
  case 0x0002: { /* Initialize(appid, atributos): devolve o evento de notificação e o de retomada */
    KObj *e1 = new_event(n, RESET_ONESHOT), *e2 = new_event(n, RESET_ONESHOT);
    if (!e1 || !e2) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    n->apt_notif = e1;
    n->apt_resume = e2;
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
  case 0x0044: { /* GetSharedFont: o bloco da fonte do sistema (0x332000 bytes em 0x18000000). A fonte vem do firmware do console e não está nas ROMs: o bloco
                  * é entregue zerado (os jogos que a lerem precisam de outra solução; fica registrado em docs/sistemas/nintendo-3ds.md) */
    KObj *m = kobj_new(n, KT_SHMEM);
    if (!m) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    m->shm_size = 0x332000;
    if (!n->font_host) {
      n->font_host = host_block_new(n, m->shm_size);
      if (n->font_host) { /* cabeçalho do bloco: estado 2 = carregada (os jogos esperam isso), região e tamanho dos dados da fonte (sem dados: ver acima) */
        uint32_t hdr[3] = {2, 1, 0};
        memcpy(n->font_host, hdr, sizeof hdr);
        build_min_bcfnt(n->font_host + 0x80);
        hdr[0] = 0x21C8; memcpy(n->font_host + 8, hdr, 4);
      }
    }
    m->shm_host = n->font_host;
    m->shm_def = 0x18000000;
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
    reply(cmd, id, 4, 4, RES_OK);
    cmd[2] = n->apt_sender;
    cmd[3] = (uint32_t)n->apt_signal;
    cmd[4] = 0;
    cmd[5] = 0x10; cmd[6] = 0; cmd[7] = 0; cmd[8] = 0;
    if (id == 0x000D) n->apt_signal = APTCMD_NONE; /* Receive consome; Glance só olha */
    return;
  }
  default:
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
enum { GSPQ_MAX = 0x34, GXQ_OFFSET = 0x800, GXQ_SLOTS = 15 };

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
}

static void gsp_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  switch (id) {
  case 0x0013: { /* RegisterInterruptRelayQueue(flags, evento): devolve o índice da thread e a memória compartilhada do GSP */
    KObj *ev = kobj_get(n, cmd[3], KT_EVENT);
    n->gsp_event = ev;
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
  case 0x000C: { /* TriggerCmdReqQueue: o jogo enfileirou comandos GX na memória compartilhada; roda todos os pendentes */
    gsp_run_commands(n);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  default:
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
    for (int i = 0; i < 5; i++) { KObj *e = new_event(n, RESET_ONESHOT); n->hid_ev[i] = e; cmd[4 + i] = e ? kobj_handle(n, e) : 0; if (e) e->refs--; }
    return;
  }
  reply(cmd, id, 1, 0, RES_OK);
}

/* dsp::DSP: só o que o jogo precisa para ligar o áudio. Não há DSP de verdade: o componente "carrega" sem ser lido, os eventos são guardados e o pipe 2
 * (o protocolo de áudio) devolve a lista fixa de endereços das estruturas na RAM do DSP (valores medidos no traço do Citra com o Pokémon Sun).
 * Nenhum áudio é produzido; a fase 5 troca isto pela mistura de verdade. */
static const uint16_t DSP_PIPE2_BOOT[16] = {0x000F, 0xBFFF, 0x9E92, 0x8680, 0xA792, 0x9430, 0x8400, 0x8540, 0x9492, 0x8710, 0x8410, 0xA912, 0xAA12, 0xAAD2, 0xAC52, 0xAC5C};

static void dsp_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
  switch (id) {
  case 0x0011: /* LoadComponent(tamanho, máscara de programa, máscara de dados, buffer): [res, carregado, buffer] */
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = 1;
    cmd[3] = 0x00000000 | (cmd[2] ? 0 : 0); /* descritor de buffer de leitura devolvido ao jogo */
    cmd[4] = 0;
    return;
  case 0x0015: { /* RegisterInterruptEvents(interrupção, canal, evento) */
    uint32_t ch = cmd[2];
    KObj *ev = kobj_get(n, cmd[4], KT_EVENT);
    if (ch < 4) n->dsp_pipe_ev[ch] = ev;
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  case 0x0016: { /* GetSemaphoreEventHandle */
    if (!n->dsp_sem) n->dsp_sem = new_event(n, RESET_ONESHOT);
    reply(cmd, id, 1, 2, RES_OK);
    if (n->dsp_sem) put_handle(n, cmd, 2, n->dsp_sem);
    return;
  }
  case 0x000D: /* WriteProcessPipe(canal, tamanho, buffer): o comando de inicialização do canal 2 prepara a resposta */
    if (cmd[1] == 2) {
      memcpy(n->dsp_pipe, DSP_PIPE2_BOOT, sizeof DSP_PIPE2_BOOT);
      n->dsp_pipe_len = sizeof DSP_PIPE2_BOOT; n->dsp_pipe_pos = 0;
      if (n->dsp_pipe_ev[2]) kobj_signal(n, n->dsp_pipe_ev[2]); /* a resposta está pronta: interrupção do pipe */
    }
    reply(cmd, id, 1, 0, RES_OK);
    return;
  case 0x000F: /* GetPipeReadableSize(canal, par) */
    reply(cmd, id, 2, 0, RES_OK);
    cmd[2] = n->dsp_pipe_len - n->dsp_pipe_pos;
    return;
  case 0x000E: case 0x0010: { /* ReadPipe / ReadPipeIfPossible(canal, par, tamanho de 16 bits): os dados vão para o buffer estático (descritor e endereço em cmd[64], cmd[65]) */
    uint32_t want = cmd[3] & 0xFFFF, avail = n->dsp_pipe_len - n->dsp_pipe_pos, take = want < avail ? want : avail;
    if (take && cmd[65]) sys_write(n, cmd[65], n->dsp_pipe + n->dsp_pipe_pos, take);
    n->dsp_pipe_pos += take;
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
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
}

/* frd:u (amigos): o console nunca entrou na conta de amigos. HasLoggedIn e IsOnline dizem "não" e a chave de amigo (GetMyFriendKey) vem zerada;
 * sem isso o jogo lia o lixo do comando anterior como chave e dava erro fatal. */
static void frd_request(Cpu *c, KObj *s, uint32_t *cmd) {
  (void)c; (void)s;
  uint32_t id = cmd[0] >> 16;
  switch (id) {
  case 0x0001: case 0x0002: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;                       /* HasLoggedIn, IsOnline */
  case 0x0005: reply(cmd, id, 5, 0, RES_OK); cmd[2] = cmd[3] = cmd[4] = cmd[5] = 0; return;         /* GetMyFriendKey */
  default: reply(cmd, id, 1, 0, RES_OK); return;
  }
}

/* fs:USER e as sessões de arquivo. Por ora só leitura do RomFS (archive 3) e do próprio NCCH (archive 0x2345678A: o RomFS inteiro e os arquivos do ExeFS);
 * o save e os dados extras entram na fase do frontend. IDs, argumentos e respostas da documentação pública (3dbrew); o erro de arquivo inexistente
 * (0xC8804464) não foi conferido. */
enum { FS_ARCH_NONE = 0, FS_ARCH_ROMFS = 1, FS_ARCH_SELFNCCH = 2 };
enum { ARCHIVE_ROMFS = 3, ARCHIVE_SELFNCCH = 0x2345678A };
enum { RES_FS_NOT_FOUND = 0xC8804464u, RES_FS_INVALID_ARG = 0xE0E046BEu };

static uint32_t le32p(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

/* Os jogos de 6ª geração abrem, pelo archive de NCCH, arquivos de títulos do sistema que moram na NAND do console (lista de palavras proibidas, lista de
 * países...) e não vêm nas ROMs. O Citra entrega substitutos embutidos; aqui vai um RomFS de nível 3 válido e vazio (só a pasta raiz). */
static const uint8_t *empty_romfs(uint32_t *size) {
  static uint8_t img[0x80];
  if (!img[0]) {
    uint32_t h[10] = {0x28, 0x28, 4, 0x2C, 0x18, 0x44, 4, 0x48, 0, 0x48}; /* cabeçalho: tabelas de hash e metadados de pastas e arquivos, e onde começam os dados */
    memcpy(img, h, sizeof h);
    uint32_t root[6] = {0, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0};      /* pasta raiz: sem pai, irmã, filha, arquivo nem nome */
    memcpy(img + 0x2C, root, sizeof root);
    uint32_t none = 0xFFFFFFFF;
    memcpy(img + 0x28, &none, 4); memcpy(img + 0x44, &none, 4);
  }
  *size = 0x48;
  return img;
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

static void fs_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  (void)s;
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
    bool sysfile = cmd[2] == ARCHIVE_SELFNCCH && alen >= 8 && (le32p(apath + 4) >> 16) == 0x0004 && (le32p(apath + 4) & 0xFFFF) != 0;
    if (sysfile) {
      /* título do sistema (categoria 0x0004xxxx com xxxx != 0): arquivo sintético */
      f = kobj_new(n, KT_SESSION);
      if (!f) r = 0xD86007F3;
      else { f->service = SVC_FSFILE; snprintf(f->name, sizeof f->name, "fs:file"); f->f_data = empty_romfs((uint32_t *)&r); f->f_size = r; r = RES_OK; }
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
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
}

static void fsfile_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  switch (id) {
  case 0x0802: { /* Read(deslocamento de 64 bits, tamanho, buffer): devolve quantos bytes leu */
    uint64_t pos = cmd[1] | ((uint64_t)cmd[2] << 32);
    uint32_t want = cmd[3], dst = cmd[5], desc = cmd[4], done = 0;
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
    reply(cmd, id, 2, 2, done == want ? RES_OK : 0xE0E046BEu);
    cmd[2] = done;
    cmd[3] = desc;
    cmd[4] = dst;
    return;
  }
  case 0x0804: reply(cmd, id, 3, 0, RES_OK); cmd[2] = (uint32_t)s->f_size; cmd[3] = (uint32_t)(s->f_size >> 32); return; /* GetSize */
  default: reply(cmd, id, 1, 0, RES_OK); return; /* Close, Flush, SetPriority... */
  }
}

/* cfg:u: os blocos de configuração do console. Os valores são os de um console americano em inglês (as ROMs deste projeto são todas dos EUA); os
 * IDs de comando e de bloco são da documentação pública (3dbrew). O que o jogo pede e não está aqui devolve zeros. */
enum { CFG_BLK_LANGUAGE = 0x000A0002, CFG_LANG_ENGLISH = 1, CFG_REGION_USA = 2 };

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
    if (blk == CFG_BLK_LANGUAGE && size >= 1) buf[0] = CFG_LANG_ENGLISH;
    if (n->trace_services) fprintf(stderr, "[cfg:u] bloco %08X, %u bytes\n", blk, size);
    sys_write(n, dst, buf, size);
    reply(cmd, id, 1, 2, RES_OK);
    cmd[2] = cmd[3];
    cmd[3] = dst;
    return;
  }
  case 0x0002: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 1; return;                  /* GetRegionCanadaUSA: sim */
  case 0x0003: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;                  /* GetSystemModel: 3DS comum */
  case 0x0004: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 1; return;                  /* GetModelNintendo2DS: não é 2DS (1 = não) */
  case 0x0005: reply(cmd, id, 2, 0, RES_OK); cmd[2] = CFG_REGION_USA; return;     /* GetCountryCodeString / região (valor simples) */
  default: reply(cmd, id, 1, 0, RES_OK); return;
  }
}

void service_request(Cpu *c, KObj *session, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  if (n->trace_services) {
    fprintf(stderr, "[%s] cmd %04X (%u normais, %u de tradução)", session->name, id, (cmd[0] >> 6) & 63, cmd[0] & 63);
    for (uint32_t i = 0; i < ((cmd[0] >> 6) & 63) + (cmd[0] & 63) && i < 12; i++) fprintf(stderr, " %08X", cmd[1 + i]);
    fprintf(stderr, "\n");
  }
  if (session->service != SVC_SRV) count_service(n, session->name);
  switch (session->service) {
  case SVC_SRV: srv_request(c, session, cmd); break;
  case SVC_APT: apt_request(c, session, cmd); break;
  case SVC_GSP: gsp_request(c, session, cmd); break;
  case SVC_HID: hid_request(c, session, cmd); break;
  case SVC_DSP: dsp_request(c, session, cmd); break;
  case SVC_FRD: frd_request(c, session, cmd); break;
  case SVC_FS: fs_request(c, session, cmd); break;
  case SVC_CFG: cfg_request(c, session, cmd); break;
  case SVC_FSFILE: fsfile_request(c, session, cmd); break;
  case SVC_LDR: ldr_request(c, session, cmd); break;
  default:
    n->last_unsupported_cmd = id;
    snprintf(n->last_unsupported_service, sizeof n->last_unsupported_service, "%s", session->name);
    reply(cmd, id, 1, 0, RES_OK);
    break;
  }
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

/* O HID de verdade atualiza a memória compartilhada umas 200 vezes por segundo e dispara os eventos de pad e de toque; aqui é uma vez por quadro. A
 * entrada mais recente do pad (8 entradas) avança e as threads que esperam por esses eventos acordam. Sem controles ainda: botões soltos, círculo no centro. */
static void hid_tick(N3DS *n) {
  if (!n->hid_shm) return;
  uint32_t idx = (le32p(n->hid_shm + 0x10) + 1) & 7;
  memcpy(n->hid_shm + 0x10, &idx, 4);
  if (n->hid_ev[0]) kobj_signal(n, n->hid_ev[0]);
  if (n->hid_ev[1]) kobj_signal(n, n->hid_ev[1]);
}

void services_vblank(N3DS *n) {
  hid_tick(n);
  gsp_apply_framebuffers(n);
  if (n->dsp_pipe_ev[2] && n->dsp_pipe_len) kobj_signal(n, n->dsp_pipe_ev[2]); /* "quadro de áudio" pronto (por ora sem som) */
  for (uint32_t i = 0; i < 8; i++) while (n->gsp_pend[i]) { n->gsp_pend[i]--; gsp_signal(n, i); }
  gsp_signal(n, GSPINT_VBLANK0);
  gsp_signal(n, GSPINT_VBLANK1);
}
