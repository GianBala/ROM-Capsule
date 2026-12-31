#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nds.h"

/* Wi-Fi do DS (F1 do plano da conexão do DS, docs/plano-conexao-ds-2026-11-17.md): o controlador do chip visto pelo ARM7. Escrito a partir da ficha de comportamento
 * (docs/analise-referencias-2026-10-18/ds-wifi/ficha-chip-wifi.md), do GBATEK ("DS Wifi ...") e do que a biblioteca WL dos jogos confere; nenhum código de emulador foi aberto nem copiado.
 *
 * Estado desta versão: passos 1 e 2 da ficha (o mapa de registradores com valores ao ligar e máscaras; W_IF, W_IE, W_IF_SET e a regra da borda da linha IRQ_WIFI). A energia do transceptor
 * (passo 3), o contador de microssegundos, a transmissão, a recepção, o beacon e o MP (passos 4 a 12) ainda são o esboço anterior: o chip responde o que a biblioteca confere ao iniciar,
 * e nenhum quadro é enviado nem recebido. */

enum {
  W_ID = 0x000, W_MODE_RST = 0x004, W_MODE_WEP = 0x006, W_IF = 0x010, W_IE = 0x012, W_POWER_US = 0x036, W_POWERSTATE = 0x03C, W_POWERFORCE = 0x040, W_RANDOM = 0x044,
  W_RXCNT = 0x030, W_RXBUF_BEGIN = 0x050, W_RXBUF_END = 0x052, W_RXBUF_WRCSR = 0x054, W_RXBUF_WR_ADDR = 0x056, W_RXBUF_RD_ADDR = 0x058, W_RXBUF_READCSR = 0x05A, W_RXBUF_COUNT = 0x05C,
  W_RXBUF_RD_DATA = 0x060, W_RXBUF_GAP = 0x062, W_RXBUF_GAPDISP = 0x064, W_TXBUF_WR_ADDR = 0x068, W_TXBUF_COUNT = 0x06C, W_TXBUF_WR_DATA = 0x070, W_TXBUF_GAP = 0x074, W_TXBUF_GAPDISP = 0x076,
  W_TXBUF_LOC1 = 0x0A0, W_TXBUF_LOC2 = 0x0A4, W_TXBUF_LOC3 = 0x0A8, W_TXREQ_RESET = 0x0AC, W_TXREQ_SET = 0x0AE, W_TXBUF_RESET = 0x0B4,
  W_PREAMBLE = 0x0BC, W_TXREQ_READ = 0x0B0, W_LISTENCOUNT = 0x088, W_BEACONINT = 0x08C, W_LISTENINT = 0x08E,
  W_US_COUNTCNT = 0x0E8, W_US_COMPARECNT = 0x0EA, W_CMD_COUNTCNT = 0x0EE, W_US_COMPARE0 = 0x0F0, W_US_COMPARE1 = 0x0F2, W_US_COMPARE2 = 0x0F4, W_US_COMPARE3 = 0x0F6,
  W_US_COUNT0 = 0x0F8, W_US_COUNT3 = 0x0FE, W_PRE_BEACON = 0x110, W_CMD_COUNT = 0x118, W_BEACON_COUNT = 0x11C, W_POST_BEACON = 0x134,
  W_BB_CNT = 0x158, W_BB_WRITE = 0x15A, W_BB_READ = 0x15C, W_BB_BUSY = 0x15E,
  W_RF_DATA2 = 0x17C, W_RF_DATA1 = 0x17E, W_RF_BUSY = 0x180, W_RF_PINS = 0x19C, W_RF_STATUS = 0x214, W_IF_SET = 0x21C,
};
#define REG(o) w->io[(o) >> 1]

