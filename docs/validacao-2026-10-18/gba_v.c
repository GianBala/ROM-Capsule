#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include "game.h"
#include "gba.h"
#include "rtc.c"
bool bios_swi(GBA *g, int num);
static GBA g;
static void hang(int s) { (void)s; puts("TRAVOU (alarm de 2 s)"); fflush(stdout); _exit(3); }
int main(int argc, char **argv) {
  const char *t = argv[1]; signal(SIGALRM, hang); alarm(2);
  memset(&g, 0, sizeof g);
  if (!strcmp(t, "c01")) { /* ponteiro do SaveBlock2 enorme na IWRAM */
    g.has_rtc = true; g.rtc_off_kind = 2; g.rtc_off_addr = 0x03005D90; uint32_t v = 0xFFFFFF66; memcpy(g.iwram + 0x5D90, &v, 4);
    printf("game_offset=%lld\n", (long long)game_offset(&g));
  }
  if (!strcmp(t, "c01ok")) { /* ponteiro normal */
    g.has_rtc = true; g.rtc_off_kind = 2; g.rtc_off_addr = 0x03005D90; uint32_t v = 0x02024000; memcpy(g.iwram + 0x5D90, &v, 4);
    g.ewram[0x24098 + 0] = 1; printf("game_offset=%lld (esperado 86400)\n", (long long)game_offset(&g));
  }
  if (!strcmp(t, "c14")) { g.r[0] = 0x80000000; g.r[1] = 1; bios_swi(&g, 0x06); printf("Div: r0=%08X r1=%08X r3=%08X\n", g.r[0], g.r[1], g.r[3]); }
  if (!strcmp(t, "c03a")) { /* BitUnPack: len=1, sw=0, dw=8 */
    g.r[0] = 0x02000000; g.r[1] = 0x02001000; g.r[2] = 0x02000100; g.ewram[0x100] = 1; g.ewram[0x102] = 0; g.ewram[0x103] = 8; bios_swi(&g, 0x10); puts("terminou"); }
  if (!strcmp(t, "c03b")) { /* Huffman: tamanho 1, largura 0 */
    uint32_t hdr = (1u << 8) | 0; memcpy(g.ewram, &hdr, 4); g.r[0] = 0x02000000; g.r[1] = 0x02001000; bios_swi(&g, 0x13); puts("terminou"); }
  if (!strcmp(t, "c07")) { g.iwram[0x7FFA] = 1; bios_swi(&g, 0x00); printf("SoftReset com seletor=1: pc=%08X (RAM seria 02000000)\n", g.pc); }
  return 0;
}
