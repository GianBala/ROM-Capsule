"""Experimentos de tempo do DS: arma um ROM que mede, com o timer 0 do ARM9 (clock do barramento, prescaler 1), blocos de código chamados de regiões de memória diferentes.
Cada experimento grava uma palavra em 0x02100000 + 4*i (ticks do barramento). Uso: python3 dsexp.py NOME out.nds ; saída da execução: tim_mel/tim_ours (despejam 0x02100000)."""
import sys, struct
sys.path.insert(0, __import__("os").path.dirname(__file__))
from dsasm import Asm, make_rom

R9, R8, R10, R11, R12, LR = 9, 8, 10, 11, 12, 14


def prologue(a, wramcnt=0):
    a.const(R9, 0x04000100)
    a.const(R8, 0x02100000)
    a.const(0, 0x04000000); a.mov(1, wramcnt); a.strb(1, 0, 0x247)      # WRAMCNT: toda a WRAM compartilhada para o ARM9
    a.mov(1, 0x80); a.strh(1, R9, 2)                                   # timer 0 ligado, prescaler 1


def run_at(a, k, region, nwords, regs=None):
    """copia o corpo `body<k>` para `region`, chama-o (mov lr,pc; bx) e guarda r0 em [r8],#4"""
    a.const(R10, region); a.addr(R11, f"body{k}"); a.const(R12, nwords)
    a.label(f"cp{k}")
    a.ldr(0, R11, 4, pre=False); a.str(0, R10, 4, pre=False)
    a.dp("sub", R12, R12, 1, s=True); a.b(f"cp{k}", "ne")
    for r, v in (regs or {}).items(): a.const(r, v)
    a.const(R10, region)
    a.dp("mov", LR, 0, "r15")                                          # lr = pc + 8 = endereço da instrução depois do bx
    a.bx(R10)
    a.str(0, R8, 4, pre=False)
    a.flush_pool()


def timed_body(a, k, emit_n, n):
    """ldrh r1,[r9] ; n vezes emit_n ; ldrh r2,[r9] ; sub/lsl/lsr (r0 = diferença de 16 bits) ; bx lr  (n palavras de corpo + 6)"""
    a.label(f"body{k}")
    a.ldrh(1, R9, 0)
    for _ in range(n): emit_n(a)
    a.ldrh(2, R9, 0)
    a.dp("sub", 0, 2, "r1"); a.dp("mov", 0, 0, ("r0", "lsl", 16)); a.dp("mov", 0, 0, ("r0", "lsr", 16))   # diferença de 16 bits
    a.bx(LR)


def build(exps, wramcnt=0):
    """exps: lista de (região do código, n, função que emite a instrução medida, registradores {r: valor} ou None, preparação opcional (função a)->None)"""
    a = Asm(0x02000000)
    prologue(a, wramcnt)
    for k, e in enumerate(exps):
        region, n, f = e[:3]
        regs = e[3] if len(e) > 3 else None
        if len(e) > 4 and e[4]: e[4](a)
        run_at(a, k, region, n + 6, regs)
    a.label("end"); a.b("end")
    for k, e in enumerate(exps):
        timed_body(a, k, e[2], e[1])
    return make_rom(a.finish())


if __name__ == "__main__":
    nop = lambda a: a.nop()
    exps = []
    for region in (0x02010000, 0x00000000, 0x03004000):
        for n in (16, 32, 64):
            exps.append((region, n, nop))
    open(sys.argv[1], "wb").write(build(exps))
