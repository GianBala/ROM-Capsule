#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "compat.h"

#include <stdint.h>
#include "nds.h"
#include "savefile.h"

uint16_t nds_crc16(const uint8_t *p, size_t len, uint16_t init);

/* Slot-1 (leitura da ROM e memória de backup), firmware, tela de toque, gerenciador de energia e relógio. */

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

/* ---------------- memória de backup (save) ---------------- */

enum { ST_CMD, ST_ADDR, ST_DUMMY, ST_DATA, ST_RDSR, ST_WRSR, ST_RDID };

static int addr_bytes(const NDS *n) {
  switch (n->save_type) {
  case SAVE_EEPROM_TINY: return 1;
  case SAVE_EEPROM: case SAVE_FRAM: return 2;
  default: return 3;
  }
}

#ifdef POKE_IRLOG
/* só em build de ensaio (-DPOKE_IRLOG; POKE_IR_LOG=arquivo): o que o jogo diz ao dispositivo de infravermelho do cartucho, uma linha por transação do AUXSPI (comando, bytes enviados, bytes devolvidos) */
static struct { unsigned char in[256], out[256]; int n, cmd, prof; uint32_t pc, lr; int64_t t0; } g_ir;
static void ir_flush(void) {
  if (g_ir.n == 0) return;
  static FILE *fp; static int tentou;
  if (!tentou) { tentou = 1; const char *p = getenv("POKE_IR_LOG"); char nome[512]; if (p && *p) { snprintf(nome, sizeof nome, "%s.p%d", p, g_ir.prof); fp = fopen(nome, "w"); } }
  if (fp) {
    fprintf(fp, "t=%lld pc=%08X lr=%08X cmd=%02X n=%d in:", (long long)g_ir.t0, g_ir.pc, g_ir.lr, g_ir.cmd, g_ir.n);
    for (int i = 0; i < g_ir.n && i < 256; i++) fprintf(fp, " %02X", g_ir.in[i]);
    fprintf(fp, " | out:");
    for (int i = 0; i < g_ir.n && i < 256; i++) fprintf(fp, " %02X", g_ir.out[i]);
    fputc('\n', fp); fflush(fp);
  }
  g_ir.n = 0;
}
static void ir_rec(NDS *n, uint8_t b, uint8_t r, bool primeiro) {
  if (primeiro) { const Cpu *w = (n->exmem & 0x800) ? &n->c7 : &n->c9; g_ir.n = 0; g_ir.cmd = b; g_ir.t0 = n->now; g_ir.prof = n->profile; g_ir.pc = w->pc; g_ir.lr = w->r[14]; }
  if (g_ir.n < 256) { g_ir.in[g_ir.n] = b; g_ir.out[g_ir.n] = r; }
  g_ir.n++;
}
#define IR_FLUSH() ir_flush()
#define IR_REC(n, b, r, p) ir_rec(n, b, r, p)
#else
#define IR_FLUSH() ((void)0)
#define IR_REC(n, b, r, p) ((void)0)
#endif

/* Dispositivo de infravermelho do cartucho (HeartGold, SoulSilver, Black, White, Black 2 e White 2). O primeiro byte de cada transação escolhe o que responde: 0x00 repassa à memória de
 * backup, 0x08 devolve o ID (0xAA) e, medido no código do jogo (a camada de IR do ARM9: receber em 0x0217A7AC e enviar em 0x0217A8EC no Black): 0x02 ESCREVE um quadro (os bytes que vêm
 * depois, até o fim da transação) e 0x01 LÊ um quadro (o primeiro byte devolvido é o comprimento, de 0 a 181; depois vêm os bytes do quadro, e com comprimento 0 o jogo ainda lê um byte a
 * mais). O dispositivo é transparente: os bytes vão e voltam como estão (o XOR com 0xAA dos pacotes é do jogo, nos dois lados). Aqui o quadro escrito vai para `ir_out` (o link, para o
 * outro jogo) e o que o outro jogo escreveu entra na fila `ir_q` por `nds_ir_rx`. */
static void ir_fim(NDS *n) {
  if (n->ir_phase == 3 && n->ir_len > 0 && n->ir_qn > 0) {                      /* o jogo leu o quadro mais antigo inteiro: sai da fila */
    for (int i = 0; i + 1 < n->ir_qn; i++) n->ir_q[i] = n->ir_q[i + 1];
    n->ir_qn--;
  } else if (n->ir_phase == 4 && n->ir_txn > 0 && n->ir_out) {
    n->ir_out(n->ir_ctx, n->ir_tx, (unsigned)(n->ir_txn > IR_MAXLEN ? IR_MAXLEN : n->ir_txn), n->now);
  }
  n->ir_len = n->ir_txn = n->ir_pos = 0;
}

void nds_ir_set(NDS *n, IrTx tx, void *ctx) { n->ir_out = tx; n->ir_ctx = ctx; }

void nds_ir_rx(NDS *n, int64_t quando, const uint8_t *d, unsigned len) {
  if (!n->save_ir || len == 0 || len > IR_MAXLEN) return;                        /* cartucho sem infravermelho ouve ninguém; quadro vazio ou grande demais não existe */
  if (n->ir_qn == IR_QN) {                                                        /* cheia: perde o mais antigo (um quadro velho que ninguém leu) */
    for (int i = 0; i + 1 < IR_QN; i++) n->ir_q[i] = n->ir_q[i + 1];
    n->ir_qn--;
  }
  memcpy(n->ir_q[n->ir_qn].d, d, len);
  n->ir_q[n->ir_qn].n = (uint8_t)len;
  n->ir_q[n->ir_qn].t = quando;
  n->ir_qn++;
}

