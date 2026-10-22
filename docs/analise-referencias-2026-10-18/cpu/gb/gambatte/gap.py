import pickle, re, collections, sys, os
tmp = os.environ.get("GBTMP", "/tmp/gbs")
runs, glyph = pickle.load(open(f"{tmp}/runs.pkl", "rb"))
def result(rec, ex):
    mono = rec[8:88]
    if ex == "blank": return not any(mono)
    if ex and re.fullmatch(r"[0-9A-F]+", ex) and all(c in glyph for c in ex):
        return all(mono[k*8:(k+1)*8] == glyph[c] for k, c in enumerate(ex))
    return None
gap = collections.defaultdict(list); extra = collections.defaultdict(list)
for (tag, i), (name, ex, d) in runs.items():
    ours = "oc" if tag == "cgb" else "og"
    m = result(d["m"], ex); o = result(d[ours], ex)
    if m is None or o is None: continue
    sub = name.split("/")[2] if name.count("/") >= 3 else name.split("/")[1]
    if m and not o: gap[(tag, sub)].append(os.path.basename(name))
    if o and not m: extra[(tag, sub)].append(os.path.basename(name))
print("== só o mGBA passa (lacunas nossas) ==")
for k, v in sorted(gap.items(), key=lambda kv: -len(kv[1])): print(k, len(v))
print("== só o nosso passa (defeitos do mGBA) ==")
for k, v in sorted(extra.items(), key=lambda kv: -len(kv[1])): print(k, len(v))
pickle.dump((dict(gap), dict(extra)), open(f"{tmp}/gap.pkl", "wb"))
print(sum(len(v) for v in gap.values()), sum(len(v) for v in extra.values()))
