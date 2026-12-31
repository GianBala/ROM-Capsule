"""Union Room da geração 5 (Black, White, Black 2, White 2): pilotos por geradores, dirigidos em passo de bloqueio por g4.drive().
Cada lado é um gerador; 'a' anda até o avatar do outro (que aparece num ponto fixo da sala) e fala com ele; 'b' responde. Detectores por imagem, sem tempos fixos entre etapas."""
import sys, os, numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
from g4 import drive, key, passos, _reg
from lv import Live

def sala(img):             # piso verde-água da Union Room (tela de cima)
    a = _reg(img, (0, 0, 256, 120)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((g > r + 35) & (b > r + 25) & (g > 150)).mean()) >= 0.5

def na_sala(img):          # a faixa verde ao lado da lista de mensagens (tela de baixo) existe em toda a sala, até perto das paredes e falando com a atendente; na espera do grupo a tela é azul
    a = _reg(img, (236, 230, 250, 340)); return float((a[..., 1] > a[..., 2] + 4).mean()) >= 0.4

def dialogo(img):          # caixa de diálogo branca embaixo da tela de cima
    a = _reg(img, (8, 148, 248, 186)); return float((a.min(axis=2) > 225).mean()) >= 0.5

def menu(img):             # caixa de menu branca no canto da tela de cima
    a = _reg(img, (2, 2, 110, 100)); return float((a.min(axis=2) > 225).mean()) >= 0.4

def arena(img):            # as arquibancadas vermelhas da arena
    a = _reg(img, (0, 0, 256, 120)); return float(((a[..., 0] > 170) & (a[..., 1] < 110) & (a[..., 2] < 90)).mean()) >= 0.05

