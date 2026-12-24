/* ldr:ro: o carregador de módulos CRO (bibliotecas dinâmicas dos jogos). O formato do CRO0 e os comandos vêm da documentação pública (3dbrew) e das
 * medições no Citra (traço de serviços; tamanhos e endereços dos módulos que cada jogo carrega). O módulo estático (CRS) é o próprio executável do jogo:
 * as tabelas de importação dele apontam para o código do jogo, e carregar um CRO é preencher essas tabelas com os endereços exportados.
 *
 * Passos de LoadCRO: copiar o arquivo para o endereço do módulo, "rebasear" (todo deslocamento das tabelas vira endereço absoluto), copiar o segmento de
 * dados para o buffer que o jogo reservou, e ligar (resolver os símbolos nos dois sentidos e aplicar as relocações internas). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "n3ds.h"

#define RO_OK 0u /* macros e não enum, porque os códigos passam do intervalo de int */
#define RO_E_MAGIC 0xD9012C11u
#define RO_E_SIZE 0xD9012C12u
#define RO_E_NOMEM 0xD8601BFEu
#define RO_E_NOT_LOADED 0xD8A12C1Fu
#define RO_E_INIT 0xD9012C14u

/* campos do cabeçalho (deslocamentos a partir do início do arquivo) */
enum {
  H_MAGIC = 0x80, H_NAME = 0x84, H_NEXT = 0x88, H_PREV = 0x8C, H_FILESIZE = 0x90, H_FIXED = 0x98, H_UNRES = 0xAC,
  H_DATA_OFF = 0xB8, H_DATA_SIZE = 0xBC, H_MODNAME = 0xC0,
  H_SEG = 0xC8, H_SEG_N = 0xCC, H_EXPN = 0xD0, H_EXPN_N = 0xD4, H_EXPI = 0xD8, H_EXPI_N = 0xDC,
  H_IMPMOD = 0xF0, H_IMPMOD_N = 0xF4, H_EXTREL = 0xF8, H_IMPN = 0x100, H_IMPN_N = 0x104, H_IMPI = 0x108, H_IMPI_N = 0x10C, H_IMPA = 0x110, H_IMPA_N = 0x114,
  H_STATA = 0x120, H_STATA_N = 0x124, H_INTREL = 0x128, H_INTREL_N = 0x12C, H_SIZE = 0x138
};
/* campos de deslocamento que viram endereço absoluto no "rebase" */
static const uint16_t REBASE_FIELDS[] = {0x84, 0xB0, 0xB8, 0xC0, 0xC8, 0xD0, 0xD8, 0xE0, 0xE8, 0xF0, 0xF8, 0x100, 0x108, 0x110, 0x118, 0x120, 0x128, 0x130};
enum { SEG_DATA = 2, SEG_BSS = 3 };
enum { RT_ABS32 = 2, RT_REL32 = 3, RT_THUMB_BL = 10, RT_ARM_BRANCH = 28, RT_ARM_BRANCH_MOD = 29, RT_PREL31 = 42 };

static uint32_t rd(N3DS *n, uint32_t va) { return sys_rd32(n, va); }
static uint8_t rd8(N3DS *n, uint32_t va) { uint8_t v = 0; sys_read(n, va, &v, 1); return v; }
static void wr(N3DS *n, uint32_t va, uint32_t v) { sys_wr32(n, va, v); }
static void rebase_word(N3DS *n, uint32_t at, uint32_t base) { uint32_t v = rd(n, at); if (v) wr(n, at, v + base); }

static uint32_t seg_addr(N3DS *n, const RoModule *m, uint32_t idx) {
  if (idx >= rd(n, m->base + H_SEG_N)) return 0;
  return rd(n, rd(n, m->base + H_SEG) + 12 * idx);
}
/* "tag de segmento": o índice do segmento nos 4 bits baixos, o deslocamento dentro dele nos demais */
static uint32_t tag_addr(N3DS *n, const RoModule *m, uint32_t tag) { return seg_addr(n, m, tag & 0xF) + (tag >> 4); }

