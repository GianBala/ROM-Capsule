#!/usr/bin/env python3
"""Fabrica uma CÓPIA de um save de geração 4 (Diamond, Pearl, Platinum, HeartGold, SoulSilver) com um membro da equipe trocado, para ter Ovos DIFERENTES nos testes de grupo (Spin Trade de 4, U2).
Ferramenta de TESTE, código nosso, sobre o que o `save45.py` já confere contra saves de verdade (Pokémon achados por validade; blocos com rodapé e CRC16-CCITT); nunca altera o arquivo de origem.

Uso:
  save4_ovo.py --lista SAVE                                    a equipe do espelho atual (posição, espécie, PID, se é Ovo, treinador)
  save4_ovo.py ORIGEM DESTINO [--slot N] [--pid HEX] [--tid N --sid N] [--ot NOME]
      --slot   qual membro da equipe (0 a 5; padrão: o último)
      --pid    o novo PID (padrão: um sorteado, que não repete nenhum Pokémon do save)
      --tid/--sid  o novo número do treinador original; --ot o nome do treinador original (letras, números e espaço, até 7)
O que muda no Pokémon: o PID (o trecho de batalha é decifrado com o PID antigo e cifrado com o novo), o TID/SID e o nome do treinador original, se pedidos; a soma do Pokémon e o CRC do bloco geral são refeitos.
O contador do bloco e o outro espelho ficam como estavam: o jogo usa o espelho de contador maior, que é o editado. A prova de que o jogo aceitou é abrir a cópia (o Continue e a equipe)."""
import os, random, struct, sys

D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import save45 as S


def u16(b, o): return b[o] | b[o + 1] << 8


def abrir(rec):
    """O Pokémon de 136 bytes decifrado: (pid, bytes 4-5, {'A'..'D': bytearray(32)}, ordem)."""
    pid = struct.unpack_from("<I", rec, 0)[0]
    chk = u16(rec, 6)
    seed, words = chk, []
    for i in range(8, 136, 2):
        seed = (seed * 0x41C64E6D + 0x6073) & 0xFFFFFFFF
        words.append(u16(rec, i) ^ (seed >> 16))
    assert sum(words) & 0xFFFF == chk, "o Pokémon não fecha a própria soma"
    data = b"".join(w.to_bytes(2, "little") for w in words)
    ordem = S.SHUFFLE[((pid >> 13) & 31) % 24]
    blk = {L: bytearray(data[32 * ordem.index(L):32 * ordem.index(L) + 32]) for L in "ABCD"}
    return pid, bytes(rec[4:6]), blk, ordem


def fechar(pid, meio, blk):
    """O contrário: embaralha pelo PID, soma e cifra; devolve os 136 bytes."""
    ordem = S.SHUFFLE[((pid >> 13) & 31) % 24]
    guardado = b"".join(bytes(blk[ordem[k]]) for k in range(4))
    words = [u16(guardado, i) for i in range(0, 128, 2)]
    chk = sum(words) & 0xFFFF
    seed, out = chk, bytearray()
    for w in words:
        seed = (seed * 0x41C64E6D + 0x6073) & 0xFFFFFFFF
        out += ((w ^ (seed >> 16)) & 0xFFFF).to_bytes(2, "little")
    return struct.pack("<I", pid) + meio + struct.pack("<H", chk) + bytes(out)


def xor_pid(trecho, pid):
    """O trecho de batalha (depois dos 136 bytes): cifra e decifra são a mesma conta, semeada com o PID."""
    seed, out = pid, bytearray()
    for i in range(0, len(trecho), 2):
        seed = (seed * 0x41C64E6D + 0x6073) & 0xFFFFFFFF
        out += ((u16(trecho, i) ^ (seed >> 16)) & 0xFFFF).to_bytes(2, "little")
    return bytes(out)


def texto4(s):
    """Texto de 16 bits da geração 4 (letras, números e espaço); 16 bytes com o terminador 0xFFFF."""
    out = []
    for ch in s[:7]:
        if ch.isdigit(): c = 0x0121 + int(ch)
        elif "A" <= ch <= "Z": c = 0x012B + ord(ch) - 65
        elif "a" <= ch <= "z": c = 0x0145 + ord(ch) - 97
        elif ch == " ": c = 0x01DE
        else: raise SystemExit(f"letra sem tabela: {ch!r}")
        out.append(c)
    out.append(0xFFFF)
    out += [0xFFFF] * (8 - len(out))
    return b"".join(c.to_bytes(2, "little") for c in out)[:16]


def geral_atual(d):
    meia = S.current_half(d)
    for b in S.blocks(d):
        if b["half"] == meia and b["id"] == 0 and b["calc"] == b["stored"]:
            return b
    raise SystemExit("não achei o bloco geral válido do espelho atual")


