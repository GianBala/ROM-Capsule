#!/usr/bin/env python3
"""Porteira de semelhança (F0.4 do plano da conexão do DS, docs/plano-conexao-ds-2026-11-17.md, seção 2.2).

Mede quanto de cada arquivo NOSSO aparece em sequências longas iguais às de arquivos de uma REFERÊNCIA (por exemplo, o melonDS), para a regra de independência: o
código novo não pode ser tradução do da referência. É a ferramenta de janelas de tokens que mostrou a derivação do gpu3d.c (THIRD-PARTY-NOTICES.md, seção 11), refeita.

Método: os dois lados são separados em tokens (C e C++), sem comentários, com os identificadores trocados por I e as cadeias por S; as palavras-chave, a pontuação e os
VALORES NUMÉRICOS ficam (em minúsculas e sem sufixo). Os números ficam de propósito: com todos trocados por N, qualquer tabela de constantes casaria com qualquer outra; assim
uma tabela só casa quando os valores são os mesmos, o que pode ser um fato do hardware (um valor de registrador) ou cópia, e quem lê decide. Todas as janelas de K tokens consecutivos da referência entram num conjunto; cada token nosso que está dentro de alguma janela que também existe na
referência fica "coberto". Uma sequência de tokens cobertos com pelo menos MINRUN tokens é uma "corrida longa". A semelhança de um arquivo é a fração dos tokens dele que
está em corridas longas. Corridas curtas (abaixo de MINRUN) são coincidências estruturais (um `switch` de despacho, um `enum`, um laço `for`) e não contam.

Este programa só LÊ os arquivos da referência como dado de entrada da medida: não os copia, não os compila, não executa nada deles.

Uso:
  similaridade.py --ours systems/nds/src/wifi.c [mais arquivos] --ref ../ROM-Capsule-refs/melonDS/src/Wifi.cpp [mais arquivos] [--k 25] [--minrun 60] [--ranges]
  similaridade.py --ours-dir systems/nds/src --ref-dir ../ROM-Capsule-refs/melonDS/src      (todos os .c/.cpp/.h; cada arquivo nosso contra todos os da referência)
Saída: uma linha por arquivo nosso (tokens, tokens em corridas longas, percentual) e, com --ranges, as faixas de linhas das corridas. Código de saída 0 sempre
(a decisão é de quem lê: o critério é "nenhuma corrida longa além de coincidências estruturais"; ver o plano).
"""
import argparse
import os
import re
import sys

KEYWORDS = set("""auto break case char const continue default do double else enum extern float for goto if inline int long register return short signed sizeof static
struct switch typedef union unsigned void volatile while bool true false nullptr class public private protected template typename namespace using new delete this
operator virtual override final constexpr noexcept explicit friend mutable throw try catch static_cast reinterpret_cast const_cast dynamic_cast""".split())

TOKEN = re.compile(
    r"""(?P<comment>//[^\n]*|/\*.*?\*/)
      | (?P<pp>^[ \t]*\#[^\n]*(?:\\\n[^\n]*)*)
      | (?P<str>"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')
      | (?P<num>0[xX][0-9a-fA-F]+[uUlL]*|\d+(?:\.\d*)?(?:[eE][+-]?\d+)?[fFuUlL]*|\.\d+(?:[eE][+-]?\d+)?[fF]?)
      | (?P<id>[A-Za-z_]\w*)
      | (?P<op>->|\+\+|--|<<=|>>=|<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%&|^]=|::|\S)""",
    re.S | re.X | re.M)


def tokens(path):
    """[(token_normalizado, linha)] de um arquivo C/C++; diretivas do pré-processador e comentários saem."""
    try:
        text = open(path, encoding="utf-8", errors="replace").read()
    except OSError as e:
        print(f"não abriu {path}: {e}", file=sys.stderr)
        return []
    out = []
    line = 1
    pos = 0
    for m in TOKEN.finditer(text):
        line += text.count("\n", pos, m.start())
        pos = m.start()
        k = m.lastgroup
        if k in ("comment", "pp"):
            pass
        elif k == "str":
            out.append(("S", line))
        elif k == "num":
            out.append((re.sub(r"[uUlLfF]+$", "", m.group()).lower() if not m.group().lower().startswith("0x") else m.group().lower().rstrip("ul"), line))
        elif k == "id":
            t = m.group()
            out.append((t if t in KEYWORDS else "I", line))
        else:
            out.append((m.group(), line))
    return out


def files_in(d):
    for root, _dirs, names in os.walk(d):
        for n in sorted(names):
            if n.endswith((".c", ".cpp", ".h", ".hpp")):
                yield os.path.join(root, n)


def build_ref_windows(ref_paths, k):
    seen = set()
    total = 0
    for p in ref_paths:
        toks = [t for t, _ in tokens(p)]
        total += len(toks)
        for i in range(len(toks) - k + 1):
            seen.add(hash(tuple(toks[i:i + k])))
    return seen, total


def measure(path, seen, k, minrun):
    toks = tokens(path)
    n = len(toks)
    cov = [False] * n
    seq = [t for t, _ in toks]
    for i in range(n - k + 1):
        if hash(tuple(seq[i:i + k])) in seen:
            for j in range(i, i + k):
                cov[j] = True
    runs = []
    i = 0
    while i < n:
        if cov[i]:
            j = i
            while j < n and cov[j]:
                j += 1
            runs.append((i, j))
            i = j
        else:
            i += 1
    long_runs = [(a, b) for a, b in runs if b - a >= minrun]
    in_long = sum(b - a for a, b in long_runs)
    ranges = [(toks[a][1], toks[b - 1][1], b - a) for a, b in long_runs]
    return n, in_long, len(runs) - len(long_runs), ranges


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ours", nargs="*", default=[])
    ap.add_argument("--ours-dir")
    ap.add_argument("--ref", nargs="*", default=[])
    ap.add_argument("--ref-dir")
    ap.add_argument("--k", type=int, default=25, help="tamanho da janela, em tokens (padrão 25)")
    ap.add_argument("--minrun", type=int, default=60, help="menor corrida que conta, em tokens (padrão 60)")
    ap.add_argument("--ranges", action="store_true", help="lista as faixas de linhas de cada corrida longa")
    a = ap.parse_args()
    ours = list(a.ours) + (list(files_in(a.ours_dir)) if a.ours_dir else [])
    ref = list(a.ref) + (list(files_in(a.ref_dir)) if a.ref_dir else [])
    if not ours or not ref:
        ap.error("dê arquivos nossos (--ours/--ours-dir) e da referência (--ref/--ref-dir)")
    seen, rtot = build_ref_windows(ref, a.k)
    print(f"referência: {len(ref)} arquivo(s), {rtot} tokens; janela K={a.k}, corrida longa >= {a.minrun} tokens")
    grand_n = grand_l = 0
    for p in ours:
        n, in_long, short_runs, ranges = measure(p, seen, a.k, a.minrun)
        grand_n += n
        grand_l += in_long
        pct = 100.0 * in_long / n if n else 0.0
        print(f"{p}: {n} tokens, {in_long} em corridas longas ({pct:.1f}%), {len(ranges)} corrida(s) longa(s), {short_runs} curta(s) (coincidência estrutural)")
        if a.ranges:
            for l0, l1, ln in ranges:
                print(f"    linhas {l0}-{l1} ({ln} tokens)")
    if len(ours) > 1:
        print(f"total: {grand_n} tokens, {grand_l} em corridas longas ({100.0 * grand_l / max(grand_n, 1):.1f}%)")


if __name__ == "__main__":
    main()
