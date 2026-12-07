"""U3 do plano de até 4 janelas: o Link Pokéathlon (HeartGold e SoulSilver) com 2, 3 ou 4 janelas, até a escolha de Pokémon do percurso Speed & Jump. Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso: pokeathlon_n.py PASTA [N]          (N = 2, 3 ou 4; padrão 4)
Variáveis: EVENTO=1 segue o PERCURSO INTEIRO depois da escolha (cada janela arrasta 3 Pokémon, os eventos Hurdle Dash, Lamp Jump, o 3º e o Relay Run, o placar e a volta ao salão; ~430 a 500 s); PAUSA=1 deixa as janelas no ar na escolha para explorar com o grupo_sessao.py.
As janelas, na ordem: HeartGold perfil 3 (o líder), SoulSilver perfil 3, HeartGold perfil 4 e SoulSilver perfil 4. Os perfis 4 usam CÓPIAS dos mesmos saves do balcão (build/tmp/saves-roteiro/heartgold-p3.sav e
soulsilver-p3.sav: o jogador de frente para o balcão do Link Pokéathlon, na Pokéathlon Dome): o MAC do Wi-Fi segue o jogo e o perfil, então o jogo enxerga consoles diferentes.
O roteiro (achado com a sessão grupo_sessao.py, para este layout, porque o relógio e os saves são os mesmos): a atendente ("This is the reception for the Link Pokéathlon"), JOIN, salvar? SIM, sobrescrever? SIM,
o percurso A (Speed & Jump), e a pergunta de quem será o líder: o 1º escolhe BECOME LEADER (e "DS Wireless Communications" SIM); os outros escolhem JOIN GROUP UM DE CADA VEZ (duas entrando juntas dão
"There appears to be a problem...") e o líder aceita cada uma ("Let X join your group?" SIM); com menos de 4 o líder inicia com os membros (A); "Is this group OK?" SIM.
Confere: todas as janelas na escolha de Pokémon do percurso (a tela de cima fica verde-azulada), peers = N-1 e nenhum quadro perdido. Saída: PASTA/final.png; o código de saída é 0 se tudo passou."""
import sys, os, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
from PIL import ImageChops, ImageStat
import dspaths
import grupo_ds as gd
import grupo_sessao as gs
R = dspaths.REPO
RESERVA = f"{R}/build/tmp/saves-roteiro"


def tela_escolha(im):
    """A tela de cima da escolha de Pokémon do percurso é verde-azulada (~25% dos pixels); a do balcão é azul-marinho (~5%)."""
    top = im.crop((0, 0, 256, 192)).convert("RGB")
    px = list(top.getdata())
    n = sum(1 for r, g, b in px if g > 110 and b > 110 and r < 100 and abs(g - b) < 70)
    return n / len(px)


def igual(a, b, tol=0.02):
    """as duas imagens (PIL) são iguais, a menos de uma fração tol de pixels diferentes"""
    d = ImageChops.difference(a, b).convert("L").point(lambda v: 255 if v > 12 else 0)
    return d.histogram()[255] / (a.size[0] * a.size[1]) <= tol


def percurso(G, n, t0):
    """EVENTO=1: depois da escolha, o percurso INTEIRO do Link Pokéathlon (Speed & Jump): cada janela arrasta 3 Pokémon para os espaços da direita (o arrasto só pega com parada no fim) e confirma; o locutor,
    a corrida do Hurdle Dash (toques nos 3 Pokémon para pular), o placar, e os outros eventos até a volta ao salão. Confere que o placar do 1º evento é IGUAL nas janelas (o ranking sai dos dados trocados),
    que cada janela volta ao salão (a tela de cima deixa de ser o placar claro), peers = N-1 e nenhum quadro perdido."""
    ICONES, ESPACOS = (20, 67, 115), ((212, 45), (212, 85), (212, 128))
    def rodadas(r, passo):                                         # A em todas e espera
        for _ in range(r):
            for i in range(n): G.key(i, "a", 4)
            G.run(passo)
    for k in range(3):
        for i in range(n): G.drag(i, ICONES[k], 43, ESPACOS[k][0], ESPACOS[k][1], 20, 20)
        G.run(120)
    G.run(200); G.shot_all("escolhidos")
    for i in range(n): G.tap(i, 224, 135, 8)                       # "Are these three OK?" SIM
    G.run(900)
    rodadas(3, 250); rodadas(4, 300); rodadas(12, 200); rodadas(6, 200)   # o locutor e as regras do Hurdle Dash
    print(f"  a corrida do Hurdle Dash começou ({time.time() - t0:.0f} s)", flush=True)
    for _ in range(80):                                            # a corrida: toca nos 3 Pokémon de cada janela para pular as barreiras
        for i in range(n):
            for x in (48, 128, 208): G.tap(i, x, 108, 3)
        G.run(40)
    G.shot_all("fim_corrida")
    rodadas(6, 250)                                                # o anúncio dos resultados do 1º evento
    ims = G.shot_all("placar_evento1")
    baixo = [im.crop((0, 192, 256, 384)) for im in ims]
    vivo = ImageStat.Stat(baixo[0].convert("L")).stddev[0] > 12
    placar = vivo and all(igual(baixo[0], b) for b in baixo[1:])
    print(f"  o placar do 1º evento é igual nas {n} janelas: {placar}", flush=True)
    rodadas(8, 250); rodadas(16, 240); rodadas(10, 240); rodadas(16, 240); rodadas(12, 240)   # eventos 2 a 4 (Lamp Jump, o 3º e o Relay Run) sem toques
    mundo = False
    for r in range(110):                                           # o fim da cerimônia: a volta ao salão (tela de cima escura e com desenho)
        rodadas(1, 240)
        if r >= 40 and (r + 1) % 3 == 0:
            ims = G.shot_all("fim")
            topo = [ImageStat.Stat(im.crop((0, 0, 256, 192)).convert("L")) for im in ims]
            if all(t.mean[0] < 110 and t.stddev[0] > 25 for t in topo): mundo = True; break
    print(f"  as {n} janelas voltaram ao salão: {mundo} (depois de {r + 1} rodadas finais)", flush=True)
    ps = G.peers()
    contas = all(p[0] == n - 1 and p[2] == 0 for p in ps)
    for i, p in enumerate(ps): print(f"  janela {i}: peers={p[0]} rxq_max={p[1]} rxq_perdidos={p[2]}")
    ok = placar and mundo and contas
    print("RESULTADO:", "ok" if ok else "FALHOU", f"({n} janelas, o percurso inteiro, {time.time() - t0:.0f} s)", flush=True)
    return 0 if ok else 1


