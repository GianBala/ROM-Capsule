import struct, statistics, sys
n=int(sys.argv[1]) if len(sys.argv)>1 else 200
for t in "mo":
    d=struct.unpack("<%dH"%(0x400),open(f"t_{t}.bin","rb").read())
    rows=[d[3*i:3*i+3] for i in range(n)]
    per=[(rows[i+1][1]-rows[i][1])&0xFFFF for i in range(len(rows)-1) if rows[i][0]!=0]
    hb=[(r[2]-r[1])&0xFFFF for r in rows if r[0]]
    print(t,"período da linha: média %.1f [%d..%d]; HBlank após o início: média %.1f [%d..%d]"%(statistics.mean(per),min(per),max(per),statistics.mean(hb),min(hb),max(hb)))
