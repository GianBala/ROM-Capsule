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
#include "cpugen_gb.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
/* cpu_gb_mgba ROM MODELO(DMG|CGB) SEMENTE0 N SAIDA PASSOS */
int main(int argc, char **argv) {
  const char *rom = argv[1], *model = argv[2]; unsigned s0 = atoi(argv[3]), n = atoi(argv[4]); const char *out = argv[5]; int steps = atoi(argv[6]);
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = NULL; mColor *buf = NULL; struct SM83Core *cpu = NULL; struct GB *gb = NULL;
  char path[1024]; snprintf(path, sizeof path, "%s/m.bin", out); FILE *f = fopen(path, "wb"); snprintf(path, sizeof path, "%s/mc.bin", out); FILE *fc = fopen(path, "wb");
  static GbCase c;
  for (unsigned s = s0; s < s0 + n; s++) {
    cg_make(&c, s);
    if (core) { core->deinit(core); free(buf); }
    core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
    mCoreConfigSetValue(&core->config, "gb.model", model); mCoreConfigSetValue(&core->config, "sgb.model", model); mCoreConfigSetValue(&core->config, "cgb.model", model);
    mCoreConfigSetValue(&core->config, "cgb.hybridModel", model); mCoreConfigSetValue(&core->config, "cgb.sgbModel", model);
    mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
    unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
    if (!mCoreLoadFile(core, rom)) return 2;
    core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
    cpu = core->cpu; gb = core->board;
    core->busWrite8(core, 0xFF40, 0); core->busWrite8(core, 0xFFFF, 0); core->busWrite8(core, 0xFF0F, 0); core->busWrite8(core, 0xFF07, 0);
    for (int a = 0xC000; a < 0xE000; a++) core->busWrite8(core, a, 0);
    for (int a = 0x8000; a < 0xA000; a++) core->busWrite8(core, a, 0);
    for (int a = 0xFE00; a < 0xFEA0; a++) core->busWrite8(core, a, 0);
    for (int i = 0; i < 96; i++) core->busWrite8(core, PROG + i, c.prog[i]);
    for (int i = 0; i < 0x100; i++) core->busWrite8(core, SCR + i, c.scratch[i]);
    for (int i = 0; i < 0x20; i++) core->busWrite8(core, STACK + i, c.stackmem[i]);
    for (int i = 0; i < 0x7F; i++) core->busWrite8(core, 0xFF80 + i, c.hram[i]);
    for (int i = 0; i < 16; i++) core->busWrite8(core, 0xFF30 + i, 0x5A + i);
    cpu->a = c.a; cpu->f.packed = c.f; cpu->b = c.b; cpu->c = c.c; cpu->d = c.d; cpu->e = c.e; cpu->h = c.h; cpu->l = c.l; cpu->sp = c.sp; cpu->pc = PROG;
    gb->memory.ime = c.ime;
    int64_t t0 = mTimingCurrentTime(&gb->timing);
    for (int st = 0; st < steps; st++) {
      uint16_t opc = core->busRead8(core, cpu->pc) | core->busRead8(core, (uint16_t)(cpu->pc + 1)) << 8;
      core->step(core);
      uint16_t rec[12] = {cpu->a, cpu->f.packed, cpu->b, cpu->c, cpu->d, cpu->e, cpu->h, cpu->l, cpu->sp, cpu->pc, (uint16_t)gb->memory.ime, opc};
      fwrite(rec, 2, 12, f);
      uint32_t cc = (uint32_t)(mTimingCurrentTime(&gb->timing) - t0); fwrite(&cc, 4, 1, fc);
    }
    uint32_t hs[4]; static const uint32_t rg[4][2] = {{0xC000, 0x2000}, {0xFF80, 0x7F}, {0x8000, 0x2000}, {0xFE00, 0xA0}};
    for (int k = 0; k < 4; k++) { uint32_t h = 2166136261u; for (uint32_t a = 0; a < rg[k][1]; a++) h = (h ^ core->busRead8(core, rg[k][0] + a)) * 16777619u; hs[k] = h; }
    fwrite(hs, 4, 4, f);
    if (getenv("GB_DUMP")) { FILE *fd = fopen(getenv("GB_DUMP"), "wb"); for (int a = 0x8000; a < 0xA000; a++) fputc(core->busRead8(core, a), fd); for (int a = 0xC000; a < 0xE000; a++) fputc(core->busRead8(core, a), fd); for (int a = 0xFE00; a < 0xFEA0; a++) fputc(core->busRead8(core, a), fd); fclose(fd); }
  }
  fclose(f); fclose(fc); return 0;
}
