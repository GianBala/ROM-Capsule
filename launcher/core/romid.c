#include "lang.h"
#include "romid.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hash.h"
#include "plat.h"

#define HDR_N PKN_ROM_HDR_N

/* o logotipo da Nintendo em 0x104..0x133 de todo cartucho de Game Boy */
static const uint8_t GB_LOGO[48] = {0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D, 0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E,
                                    0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99, 0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E, 0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E};

static const char *fam_name(PknFamily f) {
  switch (f) {
    case PKN_FAM_GB: return "Game Boy";
    case PKN_FAM_GBA: return "Game Boy Advance";
    case PKN_FAM_NDS: return "Nintendo DS";
    case PKN_FAM_3DS: return "Nintendo 3DS";
    default: return "?";
  }
}

static PknFamily fam_of_system(const char *s) {
  if (!strcmp(s, "gb") || !strcmp(s, "gbc")) return PKN_FAM_GB;
  if (!strcmp(s, "gba")) return PKN_FAM_GBA;
  if (!strcmp(s, "nds")) return PKN_FAM_NDS;
  if (!strcmp(s, "3ds")) return PKN_FAM_3DS;
  return PKN_FAM_NONE;
}

/* "3,5 GiB", "16 MiB", "1,5 MiB", "786 KiB", "300 B" */
static void fmt_size(uint64_t n, char *out, size_t cap) {
  if (n >= (1u << 30)) {
    if (n % (1u << 30) == 0) snprintf(out, cap, "%llu GiB", (unsigned long long)(n >> 30));
    else { snprintf(out, cap, "%.1f GiB", (double)n / (1 << 30)); for (char *p = out; *p; p++) if (*p == '.') *p = ','; }
  } else if (n >= (1u << 20)) {
    if (n % (1u << 20) == 0) snprintf(out, cap, "%llu MiB", (unsigned long long)(n >> 20));
    else { snprintf(out, cap, "%.1f MiB", (double)n / (1 << 20)); for (char *p = out; *p; p++) if (*p == '.') *p = ','; }
  } else if (n >= 1024) snprintf(out, cap, "%llu KiB", (unsigned long long)((n + 512) >> 10));
  else snprintf(out, cap, "%llu B", (unsigned long long)n);
}

static uint16_t crc16(const uint8_t *p, size_t n) { /* CRC-16/MODBUS: o do cabeçalho do DS */
  uint16_t c = 0xFFFF;
  for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int b = 0; b < 8; b++) c = (c & 1) ? (uint16_t)((c >> 1) ^ 0xA001) : (uint16_t)(c >> 1); }
  return c;
}
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

static int printable(const uint8_t *p, int n) { for (int i = 0; i < n; i++) if (p[i] < 0x20 || p[i] > 0x7E) return 0; return 1; }

/* guarda os bytes do código e a versão imprimível (NUL no meio vira espaço, NUL no fim some) */
static void set_code(PknRomId *o, const uint8_t *p, int n) {
  while (n > 0 && p[n - 1] == 0) n--;
  if (n > (int)sizeof o->raw) n = (int)sizeof o->raw;
  memcpy(o->raw, p, (size_t)n);
  o->raw_len = n;
  for (int i = 0; i < n; i++) o->code[i] = (p[i] >= 0x20 && p[i] <= 0x7E) ? (char)p[i] : ' ';
  o->code[n] = 0;
}

