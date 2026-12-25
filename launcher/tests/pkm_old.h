/* ROMs e saves sintéticos das gerações 3 e 4, para o pkm_test.c (que inclui este arquivo depois das funções de montar buffers). Tudo é inventado, no formato dos jogos. */

/* ---- uma ROM de DS com qualquer lista de arquivos */
typedef struct { char path[48]; B b; } ArqN;
static void rom_nds(const char *path, const char *code, ArqN *a, int na, const B *arm9, const B *ovl) {
  char D[24][48] = {{0}}; int nd = 1, pai[24] = {0}, id = 0, ordem[24]; B nt = {0}, r = {0};
  for (int i = 0; i < na; i++) for (char *q = a[i].path; (q = strchr(q, '/')); q++) {
    char p[48]; snprintf(p, sizeof p, "%.*s", (int)(q - a[i].path), a[i].path); int k = 0;
    while (k < nd && strcmp(D[k], p)) k++;
    if (k == nd) { memcpy(D[nd], p, 48); char *b = strrchr(p, '/'); if (b) *b = 0; else *p = 0; k = 0; while (strcmp(D[k], p)) k++; pai[nd++] = k; }
  }
  poe(&nt, NULL, 8 * (size_t)nd);
  for (int d = 0; d < nd; d++) { /* cada pasta: os seus arquivos, numerados em seguida, e as suas pastas */
    p32(nt.d + 8 * d, (uint32_t)nt.n); p16(nt.d + 8 * d + 4, (unsigned)id); p16(nt.d + 8 * d + 6, d ? 0xF000u | (unsigned)pai[d] : (unsigned)nd);
    for (int i = 0; i < na; i++) {
      const char *b = strrchr(a[i].path, '/'); size_t l = strlen(D[d]);
      if ((size_t)(b - a[i].path) != l || memcmp(a[i].path, D[d], l)) continue;
      uint8_t n = (uint8_t)strlen(b + 1); poe(&nt, &n, 1); poe(&nt, b + 1, n); ordem[id++] = i;
    }
    for (int k = 1; k < nd; k++) if (pai[k] == d) { const char *b = strrchr(D[k], '/'); b = b ? b + 1 : D[k]; uint8_t n = (uint8_t)(strlen(b) | 128); poe(&nt, &n, 1); poe(&nt, b, strlen(b)); u16_(&nt, 0xF000u | (unsigned)k); }
    poe(&nt, "", 1);
  }
  poe(&r, NULL, 0x4000); memcpy(r.d, "POKEMON", 7); memcpy(r.d + 0xC, code, 4);
  p32(r.d + 0x20, (uint32_t)r.n); p32(r.d + 0x2C, (uint32_t)arm9->n); poe(&r, arm9->d, arm9->n); alinha(&r, 512);
  p32(r.d + 0x40, (uint32_t)r.n); p32(r.d + 0x44, (uint32_t)nt.n); poe(&r, nt.d, nt.n); alinha(&r, 512);
  uint32_t fat = (uint32_t)r.n; int nf = na + (ovl != NULL); p32(r.d + 0x48, fat); p32(r.d + 0x4C, 8 * (uint32_t)nf); poe(&r, NULL, 8 * (size_t)nf); alinha(&r, 512);
  for (int i = 0; i < nf; i++) { const B *b = i < na ? &a[ordem[i]].b : ovl; p32(r.d + fat + 8 * i, (uint32_t)r.n); poe(&r, b->d, b->n); p32(r.d + fat + 8 * i + 4, (uint32_t)r.n); alinha(&r, 512); }
  if (ovl) { p32(r.d + 0x50, (uint32_t)r.n); p32(r.d + 0x54, 32); poe(&r, NULL, 32); p32(r.d + r.n - 8, (uint32_t)na); p32(r.d + r.n - 4, (uint32_t)ovl->n); }
  grava(path, &r);
  for (int i = 0; i < na; i++) free(a[i].b.d);
  free(r.d); free(nt.d);
}