/* ---- F0.5 (docs/plano-conexao-ds-2026-11-17.md): inventário do uso do Wi-Fi pelos jogos. Só com POKE_WIFI_LOG=1; sem a variável, nada disto roda. ---- */
bool g_wifilog;
static bool wl_checked;
static uint32_t wl_rd[0x800], wl_wr[0x800];                 /* acessos por registrador (índice = deslocamento >> 1) */
static uint16_t wl_vals[0x800][6]; static uint8_t wl_nvals[0x800]; /* até 6 valores distintos escritos */
static uint32_t wl_swi[2][256];                             /* SWIs chamados: [0] ARM9, [1] ARM7 */
static uint32_t wl_vcount_wr[2];                            /* escritas que cobrem o VCOUNT (0x04000006): [0] ARM9, [1] ARM7 */
typedef struct { int64_t t; uint16_t reg, val; uint32_t pc; } WlEv;
enum { WL_EVMAX = 3000 };
static WlEv wl_ev[WL_EVMAX]; static int wl_nev;            /* as primeiras escritas, em ordem */
static uint32_t wl_code[2][8][36];
static uint32_t wl_pc[2][8], wl_pcn[2][8];                  /* PCs do ARM7 que leem 0x19C (W_RF_PINS, [0]) e 0x214 (W_RF_STATUS, [1]): os 8 mais frequentes (P12b da ficha) */
static bool wl_on(void) {
  if (!wl_checked) { const char *e = getenv("POKE_WIFI_LOG"); g_wifilog = e && *e && *e != '0'; wl_checked = true; }
  return g_wifilog;
}
static void wl_access(NDS *n, uint32_t a, uint16_t v, bool write) {
  unsigned i = (a & 0x7FFE) >> 1;
  if (i >= 0x800) return;
  if (!write) {
    wl_rd[i]++;
    int which = a == 0x19C ? 0 : a == 0x214 ? 1 : -1;
    if (which >= 0) {
      int k = 0; while (k < 8 && wl_pcn[which][k] && wl_pc[which][k] != n->c7.pc) k++;
      if (k < 8) {
        if (!wl_pcn[which][k]) for (int w = 0; w < 36; w++) wl_code[which][k][w] = bus7_rd32(n, n->c7.pc - 0x40 + 4 * (uint32_t)w); /* o código na hora da primeira leitura: no fim da execução a região (VRAM do ARM7) pode já não estar mapeada */
        wl_pc[which][k] = n->c7.pc; wl_pcn[which][k]++;
      }
    }
    return;
  }
  wl_wr[i]++;
  unsigned k;
  for (k = 0; k < wl_nvals[i]; k++) if (wl_vals[i][k] == v) break;
  if (k == wl_nvals[i] && k < 6) wl_vals[i][wl_nvals[i]++] = v;
  if (wl_nev < WL_EVMAX) wl_ev[wl_nev++] = (WlEv){n->c7.time, (uint16_t)(a & 0x7FFE), v, n->c7.pc};
}
/* o tráfego do ar (POKE_WIFI_LOG=1): cada quadro que o chip manda, ouve ou recusa, para depurar o par; só as primeiras 60.000 linhas. dir: 'T' transmitiu, 'R' recebeu e guardou, 'r' ouviu e recusou, 'p' perdeu (anel cheio) */
void wifi_log_air(const NDS *n, char dir, int64_t t, int ch, int rate, int kind, const uint8_t *d, unsigned len, int code) {
  static unsigned linhas;
  if (!wl_on() || linhas >= 60000) return;
  linhas++;
  unsigned fc = len >= 2 ? (unsigned)(d[0] | d[1] << 8) : 0;
  uint32_t h = 2166136261u;
  for (unsigned k = 24; k + 4 < len; k++) h = (h ^ d[k]) * 16777619u;   /* resumo do corpo (sem o cabeçalho de 24 bytes e o FCS) */
  fprintf(stderr, "air %c t=%lld ch=%d %dM tipo=%d len=%u fc=%04X cod=%d a1=%02X%02X%02X%02X%02X%02X corpo=%08X" "\n", dir, (long long)t, ch, rate, kind, len, fc, code, len >= 10 ? d[4] : 0, len >= 10 ? d[5] : 0, len >= 10 ? d[6] : 0, len >= 10 ? d[7] : 0, len >= 10 ? d[8] : 0, len >= 10 ? d[9] : 0, h);
  (void)n;
}
/* uma linha de depuração do chip (POKE_WIFI_LOG=1), com o instante em ciclos do ARM9; só as primeiras 1500 */
void wifi_logf(const NDS *n, int64_t t, const char *fmt, ...) {
  static unsigned linhas;
  if (!wl_on() || linhas >= 1500) return;
  linhas++;
  va_list ap;
  fprintf(stderr, "wifi t=%lld ", (long long)t);
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
  fputc(10, stderr);
  (void)n;
}
void wifi_log_swi(int cpu, int num) { if (wl_on() && (unsigned)num < 256) wl_swi[cpu & 1][num]++; }
void wifi_log_io_write(int cpu, uint32_t off, int size) { if (wl_on() && off <= 7 && off + (uint32_t)size > 6) wl_vcount_wr[cpu & 1]++; }
void wifi_log_dump(NDS *n) {
  if (!wl_on()) return;
  fprintf(stderr, "== POKE_WIFI_LOG: registradores do Wi-Fi acessados (deslocamento: leituras, escritas, valores escritos distintos) ==\n");
  for (unsigned i = 0; i < 0x800; i++) {
    if (!wl_rd[i] && !wl_wr[i]) continue;
    fprintf(stderr, "reg %04X: r=%u w=%u", i * 2, wl_rd[i], wl_wr[i]);
    for (unsigned k = 0; k < wl_nvals[i]; k++) fprintf(stderr, " %04X", wl_vals[i][k]);
    if (wl_wr[i] && wl_nvals[i] == 6) fprintf(stderr, " ...");
    fputc('\n', stderr);
  }
  fprintf(stderr, "== escritas em VCOUNT (0x04000006): ARM9=%u ARM7=%u ==\n", wl_vcount_wr[0], wl_vcount_wr[1]);
  for (int c = 0; c < 2; c++) {
    fprintf(stderr, "== SWIs %s:", c ? "ARM7" : "ARM9");
    for (int s = 0; s < 256; s++) if (wl_swi[c][s]) fprintf(stderr, " %02X x%u", s, wl_swi[c][s]);
    fputc('\n', stderr);
  }
  for (int wh = 0; wh < 2; wh++) {
    fprintf(stderr, "== PCs do ARM7 que leem %s:", wh ? "W_RF_STATUS (0x214)" : "W_RF_PINS (0x19C)");
    for (int k = 0; k < 8 && wl_pcn[wh][k]; k++) fprintf(stderr, " %08X x%u", wl_pc[wh][k], wl_pcn[wh][k]);
    fputc(10, stderr);
    if (wl_pcn[wh][0]) { /* o código em volta do PC mais frequente, palavra a palavra (ARM ou Thumb: quem lê decide) */
      uint32_t base = wl_pc[wh][0] - 0x40;
      for (int w = 0; w < 36; w++) fprintf(stderr, "  %08X: %08X%c", base + 4 * (uint32_t)w, wl_code[wh][0][w], 10);
    }
  }
  fprintf(stderr, "== primeiras %d escritas no Wi-Fi (tempo do ARM9, pc do ARM7, registrador, valor) ==\n", wl_nev);
  for (int i = 0; i < wl_nev; i++) fprintf(stderr, "w %lld pc=%08X %04X <- %04X\n", (long long)wl_ev[i].t, wl_ev[i].pc, wl_ev[i].reg, wl_ev[i].val);
}

#ifdef POKE_TRACE
/* Rastro temporizado do chip (só com -DPOKE_TRACE): POKE_WIFI_EV_FILE=arquivo, POKE_WIFI_EV_FROM=ciclo do ARM9 inicial, POKE_WIFI_EV_MAX=quantas linhas. Escritas do ARM7 e IRQs do chip, com o instante. */
static FILE *wev_fp; static int wev_tried; static int64_t wev_from; static long wev_left;
static void wev(const NDS *n, const char *fmt, ...) {
  if (!wev_tried) {
    wev_tried = 1; const char *f = getenv("POKE_WIFI_EV_FILE"), *a = getenv("POKE_WIFI_EV_FROM"), *m = getenv("POKE_WIFI_EV_MAX");
    if (f && *f) { wev_fp = fopen(f, "w"); wev_from = a ? atoll(a) : 0; wev_left = m ? atol(m) : 20000; }
  }
  if (!wev_fp || wev_left <= 0 || n->c7.time < wev_from) return;
  wev_left--;
  fprintf(wev_fp, "%lld ", (long long)n->c7.time);
  va_list ap; va_start(ap, fmt); vfprintf(wev_fp, fmt, ap); va_end(ap);
  fputc(10, wev_fp); fflush(wev_fp);
}
#define WEV(n, ...) wev(n, __VA_ARGS__)
#else
#define WEV(n, ...) ((void)0)
#endif

/* Mapa de registradores (tabela 2.2 da ficha): {deslocamento a partir de 0x04808000, valor ao ligar, bits que guardam, tipo}. Tipos: K_RW guarda (valor & máscara); K_R só leitura, a escrita
 * é ignorada; K_W só escrita, a leitura devolve 0; K_SP tem tratamento próprio no código (ou, sem ele, guarda o valor inteiro, como o esboço anterior). Registrador fora da tabela guarda o
 * valor inteiro (como antes). A biblioteca WL testa a escrita e a leitura de uns 27 registradores com 5A5A, A5A5 e valores próprios já mascarados, então um chip com as máscaras do GBATEK passa. */
