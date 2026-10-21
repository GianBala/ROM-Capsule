#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba/internal/arm/arm.h>
#include <mgba/internal/gba/gba.h>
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
  struct GBA *gba = core->board;
  static const uint16_t DC[] = {0x0100, 0x0F00, 0x0101, 0x0501, 0x0402, 0x0C02, 0x0403};
  static const uint32_t IN[] = {0xE5910000, 0xE1D100B0, 0xE5D10000};
  for (unsigned di = 0; di < 7; di++) for (unsigned ii = 0; ii < 3; ii++) for (int ph = 0; ph < 40; ph++) {
    core->busWrite16(core, 0x04000000, DC[di]); core->busWrite16(core, 0x04000008, 0x80); core->busWrite16(core, 0x0400000A, 0);
    for (int i = 0; i < 64; i++) core->busWrite32(core, 0x03003000 + 4 * i, 0xE1A00000);
    core->busWrite32(core, 0x03000000, IN[ii]);
    core->writeRegister(core, "cpsr", 0x1F | 0xC0); core->writeRegister(core, "pc", 0x03003000);
    uint16_t v0 = core->busRead16(core, 0x04000006); while (core->busRead16(core, 0x04000006) == v0) { core->writeRegister(core, "pc", 0x03003000); core->step(core); }
    for (int k = 0; k < ph; k++) { core->writeRegister(core, "pc", 0x03003000); core->step(core); }
    core->writeRegister(core, "r1", 0x06000100); core->writeRegister(core, "pc", 0x03000000);
    int64_t t0 = mTimingCurrentTime(&gba->timing); core->step(core);
    printf("dispcnt=%04X instr=%08X fase=%d ciclos=%d\n", DC[di], IN[ii], ph, (int)(mTimingCurrentTime(&gba->timing) - t0));
  }
  return 0;
}