/* ---- geração 3 */
static unsigned let3(char c) { return c >= 'A' && c <= 'Z' ? 0xBBu + (unsigned)(c - 'A') : c >= 'a' && c <= 'z' ? 0xD5u + (unsigned)(c - 'a') : c >= '0' && c <= '9' ? 0xA1u + (unsigned)(c - '0') : 0; }
static void txt3(uint8_t *o, const char *s, int cabe) { int i = 0; for (; s[i] && i < cabe; i++) o[i] = (uint8_t)let3(s[i]); if (i < cabe) o[i] = 0xFF; }
static int nac(int interno) { return interno < 252 ? interno : interno < 277 ? 135 + interno : interno < 280 ? interno - 25 : 666 - interno; } /* depois do 251 a ordem é outra; aqui, ao contrário */
static int inter(int s) { return s < 252 ? s : s < 255 ? s + 25 : 666 - s; }
static void nome3(int s, char *o) { if (s == 1) strcpy(o, "BULBASAUR"); else if (s == 2) strcpy(o, "IVYSAUR"); else snprintf(o, 11, "ESP %d", s % 1000); }
static void pessoal3(uint8_t *p, int s) { p[6] = s == 1 ? 12 : cru(3, s); p[7] = s == 1 ? 3 : cru(3, 3 * s); p[16] = s == 201 || s == 386 || s == 151 || s == 385 ? 255 : 127; p[18] = 70; p[19] = (uint8_t)(s % 6); p[22] = (uint8_t)(s % 70 + 1); p[23] = (uint8_t)(s % 3 ? s % 69 + 2 : 0); }
static void rom_gba(const char *path, const char *code, int embutida) {
  B r = {0}; char s[24]; size_t z = 0;
  if (embutida) { poe(&r, NULL, 900); memcpy(r.d, "MZ", 2); z = r.n; }
  poe(&r, NULL, 0x400); memcpy(r.d + z + 0xAC, code, 4); r.d[z + 0xB2] = 0x96;
#define POS ((uint32_t)(r.n - z))
  for (int i = 1; i < 412; i++) u16_(&r, (unsigned)i); /* uma lista parecida, que não é a certa */
  poe(&r, NULL, 2);
  for (int i = 1; i < 412; i++) u16_(&r, (unsigned)nac(i));
  poe(&r, NULL, 2);
  size_t o = r.n; poe(&r, NULL, 412 * 28); memcpy(r.d + o + 28, "\x2D\x31\x31\x2D\x41\x41\x0C\x03\x2D", 9);
  for (int i = 1; i < 412; i++) if (i < 252 || i > 276) pessoal3(r.d + o + 28 * i, nac(i));
  o = r.n; poe(&r, NULL, 412 * 11); for (int i = 0; i < 412; i++) { nome3(i && nac(i) < 387 ? nac(i) : 0, s); txt3(r.d + o + 11 * i, s, 11); }
  o = r.n; poe(&r, NULL, 377 * 44); for (int i = 0; i < 377; i++) { snprintf(s, sizeof s, i == 1 ? "MASTER BALL" : i == 2 ? "ULTRA BALL" : "ITEM %d", i); txt3(r.d + o + 44 * i, s, 14); }
  o = r.n; poe(&r, NULL, 78 * 13); for (int i = 0; i < 78; i++) { snprintf(s, sizeof s, i == 1 ? "STENCH" : i == 2 ? "DRIZZLE" : "HAB %d", i); txt3(r.d + o + 13 * i, s, 13); }
  o = r.n; poe(&r, NULL, 355 * 13); for (int i = 0; i < 355; i++) { snprintf(s, sizeof s, i == 1 ? "POUND" : i == 2 ? "KARATE CHOP" : "GOLPE %d", i); txt3(r.d + o + 13 * i, s, 13); }
  while (POS % 4) poe(&r, NULL, 1);
  o = r.n; poe(&r, NULL, 355 * 12); for (int i = 1; i < 355; i++) { uint8_t *p = r.d + o + 12 * i; memcpy(p, i == 1 ? "\0\x28\0\x64\x23" : i == 2 ? "\x2B\x32\1\x64\x19" : "\1\1\0\1\1", 5); p[2] = cru(3, i); }
  for (int i = 0; i < 25; i++) { uint8_t b[16]; snprintf(s, sizeof s, i == 0 ? "HARDY" : i == 1 ? "LONELY" : "NAT %d", i); txt3(b, s, 16); poe(&r, b, strlen(s) + 1); }
  while (POS % 4) poe(&r, NULL, 1);
  uint32_t pal = POS; for (int i = 0; i < 48; i++) u16_(&r, (unsigned)(i % 16) | (unsigned)(i * 7 % 32) << 5 | (unsigned)(i / 16 * 15) << 10);
  uint32_t ic = POS; for (int i = 0; i < 440; i++) { o = r.n; poe(&r, NULL, 512); memset(r.d + o, (i % 15 + 1) * 17, 512); r.d[o] = 0; }
  for (int i = 0; i < 440; i++) u32(&r, 0x08000000u + ic + 512 * (uint32_t)i);
  for (int i = 0; i < 440; i++) poe(&r, i % 3 == 0 ? "\0" : i % 3 == 1 ? "\1" : "\2", 1);
  for (int i = 0; i < 3; i++) { u32(&r, 0x08000000u + pal + 32 * (uint32_t)i); u32(&r, 56000 + (uint32_t)i); }
  if (!memcmp(code, "BPE", 3) || !memcmp(code, "BPR", 3) || !memcmp(code, "BPG", 3)) { /* os ícones dos itens, em LZ10 só com literais; o Ruby e o Sapphire não têm */
    uint32_t im = POS; for (int i = 0; i < 377; i++) for (int k = 0; k < 2; k++) {
      uint8_t x[288] = {0}; int z2 = k ? 32 : 288; if (k) for (int q = 0; q < 16; q++) p16(x + 2 * q, (unsigned)q | (unsigned)(i % 32) << 5 | (unsigned)(i / 32) << 10); else { memset(x, (i % 15 + 1) * 17, 32); x[0] &= 15; }
      u32(&r, (uint32_t)z2 << 8 | 0x10); for (int q = 0; q < z2; q += 8) { poe(&r, "", 1); poe(&r, x + q, 8); }
    }
    for (int i = 0; i < 377; i++) { u32(&r, 0x08000000u + im + 368 * (uint32_t)i); u32(&r, 0x08000000u + im + 368 * (uint32_t)i + 328); }
  }
  else { /* as doze bolas: 16 x 48 de uma cor só, a da bola */
    uint32_t im = POS; for (int i = 0; i < 12; i++) for (int k = 0; k < 2; k++) {
      uint8_t x[384]; int z2 = k ? 32 : 384; memset(x, (i + 1) * 17, sizeof x); if (k) for (int q = 0; q < 16; q++) p16(x + 2 * q, (unsigned)q | 4u << 5);
      u32(&r, (uint32_t)z2 << 8 | 0x10); for (int q = 0; q < z2; q += 8) { poe(&r, "", 1); poe(&r, x + q, 8); }
    }
    for (int k = 0; k < 2; k++) for (int i = 0; i < 12; i++) { u32(&r, 0x08000000u + im + 476 * (uint32_t)i + (k ? 440 : 0)); u32(&r, (55000u + (uint32_t)i) << (k ? 0 : 16) | (k ? 0 : 384)); }
  }
  { /* os lugares: em Hoenn, com a posição no mapa; em Kanto, só o endereço */
    int k = !memcmp(code, "BPR", 3) || !memcmp(code, "BPG", 3), n = k ? 197 : code[0] == 'B' ? 213 : 88; uint32_t at[213];
    for (int i = k ? 88 : 0; i < n; i++) {
      uint8_t b[24]; memset(b, 0xFF, sizeof b); snprintf(s, sizeof s, i == 0 ? "LITTLEROOT" : i == 1 ? "OLDALE" : i == 2 ? "DEWFORD" : i == 66 ? " HIDEOUT" : k && i == 88 ? "PALLET TOWN" : k && i == 89 ? "VIRIDIAN" : k && i == 90 ? "PEWTER" : "LUGAR %d", i);
      size_t t = strlen(s); if (i == 66) { b[0] = 0xFD; b[1] = 8; txt3(b + 2, s, 20); t += 2; } else txt3(b, s, 20);
      if (!i) { memcpy(b + t, "\xFC\0\0", 3); txt3(b + t + 3, " TOWN", 8); t += 8; }
      b[t] = 0xFF; at[i] = 0x08000000u + POS; poe(&r, b, t + 1);
    }
    while (POS % 4) poe(&r, NULL, 1);
    for (int i = k ? 88 : 0; i < n; i++) { if (!k) u32(&r, 0x01010101u * (uint32_t)(i % 9)); u32(&r, at[i]); }
  }
  while (POS % 512) poe(&r, NULL, 1);
  if (embutida) { uint32_t n = POS; poe(&r, "PKNPACK1", 8); u32(&r, n); u32(&r, 0); poe(&r, "gba\0\0\0\0\0" "0123456789abcde", 24); }
#undef POS
  grava(path, &r); free(r.d);
}

