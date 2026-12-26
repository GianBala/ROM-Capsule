/* http:C. Os jogos só o usam, nas partes que existem aqui, para duas coisas: o validador (antes de mandar um Pokémon pela internet, enviam-no a um endereço que devolve um parecer assinado) e
 * os vídeos de batalha, que vão e vêm pelo endereço dado pelo servidor (video.c).
 * Aqui quem responde é este arquivo; um endereço que ele não conhece recebe 404. Comandos: libctru (httpc.c) e o Azahar, só como referência de comportamento. */
#include <stdio.h>
#include <string.h>

#include "digest.h"
#include "http.h"
#include "svcutil.h"
#include "valkey.h"
#include "video.h"

#define RES_OK 0u
#define RES_MORE 0xD840A02Bu /* ainda há resposta para ler */
#define ERR_HANDLE 0xD8E007F7u
#define TRACE(n) ((n)->trace_net || (n)->trace_services)
/* A demora da rede. O GTS pede a validação e só segue se, no quadro seguinte, ela ainda estiver em curso; com a resposta na hora, ele pediria de novo para sempre. */
#define DELAY (ARM11_HZ / 8)
enum { CTXS = 8, URL_MAX = 512, BODY_MAX = 1 << 17, ANSWER_MAX = 4096, ST_IDLE = 1, ST_BUSY = 5, ST_READY = 7 };

typedef struct { bool used, asked, stream, begun; /* stream: o corpo vem depois do início do pedido, em partes */ char url[URL_MAX]; uint8_t *body; uint32_t len, status, size, read; uint64_t ready; uint8_t answer[ANSWER_MAX], *file; } Ctx; /* file: a resposta que não cabe em answer */
struct Http { Ctx c[CTXS]; };

static void drop(Ctx *c) { free(c->body); free(c->file); memset(c, 0, sizeof *c); }
void http_free(N3DS *n) { if (!n->http) return; for (int i = 0; i < CTXS; i++) drop(&n->http->c[i]); free(n->http); n->http = NULL; }

/* O parecer, igual nas gerações 6 e 7. Pedido: a ficha do serviço (texto e um zero), a versão da chave que o save guarda, o tipo e a quantidade (de trás para a frente), e os Pokémon: 232 bytes
 * cada, ou o registro do GTS (392 bytes na 6 e 400 na 7); o tipo muda com o lugar de onde o jogo pede, então quem diz qual é o caso é o tamanho. Resposta: 0, a quantidade, um resultado por Pokémon (0 = bom) e a assinatura de tudo o que veio; ou 2, para o jogo buscar a chave pública e repetir. */
enum { KEY_VERSION = 0x5243 };
static void validate(Ctx *c, uint32_t record) {
  const uint8_t *z = c->len ? memchr(c->body, 0, c->len) : NULL;
  uint32_t at = z ? (uint32_t)(z - c->body) + 1 : 0, count, size;
  if (!z || c->len - at < 6) { c->status = 400; return; }
  const uint8_t *h = c->body + at;
  count = (uint32_t)(h[4] << 8 | h[5]);
  size = count && c->len - at - 6 == count * record ? record : 232;
  if (count > 12 || c->len - at - 6 != count * size) { c->status = 400; return; }
  if ((h[0] | h[1] << 8) != KEY_VERSION) { c->answer[0] = 2; c->size = 3; return; }
  uint8_t sum[32];
  c->answer[2] = (uint8_t)count;
  sha256(h + 6, count * size, sum);
  rsa_sign(valkey_n, valkey_d, sum, c->answer + 3 + count * 4);
  c->size = 3 + count * 4 + 256;
}
static void public_key(Ctx *c) { c->answer[0] = KEY_VERSION & 0xFF; c->answer[1] = KEY_VERSION >> 8; memcpy(c->answer + 2, valkey_public, 392); c->size = 394; }

/* O nome da página, sem o que vem depois de "?": o Omega Ruby e o Alpha Sapphire acrescentam "?c=1" aos mesmos endereços do X e do Y. */
static bool page(const char *p, const char *name) { size_t k = strlen(name); return p && !strncmp(p, name, k) && (!p[k] || p[k] == '?'); }

