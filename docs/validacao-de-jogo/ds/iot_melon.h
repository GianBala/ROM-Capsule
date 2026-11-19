// Registro de acessos de E/S para o oráculo do melonDS: o MESMO formato de systems/nds/src/iotrace.c (estratégias E1 e E2 de docs/validacao-de-jogo/README.md).
// Escrito por nós (não é código do melonDS); é incluído no NDS.cpp instrumentado que o melon_instrumentar.py gera numa pasta de trabalho, fora do clone.
// POKE_IOTRACE (separador '|'): audit|ARQ.tsv  ou  trace|ARQ.txt|F0|F1[|A-B,...]. O quadro é o contador de VBlanks do GPU3D instrumentado (g_dbg_fr), o mesmo
// que o nosso motor conta em iotrace_frame().
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

extern int g_dbg_fr;

namespace iot {

struct Rec {
    uint32_t addr = 0; uint8_t cpu = 0, wr = 0, size = 0, used = 0;
    uint64_t count = 0; uint32_t toggle = 0, first = 0; int nv = 0, saturated = 0;
    uint32_t v[64]; uint64_t c[64];
};

inline int mode = 0;  // 0 desligado, 1 audit, 2 trace
inline bool inited = false;
inline int f0 = 0, f1 = 1 << 30, nrange = 0;
inline uint32_t rlo[32], rhi[32];
inline char path[1100];
inline FILE *tf = nullptr;
inline std::vector<Rec> tab;
constexpr int HT = 1 << 16;

inline void audit_write() {
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "# cpu\twr\taddr\tsize\tcount\tndist\ttoggle\tvalores (valor:vezes, os 8 mais comuns)\n");
    for (auto &r : tab) {
        if (!r.used) continue;
        fprintf(f, "%d\t%c\t%08X\t%d\t%llu\t%d%s\t%08X\t", r.cpu, r.wr ? 'W' : 'R', r.addr, r.size, (unsigned long long)r.count, r.nv, r.saturated ? "+" : "", r.toggle);
        int printed = 0;
        for (int k = 0; k < 8; k++) {
            int best = -1;
            for (int j = 0; j < r.nv; j++) if (r.c[j] && (best < 0 || r.c[j] > r.c[best])) best = j;
            if (best < 0) break;
            fprintf(f, "%s%X:%llu", printed++ ? "," : "", r.v[best], (unsigned long long)r.c[best]);
            r.c[best] = 0;
        }
        fputc('\n', f);
    }
    fclose(f);
}

inline void close_all() {
    if (mode == 1) audit_write();
    if (tf) fclose(tf);
    tf = nullptr; mode = 0;
}

inline void init() {
    inited = true;
    const char *e = getenv("POKE_IOTRACE");
    if (!e || !*e) return;
    char buf[1200]; snprintf(buf, sizeof buf, "%s", e);
    char *p = strchr(buf, '|'); if (!p) return; *p++ = 0;
    if (!strcmp(buf, "audit")) { mode = 1; snprintf(path, sizeof path, "%s", p); tab.assign(HT, Rec()); }
    else if (!strcmp(buf, "trace")) {
        mode = 2; char *a = p; char *c = strchr(a, '|'); if (!c) { mode = 0; return; } *c++ = 0;
        snprintf(path, sizeof path, "%s", a); f0 = atoi(c);
        char *d = strchr(c, '|'); f1 = d ? atoi(d + 1) : 1 << 30;
        char *ranges = d ? strchr(d + 1, '|') : nullptr;
        if (ranges) for (char *tok = strtok(ranges + 1, ","); tok && nrange < 32; tok = strtok(nullptr, ",")) {
            unsigned lo, hi; if (sscanf(tok, "%x-%x", &lo, &hi) == 2) { rlo[nrange] = lo; rhi[nrange] = hi; nrange++; }
        }
        tf = fopen(path, "w"); if (!tf) { mode = 0; return; }
    } else return;
    atexit(close_all);
}

inline void io(int cpu, int wr, uint32_t addr, int size, uint32_t val, uint32_t pc) {
    if (!inited) init();
    if (!mode) return;
    if (mode == 2) {
        if (g_dbg_fr < f0 || g_dbg_fr > f1) return;
        if (nrange) { bool in = false; for (int i = 0; i < nrange; i++) if (addr >= rlo[i] && addr <= rhi[i]) { in = true; break; } if (!in) return; }
        fprintf(tf, "F%d %d %c %08X %d %08X %08X\n", g_dbg_fr, cpu, wr ? 'W' : 'R', addr, size, val, pc);
        return;
    }
    uint32_t h = (addr * 2654435761u ^ (uint32_t)(cpu * 7 + wr * 3 + size)) >> 16;
    for (;;) {
        Rec &r = tab[h & (HT - 1)];
        if (!r.used) { r.used = 1; r.addr = addr; r.cpu = (uint8_t)cpu; r.wr = (uint8_t)wr; r.size = (uint8_t)size; r.first = val; }
        if (r.addr == addr && r.cpu == cpu && r.wr == wr && r.size == size) {
            r.count++; r.toggle |= val ^ r.first;
            for (int i = 0; i < r.nv; i++) if (r.v[i] == val) { r.c[i]++; return; }
            if (r.nv < 64) { r.v[r.nv] = val; r.c[r.nv++] = 1; } else r.saturated = 1;
            return;
        }
        h++;
    }
}

template <typename T> inline T rd(int cpu, uint32_t addr, int size, uint32_t pc, T v) { io(cpu, 0, addr, size, (uint32_t)v, pc); return v; }

}  // namespace iot