static void save_reset(NDS *n) {
  IR_FLUSH();
  if (n->save_ir) ir_fim(n);
  if (n->save_state == ST_DATA || n->save_state == ST_ADDR) {
    if (n->save_cmd == 0x02 || n->save_cmd == 0x0A || n->save_cmd == 0xDB || n->save_cmd == 0xD8 || n->save_cmd == 0x20) n->save_wren = false;
  }
  n->save_state = ST_CMD;
  n->ir_phase = 0;
}

static void save_dirty(NDS *n) { n->save_dirty = true; }

static void save_erase(NDS *n, uint32_t from, uint32_t len) {
  if (from >= n->save_size) return;
  if (from + len > n->save_size) len = (uint32_t)(n->save_size - from);
  memset(n->save + from, 0xFF, len);
  save_dirty(n);
}

static uint8_t save_byte(NDS *n, uint8_t b) {
  if (n->save_ir) { /* cartuchos de Pokémon com infravermelho (HeartGold, SoulSilver, Black, White, Black 2, White 2): o primeiro byte escolhe o que está do outro lado, como no melonDS */
    if (n->ir_phase == 0) {
      n->ir_phase = b == 0x00 ? 1 : b == 0x08 ? 2 : b == 0x01 ? 3 : b == 0x02 ? 4 : 5;
      n->ir_pos = n->ir_txn = n->ir_len = 0;
      if (n->ir_phase != 1) IR_REC(n, b, 0, true);
      return 0;
    }
    if (n->ir_phase == 2) { IR_REC(n, b, 0xAA, false); return 0xAA; }
    if (n->ir_phase == 3) {                                                       /* leitura: comprimento, os bytes do quadro e depois zeros */
      uint8_t r = 0;
      if (n->ir_pos == 0) { n->ir_len = n->ir_qn > 0 && n->ir_q[0].t <= n->now ? n->ir_q[0].n : 0; r = (uint8_t)n->ir_len; }
      else if (n->ir_pos - 1 < n->ir_len) r = n->ir_q[0].d[n->ir_pos - 1];
      n->ir_pos++;
      IR_REC(n, b, r, false);
      return r;
    }
    if (n->ir_phase == 4) { if (n->ir_txn < IR_MAXLEN) n->ir_tx[n->ir_txn] = b; n->ir_txn++; IR_REC(n, b, 0, false); return 0; } /* escrita: junta os bytes; o quadro sai quando a transação termina */
    if (n->ir_phase == 5) { IR_REC(n, b, 0, false); return 0; }
  }
  if (n->save_type == SAVE_NONE || !n->save) return 0xFF;
  uint32_t size = (uint32_t)n->save_size;
  bool flash = n->save_type == SAVE_FLASH;
  switch (n->save_state) {
  case ST_CMD:
    n->save_cmd = b;
    n->save_addr = 0;
    n->save_addr_n = 0;
    switch (b) {
    case 0x06: n->save_wren = true; return 0;
    case 0x04: n->save_wren = false; return 0;
    case 0x05: n->save_state = ST_RDSR; return 0;
    case 0x01: n->save_state = ST_WRSR; return 0;
    case 0x9F: n->save_state = ST_RDID; n->save_addr_n = 0; return 0;
    case 0xC7:
      if (flash && n->save_wren) { save_erase(n, 0, size); n->save_wren = false; }
      return 0;
    case 0x03: case 0x0B: case 0x02: case 0x0A:
      n->save_state = ST_ADDR;
      if (n->save_type == SAVE_EEPROM_TINY) n->save_addr = (uint32_t)((b >> 3) & 1) << 8;
      return 0;
    case 0xD8: case 0xDB: case 0x20:
      if (flash) n->save_state = ST_ADDR;
      return 0;
    default: return 0; /* B9 (deep power-down), AB (release) e o resto: sem efeito */
    }
  case ST_ADDR: {
    int need = addr_bytes(n);
    if (n->save_type == SAVE_EEPROM_TINY) { n->save_addr |= b; n->save_addr_n = need; }
    else { n->save_addr = (n->save_addr << 8) | b; n->save_addr_n++; }
    if (n->save_addr_n < need) return 0;
    n->save_addr %= size;
    if (n->save_cmd == 0x0B && flash) { n->save_state = ST_DUMMY; return 0; }
    n->save_state = ST_DATA;
    if (n->save_cmd == 0xDB && n->save_wren) save_erase(n, n->save_addr & ~0xFFu, 0x100);
    if (n->save_cmd == 0xD8 && n->save_wren) save_erase(n, n->save_addr & ~0xFFFFu, 0x10000);
    if (n->save_cmd == 0x20 && n->save_wren) save_erase(n, n->save_addr & ~0xFFFu, 0x1000);
    return 0;
  }
  case ST_DUMMY: n->save_state = ST_DATA; return 0;
  case ST_DATA:
    if (n->save_cmd == 0x03 || n->save_cmd == 0x0B) {
      uint8_t v = n->save[n->save_addr];
      n->save_addr = (n->save_addr + 1) % size;
      return v;
    }
    if ((n->save_cmd == 0x02 || n->save_cmd == 0x0A) && n->save_wren) {
      if (flash) {
        uint32_t page = n->save_addr & ~0xFFu;
        uint8_t *p = &n->save[n->save_addr];
        *p = n->save_cmd == 0x02 ? (*p & b) : b; /* 0x0A (escrita de página): sobrescreve só os bytes enviados; o jogo grava rodapés de 8 e 20 bytes no meio de páginas com dados */
        n->save_addr = page | ((n->save_addr + 1) & 0xFF);
      } else {
        n->save[n->save_addr] = b;
        n->save_addr = (n->save_addr + 1) % size;
      }
      save_dirty(n);
    }
    return 0;
  case ST_RDSR: return n->save_wren ? 2 : 0;
  case ST_WRSR: return 0;
  case ST_RDID: {
    static const uint8_t id512[3] = {0x20, 0x40, 0x12};
    uint8_t id[3] = {id512[0], id512[1], id512[2]};
    if (size == 0x40000) id[2] = 0x11;
    else if (size == 0x100000) id[2] = 0x13;
    else if (size == 0x800000) { id[1] = 0x80; id[2] = 0x17; }
    uint8_t v = n->save_addr_n < 3 ? id[n->save_addr_n] : 0;
    n->save_addr_n++;
    return v;
  }
  }
  return 0;
}

