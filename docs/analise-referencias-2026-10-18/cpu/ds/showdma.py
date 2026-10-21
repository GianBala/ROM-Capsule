import struct, sys, subprocess
d=sys.argv[1]; n=int(sys.argv[2]); cpu9=int(sys.argv[3])
a=open(d+"/m.bin","rb").read(); b=open(d+"/o.bin","rb").read()
# reproduz xorshift para imprimir a configuração
def cfg(seed):
    s=[(seed*2654435761 ^ 0x9E3779B9)&0xFFFFFFFF]
    if not s[0]: s[0]=1
    def rnd():
        x=s[0]; x^=(x<<13)&0xFFFFFFFF; x^=x>>17; x^=(x<<5)&0xFFFFFFFF; s[0]=x; return x
    for _ in range(6): rnd()
    for _ in range(0x4000): rnd()
    pick=lambda n: rnd()%n
    ch=pick(4)
    srcs=[0x02200000,0x02200000,0x02210000,0x03000000,0x06800000,0x05000000,0x02200100]
    dsts=[0x02220000,0x02230000,0x03000800,0x06800800,0x05000000,0x02220200]
    sad=srcs[pick(7 if cpu9 else 5)]+4*pick(0x80); dad=dsts[pick(6 if cpu9 else 4)]+4*pick(0x80)
    if pick(10)==0: sad+=2*pick(2)
    if pick(10)==0: dad+=2*pick(2)
    cnt=1+pick(24 if pick(2) else 200)
    w=pick(2); dctl=pick(4); sctl=pick(3); timing=(1+pick(2)) if pick(5)==0 else 0
    t=timing
    ctl=0x8000|(dctl<<5)|(sctl<<7)|(w<<10)|(timing<<(11 if cpu9 else 12))
    if timing and pick(2): ctl|=0x200
    if pick(4)==0: ctl|=0x4000
    return ch,sad,dad,cnt,ctl
S0=int(sys.argv[4]) if len(sys.argv)>4 else 1
for s in range(S0,S0+n):
    ra=struct.unpack_from("<6I",a,(s-S0)*24); rb=struct.unpack_from("<6I",b,(s-S0)*24)
    dd=[i for i in range(6) if ra[i]!=rb[i]]
    if dd:
        ch,sad,dad,cnt,ctl=cfg(s)
        print(f"s={s} dif={dd} ch{ch} sad={sad:08x} dad={dad:08x} cnt={cnt} ctl={ctl:04x} ctl_mel={ra[5]:04x} ours={rb[5]:04x}")