enum { K_RW, K_R, K_W, K_SP, K_UNK };
static const struct { uint16_t off, init, mask; uint8_t kind; } REGS[] = {
  {0x000, 0xC340, 0x0000, K_SP}, /* W_ID */
  {0x004, 0x0000, 0x9FFF, K_RW}, /* W_MODE_RST */
  {0x006, 0x0000, 0x007F, K_RW}, /* W_MODE_WEP */
  {0x008, 0x0000, 0xFFFF, K_RW}, /* W_TXSTATCNT */
  {0x00A, 0x0000, 0xFFFF, K_RW}, /* W_X_00Ah */
  {0x010, 0x0000, 0xFFFF, K_SP}, /* W_IF */
  {0x012, 0x0000, 0xFFFF, K_SP}, /* W_IE */
  {0x018, 0xFFFF, 0xFFFF, K_RW}, /* W_MACADDR_0 */
  {0x01A, 0xFFFF, 0xFFFF, K_RW}, /* W_MACADDR_1 */
  {0x01C, 0xFFFF, 0xFFFF, K_RW}, /* W_MACADDR_2 */
  {0x020, 0xFFFF, 0xFFFF, K_RW}, /* W_BSSID_0 */
  {0x022, 0xFFFF, 0xFFFF, K_RW}, /* W_BSSID_1 */
  {0x024, 0xFFFF, 0xFFFF, K_RW}, /* W_BSSID_2 */
  {0x028, 0x0000, 0x000F, K_RW}, /* W_AID_LOW */
  {0x02A, 0x0000, 0x07FF, K_RW}, /* W_AID_FULL */
  {0x02C, 0x0707, 0xFFFF, K_RW}, /* W_TX_RETRYLIMIT */
  {0x02E, 0x0000, 0x0001, K_RW}, /* W_INTERNAL */
  {0x030, 0x0000, 0xFF0E, K_RW}, /* W_RXCNT */
  {0x032, 0x0000, 0xFFFF, K_RW}, /* W_WEP_CNT */
  {0x034, 0x0000, 0x0000, K_R}, /* W_INTERNAL */
  {0x036, 0x0001, 0x0003, K_RW}, /* W_POWER_US */
  {0x038, 0x0003, 0x0007, K_RW}, /* W_POWER_TX */
  {0x03C, 0x0000, 0x0000, K_SP}, /* W_POWERSTATE */
  {0x040, 0x0000, 0x0000, K_SP}, /* W_POWERFORCE */
  {0x044, 0x0000, 0x0000, K_SP}, /* W_RANDOM */
  {0x048, 0x0000, 0x0003, K_RW}, /* W_POWER_? */
  {0x050, 0x4000, 0xFFFF, K_RW}, /* W_RXBUF_BEGIN */
  {0x052, 0x4800, 0xFFFF, K_RW}, /* W_RXBUF_END */
  {0x054, 0x0000, 0x0000, K_R}, /* W_RXBUF_WRCSR */
  {0x056, 0x0000, 0x0FFF, K_RW}, /* W_RXBUF_WR_ADDR */
  {0x058, 0x0000, 0x1FFE, K_RW}, /* W_RXBUF_RD_ADDR */
  {0x05A, 0x0000, 0x0FFF, K_RW}, /* W_RXBUF_READCSR */
  {0x05C, 0x0000, 0x0FFF, K_RW}, /* W_RXBUF_COUNT */
  {0x060, 0x0000, 0x0000, K_SP}, /* W_RXBUF_RD_DATA */
  {0x062, 0x0000, 0x1FFE, K_RW}, /* W_RXBUF_GAP */
  {0x064, 0x0000, 0x0FFF, K_RW}, /* W_RXBUF_GAPDISP */
  {0x068, 0x0000, 0x1FFE, K_RW}, /* W_TXBUF_WR_ADDR */
  {0x06C, 0x0000, 0x0FFF, K_RW}, /* W_TXBUF_COUNT */
  {0x070, 0x0000, 0x0000, K_SP}, /* W_TXBUF_WR_DATA */
  {0x074, 0x0000, 0x1FFE, K_RW}, /* W_TXBUF_GAP */
  {0x076, 0x0000, 0x0FFF, K_RW}, /* W_TXBUF_GAPDISP */
  {0x078, 0x0000, 0x0000, K_W}, /* W_INTERNAL */
  {0x080, 0x0000, 0xFFFF, K_RW}, /* W_TXBUF_BEACON */
  {0x084, 0x0000, 0x00FF, K_RW}, /* W_TXBUF_TIM */
  {0x088, 0x0000, 0x00FF, K_RW}, /* W_LISTENCOUNT */
  {0x08C, 0x0064, 0x03FF, K_RW}, /* W_BEACONINT */
  {0x08E, 0x0000, 0x00FF, K_RW}, /* W_LISTENINT */
  {0x090, 0x0000, 0xFFFF, K_RW}, /* W_TXBUF_CMD */
  {0x094, 0x0000, 0xFFFF, K_RW}, /* W_TXBUF_REPLY1 */
  {0x098, 0x0000, 0x0000, K_R}, /* W_TXBUF_REPLY2 */
  {0x09C, 0x0050, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x0A0, 0x0000, 0xFFFF, K_RW}, /* W_TXBUF_LOC1 */
  {0x0A4, 0x0000, 0xFFFF, K_RW}, /* W_TXBUF_LOC2 */
  {0x0A8, 0x0000, 0xFFFF, K_RW}, /* W_TXBUF_LOC3 */
  {0x0AC, 0x0000, 0x0000, K_W}, /* W_TXREQ_RESET */
  {0x0AE, 0x0000, 0x0000, K_W}, /* W_TXREQ_SET */
  {0x0B0, 0x0010, 0x0000, K_R}, /* W_TXREQ_READ */
  {0x0B4, 0x0000, 0x0000, K_W}, /* W_TXBUF_RESET */
  {0x0B6, 0x0000, 0x0000, K_R}, /* W_TXBUSY */
  {0x0B8, 0x0000, 0x0000, K_R}, /* W_TXSTAT */
  {0x0BA, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x0BC, 0x0001, 0x0007, K_RW}, /* W_PREAMBLE */
  {0x0C0, 0x0000, 0xFFFF, K_RW}, /* W_CMD_TOTALTIME */
  {0x0C4, 0x0000, 0xFFFF, K_RW}, /* W_CMD_REPLYTIME */
  {0x0C8, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x0D0, 0x0401, 0x1FFF, K_RW}, /* W_RXFILTER */
  {0x0D4, 0x0001, 0x0003, K_RW}, /* W_CONFIG_0D4h */
  {0x0D8, 0x0004, 0x0FFF, K_RW}, /* W_CONFIG_0D8h */
  {0x0DA, 0x0602, 0xFFFF, K_RW}, /* W_RX_LEN_CROP */
  {0x0E0, 0x0008, 0x000F, K_RW}, /* W_RXFILTER2 */
  {0x0E8, 0x0000, 0x0001, K_RW}, /* W_US_COUNTCNT */
  {0x0EA, 0x0000, 0x0001, K_RW}, /* W_US_COMPARECNT */
  {0x0EC, 0x3F03, 0x3F1F, K_RW}, /* W_CONFIG_0ECh */
  {0x0EE, 0x0001, 0x0001, K_RW}, /* W_CMD_COUNTCNT */
  {0x0F0, 0xFC00, 0xFC00, K_RW}, /* W_US_COMPARE0 */
  {0x0F2, 0xFFFF, 0xFFFF, K_RW}, /* W_US_COMPARE1 */
  {0x0F4, 0xFFFF, 0xFFFF, K_RW}, /* W_US_COMPARE2 */
  {0x0F6, 0xFFFF, 0xFFFF, K_RW}, /* W_US_COMPARE3 */
  {0x0F8, 0x0000, 0xFFFF, K_RW}, /* W_US_COUNT0 */
  {0x0FA, 0x0000, 0xFFFF, K_RW}, /* W_US_COUNT1 */
  {0x0FC, 0x0000, 0xFFFF, K_RW}, /* W_US_COUNT2 */
  {0x0FE, 0x0000, 0xFFFF, K_RW}, /* W_US_COUNT3 */
  {0x100, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x102, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x104, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x106, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x10C, 0x0000, 0xFFFF, K_RW}, /* W_CONTENTFREE */
  {0x110, 0x0000, 0xFFFF, K_RW}, /* W_PRE_BEACON */
  {0x118, 0x0000, 0xFFFF, K_RW}, /* W_CMD_COUNT */
  {0x11C, 0x0000, 0xFFFF, K_RW}, /* W_BEACON_COUNT */
  {0x120, 0x0048, 0x81FF, K_RW}, /* W_CONFIG_120h */
  {0x122, 0x4840, 0xFFFF, K_RW}, /* W_CONFIG_122h */
  {0x124, 0x0000, 0xFFFF, K_RW}, /* W_CONFIG_124h */
  {0x126, 0x0080, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x128, 0x0000, 0xFFFF, K_RW}, /* W_CONFIG_128h */
  {0x12A, 0x1000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x130, 0x0142, 0x0FFF, K_RW}, /* W_CONFIG_130h */
  {0x132, 0x8064, 0x8FFF, K_RW}, /* W_CONFIG_132h */
  {0x134, 0xFFFF, 0xFFFF, K_RW}, /* W_POST_BEACON */
  {0x140, 0x0000, 0xFFFF, K_RW}, /* W_CONFIG_140h */
  {0x142, 0x2443, 0xFFFF, K_RW}, /* W_CONFIG_142h */
  {0x144, 0x0042, 0x00FF, K_RW}, /* W_CONFIG_144h */
  {0x146, 0x0016, 0x00FF, K_RW}, /* W_CONFIG_146h */
  {0x148, 0x0016, 0x00FF, K_RW}, /* W_CONFIG_148h */
  {0x14A, 0x0016, 0x00FF, K_RW}, /* W_CONFIG_14Ah */
  {0x14C, 0x162C, 0xFFFF, K_RW}, /* W_CONFIG_14Ch */
  {0x150, 0x0204, 0xFF3F, K_RW}, /* W_CONFIG_150h */
  {0x154, 0x0058, 0x7A7F, K_RW}, /* W_CONFIG_154h */
  {0x158, 0x0000, 0x0000, K_SP}, /* W_BB_CNT */
  {0x15A, 0x0000, 0x0000, K_SP}, /* W_BB_WRITE */
  {0x15C, 0x0000, 0x0000, K_SP}, /* W_BB_READ */
  {0x15E, 0x0000, 0x0000, K_SP}, /* W_BB_BUSY */
  {0x160, 0x0100, 0x4100, K_RW}, /* W_BB_MODE */
  {0x168, 0x800D, 0x800F, K_RW}, /* W_BB_POWER */
  {0x16A, 0x0001, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x170, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x172, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x174, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x176, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x178, 0x0800, 0x0000, K_W}, /* W_INTERNAL */
  {0x17C, 0x0000, 0x0000, K_SP}, /* W_RF_DATA2 */
  {0x17E, 0x0000, 0x0000, K_SP}, /* W_RF_DATA1 */
  {0x180, 0x0000, 0x0000, K_SP}, /* W_RF_BUSY */
  {0x184, 0x0018, 0x413F, K_RW}, /* W_RF_CNT */
  {0x190, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x194, 0x0000, 0x0007, K_RW}, /* W_TX_HDR_CNT */
  {0x198, 0x0000, 0x000F, K_RW}, /* W_INTERNAL */
  {0x19C, 0x0004, 0x0000, K_R}, /* W_RF_PINS */
  {0x1A0, 0x0000, 0x0933, K_RW}, /* W_X_1A0h */
  {0x1A2, 0x0001, 0x0003, K_RW}, /* W_X_1A2h */
  {0x1A4, 0x0000, 0xFFFF, K_RW}, /* W_X_1A4h */
  {0x1A8, 0x0000, 0x0000, K_R}, /* W_RXSTAT_INC_IF */
  {0x1AA, 0x0000, 0xFFFF, K_RW}, /* W_RXSTAT_INC_IE */
  {0x1AC, 0x0000, 0x0000, K_R}, /* W_RXSTAT_OVF_IF */
  {0x1AE, 0x0000, 0xFFFF, K_RW}, /* W_RXSTAT_OVF_IE */
  {0x1B0, 0x0000, 0x0000, K_R}, /* W_RXSTAT */
  {0x1B2, 0x0000, 0x0000, K_R}, /* W_RXSTAT */
  {0x1B4, 0x0000, 0x0000, K_R}, /* W_RXSTAT */
  {0x1B6, 0x0000, 0x0000, K_R}, /* W_RXSTAT */
  {0x1B8, 0x0000, 0x0000, K_R}, /* W_RXSTAT */
  {0x1BA, 0x0000, 0x0000, K_R}, /* W_RXSTAT */
  {0x1BC, 0x0000, 0x0000, K_R}, /* W_RXSTAT */
  {0x1BE, 0x0000, 0x0000, K_R}, /* W_RXSTAT */
  {0x1C0, 0x0000, 0x00FF, K_RW}, /* W_TX_ERR_COUNT */
  {0x1C4, 0x0000, 0x0000, K_R}, /* W_RX_COUNT */
  {0x1D0, 0x0000, 0x0000, K_R}, /* W_CMD_STAT */
  {0x1D2, 0x0000, 0x0000, K_R}, /* W_CMD_STAT */
  {0x1D4, 0x0000, 0x0000, K_R}, /* W_CMD_STAT */
  {0x1D6, 0x0000, 0x0000, K_R}, /* W_CMD_STAT */
  {0x1D8, 0x0000, 0x0000, K_R}, /* W_CMD_STAT */
  {0x1DA, 0x0000, 0x0000, K_R}, /* W_CMD_STAT */
  {0x1DC, 0x0000, 0x0000, K_R}, /* W_CMD_STAT */
  {0x1DE, 0x0000, 0x0000, K_R}, /* W_CMD_STAT */
  {0x1F0, 0x0000, 0x0003, K_RW}, /* W_INTERNAL */
  {0x204, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x208, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x20C, 0x0050, 0x0000, K_W}, /* W_INTERNAL */
  {0x210, 0x0000, 0x0000, K_R}, /* W_TX_SEQNO */
  {0x214, 0x0009, 0x0000, K_R}, /* W_RF_STATUS */
  {0x21C, 0x0000, 0xFBFF, K_SP}, /* W_IF_SET */
  {0x220, 0x0000, 0xFFFF, K_RW}, /* W_RAM_DISABLE */
  {0x224, 0x0003, 0x0003, K_RW}, /* W_INTERNAL */
  {0x228, 0x0000, 0x0000, K_W}, /* W_X_228h */
  {0x230, 0x0047, 0x00FF, K_RW}, /* W_INTERNAL */
  {0x234, 0x0EFF, 0x0EFF, K_RW}, /* W_INTERNAL */
  {0x238, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x23C, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x244, 0x0000, 0xFFFF, K_RW}, /* W_X_244h */
  {0x248, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x24C, 0x0000, 0x0000, K_R}, /* W_INTERNAL */
  {0x24E, 0x0000, 0x0000, K_R}, /* W_INTERNAL */
  {0x250, 0x0000, 0x0000, K_R}, /* W_INTERNAL */
  {0x254, 0x0000, 0x0000, K_W}, /* W_CONFIG_254h */
  {0x258, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x25A, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x25C, 0x0FEF, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x264, 0x0000, 0x0000, K_R}, /* W_INTERNAL */
  {0x268, 0x0005, 0x0000, K_R}, /* W_RXTX_ADDR */
  {0x270, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x272, 0x0001, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x274, 0x000F, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x276, 0x000A, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x290, 0x0000, 0xFFFF, K_RW}, /* W_X_290h */
  {0x2D0, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x2F0, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x2F2, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x2F4, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
  {0x2F6, 0x0000, 0xFFFF, K_RW}, /* W_INTERNAL */
};
static uint8_t reg_kind[0x800];
static uint16_t reg_mask[0x800];

static void regs_init(void) {
  static bool done;
  if (done) return;
  done = true;
  for (unsigned i = 0; i < 0x800; i++) { reg_kind[i] = K_UNK; reg_mask[i] = 0xFFFF; }
  for (size_t k = 0; k < sizeof REGS / sizeof *REGS; k++) { reg_kind[REGS[k].off >> 1] = REGS[k].kind; reg_mask[REGS[k].off >> 1] = REGS[k].mask; }
}

/* Transceptor (ficha 3.a): E0 recém-ligado, E1 desligado, E2 ligando, E3 recepção ociosa. Os estados de transmissão, recepção e de pai do MP (E4 a E6) são do wifi_mac.c (passos 8 a 12). */
enum { WIFI_WAKE_US = 2048 };    /* tempo para o transceptor ficar pronto depois do pedido (ficha 3.a, T4: vem do melonDS e está "a medir", P2) */

static void wifi_sched(NDS *n, int64_t agora);

void wifi_tr_state(Wifi *w, int st) {
  w->tstate = st;
  switch (st) {
  case WS_E0: REG(W_RF_STATUS) = 0x0009; REG(W_RF_PINS) = 0x0004; break;
  case WS_E1: case WS_E2: REG(W_RF_STATUS) = 0x0009; REG(W_RF_PINS) = 0x0046; break;   /* o GBATEK dá 0046 para o transceptor desligado (o melonDS, 0004: divergência V13) */
  case WS_E4: REG(W_RF_STATUS) = 0x0006; REG(W_RF_PINS) = 0x0087; break;                  /* recebendo */
  case WS_E5: REG(W_RF_STATUS) = 0x0003; REG(W_RF_PINS) = 0x0044; break;                  /* transmitindo (no preâmbulo; nos dados, 0046) */
  case WS_E6: REG(W_RF_STATUS) = 0x0005; REG(W_RF_PINS) = 0x0084; break;                  /* pai do MP esperando as respostas */
  default: REG(W_RF_STATUS) = 0x0001; REG(W_RF_PINS) = 0x0084; break;                    /* E3: recepção ociosa (RX.ON e o bit 2) */
  }
}

/* desliga na hora (T1): cancela o que estava ligando */
static void wifi_tr_off(NDS *n) {
  Wifi *w = &n->wifi;
  if (w->tstate >= WS_E4) { w->mac.off_pending = true; return; }   /* T8: termina o quadro em curso e então desliga */
  if (w->tstate >= WS_E2) { wifi_tr_state(w, WS_E1); wifi_sched(n, n->c7.time); }
}


/* ---- contador de microssegundos, comparador e eventos periódicos (ficha 3.b) ----
 * O contador (64 bits) soma 1 por µs enquanto o relógio do chip anda (POWCNT2.1 e W_POWER_US.0 = 0) e W_US_COUNTCNT.0 = 1. Não há evento por µs: o valor é calculado na leitura a partir de
 * (us_base, cyc_base), como o timer_read do motor; só a virada de "ms" (os 10 bits baixos passam de 3FF a 000, 1.024 µs) e a IRQ15 são agendadas, por EV_WIFI, e só enquanto algo depende delas. */
static bool wifi_counting(const NDS *n, uint16_t powcnt2) {
  const Wifi *w = &n->wifi;
  return (powcnt2 & 2) && !(REG(W_POWER_US) & 1) && (REG(W_US_COUNTCNT) & 1);
}

static uint64_t wifi_us_at(const NDS *n, int64_t t, uint16_t powcnt2) {
  const Wifi *w = &n->wifi;
  if (!wifi_counting(n, powcnt2) || t <= w->cyc_base) return w->us_base;
  return w->us_base + (uint64_t)(t - w->cyc_base) * 1000000u / (uint64_t)ARM9_HZ;
}

static int64_t wifi_cyc_of_us(const Wifi *w, uint64_t us) {   /* o ciclo do ARM9 em que o contador chega a us (arredondado para cima) */
  return w->cyc_base + (int64_t)(((us - w->us_base) * (uint64_t)ARM9_HZ + 999999u) / 1000000u);
}

/* fixa o valor do contador no instante de agora, antes de mudar qualquer condição que o faça andar ou parar (powcnt2_old: o POWCNT2 de antes, se ele mesmo está mudando) */
static void wifi_rebase(NDS *n, uint16_t powcnt2_old) {
  Wifi *w = &n->wifi;
  int64_t t = n->c7.time;
  w->us_base = wifi_us_at(n, t, powcnt2_old);
  w->cyc_base = t;
}

static void wifi_sched(NDS *n, int64_t agora) {
  Wifi *w = &n->wifi;
  int64_t next = w->tstate == WS_E2 ? w->t_ready : INT64_MAX;
  { int64_t mt = wifi_mac_next(w); if (mt < next) next = mt; }
  w->irq15_at = 0;
  if (wifi_counting(n, n->powcnt2)) {
    uint64_t u = wifi_us_at(n, agora, n->powcnt2);
    uint64_t nt = (u | 1023) + 1;                               /* a próxima virada de "ms" do chip */
    if (REG(W_BEACON_COUNT) || REG(W_POST_BEACON) || (REG(W_US_COMPARECNT) & 1)) { int64_t c = wifi_cyc_of_us(w, nt); if (c < next) next = c; }
    if ((REG(W_US_COMPARECNT) & 1) && REG(W_BEACON_COUNT) && REG(W_PRE_BEACON)) {   /* IRQ15: W_PRE_BEACON µs antes da IRQ14 do W_BEACON_COUNT */
      uint64_t t14 = nt + (uint64_t)(REG(W_BEACON_COUNT) - 1) * 1024, pre = REG(W_PRE_BEACON);
      uint64_t t15 = t14 > pre ? t14 - pre : 0;
      if (t15 > u) { w->irq15_at = t15; int64_t c = wifi_cyc_of_us(w, t15); if (c < next) next = c; }
    }
  }
  n->ev[EV_WIFI] = next;
}

/* a IRQ14 do beacon: sai por W_BEACON_COUNT, pelo comparador ou forçada, e só com W_US_COMPARECNT.0 (ficha 3.b, "Ações da IRQ14") */
static void wifi_irq14(NDS *n, int64_t t) {   /* t = o ciclo do ARM9 em que a IRQ14 sai (o beacon começa aí) */
  Wifi *w = &n->wifi;
  if (!(REG(W_US_COMPARECNT) & 1)) return;
  if (!REG(W_PRE_BEACON)) wifi_raise(n, 1 << 15);              /* com W_PRE_BEACON = 0 as duas saem juntas */
  wifi_raise(n, 1 << 14);
  REG(W_POST_BEACON) = 0xFFFF;
  REG(W_TXREQ_READ) &= 0xFFF2;                                 /* limpa os pedidos de LOC1, LOC2 e LOC3 */
  wifi_mac_beacon(n, t);                                       /* se W_TXBUF_BEACON.15, o beacon começa agora (ficha 3.g) */
  if (REG(W_LISTENCOUNT) == 0) REG(W_LISTENCOUNT) = REG(W_LISTENINT);
  if (REG(W_LISTENCOUNT)) REG(W_LISTENCOUNT)--;
}

static void wifi_ms_tick(NDS *n, uint64_t us) {                /* us = o valor do contador nesta virada (múltiplo de 1.024) */
  Wifi *w = &n->wifi;
  if (REG(W_POST_BEACON) && --REG(W_POST_BEACON) == 0) wifi_raise(n, 1 << 13);   /* IRQ13 (não depende de W_US_COMPARECNT) */
  bool fire = false;
  if (REG(W_BEACON_COUNT) && --REG(W_BEACON_COUNT) == 0) { REG(W_BEACON_COUNT) = REG(W_BEACONINT); fire = !w->block14; }   /* recarrega na hora: ..., 2, 1, BEACONINT, ... */
  if (REG(W_US_COMPARECNT) & 1) {
    uint64_t cmp = (uint64_t)(REG(W_US_COMPARE0) & 0xFC00) | (uint64_t)REG(W_US_COMPARE1) << 16 | (uint64_t)REG(W_US_COMPARE2) << 32 | (uint64_t)REG(W_US_COMPARE3) << 48;
    if ((us >> 10) == (cmp >> 10)) {   /* o comparador bateu: IRQ14, levanta o bloqueio e recomeça a contagem do período (a biblioteca do jogo nunca escreve W_BEACON_COUNT: só o intervalo e o comparador; dedução registrada no plano) */
      fire = true; w->block14 = false;
      REG(W_BEACON_COUNT) = REG(W_BEACONINT);
    }
  }
  if (fire) wifi_irq14(n, wifi_cyc_of_us(w, us));
}

void wifi_event(NDS *n, int64_t when) {
  Wifi *w = &n->wifi;
  if (w->tstate == WS_E2 && when >= w->t_ready) { wifi_tr_state(w, WS_E3); wifi_mac_kick(n, when); }   /* a transmissão pedida com o transceptor desligado começa quando ele liga */
  wifi_mac_event(n, when);
  if (n->link_waiting && w->mac.dec_on) { wifi_sched(n, when); return; }   /* a decisão de transmitir espera as outras janelas: nada mais anda antes dela (o evento volta em dec_at) */
  if (wifi_counting(n, n->powcnt2)) {
    uint64_t u = wifi_us_at(n, when, n->powcnt2);
    if (w->irq15_at && u >= w->irq15_at) { w->irq15_at = 0; wifi_raise(n, 1 << 15); }
    while ((u >> 10) > w->last_ms) { w->last_ms++; wifi_ms_tick(n, w->last_ms << 10); }
  }
  wifi_sched(n, when);
}

void wifi_resched(NDS *n, int64_t agora) { wifi_sched(n, agora); }

uint64_t wifi_us_get(const NDS *n, int64_t t) { return wifi_us_at(n, t, n->powcnt2); }

/* o beacon recebido com o BSSID do aparelho acerta o contador de µs (ficha 3.g): o valor passa a ser `us` no ciclo `at` */
void wifi_us_set(NDS *n, uint64_t us, int64_t at) {
  Wifi *w = &n->wifi;
  w->us_base = us;
  w->cyc_base = at;
  if (wifi_counting(n, n->powcnt2)) w->last_ms = us >> 10;
  wifi_sched(n, at);
}

void wifi_power_changed(NDS *n, uint16_t old_powcnt2) {          /* POWCNT2.1 mudou: o relógio do chip anda ou para */
  Wifi *w = &n->wifi;
  wifi_rebase(n, old_powcnt2);
  if (wifi_counting(n, n->powcnt2)) w->last_ms = w->us_base >> 10;
  wifi_sched(n, n->c7.time);
}

/* W_CMD_COUNT: µs restantes, em passos de 10 µs, só enquanto W_CMD_COUNTCNT.0 = 1 e o relógio do chip anda */
uint16_t wifi_cmd_count_at(const NDS *n, int64_t t) {
  const Wifi *w = &n->wifi;
  int64_t rem = w->cmd_us;
  if ((REG(W_CMD_COUNTCNT) & 1) && (n->powcnt2 & 2) && !(REG(W_POWER_US) & 1) && t > w->cmd_cyc) rem -= (t - w->cmd_cyc) * 1000000 / ARM9_HZ;
  return rem <= 0 ? 0 : (uint16_t)((rem + 9) / 10);
}
uint16_t wifi_cmd_count(const NDS *n) { return wifi_cmd_count_at(n, n->c7.time); }

/* registradores da banda base que só leem (valor fixo) */
static bool bb_fixed(unsigned i) {
  static const uint8_t ro[] = {0x00, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A,
                               0x27, 0x4D, 0x5D, 0x5E, 0x5F, 0x60, 0x61, 0x64, 0x66};
  if (i >= 0x69) return true;
  for (size_t k = 0; k < sizeof ro; k++) if (ro[k] == i) return true;
  return false;
}

/* O canal em que o chip está (ficha 3.h): o chip não tem registrador de canal, o canal é o que a WM programou no rádio. Lê do firmware os índices do rádio por canal e as 14 duplas (ou ternas); o canal
 * é aquele cuja dupla atual do rádio bate com a tabela; nenhum bate = canal 0 (desconhecido: a transmissão local anda, mas nada vai ao ar nem se ouve nada). Sem registradores de rádio por canal
 * no firmware (só tabelas zeradas de teste) vale o canal 1. */
uint8_t wifi_channel(const NDS *n) {
  const uint8_t *f = n->fw;
  unsigned ini = f[0x42], nrf = f[0x43];
  unsigned nbb = f[0xCE + ini];
  unsigned rf0 = 0xCE + ini + 1 + nbb * 15;                      /* depois dos grupos da banda-base: um índice e 14 dados por grupo */
  if (!nrf || nrf > 4 || rf0 + nrf * 15 > 0x138 + 0x2C) return 1;
  for (unsigned c = 0; c < 14; c++) {
    bool ok = true;
    for (unsigned k = 0; k < nrf && ok; k++) ok = (n->wifi.rf[f[rf0 + 15 * k] & 0x3F] & 0xFF) == f[rf0 + 15 * k + 1 + c];
    if (ok) return (uint8_t)(c + 1);
  }
  return 0;
}

void wifi_reset(NDS *n) {
  Wifi *w = &n->wifi;
  wl_on(); /* lê POKE_WIFI_LOG uma vez, antes de qualquer acesso (g_wifilog vale daqui em diante) */
  regs_init();
  WifiAirTx air_tx = w->mac.air_tx;                      /* a saída para o ar é do link, não do chip: sobrevive ao reset */
  void *air_ctx = w->mac.air_ctx;
  memset(w, 0, sizeof *w);
  w->mac.air_tx = air_tx; w->mac.air_ctx = air_ctx;
  w->random = (uint16_t)((1u + 0x155u * (n->profile > 1 ? (unsigned)n->profile - 1 : 0)) & 0x7FF);   /* a semente do gerador depende do perfil: duas janelas do mesmo jogo não sorteiam a mesma sequência (o Union Room usa o sorteio para não ficarem no mesmo papel ao mesmo tempo); o perfil 1 fica como estava */
  if (!w->random) w->random = 1;
  for (size_t k = 0; k < sizeof REGS / sizeof *REGS; k++) REG(REGS[k].off) = REGS[k].init;   /* valores ao ligar */
  REG(W_ID) = 0xC340;                      /* DS Lite */
  w->bb[0x00] = 0x6D;                      /* identificação da banda base */
  w->bb[0x5D] = 0x01;
  w->bb[0x64] = 0xFF;
  w->tstate = WS_E0;
  n->ev[EV_WIFI] = INT64_MAX;
  w->cyc_base = 0;
}

/* Liga bits de W_IF e, se W_IF AND W_IE passou de zero para diferente de zero, levanta a linha do ARM7 (bit 24 do IF; ficha 3.0): só a borda de subida conta, então um programa que
 * limpa o IF.24 com W_IF AND W_IE ainda diferente de zero não recebe outra interrupção até zerar. O bit 10 de W_IF não existe. */
void wifi_raise(NDS *n, uint16_t bits) {
  Wifi *w = &n->wifi;
  uint16_t antes = REG(W_IF) & REG(W_IE);
  WEV(n, "IRQ bits=%04X ie=%04X", bits, REG(W_IE));
  REG(W_IF) |= bits & 0xFBFF;
  if (!antes && (REG(W_IF) & REG(W_IE))) nds_raise_irq(n, 1, IRQ_WIFI);
}

uint16_t wifi_read(NDS *n, uint32_t a) {
  Wifi *w = &n->wifi;
  a &= 0x7FFE;
  if (g_wifilog || !wl_checked) { if (wl_on()) wl_access(n, a, 0, false); }
  if (a >= 0x4000 && a < 0x6000) return w->ram[(a & 0x1FFE) >> 1];
  if (a >= 0x2000 && a < 0x4000) return 0xFFFF;
  if (a >= 0x1000) return 0;
  uint16_t v;
  switch (a) {
  case W_RANDOM: w->random = (uint16_t)(((w->random & 1) ^ (((w->random & 0x3FF) << 1) | (w->random >> 10))) & 0x7FF); v = w->random; break;
  case W_BB_READ: v = (REG(W_BB_CNT) & 0xF000) == 0x6000 ? w->bb[REG(W_BB_CNT) & 0xFF] : 0; break;
  case W_BB_BUSY: case W_RF_BUSY: v = 0; break;
  case W_POWERSTATE: v = (REG(W_POWERSTATE) & 3) | (w->tstate <= WS_E2 ? 0x0200 : 0) | (w->tstate == WS_E2 ? 0x0100 : 0); break;   /* bit 9 = desligado, bit 8 = ligando (ficha 3.a) */
  case W_PREAMBLE: v = REG(W_PREAMBLE) & 0x0003; break;
  case 0x1D0: case 0x1D2: case 0x1D4: case 0x1D6: case 0x1D8: case 0x1DA: case 0x1DC: case 0x1DE: v = REG(a); REG(a) = 0; break;   /* W_CMD_STAT: respostas que faltaram por filho; zera ao ler */
  case W_US_COUNT0: case W_US_COUNT0 + 2: case W_US_COUNT0 + 4: case W_US_COUNT3: v = (uint16_t)(wifi_us_at(n, n->c7.time, n->powcnt2) >> (8 * (a - W_US_COUNT0))); break;   /* 16 bits do contador de 64 */
  case W_CMD_COUNT: v = wifi_cmd_count(n); break;
  case W_RXBUF_RD_DATA: {   /* porta de leitura do anel (ficha 3.e): lê em W_RXBUF_RD_ADDR, anda 2, volta de END a BEGIN e salta o GAP */
    unsigned addr = REG(W_RXBUF_RD_ADDR) & 0x1FFE, beg = REG(W_RXBUF_BEGIN) & 0x1FFE, end = REG(W_RXBUF_END) & 0x1FFE;
    v = w->ram[addr >> 1];
    addr += 2;
    if (addr == end) addr = beg;
    if (addr == (unsigned)(REG(W_RXBUF_GAP) & 0x1FFE)) {
      addr += 2u * (REG(W_RXBUF_GAPDISP) & 0x0FFF);
      if (end > beg && addr >= end) addr = beg + (addr - end) % (end - beg);                    /* nova volta se o salto passar de END */
      REG(W_RXBUF_GAPDISP) = 0;                                                                 /* no DS Lite o deslocamento vira 0 depois de usado */
    }
    REG(W_RXBUF_RD_ADDR) = (uint16_t)(addr & 0x1FFE);
    if (REG(W_RXBUF_COUNT) && --REG(W_RXBUF_COUNT) == 0) wifi_raise(n, 1 << 9);                 /* IRQ09 ao chegar a 0; depois fica em 0 */
    break;
  }   /* o bit 2 só se escreve (ficha 2.2) */
  case W_IF_SET: v = REG(W_IF); break;                    /* espelho de leitura de W_IF */
  default: v = reg_kind[a >> 1] == K_W ? 0 : REG(a);
  }
  return v;
}

void wifi_write(NDS *n, uint32_t a, uint16_t v) {
  Wifi *w = &n->wifi;
  a &= 0x7FFE;
  if (g_wifilog || !wl_checked) { if (wl_on()) wl_access(n, a, v, true); }
  if (a < 0x1000) WEV(n, "W pc=%08X %03X <- %04X", n->c7.pc, a, v);
  if (a >= 0x4000 && a < 0x6000) {
    if (v == 0x8D2D || v == 0x0D2D || v == 0x9DE3 || v == 0x1DE3) WEV(n, "RAMW pc=%08X lr=%08X ram+%04X <- %04X sl=%08X r7=%08X", n->c7.pc, n->c7.r[14], a & 0x1FFE, v, n->c7.r[10], n->c7.r[7]);
    w->ram[(a & 0x1FFE) >> 1] = v; return;
  }
  if (a >= 0x1000) return;
  switch (a) {
  case W_ID: return;
  case W_IF: REG(W_IF) &= (uint16_t)~v; return;            /* escrever 1 limpa; limpar nunca levanta a linha */
  case W_IE: {
    uint16_t antes = REG(W_IF) & REG(W_IE);
    REG(W_IE) = v;
    if (!antes && (REG(W_IF) & REG(W_IE))) nds_raise_irq(n, 1, IRQ_WIFI);
    return;
  }
  case W_IF_SET: wifi_raise(n, v & 0xFBFF); return;
  case W_TXREQ_SET: REG(W_TXREQ_READ) |= v & 0x000F; wifi_mac_kick(n, n->c7.time); wifi_sched(n, n->c7.time); return;     /* liga os bits 0 a 3 do pedido e pode iniciar a transmissão */
  case W_TXREQ_RESET: REG(W_TXREQ_READ) &= (uint16_t)~(v & 0x000F); wifi_mac_kick(n, n->c7.time); return;
  case W_TXBUF_LOC1: case W_TXBUF_LOC2: case W_TXBUF_LOC3: REG(a) = v; wifi_mac_kick(n, n->c7.time); wifi_sched(n, n->c7.time); return;
  case 0x090: if ((v & 0x8000) && !wifi_cmd_count(n)) v &= 0x7FFF; REG(a) = v; wifi_mac_kick(n, n->c7.time); wifi_sched(n, n->c7.time); return;   /* W_TXBUF_CMD: o bit 15 só vale com W_CMD_COUNT ≠ 0 */
  case 0x094: REG(a) = v; if (n->wlan.on && (v & 0x8000)) wifi_mac_reply1(n, n->c7.time); return;   /* W_TXBUF_REPLY1 */
  case W_TXBUF_RESET:                                                                                                      /* limpa o bit 15 das posições: LOC1 (b0), CMD (b1), LOC2 (b2), LOC3 (b3), REPLY2 (b6), REPLY1 (b7) */
    if (v & 0x01) REG(W_TXBUF_LOC1) &= 0x7FFF;
    if (v & 0x02) REG(0x090) &= 0x7FFF;
    if (v & 0x04) REG(W_TXBUF_LOC2) &= 0x7FFF;
    if (v & 0x08) REG(W_TXBUF_LOC3) &= 0x7FFF;
    if (v & 0x40) REG(0x098) &= 0x7FFF;
    if (v & 0x80) REG(0x094) &= 0x7FFF;
    wifi_mac_kick(n, n->c7.time);
    return;
  case W_TXBUF_WR_DATA: {   /* porta de escrita do buffer de transmissão (ficha 3.d): grava em W_TXBUF_WR_ADDR, anda 2 e salta o GAP */
    unsigned addr = REG(W_TXBUF_WR_ADDR) & 0x1FFE;
    w->ram[addr >> 1] = v;
    addr += 2;
    if (addr == (unsigned)(REG(W_TXBUF_GAP) & 0x1FFE)) { addr += 2u * (REG(W_TXBUF_GAPDISP) & 0x0FFF); REG(W_TXBUF_GAPDISP) = 0; }
    REG(W_TXBUF_WR_ADDR) = (uint16_t)(addr & 0x1FFE);
    if (REG(W_TXBUF_COUNT) && --REG(W_TXBUF_COUNT) == 0) wifi_raise(n, 1 << 8);                 /* IRQ08 ao chegar a 0 */
    return;
  }
  case W_RXCNT:
    REG(W_RXCNT) = v & 0xFF0E;
    if (v & 1) REG(W_RXBUF_WRCSR) = REG(W_RXBUF_WR_ADDR);                                       /* bit 0: esvaziar o anel (WRCSR recebe W_RXBUF_WR_ADDR) */
    return;
  case W_POWER_US: wifi_rebase(n, n->powcnt2); REG(W_POWER_US) = v & 0x0003; if (wifi_counting(n, n->powcnt2)) w->last_ms = w->us_base >> 10; wifi_sched(n, n->c7.time); return;
  case W_US_COUNTCNT: wifi_rebase(n, n->powcnt2); REG(W_US_COUNTCNT) = v & 1; if (wifi_counting(n, n->powcnt2)) w->last_ms = w->us_base >> 10; wifi_sched(n, n->c7.time); return;
  case W_US_COMPARECNT: REG(W_US_COMPARECNT) = v & 1; if (v & 2) wifi_irq14(n, n->c7.time); wifi_sched(n, n->c7.time); return;   /* o bit 1, só de escrita, força a IRQ14 agora */
  case W_US_COMPARE0: REG(W_US_COMPARE0) = v & 0xFC00; if (v & 1) w->block14 = true; wifi_sched(n, n->c7.time); return;   /* o bit 0, só de escrita, bloqueia a IRQ14 do beacon até o comparador bater */
  case W_US_COMPARE1: case W_US_COMPARE2: case W_US_COMPARE3: case W_BEACON_COUNT: case W_POST_BEACON: case W_PRE_BEACON:
    REG(a) = v; wifi_sched(n, n->c7.time); return;
  case W_BEACONINT: REG(W_BEACONINT) = v & 0x03FF; return;
  case W_CMD_COUNT: REG(W_CMD_COUNT) = v; w->cmd_us = 10 * (int64_t)v; w->cmd_cyc = n->c7.time; return;
  case W_US_COUNT0: case W_US_COUNT0 + 2: case W_US_COUNT0 + 4: case W_US_COUNT3: {                              /* escrever uma parte do contador troca essa parte na hora */
    wifi_rebase(n, n->powcnt2);
    unsigned sh = 8 * (a - W_US_COUNT0);
    w->us_base = (w->us_base & ~(0xFFFFull << sh)) | ((uint64_t)v << sh);
    if (wifi_counting(n, n->powcnt2)) w->last_ms = w->us_base >> 10;
    wifi_sched(n, n->c7.time);
    return;
  }
  case W_MODE_RST: {
    uint16_t antes = REG(W_MODE_RST);
    REG(W_MODE_RST) = v & 0x9FFF;          /* os bits 13 e 14 (reinícios de listas de registradores) ainda não têm efeito */
    if (!(antes & 1) && (v & 1)) { if (w->tstate == WS_E0) wifi_tr_state(w, WS_E1); }   /* T3: a borda de subida tira o chip do estado inicial */
    else if ((antes & 1) && !(v & 1)) wifi_tr_off(n);                                   /* T3: a de descida força o transceptor desligado (regra do melonDS; o GBATEK só cita a porta 27C) */
    return;
  }
  case W_POWERFORCE:
    REG(W_POWERFORCE) = v & 0x8001;
    if (v == 0x8001) wifi_tr_off(n);        /* T1: desliga na hora (o HeartGold faz isto a cada um dos 60 ciclos); 8000 (T2) fica guardado sem efeito: nenhum jogo conhecido o usa */
    return;
  case W_POWERSTATE:
    REG(W_POWERSTATE) = v & 3;              /* bits 0 e 1 guardados */
    if ((v & 2) && w->tstate == WS_E1 && !(REG(W_POWER_US) & 1) && (REG(W_MODE_RST) & 1)) { /* T4: pedido de ligar, que o GBATEK diz valer com W_POWER_US = 0 e W_MODE_RST = 1 (divergência V16 com o melonDS) */
      wifi_tr_state(w, WS_E2);
      REG(W_POWERSTATE) &= (uint16_t)~2;    /* o pedido foi consumido */
      w->t_ready = n->c7.time + (int64_t)WIFI_WAKE_US * ARM9_HZ / 1000000;
      wifi_sched(n, n->c7.time);
      wifi_raise(n, 1 << 11);               /* IRQ11: pedido de ligar o transceptor (sai no pedido, ficha 3.0) */
    }
    return;
  case W_BB_CNT:
    REG(W_BB_CNT) = v;
    if ((v & 0xF000) == 0x5000 && !bb_fixed(v & 0xFF)) w->bb[v & 0xFF] = (uint8_t)REG(W_BB_WRITE);
    return;
  case W_RF_DATA2:                         /* o último a ser escrito: os 8 bits baixos de DATA1 são o dado e os bits 8-12 o índice */
    REG(a) = v;
    w->rf[(REG(W_RF_DATA1) >> 8) & 0x3F] = ((uint32_t)v << 16) | REG(W_RF_DATA1);
    return;
  default:
    switch (reg_kind[a >> 1]) {
    case K_RW: REG(a) = v & reg_mask[a >> 1]; break;
    case K_R: case K_W: break;             /* só leitura: a escrita é ignorada; só escrita: não guarda nada (os efeitos entram nos passos seguintes) */
    default: REG(a) = v;                   /* K_SP sem tratamento próprio e registrador fora da tabela: guarda o valor inteiro, como o esboço anterior */
    }
  }
}
