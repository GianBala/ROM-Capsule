"""e2e_boot.py JOGO QUADRO0 QUADRO1 PASSO TEMPORIZACAO(0|1): compara a linha do tempo do boot do nosso jogo (headless, com ou sem POKE_DS_TIMING=1) com a do melonDS (mref_ds), pela média de brilho
de capturas de 1 em PASSO quadros (no máximo 125 capturas; o executor do nosso jogo limita as capturas) e imprime os quadros em que o brilho cruza limiares.
Variáveis: PN (o projeto), MREF (o executor mref_ds), OUT (pasta de trabalho). Precisa de numpy."""
import subprocess, sys, os, numpy as np
R=os.environ.get("PN", os.path.expanduser("~/Documents/Code/Pokemon-Native")); S=os.environ.get("OUT", "/tmp/e2e_boot"); MREF=os.environ.get("MREF", "./melon_ref/mref_ds")
os.makedirs(S+"/e2e", exist_ok=True)
game=sys.argv[1]; start=int(sys.argv[2]); end=int(sys.argv[3]); step=int(sys.argv[4]); timing=sys.argv[5]=="1"
conf=dict(l.strip().split("=",1) for l in open(f"{R}/Pokemon-{game}/game.conf") if "=" in l and not l.startswith("#"))
rom=f'{R}/Pokemon-{game}/rom/{conf["ROM"].strip(chr(34))}'; binn=conf["BIN"].strip('"')
frames=list(range(max(start,1),end,step)); assert len(frames)<=256
d=f"{S}/e2e/sig_{game}_{'t' if timing else 'o'}"; os.makedirs(d,exist_ok=True)
for f in os.listdir(d): os.remove(d+"/"+f)
shots=sum([["--shot",f"{f}:{d}/{f}.ppm"] for f in frames],[])
env=dict(os.environ,SDL_VIDEODRIVER="dummy")
if timing: env["POKE_DS_TIMING"]="1"
sav=f"{d}.sav"; 
if os.path.exists(sav): os.remove(sav)
r=subprocess.run([f"{R}/Pokemon-{game}/build/{binn}",rom,"--headless","--frames",str(end+5),"--save",sav,"--config",f"{d}.cfg"]+shots,env=env,capture_output=True,text=True); print(r.stdout[-300:],r.stderr[-300:]) if r.returncode else None
dm=f"{S}/e2e/sig_{game}_m"; os.makedirs(dm,exist_ok=True)
for f in os.listdir(dm): os.remove(dm+"/"+f)
if os.path.exists(dm+".sav"): os.remove(dm+".sav")
shots=sum([["--shot",f"{f}:{dm}/{f}.ppm"] for f in frames],[])
subprocess.run([MREF,rom,"--save",dm+".sav","--frames",str(end+5)]+shots,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
def sig(p):
    b=open(p,"rb").read()
    # P6 w h 255
    parts=b.split(b"\n",3); w,h=map(int,parts[1].split()); a=np.frombuffer(parts[3],dtype=np.uint8)[:w*h*3].reshape(h,w,3).astype(float)
    return a.mean()
so=[sig(f"{d}/{f}.ppm") for f in frames]; sm=[sig(f"{dm}/{f}.ppm") for f in frames]
np.save(f"{S}/e2e/sig_{game}_{'t' if timing else 'o'}.npy",np.array([frames,so,sm]))
# eventos: primeiro quadro com sinal acima de limiares, para os dois
for name,seq in (("melonDS",sm),("nosso",so)):
    base=seq[0]
    ev=[]
    for th in (0.5,2,5,10,20,40,60):
        k=next((f for f,v in zip(frames,seq) if v>th),None); ev.append((th,k))
    print(name,ev)
