/* timing_vec IDLE.gba: monta uma ROM com programas curtos, roda cada um no mGBA com o WAITCNT dado e imprime o custo acumulado */
#include <mgba/core/core.h>
#ifndef PN_TMP
#define PN_TMP "/tmp/" /* pasta de trabalho; build.sh gera pnport.h com outra no Windows */
#endif
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/gba/core.h>
#include <mgba/internal/gba/gba.h>
#include <mgba/internal/arm/arm.h>
#include <mgba-util/vfs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static void nolog_f(struct mLogger *l, int cat, enum mLogLevel lv, const char *fmt, va_list a) { (void)l; (void)cat; (void)lv; (void)fmt; (void)a; }
typedef struct { const char *name; int thumb; uint32_t r[4]; int n; uint32_t w[6]; } Vec; /* palavras de 32 bits; no Thumb cada uma traz duas instruções */
static const Vec V[] = {
  {"add x4", 0, {0}, 4, {0xE2800001, 0xE2800001, 0xE2800001, 0xE2800001}},
  {"ldr iwram", 0, {0, 0x03000100}, 2, {0xE5911000, 0xE2800001}},
  {"ldr ewram", 0, {0, 0x02000100}, 2, {0xE5911000, 0xE2800001}},
  {"ldr rom", 0, {0, 0x08000100}, 2, {0xE5911000, 0xE2800001}},
  {"ldrb vram", 0, {0, 0x06000100}, 2, {0xE5D11000, 0xE2800001}},
  {"str pal", 0, {0, 0x05000100}, 2, {0xE5811000, 0xE2800001}},
  {"mul", 0, {0, 0, 0, 0x12345678}, 2, {0xE0010193, 0xE2800001}},
  {"ldm 4 iwram", 0, {0, 0x03000100}, 2, {0xE89100F0, 0xE2800001}},
  {"stm 3 ewram", 0, {0, 0x02000100}, 2, {0xE8810007, 0xE2800001}},
  {"b", 0, {0}, 2, {0xEA000000, 0xE2800001}},
  {"ldr x4 iwram", 0, {0, 0x03000100}, 4, {0xE5910000, 0xE5910000, 0xE5910000, 0xE5910000}},
  {"thumb add x4", 1, {0}, 4, {0x30013001, 0x30013001}},
  {"thumb ldr ewram", 1, {0, 0x02000100}, 2, {0x30016808}, },
  {"thumb ldr iwram", 1, {0, 0x03000100}, 2, {0x30016808}, },
  {"thumb ldr rom", 1, {0, 0x08000100}, 2, {0x30016808}, },
  {"thumb mul", 1, {0, 0x12345678}, 2, {0x30014348}, },
  {"thumb push/pop", 1, {0, 0, 0, 0}, 3, {0xB4073001, 0xBC07}, },
  {"thumb b", 1, {0}, 2, {0xE0003001, 0x3001E7FF}, },
};
int main(int argc, char **argv) {
  static struct mLogger nolog = { .log = nolog_f }; mLogSetDefaultLogger(&nolog);
  static uint8_t img[0x4000]; FILE *f = fopen(argv[1], "rb"); fread(img, 1, sizeof img, f); fclose(f);
  for (unsigned v = 0; v < sizeof V / sizeof V[0]; v++) memcpy(img + 0x1000 + 0x40 * v, V[v].w, sizeof V[v].w);
  f = fopen(PN_TMP "timing_vec.gba", "wb"); fwrite(img, 1, sizeof img, f); fclose(f);
  struct mCore *core = mCoreFind(PN_TMP "timing_vec.gba"); core->init(core); mCoreInitConfig(core, NULL);
  mCoreConfigSetValue(&core->config, "useBios", "0"); mCoreConfigSetValue(&core->config, "skipBios", "1"); mCoreLoadConfig(core);
  unsigned w, h; core->baseVideoSize(core, &w, &h); mColor *buf = calloc((size_t)w * h, sizeof(mColor)); core->setVideoBuffer(core, buf, w);
  if (!mCoreLoadFile(core, PN_TMP "timing_vec.gba")) return 2;
  core->reset(core); for (int i = 0; i < 4; i++) core->runFrame(core);
  struct GBA *gba = core->board;
  static const uint16_t WCS[] = {0x0000, 0x4317};
  for (unsigned wi = 0; wi < 2; wi++) for (unsigned v = 0; v < sizeof V / sizeof V[0]; v++) {
    const Vec *t = &V[v];
    core->busWrite16(core, 0x04000204, WCS[wi]); core->busWrite16(core, 0x04000000, 0x80);
    core->writeRegister(core, "cpsr", 0x1F | (t->thumb ? 0x20 : 0));
    for (int i = 0; i < 15; i++) { char nm[8]; snprintf(nm, sizeof nm, "r%d", i); core->writeRegister(core, nm, i < 4 ? (int32_t)t->r[i] : 0); }
    core->writeRegister(core, "pc", 0x08001000 + 0x40 * v);
    gba->memory.lastPrefetchedPc = 0;
    int64_t t0 = mTimingCurrentTime(&gba->timing);
    for (int i = 0; i < t->n; i++) core->step(core);
    printf("%-18s wait=%04X thumb=%d passos=%d ciclos=%d\n", t->name, WCS[wi], t->thumb, t->n, (int)(mTimingCurrentTime(&gba->timing) - t0));
  }
  return 0;
}
