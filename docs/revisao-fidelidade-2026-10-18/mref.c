/* Emulador de referência (mGBA, sem janela) para comparar cenas dos nossos motores.
 * Uso: mref ROM [--save ARQ] [--dmg] --frames N [--press F:BOTAO[:DUR]]... [--cmp F:NOSSA.ppm]... [--win W] [--dump DIR]
 *  --cmp: compara a nossa captura (PPM) do quadro F com os quadros F-W..F+W da referência; imprime o melhor (menor diferença) e o deslocamento.
 *  --dump DIR: grava a referência dos quadros pedidos em --cmp (F.ppm) para olhar. */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba-util/audio-buffer.h>
#include <mgba/gba/core.h>
#include <mgba/gb/core.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fcntl.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
typedef struct { int f; unsigned addr, len; const char *path; } Mem;
typedef struct { int f, hold, mask; } Press;
typedef struct { int f; const char *path; unsigned char *ours; int w, h; double best; int bestoff; double bestmean; int done; } Cmp;
static unsigned char *read_ppm(const char *p, int *w, int *h) {
  FILE *f = fopen(p, "rb"); if (!f) return NULL; int mx; if (fscanf(f, "P6 %d %d %d", w, h, &mx) != 3) { fclose(f); return NULL; } fgetc(f);
  unsigned char *b = malloc((size_t)*w * *h * 3); if (fread(b, 1, (size_t)*w * *h * 3, f) != (size_t)*w * *h * 3) { free(b); b = NULL; } fclose(f); return b;
}
static int keymask(const char *n, bool gba) {
  static const struct { const char *n; int m; } K[] = {{"a",1},{"b",2},{"select",4},{"start",8},{"right",16},{"left",32},{"up",64},{"down",128},{"r",256},{"l",512}};
  for (int i = 0; i < 10; i++) if (!strcmp(K[i].n, n)) return K[i].m; (void)gba; return 0;
}
static void write_ppm(const char *p, const unsigned char *rgb, int w, int h) { FILE *f = fopen(p, "wb"); fprintf(f, "P6\n%d %d\n255\n", w, h); fwrite(rgb, 1, (size_t)w * h * 3, f); fclose(f); }
int main(int argc, char **argv) {
  const char *rom = argv[1], *save = NULL, *dump = NULL, *audio = NULL; FILE *af = NULL; int frames = 0, win = 6; bool dmg = false; long long clock_s = -1;
  Press press[1024]; int np = 0; Cmp cmp[256]; int nc = 0; Mem mem[16]; int nm = 0;
  for (int i = 2; i < argc; i++) {
    if (!strcmp(argv[i], "--save")) save = argv[++i];
    else if (!strcmp(argv[i], "--audio")) audio = argv[++i];
    else if (!strcmp(argv[i], "--dmg")) dmg = true;
    else if (!strcmp(argv[i], "--clock")) clock_s = atoll(argv[++i]); /* relógio fixo do console, em segundos desde 1970 (hora local do computador não entra) */
    else if (!strcmp(argv[i], "--frames")) frames = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--win")) win = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--dump")) dump = argv[++i];
    else if (!strcmp(argv[i], "--press")) { char name[16]; int f, h = 5; sscanf(argv[++i], "%d:%15[a-z]:%d", &f, name, &h); press[np++] = (Press){f, h, keymask(name, true)}; }
    else if (!strcmp(argv[i], "--mem")) { /* F:ENDEREÇO_HEX:TAMANHO:ARQ */ char *a = argv[++i]; int f; unsigned ad, ln; char path[512]; sscanf(a, "%d:%x:%u:%511s", &f, &ad, &ln, path); mem[nm++] = (Mem){f, ad, ln, strdup(path)}; }
    else if (!strcmp(argv[i], "--cmp")) { char *a = argv[++i], *c = strchr(a, ':'); *c = 0; cmp[nc] = (Cmp){atoi(a), c + 1, NULL, 0, 0, 1e9, 0, 0, 0}; nc++; }
  }
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  struct mCore *core = mCoreFind(rom); if (!core) { fprintf(stderr, "mCoreFind falhou\n"); return 2; }
  core->init(core); mCoreInitConfig(core, NULL);
  if (clock_s >= 0) { core->rtc.override = RTC_FIXED; core->rtc.value = clock_s * 1000LL; } /* o init já ligou a fonte genérica ao GB e ao GBA */
  if (dmg) { mCoreConfigSetValue(&core->config, "gb.model", "DMG"); mCoreConfigSetValue(&core->config, "sgb.model", "DMG"); mCoreConfigSetValue(&core->config, "cgb.model", "DMG"); mCoreConfigSetValue(&core->config, "cgb.hybridModel", "DMG"); mCoreConfigSetValue(&core->config, "cgb.sgbModel", "DMG"); }
  mCoreConfigSetValue(&core->config, "volume", "256"); mCoreConfigSetValue(&core->config, "mute", "0");
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1");
  mCoreLoadConfig(core);
  core->setAudioBufferSize(core, 2048);
  unsigned bw, bh; core->baseVideoSize(core, &bw, &bh); mColor *buf = calloc((size_t)bw * bh, sizeof(mColor)); core->setVideoBuffer(core, buf, bw);
  if (!mCoreLoadFile(core, rom)) { fprintf(stderr, "não carregou a ROM\n"); return 2; }
  if (save) { struct VFile *vf = VFileOpen(save, O_CREAT | O_RDWR); if (vf) core->loadSave(core, vf); }
  core->reset(core);
  unsigned w, h; core->currentVideoSize(core, &w, &h);
  /* ring buffer de quadros RGB */
  int cap = 2 * win + 1; unsigned char **ring = calloc(cap, sizeof(unsigned char *)); for (int i = 0; i < cap; i++) ring[i] = malloc((size_t)w * h * 3);
  for (int i = 0; i < nc; i++) { int ww, hh; cmp[i].ours = read_ppm(cmp[i].path, &ww, &hh); cmp[i].w = ww; cmp[i].h = hh; if (!cmp[i].ours) fprintf(stderr, "sem a captura %s\n", cmp[i].path); }
  for (int fr = 0; fr < frames; fr++) {
    int keys = 0; for (int i = 0; i < np; i++) if (fr >= press[i].f && fr < press[i].f + press[i].hold) keys |= press[i].mask;
    core->setKeys(core, keys); core->runFrame(core);
    unsigned char *o = ring[fr % cap];
    for (unsigned i = 0; i < w * h; i++) { mColor c = buf[(i / w) * bw + i % w]; o[3 * i] = c & 0xFF; o[3 * i + 1] = (c >> 8) & 0xFF; o[3 * i + 2] = (c >> 16) & 0xFF; }
    for (int i = 0; i < nm; i++) if (mem[i].f == fr) { FILE *f = fopen(mem[i].path, "wb"); for (unsigned k = 0; k < mem[i].len; k++) fputc(core->busRead8(core, mem[i].addr + k), f); fclose(f); }
    struct mAudioBuffer *ab = core->getAudioBuffer(core);
    if (ab && audio) { if (!af) { af = fopen(audio, "wb"); fprintf(stderr, "AUDIO_RATE=%u\n", core->audioSampleRate(core)); } static int16_t tmp[8192]; size_t av; while ((av = mAudioBufferAvailable(ab)) > 0) { size_t k = av > 4096 ? 4096 : av; mAudioBufferRead(ab, tmp, k); fwrite(tmp, 4, k, af); } }
    if (ab) mAudioBufferClear(ab);
    for (int i = 0; i < nc; i++) {
      Cmp *c = &cmp[i]; if (!c->ours || c->done || fr != c->f + win) continue;
      for (int d = -win; d <= win; d++) {
        int f2 = c->f + d; if (f2 < 0 || f2 > fr) continue; unsigned char *r = ring[f2 % cap];
        if ((unsigned)c->w != w || (unsigned)c->h != h) { fprintf(stderr, "tamanho diferente %dx%d vs %ux%u\n", c->w, c->h, w, h); c->done = 1; break; }
        long diff = 0; double sum = 0; for (unsigned p = 0; p < w * h; p++) { int md = 0; for (int k = 0; k < 3; k++) { int dd = abs(r[3 * p + k] - c->ours[3 * p + k]); if (dd > md) md = dd; sum += dd; } if (md > 24) diff++; }
        double frac = 100.0 * diff / (w * h);
        if (frac < c->best) { c->best = frac; c->bestoff = d; c->bestmean = sum / (w * h * 3.0); if (dump) { char p[1100]; snprintf(p, sizeof p, "%s/%d.ppm", dump, c->f); write_ppm(p, r, w, h); } }
      }
      printf("quadro %5d: pixels diferentes %6.2f%% (melhor deslocamento %+d, diferença média %.2f)\n", c->f, c->best, c->bestoff, c->bestmean); fflush(stdout); c->done = 1;
    }
  }
  if (af) fclose(af);
  core->deinit(core); return 0;
}