/* 12 Pokémon, nas mesmas posições em toda geração: o 6 é bom mas não vai na lista, o 9 não pode ir e o 10 é um ovo */
static const int SP3[12] = {1, 252, 25, 386, 151, 300, 150, 29, 201, 20, 133, 385}, IT3[12] = {0, 0, 200, 0, 14, 25, 0, 100, 0, 0, 0, 1};
static int g_vazio; /* os saves saem sem Pokémon */
static void mon3(uint8_t *e, int k) {
  static const char *const NM[] = {"ANA", "Rui"}; char s[16]; uint8_t u[80] = {0}; int sp = SP3[k], in = inter(sp);
  uint32_t pid = (uint32_t)(24 * (1000 + 37 * k)), ot = 0x56781234; /* PID múltiplo de 24: as partes na ordem natural */
  p32(u, pid); p32(u + 4, ot);
  memset(u + 8, 0xFF, 10); nome3(sp, s); txt3(u + 8, k == 7 ? "Nini" : s, 10); u[0x12] = 2; u[0x13] = k == 10 ? 6 : 2;
  memset(u + 0x14, 0xFF, 7); txt3(u + 0x14, NM[k & 1], 7); u[0x1B] = 5;
  p16(u + 32, (unsigned)in); p16(u + 34, (unsigned)IT3[k]); p32(u + 36, 8000); u[40] = 3; u[41] = 200;
  p16(u + 44, k == 9 ? 19 : 33); p16(u + 46, 45); u[52] = 3; for (int i = 0; i < 12; i++) u[56 + i] = (uint8_t)(10 + i);
  u[69] = 88; p16(u + 70, 7u | 3u << 7 | 4u << 11 | 0x8000u); p32(u + 72, 0x1FFFFFFF | (k == 10 ? 1u << 30 : 0) | (k & 1 ? 1u << 31 : 0)); p32(u + 76, 3u | 4u << 3 | 1u << 15 | (k == 4 ? 1u << 31 : 0));
  unsigned c = 0; for (int i = 32; i < 80; i += 2) c += g16(u + i);
  p16(u + 0x1C, c & 0xFFFF); memcpy(e, u, 80);
  for (int i = 32; i < 80; i += 4) p32(e + i, ((uint32_t)g16(u + i) | (uint32_t)g16(u + i + 2) << 16) ^ pid ^ ot);
}
static void fecha3(uint8_t *d) { for (int k = 0; k < 28; k++) { uint8_t *p = d + 0x1000 * k; uint32_t s = 0; for (int i = 0; i < 0xF80; i += 4) s += (uint32_t)g16(p + i) | (uint32_t)g16(p + i + 2) << 16; p16(p + 0xFF6, ((s >> 16) + s) & 0xFFFF); } }
static void save_gba(const char *path, int pronto) { /* 0: sem Pokédex; 1: com a Nacional; 2: só com a da região. Os sinais dos três grupos de jogos ficam em lugares diferentes, e vão todos */
  B b = {0}; uint8_t pc[8 * 0xF80 + 0x7D0] = {0}; poe(&b, NULL, 0x20000);
  if (!g_vazio) for (int k = 0; k < 12; k++) mon3(pc + 4 + 80 * (30 * (k / 10) + k % 10), k);
  for (int i = 0; i < 14; i++) txt3(pc + 4 + 14 * 30 * 80 + 9 * i, "Cxa", 9);
  for (int v = 0; v < 2; v++) for (int k = 0; k < 14; k++) { /* a segunda cópia é a mais nova; os setores giram a cada gravação */
    int id = (k + 5 + v) % 14; uint8_t *p = b.d + 0xE000 * v + 0x1000 * k;
    if (id == 0) { txt3(p, "Zeca", 7); if (pronto == 1) { p[0x1A] = 0xDA; p[0x1B] = 0xB9; } }
    if (id == 2 && pronto) { p[0x1220 + 0x100 - 0xF80] |= 2; p[0x1270 + 0x10C - 0xF80] |= 2; p[0xEE0 + 0x105 - 0xF80] |= 2; }
    if (id >= 5 && v) memcpy(p, pc + 0xF80 * (id - 5), id < 13 ? 0xF80 : 0x7D0);
    p16(p + 0xFF4, (unsigned)id); p32(p + 0xFF8, 0x08012025); p32(p + 0xFFC, 40 + (uint32_t)v);
  }
  fecha3(b.d); grava(path, &b); free(b.d);
}

