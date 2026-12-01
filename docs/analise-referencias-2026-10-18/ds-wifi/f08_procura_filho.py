#!/usr/bin/env python3
"""F0.8 do plano da conexão do DS (docs/plano-conexao-ds-2026-11-17.md): procura, SÓ LENDO a ROM, um programa de DS dentro dela (o candidato a "programa filho" que o Poké Transfer
distribui pelo Download Play). Ferramenta de TESTE, código nosso, escrita a partir da estrutura pública do formato (GBATEK: cabeçalho da ROM, FAT e FNT do NitroFS).

Duas buscas:
  1. no sistema de arquivos (NitroFS): cada arquivo cujo conteúdo tem o logotipo da Nintendo no deslocamento 0xC0 (o cabeçalho de uma ROM de DS) e o tamanho que o cabeçalho diz;
  2. na ROM crua: toda ocorrência do logotipo, mesmo fora de um arquivo conhecido (imagem guardada sem entrada no FNT).
Não escreve nada e não imprime nome nem dado do jogador: só o que é da ROM (nome do arquivo, tamanho, código do jogo, título do cabeçalho).

Uso: f08_procura_filho.py ROM.nds [ROM.nds ...]"""
import struct
import sys

LOGO = bytes.fromhex("24FFAE51699AA2213D84820A84E409AD")   # os 16 primeiros bytes do logotipo da Nintendo (cabeçalho de toda ROM de DS)


def u32(d, o): return struct.unpack_from("<I", d, o)[0]
def u16(d, o): return struct.unpack_from("<H", d, o)[0]


def arquivos(d):
    """lista (caminho, início, fim) de todos os arquivos do NitroFS"""
    fnt, fnt_n = u32(d, 0x40), u32(d, 0x44)
    fat, fat_n = u32(d, 0x48), u32(d, 0x4C)
    saida = []

    def pasta(id_pasta, prefixo):
        base = fnt + (id_pasta & 0xFFF) * 8
        sub, prim, _pai = u32(d, base), u16(d, base + 4), u16(d, base + 6)
        o = fnt + sub
        fid = prim
        while True:
            t = d[o]
            o += 1
            if t == 0: break
            n = t & 0x7F
            nome = d[o:o + n].decode("latin-1")
            o += n
            if t & 0x80:
                sub_id = u16(d, o)
                o += 2
                pasta(sub_id, prefixo + nome + "/")
            else:
                ini, fim = u32(d, fat + fid * 8), u32(d, fat + fid * 8 + 4)
                saida.append((prefixo + nome, ini, fim))
                fid += 1
    pasta(0xF000, "/")
    return saida


def cabecalho(d, o):
    """(código do jogo, título, tamanho da ROM que o cabeçalho diz) de um cabeçalho de DS em d[o:]"""
    return d[o + 0x0C:o + 0x10].decode("latin-1"), d[o:o + 12].rstrip(b"\0").decode("latin-1"), u32(d, o + 0x80)


def procura(caminho):
    with open(caminho, "rb") as f:
        d = f.read()
    cod, tit, tam = cabecalho(d, 0)
    print(f"== {caminho.split(chr(92))[-1].split('/')[-1]}: código {cod}, título {tit!r}, tamanho no cabeçalho {tam}, arquivo {len(d)}")
    try:
        lista = arquivos(d)
    except (struct.error, IndexError, UnicodeDecodeError) as e:
        print("   NitroFS ilegível:", e)
        lista = []
    print(f"   NitroFS: {len(lista)} arquivos")
    achados = 0
    for nome, ini, fim in lista:
        if fim - ini >= 0x200 and d[ini + 0xC0:ini + 0xC0 + len(LOGO)] == LOGO:
            c, t, tm = cabecalho(d, ini)
            print(f"   [NitroFS] {nome}: {fim - ini} bytes, código {c!r}, título {t!r}, tamanho no cabeçalho {tm}")
            achados += 1
    if not achados: print("   [NitroFS] nenhum arquivo com cabeçalho de ROM de DS")
    # busca crua: o logotipo a 0xC0 de um possível cabeçalho
    pos, n = 0, 0
    while True:
        i = d.find(LOGO, pos)
        if i < 0: break
        pos = i + 1
        if i >= 0xC0 and i - 0xC0 != 0:
            c, t, tm = cabecalho(d, i - 0xC0)
            print(f"   [crua] logotipo em 0x{i - 0xC0:X} (cabeçalho candidato): código {c!r}, título {t!r}, tamanho {tm}")
            n += 1
    if not n: print("   [crua] nenhum outro logotipo na ROM")


for r in sys.argv[1:]:
    procura(r)
