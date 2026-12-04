"""TJ-HEARTHOME do plano de até 4 janelas (U1): o Poffin em grupo (Poffin House) e o Super Contest ligado (Contest Hall) de Hearthome City, geração 4 (Diamond, Pearl e Platinum). Ferramenta de TESTE, código nosso; os
saves são sempre CÓPIAS dos que o usuário preparou (o original nunca é aberto).

Uso: hearthome_n.py PASTA poffin|concurso [N]      (N = 2 ou 3 janelas; padrão 3: Diamond, Pearl e Platinum, nesta ordem)
Saves: poffin = perfil 3 de cada jogo (Poffin House, de frente para a cozinheira); concurso = perfil 4 (Contest Hall, de frente para a recepção dos concursos ligados). Vêm de DS_SAVES
(`Pokémon <Jogo>/saves/pokemon-<jogo>-perfilN.sav`) ou, com HEARTHOME_SAVES=PASTA, de `PASTA/<jogo>-perfilN.sav`.
Roteiro (achado com a sessão, determinístico: relógio e saves fixos):
  poffin: A na cozinheira até o menu (ALONE, IN A GROUP, INFO, EXIT); IN A GROUP; o jogo pede para salvar (YES, e YES para sobrescrever; o Platinum espera mais um A); o menu JOIN GROUP / BECOME LEADER;
    a janela 0 (Diamond) vira líder (e aceita o aviso de comunicação sem fio); cada uma das outras, UMA DE CADA VEZ, escolhe JOIN GROUP, aceita o aviso, escolhe o líder na lista, e o líder aceita ("X has contacted
    you. Let X join your group?"); o líder confirma o grupo ("Is this group OK?"); cada janela escolhe uma baga e a confirma; o cozimento corre sem mexer a colher até o RESULTS.
  concurso: A na recepção até o menu ENTER; ENTER; salvar; a categoria COOL; o Pokémon (o 1º da lista, ENTER); o mesmo grupo (líder, entradas uma de cada vez, confirmação); A até a Visual Competition começar.
Confere: (1) o menu aparece em todas; (2) o grupo se forma (cada janela chega à tela das bagas / à Visual Competition); (3) o RESULTS do Poffin é IGUAL nas N telas (tempo, transbordos, queimadas, Poffins feitos) e o
cronômetro da Visual Competition marca o mesmo tempo nas N; (4) cada janela tem as outras N-1 no grupo do link (peers) e o chip não perdeu quadro (rxq_perdidos=0).
Saída: PASTA/hearthome_*.png e uma linha por conferência; o código de saída é 0 se tudo passou."""
import sys, os, time
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
import grupo_ds as gd
import grupo_sessao as gs

JOGOS = ["Diamond", "Pearl", "Platinum"]
PERFIL = {"poffin": 3, "concurso": 4}


def save_de(jogo, perfil):
    pasta = os.environ.get("HEARTHOME_SAVES")
    if pasta: return f"{pasta}/{jogo.lower()}-perfil{perfil}.sav"
    return f"{dspaths.SAVES}/Pokémon {jogo}/saves/pokemon-{jogo.lower()}-perfil{perfil}.sav"


# ---- detectores de tela (cada imagem é uma janela: 256 x 384, a tela de cima e a de baixo)
def rgb(im): return np.asarray(im.convert("RGB"), dtype=int)


def branco(im, x0, y0, x1, y1):
    a = rgb(im)[y0:y1, x0:x1]
    return float(((a[..., 0] > 225) & (a[..., 1] > 225) & (a[..., 2] > 225)).mean())


def menu_alone(im): return branco(im, 3, 3, 70, 60) > 0.5          # ALONE, IN A GROUP, INFO, EXIT
def menu_enter(im): return branco(im, 3, 3, 55, 45) > 0.5          # ENTER, INFO, EXIT
def menu_categoria(im): return branco(im, 5, 94, 60, 101) > 0.4    # COOL ... TOUGH, EXIT (a caixa desce até y=103; a do perfil do jogador acaba em y=90)
def menu_lider(im): return branco(im, 160, 4, 240, 50) > 0.5       # JOIN GROUP, BECOME LEADER, EXIT


