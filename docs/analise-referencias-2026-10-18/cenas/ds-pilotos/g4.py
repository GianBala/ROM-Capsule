"""Pares da geração 4 no Coliseu: cada lado é um gerador (roteiro do seu jogo) dirigido em passo de bloqueio por drive()."""
import sys, os, numpy as np
from PIL import Image
sys.path.insert(0, os.path.dirname(__file__))
from lv import Live

D = os.path.dirname(__file__)
FAM = {"HeartGold": "hg", "SoulSilver": "hg", "Diamond": "dp", "Pearl": "dp", "Platinum": "dp"}
_TM = {"hg": np.asarray(Image.open(f"{D}/tm_leader_hg.png").convert("RGB"), dtype=float), "dp": np.asarray(Image.open(f"{D}/tm_leader_dp.png").convert("RGB"), dtype=float)}

def _reg(img, box): return np.asarray(img.convert("RGB").crop(box), dtype=float)

def leader_menu(img, fam):
    if fam == "hg": d = np.abs(_reg(img, (5, 192 + 5, 250, 192 + 150)) - _TM["hg"]).mean(); return d < 10
    d = np.abs(_reg(img, (160, 6, 245, 52)) - _TM["dp"]).mean(); return d < 14

def in_arena(img):
    a = _reg(img, (20, 20, 236, 130)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    tan = (r >= 176) & (r < 208) & (g >= 152) & (g < 188) & (b >= 108) & (b < 140)   # o piso da quadra
    return float(tan.mean()) >= 0.2

def fight_menu(img):
    a = _reg(img, (0, 192, 256, 384)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return int(((r > 140) & (g < 110) & (b < 110) & (r > g + 70)).sum()) >= 3000

class Side:
    def __init__(s, name, gen): s.name, s.gen, s.wake, s.done, s.send = name, gen, 0, False, None

def drive(L, gens, limit=60000):
    """gens: {'a': gerador, 'b': gerador}. O gerador cede ('key', botão, hold), ('tap', x, y, hold), ('wait', n), ('shot',) -> imagem do próprio lado, ('t',) -> quadro atual."""
    sides = {k: Side(k, g) for k, g in gens.items()}
    t = 0; imgs = None
    def shot():
        nonlocal imgs
        a, b = L.shot(); imgs = {"a": a.copy(), "b": b.copy()}
    while not all(s.done for s in sides.values()) and t < limit:
        for s in sides.values():
            while not s.done and s.wake <= t:
                try:
                    req = s.gen.send(s.send) if s.send is not None else next(s.gen)
                except StopIteration:
                    s.done = True; break
                s.send = None
                if req[0] == "key": L.key(s.name, req[1], req[2])
                elif req[0] == "tap": L.tap(s.name, req[1], req[2], req[3])
                elif req[0] == "wait": s.wake = t + req[1]
                elif req[0] == "shot": shot(); s.send = imgs[s.name]
                elif req[0] == "t": s.send = t
        pend = [s.wake for s in sides.values() if not s.done and s.wake > t]
        if not pend: continue
        n = min(pend) - t; L.run(n); t += n
    return t

def key(k, hold=4, wait=14):
    yield ("key", k, hold); yield ("wait", wait)

def passos(k, n, hold=16, wait=60):
    for _ in range(n): yield from key(k, hold, wait)

def entrar(g):
    yield ("wait", 700); yield from key("start", 4, 150)
    for _ in range(3): yield from key("a", 4, 150)
    for _ in range(6): yield from key("b", 4, 200)      # o Diário (Diamond, Pearl, Platinum) tem uma página por sessão e cada A vira uma página: B fecha; no mundo, B não faz nada
    yield ("wait", 450)

def ate_npc(g):
    if FAM[g] == "hg":
        yield from passos("left", 12, 16, 28); yield from passos("right", 5, 16, 30)
    else:
        yield from passos("right", 5, 16, 60)
    yield from key("up", 12, 40); yield from key("a", 4, 160)
    if FAM[g] == "dp":
        r = _reg((yield ("shot",)), (20, 150, 230, 184))
        if (r.min(axis=2) > 225).mean() < 0.4:                    # ninguém respondeu (sem a caixa de fala): este save parte um passo mais à direita
            yield from passos("left", 1, 16, 40); yield from key("up", 4, 40); yield from key("a", 4, 160)

def colisseu(g, role):
    """do mundo até estar dentro da arena (role 'leader' ou 'joiner')"""
    yield from entrar(g); yield from ate_npc(g)
    lider_ok = False
    for i in range(90):
        if role == "leader" and not lider_ok:
            img = yield ("shot",)
            if leader_menu(img, FAM[g]):
                yield from key("down", 6, 30); yield from key("a", 4, 200); lider_ok = True; continue
        yield from key("a", 4, 130 if i < 40 else 250)
        if role == "joiner" or lider_ok:
            img = yield ("shot",)
            if in_arena(img): return
    return

def marcas(g, role):
    """dentro da arena: vai à marca e dispara; o líder fica à esquerda, o outro à direita"""
    yield from key("up", 60, 80)
    yield from passos("down", 2)
    yield from passos("left" if role == "leader" else "right", 3)
    if FAM[g] == "dp":
        yield from passos("up", 1); yield from passos("up", 1); yield from passos("down", 1)

def fluxo(g, role):
    yield from colisseu(g, role)
    yield ("wait", 150)
    yield from marcas(g, role)
    yield ("wait", 3000)

def par(pasta, ga, gb, saida):
    """A entra no grupo, B é o líder. Devolve (ok_a, ok_b, quadros): ok = a tela de luta apareceu no lado"""
    L = Live(pasta)
    t = drive(L, {"a": fluxo(ga, "joiner"), "b": fluxo(gb, "leader")})
    a, b = L.shot()
    a.save(f"{saida}_a.png"); b.save(f"{saida}_b.png")
    return fight_menu(a), fight_menu(b), t
