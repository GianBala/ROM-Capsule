"""F7.2: a queda do par e a reconexão, com dois processos reais do DS dentro da Union Room (geração 4).
Uso: f72_queda.py JOGO_A JOGO_B [RODADAS]            (padrão Diamond Pearl 2)

Em cada rodada: sobe A (perfil 1) e B (perfil 2) com --link, leva os dois à Union Room, MATA o B pelo PID (como um processo que morre), roda o A sozinho e confere (1) que o A
continua vivo e responde, (2) que o estado do link do A volta de "conectado" (2) para "aguardando" (1) e (3) a tela do A (o jogo mostra o erro dele ou volta ao normal, sem travar);
depois sobe um B novo e confere que os dois voltam a conectar (link = 2 nos dois) e seguem vivos. Na segunda metade das rodadas quem morre é o A (o que abriu o ponto de encontro).
Saída: DS_WORK/res/f72/<tag>/ com as telas e a linha de resultado F72 ... no fim. Os saves são sempre cópias (nunca o original)."""
import sys, os, time, subprocess, hashlib, shutil, re
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
S = dspaths.WORK
from g4 import drive, key
from g4trade import verde
from lv import Live

BIN = {"HeartGold": "pokeheartgold", "SoulSilver": "pokesoulsilver", "Diamond": "pokediamond", "Pearl": "pokepearl", "Platinum": "pokeplatinum"}


def entrar_union(g):
    """título -> Union Room (o Diário é fechado com B; ver f76_union.py)"""
    yield ("wait", 700); yield from key("start", 4, 150)
    for _ in range(3): yield from key("a", 4, 150)
    for _ in range(6): yield from key("b", 4, 200)
    yield ("wait", 450)
    yield from key("a", 4, 200)
    for i in range(30):
        img = yield ("shot",)
        if verde(img): return True
        yield from key("a", 4, 200)
    return False


def na_sala(g, lado, estado):
    ok = yield from entrar_union(g)
    estado[lado] = ok                                   # o lado chegou ao piso verde da Union Room?
    yield ("wait", 3000)
    return ok


def sobe(pasta, lado, g, perfil, sock):
    d = f"{pasta}/r{lado}"; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    ts = int(time.time() * 1000)
    sav = f"{pasta}/{lado}_{ts}.sav"                                         # o que vai em --save
    shutil.copy(dspaths.orig_sav(g), sav if perfil == 1 else f"{pasta}/{lado}_{ts}-perfil{perfil}.sav")   # o motor abre <nome>-perfilN.sav nos perfis 2 em diante: sem essa cópia o jogo nasce sem save
    env = dict(os.environ, SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="dummy", MSYS2_ARG_CONV_EXCL="*", POKE_CLOCK_EMU="1")
    env["PATH"] = dspaths.SDL2_BIN + os.pathsep + env["PATH"]
    exe = f"{os.environ['DBG_EXE_DIR']}/{BIN[g]}_dbg.exe" if os.environ.get("DBG_EXE_DIR") else f"{dspaths.REPO}/games/Pokemon-{g}/build/{BIN[g]}.exe"   # DBG_EXE_DIR: executáveis de ensaio
    if os.environ.get("DBG_EXE_DIR"): env["POKE_LINK_DEBUG"] = "1"
    a = [exe, dspaths.rom(g), "--headless", "--remote", os.path.abspath(d).replace("\\", "/"), "--perfil", str(perfil), "--save", os.path.abspath(sav).replace("\\", "/"),
         "--clock", "2026-11-18T12:00", "--link", "--link-sock", sock]
    p = subprocess.Popen(a, env=env, stderr=open(f"{pasta}/{lado}.err", "ab"), stdout=subprocess.DEVNULL)
    t0 = time.time()
    while not os.path.exists(f"{d}/out.txt"):
        time.sleep(0.2)
        if time.time() - t0 > 60 or p.poll() is not None: raise RuntimeError(f"{lado} não subiu")
    return p


def cmd(L, lado, linha, tmo=300):
    return L._wait(lado, L._send(lado, linha), tmo)


def link_de(L, lado):
    m = re.search(r"link=(\d+)", cmd(L, lado, "info"))
    return int(m.group(1)) if m else -1


def roda(L, lados, n):
    """manda o run para os lados e espera todos (se o outro lado existe, o lockstep exige que os dois andem)"""
    ids = [(l, L._send(l, f"run {n}")) for l in lados]
    return [L._wait(l, i, 300) for l, i in ids]


