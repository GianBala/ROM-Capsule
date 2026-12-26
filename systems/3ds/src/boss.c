/* SpotPass (boss:U). Os jogos registram uma tarefa com um endereço, mandam baixar e leem o arquivo recebido ("NsData"), que tem um número. Comandos: o Azahar, só como referência de
 * comportamento.
 * Só um arquivo existe aqui: as regras da batalha livre do Battle Spot, sem as quais os jogos não procuram adversário. Elas são lidas do cartucho; para qualquer outro endereço o download
 * termina sem nada. A lista de presentes do Mystery Gift também é respondida, mas vazia: o texto vai para um arquivo que o jogo criou e entregou.
 * Na geração 6 são quatro (individual, dupla, tripla, rotação), já no formato exato do download, com a categoria e os tempos certos. O jogo guarda a regra
 * no save: com uma já guardada, seguiu com ela mesmo depois de baixar outra.
 * Na 7 o download é um pacote de seis: individual, dupla e Battle Royal com os Pokémon especiais permitidos e as mesmas três com eles proibidos. O cartucho não traz nenhuma da batalha
 * livre: servem as da Battle Tree (individual e dupla) e a do Battle Royal Dome, que têm os mesmos limites de equipe, com a categoria trocada (sem isso o vídeo da batalha sai como "Battle
 * Tree") e com os tempos da batalha entre amigos, porque os delas vêm zerados ("sem limite": a contagem fica em 00:00 e ninguém perde a vez). As permitidas são as mesmas sem a lista de
 * proibidos. */
#include <stdio.h>
#include <string.h>

#include "boss.h"
#include "svcutil.h"
#include "uds.h"

#define RES_OK 0u
#define ERR_NONE 0xC8A0D02Bu /* não há esse dado */
#define TRACE(n) ((n)->trace_net || (n)->trace_services)
enum { PROP_URL = 7, PROP_FILE = 0xC, PROP_STATE = 0x1D, URL_MAX = 0x200, PACK = 0x40, FILE_MAX = PACK + 0x4A8 * 6, FREE_ID = 30000 };
enum { TASK_FAILED = 0, TASK_DONE = 6, HTTP_FAILED = 1 };

struct Boss { char url[URL_MAX + 1]; bool done; KObj *list; uint32_t size, id; uint8_t file[FILE_MAX]; };
void boss_free(N3DS *n) { if (n->boss) kobj_keep(&n->boss->list, NULL); free(n->boss); n->boss = NULL; }

/* As conferências que fecham cada regra: CRC-16/CCITT na geração 6 e, na 7, a refletida de 0xA001, invertida no fim. */
static uint16_t crc6(const uint8_t *p, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) { c ^= (uint16_t)(*p++ << 8); for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1); }
  return c;
}
static uint16_t crc7(const uint8_t *p, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (uint16_t)(c & 1 ? c >> 1 ^ 0xA001 : c >> 1); }
  return (uint16_t)~c;
}
static uint32_t rd4(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

static void wr4(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> 8 * i); }

/* Onde estão: um GARC de blocos iguais (todos múltiplos de quatro, sem folga entre eles). which: quais; kind: o byte que diz de que são as regras e o valor
 * dele em cada uma; style: o do estilo (0 individual, 1 dupla; na geração 6, 2 tripla e 3 rotação; na 7, 2 Battle Royal e 3 Multi). A batalha livre
 * do Battle Spot é a 3 na geração 6 e a 1 na 7. limits: onde ficam os minutos da partida e os segundos para escolher o golpe e para montar o time; 0 = já estão certos. */
typedef struct { const char *path, *file; uint16_t size, sum, limits; uint8_t count, which[4], kind_at, kind[4], style_at, style[4]; uint16_t (*crc)(const uint8_t *, size_t); } Rules;
static const Rules rules[] = {
  {"/a/1/8/9", "/battle_match_free_regulation", 0x25C, 0x25A, 0, 4, {15, 16, 17, 18}, 1, {3, 3, 3, 3}, 2, {0, 1, 2, 3}, crc6}, /* X e Y */
  {"/a/1/7/0", "/battle_match_free_regulation", 0x25C, 0x25A, 0, 4, {15, 16, 17, 18}, 1, {3, 3, 3, 3}, 2, {0, 1, 2, 3}, crc6}, /* Omega Ruby e Alpha Sapphire */
  {"/a/1/3/7", "/free_regulation", 0x4A8, 0x4A4, 0x207, 3, {15, 16, 19}, 4, {6, 6, 8}, 5, {0, 1, 2}, crc7},                    /* Sun e Moon */
  {"/a/1/4/1", "/free_regulation", 0x4A8, 0x4A4, 0x207, 3, {15, 16, 19}, 4, {6, 6, 8}, 5, {0, 1, 2}, crc7},                    /* Ultra Sun e Ultra Moon */
};
static uint32_t cart_rules(N3DS *n, const Rules *q, uint8_t *out) { /* lê e confere as do cartucho; devolve quantas */
  RomfsEntry e;
  if (!romfs_lookup(n, q->path, &e) || e.is_dir || e.size < 0x200 || e.size > 1 << 20) return 0;
  uint32_t size = (uint32_t)e.size, data, got = 0;
  uint8_t *f = malloc(size);
  if (f && romfs_read(n, &e, 0, f, size) && !memcmp(f, "CRAG", 4) && (data = rd4(f + 0x10)) < size) {
    for (; got < q->count; got++) {
      uint32_t at = data + (uint32_t)q->which[got] * q->size;
      if (at + q->size > size) break;
      const uint8_t *r = f + at;
      if (r[q->kind_at] != q->kind[got] || r[q->style_at] != q->style[got] || q->crc(r, q->sum) != (r[q->sum] | r[q->sum + 1] << 8)) break;
      uint8_t *o = memcpy(out + got * q->size, r, q->size);
      for (uint32_t i = 0; q->limits && i < 6; i += i ? 4 : 1) o[q->limits + i] = f[data + q->limits + i]; /* o 0, o 1 e o 5 */
      uint16_t c = q->crc(o, q->sum);
      o[q->sum] = (uint8_t)c; o[q->sum + 1] = (uint8_t)(c >> 8);
    }
  }
  free(f);
  return got;
}

