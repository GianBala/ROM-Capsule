"""Montador mínimo de ARM (modo ARM) e gerador de ROM de teste do DS, para medir o tempo (barramento, cache, DMA) dos dois lados com a caixa-preta.
Uso: from dsasm import Asm, make_rom. O ARM9 começa em 0x02000000 e escreve resultados (palavras) a partir de 0x02100000; o ARM7 (se não houver código seu) para em HALTCNT.
Só o que os experimentos precisam; não é um montador completo."""
import struct

COND = {"eq": 0, "ne": 1, "cs": 2, "cc": 3, "mi": 4, "pl": 5, "hi": 8, "ls": 9, "ge": 10, "lt": 11, "gt": 12, "le": 13, "al": 14}
DP = {"and": 0, "eor": 1, "sub": 2, "rsb": 3, "add": 4, "adc": 5, "sbc": 6, "rsc": 7, "tst": 8, "teq": 9, "cmp": 10, "cmn": 11, "orr": 12, "mov": 13, "bic": 14, "mvn": 15}


def enc_imm(v):
    """(rot, imm8) tal que imm8 ror (2*rot) == v, ou None"""
    v &= 0xFFFFFFFF
    for rot in range(16):
        r = ((v << (2 * rot)) | (v >> (32 - 2 * rot))) & 0xFFFFFFFF if rot else v
        if r < 256:
            return rot, r
    return None


