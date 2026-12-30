import re,sys,json,os
import gbat,g3
from cabo import ger,W
def usos12(p,lado):
    t=open(p,encoding='utf-8').read();blocos=re.split(r'\n +\d+ fase ',t);o=[];u=None;res=set()
    for i,b in enumerate(blocos):
        for r in('YOU WIN','YOU LOSE','DRAW'):
            if re.search(r'\|[ _]*'+r+r'[ _]*\|',b):res.add(r)
        ls=[l.strip('|').strip('_ ').rstrip() for l in b.split('\n') if l.startswith('|')]
        ls=[l for l in ls if l]
        k=None
        for a,c in zip(ls,ls[1:]):
            m=re.match(r'(?:used|USED) (.+?)[!]',c.strip('_ '))
            if m:
                e=a.startswith('Enemy ');k=('op' if e else 'eu',a[6:] if e else a,m.group(1))
        if k and k!=u:o.append(k)
        if k:u=k
        elif not any('used' in l for l in ls) and len(ls)>1:u=None
    return o,sorted(res)
def usos3(p):
    o=[];res=[]
    for l in open(p,encoding='utf-8'):
        m=re.search(r'TXT (.*)',l)
        if not m:continue
        x=m.group(1);k=re.search(r'^(Foe )?(.+?) used\W+(.+?)!',x)
        if k:o.append(('op' if k.group(1) else 'eu',k.group(2),k.group(3)))
        elif re.search('lost against|defeated|ran away|forfeited|Player|draw|tie',x):res.append(x.strip('?'))
    return o,res
def analisa(n):
    P=W+'/r/'+n;r=json.load(open(P+'/res.json'));g=ger(r['par'].split(' ')[0])
    f=(lambda l:usos12(P+'/%s.log'%l,l)) if g<3 else (lambda l:usos3(P+'/%s.log'%l))
    (a,ra),(b,rb)=f('a'),f('b');b2=[({'eu':'op','op':'eu'}[x],y,z) for x,y,z in b]
    if g==2 and r.get('grupos') and r['grupos_iguais']!=[True,True]:   # vida do Pokemon em campo: vale a de campo
        sa,sb=gbat.seq(P+'/a.vig',2)[-1][1],gbat.seq(P+'/b.vig',2)[-1][1];G=[[tuple(x) for x in q] for q in r['grupos']]
        for q,z in zip(G,(sa[0],sa[1],sb[1],sb[0])):
            for i,x in enumerate(q):
                if x[0]==z[0]:q[i]=tuple(z)
        r['grupos_iguais']=[G[0]==G[2],G[1]==G[3]]
    m=min(len(a),len(b2));d=next((i for i in range(m) if a[i]!=b2[i]),None)
    r['cmp']=(gbat.compara(P,g) if g<3 else g3.compara(P))
    return dict(n=n,par=r['par'],turnos=r['turnos'],quadros=r['quadros'],estados=r['cmp'][:3],usos=(len(a),len(b),d,None if d is None else (a[max(0,d-1):d+2],b2[max(0,d-1):d+2])),res=(ra,rb),cod=r['res'],vivos=r.get('vivos'),fim=r.get('grupos_iguais'),andou=r['andou'],saiu=r['saiu'],erro=r['erro']),r['cmp'][3]
if __name__=='__main__':
    for n in sys.argv[1:]:
        try:
            d,c=analisa(n);print('\n'.join('  %s: %s'%z for z in d.items()));c and print('  DIF',str(c)[:900])
        except Exception as e:print(n,repr(e))
        print()
