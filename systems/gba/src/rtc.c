#define _POSIX_C_SOURCE 200809L /* localtime_r e gmtime_r */
#include <string.h>
#include <time.h>
#include "compat.h"

#include "gba.h"

/* Relógio S-3511A dos cartuchos Ruby, Sapphire e Emerald. O jogo o controla por três pinos no endereço 0x080000C4:
 *   bit 0 = SCK (relógio), bit 1 = SIO (dados), bit 2 = CS (seleção).
 * Uma transferência começa quando CS sobe e termina quando CS desce. O comando (8 bits, do mais significativo
 * ao menos) é 0110 nnn r, com n = 0 reset, 1 status, 2 data e hora, 3 hora, 4 alarme e r = 1 para ler.
 * Os dados vão e vêm um bit por borda de subida de SCK, do menos significativo ao mais. */

enum { IDLE, COMMAND, READ, WRITE };
enum { CMD_RESET, CMD_STATUS, CMD_DATETIME, CMD_TIME, CMD_ALARM };

static uint8_t bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

/* ---- alinhamento com o relógio do console ----
 * O jogo não mostra a hora do chip: ele mostra chip - deslocamento (RtcCalcLocalTime), e o deslocamento (dias, horas, minutos e segundos)
 * fica no save, calculado quando o jogador acertou o relógio. Para o jogo mostrar o horário do console, o chip tem de dizer
 * console + deslocamento. Achamos onde o jogo guarda o deslocamento lendo o código dele (a função RtcCalcLocalTime, que carrega os
 * endereços de sRtc, gLocalTime e do deslocamento): serve para Ruby, Sapphire e Emerald sem tabela de endereços. */
static uint16_t rom16(const GBA *g, size_t o) { return (uint16_t)(g->rom[o] | g->rom[o + 1] << 8); }
static uint32_t rom32(const GBA *g, size_t o) { return rom16(g, o) | (uint32_t)rom16(g, o + 2) << 16; }
static bool is_bl(const GBA *g, size_t o) { return (rom16(g, o) & 0xF800) == 0xF000 && (rom16(g, o + 2) & 0xF800) == 0xF800; }
/* "ldr rN, [pc, #imm]" em o: o valor da palavra que ele carrega (ou 0 se não for esse tipo de instrução) */
static uint32_t lit(const GBA *g, size_t o, uint16_t insn_mask_hi) {
  uint16_t h = rom16(g, o);
  if ((h & 0xFF00) != insn_mask_hi) return 0;
  size_t a = ((o + 4) & ~(size_t)3) + (size_t)(h & 0xFF) * 4;
  return a + 4 <= g->rom_size ? rom32(g, a) : 0;
}
static bool iwram(uint32_t a) { return a >= 0x03000000 && a < 0x03008000; }

void rtc_scan_game(GBA *g) {
  g->rtc_off_kind = 0;
  g->rtc_off_addr = 0;
  if (!g->has_rtc) return;
  for (size_t o = 0; o + 32 <= g->rom_size && g->rtc_off_kind == 0; o += 2) {
    if (rom16(g, o) != 0xB510 || (rom16(g, o + 2) & 0xFF00) != 0x4C00 || rom16(g, o + 4) != 0x1C20 || !is_bl(g, o + 6)) continue; /* push {r4,lr}; ldr r4,=sRtc; mov r0,r4; bl RtcGetInfo */
    uint32_t srtc = lit(g, o + 2, 0x4C00), local = lit(g, o + 10, 0x4900);
    if (!iwram(srtc) || !iwram(local)) continue;
    if ((rom16(g, o + 12) & 0xFF00) == 0x4A00 && rom16(g, o + 14) == 0x1C20 && is_bl(g, o + 16) && rom16(g, o + 20) == 0xBC10) { /* Ruby e Sapphire: ldr r2,=&gSaveBlock2.localTimeOffset */
      uint32_t off = lit(g, o + 12, 0x4A00);
      if (off >= 0x02000000 && off < 0x02040000) { g->rtc_off_kind = 1; g->rtc_off_addr = off; }
    } else if ((rom16(g, o + 12) & 0xFF00) == 0x4800 && rom16(g, o + 14) == 0x6802 && rom16(g, o + 16) == 0x3298 && rom16(g, o + 18) == 0x1C20 && is_bl(g, o + 20)) { /* Emerald: *gSaveBlock2Ptr + 0x98 */
      uint32_t ptr = lit(g, o + 12, 0x4800);
      if (iwram(ptr)) { g->rtc_off_kind = 2; g->rtc_off_addr = ptr; }
    }
  }
}

bool rtc_can_align(const GBA *g) { return g->has_rtc && g->rtc_off_kind != 0; }

/* O deslocamento que o jogo guarda (struct Time: dias s16, horas, minutos e segundos s8), em segundos. 0 se ainda não existe. */
static int64_t game_offset(const GBA *g) {
  uint64_t a = g->rtc_off_addr; /* 64 bits: o ponteiro do jogo mais 0x98 não pode dar a volta e passar na conferência */
  if (g->rtc_off_kind == 2) {
    const uint8_t *p = g->iwram + (g->rtc_off_addr - 0x03000000);
    a = (uint64_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24) + 0x98;
  }
  if (g->rtc_off_kind == 0 || a < 0x02000000 || a + 5 > 0x02040000) return 0; /* o SaveBlock2 ainda não existe (Emerald) */
  const uint8_t *p = g->ewram + (a - 0x02000000);
  return (int16_t)(p[0] | p[1] << 8) * 86400LL + (int8_t)p[2] * 3600LL + (int8_t)p[3] * 60LL + (int8_t)p[4];
}

