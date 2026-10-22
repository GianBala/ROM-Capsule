import sys, collections
def load(n):
    d = {}
    for l in open(f"scan/pass_{n}.txt"):
        t, k, r, name = l.split(' ', 3); d[(t, k, name.strip())] = r
    return d
d = load(sys.argv[1]); only_m = collections.defaultdict(list); only_o = collections.defaultdict(list)
tests = {(t, n) for (t, k, n) in d}
for (t, n) in tests:
    m = d.get((t, 'm', n)); o = d.get((t, 'oc', n))
    if m is None or o is None: continue
    sub = n.split('/')[2] if n.count('/') >= 3 else n.split('/')[1]
    if m == 'ok' and o == 'falha': only_m[(t, sub)].append(n.split('/')[-1])
    if o == 'ok' and m == 'falha': only_o[(t, sub)].append(n.split('/')[-1])
print("só o mGBA passa:", sum(len(v) for v in only_m.values()), " só o nosso:", sum(len(v) for v in only_o.values()))
for k, v in sorted(only_m.items(), key=lambda kv: -len(kv[1])): print("  ", k, len(v))
if len(sys.argv) > 2:
    for k, v in sorted(only_m.items()):
        print(k)
        for n in sorted(v): print("     ", n)
