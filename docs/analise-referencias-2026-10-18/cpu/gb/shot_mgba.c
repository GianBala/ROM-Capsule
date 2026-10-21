#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gb/core.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
/* shot_mgba MODELO FRAMES SAIDA ROM... : por ROM grava o hash da tela inteira (8 bytes), o bitmap mono (lum < 128) do canto 80x8 (80 bytes) e as classes de 4 tons (80x8) */
static uint64_t fnv(const uint8_t *p, size_t n) { uint64_t h = 1469598103934665603ull; for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 1099511628211ull; return h; }
int main(int argc, char **argv) {
  const char *model = argv[1]; int frames = atoi(argv[2]); FILE *f = fopen(argv[3], "wb");
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  FILE *ff = getenv("FULL") ? fopen(getenv("FULL"), "wb") : NULL;
  for (int ri = 4; ri < argc; ri++) {
    struct mCore *core = mCoreFind(argv[ri]); if (!core) { uint8_t z[8 + 80 + 640] = {0}; z[0] = 0xFF; fwrite(z, 1, sizeof z, f); if (ff) { static uint8_t zz[160*144*3]; fwrite(zz, 1, sizeof zz, ff); } continue; }
    core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "gb.model", model); mCoreConfigSetValue(&core->config, "sgb.model", model); mCoreConfigSetValue(&core->config, "cgb.model", model);
    mCoreConfigSetValue(&core->config, "cgb.hybridModel", model); mCoreConfigSetValue(&core->config, "cgb.sgbModel", model);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
    if (!mCoreLoadFile(core, argv[ri])) { uint8_t z[8 + 80 + 640] = {0}; z[0] = 0xFE; fwrite(z, 1, sizeof z, f); if (ff) { static uint8_t zz[160*144*3]; fwrite(zz, 1, sizeof zz, ff); } core->deinit(core); free(buf); continue; }
    core->reset(core); for (int i = 0; i < frames; i++) core->runFrame(core);
    uint8_t rgb[160 * 144 * 3]; for (int y = 0; y < 144; y++) for (int x = 0; x < 160; x++) { mColor c = buf[y * bw + x]; uint8_t *q = rgb + (y * 160 + x) * 3; q[0] = c & 0xFF; q[1] = (c >> 8) & 0xFF; q[2] = (c >> 16) & 0xFF; }
    uint64_t h = fnv(rgb, sizeof rgb); fwrite(&h, 8, 1, f);
    if (ff) { fwrite(rgb, 1, sizeof rgb, ff); }
    uint8_t mono[80], cls[640]; memset(mono, 0, sizeof mono);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 80; x++) {
      uint8_t *q = rgb + (y * 160 + x) * 3; int lum = (q[0] * 30 + q[1] * 59 + q[2] * 11) / 100;
      cls[y * 80 + x] = lum >= 212 ? 0 : lum >= 128 ? 1 : lum >= 43 ? 2 : 3;
      mono[(x / 8) * 8 + y] = (mono[(x / 8) * 8 + y] << 1) | (lum < 128);
    }
    /* mono: 10 tiles x 8 linhas (1 byte por linha) */
    fwrite(mono, 1, 80, f); fwrite(cls, 1, 640, f);
    core->deinit(core); free(buf);
  }
  fclose(f); if (ff) fclose(ff); return 0;
}
