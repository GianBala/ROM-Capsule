# jogador automatico das geracoes 1 e 2: do atendente a batalha inteira, e a volta a sala
import random,json,sys,re
from gb import *
R1=dict(em=0xCFE5,bm=0xD014,flag=0xD057,link=0xD12B,res=0xCF0B,pc=0xD163,pm=0xD16B,ec=0xD89C,emn=0xD8A4,mapa=0xD35E,y=0xD361,x=0xD362,me=0xCCDC)
E={'Red':R1,'Blue':R1,'Yellow':{k:v-1 if v>=0xCF00 else v for k,v in R1.items()}}
E['Crystal']=dict(em=0xD206,bm=0xC62C,flag=0xD22D,link=0xC2DC,res=0xD0EE,pc=0xDCD7,pm=0xDCDF,ec=0xD280,emn=0xD288,mapa=0xDCB6,y=0xDCB7,x=0xDCB8,me=0xC6E3)
E['Gold']=E['Silver']=dict(em=0xD0EF,bm=0xCB0C,flag=0xD116,link=0xC2DC,res=0xCFE9,pc=0xDA22,pm=0xDA2A,ec=0xDD55,emn=0xDD5D,mapa=0xDA01,y=0xDA02,x=0xDA03,me=0xCBC1)
SALA={1:0xF0,2:3}
TG={}
def golpes(j):
    if j not in TG:
        d=open(rom(j),'rb').read();g=ger(j);k=bytes([1,0,40,0,255,35]);n=6 if g==1 else 7;i=d.find(k);TG[j]=[None]+[d[i+n*m:i+n*m+n] for m in range(165 if g==1 else 251)]
    return TG[j]
