# cmpcap.py DIR N [MOSTRAR]: compara DISPCAPCNT e o conteúdo (hash a cada 16 KB) dos bancos de VRAM depois da captura, melonDS (m.bin) contra o nosso motor (o.bin)
import struct, sys, collections
d=sys.argv[1]; n=int(sys.argv[2]); N=40; show=int(sys.argv[3]) if len(sys.argv)>3 else 0
a=open(d+"/m.bin","rb").read(); b=open(d+"/o.bin","rb").read()
bad=collections.Counter(); seeds=0
for s in range(n):
    ra=struct.unpack_from("<%dI"%N,a,s*N*4); rb=struct.unpack_from("<%dI"%N,b,s*N*4)
    dd=[i for i in range(N) if ra[i]!=rb[i]]
    if dd: seeds+=1
    for i in dd: bad["cnt" if i==0 else "banco%s"%"ABCD"[(i-1)//8]]+=1
    if dd and s<show:
        cap=ra[0]; print(s+1,"cap=%08x (mel) %08x (nosso)"%(ra[0],rb[0]),"src=%d dst=%d size=%d off=%d srcB=%d rdoff=%d eva=%d evb=%d"%((cap>>29)&3,(cap>>16)&3,(cap>>20)&3,(cap>>18)&3,(cap>>25)&1,(cap>>26)&3,cap&31,(cap>>8)&31),[("cnt" if i==0 else "ABCD"[(i-1)//8]+str((i-1)%8)) for i in dd[:10]])
print(n-seeds,"de",n,"iguais; diferenças:",dict(bad))
