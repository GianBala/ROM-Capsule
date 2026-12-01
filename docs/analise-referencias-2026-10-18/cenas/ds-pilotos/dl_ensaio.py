"""F6.2 a F6.4: liga UM receptor do Download Play (`--receber-download`, um jogo de geração 4 com o cartão no slot 1) numa sessão de distribuidor já aberta (`lab_distribui.py`).
Ferramenta de TESTE, código nosso; o save do jogo de geração 4 é uma CÓPIA.

Uso: dl_ensaio.py PASTA_DO_DISTRIBUIDOR EXE_RECEPTOR ROM_DS SAVE_COPIA PONTO_DE_ENCONTRO QUADROS [PASTA_DO_RECEPTOR]
  Manda o distribuidor andar (`run QUADROS`) enquanto o receptor roda QUADROS quadros sem janela (perfil 2, POKE_DL_LOG=1), e imprime o registro do cliente (stderr do receptor).
  O registro do ar do receptor (POKE_AIR_LOG, só em executáveis -DPOKE_TRACE) fica em PASTA_DO_RECEPTOR/air_rx.log; o do distribuidor, onde o SOLO_ENV do `lab_distribui.py` mandou."""
import sys, os, subprocess, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import solo, dspaths


def main(a):
    pasta, exe, rom, sav, sock, quadros = a[:6]
    rpasta = a[6] if len(a) > 6 else os.path.join(os.path.dirname(os.path.abspath(pasta)), "receptor")
    os.makedirs(rpasta, exist_ok=True)
    env = dict(os.environ, SDL_VIDEODRIVER="dummy", SDL_AUDIODRIVER="dummy", MSYS2_ARG_CONV_EXCL="*", POKE_CLOCK_EMU="1", POKE_DL_LOG="1",
               POKE_AIR_LOG=os.path.abspath(rpasta).replace("\\", "/") + "/air_rx.log", POKE_WIFI_LOG=os.environ.get("WLOG", ""))
    env["PATH"] = solo.SDL + os.pathsep + env["PATH"]
    env.pop("POKE_CARD_LOG", None)
    if os.environ.get("DLCARDLOG"): env["POKE_CARD_LOG"] = os.path.abspath(rpasta).replace("\\", "/") + "/card.log|" + os.environ["DLCARDLOG"]   # só o receptor (o distribuidor tem o mesmo build): DLCARDLOG=máximo de linhas
    i = solo.send(pasta, f"run {quadros}")                      # o distribuidor só liga o ponto de encontro enquanto anda: tem de estar andando quando o receptor chegar
    r_ = os.path.abspath(rpasta).replace("\\", "/")
    dump = []                                                   # DLDUMP=1: a memória principal e a WRAM do ARM7 no fim (para desmontar o programa baixado)
    if os.environ.get("DLDUMP"): dump = ["--dump", f"{int(quadros) - 2}:0x02000000:0x400000:{r_}/ram.bin"]
    t0 = time.time()
    err = open(os.path.join(rpasta, "dl.log"), "w")
    r = subprocess.Popen([exe, rom, "--headless", "--frames", str(quadros), "--perfil", "2", "--save", sav, "--clock", os.environ.get("CLOCK", "2026-11-29T21:00"),
                          "--link", "--link-sock", sock, "--receber-download",
                          "--shot", f"{int(quadros) - 2}:{os.path.abspath(rpasta)}/fim.ppm"] + dump, env=env, stderr=err, stdout=subprocess.DEVNULL)
    r.wait()
    err.close()
    try: solo.wait(pasta, i, tmo=600)
    except Exception as e: print("o distribuidor não terminou o run:", e)
    print("receptor terminou em %.0f s, código %s" % (time.time() - t0, r.returncode))
    print(open(os.path.join(rpasta, "dl.log"), errors="replace").read()[-6000:])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
