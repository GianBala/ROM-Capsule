"""Troca o nome e o ID (TID e SID) do treinador numa CÓPIA de um save do Black 2 ou White 2 (geração 5), para termos treinadores diferentes nos testes de grupo (Funfest Mission, U9).
Ferramenta de TESTE, código nosso, escrito a partir do que os saves reais mostram (nada copiado de PKHeX nem de emulador); nunca altera o arquivo de origem.

Uso: save5_treinador.py ORIGEM DESTINO NOME [TID SID]       (NOME com até 7 letras; TID e SID em decimal ou 0x...; sem eles só o nome muda)
     save5_treinador.py --confere SAVE                      (só confere as somas)
O que se achou nos saves reais do Black 2 e do White 2 (512 KB), e vale nos 4 saves do usuário e nas duas cópias de cada um:
  - o bloco do treinador começa em 0x19400 e tem 0xB0 bytes: o nome em UTF-16 (até 8 caracteres, terminado por 0xFFFF) a partir de +4, o TID (u16) em +0x14 e o SID (u16) em +0x16;
  - a soma do bloco é o CRC16-CCITT (polinômio 0x1021, valor inicial 0xFFFF) dos 0xB0 bytes, guardada 2 bytes depois do fim, em 0x194B2;
  - a tabela de somas começa em 0x25F00 e tem 0x94 bytes: a entrada deste bloco, em 0x25F36, repete a soma do bloco; e a soma da própria tabela (o CRC16 dos 0x94 bytes) fica em 0x25FA2;
  - o save inteiro tem um espelho (a cópia de backup) 0x26000 depois: os mesmos 3 lugares valem em +0x26000.
A ferramenta confere que as somas da origem batem antes de mexer (se não baterem, recusa) e confere de novo no destino. Os Pokémon do save mantêm o treinador original (só o bloco do treinador muda).
Depois de editar, a prova de que o jogo aceitou é abri-lo: o nome novo aparece em "X warped to the Entralink!" e nos beacons."""
import struct, sys, os

BLOCO, TAM_BLOCO, SOMA_BLOCO = 0x19400, 0xB0, 0x194B2
TABELA, TAM_TABELA, ENTRADA, SOMA_TABELA = 0x25F00, 0x94, 0x25F36, 0x25FA2
ESPELHO = 0x26000
# A identidade da DWC (o "login ID" que o Friend Code leva ao amigo; achado em 7/12/2026, N2) fica no bloco 0x1AA00, de 0x7C4 bytes, com a soma (o mesmo CRC16) em 0x1B1C6 e a entrada 30 da tabela em 0x25F3C:
# os 0x40 primeiros bytes são os dados do usuário da DWC (tamanho 0x40, a identidade de 12 bytes em +4, com o ID do jogador, u32, em +0x0C) e terminam no CRC32 (o comum, do zlib) dos 0x3C bytes anteriores;
# a partir de +0x40 vêm os 32 dados de amigo (12 bytes cada: a identidade do amigo) e, de +0x1E0, os dados de cada amigo (0x30 bytes, começando pelo TID e SID). Cópias de um mesmo save têm a mesma
# identidade, e o jogo guarda UM amigo por identidade, então cópias com treinadores diferentes precisam também de identidades diferentes para entrar juntas no Friend Roster (Xtransceiver de 3 e 4).
DWC, TAM_DWC, SOMA_DWC, ENTRADA_DWC = 0x1AA00, 0x7C4, 0x1B1C6, 0x25F3C


def _tabela():
    t = []
    for i in range(256):
        c = i << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
        t.append(c)
    return t


_T = _tabela()


def crc16(b, init=0xFFFF):
    c = init
    for x in b: c = ((c << 8) & 0xFFFF) ^ _T[(c >> 8) ^ x]
    return c


def u16(d, o): return struct.unpack_from("<H", d, o)[0]


def confere(d):
    """[(bloco, entrada da tabela, soma da tabela)] para o save principal e o espelho: True onde a soma guardada bate com a calculada"""
    r = []
    for base in (0, ESPELHO):
        r.append((u16(d, base + SOMA_BLOCO) == crc16(d[base + BLOCO: base + BLOCO + TAM_BLOCO]),
                  u16(d, base + ENTRADA) == u16(d, base + SOMA_BLOCO),
                  u16(d, base + SOMA_TABELA) == crc16(d[base + TABELA: base + TABELA + TAM_TABELA])))
    return r


