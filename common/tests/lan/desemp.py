# desemp.py PASTA... : custo por quadro (com a espera da rede) gravado pelo piloto: quantos quadros passaram de 16,7 ms e o pior segundo
import sys,struct
for n in sys.argv[1:]:
    o=[]
    for l in'ab':
        try:d=open('r/%s/%s.fps'%(n,l),'rb').read()
        except OSError:o.append(l+' ?');continue
        v=[c for f,c in struct.iter_unpack('<II',d[:len(d)//8*8])];s=sorted(v);k=len(v)
        # ritmo por segundo: 60 quadros seguidos; se a soma passa de 1 s, a velocidade cai
        w=[60e6/max(1e6,sum(v[i:i+60])) for i in range(0,k-60,60)]
        lento=sum(1 for x in w if x<57)
        o.append('%s: mediana %.1f ms p99 %.1f pior %.0f | >16,7 ms %.2f%% | segundos abaixo de 57 q/s: %d de %d (pior %.0f)'%(l,s[k//2]/1e3,s[int(k*.99)]/1e3,s[-1]/1e3,100*sum(x>16743 for x in v)/k,lento,len(w),min(w or [0])))
    print('%-14s'%n,'\n               '.join(o))
