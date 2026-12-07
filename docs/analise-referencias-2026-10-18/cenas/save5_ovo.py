#!/usr/bin/env python3
"""Fabrica uma CÓPIA de um save de geração 5 (Black, White, Black 2, White 2) com um membro da equipe virado Ovo, para ter Ovos DIFERENTES nos testes de grupo (Spin da geração 5, U8).
Ferramenta de TESTE, código nosso, sobre o que o `save45.py` e o `save4_ovo.py` já conferem (o Pokémon de 136 bytes é igual ao da geração 4; o trecho de batalha tem 84 bytes e é cifrado com o PID).
O bloco da equipe e a soma dele foram achados NOS SAVES REAIS (ver "O que se achou"); nunca altera o arquivo de origem.

Uso:
  save5_ovo.py --lista SAVE                                  a equipe (posição, espécie, PID, se é Ovo)
  save5_ovo.py ORIGEM DESTINO [--slot N] [--pid HEX] [--tid N --sid N]
      --slot  qual membro da equipe (0 a 5; padrão: o último)   --pid o novo PID (padrão: um sorteado)   --tid/--sid o número do treinador original
O que se achou nos saves reais (512 KiB; Black e White têm a tabela de somas em 0x23F00 e a reserva 0x24000 depois, Black 2 e White 2 em 0x25F00 e 0x26000): a equipe é o bloco que começa em 0x18E00 e tem 0x534 bytes (o número de Pokémon em 0x18E04; os Pokémon de 220 bytes a partir de 0x18E08); a soma é o CRC16-CCITT
(0x1021, valor inicial 0xFFFF) dos 0x534 bytes, guardada 2 bytes depois do fim (0x19336).
O que muda no Pokémon: o flag de Ovo (bit 30 da palavra dos IVs, no bloco B), o PID (o trecho de batalha é decifrado com o PID antigo e cifrado com o novo), o nível 1 e a experiência 0, e o TID/SID se pedidos;
a soma do Pokémon, o CRC do bloco da equipe, a entrada dele na tabela de somas e o CRC da tabela são refeitos, e a cópia de reserva recebe o mesmo conteúdo (o layout é reconhecido sozinho: Black e White, ou Black 2 e White 2)."""
import os, random, struct, sys

D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import save45 as S
import save4_ovo as O
import save5_treinador as T

BLOCO, TAM_BLOCO, STRIDE = 0x18E00, 0x534, 0xDC
# O layout do save muda entre as duas famílias da geração 5 (achado nos saves reais, conferido pelas somas): a tabela de somas, o tamanho dela, onde ela guarda o CRC dela mesma e a distância da cópia de reserva.
# Em cada uma, a entrada do bloco da equipe é o 27º par de bytes da tabela (tab + 0x34) e repete o CRC do bloco.
LAYOUTS = [{"nome": "Black e White", "tab": 0x23F00, "tam": 0x8C, "crc": 0x9A, "esp": 0x24000},
           {"nome": "Black 2 e White 2", "tab": 0x25F00, "tam": 0x94, "crc": 0xA2, "esp": 0x26000}]


def layout(d):
    c = T.crc16(bytes(d[BLOCO:BLOCO + TAM_BLOCO]))
    for L in LAYOUTS:
        if T.u16(d, L["tab"] + 0x34) == c and T.u16(d, L["tab"] + L["crc"]) == T.crc16(bytes(d[L["tab"]:L["tab"] + L["tam"]])): return L
    return None


def equipe(d):
    n = struct.unpack_from("<I", d, BLOCO + 4)[0]
    eq = []
    for i in range(min(n, 6)):
        pos = BLOCO + 8 + STRIDE * i
        r = S.decode_pkm(d[pos:pos + 136])
        if not r: break
        eq.append((pos, r))
    return eq


def eh_ovo(rec):
    _, _, blk, _ = O.abrir(rec)
    return bool(struct.unpack_from("<I", blk["B"], 0x10)[0] >> 30 & 1)


def lista(path):
    d = open(path, "rb").read()
    ok = T.u16(d, BLOCO + TAM_BLOCO + 2) == T.crc16(d[BLOCO:BLOCO + TAM_BLOCO])
    L = layout(d)
    print(f"{os.path.basename(path)}: bloco da equipe em {BLOCO:06X} (soma {'ok' if ok else 'NÃO FECHA'}); layout {L['nome'] if L else 'NÃO RECONHECIDO'}; equipe de {len(equipe(d))}")
    for i, (pos, r) in enumerate(equipe(d)):
        print(f"  slot {i} em {pos:06X}: espécie {r['species']:3d} PID {r['pid']:08X} TID {r['tid']} SID {r['sid']} {'OVO' if eh_ovo(d[pos:pos + 136]) else 'pokémon'}")


