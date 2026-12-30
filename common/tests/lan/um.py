import sys
import cabo
x=(sys.argv[1]+':::::').split(':')
if cabo.ger(x[1])<3:from gbat import *
else:from g3 import *
import planos
n,j1,j2,pa,pb=x[:5];sem=int(x[5] or 1)
r=batalha(j1,j2,n,getattr(planos,pa or 'nada'),getattr(planos,pb or 'nada'),sem)
