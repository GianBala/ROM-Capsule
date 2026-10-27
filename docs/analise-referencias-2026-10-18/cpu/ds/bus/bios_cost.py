"""bios_cost.py CPU9: custo (ciclos do ARM9, ou do ARM7) de cada chamada do BIOS no melonDS, somando o tempo de cada instrução do BIOS dele (o diferencial por instrução com tcpu_mel).
O BIOS do melonDS é código ARM de verdade na região do BIOS (8 ciclos por busca no ARM9); as chamadas SWI do nosso motor são feitas em C e hoje custam só a busca (ver conformidade-2026-10-22.md)."""
import sys, struct, os, subprocess
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import tprog
TCPU, IDLE, TW = tprog.TCPU, tprog.IDLE, tprog.TW
NOPW=0xE1A00000
def bios_cost(sw, regs, cpu9=1, steps=200000, code=None, base=None, extra_words=None, retpcs=None, side="mel"):
    code = code or (0x00001000 if cpu9 else 0x03800100)
    base = base or (0x03000800 if cpu9 else 0x03800800)
    words=[NOPW, 0xEF000000|(sw<<16), NOPW, NOPW]+[NOPW]*20
    hdr=struct.pack("<16I",*((regs+[0]*15)[:15]+[0x1F]))
    body=b"".join(struct.pack("<I",w) for w in words[:64])
    path=TW+"/prog.bin"; os.makedirs(TW,exist_ok=True); open(path,"wb").write(hdr+body)
    e=dict(os.environ,T_CODE="%x"%code,T_BASE="%x"%base,T_PROGFILE=path)
    out=TW
    subprocess.run([f"{TCPU}/tcpu_mel",IDLE,str(cpu9),"0","1","1",out,str(steps)],env=e,check=True)
    d=open(out+"/m.bin","rb").read()
    tot=0; n=0
    for i in range(1,steps):
        pc,dt=struct.unpack_from("<II",d,i*8)
        if i>=2 and code+8<=pc<=code+0x20: return tot,n
        tot+=dt; n+=1
    return None,steps
if __name__=="__main__":
    cpu9=int(sys.argv[1])
    M=0x02200000; D=0x02300000
    tests=[]
    for n in (1,10,100,1000): tests.append((f"WaitByLoop {n}",3,[n]))
    for n in (1,2,8,16,64,256): 
        tests.append((f"CpuSet cp32 n{n}",0x0B,[M,D,n|(1<<26)])); tests.append((f"CpuSet cp16 n{n}",0x0B,[M,D,n])); tests.append((f"CpuSet fill32 n{n}",0x0B,[M,D,n|(1<<26)|(1<<24)]))
    for n in (8,16,64,256): tests.append((f"CpuFastSet cp n{n}",0x0C,[M,D,n])); tests.append((f"CpuFastSet fill n{n}",0x0C,[M,D,n|(1<<24)]))
    for n in (2,16,64,256): tests.append((f"CRC16 {n}",0x0E,[0xFFFF,M,n]))
    tests.append(("Div 100/7",0x09,[100,7])); tests.append(("Div 0x7FFFFFFF/3",0x09,[0x7FFFFFFF,3])); tests.append(("Div -100/7",0x09,[0xFFFFFF9C,7])); tests.append(("Div 5/0",0x09,[5,0]))
    tests.append(("Sqrt 144",0x0D,[144])); tests.append(("Sqrt 0xFFFFFFFF",0x0D,[0xFFFFFFFF])); tests.append(("Sqrt 0",0x0D,[0]))
    if not cpu9:
        for v in (0,100,767): tests.append((f"Pitch {v}",0x1B,[v]))
        for v in (0,300,700): tests.append((f"Volume {v}",0x1C,[v]))
        for v in (0,16,63): tests.append((f"Sine {v}",0x1A,[v]))
    for name,sw,regs in tests:
        print(f"{name:24}", bios_cost(sw,regs,cpu9))
