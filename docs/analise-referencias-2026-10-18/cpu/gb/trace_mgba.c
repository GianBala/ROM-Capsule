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
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
/* trace_mgba MODELO ROM PC_INICIAL N: roda até o PC chegar ao endereço e imprime N passos (pc, opcode, tempo desde o primeiro, LY/STAT/IF) */
int main(int argc, char **argv) {
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(argv[2]); core->init(core); mCoreInitConfig(core, NULL);
  const char *model = argv[1];
  mCoreConfigSetValue(&core->config, "gb.model", model); mCoreConfigSetValue(&core->config, "sgb.model", model); mCoreConfigSetValue(&core->config, "cgb.model", model);
  mCoreConfigSetValue(&core->config, "cgb.hybridModel", model); mCoreConfigSetValue(&core->config, "cgb.sgbModel", model);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
  if (!mCoreLoadFile(core, argv[2])) return 2;
  core->reset(core);
  struct SM83Core *cpu = core->cpu; struct GB *gb = core->board;
  unsigned pc0 = strtoul(argv[3], 0, 16); int n = atoi(argv[4]);
  long guard = 0; while (cpu->pc != pc0 && guard++ < 20000000) core->step(core);
  int64_t t0 = mTimingCurrentTime(&gb->timing);
  for (int i = 0; i < n; i++) {
    unsigned pc = cpu->pc; unsigned op = core->busRead8(core, pc);
    printf("pc=%04X op=%02X t=%5d LY=%3d STAT=%02X IF=%02X IE=%02X ime=%d\n", pc, op, (int)((mTimingCurrentTime(&gb->timing) - t0) / 2), core->busRead8(core, 0xFF44), core->busRead8(core, 0xFF41), core->busRead8(core, 0xFF0F), core->busRead8(core, 0xFFFF), gb->memory.ime);
    core->step(core);
  }
  return 0;
}
