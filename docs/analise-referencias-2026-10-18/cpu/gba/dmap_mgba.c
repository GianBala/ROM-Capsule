#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/arm/arm.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "dmap.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[2]), n = atoi(argv[3]); const char *out = argv[4];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
  if (!mCoreLoadFile(core, rom)) return 2;
  core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
  struct GBA *gba = core->board; struct ARMCore *cpu = core->cpu;
  char path[1024]; snprintf(path, sizeof path, "%s/m.bin", out); FILE *f = fopen(path, "wb");
    for (unsigned s = s0; s < s0 + n; s++) {
    DmapCase c; dmap_make(&c, s);
    for (int ch = 0; ch < 4; ch++) core->busWrite16(core, 0x040000BA + 12 * ch, 0);
    core->busWrite16(core, 0x04000000, 0x0000); core->busWrite16(core, 0x04000200, 0); core->busWrite16(core, 0x04000202, 0xFFFF); core->busWrite16(core, 0x04000208, 0);
    for (int i = 0; i < 0x4000; i++) { core->busWrite32(core, 0x02000000 + 4 * i, 0x10000 + i); core->busWrite32(core, 0x03001000 + 4 * i % 0x2000, 0xA0000 + i); }
    for (int i = 0; i < 0x4000; i++) core->busWrite32(core, 0x02020000 + 4 * i, 0);
    for (int i = 0; i < 0x400; i++) core->busWrite32(core, 0x03004000 + 4 * i, 0);
    for (int i = 0; i < 64; i++) core->busWrite32(core, 0x03000000 + 4 * i, 0xE1A00000);
    core->busWrite32(core, 0x03000100, 0xEAFFFFFE);
    core->writeRegister(core, "cpsr", 0x1F | 0xC0); for (int i = 0; i < 15; i++) { char nm[8]; snprintf(nm, sizeof nm, "r%d", i); core->writeRegister(core, nm, 0); }
    core->writeRegister(core, "pc", 0x03000000);
    for (int guard = 0; guard < 400000 && core->busRead16(core, 0x04000006) != 10; guard++) { core->step(core); if (core->readRegister) {} uint32_t pc; core->readRegister(core, "pc", &pc); if (pc >= 0x03000100) core->writeRegister(core, "pc", 0x03000000); } /* alinha a fase: começa quando VCOUNT chega a 10 */
    core->busWrite16(core, 0x04000102, 0); core->busWrite16(core, 0x04000100, 0); core->busWrite16(core, 0x04000102, 0x80); /* temporizador 0 conta ciclos desde o começo */
    core->busWrite32(core, 0x040000B0, 0x03001000); core->busWrite32(core, 0x040000B4, 0x03004000); core->busWrite16(core, 0x040000B8, 1); core->busWrite16(core, 0x040000BA, (c.trig0 ? (0x8000 | 0x0200 | 0x0400 | (c.trig0 << 12)) : 0));
    core->busWrite32(core, 0x040000D4, 0x02000000); core->busWrite32(core, 0x040000D8, 0x02020000); core->busWrite16(core, 0x040000DC, c.n3 & 0xFFFF); core->busWrite16(core, 0x040000DE, 0x8000 | 0x0400);
    for (uint32_t st = 0; st < c.steps; st++) core->step(core);
    uint32_t rec[8]; memset(rec, 0, sizeof rec); rec[3] = core->busRead16(core, 0x04000100);
    for (int i = 0; i < 0x400; i++) if (core->busRead32(core, 0x03004000 + 4 * i)) rec[0]++;
    uint32_t hh = 2166136261u; for (int i = 0; i < 0x4000; i++) hh = (hh ^ (uint32_t)core->busRead32(core, 0x02020000 + 4 * i)) * 16777619u; rec[1] = hh;
    uint32_t last = 0; for (int i = 0; i < 0x400; i++) if (core->busRead32(core, 0x03004000 + 4 * i)) last = i + 1; rec[2] = last;
    fwrite(rec, 4, 8, f);
  }
  fclose(f); return 0;
}