#ifdef POKE_TRACE
/* Registro do cartão do slot 1 (só com -DPOKE_TRACE): POKE_CARD_LOG=arquivo[|máximo]. Uma linha por comando de ROM (os 8 bytes do comando, ROMCTRL, quem tem os direitos) e por byte do AUXSPI
 * (o save): serve para ver o que um programa que não é o jogo (o filho do Poké Transfer, F6) pergunta ao cartão. */
static void card_log(const NDS *n, const char *fmt, ...) {
  static FILE *fp; static int tried; static long left = 100000;
  if (!tried) { tried = 1; const char *e = getenv("POKE_CARD_LOG"); char path[300] = ""; long mx = 0; if (e && *e && sscanf(e, "%299[^|]|%ld", path, &mx) >= 1) { fp = fopen(path, "w"); if (mx > 0) left = mx; } }
  if (!fp || left <= 0) return;
  left--;
  va_list ap; va_start(ap, fmt);
  fprintf(fp, "t=%lld own=%c ", (long long)((n->exmem & 0x800) ? n->c7.time : n->c9.time), (n->exmem & 0x800) ? '7' : '9');
  vfprintf(fp, fmt, ap); fputc(10, fp); fflush(fp);
  va_end(ap);
}
#define CARDLOG(n, ...) card_log(n, __VA_ARGS__)
#else
#define CARDLOG(n, ...) ((void)0)
#endif

void auxspi_ctrl(NDS *n, uint16_t v) {
  CARDLOG(n, "AUXSPICNT=%04X", (unsigned)v);
  n->aux_spicnt = (n->aux_spicnt & 0x0080) | (v & 0xE043);
  if (!(v & 0x8000)) save_reset(n); /* o chip é desselecionado ao desligar a interface; soltar o "hold" só vale depois do próximo byte */
}

uint8_t auxspi_data(NDS *n, uint8_t v) {
  if (!(n->aux_spicnt & 0x8000) || !(n->aux_spicnt & 0x2000)) return 0;
  if (n->bus_timing) { /* a transferência leva 8 bits à taxa de AUXSPICNT; o bit 7 fica ligado enquanto ela dura */
    if (n->aux_spicnt & 0x80) return 0;
    n->aux_pend = save_byte(n, v);
    if (!(n->aux_spicnt & 0x40)) save_reset(n);
    n->aux_spicnt |= 0x80;
    const Cpu *w = (n->exmem & 0x800) ? &n->c7 : &n->c9;
    int64_t t = w->time > n->now ? w->time : n->now;
    n->ev[EV_AUXSPI] = t + (128 << (n->aux_spicnt & 3));
    return 0;
  }
  uint8_t out = save_byte(n, v);
  CARDLOG(n, "AUXSPI %02X -> %02X", (unsigned)v, (unsigned)out);
  n->aux_data = out;
  if (!(n->aux_spicnt & 0x40)) save_reset(n);
  return out;
}

/* Erro ao gravar o save: vai para o terminal e, uma vez por falha seguida (até uma gravação dar certo), para o aviso que a casca mostra ao usuário. */
static void save_write_failed(NDS *n, const char *path, int err) {
  fprintf(stderr, "error: cannot write save: %s: %s\n", path, strerror(err));
  if (n->save_failed) return;
  n->save_failed = true;
  snprintf(n->warn, sizeof n->warn, "Não foi possível gravar o save em %s (%s).\n\nO jogo continua e o programa tenta de novo; se você fechar agora, o progresso desde o último save será perdido. Confira o espaço em disco e as permissões da pasta.", path, strerror(err));
}

void save_flush(NDS *n) {
  if (!n->save || !n->save_dirty || !n->sav_path[0]) return;
  char tmp[1100];
  snprintf(tmp, sizeof tmp, "%s.tmp", n->sav_path);
  FILE *f = fopen(tmp, "wb");
  if (!f) { save_write_failed(n, tmp, errno); return; }
  bool ok = fwrite(n->save, 1, n->save_size, f) == n->save_size;
  ok = fflush(f) == 0 && fsync(fileno(f)) == 0 && ok; /* o conteúdo chega ao disco antes do rename trocar o arquivo antigo */
  ok = fclose(f) == 0 && ok;
  if (ok && rename(tmp, n->sav_path) == 0) { n->save_dirty = false; n->save_failed = false; }
  else { int e = errno; remove(tmp); save_write_failed(n, n->sav_path, e); }
}

/* ---------------- Slot-1: leitura da ROM ---------------- */

