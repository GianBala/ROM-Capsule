/* Slot 2 do DS: cartucho de GBA (ROM e Flash de 128 KiB) para o Pal Park. Código nosso, escrito do GBATEK; ver slot2.h. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compat.h"
#include <unistd.h>

#include "romsrc.h"
#include "savefile.h"
#include "slot2.h"

enum { FLASH_MAN = 0x62, FLASH_DEV = 0x13 }; /* Sanyo de 128 KiB: o GBATEK lista "1362h" (dispositivo no byte alto, fabricante no baixo) */

static void fail(Slot2 *s, const char *why, const char *path) {
  fprintf(stderr, "error: slot 2: %s: %s\n", why, path);
  snprintf(s->warn, sizeof s->warn, "Não foi possível usar o cartucho de GBA %s.\n\n%s", path, why);
}

/* Trava o save do GBA (<save>.lock, o mesmo arquivo que o jogo de GBA usa): o DS e o GBA nunca abrem o mesmo save juntos. false só quando outra janela já tem a trava;
 * qualquer outro erro (pasta sem permissão...) abre sem trava, com aviso. */
static bool save_lock(Slot2 *s) {
  s->lock_fd = -1;
  char lp[sizeof s->sav_path + 8];
  snprintf(lp, sizeof lp, "%s.lock", s->sav_path);
  int fd = open(lp, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
  if (fd < 0) { savefile_lock_failed(s->warn, sizeof s->warn, s->sav_path, errno); return true; }
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
    int e = errno; bool busy = e == EWOULDBLOCK;
    close(fd);
    if (busy) {
      s->lock_busy = true;
      fprintf(stderr, "%s: outra janela já está usando este save do GBA; feche-a antes de usar o cartucho no DS\n", s->sav_path);
      snprintf(s->warn, sizeof s->warn, "O save do cartucho de GBA %s já está em uso por outra janela (o próprio jogo de GBA, ou outro DS).\n\nFeche-a antes de usar este cartucho no slot 2.", s->sav_path);
    } else savefile_lock_failed(s->warn, sizeof s->warn, s->sav_path, e);
    return !busy;
  }
  s->lock_fd = fd;
  return true;
}

static void load_save(Slot2 *s) {
  memset(s->flash, 0xFF, sizeof s->flash);
  FILE *f = fopen(s->sav_path, "rb");
  if (!f) return;                                   /* sem arquivo: Flash apagada; o arquivo nasce na primeira gravação */
  long len = savefile_size(f);
  if (len == S2_FLASH_SIZE && fread(s->flash, 1, S2_FLASH_SIZE, f) == S2_FLASH_SIZE) { fclose(f); return; }
  fclose(f);
  if (len == 0) return;
  memset(s->flash, 0xFF, sizeof s->flash);
  char copy[1100];
  if (savefile_keep_copy(s->sav_path, copy, sizeof copy)) {
    savefile_warn_addf(s->warn, sizeof s->warn, "O save do cartucho de GBA %s não tem os 131072 bytes da Flash de 128 KiB.\n\nUma cópia do original foi guardada em %s e o cartucho começa com a Flash apagada.", s->sav_path, copy);
  } else {
    savefile_warn_addf(s->warn, sizeof s->warn, "O save do cartucho de GBA %s não tem os 131072 bytes da Flash de 128 KiB e não foi possível guardar uma cópia dele.\n\nPara não perder o original, o cartucho roda sem gravar.", s->sav_path);
    s->sav_path[0] = 0;
  }
  fprintf(stderr, "%s\n", s->warn);
}

bool slot2_load(Slot2 *s, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path) {
  memset(s, 0, sizeof *s);
  s->lock_fd = -1;
  long n;
  FILE *f = rom_open_at(rom_path, rom_offset, rom_size, &n);
  if (!f) { fail(s, "O arquivo não existe ou não pode ser lido.", rom_path); return false; }
  if (n < S2_ROM_MIN || n > S2_ROM_MAX) { fclose(f); fail(s, "O arquivo não parece uma ROM de Game Boy Advance (uma ROM tem de 192 bytes a 32 MB).", rom_path); return false; }
  s->rom = malloc((size_t)n);
  if (!s->rom) { fclose(f); fail(s, "Memória insuficiente para carregar a ROM.", rom_path); return false; }
  if (fread(s->rom, 1, (size_t)n, f) != (size_t)n) { fclose(f); fail(s, "Não foi possível ler o arquivo inteiro.", rom_path); slot2_free(s); return false; }
  fclose(f);
  s->rom_size = (size_t)n;
  s->rom_cap = 1;
  while (s->rom_cap < s->rom_size) s->rom_cap <<= 1;
  memset(s->flash, 0xFF, sizeof s->flash);
  if (sav_path && *sav_path) {
    snprintf(s->sav_path, sizeof s->sav_path, "%s", sav_path);
    if (!save_lock(s)) { slot2_free(s); return false; }
    load_save(s);
  }
  return true;
}

void slot2_free(Slot2 *s) {
  free(s->rom);
  s->rom = NULL;
  if (s->lock_fd > 0) close(s->lock_fd);
  s->lock_fd = -1;
}

