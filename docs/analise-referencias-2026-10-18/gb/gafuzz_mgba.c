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
#include "gafuzz.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static struct mCore *core;
static void emit(void *ctx, uint32_t a, uint8_t v) { (void)ctx; core->busWrite8(core, a, v); }
/* gafuzz_mgba ROM FAM SAIDA.raw FRAMES MODELO */
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); const char *out = argv[3]; int nf = atoi(argv[4]); const char *model = argv[5];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "gb.model", model); mCoreConfigSetValue(&core->config, "sgb.model", model); mCoreConfigSetValue(&core->config, "cgb.model", model);
  mCoreConfigSetValue(&core->config, "cgb.hybridModel", model); mCoreConfigSetValue(&core->config, "cgb.sgbModel", model);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreConfigSetValue(&core->config, "volume", "256"); mCoreLoadConfig(core);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
  core->setAudioBufferSize(core, 4096);
  if (!mCoreLoadFile(core, rom)) return 2;
  core->reset(core);
  struct mAudioBuffer *ab = core->getAudioBuffer(core);
  fprintf(stderr, "AUDIO_RATE=%u\n", core->audioSampleRate(core));
  for (int i = 0; i < 4; i++) { core->runFrame(core); mAudioBufferClear(ab); }
  gafuzz(fam, emit, NULL);
  core->runFrame(core); mAudioBufferClear(ab);
  FILE *f = fopen(out, "wb");
  for (int i = 0; i < nf; i++) { core->runFrame(core); static int16_t tmp[8192]; size_t av; while ((av = mAudioBufferAvailable(ab)) > 0) { size_t k = av > 4096 ? 4096 : av; mAudioBufferRead(ab, tmp, k); fwrite(tmp, 4, k, f); } }
  fclose(f); return 0;
}
