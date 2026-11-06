#!/usr/bin/env python3
"""Gera tests/engine_progs.h: programas ARM/Thumb/VFP montados com o keystone e a resposta esperada de cada um, calculada aqui por um modelo
independente do motor (aritmética de inteiros do Python e, para o VFP, floats IEEE do struct). O .h gerado é versionado, então só quem mexer nos
casos precisa de: pip install keystone-engine. Uso: python3 systems/3ds/scripts/gen-test-progs.py (da raiz do projeto).

Cada caso roda como o programa principal de um processo completo (kernel_run) e termina com SVC 9 (ExitThread); o executor compara registradores,
flags, memória de dados (a partir de 0x00300000) e registradores do VFP."""
import math, os, struct, sys
from fractions import Fraction
from keystone import Ks, KS_ARCH_ARM, KS_MODE_ARM, KS_MODE_THUMB

M = 0xFFFFFFFF
CODE = 0x00200000
CASES = []
FAILS = []
CURRENT = [""]


def s32(x):
    x &= M
    return x - (1 << 32) if x & 0x80000000 else x


def s16(x):
    x &= 0xFFFF
    return x - 0x10000 if x & 0x8000 else x


def s8(x):
    x &= 0xFF
    return x - 0x100 if x & 0x80 else x


def fl(x):  # bits de um float de 32 bits (arredonda para o mais próximo)
    return struct.unpack('<I', struct.pack('<f', x))[0]


def f2(bits):
    return struct.unpack('<f', struct.pack('<I', bits & M))[0]


def round_single(x, mode):
    """Valor racional x arredondado para float de 32 bits (modos: nearest, up, down, zero); devolve os bits."""
    nearest = f2(fl(float(x)))
    if mode == "nearest":
        return fl(float(x))
    g = fl(float(x))
    below = Fraction(f2(g)) <= x
    if mode == "down" or (mode == "zero" and x > 0):
        if Fraction(f2(g)) > x:
            g = g - 1 if x > 0 else g + 1  # um passo para dentro (o padrão de bits cresce com o módulo)
    elif mode == "up" or (mode == "zero" and x < 0):
        if Fraction(f2(g)) < x:
            g = g + 1 if x > 0 else g - 1
    return g


def dbits(x):
    return struct.unpack('<Q', struct.pack('<d', x))[0]


def case(name, asm, init=None, exp=None, flags=None, mem=None, memexp=None, thumb=False, extra=None, s_init=None, s_exp=None, fpscr=None,
         fpscr_exp=None, cpsr_init=None, cpsr_mask=None, cpsr_val=None, segs=None, entry=None):
    """flags = (N, Z, C, V) esperadas; cpsr_mask/val para outros bits (Q, GE)."""
    c = dict(name=name, asm=asm, init=init or {}, exp=exp or {}, flags=flags, mem=mem or {}, memexp=memexp or {}, thumb=thumb,
             s_init=s_init or {}, s_exp=s_exp or {}, fpscr=fpscr, fpscr_exp=fpscr_exp, cpsr_init=cpsr_init, cpsr_mask=cpsr_mask, cpsr_val=cpsr_val,
             segs=segs, entry=entry)
    CASES.append(c)
    return c


def nzcv(n, z, c, v):
    return (n << 3) | (z << 2) | (c << 1) | v


def sub_flags(a, b, cin=1):
    r = (a & M) + ((~b) & M) + cin
    res = r & M
    return res, ((res >> 31) & 1, int(res == 0), int(r >> 32), int(((a ^ b) & (a ^ res)) >> 31 & 1))


def add_flags(a, b, cin=0):
    r = (a & M) + (b & M) + cin
    res = r & M
    return res, ((res >> 31) & 1, int(res == 0), int(r >> 32), int((~(a ^ b) & (a ^ res)) >> 31 & 1))


# ------------------------------------------------------------------ processamento de dados (ARM)
case("adds_overflow", "adds r2, r0, r1", init={0: 0x7FFFFFFF, 1: 1}, exp={2: 0x80000000}, flags=(1, 0, 0, 1))
case("adds_carry_zero", "adds r2, r0, r1", init={0: 0xFFFFFFFF, 1: 1}, exp={2: 0}, flags=(0, 1, 1, 0))
case("subs_borrow", "subs r2, r0, r1", init={0: 0, 1: 1}, exp={2: M}, flags=(1, 0, 0, 0))
case("subs_equal", "subs r2, r0, r1", init={0: 7, 1: 7}, exp={2: 0}, flags=(0, 1, 1, 0))
case("subs_signed_ovf", "subs r2, r0, r1", init={0: 0x80000000, 1: 1}, exp={2: 0x7FFFFFFF}, flags=(0, 0, 1, 1))
case("adc_chain", "adds r2, r0, r1\nadc r3, r4, r5", init={0: M, 1: 1, 4: 5, 5: 6}, exp={2: 0, 3: 12}, flags=(0, 1, 1, 0))
case("sbc_borrow", "cmp r0, r1\nsbc r2, r3, r4", init={0: 1, 1: 2, 3: 10, 4: 3}, exp={2: 6})
case("rsb_rsc", "rsbs r2, r0, #10\nrsc r3, r0, #20", init={0: 3}, exp={2: 7, 3: 17}, flags=(0, 0, 1, 0))
case("movs_lsl1", "movs r1, r0, lsl #1", init={0: 0x80000001}, exp={1: 2}, flags=(0, 0, 1, 0))
case("movs_lsr32", "movs r1, r0, lsr #32", init={0: 0x80000000}, exp={1: 0}, flags=(0, 1, 1, 0))
case("movs_asr32", "movs r1, r0, asr #32", init={0: 0x80000000}, exp={1: M}, flags=(1, 0, 1, 0))
case("rrx", "mov r3, #0\nadds r3, r3, #0\nmovs r1, r0, rrx", init={0: 3}, exp={1: 1}, flags=(0, 0, 1, 0))
case("rrx_carry_in", "cmp r2, r2\nmovs r1, r0, rrx", init={0: 2, 2: 0}, exp={1: 0x80000001}, flags=(1, 0, 0, 0))
case("shift_reg_ge32", "mov r5, #32\nmov r6, #33\nmov r7, #40\nmov r1, r0, lsl r5\nmov r2, r0, lsr r6\nmov r3, r0, asr r7\nmov r4, #36\nmov r8, r0, ror r4",
     init={0: 0x80000001}, exp={1: 0, 2: 0, 3: M, 8: 0x18000000})
case("shift_reg_carry", "mov r2, #32\nmovs r1, r0, lsl r2", init={0: 3}, exp={1: 0}, flags=(0, 1, 1, 0))
case("imm_rotate_carry", "movs r0, #0x80000000", exp={0: 0x80000000}, flags=(1, 0, 1, 0))
case("logic_ops", "and r2, r0, r1\neor r3, r0, r1\norr r4, r0, r1\nbic r5, r0, r1\nmvn r6, r0\nmov r7, #5",
     init={0: 0xF0F0F0F0, 1: 0xFF00FF00}, exp={2: 0xF000F000, 3: 0x0FF00FF0, 4: 0xFFF0FFF0, 5: 0x00F000F0, 6: 0x0F0F0F0F, 7: 5})
case("tst_teq_cmn", "tst r0, r1\nmov r2, #0\nmoveq r2, #1\nteq r0, r0\nmovne r2, #9\ncmn r0, r3\nmovcs r2, #7",
     init={0: 0xF0, 1: 0x0F, 3: 0xFFFFFF10}, exp={2: 7}, flags=(0, 1, 1, 0))
case("pc_reads", "mov r0, pc\nmov r1, #0\nmov r2, pc, lsl r1\nadd r3, pc, #0", exp={0: CODE + 8, 2: CODE + 8 + 12, 3: CODE + 12 + 8})

CONDS = ["eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le"]


def cond_mask(a, b):
    res, (n, z, c, v) = sub_flags(a, b)
    tests = [z == 1, z == 0, c == 1, c == 0, n == 1, n == 0, v == 1, v == 0, c == 1 and z == 0, c == 0 or z == 1, n == v, n != v, z == 0 and n == v, z == 1 or n != v]
    # definição independente das condições de ordem a partir dos valores
    ua, ub, sa, sb = a & M, b & M, s32(a), s32(b)
    assert tests[0] == (ua == ub) and tests[2] == (ua >= ub) and tests[8] == (ua > ub) and tests[9] == (ua <= ub)
    assert tests[10] == (sa >= sb) and tests[11] == (sa < sb) and tests[12] == (sa > sb) and tests[13] == (sa <= sb)
    return sum(1 << i for i, t in enumerate(tests) if t)


for a, b in [(5, 5), (3, 7), (7, 3), (0x80000000, 1), (1, 0x80000000), (M, M), (0x7FFFFFFF, M), (0, 0x80000000)]:
    lines = ["mov r2, #0", "cmp r0, r1"] + ["orr%s r2, r2, #%d" % (cc, 1 << i) for i, cc in enumerate(CONDS)]
    case("cond_%x_%x" % (a, b), "\n".join(lines), init={0: a, 1: b}, exp={2: cond_mask(a, b)})

# ------------------------------------------------------------------ multiplicações
case("mul_mla", "muls r2, r0, r1\nmla r3, r0, r1, r4", init={0: 0x10001, 1: 0x10001, 4: 5}, exp={2: 0x20001, 3: 0x20006})
case("muls_flags", "muls r2, r0, r1", init={0: 0x10000, 1: 0x10000}, exp={2: 0}, flags=(0, 1, None, None))
for name, op, f in [("umull", "umull", lambda a, b, lo, hi: (a * b)), ("smull", "smull", lambda a, b, lo, hi: (s32(a) * s32(b))),
                    ("umlal", "umlal", lambda a, b, lo, hi: (a * b + ((hi << 32) | lo))), ("smlal", "smlal", lambda a, b, lo, hi: (s32(a) * s32(b) + ((hi << 32) | lo)))]:
    for a, b in [(0xFFFFFFFF, 0xFFFFFFFF), (0x80000000, 3), (123456789, 987654321)]:
        r = f(a, b, 0x11111111, 0x22222222) & ((1 << 64) - 1)
        case("%s_%x_%x" % (name, a, b), "%s r2, r3, r0, r1" % op, init={0: a, 1: b, 2: 0x11111111, 3: 0x22222222}, exp={2: r & M, 3: r >> 32})
case("umaal", "umaal r2, r3, r0, r1", init={0: 0xFFFFFFFF, 1: 0xFFFFFFFF, 2: 0x10, 3: 0x20}, exp={2: ((M * M + 0x10 + 0x20) & M), 3: ((M * M + 0x10 + 0x20) >> 32)})

for x in "bt":
    for y in "bt":
        for a, b in [(0x12348000, 0x7FFF1234), (0x8000FFFF, 0x80008000)]:
            ha = s16(a >> 16) if x == "t" else s16(a)
            hb = s16(b >> 16) if y == "t" else s16(b)
            case("smul%s%s_%x_%x" % (x, y, a, b), "smul%s%s r2, r0, r1" % (x, y), init={0: a, 1: b}, exp={2: (ha * hb) & M})
            acc = 0x7FFFFFF0
            r = ha * hb + s32(acc)
            case("smla%s%s_%x_%x" % (x, y, a, b), "smla%s%s r2, r0, r1, r3" % (x, y), init={0: a, 1: b, 3: acc}, exp={2: r & M},
                 cpsr_mask=1 << 27, cpsr_val=(1 << 27) if r != s32(r) else 0)
for y in "bt":
    for a, b in [(0x12345678, 0x7FFF0002), (0x80000000, 0x8000FFFF)]:
        hb = s16(b >> 16) if y == "t" else s16(b)
        case("smulw%s_%x_%x" % (y, a, b), "smulw%s r2, r0, r1" % y, init={0: a, 1: b}, exp={2: ((s32(a) * hb) >> 16) & M})
        case("smlaw%s_%x_%x" % (y, a, b), "smlaw%s r2, r0, r1, r3" % y, init={0: a, 1: b, 3: 100}, exp={2: (((s32(a) * hb) >> 16) + 100) & M})
case("smlalbb", "smlalbb r2, r3, r0, r1", init={0: 0x0000FFFE, 1: 0x00000003, 2: 0x00000005, 3: 0}, exp={2: (-6 + 5) & M, 3: M})
case("smlaltt", "smlaltt r2, r3, r0, r1", init={0: 0x7FFF0000, 1: 0x7FFF0000, 2: 0xFFFFFFFF, 3: 0}, exp={2: (0x7FFF * 0x7FFF + 0xFFFFFFFF) & M, 3: (0x7FFF * 0x7FFF + 0xFFFFFFFF) >> 32})

for x in (0, 1):
    a, b = 0x00030004, 0xFFFE0005
    m = ((b << 16) | (b >> 16)) & M if x else b
    p1, p2 = s16(a) * s16(m), s16(a >> 16) * s16(m >> 16)
    sfx = "x" if x else ""
    case("smuad%s" % sfx, "smuad%s r2, r0, r1" % sfx, init={0: a, 1: b}, exp={2: (p1 + p2) & M})
    case("smusd%s" % sfx, "smusd%s r2, r0, r1" % sfx, init={0: a, 1: b}, exp={2: (p1 - p2) & M})
    case("smlad%s" % sfx, "smlad%s r2, r0, r1, r3" % sfx, init={0: a, 1: b, 3: 1000}, exp={2: (p1 + p2 + 1000) & M})
    case("smlsd%s" % sfx, "smlsd%s r2, r0, r1, r3" % sfx, init={0: a, 1: b, 3: 1000}, exp={2: (p1 - p2 + 1000) & M})
    acc = (0x00000001 << 32) | 0xFFFFFFF0
    case("smlald%s" % sfx, "smlald%s r2, r3, r0, r1" % sfx, init={0: a, 1: b, 2: acc & M, 3: acc >> 32}, exp={2: (acc + p1 + p2) & M, 3: ((acc + p1 + p2) >> 32) & M})
    case("smlsld%s" % sfx, "smlsld%s r2, r3, r0, r1" % sfx, init={0: a, 1: b, 2: acc & M, 3: acc >> 32}, exp={2: (acc + p1 - p2) & M, 3: ((acc + p1 - p2) >> 32) & M})
