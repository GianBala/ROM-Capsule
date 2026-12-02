"""F7.2 sem passos: a queda e a reconexão do par com processos que rodam SEM PARAR (como duas janelas de verdade), em vez dos passos de 100 quadros do modo remoto.
No modo remoto, o lado que acaba o passo antes do outro fica ocioso, e quem o espera passa de 10 s sem notícia dele: "Sem resposta do outro jogo" (o f72_queda.py/f72_diag.py mostram isso).
Aqui: sobe A (perfil 1) e B (perfil 2) com --headless --frames N --link (o motor roda o mais rápido que o lockstep deixa), espera o B acabar (como um processo que morre), sobe um B novo
e confere pelas notas do link do A (e do B novo) que a conexão voltou ("Conectado com ..." de novo). O A segue vivo o tempo todo; no fim é encerrado pelo PID.
Uso: f72_livre.py [JOGO_A JOGO_B [CICLOS [QUADROS [QUEM]]]]  (padrão Diamond Pearl 3 900 b; QUEM = b: o B vai e volta e o A fica; a: o contrário, e o A é o que abriu o ponto de encontro). Os jogos ficam no título (o link é do motor, não do jogo). Saves: cópias."""
import sys, os, time, subprocess, hashlib, shutil
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
S = dspaths.WORK

BIN = {"HeartGold": "pokeheartgold", "SoulSilver": "pokesoulsilver", "Diamond": "pokediamond", "Pearl": "pokepearl", "Platinum": "pokeplatinum"}


def sobe(pasta, lado, g, perfil, sock, frames):
    ts = int(time.time() * 1000)
    sav = f"{pasta}/{lado}_{ts}.sav"
    shutil.copy(dspaths.orig_sav(g), sav if perfil == 1 else f"{pasta}/{lado}_{ts}-perfil{perfil}.sav")
    env = dict(os.environ, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="dummy", MSYS2_ARG_CONV_EXCL="*", POKE_CLOCK_EMU="1")
    env["PATH"] = dspaths.SDL2_BIN + os.pathsep + env["PATH"]
    exe = f"{os.environ['DBG_EXE_DIR']}/{BIN[g]}_dbg.exe" if os.environ.get("DBG_EXE_DIR") else f"{dspaths.REPO}/games/Pokemon-{g}/build/{BIN[g]}.exe"
    if os.environ.get("DBG_EXE_DIR"): env["POKE_LINK_DEBUG"] = "1"   # o executável de ensaio dá descarga no stderr a cada linha (o de produção só no fim)
    a = [exe, dspaths.rom(g), "--headless", "--frames", str(frames), "--perfil", str(perfil), "--save", os.path.abspath(sav).replace("\\", "/"),
         "--clock", "2026-11-18T12:00", "--link", "--link-sock", sock]
    err = f"{pasta}/{lado}_{ts}.err"
    p = subprocess.Popen(a, env=env, stderr=open(err, "w"), stdout=subprocess.DEVNULL)
    return p, err


def notas(arq):
    try: return [l.strip() for l in open(arq, errors="replace").read().splitlines() if l.startswith("link:")]
    except FileNotFoundError: return []


def main():
    ga = sys.argv[1] if len(sys.argv) > 1 else "Diamond"; gb = sys.argv[2] if len(sys.argv) > 2 else "Pearl"
    ciclos = int(sys.argv[3]) if len(sys.argv) > 3 else 3
    qb = int(sys.argv[4]) if len(sys.argv) > 4 else 900
    quem = sys.argv[5] if len(sys.argv) > 5 else "b"
    pasta = f"{S}/live/f72l_{int(time.time())}"; os.makedirs(pasta, exist_ok=True)
    sock = (os.environ.get("TEMP", "/tmp") + "/dsl_f72l_" + hashlib.md5(os.path.abspath(pasta).encode()).hexdigest()[:10] + ".sock").replace("\\", "/")
    if os.path.exists(sock): os.remove(sock)
    fixo = "b" if quem == "a" else "a"                         # o que fica rodando "para sempre" (encerrado pelo PID no fim)
    gfixo, pfixo = (ga, 1) if fixo == "a" else (gb, 2)
    gmovel, pmovel = (gb, 2) if fixo == "a" else (ga, 1)
    pa, ea = sobe(pasta, fixo, gfixo, pfixo, sock, 10**7)
    if quem == "a": time.sleep(2)                                # o B sobe sozinho primeiro: é ele quem abre o ponto de encontro e fica ouvindo
    ok_tudo = True; t0 = time.time()
    try:
        for c in range(ciclos):
            pb, eb = sobe(pasta, quem, gmovel, pmovel, sock, qb)
            try: rc = pb.wait(timeout=240)
            except subprocess.TimeoutExpired: pb.kill(); rc = "tempo"
            nb = notas(eb)
            conectou = any(("Conectado com" in l or "Connected to" in l) for l in nb)
            print(f"ciclo {c}: o {quem.upper()} terminou rc={rc} em {time.time()-t0:.0f}s; notas do {quem.upper()}: {nb[:4]}; {fixo.upper()} vivo={pa.poll() is None}", flush=True)
            ok_tudo = ok_tudo and conectou and rc == 0 and pa.poll() is None
            time.sleep(1.5)
    finally:
        if pa.poll() is None: pa.kill()
        pa.wait(timeout=10)
    na = notas(ea)
    conexoes = sum(("Conectado com" in l or "Connected to" in l) for l in na); quedas = sum(("encerrada" in l or "perdida" in l or "Desconectado" in l or "closed" in l or "lost" in l or "Disconnected" in l) for l in na)
    print(f"{fixo.upper()}: {conexoes} conexões e {quedas} quedas nas notas (esperado: {ciclos} e {ciclos}); sem 'Sem resposta': {not any(('Sem resposta' in l or 'No response' in l) for l in na)}")
    print(f"F72L {ga} x {gb} (morre o {quem.upper()}): {'tudo certo' if ok_tudo and conexoes >= ciclos else 'HOUVE FALHA'}; notas do {fixo.upper()}:")
    for l in na: print("   ", l)


if __name__ == "__main__":
    main()
