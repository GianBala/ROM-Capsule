"""Poké Transfer, F6.7 do plano da conexão do DS: a MATRIZ entre jogos de geração 5 (distribuidor, no Laboratório) e de geração 4 (receptor do Download Play, `--receber-download`), do Download
Play até a transferência e a gravação dos dois saves, conferida pelos bytes. Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso: transfer_todas.py PASTA [GEN5...] [--gen4 G...] [--paralelo N] [--perfil1]
  GEN5: Black White2 (os de geração 5 cujo save do usuário está no Laboratório do Poké Transfer; padrão: os dois); G: Diamond Pearl Platinum HeartGold SoulSilver (padrão: os cinco).
  `--perfil1`: como no launcher, o distribuidor e o receptor no PERFIL 1 (o save de verdade de cada um) e cada um no ponto de encontro padrão, sem --link-sock (um par de cada vez, porque o ponto é um só).
  Para cada par (pasta PASTA/GEN5_GEN4, o receptor é o PERFIL 2, com o save `g4-perfil2.sav`):
    1. `par_transfer.sobe`: o distribuidor chega à tela do Download Play, o receptor baixa o programa filho (uns 2.900 pacotes) e o roda até a escolha dos Pokémon;
    2. escolhe os seis arrastando da primeira linha da caixa para as vagas (cada arrasto é conferido pela imagem: o Pokémon que o programa recusa, como o de golpe de HM, é pulado);
    3. responde às perguntas (os botões SIM são achados pela cor), joga o minijogo do estilingue até o fim (`transfer_minijogo.py`) e responde "de novo?" com NÃO (quando sobram menos de seis
       Pokémon no save de geração 4 o programa não pergunta: acaba em "Poké Transfer will close", e o piloto reconhece a tela parada);
    4. grava os dois saves e confere: o N de Pokémon que saíram do save de geração 4 é o mesmo que entrou no de geração 5 (mesmo PID, TID e SID), as somas dos blocos de geração 4 fecham e
       N >= 1 (o minijogo é de pontaria: um tiro ruim deixa o Pokémon para trás, e o que sobra continua no save de origem).
  Imprime uma linha por par e o total; o código de saída é 0 se tudo passou. Relógio: CLOCK (padrão 2026-11-29T21:00)."""
import sys, os, shutil, time, subprocess
from concurrent.futures import ThreadPoolExecutor
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); sys.path.insert(0, os.path.dirname(D))
import dspaths, solo, par_transfer, transfer_minijogo
import save45
from PIL import Image, ImageChops, ImageStat
from collections import Counter

RX_SAVE = "g4-perfil2.sav"                                                            # o save do receptor: o do perfil 2 (padrão) ou, com --perfil1, o do perfil 1 (g4.sav)
GEN5 = ("Black", "White2")
GEN4 = ("Diamond", "Pearl", "Platinum", "HeartGold", "SoulSilver")
VAGAS = [(192, 68), (236, 82), (192, 100), (236, 114), (192, 133), (236, 146)]      # as seis vagas do quadro da direita (tela de toque)
XS = [21, 45, 70, 94, 119, 143]; YS = [46, 71, 96, 120, 145]                         # as 6 colunas e 5 linhas da caixa na tela de toque


def exe(g): return f"{os.environ['EXE_DIR']}/poke{g.lower()}.exe" if os.environ.get("EXE_DIR") else f"{dspaths.REPO}/games/Pokemon-{g}/build/poke{g.lower()}.exe"


def sess(pasta, q): return par_transfer.sess(pasta, q)


def anda(pasta, n):
    ids = {q: solo.send(sess(pasta, q), f"run {n}") for q in "dr"}
    for q in "dr": solo.wait(sess(pasta, q), ids[q], tmo=1800)


def foto_rx(pasta):
    n = solo.shot(sess(pasta, "r"))
    return Image.open(f"{sess(pasta, 'r')}/shots/{int(n):04d}.png").convert("RGB")


def cmd_rx(pasta, c): return solo.wait(sess(pasta, "r"), solo.send(sess(pasta, "r"), c))


def perto(p, c, tol=14): return all(abs(a - b) < tol for a, b in zip(p, c))


