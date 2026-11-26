"""Troca na Union Room da família HGSS (HeartGold e SoulSilver): o outro avatar anda pelo lado esquerdo da sala; persegue por imagem (qualquer pixel que não é piso, fora do próprio sprite)."""
import sys, os, numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
from g4 import drive, key, passos, entrar, _reg
from g4trade import verde, dialogo
from lv import Live

def outro_hg(img):
    """(dx, dy em casas, cx, cy) do outro avatar em relação ao próprio (centro ~(127,86)), ou None"""
    a = _reg(img, (0, 0, 256, 108)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    piso = (g > r + 30) & (g > b + 30)
    m = ~piso & (a.mean(axis=2) > 18)
    mask = np.zeros_like(m); mask[4:100, 20:236] = True
    mask[66:104, 112:143] = False          # o próprio sprite
    m &= mask
    ys, xs = np.nonzero(m)
    if len(ys) < 14: return None
    cx, cy = float(np.median(xs)), float(np.median(ys))
    return round((cx - 127) / 16), round((cy - 84) / 16), cx, cy, len(ys)


def outro_cc(img):
    """Como outro_hg, mas por componentes conexos do tamanho de um sprite: ignora a faixa da parede e outras áreas grandes que não são piso. Devolve (dx, dy, cx, cy, área) do mais próximo do próprio avatar, ou None."""
    from scipy import ndimage
    a = _reg(img, (0, 0, 256, 192)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    piso = (g > r + 30) & (g > b + 30)
    lum = a.mean(axis=2)
    m = ~piso & (lum > 18)
    m[62:108, 110:145] = False             # o próprio sprite e o anel dos pés
    m[:22, 222:] = False                   # ícone de sinal
    m = ndimage.binary_closing(m, structure=np.ones((3, 3)), iterations=1)
    lab, n = ndimage.label(m, structure=np.ones((3, 3)))
    melhor = None
    for i in range(1, n + 1):
        ys, xs = np.nonzero(lab == i)
        area = len(ys)
        if area < 40: continue
        w = xs.max() - xs.min() + 1; h = ys.max() - ys.min() + 1
        if w > 28 or h > 36 or w < 6 or h < 10: continue          # não é um sprite (parede, faixa, texto)
        if xs.min() <= 0 or xs.max() >= 255 or ys.min() <= 0 or ys.max() >= 191: continue   # cortado pela borda da tela
        if int((lum[ys, xs] < 80).sum()) < 3: continue           # o sprite tem contorno escuro; o anel amarelo do ponto de entrada e outras manchas claras não
        cx, cy = float(np.median(xs)), float(np.median(ys))
        dx, dy = round((cx - 127) / 16), round((cy - 84) / 16)
        d = abs(dx) + abs(dy)
        if melhor is None or d < melhor[0]: melhor = (d, (dx, dy, cx, cy, area))
    return melhor[1] if melhor else None

def entrar_union_hg(g):
    yield from entrar(g)
    yield from key("a", 4, 200)
    for i in range(60):
        img = yield ("shot",)
        if verde(img): return
        yield from key("a", 4, 200)

def persegue_hg(g, log=None):
    """anda até ficar ao lado do outro avatar, vira para ele e aperta A; devolve True quando aparece o diálogo"""
    for i in range(160):
        img = yield ("shot",)
        p = outro_cc(img)
        if log: log.write(f"{i} avatar={p}\n"); log.flush()
        if p is None: yield ("wait", 60); continue
        dx, dy = p[0], p[1]
        if abs(dx) + abs(dy) == 1:
            k = "right" if dx == 1 else "left" if dx == -1 else "down" if dy == 1 else "up"
            yield from key(k, 4, 30); yield from key("a", 4, 120)
            img = yield ("shot",)
            if log: log.write(f"   fala {k}: dialogo={dialogo(img)}\n"); log.flush()
            if dialogo(img): return True
            continue
        if dy != 0 and (abs(dy) >= abs(dx) or dx == 0): yield from passos("down" if dy > 0 else "up", 1, 16, 40)
        else: yield from passos("right" if dx > 0 else "left", 1, 16, 40)
    return False

def menu_hg(img):          # caixa branca do menu (Greet, Draw, Battle, Trade...) à direita da tela de cima
    a = _reg(img, (190, 6, 254, 112)); return float((a.min(axis=2) > 225).mean()) >= 0.5

def iniciador_hg(g):
    from g4trade import sala_troca
    yield from entrar_union_hg(g)
    yield ("wait", 2000)
    ok = yield from persegue_hg(g, None)
    yield ("wait", 900)
    for i in range(10):                                 # o menu já pode estar aberto: só aperta 'a' enquanto ele não aparece
        img = yield ("shot",)
        if menu_hg(img): break
        yield from key("a", 4, 250)
    for _ in range(3): yield from key("down", 4, 20)
    yield from key("a", 4, 300)                         # Trade
    yield from sala_troca(g)
