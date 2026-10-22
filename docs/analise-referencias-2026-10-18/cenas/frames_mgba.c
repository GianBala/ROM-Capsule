/* frames_mgba ROM --save ARQ --frames N [--dmg] [--press F:BOTÃO[:DUR]]... [--shot F:ARQ.ppm]... : o mesmo do frames_ours.c no mGBA (grava a imagem de cada quadro pedido). */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gb/core.h>
#include <mgba/internal/gb/gb.h>
#include <mgba/internal/gb/io.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
typedef struct { int f, hold, mask; } Press;
typedef struct { int f; const char *path; } Shot;
static int keymask(const char *n) { static const struct { const char *n; int m; } K[] = {{"a", 1}, {"b", 2}, {"select", 4}, {"start", 8}, {"right", 16}, {"left", 32}, {"up", 64}, {"down", 128}};
  for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (!strcmp(K[i].n, n)) return K[i].m; return 0; }
int main(int argc, char **argv) {
  const char *rom = argv[1], *save = NULL; int frames = 0, np = 0, ns = 0; bool dmg = false; static Press press[1024]; static Shot shot[256];
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--save")) save = argv[++i]; else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]); else if (!strcmp(argv[i], "--dmg")) dmg = true;
    else if (!strcmp(argv[i], "--press")) { char name[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h); press[np++] = (Press){f, h, keymask(name)}; }
    else if (!strcmp(argv[i], "--shot")) { char *a = argv[++i], *c = strchr(a, ':'); *c = 0; shot[ns++] = (Shot){atoi(a), c + 1}; }
  }
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(rom); core->init(core); mCoreInitConfig(core, NULL);
  if (dmg) { const char *k[] = {"gb.model", "sgb.model", "cgb.model", "cgb.hybridModel", "cgb.sgbModel"}; for (int i = 0; i < 5; i++) mCoreConfigSetValue(&core->config, k[i], "DMG"); }
  mCoreConfigSetValue(&core->config, "volume", "256"); mCoreConfigSetValue(&core->config, "mute", "0"); mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  core->setAudioBufferSize(core, 2048);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
  if (!mCoreLoadFile(core, rom)) return 2;
  if (save) { struct VFile *vf = VFileOpen(save, O_CREAT | O_RDWR); if (vf) core->loadSave(core, vf); }
  core->rtc.override = RTC_FIXED; core->rtc.value = 1700000000000LL; /* o mesmo relógio fixo do frames_ours: sem ele, as execuções variam com a hora */
  core->reset(core);
  if (getenv("MG_DIV")) { /* só para medir: troca o contador interno de DIV logo depois da BIOS (o padrão do mGBA no Color é 0x2F04; o do aparelho, 0x1EAC) */
    struct GB *gb = core->board; unsigned x = (unsigned)strtol(getenv("MG_DIV"), NULL, 0);
    gb->timer.internalDiv = x >> 4; gb->memory.io[GB_REG_DIV] = x >> 8; gb->timer.nextDiv = 16 * (x & 15);
    mTimingDeschedule(&gb->timing, &gb->timer.event); mTimingSchedule(&gb->timing, &gb->timer.event, gb->timer.nextDiv);
  }
  unsigned w, h; core->currentVideoSize(core, &w, &h);
  for (int frame = 0; frame < frames; frame++) {
    int keys = 0; for (int i = 0; i < np; i++) if (frame >= press[i].f && frame < press[i].f + press[i].hold) keys |= press[i].mask;
    core->setKeys(core, keys); core->runFrame(core);
    struct mAudioBuffer *ab = core->getAudioBuffer(core); if (ab) mAudioBufferClear(ab);
    for (int i = 0; i < ns; i++) if (shot[i].f == frame) { FILE *f = fopen(shot[i].path, "wb"); fprintf(f, "P6\n%u %u\n255\n", w, h); for (unsigned p = 0; p < w * h; p++) { mColor c = buf[(p / w) * bw + p % w]; fputc(c & 0xFF, f); fputc((c >> 8) & 0xFF, f); fputc((c >> 16) & 0xFF, f); } fclose(f); }
  }
  return 0;
}
