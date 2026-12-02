#!/usr/bin/env python3
"""Ponta a ponta sob Xephyr (precisa do Xephyr e do python-xlib): abre o mesmo jogo duas vezes (perfil 1 e perfil 2, cada um com o seu save), as
duas janelas se conectam pelo socket e mostram "conectado com ..." no título; fechar uma faz a outra voltar a esperar.
Uso: tests/e2e_link.py build/<jogo> ROM"""
import os, shutil, subprocess, sys, tempfile, time
from Xlib import X, display
binp, rom = sys.argv[1:3]
num = next(n for n in range(100, 200) if not os.path.exists(f"/tmp/.X11-unix/X{n}")); D = f":{num}"
xs = subprocess.Popen(["Xephyr", D, "-screen", "1000x700", "-ac", "-noreset"], stderr=subprocess.DEVNULL)
work = tempfile.mkdtemp(); procs = [xs]
def titulos():
    d = display.Display(D); out = []
    def walk(w, depth=0):
        try:
            a = w.get_attributes()
            n = w.get_full_property(d.intern_atom("_NET_WM_NAME"), 0)
            n = n.value.decode("utf-8", "replace") if n else str(w.get_wm_name() or "")
            if depth > 0 and a.map_state == X.IsViewable and n: out.append(n)
            for c in w.query_tree().children: walk(c, depth + 1)
        except Exception: pass
    walk(d.screen().root); d.close(); return out
def conectado(titulo): return "conectado com" in titulo or "connected to" in titulo          # o título segue o idioma do menu: inglês (padrão) ou português
def aguardando(titulo): return "aguardando" in titulo or "waiting for another game" in titulo

def espera(pred, s=15):
    for _ in range(int(s * 4)):
        t = titulos()
        if pred(t): return t
        time.sleep(0.25)
    return titulos()
ok = False
try:
    for _ in range(40):
        try: display.Display(D).close(); break
        except Exception: time.sleep(0.25)
    env = dict(os.environ, DISPLAY=D, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="x11", XDG_RUNTIME_DIR=work)
    os.makedirs(work, mode=0o700, exist_ok=True)
    cmd = [binp, rom, "--config", work + "/c.cfg", "--scale", "2", "--link"]
    a = subprocess.Popen(cmd + ["--save", work + "/a.sav", "--perfil", "1"], env=env, stderr=subprocess.DEVNULL); procs.append(a)
    t = espera(lambda t: any(aguardando(x) for x in t))
    print("1 janela:", t)
    b = subprocess.Popen(cmd + ["--save", work + "/b.sav", "--perfil", "2"], env=env, stderr=subprocess.DEVNULL); procs.append(b)
    t = espera(lambda t: sum(conectado(x) for x in t) >= 2)
    print("2 janelas:", t)
    ok = sum(conectado(x) for x in t) >= 2
    b.terminate(); b.wait(5)
    t = espera(lambda t: any(aguardando(x) for x in t) and not any(conectado(x) for x in t))
    print("depois de fechar a 2ª:", t)
    ok = ok and any(aguardando(x) for x in t)
    print("RESULTADO:", "OK" if ok else "FALHOU")
finally:
    for p in procs:
        if p.poll() is None: p.terminate()
    shutil.rmtree(work, ignore_errors=True)
sys.exit(0 if ok else 1)
