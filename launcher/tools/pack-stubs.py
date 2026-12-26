#!/usr/bin/env python3
"""Empacota os motores dos jogos (um por jogo, sem ROM) no bloco que o launcher leva dentro dele.

Uso:
  pack-stubs.py SAIDA.bin --platform windows|linux [--root RAIZ] [--include-soon]
  pack-stubs.py SAIDA.bin --entry CHAVE:SISTEMA:CAMINHO [--entry ...]     (entradas explícitas: os testes usam isto)
  pack-stubs.py --confere --platform windows|linux [--root RAIZ]           (só confere se os motores são mais novos que o código deles; o pacote do launcher exige)

Sem --entry, procura os motores já compilados pela raiz do repositório: games/Pokemon-<Jogo>/build/win/<binário>.exe (windows) ou
games/Pokemon-<Jogo>/build/linux/<binário> (linux; make -j6 stubs-windows / stubs-linux os gera). Os jogos com LAUNCHER=em-breve (3DS) ficam de fora,
a não ser com --include-soon ou LAUNCHER_3DS=1 no ambiente.

Formato (tudo little-endian; o leitor é launcher/core/stubs.c):
  "PKNSTUB1" | u32 blocos | u32 entradas
  entrada (88 bytes): chave[32] (NUL no fim) | u32 bloco | u32 0 | u64 deslocamento no bloco descomprimido | u64 tamanho | sha256[32] do motor
  bloco (24 bytes):   u64 onde estão os dados comprimidos no arquivo | u64 tamanho comprimido | u64 tamanho descomprimido
  dados: um bloco zstd com os motores um depois do outro, na ordem do catálogo. O formato aceita vários blocos, mas um só comprime melhor: os motores dividem o código comum, e os 20
  jogos viram 4,57 MB juntos contra 6,33 MB em um bloco por sistema; descomprimir os ~44 MB leva ~0,1 s. Tirar um motor é descomprimir o bloco e conferir o SHA-256 dele.

Política: o launcher NUNCA leva uma ROM. Esta ferramenta recusa um motor que já tenha um trailer PKNPACK (é um executável montado, com ROM dentro) ou que passe de 8 MiB.
"""
import glob
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys

MAGIC = b"PKNSTUB1"
MAX_STUB = 8 << 20
ORDEM_SISTEMAS = ["gb", "gbc", "gba", "nds", "3ds"]


def erro(msg):
    print("pack-stubs: " + msg, file=sys.stderr)
    sys.exit(1)


def ler_conf(caminho):
    kv = {}
    for linha in open(caminho, encoding="utf-8").read().splitlines():
        m = re.match(r'^([A-Z_0-9]+)=(?:"([^"]*)"|(\S*))\s*(?:#.*)?$', linha)
        if m:
            kv[m.group(1)] = m.group(2) if m.group(2) is not None else m.group(3)
    return kv


def entradas_do_repositorio(raiz, plataforma, incluir_em_breve):
    jogos, faltam = [], []
    for conf in glob.glob(os.path.join(raiz, "games", "Pokemon-*", "game.conf")):
        pasta = os.path.dirname(conf)
        chave = os.path.basename(pasta).split("-", 1)[1]
        kv = ler_conf(conf)
        if kv.get("LAUNCHER") == "em-breve" and not incluir_em_breve:
            continue
        if plataforma == "windows":
            caminho, alvo = os.path.join(pasta, "build", "win", kv["BIN"] + ".exe"), "make GAME=%s build-win" % chave
        else:
            caminho, alvo = os.path.join(pasta, "build", "linux", kv["BIN"]), "make GAME=%s build-linux" % chave
        if not os.path.isfile(caminho):
            faltam.append("%s (%s)" % (caminho, alvo))
        jogos.append((int(kv.get("ORDEM", "0") or 0), chave, kv["SYSTEM"], caminho))
    if faltam:
        erro("faltam motores compilados (make -j6 stubs-%s os gera):\n  %s" % (plataforma, "\n  ".join(sorted(faltam))))
    jogos.sort()
    return [(c, s, p) for _, c, s, p in jogos]


def confere_idade(raiz, plataforma):
    """Um motor mais velho que o código dele iria para o launcher sem as mudanças, e nada mais avisaria: `make launcher-windows` não os recompila."""
    def mais_novo(*pastas):
        return max((os.path.getmtime(f), f) for p in pastas for f in glob.glob(os.path.join(raiz, p, "*")) if os.path.isfile(f))
    fontes, velhos = {}, []
    for chave, sistema, caminho in entradas_do_repositorio(raiz, plataforma, False):
        if sistema not in fontes:
            fontes[sistema] = mais_novo("common/src", "systems/%s/src" % sistema)
        if os.path.getmtime(caminho) < fontes[sistema][0]:
            velhos.append("%s (mudou depois: %s)" % (chave, fontes[sistema][1]))
    if velhos:
        erro("%d motores são mais velhos que o código deles; rode antes make -j6 stubs-%s:\n  %s" % (len(velhos), plataforma, "\n  ".join(velhos)))


