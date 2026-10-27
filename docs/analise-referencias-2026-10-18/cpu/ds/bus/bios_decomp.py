#!/usr/bin/env python3
"""bios_decomp.py CPU9: custo das chamadas de descompressão do BIOS (LZ77 0x11/0x12, RL 0x14/0x15, Huffman 0x13, BitUnPack 0x10, filtros de diferença 0x16 a 0x18) no melonDS, em função do conteúdo
do fluxo (literais, cópias de comprimentos diferentes, sequências repetidas) e da região de origem e destino. Usa T_DATA para carregar o fluxo e a soma do tempo de cada instrução do BIOS."""
import os, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import tprog
TCPU, IDLE, TW = tprog.TCPU, tprog.IDLE, tprog.TW
NOPW = 0xE1A00000

def lz77(items, size):
    """items: lista de ('L', byte) ou ('C', comprimento, deslocamento)"""
    out = bytearray(struct.pack("<I", 0x10 | size << 8))
    for i in range(0, len(items), 8):
        grp = items[i:i + 8]
        flag = 0
        for k, it in enumerate(grp):
            if it[0] == "C": flag |= 0x80 >> k
        out.append(flag)
        for it in grp:
            if it[0] == "L": out.append(it[1])
            else:
                l, d = it[1], it[2]
                out += bytes((((l - 3) << 4) | ((d - 1) >> 8), (d - 1) & 0xFF))
    while len(out) % 4: out.append(0)
    return bytes(out)

def rl(items, size):
    """items: ('R', n, byte) = repete n (3..130); ('L', bytes) = n literais (1..128)"""
    out = bytearray(struct.pack("<I", 0x30 | size << 8))
    for it in items:
        if it[0] == "R": out += bytes((0x80 | (it[1] - 3), it[2]))
        else: out += bytes((len(it[1]) - 1,)) + bytes(it[1])
    while len(out) % 4: out.append(0)
    return bytes(out)

def cost(sw, regs, data, cpu9=1, code=None, base=None, daddr=0x02200000, steps=400000):
    code = code or (0x00001000 if cpu9 else 0x03800100)
    base = base or (0x03000800 if cpu9 else 0x03800800)
    words = [NOPW, 0xEF000000 | (sw << 16), NOPW, NOPW] + [NOPW] * 20
    hdr = struct.pack("<16I", *((regs + [0] * 15)[:15] + [0x1F]))
    os.makedirs(TW, exist_ok=True)
    open(TW + "/prog.bin", "wb").write(hdr + b"".join(struct.pack("<I", w) for w in words[:64]))
    open(TW + "/data.bin", "wb").write(data)
    e = dict(os.environ, T_CODE="%x" % code, T_BASE="%x" % base, T_PROGFILE=TW + "/prog.bin", T_DATA=TW + f"/data.bin@{daddr:x}")
    subprocess.run([f"{TCPU}/tcpu_mel", IDLE, str(cpu9), "0", "1", "1", TW, str(steps)], env=e, check=True)
    d = open(TW + "/m.bin", "rb").read()
    tot = 0; n = 0
    for i in range(1, steps):
        pc, dt = struct.unpack_from("<II", d, i * 8)
        if i >= 2 and code + 8 <= pc <= code + 0x20: return tot, n
        tot += dt; n += 1
    return None, steps

if __name__ == "__main__":
    cpu9 = int(sys.argv[1]) if len(sys.argv) > 1 else 1
    SRC, DST = 0x02200000, 0x02300000
    rows = []
    for name, mk in (("literais", lambda n: lz77([("L", i & 255) for i in range(n)], n)),
                     ("cópias de 3", lambda n: lz77([("L", 7)] + [("C", 3, 1)] * ((n - 1) // 3), 1 + 3 * ((n - 1) // 3))),
                     ("cópias de 18", lambda n: lz77([("L", 7)] + [("C", 18, 1)] * ((n - 1) // 18), 1 + 18 * ((n - 1) // 18))),
                     ("cópias de 10, deslocamento 100", lambda n: lz77([("L", i) for i in range(100)] + [("C", 10, 100)] * ((n - 100) // 10), 100 + 10 * ((n - 100) // 10)))):
        for n in (64, 256, 1024):
            data = mk(n)
            size = struct.unpack_from("<I", data)[0] >> 8
            for sw, vn in ((0x11, "Wram"), (0x12, "Vram")):
                c = cost(sw, [SRC, DST], data, cpu9)
                print(f"LZ77{vn} {name:30} n={size:5} bytes de saída, {len(data):5} de entrada: {c[0]} ciclos em {c[1]} instruções")
