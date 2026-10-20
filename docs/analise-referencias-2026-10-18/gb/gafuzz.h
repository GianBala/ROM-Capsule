/* Estados de som fixos do Game Boy, para os dois executores: 1 = canal 1 (quadrada 50%, vol 15, 440 Hz), 2 = canal 3 (onda), 4 = canal 4 (ruído rápido), 8 = canal 2 com envelope (vol 15, decai). */
#include <stdint.h>
typedef void (*gemit_fn)(void *ctx, uint32_t addr, uint8_t val);
static void gafuzz(int fam, gemit_fn E, void *c) {
  E(c, 0xFF26, 0x80); E(c, 0xFF24, 0x77); E(c, 0xFF25, 0xFF);
  if (fam & 1) { E(c, 0xFF10, 0); E(c, 0xFF11, 0x80); E(c, 0xFF12, 0xF0); E(c, 0xFF13, 0xD6); E(c, 0xFF14, 0x86); }
  if (fam & 2) {
    E(c, 0xFF1A, 0x00);
    for (int i = 0; i < 16; i++) E(c, 0xFF30 + i, (uint8_t)(i < 8 ? 0xF0 : 0x0F));
    E(c, 0xFF1A, 0x80); E(c, 0xFF1B, 0); E(c, 0xFF1C, 0x20); E(c, 0xFF1D, 0xD6); E(c, 0xFF1E, 0x86);
  }
  if (fam & 4) { E(c, 0xFF21, 0xF0); E(c, 0xFF22, 0x33); E(c, 0xFF23, 0x80); }
  if (fam & 8) { E(c, 0xFF16, 0x80); E(c, 0xFF17, 0xF1); E(c, 0xFF18, 0xD6); E(c, 0xFF19, 0x86); }
}
