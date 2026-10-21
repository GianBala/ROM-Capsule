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
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
int main(int argc, char **argv) {
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(argv[1]); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
  if (!mCoreLoadFile(core, argv[1])) return 2;
  core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
  struct GBA *gba = core->board; unsigned dispstat = strtoul(argv[2], 0, 16); int steps = atoi(argv[3]);
  core->busWrite16(core, 0x04000000, 0x80); core->busWrite16(core, 0x04000200, 0); core->busWrite16(core, 0x04000208, 0);
  for (int i = 0; i < 256; i++) core->busWrite32(core, 0x03000000 + 4 * i, 0xE1A00000);
  core->busWrite32(core, 0x03000400, 0xEAFFFFFE);
  core->writeRegister(core, "cpsr", 0x1F | 0xC0); core->writeRegister(core, "pc", 0x03000000);
  core->busWrite16(core, 0x04000004, dispstat); core->busWrite16(core, 0x04000202, 0xFFFF);
  /* alinha: roda até o VCOUNT virar 0 */
  int guard = 0; while (core->busRead16(core, 0x04000006) != 0 && guard++ < 400000) { core->writeRegister(core, "pc", 0x03000000); core->step(core); }
  core->busWrite16(core, 0x04000202, 0xFFFF);
  uint32_t last = 0xFFFFFFFF; int64_t t0 = mTimingCurrentTime(&gba->timing);
  for (int st = 0; st < steps; st++) {
    core->writeRegister(core, "pc", 0x03000000); core->step(core);
    uint32_t v = core->busRead16(core, 0x04000006) | (core->busRead16(core, 0x04000004) & 7) << 16 | (core->busRead16(core, 0x04000202) & 0x7) << 20;
    if (v != last) { printf("%d %d %02X %d %X\n", (int)(mTimingCurrentTime(&gba->timing) - t0), v & 0xFFFF, (v >> 16) & 7, 0, (v >> 20) & 7); last = v; }
  }
  return 0;
}
