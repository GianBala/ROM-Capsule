"""Sessão persistente de N janelas do DS (2 a 4) para EXPLORAR cenas, uma instrução por vez (o `live.py` do grupo). Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

  grupo_sessao.py serve PASTA JOGO[:PERFIL[:SAVE]] ...     (rodar em segundo plano: sobe as janelas ligadas pelo grupo e espera o arquivo PASTA/fim)
  grupo_sessao.py PASTA run N | key I BOTAO [H] | tap I X Y [H] | drag I X0 Y0 X1 Y1 [Q [PARADA]] | shot [NOME] | info | save | rot ROTEIRO | quit
    I é o número da janela (0 a N-1, na ordem do serve); `run N` vale para todas (passo de bloqueio); `shot` grava PASTA/view.png com as N telas lado a lado.
    `rot mundo` leva só até o mundo (geração 4); `rot entrar` roda o roteiro de entrada na Union Room de cada janela (geração 4: f76_union.entrar_union; geração 5: g5.entrar) e devolve se todas chegaram.
Os jogos são os de `grupo_ds.BIN` (Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black2, White2); SAVE é o arquivo de origem (uma cópia é que abre); sem ele vale o save do perfil 1."""
import sys, os, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import grupo_ds as gd

GEN5 = {"Black", "White", "Black2", "White2"}


def lê_spec(args):
    jogos, perfis, sav = [], [], {}
    for i, a in enumerate(args):
        p = a.split(":", 2)
        jogos.append(p[0]); perfis.append(int(p[1]) if len(p) > 1 and p[1] else 1)
        if len(p) > 2 and p[2]: sav[i] = p[2]
    return jogos, perfis, sav


def serve(pasta, specs):
    jogos, perfis, sav = lê_spec(specs)
    G = gd.Grupo(pasta, jogos, perfis=perfis, sav_de=sav)
    open(f"{G.p}/jogos.txt", "w").write(" ".join(specs))
    for f in ("fim",):
        if os.path.exists(f"{G.p}/{f}"): os.remove(f"{G.p}/{f}")
    open(f"{G.p}/no_ar", "w").write("1")
    try:
        while not os.path.exists(f"{G.p}/fim"):
            time.sleep(0.5)
            if any(p.poll() is not None for p in G.procs): print("uma janela morreu", flush=True); break
    finally:
        G.quit()
        if os.path.exists(f"{G.p}/no_ar"): os.remove(f"{G.p}/no_ar")


def roteiro_entrar(jogo):
    import f76_union, g5
    if jogo in GEN5:
        yield from g5.entrar(jogo)
        img = yield ("shot",)
        return g5.sala(img)
    ok = yield from f76_union.entrar_union(jogo)
    return bool(ok)


def roteiro_mundo(jogo):
    """do título até o jogo, sem andar: geração 4 = g4.entrar; geração 5 = Continue e as perguntas da C-Gear, depois B para fechar textos"""
    import g4
    if jogo in GEN5:
        yield ("wait", 500); yield ("key", "start", 4); yield ("wait", 150)
        for _ in range(2): yield ("key", "a", 4); yield ("wait", 150)
        for _ in range(6): yield ("key", "b", 4); yield ("wait", 200)
        yield ("wait", 600)
    else:
        yield from g4.entrar(jogo)


def cmd(pasta, a):
    specs = open(f"{os.path.abspath(pasta)}/jogos.txt").read().split()
    jogos, perfis, _ = lê_spec(specs)
    G = gd.Grupo.anexar(pasta, jogos, perfis)
    c = a[0]
    if c == "run": G.run(int(a[1])); print("ok")
    elif c == "key": G.key(int(a[1]), a[2], int(a[3]) if len(a) > 3 else 4); print("ok")
    elif c == "tap": G.tap(int(a[1]), int(a[2]), int(a[3]), int(a[4]) if len(a) > 4 else 8); print("ok")
    elif c == "drag": G.drag(int(a[1]), *[int(x) for x in a[2:]]); print("ok")
    elif c == "shot": G.shot_all(a[1] if len(a) > 1 else None); print(f"{G.p}/view.png")
    elif c == "info":
        for l in G.info(): print(l)
    elif c == "save": G.save(); print("ok")
    elif c == "rot":
        if a[1] == "entrar":
            t, rets = gd.drive(G, [roteiro_entrar(j) for j in jogos])
            print(f"quadros: {t}; entraram: {rets}")
        elif a[1] == "mundo":   # rot mundo: do título até o jogo (Continue e o Diário fechado), sem andar; vale para a geração 4 (g4.entrar)
            t, rets = gd.drive(G, [roteiro_mundo(j) for j in jogos])
            print(f"quadros: {t}")
        elif a[1] == "persegue":   # rot persegue I: a janela I anda até o avatar mais próximo, vira para ele e fala (geração 4); as outras ficam paradas
            import g4hg
            i = int(a[2])
            def parada():
                return
                yield
            t, rets = gd.drive(G, [g4hg.persegue_hg(jogos[k]) if k == i else parada() for k in range(len(jogos))])
            print(f"quadros: {t}; falou: {rets[i]}")
        elif a[1] == "persegue5":   # rot persegue5 I: a janela I (geração 5) anda pela sala até o avatar de algum outro e fala com ele (g5.ate_avatar); as outras ficam paradas
            import g5
            i = int(a[2])
            def parada():
                return
                yield
            t, rets = gd.drive(G, [g5.ate_avatar(jogos[k]) if k == i else parada() for k in range(len(jogos))])
            print(f"quadros: {t}; falou: {rets[i]}")
        elif a[1] == "aceita":   # rot aceita I [N]: A espaçado nas janelas, menos na I (o lado que só aceita os contatos e as mensagens)
            i = int(a[2]); n = int(a[3]) if len(a) > 3 else 6
            for _ in range(n):
                for k in range(len(jogos)):
                    if k != i: G.key(k, "a", 4)
                G.run(200)
            print("ok")
        else: print("roteiro desconhecido")
    elif c == "quit": open(f"{G.p}/fim", "w").write("1"); print("fim pedido")
    else: print("comando desconhecido")


if __name__ == "__main__":
    if sys.argv[1] == "serve": serve(sys.argv[2], sys.argv[3:])
    else: cmd(sys.argv[1], sys.argv[2:])
