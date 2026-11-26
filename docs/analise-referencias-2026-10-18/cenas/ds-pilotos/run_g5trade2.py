import sys, os, time, subprocess, numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); import dspaths; S = dspaths.WORK; sys.path.insert(0, D)
from lv import Live
import rot, g5t_live
from PIL import Image
import dspaths; R = dspaths.REPO
import ds_paths

def msg_oferta(img):
    a = np.asarray(img.convert("RGB").crop((4, 198, 252, 234)), dtype=int)
    return float((a.min(axis=2) > 225).mean()) >= 0.6

def painel(img):
    a = np.asarray(img.convert("RGB").crop((170, 343, 240, 355)), dtype=float).reshape(-1, 3).mean(axis=0)
    if (a[2] - a[0]) >= 12: return True   # o botão SHOW (azulado) só existe com o painel do Pokémon aberto
    r = np.asarray(img.convert("RGB").crop((176, 222, 250, 342)), dtype=float)   # a cor do painel muda com o Pokémon (roxo para Kyurem): o painel aberto escurece a coluna da direita, que na lista é cinza-claro
    return float((r.mean(axis=2) < 140).mean()) >= 0.4

POS_JOGO = {"White": (106, 58), "White2": (106, 58), "Black": (106, 58), "Black2": (136, 33)}   # preferência inicial por jogo (o layout da lista muda com o jogo e com o estado)
POS_LADO = {"a": (106, 58), "b": (106, 58)}
CAND = [(106, 58), (106, 36), (140, 36), (106, 33), (136, 33), (108, 76), (140, 76), (77, 33), (77, 58)]

MESMO_JOGO = False   # pares do mesmo jogo (saves iguais): o lado B oferece outro Pokémon que o A, para a troca deixar rastro nos saves
def oferece(L):
    """cada lado, um de cada vez: testa as posições candidatas (a preferida primeiro) até o painel do Pokémon abrir e o SHOW funcionar (se aparece 'The Pokémon cannot be traded.', tenta a próxima); devolve os lados que ofereceram"""
    feitos = []; usado = {}
    for s in ("a", "b"):
        ordem = [POS_LADO[s]] + [p for p in CAND if p != POS_LADO[s]]
        if MESMO_JOGO and s == "b" and "a" in usado: ordem = [p for p in ordem if p != usado["a"]]
        for pos in ordem:
            L.tap(s, pos[0], pos[1], 8); L.run(250)
            a, b = L.shot(); im = a if s == "a" else b
            if not painel(im):
                L.key(s, "a", 4); L.run(250); L.tap(s, pos[0], pos[1], 8); L.run(250)
                a, b = L.shot(); im = a if s == "a" else b
            if not painel(im): continue
            L.tap(s, 173, 157, 8); L.run(300)
            a, b = L.shot(); im = a if s == "a" else b
            if msg_oferta(im):                                  # "cannot be traded": dispensa a mensagem e tenta outro
                L.key(s, "a", 4); L.run(200); continue
            feitos.append(s); usado[s] = pos; break
    return feitos

def troca(L):
    """a partir da mensagem 'Please choose your Pokémon to offer': oferece o primeiro, confirma e troca (as duas janelas em passo de bloqueio)"""
    L.key("ab", "a", 4); L.run(200)
    oferece(L)
    L.tap("ab", 215, 180, 8); L.run(500)
    L.tap("ab", 205, 61, 8); L.run(500)
    L.tap("ab", 205, 61, 8); L.run(1200)
    L.key("ab", "a", 4); L.run(250)
    L.tap("ab", 62, 45, 8); L.run(400)
    L.tap("ab", 180, 133, 8); L.run(400)
    L.tap("ab", 180, 157, 8); L.run(4500)

def rodar(ga, gb, tag):
    pasta = f"{S}/res/g5s_{tag}"
    subprocess.run(["rm", "-rf", pasta]); os.makedirs(pasta, exist_ok=True)
    srv = g5t_live.sobe(pasta, ga, gb)
    L = Live(pasta); t = 0
    try:
        t = rot.executa(L, g5t_live.A, g5t_live.B, 9500)
        pronto = False
        for _ in range(60):
            L.run(100); t += 100
            a, b = L.shot()
            if msg_oferta(a) and msg_oferta(b): pronto = True; break
        if pronto: troca(L)
        L.shot(); Image.open(f"{pasta}/view.png").save(f"{S}/res/g5s_{tag}.png")
        L.save(); info = L.info()
    except BaseException as e:
        pronto = False; print("ERRO", repr(e)[:200])
    try: L.quit()
    except BaseException: pass
    time.sleep(3)
    return pronto

def comparar(orig, depois):
    out = subprocess.run([sys.executable, f"{R}/docs/analise-referencias-2026-10-18/cenas/save45.py", "compare", orig, depois, "--max", "649"], capture_output=True, text=True, errors="replace").stdout
    return [l.strip() for l in out.splitlines() if "SAIU" in l or "ENTROU" in l]

if __name__ == "__main__":
    for par in sys.argv[1:]:
        ga, gb = par.split("-"); tag = f"{ga}_{gb}"
        t0 = time.time(); ok = rodar(ga, gb, tag); pasta = f"{S}/res/g5s_{tag}"
        sa = comparar(ds_paths.orig_sav(ga), f"{pasta}/a.sav"); sb = comparar(ds_paths.orig_sav(gb), f"{pasta}/b-perfil2.sav")
        print(f"TROCA5 {ga} (A) x {gb} (B): oferta_detectada={ok} A={sa} B={sb} ({time.time()-t0:.0f}s)", flush=True)
