"""Infravermelho do C-Gear da geração 5 entre duas janelas (dois processos com --link): leva os dois ao Centro Pokémon, abre C-Gear > IR e roda a opção pedida.
Uso: ir_par.py JOGO_A JOGO_B OPCAO     OPCAO = trade | battle | friend | feeling      (SUF=_x repete o mesmo par em paralelo; DBG_EXE_DIR = executáveis de ensaio)
Imprime uma linha IR5 com o resultado e guarda as capturas de cada fase em $DS_WORK/res/ir_<A>_<B>_<opção>*.png. A prova da troca é POR BYTES (save45.py); as demais são pela tela."""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
S = dspaths.WORK
import numpy as np
from PIL import Image
import g5t_live, rot
from lv import Live
import run_g5trade2 as T
ga, gb, opc = sys.argv[1:4]
tag = f"{ga}_{gb}_{opc}{os.environ.get('IR_REGRA', '') if opc == 'battle' and os.environ.get('IR_REGRA') else ''}{os.environ.get('SUF', '')}"
pasta = f"{S}/live/ir_{tag}"; t0 = time.time()
subprocess.run(["rm", "-rf", pasta]); os.makedirs(pasta, exist_ok=True)
os.environ.setdefault("NOLINK", "")                        # com link: depois do IR quem fala é o rádio
g5t_live.sobe(pasta, ga, gb)
L = Live(pasta)
ENTC = "w500 start a w150 a w150 a w250 a w250 a"          # do título ao Centro Pokémon (a cena do save)
rot.executa(L, ENTC, ENTC, 3000)
POS_WIRELESS_JOGO = {"Black": (190, 58), "White": (193, 93), "Black2": (186, 58), "White2": (186, 58)}   # botão WIRELESS do C-Gear (tela de toque)
POS_IR_JOGO = {"Black": (65, 58), "White": (65, 93), "Black2": (68, 60), "White2": (68, 60)}   # botão IR do C-Gear (tela de baixo): o layout muda com o jogo
POS = {"battle": (80, 55), "trade": (170, 55), "feeling": (130, 105), "friend": (90, 160)}
YES = (168, 77)                                            # "Would you like to save the game?" (as quatro opções pedem)
def foto(nome):
    a, b = L.shot(); W = Image.new("RGB", (520, 384), (255, 0, 255)); W.paste(a, (0, 0)); W.paste(b, (264, 0)); W.save(f"{S}/res/ir_{tag}_{nome}.png"); return a, b
res = {}
foto("0cgear")
if os.environ.get("IR_CALIBRA"):
    try: Live(pasta).quit()
    except BaseException: pass
    print("calibração: capturas em", S + "/res"); sys.exit(0)
if opc == "wireless":                                         # exploração: abre C-Gear > Wireless nos dois lados (Entralink e Xtransceiver)
    L.tap("a", *POS_WIRELESS_JOGO[ga], 8); L.tap("b", *POS_WIRELESS_JOGO[gb], 8); L.run(300); foto("1menu")
    if os.environ.get("IR_FICA"): print("sessão aberta em", pasta, flush=True); sys.exit(0)
L.tap("a", *POS_IR_JOGO[ga], 8); L.tap("b", *POS_IR_JOGO[gb], 8); L.run(250); foto("1menu")
L.tap("ab", *POS[opc], 8); L.run(250); foto("2opcao")
L.tap("ab", *YES, 8); L.run(250)
import g5
if opc == "battle":
    L.run(700)                                                 # o Black 2 e o White 2 gravam antes ("Saving...")
    foto("3regras"); L.tap("ab", 130, 71, 8); L.run(400)       # Battles for Two
    L.tap("ab", 130, {"single": 23, "double": 63, "triple": 103, "rotation": 143}[os.environ.get("IR_REGRA", "single")], 8)   # a regra (IR_REGRA, padrão single)
L.run(1900)
a, b = foto("4conectado")
if opc == "battle":                                            # os textos de abertura (habilidades) vêm antes do comando de luta: aperta A até os dois lados chegarem a ele
    for _ in range(40):
        a, b = L.shot()
        if g5.luta(a) and g5.luta(b): break
        L.key("ab", "a", 4); L.run(200)
    foto("4luta")
if opc == "trade" and os.environ.get("IR_FICA"):
    print("sessão aberta em", pasta, flush=True); sys.exit(0)
