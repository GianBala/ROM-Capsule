"""mk_spi.py: ROM do ARM7 que mede quantos ticks um byte de SPI leva em cada taxa (4 MHz, 2 MHz, 1 MHz e 512 kHz) e para os três dispositivos; saída /tmp/spi1.nds"""
import sys, json, os
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from dsasm import *
R9,R8,R10,R11,R12,LR=9,8,10,11,12,14
a=Asm(0x02380000)
a.const(R9,0x04000100); a.const(R8,0x02100000)
a.mov(1,0x80); a.strh(1,R9,2)
a.const(6,0x040001C0)
cases=[(dev,baud,hold) for dev in (1,2,0) for baud in (0,1,2,3) for hold in (0,)]
for k,(dev,baud,hold) in enumerate(cases):
    a.const(1,0x8000|(dev<<8)|baud|(hold<<11)); a.strh(1,6,0)
    a.mov(2,0x05); a.ldrh(3,R9,0)
    a.strh(2,6,2)
    a.label(f"w{k}")
    a.ldrh(4,6,0); a.dp("tst",0,4,0x80,s=True); a.b(f"w{k}","ne")
    a.ldrh(5,R9,0); a.dp("sub",0,5,"r3"); a.dp("mov",0,0,("r0","lsl",16)); a.dp("mov",0,0,("r0","lsr",16)); a.str(0,R8,4,pre=False)
    a.const(1,0x0000); a.strh(1,6,0)   # desliga entre medições
    a.flush_pool()
a.label("end"); a.b("end")
arm7=a.finish()
b=Asm(0x02000000); b.const(0,0); b.mcr(15,0,0,7,0,4); b.label("h"); b.b("h")
open('/tmp/spi1.nds','wb').write(make_rom(b.finish(),arm7))
json.dump([("spi",f"dev{c[0]} baud{c[1]}",1,0) for c in cases],open('/tmp/spi1.nds.names','w'))
