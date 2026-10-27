#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba/internal/arm/arm.h>
#include <mgba/internal/gba/gba.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include "rstgen.h"
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
static uint32_t hash(struct mCore *c, uint32_t base, uint32_t n) { uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i += 4) h = (h ^ (uint32_t)c->busRead32(c, base + i)) * 16777619u; return h; }
/* rst_gba_mgba ROM SWI(0 = SoftReset, 1 = RegisterRamReset) FLAGS(r0) SEMENTE SELETOR(byte em 0x03007FFA) SAIDA */
int main(int argc, char **argv) {
  const char *rom = argv[1]; int swi = atoi(argv[2]); uint32_t flags = strtoul(argv[3], 0, 0), seed = atoi(argv[4]); int sel = atoi(argv[5]); const char *out = argv[6];
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
  if (!mCoreLoadFile(core, rom)) return 2;
  core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
  rs_s = seed * 2654435761u ^ 0x9E3779B9u; if (!rs_s) rs_s = 1;
  for (uint32_t off = 0; off < RST_IO_END; off += 2) if (!rs_skip(off)) core->busWrite16(core, 0x04000000 + off, rs_val(off));
  for (uint32_t a = 0; a < 0x400; a += 4) { core->busWrite32(core, 0x05000000 + a, 0x00010001 * (rs_rnd() | 1)); core->busWrite32(core, 0x07000000 + a, rs_rnd() | 0x01010101); }
  for (uint32_t a = 0; a < 0x18000; a += 4) core->busWrite32(core, 0x06000000 + a, rs_rnd() | 0x01010101);
  for (uint32_t a = 0; a < 0x40000; a += 0x40) core->busWrite32(core, 0x02000000 + a, rs_rnd() | 1);
  for (uint32_t a = 0x10; a < 0x7E00; a += 0x40) core->busWrite32(core, 0x03000000 + a, rs_rnd() | 1);
  for (uint32_t a = 0x7E00; a < 0x8000; a += 4) core->busWrite32(core, 0x03000000 + a, 0x11110000 | (a & 0xFFFF));
  core->busWrite8(core, 0x03007FFA, (uint8_t)sel);
  core->busWrite32(core, 0x03000000, 0xEF000000 | (uint32_t)swi << 16); /* o SWI no começo da IWRAM (o IWRAM sujo vem antes, então o SWI é escrito por último) */
  core->writeRegister(core, "cpsr", 0x1F | 0xC0);
  core->writeRegister(core, "r0", (int32_t)flags);
  core->writeRegister(core, "pc", 0x03000000);
  struct ARMCore *cpu = core->cpu;
  core->step(core);
  if (swi) for (int st = 0; st < 200000 && (uint32_t)cpu->gprs[15] - 4 != 0x03000004; st++) core->step(core);
  else for (int st = 0; st < 200000 && (uint32_t)cpu->gprs[15] < 0x02000000; st++) core->step(core); /* SoftReset: o BIOS do mGBA roda até entregar o controle à ROM ou à EWRAM */
  char path[1024]; snprintf(path, sizeof path, "%s/m.txt", out); FILE *f = fopen(path, "w");
  fprintf(f, "pc %08X\ncpsr %08X\n", (uint32_t)cpu->gprs[15], (uint32_t)cpu->cpsr.packed);
  for (int i = 0; i < 16; i++) fprintf(f, "r%d %08X\n", i, (uint32_t)cpu->gprs[i]);
  for (uint32_t off = 0; off < RST_IO_END; off += 2) fprintf(f, "io %03X %04X\n", off, core->busRead16(core, 0x04000000 + off));
  fprintf(f, "pal %08X\noam %08X\nvram %08X\newram %08X\niwram %08X\niwtop %08X\n", hash(core, 0x05000000, 0x400), hash(core, 0x07000000, 0x400), hash(core, 0x06000000, 0x18000), hash(core, 0x02000000, 0x40000), hash(core, 0x03000010, 0x7DF0), hash(core, 0x03007E00, 0x200));
  fclose(f); return 0;
}
