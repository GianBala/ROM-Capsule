# trg3.py NOME:J1:J2[:evo] : troca da geracao 3 pelo piloto com o roteiro de botoes de docs/analise-referencias-2026-10-18/cenas; com evo, troca um Kadabra por um Haunter e confere que evoluem
import sys
from g3 import *
import g3
FR=('FireRed','LeafGreen')
def rot(j,papel):
    ini=open(CENAS+'/roteiros/troca_gen3_inicio_%s.txt'%('frlg' if j in FR else 'rse')).read().split()
    sala=open(CENAS+'/roteiros/troca_gen3_sala_%s.txt'%papel).read().split()
    a=[x for x in ini if x!='--press'];u=max(int(x.split(':')[0]) for x in a)
    a+=['%d:a:4'%f for f in range(u+80,4401,80)]
    for x in sala:
        if x!='--press':q=x.split(':');a.append(':'.join([str(int(q[0])+1550)]+q[1:]))
    return [y for x in a for y in('--press',x)]
def muda(g,pos,esp):
    e=E[g.nome]['eu']+100*pos;b=bytearray(g.m((e,100))[0]);pid,ot=u32(b),u32(b,4);r=bytearray(b[32:80])
    for q in range(0,48,4):r[q:q+4]=(u32(r,q)^pid^ot).to_bytes(4,'little')
    gg=ORD[pid%24].index('G')*12;r[gg:gg+4]=esp.to_bytes(2,'little')+b'\0\0';ck=sum(u16(r,i) for i in range(0,48,2))&0xFFFF
    for q in range(0,48,4):r[q:q+4]=(u32(r,q)^pid^ot).to_bytes(4,'little')
    for i,x in enumerate(ck.to_bytes(2,'little')):g.cmd('w %x %x'%(e+28+i,x))
    for i,x in enumerate(r):g.cmd('w %x %x'%(e+32+i,x))
def grupo(g):
    b=g.m((E[g.nome]['eu'],600))[0];return [(u32(b,i*100),mon(b[i*100:i*100+100])['sp']) for i in range(6) if u32(b,i*100)]
def go(i,g,papel,evo,R,fim):
    e=None;fs=[];R[i,'antes']=R[i,'depois']=[]
    try:
        P=sorted((int(x.split(':')[0]),x.split(':')[1],int(x.split(':')[2])) for x in rot(g.nome,papel) if x!='--press');posto=0;ALVO=5 if papel=='lider' else 1
        for f,k,d in P:
            if f<g.f:continue
            if evo and not posto and f>1500:
                g.r(1500-g.f if g.f<1500 else 1);muda(g,ALVO,(64,93)[i]);posto=1
            if f>g.f:g.r(f-g.f)
            if f>1600 and not R[i,'antes']:R[i,'antes']=grupo(g)
            g.r(d,k)
        n=0
        while g.f<13500:
            g.b('a',4,60);n+=1
            if n%12==0:fs.append(g.shot())
        R[i,'depois']=grupo(g);fs.append(g.shot())
    except Caiu as z:e=str(z)
    except Exception:
        import traceback;e=traceback.format_exc()
    R[i,'e']=e;R[i,'fs']=fs;fim[i]=1
    try:
        while not all(fim):g.r(20)
    except Caiu:pass
def troca3(n,j1,j2,evo):
    P=W+'/r/'+n;a,b,x,y=par(j1,j2,P);T0=time.time();R={};fim=[0,0]
    if 'conectado=1' not in x or 'conectado=1' not in y:raise RuntimeError(x+y)
    T=[threading.Thread(target=go,args=z) for z in((0,a,'lider',evo,R,fim),(1,b,'filho',evo,R,fim))]
    for z in T:z.start()
    for z in T:z.join()
    con=[a.con,b.con]
    for g in(a,b):g.fim()
    if all(R[i,'fs'] for i in(0,1)):
        m=max(len(R[i,'fs']) for i in(0,1));folha([p for i in(0,1) for p in R[i,'fs']+R[i,'fs'][-1:]*(m-len(R[i,'fs']))],P+'/folha.png',m)
    A0,A1,B0,B1=R[0,'antes'],R[0,'depois'],R[1,'antes'],R[1,'depois'];ok=0;v=None
    try:
        v=(A1[5],B1[1]);ok=A1[5][0]==B0[1][0] and B1[1][0]==A0[5][0] and A1[:5]==A0[:5] and B1[:1]+B1[2:]==B0[:1]+B0[2:] and (not evo or (A1[5][1],B1[1][1])==(94,65))
    except Exception as z:v=repr(z)
    return '%s %s %s x %s%s %ds quadros %s recebidos (PID, especie) %s con %s erro %s'%('OK ' if ok else 'VER',n,j1,j2,' evolucao' if evo else '',time.time()-T0,[a.f,b.f],v,con,[R[0,'e'],R[1,'e']])
if __name__=='__main__':
    x=sys.argv[1].split(':');print(troca3(x[0],x[1],x[2],len(x)>3 and x[3]=='evo'))