def laranja(a): return ((a[..., 0] > 220) & (a[..., 1] > 130) & (a[..., 1] < 200) & (a[..., 2] < 130))
def tela_bagas(im): return float(laranja(rgb(im)[192:]).mean()) > 0.35
def resultados(im): return branco(im, 0, 192, 256, 384) > 0.5
def visual(im):
    a = rgb(im)[:192]; r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((r > 200) & (g < 170) & (b > 120) & (b < 230) & (r > g + 60)).mean()) > 0.3
def party(im):
    a = rgb(im)[:192]; return float(((a[..., 2] > a[..., 0] + 40)).mean()) > 0.3


def iguais(ims, caixa, tol):
    x0, y0, x1, y1 = caixa
    cortes = [rgb(im)[y0:y1, x0:x1] for im in ims]
    return max(float(np.abs(c - cortes[0]).mean()) for c in cortes[1:]) <= tol


# ---- passos comuns
def A(G, quais, espera=500):
    for i in quais: G.key(i, "a", 4)
    G.run(espera)


def ate(G, pred, max=8, espera=500):
    """aperta A só nas janelas em que `pred` ainda é falso, até valer em todas (cada A avança uma fala depois de impressa, por isso as esperas longas)"""
    ims = G.shot_all()
    for _ in range(max):
        faltam = [i for i in range(G.n) if not pred(ims[i])]
        if not faltam: return True
        A(G, faltam, espera); ims = G.shot_all()
    return all(pred(im) for im in ims)


def espera_tela(G, pred, max=12, espera=300):
    for _ in range(max):
        if all(pred(im) for im in G.shot_all()): return True
        G.run(espera)
    return all(pred(im) for im in G.shot_all())


def salvar(G):
    """o modo em grupo pede para salvar: YES, e YES ao "já existe um save, sobrescrever?" (a cópia, nunca o original)"""
    todos = list(range(G.n))
    A(G, todos, 600)
    A(G, todos, 1500)


def yesno(im): return branco(im, 200, 106, 246, 134) > 0.5          # a caixa YES / NO do lado direito
def lista_com_lider(im):
    """a lista de líderes do JOIN GROUP: com o líder escrito (01:Zach  ID...) há ~200 pixels escuros na 1ª linha; vazia ("01:"), ~25"""
    a = rgb(im)[16:30, 12:125]
    return int(((a[..., 0] < 110) & (a[..., 1] < 110) & (a[..., 2] < 110)).sum()) > 100


def espera_um(G, i, pred, max=24, espera=250):
    """deixa o tempo correr até a janela i mostrar a tela que `pred` reconhece (o jogo leva um tempo diferente a cada passo)"""
    for _ in range(max):
        if pred(G.shot_all()[i]): return True
        G.run(espera)
    return pred(G.shot_all()[i])


def forma_grupo(G, L):
    """parte do menu JOIN GROUP / BECOME LEADER nas N janelas: a 0 vira líder, as outras entram UMA DE CADA VEZ (duas ao mesmo tempo dão "There appears to be a problem...") e o líder confirma.
    Cada passo espera a tela certa (a caixa YES/NO, o líder na lista); devolve False, com a captura do passo, se alguma não vier"""
    L("a janela 0 escolhe BECOME LEADER (e aceita o aviso da comunicação sem fio)")
    G.key(0, "down", 6); G.run(40)
    A(G, [0], 300)
    if not espera_um(G, 0, yesno): G.shot_all("hearthome_falha_lider"); return False
    A(G, [0], 400)
    for k in range(1, G.n):
        L(f"a janela {k} escolhe JOIN GROUP, aceita o aviso e escolhe o líder; o líder aceita")
        A(G, [k], 300)
        if not espera_um(G, k, yesno): G.shot_all(f"hearthome_falha_aviso{k}"); return False
        A(G, [k], 300)
        if not espera_um(G, k, lista_com_lider, max=40): G.shot_all(f"hearthome_falha_lista{k}"); return False
        A(G, [k], 300)
        if not espera_um(G, 0, yesno): G.shot_all(f"hearthome_falha_aceite{k}"); return False
        G.shot_all(f"hearthome_entrada{k}")
        A(G, [0], 500)
    L("o líder confirma o grupo (A e YES em \"Is this group OK?\")")
    A(G, [0], 400); A(G, [0], 800)
    return True