def teal(im): return perto(im.getpixel((10, 10)), (24, 178, 170)) and perto(im.getpixel((10, 100)), (24, 178, 170))
def minijogo(im):                                                                      # a tela de cima do minijogo é uma floresta: verde forte em (10, 100) (a das perguntas é cinza ou verde-água)
    r, g, b = im.getpixel((10, 100)); return g >= 130 and g - r >= 60 and g - b >= 60
def sim_alto(im): return perto(im.getpixel((240, 300)), (56, 56, 81))                 # SIM de "os seis serão transferidos?" e "os itens vão para a mochila?"
def sim_baixo(im): return perto(im.getpixel((240, 252)), (56, 56, 81))                # SIM de "transferir estes Pokémon?" e "usar o Poké Transfer de novo?"


def hash_saves(pasta):
    """os dois saves como estão agora (manda o `save` aos dois e lê os arquivos, que ficam ao lado da pasta das sessões)"""
    import hashlib
    for q in "dr": solo.wait(sess(pasta, q), solo.send(sess(pasta, q), "save"))
    raiz = os.path.dirname(pasta)
    h = hashlib.sha1()
    for f in ("g5.sav", RX_SAVE): h.update(open(f"{raiz}/{f}", "rb").read())
    return h.hexdigest()


def mudou(a, b, c, r=11):
    box = (c[0] - r, c[1] - r, c[0] + r, c[1] + r)
    d = ImageChops.difference(a.crop(box), b.crop(box)).convert("L")
    return sum(1 for v in d.getdata() if v > 40)


def escolhe_seis(pasta):
    """arrasta, da caixa para as vagas, os primeiros seis Pokémon que o programa aceitar; devolve quantos entraram"""
    cheios = 0
    for y in YS:
        for x in XS:
            if cheios == 6: return cheios
            antes = foto_rx(pasta).crop((0, 192, 256, 384))
            cmd_rx(pasta, f"drag {x} {y} {VAGAS[cheios][0]} {VAGAS[cheios][1]} 14"); anda(pasta, 40)
            depois = foto_rx(pasta).crop((0, 192, 256, 384))
            if mudou(antes, depois, VAGAS[cheios]) > 60: cheios += 1
    return cheios


def transfere(pasta):
    """do 'escolha os seis' até gravar os dois saves; devolve um texto com o que aconteceu"""
    if escolhe_seis(pasta) < 6: return "não conseguiu escolher seis Pokémon"
    anda(pasta, 60)
    n_baixo = 0; minijogos = 0; estavel = 0; ant_h = None
    h0 = hash_saves(pasta)
    for volta in range(600):
        im = foto_rx(pasta)
        if n_baixo >= 1 and volta % 3 == 0:                            # sem a pergunta "de novo?" (sobraram menos de seis Pokémon) o programa acaba em "Poké Transfer will close": o fim é os dois saves pararem de mudar
            h = hash_saves(pasta)
            estavel = estavel + 1 if h == ant_h else 0; ant_h = h
            if estavel >= 5 and h != h0: return "ok"
        if minijogo(im):                                              # a tela de cima é o minijogo (floresta)
            minijogos += 1
            if minijogos > 3: return "o minijogo reiniciou várias vezes"
            with open(f"{pasta}/minijogo.log", "a", encoding="utf-8") as lf: transfer_minijogo.main([pasta, "100000"], log=lambda *x, **k: print(*x, file=lf))
            anda(pasta, 60); continue
        if sim_alto(im): cmd_rx(pasta, "tap 240 108 8"); anda(pasta, 300); continue
        if sim_baixo(im):
            n_baixo += 1
            if n_baixo == 1: cmd_rx(pasta, "tap 222 60 8"); anda(pasta, 240)                # "Transfer these Pokémon?" -> SIM
            else: cmd_rx(pasta, "tap 222 84 8"); anda(pasta, 500); return "ok"                # "Would you like to use Poké Transfer again?" -> NÃO
            continue
        cmd_rx(pasta, "tap 128 96 8"); anda(pasta, 120 + (volta % 5) * 17)   # um aviso que espera um toque (o passo varia: o ícone que pisca na gravação não pode cair sempre no mesmo estado)
    return "o fluxo não terminou"


