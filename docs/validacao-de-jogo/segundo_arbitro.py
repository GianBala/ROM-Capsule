#!/usr/bin/env python3
"""segundo_arbitro.py CONFIG.json JOGO [--semente N] [--quadros N] [--passo N] [--ini N] [--janela W] [--nucleos a,b,c] [--atraso nucleo=N,...] [--roteiro ARQ] [--saida PASTA]

Estratégia E6 (docs/validacao-de-jogo/README.md): um SEGUNDO ÁRBITRO. Roda o mesmo jogo, a mesma cópia do save e o mesmo passeio aleatório no NOSSO motor, no executor da referência
principal (mdump_mgba: mGBA) e em cada núcleo libretro pedido (mdump_libretro: gambatte, sameboy, vba_next, gpsp, melonds...), grava a tela em alguns quadros e compara DUAS A DUAS.
Lê-se a matriz assim: onde os árbitros concordam entre si e o nosso motor difere, o defeito é nosso; onde os árbitros discordam entre si, o ponto é INCERTO (nenhum deles é o aparelho);
onde só um árbitro difere de todos os outros, o defeito é daquele árbitro.
Cada núcleo é ALINHADO antes: roda-se sem entradas e acha-se o atraso (em quadros) que casa as telas (um núcleo com BIOS de inicialização, como o SameBoy, começa o jogo depois); o passeio dele é deslocado
por esse atraso (--atraso nucleo=N fixa à mão). Cada quadro é comparado com o mais parecido numa janela de ±W. Uma diferença conta se algum canal passar de 24. No Game Boy original as
cores mudam de um núcleo para outro (cinza, verde): aí as 4 cores de cada imagem são trocadas pelo seu posto de luminosidade antes de comparar.
ATENÇÃO: um passeio ALEATÓRIO só serve para comparar o nosso motor com o mGBA (mesmo início, mesmos ciclos); entre outros núcleos o RNG do jogo (semeado por DIV e pelo ciclo da inicialização) e os encontros
aleatórios tornam o estado final caótico. Para o segundo árbitro use --roteiro com um roteiro DETERMINÍSTICO (menus; docs/validacao-de-jogo/roteiros/).
O save é SEMPRE copiado antes; o original nunca é aberto. CONFIG.json é o mesmo de validar.py, com o campo opcional "libretro": {"pasta": "C:/RetroArch-Win64/cores", "exe": ".../mdump_libretro.exe"}."""
import glob, itertools, json, os, re, shutil, subprocess, sys
from PIL import Image

AQUI = os.path.dirname(os.path.abspath(__file__))
LIMIAR = 24


def run(cmd, env, cwd=None, timeout=3600):
    return subprocess.run(cmd, env=env, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout).stdout.decode("utf-8", "replace")


def carrega(p):
    try: return Image.open(p).convert("RGB")
    except Exception: return None


def posto(im):
    """DMG: troca as (até 4) cores pelo posto de luminosidade, para comparar paletas diferentes"""
    px = list(im.getdata())
    cores = sorted(set(px), key=lambda c: 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2])
    if len(cores) > 4: return None
    m = {c: (i * 85,) * 3 for i, c in enumerate(cores)}
    out = Image.new("RGB", im.size); out.putdata([m[c] for c in px]); return out


def difere(a, b, dmg):
    if a.size != b.size: return None
    if dmg:
        pa, pb = posto(a), posto(b)
        if pa is None or pb is None: return None
        a, b = pa, pb
    da, db = a.tobytes(), b.tobytes()
    n = len(da) // 3
    return 100.0 * sum(1 for i in range(0, len(da), 3) if abs(da[i] - db[i]) > LIMIAR or abs(da[i + 1] - db[i + 1]) > LIMIAR or abs(da[i + 2] - db[i + 2]) > LIMIAR) / n


def melhor(a, outras, dmg):
    r = [difere(a, o, dmg) for o in outras if o is not None]
    r = [x for x in r if x is not None]
    return min(r) if r else None


