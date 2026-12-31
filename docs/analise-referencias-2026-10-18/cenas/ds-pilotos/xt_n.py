"""N2 do plano de até 4 janelas: o Xtransceiver local (C-Gear > WIRELESS > XTRANSCEIVER) do Black 2 e do White 2 com 2, 3 e 4 janelas, da busca à conversa e a um minijogo. Ferramenta de TESTE, código
nosso; os saves são sempre CÓPIAS (o original nunca é aberto).

Uso: xt_n.py PASTA [N]       (N = 2, 3 ou 4; padrão 2)
Janelas: 0 = Black 2, perfil 1 (Michael, quem CHAMA); 1 = White 2, perfil 2 (Antonio); 2 e 3 = White 2, perfis 3 e 4, cópias do save da janela 1 com outro treinador (Beatriz e Gabriel) e outra identidade da
DWC (`cenas/save5_treinador.py`: `troca` e `troca_dwc`), geradas em PASTA/treinadorN.sav.
Saves: XT_SAV_A (Black 2) e XT_SAV_B (White 2); padrão: os de 26/11 em build/tmp (os mesmos do oráculo `xt_melon.py`). XT_SEM_IR=1 pula o registro pelo IR e o salvamento (para saves que já têm os
amigos na lista da DWC; com N > 2, XT_SAVES=ARQ0,ARQ1,... dá um save por janela); XT_SEM_MINIJOGO=1 para na conversa.

O que o jogo exige (achado em 7/12/2026; a ajuda da C-Gear diz o mesmo):
  * cada amigo precisa estar na LISTA DE AMIGOS DA DWC (bloco do save em 0x1AA00: 32 identidades de 12 bytes a partir de +0x40 e, a partir de +0x1E0, os dados de cada amigo, começando pelo TID e SID).
    O Friend Code pelo IR grava essa lista na RAM, mas o salvamento parcial que o jogo faz no fim do IR NÃO a inclui: ela só vai para o save no salvamento completo (menu > SAVE). Um save registrado pelo IR e
    nunca salvo pelo menu mostra o nome do amigo (outro bloco, 0x23C00), mas a busca do Xtransceiver não o reconhece. O jogo guarda um amigo por identidade da DWC: cópias de um save precisam de identidades
    diferentes;
  * só QUEM CHAMA abre o Xtransceiver: a busca ("Searching for your friends...") só escuta os beacons da C-Gear dos amigos (no campo ou no menu Wireless) e lista os que estão na lista da DWC
    ("Please select your friend(s)."); quem recebe NÃO abre o Xtransceiver (com todos buscando, ninguém transmite e ninguém se acha);
  * quem recebe atende tocando no painel do XTRANSCEIVER do menu Wireless quando ele pisca com o nome de quem chama.
Roteiro: todas até o mundo; a janela 0 troca o Friend Code pelo IR (C-Gear > IR > FRIEND CODE) com cada uma das outras, uma de cada vez; todas salvam pelo menu; as outras abrem o menu Wireless; a janela 0
abre Wireless > Xtransceiver, espera as N-1 linhas da lista, marca todas e toca em CALL FRIEND(S); cada outra espera o nome no painel e atende; todas chegam à conversa ("AUDIO ONLY": o motor é um DS sem
câmera); a janela 0 começa o minijogo "Balloon Ka-boom", as outras aceitam o convite e todas jogam até o resultado.
Confere: (1) o aviso de registro do IR; (2) os amigos foram para o save (lista da DWC: N-1 na janela 0, 1 em cada outra); (3) a busca lista os N-1; (4) cada outra recebe a chamada; (5) todas entram na
conversa; (6) o convite chega a todas e (7) o resultado sai igual em todas; (8) peers=N-1 e nenhum quadro perdido. Saída: PASTA/xt_*.png e uma linha por conferência; código de saída 0 se tudo passou."""
import sys, os, time
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); sys.path.insert(0, os.path.join(D, ".."))
import dspaths
import grupo_ds as gd
import entralink_n as en

SAV_A = os.environ.get("XT_SAV_A") or f"{dspaths.REPO}/build/tmp/ds-irmat/live/ir_Black2_White2_friend_iramigo3/a.sav"
SAV_B = os.environ.get("XT_SAV_B") or f"{dspaths.REPO}/build/tmp/ds-irmat/live/ir_Black2_White2_friend_iramigo3/b-perfil2.sav"
JOGOS, PERFIS = ["Black2", "White2", "White2", "White2"], [1, 2, 3, 4]
COPIAS = {2: ("Beatriz", 0x1111, 0x2222, 0x11111111), 3: ("Gabriel", 0x3333, 0x4444, 0x22222222)}     # nome, TID, SID e o XOR do ID de jogador da DWC
CHAMA = 0
DWC = 0x1AA00


def rgb(im): return np.asarray(im.convert("RGB"), dtype=int)
def branco(a): return float((a.min(axis=2) > 200).mean())


