import struct, sys, subprocess
w=int(sys.argv[1]); n=int(sys.argv[2]); lim=int(sys.argv[3]) if len(sys.argv)>3 else 5
rec=24+0x400
a=open("o_s/m.bin","rb").read(); b=open("o_s/o.bin","rb").read()
shown=0
for k in range(n):
    x=a[k*rec:(k+1)*rec]; y=b[k*rec:(k+1)*rec]
    xm=x[24:]; ym=y[24:]
    if xm!=ym:
        i=next(j for j in range(0x400) if xm[j]!=ym[j])
        print(f"seed {k+1}: memória difere no byte {i:#x}: ref {xm[i]:02X} nosso {ym[i]:02X}; ref r0-r3 {struct.unpack('<4I',x[:16])}")
        shown+=1
        if shown>=lim: break