case("smuad_q", "smuad r2, r0, r1", init={0: 0x80008000, 1: 0x80008000}, exp={2: 0x80000000}, cpsr_mask=1 << 27, cpsr_val=1 << 27)
for a, b, acc in [(0x40000000, 0x00000004, 7), (0xFFFFFFFF, 0x00010000, 0x20000000)]:
    p = s32(a) * s32(b)
    case("smmul_%x" % a, "smmul r2, r0, r1", init={0: a, 1: b}, exp={2: (p >> 32) & M})
    case("smmulr_%x" % a, "smmulr r2, r0, r1", init={0: a, 1: b}, exp={2: ((p + 0x80000000) >> 32) & M})
    case("smmla_%x" % a, "smmla r2, r0, r1, r3", init={0: a, 1: b, 3: acc}, exp={2: (((acc << 32) + p) >> 32) & M})
    case("smmls_%x" % a, "smmls r2, r0, r1, r3", init={0: a, 1: b, 3: acc}, exp={2: (((acc << 32) - p) >> 32) & M})

# ------------------------------------------------------------------ saturação
def sat_s(v, bits):
    lo, hi = -(1 << (bits - 1)), (1 << (bits - 1)) - 1
    return max(lo, min(hi, v)), v < lo or v > hi


for name, ra, rb in [("qadd", 0x7FFFFFFF, 1), ("qadd_n", 0x80000000, 0x80000000), ("qadd_ok", 5, 6)]:
    r, q = sat_s(s32(ra) + s32(rb), 32)
    case(name, "qadd r2, r0, r1", init={0: ra, 1: rb}, exp={2: r & M}, cpsr_mask=1 << 27, cpsr_val=(1 << 27) if q else 0)
r, q = sat_s(s32(0x80000000) - s32(1), 32)
case("qsub", "qsub r2, r0, r1", init={0: 0x80000000, 1: 1}, exp={2: r & M}, cpsr_mask=1 << 27, cpsr_val=1 << 27)
d, q1 = sat_s(2 * s32(0x50000000), 32)
r, q2 = sat_s(s32(10) + d, 32)
case("qdadd", "qdadd r2, r0, r1", init={0: 10, 1: 0x50000000}, exp={2: r & M}, cpsr_mask=1 << 27, cpsr_val=1 << 27)
d, q1 = sat_s(2 * s32(0x50000000), 32)
r, q2 = sat_s(s32(10) - d, 32)
case("qdsub", "qdsub r2, r0, r1", init={0: 10, 1: 0x50000000}, exp={2: r & M}, cpsr_mask=1 << 27, cpsr_val=1 << 27)
for bits in (8, 16):
    for v in (300, -300, 100, 0x7FFFFFFF):
        r, q = sat_s(v, bits)
        case("ssat%d_%d" % (bits, v), "ssat r2, #%d, r0" % bits, init={0: v & M}, exp={2: r & M}, cpsr_mask=1 << 27, cpsr_val=(1 << 27) if q else 0)
        u = max(0, min((1 << bits) - 1, v))
        case("usat%d_%d" % (bits, v), "usat r2, #%d, r0" % bits, init={0: v & M}, exp={2: u}, cpsr_mask=1 << 27, cpsr_val=(1 << 27) if (v < 0 or v >= (1 << bits)) else 0)
case("ssat_shift", "ssat r2, #8, r0, lsl #4", init={0: 0x20}, exp={2: 127}, cpsr_mask=1 << 27, cpsr_val=1 << 27)
case("ssat16", "ssat16 r2, #8, r0", init={0: 0xFF00012C}, exp={2: ((sat_s(s16(0x012C), 8)[0] & 0xFFFF) | ((sat_s(s16(0xFF00), 8)[0] & 0xFFFF) << 16))}, cpsr_mask=1 << 27, cpsr_val=1 << 27)
case("usat16", "usat16 r2, #8, r0", init={0: 0xFF00012C}, exp={2: (255 | (0 << 16))}, cpsr_mask=1 << 27, cpsr_val=1 << 27)

# ------------------------------------------------------------------ SIMD em paralelo
def lanes(x, n):
    w = 32 // n
    return [(x >> (w * i)) & ((1 << w) - 1) for i in range(n)]


def pack(vals, n):
    w = 32 // n
    return sum((v & ((1 << w) - 1)) << (w * i) for i, v in enumerate(vals)) & M


def simd(name, signed, kind, a, b):
    """Modelo: devolve (resultado, GE) para a instrução <prefixo><op> (kind: 'add16', 'asx', 'sax', 'sub16', 'add8', 'sub8')."""
    n = 4 if kind.endswith("8") else 2
    w = 32 // n
    sg = (lambda v: v - (1 << w) if v >> (w - 1) else v) if signed else (lambda v: v)
    la, lb = [sg(v) for v in lanes(a, n)], [sg(v) for v in lanes(b, n)]
    if kind in ("add16", "add8"):
        raw = [x + y for x, y in zip(la, lb)]
        sub = [False] * n
    elif kind == "sub16" or kind == "sub8":
        raw = [x - y for x, y in zip(la, lb)]
        sub = [True] * n
    elif kind == "asx":
        raw = [la[0] - lb[1], la[1] + lb[0]]
        sub = [True, False]
    else:
        raw = [la[0] + lb[1], la[1] - lb[0]]
        sub = [False, True]
    return raw, sub, w


def ge_of(raw, sub, signed, w):
    ge = 0
    for i, (v, s) in enumerate(zip(raw, sub)):
        ok = (v >= 0) if (signed or s) else (v >= (1 << w))
        if ok:
            ge |= (0b11 if w == 16 else 1) << (2 * i if w == 16 else i)
    return ge