ATR=7
class Fim(Exception):pass
class Lutador:
    def __init__(s,g,plano,semente,lim=90000):
        s.g=g;s.E=E[g.nome];s.plano=plano;s.rng=random.Random(semente);s.lim=lim;s.turno=0;s.ev=[];s.fase='ini';s.ult='';s.fotos=[];s.res=None;s.par_fim=lambda:True;s.trava=0;s.atraso=0 if g.lado=='a' else ATR
    def foto(s,n):s.fotos.append((n,s.g.shot('%s-%02d-%s'%(s.g.lado,len(s.fotos),n))))
    def rd(s):
        e=s.E;z=33 if s.g.g==1 else 32
        fl,mp,yy,xx,em,bm=s.g.m((e['flag'],1),(e['mapa'],1),(e['y'],1),(e['x'],1),(e['em'],z),(e['bm'],z));s.fl=fl[0];s.mp=mp[0];s.y=yy[0];s.x=xx[0]
        def mon(b):return dict(sp=b[0],hp=b[1]<<8|b[2],st=b[4],mv=b[8:12],pp=[p&63 for p in b[25:29]]) if s.g.g==1 else dict(sp=b[0],hp=b[16]<<8|b[17],st=b[14],mv=b[2:6],pp=[p&63 for p in b[8:12]])
        s.me=mon(bm);s.op=mon(em)
    def grupo(s,quem):
        g1=s.g.g==1;t=44 if g1 else 48;n=s.g.m((s.E['pc' if quem=='eu' else 'ec'],1),(s.E['pm' if quem=='eu' else 'emn'],t*6));o=[]
        for i in range(min(n[0][0],6)):
            b=n[1][i*t:i*t+t];o.append((b[0],b[1]<<8|b[2],b[4]) if g1 else (b[0],b[34]<<8|b[35],b[32]))
        return o
    def vigia(s):
        e=s.E;s.g.cmd('W %s/%s.vig '%(s.g.pasta,s.g.lado)+' '.join('%x:%d'%(a,n) for a,n in((e['flag'],1),(e['bm'],33),(e['em'],33),(e['me'],2),(e['res'],1),(e['link'],1))))
    def passo(s):
        g=s.g
        if g.f>s.lim:raise Fim('limite de quadros')
        if not g.con:raise Fim('conexao caiu')
        s.t=tela(g);s.j=' '.join(s.t);s.rd();m=mostra(s.t)
        if m!=s.ult:
            g.l('fase',s.fase,'mapa %02X (%d,%d) flag %d eu %02X/%d op %02X/%d\n%s'%(s.mp,s.x,s.y,s.fl,s.me['sp'],s.me['hp'],s.op['sp'],s.op['hp'],m));s.ult=m;s.trava=g.f
        elif g.f-s.trava>9000:raise Fim('tela parada ha 9000 quadros')
    def cur(s,a=0,b=18):
        for r in range(a,b):
            c=s.t[r].find('>')
            if c>=0:return r,c
    # ---- caminho ate a sala
    def entrar(s):
        g=s.g
        g.r(s.atraso)
        if g.g==1:g.r(330)
        else:
            g.r(250);g.b('start',4,76);g.b('a',4,166);g.b('a',4,196);g.b('a',4,300);g.b('a',4,300)
            for i in range(6):g.b('b',4,60)
            for k in('down','right','right','right','right','up'):g.b(k,16,20)
        s.vigia()
        while 1:
            s.passo()
            if s.mp==SALA[g.g]:break
            if g.g==1 and s.mp not in(0,0xF0) and 'COLOSSEUM' not in s.j and not s.txt():g.b('up',5,10)
            if 'COLOSSEUM' in s.j and '>TRADE' in s.j:g.b('down',5,15);continue
            if g.g==1 and any(re.search(r'\|_(W|Wh.*|Where.*|OK.*|Please wait.*|Please w.*) *_\|',l) for l in mostra(s.t).split('\n')) and '>COLOSSEUM' not in s.j:g.r(4);continue
            g.b('a',5,25)
        g.r(150);s.foto('sala')
    def txt(s):return any('__' in l and ' ' in l for l in s.t[12:]) and any(c.isalpha() for c in ''.join(s.t[12:]).replace('_',''))
    def sentar(s):
        g=s.g;s.fase='sala'
        if g.g==1:
            while 1:
                s.passo()
                if s.fl:return
                g.b('right' if s.x<5 else 'left',4,8);g.b('a',5,25)
        tx=3 if s.lado_e else 6;parado=0
        while 1:
            s.passo()
            if s.fl:return
            if s.y>5:k='up'
            elif s.x!=tx:k='left' if s.x>tx else 'right'
            elif s.y>4:
                k='up';parado+=1   # quem senta onde depende do papel no cabo: se o banco esta ocupado, vai para o outro
                if parado>4:parado=0;tx=9-tx;s.lado_e=not s.lado_e;g.l('troca de banco',tx);continue
            else:
                g.b('right' if s.lado_e else 'left',4,8);g.b('a',5,25);continue
            g.b(k,8,20)
    # ---- luta
    def menu(s,alvo):
        for r in range(12,18):
            c=s.t[r].find('FIGHT')
            if c>=0:break
        k=s.cur(12)
        if not k:s.g.r(4);return False
        px=0 if k[1]<c+3 else 1;py=0 if k[0]==r else 1
        if px!=alvo[0]:s.g.b('right' if alvo[0] else 'left',5,8);return False
        if py!=alvo[1]:s.g.b('down' if alvo[1] else 'up',5,8);return False
        s.g.b('a',5,10);return True
    def escolhe(s):
        tg=golpes(s.g.nome);op=[i for i in range(4) if s.me['mv'][i] and s.me['pp'][i]]
        if not op:return 0
        w=[]
        for i in op:
            z=tg[s.me['mv'][i]];w.append(1+z[2]*z[4]//2550*3 if z[2]>1 else 4)
        return s.rng.choices(op,w)[0]
    def lutar(s):
        g=s.g;s.fase='luta';acao=None;troca=None;s.foto('inicio');tent=0
        while 1:
            s.passo()
            if not s.fl:break
            if s.me['sp'] and s.op['sp']:ge,go_=s.grupo('eu'),s.grupo('op');s.geu,s.gop=s.junta(ge,s.me,s.E['bm']),s.junta(go_,s.op,s.E['em'])
            if 'Waiting' in s.j:
                g.r(6);continue
            menuv='FIGHT' in s.j and s.cur(12) and 'TYPE/' not in s.j
            if menuv:
                if acao is None:
                    s.turno+=1;acao=s.plano(s) or ('g',s.escolhe());g.l('TURNO',s.turno,'acao',acao,'eu',s.me,'op',s.op)
                    if s.turno in(1,4,12):s.foto('turno%d'%s.turno)
                if s.menu({'g':(0,0),'t':(1,0),'f':(1,1)}[acao[0]]):
                    if acao[0]=='t':troca=acao[1]
                    if acao[0]=='f':s.foto('fuga')
                    if acao[0]!='g':acao=None;g.r(20)
                continue
            if 'TYPE/' in s.j:
                k=s.cur(12)
                if not k:g.r(4);continue
                i=k[0]-13;alvo=acao[1] if acao and acao[0]=='g' else s.escolhe()
                if s.me['pp'][alvo]==0 or not s.me['mv'][alvo]:alvo=s.escolhe()
                if i!=alvo:g.b('down' if i<alvo else 'up',5,8);continue
                g.b('a',5,14);acao=None;continue
            sub=[l for l in s.t if '>SWITCH' in l or '>SEND' in l]
            if sub:g.b('a',5,20);troca=None;continue
            if ('SWITCH' in s.j and 'STATS' in s.j):g.b('up',5,10);continue
            if '>YES' in s.j:g.b('b',5,20);continue
            pg=s.g.g==1 and 'Bring out' in s.j or s.g.g==2 and ('Which' in s.j or 'Choose a' in s.j)
            if pg:
                gr=s.grupo('eu');vivos=[i for i,m in enumerate(gr) if m[1]>0 and i!=s.campo()]
                if not vivos:g.b('b',5,20);continue
                if troca is None or troca not in vivos:troca=s.rng.choice(vivos)
                k=[r for r in range(12) if s.t[r][0]=='>']
                if not k:g.r(4);continue
                i=k[0]//2;tent+=1
                if tent==1:s.foto('escolha')
                if i!=troca:g.b('down' if i<troca else 'up',5,8);continue
                g.l('ESCOLHE',troca,gr);g.b('a',5,25);continue
            g.b('b',5,9)
        g.l('FIM da luta');s.res=g.m((s.E['res'],1))[0][0]
    def junta(s,gr,m,ad):
        # a geracao 1 so devolve a vida do Pokemon em campo ao grupo quando ele sai: usa a de campo; estado de desmaiado nao conta
        if s.g.g==1:
            i=s.g.m((ad+3,1))[0][0]
            if i<len(gr) and gr[i][0]==m['sp']:gr[i]=(m['sp'],m['hp'],m['st'])
        else:
            # a geracao 2 tambem adia a copia da vida do Pokemon em campo para o grupo do adversario
            i=[k for k,x in enumerate(gr) if x[0]==m['sp']]
            if len(i)==1:gr[i[0]]=(m['sp'],m['hp'],m['st'])
        return [(a,b,c if b else 0) for a,b,c in gr]
    def campo(s):
        gr=s.grupo('eu')
        if s.g.g==1:return s.g.m((s.E['bm']+3,1))[0][0] if s.me['hp'] else -1
        return next((i for i,m in enumerate(gr) if m[:2]==(s.me['sp'],s.me['hp']) and m[1]),-1)
    def voltar(s):
        # de volta a sala: anda, e depois sai pela porta
        g=s.g;s.fase='volta';g.r(60);s.foto('fim');f0=g.f
        while g.f-f0<3000:
            s.passo();p=(s.x,s.y);d='down'
            g.b(d,16,24);s.rd()
            if s.mp!=SALA[g.g] or s.y>p[1]:break
            g.b('b',5,20)
        else:raise Fim('nao andou na sala')
        s.andou=True;s.foto('andou')
        if g.g==1:s.saiu='-';g.r(60);return
        while s.mp==SALA[g.g] and g.f-f0<6000:
            s.rd();k='down' if s.x in(4,5) or s.y<6 else 'right' if s.x<4 else 'left'
            g.b(k,16,24);g.b('b',4,10);s.rd()
        s.saiu=s.mp!=SALA[g.g];g.r(200);s.foto('saiu')
    def tudo(s):
        s.andou=s.saiu=False;s.geu=s.gop=None;s.erro=None
        try:
            s.entrar();s.sentar();s.lutar();s.voltar()
        except Fim as e:s.erro='%s (fase %s, quadro %d)'%(e,s.fase,s.g.f);s.foto('erro')
        except Caiu as e:s.erro='%s (fase %s)'%(e,s.fase)
        except Exception as e:
            import traceback;s.erro='SCRIPT '+traceback.format_exc()
def limpo(p):
    # sequencia (sp_eu,hp_eu,st_eu,sp_op,hp_op,st_op) estavel por >=8 quadros, com a batalha ligada
    L=[l.split() for l in open(p)];o=[]
    for i,l in enumerate(L):
        f=int(l[0]);n=int(L[i+1][0]) if i+1<len(L) else f+99
        if l[1]=='00':continue
        o.append((f,n-f,bytes.fromhex(l[2]),bytes.fromhex(l[3]),l[4]))
    return o
def seq(p,g):
    o=[];last=None;ini=None
    def mon(b):
        z=(b[0],b[1]<<8|b[2],b[4]) if g==1 else (b[0],b[16]<<8|b[17],b[14]);return z if z[1] else (z[0],0,0)
    ant=None;dur=0
    for f,n,a,b,mv in limpo(p):
        k=(mon(a),mon(b))
        if k!=ant:ant=k;dur=0;f0=f
        dur+=n
        if dur>=8 and k!=last:last=k;o.append((f0,k))
    return o
def corta(q):
    i=next((i for i,k in enumerate(q) if k[0][0] and 0<k[0][1]<999 and k[1][0] and 0<k[1][1]<999),0);return q[i:]
def compara(P,g):
    a=corta([k for _,k in seq(P+'/a.vig',g)]);b=corta([(y,x) for _,(x,y) in seq(P+'/b.vig',g)])
    n=min(len(a),len(b));d=next((i for i in range(n) if a[i]!=b[i]),None)
    return len(a),len(b),d,(a[max(0,(d or 0)-2):(d or 0)+3],b[max(0,(d or 0)-2):(d or 0)+3]) if d is not None else None
def nada(l):return None
def batalha(j1,j2,nome,pa=nada,pb=nada,sem=1,lim=200000,video=False,gancho=None):
    P=W+'/r/'+nome;a,b,x,y=par(j1,j2,P);t=time.time()
    if 'conectado=1' not in x or 'conectado=1' not in y:raise RuntimeError(x+y)
    L=[Lutador(a,pa,sem,lim),Lutador(b,pb,sem+1000,lim)];L[0].lado_e=True;L[1].lado_e=False;fim=[0,0]
    def go(i):
        L[i].tudo();fim[i]=1
        try:
            while not all(fim):L[i].g.r(30)   # quem acaba antes continua atendendo o cabo
        except Caiu:pass
        fim[i]=2
    if video:
        for g in(a,b):g.cmd('v %s/%s.rgb'%(P,g.lado))
    T=[threading.Thread(target=go,args=(i,)) for i in(0,1)]
    for z in T:z.start()
    for z in T:z.join()
    r=dict(par=j1+' x '+j2,nome=nome,s=round(time.time()-t),quadros=[a.f,b.f],turnos=[l.turno for l in L],res=[l.res for l in L],erro=[l.erro for l in L],andou=[l.andou for l in L],saiu=[l.saiu for l in L],con=[a.con,b.con])
    g=a.g
    for l in L:l.g.fim()
    r['link']=[open(P+'/%s.err'%z,encoding='utf-8',errors='replace').read().strip().splitlines()[-1:] for z in'ab']
    try:r['cmp']=compara(P,g)
    except Exception as e:r['cmp']=repr(e)
    if L[0].res is not None and L[1].res is not None:r['grupos_iguais']=[L[0].geu==L[1].gop,L[0].gop==L[1].geu];r['vivos']=[sum(m[1]>0 for m in L[0].geu),sum(m[1]>0 for m in L[1].geu)];r['grupos']=[L[0].geu,L[0].gop,L[1].gop,L[1].geu]
    fs=[];n=max(len(l.fotos) for l in L)
    for l in L:fs+=[p for _,p in l.fotos]+[l.fotos[-1][1]]*(n-len(l.fotos))
    folha(fs,P+'/folha.png',n);json.dump(r,open(P+'/res.json','w'),default=str,indent=1);return r
if __name__=='__main__':
    r=batalha(sys.argv[1],sys.argv[2],'t-%s-%s'%tuple(sys.argv[1:3]))
    for k,v in r.items():print(k,v)
