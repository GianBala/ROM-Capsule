#!/usr/bin/env python3
"""Gera raster.nds: o ARM9 espera a bandeira em 0x02100000, e então, X ciclos do barramento depois de cada mudança de VCOUNT (X em 0x02100008), escreve BG0HOFS = linha*4."""
import struct, sys
OAM = len(sys.argv) > 2 and sys.argv[2] == 'oam'
def dp(op, s, rn, rd, imm8, rot=0): return 0xE2000000 | op << 21 | s << 20 | rn << 16 | rd << 12 | rot << 8 | imm8
MOV, ADD, SUB, TST, CMP = 0xD, 4, 2, 8, 0xA
def ldrh(rd, rn, off): return 0xE1D000B0 | rn << 16 | rd << 12 | (off >> 4) << 8 | (off & 15)
def strh(rd, rn, off): return 0xE1C000B0 | rn << 16 | rd << 12 | (off >> 4) << 8 | (off & 15)
def cmp_reg(rn, rm): return 0xE1500000 | rn << 16 | rm
def mov_reg(rd, rm): return 0xE1A00000 | rd << 12 | rm
def br(cond, here, target): return cond << 28 | 0xA << 24 | (((target - (here + 8)) >> 2) & 0xFFFFFF)
loop = []
def emit(w): loop.append(w); return (len(loop) - 1) * 4
emit(0xE3A00404)                                  # mov r0,#0x04000000
emit(0xE3A09404); emit(dp(ADD, 0, 9, 9, 1, 0xC))  # r9 = 0x04000100
emit(0xE3A0B621)                                  # mov r11,#0x02100000
emit(dp(MOV, 0, 0, 1, 0x80)); emit(strh(1, 9, 2)) # timer 0 ligado
gw = emit(0xE59BA000); emit(0xE35A0000); emit(0); bgw = len(loop) - 1   # ldr r10,[r11] ; cmp r10,#0 ; beq gw
emit(0xE59BA008)                                  # ldr r10,[r11,#8]  (X)
emit(ldrh(2, 0, 6))
wl = emit(ldrh(1, 0, 6)); emit(cmp_reg(1, 2)); emit(0); b1 = len(loop) - 1
emit(ldrh(3, 9, 0)); emit(mov_reg(2, 1))
ww = emit(ldrh(7, 9, 0)); emit(0xE0478003)        # sub r8,r7,r3
emit(0xE1A08808); emit(0xE1A08828)                # mov r8,r8,lsl#16 ; mov r8,r8,lsr#16
emit(cmp_reg(8, 10)); emit(0); b2 = len(loop) - 1  # bcc ww
if OAM:
    emit(0xE3A0C407)                              # mov r12,#0x07000000 (OAM)
    emit(strh(1, 12, 0))                          # atributo 0 do objeto 0: Y = linha
    emit(0xE1A04101); emit(0xE3844903)            # mov r4,r1,lsl#2 ; orr r4,r4,#0xC000 (tamanho 64x64)
    emit(strh(4, 12, 2))                          # atributo 1: X = linha*4
else:
    emit(0xE1A04101)                              # mov r4,r1,lsl#2
    emit(strh(4, 0, 0x10))                        # BG0HOFS
emit(0); b3 = len(loop) - 1                       # b wl
loop[bgw] = br(0x0, bgw * 4, gw); loop[b1] = br(0x0, b1 * 4, wl); loop[b2] = br(0x3, b2 * 4, ww); loop[b3] = br(0xE, b3 * 4, wl)
stub = [dp(MOV, 0, 0, 0, 0), 0xE3A01402, dp(ADD, 0, 1, 1, 0x40), dp(MOV, 0, 0, 2, len(loop))]
cp = len(stub) * 4
stub += [0xE4913004, 0xE4803004, dp(SUB, 1, 2, 2, 1), 0]
stub[-1] = br(0x1, (len(stub) - 1) * 4, cp)
stub += [dp(MOV, 0, 0, 0, 0), 0xE1A0F000]
assert len(stub) * 4 <= 0x40
code = bytearray(0x200)
for i, w in enumerate(stub): struct.pack_into("<I", code, 4 * i, w)
for i, w in enumerate(loop): struct.pack_into("<I", code, 0x40 + 4 * i, w)
assert 0x40 + 4 * len(loop) <= 0x200
n = bytearray(0x9000)
n[0:12] = b"FUZZRASTER\0\0"; n[0x0C:0x10] = b"AFZE"
struct.pack_into("<IIII", n, 0x20, 0x8000, 0x02000000, 0x02000000, 0x200)
struct.pack_into("<IIII", n, 0x30, 0x8400, 0x02380000, 0x02380000, 0x200)
struct.pack_into("<I", n, 0x80, 0x9000)
n[0x8000:0x8200] = code; n[0x8400:0x8404] = struct.pack("<I", 0xEAFFFFFE)
open(sys.argv[1], "wb").write(n)
