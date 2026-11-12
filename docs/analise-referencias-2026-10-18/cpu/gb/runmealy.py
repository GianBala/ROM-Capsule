import os, glob, subprocess, shutil, sys
from PIL import Image
root = "suites/mealybug-tearoom-tests/ppu"; tmp = os.environ.get("MBTMP", "/tmp/mb"); shutil.rmtree(tmp, ignore_errors=True); os.makedirs(tmp)
roms = sorted(glob.glob(root + "/*.gb"))
FR = sys.argv[1] if len(sys.argv) > 1 else "40"
def prep(r, dmg):
    d = bytearray(open(r, "rb").read())
    if dmg: d[0x143] = 0
    if d[0x147] == 0: d[0x147] = 0x13
    if len(d) < 0x10000: d += bytes(0x10000 - len(d))
    return d
res = {}
for tag, model, ext in (("dmg", "DMG", "gb"), ("cgb", "CGB", "gbc")):
    paths = []; origs = []
    for i, r in enumerate(roms):
        p = f"{tmp}/{tag}_{i}.{ext}"; open(p, "wb").write(prep(r, tag == "dmg")); paths.append(p)
    # mGBA com o ROM original (sem MBC) e a flag certa
    mpaths = []
    for i, r in enumerate(roms):
        d = bytearray(open(r, "rb").read())
        if tag == "dmg": d[0x143] = 0
        p = f"{tmp}/{tag}_m{i}.{ext}"; open(p, "wb").write(d); mpaths.append(p)
    env = dict(os.environ)
    env["FULL"] = f"{tmp}/{tag}_m.full"; subprocess.run(["./shot_mgba", model, FR, f"{tmp}/{tag}_m.bin"] + mpaths, check=True, env=env)
    env["FULL"] = f"{tmp}/{tag}_o.full"; subprocess.run(["./shot_ours_cgb", model, FR, f"{tmp}/{tag}_o.bin"] + paths, check=True, env=env)
    if tag == "dmg":
        env["FULL"] = f"{tmp}/{tag}_og.full"; subprocess.run(["./shot_ours_dmg", model, FR, f"{tmp}/{tag}_og.bin"] + paths, check=True, env=env)
    res[tag] = True
N = 160 * 144 * 3
def frames(path): b = open(path, "rb").read(); return [b[i*N:(i+1)*N] for i in range(len(b)//N)]
def diff(a, ref):  # contagem de pixels diferentes
    return sum(1 for i in range(0, N, 3) if a[i:i+3] != ref[i:i+3])
print(f"{'teste':36s} {'DMG: mGBA':>10s} {'gb':>7s} {'gbc':>7s} | {'CGB-C: mGBA':>12s} {'gbc':>7s} | {'CGB-D: mGBA':>12s} {'gbc':>7s}")
frs = {k: frames(f"{tmp}/{k}.full") for k in ("dmg_m", "dmg_o", "dmg_og", "cgb_m", "cgb_o")}
tot = {k: 0 for k in ("dm", "dg", "dc", "cm", "co", "dm2", "do2")}
for i, r in enumerate(roms):
    base = r[:-3]
    def ref(suf):
        p = base + suf
        if not os.path.exists(p): return None
        im = Image.open(p).convert("RGB"); return im.tobytes() if im.size == (160, 144) else None
    rd = ref("_dmg_blob.png"); rc = ref("_cgb_c.png"); rdd = ref("_cgb_d.png")
    row = [os.path.basename(r)[:-3]]
    cells = []
    if rd: cells += [diff(frs["dmg_m"][i], rd), diff(frs["dmg_og"][i], rd), diff(frs["dmg_o"][i], rd)]
    else: cells += [None]*3
    if rc: cells += [diff(frs["cgb_m"][i], rc), diff(frs["cgb_o"][i], rc)]
    else: cells += [None]*2
    if rdd: cells += [diff(frs["cgb_m"][i], rdd), diff(frs["cgb_o"][i], rdd)]
    else: cells += [None]*2
    print(f"{row[0]:36s} " + " ".join(f"{('-' if c is None else c):>10}" for c in cells))
