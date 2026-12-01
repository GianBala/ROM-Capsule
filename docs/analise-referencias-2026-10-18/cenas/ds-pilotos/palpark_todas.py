"""Pal Park, F5.7 e F5.8 do plano da conexão do DS: a MATRIZ da migração, com o nosso motor e com o oráculo (melonDS). Ferramenta de TESTE, código nosso. Os saves são sempre CÓPIAS.

Uso: palpark_todas.py PASTA [DS...] [--gba G...] [--sem-oraculo] [--paralelo N]
  DS: Diamond Pearl Platinum HeartGold SoulSilver (padrão: os cinco; no HeartGold e no SoulSilver o menu tem CONNECT TO POKéWALKER a mais); G: Ruby Sapphire Emerald FireRed LeafGreen (padrão: os cinco).
  Para cada par roda o `palpark_migra.py` no nosso motor (executável de produção do jogo) e, salvo --sem-oraculo, no oráculo (`PALPARK_ORACULO`, padrão: ROM-Capsule-refs/oracle/palpark_mel.exe) e confere:
    nosso motor: o save do GBA perdeu 6 Pokémon das caixas e as duas cópias dele têm as somas certas (party3.py --pal-park, --integro); o save do DS ganhou os 6 (save45.py: a cópia
                 vigente de cada bloco; as somas dos blocos têm de fechar);
    oráculo:     o save do GBA é IGUAL byte a byte ao nosso; o do DS tem os mesmos Pokémon e difere em poucos bytes (o contador de tempo do jogo e a soma que o cobre).
  Imprime uma linha por par e o total; o código de saída é 0 se tudo passou. Saves de origem: DS_SAVES (dspaths.py); relógio: CLOCK (padrão 2026-11-29T21:00); pilotos em paralelo, cada um na sua pasta."""
import sys, os, re, subprocess, shutil, time
from concurrent.futures import ThreadPoolExecutor
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); sys.path.insert(0, os.path.dirname(D))
import dspaths
import save45

GBAS = {"Ruby": "ruby", "Sapphire": "sapphire", "Emerald": "emerald", "FireRed": "firered", "LeafGreen": "leafgreen"}
# quantos "para baixo" do CONTINUE até MIGRATE FROM: o Diamond e o Pearl do usuário têm o MYSTERY GIFT liberado (um item a mais no menu); o Pearl e o Platinum não
ABAIXO = {"Diamond": 3, "Pearl": 2, "Platinum": 2, "HeartGold": 4, "SoulSilver": 4}
ROM_GBA = "E:/Jogos_Emulador/GameBoyAdvance"
LINHA = {}                                                    # a linha da Box 1 que o piloto escolhe (toque em y; padrão 45, a primeira)
# a caixa que o Pal Park abre é a ATUAL do save do GBA e a tela mostra 4 linhas de 6 a partir da primeira linha com Pokémon. No FireRed do usuário é a caixa 13 ("TIME"), cujos Pokémon elegíveis (sem
# golpe de HM) estão nas posições 9, 17, 18, 24, 25 e 26: na tela, linhas em y = 68, 93, 116, 140 e colunas em x = 28, 67, 108, 148, 188, 228. Nos demais a caixa é a 1, cuja linha 1 fica em y = 45.
TOQUES = {"FireRed": "108:68,188:93,228:93,228:116,28:140,67:140"}
ORAC = os.path.normpath(os.environ.get("PALPARK_ORACULO") or (dspaths.REPO + "/../ROM-Capsule-refs/oracle/palpark_mel.exe")).replace("\\", "/")
PY = {"PYTHONIOENCODING": "utf-8"}


def gba_sav(g): return f"{dspaths.SAVES}/Pokémon {g}/saves/pokemon-{GBAS[g]}.sav"
def gba_rom(g): return f"{ROM_GBA}/Pokemon - {g} Version.gba"
def exe_ds(ds): return f"{dspaths.REPO}/games/Pokemon-{ds}/build/poke{ds.lower()}.exe"


def pokes(path):
    d, h, recs = save45.list_pkm(path, 493, False)
    from collections import Counter
    return Counter(save45.key(r) for _, r in recs), d


def blocos_ok(d):
    bs = [b for b in save45.blocks(d) if b["id"] in (0, 1) and b["size"] >= 0xC000]      # (o varredor acha também "rodapés" falsos no meio dos dados: o bloco 57 do Diamond, que já está assim no save original)
    return len(bs) == 4 and all(b["calc"] == b["stored"] for b in bs)


