import struct, sys
rec=24+0x400; n=int(sys.argv[1])
a=open("o_s/m.bin","rb").read(); b=open("o_s/o.bin","rb").read()
mem=reg=0; regex=None
for k in range(n):
    x=a[k*rec:(k+1)*rec]; y=b[k*rec:(k+1)*rec]
    if x[24:]!=y[24:]: mem+=1
    rx=struct.unpack("<4I",x[:16]); ry=struct.unpack("<4I",y[:16])
    if rx!=ry:
        reg+=1
        if regex is None: regex=(k+1,["%08X/%08X"%(u,v) for u,v in zip(rx,ry)])
print(f"memória diferente {mem}, registradores diferentes {reg} de {n}", regex if regex else "")