def simd_cases(prefix, pairs):
    for kind, mnem in [("add16", "add16"), ("asx", "asx"), ("sax", "sax"), ("sub16", "sub16"), ("add8", "add8"), ("sub8", "sub8")]:
        for a, b in pairs:
            for pre, signed, mode in [("s", True, "mod"), ("u", False, "mod"), ("q", True, "sat"), ("uq", False, "sat"), ("sh", True, "half"), ("uh", False, "half")]:
                raw, sub, w = simd(pre + mnem, signed, kind, a, b)
                if mode == "mod":
                    res = pack(raw, 32 // w)
                    ge = ge_of(raw, sub, signed, w)
                    case("%s%s%s_%x_%x" % (prefix, pre, mnem, a, b), "%s%s r2, r0, r1" % (pre, mnem), init={0: a, 1: b}, exp={2: res}, cpsr_mask=0xF0000, cpsr_val=ge << 16)
                elif mode == "sat":
                    lo, hi = (-(1 << (w - 1)), (1 << (w - 1)) - 1) if signed else (0, (1 << w) - 1)
                    res = pack([max(lo, min(hi, v)) for v in raw], 32 // w)
                    case("%s%s%s_%x_%x" % (prefix, pre, mnem, a, b), "%s%s r2, r0, r1" % (pre, mnem), init={0: a, 1: b}, exp={2: res})
                else:
                    res = pack([v >> 1 for v in raw], 32 // w)
                    case("%s%s%s_%x_%x" % (prefix, pre, mnem, a, b), "%s%s r2, r0, r1" % (pre, mnem), init={0: a, 1: b}, exp={2: res})


simd_cases("", [(0x7FFF8001, 0x00018000), (0xFF01FE80, 0x01FF0180), (0x80FF7F01, 0x7F017FFF)])
case("sel", "uadd8 r3, r0, r1\nsel r2, r4, r5", init={0: 0xFFFF0101, 1: 0x01010101, 4: 0xAAAAAAAA, 5: 0x55555555},
     exp={2: pack([0x55, 0x55, 0xAA, 0xAA], 4)}, cpsr_mask=0xF0000, cpsr_val=0xC << 16)
case("usad8", "usad8 r2, r0, r1\nusada8 r3, r0, r1, r4", init={0: 0x10203040, 1: 0x40302010, 4: 1000}, exp={2: 0x30 + 0x10 + 0x10 + 0x30, 3: 1000 + 0x80})

# ------------------------------------------------------------------ empacotamento, extensão, REV, CLZ
case("pkhbt", "pkhbt r2, r0, r1, lsl #8", init={0: 0x1111AAAA, 1: 0x00BBCC22}, exp={2: ((0x1111AAAA & 0xFFFF) | (((0x00BBCC22 << 8) & M) & 0xFFFF0000))})
case("pkhtb", "pkhtb r2, r0, r1, asr #8", init={0: 0x1111AAAA, 1: 0x8BBCC22D}, exp={2: ((0x1111AAAA & 0xFFFF0000) | ((s32(0x8BBCC22D) >> 8) & 0xFFFF))})
for rot in (0, 8, 16, 24):
    v = 0x8081F2F3
    r = ((v >> rot) | (v << (32 - rot))) & M if rot else v
    case("sxtb_ror%d" % rot, "sxtb r2, r0, ror #%d" % rot if rot else "sxtb r2, r0", init={0: v}, exp={2: s8(r) & M})
    case("uxtb_ror%d" % rot, "uxtb r2, r0, ror #%d" % rot if rot else "uxtb r2, r0", init={0: v}, exp={2: r & 0xFF})
    case("sxth_ror%d" % rot, "sxth r2, r0, ror #%d" % rot if rot else "sxth r2, r0", init={0: v}, exp={2: s16(r) & M})
    case("uxth_ror%d" % rot, "uxth r2, r0, ror #%d" % rot if rot else "uxth r2, r0", init={0: v}, exp={2: r & 0xFFFF})
    case("sxtb16_ror%d" % rot, "sxtb16 r2, r0, ror #%d" % rot if rot else "sxtb16 r2, r0", init={0: v}, exp={2: ((s8(r) & 0xFFFF) | ((s8(r >> 16) & 0xFFFF) << 16))})
    case("uxtb16_ror%d" % rot, "uxtb16 r2, r0, ror #%d" % rot if rot else "uxtb16 r2, r0", init={0: v}, exp={2: ((r & 0xFF) | (r & 0xFF0000))})
case("sxtab", "sxtab r2, r1, r0", init={0: 0x80, 1: 1000}, exp={2: (1000 - 128) & M})
case("uxtah", "uxtah r2, r1, r0", init={0: 0x18001, 1: 0x10000}, exp={2: 0x10000 + 0x8001})
case("sxtab16", "sxtab16 r2, r1, r0", init={0: 0x00FF0080, 1: 0x00010002}, exp={2: ((2 - 128) & 0xFFFF) | (((1 - 1) & 0xFFFF) << 16)})
case("uxtab16", "uxtab16 r2, r1, r0", init={0: 0x00FF0080, 1: 0x00010002}, exp={2: ((2 + 0x80) & 0xFFFF) | (((1 + 0xFF) & 0xFFFF) << 16)})
case("rev_family", "rev r2, r0\nrev16 r3, r0\nrevsh r4, r0", init={0: 0x12348796},
     exp={2: 0x96873412, 3: 0x34129687, 4: s16(0x9687) & M})
case("clz", "clz r2, r0\nclz r3, r1\nclz r4, r5", init={0: 0, 1: 1, 5: 0x00010000}, exp={2: 32, 3: 31, 4: 15})

# ------------------------------------------------------------------ memória
D = 0x00300000
case("ldr_str_word", "ldr r1, [r0]\nstr r1, [r0, #8]\nldr r2, [r0, #4]!\nstr r2, [r0, #8]\nldr r3, [r0], #4", init={0: D}, mem={0: 0xAABBCCDD, 4: 0x11223344},
     exp={1: 0xAABBCCDD, 2: 0x11223344, 3: 0x11223344, 0: D + 8}, memexp={8: 0xAABBCCDD, 12: 0x11223344})
case("ldr_unaligned", "ldr r1, [r0, #1]\nldr r2, [r0, #3]\nldrh r3, [r0, #1]", init={0: D}, mem={0: 0x44332211, 4: 0x88776655},
     exp={1: 0x55443322, 2: 0x77665544, 3: 0x3322})
case("str_unaligned", "str r1, [r0, #1]", init={0: D, 1: 0xAABBCCDD}, mem={0: 0, 4: 0}, memexp={0: 0xBBCCDD00, 4: 0x000000AA})
case("byte_half_ops", "ldrb r1, [r0, #1]\nldrsb r2, [r0, #2]\nldrh r3, [r0, #4]\nldrsh r4, [r0, #6]\nstrb r1, [r0, #8]\nstrh r3, [r0, #10]", init={0: D},
     mem={0: 0x80FF7F00, 4: 0x8000ABCD}, exp={1: 0x7F, 2: M & s8(0xFF), 3: 0xABCD, 4: s16(0x8000) & M}, memexp={8: 0xABCD007F})
case("ldrd_strd", "ldrd r2, [r0]\nstrd r2, [r0, #8]\nldrd r4, [r0, #8]!", init={0: D}, mem={0: 0x11111111, 4: 0x22222222},
     exp={2: 0x11111111, 3: 0x22222222, 4: 0x11111111, 5: 0x22222222, 0: D + 8}, memexp={8: 0x11111111, 12: 0x22222222})
for name, mode in [("ia", "ia"), ("ib", "ib"), ("da", "da"), ("db", "db")]:
    start = {"ia": D + 0x20, "ib": D + 0x20, "da": D + 0x20, "db": D + 0x20}[mode]
    off = {"ia": 0, "ib": 4, "da": -8, "db": -12}[mode]  # endereço do primeiro registrador (3 registradores: 12 bytes)
    wb = start + (12 if mode in ("ia", "ib") else -12)
    base = start + off - D
    case("stm_ldm_" + name, "stm%s r0!, {r1, r2, r3}\nmov r1, #0\nmov r2, #0\nmov r3, #0\nmov r0, r4\nldm%s r0!, {r5, r6, r7}" % (mode, mode),
         init={0: start, 1: 0x111, 2: 0x222, 3: 0x333, 4: start}, exp={5: 0x111, 6: 0x222, 7: 0x333, 0: wb},
         memexp={base: 0x111, base + 4: 0x222, base + 8: 0x333})
case("push_pop", "push {r0, r1, lr}\nmov r0, #0\nmov r1, #0\npop {r2, r3, r4}", init={0: 0xA0, 1: 0xB0, 14: 0xC0}, exp={2: 0xA0, 3: 0xB0, 4: 0xC0})
case("swp", "swp r2, r1, [r0]\nswpb r3, r4, [r0]", init={0: D, 1: 0x11223344, 4: 0xAB}, mem={0: 0xDDCCBBAA}, exp={2: 0xDDCCBBAA, 3: 0x44},
     memexp={0: 0x112233AB})
case("ldrex_strex", "ldrex r1, [r0]\nadd r1, r1, #1\nstrex r2, r1, [r0]\nstrex r3, r1, [r0]", init={0: D}, mem={0: 41}, exp={1: 42, 2: 0, 3: 1}, memexp={0: 42})
case("clrex", "ldrex r1, [r0]\nclrex\nstrex r2, r1, [r0]", init={0: D}, mem={0: 5}, exp={2: 1})
case("ldrexb_h_d", "ldrexb r1, [r0]\nstrexb r2, r1, [r0]\nldrexh r3, [r8]\nstrexh r4, r3, [r8]\nldrexd r6, [r9]\nstrexd r5, r6, [r9]",
     init={0: D, 8: D + 4, 9: D + 8}, mem={0: 0x7F, 4: 0x1234, 8: 0xAAAA, 12: 0xBBBB}, exp={1: 0x7F, 2: 0, 3: 0x1234, 4: 0, 6: 0xAAAA, 7: 0xBBBB, 5: 0})
case("ldr_pc_literal", "ldr r0, [pc, #0]\nb end\n.word 0xCAFEBABE\nend: nop", exp={0: 0xCAFEBABE})
case("ldm_with_pc", "ldm r0, {r1, pc}\nmov r2, #99\nb done\nnop\nmov r2, #5\ndone: nop", init={0: D}, mem={0: 7, 4: CODE + 0x10}, exp={1: 7, 2: 5})

# ------------------------------------------------------------------ desvios
case("bl_bx_lr", "bl sub\nmov r2, #2\nb done\nsub: mov r1, #1\nbx lr\ndone: nop", exp={1: 1, 2: 2, 14: CODE + 4})
case("blx_reg", "adr r0, sub\nblx r0\nmov r2, #2\nb done\nsub: mov r1, #1\nbx lr\ndone: nop", exp={1: 1, 2: 2})
case("conditional_branch", "cmp r0, r1\nbne skip\nmov r2, #1\nskip: mov r3, #2", init={0: 5, 1: 5}, exp={2: 1, 3: 2})
case("loop_sum", "mov r1, #0\nloop: add r1, r1, r0\nsubs r0, r0, #1\nbne loop", init={0: 100}, exp={1: 5050, 0: 0})
case("cp15_tls_dmb", "mrc p15, 0, r0, c13, c0, 3\ndmb\ndsb\nisb\nmov r1, #7", exp={1: 7, 0: "TLS"})

# ------------------------------------------------------------------ interworking e Thumb
case("arm_thumb_interwork", None, segs=[(CODE, False, "ldr r0, =0x00200101\nblx r0\nmov r2, #4\nsvc #9"),
                                        (CODE + 0x100, True, "movs r1, #11\nadds r1, r1, #1\nbx lr")], exp={1: 12, 2: 4})
case("thumb_alu_flags", "movs r0, #200\nadds r1, r0, r0\nmovs r2, #0\nsubs r2, r2, #1\ncmp r1, #144\nbeq ok\nmovs r3, #1\nok: movs r4, #4", thumb=True,
     exp={0: 200, 1: 400, 2: M, 3: 1, 4: 4})
case("thumb_shift_ops", "movs r0, #1\nlsls r1, r0, #31\nlsrs r2, r1, #31\nasrs r3, r1, #31\nmovs r4, #36\nrors r1, r4\nmovs r5, #0\nnegs r5, r5", thumb=True,
     exp={1: 0x08000000, 2: 1, 3: M, 5: 0}, flags=(0, 1, 1, 0))
case("thumb_alu_ops", "movs r0, #0xF0\nmovs r1, #0x3C\nmov r2, r0\nands r2, r1\nmov r3, r0\neors r3, r1\nmov r4, r0\norrs r4, r1\nmov r5, r0\nbics r5, r1\nmvns r6, r1\nmov r7, r0\nmuls r7, r1", thumb=True,
     exp={2: 0x30, 3: 0xCC, 4: 0xFC, 5: 0xC0, 6: (~0x3C) & M, 7: 0xF0 * 0x3C})
case("thumb_adc_sbc", "movs r0, #0\nmvns r0, r0\nmovs r1, #1\nadds r2, r0, r1\nmovs r3, #5\nmovs r4, #6\nadcs r3, r4\nmovs r5, #10\nmovs r6, #3\nsbcs r5, r6", thumb=True,
     exp={2: 0, 3: 12, 5: 6}, flags=(0, 0, 1, 0))
case("thumb_hireg", "movs r0, #5\nmov r8, r0\nadd r8, r8\nmov r1, r8\nmov r2, sp\nadd r0, sp\ncmp r8, r1", thumb=True, exp={1: 10, 0: 5 + 0x10000000}, flags=(0, 1, 1, 0))
case("thumb_ldst", "ldr r1, [r0, #0]\nldr r2, [r0, #4]\nstr r1, [r0, #8]\nmovs r3, #1\nldrb r4, [r0, r3]\nstrb r4, [r0, #12]\nldrh r5, [r0, #4]\nstrh r5, [r0, #14]\nmovs r6, #0\nldrsb r6, [r0, r6]\nmovs r7, #4\nldrsh r7, [r0, r7]",
     thumb=True, init={0: D}, mem={0: 0x800000FF, 4: 0x1234F5A5}, exp={1: 0x800000FF, 2: 0x1234F5A5, 4: 0, 5: 0xF5A5, 6: M & s8(0xFF), 7: s16(0xF5A5) & M},
     memexp={8: 0x800000FF, 12: 0xF5A50000})
case("thumb_sp_rel", "ldr r0, =0x5A5A5A5A\nadd r1, sp, #8\nsub sp, #16\nadd sp, #8\nldr r3, [sp, #0]", thumb=True,
     exp={0: 0x5A5A5A5A, 1: 0x10000008, 13: 0x10000000 - 8, 3: 0})
case("thumb_ldr_literal_misaligned", "movs r1, #1\nldr r0, =0x5A5A5A5A\nmovs r2, #2", thumb=True, exp={0: 0x5A5A5A5A, 1: 1, 2: 2})
case("thumb_push_pop_ldm_stm", "movs r0, #1\nmovs r1, #2\npush {r0, r1}\nmovs r0, #0\nmovs r1, #0\npop {r2, r3}\nldr r4, =0x00300000\nstmia r4!, {r2, r3}\nldmia r4!, {r5, r6}",
     thumb=True, mem={8: 0x77, 12: 0x88}, exp={2: 1, 3: 2, 4: D + 16, 5: 0x77, 6: 0x88}, memexp={0: 1, 4: 2})
case("pc_as_first_operand_with_register_shift", "mov r1, #0\nadd r3, pc, r0, lsl r1", init={0: 1}, exp={3: CODE + 4 + 12 + 1})
case("ldm_pc_with_thumb_address", None, segs=[(CODE, False, "ldm r0, {r1, pc}\nsvc #9"), (CODE + 0x100, True, "movs r2, #9\nsvc #9")],
     init={0: D}, mem={0: 7, 4: CODE + 0x101}, exp={1: 7, 2: 9})
case("thumb_bl_forward_8k", None, segs=[(CODE, True, "bl 0x00202000\nmovs r2, #3\nsvc #9"), (0x00202000, True, "movs r1, #7\nbx lr")], exp={1: 7, 2: 3})
case("thumb_bl_backward_8k", None, segs=[(0x00202000, True, "bl 0x00200100\nmovs r2, #4\nsvc #9"), (0x00200100, True, "movs r1, #8\nbx lr")], exp={1: 8, 2: 4})
case("thumb_branches", "movs r0, #0\nbeq a\nmovs r1, #1\na: bl f\nmovs r3, #3\nb done\nf: movs r2, #2\nbx lr\ndone: nop", thumb=True, exp={0: 0, 2: 2, 3: 3})
case("thumb_ext_rev", "movs r0, #0x80\nsxtb r1, r0\nuxtb r2, r0\nsxth r3, r0\nuxth r4, r0\nrev r5, r0\nrev16 r6, r0\nrevsh r7, r0", thumb=True,
     exp={1: s8(0x80) & M, 2: 0x80, 3: 0x80, 4: 0x80, 5: 0x80000000, 6: 0x8000, 7: s16(0x8000) & M})

# ------------------------------------------------------------------ VFP
def fp32(x):
    return fl(x)


case("vfp_add_sub_mul_div_f32", "vadd.f32 s2, s0, s1\nvsub.f32 s3, s0, s1\nvmul.f32 s4, s0, s1\nvdiv.f32 s5, s0, s1\nvsqrt.f32 s6, s0\nvabs.f32 s7, s8\nvneg.f32 s9, s0",
     s_init={0: fp32(9.0), 1: fp32(2.0), 8: fp32(-3.5)},
     s_exp={2: fp32(11.0), 3: fp32(7.0), 4: fp32(18.0), 5: fp32(4.5), 6: fp32(3.0), 7: fp32(3.5), 9: fp32(-9.0)})
case("vfp_fma_family", "vmla.f32 s2, s0, s1\nvmls.f32 s5, s0, s1\nvnmla.f32 s8, s0, s1\nvnmls.f32 s11, s0, s1\nvnmul.f32 s14, s0, s1",
     s_init={0: fp32(3.0), 1: fp32(4.0), 2: fp32(10.0), 5: fp32(10.0), 8: fp32(10.0), 11: fp32(10.0)},
     s_exp={2: fp32(22.0), 5: fp32(-2.0), 8: fp32(-22.0), 11: fp32(2.0), 14: fp32(-12.0)})
case("vfp_double_ops", "vadd.f64 d2, d0, d1\nvmul.f64 d3, d0, d1\nvdiv.f64 d4, d0, d1\nvsqrt.f64 d5, d0\nvcvt.f32.f64 s12, d1\nvcvt.f64.f32 d7, s12",
     s_init={0: dbits(2.0) & M, 1: dbits(2.0) >> 32, 2: dbits(0.5) & M, 3: dbits(0.5) >> 32},
     s_exp={4: dbits(2.5) & M, 5: dbits(2.5) >> 32, 6: dbits(1.0) & M, 7: dbits(1.0) >> 32, 8: dbits(4.0) & M, 9: dbits(4.0) >> 32,
            10: dbits(math.sqrt(2.0)) & M, 11: dbits(math.sqrt(2.0)) >> 32, 12: fp32(0.5), 14: dbits(0.5) & M, 15: dbits(0.5) >> 32})
case("vfp_vmov_imm", "vmov.f32 s0, #1.0\nvmov.f32 s1, #-2.5\nvmov.f64 d1, #0.5", s_exp={0: fp32(1.0), 1: fp32(-2.5), 2: dbits(0.5) & M, 3: dbits(0.5) >> 32})
case("vfp_vmov_core", "vmov s0, r0\nvmov r1, s0\nvmov s2, s3, r2, r3\nvmov r4, r5, s2, s3\nvmov.32 d4[0], r6\nvmov.32 d4[1], r7\nvmov.32 r8, d4[1]",
     init={0: 0xDEADBEEF, 2: 1, 3: 2, 6: 0xAAAA, 7: 0xBBBB}, exp={1: 0xDEADBEEF, 4: 1, 5: 2, 8: 0xBBBB}, s_exp={0: 0xDEADBEEF, 2: 1, 3: 2, 8: 0xAAAA, 9: 0xBBBB})
for name, a, b in [("lt", 1.0, 2.0), ("gt", 3.0, 2.0), ("eq", 2.0, 2.0), ("un", float("nan"), 1.0)]:
    nz = {"lt": 0b1000, "gt": 0b0010, "eq": 0b0110, "un": 0b0011}[name]
    case("vfp_vcmp_" + name, "vcmp.f32 s0, s1\nvmrs APSR_nzcv, fpscr", s_init={0: fp32(a) if a == a else 0x7FC00000, 1: fp32(b)}, flags=((nz >> 3) & 1, (nz >> 2) & 1, (nz >> 1) & 1, nz & 1))
case("vfp_vcmp_zero", "vcmp.f32 s0, #0\nvmrs APSR_nzcv, fpscr", s_init={0: fp32(0.0)}, flags=(0, 1, 1, 0))
for v in (3.7, -3.7, 2.5, 1e10, -1e10, 0.0):
    to = max(-(1 << 31), min((1 << 31) - 1, int(v)))
    nearest = round(v)  # Python arredonda 2.5 para 2: ARM (par mais próximo) também
    nearest = max(-(1 << 31), min((1 << 31) - 1, nearest))
    case("vfp_vcvt_to_int_%s" % str(v).replace(".", "p").replace("-", "m"), "vcvt.s32.f32 s2, s0\nvcvtr.s32.f32 s3, s0",
         s_init={0: fp32(v)}, s_exp={2: to & M, 3: nearest & M})
case("vfp_vcvt_to_uint", "vcvt.u32.f32 s2, s0\nvcvt.u32.f32 s3, s1", s_init={0: fp32(-5.0), 1: fp32(3e9)}, s_exp={2: 0, 3: 3000000000})
case("vfp_vcvt_from_int", "vcvt.f32.s32 s2, s0\nvcvt.f32.u32 s3, s1\nvcvt.f64.s32 d3, s0", s_init={0: (-7) & M, 1: 4000000000},
     s_exp={2: fp32(-7.0), 3: fp32(4000000000.0), 6: dbits(-7.0) & M, 7: dbits(-7.0) >> 32})
case("vfp_vcvt_nan_to_int", "vcvt.s32.f32 s2, s0", s_init={0: 0x7FC00000}, s_exp={2: 0})
case("vfp_vldr_vstr", "vldr s0, [r0, #4]\nvstr s0, [r0, #8]\nvldr d1, [r0, #16]\nvldr s5, [r0]", init={0: D}, mem={0: fp32(1.5), 4: fp32(2.5), 16: dbits(6.25) & M, 20: dbits(6.25) >> 32},
     s_exp={0: fp32(2.5), 2: dbits(6.25) & M, 3: dbits(6.25) >> 32, 5: fp32(1.5)}, memexp={8: fp32(2.5)})
case("vfp_vldm_vstm", "vstmia r0!, {s0-s2}\nvldmia r0!, {s4-s5}\nvstmdb r0!, {s0-s1}\nvpush {d1}\nvpop {d6}", init={0: D}, mem={12: fp32(7.0), 16: fp32(8.0)},
     s_init={0: fp32(1.0), 1: fp32(2.0), 2: fp32(3.0)}, exp={0: D + 12, 13: 0x10000000},
     s_exp={4: fp32(7.0), 5: fp32(8.0), 12: fp32(3.0), 13: 0}, memexp={0: fp32(1.0), 4: fp32(2.0), 8: fp32(3.0), 12: fp32(1.0), 16: fp32(2.0)})
case("vfp_vmrs_vmsr", "vmsr fpscr, r0\nvmrs r1, fpscr", init={0: 0x03C00000}, exp={1: 0x03C00000})
case("vfp_round_up", "vmsr fpscr, r0\nvdiv.f32 s2, s0, s1", init={0: 1 << 22}, s_init={0: fp32(1.0), 1: fp32(3.0)}, s_exp={2: round_single(Fraction(1, 3), "up")})
case("vfp_round_down", "vmsr fpscr, r0\nvdiv.f32 s2, s0, s1", init={0: 2 << 22}, s_init={0: fp32(1.0), 1: fp32(3.0)}, s_exp={2: round_single(Fraction(1, 3), "down")})
case("vfp_round_zero", "vmsr fpscr, r0\nvdiv.f32 s2, s0, s1\nvmul.f32 s3, s4, s5", init={0: 3 << 22}, s_init={0: fp32(1.0), 1: fp32(3.0), 4: fp32(-1.0), 5: fp32(3.0)},
     s_exp={2: round_single(Fraction(1, 3), "zero"), 3: fp32(-3.0)})
case("vfp_round_nearest", "vdiv.f32 s2, s0, s1", s_init={0: fp32(1.0), 1: fp32(3.0)}, s_exp={2: round_single(Fraction(1, 3), "nearest")})
case("vfp_round_up_negative", "vmsr fpscr, r0\nvdiv.f32 s2, s0, s1", init={0: 1 << 22}, s_init={0: fp32(-1.0), 1: fp32(3.0)}, s_exp={2: round_single(Fraction(-1, 3), "up")})
case("vfp_flush_to_zero", "vmsr fpscr, r0\nvmul.f32 s2, s0, s1", init={0: 1 << 24}, s_init={0: 0x00800000, 1: fp32(0.25)}, s_exp={2: 0})
case("vfp_default_nan", "vmsr fpscr, r0\nvadd.f32 s2, s0, s1", init={0: 1 << 25}, s_init={0: 0x7FA00001, 1: fp32(1.0)}, s_exp={2: 0x7FC00000})
case("vfp_new_nan_is_default", "vsub.f32 s2, s0, s1", s_init={0: 0x7F800000, 1: 0x7F800000}, s_exp={2: 0x7FC00000})
case("vfp_vector_add", "vmov r0, s0\nvmrs r1, fpscr\norr r1, r1, #0x00020000\nvmsr fpscr, r1\nvadd.f32 s8, s16, s24",
     s_init={16: fp32(1.0), 17: fp32(2.0), 18: fp32(3.0), 24: fp32(10.0), 25: fp32(20.0), 26: fp32(30.0)}, s_exp={8: fp32(11.0), 9: fp32(22.0), 10: fp32(33.0)})
case("vfp_vector_scalar_src", "vmrs r1, fpscr\norr r1, r1, #0x00030000\nvmsr fpscr, r1\nvmul.f32 s8, s16, s2",
     s_init={16: fp32(1.0), 17: fp32(2.0), 18: fp32(3.0), 19: fp32(4.0), 2: fp32(2.0)}, s_exp={8: fp32(2.0), 9: fp32(4.0), 10: fp32(6.0), 11: fp32(8.0)})
case("vfp_vector_stride2", "vmrs r1, fpscr\norr r1, r1, #0x00310000\nvmsr fpscr, r1\nvadd.f32 s8, s16, s24",
     s_init={16: fp32(1.0), 18: fp32(2.0), 24: fp32(10.0), 26: fp32(20.0)}, s_exp={8: fp32(11.0), 10: fp32(22.0)})


# ------------------------------------------------------------------ kernel e IPC (rodam como processos completos; os handles saem da tabela na ordem de criação: 0x1001, 0x1002...)
CREATE_THREAD = "mov r0, #0x30\nadr r1, thr\nldr r2, =0x1234\nadd r3, r5, #0x800\nmvn r4, #1\nsvc #8\n"
case("k_thread_join", "ldr r5, =0x00300000\n" + CREATE_THREAD + "mov r0, r1\nmvn r2, #0\nmvn r3, #0\nsvc #0x24\nstr r0, [r5, #4]\nsvc #9\n"
     "thr: ldr r5, =0x00300000\nstr r0, [r5]\nsvc #9", mem={4: 0xFFFF}, memexp={0: 0x1234, 4: 0})
case("k_event_wakes_waiter", "ldr r5, =0x00300000\nmov r1, #0\nsvc #0x17\nstr r1, [r5, #0x10]\nmov r0, #0x30\nadr r1, thr\nmov r2, #0\nadd r3, r5, #0x800\nmvn r4, #1\nsvc #8\n"
     "ldr r0, [r5, #0x10]\nmvn r2, #0\nmvn r3, #0\nsvc #0x24\nstr r0, [r5, #4]\nmov r0, #2\nstr r0, [r5, #8]\nsvc #9\n"
     "thr: ldr r5, =0x00300000\nmov r0, #1\nstr r0, [r5]\nldr r0, [r5, #0x10]\nsvc #0x18\nsvc #9", mem={4: 0xFFFF}, memexp={0: 1, 4: 0, 8: 2, 0x10: 0x1001})
case("k_wait_timeout", "ldr r5, =0x00300000\nmov r1, #0\nsvc #0x17\nmov r0, r1\nldr r2, =1000000\nmov r3, #0\nsvc #0x24\nstr r0, [r5]\nsvc #9", memexp={0: 0x09401BFE})
case("k_wait_invalid_handle", "ldr r5, =0x00300000\nldr r0, =0x7777\nmov r2, #0\nmov r3, #0\nsvc #0x24\nstr r0, [r5]\nsvc #9", memexp={0: 0xD8E007F7})
case("k_semaphore", "ldr r5, =0x00300000\nmov r1, #0\nmov r2, #2\nsvc #0x15\nstr r1, [r5, #0x10]\nmov r0, #0x30\nadr r1, thr\nmov r2, #0\nadd r3, r5, #0x800\nmvn r4, #1\nsvc #8\n"
     "ldr r0, [r5, #0x10]\nmvn r2, #0\nmvn r3, #0\nsvc #0x24\nstr r0, [r5]\nldr r0, [r5, #0x10]\nmvn r2, #0\nmvn r3, #0\nsvc #0x24\nstr r0, [r5, #4]\n"
     "ldr r0, [r5, #0x10]\nmov r2, #0\nmov r3, #0\nsvc #0x24\nstr r0, [r5, #8]\nsvc #9\n"
     "thr: ldr r5, =0x00300000\nldr r1, [r5, #0x10]\nmov r2, #2\nsvc #0x16\nsvc #9", mem={0: 0xFFFF, 4: 0xFFFF, 8: 0xFFFF}, memexp={0: 0, 4: 0, 8: 0x09401BFE})
case("k_mutex", "ldr r5, =0x00300000\nmov r1, #1\nsvc #0x13\nstr r1, [r5, #0x10]\nmov r0, #0x30\nadr r1, thr\nmov r2, #0\nadd r3, r5, #0x800\nmvn r4, #1\nsvc #8\n"
     "mov r0, #1\nmov r1, #0\nsvc #0x0A\nmov r0, #1\nstr r0, [r5]\nldr r0, [r5, #0x10]\nsvc #0x14\nstr r0, [r5, #4]\nmov r0, #1\nmov r1, #0\nsvc #0x0A\nldr r0, [r5, #0x10]\nmov r2, #0\nmov r3, #0\nsvc #0x24\nstr r0, [r5, #0xC]\nsvc #9\n"
     "thr: ldr r5, =0x00300000\nldr r0, [r5, #0x10]\nmvn r2, #0\nmvn r3, #0\nsvc #0x24\nldr r1, [r5]\nstr r1, [r5, #8]\nldr r0, =5000000\nmov r1, #0\nsvc #0x0A\nsvc #9",
     memexp={0: 1, 4: 0, 8: 1, 0xC: 0x09401BFE})
case("k_mutex_released_on_thread_exit", "ldr r5, =0x00300000\nmov r1, #0\nsvc #0x13\nstr r1, [r5, #0x10]\nmov r0, #0x30\nadr r1, thr\nmov r2, #0\nadd r3, r5, #0x800\nmvn r4, #1\nsvc #8\n"
     "mov r6, r1\nmov r0, r6\nmvn r2, #0\nmvn r3, #0\nsvc #0x24\nldr r0, [r5, #0x10]\nmov r2, #0\nmov r3, #0\nsvc #0x24\nstr r0, [r5]\nsvc #9\n"
     "thr: ldr r5, =0x00300000\nldr r0, [r5, #0x10]\nmvn r2, #0\nmvn r3, #0\nsvc #0x24\nsvc #9", memexp={0: 0})
case("k_arbiter_equal_does_not_wait", "ldr r5, =0x00300000\nsvc #0x21\nmov r0, r1\nadd r1, r5, #0x20\nmov r2, #1\nmov r3, #1\nmov r4, #0\nmov r5, #0\nsvc #0x22\nldr r5, =0x00300000\nstr r0, [r5]\nmov r0, #99\nstr r0, [r5, #4]\nsvc #9",
     mem={0x20: 1}, memexp={0: 0, 4: 99})
case("k_wait_handle_zero", "ldr r5, =0x00300000\nmov r0, #0\nmov r2, #0\nmov r3, #0\nsvc #0x24\nstr r0, [r5]\nsvc #9", memexp={0: 0xD8E007F7})
case("k_srv_name_prefix_is_not_the_service", "ldr r5, =0x00300000\nadd r1, r5, #0x40\nsvc #0x2D\nmov r6, r1\nmrc p15, 0, r8, c13, c0, 3\nldr r0, =0x00050100\nstr r0, [r8, #0x80]\n"
     "ldr r0, =0x3A545041\nstr r0, [r8, #0x84]\nmov r0, #0x58\nstr r0, [r8, #0x88]\nmov r0, #5\nstr r0, [r8, #0x8C]\nmov r0, #0\nstr r0, [r8, #0x90]\nmov r0, r6\nsvc #0x32\nldr r0, [r8, #0x84]\nstr r0, [r5]\nsvc #9",
     mem={0x40: 0x3A767273}, memexp={0: 0xD8E06406})
case("k_arbiter", "ldr r5, =0x00300000\nsvc #0x21\nstr r1, [r5, #0x10]\nmov r0, #0x30\nadr r1, thr\nmov r2, #0\nadd r3, r5, #0x800\nmvn r4, #1\nsvc #8\n"
     "ldr r0, [r5, #0x10]\nadd r1, r5, #0x20\nmov r2, #1\nmov r3, #1\nmov r4, #0\nmov r5, #0\nsvc #0x22\nldr r5, =0x00300000\nldr r1, [r5, #0x20]\nstr r1, [r5, #4]\nstr r0, [r5]\nsvc #9\n"
     "thr: ldr r5, =0x00300000\nmov r0, #7\nstr r0, [r5, #0x20]\nldr r0, [r5, #0x10]\nadd r1, r5, #0x20\nmov r2, #0\nmov r3, #1\nsvc #0x22\nsvc #9",
     memexp={0: 0, 4: 7})
case("k_sleep_timing", "svc #0x28\nmov r6, r0\nldr r0, =10000000\nmov r1, #0\nsvc #0x0A\nsvc #0x28\nsub r7, r0, r6\nmov r5, #0\nldr r2, =2681118\ncmp r7, r2\nblo done\n"
     "ldr r2, =2700000\ncmp r7, r2\nmovlo r5, #1\ndone: nop", exp={5: 1})
case("k_timer", "svc #0x28\nmov r6, r0\nmov r1, #0\nsvc #0x1A\nmov r9, r1\nmov r0, r9\nmov r1, #0\nldr r2, =5000000\nmov r3, #0\nmov r4, #0\nsvc #0x1B\n"
     "mov r0, r9\nmvn r2, #0\nmvn r3, #0\nsvc #0x24\nmov r8, r0\nsvc #0x28\nsub r7, r0, r6\nmov r5, #0\nldr r2, =1340559\ncmp r7, r2\nblo done\n"
     "ldr r2, =1360000\ncmp r7, r2\nmovlo r5, #1\ndone: nop", exp={5: 1, 8: 0})
case("k_control_memory", "ldr r5, =0x00300000\nmov r0, #3\nldr r1, =0x08000000\nmov r2, #0\nldr r3, =0x2000\nmov r4, #3\nsvc #1\nstr r0, [r5]\nstr r1, [r5, #4]\n"
     "ldr r6, =0x08001000\nmov r7, #0x55\nstr r7, [r6, #0xFFC]\nldr r8, [r6, #0xFFC]\nstr r8, [r5, #8]\n"
     "mov r0, #3\nldr r1, =0x08001000\nmov r2, #0\nldr r3, =0x1000\nmov r4, #3\nsvc #1\nstr r0, [r5, #0xC]\n"
     "mov r0, #1\nldr r1, =0x08000000\nmov r2, #0\nldr r3, =0x2000\nmov r4, #0\nsvc #1\nstr r0, [r5, #0x10]\n"
     "mov r0, #3\nldr r1, =0x14000000\nmov r2, #0\nldr r3, =0x1000\nmov r4, #3\norr r0, r0, #0x10000\nsvc #1\nstr r0, [r5, #0x14]\nstr r1, [r5, #0x18]\nsvc #9",
     memexp={0: 0, 4: 0x08000000, 8: 0x55, 0xC: 0xE0A01BF5, 0x10: 0, 0x14: 0})
case("k_srv_ipc", "ldr r5, =0x00300000\nadd r1, r5, #0x40\nsvc #0x2D\nstr r0, [r5]\nmov r6, r1\nmrc p15, 0, r8, c13, c0, 3\n"
     "ldr r0, =0x00010002\nstr r0, [r8, #0x80]\nmov r0, #0x20\nstr r0, [r8, #0x84]\nmov r0, #0\nstr r0, [r8, #0x88]\nmov r0, r6\nsvc #0x32\nldr r0, [r8, #0x84]\nstr r0, [r5, #4]\n"
     "ldr r0, =0x00050100\nstr r0, [r8, #0x80]\nldr r0, =0x3A545041\nstr r0, [r8, #0x84]\nmov r0, #0x55\nstr r0, [r8, #0x88]\nmov r0, #5\nstr r0, [r8, #0x8C]\nmov r0, #0\nstr r0, [r8, #0x90]\nmov r0, r6\nsvc #0x32\n"
     "ldr r0, [r8, #0x84]\nstr r0, [r5, #8]\nldr r0, [r8, #0x8C]\nstr r0, [r5, #0xC]\nldr r0, [r8, #0x80]\nstr r0, [r5, #0x14]\n"
     "ldr r0, =0x00050100\nstr r0, [r8, #0x80]\nldr r0, =0x3A7A7A7A\nstr r0, [r8, #0x84]\nmov r0, #0\nstr r0, [r8, #0x88]\nmov r0, #4\nstr r0, [r8, #0x8C]\nmov r0, #0\nstr r0, [r8, #0x90]\nmov r0, r6\nsvc #0x32\n"
     "ldr r0, [r8, #0x84]\nstr r0, [r5, #0x10]\nsvc #9", mem={0x40: 0x3A767273}, memexp={0: 0, 4: 0, 8: 0, 0xC: 0x1002, 0x10: 0xD8E06406, 0x14: 0x00050042})
case("bench_loop", "ldr r5, =0x00300000\nloop: ldr r1, [r5]\nadd r1, r1, r2\neor r2, r2, r1\nstr r1, [r5]\nsubs r0, r0, #1\nbne loop", init={0: 3000000}, exp={0: 0})
# QueryMemory (que devolve r1 a r5: o r5 é recarregado) devolve a base, o tamanho e a permissão da faixa de páginas com o mesmo estado (o estado 3 é "mapeada")
case("k_query_memory", "ldr r2, =0x00300000\nsvc #2", exp={0: 0, 1: 0x00300000, 2: 0x2000, 3: 3, 4: 3, 5: 0})
case("k_query_memory_unmapped", "ldr r2, =0x00500000\nsvc #2", exp={0: 0, 3: 0, 4: 0, 5: 0})
# ControlMemory: MAP espelha uma página de outro endereço (a mesma memória), PROTECT muda a permissão, UNMAP solta o espelho, e os erros
case("k_control_memory_map_protect",
     "ldr r5, =0x00300000\nmov r0, #3\nldr r1, =0x08000000\nmov r2, #0\nldr r3, =0x2000\nmov r4, #3\nsvc #1\n"
     "ldr r6, =0x08000000\nmov r7, #0x77\nstr r7, [r6]\n"
     "mov r0, #4\nldr r1, =0x09000000\nldr r2, =0x08000000\nldr r3, =0x1000\nmov r4, #3\nsvc #1\nstr r0, [r5]\n"
     "ldr r6, =0x09000000\nldr r8, [r6]\nstr r8, [r5, #4]\nmov r7, #0x99\nstr r7, [r6, #4]\n"
     "ldr r6, =0x08000000\nldr r8, [r6, #4]\nstr r8, [r5, #8]\n"
     "mov r0, #4\nldr r1, =0x0A000000\nldr r2, =0x0B000000\nldr r3, =0x1000\nmov r4, #3\nsvc #1\nstr r0, [r5, #0xC]\n"
     "mov r0, #6\nldr r1, =0x08000000\nmov r2, #0\nldr r3, =0x1000\nmov r4, #1\nsvc #1\nstr r0, [r5, #0x10]\n"
     "ldr r2, =0x08000000\nsvc #2\nldr r5, =0x00300000\nstr r3, [r5, #0x14]\nstr r4, [r5, #0x18]\n"
     "mov r0, #5\nldr r1, =0x09000000\nmov r2, #0\nldr r3, =0x1000\nmov r4, #0\nsvc #1\nstr r0, [r5, #0x1C]\n"
     "ldr r2, =0x09000000\nsvc #2\nldr r5, =0x00300000\nstr r3, [r5, #0x20]\n"
     "mov r0, #2\nmov r1, #0\nmov r2, #0\nmov r3, #0\nmov r4, #0\nsvc #1\nstr r0, [r5, #0x24]\n"
     "mov r0, #3\nldr r1, =0x08002001\nmov r2, #0\nldr r3, =0x1000\nmov r4, #3\nsvc #1\nstr r0, [r5, #0x28]\nsvc #9",
     memexp={0: 0, 4: 0x77, 8: 0x99, 0xC: 0xE0A01BF5, 0x10: 0, 0x14: 1, 0x18: 3, 0x1C: 0, 0x20: 0, 0x24: 0xE0E01BED, 0x28: 0xE0E01BF5})
# blocos de memória: criado já mapeado, desmapeado, mapeado de novo em outro endereço (a mesma memória), criado sem endereço, handle inválido
# (a ABI do kernel do svcCreateMemoryBlock: r0 = permissão dos outros, r1 = endereço, r2 = tamanho, r3 = permissão do processo; o handle volta em r1)
case("k_memory_block",
     "ldr r5, =0x00300000\nmov r0, #3\nldr r1, =0x0A000000\nmov r2, #0x1000\nmov r3, #3\nsvc #0x1E\nmov r6, r1\nstr r0, [r5]\n"
     "ldr r7, =0x0A000000\nldr r8, =0x1234\nstr r8, [r7]\nldr r9, [r7]\nstr r9, [r5, #4]\n"
     "mov r0, r6\nldr r1, =0x0A000000\nsvc #0x20\nstr r0, [r5, #8]\n"
     "ldr r2, =0x0A000000\nsvc #2\nldr r5, =0x00300000\nstr r3, [r5, #0xC]\n"
     "mov r0, r6\nldr r1, =0x0B000000\nmov r2, #3\nsvc #0x1F\nstr r0, [r5, #0x10]\n"
     "ldr r7, =0x0B000000\nldr r9, [r7]\nstr r9, [r5, #0x14]\n"
     "mov r0, #3\nmov r1, #0\nmov r2, #0x2000\nmov r3, #3\nsvc #0x1E\nstr r0, [r5, #0x18]\n"
     "ldr r0, =0x7777\nmov r1, #0\nsvc #0x20\nstr r0, [r5, #0x1C]\nsvc #9",
     memexp={0: 0, 4: 0x1234, 8: 0, 0xC: 0, 0x10: 0, 0x14: 0x1234, 0x18: 0, 0x1C: 0xD8E007F7})
# CancelTimer e ClearTimer: o timer cancelado não dispara; handle inválido nos dois
case("k_timer_cancel_clear",
     "ldr r5, =0x00300000\nmov r1, #1\nsvc #0x1A\nmov r6, r1\nmov r0, r6\nmov r1, #0\nldr r2, =5000000\nmov r3, #0\nmov r4, #0\nsvc #0x1B\n"
     "mov r0, r6\nsvc #0x1C\nstr r0, [r5]\nmov r0, r6\nldr r2, =10000000\nmov r3, #0\nsvc #0x24\nstr r0, [r5, #4]\n"
     "mov r0, r6\nmov r1, #0\nldr r2, =1000000\nmov r3, #0\nmov r4, #0\nsvc #0x1B\nmov r0, r6\nmvn r2, #0\nmvn r3, #0\nsvc #0x24\nstr r0, [r5, #8]\n"
     "mov r0, r6\nsvc #0x1D\nstr r0, [r5, #0xC]\nmov r0, r6\nmov r2, #0\nmov r3, #0\nsvc #0x24\nstr r0, [r5, #0x10]\n"
     "ldr r0, =0x7777\nsvc #0x1C\nstr r0, [r5, #0x14]\nldr r0, =0x7777\nsvc #0x1D\nstr r0, [r5, #0x18]\nsvc #9",
     mem={4: M, 8: M, 0x10: M}, memexp={0: 0, 4: 0x09401BFE, 8: 0, 0xC: 0, 0x10: 0x09401BFE, 0x14: 0xD8E007F7, 0x18: 0xD8E007F7})
# prioridade, núcleo e número do processador
case("k_thread_info",
     "ldr r5, =0x00300000\n" + CREATE_THREAD + "mov r6, r1\nmov r0, #0\nmov r1, r6\nsvc #0x0B\nstr r1, [r5]\n"
     "mov r0, r6\nmov r1, #0x20\nsvc #0x0C\nstr r0, [r5, #4]\nmov r0, #0\nmov r1, r6\nsvc #0x0B\nstr r1, [r5, #8]\n"
     "mov r0, #0\nmov r1, r6\nsvc #0x0F\nstr r1, [r5, #0xC]\nmov r0, #9\nsvc #0x11\nstr r0, [r5, #0x10]\n"
     "ldr r1, =0x7777\nsvc #0x0B\nstr r0, [r5, #0x14]\nldr r0, =0x7777\nmov r1, #0x20\nsvc #0x0C\nstr r0, [r5, #0x18]\nsvc #9\n"
     "thr: svc #9",
     memexp={0: 0x30, 4: 0, 8: 0x20, 0xC: 0, 0x10: 0, 0x14: 0xD8E007F7, 0x18: 0xD8E007F7})
# informações do sistema e do processo (todas zero), o número do processo
case("k_process_info", "mov r1, #5\nmov r2, #6\nsvc #0x2A\nmov r6, r1\nmov r7, r2\nmov r1, #5\nmov r2, #6\nsvc #0x2B\nmov r8, r1\nmov r9, r2\nmov r1, #5\nsvc #0x35\nmov r10, r1",
     exp={6: 0, 7: 0, 8: 0, 9: 0, 10: 0x20})
# limites de recurso: prioridade, threads, semáforos, tempo de CPU (limite) e a contagem do que existe (atual)
case("k_resource_limit",
     "ldr r5, =0x00300000\nsvc #0x38\nmov r6, r1\nadd r0, r5, #0x80\nmov r1, r6\nadd r2, r5, #0x40\nmov r3, #4\nsvc #0x39\n"
     "mov r1, #1\nsvc #0x17\nmov r1, #0\nsvc #0x1A\nadd r0, r5, #0xC0\nmov r1, r6\nadd r2, r5, #0x60\nmov r3, #5\nsvc #0x3A\nsvc #9",
     mem={0x40: 0, 0x44: 2, 0x48: 5, 0x4C: 9, 0x60: 0, 0x64: 2, 0x68: 3, 0x6C: 6, 0x70: 4,
          0x80: M, 0x84: M, 0x88: M, 0x8C: M, 0x90: M, 0x94: M, 0x98: M, 0x9C: M, 0xC0: M, 0xC4: M, 0xC8: M, 0xCC: M, 0xD0: M, 0xD4: M, 0xD8: M, 0xDC: M, 0xE0: M, 0xE4: M},
     memexp={0x80: 0x18, 0x84: 0, 0x88: 0x20, 0x8C: 0, 0x90: 8, 0x94: 0, 0x98: 0, 0x9C: 0,
             0xC0: 0x18, 0xC4: 0, 0xC8: 1, 0xCC: 0, 0xD0: 1, 0xD4: 0, 0xD8: 1, 0xDC: 0, 0xE0: 0, 0xE4: 0})
# OutputDebugString lê o texto (limitado a 255 bytes) e devolve sucesso
case("k_output_debug_string", "ldr r0, =0x00300000\nmov r1, #3\nsvc #0x3D\nmov r6, r0\nldr r0, =0x00300000\nldr r1, =100000\nsvc #0x3D\nmov r7, r0", mem={0: 0x00616F6C}, exp={6: 0, 7: 0})
case("k_unsupported_svc", "ldr r5, =0x00300000\nsvc #0x7F\nstr r0, [r5]\nsvc #9", memexp={0: 0xD900182F})


# ------------------------------------------------------------------ montagem e emissão
# ------------------------------------------------------------------ lote aleatório (semente fixa): processamento de dados com deslocamento imediato e multiplicações de 64 bits
import random
_rng = random.Random(0x3D5EED)


def shift_imm(v, typ, amt, cin):
    """o deslocador do operando 2 com quantidade imediata, escrito aqui de forma independente do motor: (resultado, carry de saída)"""
    v &= M
    if typ == "lsl":
        return (v, cin) if amt == 0 else ((v << amt) & M, (v >> (32 - amt)) & 1)
    if typ == "lsr":
        return (0, v >> 31) if amt == 32 else (v >> amt, (v >> (amt - 1)) & 1)
    if typ == "asr":
        if amt == 32:
            return (M if v >> 31 else 0), v >> 31
        return (s32(v) >> amt) & M, (v >> (amt - 1)) & 1
    if typ == "ror":
        return ((v >> amt) | (v << (32 - amt))) & M, (v >> (amt - 1)) & 1
    return ((cin << 31) | (v >> 1)) & M, v & 1  # rrx


_SH = ["lsl", "lsr", "asr", "ror", "rrx"]
_OPS = ["adds", "subs", "rsbs", "adcs", "sbcs", "rscs", "ands", "eors", "orrs", "bics", "movs", "mvns", "cmp", "cmn", "tst", "teq"]
_EDGE = [0, 1, M, 0x80000000, 0x7FFFFFFF]
for i in range(240):
    op = _OPS[i % len(_OPS)]
    typ = _rng.choice(_SH)
    amt = {"lsl": _rng.randrange(0, 32), "lsr": _rng.randrange(1, 33), "asr": _rng.randrange(1, 33), "ror": _rng.randrange(1, 32), "rrx": 0}[typ]
    a, b = _rng.getrandbits(32), _rng.getrandbits(32)
    if _rng.random() < 0.25:
        a = _rng.choice(_EDGE)
    if _rng.random() < 0.25:
        b = _rng.choice(_EDGE)
    f = _rng.getrandbits(4)                      # as flags N Z C V de antes
    cin, vi = (f >> 1) & 1, f & 1
    sh, sc = shift_imm(b, typ, amt, cin)
    shtxt = "rrx" if typ == "rrx" else "%s #%d" % (typ, amt)
    if op in ("adds", "adcs"):
        res, flg = add_flags(a, sh, cin if op == "adcs" else 0)
    elif op in ("subs", "sbcs"):
        res, flg = sub_flags(a, sh, cin if op == "sbcs" else 1)
    elif op in ("rsbs", "rscs"):
        res, flg = sub_flags(sh, a, cin if op == "rscs" else 1)
    elif op == "cmp":
        res, flg = sub_flags(a, sh)
    elif op == "cmn":
        res, flg = add_flags(a, sh)
    else:                                         # as lógicas: N e Z do resultado, C do deslocador e V como estava
        res = {"ands": a & sh, "eors": a ^ sh, "orrs": a | sh, "bics": a & ~sh & M, "movs": sh, "mvns": ~sh & M, "tst": a & sh, "teq": a ^ sh}[op]
        flg = ((res >> 31) & 1, int(res == 0), sc, vi)
    if op in ("cmp", "cmn", "tst", "teq"):
        asm, exp = "%s r0, r1, %s" % (op, shtxt), {2: 0x12345678}
    elif op in ("movs", "mvns"):
        asm, exp = "%s r2, r1, %s" % (op, shtxt), {2: res}
    else:
        asm, exp = "%s r2, r0, r1, %s" % (op, shtxt), {2: res}
    case("rnd_dp_%03d_%s" % (i, op), asm, init={0: a, 1: b, 2: 0x12345678}, exp=exp, flags=flg, cpsr_init=f << 28)
for i in range(100):
    op = ["umull", "smull", "umlal", "smlal"][i % 4]
    a, b, lo, hi = (_rng.getrandbits(32) for _ in range(4))
    if _rng.random() < 0.3:
        a = _rng.choice(_EDGE)
    if _rng.random() < 0.3:
        b = _rng.choice(_EDGE)
    acc = (hi << 32) | lo
    r = {"umull": a * b, "smull": s32(a) * s32(b), "umlal": a * b + acc, "smlal": s32(a) * s32(b) + acc}[op] & ((1 << 64) - 1)
    case("rnd_%s_%03d" % (op, i), "%s r2, r3, r0, r1" % op, init={0: a, 1: b, 2: lo, 3: hi}, exp={2: r & M, 3: r >> 32})


# ------------------------------------------------------------------ lote aleatório de VFP (float de 32 bits): + - * / nos quatro modos de arredondamento
def _rf(lo, hi):
    """bits de um float32 normal aleatório com o expoente (sem o viés) entre lo e hi; às vezes uma potência de dois"""
    e = _rng.randrange(lo, hi + 1) + 127
    m = 0 if _rng.random() < 0.15 else _rng.getrandbits(23)
    return (_rng.getrandbits(1) << 31) | (e << 23) | m


_n = 0
while _n < 120:
    op = ["vadd", "vsub", "vmul", "vdiv"][_n % 4]
    lo, hi = (-100, 100) if op in ("vadd", "vsub") else (-60, 60)
    ab, bb = _rf(lo, hi), _rf(lo, hi)
    if op in ("vadd", "vsub") and _rng.random() < 0.3:      # operandos próximos: cancelamento
        bb = (ab & ~(0x7F << 16)) ^ (_rng.getrandbits(7) << 16) ^ (_rng.getrandbits(1) << 31)
    mode = _rng.randrange(4)
    fa, fb = Fraction(f2(ab)), Fraction(f2(bb))
    exact = {"vadd": fa + fb, "vsub": fa - fb, "vmul": fa * fb, "vdiv": fa / fb}[op]
    if exact == 0 or abs(exact) >= Fraction(2) ** 126:       # resultado zero (sinal do zero) e perto do estouro ficam de fora
        continue
    want = round_single(exact, ["nearest", "up", "down", "zero"][mode])
    case("rnd_vfp_%03d_%s_m%d" % (_n, op, mode), "vmsr fpscr, r0\n%s.f32 s2, s0, s1" % op, init={0: mode << 22}, s_init={0: ab, 1: bb}, s_exp={2: want})
    _n += 1


# ------------------------------------------------------------------ lote aleatório de carga e armazenamento: janela de 64 bytes em D e um modelo em bytes
class _Mem:
    """a janela de 64 bytes em D como bytes little-endian, sem exigir alinhamento (o ARM11 do 3DS roda com acessos desalinhados ligados)"""

    def __init__(self, words):
        self.b = bytearray(b"".join((w & M).to_bytes(4, "little") for w in words))

    def rd(self, off, n):
        return int.from_bytes(self.b[off:off + n], "little")

    def wr(self, off, n, v):
        self.b[off:off + n] = (v & ((1 << (8 * n)) - 1)).to_bytes(n, "little")

    def words(self):
        return [int.from_bytes(self.b[i:i + 4], "little") for i in range(0, len(self.b), 4)]


def _ls_window():
    words = [_rng.getrandbits(32) for _ in range(16)]
    return words, _Mem(words)


def _ls_load(mem, addr, n, signed):
    v = mem.rd(addr, n)
    if signed and v >> (8 * n - 1):
        v |= M & ~((1 << (8 * n)) - 1)
    return v


_LS = [("ldr", 4, False), ("ldrb", 1, False), ("ldrh", 2, False), ("ldrsb", 1, True), ("ldrsh", 2, True), ("str", 4, False), ("strb", 1, False), ("strh", 2, False)]
for i in range(200):
    mn, n, sg = _LS[i % len(_LS)]
    store = mn.startswith("str")
    words, mem = _ls_window()
    base = _rng.randrange(24, 41)
    val = _rng.getrandbits(32)
    shifted_ok = mn in ("ldr", "ldrb", "str", "strb")      # só esses têm o registrador deslocado
    sign = _rng.choice([1, -1])
    rmv = 0
    if _rng.random() < 0.5:
        amt = _rng.randrange(1 if sign < 0 else 0, 13)       # "-0" não é um imediato válido
        off, opnd = sign * amt, "#%d" % (sign * amt)
    else:
        k = _rng.randrange(0, 3) if shifted_ok else 0
        rmv = _rng.randrange(0, (12 >> k) + 1)
        off = sign * (rmv << k)
        opnd = "%sr2%s" % ("-" if sign < 0 else "", ", lsl #%d" % k if k else "")
    idx = _rng.choice(["off", "pre", "post"])
    addr = base if idx == "post" else base + off
    asm = {"off": "%s r1, [r0, %s]", "pre": "%s r1, [r0, %s]!", "post": "%s r1, [r0], %s"}[idx] % (mn, opnd)
    exp = {}
    if store:
        mem.wr(addr, n, val)
    else:
        exp[1] = _ls_load(mem, addr, n, sg)
    if idx != "off":
        exp[0] = D + base + off
    case("rnd_ls_%03d_%s_%s" % (i, mn, idx), asm, init={0: D + base, 1: val if store else 0x5A5A5A5A, 2: rmv}, exp=exp,
         mem={4 * j: w for j, w in enumerate(words)}, memexp={4 * j: w for j, w in enumerate(mem.words())})

for i in range(40):
    mode, store, wb = ["ia", "ib", "da", "db"][i % 4], (i // 4) % 2 == 0, _rng.random() < 0.6
    regs = sorted(_rng.sample(range(1, 8), _rng.randrange(1, 8)))
    cnt = len(regs)
    words, mem = _ls_window()
    base = _rng.choice([28, 32])
    a0 = {"ia": base, "ib": base + 4, "da": base - 4 * cnt + 4, "db": base - 4 * cnt}[mode]
    vals = {r: _rng.getrandbits(32) for r in range(1, 8)}
    exp = {}
    for j, r in enumerate(regs):
        if store:
            mem.wr(a0 + 4 * j, 4, vals[r])
        else:
            exp[r] = mem.rd(a0 + 4 * j, 4)
    if wb:
        exp[0] = D + base + (4 * cnt if mode in ("ia", "ib") else -4 * cnt)
    asm = "%sm%s r0%s, {%s}" % ("st" if store else "ld", mode, "!" if wb else "", ", ".join("r%d" % r for r in regs))
    case("rnd_lm_%02d_%s%s" % (i, "stm" if store else "ldm", mode), asm, init={**vals, 0: D + base}, exp=exp,
         mem={4 * j: w for j, w in enumerate(words)}, memexp={4 * j: w for j, w in enumerate(mem.words())})

_TH = [("ldr", 4, False), ("ldrb", 1, False), ("ldrh", 2, False), ("str", 4, False), ("strb", 1, False), ("strh", 2, False)]
_TR = _TH + [("ldrsb", 1, True), ("ldrsh", 2, True)]
for i in range(48):
    words, mem = _ls_window()
    val = _rng.getrandbits(32)
    if i % 2 == 0:
        mn, n, sg = _TH[(i // 2) % len(_TH)]
        base, imm = _rng.randrange(4, 21), n * _rng.randrange(0, 8)
        asm, addr, rmv = "%s r1, [r0, #%d]" % (mn, imm), base + imm, 0
    else:
        mn, n, sg = _TR[(i // 2) % len(_TR)]
        base, rmv = _rng.randrange(20, 41), _rng.randrange(0, 13)
        asm, addr = "%s r1, [r0, r2]" % mn, base + rmv
    store = mn.startswith("str")
    exp = {}
    if store:
        mem.wr(addr, n, val)
    else:
        exp[1] = _ls_load(mem, addr, n, sg)
    case("rnd_tls_%02d_%s" % (i, mn), asm, thumb=True, init={0: D + base, 1: val if store else 0x5A5A5A5A, 2: rmv}, exp=exp,
         mem={4 * j: w for j, w in enumerate(words)}, memexp={4 * j: w for j, w in enumerate(mem.words())})

for i in range(16):                                         # LDMIA e STMIA do Thumb: o registrador-base é sempre atualizado
    store = i % 2 == 0
    regs = sorted(_rng.sample(range(1, 8), _rng.randrange(1, 8)))
    words, mem = _ls_window()
    base = _rng.choice([28, 32])
    vals = {r: _rng.getrandbits(32) for r in range(1, 8)}
    exp = {0: D + base + 4 * len(regs)}
    for j, r in enumerate(regs):
        if store:
            mem.wr(base + 4 * j, 4, vals[r])
        else:
            exp[r] = mem.rd(base + 4 * j, 4)
    asm = "%smia r0!, {%s}" % ("st" if store else "ld", ", ".join("r%d" % r for r in regs))
    case("rnd_tlm_%02d_%s" % (i, "stmia" if store else "ldmia"), asm, thumb=True, init={**vals, 0: D + base}, exp=exp,
         mem={4 * j: w for j, w in enumerate(words)}, memexp={4 * j: w for j, w in enumerate(mem.words())})


# ------------------------------------------------------------------ lote aleatório de SIMD paralelo e de saturação
def _edge_word():
    """palavra com bytes ou meias-palavras de canto (0, 1, 0x7F/0x7FFF, 0x80/0x8000, 0xFF/0xFFFF) misturados com valores aleatórios"""
    if _rng.random() < 0.5:
        return sum((_rng.choice([0, 1, 0x7F, 0x80, 0xFF]) if _rng.random() < 0.6 else _rng.getrandbits(8)) << (8 * i) for i in range(4))
    return sum((_rng.choice([0, 1, 0x7FFF, 0x8000, 0xFFFF]) if _rng.random() < 0.6 else _rng.getrandbits(16)) << (16 * i) for i in range(2))


def _e32():
    return _rng.choice([0, 1, M, 0x7FFFFFFF, 0x80000000, 0x40000000, 0xC0000000, 0x7FFF, 0x8000]) if _rng.random() < 0.4 else _rng.getrandbits(32)


simd_cases("rnd_", [(_edge_word(), _edge_word()) for _ in range(10)])

for i in range(160):
    kind = ["qadd", "qsub", "qdadd", "qdsub", "ssat", "usat", "ssat16", "usat16"][i % 8]
    q0 = _rng.getrandbits(1)                                  # o Q de antes: ele só liga, nunca desliga
    a, b = _e32(), _e32()
    if kind in ("qadd", "qsub"):
        r, q = sat_s(s32(a) + s32(b) if kind == "qadd" else s32(a) - s32(b), 32)
        asm = "%s r2, r0, r1" % kind
    elif kind in ("qdadd", "qdsub"):
        d, q1 = sat_s(2 * s32(b), 32)
        r, q2 = sat_s(s32(a) + d if kind == "qdadd" else s32(a) - d, 32)
        q = q1 or q2
        asm = "%s r2, r0, r1" % kind
    elif kind in ("ssat", "usat"):
        sh = _rng.choice(["lsl", "asr"])
        amt = _rng.randrange(0, 32) if sh == "lsl" else (32 if _rng.random() < 0.3 else _rng.randrange(1, 32))      # "asr #32" é a codificação com quantidade 0
        v = s32((a << amt) & M) if sh == "lsl" else s32(a) >> min(amt, 31)
        if kind == "ssat":
            bits = _rng.randrange(1, 33)
            r, q = sat_s(v, bits)
        else:
            bits = _rng.randrange(0, 32)
            r = max(0, min((1 << bits) - 1, v))
            q = v < 0 or v > (1 << bits) - 1
        asm = "%s r2, #%d, r0%s" % (kind, bits, ", %s #%d" % (sh, amt) if amt else "")
    else:
        hi_l = (s16(a & 0xFFFF), s16(a >> 16))
        if kind == "ssat16":
            bits = _rng.randrange(1, 17)
            pr = [sat_s(v, bits) for v in hi_l]
        else:
            bits = _rng.randrange(0, 16)
            pr = [(max(0, min((1 << bits) - 1, v)), v < 0 or v > (1 << bits) - 1) for v in hi_l]
        r = (pr[0][0] & 0xFFFF) | ((pr[1][0] & 0xFFFF) << 16)
        q = pr[0][1] or pr[1][1]
        asm = "%s r2, #%d, r0" % (kind, bits)
    case("rnd_sat_%03d_%s" % (i, kind), asm, init={0: a, 1: b}, exp={2: r & M}, cpsr_init=q0 << 27, cpsr_mask=1 << 27, cpsr_val=(q0 | int(q)) << 27)


# ------------------------------------------------------------------ lote aleatório de Thumb: ALU, deslocamentos, soma e subtração, registradores altos
def shift_reg(v, typ, amt, cin):
    """o deslocamento por registrador (só o byte baixo conta), escrito aqui de forma independente do motor: (resultado, carry de saída)"""
    amt &= 0xFF
    v &= M
    if amt == 0:
        return v, cin
    if typ == "lsl":
        return ((v << amt) & M, (v >> (32 - amt)) & 1) if amt < 32 else (0, v & 1 if amt == 32 else 0)
    if typ == "lsr":
        return (v >> amt, (v >> (amt - 1)) & 1) if amt < 32 else (0, v >> 31 if amt == 32 else 0)
    if typ == "asr":
        return ((s32(v) >> amt) & M, (v >> (amt - 1)) & 1) if amt < 32 else ((M if v >> 31 else 0), v >> 31)
    r = amt & 31                                              # ror: múltiplos de 32 deixam o valor e põem o bit 31 no carry
    return (v, v >> 31) if r == 0 else (((v >> r) | (v << (32 - r))) & M, (v >> (r - 1)) & 1)


_TOPS = ["ands", "eors", "lsls", "lsrs", "asrs", "adcs", "sbcs", "rors", "tst", "rsbs", "cmp", "cmn", "orrs", "muls", "bics", "mvns"]


def _tflags(f):
    """as quatro flags N Z C V de um nibble"""
    return (f >> 3) & 1, (f >> 2) & 1, (f >> 1) & 1, f & 1


for i in range(176):
    op = _TOPS[i % len(_TOPS)]
    a, b = _e32(), _e32()
    if op in ("lsls", "lsrs", "asrs", "rors"):
        b = _rng.choice([0, 1, 5, 31, 32, 33, 64, 255, 256, 257]) if _rng.random() < 0.6 else _rng.getrandbits(9)
    f = _rng.getrandbits(4)
    _, _, cin, vi = _tflags(f)
    if op in ("ands", "eors", "orrs", "bics", "mvns", "tst", "muls"):
        res = {"ands": a & b, "eors": a ^ b, "orrs": a | b, "bics": a & ~b & M, "mvns": ~b & M, "tst": a & b, "muls": (a * b) & M}[op]
        flg = ((res >> 31) & 1, int(res == 0), cin, vi)           # as lógicas e o MULS: N e Z do resultado, C e V como estavam
    elif op in ("lsls", "lsrs", "asrs", "rors"):
        res, c = shift_reg(a, op[:3], b, cin)
        flg = ((res >> 31) & 1, int(res == 0), c, vi)
    elif op == "adcs":
        res, flg = add_flags(a, b, cin)
    elif op == "sbcs":
        res, flg = sub_flags(a, b, cin)
    elif op == "rsbs":
        res, flg = sub_flags(0, b)
    elif op == "cmp":
        res, flg = sub_flags(a, b)
    else:
        res, flg = add_flags(a, b)
    asm = {"rsbs": "rsbs r2, r3, #0", "muls": "muls r2, r3, r2"}.get(op, "%s r2, r3" % op)
    case("rnd_talu_%03d_%s" % (i, op), asm, thumb=True, init={2: a, 3: b}, exp={} if op in ("tst", "cmp", "cmn") else {2: res}, flags=flg, cpsr_init=(f << 28) | 0x20)

for i in range(48):
    typ = ["lsl", "lsr", "asr"][i % 3]
    amt = _rng.randrange(0, 32) if typ == "lsl" else _rng.randrange(1, 33)
    b, f = _e32(), _rng.getrandbits(4)
    _, _, cin, vi = _tflags(f)
    res, c = shift_imm(b, typ, amt, cin)
    case("rnd_tshift_%02d_%s" % (i, typ), "%ss r2, r3, #%d" % (typ, amt), thumb=True, init={2: 0x12345678, 3: b}, exp={2: res}, flags=((res >> 31) & 1, int(res == 0), c, vi),
         cpsr_init=(f << 28) | 0x20)

for i in range(64):
    k = i % 8
    a, b, f = _e32(), _e32(), _rng.getrandbits(4)
    _, _, cin, vi = _tflags(f)
    imm3, imm8 = _rng.randrange(1, 8), _rng.randrange(0, 256)
    if k == 0:
        asm, init, (res, flg) = "adds r2, r3, r4", {3: a, 4: b}, add_flags(a, b)
    elif k == 1:
        asm, init, (res, flg) = "subs r2, r3, r4", {3: a, 4: b}, sub_flags(a, b)
    elif k == 2:
        asm, init, (res, flg) = "adds r2, r3, #%d" % imm3, {3: a}, add_flags(a, imm3)
    elif k == 3:
        asm, init, (res, flg) = "subs r2, r3, #%d" % imm3, {3: a}, sub_flags(a, imm3)
    elif k == 4:
        asm, init, (res, flg) = "adds r2, #%d" % imm8, {2: a}, add_flags(a, imm8)
    elif k == 5:
        asm, init, (res, flg) = "subs r2, #%d" % imm8, {2: a}, sub_flags(a, imm8)
    elif k == 6:
        asm, init, res, flg = "movs r2, #%d" % imm8, {2: a}, imm8, (0, int(imm8 == 0), cin, vi)
    else:
        asm, init, (res, flg) = "cmp r2, #%d" % imm8, {2: a}, sub_flags(a, imm8)
        res = a
    case("rnd_tadd_%02d_%s" % (i, asm.split()[0]), asm, thumb=True, init=init, exp={2: res}, flags=flg, cpsr_init=(f << 28) | 0x20)

for i in range(18):                                          # ADD, MOV e CMP com registrador alto: só o CMP mexe nas flags
    k = i % 3
    a, b, f = _e32(), _e32(), _rng.getrandbits(4)
    if k == 0:
        asm, res, flg = "add r2, r8", (a + b) & M, _tflags(f)
    elif k == 1:
        asm, res, flg = "mov r2, r8", b, _tflags(f)
    else:
        asm, (_, flg), res = "cmp r2, r8", sub_flags(a, b), a
    case("rnd_thi_%02d_%s" % (i, asm.split()[0]), asm, thumb=True, init={2: a, 8: b}, exp={2: res}, flags=flg, cpsr_init=(f << 28) | 0x20)

case("thumb_add_pc", ".short 0xA202\n.short 0xA301", thumb=True, exp={2: ((CODE + 4) & ~3) + 8, 3: ((CODE + 2 + 4) & ~3) + 4})   # ADD r2, PC, #8 e ADD r3, PC, #4 em 16 bits (o keystone escolheria os 32 bits, que o ARM11 não tem)


# ------------------------------------------------------------------ lote aleatório de VFP: dupla precisão, operações encadeadas, comparações, NaN e conversões
def d2(bits):
    return struct.unpack('<d', struct.pack('<Q', bits & 0xFFFFFFFFFFFFFFFF))[0]


def round_double(x, mode):
    """Valor racional x arredondado para float de 64 bits (modos: nearest, up, down, zero); devolve os bits."""
    g = dbits(float(x))
    if mode == "down" or (mode == "zero" and x > 0):
        if Fraction(d2(g)) > x:
            g = g - 1 if x > 0 else g + 1
    elif mode == "up" or (mode == "zero" and x < 0):
        if Fraction(d2(g)) < x:
            g = g + 1 if x > 0 else g - 1
    return g


_MODES = ["nearest", "up", "down", "zero"]
DNAN, FNAN = 0x7FF8000000000000, 0x7FC00000


def _rd(lo, hi):
    """bits de um double normal aleatório com o expoente (sem o viés) entre lo e hi; às vezes uma potência de dois"""
    e = _rng.randrange(lo, hi + 1) + 1023
    m = 0 if _rng.random() < 0.15 else _rng.getrandbits(52)
    return (_rng.getrandbits(1) << 63) | (e << 52) | m


def _dw(bits):
    """as duas palavras (baixa, alta) de um double, na ordem dos registradores s(2n), s(2n+1)"""
    return bits & M, bits >> 32


def _sd(first, *vals):
    """s_init/s_exp de doubles consecutivos a partir do registrador s<first>"""
    d = {}
    for k, v in enumerate(vals):
        d[first + 2 * k], d[first + 2 * k + 1] = _dw(v)
    return d


_n = 0
while _n < 120:                                              # + - * / em dupla precisão nos quatro modos de arredondamento
    op = ["vadd", "vsub", "vmul", "vdiv"][_n % 4]
    lo, hi = (-400, 400) if op in ("vadd", "vsub") else (-300, 300)
    ab, bb = _rd(lo, hi), _rd(lo, hi)
    if op in ("vadd", "vsub") and _rng.random() < 0.3:      # operandos próximos: cancelamento
        bb = (ab & ~(0x7F << 45)) ^ (_rng.getrandbits(7) << 45) ^ (_rng.getrandbits(1) << 63)
    mode = _rng.randrange(4)
    fa, fb = Fraction(d2(ab)), Fraction(d2(bb))
    exact = {"vadd": fa + fb, "vsub": fa - fb, "vmul": fa * fb, "vdiv": fa / fb}[op]
    if exact == 0:
        continue
    case("rnd_vfpd_%03d_%s_m%d" % (_n, op, mode), "vmsr fpscr, r0\n%s.f64 d2, d0, d1" % op, init={0: mode << 22}, s_init=_sd(0, ab, bb),
         s_exp=_sd(4, round_double(exact, _MODES[mode])))
    _n += 1

_n = 0
while _n < 120:                                              # VMLA, VMLS, VNMLA, VNMLS e VNMUL (o produto é arredondado antes da soma) em precisão simples e dupla
    op = ["vmla", "vmls", "vnmla", "vnmls", "vnmul"][_n % 5]
    dbl = (_n // 5) % 2 == 0
    mode = _rng.randrange(4)
    if dbl:
        nb, mb, db = _rd(-60, 60), _rd(-60, 60), _rd(-100, 100)
        fn, fm, fd = Fraction(d2(nb)), Fraction(d2(mb)), Fraction(d2(db))
        rnd, val = (lambda x: round_double(x, _MODES[mode])), (lambda b: Fraction(d2(b)))
    else:
        nb, mb, db = _rf(-30, 30), _rf(-30, 30), _rf(-40, 40)
        fn, fm, fd = Fraction(f2(nb)), Fraction(f2(mb)), Fraction(f2(db))
        rnd, val = (lambda x: round_single(x, _MODES[mode])), (lambda b: Fraction(f2(b)))
    pb = rnd(fn * fm)                                        # o produto, arredondado
    p = val(pb)
    if op == "vnmul":
        want = pb ^ ((1 << 63) if dbl else (1 << 31))        # o produto negado: troca só o sinal
    else:
        exact = {"vmla": fd + p, "vmls": fd - p, "vnmla": -p - fd, "vnmls": p - fd}[op]
        if exact == 0:
            continue
        want = rnd(exact)
    asm = "vmsr fpscr, r0\n%s.%s d2, d0, d1" % (op, "f64") if dbl else "vmsr fpscr, r0\n%s.f32 s4, s0, s1" % op
    si = _sd(0, nb, mb) if dbl else {0: nb, 1: mb}
    if dbl:
        si.update(_sd(4, db))
        se = _sd(4, want)
    else:
        si[4] = db
        se = {4: want}
    case("rnd_vfpm_%03d_%s_%s_m%d" % (_n, op, "d" if dbl else "s", mode), asm, init={0: mode << 22}, s_init=si, s_exp=se)
    _n += 1

_CMPV = [0.0, -0.0, 1.0, -1.0, 2.5, 1e300, -1e300, float("inf"), float("-inf"), float("nan")]


def _cmp_flags(a, b):
    if a != a or b != b:
        return (0, 0, 1, 1)
    return (0, 1, 1, 0) if a == b else (1, 0, 0, 0) if a < b else (0, 0, 1, 0)


def _dbits_nan(x):
    return 0x7FF8000000000000 if x != x else dbits(x)


for i, (a, b) in enumerate([(a, b) for a in _CMPV for b in _CMPV if _rng.random() < 0.45]):
    mn = "vcmpe" if i % 3 == 0 else "vcmp"
    case("rnd_vcmpd_%02d_%s" % (i, mn), "%s.f64 d0, d1\nvmrs APSR_nzcv, fpscr" % mn, s_init=_sd(0, _dbits_nan(a), _dbits_nan(b)), flags=_cmp_flags(a, b))
for i, a in enumerate(_CMPV):
    case("rnd_vcmpd_zero_%d" % i, "vcmp.f64 d0, #0\nvmrs APSR_nzcv, fpscr", s_init=_sd(0, _dbits_nan(a)), flags=_cmp_flags(a, 0.0))

for i in range(32):                                          # um operando NaN (quieto ou sinalizador): sai o mesmo NaN, sempre quieto, ou o NaN padrão se o DN estiver ligado
    dbl, op, dn = i % 2 == 0, ["vadd", "vmul"][(i // 2) % 2], (i // 4) % 2
    quiet = (i // 8) % 2
    if dbl:
        nan = 0x7FF0000000000000 | (_rng.getrandbits(48) + 1) | ((1 << 51) if quiet else 0)
        other = _rd(-20, 20)
        nan_first = _rng.random() < 0.5
        a, b = (nan, other) if nan_first else (other, nan)
        want = DNAN if dn else nan | (1 << 51)
        case("rnd_nan_d_%02d_%s" % (i, op), "vmsr fpscr, r0\n%s.f64 d2, d0, d1" % op, init={0: dn << 25}, s_init=_sd(0, a, b), s_exp=_sd(4, want))
    else:
        nan = 0x7F800000 | (_rng.getrandbits(20) + 1) | ((1 << 22) if quiet else 0)
        other = _rf(-20, 20)
        nan_first = _rng.random() < 0.5
        a, b = (nan, other) if nan_first else (other, nan)
        want = FNAN if dn else nan | (1 << 22)
        case("rnd_nan_s_%02d_%s" % (i, op), "vmsr fpscr, r0\n%s.f32 s2, s0, s1" % op, init={0: dn << 25}, s_init={0: a, 1: b}, s_exp={2: want})

INF64, INF32 = 0x7FF0000000000000, 0x7F800000
for name, asm, si, se in [                                   # operações inválidas devolvem o NaN padrão
    ("inf_menos_inf_d", "vsub.f64 d2, d0, d1", _sd(0, INF64, INF64), _sd(4, DNAN)),
    ("zero_vezes_inf_d", "vmul.f64 d2, d0, d1", _sd(0, 0, INF64), _sd(4, DNAN)),
    ("zero_sobre_zero_d", "vdiv.f64 d2, d0, d1", _sd(0, 0, 0), _sd(4, DNAN)),
    ("inf_sobre_inf_d", "vdiv.f64 d2, d0, d1", _sd(0, INF64, INF64), _sd(4, DNAN)),
    ("raiz_de_negativo_d", "vsqrt.f64 d2, d0", _sd(0, dbits(-4.0)), _sd(4, DNAN)),
    ("inf_menos_inf_s", "vsub.f32 s2, s0, s1", {0: INF32, 1: INF32}, {2: FNAN}),
    ("zero_vezes_inf_s", "vmul.f32 s2, s0, s1", {0: 0, 1: INF32}, {2: FNAN}),
    ("raiz_de_negativo_s", "vsqrt.f32 s2, s0", {0: fl(-4.0)}, {2: FNAN}),
    ("um_sobre_zero_d", "vdiv.f64 d2, d0, d1", _sd(0, dbits(1.0), 0), _sd(4, INF64)),
    ("menos_um_sobre_zero_d", "vdiv.f64 d2, d0, d1", _sd(0, dbits(-1.0), 0), _sd(4, INF64 | (1 << 63))),
    ("raiz_de_dois_d", "vsqrt.f64 d2, d0", _sd(0, dbits(2.0)), _sd(4, dbits(math.sqrt(2.0)))),
]:
    case("vfp_" + name, asm, s_init=si, s_exp=se)

for i in range(8):                                           # VNEG e VABS em dupla precisão (só o bit de sinal), inclusive com NaN e zero
    x = _rng.choice([0, 1 << 63, DNAN, INF64, _rd(-30, 30), _rd(-30, 30)])
    case("rnd_vnegabs_d_%d" % i, "vneg.f64 d2, d0\nvabs.f64 d3, d0", s_init=_sd(0, x), s_exp=_sd(4, x ^ (1 << 63), x & ~(1 << 63)))

for i in range(24):                                          # conversões entre double e inteiro (truncando) e entre double e float
    x = _rng.choice([_rng.uniform(-5e9, 5e9), _rng.uniform(-3, 3), float(_rng.randrange(-70000, 70000)), -0.5, 4294967295.5, 2147483647.9, -2147483648.5, 1e18, -1e18])
    t = math.trunc(x)
    case("rnd_vcvtd_%02d" % i, "vcvt.s32.f64 s4, d0\nvcvt.u32.f64 s5, d0\nvcvt.f32.f64 s6, d0", s_init=_sd(0, dbits(x)),
         s_exp={4: max(-2**31, min(2**31 - 1, t)) & M, 5: max(0, min(2**32 - 1, t)), 6: fl(x)})
for i in range(8):
    v = _rng.choice([0, 1, M, 0x80000000, 0x7FFFFFFF, _rng.getrandbits(32), _rng.getrandbits(32), 123456789])
    case("rnd_vcvtd_int_%d" % i, "vcvt.f64.s32 d2, s0\nvcvt.f64.u32 d3, s1\nvcvt.f64.f32 d4, s2", s_init={0: v, 1: v, 2: fl(1.5)},
         s_exp=_sd(4, dbits(float(s32(v))), dbits(float(v)), dbits(1.5)))

# registradores duplos: VMOV com dois registradores do núcleo, VLDR/VSTR, VLDM/VSTM com e sem atualização, VPUSH/VPOP
case("vfp_double_ldst_mov", "vldr d2, [r0]\nvstr d2, [r0, #8]\nvmov r2, r3, d2\nvmov d4, r3, r2\nvstr d4, [r0, #16]", init={0: D}, mem={0: 0x89ABCDEF, 4: 0x01234567},
     memexp={8: 0x89ABCDEF, 12: 0x01234567, 16: 0x01234567, 20: 0x89ABCDEF}, exp={2: 0x89ABCDEF, 3: 0x01234567})
case("vfp_double_ldm_stm", "vldmia r0!, {d2-d3}\nvstmia r1, {d2-d3}\nvpush {d2-d3}\nvpop {d4-d5}\nvstmdb r1!, {d2}", init={0: D, 1: D + 0x40, 13: D + 0x80},
     mem={0: 0x11111111, 4: 0x22222222, 8: 0x33333333, 12: 0x44444444},
     exp={0: D + 16, 1: D + 0x38}, s_exp={**_sd(4, 0x2222222211111111, 0x4444444433333333), **_sd(8, 0x2222222211111111, 0x4444444433333333)},
     memexp={0x40: 0x11111111, 0x44: 0x22222222, 0x48: 0x33333333, 0x4C: 0x44444444, 0x38: 0x11111111, 0x3C: 0x22222222})


def assemble(asm, thumb, addr):
    ks = Ks(KS_ARCH_ARM, KS_MODE_THUMB if thumb else KS_MODE_ARM)
    try:
        code, _ = ks.asm(asm, addr)
    except Exception as e:
        code = None
        err = str(e)
    if code is None:
        FAILS.append((CURRENT[0], err if 'err' in dir() else "?", asm))
        return b"\0\0\0\0"
    return bytes(code)


def seg_words(code, thumb):
    if thumb:
        if len(code) % 2:
            code += b"\0"
        return [int.from_bytes(code[i:i + 2], "little") for i in range(0, len(code), 2)]
    return [int.from_bytes(code[i:i + 4], "little") for i in range(0, len(code), 4)]


out = ["/* Gerado por scripts/gen-test-progs.py. Não editar. */", "",
       "enum { OP_R = 1, OP_M, OP_S, OP_F, OP_C, OP_T };",
       "typedef struct { int kind; uint32_t a, b; } Op;",
       "typedef struct { uint32_t addr; int thumb, n; const void *words; } Seg;",
       "typedef struct { const char *name; int nseg; const Seg *seg; uint32_t entry; int ninit, nexp; const Op *init, *exp; } Case;", ""]
table = []
for idx, c in enumerate(CASES):
    CURRENT[0] = c["name"]
    segs = c["segs"]
    if segs is None:
        asm = c["asm"] + ("\nsvc #9" if True else "")
        segs = [(CODE, c["thumb"], asm)]
    seg_decl = []
    for si, (addr, thumb, asm) in enumerate(segs):
        if si == 0 and c["segs"] is not None:
            asm = asm + "\nsvc #9" if "b 0x" not in asm else asm
        code = assemble(asm, thumb, addr)
        if len(code) > 0xF0 and si < len(segs) - 1 and addr + len(code) > segs[si + 1][0]:
            sys.exit("segmento sobrepõe: " + c["name"])
        words = seg_words(code, thumb)
        t = "uint16_t" if thumb else "uint32_t"
        out.append("static const %s W%d_%d[] = {%s};" % (t, idx, si, ", ".join("0x%X" % w for w in words)))
        seg_decl.append("{0x%08X, %d, %d, W%d_%d}" % (addr, 1 if thumb else 0, len(words), idx, si))
    out.append("static const Seg S%d[] = {%s};" % (idx, ", ".join(seg_decl)))
    init, exp = [], []
    for r, v in sorted(c["init"].items()):
        init.append("{OP_R, %d, 0x%X}" % (r, v & M))
    for o, v in sorted(c["mem"].items()):
        init.append("{OP_M, 0x%X, 0x%X}" % (o, v & M))
    for r, v in sorted(c["s_init"].items()):
        init.append("{OP_S, %d, 0x%X}" % (r, v & M))
    if c["cpsr_init"] is not None:
        init.append("{OP_C, 0x%X, 0}" % c["cpsr_init"])
    for r, v in sorted(c["exp"].items()):
        if v == "TLS":
            exp.append("{OP_T, %d, 0}" % r)  # valor lido do TLS: o executor compara com o endereço do TLS da thread
            continue
        exp.append("{OP_R, %d, 0x%X}" % (r, v & M))
    for o, v in sorted(c["memexp"].items()):
        exp.append("{OP_M, 0x%X, 0x%X}" % (o, v & M))
    for r, v in sorted(c["s_exp"].items()):
        exp.append("{OP_S, %d, 0x%X}" % (r, v & M))
    if c["flags"] is not None:
        mask = 0
        val = 0
        for bit, f in zip((31, 30, 29, 28), c["flags"]):
            if f is not None:
                mask |= 1 << bit
                val |= f << bit
        exp.append("{OP_C, 0x%X, 0x%X}" % (mask, val))
    if c["cpsr_mask"] is not None:
        exp.append("{OP_C, 0x%X, 0x%X}" % (c["cpsr_mask"], c["cpsr_val"]))
    out.append("static const Op I%d[] = {%s{0}};" % (idx, "".join(x + ", " for x in init)))
    out.append("static const Op E%d[] = {%s{0}};" % (idx, "".join(x + ", " for x in exp)))
    entry = (c["segs"][0][0] if c["segs"] else CODE) | (1 if (c["segs"][0][1] if c["segs"] else c["thumb"]) else 0)
    table.append("  {\"%s\", %d, S%d, 0x%08X, %d, %d, I%d, E%d}," % (c["name"], len(segs), idx, entry, len(init), len(exp), idx, idx))
    out.append("")
out.append("static const Case CASES[] = {")
out += table
out.append("};")
out.append("enum { NCASES = %d };" % len(CASES))
if FAILS:
    for nm, er, asm in FAILS:
        print("NAO MONTOU:", nm, "-", er)
    sys.exit(1)
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
open("tests/engine_progs.h", "w", encoding="utf-8", newline="").write("\n".join(out) + "\n")
print("%d casos" % len(CASES))
