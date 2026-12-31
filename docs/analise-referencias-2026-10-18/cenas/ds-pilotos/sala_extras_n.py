"""TJ-SALA-EXTRAS do plano de até 4 janelas (N6): as outras opções do menu do contato da Union Room da geração 4 (Greet, Draw e Records) entre DUAS janelas, com outras duas paradas na sala (4 janelas,
todas ligadas pelo grupo). Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS (os de perfil 1, de frente para a atendente da Union Room).

Uso: sala_extras_n.py PASTA greet|draw|records [JOGO JOGO JOGO JOGO]      (padrão: Diamond Pearl HeartGold SoulSilver; o 2º persegue o avatar mais próximo, que é o 1º)
O Pearl fala com o Diamond e escolhe a opção (GREET 0, DRAW 1, RECORDS 4 vezes para baixo no menu GREET, DRAW, BATTLE, TRADE, RECORDS, CANCEL); o Diamond só aceita (A espaçado) e os dois avançam as mensagens.
  draw: a lousa abre nos dois; cada um faz um traço (arrasto da caneta) e o piloto confere que **o traço de um aparece na lousa do outro** (a mesma contagem de pixels nas duas, e mais que antes);
        depois os dois tocam em QUIT.
  greet e records: os dois avançam as mensagens até voltar à sala.
Confere: (1) o contato abriu o menu e a opção foi escolhida (a tela do Pearl muda); (2) draw: os traços são iguais nas duas lousas; (3) os dois voltam à sala (piso verde) e os outros dois seguem nela;
(4) cada janela tem as outras 3 no grupo (peers) e o chip não perdeu quadro (rxq_perdidos). Saída: PASTA/opcao.png (as telas no fim) e uma linha por janela; o código de saída é 0 se tudo passou."""
import sys, os, time
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import grupo_ds as gd
import grupo_sessao as gs
import g4hg
from g4trade import verde

OPCAO = {"greet": 0, "draw": 1, "records": 4}


def parada():
    return
    yield


def traco(im):
    """quantos pixels não brancos há na lousa (a metade de baixo da tela de baixo, sem a paleta de cores)"""
    a = np.asarray(im.convert("RGB"), dtype=int)[192 + 20:192 + 135, 12:244]
    return int((a.min(axis=2) < 200).sum())


def main(a):
    pasta, opc = a[0], a[1].lower()
    jogos = a[2:6] if len(a) >= 6 else ["Diamond", "Pearl", "HeartGold", "SoulSilver"]
    t0 = time.time()
    G = gd.Grupo(pasta, jogos)
    ok = True
    try:
        def K(i, b, r): G.key(i, b, 4); G.run(r)
        t, rets = gd.drive(G, [gs.roteiro_entrar(j) for j in jogos])
        print(f"as 4 janelas entraram na Union Room: {rets} ({t} quadros)", flush=True)
        t, rets = gd.drive(G, [parada(), g4hg.persegue_hg(jogos[1]), parada(), parada()])
        print(f"o {jogos[1]} falou com o avatar mais próximo: {rets[1]}", flush=True)
        G, jogos = gd.par_primeiro(G, 1, g4hg.dialogo, jogos)
        for _ in range(3):                                          # o contatado (o Diamond) aceita
            for i in (0, 2, 3): G.key(i, "a", 4)
            G.run(200)
        for _ in range(20 if os.environ.get("LAN") else 0):         # pela rede o menu pode demorar mais a abrir
            if g4hg.menu_hg(G.shot_all()[1]): break
            G.run(100)
        menu = G.shot_all("menu")[1]
        for _ in range(OPCAO[opc]): K(1, "down", 20)
        K(1, "a", 300)
        mudou = float(np.abs(np.asarray(menu.convert("L"), dtype=int) - np.asarray(G.shot_all()[1].convert("L"), dtype=int)).mean()) > 1.0
        print(f"a opção {opc} foi escolhida (a tela do {jogos[1]} mudou): {mudou}", flush=True)
        ok &= mudou
        rodadas = 4 if opc == "draw" else 14
        for _ in range(rodadas):
            for i in (0, 1): G.key(i, "a", 4)
            G.run(250)
        if opc == "draw":
            antes = [traco(im) for im in G.shot_all()[:2]]
            G.drag(1, 30, 40, 200, 100, 40, 20); G.run(400)
            G.drag(0, 60, 110, 190, 30, 40, 20); G.run(400)
            ims = G.shot_all("lousa")
            depois = [traco(im) for im in ims[:2]]
            igual = depois[0] == depois[1] and depois[0] > antes[0] + 1200        # entre janelas são 1346: com menos o traço saiu picotado
            print(f"traços na lousa antes {antes} e depois {depois}: o desenho de um aparece no outro e são iguais: {igual}", flush=True)
            ok &= igual
            G.tap(1, 225, 175, 8); G.run(150); G.tap(1, 222, 65, 8); G.run(250)          # o Pearl (que não é o líder): QUIT e "Would you like to stop drawing?" YES
            G.tap(0, 225, 175, 8); G.run(150); G.tap(0, 222, 65, 8); G.run(250)          # o Diamond (o líder): QUIT, "stop drawing?" YES e "If the leader leaves, the group will disband" YES
            G.tap(0, 222, 65, 8); G.run(300)
        for _ in range(12):                                         # os dois voltam à sala
            ims = G.shot_all()
            if verde(ims[0]) and verde(ims[1]): break
            for i in (0, 1): G.key(i, "b", 4)
            G.run(250)
            for i in (0, 1): G.key(i, "a", 4)
            G.run(250)
        ims = G.shot_all(opc)
        na_sala = [verde(im) for im in ims]
        ps = G.peers()
        print(f"as 4 janelas estão na sala: {na_sala}", flush=True)
        for i, j in enumerate(jogos):
            print(f"  {j}: peers={ps[i][0]} (esperado 3) rxq_max={ps[i][1]} rxq_perdidos={ps[i][2]}")
        ok &= all(na_sala) and all(p[0] == 3 and p[2] == 0 for p in ps)
        print("RESULTADO:", "ok" if ok else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if ok else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
