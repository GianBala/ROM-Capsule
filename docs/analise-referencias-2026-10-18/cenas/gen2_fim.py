#!/usr/bin/env python3
"""Diz se uma captura (PPM) da segunda geração é a tela de fim da troca: fundo uniforme (branco no Gold e no Silver, azul-escuro no Crystal) e só a caixa de texto ("Trade completed!") embaixo.
Uso: gen2_fim.py CAPTURA.ppm [CAPTURA.ppm ...]   imprime FIM ou OUTRA TELA para cada uma; saída 0 se todas forem FIM.
A segunda geração não grava o save ao fim da troca, então a prova automática é esta tela mais a ausência da lista de escolha."""
import sys


def le(p):
    d = open(p, "rb").read()
    partes = d.split(None, 4)
    w, h = int(partes[1]), int(partes[2])
    pix = partes[4][-(w * h * 3):]
    return w, h, pix


def fim(p):
    w, h, pix = le(p)
    fundo = pix[0:3]  # branco no Gold e no Silver, azul-escuro no Crystal
    igual = lambda x, y: pix[(y * w + x) * 3:(y * w + x) * 3 + 3] == fundo
    cima = sum(not igual(x, y) for y in range(0, h * 2 // 3 - 6) for x in range(w))
    baixo = sum(not igual(x, y) for y in range(h * 2 // 3 + 6, h) for x in range(w))
    return cima == 0 and baixo > 150


if __name__ == "__main__":
    ok = True
    for p in sys.argv[1:]:
        r = fim(p)
        print("%s: %s" % (p, "FIM" if r else "OUTRA TELA"))
        ok = ok and r
    sys.exit(0 if ok else 1)
