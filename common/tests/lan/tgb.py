# tgb.py NOME:J1:J2[:VEZES] : trocas nas geracoes 1 e 2 lendo a tela; confere na memoria, byte a byte, o que cada jogo recebeu do outro a cada volta a lista
import sys
from gbat import *
TC={1:0xEF,2:2}
class Trocador(Lutador):
    def entrar(s):
        g=s.g;g.r(s.atraso)
        if g.g==1:g.r(330)
        else:
            g.r(250);g.b('start',4,76);g.b('a',4,166);g.b('a',4,196);g.b('a',4,300);g.b('a',4,300)
            for i in range(6):g.b('b',4,60)
        while 1:
            s.passo()
            if s.mp==TC[g.g]:break
            if g.g==1 and s.mp not in(0,0xEF) and 'TRADE' not in s.j and not s.txt():g.b('up',5,10)
            g.b('a',5,25)
        g.r(150);s.foto('sala')
    def passo(s):
        super().passo();s.fl=1 if 'CANCEL' in s.j or 'STATS' in s.j else 0
    def linha(s,c,*r):return next((i for i in r if s.t[i][c]=='>'),None)
    def le(s):
        t=44 if s.g.g==1 else 48;m=s.g.m((s.E['pc'],1),(s.E['pm'],t*6),(s.E['ec'],1),(s.E['emn'],t*6))
        return (m[0][0],m[1][:t*m[0][0]].hex(),m[2][0],m[3][:t*min(m[2][0],6)].hex())
    def trocar(s,vezes,alvo):
        g=s.g;s.fase='troca';s.listas=[];s.nt=0;nova=True
        while 1:
            s.passo()
            if 'completed' in s.j or 'be traded' in s.j or 'will be' in s.j:nova=True
            if 'Waiting' in s.j or 'WAIT' in s.j or 'wait' in s.j:g.r(6);continue
            L=[(r,c) for r in range(18) for c in range(20) if s.t[r][c]=='>']
            cr=g.nome=='Crystal'
            if 'CANCEL' in s.j and 'TRADE' not in s.j.replace('CABLE TRADE','') and (L or cr) and 'STATS' not in s.j:
                if nova:
                    g.r(20);s.listas.append(s.le());s.foto('lista%d'%len(s.listas));nova=False;vc=0
                    if len(s.listas)>vezes:return
                if cr:   # o cursor da lista sao colchetes desenhados com sprites: conta os apertos
                    if vc<alvo:g.b('down',5,14);vc+=1;continue
                    g.b('a',5,24);continue
                r,c=L[0];q=1+alvo if g.g==1 else None
                if g.g==2:q=[i for i in range(1,8)][alvo]
                if r!=q:g.b('up' if r>q else 'down',5,10);continue
                g.b('a',5,20);continue
            if 'STATS' in s.j and 'TRADE' in s.j and 'CANCEL' not in s.j:
                if nova:g.b('b',5,20);continue   # um A a mais ao sentar abriu este menu antes de ler a lista
                if not L:g.r(4);continue
                r,c=L[-1];ct=s.t[r].find('TRADE')
                if c+1!=ct:g.b('right',5,8);continue
                g.b('a',5,20);continue
            if 'TRADE' in s.j and 'CANCEL' in s.j and L:   # confirmacao
                if 'TRADE' in s.t[L[-1][0]]:nova=True;g.b('a',5,30);continue
                g.b('up',5,8);continue
            if 'will be' in s.j or 'be traded' in s.j or 'and' in s.j:g.b('a',5,15);continue
            g.b('b',5,15) if g.g==1 or nova else g.r(6)
    def tudo(s):
        s.erro=None;s.listas=[]
        try:s.entrar();s.sentar();s.trocar(s.vezes,s.alvo)
        except Fim as e:s.erro='%s (fase %s, quadro %d)'%(e,s.fase,s.g.f);s.foto('erro')
        except Caiu as e:s.erro='%s (fase %s)'%(e,s.fase)
        except Exception:
            import traceback;s.erro='SCRIPT '+traceback.format_exc()
def troca(j1,j2,nome,vezes=2):
    P=W+'/r/'+nome;a,b,x,y=par(j1,j2,P);t=time.time()
    if 'conectado=1' not in x or 'conectado=1' not in y:raise RuntimeError(x+y)
    L=[Trocador(a,nada,1,60000),Trocador(b,nada,1001,60000)];fim=[0,0]
    for i,l in enumerate(L):l.vezes=vezes;l.alvo=i;l.lado_e=i==0
    def go(i):
        L[i].tudo();fim[i]=1
        try:
            while not all(fim):L[i].g.r(20)
        except Caiu:pass
    T=[threading.Thread(target=go,args=(i,)) for i in(0,1)]
    for z in T:z.start()
    for z in T:z.join()
    A,B=L[0].listas,L[1].listas;n=min(len(A),len(B))
    ig=[(A[i][0],A[i][1])==(B[i][2],B[i][3]) and (B[i][0],B[i][1])==(A[i][2],A[i][3]) for i in range(n)]
    mud=[A[i][1]!=A[i+1][1] and B[i][1]!=B[i+1][1] for i in range(n-1)]
    for l in L:l.g.fim()
    try:global ULT;tt=44 if a.g==1 else 48;ULT=[bytes.fromhex(z[-1][1])[tt*(z[-1][0]-1)] for z in(A,B)]
    except Exception:ULT=None
    fs=[];m=max(len(l.fotos) for l in L)
    for l in L:fs+=[p for _,p in l.fotos]+[l.fotos[-1][1]]*(m-len(l.fotos)) if l.fotos else []
    folha(fs,P+'/folha.png',m)
    ok=n==vezes+1 and all(ig) and all(mud) and not any(l.erro for l in L)
    e=[open(P+'/%s.err'%z,encoding='utf-8',errors='replace').read().strip().splitlines()[-1:] for z in'ab']
    open(P+'/ult.txt','w').write(str(ULT))
    return '%s %s %s x %s %ds quadros %s listas iguais %s trocou %s erros %s | %s'%('OK ' if ok else 'VER',nome,j1,j2,time.time()-t,[a.f,b.f],ig,mud,[l.erro and ascii(l.erro)[-300:] for l in L],[ascii(z)[7:80] for z in e])
if __name__=='__main__':
    x=sys.argv[1].split(':');print(troca(x[1],x[2],x[0],int(x[3]) if len(x)>3 else 2))
