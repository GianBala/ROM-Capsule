import sys, glob, re, os
from PIL import Image, ImageDraw
# montage.py PASTA PREFIXO SAIDA.png COLUNAS ESCALA: folha de contato das capturas PREFIXO.<quadro>.ppm
d, pre, out, cols, esc = sys.argv[1], sys.argv[2], sys.argv[3], int(sys.argv[4]), float(sys.argv[5])
mn = int(sys.argv[6]) if len(sys.argv) > 6 else 0; mx = int(sys.argv[7]) if len(sys.argv) > 7 else 10**9
fs = sorted(glob.glob(f"{d}/{pre}.*.ppm"), key=lambda p: int(re.search(r"\.(\d+)\.ppm$", p).group(1)))
fs = [p for p in fs if mn <= int(re.search(r"\.(\d+)\.ppm$", p).group(1)) <= mx]
ims = [(int(re.search(r"\.(\d+)\.ppm$", p).group(1)), Image.open(p).convert("RGB")) for p in fs]
if not ims: sys.exit("sem imagens")
w, h = ims[0][1].size; w2, h2 = int(w * esc), int(h * esc); rows = (len(ims) + cols - 1) // cols
sheet = Image.new("RGB", (cols * w2, rows * (h2 + 12)), (40, 40, 40)); dr = ImageDraw.Draw(sheet)
for i, (f, im) in enumerate(ims):
    x, y = (i % cols) * w2, (i // cols) * (h2 + 12)
    sheet.paste(im.resize((w2, h2), Image.NEAREST), (x, y + 12)); dr.text((x + 2, y), str(f), fill=(255, 255, 0))
sheet.save(out); print(len(ims), "quadros ->", out, sheet.size)
