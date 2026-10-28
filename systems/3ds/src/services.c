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
  {"dlp:FKCL", SVC_STUB}, {"dlp:SRVR", SVC_STUB}, {"frd:u", SVC_STUB}, {"http:C", SVC_STUB}, {"ir:USER", SVC_STUB}, {"ir:u", SVC_STUB}, {"mic:u", SVC_STUB},
  {"ndm:u", SVC_STUB}, {"news:u", SVC_STUB}, {"nfc:u", SVC_STUB}, {"nim:aoc", SVC_STUB}, {"nwm::UDS", SVC_STUB}, {"qtm:u", SVC_STUB}, {"soc:U", SVC_STUB},
  {"ssl:C", SVC_STUB}, {"y2r:u", SVC_STUB}, {"pxi:dev", SVC_STUB}, {"$hioFIO", SVC_STUB}, {"$hostio0", SVC_STUB}, {"$hostio1", SVC_STUB}, {"err:f", SVC_STUB},
  {"csnd:SND", SVC_STUB}, {"gpio:CDC", SVC_STUB}, {"i2c:HID", SVC_STUB}, {"mcu::HWC", SVC_STUB}, {"ns:s", SVC_STUB}, {"pm:app", SVC_STUB}, {"ps:ps", SVC_STUB},
  {NULL, 0},
};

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
  case 0x0002: { /* Initialize: devolve o evento de notificação e o de retomada */
    KObj *e1 = new_event(n, RESET_ONESHOT), *e2 = new_event(n, RESET_ONESHOT);
    if (!e1 || !e2) { reply(cmd, id, 1, 0, 0xD86007F3); return; }
    reply(cmd, id, 1, 3, RES_OK);
    cmd[2] = 0x04000000; /* dois handles copiados */
    cmd[3] = kobj_handle(n, e1); e1->refs--;
    cmd[4] = kobj_handle(n, e2); e2->refs--;
    return;
  }
  case 0x000A: reply(cmd, id, 2, 0, RES_OK); cmd[2] = 0; return;           /* InquireNotification: nada pendente */
  default:
    reply(cmd, id, 1, 0, RES_OK);
    return;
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
    m->shm_host = calloc(1, PAGE_SIZE);
    m->shm_size = PAGE_SIZE;
    n->gsp_shm = m->shm_host;
    reply(cmd, id, 2, 2, RES_OK);
    cmd[2] = 0; /* índice da thread */
    put_handle(n, cmd, 3, m);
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
    m->shm_host = calloc(1, PAGE_SIZE);
    m->shm_size = PAGE_SIZE;
    reply(cmd, id, 1, 7, RES_OK);
    cmd[2] = 0x14000000; /* seis handles copiados */
    cmd[3] = kobj_handle(n, m); m->refs--;
    for (int i = 0; i < 5; i++) { KObj *e = new_event(n, RESET_ONESHOT); cmd[4 + i] = e ? kobj_handle(n, e) : 0; if (e) e->refs--; }
    return;
  }
  reply(cmd, id, 1, 0, RES_OK);
}

void service_request(Cpu *c, KObj *session, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16;
  if (n->trace_services) fprintf(stderr, "[%s] cmd %04X (%u normais, %u de tradução)\n", session->name, id, (cmd[0] >> 6) & 63, cmd[0] & 63);
  if (session->service != SVC_SRV) count_service(n, session->name);
  switch (session->service) {
  case SVC_SRV: srv_request(c, session, cmd); break;
  case SVC_APT: apt_request(c, session, cmd); break;
  case SVC_GSP: gsp_request(c, session, cmd); break;
  case SVC_HID: hid_request(c, session, cmd); break;
  default:
    n->last_unsupported_cmd = id;
    snprintf(n->last_unsupported_service, sizeof n->last_unsupported_service, "%s", session->name);
    reply(cmd, id, 1, 0, RES_OK);
    break;
  }
}

void services_vblank(N3DS *n) {
  if (n->gsp_event) kobj_signal(n, n->gsp_event);
}