def roda(pasta, ds, g, oraculo):
    tag = "mel" if oraculo else "nos"
    sd, sg = f"{pasta}/{tag}_ds.sav", f"{pasta}/{tag}_gba.sav"
    shutil.copy(dspaths.orig_sav(ds), sd); shutil.copy(gba_sav(g), sg)
    sess = f"{pasta}/s_{tag}"
    shutil.rmtree(sess, ignore_errors=True)
    env = dict(os.environ, CLOCK=os.environ.get("CLOCK", "2026-11-29T21:00"), **PY)
    if oraculo: env["PALPARK_ORACULO"] = ORAC
    a = [sys.executable, "-I", f"{D}/palpark_migra.py", sess, exe_ds(ds), dspaths.rom(ds), sd, gba_rom(g), sg, "--abaixo", str(ABAIXO[ds]), "--linha", str(LINHA.get(g, 45))] + (["--toques", TOQUES[g]] if g in TOQUES else [])
    r = subprocess.run(a, env=env, capture_output=True, text=True, errors="replace")
    open(f"{pasta}/{tag}.log", "w", encoding="utf-8").write(r.stdout + r.stderr)
    return sd, sg, "migrados" in r.stdout and r.returncode == 0


def confere(ds, g, pasta, oraculo):
    problemas = []
    sd, sg, ok = roda(pasta, ds, g, False)
    if not ok: return ["o piloto não chegou a \"migrados\" no nosso motor"], None
    # GBA: 6 saíram das caixas e as somas fecham
    o = subprocess.run([sys.executable, "-I", f"{os.path.dirname(D)}/party3.py", "--pal-park", gba_sav(g), sg], capture_output=True, text=True, errors="replace", env=dict(os.environ, **PY)).stdout
    m = re.search(r"(\d+) sa\S*ram das caixas", o)
    if not m or int(m.group(1)) != 6: problemas.append(f"GBA: {m.group(1) if m else '?'} saíram das caixas (esperado 6)")
    o = subprocess.run([sys.executable, "-I", f"{os.path.dirname(D)}/party3.py", "--integro", sg], capture_output=True, text=True, errors="replace", env=dict(os.environ, **PY)).stdout
    if len(re.findall(r"14 setores com assinatura, 14 com a soma certa", o)) != 2: problemas.append("GBA: as somas dos setores não fecham")
    # DS: 6 entraram, ninguém saiu, somas dos blocos certas
    a, _ = pokes(dspaths.orig_sav(ds)); b, db = pokes(sd)
    came, gone = b - a, a - b
    if sum(came.values()) != 6 or gone: problemas.append(f"DS: entraram {sum(came.values())}, saíram {sum(gone.values())} (esperado 6 e 0)")
    if not blocos_ok(db): problemas.append("DS: soma de algum bloco não fecha")
    if oraculo:
        sd2, sg2, ok2 = roda(pasta, ds, g, True)
        if not ok2: problemas.append("o piloto não chegou a \"migrados\" no oráculo")
        else:
            if open(sg, "rb").read() != open(sg2, "rb").read(): problemas.append("GBA: o save do oráculo difere do nosso")
            x, y = open(sd, "rb").read(), open(sd2, "rb").read()
            dif = sum(1 for i in range(len(x)) if x[i] != y[i])
            if pokes(sd)[0] != pokes(sd2)[0]: problemas.append("DS: os Pokémon do oráculo diferem dos nossos")
            if dif > 8: problemas.append(f"DS: {dif} bytes diferentes do oráculo (esperado até 8)")
            return problemas, dif
    return problemas, None


def um(args):
    ds, g, pasta, oraculo = args
    p = f"{pasta}/{ds}_{g}"; os.makedirs(p, exist_ok=True)
    t0 = time.time()
    try: pr, dif = confere(ds, g, p, oraculo)
    except Exception as e: pr, dif = [f"exceção: {e!r}"], None
    return ds, g, pr, dif, time.time() - t0


def main(a):
    if not a: print(__doc__); return 2
    pasta = a[0].replace("\\", "/"); os.makedirs(pasta, exist_ok=True)
    dss = [x for x in a[1:] if x in ABAIXO] or list(ABAIXO)
    gs = [x for x in a[a.index("--gba") + 1:] if x in GBAS] if "--gba" in a else list(GBAS)
    par = int(a[a.index("--paralelo") + 1]) if "--paralelo" in a else 4
    jobs = [(ds, g, pasta, "--sem-oraculo" not in a) for ds in dss for g in gs]
    falhas = 0
    with ThreadPoolExecutor(par) as ex:
        for ds, g, pr, dif, t in ex.map(um, jobs):
            print(f"{ds:9s} x {g:9s} {'OK ' if not pr else 'FALHA'}  {'oráculo: save do GBA igual, DS com ' + str(dif) + ' bytes de diferença' if dif is not None and not pr else ''}{'; '.join(pr)}  ({t:.0f} s)", flush=True)
            falhas += bool(pr)
    print(f"{len(jobs) - falhas} de {len(jobs)} combinações passaram")
    return 1 if falhas else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