static bool str_eq(N3DS *n, uint32_t va, const char *s) {
  for (;; va++, s++) {
    uint8_t c = rd8(n, va);
    if (c != (uint8_t)*s) return false;
    if (!c) return true;
  }
}
static bool str_eq_va(N3DS *n, uint32_t a, uint32_t b) {
  /* por trechos que não cruzam página, direto na memória do host: a ligação do Sun compara centenas de milhares de nomes num quadro só */
  static const uint8_t NADA[PAGE_SIZE]; /* página sem acesso lê zero, como rd8 */
  for (;;) {
    uint32_t oa = a & (PAGE_SIZE - 1), ob = b & (PAGE_SIZE - 1), k = PAGE_SIZE - (oa > ob ? oa : ob);
    const uint8_t *p = n->rpg[a >> PAGE_BITS], *q = n->rpg[b >> PAGE_BITS];
    p = (p ? p : NADA) + oa; q = (q ? q : NADA) + ob;
    for (uint32_t i = 0; i < k; i++) {
      if (p[i] != q[i]) return false;
      if (!p[i]) return true;
    }
    a += k; b += k;
  }
}

/* a cópia original do segmento de dados dentro da imagem do módulo (o jogo recopia pedaços dela por cima do buffer de dados quando reinicia um objeto
 * global, e precisa encontrar lá os mesmos ponteiros): devolve 0 se o tag não aponta para o segmento de dados */
static uint32_t data_mirror(N3DS *n, const RoModule *m, uint32_t tag) {
  uint32_t idx = tag & 0xF;
  if (idx >= rd(n, m->base + H_SEG_N)) return 0;
  if (rd(n, rd(n, m->base + H_SEG) + 12 * idx + 8) != SEG_DATA) return 0;
  uint32_t img = rd(n, m->base + H_DATA_OFF);
  return img ? img + (tag >> 4) : 0;
}

/* aplica uma relocação: `t` = endereço a corrigir, `s` = endereço do símbolo, `a` = adendo */
static void apply_reloc_raw(N3DS *n, uint8_t type, uint32_t t, uint32_t s, uint32_t a) {
  uint32_t v = s + a;
  switch (type) {
  case RT_ABS32: wr(n, t, v); break;
  case RT_REL32: wr(n, t, v - t); break;
  case RT_ARM_BRANCH: case RT_ARM_BRANCH_MOD: wr(n, t, (rd(n, t) & 0xFF000000u) | (((v - t - 8) >> 2) & 0x00FFFFFFu)); break;
  case RT_PREL31: wr(n, t, (rd(n, t) & 0x80000000u) | ((v - t) & 0x7FFFFFFFu)); break;
  case RT_THUMB_BL: { /* BL/BLX do Thumb: o par de meias-palavras de 11 bits cada */
    int32_t off = (int32_t)(v - t - 4);
    uint16_t hi = (uint16_t)(0xF000 | ((off >> 12) & 0x7FF)), lo = (uint16_t)(0xF800 | ((off >> 1) & 0x7FF));
    uint8_t b[4] = {(uint8_t)hi, (uint8_t)(hi >> 8), (uint8_t)lo, (uint8_t)(lo >> 8)};
    sys_write(n, t, b, 4);
    break;
  }
  default: if (n->trace_services && type) fprintf(stderr, "ro: relocação de tipo %u não tratada em %08X", type, t), fputc(10, stderr); break; /* R_ARM_NONE e tipos que nenhum jogo usou */
  }
}

static void apply_reloc(N3DS *n, uint8_t type, uint32_t t, uint32_t s, uint32_t a) { apply_reloc_raw(n, type, t, s, a); }

/* relocação com o alvo dado por um tag de segmento: também na cópia original dos dados */
static void apply_at_tag(N3DS *n, const RoModule *m, uint8_t type, uint32_t tag, uint32_t s, uint32_t a) {
  apply_reloc(n, type, tag_addr(n, m, tag), s, a);
  uint32_t mir = data_mirror(n, m, tag);
  if (mir) apply_reloc(n, type, mir, s, a);
}