static void card_finish(NDS *n) {
  n->romctrl &= ~0x80000000u;
  n->card_busy = false;
  if (n->aux_spicnt & 0x4000) nds_raise_irq(n, (n->exmem & 0x800) ? 1 : 0, IRQ_CARDDONE);
}

/* Máscara de endereço do chip de ROM: a menor potência de 2 que comporta a ROM (o mesmo tamanho que o ID do chip informa). O chip não liga as linhas de endereço acima da sua
 * capacidade, então ler além do fim devolve o que está no endereço módulo a capacidade (não 0xFF, como num arquivo cortado). O Black 2 e o White 2 conferem isso: um overlay lê
 * por comando B7 blocos em "capacidade + X" e exige o mesmo CRC dos blocos em X; sem o espelho o jogo apaga o próprio overlay e termina (travava no Fly). */
static uint32_t card_chip_mask(uint64_t rom_size) {
  uint64_t m = rom_size > 1 ? rom_size - 1 : 0;
  m |= m >> 1; m |= m >> 2; m |= m >> 4; m |= m >> 8; m |= m >> 16; m |= m >> 32;
  return (uint32_t)m;
}

static uint32_t card_word(NDS *n, uint32_t pos) {
  const uint8_t *c = n->romcmd;
  uint32_t rs = (uint32_t)n->rom_size;
  switch (c[0]) {
  case 0x00: { uint32_t a = pos & 0xFFF; uint32_t v = 0; for (int i = 3; i >= 0; i--) v = v << 8 | (a + i < rs ? n->rom[a + i] : 0xFF); return v; }
  case 0x90: case 0xB8: return n->card_chip_id;
  case 0xB7: {
    uint32_t base = be32(c + 1);
    uint32_t a = (base & ~0xFFFu) | ((base + pos) & 0xFFF);
    a &= card_chip_mask(n->rom_size); /* espelha além do chip; a regra de baixo vale sobre o endereço dentro do chip */
    if (a < 0x8000) a = 0x8000 + (a & 0x1FF);
    if ((uint64_t)a + 4 > rs) return 0xFFFFFFFF;
    uint32_t v;
    memcpy(&v, n->rom + a, 4);
    return v;
  }
  default: return 0xFFFFFFFF;
  }
}

void cart_romctrl_write(NDS *n, uint32_t v) {
  uint32_t old = n->romctrl;
  n->romctrl = (v & 0x7F7F7FFFu) | (old & 0x00800000u) | (old & 0x80000000u);
  if (!(old & 0x80000000) && (v & 0x80000000) && !n->card_busy) {
    CARDLOG(n, "ROM cmd %02X %02X %02X %02X %02X %02X %02X %02X romctrl=%08X", n->romcmd[0], n->romcmd[1], n->romcmd[2], n->romcmd[3], n->romcmd[4], n->romcmd[5], n->romcmd[6], n->romcmd[7], (unsigned)v);
    unsigned bs = (n->romctrl >> 24) & 7;
    n->card_total = bs == 0 ? 0 : bs == 7 ? 4 : 0x100u << bs;
    n->card_pos = 0;
    n->card_prod = 0;
    n->card_qn = 0;
    n->card_busy = true;
    n->card_word_ready = false;
    n->romctrl |= 0x80000000u;
    uint32_t gap1 = n->romctrl & 0x1FFF, gap2 = (n->romctrl >> 16) & 0x3F;
    if (n->bus_timing) { /* o comando e os intervalos levam 8 + gap1 + gap2 ciclos do cartucho (5 ticks cada, 8 com o bit 27) e a primeira palavra mais 4 */
      int xc = (n->romctrl & 0x08000000) ? 8 : 5;
      const Cpu *w = (n->exmem & 0x800) ? &n->c7 : &n->c9;
      n->ev[EV_CART] = (w->time > n->now ? w->time : n->now) + 2 * (int64_t)xc * (8 + gap1 + gap2 + 4);
    } else {
      int64_t delay = 2 * 5 * (int64_t)(8 + gap1 + gap2) + 40;
      n->ev[EV_CART] = n->now + delay;
    }
  }
}

/* com a temporização do barramento o cartucho produz uma palavra a cada 20 ou 32 ticks (conforme o bit 27 do ROMCTRL), sem esperar a leitura da anterior, e guarda até duas */
/* intervalo até a próxima palavra: 21 ticks (32,5 com o bit 27) medidos, mais o gap2 antes de cada bloco de 0x200 bytes */
static int64_t card_gap(const NDS *n) {
  int xc = (n->romctrl & 0x08000000) ? 8 : 5;
  int64_t d = (n->romctrl & 0x08000000) ? 65 : 42;
  if (n->card_prod && !(n->card_prod & 0x1FF)) d += 2 * (int64_t)xc * ((n->romctrl >> 16) & 0x3F);
  return d;
}

static void card_produce(NDS *n, int64_t when) {
  if (n->card_prod >= n->card_total || n->card_qn >= 2) return;
  n->card_q[n->card_qn++] = card_word(n, n->card_prod);
  n->card_prod += 4;
  n->card_last = when;
  n->card_word_ready = true;
  n->romctrl |= 0x00800000;
  int cpu = (n->exmem & 0x800) ? 1 : 0;
  dma_trigger(n, cpu, cpu == 0 ? 5 : 2);
  if (n->card_prod < n->card_total && n->card_qn < 2) n->ev[EV_CART] = when + card_gap(n);
}

void cart_event(NDS *n) { cart_event_at(n, n->now); }