def equipe(d):
    """[(posição, dict)] da equipe: os Pokémon válidos de 236 bytes em sequência a partir do primeiro do bloco geral."""
    g = geral_atual(d)
    achados = S.scan(d, 493, g["start"], g["start"] + g["size"])
    if not achados: return g, []
    ini = achados[0][0]
    eq = []
    for pos, r in achados:
        if pos == ini + 0xEC * len(eq): eq.append((pos, r))
        elif eq: break
    return g, eq[:6]


def eh_ovo(rec):
    _, _, blk, _ = abrir(rec)
    return bool(struct.unpack_from("<I", blk["B"], 0x10)[0] >> 30 & 1)


def lista(path):
    d = bytearray(open(path, "rb").read())
    g, eq = equipe(d)
    print(f"{os.path.basename(path)}: bloco geral em {g['start']:06X} (tamanho {g['size']:X}, contador {g['counter']}); equipe de {len(eq)}")
    for i, (pos, r) in enumerate(eq):
        print(f"  slot {i} em {pos:06X}: espécie {r['species']:3d} PID {r['pid']:08X} TID {r['tid']} SID {r['sid']} {'OVO' if eh_ovo(d[pos:pos + 136]) else 'pokémon'} apelido {S.gen4_text(r['nick'])!r} treinador {S.gen4_text(r['ot'])!r}")


def editar(origem, destino, slot=None, pid=None, tid=None, sid=None, ot=None):
    if os.path.abspath(origem) == os.path.abspath(destino): raise SystemExit("recuso: o destino é o próprio arquivo de origem")
    d = bytearray(open(origem, "rb").read())
    if len(d) != 0x80000: raise SystemExit("recuso: o save não tem 512 KiB")
    g, eq = equipe(d)
    if not eq: raise SystemExit("não achei a equipe")
    i = len(eq) - 1 if slot is None else slot
    pos, r = eq[i]
    rec = bytearray(d[pos:pos + 0xEC])
    pid0, meio, blk, _ = abrir(rec[:136])
    batalha = xor_pid(bytes(rec[0x88:0xEC]), pid0)
    todos = {x["pid"] for _, x in S.scan(d, 493)}
    if pid is None:
        rng = random.Random(0xE60 + (r["pid"] & 0xFFFF))
        while True:
            pid = rng.getrandbits(32)
            if pid not in todos and pid != 0: break
    if tid is not None: struct.pack_into("<H", blk["A"], 4, tid)
    if sid is not None: struct.pack_into("<H", blk["A"], 6, sid)
    if ot is not None: blk["D"][0:16] = texto4(ot)
    novo = fechar(pid, meio, blk) + xor_pid(batalha, pid)
    d[pos:pos + 0xEC] = novo
    # o CRC do bloco geral (o rodapé é de 16 bytes no HeartGold e no SoulSilver, de 20 no Diamond, Pearl e Platinum: vale o que fechava antes)
    ini, tam = g["start"], g["size"]
    antigo = bytes(open(origem, "rb").read())
    rod = 0x10 if S.crc16_ccitt(antigo[ini:ini + tam - 0x10]) == g["stored"] else 0x14
    assert S.crc16_ccitt(antigo[ini:ini + tam - rod]) == g["stored"], "o CRC antigo do bloco geral não fechou"
    struct.pack_into("<H", d, ini + tam - 2, S.crc16_ccitt(bytes(d[ini:ini + tam - rod])))
    open(destino, "wb").write(bytes(d))
    # confere o que gravou: o bloco fecha e o Pokémon decifra com o PID novo
    d2 = open(destino, "rb").read()
    g2 = geral_atual(bytearray(d2))
    r2 = S.decode_pkm(d2[pos:pos + 136])
    assert g2["start"] == ini and r2 and r2["pid"] == pid, "o save editado não conferiu"
    print(f"{os.path.basename(origem)} -> {os.path.basename(destino)}: slot {i} em {pos:06X}, PID {r['pid']:08X} -> {pid:08X}, TID/SID {r['tid']}/{r['sid']} -> {r2['tid']}/{r2['sid']}, treinador {S.gen4_text(r['ot'])!r} -> {S.gen4_text(r2['ot'])!r}; bloco geral fecha")


def main(a):
    if len(a) == 2 and a[0] == "--lista": lista(a[1]); return 0
    if len(a) < 2: print(__doc__); return 2
    opt = {"slot": None, "pid": None, "tid": None, "sid": None, "ot": None}
    i = 2
    while i < len(a):
        k = a[i].lstrip("-")
        if k not in opt or i + 1 >= len(a): print("opção desconhecida:", a[i]); return 2
        opt[k] = a[i + 1] if k == "ot" else int(a[i + 1], 16 if k == "pid" else 0)
        i += 2
    editar(a[0], a[1], opt["slot"], opt["pid"], opt["tid"], opt["sid"], opt["ot"])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