/* uma "leva" de relocações em `m` (entradas de 12 bytes: alvo, tipo, fim da leva, resolvida, adendo) com o símbolo em `s` */
static void apply_batch(N3DS *n, const RoModule *m, uint32_t batch, uint32_t s) {
  uint32_t e = batch;
  for (int guard = 0; guard < 100000; guard++, e += 12) {
    apply_at_tag(n, m, rd8(n, e + 4), rd(n, e), s, rd(n, e + 8));
    if (rd8(n, e + 5)) break;
  }
  uint8_t one = 1;
  sys_write(n, batch + 6, &one, 1);
}
static bool batch_done(N3DS *n, uint32_t batch) { return rd8(n, batch + 6) != 0; }

/* O índice dos nomes que um módulo exporta, montado uma vez para cada par de módulos a ligar: o executável do Ultra Sun importa milhares de nomes, e procurar cada um na tabela inteira tomava
 * mais de 20 ms do quadro que carrega o módulo. O primeiro nome igual da tabela é o que vale, como na busca simples. */
typedef struct { uint32_t cnt, mask, *slot, *hash; bool built; } ExpIndex; /* slot: 1 + a posição na tabela, 0 = vazio */

static uint32_t name_hash(N3DS *n, uint32_t va) {
  uint32_t h = 2166136261u;
  for (;;) {
    const uint8_t *p = n->rpg[va >> PAGE_BITS];
    if (!p) return h; /* página sem acesso lê zero: o nome acaba nela */
    for (uint32_t o = va & (PAGE_SIZE - 1); o < PAGE_SIZE; o++) { if (!p[o]) return h; h = (h ^ p[o]) * 16777619u; }
    va = (va | (PAGE_SIZE - 1)) + 1;
  }
}

static void index_build(N3DS *n, const RoModule *m, ExpIndex *x) {
  uint32_t t = rd(n, m->base + H_EXPN), cap = 16;
  x->built = true;
  x->cnt = rd(n, m->base + H_EXPN_N);
  if (x->cnt < 8 || x->cnt > 1u << 20) return; /* poucos: a busca simples basta */
  while (cap < x->cnt * 2) cap *= 2;
  x->slot = calloc(cap, sizeof *x->slot); x->hash = malloc(x->cnt * sizeof *x->hash);
  if (!x->slot || !x->hash) { free(x->slot); free(x->hash); x->slot = x->hash = NULL; return; }
  x->mask = cap - 1;
  for (uint32_t i = 0; i < x->cnt; i++) {
    uint32_t k = x->hash[i] = name_hash(n, rd(n, t + 8 * i));
    for (k &= x->mask; x->slot[k]; k = (k + 1) & x->mask) {}
    x->slot[k] = i + 1;
  }
}
static void index_free(ExpIndex *x) { free(x->slot); free(x->hash); }

static bool find_export(N3DS *n, const RoModule *m, ExpIndex *x, uint32_t name_va, uint32_t *addr) {
  if (!x->built) index_build(n, m, x);
  if (x->slot) {
    uint32_t t = rd(n, m->base + H_EXPN), h = name_hash(n, name_va);
    for (uint32_t k = h & x->mask; x->slot[k]; k = (k + 1) & x->mask) { /* nomes repetidos entram na ordem da tabela: o primeiro aparece antes */
      uint32_t i = x->slot[k] - 1;
      if (x->hash[i] == h && str_eq_va(n, rd(n, t + 8 * i), name_va)) { *addr = tag_addr(n, m, rd(n, t + 8 * i + 4)); return true; }
    }
    return false;
  }
  uint32_t t = rd(n, m->base + H_EXPN), cnt = rd(n, m->base + H_EXPN_N);
  for (uint32_t i = 0; i < cnt; i++) {
    if (str_eq_va(n, rd(n, t + 8 * i), name_va)) { *addr = tag_addr(n, m, rd(n, t + 8 * i + 4)); return true; }
  }
  return false;
}

