"""Troca na Union Room da família HGSS (HeartGold e SoulSilver): o outro avatar anda pelo lado esquerdo da sala; persegue por imagem (qualquer pixel que não é piso, fora do próprio sprite)."""
import sys, os, numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
from g4 import drive, key, passos, entrar, _reg
import random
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


def outro_cc(img, par=False):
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
        if par and 18 <= w <= 60 and 10 <= h <= 36 and ys.min() < 108 and ys.max() > 62 and (107 <= xs.max() <= 110 or 144 <= xs.min() <= 147):      # encosta no recorte do próprio sprite: está na coluna ao lado
            k = -1 if xs.max() <= 110 else 1
            return k, round((float(np.median(ys)) - 86) / 13), 127 + 16.0 * k, float(np.median(ys)), area      # uma casa vale 13 pixels na vertical
        if (not 28 < w <= 64 if par else w > 28) or h > 36 or w < 6 or h < 10: continue          # não é um sprite (parede, faixa, texto)
        if xs.min() <= 0 or xs.max() >= 255 or ys.min() <= 0 or ys.max() >= 191: continue   # cortado pela borda da tela
        if int((lum[ys, xs] < 80).sum()) < 3: continue           # o sprite tem contorno escuro; o anel amarelo do ponto de entrada e outras manchas claras não
        cx, cy = float(np.median(xs)), float(np.median(ys))
        if par: cx = min((float(xs.min() + 8), float(xs.max() - 8)), key=lambda x: abs(x - 127))      # dois avatares lado a lado: o mais perto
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

def persegue_hg(g, log=None, par=False, volta=False):
    """anda até ficar ao lado do outro avatar, vira para ele e aperta A; devolve True quando aparece o diálogo"""
    sorte = random.Random(1); sem = 0
    for i in range(160):
        img = yield ("shot",)
        p = outro_cc(img, par)
        if log: log.write(f"{i} avatar={p}\n"); log.flush()
        if p is None:
            if par:                                                 # o par do roteiro fica à esquerda, cortado pela borda da tela; se não estava lá, passeia (sem descer: a entrada fica embaixo)
                sem += 1
                yield from passos("left" if sem < 5 else sorte.choice(("up", "right", "right", "left")), 1 if sem < 5 else 2, 16, 40)
            yield ("wait", 60); continue
        dx, dy = p[0], p[1]
        if abs(dx) + abs(dy) == 1:
            k = "right" if dx == 1 else "left" if dx == -1 else "down" if dy == 1 else "up"
            if not (par and volta):                                 # volta: o mais perto já respondeu e não era o líder ("Spin Trades are so much fun!")
                yield from key(k, 4, 30); yield from key("a", 4, 120)
                img = yield ("shot",)
                if log: log.write(f"   fala {k}: dialogo={dialogo(img)}\n"); log.flush()
                if dialogo(img): return True
            if par:                                                 # só o líder do grupo responde: o outro está do lado dele. Dá a volta e fala com quem está depois
                for lado, conta, cara in ([("up", 1, None), (k, 2, "down")] if dy == 0 else [("left", 1, k), ("right", 2, k)]):
                    yield from passos(lado, conta, 16, 40)
                    if not cara: continue
                    yield from key(cara, 4, 30); yield from key("a", 4, 120)
                    img = yield ("shot",)
                    if dialogo(img): return True
            continue
        h = 16 if not par or i < 8 else sorte.choice((8, 10, 12, 16))   # 16 quadros podem andar duas casas, e aí ele nunca fica na mesma fila do par: varia
        if dy != 0 and (abs(dy) >= abs(dx) or dx == 0): yield from passos("down" if dy > 0 else "up", 1, h, 40)
        else: yield from passos("right" if dx > 0 else "left", 1, h, 40)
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


