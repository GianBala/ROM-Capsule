last_regs = []
import subprocess
def program(seed, thumb):
    out = subprocess.run(["./cgprog", str(seed), str(thumb)], capture_output=True, text=True).stdout.split()
    w = [int(x, 16) for x in out]
    global last_regs
    last_regs = w[40:]; w = w[:40]
    if thumb == 1:
        h = []
        for x in w: h += [x & 0xFFFF, x >> 16]
        return h
    return w
