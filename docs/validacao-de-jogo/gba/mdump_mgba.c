/* mdump_mgba: executor do mGBA (oráculo, só leitura da referência) para o Game Boy, o Color e o GBA: roda um jogo real com save, relógio e entradas dados e grava telas.
 * Com a instrumentação de mgba_instrumentar.py linkada antes da libmgba.a, POKE_IOTRACE=audit|ARQ.tsv grava a auditoria de registradores (estratégia E1).
 * Uso: mdump_mgba ROM [--save ARQ] --frames N [--dmg] [--clock SEGUNDOS_DESDE_1970] [--press F:botao[:dur]]... [--shot F:arq.ppm]...
 * O relógio é o do RTC fixo do mGBA (o mesmo padrão do frames_mgba.c); sem ele o mGBA lê a hora do computador e duas execuções nunca coincidem. */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba-util/audio-buffer.h>
#include <mgba-util/vfs.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void nolog(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
typedef struct { int f, hold, mask; } Press;
typedef struct { int f; const char *path; } Shot;
static int keymask(const char *n) {
  static const struct { const char *n; int m; } K[] = {{"a", 1}, {"b", 2}, {"select", 4}, {"start", 8}, {"right", 16}, {"left", 32}, {"up", 64}, {"down", 128}, {"r", 256}, {"l", 512}};
  for (unsigned i = 0; i < sizeof K / sizeof *K; i++) if (!strcmp(K[i].n, n)) return K[i].m;
  return 0;
}

int main(int argc, char **argv) {
  if (argc < 2) return 2;
  const char *rom = argv[1], *save = NULL;
  int frames = 100, np = 0, ns = 0; long long clk = 1700000000LL; bool dmg = false;
  static Press press[4096]; static Shot shot[256];
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--save")) save = argv[++i];
    else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--dmg")) dmg = true;
    else if (!strcmp(argv[i], "--clock")) clk = atoll(argv[++i]);
    else if (!strcmp(argv[i], "--press") && np < 4096) { char name[16]; int f, h = 5; if (sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h) >= 2) press[np++] = (Press){f, h, keymask(name)}; }
    else if (!strcmp(argv[i], "--shot") && ns < 256) { char *a = argv[++i], *c = strchr(a, ':'); if (c) { *c = 0; shot[ns++] = (Shot){atoi(a), c + 1}; } }
  }
  static struct mLogger lg = {.log = nolog};
  mLogSetDefaultLogger(&lg);
  struct mCore *core = mCoreFind(rom);
  if (!core) return 2;
  core->init(core);
  mCoreInitConfig(core, NULL);
  if (dmg) { const char *k[] = {"gb.model", "sgb.model", "cgb.model", "cgb.hybridModel", "cgb.sgbModel"}; for (int i = 0; i < 5; i++) mCoreConfigSetValue(&core->config, k[i], "DMG"); }
  mCoreConfigSetValue(&core->config, "volume", "256"); mCoreConfigSetValue(&core->config, "mute", "0");
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1");
  mCoreLoadConfig(core);
  core->setAudioBufferSize(core, 2048);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh);
  mColor *buf = calloc((size_t)bw * bh, sizeof(mColor));
  core->setVideoBuffer(core, buf, bw);
  if (!mCoreLoadFile(core, rom)) return 2;
  if (save) { struct VFile *vf = VFileOpen(save, O_CREAT | O_RDWR); if (vf) core->loadSave(core, vf); }
  core->rtc.override = RTC_FIXED; core->rtc.value = clk * 1000LL;
  core->reset(core);
  unsigned w, h; core->currentVideoSize(core, &w, &h);
  for (int frame = 0; frame < frames; frame++) {
    int keys = 0;
    for (int i = 0; i < np; i++) if (frame >= press[i].f && frame < press[i].f + press[i].hold) keys |= press[i].mask;
    core->setKeys(core, keys);
    core->runFrame(core);
    struct mAudioBuffer *ab = core->getAudioBuffer(core); if (ab) mAudioBufferClear(ab);
    for (int i = 0; i < ns; i++) if (shot[i].f == frame) {
      FILE *f = fopen(shot[i].path, "wb"); if (!f) continue;
      fprintf(f, "P6\n%u %u\n255\n", w, h);
      for (unsigned p = 0; p < w * h; p++) { mColor c = buf[(p / w) * bw + p % w]; fputc(c & 0xFF, f); fputc((c >> 8) & 0xFF, f); fputc((c >> 16) & 0xFF, f); }
      fclose(f);
    }
  }
  core->deinit(core);
  return 0;
}
