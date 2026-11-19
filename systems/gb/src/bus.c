#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compat.h"
#include <unistd.h>

#include "gb.h"
#include "iotrace.h"
#include "romsrc.h"
#include "savefile.h"

/* Erro de carga: vai para o terminal e, em português e com o motivo, para o aviso que a casca mostra ao usuário (a carga volta false). */
static void fail(GB *g, const char *msg, const char *why, const char *path) {
  fprintf(stderr, "error: %s: %s\n", msg, path);
  snprintf(g->warn, sizeof g->warn, "Não foi possível abrir %s.\n\n%s", path, why);
}

/* Erro ao gravar o save: vai para o terminal e, uma vez por falha seguida (até uma gravação dar certo), para o aviso que a casca mostra ao usuário. */
static void save_write_failed(GB *g, const char *path, int err) {
  fprintf(stderr, "error: cannot write save: %s: %s\n", path, strerror(err));
  if (g->save_failed) return;
  g->save_failed = true;
  snprintf(g->warn, sizeof g->warn, "Não foi possível gravar o save em %s (%s).\n\nO jogo continua e o programa tenta de novo; se você fechar agora, o progresso desde o último save será perdido. Confira o espaço em disco e as permissões da pasta.", path, strerror(err));
}

/* Trava o save com flock() num arquivo ao lado (<save>.lock): duas janelas com o mesmo save gravariam uma por cima da outra e o progresso
 * de uma se perderia. false só quando outra janela já tem a trava; qualquer outro erro (pasta sem permissão...) abre sem trava. */
static bool save_lock(GB *g) {
  g->lock_fd = -1;
  char lp[sizeof g->sav_path + 8];
  snprintf(lp, sizeof lp, "%s.lock", g->sav_path);
  int fd = open(lp, O_RDWR | O_CREAT | O_CLOEXEC, 0644);
  if (fd < 0) { savefile_lock_failed(g->warn, sizeof g->warn, g->sav_path, errno); return true; }
  if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
    int e = errno; bool busy = e == EWOULDBLOCK;
    close(fd);
    if (busy) {
      g->lock_busy = true;
      fprintf(stderr, "%s: outra janela deste jogo já está usando este save; feche-a ou abra esta com --perfil 2\n", g->sav_path);
    }
    if (!busy) savefile_lock_failed(g->warn, sizeof g->warn, g->sav_path, e);
    return !busy;
  }
  g->lock_fd = fd;
  return true;
}

/* Um save de tamanho que este jogo não usa vai ser regravado com o tamanho certo: antes disso o original é copiado para <save>.orig; se nem a cópia é possível, o jogo roda sem gravar
 * (sem caminho, o save não vai para o disco e o arquivo original fica como está). */
static void save_odd_size(GB *g, long got, size_t want) {
  char copy[1100];
  if (savefile_keep_copy(g->sav_path, copy, sizeof copy)) {
    savefile_warn_addf(g->warn, sizeof g->warn, "O arquivo de save %s tem %ld bytes, mas este jogo usa %zu.\n\nUma cópia do original foi guardada em %s. O jogo usa o que couber e o arquivo será regravado com o tamanho certo quando o jogo salvar.", g->sav_path, got, want, copy);
  } else {
    savefile_warn_addf(g->warn, sizeof g->warn, "O arquivo de save %s tem %ld bytes, mas este jogo usa %zu, e não foi possível guardar uma cópia dele.\n\nPara não perder o original, o jogo roda sem gravar: o progresso desta sessão não será salvo.", g->sav_path, got, want);
    g->sav_path[0] = 0;
  }
  fprintf(stderr, "%s\n", g->warn);
}

bool gb_load(GB *g, const char *rom_path, const char *sav_path) { return gb_load_at(g, rom_path, 0, 0, sav_path); }

