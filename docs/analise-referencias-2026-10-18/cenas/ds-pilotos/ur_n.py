"""TJ-UR-3 e TJ-UR-4 do plano de até 4 janelas: a Union Room com 3 ou 4 janelas (geração 4 ou geração 5), cada uma entrando na sala sozinha e o grupo de pé. Ferramenta de TESTE, código nosso.

Uso: ur_n.py PASTA JOGO JOGO [JOGO [JOGO]]    (jogos da mesma geração; o mesmo jogo mais de uma vez usa os perfis 2, 3 e 4, com cópias do save de verdade)
Cada janela é dirigida pelo roteiro do seu jogo (geração 4: f76_union.entrar_union; geração 5: g5.entrar) até o piso da Union Room aparecer; depois todas rodam mais um tempo e o piloto confere:
  (1) as N janelas entraram na sala; (2) cada uma tem as N-1 outras no grupo (peers) e (3) a fila de recepção do chip não perdeu nenhum quadro (rxlost) e quanto chegou a encher (rxmax).
Saída: PASTA/view.png (as N telas juntas), PASTA/final.png e uma linha por janela; o código de saída é 0 se tudo passou."""
import sys, os, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import grupo_ds as gd
import f76_union
import g5
from g4trade import verde

GEN5 = {"Black", "White", "Black2", "White2"}


def roteiro(jogo):
    if jogo in GEN5:
        yield from g5.entrar(jogo)
        img = yield ("shot",)
        return g5.sala(img)
    ok = yield from f76_union.entrar_union(jogo)
    return bool(ok)


def main(a):
    pasta, jogos = a[0], a[1:]
    t0 = time.time()
    G = gd.Grupo(pasta, jogos, sav_de={int(k): v for k, v in (x.split("=", 1) for x in os.environ.get("UR_SAVES", "").split("|") if x)})   # UR_SAVES="0=save|1=save": outras cópias, com o boneco no balcão da sala
    try:
        t, rets = gd.drive(G, [roteiro(j) for j in jogos])
        print(f"quadros ate todas terminarem a entrada: {t}; entraram na sala: {rets}", flush=True)
        t1 = time.time()
        G.run(3000)
        dt = time.time() - t1
        print(f"3000 quadros com {len(jogos)} janelas na sala em {dt:.1f} s = {3000 / 60 / dt:.2f}x do tempo real (sem janela de vídeo; o DS roda a 60 quadros por segundo)", flush=True)
        ims = G.shot_all("final")
        ps = G.peers()
        for j, perfil, (p, mx, lost), im in zip(jogos, G.perfis, ps, ims):
            sala = g5.sala(im) if j in GEN5 else verde(im)
            print(f"  {j} perfil {perfil}: na sala={sala} peers={p} (esperado {len(jogos) - 1}) rxq_max={mx} rxq_perdidos={lost}")
        ok = all(rets) and all(p == len(jogos) - 1 for p, _, _ in ps) and all(l == 0 for _, _, l in ps)
        G.save()
        print("RESULTADO:", "ok" if ok else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if ok else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
