# mistura.py NOME:J1:J2 : Berry Blender inteiro; os dois tem de ver o mesmo resultado e ganhar o mesmo Pokeblock
import sys
from blend import *
PB=dict(Ruby=0x7F8,Sapphire=0x7F8,Emerald=0x848)
SETA=dict(Ruby=0x2018054,Sapphire=0x2018054,Emerald=0x20030FA)
def blocos(g):
    b=g.m((sbs(g)[0]+PB[g.nome],320))[0];return [b[i:i+7].hex() for i in range(0,320,8) if b[i]]
def mistura(n,j1,j2,sem=1):
    P=W+'/r/'+n;a,b,x,y=par(j1,j2,P);t=time.time();R={};fim=[0,0]
    if 'conectado=1' not in x or 'conectado=1' not in y:raise RuntimeError(x+y)
    def go(i,g):
        e=None;fs=[];rng=random.Random(sem*10+i)
        try:
            chega(g,(13,4,23,6) if g.nome=='Emerald' else (13,4,18,6));R[i,'antes']=blocos(g);
            if i:       # berries diferentes: na mochila do segundo, a primeira e a segunda trocam de lugar
                o=sbs(g)[0]+(0x790 if g.nome=='Emerald' else 0x740);z=g.m((o,8))[0];poe(g,o,z[4:]+z[:4])
            g.b('up',4,20)
            for k in range(14):g.b('a',5,120)
            g.r(120);fs.append(g.shot())
            g.b('a',5,120)
            fs.append(g.shot());g.b('a',5,60)
            g.b('a',5,60);f0=g.f;al=[int(z) for z in os.environ.get('SETA','224,96').split(',')][i];sa=SETA[g.nome];va=None;vm=0;ac=0
            while g.f-f0<16000:
                x=g.cmd('j 40 %x %x'%(sa,al*256)).split();g.f=int(x[1]);g.con=int(x[2])
                p0=u16(g.m((sa,2))[0]);g.r(1);v=(u16(g.m((sa,2))[0])-p0)&0xFFFF
                if 0x20<=v<0x1400:vm=max(vm,v);par_=0
                else:g.b('a',4,16)
                if len(fs)<20 and g.f-f0>len(fs)*240:fs.append(g.shot())
                if len(blocos(g))>len(R[i,'antes']):break
            R[i,'v']=(vm,ac);g.l('velocidade maxima',vm,'apertos',ac)
            g.r(100);fs.append(g.shot());R[i,'depois']=blocos(g);g.r(200);fs.append(g.shot())
        except(Fim,Caiu) as z:e=str(z)
        except Exception:
            import traceback;e=traceback.format_exc()
        R[i,'e']=e;R[i,'fs']=fs;fim[i]=1
        try:
            while not all(fim):g.r(20)
        except Caiu:pass
    T=[threading.Thread(target=go,args=z) for z in((0,a),(1,b))]
    for z in T:z.start()
    for z in T:z.join()
    for g in(a,b):g.fim()
    m=max(len(R[i,'fs']) for i in(0,1));folha([p for i in(0,1) for p in R[i,'fs']+R[i,'fs'][-1:]*(m-len(R[i,'fs']))],P+'/folha.png',m)
    nv=[[z for z in R.get((i,'depois'),[])[len(R.get((i,'antes'),[])):]] for i in(0,1)]
    ok=len(nv[0])==len(nv[1])==1 and nv[0]==nv[1] and not R[0,'e'] and not R[1,'e']
    return '%s %s %s x %s %ds quadros %s Pokeblock %s vel/apertos %s erro %s'%('OK ' if ok else 'VER',n,j1,j2,time.time()-t,[a.f,b.f],nv,[R.get((i,'v')) for i in(0,1)],[R[0,'e'],R[1,'e']])
if __name__=='__main__':
    x=sys.argv[1].split(':');print(mistura(*x[:3]))
