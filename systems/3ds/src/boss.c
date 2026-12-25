/* SpotPass (boss:U). Os jogos registram uma tarefa com um endereço, mandam baixar e leem o arquivo recebido ("NsData"), que tem um número.
 * Só um arquivo existe aqui: as regras da batalha livre do Battle Spot, sem as quais a geração 6 não procura adversário. As quatro (individual, dupla, tripla, rotação) já vêm no
 * cartucho, no formato exato do download, e são lidas dele. Para qualquer outro endereço o download termina sem nada. Comandos: o Azahar, só como referência de comportamento. */
#include <stdio.h>
#include <string.h>

#include "boss.h"
#include "svcutil.h"

#define RES_OK 0u
#define ERR_NONE 0xC8A0D02Bu /* não há esse dado */
#define TRACE(n) ((n)->trace_net || (n)->trace_services)
enum { PROP_URL = 7, URL_MAX = 0x200, RULE = 0x25C, RULES = 4, FILE_MAX = RULE * RULES, FIRST_RULE = 24, FREE_ID = 30000 };
enum { TASK_FAILED = 0, TASK_DONE = 6 };

struct Boss { char url[URL_MAX + 1]; bool done; uint32_t size, id; uint8_t file[FILE_MAX]; };
void boss_free(N3DS *n) { free(n->boss); n->boss = NULL; }

/* CRC-16/CCITT a partir de FFFF: a conferência que fecha cada regra. */
static uint16_t crc16(const uint8_t *p, size_t n) {
  uint16_t c = 0xFFFF;
  while (n--) { c ^= (uint16_t)(*p++ << 8); for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? c << 1 ^ 0x1021 : c << 1); }
  return c;
}
static uint32_t rd4(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* As regras 24 a 27 do arquivo de regras do cartucho (um GARC de blocos de 0x25C bytes). */
static bool free_rules(N3DS *n, uint8_t out[FILE_MAX]) {
  static const char *const path[] = {"/a/1/8/9", "/a/1/7/0"}; /* X e Y; Omega Ruby e Alpha Sapphire */
  for (int k = 0; k < 2; k++) {
    RomfsEntry e;
    if (!romfs_lookup(n, path[k], &e) || e.is_dir || e.size < 0x200 || e.size > 1 << 20) continue;
    uint32_t size = (uint32_t)e.size, data;
    uint8_t *f = malloc(size);
    int got = 0;
    if (f && romfs_read(n, &e, 0, f, size) && !memcmp(f, "CRAG", 4) && (data = rd4(f + 0x10)) < size) {
      for (uint32_t i = 0; i < RULES; i++) {
        uint32_t at = data + (FIRST_RULE + i) * RULE; /* cada bloco já é múltiplo de quatro: não há folga entre eles */
        if (at + RULE > size) break;
        const uint8_t *r = f + at;
        if (r[1] != 1 || r[2] != i || crc16(r, RULE - 2) != (r[RULE - 2] | r[RULE - 1] << 8)) break;
        memcpy(out + i * RULE, r, RULE);
        got++;
      }
    }
    free(f);
    if (got == RULES) return true;
  }
  return false;
}

static void download(N3DS *n, struct Boss *b) {
  const char *name = strrchr(b->url, '/');
  b->done = false; b->size = 0;
  if (name && !strcmp(name, "/battle_match_free_regulation") && free_rules(n, b->file)) { b->done = true; b->size = FILE_MAX; b->id = FREE_ID; }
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
  if (!b || (cmd[0] & 63) != 2) { reply(cmd, id, 1, 0, RES_OK); return; }
  switch (id) {
  case 0x14: { /* SendProperty(qual, tamanho) */
    uint32_t k = cmd[2] < URL_MAX ? cmd[2] : URL_MAX;
    if (cmd[1] == PROP_URL) { memset(b->url, 0, sizeof b->url); if (!sys_read(n, va, b->url, k)) b->url[0] = 0; }
    answer(cmd, id, 1, RES_OK, desc, va);
    return;
  }
  case 0x1C: case 0x1D: case 0x33: download(n, b); answer(cmd, id, 1, RES_OK, desc, va); return; /* StartTask, StartTaskImmediate, StartBgImmediate */
  case 0x20: answer(cmd, id, 4, RES_OK, desc, va); cmd[2] = b->done ? TASK_DONE : TASK_FAILED; cmd[3] = 0; cmd[4] = 0; return; /* GetTaskState */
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
