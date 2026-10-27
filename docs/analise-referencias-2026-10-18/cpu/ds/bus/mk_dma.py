r"""mk_dma.py SAIDA.nds PARES TAMANHOS CONTAGENS [EXTRA]: ROM que mede a duração de um DMA imediato do ARM9 (o custo da instrução que o liga) para cada par origem>destino
(main, main2, wram, vram, pal, oam, io_dst, io_src, slot, sram), tamanho (2 ou 4 bytes) e contagem; EXTRA = bits de DMAxCNT (0x00800000 origem decrescente, 0x01000000 fixa,
0x00200000 destino decrescente, 0x00400000 fixo). Ex.: mk_dma.py /tmp/d.nds 'main>wram,wram>wram' 2,4 1,2,16 && runrom.py /tmp/d.nds"""
import sys, json, os
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from dsexp import *
REG={"main":0x02200000,"main2":0x02300000,"wram":0x03004000,"vram":0x06800000,"pal":0x05000000,"oam":0x07000000,"io_dst":0x04000400,"io_src":0x04000130,"slot":0x08000000,"sram":0x0A000000}
def vram_on(a):
    a.const(0,0x04000240); a.mov(1,0x80); a.strb(1,0,0)
pairs=[tuple(p.split('>')) for p in sys.argv[2].split(',')]
sizes=[int(x) for x in sys.argv[3].split(',')]
ns=[int(x) for x in sys.argv[4].split(',')]
ctlextra=int(sys.argv[5],0) if len(sys.argv)>5 else 0
exps=[];names=[]
for (s,d) in pairs:
    for size in sizes:
        for n in ns:
            ctl=0x80000000|((1<<26) if size==4 else 0)|n|ctlextra
            def prep(a, s=s, d=d):
                vram_on(a)
                a.const(0,0x040000B0); a.const(1,REG[s]); a.str(1,0,0); a.const(1,REG[d]); a.str(1,0,4)
            exps.append((0x00000000,1,lambda a: a.str(5,4,0),{4:0x040000B8,5:ctl},prep)); names.append((s,d,size,n))
open(sys.argv[1],'wb').write(build(exps)); json.dump(names,open(sys.argv[1]+'.names','w'))
