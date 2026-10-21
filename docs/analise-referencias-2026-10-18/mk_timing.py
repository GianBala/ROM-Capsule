#!/usr/bin/env python3
"""Gera timing.nds: o ARM9 copia um laço para a ITCM e registra, a cada linha, VCOUNT e o timer 0 (clock do barramento) na mudança de linha e na subida do HBlank."""
import struct, sys
def dp(op, s, rn, rd, imm8, rot=0): return 0xE2000000 | op << 21 | s << 20 | rn << 16 | rd << 12 | rot << 8 | imm8
MOV, ADD, SUB, TST, CMP = 0xD, 4, 2, 8, 0xA
def ldrh(rd, rn, off): return 0xE1D000B0 | rn << 16 | rd << 12 | (off >> 4) << 8 | (off & 15)
def strh(rd, rn, off): return 0xE1C000B0 | rn << 16 | rd << 12 | (off >> 4) << 8 | (off & 15)
def strh_post(rd, rn, off): return 0xE0C000B0 | rn << 16 | rd << 12 | off
def cmp_reg(rn, rm): return 0xE1500000 | rn << 16 | rm
def mov_reg(rd, rm): return 0xE1A00000 | rd << 12 | rm
def br(cond, here, target): return cond << 28 | 0xA << 24 | (((target - (here + 8)) >> 2) & 0xFFFFFF)
NLINES = int(sys.argv[2]) if len(sys.argv) > 2 else 200
loop = []
def emit(w): loop.append(w); return (len(loop) - 1) * 4
emit(0xE3A00404)                                  # mov r0,#0x04000000
emit(0xE3A09404); emit(dp(ADD, 0, 9, 9, 1, 0xC))  # mov r9,#0x04000000 ; add r9,r9,#0x100
emit(0xE3A05621)                                  # mov r5,#0x02100000 (resultados)
emit(dp(MOV, 0, 0, 1, 0x80)); emit(strh(1, 9, 2)) # timer 0: ligado, prescaler 1 (33,5 MHz), recarga 0
emit(dp(MOV, 0, 0, 6, NLINES))                    # r6 = linhas
emit(ldrh(2, 0, 6))                               # r2 = VCOUNT atual
wl = emit(ldrh(1, 0, 6)); emit(cmp_reg(1, 2)); emit(0)   # espera a mudança de linha
b1 = len(loop) - 1
emit(ldrh(3, 9, 0)); emit(mov_reg(2, 1))          # r3 = timer no começo da linha
wh = emit(ldrh(4, 0, 4)); emit(dp(TST, 1, 4, 0, 2)); emit(0)  # espera a flag de HBlank
b2 = len(loop) - 1
emit(ldrh(7, 9, 0))                               # r7 = timer no HBlank
emit(strh_post(1, 5, 2)); emit(strh_post(3, 5, 2)); emit(strh_post(7, 5, 2))
emit(dp(SUB, 1, 6, 6, 1)); emit(0)
b3 = len(loop) - 1
end = emit(0)
loop[b1] = br(0x0, b1 * 4, wl)       # beq wl
loop[b2] = br(0x0, b2 * 4, wh)       # beq wh
loop[b3] = br(0x1, b3 * 4, wl)       # bne wl
loop[-1] = br(0xE, end, end)         # b .
stub = []
stub += [dp(MOV, 0, 0, 0, 0)]                                    # mov r0,#0
stub += [0xE3A01402, dp(ADD, 0, 1, 1, 0x40)]                     # mov r1,#0x02000000 ; add r1,r1,#0x40
stub += [dp(MOV, 0, 0, 2, len(loop))]                            # r2 = palavras
cp = len(stub) * 4
stub += [0xE4913004, 0xE4803004, dp(SUB, 1, 2, 2, 1), 0]         # ldr r3,[r1],#4 ; str r3,[r0],#4 ; subs r2,r2,#1 ; bne
stub[-1] = br(0x1, (len(stub) - 1) * 4, cp)
stub += [dp(MOV, 0, 0, 0, 0), 0xE1A0F000]                        # mov r0,#0 ; mov pc,r0
assert len(stub) * 4 <= 0x40, len(stub)
code = bytearray(0x200)
for i, w in enumerate(stub): struct.pack_into("<I", code, 4 * i, w)
for i, w in enumerate(loop): struct.pack_into("<I", code, 0x40 + 4 * i, w)
n = bytearray(0x9000)
n[0:12] = b"FUZZTIMING\0\0"; n[0x0C:0x10] = b"AFZE"
struct.pack_into("<IIII", n, 0x20, 0x8000, 0x02000000, 0x02000000, 0x200)
struct.pack_into("<IIII", n, 0x30, 0x8400, 0x02380000, 0x02380000, 0x200)
struct.pack_into("<I", n, 0x80, 0x9000)
n[0x8000:0x8200] = code; n[0x8400:0x8404] = struct.pack("<I", 0xEAFFFFFE)
open(sys.argv[1], "wb").write(n)