def main(a):
    pasta = a[0]
    n = int(a[1]) if len(a) > 1 else 4
    if n not in (2, 3, 4): print("N tem de ser 2, 3 ou 4"); return 2
    jogos = ["HeartGold", "SoulSilver", "HeartGold", "SoulSilver"][:n]
    perfis = [3, 3, 4, 4][:n]
    saves = [f"{RESERVA}/heartgold-p3.sav", f"{RESERVA}/soulsilver-p3.sav", f"{RESERVA}/heartgold-p3.sav", f"{RESERVA}/soulsilver-p3.sav"][:n]
    t0 = time.time()
    G = gd.Grupo(pasta, jogos, perfis=perfis, sav_de={i: s for i, s in enumerate(saves)})
    try:
        def k(i, b, h=4, r=30): G.key(i, b, h); G.run(r)
        def kk(b, r):                                              # a mesma tecla nas janelas 1 a N-1
            for i in range(1, n): G.key(i, b, 4)
            G.run(r)
        t, rets = gd.drive(G, [gs.roteiro_mundo(j) for j in jogos])
        print(f"no mundo, diante do balcão ({t} quadros)", flush=True)
        for _ in range(4): k(0, "a", 4, 250)                       # a atendente: "This is the reception for the Link Pokéathlon" ... "Would you like to try it?"
        k(0, "a", 4, 300)                                          # JOIN
        k(0, "a", 4, 500); G.run(300)                              # salvar? SIM (e "já existe um save: sobrescrever?")
        k(0, "a", 4, 600); G.run(900)                              # sobrescrever? SIM, e o salvamento
        k(0, "a", 4, 400)                                          # o percurso A (Speed & Jump)
        k(0, "a", 4, 400)                                          # "Please decide which of you will become the group leader" e o menu
        k(0, "down", 4, 30); k(0, "a", 4, 400)                     # BECOME LEADER
        for _ in range(4): kk("a", 250)                            # os outros: a recepção
        kk("a", 300); kk("a", 500); G.run(300); kk("a", 600); G.run(900)   # JOIN, salvar, sobrescrever, o salvamento
        k(0, "a", 4, 400)                                          # o líder: "DS Wireless Communications will be launched" SIM
        kk("a", 400); kk("a", 400)                                 # os outros: o percurso A e o menu JOIN GROUP / BECOME LEADER
        for w in range(1, n):                                      # UMA de cada vez
            k(w, "a", 4, 600); G.run(600)                          # JOIN GROUP
            k(w, "a", 4, 600); G.run(900)                          # DS Wireless Communications SIM: aparece a lista de líderes
            k(w, "a", 4, 500); G.run(300)                          # JOIN THIS GROUP
            k(0, "a", 4, 500); G.run(300)                          # o líder: "Let X join your group?" SIM
        if n < 4: k(0, "a", 4, 500)                                # com menos de 4 o líder inicia com os membros
        k(0, "a", 4, 600); G.run(900)                              # "Is this group OK?" SIM
        G.shot_all("escolha")
        if os.environ.get("EVENTO"): return percurso(G, n, t0)             # EVENTO=1: segue o percurso inteiro depois da escolha
        if os.environ.get("PAUSA"):                                # PAUSA=1: deixa as janelas no ar para explorar o que vem depois com o grupo_sessao.py (comando cmd) até existir PASTA/fim
            open(f"{G.p}/jogos.txt", "w").write(" ".join(f"{j}:{pf}" for j, pf in zip(jogos, perfis)))
            open(f"{G.p}/no_ar", "w").write("1")
            print("janelas no ar: dirija com grupo_sessao.py PASTA ...; encerre com quit", flush=True)
            while not os.path.exists(f"{G.p}/fim"): time.sleep(0.5)
        G.run(60)
        ims = G.shot_all("final")
        ps = G.peers()
        fr = [tela_escolha(im) for im in ims]
        ok = True
        for i, (j, pf) in enumerate(zip(jogos, perfis)):
            bom = fr[i] > 0.15 and ps[i][0] == n - 1 and ps[i][2] == 0
            ok = ok and bom
            print(f"  {j} perfil {pf}: escolha de Pokémon {'sim' if fr[i] > 0.15 else 'NÃO'} (verde-azul {fr[i]:.2f}); peers={ps[i][0]} rxq_max={ps[i][1]} rxq_perdidos={ps[i][2]} -> {'ok' if bom else 'FALHOU'}")
        print("RESULTADO:", "ok" if ok else "FALHOU", f"({n} janelas, {time.time() - t0:.0f} s)", flush=True)
        return 0 if ok else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