bool gb_load_at(GB *g, const char *rom_path, uint64_t rom_offset, uint64_t rom_size, const char *sav_path) {
  memset(g, 0, sizeof *g);
  ppu_palette_init(g);
  g->lock_fd = -1;
  long n;
  FILE *f = rom_open_at(rom_path, rom_offset, rom_size, &n); /* o arquivo inteiro, ou a faixa dele onde o executável embutiu a ROM */
  if (!f) { fail(g, "cannot open ROM", "O arquivo não existe ou não pode ser lido.", rom_path); return false; }
  if (n < 0x8000 || n > (8 << 20)) { fclose(f); fail(g, "not a Game Boy ROM", "O arquivo não parece uma ROM de Game Boy (uma ROM tem de 32 KB a 8 MB).", rom_path); return false; }
  g->rom = malloc(n);
  if (!g->rom) { fclose(f); fail(g, "out of memory", "Memória insuficiente para carregar a ROM.", rom_path); return false; }
  if (fread(g->rom, 1, n, f) != (size_t)n) { fclose(f); fail(g, "short read", "Não foi possível ler o arquivo inteiro.", rom_path); gb_free(g); return false; }
  fclose(f);
  g->rom_size = n;
  g->rom_banks = n / 0x4000;
  if (g->rom_banks & (g->rom_banks - 1)) { fail(g, "ROM size is not a power of two banks", "O tamanho do arquivo não é uma quantidade de bancos de 16 KB que seja potência de 2.", rom_path); gb_free(g); return false; }

  /* ponytail: MBC3 sem RTC (0x11-0x13) e MBC5 (0x19-0x1E); Pokemon Red/Blue é MBC3. O Yellow (MBC5) roda no motor gbc, mas o MBC5 continua aceito e testado aqui.
   * Sem MBC1/MBC2/sem-MBC/RTC: acrescentar quando outro cartucho precisar. */
  uint8_t type = g->rom[0x147];
  g->mbc = type >= 0x11 && type <= 0x13 ? 3 : type >= 0x19 && type <= 0x1E ? 5 : 0;
  g->mbc_rumble = type >= 0x1C && type <= 0x1E;
  if (!g->mbc) {
    fprintf(stderr, "error: unsupported cartridge type 0x%02X (only MBC3 and MBC5)\n", type);
    snprintf(g->warn, sizeof g->warn, "Não foi possível abrir %s.\n\nEste motor só aceita cartuchos MBC3 e MBC5; o tipo 0x%02X não é suportado.", rom_path, type);
    gb_free(g);
    return false;
  }
  static const size_t ram_sizes[] = {0, 0x800, 0x2000, 0x8000, 0x20000, 0x10000};
  g->sram_size = g->rom[0x149] < 6 ? ram_sizes[g->rom[0x149]] : 0;
  if (g->sram_size) {
    g->sram = calloc(1, g->sram_size);
    if (!g->sram) { fail(g, "out of memory", "Memória insuficiente para a RAM do cartucho.", rom_path); gb_free(g); return false; }
    snprintf(g->sav_path, sizeof g->sav_path, "%s", sav_path);
    if (!save_lock(g)) { gb_free(g); return false; }
    FILE *s = fopen(g->sav_path, "rb");
    if (s) {
      long sz = savefile_size(s);
      if (sz > 0 && (size_t)sz != g->sram_size) save_odd_size(g, sz, g->sram_size);
      if (fread(g->sram, 1, g->sram_size, s) == 0) { /* empty save: keep zeros */ }
      fclose(s);
    }
  }

  g->rom_bank = 1;
  g->pc = 0x100;
  g->sp = 0xFFFE;
  /* post-boot-ROM DMG state */
  g->r[7] = 0x01; g->f = 0xB0;
  g->r[0] = 0x00; g->r[1] = 0x13; g->r[2] = 0x00; g->r[3] = 0xD8; g->r[4] = 0x01; g->r[5] = 0x4D;
  g->sysclk = 0xABCC;
  g->io[0x00] = 0x00; g->io[0x02] = 0x7E; g->io[0x46] = 0xFF; g->io[0x07] = 0xF8; g->io[0x0F] = 0x01;
  g->io[0x40] = 0x91; g->io[0x41] = 0x85; g->io[0x47] = 0xFC; g->io[0x48] = 0xFF; g->io[0x49] = 0xFF;
  /* o vídeo logo depois da BIOS, em pleno VBlank: no fim da linha 153 (LY já lê 0, faltam 56 pontos) */
  g->ppu_mode = 1;
  g->ppu_phase = 3;
  g->ppu_ly = 154;
  g->io[0x44] = 0;
  g->ppu_dot = 448 - 56;
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) g->fb[i] = 0xFFFFFFFF;
  apu_reset(g);
  return true;
}

