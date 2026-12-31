# live.py serve PASTA JOGO_A JOGO_B      (rodar com run_in_background: sobe os dois processos do par em modo remoto e espera)
# live.py PASTA run N | key a|b BOTAO [H] | tap a|b X Y [H] | shot [escala] | save | info | quit | script ARQUIVO
# Os dois jogos andam juntos (lockstep): "run N" vale para os dois. "key"/"tap" valem para um só e entram no quadro atual.
import sys, os, time, subprocess, shutil, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dspaths
from PIL import Image
import dspaths; R = dspaths.REPO
SDL = dspaths.SDL2_BIN
BIN = {"HeartGold": "pokeheartgold", "SoulSilver": "pokesoulsilver", "Diamond": "pokediamond", "Pearl": "pokepearl", "Platinum": "pokeplatinum", "Black": "pokeblack", "White": "pokewhite", "Black2": "pokeblack2", "White2": "pokewhite2"}
NOME = {"Black2": "Black Version 2", "White2": "White Version 2"}
def rom(g): return dspaths.rom(g)
def orig_sav(g): return dspaths.orig_sav(g)
def ab(x): return "a" if x.lower().startswith("a") else "b"

def serve(pasta, ga, gb):
    os.makedirs(pasta, exist_ok=True)
    for t, g, sv in (("a", ga, "a.sav"), ("b", gb, "b-perfil2.sav")):
        d = f"{pasta}/r{t}"; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
        shutil.copy(os.environ.get("SAV_" + t.upper()) or orig_sav(g), f"{pasta}/{sv}")   # SAV_A / SAV_B: save de origem no lugar do original do jogo
    shutil.rmtree(f"{pasta}/shots", ignore_errors=True); os.makedirs(f"{pasta}/shots")
    open(f"{pasta}/id.txt", "w").write("0")
    if os.path.exists(f"{pasta}/stop"): os.remove(f"{pasta}/stop")   # sobra do quit da sessão anterior: sem apagar, o servidor se encerra na hora
    import hashlib   # caminho curto e único por sessão: o sun_path tem 108 bytes e o do scratchpad estoura (truncado, sessões diferentes caíam no mesmo socket)
    sock = (os.environ.get("TEMP", "/tmp") + "/dsl_" + hashlib.md5(os.path.abspath(pasta).encode()).hexdigest()[:10] + ".sock").replace("\\", "/")
    if os.path.exists(sock): os.remove(sock)
    env = dict(os.environ, SDL_AUDIODRIVER="dummy", MSYS2_ARG_CONV_EXCL="*", POKE_CLOCK_EMU="1")
    if os.environ.get("SHOW"): env.pop("SDL_VIDEODRIVER", None)   # SHOW=1: abre as duas janelas só para VER o piloto (--show: desenha todos os quadros no tempo real; POKE_SHOW_SPEED=N muda a velocidade)
    else: env["SDL_VIDEODRIVER"] = "dummy"
    env["PATH"] = SDL + os.pathsep + env["PATH"]
    if os.environ.get("WLOG"): env["POKE_WIFI_LOG"] = "1"
    P = []
    for t, g, perfil, sv in (("a", ga, 1, "a.sav"), ("b", gb, 2, "b.sav")):
        exe = f"{os.environ['DBG_EXE_DIR']}/{BIN[g]}_dbg.exe" if os.environ.get("DBG_EXE_DIR") else f"{R}/games/Pokemon-{g}/build/{BIN[g]}.exe"   # DBG_EXE_DIR: executáveis de depuração (não mexe nos de produção em uso)
        a = [exe, rom(g), "--headless", "--remote", f"{os.path.abspath(pasta)}/r{t}".replace("\\", "/"), "--perfil", str(perfil), "--save", f"{os.path.abspath(pasta)}/{sv}".replace("\\", "/"),
             "--clock", os.environ.get("CLOCK", "2026-11-18T12:00")] + ([] if os.environ.get("NOLINK") else ["--link", "--link-sock", sock]) + (["--show"] if os.environ.get("SHOW") else [])   # NOLINK=1: sem conexão (linha de base de desempenho)
        e2 = dict(env, POKE_AIR_LOG=f"{os.path.abspath(pasta)}/air_{t}.log".replace("\\", "/")) if os.environ.get("AIRLOG") else env   # AIRLOG=1: registro dos quadros do ar (só nos executáveis -DPOKE_TRACE)
        if os.environ.get("LAN"):   # LAN=1: pela rede local (ds_net.h), cada um em um "computador", por TCP em 127.0.0.1; POKE_LAN_LAT_US e POKE_LAN_JIT_US põem atraso, POKE_LAN_VEL a velocidade
            a.append("--lan"); e2 = dict(e2, POKE_LAN_MACHINE=t, POKE_AIR_PORTS=str(20000 + int(hashlib.md5(os.path.abspath(pasta).encode()).hexdigest()[:6], 16) % 3400 * 8))
        if os.environ.get("MPLOG"): e2 = dict(e2, POKE_MPLOG=f"{os.path.abspath(pasta)}/mp_{t}.log".replace("\\", "/"))
        if os.environ.get("WEV"): e2 = dict(e2, POKE_WIFI_EV_FILE=f"{os.path.abspath(pasta)}/wev_{t}.log".replace("\\", "/"), POKE_WIFI_EV_FROM=os.environ.get("WEV_FROM", "0"), POKE_WIFI_EV_MAX=os.environ.get("WEV_MAX", "6000"))   # WEV=1: rastro temporizado do chip
        if os.environ.get("WATCH_SPEC"):   # WATCH_SPEC="inicio:fim:max:tempo": vigia de escrita (executáveis -DPOKE_TRACE); um arquivo por instância
            lo, hi, mx, tf = os.environ["WATCH_SPEC"].split(":"); e2 = dict(e2, POKE_WATCH=f"{lo}:{hi}:{mx}:{tf}:{os.path.abspath(pasta)}/watch_{t}.log".replace("\\", "/"))
        if os.environ.get("PCLOG_SPEC"): e2 = dict(e2, POKE_PCLOG=f"{os.environ['PCLOG_SPEC']}:{os.path.abspath(pasta)}/pclog_{t}.log".replace("\\", "/"))   # PCLOG_SPEC="cpu:pc:max"
        if os.environ.get("LINEOFF_" + t.upper()): e2 = dict(e2, POKE_LINE_OFFSET=os.environ["LINEOFF_" + t.upper()])   # LINEOFF_A / LINEOFF_B: linha inicial do vídeo (-DPOKE_TRACE)
        if os.environ.get("WATCH7_SPEC"): e2 = dict(e2, POKE_WATCH7=f"{os.environ['WATCH7_SPEC']}:{os.path.abspath(pasta)}/watch7_{t}.log".replace("\\", "/"))   # WATCH7_SPEC="inicio:fim:max" (WRAM do ARM7)
        if os.environ.get("USOFF_" + t.upper()): e2 = dict(e2, POKE_US_OFFSET=os.environ["USOFF_" + t.upper()])   # USOFF_A / USOFF_B: defasagem do contador de µs copiado do beacon (-DPOKE_TRACE)
        if os.environ.get("PXI_MAX"): e2 = dict(e2, POKE_PXI_LOG=f"{os.path.abspath(pasta)}/pxi_{t}.log|{os.environ['PXI_MAX']}".replace("\\", "/"))   # PXI_MAX=N: registro das palavras da FIFO IPC (-DPOKE_TRACE)
        if os.environ.get("WATCHIO_SPEC"): e2 = dict(e2, POKE_WATCHIO=f"{os.environ['WATCHIO_SPEC']}:{os.path.abspath(pasta)}/watchio_{t}.log".replace("\\", "/"))   # WATCHIO_SPEC="inicio:fim:max:tempo" (E/S do ARM9)
        if t == "b" and os.environ.get("REMOTO_B"):   # REMOTO_B=1: o lado B roda em outro computador (ponte.py), e os dois se acham pela rede de verdade
            P.append(subprocess.Popen([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "ponte.py"), os.path.abspath(pasta), g, f"{pasta}/b-perfil2.sav", sock], env=dict(os.environ, MSYS2_ARG_CONV_EXCL="*"))); continue
        if os.environ.get("REMOTO_B"): e2 = {k: v for k, v in e2.items() if k != "POKE_AIR_PORTS"}
        P.append(subprocess.Popen(a, env=e2, stderr=open(f"{pasta}/{t}.err", "w"), stdout=subprocess.DEVNULL))
    print("pronto", flush=True)
    while all(p.poll() is None for p in P) and not os.path.exists(f"{pasta}/stop"): time.sleep(0.5)
    if os.environ.get("REMOTO_B"): time.sleep(6)   # a ponte ainda traz o save e o registro
    for p in P:
        if p.poll() is None: p.kill()

