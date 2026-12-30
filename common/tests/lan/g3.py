# jogador automatico da geracao 3
import random,json,sys
from cabo import *
RS=dict(tipo=0x020239F8,bm=0x02024A80,cur=0x02024E60,mcur=0x02024E64,cf=0x03004330,pi=0x02024A6A,out=0x02024D26,eu=0x03004360,op=0x030045C0,sb=0x02025734)
FL=dict(tipo=0x02022B4C,bm=0x02023BE4,cur=0x02023FF8,mcur=0x02023FFC,cf=0x03004FE0,pi=0x02023BCE,out=0x02023E8A,eu=0x02024284,op=0x0202402C,sbp=0x03005008)
EM=dict(tipo=0x02022FEC,bm=0x02024084,cur=0x020244AC,mcur=0x020244B0,cf=0x03005D60,pi=0x0202406E,out=0x0202433A,eu=0x020244EC,op=0x02024744,sbp=0x03005D8C)
E=dict(Ruby=RS,Sapphire=RS,Emerald=EM,FireRed=FL,LeafGreen=FL)
u16=lambda b,i=0:b[i]|b[i+1]<<8
u32=lambda b,i=0:int.from_bytes(b[i:i+4],'little')
FORTE=True
class Fim(Exception):pass
def pos(g):
    e=E[g.nome];a=e.get('sb') or u32(g.m((e['sbp'],4))[0])
    if not 0x02000000<=a<0x0203FF00:return -1,-1,0,0
    b=g.m((a,6))[0];return u16(b),u16(b,2),b[4],b[5]
def entrar(g):
    n=g.nome;g.r(250);g.b('start',4,76);g.b('a',4,266);g.b('a',4,196);g.b('a',4,196)
    for i in range(6):g.b('b',4,100)
    if n in('Ruby','Sapphire'):
        for k in('down','left','left','left','up'):g.b(k,16,20)
        g.b('a',5,150);g.b('a',5,150)
    else:
        if n!='Emerald':
            for k in('right',)*4+('up',):g.b(k,16,20)
        g.b('a',5,190);g.b('a',5,190);g.b('down',5,20)
    p0=pos(g)[2:];g.mapa0=p0
    while pos(g)[2:]==p0:
        g.b('a',5,95)
        if g.f>15000 or not g.con:raise Fim('nao entrou na sala')
    g.r(300)
def sentar(g,host):
    tx=3 if host else 10;t0=g.f
    while 1:
        x,y=pos(g)[:2]
        if (x,y)==(tx,5):break
        g.b('up' if y>5 else 'left' if x>tx else 'right',12,20)
        if g.f-t0>4000:raise Fim('nao chegou ao lugar (%d,%d)'%(x,y))
CENAS=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../../docs/analise-referencias-2026-10-18/cenas');sys.path.insert(0,CENAS)
from party3 import ORD,texto
for n,v in(('Ruby',0x020238CC),('Sapphire',0x020238CC),('Emerald',0x02022E2C),('FireRed',0x0202298C),('LeafGreen',0x0202298C)):E[n]=dict(E[n],txt=v)
ACAO=dict(Ruby=0x802c099,Sapphire=0x802c099,Emerald=0x8057589,FireRed=0x802e439,LeafGreen=0x802e439)
GOLPE=dict(Ruby=0x802c68d,Sapphire=0x802c68d,Emerald=0x8057bfd,FireRed=0x802ea11,LeafGreen=0x802ea11)
_T={}
def tab(n):
    if n not in _T:
        d=open(rom(n),'rb').read();i=d.find(bytes([0,40,0,100,35,0,0,0]));_T[n]=[None]+[d[i+12*k:i+12*k+12] for k in range(354)]
    return _T[n]
def mon(b):
    pid,ot=u32(b),u32(b,4);r=bytearray(b[32:80])
    for q in range(0,48,4):r[q:q+4]=(u32(r,q)^pid^ot).to_bytes(4,'little')
    o=ORD[pid%24];a=o.index('A')*12;gg=o.index('G')*12
    return dict(sp=u16(r,gg),mv=[u16(r,a+2*i) for i in range(4)],pp=list(r[a+8:a+12]),st=u32(b,80),hp=u16(b,86),mx=u16(b,88))
