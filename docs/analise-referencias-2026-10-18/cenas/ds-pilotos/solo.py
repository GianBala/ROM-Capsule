"""Um jogo do DS sozinho em modo remoto (sem link), para dirigir cenas de uma janela só: Pal Park (cartucho de GBA no slot 2), capturas do que o jogo manda ao ar, etc.
Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS (o original nunca é aberto pelo emulador).

  solo.py serve PASTA EXE ROM SAVE [opções do motor...]   (rodar em segundo plano: sobe o jogo em modo remoto e espera o arquivo PASTA/stop)
  solo.py PASTA run N | key BOTAO [H] | tap X Y [H] | drag X0 Y0 X1 Y1 [QUADROS [PARADA]] | release | shot [ESCALA] | save | info | quit | script ARQUIVO | dump CPU ENDERECO TAMANHO ARQUIVO
`shot` grava PASTA/shots/NNNN.png (as duas telas empilhadas) e PASTA/view.png; `script` lê um comando por linha (# começa comentário).
Variáveis: CLOCK=AAAA-MM-DDTHH:MM (padrão 2026-11-18T12:00), SOLO_ENV=VAR=VAL,VAR=VAL (ambiente extra do jogo, ex.: POKE_S2_LOG=arq|max)."""
import sys, os, time, subprocess, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dspaths
from PIL import Image

SDL = dspaths.SDL2_BIN


def serve(pasta, exe, rom, sav, extra):
    os.makedirs(pasta, exist_ok=True)
    for f in ("cmd.txt", "out.txt", "stop", "id.txt"):
        try: os.remove(f"{pasta}/{f}")
        except FileNotFoundError: pass
    os.makedirs(f"{pasta}/shots", exist_ok=True)
    open(f"{pasta}/id.txt", "w").write("0")
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", MSYS2_ARG_CONV_EXCL="*", POKE_CLOCK_EMU="1")
    env["PATH"] = SDL + os.pathsep + env["PATH"]
    for kv in filter(None, os.environ.get("SOLO_ENV", "").split(",")):
        k, v = kv.split("=", 1); env[k] = v
    a = [exe, rom, "--headless", "--remote", os.path.abspath(pasta).replace("\\", "/"), "--save", sav, "--clock", os.environ.get("CLOCK", "2026-11-18T12:00")] + extra
    if "--link-sock" in extra: a, env = dspaths.lan(a, env, extra[extra.index("--link-sock") + 1], os.path.basename(pasta))
    if os.environ.get("REMOTO_R"): env.pop("POKE_AIR_PORTS", None)   # o par está em outro computador: valem as portas de sempre
    p = subprocess.Popen(a, env=env, stderr=open(f"{pasta}/err.txt", "w"), stdout=subprocess.DEVNULL)
    print("pronto", flush=True)
    while p.poll() is None and not os.path.exists(f"{pasta}/stop"): time.sleep(0.5)
    if p.poll() is None: p.kill()


def _id(pasta):
    f = f"{pasta}/id.txt"; n = int(open(f).read() or 0) + 1; open(f, "w").write(str(n)); return n


def send(pasta, line):
    i = _id(pasta)
    with open(f"{pasta}/cmd.txt", "ab") as f: f.write(f"{i} {line}\n".encode())
    return i


def wait(pasta, i, tmo=900):
    t0 = time.time()
    while time.time() - t0 < tmo:
        try:
            for l in open(f"{pasta}/out.txt", errors="replace").read().splitlines():
                if l.startswith(f"{i} "): return l
        except FileNotFoundError: pass
        time.sleep(0.02)
    raise SystemExit(f"tempo esgotado esperando {i}")


def shot(pasta, esc=1.0):
    n = len(glob.glob(f"{pasta}/shots/*.png")) + 1
    ppm = os.path.abspath(f"{pasta}/shots/{n:04d}.ppm").replace("\\", "/")
    wait(pasta, send(pasta, f"shot {ppm}"))
    im = Image.open(ppm).convert("RGB"); os.remove(ppm)
    if esc != 1: im = im.resize((int(im.width * esc), int(im.height * esc)), Image.NEAREST)
    im.save(f"{pasta}/shots/{n:04d}.png"); im.save(f"{pasta}/view.png")
    return n


def cmd(pasta, a):
    c = a[0]
    if c == "run": print(wait(pasta, send(pasta, f"run {a[1]}")))
    elif c == "key": print(wait(pasta, send(pasta, f"key {a[1]} {a[2] if len(a) > 2 else 4}")))
    elif c == "tap": print(wait(pasta, send(pasta, f"tap {a[1]} {a[2]} {a[3] if len(a) > 3 else 8}")))
    elif c == "release": print(wait(pasta, send(pasta, "release")))   # solta a caneta agora
    elif c == "drag": print(wait(pasta, send(pasta, f"drag {a[1]} {a[2]} {a[3]} {a[4]} {a[5] if len(a) > 5 else 12} {a[6] if len(a) > 6 else 0}")))   # drag X0 Y0 X1 Y1 [QUADROS [PARADA]]: a caneta anda em linha reta (arrastar e soltar)
    elif c == "shot": print("view:", pasta + "/view.png", shot(pasta, float(a[1]) if len(a) > 1 else 1))
    elif c in ("save", "info"): print(wait(pasta, send(pasta, c)))
    elif c == "dump": print(wait(pasta, send(pasta, "dump " + " ".join(a[1:]))))
    elif c == "quit":
        print(wait(pasta, send(pasta, "quit"))); open(f"{pasta}/stop", "w").write("1")
    elif c == "script":
        for l in open(a[1], encoding="utf-8").read().splitlines():
            l = l.split("#")[0].strip()
            if l: cmd(pasta, l.split())
    else: raise SystemExit("comando desconhecido: " + c)


if __name__ == "__main__":
    if sys.argv[1] == "serve": serve(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5], sys.argv[6:])
    else: cmd(sys.argv[1], sys.argv[2:])
