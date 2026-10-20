# cmpbox.py DIR N [MOSTRAR]: compara os registros de box3d (BOX/POS/VEC_TEST e matrizes de resultado) do melonDS (m.bin) e do nosso motor (o.bin)
import struct, sys, collections
d=sys.argv[1]; n=int(sys.argv[2]); N=64
a=open(d+"/m.bin","rb").read(); b=open(d+"/o.bin","rb").read()
names=["box%d"%i for i in range(6)]+["pos%d.%d"%(p,i) for p in range(4) for i in range(4)]+["vec%d.%d"%(v,i) for v in range(4) for i in range(2)]+["clip%d"%i for i in range(16)]+["vmtx%d"%i for i in range(9)]+["gxstat"]
names+=["pad"]*(N-len(names))
bad=collections.Counter(); seeds=0
for s in range(n):
    ra=struct.unpack_from("<%dI"%N,a,s*N*4); rb=struct.unpack_from("<%dI"%N,b,s*N*4)
    d_=[i for i in range(N) if ra[i]!=rb[i]]
    if d_: seeds+=1
    for i in d_: bad[names[i].rstrip("0123456789.")]+=1
    if d_ and len(sys.argv)>3 and s<int(sys.argv[3]): print(s+1,[ (names[i],hex(ra[i]),hex(rb[i])) for i in d_[:6]])
print(n-seeds,"de",n,"iguais; campos com diferença:",dict(bad))
