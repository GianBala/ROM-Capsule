#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba/internal/arm/arm.h>
#include <mgba/internal/gba/gba.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "swigen.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
/* swi_gba_mgba ROM SWI(-1=sorteado) SEMENTE0 N SAIDA */
int main(int argc, char **argv) {
  const char *rom = argv[1]; int which = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
  if (!mCoreLoadFile(core, rom)) return 2;
  core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
  char path[1024]; snprintf(path, sizeof path, "%s/m.bin", out); FILE *f = fopen(path, "wb"); snprintf(path, sizeof path, "%s/mc.bin", out); FILE *fc = fopen(path, "wb"); struct GBA *gba = core->board;
  static SwiCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    sg_make(&c, s, which);
    for (int i = 0; i < 0x400; i++) { core->busWrite8(core, SRC + i, c.src[i]); core->busWrite8(core, DST + i, c.dst0[i]); }
    for (int i = 0; i < 0x100; i++) core->busWrite8(core, SRC2 + i, c.src2[i]);
    uint32_t entry = 0x03000000, endpc = 0x03000004; int th = 0; if (getenv("SWI_ROM")) { th = getenv("SWI_THUMB") != 0; entry = 0x08001000 + 0x20 * c.swi + (th ? 0x10 : 0); endpc = entry + (th ? 2 : 4); if (getenv("SWI_WAITCNT")) core->busWrite16(core, 0x04000204, strtoul(getenv("SWI_WAITCNT"), 0, 16)); } else { core->busWrite32(core, 0x03000000, 0xEF000000u | ((uint32_t)c.swi << 16)); core->busWrite32(core, 0x03000004, 0xEAFFFFFE); }
    core->writeRegister(core, "cpsr", 0x1F | 0xC0 | (th ? 0x20 : 0));
    for (int i = 0; i < 4; i++) { char nm[8]; snprintf(nm, sizeof nm, "r%d", i); core->writeRegister(core, nm, (int32_t)c.r[i]); }
    core->writeRegister(core, "pc", entry);
    int64_t t0 = mTimingCurrentTime(&gba->timing);
    core->step(core); for (int st = 0; st < 2000000 && (uint32_t)(((struct ARMCore *)core->cpu)->gprs[15]) - (th ? 2 : 4) != endpc; st++) core->step(core);
    { uint32_t cc = (uint32_t)(mTimingCurrentTime(&gba->timing) - t0); fwrite(&cc, 4, 1, fc); }
    uint32_t rec[6]; for (int i = 0; i < 4; i++) { char nm[8]; snprintf(nm, sizeof nm, "r%d", i); int32_t v; core->readRegister(core, nm, &v); rec[i] = (uint32_t)v; }
    uint32_t h1 = 2166136261u; for (int i = 0; i < 0x400; i += 4) h1 = (h1 ^ (uint32_t)core->busRead32(core, DST + i)) * 16777619u; rec[4] = h1;
    uint32_t h2 = 2166136261u; for (int i = 0; i < 0x400; i += 4) h2 = (h2 ^ (uint32_t)core->busRead32(core, SRC + i)) * 16777619u; rec[5] = h2;
    fwrite(rec, 4, 6, f); { uint8_t d[0x400]; for (int i = 0; i < 0x400; i++) d[i] = core->busRead8(core, DST + i); fwrite(d, 1, 0x400, f); }
  }
  fclose(f); fclose(fc); return 0;
}
