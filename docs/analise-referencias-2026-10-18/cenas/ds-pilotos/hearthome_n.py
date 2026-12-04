"""TJ-HEARTHOME do plano de até 4 janelas (U1): o Poffin em grupo (Poffin House) e o Super Contest ligado (Contest Hall) de Hearthome City, geração 4 (Diamond, Pearl e Platinum). Ferramenta de TESTE, código nosso; os
saves são sempre CÓPIAS dos que o usuário preparou (o original nunca é aberto).

Uso: hearthome_n.py PASTA poffin|concurso [N]      (N = 2, 3 ou 4 janelas; padrão 3: Diamond, Pearl e Platinum, nesta ordem; a 4ª é uma SEGUNDA CÓPIA do Platinum, com o mesmo save e outro número de
perfil, porque o MAC é por jogo e perfil; HEARTHOME_JOGOS=Diamond,Platinum,Platinum troca a lista, para experimentos)
Saves: poffin = perfil 3 de cada jogo (Poffin House, de frente para a cozinheira); concurso = perfil 4 (Contest Hall, de frente para a recepção dos concursos ligados). Vêm de DS_SAVES
(`Pokémon <Jogo>/saves/pokemon-<jogo>-perfilN.sav`) ou, com HEARTHOME_SAVES=PASTA, de `PASTA/<jogo>-perfilN.sav`.
Roteiro (achado com a sessão, determinístico: relógio e saves fixos):
  poffin: A na cozinheira até o menu (ALONE, IN A GROUP, INFO, EXIT); IN A GROUP; o jogo pede para salvar (YES, e YES para sobrescrever; o Platinum espera mais um A); o menu JOIN GROUP / BECOME LEADER;
    a janela 0 (Diamond) vira líder (e aceita o aviso de comunicação sem fio); cada uma das outras, UMA DE CADA VEZ, escolhe JOIN GROUP, aceita o aviso, escolhe o líder na lista, e o líder aceita ("X has contacted
    you. Let X join your group?"); o líder confirma o grupo ("Is this group OK?"); cada janela escolhe uma baga e a confirma; o cozimento corre sem mexer a colher até o RESULTS.
  concurso: A na recepção até o menu ENTER; ENTER; salvar; a categoria COOL; o Pokémon (o 1º da lista, ENTER); o mesmo grupo (líder, entradas uma de cada vez, confirmação); A até a Visual Competition começar;
    DONE! em cada janela; a apresentação (A), a Dance (sem tocar nada: o jogo segue sozinho) e o Acting: a cada atuação o cursor vai ao canto de cima à esquerda e se escolhe o 1º golpe ou o 2º, alternando
    (o último golpe usado fica acinzentado e o cursor FICA nele), e o jurado marcado; os resultados por categoria, a coroação e a volta ao Contest Hall.
  O jogo às vezes responde "There appears to be a problem..." ao pedido de entrada no grupo (duas janelas ao mesmo tempo; ou, no concurso, a 4ª janela): a janela dispensa o aviso (A), o jogo volta à lista de
  líderes e ela escolhe o líder de novo (até 3 tentativas); na 2ª o líder recebe o pedido.
Confere: (1) o menu aparece em todas; (2) o grupo se forma (cada janela chega à tela das bagas / à Visual Competition); (3) o RESULTS do Poffin é IGUAL nas N telas (tempo, transbordos, queimadas, Poffins feitos) e o
cronômetro da Visual Competition marca o mesmo tempo nas N; (4) o concurso vai até o fim e as N janelas voltam juntas ao salão (piso rosa e botão do Poketch), cada uma passando pelo menu de golpes do Acting;
(5) cada janela tem as outras N-1 no grupo do link (peers) e o chip não perdeu quadro (rxq_perdidos=0). Não compara os placares do concurso: cada janela destaca o próprio jogador.
Saída: PASTA/hearthome_*.png e uma linha por conferência; o código de saída é 0 se tudo passou."""
import sys, os, time
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
import grupo_ds as gd
import grupo_sessao as gs

JOGOS = ["Diamond", "Pearl", "Platinum", "Platinum"]     # com 4 janelas, a 4ª é uma segunda cópia do Platinum (o MAC é por jogo e perfil: ela usa outro número de perfil)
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
def menu_golpes(im):
    """o menu de golpes do Acting (4 cartões verdes, vermelhos ou azuis na tela de baixo); o dos jurados e o logo do concurso ficam abaixo de 0,5"""
    r = rgb(im)[192 + 108:384 - 4, 10:250]; R, G, B = r[..., 0], r[..., 1], r[..., 2]
    return float(((G > R + 40) | (B > R + 70) | ((R > 180) & (G < 90) & (B < 90))).mean()) > 0.6
