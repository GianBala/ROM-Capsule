"""U8 do plano de até 4 janelas: o Spin Trade da Union Room da geração 5 (Black e White) com 2, 3 ou 4 participantes, um Ovo FABRICADO em cada save. Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso: spin5_n.py PASTA [N]          (N = 2, 3 ou 4 participantes; padrão 4)
Os saves: o do White real do desenvolvedor (perfil 1, de frente para a atendente da Union Room) com o último, o 4º, o 3º e o 2º membro da equipe virados Ovo e com PID próprio (save5_ovo.py, que refaz as somas do
bloco da equipe, da tabela de somas e da cópia de reserva). A janela i usa o perfil i+1. Sem Ovo o jogo diz "You need an Egg if you want to take part in a Spin Trade".
O roteiro é uma SEQUÊNCIA GRAVADA com a sessão (grupo_sessao.py): determinística porque o relógio e os saves são fixos, com os mesmos caminhos e as mesmas esperas que funcionaram (inclusive os desvios
que a exploração fez: a janela 1 chega a um avatar que não é do grupo, troca o Trainer Card com a 2 e se afasta, e a 2 anda à mão até o líder). Em palavras: as 4 entram na Union Room; a janela 0 fala com o
avatar mais próximo (a 3 nesta sala) e abre o menu do contato (Greet, Battle, Trade, Draw, SPIN, Cancel); a 3 aceita o convite; quem quer entrar TOCA NO ÍCONE DO SPIN (o último da barra de baixo) e fala com o
LÍDER ("Cody: We're going to do a Spin Trade now." e SIM; um membro comum só diz "My Egg's awesome!"); o líder prossegue ("Is this group OK?" SIM); cada janela toca no próprio Ovo e em CONFIRM; a mesa gira com um
arrasto da caneta; "Saving...".
  N = 4: as janelas 3, 2 e 1 entram no grupo do líder (0); N = 3: a janela 1 fica na sala, de fora (3 participantes + 1 de fora); N = 2: só as janelas 0 e 1, no caminho mais curto.
Confere pelos bytes: cada janela perdeu o próprio Ovo e ganhou o de OUTRA, e os Ovos que saíram são os que entraram (uma rotação); peers = 3 (ou 1 no N = 2) e nenhum quadro perdido.
Saída: PASTA/final.png e uma linha por janela; o código de saída é 0 se tudo passou."""
import sys, os, time, random
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); sys.path.insert(0, os.path.join(D, ".."))
import dspaths
import grupo_ds as gd
import grupo_sessao as gs
import g5
import save5_ovo as O5

PIDS = [0x1A2B3C4D, 0x2B3C4D5E, 0x3C4D5E6F, 0x4D5E6F70]
SLOTS = [5, 4, 3, 2]                                  # o lugar do Ovo na equipe de cada janela
TOQUE_OVO = {5: (185, 128), 4: (60, 120), 3: (185, 80), 2: (60, 73)}   # o centro de cada lugar na tela de toque (colunas esquerda e direita)
TID_SID = [(None, None), (None, None), (777, 888), (999, 111)]


def parada():
    return
    yield


def ovos_da_equipe(path):
    d = open(path, "rb").read()
    return [r["pid"] for pos, r in O5.equipe(d) if O5.eh_ovo(d[pos:pos + 136])]