/* os campos que o chip mostra: o horário do console (do PC ou o específico) mais o deslocamento do jogo, de modo que o jogo (chip - deslocamento)
 * mostre o horário do console. Segundos de calendário, lidos como data e hora sem fuso. */
static void now_fields(const GBA *g, struct tm *tm) {
  int64_t naive = clock_naive(&g->clock, g->clock_now ? g->clock_now : (int64_t)time(NULL));
  int64_t shown = naive + game_offset(g);
  if (!clock_in_range(shown)) shown = naive; /* o chip só tem anos de 2000 a 2099 */
  time_t t = (time_t)shown;
  gmtime_r(&t, tm);
}

void rtc_reset(GBA *g) {
  memset(&g->rtc, 0, sizeof g->rtc);
  g->rtc.status = 0x40; /* 24 horas, sem falha de energia */
}

static void begin_data(GBA *g) {
  Rtc *r = &g->rtc;
  int n = (r->cmd >> 1) & 7;
  bool read = r->cmd & 1;
  struct tm tm;
  r->byte = r->bits = 0;
  switch (n) {
  case CMD_RESET: r->status = 0x40; r->phase = IDLE; return;
  case CMD_STATUS: r->nbytes = 1; r->out[0] = r->status; break;
  case CMD_DATETIME:
    now_fields(g, &tm);
    r->nbytes = 7;
    r->out[0] = bcd(tm.tm_year % 100); r->out[1] = bcd(tm.tm_mon + 1); r->out[2] = bcd(tm.tm_mday); r->out[3] = bcd(tm.tm_wday);
    r->out[4] = bcd(tm.tm_hour); r->out[5] = bcd(tm.tm_min); r->out[6] = bcd(tm.tm_sec);
    break;
  case CMD_TIME:
    now_fields(g, &tm);
    r->nbytes = 3;
    r->out[0] = bcd(tm.tm_hour); r->out[1] = bcd(tm.tm_min); r->out[2] = bcd(tm.tm_sec);
    break;
  case CMD_ALARM: r->nbytes = 2; r->out[0] = r->out[1] = 0; break;
  default: r->phase = IDLE; return;
  }
  r->in = 0;
  r->phase = read ? READ : WRITE;
}

static void rtc_pins(GBA *g, uint8_t pins) {
  Rtc *r = &g->rtc;
  uint8_t old = r->pins;
  r->pins = pins;
  bool cs = pins & 4, sck = pins & 1, ocs = old & 4, osck = old & 1;
  if (!cs) { r->phase = IDLE; return; }
  if (!ocs) { r->phase = COMMAND; r->bits = 0; r->cmd = 0; return; } /* CS subiu: começa uma transferência */
  if (!(sck && !osck)) return;                                         /* só importa a borda de subida de SCK */
  int sio = (pins >> 1) & 1;
  switch (r->phase) {
  case COMMAND:
    r->cmd = (uint8_t)((r->cmd << 1) | sio);
    if (++r->bits == 8) {
      if ((r->cmd & 0xF0) == 0x60) begin_data(g);
      else r->phase = IDLE;
    }
    break;
  case READ:
    r->sio = (r->out[r->byte] >> r->bits) & 1;
    if (++r->bits == 8) { r->bits = 0; if (r->byte + 1 < r->nbytes) r->byte++; }
    break;
  case WRITE:
    r->in |= (uint8_t)(sio << r->bits);
    if (++r->bits == 8) {
      if (((r->cmd >> 1) & 7) == CMD_STATUS && r->byte == 0) r->status = r->in & 0x6A; /* só os bits de configuração */
      r->bits = 0; r->in = 0;
      if (r->byte + 1 < r->nbytes) r->byte++;
    }
    break;
  default: break;
  }
}

/* O que o chip enxerga nos pinos: só o que o jogo está dirigindo como saída. */
static void drive(GBA *g) { rtc_pins(g, (uint8_t)(g->rtc_gpio[0] & g->rtc_gpio[1] & 7)); }

uint16_t rtc_gpio_read16(GBA *g, uint32_t off) {
  switch (off) {
  case 0xC4: { /* pinos de saída: o que o jogo escreveu; entrada: SIO vem do chip */
    uint16_t dir = g->rtc_gpio[1] & 7;
    return (uint16_t)((g->rtc_gpio[0] & dir) | ((g->rtc.sio << 1) & ~dir & 2));
  }
  case 0xC6: return g->rtc_gpio[1] & 7;
  default: return g->rtc_gpio[2] & 1;
  }
}

void rtc_gpio_write16(GBA *g, uint32_t off, uint16_t v) {
  switch (off) {
  case 0xC4: g->rtc_gpio[0] = v & 7; drive(g); break;
  case 0xC6: g->rtc_gpio[1] = v & 7; drive(g); break;
  default: g->rtc_gpio[2] = v & 1; break;
  }
}