static void damaged(PknRomId *o, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void damaged(PknRomId *o, const char *fmt, ...) {
  o->verdict = PKN_ROM_DAMAGED;
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(o->detail, sizeof o->detail, fmt, ap);
  va_end(ap);
}

int pkn_rom_header(const uint8_t *h, size_t n, uint64_t size, PknRomId *o) {
  memset(o, 0, sizeof *o);
  o->game = -1;
  o->size = size;
  o->verdict = PKN_ROM_UNKNOWN;

  if ((n >= 4 && !memcmp(h, "PK\x03\x04", 4)) || (n >= 6 && !memcmp(h, "7z\xBC\xAF\x27\x1C", 6)) || (n >= 4 && !memcmp(h, "Rar!", 4))) {
    o->verdict = PKN_ROM_ARCHIVE;
    snprintf(o->detail, sizeof o->detail, PKN_T("Arquivo compactado: extraia a ROM antes de selecionar.", "Compressed file: extract the ROM before selecting it."));
    return 0;
  }

  /* DS: o CRC16 do cabeçalho (0x000..0x15D) fica em 0x15E */
  if (n >= 0x160 && crc16(h, 0x15E) == (uint16_t)(h[0x15E] | (h[0x15F] << 8)) && printable(h + 0x0C, 4)) {
    o->family = PKN_FAM_NDS;
    set_code(o, h + 0x0C, 4);
    uint64_t fim9 = (uint64_t)rd32(h + 0x20) + rd32(h + 0x2C), fim7 = (uint64_t)rd32(h + 0x30) + rd32(h + 0x3C);
    uint64_t fim = fim9 > fim7 ? fim9 : fim7, cap = (uint64_t)(128u << 10) << (h[0x14] & 15);
    char a[32], b[32];
    if (size < fim) { o->expected_size = fim; fmt_size(size, a, sizeof a); fmt_size(fim, b, sizeof b); damaged(o, PKN_T("Os programas do cartão vão até %s, mas o arquivo tem %s: ROM incompleta.", "The card's programs extend to %s, but the file is %s: incomplete ROM."), b, a); return 0; }
    if (size > cap) { o->expected_size = cap; fmt_size(size, a, sizeof a); fmt_size(cap, b, sizeof b); damaged(o, PKN_T("O cabeçalho diz %s, mas o arquivo tem %s: ROM com dados a mais.", "The header says %s, but the file is %s: ROM has extra data."), b, a); return 0; }
    return 1;
  }

  /* GBA: 0xB2 = 0x96, o início do logotipo em 0x04 e o complemento do cabeçalho em 0xBD */
  if (n >= 0xC0 && h[0x04] == 0x24 && h[0x05] == 0xFF && h[0x06] == 0xAE && h[0x07] == 0x51 && h[0xB2] == 0x96) {
    o->family = PKN_FAM_GBA;
    set_code(o, h + 0xAC, 4);
    uint8_t x = 0;
    for (int i = 0xA0; i <= 0xBC; i++) x = (uint8_t)(x - h[i]);
    x = (uint8_t)(x - 0x19);
    if (x != h[0xBD]) { damaged(o, PKN_T("O cabeçalho do Game Boy Advance está com o checksum errado: ROM danificada.", "The Game Boy Advance header has a wrong checksum: damaged ROM.")); return 0; }
    if (size < (1u << 20) || size > (32u << 20)) { char a[32]; fmt_size(size, a, sizeof a); damaged(o, PKN_T("Tamanho de ROM de Game Boy Advance fora do normal (%s): ROM incompleta ou danificada.", "Unusual Game Boy Advance ROM size (%s): incomplete or damaged ROM."), a); return 0; }
    return 1;
  }

  /* Game Boy e Color: o logotipo em 0x104, o título em 0x134 (15 bytes; no Crystal há um NUL no meio) e o checksum em 0x14D */
  if (n >= 0x150 && !memcmp(h + 0x104, GB_LOGO, sizeof GB_LOGO)) {
    o->family = PKN_FAM_GB;
    set_code(o, h + 0x134, 15);
    uint8_t x = 0;
    for (int i = 0x134; i <= 0x14C; i++) x = (uint8_t)(x - h[i] - 1);
    if (x != h[0x14D]) { damaged(o, PKN_T("O cabeçalho do Game Boy está com o checksum errado: ROM danificada.", "The Game Boy header has a wrong checksum: damaged ROM.")); return 0; }
    uint64_t esperado = h[0x148] <= 8 ? (uint64_t)(32u << 10) << h[0x148] : 0;
    if (esperado != size) {
      char a[32], b[32];
      fmt_size(size, a, sizeof a);
      o->expected_size = esperado;
      if (esperado) { fmt_size(esperado, b, sizeof b); damaged(o, PKN_T("O cabeçalho diz %s, mas o arquivo tem %s: ROM %s.", "The header says %s, but the file is %s: ROM %s."), b, a, size < esperado ? PKN_T("incompleta", "incomplete") : PKN_T("com dados a mais", "has extra data")); }
      else damaged(o, PKN_T("O tamanho do cartucho no cabeçalho é inválido: ROM danificada.", "The cartridge size in the header is invalid: damaged ROM."));
      return 0;
    }
    return 1;
  }

  /* 3DS: a imagem do cartucho (NCSD) tem uma tabela de até 8 partições em 0x120 (início e tamanho, em unidades de 512 bytes); a primeira é o jogo (NCCH), com o código
   * do produto ("CTR-P-EKJA") em 0x150 e, em 0x18F, o bit 2 que diz se o conteúdo está sem criptografia (o motor não tem chaves) */
  if (n >= 0x200 && !memcmp(h + 0x100, "NCSD", 4)) {
    o->family = PKN_FAM_3DS;
    const uint64_t p0 = (uint64_t)rd32(h + 0x120) * 0x200;
    const uint8_t *c = p0 <= n - 0x200 ? h + p0 : NULL;
    if (!c || memcmp(c + 0x100, "NCCH", 4) != 0 || memcmp(c + 0x150, "CTR-", 4) != 0 || !printable(c + 0x156, 4)) {
      damaged(o, PKN_T("A imagem de Nintendo 3DS não tem o cabeçalho do jogo no lugar esperado: ROM danificada.", "The Nintendo 3DS image does not have the game header in the expected place: damaged ROM."));
      return 0;
    }
    set_code(o, c + 0x156, 4);
    uint64_t fim = 0;
    for (int i = 0; i < 8; i++) { uint64_t e = ((uint64_t)rd32(h + 0x120 + 8 * i) + rd32(h + 0x124 + 8 * i)) * 0x200; if (e > fim) fim = e; }
    if (size < fim) {
      char a[32], b[32];
      o->expected_size = fim;
      fmt_size(size, a, sizeof a); fmt_size(fim, b, sizeof b);
      damaged(o, PKN_T("As partições da imagem vão até %s, mas o arquivo tem %s: ROM incompleta.", "The image's partitions extend to %s, but the file is %s: incomplete ROM."), b, a);
      return 0;
    }
    if (!(c[0x18F] & 4)) {
      o->verdict = PKN_ROM_ENCRYPTED;
      snprintf(o->detail, sizeof o->detail, PKN_T("Esta imagem de Nintendo 3DS está criptografada (código %s): o jogo só abre com uma cópia descriptografada.", "This Nintendo 3DS image is encrypted (code %s): the game only opens from a decrypted copy."), o->code);
      return 0;
    }
    return 1;
  }

  snprintf(o->detail, sizeof o->detail, PKN_T("Este arquivo não parece ser uma ROM de Game Boy, Game Boy Color, Game Boy Advance, Nintendo DS ou Nintendo 3DS.", "This file does not look like a Game Boy, Game Boy Color, Game Boy Advance, Nintendo DS or Nintendo 3DS ROM."));
  return 0;
}

int pkn_ncch_plain(FILE *f, uint64_t off, const uint8_t *c) {
  uint8_t b[0xA0];
  /* o ExHeader repete o ID do programa do NCCH (que nunca é cifrado), o ExeFS lista o ".code" e o RomFS começa por "IVFC": cifrados, seriam bytes sem sentido */
  if (pkn_read_at(f, off + 0x400, b, 8) || memcmp(b, c + 0x118, 8) != 0) return 0;
  if (!rd32(c + 0x1A4) || pkn_read_at(f, off + (uint64_t)rd32(c + 0x1A0) * 0x200, b, sizeof b)) return 0;
  int code = 0;
  for (int i = 0; i < 10; i++) if (!memcmp(b + 16 * i, ".code\0\0\0", 8)) code = 1;
  if (!code) return 0;
  return !rd32(c + 0x1B4) || (!pkn_read_at(f, off + (uint64_t)rd32(c + 0x1B0) * 0x200, b, 4) && !memcmp(b, "IVFC", 4));
}

uint64_t pkn_gb_trimmed(FILE *f, uint64_t size, uint8_t *fill) {
  uint8_t h[0x150], *buf;
  if (size < 0x4000 || pkn_read_at(f, 0, h, sizeof h) || memcmp(h + 0x104, GB_LOGO, sizeof GB_LOGO) != 0 || h[0x148] > 8) return 0;
  const uint64_t full = (uint64_t)(32u << 10) << h[0x148];
  if (size >= full || !(buf = malloc(1u << 20))) return 0;
  uint32_t sum = 0u - h[0x14E] - h[0x14F]; /* a soma não inclui os dois bytes dela */
  uint64_t pos = 0;
  while (pos < size) {
    size_t n = size - pos < (1u << 20) ? (size_t)(size - pos) : 1u << 20;
    if (pkn_read_at(f, pos, buf, n)) break;
    for (size_t i = 0; i < n; i++) sum += buf[i];
    pos += n;
  }
  free(buf);
  if (pos < size) return 0;
  const uint64_t miss = full - size;
  const uint16_t want = (uint16_t)(h[0x14E] << 8 | h[0x14F]);
  if ((uint16_t)sum == want) *fill = 0x00;
  else if ((uint16_t)(sum + (uint32_t)miss * 0xFF) == want) *fill = 0xFF;
  else return 0;
  return miss;
}

int pkn_rom_match(const PknGame *games, int ngames, PknFamily fam, const uint8_t *raw, int raw_len) {
  for (int i = 0; i < ngames; i++) {
    const PknGame *g = &games[i];
    size_t cl = strlen(g->rom_code);
    if (g->soon || cl == 0 || fam_of_system(g->system) != fam) continue;
    if ((size_t)raw_len >= cl && !memcmp(raw, g->rom_code, cl)) return i;
  }
  return -1;
}

static int has_sha1(const char *list, const char *sha) {
  size_t n = strlen(sha);
  for (const char *p = list; *p;) {
    while (*p == ' ') p++;
    const char *e = p;
    while (*e && *e != ' ') e++;
    if ((size_t)(e - p) == n && !strncmp(p, sha, n)) return 1;
    p = e;
  }
  return 0;
}

int pkn_identify_rom(const PknGame *games, int ngames, int selected, const char *path, PknRomId *o, PknProgress progress, void *user) {
  memset(o, 0, sizeof *o);
  o->game = -1;
  uint64_t size;
  FILE *f = (pkn_file_size(path, &size) == 0) ? pkn_fopen(path, "rb") : NULL;
  if (!f) { o->verdict = PKN_ROM_UNREADABLE; snprintf(o->detail, sizeof o->detail, PKN_T("Não foi possível ler o arquivo.", "Could not read the file.")); return PKN_OK; }

  uint8_t *hdr = malloc(HDR_N);
  if (!hdr) { fclose(f); o->verdict = PKN_ROM_UNREADABLE; snprintf(o->detail, sizeof o->detail, PKN_T("Sem memória.", "Out of memory.")); return PKN_OK; }
  size_t got = fread(hdr, 1, HDR_N, f);
  int ok = pkn_rom_header(hdr, got, size, o);
  if (!ok && o->verdict == PKN_ROM_ENCRYPTED) { /* sem a marca de descriptografada: o conteúdo decide (o resto do cabeçalho já foi conferido) */
    const uint32_t p0 = rd32(hdr + 0x120) * 0x200;
    if (pkn_ncch_plain(f, p0, hdr + p0)) { ok = 1; o->verdict = PKN_ROM_UNKNOWN; o->detail[0] = 0; }
  }
  uint8_t fill = 0;
  uint64_t miss = 0;
  if (!ok && o->verdict == PKN_ROM_DAMAGED && o->family == PKN_FAM_GB && size < o->expected_size && (miss = pkn_gb_trimmed(f, size, &fill)) > 0) { /* só falta o espaço vazio do fim: a montagem o devolve */
    ok = 1; o->verdict = PKN_ROM_UNKNOWN; o->expected_size = 0; o->detail[0] = 0;
  }
  if (ok) {
    int idx = pkn_rom_match(games, ngames, o->family, o->raw, o->raw_len);
    if (idx < 0) {
      o->verdict = PKN_ROM_UNKNOWN;
      snprintf(o->detail, sizeof o->detail, PKN_T("ROM de %s não reconhecida (código %s). Não é um jogo deste projeto.", "%s ROM not recognized (code %s). It is not a game from this project."), fam_name(o->family), o->code);
    } else if (selected >= 0 && idx != selected) {
      o->verdict = PKN_ROM_OTHER_GAME;
      o->game = idx;
      snprintf(o->detail, sizeof o->detail, PKN_T("Esta ROM é de %s (%s), não de %s. Selecione o jogo certo na lista.", "This ROM is for %s (%s), not for %s. Pick the right game in the list."), games[idx].name, o->code, games[selected].name);
    } else {
      /* é o jogo certo: o SHA-1 diz se é uma cópia verificada ou outra região/revisão */
      o->game = idx;
      PknSha1 h;
      pkn_sha1_init(&h);
      pkn_sha1_update(&h, hdr, got);
      uint64_t done = got;
      fseek(f, (long)got, SEEK_SET); /* a conferência do conteúdo pode ter andado no arquivo */
      uint8_t *buf = malloc(1u << 20);
      size_t n;
      int canceled = 0;
      while (buf && (n = fread(buf, 1, 1u << 20, f)) > 0) {
        pkn_sha1_update(&h, buf, n);
        done += n;
        if (progress && progress(user, done, size)) { canceled = 1; break; }
      }
      if (buf && miss && !canceled) { /* o SHA-1 é o da ROM inteira, como ela vai para o executável */
        memset(buf, fill, 1u << 20);
        for (uint64_t m = miss; m;) { n = m < (1u << 20) ? (size_t)m : 1u << 20; pkn_sha1_update(&h, buf, n); m -= n; }
      }
      free(buf);
      if (canceled) { free(hdr); fclose(f); return PKN_CANCELED; }
      uint8_t d[20];
      pkn_sha1_final(&h, d);
      pkn_hex(d, 20, o->sha1);
      if (has_sha1(games[idx].rom_sha1, o->sha1)) {
        o->verdict = PKN_ROM_VERIFIED;
        pkn_rom_detail(games, idx, PKN_ROM_VERIFIED, o->code, o->detail, sizeof o->detail);
      } else {
        o->verdict = PKN_ROM_RECOGNIZED;
        pkn_rom_detail(games, idx, PKN_ROM_RECOGNIZED, o->code, o->detail, sizeof o->detail);
      }
    }
  }
  free(hdr);
  fclose(f);
  return PKN_OK;
}

void pkn_rom_detail(const PknGame *games, int game, PknRomVerdict verdict, const char *code, char *out, size_t n) {
  if (verdict == PKN_ROM_VERIFIED) snprintf(out, n, PKN_T("ROM verificada: %s, idêntica à usada nos testes.", "Verified ROM: %s, identical to the one used in the project's tests."), games[game].name);
  else snprintf(out, n, PKN_T("%s (código %s). Esta versão não foi testada no projeto; pode haver diferenças.", "%s (code %s). This version was not tested in the project; there may be differences."), games[game].name, code);
}

const char *pkn_verdict_name(PknRomVerdict v) {
  switch (v) {
    case PKN_ROM_VERIFIED: return "VERIFIED";
    case PKN_ROM_RECOGNIZED: return "RECOGNIZED";
    case PKN_ROM_OTHER_GAME: return "OTHER_GAME";
    case PKN_ROM_UNKNOWN: return "UNKNOWN";
    case PKN_ROM_DAMAGED: return "DAMAGED";
    case PKN_ROM_ARCHIVE: return "ARCHIVE";
    case PKN_ROM_ENCRYPTED: return "ENCRYPTED";
    default: return "UNREADABLE";
  }
}
