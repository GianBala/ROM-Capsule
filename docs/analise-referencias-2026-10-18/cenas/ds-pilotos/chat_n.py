"""TJ-CHAT do plano de até 4 janelas (N6): o bate-papo (Easy Chat) da Union Room da geração 4 com 4 janelas ligadas pelo grupo: uma janela manda uma mensagem e ela chega ao registro de conversa das outras.
Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS (os de perfil 1, de frente para a atendente da Union Room).

Uso: chat_n.py PASTA [JOGO JOGO JOGO JOGO]      (padrão: HeartGold SoulSilver Diamond Pearl; o 1º escreve; a família DPPt mostra o registro na tela de baixo, então o piloto confere nas duas últimas)
O roteiro foi achado com a sessão (grupo_sessao.py): o HeartGold toca em CHAT, abre a lista de palavras (A no campo), escolhe AGREE, toca em CONFIRM e em YES ("Is this your answer?"); o Diamond e o Pearl rolam
o registro até o fim e o piloto confere que a última entrada mudou nos dois e é a mesma nos dois (a mensagem "AGREE! Hello!" do remetente).
Confere: (1) o registro das duas janelas DPPt mudou depois da mensagem; (2) a última entrada é igual nas duas; (3) as 4 janelas seguem na sala (piso verde) com peers=3 e sem quadro perdido (rxq_perdidos).
Saída: PASTA/chat.png e uma linha por janela; o código de saída é 0 se tudo passou."""
import sys, os, time
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import grupo_ds as gd
import grupo_sessao as gs
from g4trade import verde


def ultima_entrada(im):
    """a última entrada do registro (a de baixo) na tela de baixo da família DPPt, em tons de cinza"""
    return np.asarray(im.convert("L").crop((0, 192 + 130, 244, 192 + 190)), dtype=int)


def rola_ao_fim(G, i):
    for _ in range(8):
        G.tap(i, 242, 175, 8)
        G.run(40)


def main(a):
    pasta = a[0]
    jogos = a[1:5] if len(a) >= 5 else ["HeartGold", "SoulSilver", "Diamond", "Pearl"]
    t0 = time.time()
    G = gd.Grupo(pasta, jogos)
    ok = True
    try:
        t, rets = gd.drive(G, [gs.roteiro_entrar(j) for j in jogos])
        print(f"as 4 janelas entraram na Union Room: {rets} ({t} quadros)", flush=True)
        dp = (2, 3)
        for i in dp: rola_ao_fim(G, i)
        antes = {i: ultima_entrada(G.shot_all()[i]) for i in dp}
        G.tap(0, 47, 36, 8); G.run(300)                             # CHAT
        G.tap(0, 125, 111, 8); G.run(200)
        G.key(0, "a", 6); G.run(150)                                # a lista de palavras
        G.tap(0, 125, 111, 14); G.run(150)
        G.tap(0, 50, 79, 14); G.run(200)                            # AGREE
        G.tap(0, 213, 119, 14); G.run(300)                          # CONFIRM
        G.tap(0, 222, 113, 14); G.run(400)                          # YES: "Is this your answer?"
        for i in dp: rola_ao_fim(G, i)
        ims = G.shot_all("chat")
        depois = {i: ultima_entrada(ims[i]) for i in dp}
        mudou = {i: float(np.abs(depois[i] - antes[i]).mean()) > 3.0 for i in dp}
        igual = float(np.abs(depois[2] - depois[3]).mean()) < 2.0
        print(f"o registro do {jogos[2]} e do {jogos[3]} mudou: {mudou}; a última entrada é a mesma nos dois: {igual}", flush=True)
        ok &= all(mudou.values()) and igual
        na_sala = [verde(im) for im in ims if im is not None]
        ps = G.peers()
        print(f"as janelas seguem na Union Room: {na_sala[2:]} (as do HeartGold e do SoulSilver têm o menu de toque)", flush=True)
        for i, j in enumerate(jogos):
            print(f"  {j}: peers={ps[i][0]} (esperado 3) rxq_max={ps[i][1]} rxq_perdidos={ps[i][2]}")
        ok &= all(p[0] == 3 and p[2] == 0 for p in ps)
        print("RESULTADO:", "ok" if ok else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if ok else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
