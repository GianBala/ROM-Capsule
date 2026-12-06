"""TJ-ENTRALINK do plano de até 4 janelas (N3 e U9): a Funfest Mission em grupo do Black 2 e White 2 (geração 5), com 2, 3 e 4 jogadores DIFERENTES. Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS do
que o usuário preparou (o White 2 do perfil 2, com a primeira missão do Entralink já aceita e salva; o original nunca é aberto).

Uso: entralink_n.py PASTA [N]       (N = 2, 3 ou 4 janelas; padrão 2: o White 2 em N janelas, perfis 2, 3, 4 e 1, que dão MACs diferentes)
Save: DS_SAVES (`Pokémon White 2/saves/pokemon-white2-perfil2.sav`) ou, com ENTRALINK_SAVE=ARQUIVO, o arquivo dado.
TREINADORES DIFERENTES: o jogo só conta como participantes treinadores diferentes (três cópias do mesmo save, "Antonio", ficam em 2). Por isso o piloto gera, a partir do save de origem, uma cópia por janela com outro
nome e outro ID (`cenas/save5_treinador.py`: Beatriz, Gabriel e Camilla, e refaz as somas de verificação do save, que o jogo confere), em PASTA/treinadorN.sav; a janela 0 fica com o treinador original (Antonio).
ENTRALINK_MESMO_TREINADOR=1 deixa as cópias idênticas (o experimento que dá "Participants 2"); ENTRALINK_SAVES=ARQ0,ARQ1,...: um save por janela; ENTRALINK_JOGOS=White2,White2,Black2: jogos diferentes.
O que o jogo diz (ajuda da C-Gear e o careca do Entralink): as missões se começam no Entree e se entra na missão de outro jogador pelo TAG LOG da C-Gear ("FUNFEST MISSION!" rola na barra do meio quando um
amigo está numa missão; tocando nela o jogo pergunta "Do you want to join ...?"). O Entralink em si NÃO mostra os outros jogadores: cada janela só vê o próprio personagem. O jogo aceita até 100 participantes.
Roteiro (achado com a sessão, determinístico: relógio e saves fixos):
  1. todas as janelas até o mundo (Continue; "Launch C-Gear communications?" YES);
  2. amizade: a janela 0 troca o Friend Code pelo infravermelho (C-Gear > IR > FRIEND CODE, salvar YES) com cada uma das outras, UMA DE CADA VEZ ("Your friend has been registered in the Friend Roster!"); o jogo
     mostra o Tag Log de quem está no Friend Roster;
  3. o anfitrião (janela 0): C-Gear > WIRELESS > ENTRALINK, sobe até a árvore (o Entree), ACCEPT A FUNFEST MISSION, a 2ª missão da lista, BEGIN A MISSION e YES: a missão começa no mundo (a missão se joga fora do Entralink);
  4. cada uma das outras, uma de cada vez: toca na barra do Tag Log, o jogo pergunta "Do you want to join ...?" (CHECK, YES, NO) e ela responde YES: "joined the mission!".
Confere: (1) cada janela foi registrada no Friend Roster e recebeu a pergunta do Tag Log; (2) o número de participantes que o anfitrião mostra deixa de ser 1, se estabiliza (os dados da missão viajam nos beacons, com
atraso), é IGUAL a N (a imagem do número, aprendida com 2, 3 e 4) e as janelas que entraram mostram o mesmo; (3) cada janela tem as outras N-1 no grupo do link (peers) e o chip não perdeu quadro (rxq_perdidos=0).
ENTRALINK_TODOS=1 também registra as janelas que entram como amigas entre si (experimento). A missão não é jogada até o fim.
Saída: PASTA/entralink_*.png e uma linha por conferência; o código de saída é 0 se tudo passou."""
import sys, os, time
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); sys.path.insert(0, os.path.join(D, ".."))
import dspaths
import grupo_ds as gd

SIGS = {2: "000101010001000000010000000001000000000100000001000000010000000001000000010000000100000000010101010105",
        3: "000101010001000000010100000001000000000100000101000000000001000000000101000000010100000001000101010005",
        4: "000001010000010001000001000100000100010000010001000100000100010000010001010101010000000100000000010005"}
SIG2 = SIGS[2]     # a imagem do número 2 ao lado de "Participants" (aprendida em 4/12/2026)
JOGO = "White2"
TREINADORES = [None, ("Beatriz", 0x1111, 0x2222), ("Gabriel", 0x3333, 0x4444), ("Camilla", 0x5555, 0x6666)]     # nome, TID e SID das cópias (a janela 0 fica com o treinador original)
PERFIS = [2, 3, 4, 1]       # o MAC é por jogo e perfil: janelas do mesmo jogo precisam de números de perfil diferentes


