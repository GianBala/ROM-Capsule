import sys
# implantar_grupo_gen1.py SAVE_ORIGEM QUADRO DESLOC [--especie HH] [--id HHHH] : imprime os argumentos --poke do frames_poke que copiam o primeiro Pokémon do grupo de um save da primeira
# geração (contagem e lista de espécies, 8 bytes, e a ficha de 44 bytes) para a RAM do jogo no quadro QUADRO. DESLOC é o deslocamento dos endereços em relação ao Red (o Yellow: -1).
# --especie troca o índice interno da espécie (B0 Charmander, B1 Squirtle, 99 Bulbasaur) na lista e na ficha; --id troca o ID do treinador original (bytes 12 e 13 da ficha, em hexadecimal).
# Não leva o apelido nem o nome do treinador original: no Yellow esses blocos não ficam no deslocamento do resto (medido: -1 e -2 deixam o nome deslocado), e a troca não precisa deles.
# Serve para dar um Pokémon a um save que ainda não passou do quarto (o Yellow só ganha o Pikachu depois da cena do Oak). Só ferramenta; leia o save, nunca o real.
a = sys.argv[1:]
sv = open(a[0], "rb").read(); fr = int(a[1]); d = int(a[2])
esp = int(a[a.index("--especie") + 1], 16) if "--especie" in a else None
ident = int(a[a.index("--id") + 1], 16) if "--id" in a else None
lista = bytearray(sv[0x2F2C:0x2F2C + 8]); ficha = bytearray(sv[0x2F34:0x2F34 + 44])
if esp is not None: lista[1] = esp; ficha[0] = esp
if ident is not None: ficha[12] = ident >> 8; ficha[13] = ident & 255
out = []
for wa, bloco in ((0xD163, lista), (0xD16B, ficha)):
    for i, v in enumerate(bloco): out.append("--poke %d:%X:%02X" % (fr, wa + d + i, v))
print(" ".join(out))