/* O pacote da geração 7: versão 1, quantos arquivos, oito bytes sem uso e, para cada um, posição e tamanho. */
static uint32_t pack(const Rules *q, uint8_t out[FILE_MAX]) {
  enum { FREE = 1, BANNED = 0x7C, BANNED_LEN = 101 }; /* a categoria da batalha livre; a lista de proibidos, um bit por espécie */
  uint32_t half = (uint32_t)q->count * q->size;
  memcpy(out + PACK + half, out + PACK, half);
  memset(out, 0, PACK);
  wr4(out, 1); wr4(out + 4, 2u * q->count);
  for (uint32_t i = 0; i < 2u * q->count; i++) {
    uint8_t *r = out + PACK + i * q->size;
    r[q->kind_at] = FREE;
    if (i < q->count) memset(r + BANNED, 0, BANNED_LEN);
    uint16_t c = q->crc(r, q->sum);
    r[q->sum] = (uint8_t)c; r[q->sum + 1] = (uint8_t)(c >> 8);
    wr4(out + 0x10 + 8 * i, PACK + i * q->size); wr4(out + 0x14 + 8 * i, q->size);
  }
  return PACK + 2 * half;
}

static uint32_t free_rules(N3DS *n, const char *file, uint8_t out[FILE_MAX]) { /* devolve o tamanho; 0 = não há */
  for (size_t k = 0; k < sizeof rules / sizeof *rules; k++) {
    const Rules *q = &rules[k];
    bool packed = q->crc == crc7;
    if (strcmp(file, q->file) || cart_rules(n, q, out + (packed ? PACK : 0)) != q->count) continue;
    return packed ? pack(q, out) : (uint32_t)q->count * q->size;
  }
  return 0;
}

/* A lista de arquivos é texto: o SHA-1 do que vem depois; o tamanho de tudo, em dez algarismos; e uma linha por arquivo, aqui nenhuma. O que sobra do arquivo, que o jogo criou maior, ele
 * não lê. */
static bool empty_list(N3DS *n, KObj *f) {
  static const char rest[] = "0000000054\r\n";
  uint8_t h[20];
  char t[64];
  uint32_t wrote = 0;
  if (!f) return false;
  n3ds_sha1(rest, sizeof rest - 1, h);
  for (int i = 0; i < 20; i++) snprintf(t + 2 * i, 3, "%02x", h[i]);
  uint32_t size = 40 + (uint32_t)snprintf(t + 40, sizeof t - 40, "\r\n%s", rest);
  return !fsstore_write(n, f->hnode, 0, (const uint8_t *)t, size, &wrote) && wrote == size;
}

static void download(N3DS *n, struct Boss *b) {
  const char *name = strrchr(b->url, '/');
  b->size = name ? free_rules(n, name, b->file) : 0;
  if (b->size) b->id = FREE_ID;
  b->done = b->size || (strstr(b->url, "/filelist/") && empty_list(n, b->list));
  kobj_keep(&b->list, NULL);
  if (TRACE(n)) fprintf(stderr, "[boss] %u %s: %u bytes\n", (unsigned)n->frames, b->url, b->size);
}

/* A resposta que devolve também o espaço de memória que veio no pedido. */
static void answer(uint32_t *cmd, uint32_t id, uint32_t words, uint32_t res, uint32_t desc, uint32_t va) {
  reply(cmd, id, words, 2, res);
  cmd[words + 1] = desc; cmd[words + 2] = va;
}

