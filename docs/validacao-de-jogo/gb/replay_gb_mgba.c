/* replay_gb_mgba: estratégia E3 (docs/validacao-de-jogo/README.md), injeção de estado no mGBA, para o Game Boy e o Color.
 * Lê os .state que o nosso motor grava com -DPOKE_STATECAP (systems/gb/src/statecap.h e systems/gbc/src/statecap.h), desliga o LCD de um mGBA que roda uma ROM ociosa
 * (idle_dmg.gb ou idle_cgb.gb, de mk_idle.py), grava a VRAM, a OAM e as paletas, põe os registradores do quadro e liga o LCD; roda quadros e compara a imagem com a que o
 * nosso motor desenhou. Vale para toda cena que o jogo percorrer, sem depender de tempo nem de RNG alinhados entre os dois motores.
 *
 * Uso: replay_gb_mgba IDLE.gb ARQ.state... [--limiar 24] [--dump PASTA] [--tudo]
 *   o motor do Game Boy original sai COLORIDO pelo nosso motor (paleta do Color para jogos de DMG): grave os estados com POKE_DMG_GRAY=1 para comparar com o mGBA em cinza.
 *   --tudo compara também os quadros "sujos" (algo mudou no meio do quadro: efeito de raster, escrita no STAT/SCX por linha): o resultado deles não vale como prova.
 * Limite: o mGBA recomeça o LCD na linha 0 com o contador interno da janela zerado, o que é o estado do começo de um quadro; mas a fase de pontos dentro das linhas
 * e a posição do contador de DIV/timer não são reproduzidas (não afetam a imagem, salvo efeitos de raster, que o "sujo" já separa). */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gb/core.h>
#include <mgba-util/vfs.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void nolog(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }

typedef struct {
  uint32_t quadro, cgb, tv, mudou[4];
  uint8_t io[0x80], vram[0x4000], oam[0xA0], pal[130], tela[160 * 144 * 3];
} Estado;

static int le(const char *path, Estado *e) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  char mg[8];
  int ok = fread(mg, 1, 8, f) == 8 && !memcmp(mg, "PKGB1\0\0\0", 8) && fread(&e->quadro, 4, 1, f) == 1 && fread(&e->cgb, 4, 1, f) == 1 && fread(&e->tv, 4, 1, f) == 1 &&
           fread(e->mudou, 4, 4, f) == 4 && e->tv <= sizeof e->vram && fread(e->io, 1, sizeof e->io, f) == sizeof e->io && fread(e->vram, 1, e->tv, f) == e->tv &&
           fread(e->oam, 1, sizeof e->oam, f) == sizeof e->oam && fread(e->pal, 1, sizeof e->pal, f) == sizeof e->pal && fread(e->tela, 1, sizeof e->tela, f) == sizeof e->tela;
  fclose(f);
  return ok;
}

static struct mCore *novo(const char *rom, mColor **buf, unsigned *bw, int cgb) {
  static struct mLogger lg = {.log = nolog};
  mLogSetDefaultLogger(&lg);
  struct mCore *core = mCoreFind(rom);
  if (!core) return NULL;
  core->init(core);
  mCoreInitConfig(core, NULL);
  if (!cgb) { const char *k[] = {"gb.model", "sgb.model", "cgb.model", "cgb.hybridModel", "cgb.sgbModel"}; for (int i = 0; i < 5; i++) mCoreConfigSetValue(&core->config, k[i], "DMG"); }
  mCoreConfigSetValue(&core->config, "useBios", "0");
  mCoreConfigSetValue(&core->config, "skipBios", "1");
  mCoreLoadConfig(core);
  unsigned h; core->baseVideoSize(core, bw, &h);
  *buf = calloc((size_t)*bw * h, sizeof(mColor));
  core->setVideoBuffer(core, *buf, *bw);
  if (!mCoreLoadFile(core, rom)) return NULL;
  core->reset(core);
  for (int i = 0; i < 4; i++) core->runFrame(core);
  return core;
}

