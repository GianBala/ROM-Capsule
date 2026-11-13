#!/usr/bin/env python3
"""Cópia de um save da segunda geração com um grupo que a Time Capsule aceita, para testar a troca com a primeira geração.
Uso: gen2_tc_save.py ENTRADA SAÍDA gs|c      (gs = Gold e Silver, c = Crystal)
A Time Capsule recusa a entrada se QUALQUER Pokémon do grupo é da segunda geração, sabe um golpe da segunda geração ou segura um item
("Sorry--FERALIGATR..."), e exige pelo menos dois. A cópia fica com dois Pokémon: o Pidgeot do save (golpes trocados para os da primeira geração,
sem item) e uma cópia dele com a espécie 6 (Charizard); a lista de espécies, o apelido e a soma de verificação são refeitos.
Só mexe na CÓPIA que recebe; nunca aponte para o save de verdade do jogador."""
import sys

if len(sys.argv) != 4 or sys.argv[3] not in ("gs", "c"):
    sys.exit(__doc__)
d = bytearray(open(sys.argv[1], "rb").read())
party = 0x288A if sys.argv[3] == "gs" else 0x2865      # contagem do grupo; a lista de espécies vem logo depois
mons, ot, nick = party + 8, party + 8 + 6 * 48, party + 8 + 6 * 48 + 6 * 11
# acha o Pidgeot (espécie 18) no grupo
n = d[party]
idx = next(i for i in range(n) if d[mons + 48 * i] == 18)
m = bytearray(d[mons + 48 * idx:mons + 48 * idx + 48])
m[1] = 0                                               # sem item
m[2:6] = bytes([19, 17, 98, 129])                      # Fly, Wing Attack, Quick Attack, Swift: todos da primeira geração
m[23:27] = bytes([15, 35, 30, 20])                     # PP dos quatro
oname, onick = bytes(d[ot + 11 * idx:ot + 11 * idx + 11]), bytes(d[nick + 11 * idx:nick + 11 * idx + 11])
m2 = bytearray(m); m2[0] = 6                           # Charizard
charizard = bytes([0x82, 0x87, 0x80, 0x91, 0x88, 0x99, 0x80, 0x91, 0x83, 0x50, 0x50])
d[party] = 2
d[party + 1:party + 8] = bytes([18, 6, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF])
d[mons:mons + 48] = m; d[mons + 48:mons + 96] = m2
d[ot:ot + 11] = oname; d[ot + 11:ot + 22] = oname
d[nick:nick + 11] = onick; d[nick + 11:nick + 22] = charizard
a, b, c = (0x2009, 0x2D69, 0x2D69) if sys.argv[3] == "gs" else (0x2009, 0x2B83, 0x2D0D)
s = sum(d[a:b]) & 0xFFFF
d[c], d[c + 1] = s & 0xFF, s >> 8
open(sys.argv[2], "wb").write(d)
print("%s: grupo de 2 (Pidgeot e Charizard), soma %04X em %04X" % (sys.argv[2], s, c))
