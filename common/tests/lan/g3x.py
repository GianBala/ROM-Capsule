# g3x.py MODO NOME:J1:J2[:sem] : outras funcoes do cabo da geracao 3. MODO dupla (batalha em dupla inteira) | record (Record Corner) | cartao (Trainer Card)
import sys
from g3 import *
import g3
def entrar_modo(g,modo):
    n=g.nome;rs=n in('Ruby','Sapphire');g.r(250);g.b('start',4,76);g.b('a',4,266);g.b('a',4,196);g.b('a',4,196)
    for i in range(6):g.b('b',4,100)
    if rs:
        for k in(('down',)+('right' if modo=='record' else 'left',)*3+('up',)):g.b(k,16,20)
        for i in range(8 if modo!='record' else 3):g.b('a',5,150)
        if modo=='dupla':g.b('down',5,20)
    else:
        if n!='Emerald':
            for k in('right',)*4+('up',):g.b(k,16,20)
        g.b('a',5,190);g.b('a',5,190);g.b('down',5,20)
        if modo=='record':g.b('down',5,20)
        else:
            g.b('a',5,150)
            if modo=='dupla':g.b('down',5,20)
    g.shot(g.lado+'-menu');p0=pos(g)[2:];g.mapa0=p0
    while pos(g)[2:]==p0:
        g.b('a',5,95)
        if g.f>15000 or not g.con:g.shot(g.lado+'-erro');raise Fim('nao entrou na sala')
    g.r(300)
ALVO=dict(Ruby=0x802c2ed,Sapphire=0x802c2ed,Emerald=0x8057825,FireRed=0x802e675,LeafGreen=0x802e675)
class Dupla(Lutador3):
    def rd(s):
        g=s.g;e=s.E
        if g.f>s.lim:raise Fim('limite de quadros')
        if not g.con:raise Fim('conexao caiu')
        t,c,cu,mc,pi,o,tx=g.m((e['tipo'],4),(e['cf'],16),(e['cur'],4),(e['mcur'],4),(e['pi'],8),(e['out'],1),(e['txt'],96))
        s.tipo=u32(t);s.F=[u32(c,4*k) for k in range(4)];s.CU=cu;s.MC=mc;s.pi=[u16(pi,2*k) for k in range(4)];s.out=o[0];s.f=s.F[s.i]
        x=texto(tx)
        if x!=getattr(s,'ut',None):s.ut=x;g.l('TXT',x)
    def vigia(s):
        e=s.E;s.g.cmd('W %s/%s.vig '%(s.g.pasta,s.g.lado)+' '.join('%x:%d'%z for z in [(e['tipo'],4),(e['pi'],8),(e['out'],1)]+[(e[q]+i*100+80,8) for q in(('eu','op') if s.host else('op','eu')) for i in range(6)]))
    def lutar(s):
        g=s.g;t0=g.f
        while 1:
            s.rd()
            if s.tipo&2 and any(s.F):break
            g.r(10)
            if g.f-t0>200:g.b('a',5,5)
            if g.f-t0>4000:raise Fim('a batalha nao comecou')
        s.dupla=bool(s.tipo&1);g.l('TIPO %x'%s.tipo);s.tent=s.cursor=0;s.vigia();s.fase='luta';uf=None;desde=g.f;meus=(s.i,s.i+2);ult=g.f;mov=None
        while 1:
            s.rd()
            if s.out:break
            k=(tuple(s.F),s.ut)
            if k!=uf:uf=k;desde=g.f
            elif g.f-desde>30000:raise Fim('parada ha 30000 quadros, funcoes %s'%[hex(x) for x in s.F])
            ac=[b for b in meus if s.F[b]==ACAO[g.nome]];go=[b for b in meus if s.F[b]==GOLPE[g.nome]]
            if ac or go:s.tent=s.cursor=0
            if ac:
                b=ac[0];g.r(4);gr=s.grupo('eu');s.geu=gr;s.gop=s.grupo('op')
                if b==s.i:
                    s.turno+=1;g.l('TURNO',s.turno,'campo',s.pi,'eu',[(m['sp'],m['hp']) for m in gr],'op',[(m['sp'],m['hp']) for m in s.gop])
                    if s.turno in(1,3,6):s.foto('turno%d'%s.turno)
                if s.CU[b]&2:g.b('up',4,8)
                if s.CU[b]&1:g.b('left',4,8)
                g.b('a',4,16);mov=None;continue
            if go:
                b=go[0]
                if mov is None:mov=s.escolhe(s.grupo('eu')[s.pi[b]])
                c=s.MC[b]
                if c!=mov:g.b('right' if (mov&1)>(c&1) else 'left' if (mov&1)<(c&1) else 'down' if mov>c else 'up',4,8)
                else:g.b('a',4,16)
                continue
            if g.f-desde>40 and g.f-ult>60 and any(f not in s.idle for f in(s.F[meus[0]],s.F[meus[1]])):
                ult=g.f;al=any(s.F[z]==ALVO[g.nome] for z in meus)
                if al:g.b('a',4,8);continue   # escolher o alvo do golpe, dito pela funcao do jogo
                vivos=[m['hp'] for m in s.grupo('eu')]
                if g.f-desde<150 and not any(vivos[k]==0 for k in(s.pi[meus[0]],s.pi[meus[1]]) if k<len(vivos)) or not any(vivos):g.b('a',4,8);continue   # alvo do golpe
                a0=list(s.pi)                                             # tela do grupo: tenta um lugar qualquer
                s.nesc=getattr(s,'nesc',0)+1;g.l('ESCOLHA',s.nesc,[hex(x) for x in s.F],s.pi)
                if s.nesc<9:s.foto('escolha')
                g.b('b',4,40);g.b('b',4,30)   # fecha um aviso ou o submenu; o cursor fica onde estava
                f0=[s.F[z] for z in meus]
                if s.tent:g.b('down',4,16)    # um lugar por tentativa: em 7 passa por todos
                s.tent+=1
                if s.nesc<9:s.foto('cursor')
                g.b('a',4,40);g.b('a',4,60)
                for _ in range(8):
                    s.rd()
                    if s.pi!=a0 or s.out or [s.F[z] for z in meus]!=f0:s.tent=0;break
                    g.r(20)
                desde=g.f;continue
            g.r(6)
        s.res=s.out
        for _ in range(12):
            s.geu=s.grupo('eu');s.gop=s.grupo('op')
            if all(0<m['sp']<440 for m in s.geu+s.gop):break
            g.r(1)
        g.l('FIM',s.out)
    def tudo(s):
        super().tudo()
        if s.erro:s.g.l('ERRO',s.erro)
