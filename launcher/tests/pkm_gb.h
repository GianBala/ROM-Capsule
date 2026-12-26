/* ROMs e saves sintéticos das gerações 1 e 2 para o pkm_test: os mesmos formatos, com conteúdo inventado. Incluído por pkm_test.c. */
static int let1(char c) { return c >= 'A' && c <= 'Z' ? 0x80 + c - 'A' : c >= 'a' && c <= 'z' ? 0xA0 + c - 'a' : c >= '0' && c <= '9' ? 0xF6 + c - '0' : 0x7F; }
static void txt1(uint8_t *o, const char *s, int cabe) { int i = 0; for (; s[i] && i < cabe; i++) o[i] = (uint8_t)let1(s[i]); if (i < cabe) o[i] = 0x50; }
static void nome1(int s, char *o) { if (s == 112) strcpy(o, "RHYDON"); else if (s == 1) strcpy(o, "BULBASAUR"); else if (s == 2) strcpy(o, "IVYSAUR"); else snprintf(o, 11, "GB %d", s); }
static int dentro1(int s) { /* espécie -> número interno: os oito primeiros são os que o jogo tem; os outros, de trás para a frente */
  static const uint8_t P8[] = {112, 115, 32, 35, 21, 100, 34, 80}; int k = 190;
  for (int i = 0; i < 8; i++) if (P8[i] == s) return i + 1;
  for (int i = 1; i < s; i++) { int e = 0; for (int j = 0; j < 8; j++) e |= P8[j] == i; k -= !e; }
  return k;
}
static int tipo1(int s) { return s % 26; }
static int base_hp1(int s) { return s == 1 ? 45 : s == 151 ? 100 : s % 100 + 20; }
static int bolso2(int i) { return i == 1 || i == 2 || i == 4 || i == 5 ? 3 : i == 7 || i == 54 ? 2 : (i > 190 && i < 250) || i == 180 || i == 250 ? 4 : 1; } /* o 180, o 195, o 220 e o 250 não são TMs, e o bolso errado neles não pode atrapalhar */
static void rom_gb(const char *path, const char *titulo, int gen, int crystal, int embutida) {
  B r = {0}; size_t z = 0, tam = gen == 1 ? 0x100000 : 0x200000; char s[24];
  if (embutida) { poe(&r, NULL, 901); memcpy(r.d, "MZ", 2); z = r.n; } /* 901: aqui as tabelas podem começar em endereço ímpar */
  poe(&r, NULL, tam); uint8_t *d = r.d + z;
  d[0x104] = 0xCE; d[0x105] = 0xED; memcpy(d + 0x134, titulo, strlen(titulo)); d[0x14A] = 1;
  if (gen == 1) {
    int am = strstr(titulo, "YELLOW") != NULL;
    memcpy(d + 0x41025, "\x70\x73\x20\x23\x15\x64\x22\x01", 8); /* uma ordem parecida, que não é a certa */
    for (int i = 1; i <= 151; i++) d[0x41101 + dentro1(i) - 1] = (uint8_t)i;
    memset(d + 0xE8000, 0x50, 1900);
    for (int i = 1; i <= 151; i++) { uint8_t *p = d + 0xE8000 + 10 * (dentro1(i) - 1); nome1(i, s); txt1(p, s, 10); }
    for (int i = 1; i <= 151; i++) {
      uint8_t *p = i == 151 && !am ? d + 0x425B : d + 0x383DE + 28 * (i - 1); int in = dentro1(i), b = i == 151 && !am ? 1 : in == 0xB6 ? 0xB : in < 0x1F ? 9 : in < 0x4A ? 0xA : in < 0x74 ? 0xB : in < 0x99 ? 0xC : 0xD;
      memcpy(p, i == 1 ? "\x01\x2D\x31\x31\x2D\x41\x16\x03\x2D\x40" : i == 151 ? "\x97\x64\x64\x64\x64\x64\x18\x18\x2D\x40" : "\0\0\1\1\1\1\0\0\1\1", 10);
      if (i != 1 && i != 151) { p[0] = (uint8_t)i; p[1] = (uint8_t)base_hp1(i); p[6] = p[7] = (uint8_t)tipo1(i); }
      unsigned a = 0x7000 + 16 * (unsigned)(i % 8); p[10] = 0x11; p16(p + 11, a);
      /* 8 x 8: a primeira linha com a cor 1, 2 ou 3 e o resto vazio. Um plano tem um par "10" e 31 pares vazios; o outro, só vazios, sem conta com o primeiro ou nas duas formas de conta */
      static const uint8_t C[4][8] = {{0x11, 0x63, 0xC0, 0x3C, 0x10}, {0x11, 0xE3, 0xC0, 0x3C, 0x10}, {0x11, 0x63, 0xC0, 0x9E, 0x10}, {0x11, 0x63, 0xC0, 0xDE, 0x10}};
      memcpy(d + (size_t)b * 0x4000 + a - 0x4000, C[i % 4], 8);
    }
    uint8_t *p = d + 0x725C9; memcpy(p, "\x10\x16\x16\x16\x12\x12\x12\x13\x13\x13", 10);
    for (int i = 10; i < 152; i++) p[i] = (uint8_t)(i % 40);
    for (int i = 0; i < 40; i++) for (int k = 0; k < 4; k++) p16(p + 152 + 8 * i + 2 * k, (unsigned)(k * 8 + 1) | (unsigned)(i % 32) << 5 | (unsigned)(k * 3) << 10);
  } else {
    uint8_t *p = d + 0x51B0B; memcpy(p, "\x01\x2D\x31\x31\x2D\x41\x41\x16\x03\x2D\x40", 11);
    for (int i = 1; i <= 251; i++) { uint8_t *q = p + 32 * (i - 1); q[0] = (uint8_t)i; q[13] = i == 151 || i == 201 ? 255 : i == 29 ? 254 : i == 150 ? 0 : 127; q[17] = i % 3 ? 0x55 : 0x66; q[22] = (uint8_t)(i % 6); }
    p = d + 0x1B0B75; memset(p, 0x50, 2510); for (int i = 1; i <= 251; i++) { nome1(i, s); txt1(p + 10 * (i - 1), s, 10); }
    p = d + 0x1C8001; for (int i = 1; i < 256; i++) { snprintf(s, sizeof s, i == 1 ? "MASTER BALL" : i == 2 ? "ULTRA BALL" : "ITEM %d", i); txt1(p, s, 13); p += strlen(s) + 1; }
    memcpy(d + 0x286D7, "\x19\x92\x2D\x53\x32\xAE\x5A\xAD\x64\xAD\x78\xAD\x87\xAD\xBE\xAD\xC3\xAD\xDC\xAD\xFA\xAD\xFF\xAD", 25);
    p = d + 0x67C1; for (int i = 1; i < 256; i++) p[7 * (i - 1) + 5] = (uint8_t)bolso2(i);
    memcpy(p, "\0\0\0\0\x40\3\6\xB0\4\0\0\x40\3\6", 14);
    p = d + 0xA8D7; for (int i = 1; i <= 254; i++) for (int k = 0; k < 4; k++) p16(p + 8 * (i - 1) + 2 * k, (unsigned)(i % 32) | (unsigned)(k * 7 + 3) << 5 | (unsigned)(k < 2 ? 5 : 25) << 10);
    memcpy(p, "\xEC\x2F\x5F\x19\x94\x2F\x5F\x19", 8);
    /* o desenho: tudo da cor 1 ou 2, com o primeiro azulejo vazio, por três caminhos da compressão (alternar, repetir e copiar) */
    static const uint8_t C[2][16] = {{0x6F, 0xEA, 0x2F, 0xFF, 0x00, 0xFF}, {0x6F, 0x01, 0x00, 0xFF, 0xF2, 0x2F, 0x81, 0xFF}};
    uint32_t t = crystal ? 0x120000 : 0x48000, un = crystal ? 0x124000 : 0x7C000; int b = 0x15, real = crystal ? 0x4B : 0x15;
    for (int k = 0; k < 2; k++) memcpy(d + (size_t)real * 0x4000 + 0x100 * (size_t)k, C[k], 16);
    for (int i = 0; i < 256; i++) { uint8_t *q = d + t + 6 * i; q[0] = (uint8_t)b; p16(q + 1, 0x4000 + 0x100 * (unsigned)(i % 2)); }
    for (int i = 0; i < 26; i++) { uint8_t *q = d + un + 6 * i; q[0] = (uint8_t)b; p16(q + 1, 0x4000 + 0x100 * (unsigned)(i % 2)); }
    if (crystal) { /* os lugares: a posição e o endereço, no mesmo banco dos nomes; e o nome da cidade noutro banco, sem tabela */
      unsigned a = 0x7000; memcpy(d + 0x9CBF9, "\x8D\x84\x96\x7F\x81\x80\x91\x8A\x1F\x93\x8E\x96\x8D\x50", 14);
      for (int i = 1; i < 96; i++) { uint8_t *n = d + 0x1C8000 + a - 0x4000; p16(d + 0x1CA8C7 + 4 * (i - 1) + 2, a); if (i == 1) { memcpy(n, d + 0x9CBF9, 14); a += 14; } else { snprintf(s, sizeof s, "ROUTE %d", i); txt1(n, s, 13); a += (unsigned)strlen(s) + 1; } }
    }
    if (!crystal) { static const uint8_t E[] = {0xFE, 0xFD, 0x20, 0x0C, 0x21, 0x00, 0x40, 0x3E, 0x15}; memcpy(d + 0x517CC, E, sizeof E); }
  }
  uint8_t *q = d + (gen == 1 ? 0xB0000 : 0x1B1574); for (int i = 1; i < (gen == 1 ? 166 : 252); i++) { snprintf(s, sizeof s, i == 1 ? "POUND" : i == 2 ? "KARATE CHOP" : "GOLPE %d", i); txt1(q, s, 13); q += strlen(s) + 1; }
  int lin = gen == 1 ? 6 : 7; q = d + (gen == 1 ? 0x38000 : 0x41AFE); /* os golpes: número, efeito, força, tipo, acerto e PP */
  for (int i = 1; i < (gen == 1 ? 166 : 252); i++) { uint8_t *p = q + lin * (i - 1); memcpy(p, i == 1 ? "\1\0\x28\0\xFF\x23" : i == 2 ? "\2\0\x32\1\xFF\x19" : "\0\1\1\0\1\1", 6); p[0] = (uint8_t)i; p[3] = gen == 1 && i == 2 ? 0 : cru(gen, i); } /* na geração 1 o Karate Chop era Normal */
  if (embutida) { poe(&r, NULL, (512 - tam % 512) % 512); uint32_t n = (uint32_t)(r.n - z); poe(&r, "PKNPACK1", 8); u32(&r, n); u32(&r, 0); poe(&r, "gb\0\0\0\0\0\0" "0123456789abcde", 24); }
  grava(path, &r); free(r.d);
}

