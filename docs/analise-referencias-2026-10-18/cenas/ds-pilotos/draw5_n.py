"""TJ-DRAW5 do plano de até 4 janelas (N5): o Draw (a lousa de desenho) da Union Room da geração 5 entre DUAS janelas, com outras duas paradas na sala (4 janelas de White ligadas pelo grupo). Ferramenta de TESTE, código
nosso; os saves são sempre CÓPIAS (os de perfil 1 do White, de frente para a atendente da Union Room; as 4 janelas usam os perfis 1 a 4).

Uso: draw5_n.py PASTA
Roteiro (achado com a sessão, determinístico: relógio e saves fixos): as 4 entram na Union Room; a janela 0 anda até o avatar mais próximo (a janela 2) e fala com ele; a 2 aceita; a 0 abre o menu do contato
(Greet, Battle, Trade, Draw, Spin, Cancel) e escolhe Draw (3 vezes para baixo) ("Oh, did you want to draw with me?"); as duas avançam as mensagens e a lousa abre nas duas (a tela de cima vira a lista dos
participantes, amarela e verde; a de baixo, a lousa branca com a paleta de cores).
  A janela 0 faz um traço (arrasto da caneta); a 2 faz outro; depois a 2 toca em QUIT e em YES ("Would you like to stop drawing?") e a 0, que fica sozinha ("Cody has left."), avança a mensagem e volta à sala.
Confere: (1) a lousa abriu nas duas e as outras duas seguiram na sala; (2) o traço da janela 0 aparece na lousa da 2 (a mesma contagem de pixels nas duas, e mais que antes); (3) o traço da 2 aparece na da 0 (as duas
contagens iguais e maiores); (4) as duas voltam à sala; (5) cada janela tem as outras 3 no grupo (peers=3) e o chip não perdeu quadro (rxq_perdidos=0).
Saída: PASTA/draw5_*.png e uma linha por conferência; o código de saída é 0 se tudo passou."""
import sys, os, time
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import grupo_ds as gd
import grupo_sessao as gs
import g5
from g4trade import dialogo

JOGOS = ["White"] * 4
PERFIS = [1, 2, 3, 4]


def parada():
    return
    yield


def lousa_aberta(im):
    """a tela de cima da lousa é a lista dos participantes: amarela (barras) e verde; na sala é verde-água sem amarelo"""
    a = np.asarray(im.convert("RGB").crop((0, 0, 256, 192)), dtype=int); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((r > 220) & (g > 200) & (b < 120)).mean()) > 0.1


def traco(im):
    """quantos pixels não brancos há na lousa (a tela de baixo, sem a paleta de cores nem o botão de sair)"""
    a = np.asarray(im.convert("RGB"), dtype=int)[192 + 20:192 + 135, 12:244]
    return int((a.min(axis=2) < 200).sum())


def main(a):
    pasta = a[0]
    t0 = time.time()
    G = gd.Grupo(pasta, JOGOS, perfis=PERFIS)
    ok = {}
    try:
        def L(txt): print("  --", txt, flush=True)
        L("as 4 janelas de White entram na Union Room")
        t, rets = gd.drive(G, [gs.roteiro_entrar(j) for j in G.jogos])
        if not all(rets): print("a entrada na Union Room falhou:", rets); return 1
        L("a janela 0 fala com o avatar mais próximo (a janela 2)")
        t, rets = gd.drive(G, [g5.ate_avatar(G.jogos[k]) if k == 0 else parada() for k in range(4)])
        if not rets[0]: print("a janela 0 não conseguiu falar com ninguém"); return 1
        q = 2                                                          # quem respondeu: entre janelas é sempre a 2; pela rede os avatares mudam de lugar
        for _ in range(8):
            G.run(60); fala = [k for k, im in enumerate(G.shot_all()) if k and dialogo(im)]
            if fala: q = fala[0]; break
        fora = [k for k in (1, 2, 3) if k != q]
        L(f"quem respondeu foi a janela {q}")
        G.key(q, 'a', 4); G.key(0, 'a', 4); G.run(200)
        G.key(0, 'a', 4); G.run(200)
        shot = G.shot_all("draw5_menu")
        L("a janela 0 escolhe Draw (3 vezes para baixo) e as duas avançam as mensagens")
        for r in range(3): G.key(0, 'down', 6); G.run(30)
        G.key(0, 'a', 4); G.run(300)
        aberta = False
        for k in range(12):
            ims = G.shot_all()
            if lousa_aberta(ims[0]) and lousa_aberta(ims[q]): aberta = True; break
            for i in (q, 0): G.key(i, 'a', 4)
            G.run(250)
        ims = G.shot_all("draw5_aberta")
        ok["a lousa abriu nas janelas 0 e 2 e as outras duas seguem na sala"] = aberta and g5.sala(ims[fora[0]]) and g5.sala(ims[fora[1]]) and not lousa_aberta(ims[fora[0]]) and not lousa_aberta(ims[fora[1]])
        antes = [traco(im) for im in ims]
        L("a janela 0 faz um traço")
        G.drag(0, 30, 40, 200, 100, 40, 20); G.run(400)
        ims = G.shot_all("draw5_traco0")
        t1 = [traco(im) for im in ims]
        ok["o traço da janela 0 aparece na lousa da 2"] = t1[0] == t1[q] and t1[0] > antes[0] + 300
        L("a janela 2 faz outro traço")
        G.drag(q, 60, 110, 190, 30, 40, 20); G.run(400)
        ims = G.shot_all("draw5_traco2")
        t2 = [traco(im) for im in ims]
        ok["o traço da janela 2 aparece na lousa da 0"] = t2[0] == t2[q] and t2[q] > t1[q] + 300
        print(f"  pixels na lousa (janelas 0 e 2): antes {antes[0], antes[q]}, depois do traço da 0 {t1[0], t1[q]}, depois do traço da 2 {t2[0], t2[q]}", flush=True)
        L("a janela 2 sai (QUIT e YES); a 0 avança a mensagem e volta à sala")
        G.tap(q, 228, 168, 8); G.run(150)
        G.tap(q, 222, 68, 8); G.run(250)
        for k in range(8):                                             # só aperta A enquanto a lousa está aberta: na sala o A volta a falar com o avatar da frente
            ims = G.shot_all()
            if not lousa_aberta(ims[0]): break
            G.key(0, 'a', 4); G.run(250)
        G.run(200)
        ims = G.shot_all("draw5_final")
        ok["as janelas 0 e 2 voltaram à sala e as outras duas seguem nela"] = all(g5.sala(im) and not lousa_aberta(im) for im in ims)
        ps = G.peers()
        for k, v in ok.items(): print(f"  {k}: {v}", flush=True)
        for i, p in enumerate(ps): print(f"  janela {i}: peers={p[0]} (esperado 3) rxq_max={p[1]} rxq_perdidos={p[2]}", flush=True)
        todo = all(ok.values()) and all(p[0] == 3 and p[2] == 0 for p in ps)
        print("RESULTADO:", "ok" if todo else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if todo else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
