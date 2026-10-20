#!/usr/bin/env python3
"""Gera, a partir de assets/<BIN>-src.png (imagem original), o ícone com cantos arredondados e contorno duplo
assets/<BIN>.png (AppImage/desktop, 256x256) e icon.h (ícone da janela, 64x64 RGBA), tudo na pasta do jogo. Requer Pillow.

O contorno é um anel claro por fora e um escuro por dentro, ambos translúcidos: o claro aparece sobre fundo escuro e o escuro sobre
fundo claro, então o arredondamento se vê em qualquer tema, mesmo com arte clara ou escura nas bordas.

Uso (dentro de Pokemon-<Jogo>/, ou make GAME=<Jogo> icon):  ../common/scripts/gen-icon.py            gera os arquivos
     ../common/scripts/gen-icon.py --check    confere o contraste da borda (fundos branco, cinza-claro, cinza-escuro e preto; 256, 128, 64 e 32 px)
                                    e grava uma folha de contato em build/icon-check.png"""
import os, re, sys
from PIL import Image, ImageChops, ImageDraw

RADIUS = 0.22   # fração do lado; ~22% é o arredondamento usual de ícones de aplicativo
RING = 0.012    # espessura de cada anel, fração do lado (pelo menos 1,5 px, para o contorno não sumir nos ícones pequenos)
SS = 8          # supersampling da máscara, para a borda sair suave
OUTER = (255, 255, 255, 0.65)  # anel de fora: branco, 65% opaco
INNER = (0, 0, 0, 0.42)        # anel de dentro: preto, 42% opaco
BACKGROUNDS = {"branco": (255, 255, 255), "cinza-claro": (246, 245, 244), "cinza-escuro": (36, 36, 36), "preto": (0, 0, 0)}
MIN_DELTA_L = 12.0   # diferença mínima de luminosidade (L*) entre o fundo e a borda do ícone
MIN_SHARE = 0.95     # fração dos pontos do contorno que precisa passar


def bin_name():
    """roda dentro da pasta do jogo (Pokemon-<Jogo>/): o nome vem de game.conf"""
    return re.search(r'^BIN="?([^"\n]+)"?', open("game.conf").read(), re.M).group(1)


def shape(size, inset):
    """máscara (L, antialias) do retângulo arredondado encolhido `inset` px de cada lado"""
    big = size * SS
    m = Image.new("L", (big, big), 0)
    r = max(0, round((size * RADIUS - inset) * SS))
    k = round(inset * SS)
    ImageDraw.Draw(m).rounded_rectangle((k, k, big - 1 - k, big - 1 - k), radius=r, fill=255)
    return m.resize((size, size), Image.LANCZOS)


def render(src, size):
    art = src.resize((size, size), Image.LANCZOS)
    t = max(1.5, size * RING)
    m0, m1, m2 = shape(size, 0), shape(size, t), shape(size, 2 * t)
    out = art.copy()
    for ring, (r, g, b, a) in ((ImageChops.subtract(m0, m1), OUTER), (ImageChops.subtract(m1, m2), INNER)):
        cover = ring.point(lambda v: round(v * a))
        out = Image.composite(Image.new("RGBA", (size, size), (r, g, b, 255)), out, cover)
    out.putalpha(ImageChops.multiply(art.getchannel("A"), m0))
    return out


def lstar(rgb):
    def lin(c):
        c /= 255
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    y = 0.2126 * lin(rgb[0]) + 0.7152 * lin(rgb[1]) + 0.0722 * lin(rgb[2])
    return 116 * y ** (1 / 3) - 16 if y > 216 / 24389 else 903.3 * y


def edge_points(size, n=12):
    """pares (ponto do contorno, normal para dentro) ao longo do contorno, em coordenadas contínuas (o pixel i cobre [i, i+1)): lados retos e arcos dos cantos"""
    import math
    r = size * RADIUS
    pts = []
    for i in range(n):
        u = r + (size - 2 * r) * (i + 0.5) / n
        pts += [((u, 0), (0, 1)), ((u, size), (0, -1)), ((0, u), (1, 0)), ((size, u), (-1, 0))]
    for cx, cy, a0 in ((r, r, 180), (size - r, r, 270), (size - r, size - r, 0), (r, size - r, 90)):
        for i in range(n):
            a = math.radians(a0 + 90 * (i + 0.5) / n)
            nx, ny = math.cos(a), math.sin(a)
            pts.append(((cx + r * nx, cy + r * ny), (-nx, -ny)))
    return pts


def contrast(icon, bg):
    """fração dos pontos do contorno em que algum pixel nos primeiros 2 anéis difere do fundo em MIN_DELTA_L"""
    size = icon.width
    t = max(1.5, size * RING)
    canvas = Image.new("RGBA", icon.size, bg + (255,))
    canvas.alpha_composite(icon)
    lbg = lstar(bg)
    ok = 0
    pts = edge_points(size)
    for (x, y), (nx, ny) in pts:
        best = 0.0
        for d in (0.5 * t, 1.5 * t, 2.5 * t):
            px = min(size - 1, max(0, int(x + nx * d)))
            py = min(size - 1, max(0, int(y + ny * d)))
            best = max(best, abs(lstar(canvas.getpixel((px, py))[:3]) - lbg))
        ok += best >= MIN_DELTA_L
    return ok / len(pts)


def check():
    bin_ = bin_name()
    src = Image.open(f"assets/{bin_}-src.png").convert("RGBA")
    falhas = []
    sheet = Image.new("RGBA", (len(BACKGROUNDS) * 136, 4 * 136), (128, 128, 128, 255))
    for row, size in enumerate((256, 128, 64, 32)):
        icon = render(src, size)
        for col, (nome, bg) in enumerate(BACKGROUNDS.items()):
            share = contrast(icon, bg)
            if share < MIN_SHARE:
                falhas.append(f"{size}px sobre {nome}: só {share:.0%} dos pontos passam")
            cell = Image.new("RGBA", (136, 136), bg + (255,))
            view = icon if size <= 128 else icon.resize((128, 128), Image.LANCZOS)
            cell.alpha_composite(view, (4, 4))
            sheet.paste(cell, (col * 136, row * 136))
    os.makedirs("build", exist_ok=True)
    sheet.convert("RGB").save("build/icon-check.png")
    if falhas:
        print(f"{bin_}: contorno pouco visível:\n  " + "\n  ".join(falhas))
        return 1
    print(f"{bin_}: contorno visível em {len(BACKGROUNDS)} fundos x 4 tamanhos (>= {MIN_DELTA_L:.0f} L*, {MIN_SHARE:.0%} do contorno)")
    return 0


def main():
    if "--check" in sys.argv:
        sys.exit(check())
    bin_ = bin_name()
    src = Image.open(f"assets/{bin_}-src.png").convert("RGBA")
    render(src, 256).save(f"assets/{bin_}.png")
    data = render(src, 64).tobytes()
    rows = ",\n".join("  " + ",".join(str(b) for b in data[i:i + 32]) for i in range(0, len(data), 32))
    open("icon.h", "w").write(
        "/* Gerado por common/scripts/gen-icon.py. Não editar. */\n"
        "static const unsigned char ICON_RGBA[64 * 64 * 4] = {\n" + rows + "\n};\n")


main()
