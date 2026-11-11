import os, re, sys, subprocess, struct, shutil, collections
root = "suites/gambatte"; tmp = os.environ.get("GBTMP", "/tmp/gbs"); shutil.rmtree(tmp, ignore_errors=True); os.makedirs(tmp + "/d"); os.makedirs(tmp + "/c")
roms = []
for dp, dn, fn in os.walk(root):
    for f in fn:
        if f.endswith((".gb", ".gbc")): roms.append(os.path.join(dp, f))
roms.sort()
dmg = []; cgb = []
for i, r in enumerate(roms):
    n = os.path.basename(r)
    data = bytearray(open(r, "rb").read())
    if "dmg08" in n:
        d = bytearray(data); d[0x143] = 0
        p = f"{tmp}/d/{i}.gb"; open(p, "wb").write(d)
        if d[0x147] == 0: d[0x147] = 0x13
        if len(d) < 0x10000: d += bytes(0x10000 - len(d))
        q = f"{tmp}/d/{i}_o.gb"; open(q, "wb").write(d); dmg.append((r, p, q))
    if "cgb04c" in n or "cgb_" in n or n.endswith(".gbc") and "dmg08" not in n:
        p = f"{tmp}/c/{i}.gbc"; open(p, "wb").write(data)
        e = bytearray(data)
        if e[0x147] == 0: e[0x147] = 0x13
        if len(e) < 0x10000: e += bytes(0x10000 - len(e))
        q = f"{tmp}/c/{i}_o.gbc"; open(q, "wb").write(e); cgb.append((r, p, q))
print(len(roms), "roms;", len(dmg), "execuções DMG;", len(cgb), "execuções CGB")
def run(cmd, lst, out, k=1):
    paths = [e[k] for e in lst]
    # em lotes (no Windows a linha de comando tem 32 mil caracteres): cada execução grava registros de tamanho fixo, que são concatenados
    with open(out, "wb") as fo:
        for i in range(0, len(paths), 200):
            subprocess.run(cmd + [out + ".parte"] + paths[i:i + 200], check=True)
            fo.write(open(out + ".parte", "rb").read())
    os.remove(out + ".parte")
REC = 8 + 80 + 640
for tag, lst, model in (("dmg", dmg, "DMG"), ("cgb", cgb, "CGB")):
    run(["./shot_mgba", model, "15"], lst, f"{tmp}/{tag}_m.bin")
    if tag == "dmg":
        run(["./shot_ours_dmg", model, "15"], lst, f"{tmp}/{tag}_og.bin", 2)
        run(["./shot_ours_cgb", model, "15"], lst, f"{tmp}/{tag}_oc.bin", 2)
    else:
        run(["./shot_ours_cgb", model, "15"], lst, f"{tmp}/{tag}_oc.bin", 2)
import pickle
pickle.dump((dmg, cgb), open(f"{tmp}/lists.pkl", "wb"))