uint32_t slot2_read(Slot2 *s, uint32_t a, int size, bool owner) {
  if (!owner) return 0; /* a CPU sem os direitos do slot lê zero em toda a faixa (GBATEK) */
  if ((a >> 24) == 0x0A) { /* "SRAM": a Flash, 16 bits de endereço e 8 de dado; leitura larga repete o byte */
    uint32_t o = a & 0xFFFF;
    uint32_t b = (s->id_mode && o < 2) ? (o == 0 ? FLASH_MAN : FLASH_DEV) : s->flash[(s->bank ? S2_BANK : 0) + o];
    return size == 1 ? b : size == 2 ? b * 0x0101u : b * 0x01010101u;
  }
  uint32_t off = a & 0x01FFFFFF;                  /* ROM: 32 MiB endereçáveis, espelhada pela capacidade do chip */
  off &= (uint32_t)(s->rom_cap - 1);
  uint32_t v = 0;
  for (int i = 0; i < size; i++) {
    size_t p = (size_t)off + (size_t)i;
    uint32_t b = p < s->rom_size ? s->rom[p] : 0xFF; /* dentro da capacidade mas depois do fim do arquivo: o chip não responde (barramento alto) */
    v |= b << (8 * i);
  }
  return v;
}

/* Comandos da Flash (GBATEK, "GBA Cart Backup Flash ROM"): AA em 5555, 55 em 2AAA, e então o comando em 5555 (ou o setor, no 30). Gravar um byte só zera bits; apagar enche de 0xFF. */
static void flash_write(Slot2 *s, uint32_t o, uint8_t v) {
  uint8_t *bank = s->flash + (s->bank ? S2_BANK : 0);
  if (s->write_armed) { bank[o] &= v; s->write_armed = false; s->dirty = true; s->cmd = 0; return; }
  if (s->bank_armed && o == 0) { s->bank = v & 1; s->bank_armed = false; s->cmd = 0; return; }
  if (s->cmd == 0) {
    if (o == 0x5555 && v == 0xAA) s->cmd = 1;
    else if (v == 0xF0) s->id_mode = false;       /* F0 sozinho encerra o modo de identificação */
    return;
  }
  if (s->cmd == 1) { s->cmd = (o == 0x2AAA && v == 0x55) ? 2 : 0; return; }
  s->cmd = 0;                                      /* terceiro passo: o comando */
  if (s->erase_armed) {
    s->erase_armed = false;
    if (o == 0x5555 && v == 0x10) { memset(s->flash, 0xFF, sizeof s->flash); s->dirty = true; }
    else if (v == 0x30) { memset(&bank[o & 0xF000], 0xFF, S2_SECTOR); s->dirty = true; }
    return;
  }
  if (o != 0x5555) return;
  switch (v) {
  case 0x90: s->id_mode = true; break;
  case 0xF0: s->id_mode = false; break;
  case 0x80: s->erase_armed = true; break;
  case 0xA0: s->write_armed = true; break;
  case 0xB0: s->bank_armed = true; break;
  default: break;
  }
}

void slot2_write(Slot2 *s, uint32_t a, uint32_t v, int size, bool owner) {
  (void)size;
  if (!owner || (a >> 24) != 0x0A) return; /* a ROM não grava; sem o direito do slot a escrita se perde */
  flash_write(s, a & 0xFFFF, (uint8_t)v);  /* o barramento é de 8 bits: de uma escrita larga só o byte do endereço chega */
}

static bool copy_file(const char *from, const char *to) {
  FILE *in = fopen(from, "rb");
  if (!in) return false;
  FILE *out = fopen(to, "wb");
  bool ok = out != NULL;
  char buf[4096];
  size_t n;
  while (ok && (n = fread(buf, 1, sizeof buf, in)) > 0) ok = fwrite(buf, 1, n, out) == n;
  ok = ok && !ferror(in);
  fclose(in);
  if (out) { ok = fflush(out) == 0 && fsync(fileno(out)) == 0 && ok; ok = fclose(out) == 0 && ok; }
  if (!ok) remove(to);
  return ok;
}

void slot2_flush(Slot2 *s) {
  if (!s->rom || !s->dirty || !s->sav_path[0]) return;
  char tmp[sizeof s->sav_path + 8], bak[sizeof s->sav_path + 8];
  if (!s->backed_up) { /* cópia de segurança do save original, uma vez, antes da primeira gravação (nunca sobrescreve uma que já exista) */
    snprintf(bak, sizeof bak, "%s.bak", s->sav_path);
    if (access(s->sav_path, F_OK) == 0 && access(bak, F_OK) != 0) copy_file(s->sav_path, bak);
    s->backed_up = true;
  }
  snprintf(tmp, sizeof tmp, "%s.tmp", s->sav_path);
  FILE *f = fopen(tmp, "wb");
  bool ok = f != NULL;
  int e = errno;
  if (f) {
    ok = fwrite(s->flash, 1, sizeof s->flash, f) == sizeof s->flash;
    ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok; /* o conteúdo chega ao disco antes do rename trocar o arquivo antigo */
    ok = fclose(f) == 0 && ok;
    if (!ok) e = errno;
  }
  if (ok && rename(tmp, s->sav_path) == 0) { s->dirty = false; s->failed = false; return; }
  if (ok) e = errno;
  if (f) remove(tmp);
  fprintf(stderr, "error: cannot write save: %s: %s\n", s->sav_path, strerror(e));
  if (!s->failed) {
    s->failed = true;
    snprintf(s->warn, sizeof s->warn, "Não foi possível gravar o save do cartucho de GBA em %s (%s).\n\nO programa tenta de novo; se você fechar agora, o que o jogo gravou no cartucho nesta sessão será perdido.", s->sav_path, strerror(e));
  }
}
