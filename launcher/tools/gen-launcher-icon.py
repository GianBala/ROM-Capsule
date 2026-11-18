#!/usr/bin/env python3
"""Gera o ícone do launcher: launcher/assets/launcher.png (256x256) e launcher/assets/launcher.ico (16 a 256 px).

Uso: gen-launcher-icon.py [PASTA_DE_SAIDA]   (padrão: launcher/assets; precisa do Pillow)
É um desenho próprio e simples (uma bola de dois tons num quadrado arredondado escuro, como os ícones dos jogos), feito em 4x e reduzido para ficar suave.
"""
import math
import os
import sys

from PIL import Image, ImageDraw

S = 4                 # supersampling
N = 256 * S


def circulo(d, cx, cy, r, fill):
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=fill)


def desenha():
    img = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    # fundo: quadrado arredondado (22% de raio, como os ícones dos jogos) com um degradê vertical frio
    fundo = Image.new("RGBA", (N, N))
    px = fundo.load()
    top, bot = (38, 47, 64), (16, 20, 30)
    for y in range(N):
        t = y / (N - 1)
        c = tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3)) + (255,)
        for x in range(N):
            px[x, y] = c
    mask = Image.new("L", (N, N), 0)
    ImageDraw.Draw(mask).rounded_rectangle([0, 0, N - 1, N - 1], radius=int(N * 0.22), fill=255)
    img.paste(fundo, (0, 0), mask)

    d = ImageDraw.Draw(img)
    cx = cy = N // 2
    R = int(N * 0.335)
    contorno = (14, 17, 24, 255)
    circulo(d, cx, cy, R + int(N * 0.030), contorno)

    # a bola: metade de cima vermelha (degradê leve), metade de baixo clara, faixa escura no meio
    bola = Image.new("RGBA", (N, N), (0, 0, 0, 0))
    bp = bola.load()
    for y in range(cy - R, cy + R + 1):
        for x in range(cx - R, cx + R + 1):
            if (x - cx) ** 2 + (y - cy) ** 2 > R * R:
                continue
            if y < cy:
                t = (cy - y) / R
                c = (int(212 + 30 * t * 0.6), int(46 + 28 * t * 0.6), int(8 + 20 * t * 0.6), 255)  # D42E08 -> um pouco mais claro no topo
            else:
                t = (y - cy) / R
                v = int(244 - 38 * t)
                c = (v, v + 2, min(255, v + 6), 255)
            # um brilho suave no canto superior esquerdo
            dist = math.hypot(x - (cx - R * 0.45), y - (cy - R * 0.5))
            if dist < R * 0.38:
                k = (1 - dist / (R * 0.38)) * 0.28
                c = tuple(int(c[i] + (255 - c[i]) * k) for i in range(3)) + (255,)
            bp[x, y] = c
    img.alpha_composite(bola)
    d = ImageDraw.Draw(img)
    # a faixa e o botão do meio
    d.rectangle([cx - R, cy - int(N * 0.022), cx + R, cy + int(N * 0.022)], fill=contorno)
    circulo(d, cx, cy, int(N * 0.082), contorno)
    circulo(d, cx, cy, int(N * 0.052), (244, 246, 250, 255))
    circulo(d, cx, cy, int(N * 0.030), (205, 212, 224, 255))
    return img.resize((256, 256), Image.LANCZOS)


def main():
    saida = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets")
    os.makedirs(saida, exist_ok=True)
    img = desenha()
    png = os.path.join(saida, "launcher.png")
    ico = os.path.join(saida, "launcher.ico")
    img.save(png, optimize=True)
    img.save(ico, sizes=[(16, 16), (24, 24), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    print("%s: %d bytes\n%s: %d bytes" % (png, os.path.getsize(png), ico, os.path.getsize(ico)))


if __name__ == "__main__":
    main()
