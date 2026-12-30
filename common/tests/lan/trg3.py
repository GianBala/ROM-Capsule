# trg3.py NOME:J1:J2[:evo][:VEZES] : troca da geracao 3 lendo o mapa e o menu de troca na memoria (nada depende do horario dos botoes, para valer tambem com a rede caindo);
# com evo, troca um Kadabra por um Haunter e confere que evoluem; VEZES trocas seguidas no mesmo lugar do grupo
import sys
from g3 import *
import g3
FR=('FireRed','LeafGreen');RSX=('Ruby','Sapphire')
# gMain, ponteiro do menu de troca, e nele: cursor (o tamanho dos dois grupos vem a seguir) e etapa; CB2 e a funcao de quadro da tela do menu
MENU=dict(Ruby=(0x03001770,0x03004824,0x41,0x7B),Sapphire=(0x03001770,0x03004824,0x41,0x7B),Emerald=(0x030022C0,0x0203229C,0x35,0x6F),FireRed=(0x030030F0,0x02031DA8,0x35,0x6F),LeafGreen=(0x030030F0,0x02031DA8,0x35,0x6F))
CB2=dict(Ruby=0x08048AD5,Sapphire=0x08048AD5,Emerald=0x0807825D,FireRed=0x0804D639,LeafGreen=0x0804D639)
def muda(g,pos,esp):
    e=E[g.nome]['eu']+100*pos;b=bytearray(g.m((e,100))[0]);pid,ot=u32(b),u32(b,4);r=bytearray(b[32:80])
    for q in range(0,48,4):r[q:q+4]=(u32(r,q)^pid^ot).to_bytes(4,'little')
    gg=ORD[pid%24].index('G')*12;r[gg:gg+4]=esp.to_bytes(2,'little')+b'\0\0';ck=sum(u16(r,i) for i in range(0,48,2))&0xFFFF
    for q in range(0,48,4):r[q:q+4]=(u32(r,q)^pid^ot).to_bytes(4,'little')
    for i,x in enumerate(ck.to_bytes(2,'little')):g.cmd('w %x %x'%(e+28+i,x))
    for i,x in enumerate(r):g.cmd('w %x %x'%(e+32+i,x))
def grupo(g):
    b=g.m((E[g.nome]['eu'],600))[0];return [(u32(b,i*100),mon(b[i*100:i*100+100])['sp']) for i in range(6) if u32(b,i*100)]
