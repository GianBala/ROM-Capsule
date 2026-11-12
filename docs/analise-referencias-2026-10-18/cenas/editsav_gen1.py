import sys
# editsav.py ENTRADA SAIDA MAPA Y X [--pokedex]: copia um save do Red/Blue/Yellow (Gen 1) e muda o mapa e as coordenadas (e liga o Pokédex), refazendo a soma de verificação
src, dst, mapa, y, x = sys.argv[1], sys.argv[2], int(sys.argv[3], 0), int(sys.argv[4]), int(sys.argv[5])
b = bytearray(open(src, "rb").read())
b[0x260A] = mapa; b[0x260D] = y; b[0x260E] = x; b[0x260F] = y & 1; b[0x2610] = x & 1
if "--pokedex" in sys.argv:
    b[0x25A3] |= 0x08            # Charmander (nº 4) obtido
    b[0x25B6] |= 0x08            # visto
    b[0x29F4] |= 0x01            # evento 8: recebeu o Pokédex (ordem de pokered/constants/event_constants.asm)
s = 0
for i in range(0x2598, 0x3523): s = (s + b[i]) & 0xFF
b[0x3523] = (~s) & 0xFF
open(dst, "wb").write(b); print("ok, soma", hex(b[0x3523]))
