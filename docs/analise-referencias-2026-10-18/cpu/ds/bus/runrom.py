#!/usr/bin/env python3
"""runrom.py ROM.nds [QUADROS]: roda a ROM de tempo no melonDS (tim_mel) e no nosso motor com POKE_DS_TIMING=1 (tim_ours) e imprime, por experimento, o valor do melonDS e, entre
parênteses, o nosso quando difere. Cada experimento grava uma palavra (ticks do barramento) em 0x02100000 + 4*i; os nomes vêm de ROM.nds.names (json: [grupo, rótulo, tamanho, n]).
Variável: TIM = pasta com tim_mel e tim_ours (ver ../../../ds/build.sh e a linha de tim_* em ../../README.md)."""
import json, os, struct, subprocess, sys
TIM = os.environ.get("TIM", "./bin")
rom = sys.argv[1]; frames = sys.argv[2] if len(sys.argv) > 2 else "30"
env = dict(os.environ, POKE_DS_TIMING="1")
for t in ("mel", "ours"):
    subprocess.run([f"{TIM}/tim_{t}", rom, f"{rom}.{t}", frames], check=True, env=env)
names = json.load(open(rom + ".names"))
m = struct.unpack("<512I", open(rom + ".mel", "rb").read()); o = struct.unpack("<512I", open(rom + ".ours", "rb").read())
cur = None
for i, nm in enumerate(names):
    key = tuple(nm[:-1])
    if key != cur:
        if cur: print()
        cur = key; print(f"{'>'.join(map(str, key[:2])):26} {key[2] * 8}bit:", end=" ")
    print(f"n{nm[-1]}={m[i]}" + ("" if m[i] == o[i] else f"({o[i]})"), end=" ")
print()