class Lutador3:
    def __init__(s,g,plano,semente,lim,host):
        s.g=g;s.E=E[g.nome];s.plano=plano;s.rng=random.Random(semente);s.lim=lim;s.i=0 if host else 1;s.host=host;s.turno=0;s.fotos=[];s.res=None;s.ordem=list(range(6));s.fase='ini';s.funcs={}
        s.andou=s.saiu=False;s.geu=s.gop=None;s.lado_e=host
    def foto(s,n):s.fotos.append((n,s.g.shot('%s-%02d-%s'%(s.g.lado,len(s.fotos),n))))
    def grupo(s,q):
        b=s.g.m((s.E[q],600))[0];return [mon(b[i*100:i*100+100]) for i in range(6) if u32(b,i*100)]
    def rd(s):
        g=s.g;e=s.E
        if g.f>s.lim:raise Fim('limite de quadros')
        if not g.con:raise Fim('conexao caiu')
        t,c,cu,mc,pi,o,tx=g.m((e['tipo'],4),(e['cf'],8),(e['cur'],4),(e['mcur'],4),(e['pi'],4),(e['out'],1),(e['txt'],96))
        s.tipo=u32(t);s.f=u32(c,4*s.i);s.cu=cu[s.i];s.mc=mc[s.i];s.pi=[u16(pi),u16(pi,2)];s.out=o[0]
        x=texto(tx)
        if x!=getattr(s,'ut',None):s.ut=x;g.l('TXT',x)
    def vigia(s):
        e=s.E;s.g.cmd('W %s/%s.vig '%(s.g.pasta,s.g.lado)+' '.join('%x:%d'%z for z in [(e['tipo'],4),(e['pi'],4),(e['out'],1)]+[(e[q]+i*100+80,8) for q in(('eu','op') if s.host else('op','eu')) for i in range(6)]))
    def escolhe(s,m):
        tg=tab(s.g.nome);op=[i for i in range(4) if m['mv'][i] and m['pp'][i]]
        if not op:return 0
        LENTOS=(155,80,151,75,145,39,26)   # golpes de dois turnos: deixados para os cenarios de golpes variados
        if FORTE:return s.rng.choices(op,[.01 if tg[m['mv'][i]][0] in LENTOS else .2+(tg[m['mv'][i]][1]/40)**3 for i in op])[0]
        return s.rng.choices(op,[1+tg[m['mv'][i]][1]*(tg[m['mv'][i]][3] or 100)//2500*2 if tg[m['mv'][i]][1]>1 else 3 for i in op])[0]
    def lutar(s):
        g=s.g;t0=g.f
        while 1:
            s.rd()
            if s.tipo&2 and s.f:break
            g.r(10)
            if g.f-t0>200:g.b('a',5,5)
            if g.f-t0>4000:raise Fim('a batalha nao comecou')
        s.vigia();s.fase='luta';alvo=None;par=0;uf=None;desde=g.f;mov=None
        while 1:
            s.rd()
            if s.out:break
            if (s.f,s.ut)!=uf:uf=(s.f,s.ut);desde=g.f
            elif g.f-desde>9000:raise Fim('parada ha 9000 quadros, funcao %x'%s.f)
            if s.f not in s.funcs:s.funcs[s.f]=g.f;g.l('FUNC %x'%s.f)
            if s.f==ACAO[g.nome]:
                g.r(4);gr=s.grupo('eu');s.geu=gr;s.gop=s.grupo('op');eu=s.pi[s.i];s.turno+=1
                a=s.plano(s) or ('g',s.escolhe(gr[eu]));g.l('TURNO',s.turno,a,'campo',s.pi,'eu',[(m['sp'],m['hp'],m['st']) for m in gr],'op',[(m['sp'],m['hp'],m['st']) for m in s.gop])
                if s.turno in(1,4,10):s.foto('turno%d'%s.turno)
                want={'g':0,'t':2,'f':3}[a[0]]
                for _ in range(8):
                    s.rd()
                    if s.f!=ACAO[g.nome] or s.cu==want:break
                    g.b('right' if (want&1)>(s.cu&1) else 'left' if (want&1)<(s.cu&1) else 'down' if want>s.cu else 'up',4,8)
                g.b('a',4,16)
                if a[0]=='g':mov=a[1]
                elif a[0]=='t':g.r(100);s.pega(a[1])
                else:
                    g.r(20);s.foto('fuga')
                    for _ in range(20):
                        s.rd()
                        if s.out:break
                        g.b('a',4,40)
                continue
            if s.f==GOLPE[g.nome]:
                if mov is None:mov=s.escolhe(s.grupo('eu')[s.pi[s.i]])
                if s.mc!=mov:g.b('right' if (mov&1)>(s.mc&1) else 'left' if (mov&1)<(s.mc&1) else 'down' if mov>s.mc else 'up',4,8)
                else:g.b('a',4,16)
                continue
            gr=None
            if g.f-desde>150:
                gr=s.grupo('eu');hp={m['sp']:m['hp'] for m in gr}   # por especie: com o menu do grupo aberto a memoria fica na ordem da tela
                if gr and s.geu and hp.get(s.geu[s.pi[s.i]]['sp'])==0 and any(hp.values()) and s.f not in s.base():
                    s.foto('escolha') if not par else None;par=1;s.pega(None);continue
            g.r(6)
        s.res=s.out
        for _ in range(12):   # um quadro pode cortar o jogo no meio de decifrar um Pokemon: le de novo ate as especies serem validas
            s.geu=s.grupo('eu');s.gop=s.grupo('op')
            if all(0<m['sp']<440 for m in s.geu+s.gop):break
            g.r(1)
        g.l('FIM',s.out)
    def base(s):return s.idle
    def pega(s,alvo):
        # tela do grupo: o Pokemon em campo e o primeiro da lista; a ordem muda a cada troca
        g=s.g;gr=s.grupo('eu');sp=[m['sp'] for m in s.geu];hp={m['sp']:m['hp'] for m in gr};at=s.pi[s.i]
        v=[i for i,z in enumerate(sp) if hp.get(z) and i!=at]
        if not v:g.b('b',4,60);return
        if alvo not in v:alvo=s.rng.choice(v)
        k=s.ordem.index(alvo);t=[m['sp'] for m in gr]
        if t!=sp and t[0]==sp[at]:k=t.index(sp[alvo])   # a memoria esta na ordem da tela
        a0=at;g.l('ESCOLHE',alvo,'posicao',k,s.ordem,t)
        for _ in range(k):g.b('down',4,14)
        g.b('a',4,40);s.foto('grupo') if len(s.fotos)<14 else None;g.b('a',4,60)
        for _ in range(150):
            s.rd()
            if s.pi[s.i]!=a0:
                n=s.pi[s.i];q=s.ordem.index(n);s.ordem[0],s.ordem[q]=s.ordem[q],s.ordem[0];g.l('ENTROU',n,s.ordem);return
            if s.out:return
            g.r(20)
            if s.f==ACAO[g.nome]:return
        g.l('troca nao aconteceu');s.foto('trocafalhou')
        for _ in range(4):g.b('b',4,40)
        g.b('up',4,14)
    def voltar(s):
        g=s.g;s.fase='volta';t0=g.f;p=None
        for _ in range(3):g.r(60)
        s.foto('fim')
        while 1:
            if not g.con:raise Fim('conexao caiu')
            x=pos(g)
            if p and x[2:]==p[2:] and x[:2]!=p[:2]:break
            p=x;g.b('down',14,20);g.b('b',4,20)
            if g.f-t0>5000:raise Fim('nao andou na sala')
        s.andou=True;s.foto('andou')
        while g.f-t0<12000:
            x=pos(g)
            if x[2:]==g.mapa0:break
            tx=6 if s.host else 7
            if x[0]!=tx and x[1]<8:g.b('left' if x[0]>tx else 'right',12,20)
            else:g.b('down',12,20);g.b('a',4,20)
        s.saiu=pos(g)[2:]==g.mapa0;g.r(250);s.foto('saiu')
    def tudo(s):
        s.erro=None
        try:entrar(s.g);s.foto('sala');s.fase='sala';sentar(s.g,s.host);s.lutar();s.voltar()
        except Fim as e:s.erro='%s (fase %s, quadro %d)'%(e,s.fase,s.g.f);s.foto('erro')
        except Caiu as e:s.erro='%s (fase %s)'%(e,s.fase)
        except Exception:
            import traceback;s.erro='SCRIPT '+traceback.format_exc()
for n,v in(('Ruby',0x802c015),('Sapphire',0x802c015),('Emerald',0x8057505),('FireRed',0x802e3b5),('LeafGreen',0x802e3b5)):pass
Lutador3.idle=(0,0x802c015,0x8057505,0x802e3b5)
def seq(p):
    L=[l.split() for l in open(p)];o=[];ant=None;last=None;dur=0
    for i,l in enumerate(L):
        f=int(l[0]);n=int(L[i+1][0])-f if i+1<len(L) else 99
        k=(l[2],)+tuple((lambda b:(u16(b,6),u32(b) if u16(b,6) else 0))(bytes.fromhex(x)) for x in l[4:])
        if l[3]!='00':continue
        if k!=ant:ant=k;dur=0;f0=f
        dur+=n
        if dur>=10 and k!=last:last=k;o.append((f0,k))
    return o
def corta(q):
    return q[next((i for i,k in enumerate(q) if all(x[0] for x in k[1:])),0):]
def compara(P):
    # duas sequencias: Pokemon em campo e vida/estado dos 12. A tela do grupo reordena o grupo por instantes so no lado que a abre: um estado que so permuta o anterior nao conta
    def so(q,f):
        o=[]
        for k in q:
            v=f(k)
            if o and (v==o[-1] or isinstance(v,tuple) and all(sorted(v[z:z+6])==sorted(o[-1][z:z+6]) for z in(0,6))):continue
            o.append(v)
        return o
    A,B=[corta([k for _,k in seq(P+'/%s.vig'%l)]) for l in'ab']
    for f in(lambda k:k[0],lambda k:k[1:]):
        a,b=so(A,f),so(B,f);n=min(len(a),len(b));d=next((i for i in range(n) if a[i]!=b[i]),None)
        if d is not None or abs(len(a)-len(b))>1:return len(a),len(b),d if d is not None else n,(a[max(0,(d or n)-1):(d or n)+2],b[max(0,(d or n)-1):(d or n)+2])
    return len(a),len(b),None,None
def nada(l):return None
def batalha(j1,j2,nome,pa=nada,pb=nada,sem=1,lim=200000):
    P=W+'/r/'+nome;a,b,x,y=par(j1,j2,P);t=time.time()
    if 'conectado=1' not in x or 'conectado=1' not in y:raise RuntimeError(x+y)
    L=[Lutador3(a,pa,sem,lim,True),Lutador3(b,pb,sem+1000,lim,False)];fim=[0,0]
    if j1 in('Ruby','Sapphire') and j2 not in('Ruby','Sapphire') or j1 in('FireRed','LeafGreen') and j2=='Emerald':L[0].i,L[1].i=1,0   # nesse par o mestre da luta e o outro jogo
    def go(i):
        L[i].tudo();fim[i]=1
        try:
            while not all(fim):L[i].g.r(20)
        except Caiu:pass
    T=[threading.Thread(target=go,args=(i,)) for i in(0,1)]
    for z in T:z.start()
    for z in T:z.join()
    r=dict(par=j1+' x '+j2,nome=nome,s=round(time.time()-t),quadros=[a.f,b.f],turnos=[l.turno for l in L],res=[l.res for l in L],erro=[l.erro for l in L],andou=[l.andou for l in L],saiu=[l.saiu for l in L],con=[a.con,b.con])
    for l in L:l.g.fim()
    r['link']=[open(P+'/%s.err'%z,encoding='utf-8',errors='replace').read().strip().splitlines()[-1:] for z in'ab']
    try:r['cmp']=compara(P)
    except Exception as e:r['cmp']=repr(e)
    if L[0].res is not None and L[1].res is not None:
        q=lambda g:[(m['sp'],m['hp'],m['st'] if m['hp'] else 0) for m in g];G=[q(L[0].geu),q(L[0].gop),q(L[1].gop),q(L[1].geu)];r['grupos_iguais']=[G[0]==G[2],G[1]==G[3]];r['vivos']=[sum(m[1]>0 for m in G[0]),sum(m[1]>0 for m in G[3])];r['grupos']=G
    fs=[];n=max(len(l.fotos) for l in L)
    for l in L:fs+=[p for _,p in l.fotos]+[l.fotos[-1][1]]*(n-len(l.fotos))
    folha(fs,P+'/folha.png',n);json.dump(r,open(P+'/res.json','w'),default=str,indent=1);return r
