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
static uint32_t s_;
static uint32_t rnd(void) { s_ ^= s_ << 13; s_ ^= s_ >> 17; s_ ^= s_ << 5; return s_; }
static uint32_t pick(uint32_t n) { return rnd() % n; }
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[2]), n = atoi(argv[3]); const char *out = argv[4];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
  if (!mCoreLoadFile(core, rom)) return 2;
  core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
  char path[1024]; snprintf(path, sizeof path, "%s/m.bin", out); FILE *f = fopen(path, "wb");
  for (unsigned s = s0; s < s0 + n; s++) {
    s_ = s * 2654435761u ^ 0x9E3779B9u; if (!s_) s_ = 1; for (int i = 0; i < 6; i++) rnd();
    for (int t = 0; t < 4; t++) core->busWrite16(core, 0x04000102 + 4 * t, 0);
    core->busWrite16(core, 0x04000000, 0x80); core->busWrite16(core, 0x04000200, 0); core->busWrite16(core, 0x04000202, 0xFFFF); core->busWrite16(core, 0x04000208, 0);
    for (int i = 0; i < 256; i++) core->busWrite32(core, 0x03000000 + 4 * i, 0xE1A00000);
    core->busWrite32(core, 0x03000400, 0xEAFFFFFE);
    core->writeRegister(core, "cpsr", 0x1F | 0xC0); for (int i = 0; i < 15; i++) { char nm[8]; snprintf(nm, sizeof nm, "r%d", i); core->writeRegister(core, nm, 0); }
    core->writeRegister(core, "pc", 0x03000000);
    while ((mTimingCurrentTime(&((struct GBA *)core->board)->timing) & 1023) != 0) { core->writeRegister(core, "pc", 0x03000000); core->step(core); }
    core->writeRegister(core, "pc", 0x03000000);
    uint16_t cnth[4], rel[4];
    for (int t = 0; t < 4; t++) {
      rel[t] = pick(3) == 0 ? 0xFFFF - pick(40) : (uint16_t)rnd();
      cnth[t] = (pick(4)) | (t > 0 && pick(2) ? 4 : 0) | (pick(3) == 0 ? 0x40 : 0) | (pick(5) ? 0x80 : 0);
      core->busWrite16(core, 0x04000100 + 4 * t, rel[t]);
    }
    int order[4] = {0, 1, 2, 3}; for (int i = 3; i > 0; i--) { int j = pick(i + 1); int tmp = order[i]; order[i] = order[j]; order[j] = tmp; }
    for (int k = 0; k < 4; k++) { core->busWrite16(core, 0x04000102 + 4 * order[k], cnth[order[k]]); if (pick(2)) core->step(core); }
    uint32_t total_steps = 60 + pick(200);
    for (uint32_t st = 0; st < total_steps; st++) {
      core->step(core);
      if (st % 20 == 19) {
        uint16_t rec[8]; for (int t = 0; t < 4; t++) rec[t] = core->busRead16(core, 0x04000100 + 4 * t); rec[4] = core->busRead16(core, 0x04000202); rec[5] = rec[6] = rec[7] = 0;
        fwrite(rec, 2, 8, f);
      }
    }
    uint16_t pad[8] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}; fwrite(pad, 2, 8, f);
  }
  fclose(f); return 0;
}
