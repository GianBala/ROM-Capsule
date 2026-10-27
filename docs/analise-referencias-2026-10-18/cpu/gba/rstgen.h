/* (27/10/2026) RegisterRamReset e SoftReset do BIOS no mGBA e no nosso motor: o mesmo estado sujo, a chamada, e o que sobrou (registradores de E/S, memórias, PC). */
#include <stdint.h>
#include <string.h>
enum { RST_IO_END = 0x20C };
static uint32_t rs_s;
static uint32_t rs_rnd(void) { rs_s ^= rs_s << 13; rs_s ^= rs_s >> 17; rs_s ^= rs_s << 5; return rs_s; }
/* valor sujo de um registrador de E/S: aleatório, sem ligar nada que dispare (DMA, timers, interrupções, som mestre) */
static int rs_skip(uint32_t off) { return off == 0x202 || off == 0x84; } /* IF (escrever 1 apaga) e o som mestre ficam como estão */
static uint16_t rs_val(uint32_t off) {
  uint16_t v = (uint16_t)(rs_rnd() | 0x0101); /* nenhum zero: o que o reset zerar aparece */
  if (off == 0xBA || off == 0xC6 || off == 0xD2 || off == 0xDE) v &= 0x7FFF; /* DMAxCNT_H: sem o bit de ligar */
  if (off >= 0x100 && off < 0x110 && (off & 2)) v &= 0x007F;                  /* TMxCNT_H: sem o bit de ligar */
  if (off == 0x128) v &= 0xFF7F;                                              /* SIOCNT: sem o bit de iniciar a transferência */
  if (off == 0x208) v |= 1;                                                   /* IME ligado: com o I do CPSR ligado nenhuma interrupção é tomada */
  return v;
}
/* regs: 0 = estado normal (o jogo já rodou), a semente muda os valores */
