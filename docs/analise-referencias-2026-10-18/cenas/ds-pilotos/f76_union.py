"""F7.6 (melhor esforço): os outros recursos da Union Room da geração 4 entre duas janelas, além da troca e da batalha.
O menu que abre depois do contato (família Diamond, Pearl e Platinum) tem GREET, DRAW, BATTLE, TRADE, RECORDS e CANCEL; este piloto escolhe uma das opções
que ainda não tinham sido tentadas, deixa o outro lado só aceitar (A espaçado) e grava as telas dos dois lados para olhar e para conferir o resultado.

Uso: f76_union.py OPCAO JOGO_A JOGO_B [QUADROS_POR_PASSO]      OPCAO = greet | draw | records
Saída: DS_WORK/res/f76/<opção>_<A>_<B>/ com uma captura de cada lado a cada passo (a_NNN.png e b_NNN.png), mais os saves no fim.
Os jogos de partida são cópias dos saves do usuário (live.py nunca abre o original); o A inicia o contato (persegue o avatar do B)."""
import sys, os, time, subprocess, hashlib
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
S = dspaths.WORK
from g4 import drive, key
import g4trade, g4hg
from g4trade import menu_dp, dialogo, outro_avatar, verde
from lv import Live

OPCAO = {"greet": 0, "draw": 1, "records": 4}


def entrar_union(g):
    """do título até dentro da Union Room (piso verde). Diferente do g4trade.entrar_union: depois do Continue o Diário (uma página por sessão, cada A vira uma página) é fechado com B, porque os
    saves de hoje têm vários e três A não bastam. Devolve True se chegou à sala."""
    yield ("wait", 700); yield from key("start", 4, 150)
    for _ in range(3): yield from key("a", 4, 150)
    for _ in range(6): yield from key("b", 4, 200)
    yield ("wait", 450)
    yield from key("a", 4, 200)
    for i in range(30):
        img = yield ("shot",)
        if verde(img): return True
        yield from key("a", 4, 200)
    return False


def iniciador(g, n, sai, passos=40, espera=250):
    """do mundo até o contato com o outro avatar, escolhe a opção n do menu e depois só aperta A (espaçado), gravando uma captura por passo"""
    if not (yield from entrar_union(g)):
        open(f"{sai}/FALHA_entrada_a.txt", "w").write("o lado A não chegou à Union Room"); return
    yield ("wait", 2500)
    for i in range(120):
        img = yield ("shot",)
        p = g4hg.outro_cc(img) or outro_avatar(img)
        if p is None:
            yield ("wait", 60); continue
        dx, dy = p[0], p[1]
        if abs(dx) + abs(dy) == 1:
            k = "right" if dx == 1 else "left" if dx == -1 else "down" if dy == 1 else "up"
            yield from key(k, 4, 30); yield from key("a", 4, 120)
            img = yield ("shot",)
            if dialogo(img): break
            continue
        if dy != 0 and (abs(dy) >= abs(dx) or dx == 0):
            for _ in range(1): yield from key("down" if dy > 0 else "up", 16, 40)
        else:
            yield from key("right" if dx > 0 else "left", 16, 40)
    yield ("wait", 900)
    for i in range(10):
        img = yield ("shot",)
        if menu_dp(img): break
        yield from key("a", 4, 250)
    img = yield ("shot",); img.save(f"{sai}/a_menu.png")
    for _ in range(n): yield from key("down", 4, 20)
    yield from key("a", 4, 300)
    for i in range(passos):
        img = yield ("shot",); img.save(f"{sai}/a_{i:03d}.png")
        yield from key("a", 4, espera)


def respondedor(g, sai, passos=40, espera=200):
    if not (yield from entrar_union(g)):
        open(f"{sai}/FALHA_entrada_b.txt", "w").write("o lado B não chegou à Union Room"); return
    yield ("wait", 2500)
    for i in range(passos + 20):
        img = yield ("shot",); img.save(f"{sai}/b_{i:03d}.png")
        yield from key("a", 4, espera)


def main():
    opc, ga, gb = sys.argv[1], sys.argv[2], sys.argv[3]
    passos = int(sys.argv[4]) if len(sys.argv) > 4 else 40
    tag = f"{opc}_{ga}_{gb}_{int(time.time())}"
    sai = f"{S}/res/f76/{tag}"; os.makedirs(sai, exist_ok=True)
    pasta = f"{S}/live/f76_{tag}"
    srv = subprocess.Popen([sys.executable, f"{D}/live.py", "serve", pasta, ga, gb], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    while not (os.path.exists(f"{pasta}/ra/out.txt") and os.path.exists(f"{pasta}/rb/out.txt")):
        time.sleep(0.5)
        if time.time() - t0 > 60: srv.kill(); print("sessão não subiu"); return
    L = Live(pasta)
    try:
        t = drive(L, {"a": iniciador(ga, OPCAO[opc], sai, passos), "b": respondedor(gb, sai, passos)}, limit=120000)
        if opc == "draw":                                               # a lousa compartilhada: um traço de cada lado (o drag só agenda o movimento; o run dos dois o executa em lockstep)
            for lado, traco in (("a", "drag 40 40 200 100 60 20"), ("b", "drag 60 110 190 30 60 20")):
                L._wait(lado, L._send(lado, traco)); L.run(400)
                a, b = L.shot(); a.save(f"{sai}/desenho_{lado}_a.png"); b.save(f"{sai}/desenho_{lado}_b.png")
        L.save(); a, b = L.shot(); a.save(f"{sai}/fim_a.png"); b.save(f"{sai}/fim_b.png")
        print(f"F76 {opc} {ga} x {gb}: {t} quadros, telas em {sai}")
    except BaseException as e:
        print("ERRO", repr(e)[:300])
    try: L.quit()
    except BaseException: pass


if __name__ == "__main__":
    main()