def confere(g5, g4, raiz, pasta):
    for q in "dr": solo.wait(sess(pasta, q), solo.send(sess(pasta, q), "save"))
    s5, s4 = f"{raiz}/g5.sav", f"{raiz}/{RX_SAVE}"
    a4, _ = pokes(dspaths.orig_sav(g4), 493); b4, d4 = pokes(s4, 493)
    a5, _ = pokes(dspaths.orig_sav(g5), 649); b5, _ = pokes(s5, 649)
    saiu4, entrou5 = a4 - b4, b5 - a5
    problemas = []
    n4 = sum(saiu4.values()); n5 = len(entrou5)
    if n4 == 0: problemas.append("nenhum Pokémon saiu do save de geração 4")
    if set(saiu4) != set(entrou5): problemas.append(f"saíram {n4} (geração 4) e entraram {n5} (geração 5), não são os mesmos")
    if b4 - a4: problemas.append("entrou Pokémon no save de geração 4")
    bs = [b for b in save45.blocks(d4) if b["id"] in (0, 1) and b["size"] >= 0xC000]
    if len(bs) != 4 or not all(b["calc"] == b["stored"] for b in bs): problemas.append("soma de bloco do save de geração 4 não fecha")
    return problemas, n4


def pokes(path, smax):
    d, h, recs = save45.list_pkm(path, smax, False)
    return Counter(save45.key(r) for _, r in recs), d


def um(args):
    g5, g4, raiz = args
    pasta = f"{raiz}/{g5}_{g4}".replace("\\", "/"); os.makedirs(pasta, exist_ok=True)
    t0 = time.time()
    try:
        shutil.copy(dspaths.orig_sav(g5), f"{pasta}/g5.sav")
        shutil.copy(dspaths.orig_sav(g4), f"{pasta}/g4.sav"); shutil.copy(dspaths.orig_sav(g4), f"{pasta}/g4-perfil2.sav")
        env_ok = {"CLOCK": os.environ.get("CLOCK", "2026-11-29T21:00")}
        os.environ.update(env_ok)
        pd, pr = par_transfer.sobe(f"{pasta}/par", exe(g5), dspaths.rom(g5), f"{pasta}/g5.sav", exe(g4), dspaths.rom(g4), f"{pasta}/g4.sav", 3700)
        pasta_par = f"{pasta}/par"
        r = transfere(pasta_par)
        if r != "ok": probs, n = [r], 0
        else: probs, n = confere(g5, g4, pasta, pasta_par)
        for q in "dr":
            try: solo.send(sess(pasta_par, q), "quit")
            except Exception: pass
            open(f"{sess(pasta_par, q)}/stop", "w").close()
    except BaseException as e:
        probs, n = [f"exceção: {e!r}"], 0
        try:
            for q in "dr": open(f"{sess(pasta + '/par', q)}/stop", "w").close()
        except Exception: pass
    return g5, g4, probs, n, time.time() - t0


def main(a):
    if not a: print(__doc__); return 2
    raiz = a[0].replace("\\", "/"); os.makedirs(raiz, exist_ok=True)
    g5s = [x for x in a[1:] if x in GEN5] or list(GEN5)
    g4s = [x for x in a[a.index("--gen4") + 1:] if x in GEN4] if "--gen4" in a else list(GEN4)
    par = int(a[a.index("--paralelo") + 1]) if "--paralelo" in a else 3
    if "--perfil1" in a:                                              # como no launcher: os dois jogos no perfil 1 (onde está o save de verdade de cada um) e cada um no ponto de encontro padrão
        global RX_SAVE
        RX_SAVE = "g4.sav"; os.environ["PAR_SEM_SOCK"] = "1"; os.environ["PAR_PERFIL_RX"] = "1"
        if par > 1: print("--perfil1 usa o ponto de encontro padrão (um só): rodando um par de cada vez"); par = 1
    jobs = [(g5, g4, raiz) for g5 in g5s for g4 in g4s]
    falhas = 0
    with ThreadPoolExecutor(par) as ex:
        for g5, g4, pr, n, t in ex.map(um, jobs):
            print(f"{g5:7s} -> {g4:10s} {'OK   ' if not pr else 'FALHA'} {n} Pokémon transferidos{'; ' if pr else ''}{'; '.join(pr)}  ({t:.0f} s)", flush=True)
            falhas += bool(pr)
    print(f"{len(jobs) - falhas} de {len(jobs)} combinações passaram")
    return 1 if falhas else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
