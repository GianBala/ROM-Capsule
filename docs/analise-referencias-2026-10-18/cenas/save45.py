#!/usr/bin/env python3
"""Verificador de saves das gerações 4 e 5 do DS (F0.10 do plano da conexão do DS, docs/plano-conexao-ds-2026-11-17.md, seção 5.4). Ferramenta de TESTE, código nosso.

Escrito a partir de documentação pública da estrutura dos saves e dos Pokémon (Project Pokémon, Bulbapedia) e **conferido contra saves de verdade**: o que está aqui só vale
porque as somas de verificação dos blocos e dos Pokémon fecham nos saves reais (ver "Validação" abaixo). Nenhum código do PKHeX ou de emulador foi copiado.

Não confia em deslocamentos de memória: os Pokémon são achados por VALIDADE. Cada candidato de 136 bytes é decifrado e a soma das palavras de 16 bits tem de bater com a guardada
no próprio registro (1 chance em 65.536 por acaso), a espécie tem de ser plausível e o registro não pode ser todo zero.

Estrutura usada (geração 4, save de 512 KiB):
  - dois espelhos, em 0x00000 e 0x40000; cada um tem blocos com rodapé de 16 bytes (20 no Diamond, Pearl e Platinum; a soma cobre o bloco sem o rodapé inteiro): contador (u32), tamanho do bloco (u32), a data de compilação 0x20060623 (u32),
    número do bloco (u16) e soma de verificação (u16). A soma é CRC16-CCITT (polinômio 0x1021, valor inicial 0xFFFF) sobre o bloco sem o rodapé. O espelho atual é o de contador maior.
  - o primeiro bloco de cada espelho é o geral (o grupo de até 6 Pokémon, de 236 bytes cada) e o seguinte é o de armazenamento (as caixas do PC, de 136 bytes cada).
Pokémon (gerações 4 e 5 compartilham os primeiros 136 bytes): identificador de personalidade (PID, u32), soma (u16 no deslocamento 6) e, a partir do 8, quatro blocos de 32 bytes
decifrados com um gerador congruencial linear semeado com a soma e embaralhados por ((PID >> 13) & 31) % 24; o grupo acrescenta 100 bytes (geração 4) com o nível etc., decifrados
com o PID como semente.

Uso:
  save45.py blocks SAVE                    blocos com rodapé: posição, tamanho, contador, soma guardada e calculada (geração 4)
  save45.py list SAVE [--all] [--max N]    Pokémon válidos do espelho atual (com --all, dos dois espelhos e de qualquer posição); N = espécie máxima (493 na geração 4, 649 na 5)
  save45.py compare ANTES.sav DEPOIS.sav   o que mudou entre dois saves: Pokémon que saíram e que entraram (por PID e espécie), no espelho atual

Validação: `blocks` num save real de HeartGold deu as quatro somas iguais (CRC16-CCITT, 0xFFFF, bloco sem o rodapé de 16 bytes); a validação dos Pokémon contra a tela do jogo
(o grupo e uma caixa) é a condição para usar este verificador como prova de uma troca (ver o plano).
"""
import struct
import sys

MAGIC = 0x20060623
SHUFFLE = ["ABCD", "ABDC", "ACBD", "ACDB", "ADBC", "ADCB", "BACD", "BADC", "BCAD", "BCDA", "BDAC", "BDCA",
           "CABD", "CADB", "CBAD", "CBDA", "CDAB", "CDBA", "DABC", "DACB", "DBAC", "DBCA", "DCAB", "DCBA"]


