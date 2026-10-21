/* rast_mgba ROM FAMÍLIA SEMENTE0 N SAÍDA: o mesmo do rast_ours.c no mGBA; grava SAÍDA/m_<semente>.ppm. Mesmas variáveis (RASA, RASK, RASM, RASC, RASX, RASWORD). */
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
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/gba/renderers/video-software.h>
#include "ppufuzz.h"
#include "rastprog.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static struct mCore *core;
static void (*orig_draw)(struct GBAVideoRenderer *, int);
static int trace;
/* RASTRACE=1: imprime o ponto de referência de BG2, o DISPCNT e os contadores de habilitação dos fundos antes de cada linha do último quadro */
static void wrap_draw(struct GBAVideoRenderer *r, int y) { if (trace) { struct GBAVideoSoftwareRenderer *s = (struct GBAVideoSoftwareRenderer *)r; fprintf(stderr, "T %d %d %d dispcnt=%04x enabled=%d,%d,%d,%d\n", y, (int)s->bg[2].sx, (int)s->bg[2].sy, (unsigned)s->dispcnt, (int)s->bg[0].enabled, (int)s->bg[1].enabled, (int)s->bg[2].enabled, (int)s->bg[3].enabled); } orig_draw(r, y); }
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) core->busWrite32(core, a, v); else if (sz == 2) core->busWrite16(core, a, (uint16_t)v); else core->busWrite8(core, a, (uint8_t)v); }
int main(int argc, char **argv) {
  const char *rom = argv[1]; int fam = atoi(argv[2]); unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5];
  uint32_t addr = getenv("RASA") ? strtoul(getenv("RASA"), 0, 16) : 0x04000010, k = getenv("RASK") ? atoi(getenv("RASK")) : 4, x = getenv("RASX") ? atoi(getenv("RASX")) : 0;
  uint32_t m = getenv("RASM") ? strtoul(getenv("RASM"), 0, 0) : 0xFFFFFFFFu, c0 = getenv("RASC") ? strtoul(getenv("RASC"), 0, 0) : 0;
  uint32_t code[64]; int nw = rast_prog(code, getenv("RASWORD") ? RAST_WORD : 0);
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  for (unsigned s = s0; s < s0 + n; s++) {
    core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
    core->setAudioBufferSize(core, 2048);
    if (!mCoreLoadFile(core, rom)) return 2;
    core->reset(core);
    { struct GBA *gba = core->board; orig_draw = gba->video.renderer->drawScanline; gba->video.renderer->drawScanline = wrap_draw; }
    for (int i = 0; i < 4; i++) core->runFrame(core);
    ppufuzz(s, fam, emit, NULL);
    for (int i = 0; i < 16; i++) core->busWrite32(core, 0x03000000 + 4 * i, 0xE1A00000); /* trenó de NOPs: partir 'ph' ciclos mais cedo muda a fase do laço em relação à linha */
    for (int i = 0; i < nw; i++) core->busWrite32(core, 0x03000040 + 4 * i, code[i]);
    core->busWrite32(core, RAST_PARAMS, addr); core->busWrite32(core, RAST_PARAMS + 4, k); core->busWrite32(core, RAST_PARAMS + 8, x);
    core->busWrite32(core, RAST_PARAMS + 12, m); core->busWrite32(core, RAST_PARAMS + 16, c0);
    core->writeRegister(core, "cpsr", 0x1F | 0xC0); for (int i = 0; i < 15; i++) { char nm[8]; snprintf(nm, sizeof nm, "r%d", i); core->writeRegister(core, nm, 0); }
    core->writeRegister(core, "pc", 0x03000040 - 4 * (getenv("RASPH_M") ? atoi(getenv("RASPH_M")) : 0));
    for (int i = 0; i < 3; i++) { trace = getenv("RASTRACE") && i == 2; core->runFrame(core); }
    char p[1024]; snprintf(p, sizeof p, "%s/m_%u.ppm", out, s); FILE *f = fopen(p, "wb"); fprintf(f, "P6\n%u %u\n255\n", w, h);
    for (unsigned i = 0; i < w * h; i++) { mColor c = buf[i]; fputc(c & 0xFF, f); fputc((c >> 8) & 0xFF, f); fputc((c >> 16) & 0xFF, f); }
    fclose(f); core->deinit(core); free(buf);
  }
  return 0;
}
