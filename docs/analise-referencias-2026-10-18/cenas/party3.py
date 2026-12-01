#!/usr/bin/env python3
"""Grupo do jogador num save da terceira geração (Flash de 128 KiB: duas cópias de 14 setores de 4 KiB, vale a de contador maior).
Uso: party3.py SAVE [rse|frlg]                      lista os Pokémon (espécie, apelido, treinador original, PID, nível)
     party3.py --confere A0 A B0 B [rse|frlg|TIPO_A,TIPO_B] [SA SB]  confere uma troca entre os saves A e B (0 = antes, sem 0 = depois): o Pokémon da posição SA de A
                                                    (padrão 6) tem de estar na posição SB de B (padrão 2) e vice-versa, com o resto igual.
     party3.py --caixas SAVE                            os Pokémon das 14 caixas do PC (Pal Park, F5 do plano): caixa, posição, espécie nacional, treinador, PID, e quais o Pal Park
                                                    aceitaria (nem ovo nem golpe de HM); com --lista mostra um por linha, sem ela só o resumo.
     party3.py --pal-park ANTES DEPOIS                  confere uma migração: quantos Pokémon das caixas saíram do save do GBA, e quais (por PID e espécie).
     party3.py --integro SAVE                           confere as somas de verificação dos 14 setores de cada uma das duas cópias do save (a prova de que a Flash gravada pelo motor está íntegra).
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


HM3 = {15: "Cut", 19: "Fly", 57: "Surf", 70: "Strength", 127: "Waterfall", 148: "Flash", 249: "Rock Smash", 291: "Dive"}   # golpes de HM da terceira geração (o Pal Park recusa quem os sabe)


def nacional(i):
    """número da espécie na ordem nacional: a numeração interna da geração 3 pula 252 a 276; 0 = inválido"""
    return i if 1 <= i <= 251 else (i - 25 if 277 <= i <= 411 else 0)


def _vigente(d):
    """(contador, {id do setor: deslocamento}, cópia) da cópia do save que vale (a de contador maior)"""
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
    return melhor


def caixas(caminho):
    """os Pokémon das caixas do PC: o buffer do PC são os setores 5 a 13 (3.968 bytes cada, o último com 2.000) em seguida; 4 bytes da caixa atual, 14 caixas x 30 posições x 80 bytes"""
    d = open(caminho, "rb").read()
    v = _vigente(d)
    if v is None or any(k not in v[1] for k in range(5, 14)):
        sys.exit("%s: sem os setores do PC (5 a 13)" % caminho)
    contador, setores, slot = v
    pc = b"".join(d[setores[k]:setores[k] + (0xF80 if k < 13 else 0x7D0)] for k in range(5, 14))
    out = []
    for cx in range(14):
        for pos in range(30):
            o = 4 + (cx * 30 + pos) * 80
            reg = pc[o:o + 80]
            pid, otid = struct.unpack_from("<II", reg, 0)
            if pid == 0 and otid == 0:
                continue
            bruto = bytearray(reg[32:80])
            for q in range(0, 48, 4):
                w, = struct.unpack_from("<I", bruto, q)
                struct.pack_into("<I", bruto, q, w ^ pid ^ otid)
            soma = sum(struct.unpack_from("<24H", bruto, 0)) & 0xFFFF
            guardada, = struct.unpack_from("<H", reg, 28)
            ordem = ORD[pid % 24]
            especie, = struct.unpack_from("<H", bruto, ordem.index("G") * 12)
            golpes = struct.unpack_from("<4H", bruto, ordem.index("A") * 12)
            ovo = bool(struct.unpack_from("<I", bruto, ordem.index("M") * 12 + 4)[0] & (1 << 30))
            hm = [HM3[g] for g in golpes if g in HM3]
            valido = soma == guardada and nacional(especie) > 0
            out.append(dict(caixa=cx + 1, pos=pos + 1, interna=especie, especie=nacional(especie), apelido=texto(reg[8:18]), ot=texto(reg[20:27]), tid=otid & 0xFFFF,
                            pid=pid, ovo=ovo, hm=hm, valido=valido, aceito=valido and not ovo and not hm))
    return slot, contador, out


def mostra_caixas(caminho, lista):
    slot, contador, c = caixas(caminho)
    ok = [m for m in c if m["aceito"]]
    print("%s: cópia %d, contador %d, %d Pokémon nas caixas, %d que o Pal Park aceita (%d ovos, %d com golpe de HM, %d inválidos)" % (
        caminho, slot, contador, len(c), len(ok), sum(m["ovo"] for m in c), sum(bool(m["hm"]) for m in c), sum(not m["valido"] for m in c)))
    if lista:
        for m in c:
            print("  caixa %2d pos %2d: espécie %3d  %-10s OT %-8s treinador %05d  pid %08X%s%s%s" % (m["caixa"], m["pos"], m["especie"], m["apelido"], m["ot"], m["tid"], m["pid"],
                  "  OVO" if m["ovo"] else "", "  HM: " + ",".join(m["hm"]) if m["hm"] else "", "" if m["valido"] else "  INVÁLIDO"))
    return 0


def pal_park(antes, depois):
    """quais Pokémon das caixas saíram do save do GBA entre os dois arquivos (por PID, TID e espécie); o save do DS é conferido pelo save45.py"""
    ca, cd = caixas(antes)[2], caixas(depois)[2]
    chave = lambda m: (m["pid"], m["tid"], m["especie"])
    a, d = {chave(m): m for m in ca}, {chave(m): m for m in cd}
    saiu = [a[k] for k in a if k not in d]
    entrou = [d[k] for k in d if k not in a]
    for m in saiu:
        print("SAIU    caixa %2d pos %2d  espécie %3d  pid %08X  treinador %05d" % (m["caixa"], m["pos"], m["especie"], m["pid"], m["tid"]))
    for m in entrou:
        print("ENTROU  caixa %2d pos %2d  espécie %3d  pid %08X  treinador %05d" % (m["caixa"], m["pos"], m["especie"], m["pid"], m["tid"]))
    print("%d saíram das caixas, %d entraram; %d continuam" % (len(saiu), len(entrou), len(a) - len(saiu)))
    return 0


TAM_SETOR = [3884, 3968, 3968, 3968, 3848] + [3968] * 8 + [2000]   # bytes de dados de cada setor (id 0 a 13); o rodapé de 12 bytes vem depois, em 0xFF4


def integro(caminho):
    """para cada cópia (0 e 1): quantos dos 14 setores têm assinatura 0x08012025 e a soma de verificação certa (soma das palavras de 32 bits dos dados, as duas metades somadas); imprime e devolve 0 se a cópia vigente está toda certa"""
    d = open(caminho, "rb").read()
    v = _vigente(d)
    ruim_vigente = True
    for slot in (0, 1):
        ok = vistos = 0
        contador = None
        for k in range(14):
            o = slot * 0xE000 + k * 0x1000
            sid, chk = struct.unpack_from("<HH", d, o + 0xFF4)
            sig, cont = struct.unpack_from("<II", d, o + 0xFF8)
            if sig != 0x08012025 or sid > 13: continue
            vistos += 1
            contador = cont
            n = TAM_SETOR[sid]
            soma = sum(struct.unpack_from("<%dI" % (n // 4), d, o)) & 0xFFFFFFFF
            if ((soma >> 16) + (soma & 0xFFFF)) & 0xFFFF == chk: ok += 1
        vig = v is not None and v[2] == slot
        print("%s: cópia %d%s: %d setores com assinatura, %d com a soma certa, contador %s" % (caminho.replace("\\", "/").split("/")[-1], slot, " (vigente)" if vig else "", vistos, ok, contador))
        if vig: ruim_vigente = not (vistos == 14 and ok == 14)
    return 1 if ruim_vigente else 0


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
    elif len(sys.argv) >= 3 and sys.argv[1] == "--caixas":
        sys.exit(mostra_caixas(sys.argv[2], "--lista" in sys.argv[3:]))
    elif len(sys.argv) >= 3 and sys.argv[1] == "--integro":
        sys.exit(integro(sys.argv[2]))
    elif len(sys.argv) >= 4 and sys.argv[1] == "--pal-park":
        sys.exit(pal_park(sys.argv[2], sys.argv[3]))
    elif len(sys.argv) >= 2:
        mostra(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "rse")
    else:
        sys.exit(__doc__)
