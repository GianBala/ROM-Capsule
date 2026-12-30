# resp.py NOME:J1:J2 : na sala do Coliseu, quadros entre apertar a direcao e o personagem andar, na propria tela e na do outro
import sys
from g3 import *
OB=dict(Ruby=0x030048A0,Sapphire=0x030048A0,Emerald=0x02037350,FireRed=0x02036E38,LeafGreen=0x02036E38)
n,j1,j2=sys.argv[1].split(':')[:3];P=W+'/r/'+n;a,b,x,y=par(j1,j2,P);ap={0:[],1:[]};fim=[0,0];er=[]
def go(i,g):
    try:
        entrar(g);g.cmd('W %s/%s.vig '%(P,g.lado)+' '.join('%x:4'%(OB[g.nome]+0x24*k+0x10) for k in range(8)))
        g.r(120+i*100)
        for q in range(12):
            k=('up','down')[q%2] if q>1 else 'up';ap[i].append(g.f);g.r(14,k);g.r(186)
        g.shot()
    except Exception as e:er.append(repr(e))
    fim[i]=1
    try:
        while not all(fim):g.r(20)
    except Caiu:pass
T=[threading.Thread(target=go,args=z) for z in((0,a),(1,b))]
for z in T:z.start()
for z in T:z.join()
for g in(a,b):g.fim()
def eventos(l):
    o=[];ant=None
    for z in open(P+'/%s.vig'%l):
        c=z.split();v=c[1:]
        if ant:o+=[(int(c[0]),k) for k in range(8) if v[k]!=ant[k]]
        ant=v
    return o
ev={l:eventos(l) for l in'ab'};R={}
from collections import Counter
for i,l in((0,'a'),(1,'b')):
    # a posicao do proprio personagem na lista de objetos e a que muda logo depois do botao; a do outro e a outra
    c=Counter(z[1] for f in ap[i] for z in ev[l] if f<z[0]<=f+20);R[l]=c.most_common(1)[0][0] if c else None
me={}
for i,l in((0,'a'),(1,'b')):
    o='ba'[i];pr=[z[0]-f for f in ap[i] for z in ev[l] if z[1]==R[l] and f<z[0]<=f+60]
    out=[k for k in {z[1] for z in ev[o]} if k!=R[o]];ou=[]
    for f in ap[i]:
        e=[z[0]-f for z in ev[o] if z[1] in out and f-90<z[0]<=f+90];ou+=e[:1]
    me[l]=(sorted(pr),sorted(ou))
q=lambda v:v[len(v)//2] if v else None
A,B=me['a'],me['b'];ida=(q(A[1])+q(B[1]))/2 if A[1] and B[1] else None
print(n,'%s x %s | na propria tela: %s e %s quadros (pior %s e %s) | na tela do outro: %s quadros em media dos dois sentidos'%(j1,j2,q(A[0]),q(B[0]),A[0][-1:],B[0][-1:],ida),er or '')