def desloca(rot, atraso):
    """o mesmo passeio, atrasado em `atraso` quadros (um núcleo com BIOS de inicialização começa o jogo depois)"""
    return [re.sub(r"^(\d+):", lambda m: "%d:" % (int(m.group(1)) + atraso), t) if i > 0 and rot[i - 1] == "--press" else t for i, t in enumerate(rot)]


def estima_atraso(cmd_nosso, cmd_outro, d, pref, env, ref, ini=300, fim=420, passo=6, faixa=(-60, 500)):
    """roda os dois SEM entradas, com uma foto a cada 2 quadros do outro (nomes curtos, na pasta d: a linha de comando do Windows tem limite), e acha o atraso que melhor casa as telas:
    o jogo do outro está no quadro f+atraso quando o nosso está no f. A resolução é de 2 quadros; a janela da comparação principal absorve o resto."""
    nosso = []
    for f in range(ini, fim, passo): nosso += ["--shot", "%d:en.%d.ppm" % (f, f)]
    run(cmd_nosso + nosso, ref["env_nosso"], cwd=d, timeout=1800)
    outro = []
    for f in range(max(0, ini + faixa[0]), fim + faixa[1], 2): outro += ["--shot", "%d:eo.%d.ppm" % (f, f)]
    run(cmd_outro + outro, env, cwd=d, timeout=1800)
    A = {f: carrega("%s/en.%d.ppm" % (d, f)) for f in range(ini, fim, passo)}
    O = {f: carrega("%s/eo.%d.ppm" % (d, f)) for f in range(max(0, ini + faixa[0]), fim + faixa[1], 2)}
    melhor_d, melhor_v = 0, None
    for dd in range(faixa[0], faixa[1] + 1, 2):
        tot, n = 0.0, 0
        for f, im in A.items():
            o = O.get(f + dd)
            if im is None or o is None or im.size != o.size: tot += 100; n += 1; continue
            v = difere(im, o, ref["dmg"])
            tot += 100 if v is None else v; n += 1
        v = tot / max(n, 1)
        if melhor_v is None or v < melhor_v: melhor_d, melhor_v = dd, v
    for f in glob.glob("%s/en.*.ppm" % d) + glob.glob("%s/eo.*.ppm" % d): os.remove(f)
    return melhor_d, melhor_v


