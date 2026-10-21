/* bgen_mgba ROM [cenário]: o mesmo do bgen_ours.c no mGBA. */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba/internal/gba/gba.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <mgba/internal/gba/renderers/video-software.h>
#include "bgen.h"
/* BGTRACE=1: imprime, antes de desenhar cada linha, o DISPCNT e o contador de habilitação dos quatro fundos do renderizador do mGBA */
static void (*orig_draw)(struct GBAVideoRenderer *, int);
static int trace;
static void wrap_draw(struct GBAVideoRenderer *r, int y) { if (trace) { struct GBAVideoSoftwareRenderer *s = (struct GBAVideoSoftwareRenderer *)r; fprintf(stderr, "L%3d dispcnt=%04x enabled=%d,%d,%d,%d sx=%d sy=%d\n", y, (unsigned)s->dispcnt, (int)s->bg[0].enabled, (int)s->bg[1].enabled, (int)s->bg[2].enabled, (int)s->bg[3].enabled, (int)s->bg[2].sx, (int)s->bg[2].sy); } orig_draw(r, y); }
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static struct mCore *core;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) core->busWrite32(core, a, v); else if (sz == 2) core->busWrite16(core, a, (uint16_t)v); else core->busWrite8(core, a, (uint8_t)v); }
int main(int argc, char **argv) {
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  for (int s = 0; s < BG_N; s++) {
    if (argc > 2 && atoi(argv[2]) != s) continue;
    const BgCase *w = &BG[s];
    core = mCoreFind(argv[1]); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned W, H; core->baseVideoSize(core, &W, &H); mColor *buf = calloc((size_t)W * H, sizeof(mColor)); core->setVideoBuffer(core, buf, W);
    core->setAudioBufferSize(core, 2048);
    if (!mCoreLoadFile(core, argv[1])) return 2;
    core->reset(core);
    { struct GBA *gba = core->board; orig_draw = gba->video.renderer->drawScanline; gba->video.renderer->drawScanline = wrap_draw; }
    for (int i = 0; i < 4; i++) core->runFrame(core);
    bg_setup(emit, NULL, w->d0);
    for (int i = 0; i < 3; i++) core->runFrame(core);
    int done[4] = {0};
    core->busWrite16(core, 0x0400001C, 0x1AB); /* BG3HOFS (fundo 3 desligado): muda o estado de E/S do quadro de teste; sem isto o mGBA pula o redesenho das linhas iguais às do quadro anterior e mostra pixels velhos */
    while (core->busRead16(core, 0x04000006) != 0) { int v = core->busRead16(core, 0x04000006); for (int k = 0; k < w->n; k++) if (!done[k] && w->w[k].linha >= 160 && w->w[k].linha < 1000 && v == w->w[k].linha) { core->busWrite16(core, 0x04000000, w->w[k].v); done[k] = 1; } core->step(core); }
    int last = 0; trace = getenv("BGTRACE") != NULL;
    while (1) { int v = core->busRead16(core, 0x04000006); if (v < last) break; last = v; for (int k = 0; k < w->n; k++) { int hb = core->busRead16(core, 0x04000004) & 2; if (!done[k] && ((w->w[k].linha >= 1000) ? (v == w->w[k].linha - 1000 && hb) : (w->w[k].linha < 160 && v == w->w[k].linha && !hb))) { core->busWrite16(core, 0x04000000, w->w[k].v); done[k] = 1; } } core->step(core); if (v >= 160) break; }
    char row[161]; for (int y = 0; y < 160; y++) row[y] = (buf[y * W + 100] & 0xFF) == 0 ? 'B' : 'R'; row[160] = 0; /* mColor: vermelho no byte baixo: azul = 0 */
    printf("%d %s\n", s, row); core->deinit(core); free(buf);
  }
  return 0;
}
