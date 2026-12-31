"""Navegação por imagem na arena do Coliseu da geração 4 para o Multi Battle (4 jogadores). Ferramenta de TESTE, código nosso.
A arena tem 4 marcas (esquerda e direita, em cima e embaixo), cada uma com uma barra branca curta ao lado (à direita da marca da esquerda, à esquerda da marca da direita).
A câmera centra o jogador que olha: ele fica em ~(128, 88) da tela de cima. Quando ele está SOBRE uma marca, a barra dela fica a (+-12, +8) pixels dele; as outras barras
ficam a +-25 pixels na vertical e a ~(x da outra coluna) na horizontal. Cada passo vale ~16 pixels na horizontal e ~12,5 na vertical; a primeira tecla numa direção nova só vira o personagem."""
import numpy as np
from scipy import ndimage

CX, CY = 128, 88
OFFX, OFFY = 12, 8   # a barra de uma marca fica a (+-OFFX, +OFFY) do jogador quando ele está sobre ela (geração 4: 12 e 8; a geração 5 tem outra câmera, ver config)


def config(offx=12, offy=8, cx=128, cy=88):
    global CX, CY, OFFX, OFFY
    CX, CY, OFFX, OFFY = cx, cy, offx, offy


def barras(img):
    """as barras brancas das marcas na tela de cima: lista de (x, y) dos centros, ordenada"""
    a = np.asarray(img.convert("RGB").crop((0, 0, 256, 150)), dtype=int)
    m = a.min(axis=2) >= 215
    lab, n = ndimage.label(m)
    out = []
    for k in range(1, n + 1):
        ys, xs = np.nonzero(lab == k)
        w = xs.max() - xs.min() + 1; h = ys.max() - ys.min() + 1
        if w <= 3 and 8 <= h <= 11 and 6 < xs.mean() < 250: out.append((float(xs.mean()), float(ys.mean())))
    return sorted(out)


def marcas(bs):
    """agrupa as barras em colunas (x) e linhas (y): devolve ({'L': x, 'R': x}, {'T': y, 'B': y}) ou None se não vê as quatro"""
    if len(bs) < 2: return None
    xs = sorted({round(x) for x, _ in bs}); ys = sorted({round(y) for _, y in bs})
    return xs, ys


def onde(img):
    """('L'|'R', 'T'|'B') se o jogador está sobre uma marca, senão None"""
    bs = barras(img)
    for x, y in bs:
        dx, dy = x - CX, y - CY
        if abs(abs(dx) - OFFX) <= 3 and abs(dy - OFFY) <= 3:
            lado = "L" if dx > 0 else "R"
            acima = any(abs(x2 - x) <= 2 and abs((y2 - y) - -25) <= 4 for x2, y2 in bs)
            abaixo = any(abs(x2 - x) <= 2 and abs((y2 - y) - 25) <= 4 for x2, y2 in bs)
            if acima: return lado, "B"
            if abaixo: return lado, "T"
            return lado, "?"
    return None


def falta(img, alvo):
    """quantos pixels (dx, dy) faltam para o jogador chegar à marca alvo ('L'|'R', 'T'|'B'), ou None se a imagem não mostra as barras necessárias"""
    bs = barras(img)
    if len(bs) < 2: return None
    xs = sorted({round(x) for x, _ in bs}); ys = sorted({round(y) for _, y in bs})
    lado, linha = alvo
    # a coluna de barras da esquerda é a de menor x; a da direita, a de maior x (se só se vê uma coluna, decide pelo lado do centro)
    if len(xs) >= 2: bx = xs[0] if lado == "L" else xs[-1]
    else:
        # só uma coluna de barras à vista: as duas colunas ficam a 87,5 pixels uma da outra e a outra está fora da tela; se a visível está à esquerda do centro,
        # a da esquerda cairia fora da tela (x < 0) só se ela fosse a da direita (senão as duas apareceriam), e vice-versa
        visivel_e_direita = xs[0] < CX
        bx = xs[0] if (lado == "R") == visivel_e_direita else (xs[0] - 87.5 if visivel_e_direita else xs[0] + 87.5)
    if len(ys) >= 2: by = ys[0] if linha == "T" else ys[-1]
    else: return None
    desejado_x = bx - 12 if lado == "L" else bx + 12      # a marca da esquerda tem a barra à direita dela; a da direita, à esquerda
    # (mantido simples: o jogador está sobre a marca quando a barra está a +-12; a marca é o ponto "barra -+ 12")
    desejado_x = bx - OFFX if lado == "L" else bx + OFFX
    desejado_y = by - OFFY
    return desejado_x - CX, desejado_y - CY


def pergunta(img):
    """a caixa branca de texto embaixo da tela de cima: quem pisa numa marca recebe o pedido de escolher os Pokémon"""
    c = img.convert("L").crop((20, 150, 200, 186)); h = c.histogram(); return sum(h[225:]) > 0.6 * c.width * c.height


def ir(G, i, alvo, max_it=80, log=None):
    """leva a janela i até a marca alvo, um passo por vez, conferindo a imagem a cada passo; devolve True se chegou. Se fica preso (outro avatar na frente: eles não se atravessam),
    dá dois passos de lado, para o centro da arena, e sobe ou desce primeiro; depois a correção horizontal o traz de volta"""
    ult, rep, vert_primeiro = None, 0, False
    for it in range(max_it):
        img = G.shot_all()[i]
        if pergunta(img): return True                  # já está numa marca
        pos = onde(img)
        if pos is not None and pos[0] == alvo[0] and pos[1] in (alvo[1], "?"): return True
        f = falta(img, alvo)
        if f is None: return False
        rep = rep + 1 if f == ult else 0
        ult = f
        if log and rep == 0: log(f"janela {i} -> {alvo}: falta {f}, onde={pos}")
        dx, dy = f
        if rep >= 3:                                   # preso: contorna
            lado = "left" if alvo[0] == "R" else "right"
            for _ in range(2): G.key(i, lado, 16); G.run(40)
            vert_primeiro, rep = True, 0
            continue
        if vert_primeiro and abs(dy) >= 6: k = "down" if dy > 0 else "up"
        elif abs(dx) >= 8: k = "right" if dx > 0 else "left"
        elif abs(dy) >= 6: k = "down" if dy > 0 else "up"
        else: return pos is not None
        if abs(dy) < 6: vert_primeiro = False
        G.key(i, k, 16); G.run(40)
    return False
