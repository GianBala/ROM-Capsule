#!/usr/bin/env python3
"""Fuzz de ROM: abre cada jogo sem janela com ROMs truncadas, com o cabeçalho e o corpo corrompidos, de tipo errado e com lixo, e confere que o
programa NUNCA cai (violação de acesso, abort, sanitizador) nem trava (tempo esgotado). Recusar a ROM com mensagem e código de saída diferente de 0 é o
comportamento certo; abrir e rodar uma ROM estragada também (o jogo pode travar DENTRO do emulado, mas o emulador tem de seguir vivo e sair no fim).

Uso: fuzz_rom.py [--seed N] [--trials N] [--frames N] [--timeout S] [--only Jogo,Jogo] [--tmp PASTA]
Roda na raiz do projeto, com os jogos já compilados (make GAME=<Jogo> build) e as ROMs em Pokemon-<Jogo>/rom/. Funciona no Linux e no Windows:
no Windows, um código de saída com os 4 bits altos 0xC (NTSTATUS de erro: 0xC0000005 etc.) conta como queda; no Linux, sinal (código negativo) ou 134/139.
Cópias da ROM e saves de trabalho ficam em --tmp (padrão: build/fuzz_rom); NUNCA toca nos saves do usuário (usa --save e --config na pasta de trabalho)."""
import argparse, os, random, shutil, subprocess, sys, time

RAIZ = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
WIN = os.name == "nt"


def conf(jogo):
    d = {}
    for l in open(os.path.join(RAIZ, f"Pokemon-{jogo}", "game.conf"), encoding="utf-8"):
        l = l.split("#")[0].strip()
        if "=" in l and not l.startswith("export"):
            k, v = l.split("=", 1)
            d[k.strip()] = v.strip().strip('"')
    return d


def jogos_disponiveis():
    r = []
    for n in sorted(os.listdir(RAIZ)):
        if not n.startswith("Pokemon-") or not os.path.isfile(os.path.join(RAIZ, n, "game.conf")):
            continue
        j = n[len("Pokemon-"):]
        c = conf(j)
        if c.get("SYSTEM") == "3ds":
            continue
        exe = os.path.join(RAIZ, n, "build", c["BIN"] + (".exe" if WIN else ""))
        rom = os.path.join(RAIZ, n, "rom", c["ROM"])
        if os.path.isfile(exe) and os.path.isfile(rom):
            r.append((j, c["SYSTEM"], exe, rom))
    return r


def caiu(rc):
    if WIN:
        return rc >= 0xC0000000 or rc == 3  # 3 = abort() do MSVCRT
    return rc < 0 or rc in (134, 139)


def roda(exe, rom, tmp, frames, timeout):
    for f in os.listdir(tmp):
        if f.startswith("t."):
            os.remove(os.path.join(tmp, f))
    t = time.time()
    try:
        p = subprocess.run([exe, rom, "--headless", "--frames", str(frames), "--save", os.path.join(tmp, "t.sav"), "--config", os.path.join(tmp, "t.cfg")],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout, errors="replace")
    except subprocess.TimeoutExpired:
        return "TRAVOU", None, time.time() - t, ""
    saida = (p.stdout or "").strip().splitlines()
    return ("CAIU" if caiu(p.returncode) else ("rodou" if p.returncode == 0 else "recusada")), p.returncode, time.time() - t, (saida[-1] if saida else "")[:120]


def variantes(rom, rng, trials, tipo_errado, grande):
    """gera (nome, bytes) das ROMs estragadas; `grande` limita a quantidade para ROMs de centenas de MB"""
    d = open(rom, "rb").read()
    n = len(d)
    cortes = sorted(c for c in {0, 1, 2, 16, 0x100, 0x14F, 0x150, 0x151, 0x1FF, 0x200, 0x4000, 0x8000, 0x4000 * 3, n // 2, n - 1, n - 0x200} if 0 <= c < n)
    out = [(f"trunc_{c:#x}", d[:c]) for c in cortes]
    out.append(("zeros", bytes(min(n, 0x80000))))
    out.append(("ff", b"\xff" * min(n, 0x80000)))
    out.append(("lixo_aleatorio", bytes(rng.randrange(256) for _ in range(min(n, 0x40000)))))
    out.append(("texto", b"isto nao e uma rom\n" * 100))
    for t_nome, t_dados in tipo_errado:
        out.append((f"tipo_errado_{t_nome}", t_dados))
    for i in range(trials if not grande else max(2, trials // 8)):
        b = bytearray(d)
        for _ in range(rng.choice([1, 2, 4, 8, 16])):
            b[rng.randrange(0, min(n, 0x200))] = rng.randrange(256)  # cabeçalho
        out.append((f"cab_{i}", bytes(b)))
    for i in range(trials if not grande else max(2, trials // 8)):
        b = bytearray(d)
        for _ in range(rng.choice([10, 100, 1000, 10000])):
            b[rng.randrange(0, n)] = rng.randrange(256)  # corpo
        out.append((f"corpo_{i}", bytes(b)))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--trials", type=int, default=24)
    ap.add_argument("--frames", type=int, default=120)
    ap.add_argument("--timeout", type=int, default=120)
    ap.add_argument("--only", default="")
    ap.add_argument("--tmp", default=os.path.join(RAIZ, "build", "fuzz_rom"))
    a = ap.parse_args()
    os.makedirs(a.tmp, exist_ok=True)
    js = jogos_disponiveis()
    if a.only:
        js = [j for j in js if j[0] in a.only.split(",")]
    if not js:
        sys.exit("nenhum jogo compilado com ROM presente")
    # amostras de ROMs de outros sistemas, para o "tipo errado"
    amostra = {}
    for j, s, exe, rom in js:
        amostra.setdefault(s, (j, open(rom, "rb").read(0x20000)))
    falhas = 0
    print(f"semente {a.seed}, {a.trials} variantes de cabeçalho e de corpo por jogo, {a.frames} quadros, tempo máximo {a.timeout}s\n")
    for j, s, exe, rom in js:
        rng = random.Random(f"{a.seed}-{j}")
        grande = os.path.getsize(rom) > 16 * 1024 * 1024
        errados = [(f"{os_}_{jj}", dados) for os_, (jj, dados) in amostra.items() if os_ != s]
        cont = {"rodou": 0, "recusada": 0, "CAIU": 0, "TRAVOU": 0}
        ruins = []
        copia = os.path.join(a.tmp, "rom_estragada" + os.path.splitext(rom)[1])
        for nome, dados in variantes(rom, rng, a.trials, errados, grande):
            with open(copia, "wb") as f:
                f.write(dados)
            r, rc, dt, ultima = roda(exe, copia, a.tmp, a.frames, a.timeout)
            cont[r] += 1
            if r in ("CAIU", "TRAVOU"):
                ruins.append((nome, r, rc, ultima))
        falhas += cont["CAIU"] + cont["TRAVOU"]
        print(f"{j:11} ({s:3}) {sum(cont.values()):3} variantes: rodou={cont['rodou']:3} recusada={cont['recusada']:3} CAIU={cont['CAIU']} TRAVOU={cont['TRAVOU']}")
        for nome, r, rc, ultima in ruins:
            print(f"    {r:6} {nome:22} rc={rc} {ultima}")
        sys.stdout.flush()
    if os.path.exists(copia):
        os.remove(copia)
    print("\nRESULTADO:", "nenhuma queda nem travamento" if not falhas else f"{falhas} caso(s) ruim(ns)")
    sys.exit(1 if falhas else 0)


if __name__ == "__main__":
    main()
