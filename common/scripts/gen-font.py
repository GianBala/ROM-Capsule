#!/usr/bin/env python3
"""Gera common/src/font.h (rode da raiz do Pokemon-Native): fonte bitmap 8x16, 1 bit por pixel, U+0020..U+00FF (Latin-1, com acentos),
rasterizada de DejaVu Sans Mono (licença Bitstream Vera, livre para embutir). Requer Pillow."""
import sys
from PIL import Image, ImageDraw, ImageFont

TTF = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"
SIZE, BASELINE = 13, 12

font = ImageFont.truetype(TTF, SIZE)
rows, preview = [], Image.new("1", (16 * 8, 14 * 16), 0)
for cp in range(0x20, 0x100):
    cell = Image.new("1", (8, 16), 0)
    d = ImageDraw.Draw(cell)
    d.fontmode = "1"  # sem antialiasing: pixels nítidos, como num display de Game Boy
    d.text((0, BASELINE), chr(cp), font=font, fill=1, anchor="ls")
    preview.paste(cell, (((cp - 0x20) % 16) * 8, ((cp - 0x20) // 16) * 16))
    px = cell.load()
    rows.append("  {" + ",".join("0x%02X" % sum(px[x, y] << (7 - x) for x in range(8)) for y in range(16)) + "}")
open("common/src/font.h", "w").write(
    "/* Gerado por common/scripts/gen-font.py (DejaVu Sans Mono Bold, 8x16). Não editar. */\n"
    "/* FONT8X16[c - 0x20][linha], bit 7 = pixel mais à esquerda. */\n"
    "static const unsigned char FONT8X16[224][16] = {\n" + ",\n".join(rows) + "\n};\n")
if len(sys.argv) > 1:
    preview.resize((16 * 8 * 3, 14 * 16 * 3), Image.NEAREST).convert("L").save(sys.argv[1])