void cart_event_at(NDS *n, int64_t when) {
  if (!n->card_busy) return;
  if (n->card_total == 0) { card_finish(n); return; }
  if (n->bus_timing) { card_produce(n, when); return; }
  n->card_data = card_word(n, n->card_pos);
  n->card_word_ready = true;
  n->romctrl |= 0x00800000;
  int cpu = (n->exmem & 0x800) ? 1 : 0;
  dma_trigger(n, cpu, cpu == 0 ? 5 : 2);
}

uint32_t cart_data_read(NDS *n) {
  if (n->bus_timing) {
    uint32_t v = n->card_qn ? n->card_q[0] : n->card_data;
    if (n->card_qn) {
      n->card_data = v;
      n->card_q[0] = n->card_q[1];
      n->card_qn--;
      n->card_pos += 4;
      if (!n->card_qn) { n->card_word_ready = false; n->romctrl &= ~0x00800000u; }
      if (n->card_pos >= n->card_total) card_finish(n);
      else if (n->card_prod < n->card_total && n->ev[EV_CART] == INT64_MAX) {
        const Cpu *r = (n->exmem & 0x800) ? &n->c7 : &n->c9;
        int64_t t = n->card_last + card_gap(n);
        n->ev[EV_CART] = t > r->time ? t : r->time;
      }
    }
    return v;
  }
  uint32_t v = n->card_data;
  if (n->card_word_ready) {
    n->card_word_ready = false;
    n->romctrl &= ~0x00800000u;
    n->card_pos += 4;
    if (n->card_pos >= n->card_total) card_finish(n);
    else n->ev[EV_CART] = n->now + ((n->romctrl & 0x08000000) ? 64 : 40);
  }
  return v;
}

/* tamanhos de memória de backup que existem no DS: EEPROM de 512 B a 64 KB, FRAM de 32 KB, Flash de 128 KB a 8 MB */
static bool save_size_ok(size_t sz) {
  static const size_t ok[] = {512, 8192, 32768, 65536, 0x20000, 0x40000, 0x80000, 0x100000, 0x200000, 0x400000, 0x800000};
  for (size_t i = 0; i < sizeof ok / sizeof *ok; i++) if (ok[i] == sz) return true;
  return false;
}

/* um arquivo de save que o jogo não pode usar (tamanho que o DS não tem, ou ilegível) nunca é sobrescrito: vai para o lado
 * (<arquivo>.invalido) e o jogo começa com um save vazio. Se nem isso for possível, o save fica só na memória. */
static void save_set_aside(NDS *n) {
  char to[1100];
  int i = 0;
  for (; i < 100; i++) {
    if (i) snprintf(to, sizeof to, "%s.invalido%d", n->sav_path, i);
    else snprintf(to, sizeof to, "%s.invalido", n->sav_path);
    if (access(to, F_OK) != 0) break;
  }
  if (i < 100 && rename(n->sav_path, to) == 0) {
    savefile_warn_addf(n->warn, sizeof n->warn, "O arquivo de save %s não tem um tamanho de save do DS.\n\nEle foi guardado em %s e o jogo começa com um save vazio.", n->sav_path, to);
  } else { /* os 100 nomes já existem (nunca se sobrescreve um backup) ou a troca de nome falhou */
    savefile_warn_addf(n->warn, sizeof n->warn, "O arquivo de save %s não tem um tamanho de save do DS e não foi possível guardá-lo (%s).\n\nPara não perdê-lo, o jogo roda sem gravar: o progresso desta sessão não será salvo.", n->sav_path, i < 100 ? strerror(errno) : "já existem 100 cópias com o nome .invalido");
    n->sav_path[0] = 0; /* sem caminho, o save não vai para o disco e o arquivo original fica como está */
  }
  fprintf(stderr, "%s\n", n->warn);
}

/* ID do chip: fabricante 0xC2 e capacidade no byte 1, sobre o tamanho arredondado para potência de 2 (1 a 128 MB: MB - 1;
 * acima disso 0x100 - quantidade de 256 MB, como 0xFF para 256 MB e 0xFE para 512 MB; abaixo de 1 MB, só homebrew, também 0x100 - 0). */
uint32_t cart_chip_id(uint64_t rom_size) {
  uint64_t sz = 1;
  while (sz < rom_size) sz <<= 1;
  uint32_t cap = (sz >= (1u << 20) && sz <= (128u << 20)) ? (uint32_t)(sz >> 20) - 1 : 0x100 - (uint32_t)(sz >> 28);
  return 0x000000C2 | (cap << 8);
}

void cart_init(NDS *n) {
  n->card_chip_id = cart_chip_id(n->rom_size);
  /* tipo e tamanho do save: pelo arquivo, se existir; senão Flash de 512 KB (o de todos os jogos de Pokémon do DS) */
  size_t sz = 0x80000;
  FILE *f = fopen(n->sav_path, "rb");
  uint8_t *data = NULL;
  if (f) {
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len > 0 && save_size_ok((size_t)len)) {
      data = malloc((size_t)len);
      if (data && fread(data, 1, (size_t)len, f) == (size_t)len) sz = (size_t)len;
      else { free(data); data = NULL; }
    }
    fclose(f);
    if (len > 0 && !data) save_set_aside(n);
  }
  n->save = malloc(sz);
  if (!n->save) { free(data); n->save_size = 0; n->save_type = SAVE_NONE; return; }
  n->save_size = sz;
  memset(n->save, 0xFF, sz);
  if (data) { memcpy(n->save, data, sz); free(data); }
  n->save_type = sz == 512 ? SAVE_EEPROM_TINY : (sz == 8192 || sz == 65536) ? SAVE_EEPROM : sz == 32768 ? SAVE_FRAM : SAVE_FLASH;
  n->save_ir = n->rom && n->rom_size > 0x10 && n->rom[0x0C] == 'I';
  n->save_dirty = false; /* um save novo só vai para o disco depois da primeira escrita do jogo */
  n->save_state = ST_CMD;
}

