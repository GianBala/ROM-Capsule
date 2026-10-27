#!/bin/bash
# rstcmp.sh SWI FLAGS SEMENTE SELETOR: RegisterRamReset (SWI 1, FLAGS em r0) ou SoftReset (SWI 0, SELETOR = o byte em 0x03007FFA) no mGBA e no nosso motor, com o mesmo estado sujo;
# imprime o que difere (registradores de E/S "ioXXX:mGBA/nosso", memórias "pal", "oam", "vram", "ewram", "iwram", "iwtop", registradores) ou IGUAL. Leituras de E/S que diferem sempre (io002, io004, io120..io158)
# são máscaras de leitura que já diferem sem reset nenhum (a porta serial e os bits sem uso), não do reset. Precisa de SCR (com bin/idle.gba) e dos executores de build.sh em $BIN (padrão: a pasta deste script).
BIN=${BIN:-$(dirname $0)}; SCR=${SCR:?defina SCR}; O=${OUT:-/tmp/rstcmp_out}; mkdir -p $O
$BIN/rst_gba_mgba $SCR/bin/idle.gba $1 $2 $3 $4 $O > /dev/null 2>&1
$BIN/rst_gba_ours $SCR/bin/idle.gba $1 $2 $3 $4 $O > /dev/null 2>&1
python3 - "$O" <<'PY'
import sys
O=sys.argv[1]
def load(p):
    d={}
    for l in open(p):
        k,*v=l.split()
        if k=="io": d["io"+v[0]]=v[1]
        else: d[k]=v[0]
    return d
m=load(O+"/m.txt"); o=load(O+"/o.txt")
for k in ("pc","r15"): m[k]="%08X"%((int(m[k],16)-4)&0xFFFFFFFF)   # o pc do mGBA já vem com o pipeline (+4)
diff=[(k,m[k],o.get(k)) for k in m if m[k]!=o.get(k)]
print(" ".join(f"{k}:{a}/{b}" for k,a,b in diff) or "IGUAL")
PY