def save_origem(jogo=JOGO, i=None):
    lista = os.environ.get("ENTRALINK_SAVES")          # ENTRALINK_SAVES=ARQ0,ARQ1,...: um save por janela (por exemplo, treinadores trocados com save5_treinador.py)
    if lista and i is not None: return lista.split(",")[i]
    if jogo == "Black2": return os.environ.get("ENTRALINK_SAVE_BLACK2") or f"{dspaths.SAVES}/Pokémon Black 2/saves/pokemon-black2-perfil2.sav"
    return os.environ.get("ENTRALINK_SAVE") or f"{dspaths.SAVES}/Pokémon White 2/saves/pokemon-white2-perfil2.sav"


def rgb(im): return np.asarray(im.convert("RGB"), dtype=int)


def dialogo_tag_log(im):
    """a pergunta "Do you want to join ...?" do Tag Log: a tela de baixo vira uma grade verde (sem ela, 0)"""
    b = rgb(im)[192:]
    return float(((b[..., 1] > b[..., 0] + 40) & (b[..., 1] > b[..., 2] + 40)).mean()) > 0.1


def aviso_amigo(im):
    """"Your friend has been registered in the Friend Roster!": a caixa branca no alto da tela de baixo"""
    a = rgb(im)[197:247, 4:252]
    return float(((a[..., 0] > 225) & (a[..., 1] > 225) & (a[..., 2] > 225)).mean()) > 0.5


def participantes(im):
    """a imagem do número ao lado de "Participants" no quadro da missão (tela de baixo, canto de cima à direita), recortada nos pixels claros: cada número tem uma imagem própria"""
    r = rgb(im)[212:236, 226:252].min(axis=2) > 170
    ys, xs = np.where(r)
    if not len(ys): return b""
    return r[ys.min():ys.max() + 1, xs.min():xs.max() + 1].tobytes() + bytes([r[ys.min():ys.max() + 1, xs.min():xs.max() + 1].shape[1]])


def A(G, quais, espera=400, hold=10):
    for i in quais: G.key(i, "a", hold)
    G.run(espera)


def toque(G, i, x, y, espera=400, hold=10):
    G.tap(i, x, y, hold); G.run(espera)


def espera_um(G, i, pred, max=24, espera=250):
    for _ in range(max):
        if pred(G.shot_all()[i]): return True
        G.run(espera)
    return pred(G.shot_all()[i])


def ate_o_mundo(G):
    for b in ("start", "a", "a", "a", "a", "a"):
        for i in range(G.n): G.key(i, b, 4)
        G.run(250)
    for i in range(G.n): G.key(i, "a", 10)           # "Launch C-Gear communications?" YES
    G.run(900)


def amizade(G, a, b):
    """as janelas a e b trocam o Friend Code pelo IR (as outras ficam paradas): C-Gear > IR > FRIEND CODE, salvar YES; o jogo mostra "registered in the Friend Roster!" nas duas"""
    for i in (a, b): toque(G, i, 68, 60, 250, 8)
    for i in (a, b): toque(G, i, 90, 160, 300, 8)
    for i in (a, b): toque(G, i, 190, 77, 8, 8)
    G.run(2400)
    ims = G.shot_all(f"entralink_amigo{a}{b}")
    ok = aviso_amigo(ims[a]) and aviso_amigo(ims[b])
    for i in (a, b): toque(G, i, 210, 180, 300, 8)         # QUIT
    return ok


def inicia_missao(G):
    """o anfitrião (janela 0): C-Gear > WIRELESS > ENTRALINK, sobe até o Entree, escolhe a 2ª missão da lista e começa"""
    toque(G, 0, 186, 58, 300, 8)
    toque(G, 0, 70, 60, 500, 8)
    A(G, [0], 900)                                       # "X warped to the Entralink!"
    for _ in range(3): G.key(0, "up", 16); G.run(20)
    G.run(60)
    A(G, [0], 400); A(G, [0], 400)                       # "Checked your Entree." e o menu do Entree
    toque(G, 0, 125, 43, 400)                            # ACCEPT A FUNFEST MISSION
    toque(G, 0, 110, 71, 400)                            # o 1º toque rola a lista...
    toque(G, 0, 110, 72, 500, 14)                        # ...o 2º escolhe a missão
    toque(G, 0, 60, 181, 500, 14)                        # BEGIN A MISSION
    G.shot_all("entralink_pergunta")
    toque(G, 0, 218, 108, 600, 14)                       # YES


