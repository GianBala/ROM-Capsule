"""TJ-QUEDA do plano de até 4 janelas (F8): a queda e a entrada de uma janela no MEIO de uma sessão com jogos de verdade (geração 4, Union Room). Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso: queda_n.py PASTA A|B
  A  (queda e entrada na sala) Diamond, Pearl e HeartGold entram na Union Room; o Pearl é derrubado (o processo morre de uma vez); as outras duas seguem e o grupo cai para 1 vizinho;
     um SoulSilver abre com a sessão em andamento, entra no grupo e na sala (todas ficam com 2 vizinhos); o SoulSilver é derrubado e um Pearl novo entra no lugar dele (o lugar volta a ser usado).
     Confere em cada passo: as janelas vivas continuam rodando (o passo de bloqueio não trava), o número de vizinhos (peers) é o esperado e o chip não perdeu quadro (rxq_perdidos).
  B  (queda no meio de uma troca) Pearl e Diamond trocam um Pokémon pela Union Room enquanto o HeartGold, também na sala, é derrubado no meio da troca; a troca termina nas duas (conferida pelos bytes,
     save45.py compare: 1 Pokémon saiu e 1 entrou em cada uma) e cada uma fica com 1 vizinho.
Saída: uma linha por passo e RESULTADO; PASTA/*.png com as telas. O código de saída é 0 se tudo passou."""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
import grupo_ds as gd
import grupo_sessao as gs
import g4, g4hg, g4trade
R = dspaths.REPO


def parada():
    return
    yield


def matador(G, i, apos):
    yield ("wait", apos)
    G.matar(i)


def comparar(orig, depois):
    out = subprocess.run([sys.executable, "-I", f"{R}/docs/analise-referencias-2026-10-18/cenas/save45.py", "compare", orig, depois], capture_output=True, text=True, errors="replace").stdout
    return sum("SAIU" in l for l in out.splitlines()), sum("ENTROU" in l for l in out.splitlines())


def vizinhos(G):
    """{índice: (peers, rxq_max, rxq_perdidos)} só das janelas vivas"""
    return dict(zip(G.vivos(), G.peers()))


def cenario_a(pasta, jogos=None):
    """jogos: os três do começo e o quarto, que entra depois; o segundo cai e volta (os saves têm de estar de frente para a atendente da Union Room)"""
    jogos = jogos or ["Diamond", "Pearl", "HeartGold", "SoulSilver"]
    cai, novo = jogos[1], jogos[3]
    G = gd.Grupo(pasta, jogos[:3])
    ok = True
    try:
        def passo(nome, esperado, vivas):
            nonlocal ok
            G.run(900)
            v = vizinhos(G)
            bom = sorted(v) == sorted(vivas) and all(p == esperado for p, _, _ in v.values()) and all(l == 0 for _, _, l in v.values())
            ok &= bom
            print(f"  {nome}: janelas vivas {sorted(v)}, vizinhos {[p for p, _, _ in v.values()]} (esperado {esperado}), rxq_perdidos {[l for _, _, l in v.values()]} -> {'ok' if bom else 'FALHOU'}", flush=True)
            G.shot_all(nome.split()[0])
        t, rets = gd.drive(G, [gs.roteiro_entrar(j) for j in G.jogos])
        print(f"  entrada na Union Room: {rets} ({t} quadros)", flush=True)
        ok &= all(rets)
        passo("1_tres_na_sala", 2, [0, 1, 2])
        G.matar(1)
        passo(f"2_queda_do_{cai}", 1, [0, 2])
        j = G.adicionar(novo, 1)
        t, rets = gd.drive(G, [parada() for _ in range(j)] + [gs.roteiro_entrar(novo)])
        print(f"  o {novo} entrou com a sessão em andamento: {rets[j]} ({t} quadros)", flush=True)
        ok &= bool(rets[j])
        passo(f"3_entrada_do_{novo}", 2, [0, 2, j])
        G.matar(j)
        passo(f"4_queda_do_{novo}", 1, [0, 2])
        j2 = G.adicionar(cai, 1)
        t, rets = gd.drive(G, [parada() for _ in range(j2)] + [gs.roteiro_entrar(cai)])
        print(f"  um {cai} novo entrou no lugar dele: {rets[j2]} ({t} quadros)", flush=True)
        ok &= bool(rets[j2])
        passo(f"5_entrada_do_{cai}", 2, [0, 2, j2])
    finally:
        G.quit()
    return ok


def cenario_b(pasta, jogos=None):
    """jogos: quem inicia a troca, quem responde e quem cai no meio dela"""
    jogos = jogos or ["Pearl", "Diamond", "HeartGold"]
    G = gd.Grupo(pasta, jogos)
    ok = True; caiu = []
    try:
        import g4hg
        ini = g4hg.iniciador_hg(jogos[0]) if jogos[0] in ("HeartGold", "SoulSilver") else g4trade.iniciador_dp(jogos[0])
        resp = g4trade.responder_dp(jogos[1], 0)
        # o 1º procura o avatar mais próximo e fala; o 2º só aceita; o 3º entra na sala com a troca em andamento e é derrubado no meio dela
        fala = []
        def avisa(gen):                                            # os iniciadores esperam 900 quadros logo depois de falar com o par: é o aviso para o terceiro entrar
            r = None
            while True:
                try: req = gen.send(r)
                except StopIteration: return
                if req == ("wait", 900): fala.append(1)
                r = yield req
        def ocioso_e_cai(g):                                       # só entra depois disso: se já estivesse na sala, quem inicia poderia trocar justamente com ele
            while not fala: yield ("wait", 60)
            yield from gs.roteiro_entrar(g)
            yield ("wait", 300)
            caiu.append((yield ("t",)))
            G.matar(2)
        t, _ = gd.drive(G, [avisa(ini), resp, ocioso_e_cai(jogos[2])], limite=60000)
        G.run(300)
        v = vizinhos(G)
        G.save()
        G.shot_all("final")
    finally:
        G.quit()
    for i in (0, 1):
        sav = f"{pasta}/j{i}.sav"
        sai, entra = comparar(dspaths.orig_sav(jogos[i]), sav)
        bom = (sai, entra) == (1, 1)
        ok &= bom
        print(f"  janela {i} {jogos[i]}: saiu {sai}, entrou {entra} (esperado 1, 1) -> {'ok' if bom else 'FALHOU'}; vizinhos={v[i][0]} (esperado 1) rxq_perdidos={v[i][2]}", flush=True)
        ok &= v[i][0] == 1 and v[i][2] == 0
    ok &= sorted(v) == [0, 1]
    print(f"  o {jogos[2]} caiu no meio da troca (no quadro {caiu} de {t}); janelas vivas {sorted(v)}", flush=True)
    return ok


def main(a):
    pasta, qual = a[0], a[1].upper()
    t0 = time.time()
    ok = cenario_a(pasta, a[2:6] if len(a) >= 6 else None) if qual == "A" else cenario_b(pasta, a[2:5] if len(a) >= 5 else None)
    print(f"QUEDA {qual}:", "ok" if ok else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
