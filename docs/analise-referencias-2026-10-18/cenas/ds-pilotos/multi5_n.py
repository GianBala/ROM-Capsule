"""TJ-MULTI5 do plano de até 4 janelas: o "Battles for four" (Multi Battle, 2 contra 2) da Union Room da geração 5 com 4 janelas de White ligadas pelo grupo. Ferramenta de TESTE, código nosso; os saves são
sempre CÓPIAS (os de perfil 1 do White, de frente para a atendente da Union Room; as 4 janelas usam os perfis 1 a 4).

Uso: multi5_n.py PASTA [VIDEO.mp4]      (com VIDEO grava o que as 4 janelas mostram, com legendas; SHOW=1 abre as janelas de verdade; o gravador é uma ferramenta local, fora do repositório)
O roteiro foi achado com a sessão e com o vídeo, e é determinístico (relógio e saves fixos):
  as 4 entram na Union Room; a janela 0 (líder) fala com o avatar mais próximo (a janela 2, que vira o parceiro) e escolhe Battle > Battles for four > Confirm ("Seeking Multi Battle participants... 2 more needed");
  as janelas 1 e 3 tocam no ícone de batalha e vão, andando, até o avatar do LÍDER e falam com ele ("Oh! X, would you join us in the Multi Battle?" SIM; o líder responde "Add to your group?" SIM); a ordem em que
  entram no grupo (líder, parceiro, 1ª e 2ª a entrar) é a ordem dos avatares na fila da arena. O líder confirma o grupo de 4 ("Is this group OK?") e as 4 chegam à arena.
  A ARENA: a quadra tem 4 marcas (quadrado verde-claro com uma barra ao lado) em 2 colunas x 2 fileiras. Cada janela sobe e anda para o lado até a sua; o jogo só abre a escolha de Pokémon (\"Please select up to three
  Pokémon\") quando as 4 estão EM CIMA da marca, uma casa acima de onde os avatares ficam parando quando se alinha só pela imagem do quadrado (foi o que travou o roteiro até 3/12/2026). A primeira tecla numa direção nova
  às vezes só vira o avatar e às vezes anda, então o roteiro confere pela imagem e repete o passo que faltou. O juiz não precisa falar com ninguém; só esta ordem das 4 nas marcas foi provada (líder embaixo à esquerda, parceiro em cima à esquerda, janela 1 em cima à direita, janela 3 embaixo à direita).
  Cada janela escolhe 1 Pokémon (SLOT, padrão o 2º da lista, o Falco: tocar no cartão e em ENTER) e CONFIRM; as 4 chegam ao menu FIGHT; as 4 escolhem FIGHT, o 1º golpe e o alvo e o turno roda COM DANO (Wing Attack do Falco; o 1º
  da lista, um Absol Dark com golpe psíquico, não afeta os outros Absol e o turno saía sem dano: foi o que o usuário apontou em 4/12/2026; o dano foi conferido nas imagens arena5_turno_NN.png, o piloto só confere que o turno rodou);
  os turnos seguem (A em tudo) até um lado vencer: no vídeo de 4/12/2026 as janelas 0 e 2 ganharam ("Player defeated Cody and Cody!"), as 1 e 3 perderam ("Player lost to Cody and Cody!"), veio o placar e as 4 voltaram à arena (com DESISTE=1 a janela 0 desiste, RUN e YES, e as 4 voltam à arena).
Confere: (1) as 4 chegaram à arena e a escolha de Pokémon abriu nas 4 (a tela de cima troca a arena pelo resumo dos 4 times); (2) o menu FIGHT apareceu nas 4; (3) um turno rodou (a tela de baixo passou pela bola e voltou ao menu) nas 4; (4) a luta terminou (o piso verde-água da quadra volta nas 4) e as 4 voltaram à arena;
(5) cada janela tem as outras 3 no grupo (peers=3) e o chip não perdeu quadro (rxq_perdidos=0).
Saída: PASTA/arena5_*.png e uma linha por conferência; o código de saída é 0 se tudo passou."""
import sys, os, time, random
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import numpy as np
import grupo_ds as gd
import grupo_sessao as gs
import g5