def linhas_lista(im):
    """quantas linhas de amigo a busca mostra (contorno vermelho e nome em branco; a k-ésima começa 32k pixels abaixo da primeira)"""
    a = rgb(im); n = 0
    for k in range(3):
        r = a[196 + 32 * k: 221 + 32 * k, 4:212]
        if float(((r[..., 0] > 150) & (r[..., 1] < 80) & (r[..., 2] < 80)).mean()) > 0.05 and branco(a[198 + 32 * k: 219 + 32 * k, 20:200]) > 0.03: n += 1
        else: break
    return n


def chamada_chegou(im):
    """o nome de quem chama aparece no rótulo abaixo do painel do XTRANSCEIVER (menu Wireless)"""
    return branco(rgb(im)[270:292, 122:205]) > 0.02


def participantes(im):
    """quantos participantes a conversa mostra na tela de cima: cada um é um painel preto com "AUDIO ONLY" em branco (com 2, dois painéis altos; com 3 e 4, uma grade 2 x 2, e o lugar vazio mostra estática)"""
    t = rgb(im)[:192]; n = 0
    for x0 in (0, 128):
        for y0, y1 in ((25, 70), (75, 115), (125, 165)):
            if branco(t[y0:y1, x0 + 16: x0 + 112]) > 0.08 and float((t[max(0, y0 - 20): y1 + 20, x0: x0 + 128].max(axis=2) < 40).mean()) > 0.6: n += 1
    return n


def convite(im):
    """"X invited you to play ...": a caixa branca com os botões YES e NO (cinza-azulados) à direita; depois do YES a caixa fica, mas os botões somem"""
    a = rgb(im)
    b = a[314:358, 196:254]
    return branco(a[250:305, 4:190]) > 0.5 and float(((b[..., 2] > b[..., 0] + 10) & (b[..., 2] > 60) & (abs(b[..., 0] - b[..., 1]) < 20)).mean()) > 0.5


def resultado(im):
    """a tela "Results" do minijogo: a nuvem lilás na tela de baixo"""
    a = rgb(im)[300:335]
    return float(((a[..., 2] > 120) & (a[..., 0] > 60) & (a[..., 0] < 160) & (a[..., 1] < 120) & (a[..., 2] > a[..., 0] + 30)).mean()) > 0.12


def amigos_dwc(path):
    d = open(path, "rb").read()
    fd = d[DWC + 0x40: DWC + 0x40 + 32 * 12]
    return sum(1 for j in range(32) if any(fd[12 * j: 12 * j + 12]))


def espera(G, i, pred, max=24, passo=100):
    for _ in range(max):
        if pred(G.shot_all()[i]): return True
        G.run(passo)
    return pred(G.shot_all()[i])


def saves(pasta, n):
    lista = os.environ.get("XT_SAVES")
    if lista: return dict(enumerate(lista.split(",")[:n]))
    fontes = {0: SAV_A, 1: SAV_B}
    if n > 2:
        import save5_treinador as st, struct
        os.makedirs(pasta, exist_ok=True)
        for i in range(2, n):
            nome, tid, sid, x = COPIAS[i]
            d = bytearray(open(SAV_B, "rb").read())
            st.troca(d, nome, tid, sid)
            st.troca_dwc(d, struct.unpack_from("<I", d, st.DWC + 0x0C)[0] ^ x)
            fontes[i] = os.path.abspath(f"{pasta}/treinador{i}.sav").replace("\\", "/"); open(fontes[i], "wb").write(bytes(d))
    return fontes


