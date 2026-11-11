import pickle, collections, os, re, struct, sys
tmp = os.environ.get("GBTMP", "/tmp/gbs"); dmg, cgb = pickle.load(open(f"{tmp}/lists.pkl", "rb")); REC = 8 + 80 + 640
def load(path):
    b = open(path, "rb").read(); return [b[i*REC:(i+1)*REC] for i in range(len(b)//REC)]
def expected(name, model):
    t = re.sub(r"\.(gbc|gb)$", "", os.path.basename(name)).split("_")
    idx = [i for i, x in enumerate(t) if x == model]
    if not idx: return None
    j = idx[0] + 1
    while j < len(t):
        x = t[j]
        if x.startswith("out"): return x[3:]
        if x == "blank" or (x == "cgb" and j + 1 < len(t) and t[j+1] == "blank"): return "blank"
        j += 1
    return None
runs = {}
for tag, lst, model, files in (("dmg", dmg, "dmg08", ("m", "og", "oc")), ("cgb", cgb, "cgb04c", ("m", "oc"))):
    data = {f: load(f"{tmp}/{tag}_{f}.bin") for f in files}
    for i, e in enumerate(lst):
        runs[(tag, i)] = (e[0], expected(e[0], model), {f: data[f][i] for f in files})
# glifos: moda do mGBA, por caractere hexa, tile 0 de execuções de 1 caractere
gl = collections.defaultdict(collections.Counter)
for (tag, i), (name, ex, d) in runs.items():
    if ex and re.fullmatch(r"[0-9A-F]", ex):
        gl[ex][d["m"][8:16]] += 1
glyph = {k: v.most_common(1)[0][0] for k, v in gl.items()}
print("glifos aprendidos:", sorted(glyph), {k: sum(v.values()) for k, v in sorted(gl.items())})
def result(rec, ex):
    mono = rec[8:88]
    if ex == "blank": return not any(mono)
    if ex and re.fullmatch(r"[0-9A-F]+", ex) and all(c in glyph for c in ex):
        return all(mono[k*8:(k+1)*8] == glyph[c] for k, c in enumerate(ex))
    return None
stat = collections.defaultdict(lambda: collections.Counter())
dis = collections.defaultdict(list)
for (tag, i), (name, ex, d) in runs.items():
    for f, rec in d.items():
        r = result(rec, ex)
        stat[(tag, f)]["ok" if r else "falha" if r is False else "?"] += 1
    if tag == "dmg":
        a, b = d["og"], d["oc"]; m = d["m"]
    ka = result(d["m"], ex); kb = {f: result(d[f], ex) for f in d if f != "m"}
    for f, r in kb.items():
        if r is not None and ka is not None and r != ka: dis[(tag, f)].append((name, ex, ka, r))
for k, v in sorted(stat.items()): print(k, dict(v))
for k, v in dis.items():
    print(k, "discordâncias com o mGBA:", len(v))
    for e in v[:6]: print("   ", e)
pickle.dump((runs, glyph), open(f"{tmp}/runs.pkl", "wb"))
