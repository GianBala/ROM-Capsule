#pragma once
/* Slot 2 do DS (a fenda de 32 pinos do GBA), usado pelo Pal Park: a ROM de um cartucho de GBA em 0x08000000 e o chip de Flash de 128 KiB do save dele em 0x0A000000.
 * Código nosso, escrito a partir do GBATEK ("DS Cartridge GBA Slot", "GBA Cartridges", "GBA Cart Backup Flash ROM"). Sem cartucho (rom == NULL) o motor devolve o barramento
 * vazio como sempre (nada muda para quem não usa --slot2). */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { S2_FLASH_SIZE = 0x20000, S2_BANK = 0x10000, S2_SECTOR = 0x1000, S2_ROM_MAX = 32 << 20, S2_ROM_MIN = 0xC0 };

typedef struct {
  uint8_t *rom;            /* cópia própria da ROM; NULL = sem cartucho */
  size_t rom_size;
  size_t rom_cap;          /* a menor potência de 2 que comporta a ROM: o chip de ROM não liga as linhas de endereço acima dela, então ler além do fim espelha */
  uint8_t flash[S2_FLASH_SIZE];
  uint8_t bank;            /* banco de 64 KiB visível na janela de 0x0A000000 */
  uint8_t cmd;             /* passo da sequência de comando: 0 nada, 1 recebeu AA em 5555, 2 recebeu 55 em 2AAA */
  bool id_mode, erase_armed, write_armed, bank_armed;
  bool dirty;              /* a Flash mudou desde a última gravação no disco */
  bool failed;             /* a última gravação do save falhou (volta a false quando uma der certo) */
  bool backed_up;          /* a cópia de segurança do save original já foi feita nesta sessão */
  char sav_path[1024];     /* vazio = o save não vai para o disco */
  char warn[1200];         /* aviso para o usuário (save de tamanho inesperado, falha de gravação, trava ocupada) */
  int lock_fd;             /* trava do save do GBA (-1 = sem trava) */
  bool lock_busy;          /* outra janela (de GBA ou de DS) já usa este save */
} Slot2;

/* Carrega a ROM (o arquivo inteiro, ou a faixa [offset, offset + size) dele quando o executável do jogo de GBA a embute) e o save (Flash de 128 KiB; arquivo ausente = Flash
 * apagada). false: ROM inválida ou trava ocupada; o motivo fica em s->warn. */
bool slot2_load(Slot2 *s, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path);
void slot2_free(Slot2 *s);
/* Leitura e escrita pelo barramento: `a` é o endereço completo (0x08000000 a 0x0AFFFFFF), `size` 1, 2 ou 4, `owner` = esta CPU tem o direito do slot (EXMEMCNT bit 7). Quem não tem lê 0. */
uint32_t slot2_read(Slot2 *s, uint32_t a, int size, bool owner);
void slot2_write(Slot2 *s, uint32_t a, uint32_t v, int size, bool owner);
void slot2_flush(Slot2 *s);   /* grava o save no disco (arquivo temporário e troca; a primeira vez guarda uma cópia do original em <save>.bak) */
