"""Batalha da geração 5 em pares, pelo piloto: contato e menu (g5.par) -> arena -> juiz -> posições -> escolha dos Pokémon -> FIGHT nos dois -> um turno -> A desiste (RUN, YES) -> os dois voltam à arena. Uma linha BAT5 por par. Uso: run_g5bat_all.py A-B [A-B ...]"""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); import dspaths; S = dspaths.WORK; sys.path.insert(0, D)
import g5, g5t_live
from lv import Live
from PIL import Image

import time as _t
PIDS = {}
def acha_pids(pasta):
    r = {}
    pas = pasta.replace("\\", "/")
    for lado in "ab":
        cmd = f"(Get-CimInstance Win32_Process | Where-Object {{ $_.Name -like 'poke*' -and $_.CommandLine -like '*{pas}/r{lado}*' }}).ProcessId"
        o = subprocess.run(["powershell", "-NoProfile", "-Command", cmd], capture_output=True, text=True).stdout.split()
        r[lado.upper()] = int(o[0])
    return r
def cpus():
    r = {}
    for lado, pid in PIDS.items():
        cmd = f"$p = Get-Process -Id {pid}; '{{0}} {{1}}' -f $p.UserProcessorTime.TotalSeconds, $p.PrivilegedProcessorTime.TotalSeconds"
        o = subprocess.run(["powershell", "-NoProfile", "-Command", cmd], capture_output=True, text=True).stdout.strip().replace(",", ".").split()
        r[lado] = (float(o[0]), float(o[1]))
    return r
def medida(L, n):
    c0 = cpus(); t = _t.time(); L.run(n); dt = _t.time() - t; c1 = cpus()
    return round(n / 59.8261 / dt, 2), {k: {'usuario': round(100 * (c1[k][0] - c0[k][0]) / dt), 'nucleo': round(100 * (c1[k][1] - c0[k][1]) / dt)} for k in c0}
def batalha(L, rel, snaps):
    def foto(nome):
        a, b = L.shot(); snaps.append((nome, a.copy(), b.copy())); return a, b
    def anda(lado, tecla, q=12): L.key(lado, tecla, q); L.run(q + 24)
    def ate(cond, passos, q=200):
        for _ in range(passos):
            a, b = L.shot()
            if cond(a, b): return True
            L.run(q)
        return False
    anda("a", "up", 100); anda("b", "up", 100)
    anda("b", "right", 10); anda("b", "right", 10)
    L.key("b", "a", 4); L.run(200); L.key("b", "a", 4); L.run(200)               # fala com o juiz
    for i in range(3): anda("a", "down"); anda("b", "down")
    for i in range(3): anda("a", "left"); anda("b", "right")
    foto("juiz+posicoes")
    rel["arena_x"], rel["arena_cpu"] = medida(L, 1200)
    L.run(1200)                                                                  # os dois nas marcas: o jogo abre a escolha dos Pokémon
    for x, y in ((80, 30), (215, 30), (80, 80), (215, 80), (80, 128), (215, 128)): L.tap("ab", x, y, 8); L.run(60)
    foto("escolha"); L.tap("ab", 215, 180, 8); L.run(120); L.run(600)
    ok = False
    for i in range(14):
        L.key("ab", "a", 4); L.run(200)
        a, b = L.shot()
        if g5.luta(a) and g5.luta(b): ok = True; break
    rel["fight"] = ok; foto("fight")
    if not ok: return
    rel["luta_x"], rel["luta_cpu"] = medida(L, 3000)
    return
    L.key("ab", "a", 4); L.run(60); L.key("ab", "a", 4); L.run(60)               # FIGHT, primeiro golpe
    turno = False
    for k in range(40):
        L.run(150); a, b = L.shot()
        if k % 5 == 4: snaps.append((f"turno {k+1}", a.copy(), b.copy()))
        if k >= 3 and g5.luta(a) and g5.luta(b): turno = True; break
        if k % 2 == 1: L.key("ab", "a", 4)                                        # avança os textos do turno
    rel["turno"] = turno; foto("depois do turno")
    L.tap("a", 128, 172, 8); L.run(150); foto("RUN")                              # RUN
    for k in range(4): L.key("a", "a", 4); L.run(150)                             # texto e YES
    foto("YES")
    ok = False
    for k in range(60):
        L.key("ab", "a", 4); L.run(180); a, b = L.shot()
        if g5.arena(a) and g5.arena(b) and not g5.luta(a) and not g5.luta(b): ok = True; break
    rel["desistiu"] = ok; foto("fim")

for par in sys.argv[1:]:
    ga, gb = par.split("-"); tag = f"{ga}_{gb}{os.environ.get('SUF', '')}"; pasta = f"{S}/live/me_{tag}"; t0 = time.time(); rel = {}
    subprocess.run(["rm", "-rf", pasta]); os.makedirs(pasta, exist_ok=True)
    g5t_live.sobe(pasta, ga, gb); L = None; PIDS.update(acha_pids(pasta))
    try:
        res = g5.par(pasta, ga, gb, f"{S}/res/me_{tag}_arena", "a", False)
        rel["arena"] = (res[0], res[1])
        L = Live(pasta)
        snaps = []
        if res[0] and res[1]:
            try: batalha(L, rel, snaps)
            finally:
                if snaps:
                    W = Image.new("RGB", (520 * len(snaps), 384), (255, 0, 255))
                    for k, (nm, a, b) in enumerate(snaps): W.paste(a.crop((0, 0, 256, 384)), (k * 520, 0)); W.paste(b.crop((0, 0, 256, 384)), (k * 520 + 260, 0))
                    W.save(f"{S}/res/me_{tag}_passos.png")
        rel["info"] = L.info()[0][:40]
        L.shot(); Image.open(f"{pasta}/view.png").save(f"{S}/res/me_{tag}.png")
    except BaseException as e:
        rel["erro"] = repr(e)[:120]
    try: Live(pasta).quit()
    except BaseException: pass
    time.sleep(3)
    import re
    for t in "ab":
        try:
            m = re.search(r"envios=(\d+) leituras=(\d+) \(vazias (\d+)\) esperas=(\d+)", open(f"{pasta}/{t}.err", errors="replace").read())
            rel["sys_" + t] = [int(x) for x in m.groups()] if m else None
        except OSError: rel["sys_" + t] = None
    print(f"MEDIDA {ga} (A) x {gb} (B): {rel} ({time.time()-t0:.0f}s)", flush=True)