def refaz_somas(d):
    for base in (0, ESPELHO):
        struct.pack_into("<H", d, base + SOMA_BLOCO, crc16(d[base + BLOCO: base + BLOCO + TAM_BLOCO]))
        struct.pack_into("<H", d, base + ENTRADA, u16(d, base + SOMA_BLOCO))
        struct.pack_into("<H", d, base + SOMA_TABELA, crc16(d[base + TABELA: base + TABELA + TAM_TABELA]))


def nome(d, base=0):
    cs = []
    for i in range(8):
        c = u16(d, base + BLOCO + 4 + 2 * i)
        if c == 0xFFFF: break
        cs.append(chr(c))
    return "".join(cs)


def confere_dwc(d):
    """[(CRC32 dos dados do usuário, soma do bloco, entrada da tabela)] para o save principal e o espelho"""
    import zlib
    r = []
    for base in (0, ESPELHO):
        u = d[base + DWC: base + DWC + 0x40]
        r.append((struct.unpack_from("<I", u, 0x3C)[0] == zlib.crc32(bytes(u[:0x3C])) & 0xFFFFFFFF,
                  u16(d, base + SOMA_DWC) == crc16(d[base + DWC: base + DWC + TAM_DWC]),
                  u16(d, base + ENTRADA_DWC) == u16(d, base + SOMA_DWC)))
    return r


def troca_dwc(d, jogador):
    """troca o ID do jogador da identidade da DWC (u32) e refaz o CRC32, a soma do bloco, a entrada da tabela e a soma da tabela, no save principal e no espelho"""
    import zlib
    for base in (0, ESPELHO):
        struct.pack_into("<I", d, base + DWC + 0x0C, jogador & 0xFFFFFFFF)
        struct.pack_into("<I", d, base + DWC + 0x3C, zlib.crc32(bytes(d[base + DWC: base + DWC + 0x3C])) & 0xFFFFFFFF)
        struct.pack_into("<H", d, base + SOMA_DWC, crc16(d[base + DWC: base + DWC + TAM_DWC]))
        struct.pack_into("<H", d, base + ENTRADA_DWC, u16(d, base + SOMA_DWC))
        struct.pack_into("<H", d, base + SOMA_TABELA, crc16(d[base + TABELA: base + TABELA + TAM_TABELA]))


def troca(d, novo, tid=None, sid=None):
    if not 1 <= len(novo) <= 7: raise SystemExit("o nome precisa ter de 1 a 7 letras")
    for base in (0, ESPELHO):
        for i in range(8):
            c = ord(novo[i]) if i < len(novo) else 0xFFFF
            struct.pack_into("<H", d, base + BLOCO + 4 + 2 * i, c)
        if tid is not None: struct.pack_into("<H", d, base + BLOCO + 0x14, tid)
        if sid is not None: struct.pack_into("<H", d, base + BLOCO + 0x16, sid)
    refaz_somas(d)


def main(a):
    if len(a) == 2 and a[0] == "--confere":
        d = open(a[1], "rb").read()
        print("nome:", nome(d), "TID", hex(u16(d, BLOCO + 0x14)), "SID", hex(u16(d, BLOCO + 0x16)), "| somas (bloco, entrada, tabela) principal e espelho:", confere(d))
        return 0 if all(all(x) for x in confere(d)) else 1
    if len(a) not in (3, 5): print(__doc__.split("\n\n")[0] if False else "uso: save5_treinador.py ORIGEM DESTINO NOME [TID SID] | --confere SAVE"); return 2
    origem, destino, novo = a[0], a[1], a[2]
    if os.path.abspath(origem) == os.path.abspath(destino): print("recuso: o destino é o próprio arquivo de origem"); return 2
    d = bytearray(open(origem, "rb").read())
    if len(d) != 0x80000: print("recuso: o save não tem 512 KB"); return 2
    if not all(all(x) for x in confere(d)): print("recuso: as somas da origem não batem", confere(d)); return 2
    tid = int(a[3], 0) if len(a) == 5 else None
    sid = int(a[4], 0) if len(a) == 5 else None
    antes = (nome(d), u16(d, BLOCO + 0x14), u16(d, BLOCO + 0x16))
    troca(d, novo, tid, sid)
    if not all(all(x) for x in confere(d)): print("erro: as somas do destino não bateram"); return 1
    open(destino, "wb").write(bytes(d))
    print(f"{os.path.basename(origem)} -> {os.path.basename(destino)}: {antes[0]} (TID {antes[1]:#06x}, SID {antes[2]:#06x}) -> {nome(d)} (TID {u16(d, BLOCO + 0x14):#06x}, SID {u16(d, BLOCO + 0x16):#06x}); somas conferem")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