def nid(pasta):
    f = f"{pasta}/id.txt"; n = int(open(f).read()) + 1; open(f, "w").write(str(n)); return n
def send(pasta, t, line):
    i = nid(pasta)
    with open(f"{pasta}/r{t}/cmd.txt", "ab") as f: f.write(f"{i} {line}\n".encode())
    return i
def wait(pasta, t, i, tmo=180):
    t0 = time.time()
    while time.time() - t0 < tmo:
        try:
            for l in open(f"{pasta}/r{t}/out.txt", errors="replace").read().splitlines():
                if l.startswith(f"{i} "): return l
        except FileNotFoundError: pass
        time.sleep(0.02)
    raise SystemExit(f"tempo esgotado esperando {t} {i}")
def both(pasta, line):
    ia, ib = send(pasta, "a", line), send(pasta, "b", line)
    return wait(pasta, "a", ia), wait(pasta, "b", ib)
def shot(pasta, esc=1):
    n = len(glob.glob(f"{pasta}/shots/a_*.png")) + 1
    ra = os.path.abspath(f"{pasta}/shots").replace("\\", "/")
    ia = send(pasta, "a", f"shot {ra}/a_{n:04d}.ppm"); ib = send(pasta, "b", f"shot {ra}/b_{n:04d}.ppm")
    wait(pasta, "a", ia); wait(pasta, "b", ib)
    ims = []
    for t in "ab":
        im = Image.open(f"{pasta}/shots/{t}_{n:04d}.ppm"); im.save(f"{pasta}/shots/{t}_{n:04d}.png"); ims.append(im)
    W = Image.new("RGB", (512 + 8, 384), (255, 0, 255)); W.paste(ims[0], (0, 0)); W.paste(ims[1], (264, 0))
    if esc != 1: W = W.resize((int(W.width * esc), int(W.height * esc)), Image.NEAREST)
    W.save(f"{pasta}/view.png"); return n
