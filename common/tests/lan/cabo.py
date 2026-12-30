import random, subprocess, os, threading, time, shutil, struct, tempfile, hashlib
# As pastas e o outro computador vem do ambiente (README.md): RC_LAN_ROMS, RC_LAN_HOST (usuario@ip), RC_LAN_CHAVE, RC_LAN_IP (o ip deste computador)
W=os.environ.get('RC_LAN_DIR',os.getcwd()).replace('\\','/');D=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')
RD=os.environ.get('RC_LAN_ROMS',W+'/roms').rstrip('/')+'/'
def rom(j):
    if j in('Red','Blue','Yellow'): return RD+'GameBoy/Pokemon - %s Version.gb'%j
    if j in('Gold','Silver','Crystal'): return RD+'GameBoyColor/Pokemon - %s Version.gbc'%j
    return RD+'GameBoyAdvance/Pokemon - %s Version.gba'%j
GBK=dict(right=1,left=2,up=4,down=8,a=16,b=32,select=64,start=128)
GAK=dict(a=1,b=2,select=4,start=8,right=16,left=32,up=64,down=128,r=256,l=512)
def ger(j): return 1 if j in('Red','Blue','Yellow') else 2 if j in('Gold','Silver','Crystal') else 3
class Caiu(Exception): pass
# REDE=PORTA: o lado a roda no outro computador (RC_LAN_HOST), por SSH, e o b aqui; os dois se ligam pela rede de verdade
REDE=os.environ.get('REDE');HOST=os.environ.get('RC_LAN_HOST','');NB=HOST.split('@')[-1];AQUI=os.environ.get('RC_LAN_IP','')
SSH=['ssh',*(['-i',os.path.expanduser(os.environ['RC_LAN_CHAVE'])] if os.environ.get('RC_LAN_CHAVE') else []),'-o','IdentitiesOnly=yes','-o','BatchMode=yes','-o','ServerAliveInterval=5','-o','ServerAliveCountMax=6',HOST]
class Jogo:
    def __init__(s,nome,pasta,lado,sock='-',save=None,clock='2026-03-02T21:30'):
        s.nome=nome;s.lado=lado;s.pasta=pasta;s.g=ger(nome);s.K=GAK if s.g==3 else GBK
        os.makedirs(pasta,exist_ok=True)
        s.sav=pasta+'/%s.sav'%lado
        for x in(s.sav,s.sav+'.lock'):
            if os.path.exists(x):os.remove(x)
        shutil.copyfile(save or W+'/saves0/%s.sav'%nome.lower(),s.sav)
        s.err=open(pasta+'/%s.err'%lado,'wb');s.f=0;s.con=1;s.stalls=0;s.ns=0
        s.rem=None
        if REDE and lado=='a':
            s.rem='rc-lan-teste/pil/'+os.path.basename(pasta);r=s.rem
            for t in range(8):   # o sshd recusa conexoes quando muitas chegam juntas (MaxStartups): tenta de novo
                if subprocess.run(SSH+['rm -rf ~/%s; mkdir -p ~/%s; cat > ~/%s/a.sav'%(r,r,r)],stdin=open(s.sav,'rb')).returncode==0:break
                time.sleep(1+t*random.random())
            else:raise RuntimeError('ssh')
            s.p=subprocess.Popen(SSH+["cd ~/%s && %sPIL_IP=%s POKE_LAN_DIRECT=H:%s POKE_RITMO=%s ../%s/%s '../roms/%s' a.sav rede %s"%(r,('PIL_TC=1 ' if os.environ.get('PIL_TC') else '')+'PIL_FPS=a.fps ',AQUI,REDE,os.environ.get('POKE_RITMO','1'),os.environ.get('PBIN','bin'),nome,os.path.basename(rom(nome)),clock)],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=s.err)
        elif REDE and lado=='b':s.p=subprocess.Popen([W+'/'+os.environ.get('CBIN','bin')+'/%s.exe'%nome,rom(nome),s.sav,'rede',clock],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=s.err,env=dict(os.environ,PIL_IP=NB,PIL_FPS=pasta+'/b.fps',POKE_LAN_DIRECT='C:'+REDE))
        else:s.p=subprocess.Popen([W+'/'+os.environ.get('CBIN','bin')+'/%s.exe'%nome,rom(nome),s.sav,sock,clock],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=s.err,env=dict(os.environ,TRSIO=pasta+'/%s.tr'%lado,PIL_FPS=pasta+'/%s.fps'%lado))
        s.log=open(pasta+'/%s.log'%lado,'w',encoding='utf-8')
        if sock!='-':
            for t in range(8):
                try:s.l0=s._ln();break
                except Caiu:
                    if not s.rem or s.p.returncode!=255:raise
                    time.sleep(1+t*random.random());s.p=subprocess.Popen(s.p.args,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=s.err)
    def pronto(s): s.l1=s._ln();return s.l1
    def _ln(s):
        x=s.p.stdout.readline()
        if not x: raise Caiu('%s %s terminou rc=%s'%(s.lado,s.nome,s.p.wait(20)))
        return x.decode('utf-8','replace').strip()
    def cmd(s,c):
        if s.rem:c=c.replace(s.pasta+'/','')
        try: s.p.stdin.write((c+'\n').encode());s.p.stdin.flush()
        except OSError: raise Caiu('%s %s fechado'%(s.lado,s.nome))
        return s._ln()
    def r(s,n,keys=0):
        if isinstance(keys,str): keys=sum(s.K[k] for k in keys.split('+')) if keys else 0
        z=os.environ.get('SOLUCO')   # quadro:segundos : congela o processo do outro computador nesse quadro (a rede que some); 0 segundos = mata
        if z and s.rem and s.f>=int(z.split(':')[0]) and not getattr(s,'sol',0):
            s.sol=1;q=float(z.split(':')[1]);p="$(grep -l 'POKE_LAN_DIRECT=H:%s' /proc/[0-9]*/environ 2>/dev/null | cut -d/ -f3)"%REDE
            s.l('SOLUCO',q);subprocess.Popen(SSH+['P=%s; kill -%s $P%s'%(p,'STOP' if q else 'KILL','; sleep %g; kill -CONT $P'%q if q else '')])
        x=s.cmd('r %d %x'%(n,keys)).split();s.f=int(x[1]);s.con=int(x[2]);s.stalls=int(x[3])
    def b(s,k,h=6,d=20): s.r(h,k);s.r(d)
    def m(s,*al):
        return [bytes.fromhex(x) if x!='?' else None for x in s.cmd('m '+' '.join('%x:%d'%a for a in al)).split()]
    def shot(s,n=None):
        n=n or '%s%06d'%(s.lado,s.f);p=s.pasta+'/%s.ppm'%n;s.cmd('s '+p);return p
    def l(s,*a):
        t='%7d '%s.f+' '.join(str(x) for x in a);s.log.write(t+'\n');s.log.flush();return t
    def fim(s):
        try: s.p.stdin.write(b'q\n');s.p.stdin.flush();s.p.wait(20)
        except Exception: s.p.kill()
        if s.rem:
            t=subprocess.run(SSH+['cd ~/%s && tar cf - $(ls | grep -v lock)'%s.rem],capture_output=True).stdout;subprocess.run(['tar','xf','-'],input=t,cwd=s.pasta)
        s.log.close();s.err.close()
