#!/usr/bin/env python3
"""F4: o bloco de motores (launcher/tools/pack-stubs.py + launcher/core/stubs.c, pelo pkn-pack).

Uso: stubs_test.py CAMINHO_DO_PKN_PACK
  1. motores sintéticos (vários sistemas, tamanhos diferentes) -> bloco -> `stubs list` e `stubs extract`: cada motor volta idêntico, byte a byte;
  2. a política: um executável com ROM embutida (trailer PKNPACK), um motor grande demais, chave repetida e sistema desconhecido são recusados;
  3. o bloco corrompido (bytes trocados, trechos zerados, truncado) nunca trava o leitor: sai com 0 ou 2, e quando sai com 0 o motor extraído é idêntico ao original;
  4. se os motores de verdade estiverem compilados (make -j6 stubs-windows / stubs-linux), os 28 jogos viram um bloco de até 10 MB e cada motor volta com o SHA-256 certo.
"""
import glob
import hashlib
import os
import random
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
PACK = os.path.join(ROOT, "launcher", "tools", "pack-stubs.py")
CLI = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "build", "launcher", "core-" + ("windows" if os.name == "nt" else "linux"), "pkn-pack" + (".exe" if os.name == "nt" else ""))
W = os.path.join(ROOT, "build", "tmp", "launcher-stubs")
falhas = checks = 0


def ok(cond, msg):
    global falhas, checks
    checks += 1
    if not cond:
        falhas += 1
        print("FALHOU    " + msg)


def run(args, **kw):
    """roda um programa. O ASan do GCC 9 às vezes cai na partida com o ASLR de 32 bits dos kernels novos (um segfault dentro do próprio ASan, não é defeito do código):
    com handle_segv=0 ele morre na hora (código -11) em vez de entrar num laço, e até 6 tentativas absorvem o sorteio ruim; um erro de memória de verdade é relatado pela
    instrumentação (e vem com saída diferente), e um segfault que se repete nas 6 tentativas continua sendo falha."""
    env = dict(os.environ)
    env["ASAN_OPTIONS"] = (env["ASAN_OPTIONS"] + ":" if env.get("ASAN_OPTIONS") else "") + "handle_segv=0"
    for tentativa in range(6):
        try:
            r = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=20, env=env, **kw)
        except subprocess.TimeoutExpired:
            if tentativa == 5:
                raise
            continue
        travou = r.returncode in (-11, 139) or (b"DEADLYSIGNAL" in r.stderr and r.returncode != 0)
        if travou and tentativa < 5:
            continue
        return r


def pack(saida, entradas=None, extra=()):
    args = [sys.executable, PACK, saida]
    for e in entradas or []:
        args += ["--entry", e]
    return run(args + list(extra))


def lista(blob):
    r = run([CLI, "stubs", "list", blob])
    return r.returncode, [l.split("\t") for l in r.stdout.decode().splitlines() if l]


def codigo_falso(n, seed, base):
    """parecido com um motor: trechos repetidos (como o código comum aos motores) misturados com bytes aleatórios"""
    rnd = random.Random(seed)
    parte = random.Random(base).getrandbits(8 * 4096).to_bytes(4096, "little")
    out = bytearray()
    while len(out) < n:
        out += parte if rnd.random() < 0.5 else rnd.getrandbits(8 * 512).to_bytes(512, "little")
    return bytes(out[:n])


