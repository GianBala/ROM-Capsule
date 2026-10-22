#!/usr/bin/env python3
"""Gera divtime.nds: o ARM9 (a partir da ITCM) escreve o divisor e a raiz em cada modo e mede, com o timer 0 (clock do barramento), quanto o bit de ocupado (bit 15 do DIVCNT e do SQRTCNT) dura
depois da última escrita; grava em 0x02100000 o tempo de cada caso (palavra) e o resultado (div: quociente baixo e resto baixo; raiz: resultado e 0) lido logo depois do ocupado cair."""
import struct, sys
def dp(op, s, rn, rd, imm8, rot=0): return 0xE2000000 | op << 21 | s << 20 | rn << 16 | rd << 12 | rot << 8 | imm8
MOV, ADD, SUB, TST = 0xD, 4, 2, 8
def ldrh(rd, rn, off): return 0xE1D000B0 | rn << 16 | rd << 12 | (off >> 4) << 8 | (off & 15)
def strh(rd, rn, off): return 0xE1C000B0 | rn << 16 | rd << 12 | (off >> 4) << 8 | (off & 15)
def strh_post(rd, rn, off): return 0xE0C000B0 | rn << 16 | rd << 12 | off
def ldr(rd, rn, off): return 0xE5900000 | rn << 16 | rd << 12 | off
def str_(rd, rn, off): return 0xE5800000 | rn << 16 | rd << 12 | off
def str_post(rd, rn, off): return 0xE4800000 | rn << 16 | rd << 12 | off
def sub_reg(rd, rn, rm): return 0xE0400000 | rn << 16 | rd << 12 | rm
def br(cond, here, target): return cond << 28 | 0xA << 24 | (((target - (here + 8)) >> 2) & 0xFFFFFF)
code = []
def emit(w): code.append(w); return (len(code) - 1) * 4
def movi(rd, v):  # constante pequena (< 0x100) ou múltiplo de 0x100 até 0xFF00
    emit(dp(MOV, 0, 0, rd, v) if v < 0x100 else dp(MOV, 0, 0, rd, v >> 8, 12))
emit(0xE3A09404); emit(dp(ADD, 0, 9, 9, 1, 0xC))   # r9 = 0x04000100 (TM0CNT_L)
emit(0xE3A05621)                                    # r5 = 0x02100000 (resultados)
emit(0xE3A04404); emit(dp(ADD, 0, 4, 4, 0xA0, 15))  # r4 = 0x04000280
emit(dp(MOV, 0, 0, 1, 0x80)); emit(strh(1, 9, 2))   # timer 0 ligado, prescaler 1
CASES = [("div", 0, 1000, 0, 10, 0), ("div", 1, 100000, 0, 10, 0), ("div", 2, 100000, 0, 10, 0), ("sqrt", 0, 144, 0, 0, 0), ("sqrt", 1, 144, 1, 0, 0)]
for kind, mode, a, b, c, d in CASES:
    if kind == "div":
        movi(1, mode); emit(strh(1, 4, 0))                  # DIVCNT = modo (0x280)
        emit(dp(MOV, 0, 0, 1, 0)); emit(str_(1, 4, 0x14)); emit(str_(1, 4, 0x1C)) # 0x294 = 0 e 0x29C = 0
        # numerador baixo = a (a < 0x1000000): monta em r1
        emit(dp(MOV, 0, 0, 1, a & 0xFF)); emit(dp(0xC, 0, 1, 1, (a >> 8) & 0xFF, 12)); emit(dp(0xC, 0, 1, 1, (a >> 16) & 0xFF, 8))
        emit(str_(1, 4, 0x10))                               # 0x290 = numerador baixo
        emit(dp(MOV, 0, 0, 1, c)); emit(str_(1, 4, 0x18))    # 0x298 = divisor baixo (a última escrita)
        emit(ldrh(3, 9, 0))                                  # r3 = timer logo depois da última escrita
        w = emit(ldrh(2, 4, 0)); emit(dp(TST, 1, 2, 0, 0x80, 12)); emit(0)   # laço: ldrh r2,[r4] ; tst r2,#0x8000 ; bne
        code[-1] = br(0x1, (len(code) - 1) * 4, w)
        emit(ldrh(7, 9, 0)); emit(sub_reg(7, 7, 3)); emit(str_post(7, 5, 4))   # tempo medido
        emit(ldr(8, 4, 0x20)); emit(str_post(8, 5, 4))      # quociente baixo (0x2A0)
        emit(ldr(8, 4, 0x28)); emit(str_post(8, 5, 4))      # resto baixo (0x2A8)
    else:
        movi(1, mode); emit(strh(1, 4, 0x30))                # SQRTCNT (0x2B0)
        emit(dp(MOV, 0, 0, 1, 0)); emit(str_(1, 4, 0x3C))    # 0x2BC = 0 (ou 1 no modo 64 bits: ignorado, só o tempo importa)
        emit(dp(MOV, 0, 0, 1, a)); emit(str_(1, 4, 0x38))    # 0x2B8 = operando (a última escrita)
        emit(ldrh(3, 9, 0))
        w = emit(ldrh(2, 4, 0x30)); emit(dp(TST, 1, 2, 0, 0x80, 12)); emit(0)
        code[-1] = br(0x1, (len(code) - 1) * 4, w)
        emit(ldrh(7, 9, 0)); emit(sub_reg(7, 7, 3)); emit(str_post(7, 5, 4))
        emit(ldr(8, 4, 0x34)); emit(str_post(8, 5, 4)); emit(dp(MOV, 0, 0, 8, 0)); emit(str_post(8, 5, 4))
end = emit(0); code[-1] = br(0xE, end, end)
stub = [dp(MOV, 0, 0, 0, 0), 0xE3A01402, dp(ADD, 0, 1, 1, 0x40), dp(MOV, 0, 0, 2, len(code))]
cp = len(stub) * 4
stub += [0xE4913004, 0xE4803004, dp(SUB, 1, 2, 2, 1), 0]
stub[-1] = br(0x1, (len(stub) - 1) * 4, cp)
stub += [dp(MOV, 0, 0, 0, 0), 0xE1A0F000]
assert len(stub) * 4 <= 0x40
blob = bytearray(0x400)
for i, w in enumerate(stub): struct.pack_into("<I", blob, 4 * i, w)
for i, w in enumerate(code): struct.pack_into("<I", blob, 0x40 + 4 * i, w)
n = bytearray(0x9000)
n[0:12] = b"FUZZDIVTIME"; n[0x0C:0x10] = b"AFZE"
struct.pack_into("<IIII", n, 0x20, 0x8000, 0x02000000, 0x02000000, 0x400)
struct.pack_into("<IIII", n, 0x30, 0x8800, 0x02380000, 0x02380000, 0x200)
struct.pack_into("<I", n, 0x80, 0x9000)
n[0x8000:0x8400] = blob; n[0x8800:0x8804] = struct.pack("<I", 0xEAFFFFFE)
open(sys.argv[1], "wb").write(n)
