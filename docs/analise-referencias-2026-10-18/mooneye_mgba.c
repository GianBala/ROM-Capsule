/* mooneye_mgba [--dmg|--cgb] ROM... : roda ROMs de teste Mooneye no mGBA (LD B,B com B,C,D,E,H,L = 3,5,8,13,21,34 = passou) */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba-util/audio-buffer.h>
#include <mgba/gb/core.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
int main(int argc, char **argv) {
  const char *model = "DMG"; int i = 1;
  if (argc > 1 && !strcmp(argv[1], "--cgb")) { model = "CGB"; i++; } else if (argc > 1 && !strcmp(argv[1], "--dmg")) i++;
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  for (; i < argc; i++) {
    struct mCore *core = mCoreFind(argv[i]); if (!core) { printf("%-60s sem núcleo\n", argv[i]); continue; }
    core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "gb.model", model); mCoreConfigSetValue(&core->config, "sgb.model", model); mCoreConfigSetValue(&core->config, "cgb.model", model);
    mCoreConfigSetValue(&core->config, "cgb.hybridModel", model); mCoreConfigSetValue(&core->config, "cgb.sgbModel", model);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
    core->setAudioBufferSize(core, 2048);
    if (!mCoreLoadFile(core, argv[i])) { printf("%-60s não carregou\n", argv[i]); continue; }
    core->reset(core);
    const char *res = "?"; long steps = 0;
    for (; steps < 60000000L; steps++) {
      int32_t pc = 0; core->readRegister(core, "pc", &pc);
      if (core->busRead8(core, (uint32_t)pc) == 0x40) {
        int32_t b, c, d, e, h, l; core->readRegister(core, "b", &b); core->readRegister(core, "c", &c); core->readRegister(core, "d", &d); core->readRegister(core, "e", &e); core->readRegister(core, "h", &h); core->readRegister(core, "l", &l);
        if (b == 3 && c == 5 && d == 8 && e == 13 && h == 21 && l == 34) res = "PASSOU"; else if (b == 0x42) res = "FALHOU"; else res = "FALHOU";
        break;
      }
      core->step(core);
      struct mAudioBuffer *ab = core->getAudioBuffer(core); if (ab && (steps & 0xFFF) == 0) mAudioBufferClear(ab);
    }
    const char *nm = strstr(argv[i], "mooneye-test-suite/"); printf("%s %s\n", nm ? nm + 19 : argv[i], res); fflush(stdout);
    core->deinit(core); free(buf);
  }
  return 0;
}
