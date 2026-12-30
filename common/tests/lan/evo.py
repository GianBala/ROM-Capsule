# evo.py NOME:J1:J2 : troca que evolui, geracoes 1 e 2 (especies postas na memoria da copia do save, antes da sala)
import sys
from tgb import *
import tgb
ESP={1:((0x26,0x95),(0x93,0x0E)),2:((64,65),(93,94))}   # Kadabra>Alakazam, Haunter>Gengar
class Evo(Trocador):
    aj=0
    def passo(s):
        super().passo();g=s.g;e=s.E
        if not s.aj and s.mp and g.f>900 and g.m((e['pc'],1))[0][0]==6:
            s.aj=1;t=44 if g.g==1 else 48;i=0 if g.lado=='a' else 1;sp=ESP[g.g][i][0]
            for a in(e['pc']+1+i,e['pm']+t*i):g.cmd('w %x %x'%(a,sp))
            if g.g==2:g.cmd('w %x 0'%(e['pm']+t*i+1))
            g.l('posto',hex(sp),'na posicao',i)
tgb.Trocador=Evo
if __name__=='__main__':
    x=sys.argv[1].split(':');r=tgb.troca(x[1],x[2],x[0],1);o=[]
    u=eval(open(W+'/r/%s/ult.txt'%x[0]).read());e=ESP[ger(x[1])];ok=r.startswith('OK') and u==[e[1][1],e[0][1]]
    print(('OK  evoluiu ' if ok else 'VER ')+str(u)+' '+r)
