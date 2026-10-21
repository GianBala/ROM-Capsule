/* vb_mgba ROM [--save ARQ] --frames N: o mesmo do vb_ours.c no mGBA (embrulha o store8 para as ligações do LCD). */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gb/core.h>
#include <mgba/internal/gb/gb.h>
#include <mgba/internal/sm83/sm83.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static struct mCore *core; static void (*orig_store8)(struct SM83Core *, uint16_t, int8_t);
static void wrap_store8(struct SM83Core *cpu, uint16_t a, int8_t v) {
  if (a == 0xFF40 && (((uint8_t)v ^ core->busRead8(core, 0xFF40)) & 0x80)) { struct GB *gb = core->board; printf("LCD %s t=%llu\n", ((uint8_t)v & 0x80) ? "liga" : "desliga", (unsigned long long)mTimingCurrentTime(&gb->timing) / 2); }
  if (getenv("VB_TMR") && ((a >= 0xFF04 && a <= 0xFF07) || a == 0xFF0F || a == 0xFFFF)) { struct GB *gb = core->board; printf("W%04X=%02X t=%llu\n", a, (uint8_t)v, (unsigned long long)mTimingCurrentTime(&gb->timing) / 2); }
  orig_store8(cpu, a, v);
}
int main(int argc, char **argv) {
  const char *rom = argv[1], *save = NULL; int frames = 0;
  for (int i = 2; i < argc; i++) { if (!strcmp(argv[i], "--save")) save = argv[++i]; else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]); }
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  core->setAudioBufferSize(core, 2048);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
  if (!mCoreLoadFile(core, rom)) return 2;
  if (save) { struct VFile *vf = VFileOpen(save, O_CREAT | O_RDWR); if (vf) core->loadSave(core, vf); }
  core->reset(core);
  struct SM83Core *cpu = core->cpu; struct GB *gb = core->board; orig_store8 = cpu->memory.store8; cpu->memory.store8 = wrap_store8;
  uint64_t end = (uint64_t)frames * 70224 * 2;
  while ((uint64_t)mTimingCurrentTime(&gb->timing) < end) { uint16_t pc = cpu->pc; if (pc == 0x40 || pc == 0x48 || pc == 0x50) printf("%04X t=%llu\n", pc, (unsigned long long)mTimingCurrentTime(&gb->timing) / 2); core->step(core); struct mAudioBuffer *ab = core->getAudioBuffer(core); if (ab) mAudioBufferClear(ab); }
  return 0;
}
