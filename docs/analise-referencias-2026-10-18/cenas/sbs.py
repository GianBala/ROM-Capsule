import sys
from PIL import Image, ImageChops
# sbs.py JOGO QUADRO [saida.png] : nossa | referência | diferença
g, f = sys.argv[1], sys.argv[2]
d = f"out/{g}"
a = Image.open(f"{d}/ours/{f}.ppm").convert("RGB"); b = Image.open(f"{d}/ref/{f}.ppm").convert("RGB")
diff = ImageChops.difference(a, b).point(lambda v: 255 if v > 24 else 0)
w, h = a.size; s = Image.new("RGB", (w * 3 + 8, h), (40, 40, 40)); s.paste(a, (0, 0)); s.paste(b, (w + 4, 0)); s.paste(diff, (2 * w + 8, 0))
s = s.resize((s.width * 2, s.height * 2), Image.NEAREST); out = sys.argv[3] if len(sys.argv) > 3 else f"{d}/sbs_{f}.png"; s.save(out); print(out)
