#!/usr/bin/env python3
"""bios_fit.py: ajusta, para o ARM9 (DTCM) e o ARM7 (WRAM do ARM7), o custo das chamadas de descompressão do BIOS do melonDS como soma de parcelas por tipo de operação (regressão linear sobre fluxos
de composição variada); a diferença das regiões de memória (a mesma que uma LDR/STR teria) é somada à parte pelo nosso motor. Imprime as parcelas; usa bios_decomp.py (T_DATA e o diferencial por instrução)."""
import os, random, struct, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bios_decomp import lz77, rl, cost

random.seed(7)

def lstsq(rows, ys):
    A = np.array(rows, float); y = np.array(ys, float)
    sol = np.linalg.lstsq(A, y, rcond=None)[0]
    return sol, float(np.max(np.abs(A @ sol - y)))

def lz_rows(cpu9, sw, S, D):
    rows, ys = [], []
    cfgs = [(20, []), (8, [(3, 1)] * 5), (8, [(18, 2)] * 5), (16, [(5, 3), (9, 4), (12, 8)] * 3), (40, [(4, 10)] * 6 + [(17, 12)] * 2), (64, [(7, 20)] * 10), (3, [(3, 1)] * 20)]
    for L, cps in cfgs:
        items = [("L", random.randrange(256)) for _ in range(L)] + [("C", l, d) for l, d in cps]
        size = L + sum(l for l, _ in cps)
        c = cost(sw, [S, D], lz77(items, size), cpu9, daddr=S)[0]
        F = (len(items) + 7) // 8
        rows.append([1, L, len(cps), sum(l for l, _ in cps), F]); ys.append(c)
    return rows, ys

def rl_rows(cpu9, sw, S, D):
    rows, ys = [], []
    cfgs = [([("R", 3, 5)] * 4, 0), ([("R", 130, 5)] * 3, 0), ([("L", list(range(20)))], 0), ([("L", list(range(1)))] * 6, 0), ([("L", list(range(100)))], 0), ([("R", 10, 1), ("L", list(range(7))), ("R", 40, 2), ("L", list(range(30)))], 0)]
    for items, _ in cfgs:
        size = sum((it[1] if it[0] == "R" else len(it[1])) for it in items)
        c = cost(sw, [S, D], rl(items, size), cpu9, daddr=S)[0]
        R = sum(1 for it in items if it[0] == "R"); Rb = sum(it[1] for it in items if it[0] == "R")
        Lr = sum(1 for it in items if it[0] == "L"); Lb = sum(len(it[1]) for it in items if it[0] == "L")
        rows.append([1, R, Rb, Lr, Lb]); ys.append(c)
    return rows, ys

if __name__ == "__main__":
    for cpu9, (S, D, name) in ((1, (0x03000800, 0x03001800, "ARM9, DTCM>DTCM")), (0, (0x03800800, 0x03801800, "ARM7, WRAM>WRAM"))):
        for sw, vn in ((0x11, "Wram"), (0x12, "Vram")):
            sol, err = lstsq(*lz_rows(cpu9, sw, S, D))
            print(f"{name} LZ77{vn}: c0={sol[0]:.1f} literal={sol[1]:.2f} cópia={sol[2]:.2f} por byte copiado={sol[3]:.2f} por byte de flags={sol[4]:.2f} (erro máx {err:.1f})")
        for sw, vn in ((0x14, "Wram"), (0x15, "Vram")):
            sol, err = lstsq(*rl_rows(cpu9, sw, S, D))
            print(f"{name} RL{vn}: c0={sol[0]:.1f} corrida={sol[1]:.2f} por byte repetido={sol[2]:.2f} literais(bloco)={sol[3]:.2f} por byte literal={sol[4]:.2f} (erro máx {err:.1f})")

