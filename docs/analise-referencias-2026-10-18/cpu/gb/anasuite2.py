import pickle, collections, os, re
tmp = "/tmp/gbs"; runs, glyph = pickle.load(open(f"{tmp}/runs.pkl", "rb"))
def result(rec, ex):
    mono = rec[8:88]
    if ex == "blank": return not any(mono)
    if ex and re.fullmatch(r"[0-9A-F]+", ex) and all(c in glyph for c in ex):
        return all(mono[k*8:(k+1)*8] == glyph[c] for k, c in enumerate(ex))
    return None
tab = collections.defaultdict(lambda: collections.Counter())
for (tag, i), (name, ex, d) in runs.items():
    sub = os.path.relpath(name, "suites/gambatte").split("/")[0]
    km = result(d["m"], ex); ko = result(d["oc"], ex)
    if km is None: continue
    tab[(tag, sub)][("m" if km else "-") + ("o" if ko else "-")] += 1
print(f"{'':4s} {'grupo':26s}  ambos  só-mGBA  só-nosso  nenhum")
tot = collections.Counter()
for (tag, sub), c in sorted(tab.items()):
    print(f"{tag:4s} {sub:26s} {c['mo']:5d}  {c['m-']:7d}  {c['-o']:8d}  {c['--']:6d}")
    for k, v in c.items(): tot[(tag, k)] += v
print(dict(tot))