/* ---------------- firmware ---------------- */

/* O byte do jogo no endereço MAC (D3 do plano de até 4 janelas): o perfil é o SAVE do jogo (`<jogo>.sav`), então dois jogos diferentes abertos no perfil 1, cada um com o save de verdade,
 * tinham o mesmo endereço (00:09:BF:00:00:01) e a ligação os recusava. Agora o MAC é 00:09:BF:<jogo>:<papel>:<perfil>. O byte vem das três primeiras letras do código do cartão (a quarta é a
 * região, que não muda o jogo); um código fora da tabela cai em 0x80 | hash, longe dos da tabela (1 a 9). */
uint8_t nds_mac_game_byte(const uint8_t *hdr) {
#ifdef POKE_MAC_LEGACY /* só para comparar com o MAC de antes (00:09:BF:00:<papel>:<perfil>) em executáveis de ensaio (CFX=-DPOKE_MAC_LEGACY) */
  (void)hdr;
  return 0;
#endif
  static const struct { char c[4]; uint8_t b; } t[] = {
    {"ADA", 1}, {"APA", 2}, {"CPU", 3}, {"IPK", 4}, {"IPG", 5}, /* Diamond, Pearl, Platinum, HeartGold, SoulSilver */
    {"IRB", 6}, {"IRA", 7}, {"IRE", 8}, {"IRD", 9},             /* Black, White, Black 2, White 2 */
  };
  for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++)
    if (!memcmp(hdr + 0x0C, t[i].c, 3)) return t[i].b;
  uint32_t h = 2166136261u;
  for (int i = 0; i < 3; i++) { h ^= hdr[0x0C + i]; h *= 16777619u; }
  return (uint8_t)(0x80 | (h & 0x7F));
}