def dupla(nome,j1,j2,sem):
    g3.entrar=lambda g:entrar_modo(g,'dupla');g3.Lutador3=Dupla
    r=batalha(j1,j2,nome,nada,nada,sem,120000);c=r.get('cmp')
    ok=r['erro']==[None,None] and all(r['andou']) and all(r['saiu']) and isinstance(c,tuple) and c[2] is None and all(r.get('grupos_iguais',[0]))
    tp=[next((l.split('TIPO')[1].strip() for l in open(W+'/r/%s/%s.log'%(nome,z),encoding='utf-8') if 'TIPO' in l),'?') for z in'ab']
    return '%s %s %s x %s %ds quadros %s turnos %s tipo %s estados %s res %s vivos %s grupos %s erro %s'%('OK ' if ok else 'VER',nome,j1,j2,r['s'],r['quadros'],r['turnos'],tp,str(c)[:200],r['res'],r.get('vivos'),r.get('grupos_iguais'),r['erro'])
SB1=lambda g:E[g.nome].get('sb') or u32(g.m((E[g.nome]['sbp'],4))[0])
def dump(g):
    a=SB1(g);return b''.join(g.m(*[(a+o,1024)])[0] for o in range(0,0x3800,1024))
def record(nome,j1,j2,sem):
    P=W+'/r/'+nome;a,b,x,y=par(j1,j2,P);t=time.time();R={}
    if 'conectado=1' not in x or 'conectado=1' not in y:raise RuntimeError(x+y)
    fim=[0,0]
    def go(i,g):
        fs=[];e=None
        try:
            entrar_modo(g,'record');fs.append(g.shot());g.l('sala',pos(g));R[i,'antes']=dump(g)
            tx=[int(z) for z in os.environ.get('RC','6,6,13,6').split(',')][2*i:2*i+2]
            for q in range(14):
                X,Y=pos(g)[:2]
                g.l('pos',X,Y);k='up' if Y>7 else 'left' if X>tx[0] else 'right' if X<tx[0] else 'up' if Y>tx[1] else None
                if not k:break
                g.b(k,14,20)
            fs.append(g.shot())
            for q in range(int(os.environ.get('RN','24'))):
                g.b('a',5,115)
                if q%2:fs.append(g.shot())
            R[i,'depois']=dump(g)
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
    n=max(len(R[i,'fs']) for i in(0,1));folha([p for i in(0,1) for p in R[i,'fs']+R[i,'fs'][-1:]*(n-len(R[i,'fs']))],P+'/folha.png',n)
    for k,v in R.items():
        if k[1] in('antes','depois'):open(P+'/%s-%s.sb1'%('ab'[k[0]],k[1]),'wb').write(v)
    # quantos trechos do save mudaram e sao iguais ao que o outro jogo tinha antes da mistura
    def dif(i):
        x,y,q=R[i,'antes'],R[i,'depois'],R[1-i,'antes'];n=c=0;k=0
        while k<len(x):
            if x[k]==y[k]:k+=1;continue
            e=k
            while e<len(x) and any(x[z]!=y[z] for z in range(e,min(e+8,len(x)))):e+=1
            n+=1;c+=e-k>3 and y[k:e] in q;k=e
        return n,c
    D=[dif(i) if (i,'depois') in R else (0,0) for i in(0,1)]
    ok=not R[0,'e'] and not R[1,'e'] and all(z[1]>=3 for z in D)
    return '%s %s %s x %s %ds quadros %s trechos mudados/vindos do outro %s erro %s'%('OK ' if ok else 'VER',nome,j1,j2,time.time()-t,[a.f,b.f],D,[R[0,'e'],R[1,'e']])
if __name__=='__main__':
    m=sys.argv[1];x=sys.argv[2].split(':');print(globals()[m](x[0],x[1],x[2],int(x[3]) if len(x)>3 and x[3] else 1))
