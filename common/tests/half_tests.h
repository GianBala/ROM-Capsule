/* Testes do quadro extra (common/src/halfstep.h) no vídeo de verdade, iguais para o Game Boy e o Color. Quem inclui tem o motor em `g`, load() e CHECK. */
#pragma once
static Half ht_half;
static void ht_run(int scx) { gb_write(&g, 0xFF43, (uint8_t)scx); g.frame_ready = false; while (!g.frame_ready) gb_tick(&g, 1); }
static const uint32_t *ht_img(void) { return ht_half.moved ? ht_half.img : g.fb; }
/* a coluna do primeiro pixel diferente do canto na linha y */
static int ht_x(const uint32_t *p, int y) { for (int x = 0; x < SCREEN_W; x++) if (p[y * SCREEN_W + x] != p[SCREEN_W * SCREEN_H - 1]) return x; return -1; }
static int ht_y(const uint32_t *p, int x) { for (int y = 0; y < SCREEN_H; y++) if (p[y * SCREEN_W + x] != p[SCREEN_W * SCREEN_H - 1]) return y; return -1; }
static void ht_sprite(int i, int x, int y, int tile) { g.oam[i * 4] = (uint8_t)(y + 16); g.oam[i * 4 + 1] = (uint8_t)(x + 8); g.oam[i * 4 + 2] = (uint8_t)tile; g.oam[i * 4 + 3] = 0; }

/* um personagem de 16 pixels de largura em x, como os jogos o põem na OAM a partir do lugar i; espelhado, a primeira metade é a da direita */
static void ht_body(int i, int x, int y, int tile, bool flip) {
  for (int k = 0; k < 2; k++) { ht_sprite(i + k, x + 8 * (flip ? 1 - k : k), y, tile + k); g.oam[(i + k) * 4 + 3] = flip ? 0x20 : 0; }
}
static int ht_wide(const uint32_t *p, int y) { int n = 0; for (int x = 0; x < SCREEN_W; x++) n += p[y * SCREEN_W + x] != p[SCREEN_W * SCREEN_H - 1]; return n; }

/* a câmera anda px pixels, dois a cada dois quadros, e depois fica parada `stop` quadros */
static void ht_walk(int *s, int px, int stop) { for (int i = 0; i < px; i += 2) { ht_run(*s += 2); ht_run(*s); } while (stop-- > 0) ht_run(*s); }

