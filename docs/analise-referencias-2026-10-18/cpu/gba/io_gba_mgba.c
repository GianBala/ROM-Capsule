#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include "iofuzz_gba.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static struct mCore *core;
static void emit(void *c, uint32_t a, int sz, uint32_t v) { (void)c; if (sz == 4) core->busWrite32(core, a, v); else if (sz == 2) core->busWrite16(core, a, (uint16_t)v); else core->busWrite8(core, a, (uint8_t)v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; unsigned s0 = atoi(argv[2]), n = atoi(argv[3]); const char *out = argv[4];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  FILE *f = fopen(out, "wb");
  for (unsigned s = s0; s < s0 + n; s++) {
    core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
    mCoreLoadFile(core, rom); core->reset(core);
    for (int i = 0; i < 4; i++) core->runFrame(core);
    iofuzz(s, emit, NULL);
    core->runFrame(core);
    uint16_t rb[0x200]; for (int i = 0; i < 0x200; i++) rb[i] = (uint16_t)core->busRead16(core, 0x04000000 + 2 * i);
    fwrite(rb, 2, 0x200, f);
    core->deinit(core); free(buf);
  }
  fclose(f); return 0;
}
