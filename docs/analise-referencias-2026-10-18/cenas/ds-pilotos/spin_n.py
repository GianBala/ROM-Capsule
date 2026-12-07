"""TJ-SPIN-3 do plano de até 4 janelas: o Spin Trade da Union Room (Platinum, HeartGold e SoulSilver) com 3 janelas, um Ovo por jogador. Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso: spin_n.py PASTA [--4] [SAVE_PLATINUM SAVE_HEARTGOLD SAVE_SOULSILVER]
  --4: a 4ª janela é um 2º Platinum (perfil 3) com um Ovo FABRICADO (save4_ovo.py: o Ovo do Platinum com outro PID, outro treinador original e o mesmo resto): U2, o Spin Trade de 4.
Os saves padrão são os do roteiro (build/tmp/saves-roteiro/platinum-p2.sav, heartgold-p2.sav, soulsilver-p2.sav): cada jogo no perfil 2, de frente para a atendente da Union Room, com 1 Ovo no último lugar da equipe.
O roteiro foi achado com a sessão (grupo_sessao.py) e vale para este layout da sala (as janelas ficam em posições fixas porque o relógio e os saves são os mesmos):
  o HeartGold persegue o avatar mais próximo (o do Platinum) e fala; o Platinum aceita; o HeartGold escolhe SPIN (o 6º item do menu, 5 vezes para baixo); o Platinum aceita o convite;
  o SoulSilver anda até o par (que aparece junto na sala dele) e fala com o do HeartGold ("We're going to do a Spin Trade now" e "Do you want to join us?"); o Platinum (líder) confirma o grupo;
  os três escolhem o Ovo (o 6º da equipe), a mesa gira com um arrasto da caneta num deles, e os Ovos são trocados; os saves são gravados.
Confere pelos bytes (save45.py compare): cada janela perdeu exatamente o próprio Ovo e ganhou exatamente um Ovo de OUTRA janela, e os três Ovos que saíram são os três que entraram (uma rotação).
Saída: PASTA/final.png (as telas no fim) e uma linha por janela; o código de saída é 0 se tudo passou."""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
sys.path.insert(0, os.path.join(D, ".."))
import dspaths
import save4_ovo
import grupo_ds as gd
import grupo_sessao as gs
import g4hg
R = dspaths.REPO
RESERVA = f"{R}/build/tmp/saves-roteiro"


def comparar(orig, depois):
    out = subprocess.run([sys.executable, "-I", f"{R}/docs/analise-referencias-2026-10-18/cenas/save45.py", "compare", orig, depois], capture_output=True, text=True, errors="replace").stdout
    saiu, entrou = [], []
    for l in out.splitlines():
        if "PID" not in l: continue
        pid = l.split("PID")[1].split()[0]
        if "SAIU" in l: saiu.append(pid)
        elif "ENTROU" in l: entrou.append(pid)
    return saiu, entrou


def parada():
    return
    yield