void boss_request(Cpu *cpu, KObj *s, uint32_t *cmd) {
  N3DS *n = cpu->sys;
  (void)s;
  uint32_t id = cmd[0] >> 16, words = (cmd[0] >> 6) & 63, desc = cmd[words + 1], va = cmd[words + 2];
  if (!n->boss) n->boss = calloc(1, sizeof *n->boss);
  struct Boss *b = n->boss;
  if (TRACE(n)) fprintf(stderr, "[boss] %u %04X %08X %08X %08X\n", (unsigned)n->frames, id, cmd[1], cmd[2], cmd[3]);
  if (b && id == 0x26) { if (cmd[1] == b->id) b->size = 0; reply(cmd, id, 1, 0, RES_OK); return; } /* DeleteNsData: o único daqui que não traz um espaço de memória */
  if (b && id == 0x2E) { uint32_t why = cmd[1] & 0xFF; reply(cmd, id, 2, 0, RES_OK); cmd[2] = why; return; } /* GetErrorCode(resultado): o número que aparece para o jogador */
  if (!b || (cmd[0] & 63) != 2) { reply(cmd, id, 1, 0, RES_OK); return; }
  switch (id) {
  case 0x14: { /* SendProperty(qual, tamanho) */
    uint32_t k = cmd[2] < URL_MAX ? cmd[2] : URL_MAX;
    if (cmd[1] == PROP_URL) { memset(b->url, 0, sizeof b->url); if (!sys_read(n, va, b->url, k)) b->url[0] = 0; }
    answer(cmd, id, 1, RES_OK, desc, va);
    return;
  }
  case 0x15: { /* SendPropertyHandle(qual, descritor, arquivo) */
    KObj *f = cmd[1] == PROP_FILE ? kobj_get(n, va, KT_SESSION) : NULL;
    if (f && f->service == SVC_FSFILE && f->host && f->hwrite) kobj_keep(&b->list, f);
    reply(cmd, id, 1, 0, RES_OK);
    return;
  }
  case 0x16: { /* ReceiveProperty(qual, tamanho): da tarefa que terminou só importa o estado; o resto (erros, tentativas, horários) fica zerado */
    uint8_t v[0x40] = {(cmd[1] & 0xFFFF) == PROP_STATE && b->done ? TASK_DONE : 0};
    for (uint32_t at = 0; at < cmd[2] && at < URL_MAX; at += sizeof v) {
      sys_write(n, va + at, v, cmd[2] - at < sizeof v ? cmd[2] - at : (uint32_t)sizeof v);
      v[0] = 0;
    }
    uint32_t size = cmd[2];
    answer(cmd, id, 2, RES_OK, desc, va); cmd[2] = size;
    return;
  }
  case 0x1C: case 0x1D: case 0x33: download(n, b); answer(cmd, id, 1, RES_OK, desc, va); return; /* StartTask, StartTaskImmediate, StartBgImmediate */
  case 0x20: answer(cmd, id, 4, RES_OK, desc, va); cmd[2] = b->done ? TASK_DONE : TASK_FAILED; cmd[3] = 0; cmd[4] = 0; return; /* GetTaskState */
  case 0x21: answer(cmd, id, 4, RES_OK, desc, va); cmd[2] = b->done ? 0 : HTTP_FAILED; cmd[3] = 0; cmd[4] = 0; return; /* GetTaskResult */
  case 0x22: answer(cmd, id, 4, RES_OK, desc, va); cmd[2] = b->done ? 0 : HTTP_FAILED; cmd[3] = 0; cmd[4] = 0; return; /* GetTaskCommErrorCode */
  case 0x23: case 0x24: answer(cmd, id, 2, RES_OK, desc, va); cmd[2] = 0; return; /* GetTaskStatus, GetTaskError */
  case 0x10: case 0x11: case 0x12: case 0x13: { /* GetNsDataIdList(filtro, cabem, início, primeiro número) */
    uint32_t k = b->size && cmd[2] ? 1 : 0;
    if (k) sys_write(n, va, &b->id, 4);
    answer(cmd, id, 3, RES_OK, desc, va); cmd[2] = k; cmd[3] = 0;
    return;
  }
  case 0x27: { /* GetNsDataHeaderInfo(número, qual, tamanho) */
    uint32_t all[8] = {(uint32_t)n->ncch.title_id, (uint32_t)(n->ncch.title_id >> 32), 0, 0x10001, b->size, b->id, 1, 0};
    static const struct { uint8_t at, len; } part[7] = {{0, 8}, {2, 4}, {3, 4}, {4, 4}, {5, 4}, {6, 4}, {0, 32}};
    uint32_t which = cmd[2] & 0xFF;
    bool ok = b->size && cmd[1] == b->id && which < 7 && cmd[3] >= part[which].len;
    if (ok) sys_write(n, va, all + part[which].at, part[which].len);
    answer(cmd, id, 1, ok ? RES_OK : ERR_NONE, desc, va);
    return;
  }
  case 0x28: { /* ReadNsData(número, posição de 64 bits, tamanho) */
    bool ok = b->size && cmd[1] == b->id && !cmd[3] && cmd[2] <= b->size;
    uint32_t k = ok ? b->size - cmd[2] : 0;
    if (k > cmd[4]) k = cmd[4];
    if (k) sys_write(n, va, b->file + cmd[2], k);
    answer(cmd, id, 3, ok ? RES_OK : ERR_NONE, desc, va); cmd[2] = k; cmd[3] = 0;
    return;
  }
  default: reply(cmd, id, 1, 0, RES_OK); return;
  }
}
