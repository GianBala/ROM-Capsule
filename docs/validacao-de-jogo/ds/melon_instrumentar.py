#!/usr/bin/env python3
"""melon_instrumentar.py MELON_SRC SAIDA [--gx]

Gera, numa pasta de trabalho FORA do clone do melonDS, cópias instrumentadas de dois arquivos dele para as estratégias E1/E2 (docs/validacao-de-jogo/README.md):

  NDS_instr.cpp    o NDS.cpp com um registro de cada leitura e escrita de E/S (ARM9IORead8/16/32, ARM7IORead8/16/32 e os IOWrite), no formato de iot_melon.h,
                   igual ao de systems/nds/src/iotrace.c do nosso motor (POKE_IOTRACE=audit|ARQ ou trace|ARQ|F0|F1|FAIXAS);
  GPU3D_instr.cpp  o GPU3D.cpp com o contador de VBlanks (g_dbg_fr, que o iot_melon.h usa como número do quadro) e, com DBG_CMDF=F0:F1, o registro de cada
                   entrada que o motor de geometria retira da FIFO ("E cmd param") e das leituras de 0x620..0x6A3, como se usou para achar o G6.

O clone é só leitura: os originais não são alterados, e os arquivos gerados contêm código do melonDS (GPL-3.0) e NÃO devem ir para o repositório.
Compile com build_oracle_instr.sh (liga os dois objetos antes do libcore.a, que então deixa de usar os originais)."""
import os, re, shutil, sys

if len(sys.argv) < 3:
    sys.exit(__doc__)
src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
aqui = os.path.dirname(os.path.abspath(__file__))
shutil.copy(os.path.join(aqui, "iot_melon.h"), os.path.join(out, "iot_melon.h"))


def ler(nome):
    return open(os.path.join(src, "src", nome), encoding="utf-8").read()


def corpo(s, ini, fim):
    """o texto da função que começa em `ini` e vai até `fim` (a próxima função)"""
    i = s.index(ini)
    j = s.index(fim, i + 1)
    return i, j


# ---- NDS.cpp: E/S ----
s = ler("NDS.cpp")
leituras = [("u8 NDS::ARM9IORead8(u32 addr)", "u16 NDS::ARM9IORead16(u32 addr)", 0, 1),
            ("u16 NDS::ARM9IORead16(u32 addr)", "u32 NDS::ARM9IORead32(u32 addr)", 0, 2),
            ("u32 NDS::ARM9IORead32(u32 addr)", "void NDS::ARM9IOWrite8(u32 addr, u8 val)", 0, 4),
            ("u8 NDS::ARM7IORead8(u32 addr)", "u16 NDS::ARM7IORead16(u32 addr)", 1, 1),
            ("u16 NDS::ARM7IORead16(u32 addr)", "u32 NDS::ARM7IORead32(u32 addr)", 1, 2),
            ("u32 NDS::ARM7IORead32(u32 addr)", "void NDS::ARM7IOWrite8(u32 addr, u8 val)", 1, 4)]
for ini, fim, cpu, tam in leituras:
    i, j = corpo(s, ini, fim)
    c = s[i:j]
    pc = "ARM9.R[15]" if cpu == 0 else "ARM7.R[15]"
    c = re.sub(r"return ([^;\n]+);", lambda m: "return iot::rd(%d, addr, %d, %s, (%s)(%s));" % (cpu, tam, pc, {1: "u8", 2: "u16", 4: "u32"}[tam], m.group(1)), c)
    s = s[:i] + c + s[j:]
escritas = [("void NDS::ARM9IOWrite8(u32 addr, u8 val)", 0, 1, "u8"), ("void NDS::ARM9IOWrite16(u32 addr, u16 val)", 0, 2, "u16"), ("void NDS::ARM9IOWrite32(u32 addr, u32 val)", 0, 4, "u32"),
            ("void NDS::ARM7IOWrite8(u32 addr, u8 val)", 1, 1, "u8"), ("void NDS::ARM7IOWrite16(u32 addr, u16 val)", 1, 2, "u16"), ("void NDS::ARM7IOWrite32(u32 addr, u32 val)", 1, 4, "u32")]
