import struct, collections, subprocess, sys
n=int(sys.argv[1]); a=open("o_h/m.bin","rb").read(); b=open("o_h/o.bin","rb").read()
bad=collections.Counter(); ex={}
for s in range(n):
    ra=struct.unpack_from("<8I",a,s*32); rb=struct.unpack_from("<8I",b,s*32)
    dm=(ra[1]-ra[0]); do=(rb[1]-rb[0]); first=ra[0]-rb[0]
    d=[]
    if first not in (0,-4): d.append("rec0")
    if dm!=do: d.append("fim")
    if ra[2]!=rb[2]: d.append("FF55")
    if ra[3]!=rb[3] or ra[4]!=rb[4]: d.append("VRAM")
    if d: bad[tuple(d)]+=1; ex.setdefault(tuple(d),[]).append((s+1,ra[:3],rb[:3]))
print(n-sum(bad.values()),"iguais de",n)
for k,v in bad.most_common():
    print(v,k)
    for e in ex[k][:3]: print("   ",e, subprocess.run(["./hdprint",str(e[0])],capture_output=True,text=True).stdout.strip())