/* Grava num arquivo temporário e troca pelo save com rename(): uma queda no meio da gravação não pode deixar um arquivo pela metade. */
void gb_save(GB *g) {
  if (!g->sram || !g->sram_dirty) return;
  if (!g->sav_path[0]) { g->sram_dirty = false; return; } /* o save original de tamanho inesperado não pôde ser copiado: esta sessão não grava */
  char tmp[sizeof g->sav_path + 8];
  snprintf(tmp, sizeof tmp, "%s.tmp", g->sav_path);
  FILE *f = fopen(tmp, "wb");
  if (!f) { save_write_failed(g, tmp, errno); return; }
  bool ok = fwrite(g->sram, 1, g->sram_size, f) == g->sram_size;
  ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
  ok = fclose(f) == 0 && ok;
  if (!ok || rename(tmp, g->sav_path) != 0) { int e = errno; remove(tmp); save_write_failed(g, g->sav_path, e); return; }
  g->sram_dirty = false;
  g->save_failed = false;
}

void gb_free(GB *g) {
  gb_save(g);
  free(g->rom);
  free(g->sram);
  g->rom = g->sram = NULL;
  if (g->lock_fd > 0) close(g->lock_fd); /* 0 é o estado de uma máquina que nunca foi carregada */
  g->lock_fd = -1;
}

/* O sinal do timer é o bit do contador escolhido pelo TAC, ligado pelo bit de habilitação; o TIMA anda quando ele cai. */
static const uint8_t tac_bit[4] = {9, 3, 5, 7};
static inline bool timer_sig(const GB *g) {
  uint8_t tac = g->io[0x07];
  return (tac & 4) && ((g->sysclk >> tac_bit[tac & 3]) & 1);
}
/* Estouro: o TIMA fica 0 por um ciclo de máquina e só então recebe o TMA, com o pedido de interrupção. */
static inline void tima_inc(GB *g) {
  if (++g->io[0x05] == 0) g->tima_state = 1;
}

/* Registradores que existem no Game Boy original: o resto de FF00-FF7F não responde (lê 0xFF e ignora escritas). */
static bool io_known(uint8_t r) {
  return (r <= 0x07 && r != 0x03) || r == 0x0F || (r >= 0x10 && r <= 0x4B);
}

static uint8_t io_read_raw(GB *g, uint16_t a);
static uint8_t io_read(GB *g, uint16_t a) { uint8_t v_ = io_read_raw(g, a); IOTRACE(0, 0, 0xFF00u | (a & 0xFF), 1, v_, g->pc); return v_; }
static uint8_t io_read_raw(GB *g, uint16_t a) {
  if (!io_known(a & 0xFF)) return 0xFF;
  switch (a & 0xFF) {
  case 0x00: {
    uint8_t sel = g->io[0] & 0x30, v = 0x0F;
    if (!(sel & 0x10)) v &= ~(g->joy & 0x0F);
    if (!(sel & 0x20)) v &= ~(g->joy >> 4);
    return 0xC0 | sel | v;
  }
  case 0x04: return g->sysclk >> 8;
  case 0x0F: return g->io[0x0F] | 0xE0;
  case 0x41: {
    bool on = g->io[0x40] & 0x80;
    return 0x80 | (g->io[0x41] & 0x78) | (g->lyc_flag ? 4 : 0) | (on ? ppu_stat_mode(g) : 0);
  }
  case 0x10 ... 0x3F: return apu_read(g, a);
  default: return g->io[a & 0x7F];
  }
}

