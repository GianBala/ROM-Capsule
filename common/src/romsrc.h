#pragma once
/* De onde a ROM sai: um arquivo e, dentro dele, a faixa [offset, offset + size). O executável com a ROM embutida passa o PRÓPRIO caminho com --rom-offset e --rom-size
 * (packrun.c), e o motor lê a ROM de lá: nada se extrai, não sobra uma segunda cópia no disco. Sem as opções a ROM é o arquivo inteiro (offset 0, size 0 = até o fim). */
#include <stdint.h>
#include <stdio.h>

typedef struct {
  uint64_t offset, size;
} RomRange;

/* a faixa pedida na linha de comando; só o frontend (main_single.c e o main do DS) a define */
extern RomRange g_rom_range;

static inline int rom_seek64(FILE *f, uint64_t pos, int whence) {
#ifdef _WIN32
  return _fseeki64(f, (long long)pos, whence);
#else
  return fseeko(f, (off_t)pos, whence);
#endif
}

static inline long long rom_tell64(FILE *f) {
#ifdef _WIN32
  return _ftelli64(f);
#else
  return (long long)ftello(f);
#endif
}

/* Abre `path` para leitura, confere que a faixa cabe no arquivo e deixa o arquivo no primeiro byte da ROM; *n recebe o tamanho da ROM (size, ou o resto do arquivo quando
 * size é 0). NULL: o arquivo não abre, ou a faixa não cabe nele, ou a ROM passa de 2 GiB (os motores que usam isto carregam a ROM inteira na memória). */
static inline FILE *rom_open_at(const char *path, uint64_t offset, uint64_t size, long *n) {
  FILE *f = fopen(path, "rb");
  if (!f) return NULL;
  long long total = rom_seek64(f, 0, SEEK_END) == 0 ? rom_tell64(f) : -1;
  if (total < 0 || offset > (uint64_t)total) { fclose(f); return NULL; }
  uint64_t len = size ? size : (uint64_t)total - offset;
  if (len > (uint64_t)total - offset || len > 0x7FFFFFFFu || rom_seek64(f, offset, SEEK_SET) != 0) { fclose(f); return NULL; }
  *n = (long)len;
  return f;
}