static RoModule *module_by_name(N3DS *n, uint32_t name_va) {
  for (int i = 0; i < RO_MAX; i++) {
    RoModule *m = &n->ro[i];
    if (m->used && str_eq_va(n, rd(n, m->base + H_MODNAME), name_va)) return m;
  }
  if (n->ro_crs && str_eq(n, name_va, "static")) return n->ro_crs;
  return NULL;
}

/* resolve os símbolos de importação de `m` que o módulo `ex` exporta (e as ligações por módulo que apontam para ele) */
static void resolve_imports_from(N3DS *n, const RoModule *m, const RoModule *ex) {
  uint32_t t = rd(n, m->base + H_IMPN), cnt = rd(n, m->base + H_IMPN_N);
  ExpIndex x = {0};
  for (uint32_t i = 0; i < cnt; i++) {
    uint32_t batch = rd(n, t + 8 * i + 4), s;
    if (!batch || batch_done(n, batch)) continue;
    if (find_export(n, ex, &x, rd(n, t + 8 * i), &s)) { apply_batch(n, m, batch, s); if (n->trace_services) { char nm[80]; sys_read(n, rd(n, t + 8 * i), nm, 79); nm[79] = 0; fprintf(stderr, "ro: %s -> %08X\n", nm, s); } }
  }
  index_free(&x);
  uint32_t mt = rd(n, m->base + H_IMPMOD), mc = rd(n, m->base + H_IMPMOD_N);
  for (uint32_t i = 0; i < mc; i++) {
    uint32_t me = mt + 20 * i;
    if (module_by_name(n, rd(n, me)) != ex) continue;
    uint32_t it = rd(n, me + 4), ic = rd(n, me + 8), at = rd(n, me + 12), ac = rd(n, me + 16);
    for (uint32_t k = 0; k < ic; k++) { /* por índice */
      uint32_t batch = rd(n, it + 8 * k + 4);
      if (!batch || batch_done(n, batch)) continue;
      apply_batch(n, m, batch, tag_addr(n, ex, rd(n, rd(n, ex->base + H_EXPI) + 4 * rd(n, it + 8 * k))));
    }
    for (uint32_t k = 0; k < ac; k++) { /* anônimos: o tag é do módulo exportador */
      uint32_t batch = rd(n, at + 8 * k + 4);
      if (!batch || batch_done(n, batch)) continue;
      apply_batch(n, m, batch, tag_addr(n, ex, rd(n, at + 8 * k)));
    }
  }
}

