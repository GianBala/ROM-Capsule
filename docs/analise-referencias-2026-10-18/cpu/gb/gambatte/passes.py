import pickle, re, sys, os
tmp = os.environ.get("GBTMP", "/tmp/gbs")
runs, glyph = pickle.load(open(f"{tmp}/runs.pkl", "rb"))
def result(rec, ex):
    mono = rec[8:88]
    if ex == "blank": return not any(mono)
    if ex and re.fullmatch(r"[0-9A-F]+", ex) and all(c in glyph for c in ex):
        return all(mono[k*8:(k+1)*8] == glyph[c] for k, c in enumerate(ex))
    return None
out = open(sys.argv[1], "w")
for (tag, i), (name, ex, d) in sorted(runs.items()):
    for f in d:
        r = result(d[f], ex)
        if r is not None: out.write(f"{tag} {f} {'ok' if r else 'falha'} {name}\n")