static const uint8_t *find(const uint8_t *p, const uint8_t *end, const void *what, size_t k) { for (; p && (size_t)(end - p) >= k; p++) if (!memcmp(p, what, k)) return p; return NULL; }
/* Um vídeo de batalha: quem manda alguma coisa está publicando; quem não manda, baixando. O jogo manda um formulário (multipart/form-data): a primeira linha é o que separa as partes, e em
 * cada uma o conteúdo vem depois de uma linha vazia. A parte certa é a do tamanho anunciado na ficha. */
static bool publish(N3DS *n, const Ctx *c, uint64_t id) {
  const uint8_t *end = c->body + c->len, *line = find(c->body, end, "\r\n", 2), *p = line;
  size_t k = line ? (size_t)(line - c->body) : 0;
  if (k < 3 || k > 200 || memcmp(c->body, "--", 2)) return video_put(n, id, c->body, c->len);
  while (p) {
    const uint8_t *from = find(p, end, "\r\n\r\n", 4), *to = from ? from + 4 : NULL;
    while (to && (to = find(to, end, "\r\n", 2)) && ((size_t)(end - to) < k + 2 || memcmp(to + 2, c->body, k))) to++;
    if (to && video_put(n, id, from + 4, (uint32_t)(to - from - 4))) return true;
    p = to;
  }
  return false;
}
static void video(N3DS *n, Ctx *c, const char *number) {
  uint64_t id = strtoull(number, NULL, 10);
  if (c->len) { if (!publish(n, c, id)) c->status = 403; }
  else if (!(c->file = video_get(n, id, &c->size))) c->status = 404;
}

static void respond(N3DS *n, Ctx *c) {
  if (c->asked) return;
  c->asked = true;
  c->ready = n->now + DELAY;
  c->status = 200;
  const char *p = strstr(c->url, "/validator");
  if (page(p, "/validator/v1/validate")) validate(c, 392);
  else if (page(p, "/validator2/v1/validate")) validate(c, 400);
  else if (page(p, "/validator/v1/public_key") || page(p, "/validator2/v1/public_key")) public_key(c);
  else if (!strncmp(c->url, "http://" NEX_AUTH_HOST VIDEO_PAGE, sizeof "http://" NEX_AUTH_HOST VIDEO_PAGE - 1)) video(n, c, c->url + sizeof "http://" NEX_AUTH_HOST VIDEO_PAGE - 1);
  else c->status = 404;
  if (TRACE(n)) {
    fprintf(stderr, "[http] %u %s (%u bytes):", (unsigned)n->frames, c->url, c->len);
    for (uint32_t i = 0; i < c->len && i < 1200; i++) fprintf(stderr, " %02X", c->body[i]);
    fputc('\n', stderr);
  }
}

/* Segura quem lê a resposta até ela "chegar": a resposta do comando já está escrita, e o relógio do kernel acorda a thread. */
static void hold(N3DS *n, const Ctx *c) {
  if (c->ready <= n->now || !n->running) return;
  kernel_sleep(n, n->running);
  n->running->wake_at = c->ready;
}