if opc == "trade":
    lista = lambda im: min(im.convert("RGB").crop((130, 310, 165, 335)).resize((1, 1)).getpixel((0, 0))) > 200
    for _ in range(60):                                         # pela rede a tela da troca pode demorar mais a abrir: espera a lista de Pokémon nos dois lados
        a, b = L.shot()
        if lista(a) and lista(b): break
        L.run(100)
    T.POS_LADO.update({"a": T.POS_JOGO[ga], "b": T.POS_JOGO[gb]}); T.MESMO_JOGO = (ga == gb)
    feitos = T.oferece(L); res["ofereceram"] = feitos; foto("5oferta")
    def corta(nome):                                            # IR_CORTA=oferta:300,troca:300,anim:20000: a rede do lado A cai por MS nesse ponto
        for kv in filter(None, os.environ.get("IR_CORTA", "").split(",")):
            k, v = kv.split(":")
            if k == nome: L._wait("a", L._send("a", f"corta {v}"))
    def filma(n, passo=100):
        if not os.environ.get("IR_FILME"): L.run(n); return
        for k in range(0, n, passo): L.run(passo); filma.n = getattr(filma, "n", 0) + 1; foto(f"f{filma.n:03d}")
    L.tap("ab", 190, 157, 8); corta("oferta"); filma(600)       # OFFER
    L.tap("ab", 190, 132, 8); corta("troca"); filma(1500); corta("anim"); filma(4500)   # TRADE e a animação
    foto("6fim"); L.save()
elif opc == "battle":
    res["luta"] = (g5.luta(a), g5.luta(b))
elif opc == "feeling":
    pink = lambda im: float(((lambda x: (x[..., 0] > 220) & (x[..., 1] < 200) & (x[..., 2] > 150))(np.asarray(im.convert("RGB").crop((0, 0, 256, 192)), dtype=int))).mean())
    res["rosa"] = (round(pink(a), 2), round(pink(b), 2))
    if os.environ.get("IR_FEELING_FIM", "1") == "1":              # o minijogo inteiro: Begin Check, Rhythm Check (10 toques), Sync Check (DOIS polegares) e Results
        L.run(300); L.tap("ab", 128, 36, 8); L.run(500)           # BEGIN CHECK e a contagem
        for _ in range(12): L.tap("ab", 128, 100, 4); L.run(25)   # Rhythm Check: dez toques ou mais, no ritmo que quiser
        L.run(500)
        L.tap("ab", 35, 150, 3000); L.run(350)                    # Sync Check: o polegar esquerdo no contorno (segue tocando)
        L.tap("ab", 122, 127, 3000); L.run(900)                   # o direito no outro contorno: a tela resistiva devolve o PONTO MÉDIO dos dois (o frontend faz o mesmo: botão direito fixa um dedo)
        a, b = foto("5resultado")
        def arco(im):                                             # o coração arco-íris da tela de Results (na de baixo): laranja e verde, que nenhuma outra fase tem
            x = np.asarray(im.convert("RGB").crop((0, 192, 256, 384)), dtype=int); r, g, bl = x[..., 0], x[..., 1], x[..., 2]
            return round(float(((r > 230) & (g > 130) & (g < 200) & (bl < 80)).mean()), 3), round(float(((g > 200) & (r < 200) & (bl < 150)).mean()), 3)
        res["resultado"] = (arco(a), arco(b)); res["igual"] = bool(np.abs(np.asarray(a.convert("RGB"), dtype=int) - np.asarray(b.convert("RGB"), dtype=int)).mean() == 0)
if os.environ.get("IR_FICA"):                                 # exploração à mão: deixa a sessão aberta (live.py PASTA ...) e não confere nada
    print("sessão aberta em", pasta, flush=True); sys.exit(0)
try: Live(pasta).quit()
except BaseException: pass
time.sleep(3)
if opc == "trade":
    def comparar(orig, depois):
        out = subprocess.run([sys.executable, f"{dspaths.REPO}/docs/analise-referencias-2026-10-18/cenas/save45.py", "compare", orig, depois, "--max", "649"], capture_output=True, text=True, errors="replace").stdout
        return [l.strip() for l in out.splitlines() if "SAIU" in l or "ENTROU" in l]
    res["A"] = comparar(os.environ.get("SAV_A") or dspaths.orig_sav(ga), f"{pasta}/a.sav"); res["B"] = comparar(os.environ.get("SAV_B") or dspaths.orig_sav(gb), f"{pasta}/b-perfil2.sav")   # SAV_A / SAV_B: save de origem de cada lado, se não for o padrão
print(f"IR5 {ga} (A) x {gb} (B) {opc}: {res} ({time.time()-t0:.0f}s)", flush=True)