def casas(img):
    """as casas da sala com alguém, relativas ao próprio: [(dx, dy)]. Vale para um grupo de qualquer formato (uma casa tem 16 pixels na horizontal e 13 na vertical)"""
    from scipy import ndimage
    a = _reg(img, (0, 0, 256, 192)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    m = ~((g > r + 30) & (g > b + 30)) & (a.mean(axis=2) > 18)
    m[:22, 222:] = False                                           # ícone de sinal
    lab, n = ndimage.label(m, structure=np.ones((3, 3)))
    for i, f in enumerate(ndimage.find_objects(lab), 1):           # paredes e o que a borda da tela corta não são gente
        h, w = f[0].stop - f[0].start, f[1].stop - f[1].start
        if w > 84 or h > 66 or f[0].start <= 0 or f[1].start <= 0 or f[1].stop >= 256: m[lab == i] = False
    saida = []
    for dy in range(-6, 8):
        for dx in range(-7, 8):
            x, y = 127 + 16 * dx, 86 + 13 * dy
            if (dx, dy) == (0, 0) or x < 8 or x > 247 or y < 10 or y > 180: continue
            if m[y - 8:y + 8, x - 5:x + 6].mean() >= 0.75: saida.append((dx, dy))
    return saida


def porta(img):
    """a marca amarela da entrada (pisar nela sai da sala), em casas relativas ao próprio, ou None"""
    a = _reg(img, (0, 0, 256, 192)); ys, xs = np.nonzero((a[..., 0] > 240) & (a[..., 1] > 215) & (a[..., 1] < 245) & (a[..., 2] < 125))
    return (float(np.median(xs) - 127) / 16, float(np.median(ys) - 99) / 13) if len(ys) >= 10 else None


DIR = {"up": (0, -1), "down": (0, 1), "left": (-1, 0), "right": (1, 0)}

def caminho(ocupadas, alvo, proibida=()):
    """o primeiro passo do caminho mais curto até uma casa ao lado do alvo, contornando as pessoas (casas relativas ao próprio); None = não há"""
    ocupadas = set(ocupadas); fila = [((0, 0), None)]; vistas = {(0, 0)}
    for (x, y), d0 in fila:
        if d0 and abs(x - alvo[0]) + abs(y - alvo[1]) == 1: return d0
        for d, (vx, vy) in DIR.items():
            q = (x + vx, y + vy)
            if q in vistas or q in ocupadas or q in proibida or not (-8 <= q[0] <= 8 and -6 <= q[1] <= 7): continue
            vistas.add(q); fila.append((q, d0 or d))
    return None

def procura_grupo(g, sorte, casas=casas, dialogo=dialogo, porta=porta):
    """anda até alguém da sala (sorteado) e fala; devolve True quando abre um diálogo. Quem chama confere se era o líder do grupo e, se não era, chama de novo"""
    from PIL import ImageChops, ImageStat
    alvo = None; rumo = None; resta = 0; segue = 0; antes = None; longe = [0, 0]; ultimo = None   # longe: quanto já andou desde a última vez que viu alguém
    for i in range(80):
        img = yield ("shot",)
        if dialogo(img): return True
        c = casas(img)
        e = porta(img)                                             # não pisa na marca da entrada (um passo pode andar duas casas)
        def sai(d):
            vx, vy = DIR[d]
            return e and any(abs(e[0] - vx * n) < 0.8 and abs(e[1] - vy * n) < 0.8 for n in (1, 2, 3))
        if alvo and c:                                             # o mesmo alvo de antes, já descontado o passo dado
            p = min(c, key=lambda q: abs(q[0] - alvo[0]) + abs(q[1] - alvo[1]))
            alvo = p if abs(p[0] - alvo[0]) + abs(p[1] - alvo[1]) <= 2 else None
        if not alvo and c:                                         # quem está ao lado logo no começo é quem acabou de recusar: quase sempre vai a outro
            perto = [p for p in c if abs(p[0]) + abs(p[1]) == 1]
            if i == 0 and len(perto) == len(c): resta = 8           # só se vê quem acabou de recusar: os outros estão fora da tela, e é preciso andar até eles
            alvo = sorte.choice([p for p in c if i or p not in perto] or c)
        segue = segue + 1 if alvo else 0
        if segue > 9: resta = 8; segue = 0; rumo = None             # há parede ou balcão no caminho: larga este alvo e vai para outro lado da sala
        agora = img.convert("L").crop((0, 0, 256, 192))
        parado = antes is not None and ImageStat.Stat(ImageChops.difference(agora, antes)).mean[0] < 3   # o último passo não mexeu a câmera: bateu em algo
        antes = agora
        if c: longe = [0, 0]
        elif ultimo and not parado: longe = [longe[0] + DIR[ultimo][0], longe[1] + DIR[ultimo][1]]
        ultimo = None
        if not c and any(longe):                                   # ninguém à vista: volta por onde veio, em vez de rodar pelos cantos
            volta = [d for k, eixo in ((0, ("left", "right")), (1, ("up", "down"))) if longe[k] for d in [eixo[0] if longe[k] > 0 else eixo[1]]]
            volta.sort(key=lambda d: -abs(longe[0] if DIR[d][0] else longe[1])); ultimo = volta[-1 if parado else 0]
            if not sai(ultimo): resta = 0; yield from passos(ultimo, 1, 16, 40); continue
            ultimo = None
        if resta:
            if rumo is None or parado or sai(rumo) or DIR[rumo] in c: rumo = sorte.choice([x for x in DIR if not sai(x) and DIR[x] not in c] or ["up"])
            yield from passos(rumo, 1, 16, 40); resta -= 1; alvo = None; ultimo = rumo
            continue
        if alvo and abs(alvo[0]) + abs(alvo[1]) == 1:
            yield from key({v: k for k, v in DIR.items()}[alvo], 4, 30); yield from key("a", 4, 120)
            img = yield ("shot",)
            if dialogo(img): return True
            alvo = None
        d = caminho(c, alvo, [(round(e[0]), round(e[1]))] if e else ()) if alvo and sorte.random() < 0.9 else None
        if not d: d = sorte.choice(("up", "up", "left", "right") if c or e else ("up", "left", "right", "down", "down"))   # só desce às cegas longe da entrada, que fica embaixo
        if sai(d): d = "up" if not sai("up") else sorte.choice([x for x in ("left", "right", "down") if not sai(x)])
        yield from passos(d, 1, sorte.choice((8, 10, 16)), 40); ultimo = d
        if alvo: alvo = (alvo[0] - DIR[d][0], alvo[1] - DIR[d][1])
    return False
