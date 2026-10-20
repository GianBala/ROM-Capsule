#include <string.h>

#include "gba.h"

/* Tipo de save pela assinatura que a biblioteca do cartucho deixa na ROM. */
int save_detect(const uint8_t *rom, size_t size) {
  static const struct { const char *sig; int type; } sigs[] = {
      {"FLASH1M_V", SAVE_FLASH128}, {"FLASH512_V", SAVE_FLASH64}, {"FLASH_V", SAVE_FLASH64},
      {"SRAM_F_V", SAVE_SRAM}, {"SRAM_V", SAVE_SRAM}, {"EEPROM_V", SAVE_EEPROM}};
  for (size_t i = 0; i < sizeof sigs / sizeof *sigs; i++) {
    size_t n = strlen(sigs[i].sig);
    for (size_t o = 0; o + n < size; o += 2) /* as bibliotecas ficam alinhadas */
      if (rom[o] == (uint8_t)sigs[i].sig[0] && !memcmp(rom + o, sigs[i].sig, n)) return sigs[i].type;
  }
  return SAVE_NONE;
}

uint8_t save_read8(GBA *g, uint32_t addr) {
  if (g->save_type == SAVE_SRAM) return g->save[addr & 0x7FFF];
  if (g->save_type == SAVE_FLASH64 || g->save_type == SAVE_FLASH128) {
    uint32_t o = addr & 0xFFFF;
    if (g->flash_id_mode && o < 2) { /* identificação do chip: Macronix (64 KiB) ou Sanyo (128 KiB) */
      bool big = g->save_type == SAVE_FLASH128;
      return o == 0 ? (big ? 0x62 : 0xC2) : (big ? 0x13 : 0x1C);
    }
    return g->save[(g->flash_bank ? 0x10000 : 0) + o];
  }
  return 0xFF;
}

void save_write8(GBA *g, uint32_t addr, uint8_t v) {
  if (g->save_type == SAVE_SRAM) { g->save[addr & 0x7FFF] = v; g->save_dirty = true; return; }
  if (g->save_type != SAVE_FLASH64 && g->save_type != SAVE_FLASH128) return;
  uint32_t o = addr & 0xFFFF, base = g->flash_bank ? 0x10000 : 0;
  if (g->flash_write_armed) { /* a próxima escrita grava um byte */
    g->save[base + o] = v;
    g->flash_write_armed = false;
    g->save_dirty = true;
    return;
  }
  if (g->flash_bank_armed && o == 0) { g->flash_bank = v & 1; g->flash_bank_armed = false; return; }
  switch (g->flash_state) {
  case 0: if (o == 0x5555 && v == 0xAA) g->flash_state = 1; return;
  case 1: g->flash_state = (o == 0x2AAA && v == 0x55) ? 2 : 0; return;
  default: break;
  }
  g->flash_state = 0;
  if (g->flash_erase_armed) {
    if (o == 0x5555 && v == 0x10) { memset(g->save, 0xFF, g->save_size); g->save_dirty = true; }
    else if (v == 0x30) { memset(&g->save[base + (o & 0xF000)], 0xFF, 0x1000); g->save_dirty = true; }
    g->flash_erase_armed = false;
    return;
  }
  if (o != 0x5555) return;
  switch (v) {
  case 0x90: g->flash_id_mode = true; break;
  case 0xF0: g->flash_id_mode = false; break;
  case 0x80: g->flash_erase_armed = true; break;
  case 0xA0: g->flash_write_armed = true; break;
  case 0xB0: if (g->save_type == SAVE_FLASH128) g->flash_bank_armed = true; break;
  default: break;
  }
}
