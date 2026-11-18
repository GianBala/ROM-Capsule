#!/usr/bin/env python3
"""Empacota os ícones que o launcher leva dentro: o de cada jogo (games/Pokemon-<Jogo>/assets/<binário>.png, sem alteração) e o do próprio launcher.

Uso: pack-assets.py SAIDA.bin [--root RAIZ]
Formato (little-endian; o leitor é launcher/core/assets.c):
  "PKNASST1" | u32 quantidade | u32 0 | entradas | dados
  entrada (56 bytes): chave[40] (NUL no fim) | u64 deslocamento no arquivo | u64 tamanho
A chave de um jogo é a da pasta sem "Pokemon-" ("Red"); o ícone do launcher é "_launcher". Os PNG vão como estão: o launcher decodifica na hora (e o Linux grava
o mesmo PNG de 256x256 no tema de ícones quando cria um atalho).
"""
import glob
import os
import re
import struct
import sys


def erro(msg):
    print("pack-assets: " + msg, file=sys.stderr)
    sys.exit(1)


def ler_conf(caminho):
    kv = {}
    for linha in open(caminho, encoding="utf-8").read().splitlines():
        m = re.match(r'^([A-Z_0-9]+)=(?:"([^"]*)"|(\S*))\s*(?:#.*)?$', linha)
        if m:
            kv[m.group(1)] = m.group(2) if m.group(2) is not None else m.group(3)
    return kv


def main():
    args = sys.argv[1:]
    if not args or args[0].startswith("-"):
        print(__doc__)
        sys.exit(2)
    saida, raiz = args[0], "."
    if len(args) == 3 and args[1] == "--root":
        raiz = args[2]
    itens = []
    for conf in sorted(glob.glob(os.path.join(raiz, "games", "Pokemon-*", "game.conf"))):
        pasta = os.path.dirname(conf)
        chave = os.path.basename(pasta).split("-", 1)[1]
        png = os.path.join(pasta, "assets", ler_conf(conf)["BIN"] + ".png")
        if not os.path.isfile(png):
            erro("falta o ícone de %s: %s" % (chave, png))
        itens.append((chave, open(png, "rb").read()))
    lanc = os.path.join(raiz, "launcher", "assets", "launcher.png")
    if not os.path.isfile(lanc):
        erro("falta o ícone do launcher: %s (launcher/tools/gen-launcher-icon.py o gera)" % lanc)
    itens.append(("_launcher", open(lanc, "rb").read()))
    for chave, dados in itens:
        if len(chave.encode()) > 39:
            erro("chave longa demais: " + chave)
        if not dados.startswith(b"\x89PNG\r\n\x1a\n"):
            erro("%s não é um PNG" % chave)

    inicio = 16 + 56 * len(itens)
    entradas, corpo, pos = b"", b"", inicio
    for chave, dados in itens:
        entradas += struct.pack("<40sQQ", chave.encode(), pos + len(corpo), len(dados))
        corpo += dados
    blob = struct.pack("<8sII", b"PKNASST1", len(itens), 0) + entradas + corpo
    os.makedirs(os.path.dirname(os.path.abspath(saida)), exist_ok=True)
    tmp = saida + ".tmp"
    open(tmp, "wb").write(blob)
    os.replace(tmp, saida)
    print("pack-assets: %d ícones -> %s (%.2f MB)" % (len(itens), saida, len(blob) / 1e6))


if __name__ == "__main__":
    main()