def main(a):
    pasta = a[0]
    n = int(a[1]) if len(a) > 1 else 2
    t0 = time.time()
    jogos = os.environ["ENTRALINK_JOGOS"].split(",") if os.environ.get("ENTRALINK_JOGOS") else [JOGO] * n     # ENTRALINK_JOGOS=White2,White2,Black2: treinadores diferentes (experimento)
    n = len(jogos)
    perfis = [PERFIS[jogos[:i].count(g)] for i, g in enumerate(jogos)]          # a cópia de um jogo que já está no grupo usa outro número de perfil
    fontes = {i: save_origem(g, i) for i, g in enumerate(jogos)}
    mesmo = bool(os.environ.get("ENTRALINK_MESMO_TREINADOR"))
    if n > 1 and not mesmo and not os.environ.get("ENTRALINK_SAVES"):
        import save5_treinador as st
        os.makedirs(pasta, exist_ok=True)
        for i in range(1, n):
            if jogos[i] != "White2": continue                                   # o Black 2 já é outro treinador (Michael)
            d = bytearray(open(fontes[i], "rb").read()); nome, tid, sid = TREINADORES[i]
            st.troca(d, nome, tid, sid)
            fontes[i] = os.path.abspath(f"{pasta}/treinador{i}.sav").replace("\\", "/"); open(fontes[i], "wb").write(bytes(d))
    G = gd.Grupo(pasta, jogos, perfis=perfis, sav_de=fontes)
    ok = {}
    try:
        def L(txt): print("  --", txt, flush=True)
        L(f"{n} janelas ({', '.join(jogos)}; perfis {perfis}): do título ao mundo")
        ate_o_mundo(G)
        G.shot_all("entralink_mundo")
        pares = [(0, b) for b in range(1, n)]
        if os.environ.get("ENTRALINK_TODOS"): pares += [(i, j) for i in range(1, n) for j in range(i + 1, n)]       # experimento: também as que entram são amigas entre si
        for a, b in pares:
            L(f"as janelas {a} e {b} trocam o Friend Code pelo infravermelho")
            ok[f"a janela {b} foi registrada no Friend Roster da {a}"] = amizade(G, a, b)
        L("a janela 0 vai ao Entralink e começa uma Funfest Mission")
        inicia_missao(G)
        ims = G.shot_all("entralink_missao")
        sozinho = participantes(ims[0])
        for k in range(1, n):
            L(f"a janela {k} toca no Tag Log e entra na missão")
            toque(G, k, 128, 92, 400)
            pergunta = espera_um(G, k, dialogo_tag_log, max=16)
            G.shot_all(f"entralink_tag{k}")
            ok[f"a janela {k} recebeu a pergunta do Tag Log (\"Do you want to join...?\")"] = pergunta
            if not pergunta: break
            toque(G, k, 135, 180, 400)                    # YES
        L("espera o número de participantes do anfitrião mudar e se estabilizar (os dados da missão viajam nos beacons, com atraso)")
        sig = sozinho; est = 0
        for _ in range(30):
            ims = G.shot_all()
            atual = participantes(ims[0])
            est = est + 1 if atual == sig and atual != sozinho else 0
            sig = atual
            if est >= 3: break
            G.run(300)
        ims = G.shot_all("entralink_fim")
        sigs = [participantes(im) for im in ims]
        print(f"     assinatura do número no anfitrião: {sigs[0].hex()}", flush=True)
        ok["o número de participantes do anfitrião mudou (deixou de ser 1) e se estabilizou"] = est >= 3
        ok["as janelas que entraram mostram o mesmo número que o anfitrião"] = all(sg == sigs[0] for sg in sigs[1:])
        if n == 2 or (n in SIGS and not mesmo and not os.environ.get("ENTRALINK_SAVES") and not os.environ.get("ENTRALINK_JOGOS")):
            ok[f"o número é o do {n} (a imagem do {n}, aprendida em 4/12/2026)"] = sigs[0].hex() == SIGS[n]
        elif sigs[0].hex() == SIG2:
            print(f"  AVISO: com {n} janelas o número de participantes ficou em 2, não em {n}; com treinadores repetidos (mesmo nome e ID) o jogo não conta as cópias como jogadores a mais, use treinadores diferentes (padrão do piloto)", flush=True)
        ps = G.peers()
        for k, v in ok.items(): print(f"  {k}: {v}", flush=True)
        for i, p in enumerate(ps): print(f"  janela {i}: peers={p[0]} (esperado {n - 1}) rxq_max={p[1]} rxq_perdidos={p[2]}", flush=True)
        todo = all(ok.values()) and all(p[0] == n - 1 and p[2] == 0 for p in ps)
        print("RESULTADO:", "ok" if todo else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if todo else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
