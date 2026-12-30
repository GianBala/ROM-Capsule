# lote.py MODO TAG SIMULT ITEM... : ITEM = J1:J2[:extra] pela rede de verdade (J1 no outro computador). MODO tgb (trocas) ou um (batalhas inteiras)
import sys,os,subprocess
D=os.path.dirname(os.path.abspath(__file__))+'/'
from concurrent.futures import ThreadPoolExecutor as E
modo,tag,n=sys.argv[1],sys.argv[2],int(sys.argv[3]);it=sys.argv[4:]
def go(k):
    p=it[k].split(':');nm='%s%02d-%s-%s'%(tag,k,p[0][:3],p[1][:3]);a='%s:%s:%s'%(nm,p[0],p[1])+(':'+':'.join(p[2:]) if len(p)>2 else '')
    r=subprocess.run([sys.executable,D+modo+'.py',a],capture_output=True,text=True,encoding='utf-8',errors='replace',env=dict(os.environ,REDE=str(26000+(sum(map(ord,tag))*37+k)%8000)))
    if modo=='um':r=subprocess.run([sys.executable,D+'resumo.py',nm],capture_output=True,text=True,encoding='utf-8',errors='replace')
    q=0
    for z in'ab':
        try:q+=open('r/%s/%s.err'%(nm,z),encoding='utf-8',errors='replace').read().count('PERDEU')
        except OSError:pass
    return (r.stdout.strip() or r.stderr[-400:])[:420]+' | perdeu %d'%q
with E(n) as e:
    for x in e.map(go,range(len(it))):print(x,flush=True)