/* ---- geração 4 */
static unsigned let4(char c) { return c >= 'A' && c <= 'Z' ? 0x12Bu + (unsigned)(c - 'A') : c >= 'a' && c <= 'z' ? 0x145u + (unsigned)(c - 'a') : c >= '0' && c <= '9' ? 0x121u + (unsigned)(c - '0') : c == '-' ? 0x1BEu : 0x1DEu; }
static B texto4(int cnt, int kind) {
  B x = {0}; uint32_t k = 0x1234, o = 4 + 8 * (uint32_t)cnt; char s[16];
  u16_(&x, (unsigned)cnt); u16_(&x, k);
  for (int i = 1; i <= cnt; i++) { linha_de(kind, i - 1, 2, s); uint32_t q = k * 0x2FD * (uint32_t)i & 0xFFFF, l = (uint32_t)strlen(s) + 1; q |= q << 16; u32(&x, o ^ q); u32(&x, l ^ q); o += 2 * l; }
  for (int i = 1; i <= cnt; i++) { linha_de(kind, i - 1, 2, s); uint16_t q = (uint16_t)(0x91BD3u * (uint32_t)i); for (size_t j = 0; j <= strlen(s); j++, q = (uint16_t)(q + 0x493D)) u16_(&x, (s[j] ? let4(s[j]) : 0xFFFF) ^ q); }
  return x;
}
static int bolso4(int i) { return i >= 149 && i <= 212 ? 4 : i >= 17 && i <= 54 ? 1 : i >= 328 && i <= 425 ? 3 : i >= 428 ? 7 : i < 17 ? 2 : 0; }
static void rom_ds4(const char *path, const char *code, PknGroup g) {
  static const struct { const char *per, *mov, *item, *txt, *ico; int nitems, tx[PKN_TXTS], nt, ni; } C[] = {
    [PKN_G_DP] = {"poketool/personal_pearl/personal.narc", "poketool/waza/waza_tbl.narc", "itemtool/itemdata/item_data.narc", "msgdata/msg.narc", "poketool/icongra/poke_icon.narc", 465, {362, 344, 552, 190, 588, 382, 384, 383}, 600, 533},
    [PKN_G_PT] = {"poketool/personal/pl_personal.narc", "poketool/waza/pl_waza_tbl.narc", "itemtool/itemdata/pl_item_data.narc", "msgdata/pl_msg.narc", "poketool/icongra/pl_poke_icon.narc", 468, {412, 392, 610, 202, 647, 433, 435, 434}, 660, 540},
    [PKN_G_HGSS] = {"a/0/0/2", "a/0/1/1", "a/0/1/7", "a/0/2/7", "a/0/2/0", 537, {237, 222, 720, 34, 750, 279, 281, 280}, 760, 544}};
  static B f[760]; static ArqN a[6]; B arm = {0}, ov = {0}; int n = C[g].nitems;
  memset(f, 0, sizeof f); memset(a, 0, sizeof a);
  for (int i = 0; i < 501; i++) { poe(&f[i], NULL, 44); if (i) { pessoal3(f[i].d, i < 496 ? i : i < 499 ? 386 : 413); /* depois dos ovos, as formas do Deoxys e do Wormadam */ f[i].d[22] = (uint8_t)(i % 110 + 1); f[i].d[23] = 0; } }
  snprintf(a[0].path, 48, "%s", C[g].per); narc(&a[0].b, f, 501); libera(f, 501); memset(f, 0, sizeof f);
  for (int i = 0; i < 471; i++) { poe(&f[i], NULL, 16); f[i].d[4] = cru(4, i); f[i].d[6] = (uint8_t)(i % 7 * 5 + 5); }
  snprintf(a[1].path, 48, "%s", C[g].mov); narc(&a[1].b, f, 471); libera(f, 471); memset(f, 0, sizeof f);
  for (int i = 0; i < n; i++) { poe(&f[i], NULL, 34); p16(f[i].d + 8, (unsigned)bolso4(i) << 7 | 0x1F); }
  snprintf(a[2].path, 48, "%s", C[g].item); narc(&a[2].b, f, n); libera(f, n); memset(f, 0, sizeof f);
  static const int QT[PKN_TXTS] = {496, 537, 124, 25, 468, 130, 15, 60};
  for (int i = 0; i < C[g].nt; i++) poe(&f[i], "vazio", 5);
  for (int k = 0; k < PKN_TXT_PLACE4; k++) { free(f[C[g].tx[k]].d); f[C[g].tx[k]] = texto4(QT[k], k); }
  snprintf(a[3].path, 48, "%s", C[g].txt); narc(&a[3].b, f, C[g].nt); libera(f, C[g].nt); memset(f, 0, sizeof f);
  poe(&f[0], NULL, 0x28 + 96); memcpy(f[0].d, "RLCN", 4); memcpy(f[0].d + 0x10, "TTLP", 4);
  for (int i = 0; i < 48; i++) p16(f[0].d + 0x28 + 2 * i, (unsigned)(i % 16) | (unsigned)(i * 7 % 32) << 5 | (unsigned)(i / 16 * 15) << 10);
  for (int i = 1; i < 7; i++) poe(&f[i], "RNAN", 4);
  for (int i = 0; i < C[g].ni; i++) { B *o = &f[7 + i]; poe(o, NULL, 0x30 + 1024); memcpy(o->d, "RGCN", 4); memcpy(o->d + 0x10, "RAHC", 4); memset(o->d + 0x30, (i % 15 + 1) * 17, 1024); o->d[0x30] = 0; }
  snprintf(a[4].path, 48, "%s", C[g].ico); narc(&a[4].b, f, 7 + C[g].ni); libera(f, 7 + C[g].ni);
  /* o código: a marca do SDK, a tabela dos itens, a paleta dos ícones e, no Diamond e no Pearl, as letras */
  poe(&arm, NULL, 0x100); u32(&arm, 0); u32(&arm, 0); u32(&arm, 0xDEC00621u); u32(&arm, 0x2106C0DEu); poe(&arm, NULL, 8);
  for (int i = 1; i < n; i++) { u16_(&arm, (unsigned)i); u16_(&arm, (unsigned)(2 * i)); u16_(&arm, (unsigned)(2 * i + 1)); u16_(&arm, i < 4 ? (unsigned)i : i <= 366 ? (unsigned)i + 10 : 0); } /* o item i é o i + 10 do GBA */
  static const uint8_t PAL[24] = {0, 1, 1, 1, 0, 0, 0, 0, 2, 2, 1, 1, 0, 1, 2, 2, 0, 0, 0, 2, 1, 0, 0, 2};
  size_t o = arm.n; poe(&arm, NULL, (size_t)C[g].ni); memcpy(arm.d + o, PAL, 24); for (int i = 24; i < C[g].ni; i++) arm.d[o + (size_t)i] = (uint8_t)(i % 3);
  alinha(&arm, 4);
  B *l = g == PKN_G_DP ? &arm : &ov; poe(&ov, NULL, 0x40);
  for (int i = 0; i < 247; i++) { unsigned w = i >= 0xD5 && i < 0xEF ? 0x145u + (unsigned)i - 0xD5 : i >= 0xBB && i < 0xD5 ? 0x12Bu + (unsigned)i - 0xBB : i >= 0xA1 && i < 0xAB ? 0x121u + (unsigned)i - 0xA1 : i ? 2u * (unsigned)i + 1 : 1; u16_(l, i ? 2u * (unsigned)i + 1 : 1); u16_(l, w); }
  alinha(&ov, 4);
  static const uint32_t HM[8] = {15, 19, 57, 70, 148, 249, 127, 291}; for (int i = 0; i < 16; i++) u32(&ov, i < 8 ? HM[i] : 0);
  for (unsigned i = 260; i < 365; i++) u16_(&ov, i);
  poe(&ov, NULL, 64); poe(&arm, NULL, 64);
  snprintf(a[5].path, 48, "%s", g == PKN_G_HGSS ? "a/0/1/8" : "itemtool/itemdata/item_icon.narc"); a[5].b = item_ds(n);
  rom_nds(path, code, a, 6, &arm, &ov); free(arm.d); free(ov.d);
}
/* o que falta à geração 5 para receber: os golpes e o programa do Poké Transfer, com as letras */
static B golpes5(void) { static B f[560]; B o; memset(f, 0, sizeof f); for (int i = 0; i < 560; i++) { poe(&f[i], NULL, 36); f[i].d[0] = cru(5, i); f[i].d[5] = (uint8_t)(i % 6 * 5 + 5); } narc(&o, f, 560); libera(f, 560); return o; }
static B filho5(void) {
  B x = {0}; int n = 0;
  poe(&x, NULL, 0x200); p32(x.d + 0x20, 0x200); poe(&x, NULL, 32);
#define PAR(u, c) do { u16_(&x, (unsigned)(u)); u16_(&x, (unsigned)(c)); n++; } while (0)
  PAR(0x3000, 1); PAR(0x3041, 2); PAR(0x3042, 3); PAR(0x1100, 0x1111); PAR('-', 0x1BE); PAR(' ', 0x1DE);
  for (int i = 0; i < 26; i++) { PAR('A' + i, 0x12B + i); PAR('a' + i, 0x145 + i); }
  for (int i = 0; i < 10; i++) PAR('0' + i, 0x121 + i);
  for (int i = 0; n < 2815; i++) PAR(0x4E00 + i, 0x200 + i);
#undef PAR
  poe(&x, NULL, 32); p32(x.d + 0x2C, (uint32_t)x.n - 0x200);
  return x;
}

