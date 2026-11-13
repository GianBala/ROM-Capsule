#!/usr/bin/env python3
"""Confere a integridade de um save pelas somas de verificação do próprio jogo.
Uso: validar_save.py TIPO ARQUIVO   (TIPO: gen1 = Red/Blue/Yellow; gen2gs = Gold/Silver; gen2c = Crystal; gen3 = Ruby/Sapphire/Emerald/FireRed/LeafGreen)
Imprime OK ou o que está errado; saída 0 se o save serve (na terceira geração basta uma das duas cópias estar inteira e com o contador de salvamentos mais alto entre as válidas)."""
import struct
import sys

SECOES = [3884, 3968, 3968, 3968, 3848, 3968, 3968, 3968, 3968, 3968, 3968, 3968, 3968, 2000]  # bytes de dados de cada setor da terceira geração, pelo id


def gen1(d):
    soma = sum(d[0x2598:0x3523]) & 0xFF
    esperado = (~soma) & 0xFF
    return d[0x3523] == esperado, "soma %02X, guardada %02X" % (esperado, d[0x3523])


def gen2(d, a, b, c):
    s = sum(d[a:b]) & 0xFFFF
    g = d[c] | d[c + 1] << 8
    return s == g, "soma %04X, guardada %04X" % (s, g)


def gen3(d):
    cops = []
    for k in range(2):
        base = k * 0xE000
        ok, ids, cont = True, set(), 0
        for i in range(14):
            o = base + i * 0x1000
            sid, chk, sig, c = struct.unpack_from("<HHII", d, o + 0xFF4)
            if sig != 0x08012025 or sid >= 14:
                ok = False
                continue
            ids.add(sid)
            n = SECOES[sid]
            soma = sum(struct.unpack_from("<%dI" % (n // 4), d, o)) & 0xFFFFFFFF
            if (((soma >> 16) + soma) & 0xFFFF) != chk:
                ok = False
            cont = max(cont, c)
        cops.append((ok and len(ids) == 14, cont))
    desc = "cópias (inteira, contador): %s" % cops
    return any(o for o, _ in cops), desc


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    t, p = sys.argv[1], sys.argv[2]
    d = open(p, "rb").read()
    if t == "gen1":
        ok, m = gen1(d)
    elif t == "gen2gs":
        ok, m = gen2(d, 0x2009, 0x2D69, 0x2D69)
    elif t == "gen2c":
        ok, m = gen2(d, 0x2009, 0x2B83, 0x2D0D)
    elif t == "gen3":
        ok, m = gen3(d)
    else:
        sys.exit(__doc__)
    print("%s: %s (%s)" % (p, "OK" if ok else "CORROMPIDO", m))
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
