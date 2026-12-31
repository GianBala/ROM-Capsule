# ponte.py PASTA JOGO SAVE SOCK : o lado B de um par num OUTRO computador, por SSH (live.py o abre no lugar do jogo com REMOTO_B=1).
# Os comandos escritos em PASTA/rb/cmd.txt seguem para lá e as respostas voltam para PASTA/rb/out.txt; as fotos e o save são trazidos quando a resposta chega. A partida em si vai pela rede local (--lan).
# Variáveis: REMOTO_SSH (o comando ssh inteiro, com usuário e endereço), REMOTO_DIR (a pasta de lá, a partir da pasta do usuário, com os motores em bin/ e as ROMs em rom/).
# PONTE_EXTRA: opções a mais do jogo de lá (o Poké Transfer usa --receber-download)
import gzip, os, re, subprocess, sys, threading, time
pasta, jogo, save, sock = sys.argv[1:5]
# numa sessão de grupo (grupo_ds.py, REMOTO_N): a pasta r<i>, o perfil, quantos vizinhos e o registro de erros
R, PERFIL, VIZ, ERR = (sys.argv[5:9] + ["rb", "1", "1", "b.err"][len(sys.argv[5:9]):])
SSH = os.environ["REMOTO_SSH"].split()
RD = subprocess.run(SSH + ["echo $HOME"], capture_output=True, text=True).stdout.strip() + "/" + os.environ["REMOTO_DIR"]
BIN = {"HeartGold": "pokeheartgold", "SoulSilver": "pokesoulsilver", "Diamond": "pokediamond", "Pearl": "pokepearl", "Platinum": "pokeplatinum", "Black": "pokeblack", "White": "pokewhite", "Black2": "pokeblack2", "White2": "pokewhite2"}
D = f"{RD}/s_" + re.sub(r"\W", "_", "_".join(os.path.abspath(pasta).replace("\\", "/").split("/")[-3:]) + ("" if R == "rb" else "_" + R))
SAV = "b.sav" if PERFIL == "1" else f"b-perfil{PERFIL}.sav"
def ssh(cmd, **k): return subprocess.run(SSH + [cmd], **k)
ssh(f"mkdir -p {D}/r; rm -rf {D}/r/*; cat > {D}/{SAV}", input=open(save, "rb").read(), check=True)
env = " ".join(f"{k}={v}" for k, v in os.environ.items() if k in ("POKE_LAN_VEL", "POKE_LAN_LAT_US", "POKE_LAN_JIT_US"))
jogo_p = subprocess.Popen(SSH + [f"cd {D} && : > r/cmd.txt && SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy POKE_CLOCK_EMU=1 POKE_MPLOG={D}/mp.log {env} {RD}/bin/{BIN[jogo]} {RD}/rom/{jogo}.nds --headless --remote {D}/r --perfil {PERFIL} --save {D}/b.sav --clock {os.environ.get('CLOCK', '2026-11-18T12:00')} --link --link-sock {sock} --lan {os.environ.get('PONTE_EXTRA', '')}"],
                          stderr=open(f"{pasta}/{ERR}", "w"), stdout=subprocess.DEVNULL, stdin=subprocess.DEVNULL)
vai = subprocess.Popen(SSH + [f"until [ -e {D}/r/cmd.txt ]; do sleep 0.1; done; cat >> {D}/r/cmd.txt"], stdin=subprocess.PIPE)
volta = subprocess.Popen(SSH + [f"tail -n +1 -s 0.02 -F {D}/r/out.txt 2>/dev/null"], stdout=subprocess.PIPE)
fotos, saves = {}, set()
def ida():
    f = None; resto = b""
    while True:
        if f is None:
            if not os.path.exists(f"{pasta}/{R}/cmd.txt"): time.sleep(0.02); continue
            f = open(f"{pasta}/{R}/cmd.txt", "rb")
        b = f.read()
        if not b: time.sleep(0.01); continue
        resto += b
        while b"\n" in resto:
            l, resto = resto.split(b"\n", 1); p = l.decode().split()
            if len(p) > 2 and p[1] == "shot": fotos[p[0]] = p[2]; l = f"{p[0]} shot {D}/foto.ppm".encode()
            if len(p) > 1 and p[1] in ("save", "quit"): saves.add(p[0])
            vai.stdin.write(l + b"\n"); vai.stdin.flush()
threading.Thread(target=ida, daemon=True).start()
def volta_():
    for l in volta.stdout:
        i = l.decode(errors="replace").split(" ")[0]
        if i in fotos: open(fotos.pop(i), "wb").write(gzip.decompress(ssh(f"gzip -1 -c {D}/foto.ppm", capture_output=True, stdin=subprocess.DEVNULL).stdout))   # comprimida: as fotos não podem disputar o Wi-Fi com o jogo
        if i in saves:
            for _ in range(20):                                       # o jogo grava num arquivo novo e o põe no lugar do antigo: vale o que veio inteiro
                b = ssh(f"cat {D}/{SAV}", capture_output=True, stdin=subprocess.DEVNULL).stdout
                if len(b) >= 524288: open(save, "wb").write(b); break
                time.sleep(0.2)
        with open(f"{pasta}/{R}/out.txt", "ab") as o: o.write(l)
threading.Thread(target=volta_, daemon=True).start()
jogo_p.wait(); time.sleep(0.5)
open(f"{pasta}/mp_{R[1:]}.log", "wb").write(ssh(f"cat {D}/mp.log", capture_output=True, stdin=subprocess.DEVNULL).stdout)
vai.kill(); volta.kill()