def run_cmd(pasta, args):
    c = args[0]
    if c == "run": r = both(pasta, f"run {args[1]}"); print("A:", r[0], "| B:", r[1])
    elif c == "key":
        for t in (["a", "b"] if args[1] == "ab" else [ab(args[1])]): i = send(pasta, t, f"key {args[2]} {args[3] if len(args) > 3 else 4}"); wait(pasta, t, i)
    elif c == "tap":
        for t in (["a", "b"] if args[1] == "ab" else [ab(args[1])]): i = send(pasta, t, f"tap {args[2]} {args[3]} {args[4] if len(args) > 4 else 8}"); wait(pasta, t, i)
    elif c == "shot": n = shot(pasta, float(args[1]) if len(args) > 1 else 1); print("view:", pasta + "/view.png", n)
    elif c in ("save", "info", "quit"):
        r = both(pasta, c); print("A:", r[0], "| B:", r[1])
        if c == "quit": open(f"{pasta}/stop", "w").write("1")
    elif c == "script":
        for l in open(args[1], encoding="utf-8").read().splitlines():
            l = l.split("#")[0].strip()
            if l: run_cmd(pasta, l.split())
    else: raise SystemExit("comando desconhecido: " + c)
if sys.argv[1] == "serve": serve(sys.argv[2], sys.argv[3], sys.argv[4])
else: run_cmd(sys.argv[1], sys.argv[2:])
