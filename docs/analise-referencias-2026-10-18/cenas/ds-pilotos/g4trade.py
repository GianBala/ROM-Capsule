"""Troca na Union Room da geração 4 (família DPPt: persegue o avatar do outro por imagem; família HGSS: avatar em posição fixa, mesmo roteiro da troca HG x SS)."""
import sys, os, numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
from g4 import FAM, drive, key, passos, entrar, _reg
from lv import Live

def verde(img):            # chão verde da Union Room (família DPPt), tela de cima
    a = _reg(img, (0, 0, 256, 130)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((g > r + 40) & (g > b + 40)).mean()) >= 0.30

def azul(img):             # sala de troca azul (família DPPt)
    a = _reg(img, (0, 20, 256, 140)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((b > r + 60) & (b > g + 30)).mean()) >= 0.35

def outro_avatar(img):
    """posição (em casas, dx, dy) do avatar do outro em relação ao próprio (que fica em ~(127,88)), ou None. Procura os pixels azulados (roupa e cabelo) fora do próprio sprite."""
    a = _reg(img, (0, 0, 256, 105)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    lum = a.mean(axis=2)
    m = (b > r + 16) & (lum < 150)
    m[64:106, 110:146] = False             # o próprio sprite
    m[:22, 222:] = False                   # ícone de sinal
    ys, xs = np.nonzero(m)
    if len(ys) < 12: return None
    cx, cy = float(np.median(xs)), float(np.median(ys))
    return round((cx - 127) / 16), round((cy - 83) / 16), cx, cy

def menu_dp(img):          # caixa branca do menu à direita da tela de cima (família DPPt)
    a = _reg(img, (190, 40, 250, 135)); return float((a.min(axis=2) > 225).mean()) >= 0.5

def dialogo(img):          # caixa de diálogo branca embaixo da tela de cima
    a = _reg(img, (8, 148, 248, 186)); return float((a.min(axis=2) > 225).mean()) >= 0.5

def entrar_union(g):
    """do mundo, diante do atendente da Union Room, até estar dentro (família DPPt)"""
    yield from entrar(g)
    yield from key("up", 4, 40)                      # o save pode ter ficado de costas para o balcão
    yield from key("a", 4, 200)
    img = yield ("shot",)
    if not dialogo(img) and not verde(img):               # ninguém respondeu: o save parou um passo à direita da atendente
        yield from passos("left", 1, 16, 40); yield from key("up", 4, 40); yield from key("a", 4, 200)
    for i in range(30):
        img = yield ("shot",)
        if verde(img): return
        yield from key("a", 4, 200)

def iniciador_dp(g):
    yield from entrar_union(g)
    yield ("wait", 2500)
    import dspaths
    log = open(os.path.join(dspaths.WORK, "res", "chase.log"), "w")   # na pasta de trabalho (ignorada pelo git), não ao lado do código
    for i in range(120):
        img = yield ("shot",)
        import g4hg
        p = g4hg.outro_cc(img) or outro_avatar(img)   # componentes do tamanho de um sprite primeiro (não confunde parede com avatar); os pixels azulados ficam de reserva
        log.write(f"{i} avatar={p}\n"); log.flush()
        if p is None: yield ("wait", 60); continue
        dx, dy = p[0], p[1]
        if abs(dx) + abs(dy) == 1:                      # adjacente: vira para ele e fala
            k = "right" if dx == 1 else "left" if dx == -1 else "down" if dy == 1 else "up"
            yield from key(k, 4, 30); yield from key("a", 4, 120)
            img = yield ("shot",)
            log.write(f"   fala {k}: dialogo={dialogo(img)}\n"); log.flush()
            if dialogo(img): break
            continue
        if dy != 0 and (abs(dy) >= abs(dx) or dx == 0): yield from passos("down" if dy > 0 else "up", 1, 16, 40)
        else: yield from passos("right" if dx > 0 else "left", 1, 16, 40)
    # contato feito: o outro lado confirma; depois aparece o menu (Greet, Draw, Battle, Trade, ...)
    yield ("wait", 900)
    for i in range(10):                                 # o menu (GREET, DRAW, BATTLE, TRADE, RECORDS, CANCEL) já pode estar aberto: só aperta 'a' enquanto ele não aparece
        img = yield ("shot",)
        if menu_dp(img): break
        yield from key("a", 4, 250)
    for _ in range(3): yield from key("down", 4, 20)
    yield from key("a", 4, 300)                         # Trade
    yield from sala_troca(g)

def responder_dp(g, pick=0):
    yield from entrar_union(g)
    yield ("wait", 2500)
    for i in range(200):                                # 'a' espaçado até a sala de troca; os "has contacted you" e "accept" são só 'a'
        img = yield ("shot",)
        if azul(img): break
        yield from key("a", 4, 200)
    yield from sala_troca(g, pick)

def sala_troca(g, pick=0):
    for i in range(60):
        img = yield ("shot",)
        if azul(img): break
        yield ("wait", 120)
    yield ("wait", 300)
    for _ in range(pick): yield from key("right", 4, 30)   # pick > 0: o lado escolhe outro Pokémon da lista (pares do mesmo jogo, de saves iguais)
    yield from key("a", 4, 150)                         # escolhe o primeiro Pokémon
    yield from key("down", 4, 30); yield from key("a", 4, 300)   # Trade
    for k in range(8):                                  # "Communicating..." demora; depois vem a pergunta (SIM é o padrão) e as mensagens da troca
        yield ("wait", 250); yield from key("a", 4, 10)
    yield ("wait", 4500)                                # animação e gravação

def par(pasta, ga, gb, saida):
    L = Live(pasta)
    import g4hg
    ini = g4hg.iniciador_hg if FAM[ga] == "hg" else iniciador_dp      # o perseguidor depende dos sprites do jogo de cada lado; o resto do roteiro é o mesmo nas duas famílias
    drive(L, {"a": ini(ga), "b": responder_dp(gb, 1 if ga == gb else 0)}, limit=80000)
    L.save(); a, b = L.shot(); a.save(f"{saida}_a.png"); b.save(f"{saida}_b.png")
    return True
