#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba-util/audio-buffer.h>
#include <mgba/gba/core.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "afuzz.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static struct mCore *core;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) core->busWrite32(core, a, v); else if (sz == 2) core->busWrite16(core, a, (uint16_t)v); else core->busWrite8(core, a, (uint8_t)v); }
/* afuzz_mgba ROM FAM SEMENTE0 N SAIDA FRAMES: grava m_<semente>.raw (s16 estéreo) com os últimos FRAMES quadros */
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5]; int nf = atoi(argv[6]);
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  for (unsigned s = s0; s < s0 + n; s++) {
    core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreConfigSetValue(&core->config, "volume", "256"); mCoreLoadConfig(core);
    unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
    core->setAudioBufferSize(core, 4096);
    if (!mCoreLoadFile(core, rom)) return 2;
    core->reset(core);
    struct mAudioBuffer *ab = core->getAudioBuffer(core);
    for (int i = 0; i < 4; i++) { core->runFrame(core); mAudioBufferClear(ab); }
    if (s == s0) fprintf(stderr, "AUDIO_RATE=%u\n", core->audioSampleRate(core));
    afuzz(s, fam, emit, NULL);
    core->runFrame(core); mAudioBufferClear(ab);
    char p[1024]; snprintf(p, sizeof p, "%s/m_%u.raw", out, s); FILE *f = fopen(p, "wb");
    for (int i = 0; i < nf; i++) { core->runFrame(core); static int16_t tmp[8192]; size_t av; while ((av = mAudioBufferAvailable(ab)) > 0) { size_t k = av > 4096 ? 4096 : av; mAudioBufferRead(ab, tmp, k); fwrite(tmp, 4, k, f); } }
    fclose(f); core->deinit(core); free(buf);
  }
  return 0;
}
