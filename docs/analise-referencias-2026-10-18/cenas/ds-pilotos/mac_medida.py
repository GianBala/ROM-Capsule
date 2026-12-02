"""F0.2 do plano de até 4 janelas (TJ-MAC-1 a 3): o jogo guarda ou mostra o endereço MAC do aparelho? Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso: mac_medida.py JOGO [JOGO...]      JOGO = Diamond Pearl Platinum HeartGold SoulSilver Black White Black2 White2
Para cada jogo roda o MESMO roteiro (título, Continue e, nos que estão diante da atendente, a entrada na Union Room) com o relógio fixo e duas variantes de MAC (POKE_FW_MAC):
  A = o de antes (00:09:BF:00:00:01) e B = o novo (00:09:BF:<jogo>:00:01, nds_mac_game_byte), e depois uma terceira rodada em que o save que saiu da A é aberto com o MAC B.
Confere (1) se os 6 bytes de cada MAC aparecem no save que saiu e na RAM principal; (2) se as telas (Continue e Union Room) são iguais com A e B; (3) se os saves que saem de A e de B são iguais byte a byte;
(4) se o save que saiu de A abre com o MAC B nas mesmas telas. Imprime uma linha por jogo e termina com o veredito: 'o jogo não guarda nem mostra o MAC' ou o que mudou."""
import sys, os, shutil, subprocess, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import numpy as np
from PIL import Image
import dspaths, solo

CLOCK = "2026-12-02T12:00"
BYTE = {"Diamond": 1, "Pearl": 2, "Platinum": 3, "HeartGold": 4, "SoulSilver": 5, "Black": 6, "White": 7, "Black2": 8, "White2": 9}
UNION = {"Diamond": "4", "Pearl": "4", "HeartGold": "4", "SoulSilver": "4", "White": "5", "Black2": "5"}   # os saves diante da atendente da Union Room; os outros (Platinum no Pal Park, Black e White 2 no Laboratório) só vão até o Continue
RES = dspaths.WORK + "/res/mac"


def reg(img, box): return np.asarray(img.convert("RGB").crop(box), dtype=float)

def verde4(img):
    a = reg(img, (0, 0, 256, 130)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((g > r + 40) & (g > b + 40)).mean()) >= 0.30

def sala5(img):
    a = reg(img, (0, 0, 256, 120)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((g > r + 35) & (b > r + 25) & (g > 150)).mean()) >= 0.5


def exe(g): return f"{dspaths.REPO}/games/Pokemon-{g}/build/poke{g.lower()}.exe"


def roda(g, mac, sav_in, tag):
    """uma sessão: devolve (caminho do save que saiu, imagens por etapa, RAM principal)"""
    pasta = f"{RES}/{g}_{tag}"
    shutil.rmtree(pasta, ignore_errors=True); os.makedirs(pasta)
    sav = f"{pasta}/jogo.sav"; shutil.copy(sav_in, sav)
    os.environ["SOLO_ENV"] = f"POKE_FW_MAC={mac},CLOCK_UNUSED=1"
    os.environ["CLOCK"] = CLOCK
    srv = subprocess.Popen([sys.executable, "-I", f"{D}/solo.py", "serve", pasta, exe(g), dspaths.rom(g), sav], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=dict(os.environ))
    for _ in range(200):
        if os.path.exists(f"{pasta}/out.txt"): break
        time.sleep(0.1)
    def run(n): solo.wait(pasta, solo.send(pasta, f"run {n}"))
    def key(k, h=4, w=150): solo.wait(pasta, solo.send(pasta, f"key {k} {h}")); run(w)
    def foto(nome):
        n = solo.shot(pasta); os.replace(f"{pasta}/shots/{n:04d}.png", f"{pasta}/{nome}.png"); return Image.open(f"{pasta}/{nome}.png").convert("RGB")
    imgs = {}
    run(700); key("start");
    gen = UNION.get(g)
    if gen == "5":
        for _ in range(2): key("a")
    else:
        for _ in range(3): key("a")
        for _ in range(6): key("b", 4, 200)
    run(450)
    imgs["continue"] = foto("continue")
    if gen:
        key("a", 4, 200)
        ok = verde4 if gen == "4" else sala5
        for _ in range(60):
            img = foto("tentativa")
            if ok(img): break
            key("a", 4, 250)
        run(1500)
        imgs["union"] = foto("union")
        imgs["union_ok"] = ok(imgs["union"])
    solo.wait(pasta, solo.send(pasta, "save")); run(300)
    dump = f"{pasta}/ram.bin"
    solo.wait(pasta, solo.send(pasta, f"dump 9 0x02000000 0x400000 {dump}"))
    solo.cmd(pasta, ["quit"]); srv.wait(timeout=60)
    ram = open(dump, "rb").read() if os.path.exists(dump) else b""
    return sav, imgs, ram


