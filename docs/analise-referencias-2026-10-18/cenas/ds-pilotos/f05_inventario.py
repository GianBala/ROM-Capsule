"""Inventário do Wi-Fi dos jogos do DS (F0.5 do plano da conexão): resume o registro `POKE_WIFI_LOG=1` (o que cada jogo faz com o chip) de sessões dos pilotos.
Uso: WLOG=1 em qualquer piloto (run_g4trade.py, run_g5trade_all.py, ir_par.py...), que deixa em <pasta da sessão>/a.err e b.err o resumo impresso no `quit`; depois:
     python f05_inventario.py JOGO=PASTA_DA_SESSAO[:a|b] ...      (ex.: Black=build/tmp/ds-pilotos/live/t5_Black_White_f05:a)
Imprime uma linha de tabela em Markdown por jogo e, no fim, os registradores tocados que NÃO estão na tabela da ficha (ds-wifi/ficha-chip-wifi.md): se a lista vem vazia, a ficha cobre tudo o que os jogos fazem."""
import os, re, sys

D = os.path.dirname(os.path.abspath(__file__))
FICHA = os.path.join(D, "..", "..", "ds-wifi", "ficha-chip-wifi.md")


def ficha_regs():
    ok = set()
    for l in open(FICHA, encoding="utf-8"):
        m = re.match(r"^\| ([0-9A-F]{3})(?:–([0-9A-F]{3}))? \|", l)
        if m:
            a = int(m.group(1), 16); b = int(m.group(2), 16) if m.group(2) else a
            ok.update(range(a, b + 1, 2))
    return ok


def le(arq):
    regs = {}; swi = {"ARM9": {}, "ARM7": {}}; vc = None
    for l in open(arq, encoding="utf-8", errors="replace"):
        m = re.match(r"^reg ([0-9A-F]{4}): r=(\d+) w=(\d+)((?: [0-9A-F]{4})*)", l)
        if m: regs[int(m.group(1), 16)] = (int(m.group(2)), int(m.group(3)), m.group(4).split()); continue
        m = re.match(r"^== escritas em VCOUNT \(0x04000006\): ARM9=(\d+) ARM7=(\d+)", l)
        if m: vc = (int(m.group(1)), int(m.group(2))); continue
        m = re.match(r"^== SWIs (ARM9|ARM7):(.*)", l)
        if m:
            for s, n in re.findall(r"([0-9A-F]{2}) x(\d+)", m.group(2)): swi[m.group(1)][s] = int(n)
    return regs, swi, vc


def main():
    ok = ficha_regs(); linhas = []; fora = {}
    for arg in sys.argv[1:]:
        jogo, _, resto = arg.partition("="); pasta, lado = (resto[:-2], resto[-1]) if resto[-2:] in (":a", ":b") else (resto, "a")
        regs, swi, vc = le(os.path.join(pasta, lado + ".err"))
        w = lambda r: regs.get(r, (0, 0, []))[1]
        for r in regs:
            if r not in ok and (regs[r][0] or regs[r][1]): fora.setdefault(f"{r:03X}", set()).add(jogo)
        wep = " ".join(regs.get(0x006, (0, 0, []))[2][:4]) or "-"
        ie = " ".join(regs.get(0x012, (0, 0, []))[2][:4]) or "-"
        s7 = " ".join(f"{k}" for k in sorted(swi["ARM7"])) or "-"; s9 = " ".join(f"{k}" for k in sorted(swi["ARM9"])) or "-"
        linhas.append(f"| {jogo} | {len(regs)} | {w(0x0AE)} | {w(0x080)} | {w(0x030)} | {wep} | {ie} | {s9} | {s7} | {vc[0] if vc else '?'}/{vc[1] if vc else '?'} |")
    print("| Jogo | registradores tocados | escritas em W_TXREQ_SET (0AE) | em W_TXBUF_BEACON (080) | em W_RXCNT (030) | valores de W_MODE_WEP (006) | de W_IE (012) | SWIs do ARM9 | SWIs do ARM7 | VCOUNT ARM9/ARM7 |")
    print("| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |")
    print("\n".join(linhas))
    print("\nRegistradores tocados fora da tabela da ficha:", ", ".join(f"{k} ({'/'.join(sorted(v))})" for k, v in sorted(fora.items())) if fora else "nenhum")


main()