def par(j1,j2,pasta,s1=None,s2=None):
    os.makedirs(pasta,exist_ok=True)
    sk=tempfile.gettempdir().replace('\\','/')+'/cb_'+hashlib.md5(pasta.encode()).hexdigest()[:10]+'.sock'
    if os.path.exists(sk):os.remove(sk)
    js=[]
    try:
        a=Jogo(j1,pasta,'a',sk,s1);js.append(a);assert a.l0=='escutando 1',a.l0
        b=Jogo(j2,pasta,'b',sk,s2);js.append(b);assert b.l0=='escutando 0',b.l0
        return a,b,a.pronto(),b.pronto()
    except BaseException:
        for g in js:g.p.kill()
        raise
def folha(ps,saida,col=6,z=1):
    from PIL import Image,ImageDraw
    ims=[Image.open(p).convert('RGB') for p in ps]
    if not ims:return
    w,h=max(i.width for i in ims)*z,max(i.height for i in ims)*z+12
    m=Image.new('RGB',(w*min(col,len(ims)),h*((len(ims)+col-1)//col)),(40,40,40));d=ImageDraw.Draw(m)
    for k,i in enumerate(ims):
        x,y=k%col*w,k//col*h;m.paste(i.resize((i.width*z,i.height*z),0),(x,y+12));d.text((x+2,y),os.path.basename(ps[k])[:-4],fill='yellow')
    m.save(saida)
