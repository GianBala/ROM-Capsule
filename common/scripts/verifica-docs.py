#!/usr/bin/env python3
"""Confere a documentação: links relativos (arquivo e âncora) em README.md, docs/*.md e docs/sistemas/*.md, e o número de colunas de cada
tabela. Sai com código 1 se achar algum problema. Uso: common/scripts/verifica-docs.py (ou make docs-check)"""
import glob, os, re, sys

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.chdir(RAIZ)
arquivos = ["README.md"] + sorted(glob.glob("docs/*.md")) + sorted(glob.glob("docs/sistemas/*.md"))


def sem_codigo(txt):
    return re.sub(r"```.*?```", "", txt, flags=re.S)


def slug(titulo):
    """âncora no estilo do GitHub: minúsculas, sem pontuação, espaços viram hífen"""
    t = re.sub(r"`([^`]*)`", r"\1", titulo)
    t = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", t).strip().lower()
    return "".join("-" if c == " " else c for c in t if c.isalnum() or c in "-_ ")


ancoras = {f: [slug(m.group(2)) for m in re.finditer(r"^(#{1,6})\s+(.*)$", sem_codigo(open(f, encoding="utf-8").read()), re.M)] for f in arquivos}
problemas = 0
for f in arquivos:
    txt = open(f, encoding="utf-8").read()
    for m in re.finditer(r"\[[^\]]*\]\(([^)\s]+)\)", sem_codigo(txt)):
        alvo = m.group(1)
        if alvo.startswith(("http://", "https://", "mailto:")):
            continue
        caminho, _, anc = alvo.partition("#")
        destino = os.path.normpath(os.path.join(os.path.dirname(f), caminho)) if caminho else f
        if not os.path.exists(destino):
            print(f"{f}: arquivo inexistente: {alvo}"); problemas += 1
        elif anc and destino in ancoras and anc not in ancoras[destino]:
            print(f"{f}: âncora inexistente: {alvo}"); problemas += 1
    linhas, dentro, i = txt.split("\n"), False, 0
    while i < len(linhas):
        if linhas[i].startswith("```"):
            dentro = not dentro
        if not dentro and linhas[i].startswith("|") and i + 1 < len(linhas) and re.match(r"^\|[\s:|-]+\|$", linhas[i + 1]):
            def colunas(l):
                l = re.sub(r"\\\|", "", l)
                l = re.sub(r"`[^`]*`", lambda c: c.group(0).replace("|", ""), l)
                return l.strip().strip("|").count("|") + 1
            n, j = colunas(linhas[i]), i + 2
            while j < len(linhas) and linhas[j].startswith("|"):
                if colunas(linhas[j]) != n:
                    print(f"{f}:{j + 1}: a linha da tabela tem {colunas(linhas[j])} colunas, o cabeçalho {n}"); problemas += 1
                j += 1
            i = j
            continue
        i += 1
print(f"{len(arquivos)} arquivos conferidos, {problemas} problema(s)")
sys.exit(1 if problemas else 0)
