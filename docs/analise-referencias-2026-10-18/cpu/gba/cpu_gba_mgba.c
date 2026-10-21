#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba/internal/arm/arm.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/io.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "cpugen_gba.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
/* cpu_gba_mgba ROM THUMB SEMENTE0 N SAIDA PASSOS */
int main(int argc, char **argv) {
  const char *rom = argv[1]; int thumb = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5]; int steps = atoi(argv[6]);
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
  if (!mCoreLoadFile(core, rom)) return 2;
  core->reset(core);
  for (int i = 0; i < 4; i++) core->runFrame(core);
  struct ARMCore *cpu = core->cpu;
  char path[1024]; snprintf(path, sizeof path, "%s/m.bin", out); FILE *f = fopen(path, "wb"); snprintf(path, sizeof path, "%s/mm.bin", out); FILE *fm = fopen(path, "wb"); snprintf(path, sizeof path, "%s/mc.bin", out); FILE *fc = fopen(path, "wb"); struct GBA *gba = core->board;
  static CgProg p;
  for (unsigned s = s0; s < s0 + n; s++) {
    cg_make(&p, s, thumb);
    core->busWrite16(core, 0x04000000, (uint16_t)p.dispcnt);
    if (getenv("CG_DISPON")) {
      uint32_t r = (s * 2654435761u) ^ 0xA5A5; uint32_t dc = (p.dispcnt & 7) | ((r >> 3) & 0x0F00); core->busWrite16(core, 0x04000000, dc);
      for (int bgn = 0; bgn < 4; bgn++) core->busWrite16(core, 0x04000008 + 2 * bgn, ((r >> (8 + bgn)) & 1) ? 0x80 : 0);
      for (int i = 0; i < 64; i++) core->busWrite32(core, 0x03003000 + 4 * i, 0xE1A00000);
      core->writeRegister(core, "cpsr", 0x1F | 0xC0); core->writeRegister(core, "pc", 0x03003000);
      uint16_t v0 = core->busRead16(core, 0x04000006); int g = 0; while (core->busRead16(core, 0x04000006) == v0 && g++ < 5000) { core->writeRegister(core, "pc", 0x03003000); core->step(core); }
      for (uint32_t k = 0; k < (r >> 16) % 1200; k++) { core->writeRegister(core, "pc", 0x03003000); core->step(core); }
    }
    for (int i = 0; i < 0x800; i++) core->busWrite8(core, CG_BASE - 0x400 + i, p.scratch[i]);
    uint32_t pcs = CG_PROG; if (getenv("CG_ROM")) pcs = (getenv("CG_ROMBASE") ? (uint32_t)strtoul(getenv("CG_ROMBASE"), 0, 16) << 24 : 0x08000000u) + 0x1000 + 0x200 * (s - s0); else for (int i = 0; i < 80; i++) core->busWrite32(core, CG_PROG + 4 * i, p.words[i]);
    if (getenv("CG_WAITCNT")) core->busWrite16(core, 0x04000204, strtoul(getenv("CG_WAITCNT"), 0, 16));
    core->writeRegister(core, "cpsr", (int32_t)(p.cpsr | (thumb == 1 ? 0x20 : 0)));
    for (int i = 0; i < 15; i++) { char nm[8]; snprintf(nm, sizeof nm, "r%d", i); core->writeRegister(core, nm, (int32_t)p.r[i]); }
    core->writeRegister(core, "pc", pcs);
    int64_t t0 = mTimingCurrentTime(&gba->timing);
    for (int st = 0; st < steps; st++) {
      core->step(core);
      { uint32_t cc = (uint32_t)(mTimingCurrentTime(&gba->timing) - t0); fwrite(&cc, 4, 1, fc); }
      uint32_t rec[17]; for (int i = 0; i < 15; i++) rec[i] = (uint32_t)cpu->gprs[i];
      rec[15] = (uint32_t)cpu->gprs[15] - (thumb == 1 ? 2 : 4); int32_t cp; core->readRegister(core, "cpsr", &cp); rec[16] = (uint32_t)cp;
      fwrite(rec, 4, 17, f);
    }
    if (thumb == 2) { static const uint32_t rg[5][2] = {{0x02000000, 0x40000}, {0x03000000, 0x8000}, {0x05000000, 0x400}, {0x06000000, 0x18000}, {0x07000000, 0x400}}; uint32_t hs[5]; for (int k = 0; k < 5; k++) { uint32_t h = 2166136261u; for (uint32_t a = 0; a < rg[k][1]; a += 4) h = (h ^ (uint32_t)core->busRead32(core, rg[k][0] + a)) * 16777619u; hs[k] = h; } fwrite(hs, 4, 5, fm); }
  }
  fclose(f); fclose(fm); fclose(fc); return 0;
}
