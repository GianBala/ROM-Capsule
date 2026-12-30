import sys,glob,os
from analisa import *
for n in sys.argv[1:]:
    try:
        d,c=analisa(n);e=d['estados'];u=d['usos'];ok=e[2] is None and abs(e[0]-e[1])<=1 and u[2] is None and abs(u[0]-u[1])<=1 and d['fim']==[True,True] and d['erro']==[None,None] and all(d['andou'])
        print('%-22s %-5s turnos %s estados %s golpes %s res %s cod %s vivos %s fim %s andou %s saiu %s %s'%(n,'OK' if ok else 'VER',d['turnos'],e,u[:3],[x[-1:] for x in d['res']],d['cod'],d['vivos'],d['fim'],d['andou'],d['saiu'],[x for x in d['erro'] if x] or ''))
        if not ok:print('     ',str(c)[:500],str(u[3])[:400])
    except Exception as x:print(n,repr(x))