static void link_module(N3DS *n, RoModule *nm) {
  /* 1) o que o módulo novo importa, dos que já estão carregados (o estático é um deles) */
  for (int i = 0; i < RO_MAX; i++) if (n->ro[i].used && &n->ro[i] != nm) resolve_imports_from(n, nm, &n->ro[i]);
  resolve_imports_from(n, nm, nm);
  /* 2) o que os outros importam do módulo novo */
  for (int i = 0; i < RO_MAX; i++) if (n->ro[i].used && &n->ro[i] != nm) resolve_imports_from(n, &n->ro[i], nm);
  /* 3) símbolos anônimos que o módulo novo entrega ao estático (a leva vem na imagem do módulo novo e corrige endereços do estático) */
  if (n->ro_crs) {
    uint32_t t = rd(n, nm->base + H_STATA), cnt = rd(n, nm->base + H_STATA_N);
    for (uint32_t i = 0; i < cnt; i++) {
      uint32_t batch = rd(n, t + 8 * i + 4);
      if (batch) apply_batch(n, n->ro_crs, batch, tag_addr(n, nm, rd(n, t + 8 * i)));
    }
  }
  /* 4) relocações internas: o símbolo é o início de um segmento do próprio módulo */
  uint32_t t = rd(n, nm->base + H_INTREL), cnt = rd(n, nm->base + H_INTREL_N);
  for (uint32_t i = 0; i < cnt; i++) {
    uint32_t e = t + 12 * i;
    apply_at_tag(n, nm, rd8(n, e + 4), rd(n, e), seg_addr(n, nm, rd8(n, e + 5)), rd(n, e + 8));
  }
  nm->linked = true;
  if (n->trace_services) { /* o que ficou sem símbolo (do módulo novo e do estático) */
    const RoModule *chk[2] = {nm, n->ro_crs};
    for (int k = 0; k < 2; k++) {
      if (!chk[k]) continue;
      uint32_t t2 = rd(n, chk[k]->base + H_IMPN), c2 = rd(n, chk[k]->base + H_IMPN_N);
      int missing = 0;
      for (uint32_t i = 0; i < c2; i++) {
        uint32_t batch = rd(n, t2 + 8 * i + 4);
        if (batch && !batch_done(n, batch)) { if (missing < 8) { char nmb[100]; sys_read(n, rd(n, t2 + 8 * i), nmb, 99); nmb[99] = 0; fprintf(stderr, "ro: sem resolver (%s): %s", k ? "estático" : "módulo", nmb), fputc(10, stderr); } missing++; }
      }
      { /* os de índice e os anônimos, que vêm agrupados por módulo exportador */
        uint32_t mt = rd(n, chk[k]->base + H_IMPMOD), mc = rd(n, chk[k]->base + H_IMPMOD_N);
        for (uint32_t i = 0; i < mc; i++) {
          uint32_t me = mt + 20 * i, it = rd(n, me + 4), ic = rd(n, me + 8), at = rd(n, me + 12), ac = rd(n, me + 16), mi = 0, ma = 0;
          for (uint32_t q = 0; q < ic; q++) { uint32_t b = rd(n, it + 8 * q + 4); if (b && !batch_done(n, b)) mi++; }
          for (uint32_t q = 0; q < ac; q++) { uint32_t b = rd(n, at + 8 * q + 4); if (b && !batch_done(n, b)) ma++; }
          if ((mi || ma) && !k) { char nmb[40] = {0}; sys_read(n, rd(n, me), nmb, 39); fprintf(stderr, "ro: sem resolver (%s) de \"%s\": %u de índice e %u anônimos (de %u e %u)\n", k ? "estático" : "módulo", nmb, mi, ma, ic, ac); }
        }
      }
      if (missing) fprintf(stderr, "ro: %d importações sem resolver no %s", missing, k ? "estático" : "módulo"), fputc(10, stderr);
    }
  }
}

/* as tabelas do cabeçalho (e as de cada módulo importado) têm de caber na imagem: uma contagem corrompida (milhões de entradas) prenderia o carregador em laços sobre
 * memória que não é do módulo. Os deslocamentos ainda são relativos ao início do arquivo (o rebase vem depois) */
static bool tables_fit(const uint8_t *h, uint32_t size) {
  static const struct { uint16_t off, cnt, esz; } T[] = {
    {H_SEG, H_SEG_N, 12}, {H_EXPN, H_EXPN_N, 8}, {H_EXPI, H_EXPI_N, 4}, {H_IMPMOD, H_IMPMOD_N, 20}, {H_IMPN, H_IMPN_N, 8},
    {H_IMPI, H_IMPI_N, 8}, {H_IMPA, H_IMPA_N, 8}, {H_STATA, H_STATA_N, 8}, {H_INTREL, H_INTREL_N, 12}};
  uint32_t off, cnt;
  for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) {
    memcpy(&off, h + T[i].off, 4); memcpy(&cnt, h + T[i].cnt, 4);
    if (cnt && (off > size || cnt > (size - off) / T[i].esz)) return false;
  }
  uint32_t mo, mc;
  memcpy(&mo, h + H_IMPMOD, 4); memcpy(&mc, h + H_IMPMOD_N, 4);
  for (uint32_t i = 0; i < mc; i++) {
    for (int k = 0; k < 2; k++) { /* por índice (+4, contagem em +8) e anônimas (+12, contagem em +16) */
      memcpy(&off, h + mo + 20 * i + 4 + 8 * k, 4); memcpy(&cnt, h + mo + 20 * i + 8 + 8 * k, 4);
      if (cnt && (off > size || cnt > (size - off) / 8)) return false;
    }
  }
  return true;
}

