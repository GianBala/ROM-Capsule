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
  struct GBA *gba = core->board; struct ARMCore *cpu = core->cpu;
  core->busWrite32(core, 0x03000000, 0xEAFFFFFE); core->busWrite32(core, 0x03000100, 0xEAFFFFFE); core->busWrite32(core, 0x03007FFC, 0x03000100);
  core->busWrite16(core, 0x04000000, 0x80); core->busWrite16(core, 0x04000204, strtoul(argv[2], 0, 16));
  core->busWrite16(core, 0x04000200, 0x0008); core->busWrite16(core, 0x04000208, 1);
  core->writeRegister(core, "cpsr", 0x1F); for (int i = 0; i < 15; i++) { char nm[8]; snprintf(nm, sizeof nm, "r%d", i); core->writeRegister(core, nm, 0); }
  core->writeRegister(core, "pc", 0x03000000);
  core->busWrite16(core, 0x04000100, 0xFFF0); core->busWrite16(core, 0x04000102, 0xC0);
  int64_t t0 = mTimingCurrentTime(&gba->timing), last = t0; int started = 0;
  for (int st = 0; st < 3000; st++) {
    uint32_t pc = (uint32_t)cpu->gprs[15] - (cpu->executionMode == MODE_THUMB ? 2 : 4);
    int32_t cp; core->readRegister(core, "cpsr", &cp);
    core->step(core);
    int64_t now = mTimingCurrentTime(&gba->timing);
    uint32_t npc = (uint32_t)cpu->gprs[15] - (cpu->executionMode == MODE_THUMB ? 2 : 4);
    int32_t cp2; core->readRegister(core, "cpsr", &cp2);
    if ((cp2 & 0x1F) != 0x1F) started = 1;
    if (started) printf("pc=%08X -> %08X cpsr=%08X dt=%d total=%d\n", pc, npc, cp2, (int)(now - last), (int)(now - t0));
    last = now;
    if (npc == 0x03000100 && started) break;
  }
  return 0;
}
