import struct, subprocess, collections, sys, re
d="o_dma"; s0=int(sys.argv[1]); n=int(sys.argv[2]); a=open(f"{d}/m.bin","rb").read(); b=open(f"{d}/o.bin","rb").read()
groups=collections.defaultdict(list)
for s in range(n):
    ra=struct.unpack_from("<24I",a,s*96); rb=struct.unpack_from("<24I",b,s*96)
    ds=[i for i in range(24) if ra[i]!=rb[i] and not (2<=i<14 and (i-2)%3<2)]
    if not ds: continue
    info=subprocess.run(["./dmaprint",str(s0+s)],capture_output=True,text=True).stdout.strip()
    m=re.match(r"ch=(\d) sad=(\w+) dad=(\w+) cnt=(\d+) ctl=(\w+) \(dst=(\d) src=(\d) w32=(\d) irq=(\d)\) waitcnt=(\w+)",info)
    ch,sad,dad,cnt,ctl,dc,sc,w32,irq,wc=m.groups(); sad=int(sad,16); dad=int(dad,16)
    key=(f"src={sad>>24:02X}", f"dst={dad>>24:02X}", "cyc" if 0 in ds else "mem")
    groups[key].append((s0+s,info,ra[0],rb[0],ds))
for k,v in sorted(groups.items(), key=lambda x:-len(x[1])):
    print(k,len(v))
    for e in v[:2]: print("    ",e[0],e[2],e[3],e[4],e[1])
