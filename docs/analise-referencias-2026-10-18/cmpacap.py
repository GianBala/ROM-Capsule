# cmpacap.py DIR N [MOSTRAR]: compara a memória capturada pelo SNDCAP0/1 e o SNDCAP0CNT, melonDS (m.bin) contra o nosso motor (o.bin)
import struct, sys
d=sys.argv[1]; n=int(sys.argv[2]); show=int(sys.argv[3]) if len(sys.argv)>3 else 0; N=520
a=open(d+"/m.bin","rb").read(); b=open(d+"/o.bin","rb").read(); bad=0; shown=0
for s in range(n):
    ra=struct.unpack_from("<%dI"%N,a,s*N*4); rb=struct.unpack_from("<%dI"%N,b,s*N*4)
    dd=[i for i in range(N) if ra[i]!=rb[i]]
    if dd:
        bad+=1
        if shown<show:
            shown+=1; print("sem",s+1,"dif em",len(dd),"palavras; primeira",dd[0],"cnt mel %04x nosso %04x"%(ra[512],rb[512]),[(i,hex(ra[i]),hex(rb[i])) for i in dd[:4]])
print(n-bad,"de",n,"iguais")
