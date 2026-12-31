"""F6.6, Poké Transfer entre duas janelas: o Black (ou outro de geração 5) no Laboratório distribui e o jogo de geração 4 (com o cartão no slot 1) faz o papel do Download Play e roda o programa
baixado. Ferramenta de TESTE, código nosso; os saves são CÓPIAS e os dois jogos ficam em sessões do modo remoto, que este script dirige em conjunto (o link é lockstep: os dois precisam andar juntos).

  par_transfer.py PASTA up EXE_DISTRIBUIDOR ROM_GEN5 SAVE_LAB_GEN5 EXE_RECEPTOR ROM_GEN4 SAVE_GEN4 [QUADROS]
        sobe as duas sessões (PASTA/dist e PASTA/rx; o save do receptor, sendo o perfil 2, é SAVE_GEN4 com o sufixo -perfil2), liga o receptor e anda QUADROS (padrão 3700): o download inteiro e o
        programa baixado até a primeira tela dele (as caixas do jogo de geração 4)
  par_transfer.py PASTA run N | key d|r BOTAO [H] | tap d|r X Y [H] | drag d|r X0 Y0 X1 Y1 [QUADROS] | shot | save | info | quit
        d = distribuidor, r = receptor; `run`, `shot`, `save`, `info`, `quit` valem para os dois; `shot` grava PASTA/par.png com as duas janelas lado a lado
Variáveis: CLOCK (padrão 2026-11-29T21:00), POKE_DL_LOG já ligada no receptor; o resto do ambiente passa."""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import solo
from PIL import Image


def sess(pasta, que): return os.path.join(pasta, "dist" if que == "d" else "rx").replace("\\", "/")


def sobe(pasta, exe_d, rom_d, sav_d, exe_r, rom_r, sav_r, quadros):
    import zlib
    sock = (os.environ.get("TEMP", "/tmp") + "/dsl_pt_%08x.sock" % zlib.crc32(os.path.abspath(pasta).encode())).replace("\\", "/")   # um ponto de encontro por pasta: dá para rodar vários pares em paralelo
    if os.path.exists(sock): os.remove(sock)
    os.makedirs(pasta, exist_ok=True)
    sd, sr = sess(pasta, "d"), sess(pasta, "r")
    env = dict(os.environ, POKE_DL_LOG="1")
    # o distribuidor (o Laboratório até a tela do Download Play: o lab_distribui.py abre a sessão e fica de pé)
    pd = subprocess.Popen([sys.executable, f"{D}/lab_distribui.py", sd, exe_d, rom_d, sav_d, "-" if os.environ.get("PAR_SEM_SOCK") == "1" else sock], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env=dict(env, POKE_MPLOG=f"{pasta}/mp_d.log"))
    l = pd.stdout.readline(); print("distribuidor:", l.strip(), flush=True)
    l2 = pd.stdout.readline(); print("distribuidor:", l2.strip(), flush=True)
    if "pronto" not in l2: raise SystemExit("o distribuidor não chegou à tela do Download Play")
    # o receptor: a sessão remota espera o par conectar (até 20 s), então o distribuidor tem de estar andando
    i = solo.send(sd, f"run {quadros}")
    sem_sock = os.environ.get("PAR_SEM_SOCK") == "1"          # PAR_SEM_SOCK=1: nenhum --link-sock, o ponto de encontro padrão de cada jogo (o receptor procura o nds5 sozinho), como no launcher
    perfil_rx = os.environ.get("PAR_PERFIL_RX", "2")           # PAR_PERFIL_RX: o perfil do receptor (padrão 2; com o MAC próprio do receptor pode ser o mesmo do distribuidor); o save é <SAVE_GEN4> no perfil 1 e <SAVE_GEN4>-perfilN nos outros
    if os.environ.get("REMOTO_R"):                             # REMOTO_R=1 (com LAN=1): o receptor roda em outro computador (ponte.py), pela rede de verdade
        for f in ("cmd.txt", "out.txt"):
            if os.path.exists(f"{sr}/{f}"): os.remove(f"{sr}/{f}")
        os.makedirs(f"{sr}/shots", exist_ok=True); open(f"{sr}/id.txt", "w").write("0")
        jogo = next(j for j in ("HeartGold", "SoulSilver", "Diamond", "Pearl", "Platinum") if j.lower() in os.path.basename(exe_r).lower())
        pr = subprocess.Popen([sys.executable, f"{D}/ponte.py", os.path.abspath(pasta), jogo, sav_r.replace(".sav", f"-perfil{perfil_rx}.sav"), sock, "rx", perfil_rx, "1", "rx/err.txt"],
                              env=dict(env, PONTE_EXTRA="--receber-download", MSYS2_ARG_CONV_EXCL="*"), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    else: pr = subprocess.Popen([sys.executable, f"{D}/solo.py", "serve", sr, exe_r, rom_r, sav_r, "--perfil", perfil_rx, "--link"] + ([] if sem_sock else ["--link-sock", sock]) + ["--receber-download"],
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env=dict(env, POKE_MPLOG=f"{pasta}/mp_r.log"))
    for _ in range(300):
        if os.path.exists(f"{sr}/out.txt") and "pronto" in open(f"{sr}/out.txt", errors="replace").read(): break
        time.sleep(0.2)
    j = solo.send(sr, f"run {quadros}")
    solo.wait(sr, j, tmo=1800); solo.wait(sd, i, tmo=1800)
    print("os dois andaram %s quadros" % quadros, flush=True)
    return pd, pr


def foto(pasta):
    ims = []
    for q in "dr":
        n = solo.shot(sess(pasta, q)); ims.append(Image.open(f"{sess(pasta, q)}/shots/{int(n):04d}.png").convert("RGB"))
    w = Image.new("RGB", (ims[0].width + ims[1].width + 8, max(i.height for i in ims)), (255, 0, 255))
    w.paste(ims[0], (0, 0)); w.paste(ims[1], (ims[0].width + 8, 0)); w.save(f"{pasta}/par.png")
    return f"{pasta}/par.png"


def main(a):
    pasta, cmd = a[0], a[1]
    if cmd == "up":
        exe_d, rom_d, sav_d, exe_r, rom_r, sav_r = a[2:8]
        q = int(a[8]) if len(a) > 8 else 3700
        pd, pr = sobe(pasta, exe_d, rom_d, sav_d, exe_r, rom_r, sav_r, q)
        print("par.png:", foto(pasta))
        print("sessões abertas: feche com `quit`; este processo termina agora, as sessões ficam de pé", flush=True)
        return 0
    if cmd == "run":
        n = a[2]
        ids = {q: solo.send(sess(pasta, q), f"run {n}") for q in "dr"}
        for q in "dr": solo.wait(sess(pasta, q), ids[q], tmo=1800)
        print("ok", flush=True); return 0
    if cmd in ("shot",):
        print(foto(pasta)); return 0
    if cmd in ("save", "info"):
        for q in "dr": print(q, solo.wait(sess(pasta, q), solo.send(sess(pasta, q), cmd)))
        return 0
    if cmd == "quit":
        for q in "dr":
            try: solo.send(sess(pasta, q), "quit")
            except Exception: pass
            open(f"{sess(pasta, q)}/stop", "w").close()
        return 0
    if cmd in ("key", "tap", "drag"):
        q = a[2]; resto = " ".join(a[3:])
        print(solo.wait(sess(pasta, q), solo.send(sess(pasta, q), f"{cmd} {resto}")))
        return 0
    print("comando desconhecido", cmd); return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
