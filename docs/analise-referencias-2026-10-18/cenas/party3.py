#!/usr/bin/env python3
"""Grupo do jogador num save da terceira geração (Flash de 128 KiB: duas cópias de 14 setores de 4 KiB, vale a de contador maior).
Uso: party3.py SAVE [rse|frlg]                      lista os Pokémon (espécie, apelido, treinador original, PID, nível)
     party3.py --confere A0 A B0 B [rse|frlg|TIPO_A,TIPO_B] [SA SB]  confere uma troca entre os saves A e B (0 = antes, sem 0 = depois): o Pokémon da posição SA de A
                                                    (padrão 6) tem de estar na posição SB de B (padrão 2) e vice-versa, com o resto igual.
A espécie fica no bloco "G" dos 48 bytes criptografados do Pokémon (chave = PID xor ID do treinador; a ordem dos 4 blocos vem de PID mod 24)."""
import struct, sys

ORD = ["GAEM", "GAME", "GEAM", "GEMA", "GMAE", "GMEA", "AGEM", "AGME", "AEGM", "AEMG", "AMGE", "AMEG",
       "EGAM", "EGMA", "EAGM", "EAMG", "EMGA", "EMAG", "MGAE", "MGEA", "MAGE", "MAEG", "MEGA", "MEAG"]
CH = {0x00: " ", 0xAB: "!", 0xAD: "."}
CH.update({0xBB + i: c for i, c in enumerate("ABCDEFGHIJKLMNOPQRSTUVWXYZ")})
CH.update({0xD5 + i: c for i, c in enumerate("abcdefghijklmnopqrstuvwxyz")})
CH.update({0xA1 + i: c for i, c in enumerate("0123456789")})


def texto(b):
    s = ""
    for x in b:
        if x == 0xFF:
            break
        s += CH.get(x, "?")
    return s


def grupo(caminho, tipo="rse"):
    d = open(caminho, "rb").read()
    melhor = None
    for slot in (0, 1):
        base = slot * 0xE000
        setores, contador = {}, 0
        for k in range(14):
            o = base + k * 0x1000
            sid, = struct.unpack_from("<H", d, o + 0xFF4)
            sig, = struct.unpack_from("<I", d, o + 0xFF8)
            c, = struct.unpack_from("<I", d, o + 0xFFC)
            if sig == 0x08012025:
                setores[sid], contador = o, c
        if setores and (melhor is None or contador > melhor[0]):
            melhor = (contador, setores, slot)
    if melhor is None:
        sys.exit("%s: sem setores de save da terceira geração" % caminho)
    contador, setores, slot = melhor
    desloc = 0x234 if tipo == "rse" else 0x34
    n, = struct.unpack_from("<I", d, setores[1] + desloc)
    out = []
    for i in range(min(n, 6)):
        p = setores[1] + desloc + 4 + i * 100
        pid, otid = struct.unpack_from("<II", d, p)
        bruto = bytearray(d[p + 32:p + 80])
        for q in range(0, 48, 4):
            w, = struct.unpack_from("<I", bruto, q)
            struct.pack_into("<I", bruto, q, w ^ pid ^ otid)
        especie, = struct.unpack_from("<H", bruto, ORD[pid % 24].index("G") * 12)
        out.append(dict(pos=i + 1, especie=especie, apelido=texto(d[p + 8:p + 18]), ot=texto(d[p + 20:p + 27]), tid=otid & 0xFFFF, pid=pid, nivel=d[p + 84]))
    return slot, contador, out


def mostra(caminho, tipo):
    slot, contador, g = grupo(caminho, tipo)
    print("%s: cópia %d, contador %d, %d Pokémon" % (caminho, slot, contador, len(g)))
    for m in g:
        print("  %d: espécie %3d  %-10s OT %-8s treinador %05d  pid %08X  nível %d" % (m["pos"], m["especie"], m["apelido"], m["ot"], m["tid"], m["pid"], m["nivel"]))


def confere(a0, a, b0, b, tipo, sa, sb):
    ta, tb = (tipo.split(",") + [tipo])[:2] if "," in tipo else (tipo, tipo)
    ga0, gb0 = grupo(a0, ta)[2], grupo(b0, tb)[2]
    ga, gb = grupo(a, ta)[2], grupo(b, tb)[2]
    ok = len(ga) == len(ga0) and len(gb) == len(gb0)
    chave = lambda m: (m["pid"], m["tid"], m["especie"])
    ok = ok and chave(ga[sa - 1]) == chave(gb0[sb - 1]) and chave(gb[sb - 1]) == chave(ga0[sa - 1])
    ok = ok and all(chave(ga[i]) == chave(ga0[i]) for i in range(len(ga0)) if i != sa - 1)
    ok = ok and all(chave(gb[i]) == chave(gb0[i]) for i in range(len(gb0)) if i != sb - 1)
    print("A: posição %d era espécie %d (pid %08X), agora espécie %d (pid %08X)" % (sa, ga0[sa - 1]["especie"], ga0[sa - 1]["pid"], ga[sa - 1]["especie"], ga[sa - 1]["pid"]))
    print("B: posição %d era espécie %d (pid %08X), agora espécie %d (pid %08X)" % (sb, gb0[sb - 1]["especie"], gb0[sb - 1]["pid"], gb[sb - 1]["especie"], gb[sb - 1]["pid"]))
    print("TROCA CONFERIDA" if ok else "TROCA NÃO CONFERE")
    return 0 if ok else 1


if __name__ == "__main__":
    if len(sys.argv) >= 6 and sys.argv[1] == "--confere":
        tipo = sys.argv[6] if len(sys.argv) > 6 else "rse"
        sa = int(sys.argv[7]) if len(sys.argv) > 7 else 6
        sb = int(sys.argv[8]) if len(sys.argv) > 8 else 2
        sys.exit(confere(*sys.argv[2:6], tipo, sa, sb))
    elif len(sys.argv) >= 2:
        mostra(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "rse")
    else:
        sys.exit(__doc__)
