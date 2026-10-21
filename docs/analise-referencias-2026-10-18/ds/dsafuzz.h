/* Gerador de estados de som do DS (SPU do ARM7), compartilhado pelo executor do melonDS e pelo do nosso motor: mesma semente, mesmas escritas pelo barramento do ARM7. */
#ifndef DSAFUZZ_H
#define DSAFUZZ_H
#include <stdint.h>
#include <stdlib.h>
enum { D_PCM8 = 1, D_PCM16 = 2, D_ADPCM = 4, D_PSG = 8, D_NOISE = 16, D_MIX = 32, D_FIXED = 64, D_CAP = 128, D_SINE = 256 };
typedef void (*demit_fn)(void *ctx, uint32_t addr, int size, uint32_t val);
static uint32_t da_s;
static uint32_t da_rnd(void) { da_s ^= da_s << 13; da_s ^= da_s >> 17; da_s ^= da_s << 5; return da_s; }
static void dsafuzz(uint32_t seed, int fam, demit_fn E, void *c) {
  da_s = seed * 2654435761u ^ 0x9E3779B9u; if (!da_s) da_s = 1; for (int i = 0; i < 6; i++) da_rnd();
  for (int i = 0; i < 3072; i++) E(c, 0x02001000 + 4 * i, 4, da_rnd());            /* dados: PCM8 em 0x02001000, PCM16 em 0x02002000 (mesma memória), ADPCM em 0x02003000 */
  for (int ch = 0; ch < 16; ch++) E(c, 0x04000400 + 16 * ch, 4, 0);
  if (fam & D_SINE) { /* um seno de 64 amostras (PCM16) em loop no canal 0, volume cheio, pan central, 32 kHz: tom de 512 Hz */
    for (int i = 0; i < 32; i++) { int16_t a = (int16_t)(20000 * __builtin_sin(2 * 3.14159265358979 * (2 * i) / 64)), b = (int16_t)(20000 * __builtin_sin(2 * 3.14159265358979 * (2 * i + 1) / 64)); E(c, 0x02002000 + 4 * i, 4, (uint16_t)a | (uint32_t)(uint16_t)b << 16); }
    E(c, 0x04000500, 2, 0x807F); E(c, 0x04000504, 2, 0x0200);
    E(c, 0x04000404, 4, 0x02002000); E(c, 0x04000408, 2, 65536 - 16756991 / 32768); E(c, 0x0400040A, 2, 0); E(c, 0x0400040C, 4, 32);
    E(c, 0x04000400, 4, 127 | (64u << 16) | (1u << 27) | (1u << 29) | (1u << 31)); return;
  }
  uint32_t mv = (fam & D_MIX) ? (da_rnd() % 128) : 127;
  E(c, 0x04000500, 2, 0x8000 | mv);                                                    /* som ligado, saída pela mistura nos dois lados */
  E(c, 0x04000504, 2, 0x0200);
  int ch = 0;
  for (int k = 0; k < (getenv("DAMAXCH") ? atoi(getenv("DAMAXCH")) : 8) && ch < 16; k++) {
    uint32_t kinds = 0; int fmt = -1;
    if (fam & D_PCM8) kinds |= 1; if (fam & D_PCM16) kinds |= 2; if (fam & D_ADPCM) kinds |= 4; if (fam & D_PSG) kinds |= 8; if (fam & D_NOISE) kinds |= 16;
    if (!kinds) break;
    int pick = da_rnd() % 5; while (!(kinds & (1u << pick))) pick = (pick + 1) % 5;
    uint32_t chn = ch++;
    uint32_t vol = (fam & D_FIXED) ? 127 : da_rnd() % 128, div = (fam & D_MIX) ? da_rnd() % 4 : 0, pan = (fam & D_FIXED) ? 64 : da_rnd() % 128;
    uint32_t rate = 8000 + da_rnd() % 24000, tmr = 65536 - 16756991 / rate; if (getenv("DAFIXPER")) tmr = 65536 - (uint32_t)atoi(getenv("DAFIXPER"));
    uint32_t cnt = vol | (div << 8) | (pan << 16) | (1u << 31);
    uint32_t b = 0x04000400 + 16 * chn;
    if (pick == 0) { fmt = 0; E(c, b + 4, 4, 0x02001000); E(c, b + 8, 2, tmr); E(c, b + 10, 2, 0); E(c, b + 12, 4, 1024); cnt |= (1u << 27) | (0u << 29); }
    else if (pick == 1) { fmt = 1; E(c, b + 4, 4, 0x02002000); E(c, b + 8, 2, tmr); E(c, b + 10, 2, 0); E(c, b + 12, 4, 512); cnt |= (1u << 27) | (1u << 29); }
    else if (pick == 2) { fmt = 2; E(c, 0x02003000, 4, (da_rnd() & 0x7FFF) | ((da_rnd() % 89) << 16)); E(c, b + 4, 4, 0x02003000); E(c, b + 8, 2, tmr); E(c, b + 10, 2, 1); E(c, b + 12, 4, 255); cnt |= (1u << 27) | (2u << 29); }
    else if (pick == 3) { fmt = 3; chn = 8 + (chn % 6); b = 0x04000400 + 16 * chn; E(c, b, 4, 0); E(c, b + 8, 2, 65536 - 16756991 / (1000 + da_rnd() % 8000) / 8); cnt |= (3u << 29) | ((da_rnd() % 8) << 24); }
    else { fmt = 3; chn = 14 + (chn & 1); b = 0x04000400 + 16 * chn; E(c, b, 4, 0); E(c, b + 8, 2, 65536 - 16756991 / (4000 + da_rnd() % 20000) / 8); cnt |= (3u << 29); }
    (void)fmt;
    E(c, b, 4, cnt);
  }
}
#endif