static const int SP4[12] = {1, 412, 25, 493, 479, 151, 150, 29, 251, 172, 133, 201}, IT4[12] = {0, 0, 200, 300, 1, 20, 0, 330, 0, 0, 1, 0};
static void mon4(uint8_t *u, int k) {
  mon5(u, SP4[k], IT4[k]); u[0x5F] = 8; u[0x41] = 0; p16(u + 0x86, 19); p16(u + 0x46, 88); p16(u + 0x80, 200);
  static const char n[] = "NIDO"; for (int i = 0; i < 4; i++) p16(u + 0x48 + 2 * i, let4(n[i])); p16(u + 0x50, 0x1111); p16(u + 0x52, 0xFFFF); p16(u + 0x68, let4('A')); p16(u + 0x6A, 0xFFFF);
  if (k == 1) u[0x40] = 2 | 2 << 3;
  if (k == 3) u[0x40] = 4 | 5 << 3;
  if (k == 4) u[0x40] = 4 | 3 << 3;
  if (k == 8) { u[0x40] = 5; p16(u + 0x80, 3008); }
  if (k == 9) u[0x40] = 1 << 3;
  if (k == 10) p32(u + 0x38, 0x5FFFFFFF);
}
static const struct { uint32_t gen_n, box, box_n, box_off, passo, bolsa, dex, nac, nome, tr; int rod; } S4[] = {
  [PKN_G_DP] = {0xC100, 0xC100, 0x121E0, 4, 0xFF0, 0x624, 0x12DC, 0x139, 0x11EE4, 0x64, 20}, [PKN_G_PT] = {0xCF2C, 0xCF2C, 0x121E4, 4, 0xFF0, 0x630, 0x1328, 0x31B, 0x11EE4, 0x68, 20}, [PKN_G_HGSS] = {0xF628, 0xF700, 0x12310, 0, 0x1000, 0x644, 0x12B8, 0x337, 0x12008, 0x64, 16}};
