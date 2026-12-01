"""F6.6, Poké Transfer: joga o minijogo do estilingue (os seis Pokémon escolhidos aparecem entre os arbustos; o jogador puxa o estilingue com a caneta e solta para acertá-los) numa sessão aberta
por `par_transfer.py up`. Ferramenta de TESTE, código nosso.

Uso: transfer_minijogo.py PASTA_DO_PAR [TIROS]   (para sozinho quando o minijogo termina: a tela de cima volta à grade verde-água)
  O jogo só anda quando o piloto manda (a emulação para entre os comandos), então dá para olhar a tela com a caneta ainda apertada: a cada tiro o piloto (1) fotografa a tela de cima e acha os
  Pokémon (manchas que não são verde, flor, sombra, mira nem o tronco das árvores), (2) puxa o estilingue para onde o modelo diz que a mira cai no maior deles (a mira é linear na puxada:
  x = 129 - 2,43 dx, y = 195,6 - 2,42 dy, com (dx, dy) a puxada a partir da bola em (127, 86)), (3) fotografa de novo com a caneta apertada, acha a mira (o anel vermelho ou laranja) e corrige a
  puxada pela diferença, até a mira cobrir o alvo, e (4) solta e deixa a bola voar. Imprime uma linha por tiro. Os dois jogos andam juntos (lockstep)."""
import sys, os
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import solo
from PIL import Image

BOLA = (127, 86)
GX, GY = 2.43, 2.42


def sess(pasta, q): return os.path.join(pasta, "dist" if q == "d" else "rx").replace("\\", "/")


def anda(pasta, n):
    ids = {q: solo.send(sess(pasta, q), f"run {n}") for q in "dr"}
    for q in "dr": solo.wait(sess(pasta, q), ids[q], tmo=1800)


def foto_top(pasta):
    rx = sess(pasta, "r")
    n = solo.shot(rx)
    return Image.open(f"{rx}/shots/{int(n):04d}.png").convert("RGB").crop((0, 0, 256, 192)), n


def agrupa(marca, min_pts):
    vis, out = set(), []
    for p in sorted(marca):
        if p in vis: continue
        pilha, pts = [p], []
        vis.add(p)
        while pilha:
            cx, cy = pilha.pop(); pts.append((cx, cy))
            for dx in range(-2, 3):
                for dy in range(-2, 3):
                    q = (cx + dx, cy + dy)
                    if q in marca and q not in vis: vis.add(q); pilha.append(q)
        if len(pts) >= min_pts: out.append((round(sum(a for a, _ in pts) / len(pts)), round(sum(b for _, b in pts) / len(pts)), len(pts)))
    return out


def alvos(im):
    """os candidatos a Pokémon na tela de cima: (x, y, pontos)"""
    px = im.load()
    marca = set()
    for y in range(62, 188):
        for x in range(22, 240):
            r, g, b = px[x, y]
            verde = g >= r + 12 and g >= b + 12
            flor = r > 200 and g > 200 and b < 200
            escuro = r < 70 and g < 70 and b < 70
            mira = r > 190 and g < 150 and b < 100
            if not (verde or flor or escuro or mira): marca.add((x, y))
    return [c for c in agrupa(marca, 40) if c[2] <= 320 and not (c[0] < 30 and c[1] > 168)]


def mira(im):
    px = im.load()
    marca = set((x, y) for y in range(20, 190) for x in range(10, 246) if (lambda p: p[0] > 190 and p[1] < 150 and p[2] < 100)(px[x, y]))
    c = agrupa(marca, 12)
    return max(c, key=lambda m: m[2]) if c else None


def fim_do_jogo(im):
    """a tela de cima volta ao verde-água do Poké Transfer (a grade) quando o minijogo termina"""
    return all(abs(im.getpixel(p)[i] - c) < 14 for p in ((10, 10), (10, 100)) for i, c in enumerate((24, 178, 170)))


def main(a, log=print):
    """log: onde vão as linhas (padrão: a saída); quem roda vários pares ao mesmo tempo passa a sua"""
    pasta = a[0]; tiros = int(a[1]) if len(a) > 1 else 40
    rx = sess(pasta, "r")
    def cmd(c): return solo.wait(rx, solo.send(rx, c))
    recentes = []                                              # onde caíram os últimos tiros: a bola fica um tempo no chão e parece um Pokémon
    for t in range(tiros):
        im, n = foto_top(pasta)
        if fim_do_jogo(im): log(f"fim do minijogo no tiro {t} (captura {n})", flush=True); return 0
        cand = [c for c in alvos(im) if all(abs(c[0] - rx_ - 0) > 24 or abs(c[1] - ry_) > 24 for rx_, ry_ in recentes[-6:])]
        if not cand:
            log(f"tiro {t}: nenhum Pokémon à vista (captura {n})", flush=True); anda(pasta, 20); continue
        x, y, k = max(cand, key=lambda c: c[2])
        dx = max(-52, min(52, (129 - x) / GX)); dy = max(18, min(72, (195.6 - y) / GY))
        cmd(f"drag {BOLA[0]} {BOLA[1]} {round(BOLA[0] + dx)} {round(BOLA[1] + dy)} 6 400"); anda(pasta, 8)
        erro = None
        for it in range(3):
            im2, n2 = foto_top(pasta)
            m = mira(im2)
            if m is None: break
            ex, ey = x - m[0], y - m[1]; erro = (ex, ey)
            if abs(ex) <= 7 and abs(ey) <= 7: break
            dx = max(-52, min(52, dx - ex / GX)); dy = max(18, min(72, dy - ey / GY))
            cmd(f"drag {BOLA[0]} {BOLA[1]} {round(BOLA[0] + dx)} {round(BOLA[1] + dy)} 2 400"); anda(pasta, 3)
        cmd("release")
        recentes.append((x, y))
        log(f"tiro {t}: alvo ({x}, {y}) {k} pontos; puxada ({dx:.0f}, {dy:.0f}); erro da mira {erro} (captura {n})", flush=True)
        anda(pasta, 45)
    anda(pasta, 10)
    n = solo.shot(rx); log("fim, captura", n)


if __name__ == "__main__":
    main(sys.argv[1:])
