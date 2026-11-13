#!/usr/bin/env python3
"""Grupo do jogador num save da primeira geração (Red, Blue, Yellow): contagem em 0x2F2C, lista de espécies em 0x2F2D, 6 estruturas de 44 bytes a partir de 0x2F34,
nomes dos treinadores originais em 0x303C e apelidos em 0x307E (11 bytes cada).
Uso: party1.py SAVE                         lista espécie, vida, ID do treinador original e nível
     party1.py --capsula A0 A ESPECIE ID         Time Capsule: A (primeira geração) perdeu o 1º Pokémon e recebeu no fim o convertido (ESPECIE e ID em hexadecimal)
     party1.py --confere A0 A B0 B [SA SB]  confere uma troca entre os saves A e B (0 = antes): o Pokémon da posição SA de A (padrão 1) e o da posição SB de B (padrão 1) saem
                                            do grupo (os de baixo sobem) e cada um chega ao FIM do grupo do outro, com a estrutura, o nome do treinador e o apelido iguais
                                            (a primeira geração põe o recebido na última posição)."""
import sys


def le(caminho):
    d = open(caminho, "rb").read()
    n = d[0x2F2C]
    out = []
    for i in range(min(n, 6)):
        o = 0x2F34 + 44 * i
        out.append(dict(estrutura=bytes(d[o:o + 44]), ot=bytes(d[0x303C + 11 * i:0x303C + 11 * i + 11]), apelido=bytes(d[0x307E + 11 * i:0x307E + 11 * i + 11])))
    return d, out


def mostra(caminho):
    d, g = le(caminho)
    print("%s: %d Pokémon, lista %s" % (caminho, d[0x2F2C], " ".join("%02X" % x for x in d[0x2F2D:0x2F2D + d[0x2F2C]])))
    for i, m in enumerate(g):
        e = m["estrutura"]
        print("  %d: espécie %02X  vida %d  ID %02X%02X  nível %d" % (i + 1, e[0], e[1] << 8 | e[2], e[12], e[13], e[33]))


def capsula(a0, a, especie, id_):
    """Time Capsule: o save A (primeira geração) perdeu o 1º Pokémon e recebeu no fim um da segunda geração convertido (espécie e ID do treinador esperados)."""
    da0, ga0 = le(a0); da, ga = le(a)
    sem = ga0[1:]
    novo = ga[-1]["estrutura"] if ga else b""
    ok = len(ga) == len(ga0) and ga[:-1] == sem and novo[0] == especie and (novo[12] << 8 | novo[13]) == id_
    ok = ok and da[0x2F2D:0x2F2D + len(ga)] == bytes(m["estrutura"][0] for m in ga) and ga0[0]["estrutura"][0] != especie
    print("A: espécie %02X saiu e chegou %02X (ID %04X, golpes %s)" % (ga0[0]["estrutura"][0], novo[0], novo[12] << 8 | novo[13], list(novo[8:12])))
    print("CAPSULA CONFERIDA" if ok else "CAPSULA NÃO CONFERE")
    return 0 if ok else 1


def confere(a0, a, b0, b, sa, sb):
    da0, ga0 = le(a0); da, ga = le(a); db0, gb0 = le(b0); db, gb = le(b)
    sem = lambda g, k: [m for i, m in enumerate(g) if i != k - 1]
    ok = len(ga) == len(ga0) and len(gb) == len(gb0)
    ok = ok and ga[:-1] == sem(ga0, sa) and gb[:-1] == sem(gb0, sb)
    ok = ok and ga[-1] == gb0[sb - 1] and gb[-1] == ga0[sa - 1]
    ok = ok and da[0x2F2D:0x2F2D + len(ga)] == bytes(m["estrutura"][0] for m in ga) and db[0x2F2D:0x2F2D + len(gb)] == bytes(m["estrutura"][0] for m in gb)
    print("A: espécie %02X (ID %02X%02X) saiu e chegou %02X (ID %02X%02X)" % (ga0[sa - 1]["estrutura"][0], ga0[sa - 1]["estrutura"][12], ga0[sa - 1]["estrutura"][13], ga[-1]["estrutura"][0], ga[-1]["estrutura"][12], ga[-1]["estrutura"][13]))
    print("B: espécie %02X (ID %02X%02X) saiu e chegou %02X (ID %02X%02X)" % (gb0[sb - 1]["estrutura"][0], gb0[sb - 1]["estrutura"][12], gb0[sb - 1]["estrutura"][13], gb[-1]["estrutura"][0], gb[-1]["estrutura"][12], gb[-1]["estrutura"][13]))
    print("TROCA CONFERIDA" if ok else "TROCA NÃO CONFERE")
    return 0 if ok else 1


if __name__ == "__main__":
    if len(sys.argv) == 6 and sys.argv[1] == "--capsula":
        sys.exit(capsula(sys.argv[2], sys.argv[3], int(sys.argv[4], 16), int(sys.argv[5], 16)))
    elif len(sys.argv) >= 6 and sys.argv[1] == "--confere":
        sys.exit(confere(*sys.argv[2:6], int(sys.argv[6]) if len(sys.argv) > 6 else 1, int(sys.argv[7]) if len(sys.argv) > 7 else 1))
    elif len(sys.argv) == 2:
        mostra(sys.argv[1])
    else:
        sys.exit(__doc__)
