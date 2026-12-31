"""TJ-BAT-SALA do plano de até 4 janelas: a batalha da Union Room da geração 4 entre DUAS janelas enquanto outras duas ficam na sala (4 janelas, todas ligadas pelo grupo). Ferramenta de TESTE, código nosso;
os saves são sempre CÓPIAS (os de perfil 1, de frente para a atendente da Union Room).

Uso: batalha_sala_n.py PASTA [JOGO JOGO JOGO JOGO]      (padrão: Diamond Pearl HeartGold SoulSilver; o 2º persegue o avatar mais próximo, que é o 1º, e escolhe BATTLE)
O roteiro foi achado com a sessão (grupo_sessao.py) e vale para este layout da sala (relógio e saves fixos): o Pearl fala com o Diamond e escolhe BATTLE (2 vezes para baixo no menu GREET, DRAW, BATTLE, ...);
o Diamond aceita; os dois escolhem os Pokémon permitidos (a Union Room só aceita até o nível 30: o Diamond entra com o 1º e o 3º da lista, o Pearl com o 1º e o 2º), confirmam, e a batalha começa;
cada um escolhe FIGHT e o primeiro golpe e um turno roda. Enquanto isso o HeartGold e o SoulSilver ficam parados na sala, vendo o par.
Confere: (1) o menu FIGHT apareceu nos dois que lutam; (2) o turno rodou nos dois (o menu voltou a FIGHT); (3) os dois que ficaram na sala continuam na sala (piso verde); (4) cada janela tem as outras 3 no grupo
(peers) e o chip não perdeu quadro (rxq_perdidos). Saída: PASTA/fight.png, PASTA/final.png e uma linha por janela; o código de saída é 0 se tudo passou."""
import sys, os, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import numpy as np
import grupo_ds as gd
import grupo_sessao as gs
import g4, g4hg
from g4trade import verde


def parada():
    return
    yield


def escolha(img):
    """a escolha dos Pokémon: o botão CONFIRM azul no canto (no Platinum na tela de cima, no HeartGold e no SoulSilver na de baixo)"""
    a = np.asarray(img.convert("RGB"), dtype=int)
    def azul(y): q = a[y:y + 28, 200:254]; r, g, b = q[..., 0], q[..., 1], q[..., 2]; return float(((b > 120) & (r < 90) & (b > g + 30)).mean())
    return max(azul(161), azul(161 + 192)) > 0.3


def main(a):
    pasta = a[0]
    jogos = a[1:5] if len(a) >= 5 else ["Diamond", "Pearl", "HeartGold", "SoulSilver"]
    t0 = time.time()
    G = gd.Grupo(pasta, jogos)
    try:
        def K(i, b, r): G.key(i, b, 4); G.run(r)
        t, rets = gd.drive(G, [gs.roteiro_entrar(j) for j in jogos])
        print(f"as 4 janelas entraram na Union Room: {rets} ({t} quadros)", flush=True)
        t, rets = gd.drive(G, [parada(), g4hg.persegue_hg(jogos[1]), parada(), parada()])
        print(f"o {jogos[1]} falou com o avatar mais próximo: {rets[1]}", flush=True)
        G, jogos = gd.par_primeiro(G, 1, g4hg.dialogo, jogos)
        for _ in range(3):                                          # o contatado (o Diamond) aceita; os outros não fazem nada
            for i in (0, 2, 3): G.key(i, "a", 4)
            G.run(200)
        for _ in range(20 if os.environ.get("LAN") else 0):         # pela rede o menu pode demorar mais a abrir
            if g4hg.menu_hg(G.shot_all()[1]): break
            G.run(100)
        for _ in range(2): K(1, "down", 20)                         # GREET, DRAW, BATTLE
        K(1, "a", 300)
        if os.environ.get("LAN"):                                   # pela rede a escolha dos Pokémon demora um tempo que varia: aceita só até ela abrir, e espera nos dois
            for _ in range(40):
                e = [escolha(im) for im in G.shot_all("escolha")[:2]]
                if all(e): break
                if not e[0]: G.key(0, "a", 4)
                G.run(200)
            G.run(100)
        else:
            for _ in range(3): K(0, "a", 250)                       # o Diamond aceita o convite de batalha
        for i, passos in ((0, ((), ("down",) if jogos[0] == "Diamond" else ("right",))), (1, ((), ("right",)))):
            for mov in passos:
                for m in mov: K(i, m, 30)
                K(i, "a", 60); K(i, "a", 60)                        # abre o menu do Pokémon e ENTER
        G.shot_all("confirma")
        K(0, "a", 100); K(1, "a", 100)                              # CONFIRM
        G.run(1800)
        for _ in range(10):                                         # os dois chegam ao FIGHT em momentos um pouco diferentes: espera os dois
            ims = G.shot_all("fight")
            fight = [g4.fight_menu(ims[0]), g4.fight_menu(ims[1])]
            if all(fight): break
            G.run(300)
        print(f"o menu FIGHT apareceu nos dois que lutam: {fight}", flush=True)
        for i in (0, 1):
            K(i, "a", 100); K(i, "a", 100)                          # FIGHT e o primeiro golpe
        G.run(900)
        turno = False
        for rodada in range(30):                                    # as mensagens do turno, até o menu FIGHT voltar nos dois
            ims = G.shot_all()
            if g4.fight_menu(ims[0]) and g4.fight_menu(ims[1]): turno = True; break
            for i in (0, 1): G.key(i, "a", 4)
            G.run(250)
        ims = G.shot_all("final")
        na_sala = [verde(ims[2]), verde(ims[3])]
        ps = G.peers()
        print(f"o turno rodou nos dois (o menu FIGHT voltou): {turno}; os outros dois seguem na sala: {na_sala}", flush=True)
        for i, j in enumerate(jogos):
            print(f"  {j}: peers={ps[i][0]} (esperado 3) rxq_max={ps[i][1]} rxq_perdidos={ps[i][2]}")
        ok = all(fight) and turno and all(na_sala) and all(p[0] == 3 and p[2] == 0 for p in ps)
        print("RESULTADO:", "ok" if ok else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if ok else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
