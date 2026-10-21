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
#include "dmagen.h"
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
  static DmaCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    dg_make(&c, s);
    for (int ch = 0; ch < 4; ch++) core->busWrite16(core, 0x040000BA + 12 * ch, 0);
    core->busWrite16(core, 0x04000000, 0x80); core->busWrite16(core, 0x04000200, 0); core->busWrite16(core, 0x04000202, 0xFFFF); core->busWrite16(core, 0x04000208, 0);
    core->busWrite16(core, 0x04000204, c.waitcnt);
    /* memória preenchida: EWRAM 0x3000, IWRAM 0x3000 (o programa de NOPs fica no fim), PAL, VRAM, OAM com o mesmo conteúdo */
    for (int i = 0; i < 0x3000; i++) { core->busWrite8(core, 0x02000000 + i, c.mem[i]); core->busWrite8(core, 0x03001000 + i, c.mem[(i + 7) % 0x3000]); core->busWrite8(core, 0x06000000 + i, c.mem[(i + 13) % 0x3000]); }
    for (int i = 0; i < 0x400; i++) { core->busWrite8(core, 0x05000000 + i, c.mem[(i + 3) % 0x3000]); if (!(i & 1)) core->busWrite16(core, 0x07000000 + i, c.mem[(i + 5) % 0x3000] | c.mem[(i + 6) % 0x3000] << 8); }
    for (int i = 0; i < 64; i++) core->busWrite32(core, 0x03000000 + 4 * i, 0xE1A00000); /* nop (mov r0, r0) */
    core->busWrite32(core, 0x03000100, 0xEAFFFFFE);
    core->writeRegister(core, "cpsr", 0x1F | 0xC0); for (int i = 0; i < 15; i++) { char nm[8]; snprintf(nm, sizeof nm, "r%d", i); core->writeRegister(core, nm, 0); }
    core->writeRegister(core, "pc", 0x03000000);
    uint32_t base = 0x040000B0 + 12 * c.ch;
    core->busWrite32(core, base, c.sad); core->busWrite32(core, base + 4, c.dad); core->busWrite16(core, base + 8, c.cnt);
    int64_t t0 = mTimingCurrentTime(&gba->timing);
    core->busWrite16(core, base + 10, c.ctl);
    for (uint32_t st = 0; st < c.nop_steps; st++) core->step(core);
    uint32_t rec[24]; memset(rec, 0, sizeof rec);
    rec[0] = (uint32_t)(mTimingCurrentTime(&gba->timing) - t0);
    rec[1] = core->busRead16(core, 0x04000202);
    for (int k = 0; k < 4; k++) { rec[2 + k * 3] = core->busRead32(core, 0x040000B0 + 12 * k); rec[3 + k * 3] = core->busRead32(core, 0x040000B4 + 12 * k); rec[4 + k * 3] = core->busRead16(core, 0x040000BA + 12 * k); }
    static const uint32_t rg[5][2] = {{0x02000000, 0x3000}, {0x03001000, 0x3000}, {0x05000000, 0x400}, {0x06000000, 0x3000}, {0x07000000, 0x400}};
    for (int k = 0; k < 5; k++) { uint32_t hh = 2166136261u; for (uint32_t a = 0; a < rg[k][1]; a += 4) hh = (hh ^ (uint32_t)core->busRead32(core, rg[k][0] + a)) * 16777619u; rec[14 + k] = hh; }
    fwrite(rec, 4, 24, f);
    if (getenv("DMA_DUMP")) { FILE *fd = fopen(getenv("DMA_DUMP"), "wb"); static uint8_t d8[0x3000 * 3 + 0x800]; for (int i = 0; i < 0x3000; i++) { d8[i] = core->busRead8(core, 0x06000000 + i); d8[0x3000 + i] = core->busRead8(core, 0x02000000 + i); d8[0x6000 + i] = core->busRead8(core, 0x03001000 + i); } for (int i = 0; i < 0x400; i++) { d8[0x9000 + i] = core->busRead8(core, 0x05000000 + i); d8[0x9400 + i] = core->busRead8(core, 0x07000000 + i); } fwrite(d8, 1, sizeof d8, fd); fclose(fd); }
  }
  fclose(f); return 0;
}
