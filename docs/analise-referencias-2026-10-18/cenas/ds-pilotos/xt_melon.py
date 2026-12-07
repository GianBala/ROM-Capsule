"""Oráculo do N2: o Xtransceiver (C-Gear > Wireless) com DUAS instâncias do melonDS (mref_ds_pair, referência fora do repositório), com os mesmos saves do teste do nosso motor.
Uso: xt_melon.py PASTA [ETAPA]    ETAPA = boot | nav | xt (padrão xt: leva as duas até o mundo, abre C-Gear > Wireless > Xtransceiver e deixa buscar por ~12.000 quadros, com capturas). Só lê CÓPIAS dos saves. Ferramenta de teste, código nosso."""
import sys, os, time, shutil, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dspaths
from PIL import Image

pasta = os.path.abspath(sys.argv[1]).replace("\\", "/")
etapa = sys.argv[2] if len(sys.argv) > 2 else "xt"
SAV_A = os.environ.get("XT_SAV_A") or f"{dspaths.REPO}/build/tmp/ds-irmat/live/ir_Black2_White2_friend_iramigo3/a.sav"           # os saves de 26/11 com os amigos registrados pelo IR (CÓPIAS são feitas)
SAV_B = os.environ.get("XT_SAV_B") or f"{dspaths.REPO}/build/tmp/ds-irmat/live/ir_Black2_White2_friend_iramigo3/b-perfil2.sav"
EXE = os.environ.get("MREF_PAIR") or f"{dspaths.REPO}/../ROM-Capsule-refs/oracle/mref_ds_pair.exe"   # compilado de cenas/mref_ds_pair.cpp contra o libcore.a do melonDS (referência fora do repositório)
os.makedirs(pasta, exist_ok=True)
D = [f"{pasta}/a", f"{pasta}/b"]
for d in D:
    shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
shutil.copy(SAV_A, f"{pasta}/black2.sav")
shutil.copy(SAV_B, f"{pasta}/white2.sav")
env = dict(os.environ, PAIR_LOG="1", PATH="C:/msys64/mingw64/bin;" + os.environ.get("PATH", ""))   # as DLLs do MinGW (libstdc++, zstd, slirp)
p = subprocess.Popen([EXE, dspaths.rom("Black2"), f"{pasta}/black2.sav", D[0], dspaths.rom("White2"), f"{pasta}/white2.sav", D[1]],
                     stdout=open(f"{pasta}/pair.out", "w"), stderr=open(f"{pasta}/pair.err", "w"), env=env)
_id = [0]


def send(i, line):
    _id[0] += 1
    with open(f"{D[i]}/cmd.txt", "ab") as f: f.write(f"{_id[0]} {line}\n".encode())
    return _id[0]


def wait(i, k, tmo=1800):
    t0 = time.time()
    while time.time() - t0 < tmo:
        try:
            for l in open(f"{D[i]}/out.txt", errors="replace").read().splitlines():
                if l.startswith(f"{k} "): return l
        except FileNotFoundError: pass
        if p.poll() is not None: raise RuntimeError("o par morreu: veja pair.err")
        time.sleep(0.01)
    raise RuntimeError("tempo esgotado")


def todas(line):
    ids = [(i, send(i, line)) for i in (0, 1)]
    return [wait(i, k) for i, k in ids]


def run(n): return todas(f"run {n}")
def key(i, b, h=4): wait(i, send(i, f"key {b} {h}"))
def tap(i, x, y, h=8): wait(i, send(i, f"tap {x} {y} {h}"))


def shot(nome):
    ims = []
    for i in (0, 1):
        f = f"{pasta}/{nome}_{i}.ppm"
        wait(i, send(i, f"shot {f}"))
        ims.append(Image.open(f).convert("RGB"))
    w = Image.new("RGB", (256 * 2 + 8, 384), (255, 0, 255))
    w.paste(ims[0], (0, 0)); w.paste(ims[1], (264, 0))
    w.save(f"{pasta}/{nome}.png")


try:
    t0 = time.time()
    print(run(2700), flush=True); shot("boot")
    print(f"boot em {time.time() - t0:.0f} s", flush=True)
    if etapa in ("nav", "xt", "xtpc"):
        for n in range(9 if etapa in ("xt", "xtpc") else 14):
            for i in (0, 1): key(i, "start" if n % 2 == 0 else "a", 4)
            run(200)
            if n % 3 == 2: shot(f"nav{n}")
        if etapa == "xtpc":                                        # amostra os PCs do ARM9 e do ARM7 durante a busca e despeja a RAM (para desmontar o laço de espera)
            run(120)
            tap(0, 186, 58); tap(1, 186, 58); run(400); run(300)
            tap(0, 190, 66); tap(1, 190, 66); run(600); shot("xtpc_inicio")
            amostras = [[], []]
            for k in range(60):
                run(97)
                for i in (0, 1):
                    l = wait(i, send(i, "regs")); amostras[i].append(l)
            for i in (0, 1):
                open(f"{pasta}/pcs_{i}.txt", "w").write(chr(10).join(amostras[i]))
            ids = [(i, send(i, f"dump 9 0x02000000 0x400000 {pasta}/ram9_{i}.bin")) for i in (0, 1)]
            for i, k in ids: wait(i, k)
            ids = [(i, send(i, f"dump 7 0x02000000 0x400000 {pasta}/ram7_{i}.bin")) for i in (0, 1)]
            for i, k in ids: wait(i, k)
            shot("xtpc_fim")
        if etapa == "xt":
            run(120)
            tap(0, 186, 58); tap(1, 186, 58); run(400); run(300); shot("wl")
            tap(0, 190, 66); tap(1, 190, 66); run(600); shot("xt_inicio")
            run(1500); shot("xt_meio")
            run(1500); shot("xt_fim")
            for k in range(4): run(2500); shot(f"xt_t{k}")
            print(todas("info"), flush=True)
    elif etapa != "boot":
        def kk(b, r):
            key(0, b); key(1, b); run(r)
        for b, r in (("start", 150), ("a", 150), ("a", 150), ("a", 250), ("a", 250), ("a", 300)): kk(b, r)
        shot("menu")
        tap(0, 186, 58); tap(1, 186, 58); run(400); run(600); shot("wl")
        tap(0, 190, 66); tap(1, 190, 66); run(600); shot("xt_inicio")
        print("na busca; roda mais 2500 quadros", flush=True)
        run(2500); shot("xt_fim")
        print(todas("info"), flush=True)
        print(f"pronto em {time.time() - t0:.0f} s", flush=True)
finally:
    for i in (0, 1):
        try: send(i, "quit")
        except Exception: pass
    time.sleep(1)
    if p.poll() is None: p.kill()
