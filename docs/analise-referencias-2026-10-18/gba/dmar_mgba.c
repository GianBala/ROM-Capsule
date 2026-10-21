/* dmar_mgba ROM FAMÍLIA SEMENTE0 N SAÍDA: o mesmo do dmar_ours.c no mGBA; grava SAÍDA/m_<semente>.ppm. */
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
#include "ppufuzz.h"
#include "dmarast.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static struct mCore *core;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) core->busWrite32(core, a, v); else if (sz == 2) core->busWrite16(core, a, (uint16_t)v); else core->busWrite8(core, a, (uint8_t)v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  for (unsigned s = s0; s < s0 + n; s++) {
    core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
    core->setAudioBufferSize(core, 2048);
    if (!mCoreLoadFile(core, rom)) return 2;
    core->reset(core);
    for (int i = 0; i < 4; i++) core->runFrame(core);
    ppufuzz(s, fam, emit, NULL);
    for (int i = 0; i < 2; i++) core->runFrame(core);
    dmarast(emit, NULL);
    core->runFrame(core);
    char p[1024]; snprintf(p, sizeof p, "%s/m_%u.ppm", out, s); FILE *f = fopen(p, "wb"); fprintf(f, "P6\n%u %u\n255\n", w, h);
    for (unsigned i = 0; i < w * h; i++) { mColor c = buf[i]; fputc(c & 0xFF, f); fputc((c >> 8) & 0xFF, f); fputc((c >> 16) & 0xFF, f); }
    fclose(f); core->deinit(core); free(buf);
  }
  return 0;
}