void http_request(Cpu *cpu, KObj *s, uint32_t *cmd) {
  N3DS *n = cpu->sys;
  (void)s;
  if (!n->http) n->http = calloc(1, sizeof *n->http);
  uint32_t id = cmd[0] >> 16, h = cmd[1];
  if (n->trace_net) fprintf(stderr, "[http] %u pede %02X: %X %X %X %X %X %X %X\n", (unsigned)n->frames, id, cmd[1], cmd[2], cmd[3], cmd[4], cmd[5], cmd[6], cmd[7]);
  if (!n->http) { reply(cmd, id, 1, 0, 0xD86007F3u); return; }
  if (id == 0x01 || id == 0x39) { reply(cmd, id, 1, 0, RES_OK); return; } /* Initialize, Finalize */
  if (id == 0x02) { /* CreateContext(tamanho do endereço, método) */
    for (int i = 0; i < CTXS; i++) {
      Ctx *c = &n->http->c[i];
      if (c->used) continue;
      uint32_t k = cmd[1] < URL_MAX ? cmd[1] : URL_MAX - 1;
      drop(c);
      if (!sys_read(n, cmd[4], c->url, k)) break;
      c->url[k] = 0; c->used = true;
      reply(cmd, id, 2, 2, RES_OK); cmd[2] = (uint32_t)i + 1;
      return;
    }
    reply(cmd, id, 1, 0, ERR_HANDLE);
    return;
  }
  Ctx *c = h >= 1 && h <= CTXS && n->http->c[h - 1].used ? &n->http->c[h - 1] : NULL;
  if (!c) { reply(cmd, id, 1, 0, ERR_HANDLE); return; }
  switch (id) {
  case 0x03: drop(c); reply(cmd, id, 1, 0, RES_OK); return;  /* CloseContext */
  case 0x05: reply(cmd, id, 2, 0, RES_OK); cmd[2] = !c->asked ? (c->begun ? ST_BUSY : ST_IDLE) : c->ready > n->now ? ST_BUSY : ST_READY; return; /* GetRequestState */
  case 0x06: reply(cmd, id, 3, 0, RES_OK); cmd[2] = c->read; cmd[3] = c->size; return;     /* GetDownloadSizeState */
  case 0x09: case 0x0A: /* BeginRequest espera a resposta; BeginRequestAsync volta na hora */
    c->begun = true;
    if (!c->stream) respond(n, c);
    reply(cmd, id, 1, 0, RES_OK);
    if (id == 0x09 && !c->stream) hold(n, c);
    return;
  case 0x15: case 0x38: c->stream = true; reply(cmd, id, 1, 0, RES_OK); return; /* SetPostDataType e SetPostDataTypeSize */
  case 0x1D: respond(n, c); reply(cmd, id, 1, 0, RES_OK); return; /* NotifyFinishSendPostData */
  case 0x0B: case 0x0C: { /* ReceiveData(tamanho), com o prazo entre os dois na 0x0C */
    int at = id == 0x0B ? 3 : 5;
    uint32_t desc = cmd[at], va = cmd[at + 1], left = c->size - c->read, k = cmd[2] < left ? cmd[2] : left;
    respond(n, c);
    if (k) sys_write(n, va, (c->file ? c->file : c->answer) + c->read, k);
    c->read += k;
    reply(cmd, id, 1, 2, c->read < c->size ? RES_MORE : RES_OK); cmd[2] = desc; cmd[3] = va;
    hold(n, c);
    return;
  }
  case 0x14: case 0x1A: case 0x1B: { /* AddPostDataRaw(tamanho), de uma vez; SendPostDataRaw(tamanho), uma parte, com o prazo entre os dois na 0x1B */
    uint32_t k = cmd[2], at = id == 0x14 ? 0 : c->len, desc = cmd[id == 0x1B ? 5 : 3], va = cmd[id == 0x1B ? 6 : 4];
    if (k > BODY_MAX - at || c->asked) { reply(cmd, id, 1, 0, ERR_HANDLE); return; }
    uint8_t *b = realloc(c->body, at + k + 1);
    if (!b) { reply(cmd, id, 1, 0, 0xD86007F3u); return; }
    c->body = b; c->len = at + (sys_read(n, va, b + at, k) ? k : 0);
    reply(cmd, id, 1, 2, RES_OK); cmd[2] = desc; cmd[3] = va;
    return;
  }
  case 0x22: case 0x23: reply(cmd, id, 2, 0, RES_OK); cmd[2] = c->status; hold(n, c); return; /* GetResponseStatusCode */
  case 0x1E: case 0x1F: reply(cmd, id, 2, 4, 0xD8A0A028u); cmd[2] = 0; return;    /* GetResponseHeader: não há */
  default: reply(cmd, id, 1, 0, RES_OK); return; /* certificados, cabeçalhos do pedido, proxy */
  }
}
