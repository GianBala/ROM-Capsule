# torre.py NOME:Emerald:Emerald : Battle Tower, sala Link Multi: os dois jogadores juntos contra o jogo; compara os 4 Pokemon em campo dos dois lados
import sys
from blend import *
I='up:10,a:5:150,a:5:150,a:5:150,a:5:150,a:5:150,a:5:150,down:5:20,a:5:150,a:5:150'
ESC=dict(a=',a:5:60,a:5:60,down:5:20,a:5:60,a:5:60',b=',down:5:20,down:5:20,a:5:60,a:5:60,down:5:20,a:5:60,a:5:60')
def torre(n,quadros=60000):
    P=W+'/r/'+n;a,b,x,y=par('Emerald','Emerald',P);t0=time.time();F={};R={};fim=[0,0]
    if 'conectado=1' not in x or 'conectado=1' not in y:raise RuntimeError(x+y)
    def go(i,g):
        fs=[];er=None;lutas=0;em=0
        try:
            chega(g,(26,5,18,7));e=E['Emerald']
            g.cmd('W %s/%s.vig '%(P,g.lado)+' '.join('%x:2'%(o+100*k+0x56) for o in(0x20244EC,0x2024744) for k in range(6)))   # HP dos dois grupos
            for p in (I+ESC[g.lado]).split(','):
                k,h,d=(p.split(':')+['16','20'])[:3];g.b(k,int(h),int(d))
            rng=random.Random(i);u=None;des=g.f
            while g.f<quadros:
                t,o,c,f=g.m((e['tipo'],4),(e['out'],1),(e['mcur'],4),(e['cf'],16));lt=bool(u32(t)&2) and not o[0]
                if o[0] and em:lutas+=1;g.l('fim da luta',o[0]);R[i,'res']=R.get((i,'res'),[])+[o[0]]
                if lt and (g.lado,'ini') not in R:R[g.lado,'ini']=g.f+120
                em=lt
                g.b('a',4,16)
                if rng.random()<.12:g.b(rng.choice(('right','down','left','up')),4,8)
                if len(fs)<26 and g.f>5000+len(fs)*1200:fs.append(g.shot())
                if not g.con:er='conexao caiu no quadro %d'%g.f;break
                if lutas>=1:g.r(200);break
        except Exception as z:er=repr(z)
        F[g.lado]=fs+[g.shot()] if g.p.poll() is None else fs;R[i,'e']=er;R[i,'l']=lutas;fim[i]=1
        try:
            while not all(fim):g.r(20)
        except Caiu:pass
    T=[threading.Thread(target=go,args=z) for z in((0,a),(1,b))]
    for t in T:t.start()
    for t in T:t.join()
    for g in(a,b):g.fim()
    m=max(len(v) for v in F.values());folha([p for l in'ab' for p in F[l]+F[l][-1:]*(m-len(F[l]))],P+'/folha.png',m)
    def seq(l):   # por Pokemon, a sequencia de HP; o grupo comeca a valer quando a luta comeca
        L=[z.split() for z in open(P+'/%s.vig'%l)];o=[]
        for k in range(12):
            v=[]
            for z in L:
                h=int(z[1+k][2:]+z[1+k][:2],16)
                if int(z[0])>R.get((l,'ini'),0) and (not v or v[-1]!=h):v.append(h)
            o.append(v)
        return o
    A,B=seq('a'),seq('b')
    ok=not R[0,'e'] and not R[1,'e'] and R[0,'l']==R[1,'l']>=1 and sorted(A[:6])==sorted(B[:6]) and sorted(A[6:])==sorted(B[6:]) and sum(map(len,A))>14
    return '%s %s %ds quadros %s lutas %s resultado %s erro %s\n a %s\n b %s'%('OK ' if ok else 'VER',n,time.time()-t0,[a.f,b.f],[R[0,'l'],R[1,'l']],[R.get((i,'res')) for i in(0,1)],[R[0,'e'],R[1,'e']],A,B)
if __name__=='__main__':print(torre(sys.argv[1].split(':')[0]))
