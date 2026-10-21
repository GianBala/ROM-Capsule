/* hdt_mgba ROM --save ARQ --frames N [--press F:BOTÃO[:DUR]]...: o mesmo do hdt_ours.c no mGBA (embrulha o store8 da CPU; não altera o mGBA). */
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
static struct mCore *core; static int frame; static void (*orig_store8)(struct SM83Core *, uint16_t, int8_t);
static void wrap_store8(struct SM83Core *cpu, uint16_t a, int8_t v) {
  if (a == 0xFF40 || a == 0xFF4F || (a >= 0xFF51 && a <= 0xFF55)) { struct GB *gb = core->board; printf("f%05d t=%9llu pc=%04X LY %3d modo %d  %04X <- %02X\n", frame, (unsigned long long)mTimingCurrentTime(&gb->timing) * (gb->doubleSpeed ? 2 : 1), cpu->pc, core->busRead8(core, 0xFF44), core->busRead8(core, 0xFF41) & 3, a, (uint8_t)v); }
  orig_store8(cpu, a, v);
}
typedef struct { int f, hold, mask; } Press;
static int keymask(const char *n) { static const struct { const char *n; int m; } K[] = {{"a", 1}, {"b", 2}, {"select", 4}, {"start", 8}, {"right", 16}, {"left", 32}, {"up", 64}, {"down", 128}};
  for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (!strcmp(K[i].n, n)) return K[i].m; return 0; }
int main(int argc, char **argv) {
  const char *rom = argv[1], *save = NULL; int frames = 0, np = 0; static Press press[1024];
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--save")) save = argv[++i]; else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--press")) { char name[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h); press[np++] = (Press){f, h, keymask(name)}; }
  }
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "volume", "256"); mCoreConfigSetValue(&core->config, "mute", "0"); mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  core->setAudioBufferSize(core, 2048);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
  if (!mCoreLoadFile(core, rom)) return 2;
  if (save) { struct VFile *vf = VFileOpen(save, O_CREAT | O_RDWR); if (vf) core->loadSave(core, vf); }
  core->reset(core);
  struct SM83Core *cpu = core->cpu; orig_store8 = cpu->memory.store8; cpu->memory.store8 = wrap_store8;
  for (frame = 0; frame < frames; frame++) {
    int keys = 0; for (int i = 0; i < np; i++) if (frame >= press[i].f && frame < press[i].f + press[i].hold) keys |= press[i].mask;
    core->setKeys(core, keys); core->runFrame(core);
    struct mAudioBuffer *ab = core->getAudioBuffer(core); if (ab) mAudioBufferClear(ab);
  }
  return 0;
}
