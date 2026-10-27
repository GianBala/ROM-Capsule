#!/usr/bin/env python3
"""bios_cmp.py: o custo de cada chamada do BIOS (SWI) no melonDS contra o do nosso motor com POKE_DS_TIMING (T_TIMING=1), com o código e os dados em regiões diferentes (a diferença que cada região faz é a parte
do modelo que não vem das constantes medidas). Imprime uma linha por chamada: soma dos passos do melonDS, o passo único do nosso (a chamada é feita em C) e o erro relativo. Uso: bios_cmp.py [1 = ARM9 | 0 = ARM7] [regiao_do_codigo regiao_dos_dados]
com TCPU, IDLE e TW como nos outros (ver ../tprog.py); as regiões são tcm (código na ITCM/WRAM do ARM7 e dados na DTCM/WRAM do ARM7), main e wram (a WRAM compartilhada, depois da DTCM, só no ARM9)."""
import os, random, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tprog
import bios_decomp as bd
import bios_fit as bf
TCPU, IDLE, TW = tprog.TCPU, tprog.IDLE, tprog.TW
NOPW = 0xE1A00000
random.seed(11)

def run_both(sw, regs, data, cpu9, code, base, daddr, thumb_caller=False, steps=400000):
    words = [NOPW, 0xEF000000 | (sw << 16), NOPW, NOPW] + [NOPW] * 20
    os.makedirs(TW, exist_ok=True)
    open(TW + "/prog.bin", "wb").write(struct.pack("<16I", *((regs + [0] * 15)[:15] + [0x1F])) + b"".join(struct.pack("<I", w) for w in words[:64]))
    open(TW + "/data.bin", "wb").write(data)
    res = []
    for side in ("mel", "ours"):
        e = dict(os.environ, T_CODE="%x" % code, T_BASE="%x" % base, T_PROGFILE=TW + "/prog.bin", T_DATA=TW + f"/data.bin@{daddr:x}")
        if side == "ours": e["T_TIMING"] = "1"
        e["T_WRAM"] = "0"   # os 32 KB da WRAM compartilhada com o ARM9 (para o código e os dados da região wram)
        subprocess.run([f"{TCPU}/tcpu_{side}", IDLE, str(cpu9), "0", "1", "1", TW, str(steps if side == "mel" else 4)], env=e, check=True)
        d = open(TW + "/" + ("m.bin" if side == "mel" else "o.bin"), "rb").read()
        tot = 0
        for i in range(1, steps if side == "mel" else 4):
            pc, dt = struct.unpack_from("<II", d, i * 8)
            if i >= 2 and code + 8 <= pc <= code + 0x20: break
            tot += dt
        else:
            tot = None
        res.append(tot)
    return res

def tests(cpu9, S, D):
    t = []
    for n in (1, 100): t.append((f"WaitByLoop {n}", 3, [n], b""))
    for n in (1, 8, 64):
        for kind, fl in (("cp32", 1 << 26), ("cp16", 0), ("fill32", (1 << 26) | (1 << 24)), ("fill16", 1 << 24)):
            t.append((f"CpuSet {kind} n{n}", 0x0B, [S, D, n | fl], bytes(0x400)))
    for n in (8, 64):
        t.append((f"CpuFastSet cp n{n}", 0x0C, [S, D, n], bytes(0x400))); t.append((f"CpuFastSet fill n{n}", 0x0C, [S, D, n | (1 << 24)], bytes(0x400)))
    for n in (2, 64): t.append((f"CRC16 {n}", 0x0E, [0xFFFF, S, n], bytes(0x400)))
    t.append(("Sqrt 144", 0x0D, [144], b""))
    if cpu9:
        for num, den in ((100, 7), (0x7FFFFFFF, 3), (0xFFFFFF9C, 7), (1000, 100)): t.append((f"Div {num:#x}/{den:#x}", 9, [num, den], b""))
    else:
        for v, nm, sw in ((100, "Pitch", 0x1B), (300, "Volume", 0x1C), (16, "Sine", 0x1A)): t.append((f"{nm} {v}", sw, [v], b""))
    for nm, items, size in (("literais", [("L", i & 255) for i in range(64)], 64),
                            ("cópias", [("L", 7)] + [("C", 18, 1)] * 5, 91),
                            ("mista", [("L", random.randrange(256)) for _ in range(20)] + [("C", 5, 3), ("C", 9, 4), ("C", 12, 8)] * 3, 20 + 26 * 3)):
        for sw, vn in ((0x11, "Wram"), (0x12, "Vram")):
            t.append((f"LZ77{vn} {nm}", sw, [S, D], bd.lz77(items, size)))
    for sw in (0x14, 0x15):
        its = [("R", 10, 1), ("L", list(range(7))), ("R", 40, 2), ("L", list(range(30)))]
        t.append((f"RLE {sw:#x}", sw, [S, D], bd.rl(its, 10 + 7 + 40 + 30)))
    info = struct.pack("<HBBI", 32, 4, 8, 0)
    t.append(("BitUnPack 4>8", 0x10, [S, D, S + 0x400], bytes(random.randrange(256) for _ in range(32)) + bytes(0x400 - 32) + info))
    if cpu9:
        hdr = lambda n: struct.pack("<I", n << 8) + bytes(range(256)) * 4
        t.append(("Diff8", 0x16, [S, D], hdr(64))); t.append(("Diff16", 0x18, [S, D], hdr(64)))
    return t

REGS = {"tcm": None, "main": (0x02200000, 0x02300000), "wram": (0x03000000, 0x03001000)}
if __name__ == "__main__":
    cpu9 = int(sys.argv[1]) if len(sys.argv) > 1 else 1
    cr = sys.argv[2] if len(sys.argv) > 2 else "tcm"; dr = sys.argv[3] if len(sys.argv) > 3 else "tcm"
    code = {"tcm": 0x1000 if cpu9 else 0x03800100, "main": 0x02001000, "wram": 0x03004100 if cpu9 else 0x03800100}[cr]
    base = 0x03000800 if cpu9 else 0x03800800
    S, D = ((0x03000800, 0x03001800) if cpu9 else (0x03800800, 0x03801800)) if dr == "tcm" else (0x02200000, 0x02300000) if dr == "main" else (0x03005000, 0x03006000)
    worst = 0
    for name, sw, regs, data in tests(cpu9, S, D):
        m, o = run_both(sw, regs, data, cpu9, code, base, S)
        if m is None or o is None: print(f"{name:26} mel {m} nosso {o}"); continue
        err = (o - m) / m * 100
        worst = max(worst, abs(err))
        print(f"{name:26} mel {m:7} nosso {o:7}  {err:+6.2f}%")
    print(f"pior erro {worst:.2f}%")
