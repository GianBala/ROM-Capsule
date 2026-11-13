/* Prova por força bruta: o guarda ((op >> 25) & 7) == 0 antes dos padrões especiais de arm_exec escolhe o MESMO ramo que a cadeia antiga, para as 2^32 instruções,
 * no ARM9 (is9 = 1) e no ARM7 (is9 = 0). Retorno: 0 = nenhum padrão especial (cai no switch), 1..7 = qual padrão. */
#include <stdint.h>
#include <stdio.h>

__attribute__((noinline)) static int sel_antigo(uint32_t op, int is9) {
  if ((op & 0x0FFFFFF0) == 0x012FFF10) return 1;
  if (is9) {
    if ((op & 0x0FFFFFF0) == 0x012FFF30) return 2;
    if ((op & 0x0FFF0FF0) == 0x016F0F10) return 3;
    if ((op & 0x0F900FF0) == 0x01000050) return 4;
    if ((op & 0x0F900090) == 0x01000080) return 5;
    if ((op & 0x0E1000D0) == 0x000000D0) return 6;
    if ((op & 0xFFF000F0) == 0xE1200070) return 7;
  }
  return 0;
}
__attribute__((noinline)) static int sel_novo(uint32_t op, int is9) {
  if (((op >> 25) & 7) == 0) {
    if ((op & 0x0FFFFFF0) == 0x012FFF10) return 1;
    if (is9) {
      if ((op & 0x0FFFFFF0) == 0x012FFF30) return 2;
      if ((op & 0x0FFF0FF0) == 0x016F0F10) return 3;
      if ((op & 0x0F900FF0) == 0x01000050) return 4;
      if ((op & 0x0F900090) == 0x01000080) return 5;
      if ((op & 0x0E1000D0) == 0x000000D0) return 6;
      if ((op & 0xFFF000F0) == 0xE1200070) return 7;
    }
  }
  return 0;
}
int main(void) {
  unsigned long long ruim = 0, por_ramo[8] = {0};
  for (uint64_t i = 0; i < (1ull << 32); i++) {
    uint32_t op = (uint32_t)i;
    for (int is9 = 0; is9 < 2; is9++) {
      int a = sel_antigo(op, is9), b = sel_novo(op, is9);
      if (a != b) { if (ruim < 5) printf("DIFERE op=%08X is9=%d antigo=%d novo=%d\n", op, is9, a, b); ruim++; }
      por_ramo[a]++;
    }
  }
  printf("2^32 instrucoes x 2 processadores = %llu casos; divergencias: %llu\n", 2ull * (1ull << 32), ruim);
  printf("casos por ramo (0=nenhum, 1=BX, 2=BLX, 3=CLZ, 4=QOP, 5=SMUL, 6=DWORD, 7=BKPT):");
  for (int k = 0; k < 8; k++) printf(" %llu", por_ramo[k]);
  printf("\n");
  return ruim != 0;
}
