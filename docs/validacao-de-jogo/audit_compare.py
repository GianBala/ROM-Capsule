#!/usr/bin/env python3
"""audit_compare.py NOSSO.tsv REFERENCIA.tsv [--min N] [--ignora A-B,...] [--sistema ds|gba|gb]

Estratégia E1 (docs/validacao-de-jogo/README.md): compara a auditoria de registradores do nosso motor com a da referência, rodando a MESMA cena.
Cada .tsv vem de systems/nds/src/iotrace.c (ou do gancho equivalente do oráculo) e tem uma linha por (cpu, leitura/escrita, endereço, largura) com a contagem de acessos,
quantos valores distintos apareceram (ndist, com + se passou de 64), a máscara dos bits que mudaram (toggle) e os 8 valores mais comuns.

O que o relatório separa (só leituras; as escritas são o que o jogo manda, e vêm do código do jogo):
  1. LIDO SÓ NA REFERÊNCIA / SÓ POR NÓS   o jogo tomou um caminho diferente ou um dos lados não implementa o registrador;
  2. CONSTANTE NO NOSSO   a referência devolve 2 valores ou mais e o nosso motor um só: **hardware não modelado** (foi o caso do GXSTAT antes do G6);
  3. BITS QUE SÓ A REFERÊNCIA FAZ VARIAR   o registrador varia nos dois, mas há bits que mexem só na referência (ou só em nós);
  4. VALORES FORA DO CONJUNTO   o valor mais comum de um lado nunca aparece no outro.
Os registradores que variam com o tempo por natureza (temporizadores, VCOUNT, RTC...) saem marcados [tempo] e vão para o fim: eles diferem porque o relógio dos dois
lados anda diferente, não por falta de modelo."""
import re, sys
from collections import defaultdict

TEMPO = {
    "ds": [(0x04000004, 0x04000007), (0x04000100, 0x0400010F), (0x04000130, 0x04000137), (0x04000180, 0x04000187), (0x040001A0, 0x040001A7), (0x040001C0, 0x040001C3),
           (0x04000208, 0x0400021F), (0x04100000, 0x04100013), (0x04000280, 0x040002BF), (0x04000300, 0x04000307), (0x04000500, 0x0400051F), (0x04FFFA20, 0x04FFFA27)],
    "gba": [(0x04000004, 0x04000007), (0x04000100, 0x0400010F), (0x04000130, 0x04000133), (0x04000128, 0x0400012B)],
    "gb": [(0xFF04, 0xFF07), (0xFF40, 0xFF45), (0xFF00, 0xFF02)],
}


def carrega(path, ignora):
    d = {}
    for l in open(path, encoding="utf-8", errors="replace"):
        if l.startswith("#") or not l.strip():
            continue
        t = l.rstrip("\n").split("\t")
        if len(t) < 8: continue
        cpu, wr, addr, size, count, nd, tog, vals = int(t[0]), t[1], int(t[2], 16), int(t[3]), int(t[4]), t[5], int(t[6], 16), t[7]
        if wr != "R": continue
        if any(lo <= addr <= hi for lo, hi in ignora): continue
        sat = nd.endswith("+")
        nd = int(nd.rstrip("+"))
        w = addr & ~3
        lane = (addr & 3) * 8
        r = d.setdefault((cpu, w), {"count": 0, "nd": 0, "sat": False, "tog": 0, "vals": defaultdict(int), "sizes": set(), "rd": 0})
        r["count"] += count
        r["nd"] = max(r["nd"], nd)
        r["sat"] |= sat
        r["tog"] |= (tog << lane) & 0xFFFFFFFF
        r["sizes"].add(size)
        r["rd"] |= (((1 << (8 * min(size, 4))) - 1) << lane) & 0xFFFFFFFF  # os bytes que este lado realmente leu
        for v in vals.split(","):
            if ":" in v:
                a, b = v.split(":")
                r["vals"][(int(a, 16) << lane) & 0xFFFFFFFF] += int(b)
    return d


def faixa(s):
    out = []
    for p in s.split(","):
        if "-" in p:
            a, b = p.split("-")
            out.append((int(a, 16), int(b, 16)))
    return out


def eh_tempo(sis, addr):
    return any(lo <= addr <= hi for lo, hi in TEMPO[sis])


