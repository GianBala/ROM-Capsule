import sys, struct, collections
sys.path.insert(0, ".")
import cgprog, cls
d, s0, n, steps, thumb = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
a = open(f"{d}/m.bin","rb").read(); b = open(f"{d}/o.bin","rb").read(); REC=68; SEED=steps*REC+4
names=[f"r{i}" for i in range(15)]+["pc","cpsr"]
groups = collections.defaultdict(list)
for s in range(n):
    base=s*SEED
    for st in range(steps):
        ra=struct.unpack_from("<17I",a,base+st*REC); rb=struct.unpack_from("<17I",b,base+st*REC)
        if ra!=rb:
            w = cgprog.program(s0+s, thumb)
            pc = 0x02001000 if st==0 else struct.unpack_from("<17I",a,base+(st-1)*REC)[15]
            idx=(pc-0x02001000)//(2 if thumb else 4)
            wd = w[idx] if 0<=idx<len(w) else 0
            c = cls.cls_th(wd) if thumb else cls.cls_arm(wd)
            groups[c].append((s0+s, st, wd, [(names[i], hex(ra[i]), hex(rb[i])) for i in range(17) if ra[i]!=rb[i]][:3]))
            break
for c, v in sorted(groups.items(), key=lambda x:-len(x[1])):
    print(len(v), c, v[0])
