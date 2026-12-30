# ttc.py NOME:J1:J2 : Time Capsule (geracao 1 com a 2) lendo a tela; compara ID, experiencia, DVs, golpes e nivel do grupo enviado e do recebido
import sys
from tgb import *
os.environ['PIL_TC']='1'
class Tc(Trocador):
    alvo_mapa=4
    def entrar(s):
        g=s.g
        if g.g==1:return super().entrar()
        g.r(s.atraso);g.r(250);g.b('start',4,76);g.b('a',4,166);g.b('a',4,196);g.b('a',4,300);g.b('a',4,300)
        for i in range(6):g.b('b',4,60)
        s.passo();s.foto('ini')
        for k in ['down']*2+['right']*9+['up']*3:g.b(k,8,52)
        s.passo();s.foto('balcao')
        while 1:
            s.passo()
            if s.mp==4:break
            g.b('a',5,25)
        g.r(150);s.foto('sala')
    def norma(s,b):
        t=44 if s.g.g==1 else 48;o=[]
        for i in range(0,len(b),t):
            m=b[i:i+t]
            o.append((m[12:14]+m[14:17]+m[17:27]+m[27:29]+m[8:12]+m[33:34]) if t==44 else (m[6:8]+m[8:11]+m[11:21]+m[21:23]+m[2:6]+m[31:32]))
        return b''.join(o).hex()
    def le(s):
        a,b,c,d=super().le();return (a,s.norma(bytes.fromhex(b)),c,s.norma(bytes.fromhex(d)))
def par_tc(j1,j2,P):
    sv=lambda j:W+'/saves0/%s%s.sav'%(j.lower(),'_tc' if ger(j)==2 else '')
    return par(j1,j2,P,sv(j1),sv(j2))
import tgb
tgb.Trocador=Tc;tgb.par=par_tc
if __name__=='__main__':
    x=sys.argv[1].split(':');print(tgb.troca(x[1],x[2],x[0],int(x[3]) if len(x)>3 else 1))