# ---- Huffman, BitUnPack e filtros de diferença ----
import heapq
def huff(data, bits=8):
    """fluxo Huffman do BIOS: cabeçalho, tamanho da árvore, árvore (BFS) e os bits, MSB primeiro, em palavras de 32 bits; devolve (bytes, número de bits de código)"""
    freq = {}
    for b in data: freq[b] = freq.get(b, 0) + 1
    heap = [(f, i, ("leaf", s)) for i, (s, f) in enumerate(sorted(freq.items()))]
    heapq.heapify(heap); cnt = len(heap)
    if len(heap) == 1: heap.append((0, cnt, ("leaf", (heap[0][2][1] + 1) & 255))); heapq.heapify(heap)
    while len(heap) > 1:
        a = heapq.heappop(heap); b = heapq.heappop(heap); cnt += 1
        heapq.heappush(heap, (a[0] + b[0], cnt, ("node", a[2], b[2])))
    root = heap[0][2]
    # layout BFS: raiz em T[0], T[1] = 0; cada nó interno ganha um par de filhos em índices pares sucessivos a partir de 2
    T = [0, 0]; queue = [(root, 0)]; pairs = 0; codes = {}
    order = []
    i = 0
    while i < len(queue):
        node, idx = queue[i]; i += 1
        if node[0] == "node":
            pair = 2 + 2 * pairs; pairs += 1
            while len(T) < pair + 2: T.append(0)
            off = (pair - ((idx & ~1) + 2)) // 2
            assert 0 <= off < 64, off
            T[idx] = (off & 63) | (0x80 if node[1][0] == "leaf" else 0) | (0x40 if node[2][0] == "leaf" else 0)
            queue.append((node[1], pair)); queue.append((node[2], pair + 1))
        else: T[idx] = node[1]
    def walk(node, prefix):
        if node[0] == "leaf": codes[node[1]] = prefix or "0"; return
        walk(node[1], prefix + "0"); walk(node[2], prefix + "1")
    walk(root, "")
    bitstr = "".join(codes[b] for b in data)
    while len(bitstr) % 32: bitstr += "0"
    words = [int(bitstr[i:i + 32], 2) for i in range(0, len(bitstr), 32)]
    tsize = len(T)
    if tsize % 2: T.append(0); tsize += 1
    out = bytearray(struct.pack("<I", 0x20 | bits | len(data) << 8)) + bytes([tsize // 2 - 1]) + bytes(T[:tsize])
    while len(out) % 4: out.append(0)
    out += b"".join(struct.pack("<I", w) for w in words)
    return bytes(out), sum(len(codes[b]) for b in data), tsize

def huff_rows(cpu9, S, D):
    rows, ys = [], []
    for n, nsym in ((64, 4), (256, 4), (256, 12), (1024, 12), (512, 25), (128, 2)):
        data = bytes(random.randrange(nsym) * 7 for _ in range(n))
        stream, nbits, tsize = huff(data)
        c = cost(0x13, [S, D], stream, cpu9, daddr=S)[0]
        rows.append([1, nbits, n // 4, (nbits + 31) // 32, n]); ys.append(c)
    return rows, ys

def bitunpack_rows(cpu9, S, D):
    rows, ys = [], []
    for ln, sb, db in ((16, 1, 8), (32, 1, 8), (32, 4, 8), (64, 4, 16), (16, 8, 32), (32, 2, 4), (64, 1, 32)):
        info = struct.pack("<HBBI", ln, sb, db, 0)
        info_addr = S + 0x400
        data = bytes(random.randrange(256) for _ in range(ln)) + bytes(0x400 - ln if ln < 0x400 else 0) + info
        c = cost(0x10, [S, D, info_addr], data, cpu9, daddr=S)[0]
        units = ln * (8 // sb); outw = units * db // 32
        rows.append([1, ln, units, outw]); ys.append(c)
    return rows, ys

if __name__ == "__main__" and "-more" in sys.argv:
    for cpu9, (S, D, name) in ((1, (0x03000800, 0x03001800, "ARM9, DTCM>DTCM")), (0, (0x03800800, 0x03801800, "ARM7, WRAM>WRAM"))):
        sol, err = lstsq(*huff_rows(cpu9, S, D))
        print(f"{name} Huffman: c0={sol[0]:.1f} por bit de código={sol[1]:.2f} por palavra de saída={sol[2]:.2f} por palavra de entrada={sol[3]:.2f} por byte de saída={sol[4]:.2f} (erro máx {err:.1f})")
        sol, err = lstsq(*bitunpack_rows(cpu9, S, D))
        print(f"{name} BitUnPack: c0={sol[0]:.1f} por byte de entrada={sol[1]:.2f} por unidade={sol[2]:.2f} por palavra de saída={sol[3]:.2f} (erro máx {err:.1f})")

# ---- chamadas simples: espera, cópias, CRC, divisão, raiz e filtros de diferença ----
def simple(cpu9, S, D):
    out = {}
    def c(sw, regs, data=b"", daddr=None): return cost(sw, regs, data, cpu9, daddr=S if daddr is None else daddr)[0]
    for n in (1, 100):
        out[f"WaitByLoop {n}"] = c(3, [n])
    for kind, fl in (("cp32", 1 << 26), ("cp16", 0), ("fill32", (1 << 26) | (1 << 24)), ("fill16", 1 << 24)):
        out[f"CpuSet {kind}"] = [c(0x0B, [S, D, n | fl], bytes(0x400)) for n in (32, 64)]
    for kind, fl in (("cp", 0), ("fill", 1 << 24)):
        out[f"CpuFastSet {kind}"] = [c(0x0C, [S, D, n | fl], bytes(0x400)) for n in (32, 64)]
    out["CRC16"] = [c(0x0E, [0xFFFF, S, n], bytes(0x400)) for n in (16, 64)]
    out["Sqrt"] = c(0x0D, [144])
    if cpu9:
        out["Div 100/7"] = c(0x09, [100, 7]); out["Div grande"] = c(0x09, [0x7FFFFFFF, 3])
        hdr = lambda n: struct.pack("<I", n << 8) + bytes(range(256)) * 4
        out["Diff8 (0x16)"] = [c(0x16, [S, D], hdr(n)) for n in (64, 256)]
        out["Diff8 Vram (0x17)"] = [c(0x17, [S, D], hdr(n)) for n in (64, 256)]
        out["Diff16 (0x18)"] = [c(0x18, [S, D], hdr(n)) for n in (64, 256)]
    return out

if __name__ == "__main__" and "-basic" in sys.argv:
    for cpu9, (S, D, name) in ((1, (0x03000800, 0x03001800, "ARM9, DTCM>DTCM")), (0, (0x03800800, 0x03801800, "ARM7, WRAM>WRAM"))):
        print("==", name)
        for k, v in simple(cpu9, S, D).items():
            if isinstance(v, list):
                per = (v[1] - v[0]) / ((64 - 32) if "CpuSet" in k or "FastSet" in k else (64 - 16) if k == "CRC16" else (256 - 64))
                print(f"  {k:22} {v}  por unidade {per:.2f}  c0 {v[0] - per * (32 if 'Set' in k else 16 if k == 'CRC16' else 64):.0f}")
            else: print(f"  {k:22} {v}")