/* copia o arquivo para o endereço do módulo, converte os deslocamentos em endereços e entrega o segmento de dados/bss */
static uint32_t load_image(N3DS *n, RoModule *m, uint32_t buf, uint32_t addr, uint32_t size, uint32_t data_va, uint32_t data_size, uint32_t bss_va, uint32_t bss_size, bool is_crs) {
  if (size < H_SIZE || (addr & 0xFFF) || (size & 0xFFF)) return RO_E_SIZE;
  /* A imagem fica na memória do anfitrião, não no FCRAM da aplicação: no console o módulo é mapeado no lugar, sem cópia, e o X já usa 62,9 dos 64 MiB, então o módulo de 1,2 MiB que ele carrega
   * depois da porta (quadro 8.742) não achava páginas livres, o LoadCRO falhava e o jogo parava num laço de erro. */
  uint8_t *host = malloc(size);
  if (!host) return RO_E_NOMEM;
  for (uint32_t off = 0; off < size; off += PAGE_SIZE) {
    if (!sys_read(n, buf + off, host + off, PAGE_SIZE)) { free(host); return RO_E_SIZE; }
  }
  if (memcmp(host + H_MAGIC, "CRO0", 4) != 0 && memcmp(host + H_MAGIC, "CRS0", 4) != 0) { free(host); return RO_E_MAGIC; }
  if (!tables_fit(host, size)) { free(host); return RO_E_SIZE; }
  mem_map(n, addr, host, size, PERM_R | PERM_W | PERM_X);
  m->base = addr; m->size = size; m->host = host; m->used = true; m->linked = false;

  /* o segmento de dados do arquivo vai para o buffer do jogo */
  uint32_t doff = rd(n, addr + H_DATA_OFF), dsz = rd(n, addr + H_DATA_SIZE);
  if (data_va && doff && dsz) {
    uint32_t cp = dsz < data_size ? dsz : data_size;
    if (doff <= size && cp <= size - doff) sys_write(n, data_va, host + doff, cp); /* sem somar: doff + cp dá a volta em 32 bits e lê fora da imagem */
  }
  for (size_t i = 0; i < sizeof REBASE_FIELDS / sizeof REBASE_FIELDS[0]; i++) rebase_word(n, addr + REBASE_FIELDS[i], addr);
  wr(n, addr + H_NEXT, 0); wr(n, addr + H_PREV, 0);
  uint32_t seg = rd(n, addr + H_SEG);
  /* no módulo estático os segmentos já são endereços do próprio executável do jogo: a tabela fica como está */
  for (uint32_t i = 0; !is_crs && i < rd(n, addr + H_SEG_N); i++) {
    uint32_t e = seg + 12 * i, id = rd(n, e + 8);
    if (id == SEG_DATA) wr(n, e, data_va);
    else if (id == SEG_BSS) wr(n, e, bss_va);
    else wr(n, e, rd(n, e) + addr);
  }
  (void)bss_size;
  uint32_t t = rd(n, addr + H_EXPN), cnt = rd(n, addr + H_EXPN_N);
  for (uint32_t i = 0; i < cnt; i++) rebase_word(n, t + 8 * i, addr);
  t = rd(n, addr + H_IMPMOD); cnt = rd(n, addr + H_IMPMOD_N);
  for (uint32_t i = 0; i < cnt; i++) { rebase_word(n, t + 20 * i, addr); rebase_word(n, t + 20 * i + 4, addr); rebase_word(n, t + 20 * i + 12, addr); }
  t = rd(n, addr + H_IMPN); cnt = rd(n, addr + H_IMPN_N);
  for (uint32_t i = 0; i < cnt; i++) { rebase_word(n, t + 8 * i, addr); rebase_word(n, t + 8 * i + 4, addr); }
  t = rd(n, addr + H_IMPI); cnt = rd(n, addr + H_IMPI_N);
  for (uint32_t i = 0; i < cnt; i++) rebase_word(n, t + 8 * i + 4, addr);
  t = rd(n, addr + H_IMPA); cnt = rd(n, addr + H_IMPA_N);
  for (uint32_t i = 0; i < cnt; i++) rebase_word(n, t + 8 * i + 4, addr);
  t = rd(n, addr + H_STATA); cnt = rd(n, addr + H_STATA_N);
  for (uint32_t i = 0; i < cnt; i++) rebase_word(n, t + 8 * i + 4, addr);
  if (n->trace_services) { /* o que o módulo é e de quem importa */
    char nm[40] = {0};
    sys_read(n, rd(n, addr + H_MODNAME), nm, 39);
    fprintf(stderr, "ro: módulo \"%s\" em %08X (%u bytes): %u nomeadas, %u por índice, %u anônimas, %u reloc. internas", nm, addr, size, rd(n, addr + H_IMPN_N), rd(n, addr + H_IMPI_N), rd(n, addr + H_IMPA_N), rd(n, addr + H_INTREL_N)), fputc(10, stderr);
    uint32_t mt = rd(n, addr + H_IMPMOD), mc = rd(n, addr + H_IMPMOD_N);
    for (uint32_t i = 0; i < mc; i++) {
      char mn[40] = {0};
      sys_read(n, rd(n, mt + 20 * i), mn, 39);
      fprintf(stderr, "ro:   importa de \"%s\": %u por índice, %u anônimos", mn, rd(n, mt + 20 * i + 8), rd(n, mt + 20 * i + 16)), fputc(10, stderr);
    }
  }
  return RO_OK;
}