class Trocador3:
    def __init__(s,g,lider,evo,vezes):s.g=g;s.lider=lider;s.evo=evo;s.vezes=vezes;s.alvo=5 if lider else 1;s.fase='ini';s.fs=[];s.gr=[];s.erro=None;s.ult=None
    def lim(s,t0,n,q):
        if s.g.f-t0>n:raise Fim(q)
        if not s.g.con:raise Fim('conexao caiu')
    def foto(s):s.fs.append(s.g.shot())
    def entrar(s):
        g=s.g;g.r(250);g.b('start',4,76);g.b('a',4,266);g.b('a',4,196);g.b('a',4,196)
        for i in range(4):g.b('b',4,60)
        if s.evo:muda(g,s.alvo,64 if s.lider else 93)
        if g.nome in FR:
            for k in('right',)*4+('up',):g.b(k,16,20)
        p0=pos(g)[2:];t0=g.f
        while pos(g)[2:]==p0:g.b('a',5,75);s.lim(t0,20000,'nao entrou na sala')
        g.r(300);s.foto()
    def sentar(s):
        g=s.g;c=3 if s.lider else 8;t0=g.f
        for alvo in((pos(g)[0],7),(c,7),(c,5),(4 if s.lider else 7,5)):
            while 1:
                x,y=pos(g)[:2];tx,ty=alvo
                if (x,y)==alvo:break
                g.b('left' if x>tx else 'right' if x<tx else 'up' if y>ty else 'down',8,20);s.lim(t0,5000,'nao chegou ao lugar (%d,%d)'%(x,y))
        g.r(40);sala=s.tela()
        while s.menu() is None:g.b('a' if s.tela()==sala else '',5,45);s.lim(t0,12000,'o menu de troca nao abriu')
    def tela(s):return u32(s.g.m((MENU[s.g.nome][0]+4,4))[0])
    def menu(s):   # (cursor, etapa), ou None fora do menu de troca
        g=s.g;_,pt,c,et=MENU[g.nome];p=u32(g.m((pt,4))[0])
        if s.tela()!=CB2[g.nome] or not 0x02000000<=p<0x0203FF00:return None
        q=g.m((p,0x90))[0]
        z=(q[c],q[et])
        if z!=s.ult:g.l('cursor %d etapa %d'%z);s.ult=z;s.t=g.f
        return z
    def trocar(s):
        g=s.g;antes=grupo(g);t0=g.f;fora=0;viu=False
        while 1:
            s.lim(t0,25000,'a troca nao terminou, etapa %s'%(s.ult,));m=s.menu()
            if m is None:
                if not fora:fora=g.f;g.l('fora do menu');s.ult=None
                g.r(30)
                if g.f-fora>600 and (g.f-fora)//30%4==0:g.b('b',4,20)   # so fecha avisos: a cena da troca anda sozinha
                continue
            if fora:fora=0;g.l('de volta ao menu')
            if grupo(g)!=antes:g.r(90);s.foto();return
            c,e=m
            if e==0:
                if c!=s.alvo:
                    if c>=6:k='left'
                    elif c%2!=s.alvo%2:k='right' if s.alvo%2 else 'left'
                    else:k='down' if c<s.alvo else 'up'
                    g.b(k,4,14)
                else:g.b('a',4,30)
            elif e==1:g.b('down',4,10);g.b('a',4,40)
            elif e==3:s.foto() if not viu else None;viu=True;g.b('a',4,40)
            elif e==4:g.b('b',4,40)
            elif g.f-s.t>600:g.b('a',4,40)   # aviso que pede um botao
            else:g.r(10)
    def tudo(s):
        try:
            s.fase='entrada';s.entrar();s.fase='sala';s.sentar();s.gr.append(grupo(s.g))
            for i in range(s.vezes):s.fase='troca %d'%(i+1);s.trocar();s.gr.append(grupo(s.g));s.g.l('GRUPO',s.gr[-1])
            s.foto()
        except Fim as e:s.erro='%s (fase %s, quadro %d)'%(e,s.fase,s.g.f);s.foto()
        except Caiu as e:s.erro='%s (fase %s)'%(e,s.fase)
        except Exception:
            import traceback;s.erro='SCRIPT '+traceback.format_exc()
def troca3(n,j1,j2,evo,vezes=1):
    P=W+'/r/'+n;a,b,x,y=par(j1,j2,P);T0=time.time();fim=[0,0];con=[0,0]
    if 'conectado=1' not in x or 'conectado=1' not in y:raise RuntimeError(x+y)
    L=[Trocador3(a,True,evo,vezes),Trocador3(b,False,evo,vezes)]
    def go(i):
        L[i].tudo();con[i]=L[i].g.con;fim[i]=1
        try:
            while not all(fim):L[i].g.r(20)
        except Caiu:pass
        L[i].g.fim()   # cada um fecha o seu: quem ficasse aberto e parado seguraria o outro
    T=[threading.Thread(target=go,args=(i,)) for i in(0,1)]
    for z in T:z.start()
    for z in T:z.join()
    if all(l.fs for l in L):
        m=max(len(l.fs) for l in L);folha([p for l in L for p in l.fs+l.fs[-1:]*(m-len(l.fs))],P+'/folha.png',m)
    ok=not any(l.erro for l in L);v=[]
    try:
        for i in range(vezes):
            (A0,A1),(B0,B1)=[l.gr[i:i+2] for l in L];v.append((A1[5],B1[1]))
            ok=ok and A1[5][0]==B0[1][0] and B1[1][0]==A0[5][0] and A1[:5]==A0[:5] and B1[:1]+B1[2:]==B0[:1]+B0[2:]
            if i==0 and evo:ok=ok and (A1[5][1],B1[1][1])==(94,65)
    except Exception as z:v=repr(z);ok=0
    return '%s %s %s x %s%s %ds quadros %s recebidos (PID, especie) %s con %s erro %s'%('OK ' if ok else 'VER',n,j1,j2,' evolucao' if evo else '',time.time()-T0,[a.f,b.f],v,con,[l.erro for l in L])
if __name__=='__main__':
    x=sys.argv[1].split(':');z=x[3:];print(troca3(x[0],x[1],x[2],'evo' in z,next((int(q) for q in z if q.isdigit()),1)))