def crc16_ccitt(b, init=0xFFFF):
    crc = init
    for x in b:
        crc ^= x << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def blocks(d):
    """Blocos com rodapé da geração 4: [{'start','size','counter','id','stored','calc','half'}]."""
    out = []
    magic = struct.pack("<I", MAGIC)
    for p in range(8, len(d) - 8, 4):
        if d[p:p + 4] != magic:
            continue
        counter, size = struct.unpack_from("<II", d, p - 8)
        bid, stored = struct.unpack_from("<HH", d, p + 4)
        start = p + 8 - size
        if size < 0x20 or start < 0 or size > len(d):
            continue
        calc = crc16_ccitt(d[start:start + size - 0x10])
        if calc != stored:                                       # Diamond, Pearl e Platinum: o rodapé tem 20 bytes (o do HeartGold e do SoulSilver, 16)
            alt = crc16_ccitt(d[start:start + size - 0x14])
            if alt == stored: calc = alt
        out.append({"start": start, "size": size, "counter": counter, "id": bid, "stored": stored, "calc": calc, "half": start // 0x40000})
    return out


def current_half(d):
    """O espelho atual: o de maior contador entre os blocos gerais (o primeiro bloco de cada espelho) com soma válida."""
    first = {}
    for b in blocks(d):
        if b["calc"] == b["stored"] and (b["half"] not in first or b["start"] < first[b["half"]]["start"]):
            first[b["half"]] = b
    if not first:
        return 0
    return max(first, key=lambda h: first[h]["counter"])


def _u16(b, o):
    return b[o] | b[o + 1] << 8


def decode_pkm(rec):
    """Decifra o começo (136 bytes) de um Pokémon; devolve um dict ou None se não for válido."""
    if len(rec) < 136:
        return None
    pid = struct.unpack_from("<I", rec, 0)[0]
    chk = _u16(rec, 6)
    seed = chk
    words = []
    for i in range(8, 136, 2):
        seed = (seed * 0x41C64E6D + 0x6073) & 0xFFFFFFFF
        words.append(_u16(rec, i) ^ (seed >> 16))
    if sum(words) & 0xFFFF != chk:
        return None
    data = b"".join(w.to_bytes(2, "little") for w in words)  # 128 bytes, embaralhados
    order = SHUFFLE[((pid >> 13) & 31) % 24]
    blk = {L: data[32 * order.index(L):32 * order.index(L) + 32] for L in "ABCD"}
    species = _u16(blk["A"], 0)
    if species == 0:
        return None
    return {"pid": pid, "species": species, "item": _u16(blk["A"], 2), "tid": _u16(blk["A"], 4), "sid": _u16(blk["A"], 6),
            "exp": struct.unpack_from("<I", blk["A"], 8)[0], "moves": [_u16(blk["B"], 0), _u16(blk["B"], 2), _u16(blk["B"], 4), _u16(blk["B"], 6)],
            "nick": blk["C"][:22], "ot": blk["D"][:16]}


def party_level(rec, pid):
    """Nível de um Pokémon de grupo (o trecho de batalha, depois dos 136 bytes, decifrado com o PID como semente); None se o registro for curto."""
    if len(rec) < 0x90:
        return None
    seed = pid
    words = []
    for i in range(0x88, 0x90, 2):
        seed = (seed * 0x41C64E6D + 0x6073) & 0xFFFFFFFF
        words.append(_u16(rec, i) ^ (seed >> 16))
    lvl = words[2] & 0xFF  # o nível fica no byte 0x8C
    return lvl if 1 <= lvl <= 100 else None


def gen4_text(b):
    """Texto de 16 bits da geração 4 (só letras, números e espaço; o resto vira ?)."""
    out = []
    for i in range(0, len(b) - 1, 2):
        c = _u16(b, i)
        if c == 0xFFFF or c == 0:
            break
        if 0x0121 <= c <= 0x012A:
            out.append(chr(ord("0") + c - 0x0121))
        elif 0x012B <= c <= 0x0144:
            out.append(chr(ord("A") + c - 0x012B))
        elif 0x0145 <= c <= 0x015E:
            out.append(chr(ord("a") + c - 0x0145))
        elif c == 0x01DE:
            out.append(" ")
        else:
            out.append("?")
    return "".join(out)


def scan(d, species_max=493, lo=0, hi=None):
    """Pokémon válidos em d[lo:hi], em qualquer posição alinhada em 4 bytes: [(posição, dict)]."""
    hi = len(d) if hi is None else hi
    found = []
    i = lo
    while i + 136 <= hi:
        r = decode_pkm(d[i:i + 136])
        if r and r["species"] <= species_max:
            r["level"] = party_level(d[i:i + 0xEC], r["pid"]) if i + 0xEC <= hi else None
            found.append((i, r))
            i += 136
        else:
            i += 4
    return found


def where(d, pos):
    """Em que bloco do espelho a posição cai: 'geral' (grupo), 'armazenamento' (caixas) ou 'fora'."""
    for b in sorted(blocks(d), key=lambda b: b["start"]):
        if b["start"] <= pos < b["start"] + b["size"] and b["id"] in (0, 1) and b["size"] in (0xF628, 0x12310, 0xC100, 0x121E0, 0xCF2C, 0x121E4):
            return "geral" if b["id"] == 0 else "armazenamento"
    return "fora"


def cmd_blocks(path):
    d = open(path, "rb").read()
    print(f"{path}: {len(d)} bytes; espelho atual: {current_half(d)}")
    for b in sorted(blocks(d), key=lambda b: b["start"]):
        ok = "ok" if b["calc"] == b["stored"] else "SOMA NÃO BATE"
        print(f"  espelho {b['half']} início {b['start']:06X} tamanho {b['size']:06X} contador {b['counter']:08X} bloco {b['id']} soma guardada {b['stored']:04X} calculada {b['calc']:04X} {ok}")


def current_ranges(d):
    """O que o jogo lê de verdade: o bloco geral e o de armazenamento têm contadores INDEPENDENTES, e vale a cópia de contador maior (com soma válida) de cada um, que pode estar em espelhos
    diferentes. [(início, fim)] dos dois (vazio se nenhum bloco tem soma válida)."""
    best = {}
    for b in blocks(d):
        if b["calc"] == b["stored"] and b["id"] in (0, 1) and (b["id"] not in best or b["counter"] > best[b["id"]]["counter"]):
            best[b["id"]] = b
    return sorted((b["start"], b["start"] + b["size"]) for b in best.values())


def list_pkm(path, species_max, everything):
    d = open(path, "rb").read()
    h = current_half(d)
    if everything:
        return d, h, scan(d, species_max, 0, len(d))
    rs = current_ranges(d)
    if rs:
        return d, h, [r for lo, hi in rs for r in scan(d, species_max, lo, hi)]
    return d, h, scan(d, species_max, h * 0x40000, h * 0x40000 + 0x40000)


def cmd_list(path, species_max, everything):
    d, h, recs = list_pkm(path, species_max, everything)
    print(f"{path}: espelho atual {h}; {len(recs)} Pokémon válido(s){' (todas as posições)' if everything else ''}")
    for pos, r in recs:
        lv = f" nível {r['level']}" if r["level"] else ""
        print(f"  {pos:06X} [{where(d, pos)}] espécie {r['species']:3d} PID {r['pid']:08X} TID {r['tid']:5d} SID {r['sid']:5d} exp {r['exp']}{lv}"
              f" golpes {r['moves']} apelido '{gen4_text(r['nick'])}' treinador '{gen4_text(r['ot'])}'")


def key(r):
    return (r["pid"], r["species"], r["tid"], r["sid"])


def cmd_compare(a, b, species_max):
    da, ha, ra = list_pkm(a, species_max, False)
    db, hb, rb = list_pkm(b, species_max, False)
    from collections import Counter
    ca, cb = Counter(key(r) for _, r in ra), Counter(key(r) for _, r in rb)
    gone, came = ca - cb, cb - ca
    print(f"antes: {len(ra)} Pokémon; depois: {len(rb)}")
    for k in gone:
        print(f"  SAIU    PID {k[0]:08X} espécie {k[1]} TID {k[2]} SID {k[3]} (x{gone[k]})")
    for k in came:
        print(f"  ENTROU  PID {k[0]:08X} espécie {k[1]} TID {k[2]} SID {k[3]} (x{came[k]})")
    if not gone and not came:
        print("  nenhuma mudança nos Pokémon")


def main(argv):
    if len(argv) < 3 or argv[1] not in ("blocks", "list", "compare"):
        print(__doc__)
        return 2
    smax = 493
    if "--max" in argv:
        smax = int(argv[argv.index("--max") + 1])
    if argv[1] == "blocks":
        cmd_blocks(argv[2])
    elif argv[1] == "list":
        cmd_list(argv[2], smax, "--all" in argv)
    else:
        cmd_compare(argv[2], argv[3], smax)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