void fw_init(NDS *n) {
  memset(n->fw, 0xFF, sizeof n->fw);
  uint8_t *f = n->fw;
  memset(f, 0, 0x200);
  memcpy(f + 0x08, "MACh", 4);
  f[0x20] = 0xC0; f[0x21] = 0x7F; /* área das configurações do usuário: 0x3FE00 / 8 */
  f[0x36] = 0x00; f[0x37] = 0x09; f[0x38] = 0xBF; f[0x39] = nds_mac_game_byte(n->rom_hdr); f[0x3A] = 0x00; f[0x3B] = n->profile > 1 ? n->profile : 1; /* endereço MAC: 00:09:BF:<jogo>:<papel>:<perfil> */
  { /* F0.6 (plano da conexão do DS): POKE_FW_MAC=AABBCCDDEEFF troca o MAC só para medir o efeito nos saves; sem a variável nada muda */
    const char *e = getenv("POKE_FW_MAC");
    unsigned b[6];
    if (e && sscanf(e, "%2x%2x%2x%2x%2x%2x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) == 6) for (int i = 0; i < 6; i++) f[0x36 + i] = (uint8_t)b[i];
  }
  /* configuração de Wi-Fi (DS Lite, rádio tipo 3): a biblioteca WL do ARM7 confere o CRC16 deste bloco; se falhar, ela se declara
   * em erro fatal e o jogo mostra "erro de comunicação" ao iniciar o Wi-Fi. */
  f[0x1D] = 0x20;                              /* modelo: DS Lite */
  f[0x2C] = 0x38; f[0x2D] = 0x01;              /* tamanho do bloco: 0x138 bytes a partir de 0x2C */
  f[0x3C] = 0xFE; f[0x3D] = 0x3F;              /* canais 1 a 13 */
  f[0x3E] = 0xFF; f[0x3F] = 0xFF;
  f[0x40] = 3;                                 /* tipo do chip de rádio */
  f[0x41] = 0x18; f[0x42] = 0x29; f[0x43] = 0x02; /* bits por registrador, 41 valores iniciais do rádio (0xCE..0xF6, todos 0), 2 registradores de rádio por canal */
  /* Tabelas por canal (ficha do chip, 3.h): 2 índices de banda-base e 2 de rádio, cada um com 14 dados (um por canal 1 a 14). Os valores são NOSSOS, sintéticos e distintos por canal: a WM só os copia
   * para o rádio, e o chip deduz o canal pela dupla que ficou programada (wifi_channel). */
  f[0xF7] = 2;                                   /* quantidade de índices da banda-base por canal (0xCE + 0x29) */
  { static const uint8_t bb_idx[2] = {0x1E, 0x1F}, rf_idx[2] = {0x06, 0x07};
    for (int g = 0; g < 2; g++) {
      uint8_t *t = f + 0xF8 + 15 * g;            /* banda-base: índice e 14 dados */
      t[0] = bb_idx[g];
      for (int c = 0; c < 14; c++) t[1 + c] = (uint8_t)((g ? 0x50 : 0x30) + c);
      t = f + 0x116 + 15 * g;                    /* rádio: índice e 14 dados (distintos por canal e entre os dois índices) */
      t[0] = rf_idx[g];
      for (int c = 0; c < 14; c++) t[1 + c] = (uint8_t)(g ? 0xA0 + 3 * c : 0x40 + c);
    }
  }
  memset(f + 0x134, 0xFF, 0x162 - 0x134);        /* o resto do bloco */
  f[0x162] = 0x1A; f[0x163] = 0xFF;
  { uint16_t crc = nds_crc16(f + 0x2C, 0x138, 0); f[0x2A] = (uint8_t)crc; f[0x2B] = (uint8_t)(crc >> 8); }
  for (int copy = 0; copy < 2; copy++) {
    uint8_t *u = f + 0x3FE00 + 0x100 * copy;
    memset(u, 0, 0x100);
    u[0] = 5; u[1] = 0;      /* versão */
    u[2] = 0;                /* cor favorita */
    u[3] = 1; u[4] = 1;      /* aniversário */
    static const char nick[] = "Player";
    for (int i = 0; nick[i]; i++) { u[6 + 2 * i] = (uint8_t)nick[i]; u[0x1A] = (uint8_t)(i + 1); }
    /* calibração da tela de toque: leitura = pixel*16 + 8 */
    u[0x58] = 0x08; u[0x59] = 0x01; u[0x5A] = 0x08; u[0x5B] = 0x01; u[0x5C] = 16; u[0x5D] = 16;
    u[0x5E] = 0x08; u[0x5F] = 0x0F; u[0x60] = 0x08; u[0x61] = 0x0B; u[0x62] = 240; u[0x63] = 176;
    u[0x64] = 1; u[0x65] = 0; /* idioma: inglês */
    u[0x70] = (uint8_t)(copy ? 0 : 1);
    uint16_t crc = nds_crc16(u, 0x70, 0xFFFF);
    u[0x72] = (uint8_t)crc; u[0x73] = (uint8_t)(crc >> 8);
  }
  /* o contador de atualização decide qual das duas cópias vale; deixa a primeira como a mais nova */
  n->pm_regs[0] = 0x0D;
}

static uint16_t tsc_convert(NDS *n, int ctrl) {
  int ch = (ctrl >> 4) & 7;
  switch (ch) {
  case 1: return n->pen ? (uint16_t)(n->pen_y * 16 + 8) : 0xFFF;
  case 5: return n->pen ? (uint16_t)(n->pen_x * 16 + 8) : 0;
  case 3: return n->pen ? 0x080 : 0;
  case 4: return n->pen ? 0x7C0 : 0xFFF;
  case 2: return 0x800; /* bateria */
  case 6: return 0x800; /* microfone */
  default: return 0x300; /* temperatura */
  }
}

uint8_t spi_write(NDS *n, uint8_t v, int device, bool hold) {
  uint8_t out = 0;
  if (device == 1) { /* firmware (memória Flash serial) */
    switch (n->fw_state) {
    case 0:
      n->fw_cmd = v;
      n->fw_addr = 0;
      n->fw_an = 0;
      switch (v) {
      case 0x06: n->fw_wel = true; break;
      case 0x04: n->fw_wel = false; break;
      case 0x05: n->fw_state = 4; break;
      case 0x9F: n->fw_state = 5; break;
      case 0x03: case 0x0B: case 0x0A: case 0x02: case 0xDB: case 0xD8: n->fw_state = 1; break;
      default: break;
      }
      break;
    case 1:
      n->fw_addr = (n->fw_addr << 8) | v;
      if (++n->fw_an == 3) {
        n->fw_addr &= 0x3FFFF;
        n->fw_state = n->fw_cmd == 0x0B ? 2 : 3;
        if (n->fw_wel && n->fw_cmd == 0xDB) memset(&n->fw[n->fw_addr & ~0xFFu], 0xFF, 0x100);
        if (n->fw_wel && n->fw_cmd == 0xD8) memset(&n->fw[n->fw_addr & ~0xFFFFu], 0xFF, 0x10000);
        if (n->fw_wel && n->fw_cmd == 0x0A) memset(&n->fw[n->fw_addr & ~0xFFu], 0xFF, 0x100);
      }
      break;
    case 2: n->fw_state = 3; break;
    case 3:
      if (n->fw_cmd == 0x03 || n->fw_cmd == 0x0B) { out = n->fw[n->fw_addr & 0x3FFFF]; n->fw_addr++; }
      else if (n->fw_wel && (n->fw_cmd == 0x0A || n->fw_cmd == 0x02)) {
        uint32_t page = n->fw_addr & ~0xFFu;
        uint8_t *p = &n->fw[n->fw_addr & 0x3FFFF];
        *p = n->fw_cmd == 0x02 ? (*p & v) : v;
        n->fw_addr = page | ((n->fw_addr + 1) & 0xFF);
      }
      break;
    case 4: out = n->fw_wel ? 2 : 0; break;
    case 5: { static const uint8_t id[3] = {0x20, 0x40, 0x12}; out = id[n->fw_an++ % 3]; break; }
    default: break;
    }
    if (!hold) {
      if (n->fw_cmd == 0x0A || n->fw_cmd == 0x02 || n->fw_cmd == 0xDB || n->fw_cmd == 0xD8) n->fw_wel = false;
      n->fw_state = 0;
    }
  } else if (device == 2) { /* tela de toque */
    if (v & 0x80) {
      out = n->tsc_pos == 1 ? (uint8_t)(n->tsc_val << 3) : 0;
      n->tsc_ctrl = v;
      n->tsc_val = tsc_convert(n, v);
      n->tsc_pos = 0;
    } else if (n->tsc_pos == 0) { out = (uint8_t)(n->tsc_val >> 5); n->tsc_pos = 1; }
    else if (n->tsc_pos == 1) { out = (uint8_t)(n->tsc_val << 3); n->tsc_pos = 2; }
  } else if (device == 0) { /* gerenciador de energia */
    if (n->pm_state == 0) {
      n->pm_reg = v;
      n->pm_state = 1;
    } else {
      int r = n->pm_reg & 7;
      if (n->pm_reg & 0x80) out = r == 1 ? 0 : n->pm_regs[r];
      else {
        n->pm_regs[r] = v;
      }
    }
    if (!hold) n->pm_state = 0;
  }
  return out;
}

/* ---------------- relógio (RTC) ---------------- */

static uint8_t bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

static void rtc_fill(NDS *n, int reg) {
  time_t t = (time_t)clock_naive(&n->clock, n->clock_now ? n->clock_now : n->clock_emu ? n->clock_emu_base + n->now / ARM9_HZ : (int64_t)time(NULL)); /* relógio do console: segundos de calendário sem fuso */
  struct tm tm;
  gmtime_r(&t, &tm);
  n->rtc_pos = 0;
  switch (reg) {
  case 0: n->rtc_buf[0] = n->rtc_status1; n->rtc_len = 1; break;
  case 1: n->rtc_buf[0] = n->rtc_status2; n->rtc_len = 1; break;
  case 2:
    n->rtc_buf[0] = bcd(tm.tm_year % 100); n->rtc_buf[1] = bcd(tm.tm_mon + 1); n->rtc_buf[2] = bcd(tm.tm_mday);
    n->rtc_buf[3] = (uint8_t)tm.tm_wday;
    n->rtc_buf[4] = bcd(tm.tm_hour) | (tm.tm_hour >= 12 ? 0x40 : 0);
    n->rtc_buf[5] = bcd(tm.tm_min); n->rtc_buf[6] = bcd(tm.tm_sec);
    n->rtc_len = 7;
    break;
  case 3:
    n->rtc_buf[0] = bcd(tm.tm_hour) | (tm.tm_hour >= 12 ? 0x40 : 0);
    n->rtc_buf[1] = bcd(tm.tm_min); n->rtc_buf[2] = bcd(tm.tm_sec);
    n->rtc_len = 3;
    break;
  default: memset(n->rtc_buf, 0, sizeof n->rtc_buf); n->rtc_len = 3; break;
  }
}

/* Comando do relógio do DS (S-35199A01): no fio vão os bits 0110, depois o registrador (3 bits, do mais para o menos significativo) e
 * por fim o bit de leitura. Os bytes saem do bit menos significativo para o mais, então o byte montado aqui tem 0110 nos bits 0-3, o
 * registrador de trás para a frente nos bits 4-6 e a leitura no bit 7: o RTC_ReadDateTime do NitroSDK manda 0xA6 (registrador 2), o
 * RTC_ReadTime manda 0xE6 (registrador 3), o RTC_ReadStatus1 manda 0x86 (registrador 0). */
static int rtc_cmd_reg(uint8_t b) { return ((b >> 4) & 1) << 2 | ((b >> 5) & 1) << 1 | ((b >> 6) & 1); }

static void rtc_byte(NDS *n, uint8_t b) {
  if (n->rtc_n == 0) {
    n->rtc_cmd = b;
    if ((b & 0x0F) == 0x06 && (b & 0x80)) rtc_fill(n, rtc_cmd_reg(b));
  } else if ((n->rtc_cmd & 0x0F) == 0x06 && !(n->rtc_cmd & 0x80)) {
    int reg = rtc_cmd_reg(n->rtc_cmd);
    if (reg == 0 && n->rtc_n == 1) { n->rtc_status1 = (n->rtc_status1 & ~0x0E) | (b & 0x0E); if (b & 1) n->rtc_status1 = 0x02; }
    if (reg == 1 && n->rtc_n == 1) n->rtc_status2 = b;
  }
  n->rtc_n++;
}

void rtc_write(NDS *n, uint16_t v) {
  uint8_t old = n->rtc_io;
  n->rtc_io = (uint8_t)(v & 0x77);
  bool cs = v & 4, sck = v & 2, sio = v & 1, out_dir = v & 0x10;
  if (!cs) {
    n->rtc_cs = false;
    n->rtc_bit = 0;
    n->rtc_in = 0;
    n->rtc_n = 0;
    return;
  }
  if (!n->rtc_cs) { n->rtc_cs = true; n->rtc_bit = 0; n->rtc_in = 0; n->rtc_n = 0; n->rtc_pos = 0; n->rtc_out_n = 0; }
  bool rise = !(old & 2) && sck, fall = (old & 2) && !sck;
  if (out_dir) { /* o jogo escreve: o chip amostra o bit na subida do relógio */
    if (rise) {
      n->rtc_in |= (uint8_t)(sio << n->rtc_bit);
      if (++n->rtc_bit == 8) { uint8_t b = n->rtc_in; n->rtc_bit = 0; n->rtc_in = 0; rtc_byte(n, b); }
    }
  } else if (fall) { /* o jogo lê: o chip apresenta o bit na descida e o jogo o lê antes da subida seguinte */
    uint8_t byte = n->rtc_pos < n->rtc_len ? n->rtc_buf[n->rtc_pos] : 0;
    n->rtc_sio = (byte >> n->rtc_bit) & 1;
  } else if (rise) {
    if (++n->rtc_bit == 8) { n->rtc_bit = 0; n->rtc_pos++; }
  }
}

uint16_t rtc_read(NDS *n) {
  uint16_t v = n->rtc_io;
  if (!(v & 0x10)) v = (v & ~1u) | n->rtc_sio;
  return v;
}
