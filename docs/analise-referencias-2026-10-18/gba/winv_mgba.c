/* winv_mgba ROM [cenário]: o mesmo do winv_ours.c no mGBA. */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba/internal/gba/gba.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "winv.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static struct mCore *core;
static void emit(void *ctx, uint32_t a, int sz, uint32_t v) { (void)ctx; if (sz == 4) core->busWrite32(core, a, v); else if (sz == 2) core->busWrite16(core, a, (uint16_t)v); else core->busWrite8(core, a, (uint8_t)v); }
int main(int argc, char **argv) {
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  for (int s = 0; s < WV_N; s++) {
    if (argc > 2 && atoi(argv[2]) != s) continue;
    const WvCase *w = &WV[s];
    core = mCoreFind(argv[1]); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned W, H; core->baseVideoSize(core, &W, &H); mColor *buf = calloc((size_t)W * H, sizeof(mColor)); core->setVideoBuffer(core, buf, W);
    core->setAudioBufferSize(core, 2048);
    if (!mCoreLoadFile(core, argv[1])) return 2;
    core->reset(core);
    for (int i = 0; i < 4; i++) core->runFrame(core);
    wv_setup(emit, NULL, w->v0);
    for (int i = 0; i < w->frames_antes; i++) core->runFrame(core);
    struct GBA *gba = core->board;
    /* o quadro de teste começa na linha 0: anda até o VCOUNT voltar a 0 e depois roda por instrução até o fim do quadro */
    while (core->busRead16(core, 0x04000006) != 0) core->step(core);
    int wrote = w->linha < 0, last = 0;
    while (1) { int v = core->busRead16(core, 0x04000006); if (v < last) break; last = v; if (!wrote && v == w->linha) { core->busWrite16(core, 0x04000044, w->v1); wrote = 1; } core->step(core); if (v >= 160) break; }
    (void)gba;
    char row[161]; for (int y = 0; y < 160; y++) row[y] = (buf[y * W + 100] & 0xFF) > 0x80 ? 'O' : 'I'; row[160] = 0; /* mColor: vermelho no byte baixo (RGB565/ABGR): fora da janela */
    printf("%d %s\n", s, row); core->deinit(core); free(buf);
  }
  return 0;
}