def main(a):
    pasta = a[0]
    n = int(a[1]) if len(a) > 1 else 2
    if n not in (2, 3, 4): print("N vai de 2 a 4"); return 2
    t0 = time.time()
    outras = list(range(1, n))
    G = gd.Grupo(pasta, JOGOS[:n], perfis=PERFIS[:n], sav_de=saves(pasta, n))
    ok = {}
    try:
        def L(txt): print("  --", txt, flush=True)
        L(f"{n} janelas até o mundo")
        G.run(2700)
        for b, r in (("start", 150), ("a", 150), ("a", 150), ("a", 250), ("a", 250), ("a", 300)):
            for i in range(n): G.key(i, b, 4)
            G.run(r)
        for _ in range(5):                                # em dois aparelhos os quadros não andam juntos, e o último A pode ter puxado conversa com a atendente: B fecha a fala
            for i in range(n): G.key(i, "b", 4)
            G.run(100)
        G.shot_all("xt_mundo")
        if not os.environ.get("XT_SEM_IR"):
            for b in outras:
                L(f"as janelas 0 e {b} trocam o Friend Code pelo infravermelho")
                ok[f"o IR registrou a janela {b} como amiga da 0 e vice-versa"] = en.amizade(G, 0, b)
                G.run(600)
            L("salvar pelo menu em todas (só o salvamento completo grava a lista de amigos da DWC)")
            for i in range(n): G.key(i, "x", 6)
            G.run(120)
            for i in range(n): G.tap(i, 60, 140, 8)          # SAVE
            G.run(200)
            for i in range(n): G.tap(i, 224, 62, 8)          # YES
            G.run(900)
            G.save()
            time.sleep(1)
            arqs = ["j0.sav"] + [f"j{i}-perfil{PERFIS[i]}.sav" for i in outras]
            q = [amigos_dwc(f"{G.p}/{f}") for f in arqs]
            print(f"     amigos na lista da DWC dos saves: {q}", flush=True)
            ok[f"os amigos foram para o save (lista da DWC: {n - 1} na janela 0 e 1 em cada outra)"] = q[0] == n - 1 and all(x == 1 for x in q[1:])
        L("as outras abrem o menu Wireless; a janela 0 abre Wireless > Xtransceiver")
        for i in outras: G.tap(i, 186, 58, 8)
        G.tap(CHAMA, 186, 58, 8); G.run(600)
        G.tap(CHAMA, 190, 66, 8); G.run(300)
        achou = espera(G, CHAMA, lambda im: linhas_lista(im) >= n - 1, max=40)
        ok[f"a busca lista os {n - 1} amigos (\"Please select your friend(s).\")"] = achou
        G.shot_all("xt_lista")
        if achou:
            for k in range(n - 1): G.tap(CHAMA, 100, 15 + 32 * k, 8); G.run(30)     # marca cada amigo
            G.run(30)
            G.tap(CHAMA, 60, 180, 8); G.run(200)                                     # CALL FRIEND(S)
            G.shot_all("xt_chamando")
            tocou = all([espera(G, i, chamada_chegou, max=30, passo=60) for i in outras])
            ok["cada outra janela recebe a chamada (o nome pisca no painel do XTRANSCEIVER)"] = tocou
            G.shot_all("xt_tocando")
            if tocou:
                # atende, uma de cada vez: com 30 quadros entre os toques, o pedido de autenticação de um filho pode sair durante o preâmbulo do CMD do pai, que está transmitindo e o perde; o nosso
                # chip não sente a portadora antes do fim do preâmbulo nem repete quadros sem ACK (aproximação V5 da ficha), e o filho dá "Communication error". Com 200 quadros (o ritmo de
                # quem alterna entre janelas) as 3 e as 4 janelas entram. XT_ESPACO e XT_ATRASO mudam o ritmo (experimento).
                G.run(int(os.environ.get("XT_ATRASO", "0")))
                for i in outras: G.tap(i, 190, 66, 8); G.run(int(os.environ.get("XT_ESPACO", "200")))
                G.run(300)
                falando = all([espera(G, i, lambda im: participantes(im) == n, max=20) for i in range(n)])
                ims = G.shot_all("xt_conversa")
                print(f"     participantes na conversa, por janela: {[participantes(im) for im in ims]}", flush=True)
                ok[f"todas entram na conversa, com os {n} participantes (\"AUDIO ONLY\")"] = falando
                if falando and not os.environ.get("XT_SEM_MINIJOGO"):
                    G.run(300)
                    G.tap(CHAMA, 230, 92, 12); G.run(200)    # "Balloon Ka-boom" (só quem chamou começa um minijogo)
                    conv = all([espera(G, i, convite, max=15) for i in outras])
                    ok["o convite do minijogo chega a todas (\"invited you to play\")"] = conv
                    G.shot_all("xt_convite")
                    if conv:
                        for i in outras:                      # YES; se os botões continuarem na tela (o toque chegou cedo), toca de novo
                            for _ in range(4):
                                G.tap(i, 224, 132, 10); G.run(40)
                                if not convite(G.shot_all()[i]): break
                        for k in range(6):                    # rostos sorteados (sem câmera), regras e a contagem
                            G.run(300); G.shot_all(f"xt_preparo{k}")
                        for r in range(120):                  # bombeia: cantos de baixo alternados, em todas
                            for i in range(n): G.tap(i, 20 if r % 2 == 0 else 236, 180, 3)
                            G.run(6)
                        G.shot_all("xt_partida")
                        fim = all([espera(G, i, resultado, max=40) for i in range(n)])
                        ims = G.shot_all("xt_resultado0")
                        for _ in range(12):                   # os pontos sobem na tela, e em dois aparelhos cada um conta na sua hora: compara quando pararem em todas
                            G.run(60); antes, ims = ims, G.shot_all("xt_resultado")
                            if all(np.array_equal(rgb(x)[344:384], rgb(y)[344:384]) for x, y in zip(antes, ims)): break
                        igual = all(np.array_equal(rgb(ims[0])[344:384], rgb(im)[344:384]) for im in ims[1:])
                        ok["o minijogo chega ao resultado em todas e o placar é igual"] = fim and igual
        ps = G.peers()
        for k, v in ok.items(): print(f"  {k}: {v}", flush=True)
        for i, p in enumerate(ps): print(f"  janela {i}: peers={p[0]} (esperado {n - 1}) rxq_max={p[1]} rxq_perdidos={p[2]}", flush=True)
        todo = bool(ok) and all(ok.values()) and all(p[0] == n - 1 and p[2] == 0 for p in ps)
        print("RESULTADO:", "ok" if todo else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if todo else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