static void io_write(GB *g, uint16_t a, uint8_t v) {
  if (!io_known(a & 0xFF)) return;
  switch (a & 0xFF) {
  case 0x00: g->io[0] = v & 0x30; break;
  case 0x01: g->io[1] = v; serial_sb_write(g, v); break;
  case 0x02:
    g->io[2] = v | 0x7E;
    serial_sc_write(g, v);
    break;
  case 0x04: { bool sig = timer_sig(g), fs = (g->sysclk >> (APU_DBL(g) ? 13 : 12)) & 1; g->sysclk = 0; if (sig) tima_inc(g); if (fs) apu_div_event(g); break; } /* zerar o contador pode derrubar o sinal do timer e do sequenciador do som */
  case 0x05:
    if (g->tima_state == 2) break; /* no ciclo da recarga o TIMA é o TMA e não aceita escrita */
    g->tima_state = 0;             /* escrever no ciclo em que ele lê 0 cancela a recarga e a interrupção */
    g->io[0x05] = v;
    break;
  case 0x06:
    g->io[0x06] = v;
    if (g->tima_state == 2) g->io[0x05] = v; /* no ciclo da recarga o TIMA acompanha o TMA */
    break;
  case 0x07: { bool sig = timer_sig(g); g->io[0x07] = v | 0xF8; if (sig && !timer_sig(g)) tima_inc(g); break; }
  case 0x0F: g->io[0x0F] = v & 0x1F; break;
  case 0x40: { uint8_t old = g->io[0x40]; g->io[0x40] = v; ppu_lcdc_write(g, old, v); break; }
  case 0x41: ppu_stat_write(g, v); break;
  case 0x44: break;
  case 0x45: ppu_lyc_write(g, v); break;
  case 0x46: /* DMA de OAM: o primeiro byte sai dois ciclos depois e cada um leva um ciclo; os conflitos de barramento valem desde a escrita */
    g->io[0x46] = v;
    g->dma_src = (v >= 0xE0 ? v & 0xDF : v) << 8;
    g->dma_left = 0xA0;
    g->dma_wait = 2;
    break;
  case 0x10 ... 0x3F: apu_write(g, a, v); break;
  default: g->io[a & 0x7F] = v;
  }
}

uint8_t gb_read(GB *g, uint16_t a) {
  switch (a >> 12) {
  case 0: case 1: case 2: case 3: return g->rom[a];
  case 4: case 5: case 6: case 7: return g->rom[(g->rom_bank & (g->rom_banks - 1)) * 0x4000 + (a - 0x4000)];
  case 8: case 9: return g->vram[a & 0x1FFF];
  case 0xA: case 0xB:
    if (!g->ram_en || !g->sram || g->ram_bank * 0x2000u >= g->sram_size) return 0xFF; /* inclui o RTC do MBC3 (bancos 8-0xC) */
    return g->sram[(g->ram_bank * 0x2000 + (a & 0x1FFF)) % g->sram_size];
  case 0xC: case 0xD: case 0xE: return g->wram[a & 0x1FFF];
  default:
    if (a < 0xFE00) return g->wram[a & 0x1FFF];
    if (a < 0xFEA0) return g->oam[a - 0xFE00];
    if (a < 0xFF00) return 0xFF;
    if (a < 0xFF80) return io_read(g, a);
    if (a < 0xFFFF) return g->hram[a - 0xFF80];
    return g->ie;
  }
}

void gb_write(GB *g, uint16_t a, uint8_t v) {
  switch (a >> 12) {
  case 0: case 1:
    g->ram_en = (v & 0x0F) == 0x0A;
    if (!g->ram_en) gb_save(g);
    break;
  case 2: /* MBC5: 8 bits baixos do banco (o banco 0 pode ser mapeado); MBC3: 7 bits, 0 vira 1 */
    g->rom_bank = g->mbc == 5 ? (g->rom_bank & 0x100) | v : (v & 0x7F) ? (v & 0x7F) : 1;
    break;
  case 3: /* MBC5: bit 8 do banco */
    g->rom_bank = g->mbc == 5 ? (g->rom_bank & 0xFF) | ((v & 1) << 8) : (v & 0x7F) ? (v & 0x7F) : 1;
    break;
  case 4: case 5: g->ram_bank = g->mbc == 5 ? v & (g->mbc_rumble ? 0x07 : 0x0F) : v; break;
  case 6: case 7: break; /* RTC latch */
  case 8: case 9: g->vram[a & 0x1FFF] = v; break;
  case 0xA: case 0xB:
    if (!g->ram_en || !g->sram || g->ram_bank * 0x2000u >= g->sram_size) break;
    g->sram[(g->ram_bank * 0x2000 + (a & 0x1FFF)) % g->sram_size] = v;
    g->sram_dirty = true;
    break;
  case 0xC: case 0xD: case 0xE: g->wram[a & 0x1FFF] = v; break;
  default:
    if (a < 0xFE00) g->wram[a & 0x1FFF] = v;
    else if (a < 0xFEA0) g->oam[a - 0xFE00] = v;
    else if (a < 0xFF00) break;
    else if (a < 0xFF80) io_write(g, a, v);
    else if (a < 0xFFFF) g->hram[a - 0xFF80] = v;
    else g->ie = v;
  }
}

