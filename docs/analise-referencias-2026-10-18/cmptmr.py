# cmptmr.py DIR N: compara os temporizadores do DS (melonDS em m.bin, nosso motor em o.bin). IF e controle têm de ser idênticos; o contador depende do
# instante exato da escrita e da leitura externas, então se conta quantos coincidem e quantos estão a até 4 contagens (módulo o período do temporizador).
import struct, sys
d=sys.argv[1]; n=int(sys.argv[2]); N=32
a=open(d+"/m.bin","rb").read(); b=open(d+"/o.bin","rb").read()
exact=near=far=tot=0; ifbad=ctlbad=0
for s in range(n):
    ra=struct.unpack_from("<%dI"%N,a,s*N*4); rb=struct.unpack_from("<%dI"%N,b,s*N*4)
    for p in range(2):
        if ra[p*9+8]!=rb[p*9+8]: ifbad+=1
        for t in range(4):
            i=p*9+t*2
            if ra[i+1]!=rb[i+1]: ctlbad+=1
            if not ra[i+1]&0x80: continue
            dd=((rb[i]-ra[i]+0x8000)&0xFFFF)-0x8000; tot+=1
            if dd==0: exact+=1
            elif abs(dd)<=4: near+=1
            else: far+=1
print(f"IF diferentes {ifbad}, controles diferentes {ctlbad}; contadores ligados {tot}: exatos {exact}, a até 4 contagens {near}, mais longe {far} (períodos curtos dão a volta)")
