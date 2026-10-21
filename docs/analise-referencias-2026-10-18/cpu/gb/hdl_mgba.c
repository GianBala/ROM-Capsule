/* hdl_mgba ROM: o mesmo do hdl_ours.c no mGBA (modelo CGB). */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gb/core.h>
#include <mgba/internal/gb/gb.h>
#include <mgba/internal/sm83/sm83.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "hdl.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
int main(int argc, char **argv) {
  int l = getenv("HD_L") ? atoi(getenv("HD_L")) : 100, n = getenv("HD_N") ? atoi(getenv("HD_N")) : 22, hb = getenv("HD_HB") ? atoi(getenv("HD_HB")) : 1, lines = getenv("HD_LINES") ? atoi(getenv("HD_LINES")) : 200;
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(argv[1]); core->init(core); mCoreInitConfig(core, NULL);
  const char *model = "CGB";
  mCoreConfigSetValue(&core->config, "gb.model", model); mCoreConfigSetValue(&core->config, "sgb.model", model); mCoreConfigSetValue(&core->config, "cgb.model", model);
  mCoreConfigSetValue(&core->config, "cgb.hybridModel", model); mCoreConfigSetValue(&core->config, "cgb.sgbModel", model);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
  if (!mCoreLoadFile(core, argv[1])) return 2;
  core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
  struct SM83Core *cpu = core->cpu;
  for (int k = 0; k < 64; k++) for (int j = 0; j < 16; j++) core->busWrite8(core, 0xC000 + 16 * k + j, k + 1);
  for (int a = 0x9800; a < 0xA000; a++) core->busWrite8(core, a, 0);
  uint8_t prog[64]; int np = hd_prog(prog, l, n, hb); for (int i = 0; i < np; i++) core->busWrite8(core, 0xC800 + i, prog[i]);
  cpu->pc = 0xC800; cpu->sp = 0xCFE0; ((struct GB *)core->board)->memory.ime = false;
  int last = core->busRead8(core, 0xFF44), seen = 0, tr = getenv("HD_TRACE") != NULL, rec = 0, k = 0; uint16_t endpc = 0xC800 + np - 2; struct GB *gb = core->board;
  for (int st = 0; st < 400000 && seen < lines; st++) {
    core->step(core);
    if (tr) { uint16_t pcc = cpu->pc; if (pcc == endpc) rec = 1; if (rec && k < 400) printf("passo %3d t=%llu\n", k++, (unsigned long long)mTimingCurrentTime(&gb->timing) / 2); continue; }
    int ly = core->busRead8(core, 0xFF44);
    if (ly != last) { last = ly; seen++; int blocks = 0; for (int k = 0; k < 64; k++) if (core->rawRead8(core, 0x9800 + 16 * k, 0)) blocks++; printf("LY %3d HDMA5 %02x blocos %2d\n", ly, core->busRead8(core, 0xFF55), blocks); }
  }
  return 0;
}