/* Barramentos do DMA de OAM: ROM, SRAM e WRAM dividem o barramento principal (0 = fora de conflito) e a VRAM tem o seu. */
static int dma_bus(uint16_t a) {
  switch (a >> 13) {
  case 0: case 1: case 2: case 3: case 5: case 6: return 1;
  case 4: return 2;
  default: return 0;
  }
}
static bool dma_blocks(const GB *g, uint16_t a) {
  if (!g->dma_left) return false;
  if (a >= 0xFE00 && a < 0xFF00) return true;
  int b = dma_bus(g->dma_src);
  return b && b == dma_bus(a);
}

/* O que a CPU enxerga: durante o DMA de OAM o barramento da origem e a própria OAM ficam fora (leem 0xFF e as escritas se perdem); a VRAM
 * não aceita acesso no desenho (modo 3) e a OAM não aceita na varredura nem no desenho. */
uint8_t gb_cpu_read(GB *g, uint16_t a) {
  if (dma_blocks(g, a)) return 0xFF;
  if (g->io[0x40] & 0x80) {
    if (a >= 0x8000 && a < 0xA000 && ppu_vram_blocked(g, false)) return 0xFF;
    if (a >= 0xFE00 && a < 0xFEA0 && ppu_oam_blocked(g, false)) return 0xFF;
  }
  return gb_read(g, a);
}

void gb_cpu_write(GB *g, uint16_t a, uint8_t v) {
  if (dma_blocks(g, a)) return;
  if (g->io[0x40] & 0x80) {
    if (a >= 0x8000 && a < 0xA000 && ppu_vram_blocked(g, true)) return;
    if (a >= 0xFE00 && a < 0xFEA0 && ppu_oam_blocked(g, true)) return;
  }
  gb_write(g, a, v);
}

void gb_set_joy(GB *g, uint8_t mask, bool down) {
  if (down && !(g->joy & mask)) g->io[0x0F] |= 0x10;
  if (down) g->joy |= mask;
  else g->joy &= ~mask;
}

/* Um ciclo de máquina = 4 ciclos de 4,19 MHz: timer, DMA de OAM, serial, vídeo e áudio andam juntos. */
static void mstep(GB *g) {
  g->mc++;
  bool sig = timer_sig(g);
  int fsb = APU_DBL(g) ? 13 : 12;
  bool fs = (g->sysclk >> fsb) & 1;
  g->sysclk += 4;
  if (fs && !((g->sysclk >> fsb) & 1)) apu_div_event(g);
  if (g->tima_state == 2) g->tima_state = 0;
  else if (g->tima_state == 1) {
    g->io[0x05] = g->io[0x06];
    g->io[0x0F] |= 4;
    g->tima_state = 2;
  }
  if (sig && !timer_sig(g)) tima_inc(g);
  if (g->serial_cnt && --g->serial_cnt == 0) {
    g->io[0x01] = 0xFF;
    g->io[0x02] &= 0x7F;
    g->io[0x0F] |= 8;
  }
  if (g->dma_left) {
    if (g->dma_wait) g->dma_wait--;
    else {
      g->oam[0xA0 - g->dma_left] = gb_read(g, g->dma_src++);
      g->dma_left--;
    }
  }
  ppu_tick(g);
  apu_tick(g);
}

void gb_tick(GB *g, int mcycles) {
  for (int i = 0; i < mcycles; i++) mstep(g);
  g->frame_cycles += mcycles * 4;
  g->dots += (uint64_t)mcycles * 4;
}

void gb_run_frame(GB *g) {
  g->frame_ready = false;
  g->frame_cycles = 0;
  while (!g->frame_ready && g->frame_cycles < 2 * T_PER_FRAME) {
    if (g->link.enabled && serial_link_step(g)) return; /* esperando o outro jogo (cabo link) */
    cpu_step(g);
  }
}
