#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gb/core.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
int main(int argc, char **argv) {
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(argv[1]); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "gb.model", argv[2]); mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
  mCoreLoadFile(core, argv[1]); core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
  printf("RAM desligada: A000=%02X A001=%02X BFFF=%02X\n", core->busRead8(core, 0xA000), core->busRead8(core, 0xA001), core->busRead8(core, 0xBFFF));
  core->busWrite8(core, 0x0000, 0x0A);
  printf("RAM ligada: A000=%02X A001=%02X BFFF=%02X\n", core->busRead8(core, 0xA000), core->busRead8(core, 0xA001), core->busRead8(core, 0xBFFF));
  core->busWrite8(core, 0xA000, 0x55); printf("depois de escrever 55: %02X\n", core->busRead8(core, 0xA000));
  core->busWrite8(core, 0x0000, 0x00); printf("desligada de novo: %02X\n", core->busRead8(core, 0xA000));
  core->busWrite8(core, 0x0000, 0x0A); core->busWrite8(core, 0x4000, 0x08); printf("RTC seg (banco 8): %02X\n", core->busRead8(core, 0xA000));
  return 0;
}
