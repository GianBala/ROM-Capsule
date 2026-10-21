import sys, subprocess, os, shutil
# showrom.py MODELO(dmg|cgb) ARQUIVO: mostra o canto superior esquerdo da tela no mGBA e nos nossos motores
model, path = sys.argv[1], sys.argv[2]
data = bytearray(open(path, "rb").read())
if model == "dmg": data[0x143] = 0
os.makedirs("/tmp/sr", exist_ok=True)
a = "/tmp/sr/m." + ("gb" if model == "dmg" else "gbc"); open(a, "wb").write(data)
e = bytearray(data)
if e[0x147] == 0: e[0x147] = 0x13
if len(e) < 0x10000: e += bytes(0x10000 - len(e))
b = "/tmp/sr/o." + ("gb" if model == "dmg" else "gbc"); open(b, "wb").write(e)
REC = 8 + 80 + 640
def show(tag, out):
    r = open(out, "rb").read()[:REC]; cls = r[88:728]
    print(tag)
    for y in range(8): print("   " + "".join(" .:#"[cls[y*80+x]] for x in range(40)))
subprocess.run(["./shot_mgba", model.upper(), "15", "/tmp/sr/m.bin", a], check=True); show("mGBA", "/tmp/sr/m.bin")
subprocess.run(["./shot_ours_cgb", model.upper(), "15", "/tmp/sr/oc.bin", b], check=True); show("nosso gbc", "/tmp/sr/oc.bin")
if model == "dmg":
    subprocess.run(["./shot_ours_dmg", model.upper(), "15", "/tmp/sr/og.bin", b], check=True); show("nosso gb", "/tmp/sr/og.bin")
