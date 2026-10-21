#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gb/core.h>
#include <mgba/internal/gb/gb.h>
#include <mgba/internal/sm83/sm83.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "hdgen.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
/* hd_mgba ROM S0 N SAIDA */
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[2]), n = atoi(argv[3]); const char *out = argv[4];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  char path[1024]; snprintf(path, sizeof path, "%s/m.bin", out); FILE *f = fopen(path, "wb");
  static HdCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    hg_make(&c, s);
    struct mCore *core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "gb.model", "CGB"); mCoreConfigSetValue(&core->config, "sgb.model", "CGB"); mCoreConfigSetValue(&core->config, "cgb.model", "CGB");
    mCoreConfigSetValue(&core->config, "cgb.hybridModel", "CGB"); mCoreConfigSetValue(&core->config, "cgb.sgbModel", "CGB");
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
    if (!mCoreLoadFile(core, rom)) return 2;
    core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
    struct SM83Core *cpu = core->cpu; struct GB *gb = core->board;
    core->busWrite8(core, 0xFF40, 0); core->busWrite8(core, 0xFFFF, 0); core->busWrite8(core, 0xFF0F, 0);
    for (int a = 0xC000; a < 0xE000; a++) core->busWrite8(core, a, 0);
    for (int i = 0; i < 0x200; i++) core->busWrite8(core, 0xC000 + i, c.wram[i]);
    for (int i = 0; i < 0x200; i++) core->busWrite8(core, 0xD000 + i, c.wram[(i * 7 + 3) & 0x1FF]);
    core->busWrite8(core, 0xFF4F, 0); for (int a = 0x8000; a < 0xA000; a++) core->busWrite8(core, a, 0);
    core->busWrite8(core, 0xFF4F, 1); for (int a = 0x8000; a < 0xA000; a++) core->busWrite8(core, a, 0); core->busWrite8(core, 0xFF4F, 0);
    for (int i = 0; i < c.nprog; i++) core->busWrite8(core, 0xC800 + i, c.prog[i]);
    core->busWrite8(core, 0xFF40, c.lcdc);
    /* alinha: roda NOPs (WRAM) até o LY pedido */
    for (int i = 0; i < 64; i++) core->busWrite8(core, 0xCF00 + i, 0x00);
    cpu->pc = 0xCF00; cpu->sp = 0xCFE0; gb->memory.ime = 0;
    if (c.lcdc) { int g = 0; while (core->busRead8(core, 0xFF44) != c.ly_wait && g++ < 100000) { cpu->pc = 0xCF00; core->step(core); } }
    cpu->pc = 0xC800;
    int64_t t0 = mTimingCurrentTime(&gb->timing); uint32_t rec[8] = {0};
    int nst = c.nprog + 4;
    for (int st = 0; st < nst; st++) core->step(core);
    rec[0] = (uint32_t)(mTimingCurrentTime(&gb->timing) - t0);
    /* depois: o tempo para mais N NOPs mostra o quanto a CPU ficou parada */
    for (int st = 0; st < c.wait_steps; st++) core->step(core);
    rec[1] = (uint32_t)(mTimingCurrentTime(&gb->timing) - t0);
    rec[2] = core->busRead8(core, 0xFF55);
    uint32_t h0 = 2166136261u, h1 = 2166136261u;
    core->busWrite8(core, 0xFF4F, 0); for (int a = 0x8000; a < 0xA000; a++) h0 = (h0 ^ core->busRead8(core, a)) * 16777619u;
    core->busWrite8(core, 0xFF4F, 1); for (int a = 0x8000; a < 0xA000; a++) h1 = (h1 ^ core->busRead8(core, a)) * 16777619u;
    rec[3] = h0; rec[4] = h1;
    if (getenv("HD_DUMP")) { FILE *fd = fopen(getenv("HD_DUMP"), "wb"); core->busWrite8(core, 0xFF4F, 0); for (int a = 0x8000; a < 0xA000; a++) fputc(core->busRead8(core, a), fd); core->busWrite8(core, 0xFF4F, 1); for (int a = 0x8000; a < 0xA000; a++) fputc(core->busRead8(core, a), fd); fclose(fd); }
    fwrite(rec, 4, 8, f); core->deinit(core); free(buf);
  }
  fclose(f); return 0;
}
