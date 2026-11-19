#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "compat.h"
#include <time.h>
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

  /* ponytail: sem MBC, MBC1, MBC3 (com e sem relógio) e MBC5; MBC2, MBC6, MBC7, HuC e câmera ficam de fora até algum jogo precisar.
   * Pokémon Gold/Silver/Crystal são MBC3 com relógio; MBC1 e sem MBC existem para as ROMs de teste. */
  uint8_t type = g->rom[0x147];
  g->mbc = type == 0x00 ? 0 : type <= 0x03 ? 1 : type >= 0x0F && type <= 0x13 ? 3 : type >= 0x19 && type <= 0x1E ? 5 : -1;
  g->mbc_rumble = type >= 0x1C && type <= 0x1E;
  if (g->mbc < 0) {
    fprintf(stderr, "error: unsupported cartridge type 0x%02X (only no-MBC, MBC1, MBC3 and MBC5)\n", type);
    snprintf(g->warn, sizeof g->warn, "Não foi possível abrir %s.\n\nEste motor só aceita cartuchos sem MBC, MBC1, MBC3 e MBC5; o tipo 0x%02X não é suportado.", rom_path, type);
    gb_free(g);
    return false;
  }
  g->rtc.present = type == 0x0F || type == 0x10;
  g->rtc.wall = true;
  g->rtc.last = time(NULL);
  g->cgb = g->rom[0x143] & 0x80;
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
      bool known = (size_t)sz == g->sram_size || (g->rtc.present && ((size_t)sz == g->sram_size + 44 || (size_t)sz == g->sram_size + 48)); /* com o relógio, o arquivo traz o rodapé de 44 ou 48 bytes */
      if (sz > 0 && !known) save_odd_size(g, sz, g->sram_size + (g->rtc.present ? 48 : 0));
      if (fread(g->sram, 1, g->sram_size, s) == g->sram_size && g->rtc.present) {
        uint8_t foot[48];
        rtc_load_footer(g, foot, fread(foot, 1, sizeof foot, s));
      }
      fclose(s);
    }
  }

  g->rom_bank = 1;
  g->mbc1_b1 = 1;
  g->pc = 0x100;
  g->sp = 0xFFFE;
  if (g->cgb) { /* estado depois da BIOS do Game Boy Color: A = 0x11 é como o jogo sabe que está num Color */
    g->r[7] = 0x11; g->f = 0x80; g->hdma_len = 0x7F; g->bcps = 0x80;
    g->hdma_src = 0xFFF0; g->hdma_dst = 0x1FF0; g->hdma_hi = true; /* HDMA1 a HDMA4 valem 0xFF depois da BIOS (como o mGBA; o aparelho não documenta): um GDMA sem origem nem destino programados lê de FFF0 e grava em 9FF0 */
    g->r[0] = 0x00; g->r[1] = 0x00; g->r[2] = 0xFF; g->r[3] = 0x56; g->r[4] = 0x00; g->r[5] = 0x0D;
    for (int i = 0; i < 64; i += 2) { g->bgpal[i] = g->objpal[i] = 0xFF; g->bgpal[i + 1] = g->objpal[i + 1] = 0x7F; } /* branco */
  } else { /* estado depois da BIOS do Game Boy original */
    g->r[7] = 0x01; g->f = 0xB0;
    g->r[0] = 0x00; g->r[1] = 0x13; g->r[2] = 0x00; g->r[3] = 0xD8; g->r[4] = 0x01; g->r[5] = 0x4D;
  }
  g->sysclk = g->cgb ? 0x1EAC : 0xABCC; /* o contador interno de DIV logo depois da BIOS: 0xABCC no original (Mooneye boot_div-dmgABCmgb) e 0x1EAC no Color (Gambatte div/start_inc_*_cgb04c: o DIV lê 0x1E e, um ciclo de máquina depois, 0x1F) */
  g->io[0x00] = g->cgb ? 0x30 : 0x00; g->io[0x02] = 0x7E; g->io[0x46] = 0xFF; g->io[0x07] = 0xF8; g->io[0x0F] = 0x01;
  g->io[0x40] = 0x91; g->io[0x41] = 0x85; g->io[0x47] = 0xFC; if (!g->cgb) g->io[0x48] = g->io[0x49] = 0xFF;
  /* o vídeo logo depois da BIOS, em pleno VBlank: o Color na linha 144 (faltam 20 pontos), o original no fim da linha 153 (LY já lê 0, faltam 56) */
  g->ppu_mode = 1;
  g->ppu_phase = 3;
  if (g->cgb) { g->ppu_ly = 144; g->io[0x44] = 144; g->ppu_dot = 456 - 20; }
  else { g->ppu_ly = 154; g->io[0x44] = 0; g->ppu_dot = 448 - 56; }
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) g->fb[i] = 0xFFFFFFFF;
  apu_reset(g);
  return true;
}