for cab, cpu, tam, _ in escritas:
    i = s.index(cab)
    k = s.index("{", i) + 1
    pc = "ARM9.R[15]" if cpu == 0 else "ARM7.R[15]"
    s = s[:k] + "\n    iot::io(%d, 1, addr, %d, (uint32_t)val, %s);" % (cpu, tam, pc) + s[k:]
i = s.index("#include")
s = s[:i] + '#include "iot_melon.h"\n' + s[i:]
open(os.path.join(out, "NDS_instr.cpp"), "w", encoding="utf-8").write(s)

# ---- GPU3D.cpp: contador de quadros e fluxo de comandos ----
g = ler("GPU3D.cpp")
a = "    CmdFIFOEntry entry = CmdFIFORead();\n\n    //printf(\"FIFO: processing"
assert a in g, "GPU3D.cpp mudou: ancora do ExecuteCommand"
g = g.replace(a, "    CmdFIFOEntry entry = CmdFIFORead();\n    if (g_dbg_on && g_dbg_fr >= g_dbg_f0 && g_dbg_fr <= g_dbg_f1) fprintf(stderr, \"E %02X %08X %lld\\n\", entry.Command, entry.Param, (long long)(NDS.ARM9Timestamp >> NDS.ARM9ClockShift));\n\n    //printf(\"FIFO: processing", 1)
b = "void GPU3D::VBlank() noexcept\n{\n"
assert b in g, "GPU3D.cpp mudou: ancora do VBlank"
g = g.replace(b, b + "    g_dbg_fr++; if (g_dbg_on && g_dbg_fr >= g_dbg_f0 && g_dbg_fr <= g_dbg_f1) fprintf(stderr, \"VB %d\\n\", g_dbg_fr);\n", 1)
# custo por comando: depois de cada ExecuteCommand dentro do Run, CycleCount é o que sobrou a cumprir
g = g.replace("            ExecuteCommand();\n        }\n    }\n\n    if (CycleCount <= 0 && CmdPIPE.IsEmpty())", "            ExecuteCommand();\n            if (g_cost_on) fprintf(stderr, \"C %02X %d\\n\", g_last_cmd, (int)CycleCount);\n        }\n    }\n\n    if (CycleCount <= 0 && CmdPIPE.IsEmpty())", 1)
g = g.replace("    CmdFIFOEntry entry = CmdFIFORead();\n    if (g_dbg_on", "    CmdFIFOEntry entry = CmdFIFORead();\n    g_last_cmd = entry.Command;\n    if (g_dbg_on", 1)
i0 = g.index("u32 GPU3D::Read32(u32 addr) noexcept")
i1 = g.index("void GPU3D::Write8(u32 addr, u8 val) noexcept")
g = g[:i0] + re.sub(r"return ([^;\n]+);", r"return DBGR(addr, \1);", g[i0:i1]) + g[i1:]
hdr = ("#include <stdio.h>\n#include <stdlib.h>\n"
       "int g_last_cmd = 0; static int g_cost_on = (getenv(\"DBG_COST\") != nullptr);\n"
       "int g_dbg_fr = 0, g_dbg_f0 = 0, g_dbg_f1 = 0; static int g_dbg_on = (getenv(\"DBG_CMDF\") ? (sscanf(getenv(\"DBG_CMDF\"), \"%d:%d\", &g_dbg_f0, &g_dbg_f1), 1) : 0);\n"
       "static inline unsigned DBGR(unsigned addr, unsigned v) { if (g_dbg_on && g_dbg_fr >= g_dbg_f0 && g_dbg_fr <= g_dbg_f1 && addr >= 0x04000620 && addr < 0x040006A4) fprintf(stderr, \"R %04X %08X\\n\", addr & 0xFFFF, v); return v; }\n")
i = g.index("#include")
g = g[:i] + hdr + g[i:]
open(os.path.join(out, "GPU3D_instr.cpp"), "w", encoding="utf-8").write(g)
print("gerado em", out)