static RoModule *free_slot(N3DS *n) {
  for (int i = 0; i < RO_MAX; i++) if (!n->ro[i].used) return &n->ro[i];
  return NULL;
}

/* desfaz a ligação de uma leva de `m` com o símbolo em `s` do módulo que sai: ela volta a apontar para a função de "não resolvido" de `m` e fica livre para o próximo módulo que exportar o
 * símbolo. Uma leva que hoje aponta para outro lugar (o mesmo nome, exportado por outro módulo) não muda. */
static void unlink_batch(N3DS *n, const RoModule *m, uint32_t batch, uint32_t s) {
  if (!batch || !batch_done(n, batch)) return;
  if (rd8(n, batch + 4) == RT_ABS32 && rd(n, tag_addr(n, m, rd(n, batch))) != s + rd(n, batch + 8)) return;
  uint32_t tag = rd(n, m->base + H_UNRES);
  apply_batch(n, m, batch, tag == 0xFFFFFFFFu ? 0 : tag_addr(n, m, tag));
  uint8_t zero = 0;
  sys_write(n, batch + 6, &zero, 1);
}

static void unlink_module(N3DS *n, const RoModule *gone) {
  for (int i = 0; i < RO_MAX; i++) {
    const RoModule *m = &n->ro[i];
    if (!m->used || m == gone) continue;
    uint32_t t = rd(n, m->base + H_IMPN), cnt = rd(n, m->base + H_IMPN_N), s;
    ExpIndex x = {0};
    for (uint32_t k = 0; k < cnt; k++) {
      uint32_t batch = rd(n, t + 8 * k + 4);
      if (batch && batch_done(n, batch) && find_export(n, gone, &x, rd(n, t + 8 * k), &s)) unlink_batch(n, m, batch, s);
    }
    index_free(&x);
    uint32_t mt = rd(n, m->base + H_IMPMOD), mc = rd(n, m->base + H_IMPMOD_N);
    for (uint32_t k = 0; k < mc; k++) {
      uint32_t me = mt + 20 * k;
      if (module_by_name(n, rd(n, me)) != gone) continue;
      uint32_t it = rd(n, me + 4), ic = rd(n, me + 8), at = rd(n, me + 12), ac = rd(n, me + 16);
      for (uint32_t q = 0; q < ic; q++) unlink_batch(n, m, rd(n, it + 8 * q + 4), tag_addr(n, gone, rd(n, rd(n, gone->base + H_EXPI) + 4 * rd(n, it + 8 * q))));
      for (uint32_t q = 0; q < ac; q++) unlink_batch(n, m, rd(n, at + 8 * q + 4), tag_addr(n, gone, rd(n, at + 8 * q)));
    }
  }
  if (n->ro_crs) {
    uint32_t t = rd(n, gone->base + H_STATA), cnt = rd(n, gone->base + H_STATA_N);
    for (uint32_t k = 0; k < cnt; k++) unlink_batch(n, n->ro_crs, rd(n, t + 8 * k + 4), tag_addr(n, gone, rd(n, t + 8 * k)));
  }
}

