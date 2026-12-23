#!/usr/bin/env python3
"""Verificação por mutação: planta defeitos conhecidos numa cópia do código e confirma que a suíte de testes os pega.
Uso: common/scripts/mutation-check.py <sistema> [padrão]   (gb, gbc, gba, nds ou 3ds; o padrão filtra pelo nome da mutação)
As mutações vêm de systems/<sistema>/mutations.py e de common/mutations.py (arquivos comuns; rodam contra a suíte de cada sistema).
Cada defeito é uma troca de texto exata (precisa aparecer uma única vez); se o texto mudar, a mutação é recusada em vez de passar
em silêncio. O arquivo "src/<x>" vale para systems/<sistema>/src/<x> ou, se não existir lá, common/src/<x>.
MUT_MAKE_ARGS (opcional) acrescenta argumentos ao make, por exemplo SDL="..." onde não há pkg-config (Windows).
MUT_UBSAN=1 roda só os mutantes "ubsan-*" (precisam de MUT_MAKE_ARGS com CC=clang e CFLAGS com -fsanitize=undefined -fno-sanitize-recover=undefined).
As mutações "posix-*" são de código que só existe fora do Windows: lá são puladas (rodam no Linux).
As mutações "win-*" são de código que só existe no Windows: fora dele são puladas.
MUT_SHARD=K/N (opcional) roda só as mutações de índice ≡ K (mod N): N processos com K = 0..N-1 cobrem tudo, em paralelo.
Resultado: "pego" (algum teste falhou ou o build quebrou) ou "ESCAPOU"."""
import importlib.util, os, re, shlex, shutil, subprocess, sys, tempfile

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if len(sys.argv) < 2 or sys.argv[1] not in ("gb", "gbc", "gba", "nds", "3ds"):
    sys.exit(__doc__)
sis = sys.argv[1]
filtro = sys.argv[2] if len(sys.argv) > 2 else ""


def carregar(caminho):
    spec = importlib.util.spec_from_file_location("mut", caminho)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod.M


COMUM = carregar(f"{RAIZ}/common/mutations.py") # o 3DS só roda as mutações comuns que o citam no 5º item (o menu e o relógio têm os testes no input_test do DS; layout, filtro, ritmo e som do turbo, no frontend_test de todos)
M = carregar(f"{RAIZ}/systems/{sis}/mutations.py") + [m[:4] for m in COMUM if (len(m) < 5 and sis != "3ds") or (len(m) >= 5 and sis in m[4])]
ref = re.search(r"^SYS_REF\s*:=\s*(\S+)", open(f"{RAIZ}/systems/{sis}/system.mk").read(), re.M).group(1)
alvos = re.search(r"^SYS_TESTS\s*:=\s*(.+)$", open(f"{RAIZ}/systems/{sis}/system.mk").read(), re.M).group(1).split("#")[0].split()


def run(cmd, cwd, timeout=None):
    try:
        return subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", timeout=timeout)
    except subprocess.TimeoutExpired:
        return None


def copia(d):
    """o mínimo para compilar e testar o sistema: Makefile, common/, systems/<sistema>/ e o jogo de referência (game.conf, icon.h)"""
    shutil.copy(f"{RAIZ}/Makefile", d)
    shutil.copytree(f"{RAIZ}/common", f"{d}/common", ignore=shutil.ignore_patterns("__pycache__"))
    shutil.copytree(f"{RAIZ}/systems/{sis}", f"{d}/systems/{sis}", ignore=shutil.ignore_patterns("__pycache__"))
    os.makedirs(f"{d}/games/Pokemon-{ref}")
    os.makedirs(f"{d}/build/tmp", exist_ok=True) # pasta dos arquivos temporários dos testes (common/tests/testcompat.h)
    for f in ("game.conf", "icon.h"):
        shutil.copy(f"{RAIZ}/games/Pokemon-{ref}/{f}", f"{d}/games/Pokemon-{ref}/{f}")


def compila_e_roda(d):
    """(compilou, resultados dos testes; None = travou)"""
    b = run(["make", "-s", f"SYS={sis}"] + shlex.split(os.environ.get("MUT_MAKE_ARGS", "")) + [f"build/{sis}/{a}" for a in alvos], d)
    if b.returncode != 0:
        return False, []
    return True, [run([os.path.join(d, "build", sis, a)], d, 120) for a in alvos] # caminho absoluto: no Windows um relativo seria resolvido contra o diretório do próprio script, e rodaria o binário errado


def base_passa():
    """A base (sem defeito) tem de passar: senão toda mutação pareceria "pega" por causa de um teste que já falhava."""
    with tempfile.TemporaryDirectory(prefix="mut_base_") as d:
        copia(d)
        ok, rs = compila_e_roda(d)
        return ok and all(r is not None and r.returncode == 0 for r in rs)


if not base_passa():
    print("A base não passa nos testes (ou não compila): as mutações não valem. Corrija os testes antes.")
    sys.exit(2)

escaparam = 0
shard = tuple(int(x) for x in os.environ["MUT_SHARD"].split("/")) if os.environ.get("MUT_SHARD") else (0, 1)
for idx, (nome, arq, velho, novo) in enumerate(M):
    if filtro and filtro not in nome:
        continue
    if idx % shard[1] != shard[0]:
        continue
    if nome.startswith("posix-") and os.name == "nt" or nome.startswith("win-") and os.name != "nt":
        continue
    if nome.startswith("ubsan-") != bool(os.environ.get("MUT_UBSAN")):
        continue # os "ubsan-*" são comportamento indefinido que só o UBSan vê: rodam só com MUT_UBSAN=1 (e um CC com -fsanitize=undefined em MUT_MAKE_ARGS); os outros, só sem ele
    with tempfile.TemporaryDirectory(prefix="mut_") as d:
        copia(d)
        alvo = arq
        if arq.startswith("src/"):
            alvo = f"systems/{sis}/{arq}" if os.path.exists(f"{d}/systems/{sis}/{arq}") else f"common/{arq}"
        p = os.path.join(d, alvo)
        txt = open(p, encoding="utf-8").read()
        if txt.count(velho) != 1:
            print(f"{nome:22} RECUSADA: o texto aparece {txt.count(velho)} vez(es) em {arq}")
            escaparam += 1
            continue
        open(p, "w", encoding="utf-8").write(txt.replace(velho, novo))
        ok, rs = compila_e_roda(d)
        if not ok:
            print(f"{nome:22} pego (o build quebrou)")
            continue
        if any(r is None for r in rs):
            print(f"{nome:22} pego (os testes travaram)")
            continue
        falhas = [l[len("FALHOU: "):] for r in rs for l in r.stdout.splitlines() if l.startswith("FALHOU: ")]
        if all(r.returncode == 0 for r in rs):
            print(f"{nome:22} ESCAPOU: nenhum teste falhou")
            escaparam += 1
        else:
            print(f"{nome:22} pego por: {falhas[0] if falhas else 'saída com erro'}")
sys.exit(1 if escaparam else 0)