static void half_tests(void) {
  puts("== quadro extra: a câmera e os sprites no meio do passo");
  gb_write(&g, 0xFF40, 0);
  memset(g.vram, 0, sizeof g.vram); memset(g.oam, 0, sizeof g.oam);
  for (int i = 0; i < 16; i++) for (int k = 1; k < 28; k++) g.vram[k * 16 + i] = 0xFF; /* os tiles 1 a 27, cheios */
  g.vram[0x1800 + 2 * 32 + 10] = 1;                                         /* o fundo tem um só, em (80, 16) */
  gb_write(&g, 0xFF47, 0xE4); gb_write(&g, 0xFF48, 0xE4); gb_write(&g, 0xFF42, 0);
#ifdef HALF_COLORS
  HALF_COLORS;
#endif
  half_reset(&ht_half); ht_half.cur = 0; g.half = &ht_half;
  gb_write(&g, 0xFF40, 0x93);
  ht_sprite(5, 40, 60, 2);
  for (int i = 0; i < 4; i++) ht_run(0);
  CHECK(!ht_half.moved && ht_x(g.fb, 18) == 80 && ht_x(g.fb, 62) == 40, "parado, a imagem é a do aparelho");
  bool steps = true, dev = true;
  for (int s = 2; s <= 12; s += 2) {
    ht_run(s); steps &= ht_x(ht_img(), 18) == 80 - s + 1; dev &= ht_x(g.fb, 18) == 80 - s;
    ht_run(s); steps &= ht_x(ht_img(), 18) == 80 - s;
  }
  CHECK(steps, "a câmera anda 2 pixels a cada dois quadros: a imagem anda 1 por quadro");
  CHECK(dev, "...e a do aparelho não muda");
  ht_sprite(5, 40, 64, 2); ht_run(12);
  CHECK(ht_y(ht_img(), 42) == 62 && ht_y(g.fb, 42) == 64, "um sprite que desceu 4 aparece com 2");
  ht_run(12); CHECK(ht_y(ht_img(), 42) == 64, "...e chega no quadro seguinte");
  memset(g.oam, 0, sizeof g.oam); ht_sprite(9, 44, 64, 2); ht_run(12);
  CHECK(ht_x(ht_img(), 66) == 42, "um sprite que mudou de lugar na OAM é achado pelo desenho");
  ht_run(12);
  g.oam[9 * 4 + 2] = 1; ht_sprite(9, 46, 64, 1); ht_run(12);
  CHECK(ht_x(ht_img(), 66) == 45, "e um que trocou de desenho (a perna de quem anda), pelo lugar na OAM");
  ht_run(12);
  { /* quem anda é espelhado para trocar a perna: as duas metades trocam de lugar na OAM (o personagem saía partido por um quadro) */
    memset(g.oam, 0, sizeof g.oam); ht_body(0, 64, 100, 1, false);
    for (int i = 0; i < 3; i++) ht_run(12);
    ht_body(0, 64, 100, 1, true); ht_run(14);
    CHECK(ht_half.moved && ht_x(ht_img(), 102) == 64 && ht_wide(ht_img(), 102) == 16, "o personagem do meio, espelhado enquanto a câmera anda, não sai do lugar");
    ht_run(14);
    ht_body(0, 66, 100, 1, false); ht_run(14);
    CHECK(ht_x(ht_img(), 102) == 65 && ht_wide(ht_img(), 102) == 16, "um que anda 2 e é espelhado aparece inteiro, com 1");
    ht_run(14);
    bool whole = true;
    for (int d = 4, x = 66; d <= 6; d += 2) /* a 6, a outra metade é a que está mais perto (o Pikachu do Yellow) */
      for (int f = 0; f < 4; f++) {
        x += d;
        ht_body(0, x, 100, 1, f == 0 || f == 3); g.oam[2] = (uint8_t)(1 + (f & 1)); g.oam[6] = (uint8_t)(2 - (f & 1)); ht_run(14);
        whole &= ht_x(ht_img(), 102) == x - d / 2 && ht_wide(ht_img(), 102) == 16;
        ht_run(14);
      }
    CHECK(whole, "...e os que andam 4 ou 6, com outro desenho, espelhados ou não");
    memset(g.oam, 0, sizeof g.oam); ht_body(0, 64, 100, 1, false); ht_body(2, 70, 100, 1, false);
    for (int i = 0; i < 3; i++) ht_run(14);
    ht_body(0, 64, 100, 1, true); ht_body(2, 74, 100, 1, false); ht_run(14);
    CHECK(ht_x(ht_img(), 102) == 64 && ht_wide(ht_img(), 102) == 24, "...e com um em cima do outro, cada um segue o seu passo");
    ht_run(14); ht_run(12); ht_run(12); ht_run(12);
    memset(g.oam, 0, sizeof g.oam); ht_sprite(9, 46, 64, 1); ht_run(12); ht_run(12); ht_run(12);
  }
  ht_sprite(9, 100, 64, 1); ht_run(12);
  CHECK(!ht_half.moved && ht_x(g.fb, 66) == 100, "um salto não é um passo");
  ht_run(12); ht_run(52);
  CHECK(!ht_half.moved && ht_x(g.fb, 18) == 28, "...nem da câmera (outra tela)");
  ht_run(52);
  ht_run(53); bool each = true;
  for (int s = 54; s < 60; s++) { ht_run(s); each &= !ht_half.moved; }
  CHECK(each, "o que já anda todo quadro fica como está");
  ht_run(59); ht_run(59); ht_run(61); each = true;
  for (int i = 0; i < 4; i++) { ht_run(i & 1 ? 61 : 59); each &= !ht_half.moved; }
  CHECK(each, "um tremor de um quadro para o outro não some");
  ht_run(61); ht_run(61);
  gb_write(&g, 0xFF43, 253); ht_run(253); ht_run(253); ht_run(1);
  CHECK(ht_half.moved && ht_x(ht_img(), 18) == 81, "a rolagem que dá a volta em 256 também tem meio (253, 255, 1)");
  ht_run(1); gb_write(&g, 0xFF43, 3); g.frame_ready = false;
  while (g.io[0x44] != 80) gb_tick(&g, 1);
  g.vram[0x1800 + 2 * 32 + 10] = 0;
  while (!g.frame_ready) gb_tick(&g, 1);
  CHECK(!ht_half.moved, "um quadro que não se refaz igual (a VRAM mudou no meio da tela) fica com a imagem do aparelho");
  g.vram[0x1800 + 2 * 32 + 10] = 1;
  ht_run(3); ht_run(3);
  gb_write(&g, 0xFF40, 0); gb_write(&g, 0xFF40, 0x93); ht_run(5); ht_run(5); ht_run(7);
  CHECK(ht_half.moved, "a tela desligada e ligada de novo: volta a valer depois de três quadros");
  gb_write(&g, 0xFF43, 9); for (int i = 0; i < 40 * 114; i++) gb_tick(&g, 1);
  gb_write(&g, 0xFF40, 0); gb_write(&g, 0xFF40, 0x93); g.frame_ready = false; while (!g.frame_ready) gb_tick(&g, 1);
  CHECK(!ht_half.moved || ht_x(ht_img(), 18) == ht_x(g.fb, 18) + 1, "a tela desligada no meio de um quadro não mistura os dois");
  /* a varredura de 27/12/2026: o que saía deformado fora da caminhada */
  gb_write(&g, 0xFF40, 0); gb_write(&g, 0xFF40, 0x93); memset(g.oam, 0, sizeof g.oam);
  static const int ico_was[6] = {8, 8, 8, 8, 16, 8}, ico_now[6] = {8, 8, 8, 8, 8, 16}; /* seis ícones de 16x16, um embaixo do outro: o menu de Pokémon da geração 2, com o cursor saindo do quinto para o sexto */
  for (int k = 0; k < 6; k++) for (int r = 0; r < 2; r++) ht_body(k * 4 + r * 2, ico_was[k], 40 + k * 16 + r * 8, 2 + k * 4 + r * 2, false); /* cada parte com o seu desenho */
  for (int i = 0; i < 4; i++) ht_run(5);
  for (int k = 0; k < 6; k++) for (int r = 0; r < 2; r++) ht_body(k * 4 + r * 2, ico_now[k], 40 + k * 16 + r * 8, 2 + k * 4 + r * 2, false);
  ht_run(5);
  each = true;
  for (int y = 40; y < 136; y++) each &= ht_x(ht_img(), y) == (y < 104 ? 8 : 12) && ht_wide(ht_img(), y) == 16;
  CHECK(ht_half.moved && each, "dois ícones que andam 8 numa coluna de ícones encostados vão inteiros, e os outros ficam");
  memset(g.oam, 0, sizeof g.oam); ht_sprite(0, 60, 80, 1);
  for (int i = 0; i < 4; i++) ht_run(5);
  ht_sprite(0, 64, 72, 1); ht_sprite(1, 60, 80, 1); ht_run(5);
  CHECK(ht_x(ht_img(), 72) == 64 && ht_x(ht_img(), 79) == 64 && ht_x(ht_img(), 86) == 60, "um sprite que surge ao lado de um igual não sai de dentro dele");
  memset(g.oam, 0, sizeof g.oam); ht_body(0, 60, 80, 1, false); ht_sprite(2, 76, 80, 1);
  for (int i = 0; i < 4; i++) ht_run(5);
  ht_sprite(0, 62, 80, 2); ht_sprite(1, 70, 80, 2); ht_sprite(2, 78, 80, 2); ht_sprite(3, 54, 80, 2); ht_run(5);
  CHECK(ht_wide(ht_img(), 82) == 32, "um corpo que muda de pose e ganha partes não sai com um buraco");
  ht_run(5); ht_run(5); ht_run(7);
  { /* a câmera da geração 1: 16 pixels em 16 quadros e um parado. As imagens de um pixel ocupam o tempo dos 17 quadros */
    int s = 7, prev = 0, n = 0, skips = 0;
    double last = 0, lo = 9, hi = 0;
    memset(g.oam, 0, sizeof g.oam);
    for (int i = 0; i < 4; i++) ht_run(s);
    prev = ht_half.at[1];
    for (int f = 0; f < 17 * 5; f++) {
      if (f % 17 < 16 && f % 2 == (f / 17) % 2) s += 2;
      ht_run(s);
      if (half_skip(&ht_half)) { skips++; CHECK(ht_half.at[1] == prev, "geração 1: só a imagem que repete a anterior não sai"); continue; }
      double at = f + half_late(&ht_half);
      if (f > 17 * 2 && (uint8_t)(ht_half.at[1] - prev) == 1) { n++; lo = fmin(lo, at - last); hi = fmax(hi, at - last); }
      last = at; prev = ht_half.at[1];
    }
    CHECK(skips >= 3 && n > 40 && lo > 1.05 && hi < 1.08, "geração 1: a câmera que para um quadro a cada 17 anda sem a freada");
    for (int i = 0; i < 3; i++) ht_run(s);
    CHECK(!half_skip(&ht_half) && half_late(&ht_half) == 0, "geração 1: parado, a imagem volta a sair na hora");
    for (int f = 0; f < 60; f++) { if (f % 2) s += 2; ht_run(s); }
    CHECK(!ht_half.beat && half_late(&ht_half) == 0, "uma câmera que passa de 16 pixels sem parar (geração 2) não é adiada");
    ht_run(s); ht_run(s);
  }
  for (int i = 0; i < 4; i++) ht_run(5);
  ht_run(7);
  bool was_moved = ht_half.moved;
  gb_write(&g, 0xFF40, 0);
  CHECK(was_moved && !ht_half.moved, "a tela apagada não fica com a última imagem do meio do caminho");
  gb_write(&g, 0xFF40, 0x93); memset(g.oam, 0, sizeof g.oam);
  for (int i = 0; i < 3; i++) ht_run(5);
  gb_write(&g, 0xFF40, 0); gb_write(&g, 0xFF40, 0x93); ht_run(5); ht_run(7);
  CHECK(!ht_half.moved, "depois de a tela apagar, os quadros de antes dela não valem");
  ht_run(7);

  /* cada regra de quem é quem na OAM, sozinha: quatro quadros com o de antes, e o novo */
#define HT_STEP(before, after) (memset(g.oam, 0, sizeof g.oam), before, ht_run(7), ht_run(7), ht_run(7), ht_run(7), after, ht_run(7))
  HT_STEP((ht_sprite(0, 60, 120, 1), ht_sprite(1, 66, 120, 2)), (ht_sprite(0, 62, 120, 2), ht_sprite(1, 0, 200, 0)));
  CHECK(ht_x(ht_img(), 122) == 64, "entre dois lugares perto, vale o que tinha o mesmo desenho");
  HT_STEP((ht_sprite(0, 60, 80, 1), ht_sprite(1, 64, 80, 2)), (ht_sprite(0, 60, 80, 2), ht_sprite(1, 0, 200, 0)));
  CHECK(!ht_half.moved && ht_x(ht_img(), 82) == 60, "quem está parado e trocou de desenho não veio de lugar nenhum");
  HT_STEP((ht_sprite(0, 60, 70, 1), ht_sprite(1, 60, 80, 2), ht_sprite(2, 60, 88, 3), ht_sprite(3, 60, 96, 4)), ht_sprite(0, 60, 72, 5));
  CHECK(ht_half.moved && ht_y(ht_img(), 62) == 71, "os sprites parados do lado não dizem de onde veio o que andou");
  HT_STEP(ht_sprite(3, 60, 80, 1), (ht_sprite(3, 0, 200, 0), ht_sprite(7, 64, 80, 2)));
  CHECK(!ht_half.moved && ht_x(ht_img(), 82) == 64, "outro desenho, noutro lugar da OAM, é outro sprite");
  HT_STEP((ht_sprite(0, 60, 40, 1), ht_sprite(5, 68, 40, 3)), (ht_sprite(0, 64, 32, 1), ht_sprite(1, 60, 40, 1), ht_sprite(5, 68, 36, 3)));
  CHECK(ht_half.moved && ht_x(ht_img(), 32) == 64 && ht_y(ht_img(), 72) == 38, "um sprite na diagonal do que surgiu não é pedaço dele: segue o seu passo");
  HT_STEP((ht_sprite(0, 60, 80, 1), ht_sprite(2, 60, 92, 3)), (ht_sprite(1, 64, 72, 1), ht_sprite(2, 60, 88, 3)));
  CHECK(ht_half.moved && ht_y(ht_img(), 61) == 80 && ht_wide(ht_img(), 88) == 0 && ht_wide(ht_img(), 90) == 8, "...nem o que está encostado num parado");
  HT_STEP(ht_sprite(0, 60, 40, 1), ht_sprite(0, 64, 90, 1));
  CHECK(!ht_half.moved && ht_x(ht_img(), 92) == 64, "um salto na vertical não é um passo, nem para o lado");
  HT_STEP(ht_sprite(0, 60, 40, 1), ht_sprite(0, 120, 44, 1));
  CHECK(!ht_half.moved && ht_y(ht_img(), 122) == 44, "...e um na horizontal não é um passo para baixo");
  HT_STEP(ht_sprite(0, 60, 40, 1), ht_sprite(0, 62, 40, 1));
  each = true;
  for (int x = 64; x < 72; x += 2) { ht_sprite(0, x, 40, 1); ht_run(7); each &= !ht_half.moved; }
  CHECK(each, "um sprite que já anda todo quadro fica como está");
  HT_STEP(ht_sprite(0, 60, 40, 1), ht_sprite(0, 62, 40, 1)); ht_sprite(0, 62, 42, 1); ht_run(7);
  CHECK(!ht_half.moved, "...também se o passo de agora é no outro eixo");
  HT_STEP(ht_sprite(0, 60, 40, 1), ht_sprite(0, 60, 42, 1)); ht_sprite(0, 62, 42, 1); ht_run(7);
  CHECK(!ht_half.moved, "...num e no outro");
  /* ícones que trocam de desenho enquanto andam: a votação é só de quem anda */
  gb_write(&g, 0xFF40, 0); gb_write(&g, 0xFF40, 0x93); memset(g.oam, 0, sizeof g.oam);
  for (int k = 0; k < 6; k++) for (int r = 0; r < 2; r++) ht_body(k * 4 + r * 2, ico_was[k], 40 + k * 16 + r * 8, 2 + k * 4 + r * 2, false);
  for (int i = 0; i < 4; i++) ht_run(7);
  for (int k = 4; k < 6; k++) for (int r = 0; r < 2; r++) ht_body(k * 4 + r * 2, ico_now[k], 40 + k * 16 + r * 8, 2 + (k - 4) * 4 + r * 2, false);
  ht_run(7);
  each = true;
  for (int y = 40; y < 136; y++) each &= ht_wide(ht_img(), y) == 16;
  CHECK(each, "ícones encostados que trocam de desenho e de lugar juntos continuam inteiros");

  /* a rolagem vertical, e a janela por cima dela: a linha da janela tem conta própria */
  memset(g.oam, 0, sizeof g.oam); g.vram[0x1C00 + 32 + 3] = 1; /* a janela tem um tile na segunda fila */
  gb_write(&g, 0xFF4A, 100); gb_write(&g, 0xFF4B, 7); gb_write(&g, 0xFF40, 0xF3);
  for (int i = 0; i < 4; i++) ht_run(0);
  gb_write(&g, 0xFF42, 4); ht_run(0);
  CHECK(ht_half.moved && ht_y(ht_img(), 82) == 14 && ht_y(g.fb, 82) == 12, "a câmera que desce 4 aparece com 2");
  CHECK(ht_wide(ht_img(), 107) == 0 && ht_x(ht_img(), 108) == 24 && ht_wide(ht_img(), 115) == 8 && ht_wide(ht_img(), 116) == 0, "...e a janela, que não rola, fica no lugar");
  gb_write(&g, 0xFF42, 0); gb_write(&g, 0xFF40, 0x93);
  /* a freada da geração 1, cada regra sozinha: ela só existe com um quadro parado depois de um quadrado inteiro */
  { int s = 7;
    memset(g.oam, 0, sizeof g.oam); ht_walk(&s, 0, 4);
    ht_walk(&s, 16, 1); ht_walk(&s, 2, 0);
    CHECK(ht_half.beat == 16, "um quadrado do mapa e um quadro parado: a câmera é a da geração 1");
    ht_walk(&s, 6, 1);
    CHECK(!half_skip(&ht_half), "uma parada no meio do quadrado aparece");
    gb_write(&g, 0xFF40, 0); gb_write(&g, 0xFF40, 0x93); ht_run(s);
    CHECK(!ht_half.beat, "a tela apagada esquece o andar da câmera");
    ht_walk(&s, 0, 4); ht_walk(&s, 16, 3); ht_walk(&s, 2, 0);
    CHECK(!ht_half.beat, "uma parada longa é o jogador que parou, e não a freada");
    ht_walk(&s, 0, 4); ht_walk(&s, 8, 1); ht_walk(&s, 2, 0);
    CHECK(!ht_half.beat, "...nem uma depois de meio quadrado");
    ht_walk(&s, 0, 4); ht_run(s += 100); for (int i = 0; i < 16; i++) ht_run(++s); ht_run(s); ht_walk(&s, 2, 0);
    CHECK(ht_half.beat > 0, "a troca de tela não conta como parte do passo que vem depois dela");
    ht_walk(&s, 0, 4); }

  /* ligado no meio de um quadro: as linhas que faltam não são as dele */
  memset(g.oam, 0, sizeof g.oam); ht_sprite(0, 60, 40, 1);
  for (int i = 0; i < 4; i++) ht_run(0);
  ht_sprite(0, 62, 40, 1); g.half = NULL; g.frame_ready = false;
  while (g.io[0x44] != 70) gb_tick(&g, 1);
  g.half = &ht_half; while (!g.frame_ready) gb_tick(&g, 1);
  CHECK(!ht_half.moved, "um quadro anotado pela metade não tem meio do caminho");
#undef HT_STEP
  g.half = NULL;
}