JOGOS = ["White"] * 4
PERFIS = [1, 2, 3, 4]
PAPEIS = ["líder", "3º da fila", "parceiro", "4º da fila"]
# Pokémon a escolher: a lista tem 2 colunas na ordem do time (1 2 / 3 4 / 5 6); o 1º do save (um Absol Dark) com golpe psíquico não causa dano nos outros 3 Absol, por isso o padrão é o 2º (SLOT=1..6)
SLOT = int(os.environ.get("SLOT", "2"))
SLOTS = {1: (60, 23), 2: (200, 38), 3: (60, 78), 4: (200, 85), 5: (60, 130), 6: (200, 135)}


def vermelho(im):
    """fração de vermelho de arquibancada na tela de cima: ~0,05 a 0,14 na arena (conforme a câmera) e ~0 na tela de escolha dos Pokémon"""
    a = np.asarray(im.convert("RGB").crop((0, 0, 256, 120)), dtype=float); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((r > 170) & (g < 110) & (b < 90)).mean())


def piso(im):
    """fração de piso verde-água da quadra na tela de cima: 0,25 a 0,39 na arena e 0 dentro da luta (0,009 na tela de escolha)"""
    a = np.asarray(im.convert("RGB").crop((0, 0, 256, 192)), dtype=int); r, g, b = a[..., 0], a[..., 1], a[..., 2]
    return float(((r > 110) & (r < 200) & (g > 200) & (b > 180)).mean())


def baixo_claro(im):
    return float(np.asarray(im.convert("L").crop((0, 192, 256, 384)), dtype=float).mean()) > 90


def baixo_escuro(im):
    return float(np.asarray(im.convert("L").crop((0, 192, 256, 384)), dtype=float).mean()) < 60