def main():
    a = sys.argv[1:]
    if len(a) < 2: sys.exit(__doc__)
    cfg = json.load(open(a[0], encoding="utf-8")); nome = a[1]
    sem, quadros, passo, ini, W, nucleos, saida, atrasos_fixos = 1, 6000, 1000, 1500, 3, None, "build/segundo-arbitro", {}
    roteiro = None
    i = 2
    while i < len(a):
        k, v = a[i], a[i + 1]
        if k == "--semente": sem = int(v)
        elif k == "--quadros": quadros = int(v)
        elif k == "--passo": passo = int(v)
        elif k == "--ini": ini = int(v)
        elif k == "--janela": W = int(v)
        elif k == "--nucleos": nucleos = v.split(",")
        elif k == "--saida": saida = v
        elif k == "--roteiro": roteiro = open(v, encoding="utf-8").read().split()
        elif k == "--atraso": atrasos_fixos = {x.split("=")[0]: int(x.split("=")[1]) for x in v.split(",")}
        i += 2
    jogo = next(j for j in cfg["jogos"] if j["nome"] == nome)
    sis = jogo["sistema"]
    lib = cfg.get("libretro")
    if not lib: sys.exit("falta o campo \"libretro\" na configuração")
    if nucleos is None: nucleos = {"gb": ["gambatte", "sameboy", "mgba"], "gbc": ["gambatte", "sameboy", "mgba"], "gba": ["mgba", "vba_next", "gpsp"], "nds": ["melonds"]}[sis]
    env = dict(os.environ); env["SDL_VIDEODRIVER"] = "dummy"
    if cfg.get("path_extra"): env["PATH"] = os.pathsep.join(cfg["path_extra"]) + os.pathsep + env["PATH"]
    d = os.path.abspath("%s/%s_%d" % (saida, nome, sem)).replace("\\", "/")
    shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    rot = roteiro if roteiro is not None else run([sys.executable, AQUI + "/roteiro_aleatorio.py", str(sem), str(quadros), "--abre", str(jogo.get("abre", 1400)), "--sistema", "nds" if sis == "nds" else "gba"], env).split()
    alvos = list(range(ini, quadros - 50, passo))
    dmg = sis == "gb"

    def shots_de(pref, atraso):
        r = []
        for f in alvos:
            for dd in range(-W, W + 1): r += ["--shot", "%d:%s/%s.%d.ppm" % (f + atraso + dd, d, pref, f + dd)]
        return r

    def novo_save(pref):
        if not jogo.get("save"): return []
        p = "%s/%s.sav" % (d, pref); shutil.copy(jogo["save"], p); return ["--save", p]
    relogio = jogo.get("relogio", "2026-03-02T12:00")
    e = dict(env); e["POKE_DMG_GRAY"] = "1"
    if sis == "nds": e["POKE_CLOCK_EMU"] = "1"
    base_nosso = [cfg["nosso"][sis], jogo["rom"], "--headless", "--config", d + "/nosso.cfg", "--clock", relogio] + novo_save("nosso")
    sn = shots_de("nosso", 0)
    for k in range(0, len(sn), 120):  # o nosso motor aceita no máximo 64 --shot por execução: em lotes (o motor é determinístico, repetir é seguro)
        run(base_nosso + ["--frames", str(quadros)] + rot + sn[k:k + 120], e, timeout=7200)
    arbitros, atrasos = ["nosso"], {"nosso": 0}
    for n in nucleos:
        if n == "mgba" and "referencia" in cfg and sis in ("gb", "gbc", "gba"):
            base = [cfg["referencia"][sis], jogo["rom"], "--clock", "1772452800"] + (["--dmg"] if sis == "gb" else []) + novo_save("mgba")
        else:
            base = [lib["exe"], "%s/%s_libretro.dll" % (lib["pasta"], n), jogo["rom"], "--sys", d] + novo_save(n)
        atraso = atrasos_fixos.get(n)
        if atraso is None:
            atraso, v = estima_atraso(base_nosso + ["--frames", "560"], base + ["--frames", "1100"], d, n, env, {"env_nosso": e, "dmg": dmg})
            print("%s: atraso estimado %d quadros (diferença residual %.2f%%)" % (n, atraso, v), flush=True)
        atrasos[n] = atraso
        run(base + ["--frames", str(quadros + max(atraso, 0))] + desloca(rot, atraso) + shots_de(n, atraso), env, timeout=7200)
        arbitros.append(n)
    pares = list(itertools.combinations(arbitros, 2))
    tab = {p: [] for p in pares}
    for f in alvos:
        im = {}
        for ar in arbitros:
            im[ar] = [carrega("%s/%s.%d.ppm" % (d, ar, f + dd)) for dd in range(-W, W + 1)]
        for (x, y) in pares:
            c = im[x][W]
            if c is None: tab[(x, y)].append(None); continue
            tab[(x, y)].append(melhor(c, im[y], dmg))
    lin = ["# Segundo árbitro: %s (semente %d), %d quadros, de %d em %d, janela ±%d\n" % (nome, sem, quadros, ini, passo, W),
           "Percentual de pixels com diferença maior que %d num canal, pelo melhor quadro da janela; '-' = sem imagem comparável.\n" % LIMIAR,
           "| quadro | " + " | ".join("%s×%s" % p for p in pares) + " |", "|---|" + "---|" * len(pares)]
    for k, f in enumerate(alvos):
        lin.append("| %d | " % f + " | ".join(("-" if tab[p][k] is None else "%.2f" % tab[p][k]) for p in pares) + " |")
    lin.append("| **média** | " + " | ".join(("-" if not [v for v in tab[p] if v is not None] else "%.2f" % (sum(v for v in tab[p] if v is not None) / len([v for v in tab[p] if v is not None]))) for p in pares) + " |")
    txt = "\n".join(lin)
    open(d + "/matriz.md", "w", encoding="utf-8").write(txt + "\n")
    print(txt)


if __name__ == "__main__":
    main()