static void unload_module(N3DS *n, RoModule *m) {
  mem_unmap(n, m->base, m->size);
  free(m->host);
  memset(m, 0, sizeof *m);
}

void ldr_request(Cpu *c, KObj *s, uint32_t *cmd) {
  N3DS *n = c->sys;
  uint32_t id = cmd[0] >> 16, res = RO_OK, fix_size = 0;
  (void)s;
  switch (id) {
  case 0x0001: { /* Initialize(buffer do CRS, tamanho, endereço): o módulo estático */
    uint32_t buf = cmd[1], size = cmd[2], addr = cmd[3];
    if (n->ro_crs) { res = RO_E_INIT; break; }
    RoModule *m = free_slot(n);
    if (!m) { res = RO_E_NOMEM; break; }
    res = load_image(n, m, buf, addr, size, 0, 0, 0, 0, true);
    if (res == RO_OK) {
      n->ro_crs = m;
      uint32_t t = rd(n, m->base + H_INTREL), cnt = rd(n, m->base + H_INTREL_N);
      for (uint32_t i = 0; i < cnt; i++) {
        uint32_t e = t + 12 * i;
        apply_at_tag(n, m, rd8(n, e + 4), rd(n, e), seg_addr(n, m, rd8(n, e + 5)), rd(n, e + 8));
      }
      m->linked = true;
    }
    break;
  }
  case 0x0004: case 0x0009: { /* LoadCRO: buffer, endereço, tamanho, dados (endereço, 0, tamanho), bss (endereço, tamanho), ligar sozinho, nível de correção */
    uint32_t buf = cmd[1], addr = cmd[2], size = cmd[3], dva = cmd[4], dsz = cmd[6], bva = cmd[7], bsz = cmd[8];
    bool auto_link = (cmd[9] & 0xFF) != 0;
    if (!n->ro_crs) { res = RO_E_INIT; break; }
    RoModule *m = free_slot(n);
    if (!m) { res = RO_E_NOMEM; break; }
    res = load_image(n, m, buf, addr, size, dva, dsz, bva, bsz, false);
    if (res != RO_OK) break;
    if (auto_link) link_module(n, m);
    fix_size = size; /* a memória do módulo inteiro fica reservada (o Citra devolve o tamanho "corrigido", menor quando o jogo pede) */
    break;
  }
  case 0x0005: { /* UnloadCRO(endereço do módulo) */
    RoModule *m = NULL;
    for (int i = 0; i < RO_MAX; i++) if (n->ro[i].used && n->ro[i].base == cmd[1] && &n->ro[i] != n->ro_crs) m = &n->ro[i];
    if (!m) { res = RO_E_NOT_LOADED; break; }
    unlink_module(n, m);
    unload_module(n, m);
    break;
  }
  case 0x0006: { /* LinkCRO(endereço do módulo) */
    RoModule *m = NULL;
    for (int i = 0; i < RO_MAX; i++) if (n->ro[i].used && n->ro[i].base == cmd[1]) m = &n->ro[i];
    if (!m) { res = RO_E_NOT_LOADED; break; }
    if (!m->linked) link_module(n, m);
    break;
  }
  default: svc_miss(n, s->name, id); break; /* LoadCRR, UnloadCRR, UnlinkCRO, Shutdown: sucesso (a verificação de assinatura não existe aqui) */
  }
  if (id == 0x0004 || id == 0x0009) { /* devolve também o tamanho que fica reservado */
    cmd[0] = (id << 16) | (2u << 6);
    cmd[1] = res;
    cmd[2] = fix_size;
    return;
  }
  cmd[0] = (id << 16) | (1u << 6);
  cmd[1] = res;
}