def main(a):
    quatro = "--4" in a
    a = [x for x in a if x != "--4"]
    pasta = a[0]
    base = a[1:4] if len(a) >= 4 else [f"{RESERVA}/platinum-p2.sav", f"{RESERVA}/heartgold-p2.sav", f"{RESERVA}/soulsilver-p2.sav"]
    jogos, perfis, saves = ["Platinum", "HeartGold", "SoulSilver"], [2, 2, 2], list(base)
    if quatro:
        os.makedirs(pasta, exist_ok=True)
        ovo4 = f"{os.path.abspath(pasta)}/platinum-p3-ovo.sav".replace("\\", "/")
        save4_ovo.editar(base[0], ovo4, None, None, 31337, 1234, "ANA")   # uma CÓPIA do save do Platinum com o Ovo trocado (PID, TID/SID e treinador originais novos)
        jogos.append("Platinum"); perfis.append(3); saves.append(ovo4)
    n = len(jogos)
    t0 = time.time()
    G = gd.Grupo(pasta, jogos, perfis=perfis, sav_de={i: s for i, s in enumerate(saves)})
    try:
        def k(i, b, h=4, r=30): G.key(i, b, h); G.run(r)
        t, rets = gd.drive(G, [gs.roteiro_entrar(j) for j in jogos])
        print(f"entrada na Union Room: {rets} ({t} quadros)", flush=True)
        t, rets = gd.drive(G, [parada(), g4hg.persegue_hg("HeartGold")] + [parada()] * (n - 2))
        print(f"o HeartGold falou com o avatar mais próximo: {rets[1]}", flush=True)
        for _ in range(3): k(0, "a", 4, 200)                       # o Platinum aceita o contato ("Hello!")
        for _ in range(5): k(1, "down", 4, 20)                     # GREET, DRAW, BATTLE, TRADE, RECORDS, SPIN
        k(1, "a", 4, 300)
        k(0, "a", 4, 250); k(0, "a", 4, 300)                       # o convite e o SIM do Platinum: os dois entram no giro
        if not quatro:
            for d in ("up", "up", "up", "right", "right", "right", "left"): k(2, d, 16, 40)   # o SoulSilver anda até o par
            k(2, "left", 4, 30); k(2, "a", 4, 200)
            k(2, "down", 4, 30); k(2, "a", 4, 250)                 # fala com o do HeartGold ("We're going to do a Spin Trade now")
            k(2, "a", 4, 200); k(2, "a", 4, 300)                   # "Do you want to join us?" SIM
        else:
            # com 4 avatares na sala o arranjo é outro (achado com a sessão): o SoulSilver chega ao lado do par por cima e fala com o líder (Anthony); o 2º Platinum sobe, vai à direita e faz o mesmo
            for d in ("up", "up", "up", "right", "right", "right", "left"): k(2, d, 16, 40)
            k(2, "left", 4, 30); k(2, "a", 4, 200)
            k(2, "down", 4, 30); k(2, "a", 4, 250)
            k(2, "a", 4, 200); k(2, "a", 4, 300)
            for d in ("left", "left", "left"): k(2, d, 16, 40)
            k(2, "down", 4, 30); k(2, "a", 4, 250)                 # "Anthony: We're going to do a Spin Trade now."
            k(2, "a", 4, 200); k(2, "a", 4, 300)                   # "Do you want to join us?" SIM
            for d in ("up", "up", "up", "up", "right", "right"): k(3, d, 16, 40)
            k(3, "right", 4, 30); k(3, "a", 4, 250); k(3, "a", 4, 200)   # o 1º avatar à direita só dá uma fala comum ("There! Stop there!")
            k(3, "up", 16, 40)
            k(3, "right", 4, 30); k(3, "a", 4, 250)                # o líder: "We're going to do a Spin Trade now."
            k(3, "a", 4, 200); k(3, "a", 4, 300)                   # SIM
        k(0, "a", 4, 300); k(0, "a", 4, 400)                       # o líder (Platinum): "Is this group OK?" SIM
        G.shot_all("giro_formado")
        for i in range(n):                                         # o 6º da equipe é o Ovo: direita, baixo, baixo
            for d in ("right", "down", "down"): k(i, d, 4, 15)
        for i in range(n): k(i, "a", 4, 20)                        # abre "What will you do with the Egg?"
        G.run(200)
        for i in range(n): k(i, "down", 4, 15); k(i, "a", 4, 20)   # CONFIRM
        G.run(700)
        G.shot_all("mesa")
        for i in range(n): G.tap(i, 128, 96, 8); G.run(10)
        G.run(850)
        G.drag(0, 80, 96, 180, 96, 10); G.run(700)                 # a mesa gira e para (o arrasto da caneta)
        for _ in range(6):
            for i in range(n): G.key(i, "a", 4)
            G.run(250)
        G.run(1500)
        for _ in range(3):                                         # os contatos que os últimos A possam ter aberto na sala
            for i in ((0, 2) if not quatro else range(n)): G.key(i, "b", 4)
            G.run(200)
        G.save(); G.run(100)
        ims = G.shot_all("final")
        ps = G.peers()
        ok = True
        saiu_t, entrou_t = [], []
        for i, (j, s) in enumerate(zip(jogos, saves)):
            saiu, entrou = comparar(s, f"{G.p}/j{i}-perfil{perfis[i]}.sav")
            saiu_t += saiu; entrou_t += entrou
            bom = len(saiu) == 1 and len(entrou) == 1 and saiu != entrou
            ok = ok and bom
            print(f"  {j} perfil {perfis[i]}: saiu {saiu}, entrou {entrou} -> {'ok' if bom else 'FALHOU'}; peers={ps[i][0]} rxq_max={ps[i][1]} rxq_perdidos={ps[i][2]}")
        rot = sorted(saiu_t) == sorted(entrou_t) and len(set(saiu_t)) == n
        ok = ok and rot and all(p[0] == n - 1 and p[2] == 0 for p in ps)
        print(f"  os {n} Ovos que saíram são os {n} que entraram (uma rotação): {rot}")
        print("RESULTADO:", "ok" if ok else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if ok else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