class Asm:
    def __init__(self, base):
        self.base = base
        self.w = []
        self.labels = {}
        self.fix = []       # (índice, rótulo, tipo)
        self.pool = []      # constantes
        self.poolfix = []   # (índice, constante)
        self.late = []      # (índice da palavra da constante, valor ou rótulo)

    def pc(self): return self.base + 4 * len(self.w)
    def emit(self, x): self.w.append(x & 0xFFFFFFFF); return len(self.w) - 1
    def label(self, n): self.labels[n] = self.pc()
    def align(self, n):
        while self.pc() % n: self.emit(0)

    # --- dados ---
    def dp(self, op, rd=0, rn=0, op2=0, s=None, cond="al", shift=None):
        """op2: inteiro (imediato), 'rN' (registrador) ou ('rN', tipo, n) com tipo lsl/lsr/asr/ror e n imediato"""
        s = (op in ("tst", "teq", "cmp", "cmn")) if s is None else s
        base = COND[cond] << 28 | DP[op] << 21 | int(s) << 20 | rn << 16 | rd << 12
        if isinstance(op2, int):
            e = enc_imm(op2)
            assert e, hex(op2)
            return self.emit(base | 1 << 25 | e[0] << 8 | e[1])
        if isinstance(op2, str):
            return self.emit(base | int(op2[1:]))
        rm, ty, n = op2
        return self.emit(base | n << 7 | {"lsl": 0, "lsr": 1, "asr": 2, "ror": 3}[ty] << 5 | int(rm[1:]))

    def mov(self, rd, op2, **k): return self.dp("mov", rd, 0, op2, **k)
    def nop(self): return self.emit(0xE1A00000)     # mov r0, r0

    def const(self, rd, v):
        """rd = v: mov/mvn de imediato, ou carga de constante do fim do código"""
        if enc_imm(v): return self.mov(rd, v)
        if enc_imm(~v & 0xFFFFFFFF): return self.dp("mvn", rd, 0, ~v & 0xFFFFFFFF)
        i = self.emit(0xE59F0000 | rd << 12)
        self.poolfix.append((i, v & 0xFFFFFFFF))
        return i

    def addr(self, rd, lab):
        """rd = endereço absoluto do rótulo (carga do fim do código)"""
        i = self.emit(0xE59F0000 | rd << 12)
        self.poolfix.append((i, lab))
        return i

    # --- acesso à memória ---
    def ls(self, load, rd, rn, off=0, size=4, signed=False, pre=True, wb=False, rm=None, cond="al"):
        """ldr/str/ldrb/strb (size 4/1), ldrh/strh/ldrsb/ldrsh (size 2 ou signed). off: imediato com sinal; rm: deslocamento por registrador (somado)"""
        u = 1 if off >= 0 else 0
        a = abs(off)
        c = COND[cond] << 28
        if size in (4, 1) and not signed:
            if rm is not None:
                return self.emit(c | 0x06000000 | int(pre) << 24 | 1 << 23 | (size == 1) << 22 | int(wb) << 21 | int(load) << 20 | rn << 16 | rd << 12 | rm)
            return self.emit(c | 0x04000000 | int(pre) << 24 | u << 23 | (size == 1) << 22 | int(wb) << 21 | int(load) << 20 | rn << 16 | rd << 12 | a)
        sh = {(2, False): 0xB0, (1, True): 0xD0, (2, True): 0xF0}[(size, signed)]
        if rm is not None:
            return self.emit(c | int(pre) << 24 | 1 << 23 | int(wb) << 21 | int(load) << 20 | rn << 16 | rd << 12 | sh | rm)
        return self.emit(c | int(pre) << 24 | u << 23 | 1 << 22 | int(wb) << 21 | int(load) << 20 | rn << 16 | rd << 12 | (a >> 4) << 8 | sh | (a & 15))

    def ldr(self, rd, rn, off=0, **k): return self.ls(True, rd, rn, off, **k)
    def str(self, rd, rn, off=0, **k): return self.ls(False, rd, rn, off, **k)
    def ldrh(self, rd, rn, off=0, **k): return self.ls(True, rd, rn, off, size=2, **k)
    def strh(self, rd, rn, off=0, **k): return self.ls(False, rd, rn, off, size=2, **k)
    def ldrb(self, rd, rn, off=0, **k): return self.ls(True, rd, rn, off, size=1, **k)
    def strb(self, rd, rn, off=0, **k): return self.ls(False, rd, rn, off, size=1, **k)

    def ldm(self, rn, regs, mode="ia", wb=False, load=True, cond="al"):
        p, u = {"ia": (0, 1), "ib": (1, 1), "da": (0, 0), "db": (1, 0)}[mode]
        return self.emit(COND[cond] << 28 | 0x08000000 | p << 24 | u << 23 | int(wb) << 21 | int(load) << 20 | rn << 16 | sum(1 << r for r in regs))
    def stm(self, rn, regs, **k): return self.ldm(rn, regs, load=False, **k)

    # --- desvios ---
    def b(self, lab, cond="al", link=False):
        i = self.emit(COND[cond] << 28 | 0x0A000000 | int(link) << 24)
        self.fix.append((i, lab))
        return i
    def bx(self, rm, cond="al"): return self.emit(COND[cond] << 28 | 0x012FFF10 | rm)

    # --- outros ---
    def mul(self, rd, rm, rs): return self.emit(0xE0000090 | rd << 16 | rs << 8 | rm)
    def mcr(self, cp, opc1, rd, crn, crm, opc2=0): return self.emit(0xEE000010 | opc1 << 21 | crn << 16 | rd << 12 | cp << 8 | opc2 << 5 | crm)
    def mrc(self, cp, opc1, rd, crn, crm, opc2=0): return self.emit(0xEE100010 | opc1 << 21 | crn << 16 | rd << 12 | cp << 8 | opc2 << 5 | crm)
    def swp(self, rd, rm, rn): return self.emit(0xE1000090 | rn << 16 | rd << 12 | rm)

    def flush_pool(self, skip=True):
        """põe as constantes pendentes aqui (com um desvio por cima se skip), para ficarem ao alcance de `ldr rd,[pc,#off]`"""
        if not self.poolfix: return
        self.npool = getattr(self, "npool", 0) + 1
        if skip: self.b(f"__pool{self.npool}")
        pooled = {}
        for _, v in self.poolfix:
            if v not in pooled:
                pooled[v] = self.pc(); self.emit(0)
                self.late.append((len(self.w) - 1, v))
        for i, v in self.poolfix:
            off = pooled[v] - (self.base + 4 * i + 8)
            assert 0 <= off < 4096, off
            self.w[i] |= off
        self.poolfix = []
        if skip: self.label(f"__pool{self.npool}")

    def finish(self):
        self.flush_pool(skip=False)
        for i, v in self.late:
            self.w[i] = (self.labels[v] if isinstance(v, str) else v) & 0xFFFFFFFF
        for i, lab in self.fix:
            off = (self.labels[lab] - (self.base + 4 * i + 8)) >> 2
            self.w[i] |= off & 0xFFFFFF
        return b"".join(struct.pack("<I", x) for x in self.w)


def make_rom(arm9, arm7=None, path=None):
    """ROM mínima: ARM9 em 0x02000000 (ROM 0x8000, até 192 KB), ARM7 em 0x02380000 (ROM 0x30000). arm9/arm7: bytes. O ARM7 sem código roda `mov r0,#0x04000000; strb 0x80,[r0,#0x301]; b .` (HALTCNT)."""
    if arm7 is None:
        a = Asm(0x02380000)
        a.const(0, 0x04000000); a.mov(1, 0x80); a.strb(1, 0, 0x301); a.label("l"); a.b("l")
        arm7 = a.finish()
    n = bytearray(0x38000)
    n[0:12] = b"FUZZBUSTIME\0"; n[0x0C:0x10] = b"AFZE"
    struct.pack_into("<IIII", n, 0x20, 0x8000, 0x02000000, 0x02000000, len(arm9))
    struct.pack_into("<IIII", n, 0x30, 0x30000, 0x02380000, 0x02380000, len(arm7))
    struct.pack_into("<I", n, 0x80, 0x38000)
    n[0x8000:0x8000 + len(arm9)] = arm9
    n[0x30000:0x30000 + len(arm7)] = arm7
    if path:
        open(path, "wb").write(n)
    return bytes(n)
