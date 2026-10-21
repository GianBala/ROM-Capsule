/* it_mgba ROM [--save ARQ] T0 T1: o mesmo do it_ours.c no mGBA (tempo dividido por 2 = ciclos de 4,19 MHz). */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gb/core.h>
#include <mgba/internal/gb/gb.h>
#include <mgba/internal/sm83/sm83.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
int main(int argc, char **argv) {
  const char *rom = argv[1], *save = NULL; int ai = 2; if (argc > 3 && !strcmp(argv[2], "--save")) { save = argv[3]; ai = 4; }
  uint64_t t0 = strtoull(argv[ai], 0, 10), t1 = strtoull(argv[ai + 1], 0, 10);
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  core->setAudioBufferSize(core, 2048);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
  if (!mCoreLoadFile(core, rom)) return 2;
  if (save) { struct VFile *vf = VFileOpen(save, O_CREAT | O_RDWR); if (vf) core->loadSave(core, vf); }
  core->reset(core);
  struct SM83Core *cpu = core->cpu; struct GB *gb = core->board;
  while ((uint64_t)mTimingCurrentTime(&gb->timing) / 2 < t1) {
    uint64_t t = (uint64_t)mTimingCurrentTime(&gb->timing) / 2; uint16_t pc = cpu->pc; uint8_t op = core->busRead8(core, pc);
    core->step(core); struct mAudioBuffer *ab = core->getAudioBuffer(core); if (ab) mAudioBufferClear(ab);
    uint64_t t2 = (uint64_t)mTimingCurrentTime(&gb->timing) / 2;
    if (t >= t0) printf("t=%llu pc=%04X op=%02X mc=%d\n", (unsigned long long)t, pc, op, (int)((t2 - t) / 4));
  }
  return 0;
}