static void fecha4(uint8_t *d, PknGroup g) {
  for (int h = 0; h < 2; h++) for (int k = 0; k < 2; k++) {
    uint8_t *p = d + 0x40000 * h + (k ? S4[g].box : 0); uint32_t n = k ? S4[g].box_n : S4[g].gen_n;
    p32(p + n - (unsigned)S4[g].rod, S4[g].rod == 20 ? 3 + (uint32_t)h : 0); p32(p + n - 16, 90 + (uint32_t)h); p32(p + n - 12, n); p32(p + n - 8, 0x20060623); p16(p + n - 4, (unsigned)k); p16(p + n - 2, crc_a(p, n - (unsigned)S4[g].rod));
  }
}
static void save_ds4(const char *path, PknGroup g, int nacional) {
  B b = {0}; uint8_t u[136]; poe(&b, NULL, 0x80000); memset(b.d, 0xFF, b.n);
  for (int h = 0; h < 2; h++) { /* a segunda metade é a mais nova; a primeira não tem Pokémon */
    uint8_t *q = b.d + 0x40000 * h, *c = q + S4[g].box, *x = q + S4[g].dex;
    memset(q, 0, S4[g].gen_n); memset(c, 0, S4[g].box_n);
    for (int i = 0; i < 540; i++) pkn_mon5_empty(c + S4[g].box_off + S4[g].passo * (uint32_t)(i / 30) + 136 * (uint32_t)(i % 30));
    if (h && !g_vazio) for (int k = 0; k < 12; k++) { mon4(u, k); selo5(u, c + S4[g].box_off + S4[g].passo * (uint32_t)(k / 10) + 136 * (uint32_t)(k % 10)); }
    for (int i = 0; i < 18; i++) for (int j = 0; j < 4; j++) p16(c + S4[g].nome + 40 * i + 2 * j, j < 3 ? let4("Cxa"[j]) : 0xFFFF);
    for (int j = 0; j < 5; j++) p16(q + S4[g].tr + 2 * j, j < 4 ? let4("Zeca"[j]) : 0xFFFF);
    p32(x, 0xBEEFCAFE); x[S4[g].nac] = (uint8_t)nacional; memset(x + 0x10C, 0xFF, 28); x[0x43] = x[0x83] = 0xFF;
    p16(q + S4[g].bolsa + (g == PKN_G_HGSS ? 0x6C0 : 0x6BC), 1); p16(q + S4[g].bolsa + (g == PKN_G_HGSS ? 0x6C2 : 0x6BE), 998); /* o item 1 aceita só mais um */
  }
  fecha4(b.d, g); grava(path, &b); free(b.d);
}
