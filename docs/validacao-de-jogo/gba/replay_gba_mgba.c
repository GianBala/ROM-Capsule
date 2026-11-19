/* replay_gba_mgba: estratégia E3 (docs/validacao-de-jogo/README.md), injeção de estado no mGBA, para o GBA.
 * Lê os .state que o nosso motor grava com -DPOKE_STATECAP (systems/gba/src/statecap.h), põe o MESMO estado de vídeo (registradores, paleta, VRAM, OAM) num mGBA que
 * roda uma ROM ociosa (mk_idle.py: idle.gba), roda quadros e compara a imagem com a que o nosso motor desenhou. Vale para toda cena que o jogo percorrer, sem depender
 * de tempo nem de RNG alinhados entre os dois motores.
 *
 * Uso: replay_gba_mgba IDLE.gba ARQ.state... [--limiar 24] [--dump PASTA] [--tudo]
 *   --tudo compara também os quadros "sujos" (algo mudou no meio do quadro: efeito de raster, DMA de HBlank, cópia de gráficos): o resultado deles não vale como prova.
 * Compilar: build_oracle_gba.sh (liga com a libmgba compilada fora do clone, com os MESMOS defines do build.ninja da biblioteca). */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba-util/vfs.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void nolog(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }

typedef struct {
  uint32_t quadro, mudou[4];
  uint8_t io[0x58], pal[0x400], vram[0x18000], oam[0x400], tela[240 * 160 * 3];
} Estado;

static int le(const char *path, Estado *e) {
  FILE *f = fopen(path, "rb");
  if (!f) return 0;
  char mg[8];
  int ok = fread(mg, 1, 8, f) == 8 && !memcmp(mg, "PKGBA1\0\0", 8) && fread(&e->quadro, 4, 1, f) == 1 && fread(e->mudou, 4, 4, f) == 4 && fread(e->io, 1, sizeof e->io, f) == sizeof e->io &&
           fread(e->pal, 1, sizeof e->pal, f) == sizeof e->pal && fread(e->vram, 1, sizeof e->vram, f) == sizeof e->vram && fread(e->oam, 1, sizeof e->oam, f) == sizeof e->oam &&
           fread(e->tela, 1, sizeof e->tela, f) == sizeof e->tela;
  fclose(f);
  return ok;
}

static struct mCore *novo(const char *rom, mColor **buf, unsigned *bw) {
  static struct mLogger lg = {.log = nolog};
  mLogSetDefaultLogger(&lg);
  struct mCore *core = mCoreFind(rom);
  if (!core) return NULL;
  core->init(core);
  mCoreInitConfig(core, NULL);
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
  for (unsigned i = 0; i < 0x58; i += 2) {
    if (i == 4 || i == 6) continue; /* DISPSTAT e VCOUNT não se injetam */
    uint16_t v; memcpy(&v, &e->io[i], 2);
    c->busWrite16(c, 0x04000000 + i, v);
  }
  for (unsigned i = 0; i < 0x400; i += 4) { uint32_t v; memcpy(&v, &e->pal[i], 4); c->busWrite32(c, 0x05000000 + i, v); memcpy(&v, &e->oam[i], 4); c->busWrite32(c, 0x07000000 + i, v); }
  for (unsigned i = 0; i < 0x18000; i += 4) { uint32_t v; memcpy(&v, &e->vram[i], 4); c->busWrite32(c, 0x06000000 + i, v); }
  /* de novo os registradores de vídeo: a escrita da VRAM e da OAM não os muda, mas a ordem garante o último valor (os pontos de referência dos fundos afins recarregam no quadro) */
  for (unsigned i = 0; i < 0x58; i += 2) { if (i == 4 || i == 6) continue; uint16_t v; memcpy(&v, &e->io[i], 2); c->busWrite16(c, 0x04000000 + i, v); }
}

int main(int argc, char **argv) {
  if (argc < 3) { fprintf(stderr, "uso: %s IDLE.gba ARQ.state... [--limiar N] [--dump PASTA] [--tudo]\n", argv[0]); return 2; }
  int lim = 24, tudo = 0, n_ok = 0, n_cmp = 0, n_dif = 0, n_sujo = 0;
  const char *dump = NULL;
  const char *arqs[4096]; int na = 0;
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--limiar")) lim = atoi(argv[++i]); else if (!strcmp(argv[i], "--dump")) dump = argv[++i]; else if (!strcmp(argv[i], "--tudo")) tudo = 1; else if (na < 4096) arqs[na++] = argv[i];
  }
  static Estado e;
  for (int k = 0; k < na; k++) {
    if (!le(arqs[k], &e)) { printf("%s: arquivo inválido\n", arqs[k]); continue; }
    int sujo = e.mudou[0] || e.mudou[1] || e.mudou[2] || e.mudou[3];
    if (sujo && !tudo) { printf("quadro %6u: sujo (mudou: io %u, pal %u, vram %u, oam %u bytes), pulado\n", e.quadro, e.mudou[0], e.mudou[1], e.mudou[2], e.mudou[3]); n_sujo++; continue; }
    mColor *buf = NULL; unsigned bw = 0;
    struct mCore *c = novo(argv[1], &buf, &bw);
    if (!c) { fprintf(stderr, "ROM ociosa inválida\n"); return 2; }
    injeta(c, &e);
    for (int i = 0; i < 3; i++) c->runFrame(c);
    int d = 0;
    for (int p = 0; p < 240 * 160; p++) {
      mColor m = buf[(p / 240) * bw + p % 240];
      int r = m & 255, g = (m >> 8) & 255, b = (m >> 16) & 255;
      const uint8_t *o = &e.tela[p * 3];
      if (abs(r - o[0]) > lim || abs(g - o[1]) > lim || abs(b - o[2]) > lim) d++;
    }
    printf("quadro %6u: %.3f%%%s\n", e.quadro, 100.0 * d / (240 * 160), sujo ? " [sujo]" : "");
    n_cmp++; n_ok++;
    if (d * 1000 > 240 * 160) {
      n_dif++;
      if (dump) {
        char nm[1200]; snprintf(nm, sizeof nm, "%s/dif_%u.ppm", dump, e.quadro);
        FILE *f = fopen(nm, "wb");
        if (f) { fprintf(f, "P6\n480 160\n255\n");
          for (int y = 0; y < 160; y++) { for (int x = 0; x < 240; x++) fwrite(&e.tela[(y * 240 + x) * 3], 1, 3, f);
            for (int x = 0; x < 240; x++) { mColor m = buf[y * bw + x]; fputc(m & 255, f); fputc((m >> 8) & 255, f); fputc((m >> 16) & 255, f); } }
          fclose(f); }
      }
    }
    c->deinit(c);
    free(buf);
  }
  printf("== %d quadros processados, %d comparados, %d com mais de 0,1%% de pixels diferentes; %d sujos pulados\n", n_ok, n_cmp, n_dif, n_sujo);
  return 0;
}
