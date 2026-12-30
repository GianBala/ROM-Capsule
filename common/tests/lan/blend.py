# blend.py NOME:J1:J2 [passos] : Berry Blender pelo cabo (Ruby, Sapphire, Emerald). Comeca no salao do concurso de Lilycove (copia do save, desvio pelo proprio "continue warp" do jogo)
import sys
from g3 import *
SB=dict(Ruby=(0x02025734,0x02024EA4),Sapphire=(0x02025734,0x02024EA4))
def sbs(g):
    if g.nome=='Emerald':
        a,b=g.m((0x03005D8C,4),(0x03005D90,4));return u32(a),u32(b)
    return SB[g.nome]
def poe(g,a,bs):
    for i,x in enumerate(bs):g.cmd('w %x %x'%(a+i,x))
def chega(g,mapa=(13,4)):
    g.r(250);g.b('start',4,76);g.b('a',4,266)
    a,b=sbs(g);v=g.m((a,16),(b+8,4));g.l('sb1',v[0].hex(),'sb2+8',v[1].hex())
    f=v[1][1];poe(g,b+9,[f|1]);poe(g,a+0xC,[mapa[0],mapa[1],0xFF if len(mapa)>2 else 0,0]+(list(mapa[2].to_bytes(2,'little')+mapa[3].to_bytes(2,'little')) if len(mapa)>2 else [255]*4))
    if g.nome!='Emerald':
        poe(g,a+0x5B0+4*6,[0x11,1,1,0]);poe(g,a+0x740,[x for i in range(8) for x in(133+i,0,20,0)])
    g.b('a',4,196);g.b('a',4,196)
    for i in range(6):g.b('b',4,100)
    g.l('pos',pos(g));return pos(g)
if __name__=='__main__':
    n,j1,j2=sys.argv[1].split(':');P=W+'/r/'+n;a,b,x,y=par(j1,j2,P);print(x,y);F={}
    def go(g):
        try:
            print(g.lado,chega(g,(13,4,23,6) if g.nome=='Emerald' else (13,4,18,6)));fs=[g.shot()]
            for p in sys.argv[2].split(',') if len(sys.argv)>2 else []:
                k,h,d=(p.split(':')+['16','20'])[:3];g.b(k,int(h),int(d));fs.append(g.shot())
            print(g.lado,pos(g))
        except Exception as e:print(repr(e))
        F[g.lado]=fs
    T=[threading.Thread(target=go,args=(g,)) for g in(a,b)]
    for t in T:t.start()
    for t in T:t.join()
    folha(F['a']+F['b'],P+'/f.png',len(F['a']))
    for g in(a,b):g.fim()