def main():
    os.makedirs(W, exist_ok=True)
    for f in glob.glob(os.path.join(W, "*")):
        if os.path.isfile(f):
            os.remove(f)

    # --- 1: ida e volta ---
    motores = [("Red", "gb", 120000), ("Blue", "gb", 130000), ("Gold", "gbc", 200000), ("FireRed", "gba", 2300000),
               ("HeartGold", "nds", 2400000), ("Black", "nds", 2500000), ("UmByte", "gbc", 1)]
    originais, entradas = {}, []
    for i, (chave, sistema, n) in enumerate(motores):
        caminho = os.path.join(W, chave + ".bin")
        originais[chave] = codigo_falso(n, 100 + i, sistema)
        open(caminho, "wb").write(originais[chave])
        entradas.append("%s:%s:%s" % (chave, sistema, caminho))
    blob = os.path.join(W, "stubs.bin")
    r = pack(blob, entradas)
    ok(r.returncode == 0, "pack-stubs falhou: " + r.stderr.decode())
    rc, itens = lista(blob)
    esperado = ["Red", "Blue", "Gold", "FireRed", "HeartGold", "Black", "UmByte"]  # a ordem das entradas (no repositório, a do catálogo)
    ok(rc == 0 and [x[0] for x in itens] == esperado, "ordem da lista: %s" % [x[0] for x in itens])
    ok(all(int(t) == len(originais[k]) for k, t in itens), "os tamanhos da lista não batem")
    for chave, _, _ in motores:
        saida = os.path.join(W, "sai-" + chave + ".exe")
        r = run([CLI, "stubs", "extract", blob, chave, saida])
        ok(r.returncode == 0 and os.path.isfile(saida) and open(saida, "rb").read() == originais[chave], "o motor %s não voltou idêntico (%s)" % (chave, r.stderr.decode()))
        if os.name != "nt":
            ok(os.access(saida, os.X_OK), "o motor extraído de %s não é executável" % chave)
        ok(not os.path.exists(saida + ".tmp"), "sobrou %s.tmp" % chave)
    r = run([CLI, "stubs", "extract", blob, "NaoExiste", os.path.join(W, "x")])
    ok(r.returncode == 2 and b"NaoExiste" in r.stderr, "um motor inexistente devia dar erro 2")
    r = run([CLI, "stubs", "extract", blob, "Red", os.path.join(W, "pasta-que-nao-existe", "x")])
    ok(r.returncode == 2, "gravar numa pasta inexistente devia dar erro 2")
    # refazer por cima troca o arquivo inteiro
    saida = os.path.join(W, "sai-Red.exe")
    open(saida, "wb").write(b"velho")
    r = run([CLI, "stubs", "extract", blob, "Red", saida])
    ok(r.returncode == 0 and open(saida, "rb").read() == originais["Red"], "extrair por cima do arquivo antigo")

    # --- 2: a política ---
    r = run([CLI, "build", "--v1", "--stub", os.path.join(W, "Red.bin"), "--rom", os.path.join(W, "Blue.bin"), "--ext", "gb", "--out", os.path.join(W, "comrom.exe")])
    ok(r.returncode == 0, "não consegui montar o executável com ROM do teste")
    r = pack(os.path.join(W, "ruim1.bin"), ["Red:gb:" + os.path.join(W, "comrom.exe")])
    ok(r.returncode != 0 and b"PKNPACK" in r.stderr and not os.path.exists(os.path.join(W, "ruim1.bin")), "devia recusar o executável com ROM embutida")
    grande = os.path.join(W, "grande.bin")
    open(grande, "wb").write(bytes(9 << 20))
    r = pack(os.path.join(W, "ruim2.bin"), ["Red:gb:" + grande])
    ok(r.returncode != 0 and b"limite" in r.stderr, "devia recusar o motor de mais de 8 MiB")
    r = pack(os.path.join(W, "ruim3.bin"), ["Red:gb:" + os.path.join(W, "Red.bin"), "Red:gb:" + os.path.join(W, "Blue.bin")])
    ok(r.returncode != 0 and b"repetida" in r.stderr, "devia recusar a chave repetida")
    r = pack(os.path.join(W, "ruim4.bin"), ["Red:psp:" + os.path.join(W, "Red.bin")])
    ok(r.returncode != 0 and b"sistema" in r.stderr, "devia recusar o sistema desconhecido")
    r = pack(os.path.join(W, "ruim5.bin"), ["Red:gb:" + os.path.join(W, "nao-existe.bin")])
    ok(r.returncode != 0, "devia falhar com o motor ausente")

    # --- 3: o bloco corrompido nunca trava o leitor ---
    bom = open(blob, "rb").read()
    rnd = random.Random(2026)
    chaves = [k for k, _, _ in motores]
    for it in range(150):
        b = bytearray(bom)
        tipo = rnd.choice(["trocar", "trocar", "zerar", "cortar", "indice"])
        if tipo == "trocar":
            for _ in range(rnd.randint(1, 3)):
                b[rnd.randrange(len(b))] ^= rnd.randint(1, 255)
        elif tipo == "indice":  # o cabeçalho e o índice são o que o leitor mais interpreta
            for _ in range(rnd.randint(1, 3)):
                b[rnd.randrange(16 + 88 * len(motores) + 24 * 4)] = rnd.randint(0, 255)
        elif tipo == "zerar":
            p = rnd.randrange(len(b))
            b[p:p + rnd.randint(1, 16)] = bytes(rnd.randint(1, 16))[:len(b[p:p + 16])]
        else:
            b = b[:rnd.randrange(len(b))]
        mut = os.path.join(W, "mut.bin")
        open(mut, "wb").write(bytes(b))
        r = run([CLI, "stubs", "list", mut])
        ok(r.returncode in (0, 2), "mutação %d (%s): list saiu com %d (travou?)" % (it, tipo, r.returncode))
        if r.returncode != 0:
            continue
        for chave in rnd.sample(chaves, 2):
            saida = os.path.join(W, "mut-sai.bin")
            if os.path.exists(saida):
                os.remove(saida)
            r = run([CLI, "stubs", "extract", mut, chave, saida])
            ok(r.returncode in (0, 2), "mutação %d (%s): extract %s saiu com %d (travou?)" % (it, tipo, chave, r.returncode))
            if r.returncode == 0:
                ok(open(saida, "rb").read() == originais[chave], "mutação %d (%s): extract %s aceitou um bloco corrompido e entregou um motor diferente" % (it, tipo, chave))

    # --- 4: os motores de verdade, se estiverem compilados ---
    plat = "windows" if os.name == "nt" else "linux"
    sub, ext = ("win", ".exe") if plat == "windows" else ("linux", "")
    jogos = []
    for conf in sorted(glob.glob(os.path.join(ROOT, "games", "Pokemon-*", "game.conf"))):
        txt = open(conf, encoding="utf-8").read()
        if "LAUNCHER=em-breve" in txt:
            continue
        binn = next(l.split("=", 1)[1].strip() for l in txt.splitlines() if l.startswith("BIN="))
        jogos.append((os.path.basename(os.path.dirname(conf))[8:], os.path.join(os.path.dirname(conf), "build", sub, binn + ext)))
    if jogos and all(os.path.isfile(p) for _, p in jogos):
        real = os.path.join(W, "real.bin")
        r = pack(real, extra=["--platform", plat, "--root", ROOT])
        ok(r.returncode == 0, "pack-stubs com os motores reais falhou: " + r.stderr.decode())
        print(r.stdout.decode().rstrip())
        tam = os.path.getsize(real)
        ok(tam <= 10_000_000, "o bloco dos %d motores tem %.2f MB (o orçamento é 10 MB)" % (len(jogos), tam / 1e6))
        rc, itens = lista(real)
        ok(rc == 0 and sorted(x[0] for x in itens) == sorted(k for k, _ in jogos), "o bloco real não tem exatamente os %d jogos" % len(jogos))
        for chave, caminho in jogos:
            saida = os.path.join(W, "real-" + chave + ext)
            r = run([CLI, "stubs", "extract", real, chave, saida])
            ok(r.returncode == 0 and hashlib.sha256(open(saida, "rb").read()).digest() == hashlib.sha256(open(caminho, "rb").read()).digest(),
               "o motor real de %s não voltou idêntico" % chave)
            os.remove(saida)
    else:
        print("pulado    os motores reais (make -j6 stubs-%s os compila)" % plat)

    print("%d verificações, %d falhas" % (checks, falhas))
    sys.exit(1 if falhas else 0)


if __name__ == "__main__":
    main()