def luta(img):             # menu de luta (FIGHT em vermelho) na tela de baixo
    a = _reg(img, (0, 192, 256, 384)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return int(((r > 140) & (g < 110) & (b < 110) & (r > g + 70)).sum()) >= 3000

def entrar(g):
    """título -> continuar -> perguntas (C-Gear) -> mundo -> conversa com a atendente -> dentro da Union Room"""
    yield ("wait", 500); yield from key("start", 4, 150)
    for _ in range(2): yield from key("a", 4, 150)
    virou = False; parado = 0                            # parado: iterações seguidas sem caixa de diálogo
    for i in range(80):
        img = yield ("shot",)
        if sala(img): break
        parado = 0 if dialogo(img) else parado + 1
        if not virou and parado >= 3:                    # nada acontece: o save pode estar com o jogador virado para outro lado (quem joga e salva muda a direção); vira para cima, para a atendente (se ela está na casa de cima, só vira)
            yield from key("up", 3, 40); virou = True
        yield from key("a", 4, 250)
    yield ("wait", 900)                                  # a sala demora a aceitar os passos depois que aparece

SNAPS = []
SNAPS_B = []
DUAL = False

def ate_avatar(g):
    """varre as colunas à frente da entrada (2, 1, 0, 3, -1, -2 casas à direita) subindo e apertando 'a' a cada casa (a partir da 3ª, longe da porta); devolve True quando a caixa 'Talking to...' abre"""
    col = 0
    for c in (2, 1, 0, 3, -1, -2):
        d = c - col
        if d: yield from passos("right" if d > 0 else "left", abs(d), 16, 60); col = c
        for i in range(8):
            if i >= 2:
                yield from key("a", 4, 40)
                for k in range(6):                                 # a caixa pode demorar (BW1 mais que B2W2)
                    img = yield ("shot",)
                    if k in (0, 5) and len(SNAPS) < 48: SNAPS.append(img.crop((0, 0, 256, 192)).copy())
                    if dialogo(img): return True
                    yield ("wait", 50)
            yield from passos("up", 1, 16, 60)
        yield from passos("down", 8, 16, 60)
    return False

def conversa(g):
    """espera a caixa 'Talking to...' (até ~300 quadros)"""
    for k in range(6):
        img = yield ("shot",)
        if dialogo(img): return True
        yield ("wait", 50)
    return False

# ---- Black: seguir o OUTRO JOGADOR pelo anel ciano (29/11/2026)
# A Union Room do Black tem NPCs (uma moça de cabelo castanho, por exemplo) e o outro jogador anda pela sala. O detector por "o que não é piso" (outro, outro2) pegava a NPC e, de perto,
# perdia o jogador de verdade (a máscara do próprio sprite o escondia), então o piloto gastava ~1.000 quadros virando e apertando A para ninguém, passava direto e perseguia a NPC até a
# parede. O outro JOGADOR é o único com um anel ciano embaixo e cabelo ciano, e essas cores têm vermelho 0 (o muro azul tem vermelho >= 69; a marca verde de entrada não tem azul forte).
CEL_X, CEL_Y = 16.0, 17.0     # pixels por casa na tela de cima (medido: o passo à direita anda 16, o passo para cima ~17 no meio da sala)
PE = (127, 106)               # onde ficam os pés do jogador na tela de cima (a câmera o mantém no centro)

def _log(*a):
    if os.environ.get("G5LOG"): open(os.environ["G5LOG"], "a").write(" ".join(str(x) for x in a) + chr(10))

def anel(img):
    """(cx, cy, área) do centro do anel do outro jogador na tela de cima, ou None. Máscara: vermelho ~0 com verde e azul fortes (anel e cabelo); o centro do anel fica uns 6 px acima da base do conjunto."""
    from scipy import ndimage
    a = _reg(img, (0, 0, 256, 192)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    m = (r < 24) & (g > 170) & (b > 225)
    m[:20, :] = False; m[188:, :] = False                  # fora da sala: a parede de cima e a última linha (o diálogo é conferido antes, por dialogo())
    lab, n = ndimage.label(ndimage.binary_dilation(m, structure=np.ones((3, 3)), iterations=2), structure=np.ones((3, 3)))
    melhor = None
    for i in range(1, n + 1):
        ys, xs = np.nonzero((lab == i) & m)
        if len(ys) < 20: continue
        if melhor is None or len(ys) > melhor[0]: melhor = (len(ys), float(xs.min() + xs.max()) / 2, float(ys.max()) - 6.0)
    return None if melhor is None else (melhor[1], melhor[2], melhor[0])

def persegue_anel(g):
    """anda uma casa por vez na direção do anel do outro jogador e, quando ele está numa das quatro casas coladas, vira para ele e aperta 'a'. Devolve True quando a caixa 'Talking to...' abre
    e False quando a sala acaba ou o anel não aparece por muito tempo (o chamador tenta o caminho antigo). Nunca desce abaixo da casa da entrada (a porta de baixo sai da sala)."""
    alt = 0                                               # casas subidas menos descidas: 0 é a entrada
    def mover(k):
        nonlocal alt
        yield from passos(k, 1, 16, 70)
        alt += 1 if k == "up" else -1 if k == "down" else 0
    def fala(k):
        _log("fala", k, "alt", alt)
        yield from key(k, 3, 25); yield from key("a", 4, 10)  # toque curto: só vira para a casa (a casa está ocupada pelo outro, então um toque longo também não andaria)
        for q in range(8):                               # a caixa demora até ~320 quadros no Black (BW1)
            img = yield ("shot",)
            if dialogo(img):
                _log("  dialogo aberto após", q, "esperas"); return True
            yield ("wait", 40)
        return False
    ausente = 0
    for it in range(150):
        img = yield ("shot",)
        if not sala(img): return False
        if dialogo(img): return True
        p = anel(img)
        if p is None:
            ausente += 1
            _log("it", it, "sem anel", ausente)
            if ausente >= 40: return False
            yield ("wait", 60)
            continue
        ausente = 0
        nx, ny = round((p[0] - PE[0]) / CEL_X), round((p[1] - PE[1]) / CEL_Y)
        _log("it", it, "alt", alt, "anel", p, "casas", (nx, ny))
        if (abs(nx), abs(ny)) in ((1, 0), (0, 1)):        # colado, numa das quatro casas: vira para ele e fala
            if (yield from fala(("right" if nx > 0 else "left") if ny == 0 else ("down" if ny > 0 else "up"))): return True
            continue
        if (nx, ny) == (0, 0):                            # em cima de nós: o anel mal se vê (o sprite o cobre); espera ele se mexer
            yield ("wait", 60)
            continue
        vert = abs(ny) >= 2 or (abs(ny) == 1 and abs(nx) == 1) # linhas primeiro; na diagonal (1, 1) alinha a linha, que deixa o outro colado de lado
        if vert and ny > 0 and alt < 1: vert = False          # o outro está abaixo e a entrada é aqui: não desce (a porta de baixo sai da sala)
        if vert and ny != 0: yield from mover("down" if ny > 0 else "up")
        elif nx != 0: yield from passos("right" if nx > 0 else "left", 1, 16, 70)
        else: yield ("wait", 60)
    return False

def persegue(g):
    """persegue o avatar do outro pela imagem: anda na direção dele; perto dele (ou sem o enxergar, quando está colado em nós, dentro da máscara do próprio avatar) vira para ele nas quatro direções apertando 'a'.
    Nunca desce abaixo da casa da entrada (a porta de baixo sai da sala). Devolve True quando a caixa 'Talking to...' abre."""
    alt = 0           # casas subidas menos descidas: 0 é a entrada
    def mover(k):
        nonlocal alt
        yield from passos(k, 1, 16, 70)
        if k == "up": alt += 1
        elif k == "down": alt -= 1
    def tenta(ordem):
        for k in ordem:
            if k == "down" and alt < 2: continue
            log("tenta", k, "alt", alt)
            yield from key(k, 3, 25); yield from key("a", 4, 10)      # toque curto: só vira para a direção (se a casa estiver livre, um toque longo andaria)
            for q in range(8 if g == "Black" else 3):      # a caixa 'Talking to...' demora mais no Black (BW1): até ~320 quadros
                img = yield ("shot",)
                if dialogo(img):
                    log("  dialogo aberto após", q, "esperas"); return True
                yield ("wait", 40)
        return False
    base = yield ("shot",)                                # imagem-base: parado na entrada, antes do outro aparecer
    achou = None
    def log(*a):
        if os.environ.get("G5LOG"): open(os.environ["G5LOG"], "a").write(" ".join(str(x) for x in a) + chr(10))
    log("persegue: início, base tirada")
    for k in range(60):                                   # o outro avatar demora a aparecer (até ~3.500 quadros depois de entrar): sem esperar parado, 'não vejo ninguém' virava 'ande para cima' até a parede do fundo
        yield ("wait", 60)
        img = yield ("shot",)
        if not sala(img): return False
        achou = outro_dif(img, base)
        log("espera", k, achou)
        if achou: break
    sem = 0
    ult = None        # última posição vista do outro avatar (dx, dy, iteração)
    for it in range(90):
        img = yield ("shot",)
        if not sala(img): return False
        p = outro2(img) or outro(img)                        # por componentes primeiro (não confunde o anel do ponto de entrada com o avatar); o detector antigo fica de reserva
        log("it", it, "alt", alt, "outro2", outro2(img), "outro", outro(img))
        if os.environ.get("G5SNAP") and it < 60: img.crop((0, 0, 256, 192)).save(os.environ["G5SNAP"] + "/it_%03d.png" % it)
        if len(SNAPS) < 60:
            from PIL import ImageDraw
            im = img.crop((0, 0, 256, 192)).copy(); d = ImageDraw.Draw(im)
            if p: d.ellipse((p[0] - 9, p[1] - 9, p[0] + 9, p[1] + 9), outline=(255, 0, 0), width=2)
            SNAPS.append(im)
        if p is None:
            if ult and it - ult[2] <= 2:                         # estava a poucas casas e sumiu: está colado em nós, escondido pela máscara do próprio sprite; fala agora, na direção em que o vimos por último
                ordem = (["up", "right", "left", "down"] if ult[1] < 0 else ["right", "left", "down", "up"]) if abs(ult[0]) < 26 else (["right", "up", "down", "left"] if ult[0] > 0 else ["left", "up", "down", "right"])
                log("avatar sumiu junto de nós; tenta", ordem)
                if (yield from tenta(ordem)): return True
                if abs(ult[0]) < 26 and abs(ult[1]) >= 20:           # não estava colado: a máscara do próprio sprite esconde o outro a até duas casas; anda mais uma casa na direção em que o vimos e tenta de novo
                    dk = "down" if ult[1] > 0 else "up"
                    for _ in range(2):
                        if dk == "down" and alt < 1: break               # nunca abaixo da casa da entrada (a porta de baixo sai da sala)
                        yield from mover(dk)
                        log("avatar escondido a duas casas; andou", dk, "alt", alt)
                        if (yield from tenta([dk, "right", "left"])): return True
                ult = None
            sem += 1
            if sem % 4 == 0 and alt >= 1:                        # pode estar colado em nós (escondido pela máscara do próprio avatar)
                if (yield from tenta(["up", "right", "left", "down"])): return True
            yield from mover("up" if sem % 3 else "right") if (sem % 3 or True) else iter(())
            continue
        sem = 0
        dx, dy = p[0] - 127, p[1] - 90
        ult = (dx, dy, it)
        if abs(dx) < 26 and -30 < dy < 30:                       # colado em nós (uma casa): só então tenta falar; cada tentativa custa ~1.000 quadros e o outro avatar anda enquanto isso
            diag = abs(dx) >= 12 and abs(dy) >= 12                # na diagonal 'a' não pega: primeiro alinha a linha
            if not diag:
                dir1 = ("up" if dy < 0 else "down") if abs(dy) > abs(dx) else ("right" if dx > 0 else "left")      # a direção do avatar primeiro
                ordem = [dir1] + [k for k in ("up", "right", "left", "down") if k != dir1]
                if (yield from tenta(ordem)): return True
            if diag and dy > 0 and alt >= 2: yield from mover("down")
            else: yield from mover("up")
        elif abs(dx) >= 16:
            yield from passos("right" if dx > 0 else "left", 1, 16, 70)
        elif dy < 0:
            yield from mover("up")
        elif dy > 30 and alt >= 2:                  # o outro está ABAIXO (a 30 a 60 px caía no else e o piloto subia, afastando-se: era a causa das falhas do Black×Black em 12:00 e 12:05)
            yield from mover("down")
        else:
            yield from mover("up")
    # o outro avatar anda pela sala: fica parado virando para os quatro lados e espera ele passar ao lado
    for rodada in range(80):
        if (yield from tenta(["up", "right", "left", "down"])): return True
        yield ("wait", 60)
    return False

def iniciador(g, fim):
    """a: contata o outro, escolhe Battle > Battles for two > Confirm. `fim` é o gerador de etapas depois do contato"""
    yield from entrar(g)
    if g == "Black" and not os.environ.get("G5VARRE"):    # no Black o outro avatar anda pela sala: a perseguição pela imagem primeiro (G5VARRE=1: varredura de colunas, como nos demais)
        ok = False if os.environ.get("G5ANTIGO") else (yield from persegue_anel(g))   # pelo anel do outro jogador (G5ANTIGO=1: só o detector antigo, para comparar)
        if not ok: ok = yield from persegue(g)
        if not ok:
            img = yield ("shot",)
            if sala(img): ok = yield from ate_avatar(g)
    else:                                                # nos demais, a varredura de colunas (provada em 10 pares) e, se falhar e ainda estivermos na sala, a perseguição
        ok = yield from ate_avatar(g)
        if not ok:
            img = yield ("shot",)
            if sala(img): ok = yield from persegue(g)
    if not ok: return
    for i in range(40):                                  # 'a' até o menu Greet/Battle/Trade...
        img = yield ("shot",)
        if menu(img): break
        yield from key("a", 4, 180)
    yield from fim(g)

def responder(g, fim):
    yield from entrar(g)
    yield from fim(g)

def batalha_a(g):
    yield ("wait", 100)
    yield from key("down", 6, 40); yield from key("a", 4, 300)      # Battle
    yield from key("a", 4, 300)                                      # Battles for two
    fmt = int(os.environ.get("G5FORMATO", "0"))                       # 0 Single, 1 Double, 2 Triple, 3 Rotation (Battle Format: A abre a lista, 'down' fmt vezes, A escolhe)
    if fmt:
        yield from key("a", 4, 80)
        for _ in range(fmt): yield from key("down", 6, 30)
        yield from key("a", 4, 80)
    for _ in range(3): yield from key("down", 6, 30)
    yield from key("a", 4, 400)                                      # Confirm
    yield ("wait", 3000)

BWAIT = 0

def batalha_b(g):
    # B só aperta 'a' até a arena aparecer: proposta, pergunta e YES
    if BWAIT: yield ("wait", BWAIT)
    for i in range(80):
        img = yield ("shot",)
        if arena(img): break
        yield from key("a", 4, 220)
    yield ("wait", 3000)

def espera_menu(g):
    yield ("wait", 3000)

def espera_menu_b(g):
    """B: aperta 'a' sempre que houver uma caixa de diálogo (dispensa o 'Hello!'), por 3000 quadros"""
    for i in range(14):
        img = yield ("shot",)
        if dialogo(img): yield from key("a", 4, 20)
        yield ("wait", 230)

def par(pasta, ga, gb, saida, quem_inicia="a", ate_menu=False):
    L = Live(pasta)
    if ate_menu: gens = {"a": iniciador(ga, espera_menu), "b": responder(gb, espera_menu_b)}
    elif quem_inicia == "a": gens = {"a": iniciador(ga, batalha_a), "b": responder(gb, batalha_b)}
    else: gens = {"b": iniciador(gb, batalha_a), "a": responder(ga, batalha_b)}
    t = drive(L, gens, limit=60000)
    a, b = L.shot(); a.save(f"{saida}_a.png"); b.save(f"{saida}_b.png")
    return arena(a), arena(b), luta(a), luta(b), t

def _marca_entrada(r, g, b):
    """máscara da marca de entrada da Union Room: o disco verde-limão (g alto, r e b baixos) e o anel rosa/branco em volta dele (dilatação). Avatares reais têm 0% desse verde (medido em 25/11/2026)."""
    from scipy import ndimage
    lime = (g > 150) & (g > r + 60) & (g > b + 60)
    return ndimage.binary_dilation(lime, iterations=7) if lime.any() else lime

def outro(img):
    """posição (cx, cy) em pixels do avatar do OUTRO na tela de cima da sala (piso verde-água, paredes azuis): pixels que não são do piso, fora do sprite próprio (centro) e do preto; None se não achar"""
    a = _reg(img, (0, 0, 256, 192)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    piso = (g > r + 8) & (b > r + 8) & (g > 100)
    preto = (r < 40) & (g < 40) & (b < 40)
    sat = (a.max(axis=2) - a.min(axis=2)) > 50                # só cores saturadas (cabelo, roupa): as linhas brancas do piso e o contorno escuro não contam
    m = ~piso & ~preto & sat
    m &= ~_marca_entrada(r, g, b)                           # a marca verde do ponto de entrada (pisar nela sai da sala) nunca é o outro avatar
    m[:25, :] = False; m[140:, :] = False                  # parede de cima e a borda de baixo (diálogo/preto)
    m[56:132, 102:152] = False                              # o próprio avatar (centro da tela) e o anel dos pés (que fica abaixo, até y~128)
    ys, xs = np.nonzero(m)
    if len(ys) < 20: return None
    best = None
    for cx0 in range(10, 250, 6):                           # janela deslizante de 28x40: o maior aglomerado
        for cy0 in range(25, 135, 6):
            n = int(((xs > cx0 - 14) & (xs < cx0 + 14) & (ys > cy0 - 20) & (ys < cy0 + 20)).sum())
            if best is None or n > best[0]: best = (n, cx0, cy0)
    n, cx0, cy0 = best
    if n < 20: return None
    sel = (xs > cx0 - 14) & (xs < cx0 + 14) & (ys > cy0 - 20) & (ys < cy0 + 20)
    return float(np.median(xs[sel])), float(np.median(ys[sel])), n

def outro2(img):
    """Como outro(), mas por componentes conexos do tamanho de um sprite: descarta o anel verde/rosa do ponto de entrada (baixo e largo) e os restos de linha do piso. (cx, cy, área) do mais próximo do próprio avatar, ou None."""
    from scipy import ndimage
    a = _reg(img, (0, 0, 256, 192)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    piso = (g > r + 8) & (b > r + 8) & (g > 100)
    preto = (r < 40) & (g < 40) & (b < 40)
    sat = (a.max(axis=2) - a.min(axis=2)) > 50
    m = ~piso & ~preto & sat
    m &= ~_marca_entrada(r, g, b)       # a marca verde do ponto de entrada (pisar nela sai da sala; no 12:05 do Black×Black o piloto andou até ela e saiu da Union Room)
    m[:25, :] = False; m[150:, :] = False
    m[62:104, 113:142] = False          # o próprio sprite (estreito: o vizinho colado em nós, a uma casa, aparece quase inteiro)
    m[100:130, 103:151] = False         # o anel dos pés
    m = ndimage.binary_closing(m, structure=np.ones((3, 3)))
    lab, n = ndimage.label(m, structure=np.ones((3, 3)))
    melhor = None
    for i in range(1, n + 1):
        ys, xs = np.nonzero(lab == i)
        if len(ys) < 45: continue
        w = xs.max() - xs.min() + 1; h = ys.max() - ys.min() + 1
        if w > 28 or h > 40 or h < 9 or h < 0.7 * w: continue          # sprite: mais alto que largo; o anel é largo e baixo
        cx, cy = float(np.median(xs)), float(np.median(ys))
        d = abs(cx - 127) + abs(cy - 90)
        if melhor is None or d < melhor[0]: melhor = (d, (cx, cy, len(ys)))
    return melhor[1] if melhor else None

def outro_dif(img, base):
    """posição (cx, cy) do avatar do OUTRO por diferença para uma imagem-base tirada com o jogador parado na entrada (antes do outro aparecer): o que mudou na sala, fora do próprio sprite, é o outro, de qualquer cor. None se nada mudou."""
    a = np.asarray(img.convert("RGB").crop((0, 0, 256, 192)), dtype=int); b = np.asarray(base.convert("RGB").crop((0, 0, 256, 192)), dtype=int)
    m = np.abs(a - b).max(axis=2) > 70
    m[:25, :] = False; m[150:, :] = False; m[56:132, 102:152] = False
    ys, xs = np.nonzero(m)
    if len(ys) < 25: return None
    best = None
    for cx0 in range(10, 250, 6):
        for cy0 in range(25, 150, 6):
            n = int(((xs > cx0 - 14) & (xs < cx0 + 14) & (ys > cy0 - 20) & (ys < cy0 + 20)).sum())
            if best is None or n > best[0]: best = (n, cx0, cy0)
    n, cx0, cy0 = best
    if n < 25: return None
    sel = (xs > cx0 - 14) & (xs < cx0 + 14) & (ys > cy0 - 20) & (ys < cy0 + 20)
    return float(np.median(xs[sel])), float(np.median(ys[sel])), n

def msg_oferta(img):       # "Please choose your Pokémon to offer": caixa branca na tela de baixo
    a = _reg(img, (4, 198, 252, 234)); return float((a.min(axis=2) > 225).mean()) >= 0.6

def troca_a(g):
    """A (iniciador): Trade no menu da Union Room e espera a mensagem de oferta"""
    yield ("wait", 100)
    yield from key("down", 6, 40); yield from key("down", 6, 40)
    yield from key("a", 4, 300)
    for i in range(80):
        img = yield ("shot",)
        if msg_oferta(img): return
        yield from key("a", 4, 20) if False else iter(())
        yield ("wait", 100)

def troca_b(g):
    """B (responde): 'a' até a mensagem de oferta aparecer"""
    for i in range(80):
        img = yield ("shot",)
        if len(SNAPS_B) < 60: SNAPS_B.append(img.crop((0, 0, 256, 192)).copy())
        if msg_oferta(img): return
        yield from key("a", 4, 220)

def par_troca(pasta, ga, gb):
    L = Live(pasta)
    drive(L, {"a": iniciador(ga, troca_a), "b": responder(gb, troca_b)}, limit=60000)
    a, b = L.shot()
    return msg_oferta(a) and msg_oferta(b), L


def casas(img):
    """as casas da sala com alguém, relativas ao próprio (g4hg.casas para a sala da geração 5): calibrado em 30/12/2026 com três avatares lado a lado"""
    a = _reg(img, (0, 0, 256, 192)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    piso = (g > r + 8) & (b > r + 8) & (g > 100)
    m = ~piso & (a.max(axis=2) > 60) & ~(a.min(axis=2) > 170) & ~_marca_entrada(r, g, b)
    saida = []
    for dy in range(-5, 6):
        for dx in range(-6, 7):
            x, y = int(round(128 + (17 + 0.4 * dy) * dx)), 86 + 13 * dy
            if (dx, dy) == (0, 0) or x < 9 or x > 246 or y < 28 or y > 150: continue
            if m[y - 10:y + 8, x - 6:x + 7].mean() > 0.36: saida.append((dx, dy))
    return saida


def porta(img):
    """a marca verde da entrada, em casas relativas ao próprio (g4hg.porta para a sala da geração 5)"""
    a = _reg(img, (0, 0, 256, 192)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    ys, xs = np.nonzero((g > 150) & (g > r + 60) & (g > b + 60))
    return (float(np.median(xs) - 128) / 17, float(np.median(ys) - 111) / 13) if len(ys) >= 20 else None


def cartao(img):           # o cartão de treinador (roxo, na tela de baixo): dois que estavam fora do grupo se cumprimentaram
    a = _reg(img, (0, 192, 256, 384)); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((r > 120) & (b > 170) & (g < 110)).mean()) >= 0.2

def junta(G, i, icone, sorte, lider=None, grupo=()):
    """grupo_ds: a janela i toca no ícone da atividade (batalha ou giro), procura gente pela sala e fala, até entrar no grupo. Um membro comum só dá uma fala; quem convida é o líder.
    lider: a janela que precisa aceitar cada um (na batalha de 4). grupo: as janelas que já estão no grupo (nelas não se aperta nada). Devolve True quando a tela de cima deixa de ser a sala (a espera do grupo)."""
    import grupo_ds as gd, g4hg
    def nada():
        return
        yield
    G.tap(i, *icone, 10); G.run(300)
    for vez in range(20):
        gd.drive(G, [g4hg.procura_grupo("", sorte, casas, dialogo, porta) if k == i else nada() for k in range(G.n)])
        for _ in range(5):
            for k, im in enumerate(G.shot_all()):                      # quem ouviu pode ser outro que também está sozinho na sala: ele tem de responder, senão os dois ficam esperando
                if k != i and k not in grupo and na_sala(im) and dialogo(im): G.key(k, "a", 4)
            G.key(i, "a", 4); G.run(250)
        if lider is not None: G.key(lider, "a", 10); G.run(400)
        G.run(200)
        for _ in range(14):                                            # os dois de fora podem ter parado no cartão de treinador um do outro: saem dele e da conversa (não é o grupo)
            ims = G.shot_all()
            if not na_sala(ims[i]) and not cartao(ims[i]): return True
            presos = [k for k in range(G.n) if k not in grupo and (cartao(ims[k]) or (na_sala(ims[k]) and (dialogo(ims[k]) or menu(ims[k]))))]
            if not presos: break
            for k in presos: G.key(k, "b", 4)
            G.run(150)
    return False
