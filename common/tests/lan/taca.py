# taca.py NOME:J1:J2 : COLOSSEUM2 do Yellow (torneios). Grupo de 3 no nivel 50 (copia do save, ajustada na memoria) para poder entrar na Poke Cup
import sys
from gbat import *
import gbat
class Taca(Lutador):
    def ajusta(s):
        g=s.g;e=s.E;poe=lambda a,b:g.cmd('w %x %x'%(a,b))
        poe(e['pc'],3);poe(e['pc']+4,0xFF)
        for i in range(3):poe(e['pm']+44*i+33,50);poe(e['pm']+44*i+3,50)
    def entrar(s):
        g=s.g;g.r(s.atraso);g.r(330);s.vigia();aj=0;n=0
        if os.environ.get('VIDEO'):g.cmd('v %s/%s.raw'%(g.pasta,g.lado))
        while 1:
            s.passo()
            if s.mp==SALA[1] or s.fl:break
            if s.mp not in(0,) and not aj and g.m((s.E['pc'],1))[0][0]==6:s.ajusta();aj=1;s.foto('ajuste')
            if 'COLOSSEUM2' in s.j and '>COLOSSEUM2' not in s.j and '>' in s.j:g.b('down',5,15);n+=1;continue
            if g.g==1 and s.mp not in(0,0xF0) and 'COLOSSEUM' not in s.j and not s.txt():g.b('up',5,10)
            if any(re.search(r'\|_(W|Wh.*|Where.*|OK.*|Please wait.*|Please w.*) *_\|',l) for l in mostra(s.t).split('\n')) and '>COLOSSEUM' not in s.j:g.r(4);continue
            g.b('a',5,25)
        g.r(150);s.foto('sala')
gbat.Lutador=Taca
if __name__=='__main__':
    x=sys.argv[1].split(':');batalha(x[1],x[2],x[0],nada,nada,int(x[3]) if len(x)>3 and x[3] else 1,120000)
    import subprocess;print(subprocess.run([sys.executable,D+'/resumo.py',x[0]],capture_output=True,text=True,encoding='utf-8',errors='replace').stdout)
