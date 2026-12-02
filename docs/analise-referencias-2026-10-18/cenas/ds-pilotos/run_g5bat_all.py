"""Batalha da geração 5 em pares, pelo piloto: contato e menu (g5.par) -> arena -> juiz -> posições -> escolha dos Pokémon -> FIGHT nos dois -> um turno -> A desiste (RUN, YES) -> os dois voltam à arena. Uma linha BAT5 por par. Uso: run_g5bat_all.py A-B [A-B ...]"""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); import dspaths; S = dspaths.WORK; sys.path.insert(0, D)
import g5, g5t_live
from lv import Live
from PIL import Image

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
    L.run(1200)                                                                  # os dois nas marcas: o jogo abre a escolha dos Pokémon
    n_poke = (1, 2, 3, 3)[int(os.environ.get("G5FORMATO", "0"))]                  # Single 1, Double 2, Triple 3, Rotation 3: cada Pokémon é "tocar no slot" e "tocar em ENTER" (menu "Do what with X?")
    for x, y in ((60, 23), (190, 33), (60, 80), (190, 80), (60, 128), (190, 128))[:n_poke]: L.tap("ab", x, y, 8); L.run(80); L.tap("ab", 200, 133, 8); L.run(80)
    foto("escolha"); L.tap("ab", 215, 180, 8); L.run(120); L.run(600)
    ok = False
    for i in range(14):
        L.key("ab", "a", 4); L.run(200)
        a, b = L.shot()
        if g5.luta(a) and g5.luta(b): ok = True; break
    rel["fight"] = ok; foto("fight")
    if not ok: return
    L.key("ab", "a", 4); L.run(60); L.key("ab", "a", 4); L.run(60)               # FIGHT, primeiro golpe
    turno = False
    for k in range(40):
        L.run(150); a, b = L.shot()
        if k % 5 == 4: snaps.append((f"turno {k+1}", a.copy(), b.copy()))
        if k >= 3 and g5.luta(a) and g5.luta(b): turno = True; break
        if k >= 3 and g5.arena(a) and g5.arena(b) and not g5.luta(a) and not g5.luta(b): turno = "fim"; break   # o primeiro golpe derrubou e a batalha acabou (WIN e LOSE) e os dois voltaram à arena: o sorteio do golpe depende do MAC (a semente da batalha), então também vale
        if k % 2 == 1: L.key("ab", "a", 4)                                        # avança os textos do turno
    rel["turno"] = turno; foto("depois do turno")
    for _ in range(8 if n_poke > 1 else 0): L.key("ab", "b", 4); L.run(80)      # Double e Triple: a tela pode ser a escolha de alvo ou o menu do 2º ou do 3º Pokémon, que não tem RUN; B várias vezes volta ao menu do 1º (no 1º, B não faz nada)
    L.tap("a", 128, 172, 8); L.run(150); foto("RUN")                              # RUN
    for k in range(4): L.key("a", "a", 4); L.run(150)                             # texto e YES
    foto("YES")
    ok = False
    for k in range(60):
        L.key("ab", "a", 4); L.run(180); a, b = L.shot()
        if g5.arena(a) and g5.arena(b) and not g5.luta(a) and not g5.luta(b): ok = True; break
    rel["desistiu"] = ok; foto("fim")

for par in sys.argv[1:]:
    ga, gb = par.split("-"); tag = f"{ga}_{gb}{os.environ.get('SUF', '')}"; pasta = f"{S}/live/b5_{tag}"; t0 = time.time(); rel = {}
    subprocess.run(["rm", "-rf", pasta]); os.makedirs(pasta, exist_ok=True)
    g5t_live.sobe(pasta, ga, gb); L = None
    try:
        res = g5.par(pasta, ga, gb, f"{S}/res/b5_{tag}_arena", "a", False)
        rel["arena"] = (res[0], res[1])
        L = Live(pasta)
        snaps = []
        if res[0] and res[1]:
            try: batalha(L, rel, snaps)
            finally:
                if snaps:
                    W = Image.new("RGB", (520 * len(snaps), 384), (255, 0, 255))
                    for k, (nm, a, b) in enumerate(snaps): W.paste(a.crop((0, 0, 256, 384)), (k * 520, 0)); W.paste(b.crop((0, 0, 256, 384)), (k * 520 + 260, 0))
                    W.save(f"{S}/res/b5_{tag}_passos.png")
        L.shot(); Image.open(f"{pasta}/view.png").save(f"{S}/res/b5_{tag}.png")
    except BaseException as e:
        rel["erro"] = repr(e)[:120]
    try: Live(pasta).quit()
    except BaseException: pass
    time.sleep(3)
    print(f"BAT5 {ga} (A) x {gb} (B): {rel} ({time.time()-t0:.0f}s)", flush=True)
