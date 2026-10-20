#!/usr/bin/env python3
"""Ponta a ponta sob Xephyr (precisa do Xephyr e do python-xlib): abre o mesmo jogo duas vezes com o mesmo save. A segunda janela tem de
mostrar a caixa de aviso (o SDL a abre num processo filho) e, com --perfil 2, o jogo abre normal, com "(perfil 2)" no título.
Uso: tests/e2e_perfil.py build/<jogo> ROM"""
import os, subprocess, sys, time, tempfile, shutil
from Xlib import X, display
binp, rom = sys.argv[1:3]
D = ":" + str(70 + os.getpid() % 20)
xeph = subprocess.Popen(["Xephyr", D, "-screen", "800x600", "-ac"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(2)
env = dict(os.environ, DISPLAY=D, SDL_AUDIODRIVER="dummy", XDG_DATA_HOME=tempfile.mkdtemp())
tmp = tempfile.mkdtemp(); sav = tmp + "/e2e.sav"
procs = []
def janelas():
    d = display.Display(D); out = []
    def walk(w, depth=0):
        try:
            a = w.get_attributes()
            g = w.get_geometry()
            nome = w.get_full_property(d.intern_atom("_NET_WM_NAME"), 0)
            nome = nome.value.decode("utf-8", "replace") if nome else str(w.get_wm_name() or "")
            if depth > 0 and a.map_state == X.IsViewable and (nome or g.width > 100): out.append((nome, g.width, g.height))
            for c in w.query_tree().children: walk(c, depth + 1)
        except Exception: pass
    walk(d.screen().root); d.close(); return out
ok = True
try:
    p1 = subprocess.Popen([binp, rom, "--save", sav, "--config", tmp + "/c.cfg"], env=env, stderr=subprocess.PIPE, text=True); procs.append(p1)
    time.sleep(3)
    j1 = janelas(); print("1ª instância:", j1)
    p2 = subprocess.Popen([binp, rom, "--save", sav, "--config", tmp + "/c.cfg"], env=env, stderr=subprocess.PIPE, text=True); procs.append(p2)
    time.sleep(3)
    j2 = janelas(); print("depois da 2ª (mesmo save):", j2)
    nova = [w for w in j2 if w not in j1]
    print("janelas novas:", nova, "| 2ª ainda rodando (caixa aberta):", p2.poll() is None)
    ok = bool(nova) and p2.poll() is None
    kids = subprocess.run(["pgrep", "-P", str(p2.pid)], capture_output=True, text=True).stdout.split()  # o SDL mostra a caixa num processo filho
    print("processos filhos da 2ª (a caixa de aviso):", kids)
    for k in kids: os.kill(int(k), 15)
    p2.terminate(); p2.wait(5)
    p3 = subprocess.Popen([binp, rom, "--save", sav, "--config", tmp + "/c.cfg", "--perfil", "2"], env=env, stderr=subprocess.PIPE, text=True); procs.append(p3)
    time.sleep(3)
    j3 = janelas(); print("com --perfil 2:", j3)
    titulos = [w[0] for w in j3]
    ok = ok and any("perfil 2" in t for t in titulos) and p3.poll() is None
    print("RESULTADO:", "OK" if ok else "FALHOU")
finally:
    for p in procs:
        if p.poll() is None: p.terminate()
    xeph.terminate(); shutil.rmtree(tmp, ignore_errors=True)
sys.exit(0 if ok else 1)