def espera_conexao(L, lados, max_s=40, passo=100):
    """roda os dois em passos de 100 quadros até os dois dizerem link = 2; o limite é em TEMPO REAL, porque o dslink tenta de novo a cada 2 s (e espera até 1 s pelo mutex): contar quadros
    deixava o piloto desistir antes da segunda tentativa. Devolve (quadros, segundos)."""
    t0 = time.time(); q = 0
    while time.time() - t0 < max_s:
        roda(L, lados, passo); q += passo
        if all(link_de(L, l) == 2 for l in lados): return q, round(time.time() - t0, 1)
    return None


def mata(p):
    if p.poll() is None: p.kill()
    try: p.wait(timeout=10)
    except Exception: pass


def rodada(ga, gb, idx, quem_morre, saida):
    pasta = f"{S}/live/f72_{int(time.time())}_{idx}"
    os.makedirs(pasta, exist_ok=True); os.makedirs(f"{pasta}/shots", exist_ok=True); open(f"{pasta}/id.txt", "w").write("0")
    sock = (os.environ.get("TEMP", "/tmp") + "/dsl_f72_" + hashlib.md5(os.path.abspath(pasta).encode()).hexdigest()[:10] + ".sock").replace("\\", "/")
    if os.path.exists(sock): os.remove(sock)
    P = {"a": sobe(pasta, "a", ga, 1, sock), "b": sobe(pasta, "b", gb, 2, sock)}
    L = Live(pasta); res = {}; estado = {}
    try:
        drive(L, {"a": na_sala(ga, "a", estado), "b": na_sala(gb, "b", estado)}, limit=60000)
        res["na_sala"] = (estado.get("a"), estado.get("b"))
        res["conectados_antes"] = (link_de(L, "a"), link_de(L, "b"))
        a, b = L.shot(); a.save(f"{saida}/r{idx}_antes_a.png"); b.save(f"{saida}/r{idx}_antes_b.png")
        vivo = "b" if quem_morre == "a" else "a"
        mata(P[quem_morre])                                                   # o processo some de repente
        roda(L, [vivo], 3000)                                                 # o que ficou segue sozinho
        res["sobrevivente_vivo"] = P[vivo].poll() is None
        res["link_do_sobrevivente_depois"] = link_de(L, vivo) if res["sobrevivente_vivo"] else -1
        ia = L._send(vivo, f"shot {pasta}/shots/{vivo}_depois.ppm"); L._wait(vivo, ia)
        try:
            from PIL import Image
            Image.open(f"{pasta}/shots/{vivo}_depois.ppm").convert("RGB").save(f"{saida}/r{idx}_depois_{vivo}.png")
        except Exception: pass
        novo = sobe(pasta, quem_morre, ga if quem_morre == "a" else gb, 1 if quem_morre == "a" else 2, sock)   # um jogo novo no lugar do que caiu
        P[quem_morre] = novo
        t = espera_conexao(L, ["a", "b"])
        res["reconectou_em_quadros"] = t[0] if t else None; res["reconectou_em_s"] = t[1] if t else None
        if t is not None:
            roda(L, ["a", "b"], 1200)
            res["vivos_depois"] = (P["a"].poll() is None, P["b"].poll() is None)
            res["links_depois"] = (link_de(L, "a"), link_de(L, "b"))
    except BaseException as e:
        res["erro"] = repr(e)[:200]
    finally:
        for p in P.values(): mata(p)
    return res


def main():
    ga = sys.argv[1] if len(sys.argv) > 1 else "Diamond"; gb = sys.argv[2] if len(sys.argv) > 2 else "Pearl"
    n = int(sys.argv[3]) if len(sys.argv) > 3 else 2
    saida = f"{S}/res/f72/{ga}_{gb}_{int(time.time())}"; os.makedirs(saida, exist_ok=True)
    ok_tudo = True
    for i in range(n):
        quem = "b" if i < (n + 1) // 2 else "a"
        r = rodada(ga, gb, i, quem, saida)
        ok = (r.get("na_sala") == (True, True) and r.get("conectados_antes") == (2, 2) and r.get("sobrevivente_vivo") and r.get("link_do_sobrevivente_depois") == 1 and r.get("reconectou_em_quadros") is not None
              and r.get("vivos_depois") == (True, True) and r.get("links_depois") == (2, 2) and "erro" not in r)
        ok_tudo = ok_tudo and ok
        print(f"F72 rodada {i} (morre o {quem.upper()}): {'OK' if ok else 'FALHA'} {r}", flush=True)
    print(f"F72 {ga} x {gb}: {'tudo certo' if ok_tudo else 'HOUVE FALHA'}; telas em {saida}")


if __name__ == "__main__":
    main()