def confere_politica(chave, caminho, dados):
    if len(dados) > MAX_STUB:
        erro("%s: o motor tem %d bytes, mais que o limite de %d (será que é um executável com ROM?)" % (caminho, len(dados), MAX_STUB))
    cauda = dados[-64:]
    if b"PKNPACK" in cauda:
        erro("%s: já tem um trailer PKNPACK, é um executável com ROM embutida. O launcher nunca leva ROM: use o motor puro (build/win ou build/linux)" % caminho)


def comprime(dados, nivel):
    zstd = shutil.which("zstd")
    if not zstd:
        erro("o programa zstd não está instalado (MSYS2: pacman -S zstd; Ubuntu: apt install zstd)")
    r = subprocess.run([zstd, "-%d" % nivel, "--long=27", "-q", "-c"], input=dados, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if r.returncode != 0:
        erro("o zstd falhou: " + r.stderr.decode("utf-8", "replace"))
    return r.stdout


def main():
    args = sys.argv[1:]
    if args and args[0] == "--confere":
        op = dict(zip(args[1::2], args[2::2]))
        if op.get("--platform") not in ("windows", "linux"):
            erro("--platform é windows ou linux")
        confere_idade(op.get("--root", "."), op["--platform"])
        return
    if not args or args[0].startswith("-"):
        print(__doc__)
        sys.exit(2)
    saida, resto = args[0], args[1:]
    plataforma, raiz, entradas, em_breve, nivel = "windows", ".", [], bool(os.environ.get("LAUNCHER_3DS")), 19
    i = 0
    while i < len(resto):
        a = resto[i]
        if a == "--platform" and i + 1 < len(resto): plataforma = resto[i + 1]; i += 2
        elif a == "--root" and i + 1 < len(resto): raiz = resto[i + 1]; i += 2
        elif a == "--level" and i + 1 < len(resto): nivel = int(resto[i + 1]); i += 2
        elif a == "--entry" and i + 1 < len(resto):
            partes = resto[i + 1].split(":", 2)
            if len(partes) != 3:
                erro("--entry espera CHAVE:SISTEMA:CAMINHO")
            entradas.append((partes[0], partes[1], partes[2])); i += 2
        elif a == "--include-soon": em_breve = True; i += 1
        else: erro("argumento desconhecido: " + a)
    if plataforma not in ("windows", "linux"):
        erro("--platform é windows ou linux")
    if not entradas:
        entradas = entradas_do_repositorio(raiz, plataforma, em_breve)
    if not entradas:
        erro("nenhum motor para empacotar")

    chaves = set()
    for chave, sistema, caminho in entradas:
        if len(chave.encode()) > 31 or not chave:
            erro("chave inválida (1 a 31 bytes): %r" % chave)
        if chave in chaves:
            erro("chave repetida: " + chave)
        chaves.add(chave)
        if sistema not in ORDEM_SISTEMAS:
            erro("%s: sistema desconhecido: %s" % (chave, sistema))

    # um bloco só, com os motores um depois do outro (medido: 28% menor que um bloco por sistema)
    bruto = bytearray()
    itens = []   # (chave, indice do bloco, deslocamento, tamanho, sha256)
    for chave, sistema, caminho in entradas:
        dados = open(caminho, "rb").read()
        confere_politica(chave, caminho, dados)
        itens.append((chave, 0, len(bruto), len(dados), hashlib.sha256(dados).digest()))
        bruto += dados
    blocos = [(bytes(bruto), comprime(bytes(bruto), nivel), "todos")]

    cab = struct.pack("<8sII", MAGIC, len(blocos), len(itens))
    tamanho_indice = len(cab) + 88 * len(itens) + 24 * len(blocos)
    tabela, dados_comp, pos = b"", b"", tamanho_indice
    for bruto, comp, _ in blocos:
        tabela += struct.pack("<QQQ", pos + len(dados_comp), len(comp), len(bruto))
        dados_comp += comp
    ents = b"".join(struct.pack("<32sIIQQ32s", c.encode(), b, 0, off, sz, sha) for c, b, off, sz, sha in itens)
    out = cab + ents + tabela + dados_comp
    os.makedirs(os.path.dirname(os.path.abspath(saida)), exist_ok=True)
    tmp = saida + ".tmp"
    with open(tmp, "wb") as f:
        f.write(out)
    os.replace(tmp, saida)

    print("pack-stubs: %d motores em %d bloco -> %s (%.2f MB)" % (len(itens), len(blocos), saida, len(out) / 1e6))
    print("  descomprimido %.2f MB -> comprimido %.2f MB" % (len(bruto) / 1e6, len(blocos[0][1]) / 1e6))


if __name__ == "__main__":
    main()