def main(a):
    pasta = os.path.abspath(a[0]).replace("\\", "/")
    n = int(a[1]) if len(a) > 1 else 4
    if n not in (2, 3, 4): print("N tem de ser 2, 3 ou 4"); return 2
    os.makedirs(pasta, exist_ok=True)
    total = 2 if n == 2 else 4                         # janelas abertas (no N = 3 uma fica de fora)
    saves = []
    for i in range(total):
        s = f"{pasta}/white-ovo{i + 1}.sav"
        O5.editar(dspaths.orig_sav("White"), s, SLOTS[i], PIDS[i], *TID_SID[i])
        saves.append(s)
    part = {2: [0, 1], 3: [0, 3, 2], 4: [0, 3, 2, 1]}[n]       # os participantes, na ordem em que entram
    t0 = time.time()
    G = gd.Grupo(pasta, ["White"] * total, perfis=list(range(1, total + 1)), sav_de={i: s for i, s in enumerate(saves)})
    try:
        def k(i, b, h=4, r=30): G.key(i, b, h); G.run(r)
        def persegue(w): return gd.drive(G, [g5.ate_avatar("White") if x == w else parada() for x in range(total)])
        t, rets = gd.drive(G, [gs.roteiro_entrar(j) for j in G.jogos])
        print(f"entrada na Union Room: {rets} ({t} quadros)", flush=True)
        if n == 2:
            t, rets = persegue(0); print(f"a janela 0 falou com o avatar mais próximo: {rets[0]}", flush=True)
            G.run(100); G.key(1, "a", 4); G.key(0, "a", 4); G.run(200); k(0, "a", 4, 250)
            for _ in range(4): k(0, "down", 6, 30)         # Greet, Battle, Trade, Draw, SPIN
            k(0, "a", 4, 300)
            for r in (250, 250, 300): k(1, "a", 4, r)      # o convite, "Would you like to take part?", SIM
            k(0, "a", 4, 300); k(0, "a", 4, 500)           # Proceed e "Is this group OK?" SIM
        elif os.environ.get("LAN"):                       # pela rede local os avatares mudam de lugar: descobre quem é o par e os outros procuram o líder
            t, rets = persegue(0); print(f"a janela 0 falou com o avatar mais próximo: {rets[0]}", flush=True)
            q = gd.quem_respondeu(G, 0, g5.dialogo, 3)
            G.key(q, "a", 4); G.key(0, "a", 4); G.run(200); k(0, "a", 4, 250)
            for _ in range(12):
                if g5.menu(G.shot_all("menu")[0]): break
                G.run(100)
            for _ in range(4): k(0, "down", 6, 30)
            k(0, "a", 4, 300)
            for r in (250, 250, 300): k(q, "a", 4, r)
            part = [0, q] + [w for w in (1, 2, 3) if w != q][:n - 2]
            sorte = random.Random(7)
            print(f"o par é 0 e {q}; entram {part[2:]}", flush=True)
            for v, w in enumerate(part[2:]): print(f"a janela {w} entrou no grupo: {g5.junta(G, w, (224, 180), sorte, grupo=part[:2 + v])}", flush=True)
            k(0, "a", 4, 300); k(0, "a", 4, 500)           # o líder: Proceed e "Is this group OK?" SIM
        else:
            # a sequência gravada da sessão de 4 janelas (as janelas 0 e 3 formam o par; 2 e depois 1 entram)
            t, rets = persegue(0); print(f"a janela 0 falou com o avatar mais próximo: {rets[0]}", flush=True)
            G.run(100); G.key(2, "a", 4); G.key(0, "a", 4); G.run(200); k(0, "a", 4, 250)
            for _ in range(4): k(0, "down", 6, 30)         # (o menu ainda não tinha aberto: estas teclas se perdem)
            k(0, "a", 4, 300)
            for r in (250, 250, 300): k(2, "a", 4, r)
            for _ in range(4): k(0, "down", 6, 30)         # agora o menu está aberto: até o SPIN
            k(0, "a", 4, 300)
            for r in (250, 250, 300): k(3, "a", 4, r)      # a janela 3 aceita o convite: o par 0 e 3
            t, rets = persegue(1); print(f"a janela 1 falou com um avatar (a 2, que não é do grupo): {rets[1]}", flush=True)
            G.run(100)
            k(2, "a", 4, 250); k(1, "a", 4, 250); k(1, "a", 4, 250)   # 1 e 2 se cumprimentam ("Greet"): o Trainer Card
            for _ in range(4):
                G.key(1, "a", 4); G.key(2, "a", 4); G.run(250)
            for _ in range(3):
                G.key(1, "b", 4); G.key(2, "b", 4); G.run(250)         # saem do Trainer Card
            k(2, "a", 4, 250)
            for _ in range(6): k(2, "up", 16, 40)
            t, rets = persegue(2); print(f"a janela 2 (sem achar o grupo): {rets[2]}", flush=True)
            G.run(100)
            for d in ("right",) * 4 + ("up",) * 3: k(2, d, 16, 40)
            k(2, "a", 4, 250); k(2, "a", 4, 250)           # "My Egg's awesome!": um membro comum
            G.tap(2, 224, 180, 8); G.run(200)              # o ícone do Spin
            k(2, "a", 4, 250)
            k(2, "a", 4, 200); k(2, "left", 16, 40); k(2, "up", 4, 30); k(2, "a", 4, 250)   # o LÍDER: "We're going to do a Spin Trade now."
            k(2, "a", 4, 250); k(2, "a", 4, 350)           # SIM, "Let's do a Spin Trade together!"
            k(2, "a", 4, 300); G.run(300)                  # a janela 2 entra: 3 no grupo
            if n == 4:
                G.tap(1, 224, 180, 8); G.run(200)
                k(1, "up", 4, 30); k(1, "a", 4, 250)
                t, rets = persegue(1); print(f"a janela 1 falou com o líder: {rets[1]}", flush=True)
                G.run(100)
                k(1, "a", 4, 250); k(1, "a", 4, 350); k(1, "a", 4, 300); G.run(300)   # a janela 1 entra: 4 no grupo
            k(0, "a", 4, 300); k(0, "a", 4, 500)           # o líder: Proceed e "Is this group OK?" SIM
        G.shot_all("giro_formado")
        for w in part:                                      # cada um toca no próprio Ovo e em CONFIRM
            G.tap(w, *TOQUE_OVO[SLOTS[w]], 8); G.run(40)
        G.run(300)
        for w in part: G.tap(w, 186, 133, 8); G.run(40)
        G.run(500)
        G.shot_all("mesa")
        for w in part: G.tap(w, 128, 96, 8); G.run(20)
        G.run(300)
        G.drag(0, 90, 96, 170, 96, 10); G.run(700)         # a mesa gira e para
        G.shot_all("gira")
        G.run(800)
        for _ in range(3):
            for w in part: G.key(w, "a", 4)
            G.run(250)
        G.run(500); G.save(); G.run(100)
        G.shot_all("final")
        ps = G.peers()
        finais = []
        for i in range(total):
            arq = f"{pasta}/j{i}.sav" if i == 0 else f"{pasta}/j{i}-perfil{i + 1}.sav"
            finais.append(ovos_da_equipe(arq))
        ok = True
        saiu_t, entrou_t = [], []
        for i in part:
            antes, depois = [PIDS[i]], finais[i]
            saiu = [p for p in antes if p not in depois]
            entrou = [p for p in depois if p not in antes]
            bom = len(saiu) == 1 and len(entrou) == 1
            ok = ok and bom
            saiu_t += saiu; entrou_t += entrou
            print(f"  janela {i}: Ovo {PIDS[i]:08X} saiu ({'sim' if saiu else 'NÃO'}), entrou {[f'{p:08X}' for p in entrou]} -> {'ok' if bom else 'FALHOU'}; peers={ps[i][0]} rxq_max={ps[i][1]} rxq_perdidos={ps[i][2]}")
        rot = sorted(saiu_t) == sorted(entrou_t) and len(set(saiu_t)) == n
        esperado = 1 if n == 2 else 3
        ok = ok and rot and all(ps[i][0] == esperado and ps[i][2] == 0 for i in range(total))
        print(f"  os {n} Ovos que saíram são os {n} que entraram (uma rotação): {rot}")
        print("RESULTADO:", "ok" if ok else "FALHOU", f"({n} participantes, {time.time() - t0:.0f} s)", flush=True)
        return 0 if ok else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
