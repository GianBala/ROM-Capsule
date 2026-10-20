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
#include "gbfuzz.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static struct mCore *core;
static void emit(void *ctx, uint32_t a, uint8_t v) { (void)ctx; core->busWrite8(core, a, v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  const char *model = (fam & G_CGB) ? "CGB" : "DMG";
  for (unsigned s = s0; s < s0 + n; s++) {
    core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "gb.model", model); mCoreConfigSetValue(&core->config, "sgb.model", model); mCoreConfigSetValue(&core->config, "cgb.model", model);
    mCoreConfigSetValue(&core->config, "cgb.hybridModel", model); mCoreConfigSetValue(&core->config, "cgb.sgbModel", model);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
    core->setAudioBufferSize(core, 2048);
    if (!mCoreLoadFile(core, rom)) return 2;
    core->reset(core);
    unsigned w, h; core->currentVideoSize(core, &w, &h);
    for (int i = 0; i < 4; i++) core->runFrame(core);
    gbfuzz(s, fam, emit, NULL);
    core->runFrame(core); core->runFrame(core); core->runFrame(core);
    char p[1024]; snprintf(p, sizeof p, "%s/m_%u.ppm", out, s); FILE *f = fopen(p, "wb"); fprintf(f, "P6\n%u %u\n255\n", w, h);
    for (unsigned y = 0; y < h; y++) for (unsigned x = 0; x < w; x++) { mColor c = buf[y * bw + x]; fputc(c & 0xFF, f); fputc((c >> 8) & 0xFF, f); fputc((c >> 16) & 0xFF, f); }
    fclose(f); core->deinit(core); free(buf);
  }
  return 0;
}