def salao(im):
    """de volta ao Contest Hall: piso rosa na tela de cima e o botão vermelho do Poketch na de baixo (durante o concurso não há nenhum dos dois)"""
    a = rgb(im); t = a[:140]; r, g, b = t[..., 0], t[..., 1], t[..., 2]
    piso = float(((r > 215) & (g > 130) & (g < 190) & (b > 135) & (b < 200) & (r > g + 30)).mean()) > 0.15
    v = a[300:340, 215:245]
    return piso and float(((v[..., 0] > 200) & (v[..., 1] < 80) & (v[..., 2] < 80)).mean()) > 0.5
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
    Cada passo espera a tela certa (a caixa YES/NO, o líder na lista); devolve False, com a captura do passo, se alguma não vier. Se uma janela recebe "There appears to be a problem..." depois de escolher o líder
    (acontece com a 4ª do concurso), ela dispensa o aviso (A), o jogo volta à lista de líderes e ela escolhe o líder de novo (até 3 tentativas): na 2ª o líder recebe o pedido"""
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
        aceito = False
        for tentativa in range(3):
            if tentativa:
                L(f"a janela {k} recebeu \"There appears to be a problem...\": dispensa o aviso e escolhe o líder de novo")
                A(G, [k], 500)
            if not espera_um(G, k, lista_com_lider, max=40): G.shot_all(f"hearthome_falha_lista{k}"); return False
            A(G, [k], 300)
            if espera_um(G, 0, yesno, max=16): aceito = True; break
        if not aceito: G.shot_all(f"hearthome_falha_aceite{k}"); return False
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


def concurso_ate_visual(G, L, ok):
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
    return not pend


def acting_ate_o_fim(G, L, ok, max_rodadas=70, nomes=False):
    """a Dance corre sem tocar nada; no Acting o A escolhe o golpe marcado e o jurado marcado. O cursor FICA no último golpe usado (acinzentado, o A não faz nada), então a cada menu vai-se ao canto de cima
    à esquerda (ESQ ESQ CIMA CIMA) e se escolhe o 1º golpe ou o 2º (DIREITA), alternando: um golpe não pode se repetir em duas atuações seguidas"""
    alterna = [False] * G.n; golpes = [0] * G.n
    for r in range(max_rodadas):
        ims = G.shot_all(f"hearthome_conc_r{r:02d}" if nomes else None)
        if fim_concurso(ims): return True, golpes
        no_menu = [i for i in range(G.n) if menu_golpes(ims[i])]
        for i in no_menu: golpes[i] += 1
        for b in ("left", "left", "up", "up"):
            for i in no_menu: G.key(i, b, 6)
            if no_menu: G.run(15)
        for i in no_menu:
            if alterna[i]: G.key(i, "right", 6)
            alterna[i] = not alterna[i]
        if no_menu: G.run(15)
        for i in range(G.n): G.key(i, "a", 4)
        G.run(450)
    return False, golpes


def fim_concurso(ims): return all(salao(im) for im in ims)


def joga_concurso(G, L, ok):
    L("a Visual Competition: DONE! nas janelas")
    for i in range(G.n): G.tap(i, 218, 168, 8)
    G.run(300)
    L("a apresentação, a Dance (sem tocar nada), o Acting (um golpe por atuação), os resultados e a volta ao salão")
    fim, golpes = acting_ate_o_fim(G, L, ok, max_rodadas=140)
    G.shot_all("hearthome_conc_fim")
    ok["o concurso foi até o fim (Visual, Dance, Acting e os resultados) e as janelas voltaram ao salão"] = fim
    ok[f"cada janela passou pelo menu de golpes do Acting ({golpes} vezes vistas)"] = all(g >= 3 for g in golpes)


def concurso(G, L, ok):
    if concurso_ate_visual(G, L, ok): joga_concurso(G, L, ok)


def main(a):
    if len(a) < 2 or a[1] not in PERFIL: print([l for l in __doc__.splitlines() if l.startswith("Uso:")][0]); return 2
    pasta, modo = a[0], a[1]
    n = int(a[2]) if len(a) > 2 else 3
    jogos = os.environ["HEARTHOME_JOGOS"].split(",") if os.environ.get("HEARTHOME_JOGOS") else JOGOS[:n]     # HEARTHOME_JOGOS=Diamond,Platinum,Platinum troca a lista (experimentos)
    n = len(jogos); perfil = PERFIL[modo]
    t0 = time.time()
    perfis = []
    for g in jogos: perfis.append(perfil if g not in jogos[:len(perfis)] else 2)       # a cópia de um jogo que já está no grupo usa outro número de perfil (o MAC é por jogo e perfil)
    G = gd.Grupo(pasta, jogos, perfis=perfis, sav_de={i: save_de(g, perfil) for i, g in enumerate(jogos)})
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