# ---- os dois recursos
def poffin(G, L, ok):
    todos = list(range(G.n))
    L("as janelas falam com a cozinheira até o menu ALONE / IN A GROUP")
    ok["o menu ALONE / IN A GROUP abriu nas janelas"] = ate(G, menu_alone)
    G.shot_all("hearthome_poffin_menu")
    L("IN A GROUP, e o jogo pede para salvar")
    for i in todos: G.key(i, "down", 6)
    G.run(60)
    A(G, todos, 500)
    salvar(G)
    ok["o menu JOIN GROUP / BECOME LEADER abriu nas janelas"] = ate(G, menu_lider)
    ok["o grupo se formou (o líder aceitou cada janela, uma de cada vez)"] = forma_grupo(G, L)
    if not ok["o grupo se formou (o líder aceitou cada janela, uma de cada vez)"]: return
    ok["as janelas chegaram juntas à escolha das bagas"] = espera_tela(G, tela_bagas)
    G.shot_all("hearthome_poffin_bagas")
    L("cada janela escolhe a 1ª baga e a confirma")
    A(G, todos, 500); A(G, todos, 800)
    L("o cozimento corre sem mexer a colher, até o RESULTS")
    chegou = espera_tela(G, resultados, max=40, espera=400)
    ims = G.shot_all("hearthome_poffin_resultados")
    ok["o RESULTS apareceu nas janelas"] = chegou
    ok["o RESULTS é igual nas janelas (tempo, transbordos, queimadas e Poffins feitos)"] = chegou and iguais(ims, (8, 192 + 8, 248, 192 + 188), 6.0)


def concurso(G, L, ok):
    todos = list(range(G.n))
    L("as janelas falam com a recepção dos concursos ligados até o menu ENTER")
    ok["o menu ENTER abriu nas janelas"] = ate(G, menu_enter, max=10)
    G.shot_all("hearthome_conc_menu")
    L("ENTER, e o jogo pede para salvar")
    A(G, todos, 500)
    salvar(G)
    ok["a escolha da categoria do concurso abriu nas janelas"] = ate(G, menu_categoria)
    L("COOL CONTEST; o Pokémon: o 1º da lista, ENTER")
    A(G, todos, 600); A(G, todos, 600); A(G, todos, 900)
    ok["a lista de Pokémon abriu nas janelas"] = espera_tela(G, party)
    A(G, todos, 500); A(G, todos, 900)
    ok["o menu JOIN GROUP / BECOME LEADER abriu nas janelas"] = ate(G, menu_lider)
    ok["o grupo se formou (o líder aceitou cada janela, uma de cada vez)"] = forma_grupo(G, L)
    if not ok["o grupo se formou (o líder aceitou cada janela, uma de cada vez)"]: return
    L("A até a Visual Competition começar")
    pend = list(range(G.n))
    for _ in range(40):
        ims = G.shot_all()
        pend = [i for i in range(G.n) if not visual(ims[i])]
        if not pend: break
        A(G, pend, 450)
    ims = G.shot_all("hearthome_conc_visual")
    ok["a Visual Competition começou nas janelas"] = not pend
    ok["o cronômetro da Visual Competition é o mesmo nas janelas"] = not pend and iguais(ims, (95, 40, 165, 92), 8.0)


def main(a):
    if len(a) < 2 or a[1] not in PERFIL: print(__doc__.split("\n")[2]); return 2
    pasta, modo = a[0], a[1]
    n = int(a[2]) if len(a) > 2 else 3
    jogos = JOGOS[:n]; perfil = PERFIL[modo]
    t0 = time.time()
    G = gd.Grupo(pasta, jogos, perfis=[perfil] * n, sav_de={i: save_de(g, perfil) for i, g in enumerate(jogos)})
    ok = {}
    try:
        def L(txt): print("  --", txt, flush=True)
        L(f"{n} janelas ({', '.join(jogos)}), perfil {perfil}: do título ao mundo")
        gd.drive(G, [gs.roteiro_mundo(j) for j in G.jogos])
        {"poffin": poffin, "concurso": concurso}[modo](G, L, ok)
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
