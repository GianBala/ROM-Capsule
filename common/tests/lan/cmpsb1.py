import sys
P='r/%s/'%sys.argv[1];d={k:open(P+k+'.sb1','rb').read() for k in('a-antes','a-depois','b-antes','b-depois')}
for l,o in(('a','b'),('b','a')):
    x,y=d[l+'-antes'],d[l+'-depois'];q=d[o+'-antes'];r=d[o+'-depois'];i=0;out=[]
    while i<len(x):
        if x[i]!=y[i]:
            j=i;k=i
            while k<len(x) and k-j<8:
                if x[k]!=y[k]:j=k
                k+=1
            s=y[i:j+1];out.append('%04x+%d%s%s'%(i,j+1-i,'=antes-do-outro' if len(s)>3 and s in q else '','=depois-do-outro' if r[i:j+1]==s else ''));i=j+1
        else:i+=1
    print(l,len(out),' '.join(out[:60]))
