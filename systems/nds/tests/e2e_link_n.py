#!/usr/bin/env python3
"""Ponta a ponta sob Xephyr (precisa do Xephyr e do python-xlib) do GRUPO de até 4 janelas do DS: abre o mesmo jogo N vezes (perfis 1 a N, cada um com o seu save), uma de cada vez, e confere pelos títulos
das janelas que (1) a 1ª espera outro jogo; (2) a cada janela nova TODAS ficam conectadas ("connected to ..."), de 2 até N; (3) ao fechar as janelas de trás para a frente, as que sobram seguem conectadas
até restar uma, que volta a esperar ("waiting for another game"). É o equivalente de common/tests/e2e_link.py (2 janelas) para o grupo. Ferramenta de TESTE, código nosso.
Uso: tests/e2e_link_n.py build/<jogo> ROM [N]      (N de 2 a 4; padrão 4). Roda sob um servidor X: xvfb-run -a python3 ... (o Xephyr é aninhado nele)."""
import os, shutil, subprocess, sys, tempfile, time
from Xlib import X, display
binp, rom = sys.argv[1:3]
N = int(sys.argv[3]) if len(sys.argv) > 3 else 4
if not 2 <= N <= 4: sys.exit("N de 2 a 4")
num = next(n for n in range(100, 200) if not os.path.exists(f"/tmp/.X11-unix/X{n}")); D = f":{num}"
xs = subprocess.Popen(["Xephyr", D, "-screen", "1400x800", "-ac", "-noreset"], stderr=subprocess.DEVNULL)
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


def espera(pred, s=40):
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
    cmd = [binp, rom, "--config", work + "/c.cfg", "--scale", "1", "--link"]
    janelas = []
    def abre(k):
        p = subprocess.Popen(cmd + ["--save", f"{work}/j{k}.sav", "--perfil", str(k)], env=env, stderr=subprocess.DEVNULL); procs.append(p); janelas.append(p)
    abre(1)
    t = espera(lambda t: any(aguardando(x) for x in t))
    print("1 janela:", t)
    ok = any(aguardando(x) for x in t)
    for k in range(2, N + 1):
        abre(k)
        t = espera(lambda t: sum(conectado(x) for x in t) >= k)
        bom = sum(conectado(x) for x in t) >= k
        print(f"{k} janelas: {sum(conectado(x) for x in t)} conectadas -> {'ok' if bom else 'FALHOU'}: {t}")
        ok = ok and bom
    for k in range(N, 1, -1):                                    # fecha a última; as k-1 que sobram seguem conectadas (ou, se sobra 1, volta a esperar)
        p = janelas.pop(); p.terminate(); p.wait(5)
        if k - 1 >= 2:
            t = espera(lambda t: sum(conectado(x) for x in t) >= k - 1 and len(t) == k - 1)
            bom = sum(conectado(x) for x in t) >= k - 1
            print(f"depois de fechar a {k}ª: {sum(conectado(x) for x in t)} conectadas de {len(t)} -> {'ok' if bom else 'FALHOU'}: {t}")
        else:
            t = espera(lambda t: any(aguardando(x) for x in t) and not any(conectado(x) for x in t))
            bom = any(aguardando(x) for x in t)
            print(f"depois de fechar a 2ª: {t} -> {'ok' if bom else 'FALHOU'}")
        ok = ok and bom
    print("RESULTADO:", "OK" if ok else "FALHOU")
finally:
    for p in procs:
        if p.poll() is None: p.terminate()
    shutil.rmtree(work, ignore_errors=True)
sys.exit(0 if ok else 1)