/* 12 Pokémon: o 6 é bom mas não vai na lista; o 9 não pode ir (na geração 1 o tipo gravado não é o da espécie, na 2 ele segura uma carta); o 10 é um ovo na geração 2 e, na 1, tem um golpe que não existe */
static const int SP1[12] = {1, 64, 25, 67, 151, 75, 150, 29, 93, 20, 133, 61}, IT2[12] = {0, 112, 200, 3, 1, 0, 0, 5, 0, 181, 0, 82};
static int troca1(int gen, int s) { return s == 67 || s == 75 || s == 93 || (s == 64 && gen == 2) ? s + 1 : s; } /* gen: a origem. O 64 segura a pedra que não deixa, mas o jogo da geração 1 não a conhece */
static void mon12(uint8_t *u, int gen, int k) { /* os 33 ou 32 bytes; o que os dois formatos têm igual vem na mesma ordem */
  int sp = SP1[k]; uint8_t c[21] = {(uint8_t)(k + 1), (uint8_t)(gen == 1 && k == 10 ? 200 : 165 - k), 33, 0, (uint8_t)(k & 1 ? 0x12 : 0x9A), 0x34, 0, (uint8_t)(k + 1), 0x55};
  for (int i = 0; i < 10; i++) c[9 + i] = (uint8_t)(k * 23 + i * 31);
  c[19] = (uint8_t)(k == 2 ? 0x2A : 0x51 + 0x1F * k); c[20] = (uint8_t)(k == 2 ? 0xAA : 0x3C + 0x25 * k);
  uint8_t pp[4] = {(uint8_t)(0xC0 | k), 0x45, 30, 0};
  if (gen == 1) {
    u[0] = (uint8_t)dentro1(sp); p16(u + 1, 0x1500); u[3] = (uint8_t)(k * 8 + 5); u[4] = 8; u[5] = u[6] = (uint8_t)tipo1(sp);
    if (sp == 1) { u[5] = 22; u[6] = 3; }
    if (sp == 151) u[5] = u[6] = 24;
    if (k == 9) u[5]++;
    u[7] = (uint8_t)(k == 5 ? 0x2D : k == 11 ? 0xFF : IT2[k] == 181 ? 0 : IT2[k]);
    memcpy(u + 8, c, 21); memcpy(u + 29, pp, 4);
  } else { u[0] = (uint8_t)sp; u[1] = (uint8_t)IT2[k]; memcpy(u + 2, c, 21); memcpy(u + 23, pp, 4); u[27] = 200; u[28] = 0x13; u[29] = 0x45; u[30] = 0x67; u[31] = (uint8_t)(k * 8 + 5); }
}
static void lista12(uint8_t *b, int gen, int de, int ate) { /* uma caixa com os Pokémon de `de` a `ate` */
  int z = gen == 1 ? 33 : 32, n = 0; char s[24];
  for (int k = de; k < ate; k++, n++) {
    mon12(b + 22 + z * n, gen, k); b[1 + n] = gen == 2 && k == 10 ? 0xFD : b[22 + z * n];
    txt1(b + 22 + 20 * z + 11 * n, k & 1 ? "Rui" : "ANA", 11); nome1(SP1[k], s); txt1(b + 242 + 20 * z + 11 * n, k == 7 ? "Nini" : s, 11);
  }
  b[0] = (uint8_t)n; b[1 + n] = 0xFF;
}
static const struct { uint32_t caixa, nomes, ativa, dex, status, fim, soma, outra; } S2[2] = {{0x2724, 0x2727, 0x2D6C, 0x2A4C, 0x23D9, 0x2D69, 0x2D69, 0x7E6D}, {0x2700, 0x2703, 0x2D10, 0x2A27, 0x23DA, 0x2B83, 0x2D0D, 0x1F0D}};
static const uint32_t C2[2][6][3] = {{{0x2009, 0x15C7, 0x226}, {0x222F, 0x3D96, 0x1AA}, {0x23D9, 0xC6B, 0x47D}, {0x2856, 0x7E39, 0x34}, {0x288A, 0x10E8, 0x4DF}, {0, 0, 0}}, {{0x2009, 0x1209, 0xB7A}, {0, 0, 0}}};
static uint8_t soma_1(const uint8_t *d, size_t n) { uint8_t s = 0xFF; while (n--) s = (uint8_t)(s - *d++); return s; }
static unsigned soma_2(const uint8_t *d, size_t n) { unsigned s = 0; while (n--) s += *d++; return s & 0xFFFF; }
static void fecha12(uint8_t *d, int gen, int cr) {
  if (gen == 1) {
    d[0x3523] = soma_1(d + 0x2598, 0xF8B);
    for (int b = 0x4000; b <= 0x6000; b += 0x2000) { d[b + 0x1A4C] = soma_1(d + b, 0x1A4C); for (int k = 0; k < 6; k++) d[b + 0x1A4D + k] = soma_1(d + b + 0x462 * k, 0x462); }
    return;
  }
  p16(d + S2[cr].soma, soma_2(d + 0x2009, S2[cr].fim - 0x2009));
  for (int k = 0; C2[cr][k][2]; k++) memcpy(d + C2[cr][k][1], d + C2[cr][k][0], C2[cr][k][2]);
  p16(d + S2[cr].outra, soma_2(d + 0x2009, S2[cr].fim - 0x2009));
}
#define CX(gen, i) ((size_t)((i) < ((gen) == 1 ? 6 : 7) ? 0x4000 : 0x6000) + ((gen) == 1 ? 0x462u : 0x450u) * (unsigned)((i) % ((gen) == 1 ? 6 : 7)))
static void save_gb(const char *path, int gen, int cr, int dex) { /* a caixa de agora é a 1 (a segunda): a cópia dela no lugar das outras está velha */
  B b = {0}; poe(&b, NULL, gen == 1 ? 0x8000 : 0x8010); uint8_t *d = b.d; int n = gen == 1 ? 12 : 14;
  for (int i = 0; i < n; i++) lista12(d + CX(gen, i), gen, 0, 0);
  if (!g_vazio) lista12(d + CX(gen, 0), gen, 0, 10);
  if (gen == 1) {
    txt1(d + 0x2598, "Zeca", 11); d[0x284C] = 0x81; if (dex) d[0x29F7] = 0x20;
    lista12(d + CX(1, 1), 1, 3, 5); lista12(d + 0x30C0, 1, g_vazio ? 0 : 10, g_vazio ? 0 : 12);
  } else {
    d[0x2008] = 99; txt1(d + 0x200B, "Zeca", 11); d[S2[cr].caixa] = 1; if (dex) d[S2[cr].status] = 1;
    d[cr ? 0x2B83 : 0x2D6B] = 127;
    memcpy(d + 0x241F + cr, "\3\x10\x63\x52\x63\x52\5\xFF", 8); /* a mochila: comuns (o 82 com uma pilha cheia), importantes, bolas e o PC; antes, um TM */
    memcpy(d + 0x2449 + cr, "\1\7\xFF", 3); memcpy(d + 0x2464 + cr, "\1\5\x62\xFF", 4); d[0x247F + cr] = 0xFF; d[0x23E6 + cr + 8] = 2;
    for (int i = 0; i < 14; i++) txt1(d + S2[cr].nomes + 9 * i, "Cxa", 9);
    lista12(d + S2[cr].ativa, 2, g_vazio ? 0 : 10, g_vazio ? 0 : 12); memcpy(d + CX(2, 1), d + S2[cr].ativa, 0x44E);
  }
  fecha12(d, gen, cr); grava(path, &b); free(b.d);
}
