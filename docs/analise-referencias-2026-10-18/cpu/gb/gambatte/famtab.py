import sys, collections, os, glob
# famtab.py cfg1 cfg2 ... : por diretório de teste, quantos passam no nosso motor (oc) em cada configuração, e quantos o mGBA passa
def load(n):
    d = {}
    for l in open(f"scan/pass_{n}.txt"):
        t, k, r, name = l.split(' ', 3)
        d[(t, k, name.strip())] = r
    return d
cfgs = sys.argv[1:]
data = {c: load(c) for c in cfgs}
base = data[cfgs[0]]
fam = collections.defaultdict(lambda: collections.defaultdict(int))
for (t, k, name), r in base.items():
    sub = name.split('/')[2] if name.count('/') >= 3 else name.split('/')[1]
    if k == 'm': fam[(t, sub)]['mGBA'] += (r == 'ok')
    fam[(t, sub)]['n'] += (k == 'oc')
for c in cfgs:
    for (t, k, name), r in data[c].items():
        if k != 'oc': continue
        sub = name.split('/')[2] if name.count('/') >= 3 else name.split('/')[1]
        fam[(t, sub)][c] += (r == 'ok')
print("%-6s %-22s %5s %5s " % ("mod", "familia", "n", "mGBA") + " ".join("%5s" % c for c in cfgs))
for key in sorted(fam):
    f = fam[key]
    vals = [f[c] for c in cfgs]
    if len(set(vals + [f['mGBA']])) == 1: continue
    print("%-6s %-22s %5d %5d " % (key[0], key[1], f['n'], f['mGBA']) + " ".join("%5d" % v for v in vals))
print("TOTAL oc:", {c: sum(1 for (t, k, n), r in data[c].items() if k == 'oc' and r == 'ok') for c in cfgs})
