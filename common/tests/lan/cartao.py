# cartao.py NOME:J1:J2 : na sala do Coliseu, cada um fala com o outro e ve o Trainer Card dele
import sys
from g3 import *
def cartao(n,j1,j2):
    P=W+'/r/'+n;a,b,x,y=par(j1,j2,P);F={};fim=[0,0];er=[]
    if 'conectado=1' not in x or 'conectado=1' not in y:raise RuntimeError(x+y)
    def go(i,g):
        fs=[]
        try:
            entrar(g);g.l(pos(g));fs.append(g.shot())
            if i:g.r(900)                 # um de cada vez: primeiro o lider olha o do outro, depois o contrario
            g.b('left' if i else 'right',4,30);g.b('a',5,60);fs.append(g.shot());g.r(120);fs.append(g.shot());g.b('a',5,60);g.r(60);fs.append(g.shot());g.b('a',5,60);g.r(60);fs.append(g.shot())
            for k in range(4):g.b('b',5,50)
            fs.append(g.shot())
            if not i:g.r(1500)
            p=pos(g);g.b('up',16,24);g.l('andou',p,pos(g));fs.append(g.shot())
        except Exception as e:er.append(repr(e))
        F[i]=fs;fim[i]=1
        try:
            while not all(fim):g.r(20)
        except Caiu:pass
    T=[threading.Thread(target=go,args=z) for z in((0,a),(1,b))]
    for z in T:z.start()
    for z in T:z.join()
    c=[a.con,b.con]
    for g in(a,b):g.fim()
    folha(F[0]+F[1],P+'/folha.png',max(len(F[0]),1));return n+' %s x %s erro %s con %s'%(j1,j2,er,c)
if __name__=='__main__':
    x=sys.argv[1].split(':');print(cartao(*x[:3]))