static void injeta(struct mCore *c, const Estado *e) {
  c->busWrite8(c, 0xFF40, 0);                                   /* LCD desligado: VRAM e OAM livres */
  if (e->cgb) {
    for (int b = 0; b < 2 && (unsigned)(b + 1) * 0x2000 <= e->tv; b++) {
      c->busWrite8(c, 0xFF4F, (uint8_t)b);
      for (unsigned i = 0; i < 0x2000; i++) c->busWrite8(c, 0x8000 + i, e->vram[b * 0x2000 + i]);
    }
    c->busWrite8(c, 0xFF4F, e->io[0x4F] & 1);
  } else for (unsigned i = 0; i < 0x2000; i++) c->busWrite8(c, 0x8000 + i, e->vram[i]);
  for (unsigned i = 0; i < 0xA0; i++) c->busWrite8(c, 0xFE00 + i, e->oam[i]);
  if (e->cgb) {                                                 /* paletas do Color pelos registradores de índice com incremento automático */
    c->busWrite8(c, 0xFF68, 0x80); for (int i = 0; i < 64; i++) c->busWrite8(c, 0xFF69, e->pal[i]);
    c->busWrite8(c, 0xFF6A, 0x80); for (int i = 0; i < 64; i++) c->busWrite8(c, 0xFF6B, e->pal[64 + i]);
    c->busWrite8(c, 0xFF68, e->pal[128] & 0x3F); c->busWrite8(c, 0xFF6A, e->pal[129] & 0x3F);
  }
  static const unsigned regs[] = {0xFF42, 0xFF43, 0xFF45, 0xFF47, 0xFF48, 0xFF49, 0xFF4A, 0xFF4B, 0xFF41};
  for (unsigned k = 0; k < sizeof regs / sizeof *regs; k++) c->busWrite8(c, regs[k], e->io[regs[k] - 0xFF00]);
  if (e->cgb) c->busWrite8(c, 0xFF6C, e->io[0x6C]);             /* OPRI: ordem de prioridade dos objetos */
  c->busWrite8(c, 0xFF40, e->io[0x40]);                         /* por último: liga o LCD (o quadro recomeça na linha 0) */
}

int main(int argc, char **argv) {
  if (argc < 3) { fprintf(stderr, "uso: %s IDLE.gb ARQ.state... [--limiar N] [--dump PASTA] [--tudo]\n", argv[0]); return 2; }
  int lim = 24, tudo = 0, n_ok = 0, n_cmp = 0, n_dif = 0, n_sujo = 0;
  const char *dump = NULL, *idle_cgb = NULL;
  const char *arqs[4096]; int na = 0;
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--limiar")) lim = atoi(argv[++i]); else if (!strcmp(argv[i], "--dump")) dump = argv[++i]; else if (!strcmp(argv[i], "--tudo")) tudo = 1;
    else if (!strcmp(argv[i], "--idle-cgb")) idle_cgb = argv[++i]; else if (na < 4096) arqs[na++] = argv[i];
  }
  static Estado e;
  for (int k = 0; k < na; k++) {
    if (!le(arqs[k], &e)) { printf("%s: arquivo inválido\n", arqs[k]); continue; }
    int sujo = e.mudou[0] || e.mudou[1] || e.mudou[2] || e.mudou[3];
    if (sujo && !tudo) { printf("quadro %6u: sujo (mudou: io %u, vram %u, oam %u, pal %u bytes), pulado\n", e.quadro, e.mudou[0], e.mudou[1], e.mudou[2], e.mudou[3]); n_sujo++; continue; }
    mColor *buf = NULL; unsigned bw = 0;
    struct mCore *c = novo(e.cgb && idle_cgb ? idle_cgb : argv[1], &buf, &bw, e.cgb);
    if (!c) { fprintf(stderr, "ROM ociosa inválida\n"); return 2; }
    injeta(c, &e);
    for (int i = 0; i < 4; i++) c->runFrame(c);
    unsigned w, h; c->currentVideoSize(c, &w, &h);
    int d = 0;
    for (int p = 0; p < 160 * 144; p++) {
      mColor m = buf[(p / 160) * bw + p % 160];
      int r = m & 255, g = (m >> 8) & 255, b = (m >> 16) & 255;
      const uint8_t *o = &e.tela[p * 3];
      if (abs(r - o[0]) > lim || abs(g - o[1]) > lim || abs(b - o[2]) > lim) d++;
    }
    printf("quadro %6u: %.3f%%%s\n", e.quadro, 100.0 * d / (160 * 144), sujo ? " [sujo]" : "");
    n_cmp++; n_ok++;
    if (d * 1000 > 160 * 144) {
      n_dif++;
      if (dump) {
        char nm[1200]; snprintf(nm, sizeof nm, "%s/dif_%u.ppm", dump, e.quadro);
        FILE *f = fopen(nm, "wb");
        if (f) { fprintf(f, "P6\n320 144\n255\n");
          for (int y = 0; y < 144; y++) { for (int x = 0; x < 160; x++) fwrite(&e.tela[(y * 160 + x) * 3], 1, 3, f);
            for (int x = 0; x < 160; x++) { mColor m = buf[y * bw + x]; fputc(m & 255, f); fputc((m >> 8) & 255, f); fputc((m >> 16) & 255, f); } }
          fclose(f); }
      }
    }
    c->deinit(c);
    free(buf);
  }
  printf("== %d quadros processados, %d comparados, %d com mais de 0,1%% de pixels diferentes; %d sujos pulados\n", n_ok, n_cmp, n_dif, n_sujo);
  return 0;
}
