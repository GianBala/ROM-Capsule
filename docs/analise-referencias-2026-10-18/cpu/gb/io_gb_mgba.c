#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gb/core.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
/* io_gb_mgba ROM MODELO SAIDA: para cada registrador FF00-FF7F e FFFF: valor inicial, e leitura depois de gravar 00, FF, AA, 55 (núcleo novo a cada um) */
int main(int argc, char **argv) {
  const char *rom = argv[1], *model = argv[2]; const char *out = argv[3];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  char path[1024]; snprintf(path, sizeof path, "%s/m.bin", out); FILE *f = fopen(path, "wb");
  static const uint8_t pat[4] = {0x00, 0xFF, 0xAA, 0x55};
  for (int ai = 0; ai < 129; ai++) {
    uint16_t addr = ai < 128 ? 0xFF00 + ai : 0xFFFF;
    for (int pi = -1; pi < 4; pi++) {
      struct mCore *core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
      mCoreConfigSetValue(&core->config, "gb.model", model); mCoreConfigSetValue(&core->config, "sgb.model", model); mCoreConfigSetValue(&core->config, "cgb.model", model);
      mCoreConfigSetValue(&core->config, "cgb.hybridModel", model); mCoreConfigSetValue(&core->config, "cgb.sgbModel", model);
      mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
      unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
      if (!mCoreLoadFile(core, rom)) return 2;
      core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
      if (pi >= 0) core->busWrite8(core, addr, pat[pi]);
      uint8_t v = core->busRead8(core, addr); fputc(v, f);
      core->deinit(core); free(buf);
    }
  }
  fclose(f); return 0;
}
