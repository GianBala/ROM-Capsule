import pickle, collections, os, re, sys
tmp = "/tmp/gbs"; runs, glyph = pickle.load(open(f"{tmp}/runs.pkl", "rb"))
def result(rec, ex):
    mono = rec[8:88]
    if ex == "blank": return not any(mono)
    if ex and re.fullmatch(r"[0-9A-F]+", ex) and all(c in glyph for c in ex):
        return all(mono[k*8:(k+1)*8] == glyph[c] for k, c in enumerate(ex))
    return None
want = sys.argv[1]  # "m-" só mGBA acerta | "-o" só nosso acerta
for (tag, i), (name, ex, d) in sorted(runs.items()):
    km = result(d["m"], ex); ko = result(d["oc"], ex)
    if km is None: continue
    k = ("m" if km else "-") + ("o" if ko else "-")
    if k == want: print(tag, os.path.relpath(name, "suites/gambatte"), "esperado", ex)
