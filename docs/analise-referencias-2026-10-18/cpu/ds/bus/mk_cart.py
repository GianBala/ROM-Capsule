"""mk_cart.py: ROM do ARM9 que mede o tempo de uma leitura de ROM do cartucho (comando B7, lendo cada palavra quando o bit 23 do ROMCTRL liga) para os tamanhos de bloco 0x200 a 0x2000,
com o relógio de 6,7 e de 4,2 MHz e com diferentes intervalos (gap1 e gap2); saída /tmp/cart7.nds. A interface do cartucho só começa uma transferência com AUXSPICNT = 0x8000 (bit 13 desligado)."""
import sys, json, os
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from dsexp import *
from dsasm import *
cases=[]
for bs in (1,2,3,4,5):
    for clk in (0,1):
        for g in ((0x000000,),(0x180000,),(0x000100,)):
            cases.append((bs,clk,g[0]))
a=Asm(0x02000000)
prologue(a)
a.const(0,0x04000204); a.const(1,0x6000); a.strh(1,0,0)   # EXMEMCNT: slot 1 para o ARM9
for k,(bs,clk,g) in enumerate(cases):
    ctl=0xA0000000|(bs<<24)|(clk<<27)|g
    a.const(R10,0x00000000); a.addr(R11,f"body{k}"); a.const(R12,64)
    a.label(f"cp{k}"); a.ldr(0,R11,4,pre=False); a.str(0,R10,4,pre=False); a.dp("sub",R12,R12,1,s=True); a.b(f"cp{k}","ne")
    a.flush_pool()
    a.const(5,ctl); a.const(R10,0x00000000)
    a.dp("mov",LR,0,"r15"); a.bx(R10); a.str(0,R8,4,pre=False); a.flush_pool()
a.label("end"); a.b("end")
for k,(bs,clk,g) in enumerate(cases):
    a.label(f"body{k}")
    a.const(6,0x040001A0); a.const(1,0x8000); a.strh(1,6,0)
    a.const(7,0x040001A8); a.const(2,0x800000B7); a.str(2,7,0); a.const(2,0); a.str(2,7,4)
    a.const(4,0x04100010)
    a.ldrh(1,R9,0)
    a.str(5,6,4)
    a.label(f"w{k}")
    a.ldr(2,6,4); a.dp("tst",0,2,0x80000000,s=True); a.b(f"d{k}","eq")
    a.dp("tst",0,2,0x00800000,s=True); a.ldr(3,4,0,cond="ne"); a.b(f"w{k}")
    a.label(f"d{k}")
    a.ldrh(2,R9,0); a.dp("sub",0,2,"r1"); a.dp("mov",0,0,("r0","lsl",16)); a.dp("mov",0,0,("r0","lsr",16)); a.bx(LR)
    a.flush_pool()
open('/tmp/cart7.nds','wb').write(make_rom(a.finish()))
json.dump([("cart",f"bs{c[0]} clk{c[1]} g{c[2]:x}",4,0) for c in cases],open('/tmp/cart7.nds.names','w'))
