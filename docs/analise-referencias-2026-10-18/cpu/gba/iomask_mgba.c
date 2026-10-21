#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
int main(int argc, char **argv) {
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  for (int off = 0; off < 0x400; off += 2) {
    struct mCore *core = mCoreFind(argv[1]); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
    mCoreLoadFile(core, argv[1]); core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
    uint32_t a = 0x04000000 + off;
    if (getenv("PRE_SOUND")) core->busWrite16(core, 0x04000084, 0x80);
    uint16_t r0 = core->busRead16(core, a);
    core->busWrite16(core, a, 0xFFFF); uint16_t rf = core->busRead16(core, a);
    core->busWrite16(core, a, 0x0000); uint16_t rz = core->busRead16(core, a);
    core->busWrite16(core, a, 0x5555); uint16_t r5 = core->busRead16(core, a);
    uint16_t b8 = core->busRead8(core, a) | core->busRead8(core, a + 1) << 8;
    printf("%03X %04X %04X %04X %04X %04X\n", off, r0, rf, rz, r5, b8);
    core->deinit(core); free(buf);
  }
  return 0;
}