/* Grava num arquivo temporário e troca pelo save com rename(): o Pokémon Gold/Silver/Crystal desliga a RAM a cada menu que abre,
 * então o save é regravado o tempo todo e uma queda no meio da gravação não pode deixar um arquivo pela metade. */
void gb_save(GB *g) {
  if (!g->sram || !(g->sram_dirty || g->rtc.dirty)) return;
  if (!g->sav_path[0]) { g->sram_dirty = g->rtc.dirty = false; return; } /* o save original de tamanho inesperado não pôde ser copiado: esta sessão não grava */
  char tmp[sizeof g->sav_path + 8];
  snprintf(tmp, sizeof tmp, "%s.tmp", g->sav_path);
  FILE *f = fopen(tmp, "wb");
  if (!f) { save_write_failed(g, tmp, errno); return; }
  bool ok = fwrite(g->sram, 1, g->sram_size, f) == g->sram_size;
  if (ok && g->rtc.present) {
    uint8_t foot[48];
    rtc_footer(g, foot);
    ok = fwrite(foot, 1, sizeof foot, f) == sizeof foot;
  }
  ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok;
  ok = fclose(f) == 0 && ok;
  if (!ok || rename(tmp, g->sav_path) != 0) { int e = errno; remove(tmp); save_write_failed(g, g->sav_path, e); return; }
  g->sram_dirty = g->rtc.dirty = false;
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

/* WRAM: C000-CFFF é o banco 0; D000-DFFF é o banco SVBK (0 vale 1). O eco (E000-FDFF) cai nos mesmos bytes. */
static inline uint8_t *wram_at(GB *g, uint16_t a) {
  return &g->wram[(a & 0x1000) ? (g->svbk ? g->svbk : 1) * 0x1000 + (a & 0xFFF) : a & 0xFFF];
}

static void hdma_regs_write(GB *g, uint8_t reg, uint8_t v) {
  switch (reg) {
  case 0x51: g->hdma_src = v << 8 | (g->hdma_src & 0xFF); break;
  case 0x52: g->hdma_src = (g->hdma_src & 0xFF00) | (v & 0xF0); break;
  case 0x53: g->hdma_dst = (v & 0x1F) << 8 | (g->hdma_dst & 0xFF); g->hdma_hi = v & 0x20; break;
  case 0x54: g->hdma_dst = (g->hdma_dst & 0x1F00) | (v & 0xF0); break;
  }
}

/* Um bloco de 16 bytes da origem para a VRAM do banco atual. A CPU fica parada 8 ciclos de máquina (16 em velocidade dupla) e os bytes
 * passam nesse tempo, 2 por ciclo de máquina (1 em velocidade dupla), então um byte que cai no desenho (modo 3) é perdido como numa escrita da CPU. */
void gb_hdma_block(GB *g) {
  g->hdma_left += 16;
  if (g->hdma_len-- == 0) { g->hdma_on = false; g->hdma_len = 0x7F; }
  g->stall += g->dbl ? 16 : 8;
}

static void hdma_byte(GB *g) {
  /* o DMA não lê a VRAM (o barramento dela está ocupado com a escrita): uma origem em 8000-9FFF entrega 0xFF (Gambatte dma_vram_read) */
  uint8_t v = (g->hdma_src & 0xE000) == 0x8000 ? 0xFF : gb_read(g, g->hdma_src);
  g->hdma_src++;
  if (!(g->hdma_dst & 0x2000) && !((g->io[0x40] & 0x80) && ppu_vram_blocked(g, true))) g->vram[g->vbk * 0x2000 + (g->hdma_dst & 0x1FFF)] = v;
  /* passar de 9FFF: com o bit 5 de HDMA3 desligado o destino volta para 8000; ligado, o resto do DMA se perde (Gambatte dma_dst_wrap_1 e _2) */
  unsigned nd = (g->hdma_dst & 0x1FFF) + 1;
  g->hdma_dst = nd > 0x1FFF ? (g->hdma_hi ? 0x2000 : 0) : (nd | (g->hdma_dst & 0x2000));
  g->hdma_left--;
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

/* Registradores que respondem: os do Game Boy original e, no modo Color, os do Color. Os outros de FF00-FF7F leem 0xFF e ignoram escritas. */
static bool io_known(const GB *g, uint8_t r) {
  if ((r <= 0x07 && r != 0x03) || r == 0x0F || (r >= 0x10 && r <= 0x4B)) return true;
  if (!g->cgb) return false;
  return r == 0x4D || r == 0x4F || (r >= 0x51 && r <= 0x56) || (r >= 0x68 && r <= 0x6C) || r == 0x70 || r == 0x72 || r == 0x73 || (r >= 0x75 && r <= 0x77);
}

static uint8_t io_read_raw(GB *g, uint16_t a);
static uint8_t io_read(GB *g, uint16_t a) { uint8_t v_ = io_read_raw(g, a); IOTRACE(0, 0, 0xFF00u | (a & 0xFF), 1, v_, g->pc); return v_; }
static uint8_t io_read_raw(GB *g, uint16_t a) {
  uint8_t r = a & 0xFF;
  if (!io_known(g, r)) return 0xFF;
  switch (r) {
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
  case 0x4C: case 0x51 ... 0x54: return 0xFF;
  case 0x4D: return 0x7E | g->dbl << 7 | (g->io[0x4D] & 1);
  case 0x4F: return 0xFE | g->vbk;
  case 0x55: return (g->hdma_on ? 0 : 0x80) | g->hdma_len;
  case 0x56: return (g->io[0x56] & 0xC1) | 0x3E; /* sem outro Game Boy na frente do infravermelho: bit 1 = 1 (nenhuma luz) */
  case 0x68: return g->bcps | 0x40;
  case 0x69: return ppu_pal_blocked(g, false) ? 0xFF : g->bgpal[g->bcps & 0x3F];
  case 0x6A: return g->ocps | 0x40;
  case 0x6B: return ppu_pal_blocked(g, false) ? 0xFF : g->objpal[g->ocps & 0x3F];
  case 0x6C: return 0xFE | (g->io[0x6C] & 1);
  case 0x70: return 0xF8 | g->svbk;
  case 0x75: return 0x8F | (g->io[0x75] & 0x70);
  case 0x76: case 0x77: return apu_pcm(g, r & 1); /* PCM12 e PCM34: saída digital dos canais */
  default: return g->io[r & 0x7F];
  }
}

static void io_write(GB *g, uint16_t a, uint8_t v) {
  uint8_t r = a & 0xFF;
  if (!io_known(g, r)) return;
  switch (r) {
  case 0x00: g->io[0] = v & 0x30; break;
  case 0x01: g->io[1] = v; serial_sb_write(g, v); break;
  case 0x02:
    g->io[2] = v | 0x7E;
    if ((v & 0x81) == 0x81 && g->serial_n < (int)sizeof g->serial_log - 1) g->serial_log[g->serial_n++] = g->io[1];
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
  case 0x4D: g->io[0x4D] = v & 1; break; /* arma a troca de velocidade; ela acontece no próximo STOP */
  case 0x4F: g->vbk = v & 1; break;
  case 0x51 ... 0x54: hdma_regs_write(g, r, v); break;
  case 0x55:
    g->hdma_len = v & 0x7F;
    if (g->hdma_on && !(v & 0x80)) { g->hdma_on = false; break; } /* cancela a transferência de HBlank; FF55 passa a mostrar o que foi escrito */
    if (v & 0x80) {
      g->hdma_on = true;
      if (g->ppu_mode == 0) gb_hdma_block(g); /* com a tela desligada, ou começando em pleno HBlank, já leva o bloco desta linha */
    } else {
      for (int n = g->hdma_len + 1; n > 0; n--) gb_hdma_block(g); /* GDMA: tudo de uma vez, com a CPU parada */
    }
    break;
  case 0x56: g->io[0x56] = v & 0xC1; break;
  case 0x68: g->bcps = v & 0xBF; break;
  case 0x69:
    if (!ppu_pal_blocked(g, true)) g->bgpal[g->bcps & 0x3F] = v;
    if (g->bcps & 0x80) g->bcps = 0x80 | ((g->bcps + 1) & 0x3F);
    break;
  case 0x6A: g->ocps = v & 0xBF; break;
  case 0x6B:
    if (!ppu_pal_blocked(g, true)) g->objpal[g->ocps & 0x3F] = v;
    if (g->ocps & 0x80) g->ocps = 0x80 | ((g->ocps + 1) & 0x3F);
    break;
  case 0x6C: break; /* OPRI: só a BIOS mexe; num jogo Color a prioridade dos sprites é a ordem na OAM */
  case 0x70: g->svbk = v & 7; break;
  case 0x75: g->io[0x75] = v & 0x70; break;
  case 0x76: case 0x77: break;
  default: g->io[r & 0x7F] = v;
  }
}

uint8_t gb_read(GB *g, uint16_t a) {
  switch (a >> 12) {
  case 0: case 1: case 2: case 3: return g->rom[(g->rom_bank0 & (g->rom_banks - 1)) * 0x4000 + a];
  case 4: case 5: case 6: case 7: return g->rom[(g->rom_bank & (g->rom_banks - 1)) * 0x4000 + (a - 0x4000)];
  case 8: case 9: return g->vram[g->vbk * 0x2000 + (a & 0x1FFF)];
  case 0xA: case 0xB:
    if (!g->ram_en) return 0xFF;
    if (g->rtc.present && g->ram_bank >= 8 && g->ram_bank <= 0xC) return rtc_read(g, g->ram_bank - 8);
    if (!g->sram || g->ram_bank * 0x2000u >= g->sram_size) return 0xFF;
    return g->sram[(g->ram_bank * 0x2000 + (a & 0x1FFF)) % g->sram_size];
  case 0xC: case 0xD: case 0xE: return *wram_at(g, a);
  default:
    if (a < 0xFE00) return *wram_at(g, a);
    if (a < 0xFEA0) return g->oam[a - 0xFE00];
    if (a < 0xFF00) return 0xFF;
    if (a < 0xFF80) return io_read(g, a);
    if (a < 0xFFFF) return g->hram[a - 0xFF80];
    return g->ie;
  }
}

static void mbc1_update(GB *g) {
  g->rom_bank = (g->mbc1_b2 << 5 | g->mbc1_b1) & (g->rom_banks - 1);
  g->rom_bank0 = g->mbc1_mode ? (g->mbc1_b2 << 5) & (g->rom_banks - 1) : 0;
  g->ram_bank = g->mbc1_mode ? g->mbc1_b2 : 0;
}

/* MBC3 comum: 7 bits de banco (até 2 MiB). MBC30 (Pokémon Crystal japonês, 4 MiB): 8 bits. */
static unsigned mbc3_mask(const GB *g) { return g->rom_banks > 128 ? 0xFF : 0x7F; }

void gb_write(GB *g, uint16_t a, uint8_t v) {
  switch (a >> 12) {
  case 0: case 1:
    if (!g->mbc) break;
    g->ram_en = (v & 0x0F) == 0x0A;
    if (!g->ram_en) gb_save(g);
    break;
  case 2: /* MBC5: 8 bits baixos do banco (o banco 0 pode ser mapeado); MBC3: 7 bits, 0 vira 1; MBC1: 5 bits, 0 vira 1 */
    if (g->mbc == 5) g->rom_bank = (g->rom_bank & 0x100) | v;
    else if (g->mbc == 3) g->rom_bank = (v & mbc3_mask(g)) ? (v & mbc3_mask(g)) : 1;
    else if (g->mbc == 1) { g->mbc1_b1 = (v & 0x1F) ? (v & 0x1F) : 1; mbc1_update(g); }
    break;
  case 3: /* MBC5: bit 8 do banco */
    if (g->mbc == 5) g->rom_bank = (g->rom_bank & 0xFF) | ((v & 1) << 8);
    else if (g->mbc == 3) g->rom_bank = (v & mbc3_mask(g)) ? (v & mbc3_mask(g)) : 1;
    else if (g->mbc == 1) { g->mbc1_b1 = (v & 0x1F) ? (v & 0x1F) : 1; mbc1_update(g); }
    break;
  case 4: case 5:
    if (g->mbc == 5) g->ram_bank = v & (g->mbc_rumble ? 0x07 : 0x0F);
    else if (g->mbc == 3) g->ram_bank = v;
    else if (g->mbc == 1) { g->mbc1_b2 = v & 3; mbc1_update(g); }
    break;
  case 6: case 7:
    if (g->mbc == 3 && g->rtc.present) rtc_latch_write(g, v);
    else if (g->mbc == 1) { g->mbc1_mode = v & 1; mbc1_update(g); }
    break;
  case 8: case 9: g->vram[g->vbk * 0x2000 + (a & 0x1FFF)] = v; break;
  case 0xA: case 0xB:
    if (!g->ram_en) break;
    if (g->rtc.present && g->ram_bank >= 8 && g->ram_bank <= 0xC) { rtc_write(g, g->ram_bank - 8, v); break; }
    if (!g->sram || g->ram_bank * 0x2000u >= g->sram_size) break;
    g->sram[(g->ram_bank * 0x2000 + (a & 0x1FFF)) % g->sram_size] = v;
    g->sram_dirty = true;
    break;
  case 0xC: case 0xD: case 0xE: *wram_at(g, a) = v; break;
  default:
    if (a < 0xFE00) *wram_at(g, a) = v;
    else if (a < 0xFEA0) g->oam[a - 0xFE00] = v;
    else if (a < 0xFF00) break;
    else if (a < 0xFF80) io_write(g, a, v);
    else if (a < 0xFFFF) g->hram[a - 0xFF80] = v;
    else g->ie = v;
  }
}

/* Barramentos do DMA de OAM: no original ROM, SRAM e WRAM dividem o barramento principal (0 = fora de conflito); no Color a WRAM tem o seu. */
static int dma_bus(const GB *g, uint16_t a) {
  switch (a >> 13) {
  case 0: case 1: case 2: case 3: case 5: return 1;
  case 4: return 2;
  case 6: return g->cgb ? 3 : 1;
  default: return 0;
  }
}
static bool dma_blocks(const GB *g, uint16_t a) {
  if (!g->dma_left) return false;
  if (a >= 0xFE00 && a < 0xFF00) return true;
  int b = dma_bus(g, g->dma_src);
  return b && b == dma_bus(g, a);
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

/* Três escritas chegam ao vídeo depois do começo do ciclo de máquina em que a CPU as faz (medido na bateria Gambatte de aparelho real, Color em velocidade simples, 12/11/2026): em LYC (FF45)
 * e em HDMA5 (FF55) um ciclo inteiro (4 pontos), e no STAT (FF41) que desliga a fonte do LYC, 3 pontos. Com isso passam 14 testes (`lycdisable_ff41`, `lycdisable_ff45`, `hdma_late_disable`)
 * e nenhum deixa de passar; 4 pontos no STAT ganharia mais 5 e perderia 3 (as variantes `_1` de `lycdisable_ff41_scx1`, `late_enable_after_lycint_disable` e `lyc1_late_m2enable_lycdisable`),
 * então a latência do STAT depende de algo mais que não achei. O vídeo anda esses pontos antes da escrita, e o fim do ciclo (mstep) anda o resto. */
static void write_latency(GB *g, uint16_t a, uint8_t v) {
  if (!g->cgb || g->dbl || !(g->io[0x40] & 0x80)) return;
  int late = a == 0xFF45 || a == 0xFF55 ? 4 : (a == 0xFF41 && (g->io[0x41] & 0x40) && !(v & 0x40)) ? 3 : 0;
  if (late) { ppu_tick(g, late); g->pre_dots = late; }
}

void gb_cpu_write(GB *g, uint16_t a, uint8_t v) {
  if (dma_blocks(g, a)) return;
  write_latency(g, a, v);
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

/* O CPU espera o DMA de VRAM sem executar nada. */
void gb_stall(GB *g) {
  while (g->stall) {
    int n = g->stall;
    g->stall = 0;
    gb_tick(g, n);
  }
}

/* Um ciclo de máquina dura 4 ciclos de 4,19 MHz, ou 2 em velocidade dupla. Timer e CPU andam com a CPU; vídeo e áudio
 * seguem o relógio fixo, então em velocidade dupla recebem metade dos ciclos por ciclo de máquina. */
static void mstep(GB *g, int dots) {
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
  if (g->dbl) { if (g->hdma_left) hdma_byte(g); ppu_tick(g, dots); }
  else { /* 2 bytes por ciclo de máquina */ if (g->hdma_left) hdma_byte(g); if (g->hdma_left) hdma_byte(g); ppu_tick(g, 4 - g->pre_dots); g->pre_dots = 0; }
  if (!g->dbl || (g->apu_phase ^= 1)) apu_tick(g);
}

void gb_tick(GB *g, int mcycles) {
  int dots = g->dbl ? 2 : 4;
  for (int i = 0; i < mcycles; i++) mstep(g, dots);
  g->frame_cycles += mcycles * dots;
  g->dots += mcycles * dots;
}

/* Uma instrução (ou um passo parado ou um despacho de interrupção); devolve os ciclos de máquina, com a espera de um DMA de VRAM que sobrou. */
int gb_step(GB *g) {
  int c = cpu_step(g);
  if (g->stall) { c += g->stall; gb_stall(g); }
  return c;
}

void gb_run_frame(GB *g) {
  g->frame_ready = false;
  g->frame_cycles = 0;
  while (!g->frame_ready && g->frame_cycles < 2 * T_PER_FRAME) {
    if (g->link.enabled && serial_link_step(g)) return; /* esperando o outro jogo (cabo link) */
    gb_step(g);
  }
}
