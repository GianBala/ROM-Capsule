import struct, collections, sys
d=sys.argv[1]; n=int(sys.argv[2])
a=open(d+"/m.bin","rb").read(); b=open(d+"/o.bin","rb").read()
bad=collections.Counter()
for s in range(n):
    ra=struct.unpack_from("<6I",a,s*24); rb=struct.unpack_from("<6I",b,s*24)
    d=tuple(i for i in range(6) if ra[i]!=rb[i])
    if d: bad[d]+=1
print(n-sum(bad.values()),"de",n,"iguais", dict(bad))