def difere(a, b):
    return float(np.abs(np.asarray(a, dtype=int) - np.asarray(b, dtype=int)).mean())


def faixas(a, b, max_n=8):
    """as faixas de bytes em que os dois saves diferem: [(início, tamanho)]"""
    f, i, n = [], 0, min(len(a), len(b))
    while i < n:
        if a[i] != b[i]:
            j = i
            while j < n and a[j] != b[j]: j += 1
            f.append((i, j - i)); i = j
        else: i += 1
    return f[:max_n], len(f)


def mede(g):
    mA = bytes([0x00, 0x09, 0xBF, 0x00, 0x00, 0x01]); mB = bytes([0x00, 0x09, 0xBF, BYTE[g], 0x00, 0x01])
    fa, fb = mA.hex(), mB.hex()
    orig = dspaths.orig_sav(g)
    do = open(orig, "rb").read()
    sa, ia, ra = roda(g, fa, orig, "A")
    sb, ib, rb = roda(g, fb, orig, "B")
    sc, ic, rc = roda(g, fb, sa, "C")                       # o save que saiu da A, aberto com o MAC B...
    sd, idd, rd = roda(g, fa, sa, "D")                      # ...e com o MAC A (a comparação justa: o mesmo save, só o MAC muda)
    da, db = open(sa, "rb").read(), open(sb, "rb").read()
    dc, dd = open(sc, "rb").read(), open(sd, "rb").read()
    no_orig = (mA in do, mB in do)
    achou = {n: (m in d, m in r) for n, m, d, r in [("A", mA, da, ra), ("B", mB, db, rb)]}
    fx, nf = faixas(da, db)
    tel = {k: difere(ia[k], ib[k]) for k in ia if k != "union_ok"}
    telcd = {k: difere(ic[k], idd[k]) for k in ic if k in idd and k != "union_ok"}
    fcd, ncd = faixas(dc, dd)
    linhas = [f"{g:11s} MAC no save de origem (A,B): {no_orig} | no save que saiu (A,B): {achou['A'][0]},{achou['B'][0]} | na RAM: {achou['A'][1]},{achou['B'][1]}",
              f"            saves A x B: {nf} faixas {fx} | telas A x B: " + ", ".join(f"{k}={v:.3f}" for k, v in tel.items()),
              "            o mesmo save com MAC B x MAC A: telas " + ", ".join(f"{k}={v:.3f}" for k, v in telcd.items()) + f" | saves: {ncd} faixas {fcd}"
              + (f" | Union Room: A={ia.get('union_ok')} B={ib.get('union_ok')} C={ic.get('union_ok')} D={idd.get('union_ok')}" if "union_ok" in ia else "")]
    print("\n".join(linhas), flush=True)
    problemas = []
    if achou["A"][0] or achou["B"][0]: problemas.append("o MAC aparece no save")
    if nf: problemas.append(f"os saves A e B diferem ({nf} faixas)")
    if any(v > 0.5 for v in tel.values()): problemas.append("telas A x B diferentes")
    if any(v > 0.5 for v in telcd.values()) or ncd: problemas.append("o mesmo save abre diferente com o MAC trocado")
    if "union_ok" in ia and not (ia["union_ok"] and ib["union_ok"] and ic["union_ok"] and idd["union_ok"]): problemas.append("não entrou na Union Room em alguma rodada")
    return problemas


if __name__ == "__main__":
    jogos = sys.argv[1:] or list(BYTE)
    tudo = {}
    for g in jogos:
        tudo[g] = mede(g)
    print("--")
    for g, p in tudo.items():
        print(g, "->", "o jogo não guarda nem mostra o MAC" if not p else "; ".join(p))
    sys.exit(1 if any(tudo.values()) else 0)
