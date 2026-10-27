"""tprog.py: monta programas de teste de tempo para os executores tcpu_* (T_PROGFILE). Uso: from tprog import *; run(prog_words, regs, code=..., ...) -> lista de (pc, dt_melonDS, dt_nosso) por passo."""
import os, struct, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
TCPU = os.environ.get("TCPU", "./bin_tcpu")           # pasta com tcpu_mel e tcpu_ours (build_tcpu.sh)
IDLE = os.environ.get("IDLE", "./bin/idle.nds")       # ROM ociosa (mk_idle.py)
TW = os.environ.get("TW", "/tmp/tcpu_work")           # pasta de trabalho
def run(words, regs=None, cpsr=0x1F, code=0x02001000, base=0x02002000, cpu9=1, thumb=0, steps=16, env=None, rom=None):
    regs = list(regs or []) + [0] * 15
    regs = regs[:15]
    hdr = struct.pack("<16I", *(regs + [cpsr]))
    body = b"".join(struct.pack("<I", w & 0xFFFFFFFF) for w in words[:64])
    path = TW + "/prog.bin"; os.makedirs(TW, exist_ok=True)
    open(path, "wb").write(hdr + body)
    out = []
    for t in ("mel", "ours"):
        e = dict(os.environ, T_CODE="%x" % code, T_BASE="%x" % base, T_PROGFILE=path)
        e.update(env or {})
        if t == "ours": e["T_TIMING"] = "1"
        subprocess.run([f"{TCPU}/tcpu_{t}", rom or IDLE, str(cpu9), str(thumb), "1", "1", TW, str(steps)], env=e, check=True)
        d = open(TW + "/" + ("m.bin" if t == "mel" else "o.bin"), "rb").read()
        out.append([struct.unpack_from("<II", d, i * 8) for i in range(steps)])
    return [(m[0], m[1], o[1], o[0]) for m, o in zip(*out)]
def show(res, upto=None):
    for i, (pc, dm, do, pco) in enumerate(res[:upto]):
        print(f"{i:2} pc={pc:#x}{'' if pc == pco else '/' + hex(pco)} mel {dm:3} nosso {do:3}{'  <<<' if dm != do else ''}")
