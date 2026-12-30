#pragma once
/* Os testes da conexão pela rede: com POKE_AIR_LAN=1, cada console do teste é um "computador" (air_lan.inc), todos em 127.0.0.1, e os mesmos cenários rodam por TCP em vez da memória comum. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

#include "compat.h"
#include "depot.h"
#include "uds.h"

static bool g_net;
static N3DS *g_all[16];

static void net_start(void) {
#ifndef ENSAIO_REDE /* net_lan_test e server_lan_test já nascem pela rede */
  const char *e = getenv("POKE_AIR_LAN");
  if (!e || !*e) return;
#endif
  char port[16];
  snprintf(port, sizeof port, "%d", 20000 + (int)(((unsigned)time(NULL) ^ (unsigned)getpid() * 40503u) * 2654435761u >> 8) % 3000 * 8);
#ifdef _WIN32
  _putenv_s("POKE_AIR_PORTS", port); _putenv_s("POKE_AIR_COAST", "0");
#else
  setenv("POKE_AIR_PORTS", port, 1); setenv("POKE_AIR_COAST", "0", 1);
#endif
  g_net = true;
  air_use_lan(true, NULL);
}
static void net_nap(unsigned us) { struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); do clock_gettime(CLOCK_MONOTONIC, &b); while ((b.tv_sec - a.tv_sec) * 1000000ll + (b.tv_nsec - a.tv_nsec) / 1000 < us); }
/* espera todos os consoles ligados terem um lugar e se verem */
static void net_settle(void) {
  struct timespec a, b;
  if (!g_net) return;
  clock_gettime(CLOCK_MONOTONIC, &a);
  for (;;) {
    int k = 0;
    bool ok = true;
    for (int i = 0; i < 16; i++) if (g_all[i] && n3ds_air(g_all[i])) { k++; air_poll(n3ds_air(g_all[i]), g_all[i]->now); }
    for (int i = 0; i < 16; i++) if (g_all[i] && n3ds_air(g_all[i])) ok &= air_seat(n3ds_air(g_all[i])) >= 0 && air_count(n3ds_air(g_all[i])) == k - 1;
    clock_gettime(CLOCK_MONOTONIC, &b);
    if (ok) return;
    if (b.tv_sec - a.tv_sec > 8) { printf("os consoles nao se acharam (%d)\n", k); exit(3); }
  }
}
static inline void net_sync(void) { /* o que cada um disse chega a todos, sem o tempo dos consoles andar */
  for (int r = 0; g_net && r < 3; r++) { net_nap(3200); for (int i = 0; i < 16; i++) if (g_all[i] && n3ds_air(g_all[i])) air_poll(n3ds_air(g_all[i]), g_all[i]->now); }
}
static inline bool net_own(N3DS *n) { /* a área comum vem para este; sem isto a resposta do servidor chega alguns passos depois */
  struct timespec a, b;
  clock_gettime(CLOCK_MONOTONIC, &a); b = a;
  for (; g_net && n3ds_air(n) && b.tv_sec - a.tv_sec < 4; clock_gettime(CLOCK_MONOTONIC, &b)) {
    if (air_area(n3ds_air(n))) return true;
    for (int i = 0; i < 16; i++) if (g_all[i] && n3ds_air(g_all[i])) air_poll(n3ds_air(g_all[i]), g_all[i]->now);
  }
  if (g_net && n3ds_air(n)) for (int i = 0; i < 16; i++) if (g_all[i] && n3ds_air(g_all[i])) air_debug(n3ds_air(g_all[i]));
  return !g_net || !n3ds_air(n);
}
static inline void net_even(void) { /* os armários de todos ficam iguais, e nenhuma troca à espera */
  struct timespec a, b;
  clock_gettime(CLOCK_MONOTONIC, &a);
  for (int calm = 0; g_net && calm < 3;) {
    bool even = true;
    net_nap(100);
    for (int i = 0; i < 16; i++) if (g_all[i] && n3ds_air(g_all[i])) { g_all[i]->frames++; uds_tick(g_all[i]); even &= depot_even(g_all[i]) && !depot_waiting(g_all[i]); }
    calm = even ? calm + 1 : 0;
    clock_gettime(CLOCK_MONOTONIC, &b);
    if (b.tv_sec - a.tv_sec > 5) { printf("os armarios nao se igualam\n"); for (int i = 0; i < 16; i++) if (g_all[i] && n3ds_air(g_all[i])) depot_debug(g_all[i]); exit(5); }
  }
}
static void net_add(N3DS *n) { for (int i = 0; i < 16; i++) if (!g_all[i]) { g_all[i] = n; break; } net_settle(); }
static void net_del(N3DS *n) { for (int i = 0; i < 16; i++) if (g_all[i] == n) g_all[i] = NULL; }
static void net_tick(N3DS *n) { if (g_net) net_nap(120); uds_tick(n); }
