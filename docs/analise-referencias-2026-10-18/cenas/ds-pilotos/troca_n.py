"""TJ-TROCA-N do plano de até 4 janelas (a versão com as outras janelas só ligadas ao grupo): a troca da Union Room da geração 4 entre duas janelas enquanto outras estão no grupo, paradas no mundo.
Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso: troca_n.py PASTA INICIA RESPONDE [OUTRO [OUTRO]]    (ex.: troca_n.py x Pearl Diamond HeartGold SoulSilver; todos no perfil 1, o mesmo jogo repetido usa os perfis 2 a 4)
A primeira janela persegue o avatar da segunda na Union Room e escolhe Trade; a segunda aceita (como em g4trade.par); as outras entram no mundo (título, Continue, Diário fechado) e ficam paradas
com o "Sem fio local" ligado, ou seja, no grupo mas fora da sala. Confere com o save45.py compare: as duas que trocaram têm um Pokémon que saiu e um que entrou; as outras não mudaram nenhum Pokémon.
O código de saída é 0 se tudo isso valeu."""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
import grupo_ds as gd
import g4, g4trade, g4hg, f76_union
R = dspaths.REPO


def ocioso(g):
    yield from g4.entrar(g)
    yield ("wait", 26000)


def ocioso_na_sala(g):
    """as outras janelas ENTRAM na Union Room (aparecem como avatares) e ficam paradas (TROCA_N_SALA=1)"""
    yield from f76_union.entrar_union(g)
    yield ("wait", 26000)


def comparar(orig, depois):
    out = subprocess.run([sys.executable, f"{R}/docs/analise-referencias-2026-10-18/cenas/save45.py", "compare", orig, depois], capture_output=True, text=True, errors="replace").stdout
    return [l.strip() for l in out.splitlines() if "SAIU" in l or "ENTROU" in l]


def main(a):
    pasta, ini, resp, outros = a[0], a[1], a[2], a[3:]
    jogos = [ini, resp] + outros
    t0 = time.time()
    G = gd.Grupo(pasta, jogos)
    try:
        gerador_ini = g4hg.iniciador_hg(ini) if g4.FAM[ini] == "hg" else g4trade.iniciador_dp(ini)
        gens = [gerador_ini, g4trade.responder_dp(resp, 1 if ini == resp else 0)] + [(ocioso_na_sala(o) if os.environ.get('TROCA_N_SALA') else ocioso(o)) for o in outros]
        t, _ = gd.drive(G, gens, limite=100000)
        G.run(300)
        ps = G.peers()
        G.save()
        G.shot_all("final")
    finally:
        G.quit()
    ok = True
    for i, (j, perfil) in enumerate(zip(jogos, G.perfis)):
        sav = f"{pasta}/j{i}.sav" if perfil == 1 else f"{pasta}/j{i}-perfil{perfil}.sav"
        mud = comparar(dspaths.orig_sav(j), sav)
        sai = sum("SAIU" in l for l in mud); entra = sum("ENTROU" in l for l in mud)
        esperado = (1, 1) if i < 2 else (0, 0)
        bom = (sai, entra) == esperado
        ok &= bom
        print(f"  janela {i} {j} perfil {perfil} ({'trocou' if i < 2 else 'parada'}): saiu {sai}, entrou {entra} (esperado {esperado[0]}, {esperado[1]}) -> {'ok' if bom else 'FALHOU'}; peers={ps[i][0]} rxq_max={ps[i][1]} rxq_perdidos={ps[i][2]}")
    ok &= all(p[0] == len(jogos) - 1 for p in ps) and all(p[2] == 0 for p in ps)
    print(f"TROCA_N {' '.join(jogos)}:", "ok" if ok else "FALHOU", f"({time.time() - t0:.0f} s, {t} quadros)", flush=True)
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
