import struct, sys
n=int(sys.argv[1]); regs=[int(x) for x in sys.argv[2].split(",")]
a=open("o_s/m.bin","rb").read(); b=open("o_s/o.bin","rb").read(); R=24+0x400
bad=0; ex=[]
for s in range(n):
    ra=struct.unpack_from("<6I",a,s*R); rb=struct.unpack_from("<6I",b,s*R)
    if any(ra[r]!=rb[r] for r in regs):
        bad+=1
        if len(ex)<4: ex.append((s+1,[hex(ra[r]) for r in regs],[hex(rb[r]) for r in regs]))
print(f"{n-bad}/{n} iguais nos registradores {regs}", ex)
