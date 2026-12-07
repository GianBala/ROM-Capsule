"""U3 do plano de até 4 janelas: o Link Pokéathlon (HeartGold e SoulSilver) com 2, 3 ou 4 janelas, até a escolha de Pokémon do percurso Speed & Jump. Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso: pokeathlon_n.py PASTA [N]          (N = 2, 3 ou 4; padrão 4)
As janelas, na ordem: HeartGold perfil 3 (o líder), SoulSilver perfil 3, HeartGold perfil 4 e SoulSilver perfil 4. Os perfis 4 usam CÓPIAS dos mesmos saves do balcão (build/tmp/saves-roteiro/heartgold-p3.sav e
soulsilver-p3.sav: o jogador de frente para o balcão do Link Pokéathlon, na Pokéathlon Dome): o MAC do Wi-Fi segue o jogo e o perfil, então o jogo enxerga consoles diferentes.
O roteiro (achado com a sessão grupo_sessao.py, para este layout, porque o relógio e os saves são os mesmos): a atendente ("This is the reception for the Link Pokéathlon"), JOIN, salvar? SIM, sobrescrever? SIM,
o percurso A (Speed & Jump), e a pergunta de quem será o líder: o 1º escolhe BECOME LEADER (e "DS Wireless Communications" SIM); os outros escolhem JOIN GROUP UM DE CADA VEZ (duas entrando juntas dão
"There appears to be a problem...") e o líder aceita cada uma ("Let X join your group?" SIM); com menos de 4 o líder inicia com os membros (A); "Is this group OK?" SIM.
Confere: todas as janelas na escolha de Pokémon do percurso (a tela de cima fica verde-azulada), peers = N-1 e nenhum quadro perdido. Saída: PASTA/final.png; o código de saída é 0 se tudo passou."""
import sys, os, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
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