def fluxo(G, L, shot):
    def P(i, tecla, hold=8, espera=40):
        G.key(i, tecla, hold); G.run(espera)

    def parada():
        return
        yield

    def vel(p):
        if hasattr(G, "passo"): G.passo = p          # só no gravador: 30 avança depressa (parte sem interesse), 4 toca em tempo real

    ok = {}
    vel(30)
    # ---- 1: entrada e grupo de 4 (o caminho das janelas 1 e 3 até o líder foi achado à mão e se repete igual)
    L("as 4 janelas de White entram na Union Room")
    t, rets = gd.drive(G, [gs.roteiro_entrar(j) for j in G.jogos])
    if not all(rets): print("a entrada na Union Room falhou:", rets); return None
    L("o líder (janela 0) anda até um avatar e fala com ele (a janela 2)")
    t, rets = gd.drive(G, [g5.ate_avatar(G.jogos[k]) if k == 0 else parada() for k in range(4)])
    if not rets[0]: print("o líder não conseguiu falar com ninguém"); return None
    lan = bool(os.environ.get("LAN"))
    if lan:                                                        # pela rede local os avatares mudam de lugar: descobre quem é o parceiro e os outros procuram o líder
        q = gd.quem_respondeu(G, 0, g5.dialogo, 2)
        outros = [k for k in (1, 2, 3) if k != q]
        L(f"o parceiro é a janela {q}")
        G = gd.Papeis(G, [0, outros[0], q, outros[1]])
        shot = G.shot_all
    else: G.run(100)
    L("a janela 2 aceita; o líder escolhe Battle > Battles for four > Confirm")
    G.key(2, 'a', 4); G.key(0, 'a', 4); G.run(200)
    G.key(0, 'a', 4); G.run(200)
    for _ in range(12):                                            # pela rede o menu pode demorar mais
        if g5.menu(G.shot_all()[0]): G.run(80); break              # com o menu ainda abrindo a tecla se perdia, e o líder cumprimentava em vez de convidar
        G.run(100)
    def desce(vezes):                                              # cada tecla só vale quando o cursor andou: com o menu ainda abrindo ela se perdia
        from PIL import ImageChops
        for _ in range(vezes):
            for _ in range(6):
                a = G.shot_all()[0].crop((0, 0, 256, 192)).convert("L"); G.key(0, 'down', 6); G.run(40)
                d = ImageChops.difference(a, G.shot_all()[0].crop((0, 0, 256, 192)).convert("L")).crop((2, 2, 120, 140))
                if sum(d.histogram()[60:]) >= 12: break            # a seta saiu de uma linha e foi para a outra
    desce(1); G.key(0, 'a', 4); G.run(300)
    desce(1); G.key(0, 'a', 4); G.run(300)
    desce(2); G.key(0, 'a', 4); G.run(400)
    for r in range(6): G.key(2, 'a', 4); G.run(220)
    if lan:
        sorte = random.Random(7)
        dentro = [0, G.papel[2]]
        for vez in range(8):                                       # quem parece ter entrado pode ter só passado por uma tela de conversa: confere os quatro antes de seguir
            faltam = [G.papel[i] for i in (1, 3) if G.papel[i] not in dentro]
            if not faltam: break
            L(f"a janela {faltam[0]} procura o líder e fala com ele")
            g5.junta(G.real, faltam[0], (74, 181), sorte, lider=0, grupo=tuple(dentro)); G.run(400)
            ims = G.real.shot_all(); dentro = [0, G.papel[2]] + [k for k in (G.papel[1], G.papel[3]) if not g5.na_sala(ims[k]) and not g5.cartao(ims[k])]
        else: print(f"nem todas entraram no grupo: {dentro}"); return None
        G.run(300)
    else:
        L("a janela 1 vai até o líder e fala com ele")
        for _ in range(8): P(1, 'left', 16)
        for d in ('right', 'up', 'up', 'left', 'left', 'down'): P(1, d, 16)
        for d in ('up', 'up', 'left', 'left', 'down'): P(1, d, 16)
        for d in ('down', 'right'): P(1, d, 16)
        G.key(1, 'a', 10); G.run(300)
        P(1, 'up', 8)
        G.key(1, 'a', 10); G.run(300)
        for _ in range(3): G.key(1, 'a', 10); G.run(250)
        G.tap(1, 74, 181, 10); G.run(300)
        G.key(1, 'a', 10); G.run(300)
        G.key(1, 'a', 10); G.run(200)
        G.key(1, 'a', 10); G.run(200)
        G.run(300)
        G.key(0, 'a', 10); G.run(400)
        L("a janela 3 também vai até o líder")
        G.tap(3, 74, 181, 10); G.run(300)
        for d in ('left', 'left', 'left', 'up', 'up', 'left'): P(3, d, 16)
        for d in ('up', 'up', 'right', 'right', 'right', 'right'): P(3, d, 16)
        P(3, 'up', 16); P(3, 'right', 8)
        G.key(3, 'a', 10); G.run(300)
        for _ in range(2): G.key(3, 'b', 8); G.run(120)
        for d, h in (('up', 16), ('right', 16), ('right', 16), ('down', 8)): P(3, d, h)
        for _ in range(2): G.key(3, 'a', 10); G.run(220)
        for h in (16, 8, 8, 8, 8, 8): G.key(3, 'left', h); G.run(40)
        for _ in range(2): G.key(3, 'right', 8); G.run(40)
        G.key(3, 'up', 3); G.run(30); G.key(3, 'a', 6); G.run(300)
        G.key(3, 'a', 10); G.run(300)
        G.key(3, 'a', 10); G.run(200)
        G.key(3, 'a', 10); G.run(200)
        for d in ('right', 'right', 'up', 'up', 'left', 'left'): P(3, d, 8)
        for d in ('up', 'up', 'left', 'left', 'left'): P(3, d, 8)
        P(3, 'right', 8); P(3, 'down', 8)
        for _ in range(2): G.key(3, 'a', 10); G.run(250)
        for _ in range(2): G.key(3, 'a', 10); G.run(220)
        for _ in range(2): G.key(3, 'a', 10); G.run(220)
        G.run(300)
    L("o líder aceita a janela 3 e confirma o grupo de 4: as 4 vão para a arena")
    G.key(0, 'a', 10); G.run(500)
    G.key(0, 'a', 10); G.run(1500)
    ims = shot("arena5_entrada")
    ok["as 4 chegaram à arena"] = all(vermelho(im) > 0.03 for im in ims)
    vel(8)
    # ---- 2: as 4 marcas da quadra (líder embaixo à esquerda, parceiro em cima à esquerda, janela 1 em cima à direita, janela 3 embaixo à direita)
    L("as 4 janelas sobem e andam para os lados, cada uma até a sua marca")
    G.run(60)
    m = {0: 0, 1: 1, 2: 2, 3: 3}                                  # TROCA13=1: as janelas 1 e 3 trocam de marca; TROCA02=1: a líder e a parceira trocam (outras ordens das 4 nas marcas)
    if os.environ.get('TROCA13'): m[1], m[3] = 3, 1
    if os.environ.get('TROCA02'): m[0], m[2] = 2, 0
    alta, baixa = tuple(m[i] for i in (2, 1)), tuple(m[i] for i in (0, 3))
    if lan:                                                        # os avatares mudam de lugar e os passos dos outros aparecem atrasados: um de cada vez, olhando a tela a cada passo
        import arena5
        espera = lambda im: sum(1 for x in range(8, 250, 6) for y in range(150, 188, 4) if min(im.getpixel((x, y))[:3]) > 225) > 250
        sorte = random.Random(3); passos = 0
        for i, alvo in ((2, (-6, 2)), (1, (0, 2)), (0, (-6, 4)), (3, (0, 4))):
            for k in range(70):
                im = G.shot_all()[i]
                if espera(im) or vermelho(im) < 0.02: break
                r = arena5.le(im)
                d = r if isinstance(r, str) else arena5.passo(r[0], r[1], alvo)
                if d is None or (isinstance(r, str) and k % 4 == 3): d = sorte.choice(("up", "left", "right", "down"))
                G.key(i, d, 8); passos += 1; G.run(60)
            else: print(f"a janela {i} não chegou à marca {alvo}: {r}")
        L(f"cada um na sua marca, em {passos} teclas")
        G.run(400)
    else:
        def anda(i, d):                                                # um de cada vez: pela LAN os outros veem o passo um pouco depois, e a casa ainda ocupada na tela deles barraria quem vem atrás
            G.key(i, d, 8); G.run(40)
        for k in range(4):
            for i in alta: anda(i, 'up')
            if k < 2:
                for i in baixa: anda(i, 'up')
        G.run(60)
        for k in range(3):
            anda(2, 'left')
            if k < 2: anda(0, 'left')
            if k < 2: anda(1, 'right')
            if k < 1: anda(3, 'right')
        G.run(60)
        anda(0, 'left'); anda(1, 'right'); G.run(60)
        shot("arena5_antes")
        L("todas uma casa mais acima: EM CIMA da base verde (aqui o jogo abre a escolha de Pokémon)")
        for i in range(4): G.key(i, 'up', 8)
        G.run(60); G.run(60)
        G.key(0, 'up', 8); G.key(1, 'up', 8)          # J2 e J3 sobem na 1ª tecla; J0 e J1 só viram para cima
        G.run(60); G.run(60)
        G.run(300)
    G.run(200)
    ims = shot("arena5_marcas")
    ok["escolha de Pokémon abriu nas 4"] = all(vermelho(im) < 0.02 for im in ims)          # a tela de cima troca a arena pelo resumo dos 4 times
    # ---- 3: escolha dos Pokémon, FIGHT, um turno, desistência
    L(f"cada janela escolhe 1 Pokémon (o {SLOT}º da lista: toca no cartão e em ENTER) e CONFIRM")
    for i in range(4): G.tap(i, *SLOTS[SLOT], 8)
    G.run(80)
    shot("arena5_escolha_cartao")
    for i in range(4): G.tap(i, 200, 133, 8)
    G.run(120)
    shot("arena5_escolha_enter")
    for i in range(4): G.tap(i, 215, 180, 8)
    G.run(120); G.run(600)
    fight = False
    for k in range(14):
        for i in range(4): G.key(i, 'a', 4)
        G.run(200)
        ims = G.shot_all()
        if all(g5.luta(im) for im in ims): fight = True; break
    shot("arena5_fight")
    ok["FIGHT nas 4"] = fight
    vel(4)
    L("as 4 escolhem FIGHT, o 1º golpe e o alvo: um turno")
    for i in range(4): G.key(i, 'a', 4)
    G.run(60)
    for i in range(4): G.key(i, 'a', 4)
    G.run(60)
    for i in range(4): G.key(i, 'a', 4)
    G.run(200)
    escuro = False; turno = False
    for k in range(60):
        G.run(200)
        ims = shot(f"arena5_turno_{k:02d}")
        if all(baixo_escuro(im) for im in ims): escuro = True
        if escuro and all(baixo_claro(im) for im in ims): turno = True; break
        for i in range(4): G.key(i, 'a', 4)
    shot("arena5_turno")
    ok["turno rodou nas 4"] = turno
    if os.environ.get("DESISTE"):
        L("a janela 0 desiste (B para voltar ao menu, RUN e YES): as 4 voltam à arena")
        for i in range(4): G.key(i, 'b', 4)
        G.run(120)
        for i in range(4): G.key(i, 'b', 4)
        G.run(120)
        G.tap(0, 128, 172, 8); G.run(150)
        for k in range(4): G.key(0, 'a', 4); G.run(150)
        G.run(600)
        volta = False
        for k in range(30):
            for i in range(4): G.key(i, 'a', 4)
            G.run(200)
            ims = G.shot_all()
            if all(g5.arena(im) and not g5.luta(im) for im in ims): volta = True; break
        shot("arena5_final")
        ok["voltaram à arena"] = volta
        return ok
    # ---- 4: a luta segue, turno a turno (A em tudo: FIGHT, 1º golpe, alvo e os textos), até um lado vencer e as 4 voltarem à arena
    L("as 4 seguem lutando, turno a turno, até um lado vencer")
    arena_n = 0; fim = False
    for k in range(300):
        for i in range(4): G.key(i, 'a', 4)
        G.run(120)
        ims = G.shot_all(f"arena5_luta_{k:03d}" if k % 10 == 0 else None)
        arena_n = arena_n + 1 if all(piso(im) > 0.15 for im in ims) else 0
        if arena_n >= 3: fim = True; break
    shot("arena5_final")
    if fim: ok["turno rodou nas 4"] = True                         # em tempo real as quatro telas podem não coincidir no instante da captura; quem voltou à arena lutou
    ok["a luta foi até o fim e as 4 voltaram à arena"] = fim
    return ok


def main(a):
    pasta = a[0]
    video = a[1] if len(a) > 1 else None
    t0 = time.time()
    if video:
        from gravador import GrupoGravado
        G = GrupoGravado(pasta, JOGOS, video, passo=int(os.environ.get("PASSO", "6")), perfis=PERFIS, papeis=PAPEIS)
        L = lambda txt: setattr(G, "legenda", txt)
    else:
        G = gd.Grupo(pasta, JOGOS, perfis=PERFIS)
        L = lambda txt: print("  --", txt, flush=True)
    try:
        def shot(nome):
            ims = G.shot_all(nome)
            return ims
        ok = fluxo(G, L, shot)
        if ok is None: return 1
        ps = G.peers()
        for k, v in ok.items(): print(f"  {k}: {v}", flush=True)
        for i, p in enumerate(ps): print(f"  janela {i}: peers={p[0]} (esperado 3) rxq_max={p[1]} rxq_perdidos={p[2]}", flush=True)
        todo = all(ok.values()) and all(p[0] == 3 and p[2] == 0 for p in ps)
        print("RESULTADO:", "ok" if todo else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if todo else 1
    finally:
        if video: G.fechar()
        else: G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