def main():
    a = sys.argv[1:]
    if len(a) < 2: sys.exit(__doc__)
    nosso, ref = a[0], a[1]
    minimo, ignora, sis = 20, [], "ds"
    i = 2
    while i < len(a):
        if a[i] == "--min": minimo = int(a[i + 1]); i += 2
        elif a[i] == "--ignora": ignora = faixa(a[i + 1]); i += 2
        elif a[i] == "--sistema": sis = a[i + 1]; i += 2
        else: sys.exit("argumento? " + a[i])
    if sis == "ds": ignora = ignora + [(0x04800000, 0x04FFFFFF)]  # RAM e registradores do Wi-Fi: o melonDS os trata fora do barramento de E/S que registramos
    O, R = carrega(nosso, ignora), carrega(ref, ignora)
    so_ref, so_nos, const, bits, fora = [], [], [], [], []
    for k in sorted(set(O) | set(R)):
        cpu, w = k
        o, r = O.get(k), R.get(k)
        tag = " [tempo]" if eh_tempo(sis, w) else ""
        if r and not o and r["count"] >= minimo: so_ref.append((tag, cpu, w, r)); continue
        if o and not r and o["count"] >= minimo: so_nos.append((tag, cpu, w, o)); continue
        if not (o and r) or min(o["count"], r["count"]) < minimo: continue
        # Granularidade: o mGBA converte a leitura de BYTE do E/S em leitura de meia-palavra alinhada (o log dele traz os 16 bits), e o nosso registra o byte lido. Compara-se só o que os DOIS leram.
        m = o["rd"] & r["rd"]
        if not m: continue
        if m != 0xFFFFFFFF:
            for z in (o, r):
                z["tog"] &= m
                nv = defaultdict(int)
                for vv, cc in z["vals"].items(): nv[vv & m] += cc
                z["vals"] = nv
                z["nd"] = len(nv) if not z["sat"] else z["nd"]
        if r["nd"] >= 2 and o["nd"] == 1: const.append((tag, cpu, w, o, r)); continue
        so_r = r["tog"] & ~o["tog"] & 0xFFFFFFFF
        so_n = o["tog"] & ~r["tog"] & 0xFFFFFFFF
        if so_r or so_n: bits.append((tag, cpu, w, o, r, so_r, so_n))
        if r["vals"] and o["vals"]:
            vr = max(r["vals"], key=r["vals"].get)
            if vr not in o["vals"] and not o["sat"]: fora.append((tag, cpu, w, o, r, vr))

    def ordena(lst, pos=1):
        return sorted(lst, key=lambda x: (x[0] != "", -x[3 if len(x) == 4 else 4]["count"]))

    def pv(r):
        v = sorted(r["vals"].items(), key=lambda kv: -kv[1])[:4]
        return ",".join("%X" % x for x, _ in v) + ("+" if r["sat"] else "")

    print("# Auditoria de registradores: %s (nosso) × %s (referência), sistema %s, acessos mínimos %d" % (nosso, ref, sis, minimo))
    print("\n## 1. Constante no nosso, variável na referência (hardware não modelado)  [%d]" % len(const))
    for tag, cpu, w, o, r in ordena(const):
        print("  cpu%d %08X%s  nosso: %s (%d acessos)   referência: %d valores, ex.: %s (%d acessos)" % (cpu, w, tag, pv(o), o["count"], r["nd"], pv(r), r["count"]))
    print("\n## 2. Bits que só um dos lados faz variar  [%d]" % len(bits))
    for tag, cpu, w, o, r, sr, sn in ordena(bits):
        print("  cpu%d %08X%s  só a referência: %08X   só nós: %08X   (nosso %s | ref %s)" % (cpu, w, tag, sr, sn, pv(o), pv(r)))
    print("\n## 3. Valor mais comum da referência que nunca aparece no nosso  [%d]" % len(fora))
    for tag, cpu, w, o, r, vr in ordena(fora):
        print("  cpu%d %08X%s  referência: %X (%d de %d)   nosso: %s" % (cpu, w, tag, vr, r["vals"][vr], r["count"], pv(o)))
    print("\n## 4. Lido só na referência  [%d]" % len(so_ref))
    for tag, cpu, w, r in sorted(so_ref, key=lambda x: (x[0] != "", -x[3]["count"])):
        print("  cpu%d %08X%s  %d acessos, ex.: %s" % (cpu, w, tag, r["count"], pv(r)))
    print("\n## 5. Lido só por nós  [%d]" % len(so_nos))
    for tag, cpu, w, o in sorted(so_nos, key=lambda x: (x[0] != "", -x[3]["count"])):
        print("  cpu%d %08X%s  %d acessos, ex.: %s" % (cpu, w, tag, o["count"], pv(o)))


main()