def editar(origem, destino, slot=None, pid=None, tid=None, sid=None):
    if os.path.abspath(origem) == os.path.abspath(destino): raise SystemExit("recuso: o destino é o próprio arquivo de origem")
    d = bytearray(open(origem, "rb").read())
    if len(d) != 0x80000: raise SystemExit("recuso: o save não tem 512 KiB")
    if T.u16(d, BLOCO + TAM_BLOCO + 2) != T.crc16(bytes(d[BLOCO:BLOCO + TAM_BLOCO])): raise SystemExit("recuso: a soma do bloco da equipe não fecha na origem")
    L = layout(d)
    if not L: raise SystemExit("recuso: não reconheci a tabela de somas (nem a de Black e White nem a de Black 2 e White 2)")
    eq = equipe(d)
    if len(eq) < 2: raise SystemExit("a equipe precisa de pelo menos 2 Pokémon (um Ovo não pode ser o único)")
    i = len(eq) - 1 if slot is None else slot
    pos, r = eq[i]
    if i == 0 and len(eq) < 2: raise SystemExit("o único membro da equipe não pode virar Ovo")
    rec = bytearray(d[pos:pos + STRIDE])
    pid0, meio, blk, _ = O.abrir(rec[:136])
    batalha = O.xor_pid(bytes(rec[0x88:STRIDE]), pid0)
    todos = {x["pid"] for _, x in S.scan(d, 649)}
    if pid is None:
        rng = random.Random(0x5E60 + (r["pid"] & 0xFFFF))
        while True:
            pid = rng.getrandbits(32)
            if pid not in todos and pid != 0: break
    iv = struct.unpack_from("<I", blk["B"], 0x10)[0] | (1 << 30)            # o flag de Ovo
    struct.pack_into("<I", blk["B"], 0x10, iv)
    struct.pack_into("<I", blk["A"], 8, 0)                                  # experiência 0 (nível 1)
    if tid is not None: struct.pack_into("<H", blk["A"], 4, tid)
    if sid is not None: struct.pack_into("<H", blk["A"], 6, sid)
    batalha = bytearray(batalha)
    batalha[4] = 1                                                          # o nível (byte 0x8C do registro), em claro no trecho decifrado
    novo = O.fechar(pid, meio, blk) + O.xor_pid(bytes(batalha), pid)
    d[pos:pos + STRIDE] = novo
    crc = T.crc16(bytes(d[BLOCO:BLOCO + TAM_BLOCO]))
    struct.pack_into("<H", d, BLOCO + TAM_BLOCO + 2, crc)
    # a entrada do bloco na tabela e o CRC da própria tabela, e a cópia de reserva com o mesmo conteúdo
    tab, esp = L["tab"], L["esp"]
    struct.pack_into("<H", d, tab + 0x34, crc)
    struct.pack_into("<H", d, tab + L["crc"], T.crc16(bytes(d[tab:tab + L["tam"]])))
    d[BLOCO + esp:BLOCO + esp + TAM_BLOCO + 0x10] = d[BLOCO:BLOCO + TAM_BLOCO + 0x10]
    struct.pack_into("<H", d, tab + esp + 0x34, crc)
    struct.pack_into("<H", d, tab + esp + L["crc"], T.crc16(bytes(d[tab + esp:tab + esp + L["tam"]])))
    open(destino, "wb").write(bytes(d))
    d2 = open(destino, "rb").read()
    r2 = S.decode_pkm(d2[pos:pos + 136])
    assert r2 and r2["pid"] == pid and eh_ovo(d2[pos:pos + 136]), "o save editado não conferiu"
    assert T.u16(d2, BLOCO + TAM_BLOCO + 2) == T.crc16(d2[BLOCO:BLOCO + TAM_BLOCO]), "a soma do bloco da equipe não fechou"
    assert layout(bytearray(d2)) is L or layout(bytearray(d2)) == L, "a tabela de somas não fechou"
    print(f"{os.path.basename(origem)} -> {os.path.basename(destino)}: slot {i} em {pos:06X} (espécie {r['species']}) virou Ovo, PID {r['pid']:08X} -> {pid:08X}; soma do bloco da equipe fecha")


def main(a):
    if len(a) == 2 and a[0] == "--lista": lista(a[1]); return 0
    if len(a) < 2: print(__doc__); return 2
    opt = {"slot": None, "pid": None, "tid": None, "sid": None}
    i = 2
    while i < len(a):
        k = a[i].lstrip("-")
        if k not in opt or i + 1 >= len(a): print("opção desconhecida:", a[i]); return 2
        opt[k] = int(a[i + 1], 16 if k == "pid" else 0)
        i += 2
    editar(a[0], a[1], opt["slot"], opt["pid"], opt["tid"], opt["sid"])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
