#!/usr/bin/env python3
"""Monta tests/engine_progs.txt (assembly ARM/Thumb) em tests/engine_progs.h, que o engine_test.c inclui.
Precisa de: pip install keystone-engine. O .h gerado é versionado, então só quem mexer nos programas precisa disto."""
import re, sys
from keystone import Ks, KS_ARCH_ARM, KS_MODE_ARM, KS_MODE_THUMB

import os; os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))  # systems/nds
src = open("tests/engine_progs.txt").read()
progs = []
for m in re.finditer(r"^## (\w+) (arm|thumb) (0x[0-9a-fA-F]+)\n(.*?)(?=^## |\Z)", src, re.M | re.S):
    progs.append((m.group(1), m.group(2), int(m.group(3), 16), m.group(4)))
out = ["/* Gerado por scripts/gen-test-progs.py a partir de tests/engine_progs.txt. Não editar. */", ""]
for name, mode, addr, asm in progs:
    ks = Ks(KS_ARCH_ARM, KS_MODE_ARM if mode == "arm" else KS_MODE_THUMB)
    code, _ = ks.asm(asm, addr)
    if code is None: sys.exit("não montou: " + name)
    code = bytes(code)
    if mode == "arm":
        words = [int.from_bytes(code[i:i + 4], "little") for i in range(0, len(code), 4)]
        body = ", ".join("0x%08X" % w for w in words)
        out.append("/* %s, ARM em 0x%08X:" % (name, addr))
        out += [" *   " + l.strip() for l in asm.strip().split("\n") if l.strip()]
        out.append(" */")
        out.append("static const uint32_t P_%s[] = {%s};" % (name, body))
    else:
        if len(code) % 2: code += b"\0"
        words = [int.from_bytes(code[i:i + 2], "little") for i in range(0, len(code), 2)]
        body = ", ".join("0x%04X" % w for w in words)
        out.append("/* %s, Thumb em 0x%08X:" % (name, addr))
        out += [" *   " + l.strip() for l in asm.strip().split("\n") if l.strip()]
        out.append(" */")
        out.append("static const uint16_t P_%s[] = {%s};" % (name, body))
    out.append("")
open("tests/engine_progs.h", "w").write("\n".join(out))
print("%d programas" % len(progs))
