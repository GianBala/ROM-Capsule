"""F4.7: controle negativo no nível do JOGO. Uma janela de geração 4 e uma de geração 5 com o MESMO --link-sock (o piloto sempre usa um só ponto de encontro)
conectam no nível do link, mas os jogos não podem se achar: o Coliseu da geração 4 não chega à arena e a Union Room da geração 5 nunca mostra um segundo avatar.
O controle positivo é o mesmo roteiro com dois jogos da geração 5 (o outro avatar tem de aparecer).

Uso: neg_gen.py JOGO_A JOGO_B [leader|joiner]
  JOGO_A, JOGO_B  um de geração 4 e um de geração 5 (em qualquer ordem), ou dois de geração 5 (controle positivo)
  leader|joiner   papel do lado de geração 4 no Coliseu (padrão: leader)
Imprime uma linha 'NEG45 ...' com o resultado e grava as capturas finais em $DS_WORK/res/neg_<A>_<B>_<papel>_{a,b}.png."""
import sys, os, subprocess, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths; S = dspaths.WORK
import g4, g5
from lv import Live

GEN4 = {"Diamond", "Pearl", "Platinum", "HeartGold", "SoulSilver"}
ACHOU = {}          # lado -> quantas das vigias viram um segundo avatar na Union Room
VIGIAS = 40         # 40 x 100 quadros = 4000 quadros com a sala aberta


def lado5(nome, lado):
    """geração 5: entra na Union Room e olha a sala a cada 100 quadros; conta as vezes em que há um segundo avatar"""
    ACHOU[lado] = [0, 0]                       # [vezes com o outro avatar, vezes com a sala visível]
    yield from g5.entrar(nome)
    for _ in range(VIGIAS):
        img = yield ("shot",)
        if g5.sala(img):
            ACHOU[lado][1] += 1
            if g5.outro2(img) is not None: ACHOU[lado][0] += 1
        yield ("wait", 100)


def lado4(nome, papel, lado):
    """geração 4: Coliseu (líder ou participante) até a arena; guarda se a arena apareceu"""
    ACHOU[lado] = [0, 0]
    yield from g4.colisseu(nome, papel)
    img = yield ("shot",)
    ACHOU[lado][0] = 1 if g4.in_arena(img) else 0
    yield ("wait", 600)
    img = yield ("shot",)
    ACHOU[lado][0] = max(ACHOU[lado][0], 1 if g4.in_arena(img) else 0)


def rodar(ga, gb, papel):
    tag = f"neg_{ga}_{gb}_{papel}"
    pasta = f"{S}/live/{tag}"
    subprocess.run(["rm", "-rf", pasta])
    srv = subprocess.Popen([sys.executable, f"{D}/live.py", "serve", pasta, ga, gb], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    while not os.path.exists(f"{pasta}/ra/out.txt") or not os.path.exists(f"{pasta}/rb/out.txt"):
        time.sleep(0.5)
        if time.time() - t0 > 60: srv.kill(); raise SystemExit("a sessão não subiu")
    L = Live(pasta)
    gens = {}
    for lado, g in (("a", ga), ("b", gb)):
        gens[lado] = lado4(g, papel, lado) if g in GEN4 else lado5(g, lado)
    t = g4.drive(L, gens, limit=60000)
    a, b = L.shot()
    os.makedirs(f"{S}/res", exist_ok=True)
    a.save(f"{S}/res/{tag}_a.png"); b.save(f"{S}/res/{tag}_b.png")
    L.save(); L.quit()
    time.sleep(3); srv.wait(timeout=30)
    links = set()
    for x in "ab":
        try: links |= {l.strip() for l in open(f"{pasta}/{x}.err", errors="replace") if l.startswith("link:")}
        except FileNotFoundError: pass
    return t, links


if __name__ == "__main__":
    ga, gb = sys.argv[1], sys.argv[2]; papel = sys.argv[3] if len(sys.argv) > 3 else "leader"
    t, links = rodar(ga, gb, papel)
    partes = []
    for lado, g in (("a", ga), ("b", gb)):
        v = ACHOU.get(lado, [0, 0])
        partes.append(f"{g}({lado}): arena={bool(v[0])}" if g in GEN4 else f"{g}({lado}): outro_avatar={v[0]}/{v[1]}")
    print(f"NEG45 {' x '.join(partes)} papel={papel} quadros={t} link={sorted(links)[:4]}", flush=True)
