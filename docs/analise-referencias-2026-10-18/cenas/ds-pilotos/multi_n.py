"""TJ-COL-4 do plano de até 4 janelas: o Multi Battle do Coliseu da geração 4 (4 jogadores, 2 contra 2) com 4 janelas ligadas pelo grupo. Ferramenta de TESTE, código nosso; os saves são sempre CÓPIAS.

Uso: multi_n.py PASTA [SAVE_DIAMOND SAVE_PEARL SAVE_HEARTGOLD SAVE_SOULSILVER]
Os saves padrão são os do roteiro (build/tmp/saves-roteiro/diamond-p2.sav, pearl-p2.sav, heartgold-p4.sav, soulsilver-p4.sav): Diamond e Pearl no perfil 2 e HeartGold e SoulSilver no perfil 4,
os quatro de frente para a recepcionista do Coliseu, com 3 Pokémon ou mais. O roteiro foi achado com a sessão (grupo_sessao.py) e é determinístico (relógio e saves fixos):
  o Diamond fala com a recepcionista e vira o líder do Multi Battle (BATTLES FOR FOUR > MULTI BATTLE, salva o jogo, BECOME LEADER); o Pearl, o HeartGold e o SoulSilver escolhem
  MULTI BATTLE e JOIN GROUP, o líder aceita cada um ("Let X join your group?") e confirma o grupo de 4 ("Is this group OK?");
  os quatro andam até as marcas da arena (arena_n.ir, pela imagem: Diamond em cima à esquerda, Pearl embaixo à esquerda, HeartGold em cima à direita, SoulSilver embaixo à direita),
  cada uma escolhe 3 Pokémon (o Diamond não pode escolher o Ovo: entra com o 1º, o 3º e o 4º da lista), confirmam, e os quatro chegam ao menu FIGHT.
  Os quatro escolhem FIGHT, o primeiro golpe e o primeiro alvo (um turno); o piloto confere que o turno rodou e o menu FIGHT voltou nas quatro; o Diamond desiste (RUN) e as quatro voltam à arena.
Confere: (1) o menu FIGHT apareceu nas 4; (2) um turno rodou nas 4 e depois a luta terminou (desistência) e as 4 voltaram à arena; (3) cada janela tem as outras 3 no grupo (peers) e o chip não perdeu quadro (rxq_perdidos).
Saída: PASTA/arena.png, PASTA/fight.png, PASTA/final.png e uma linha por janela; o código de saída é 0 se tudo passou."""
import sys, os, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import dspaths
import grupo_ds as gd
import arena_n as an
import g4
R = dspaths.REPO
RESERVA = f"{R}/build/tmp/saves-roteiro"
JOGOS = ["Diamond", "Pearl", "HeartGold", "SoulSilver"]
PERFIS = [2, 2, 4, 4]
HG = {2, 3}                       # as janelas da família HGSS (menu do Coliseu na tela de toque)


def main(a):
    pasta = a[0]
    saves = a[1:5] if len(a) >= 5 else [f"{RESERVA}/diamond-p2.sav", f"{RESERVA}/pearl-p2.sav", f"{RESERVA}/heartgold-p4.sav", f"{RESERVA}/soulsilver-p4.sav"]
    t0 = time.time()
    G = gd.Grupo(pasta, JOGOS, perfis=PERFIS, sav_de={i: s for i, s in enumerate(saves)})
    try:
        def K(i, b, r): G.key(i, b, 4); G.run(r)
        t, _ = gd.drive(G, [g4.entrar(j) for j in JOGOS])
        print(f"no mundo ({t} quadros)", flush=True)
        # o líder (Diamond): recepcionista, MULTI BATTLE, salvar, "decide o líder", menu JOIN GROUP / BECOME LEADER
        K(0, "a", 150); K(0, "a", 150); K(0, "a", 200)
        for _ in range(3): K(0, "down", 15)
        K(0, "a", 250); K(0, "a", 600); K(0, "a", 900); K(0, "a", 250)
        # os outros três chegam ao mesmo ponto
        for i in (1, 2, 3):
            K(i, "a", 150); K(i, "a", 150); K(i, "a", 200)
            for _ in range(3): K(i, "down", 15)
            K(i, "a", 250); K(i, "a", 600); K(i, "a", 900); K(i, "a", 250)
        for i in (2, 3): K(i, "a", 200)
        for i in (2, 3): K(i, "down", 15); K(i, "a", 300)          # HeartGold e SoulSilver: BATTLES FOR FOUR
        K(0, "down", 15); K(0, "a", 300)                           # BECOME LEADER
        for i in (0, 1, 2, 3): K(i, "a", 300)                      # o líder inicia o sem fio; os outros entram (JOIN GROUP / JOIN A MULTI BATTLE)
        K(1, "a", 300); K(2, "a", 700); K(3, "a", 700)
        K(1, "a", 300); K(2, "a", 900); K(3, "a", 900); G.run(600)
        K(0, "a", 400)                                             # o líder aceita o Pearl
        for i in (2, 3): K(i, "a", 250); K(i, "a", 300)
        K(2, "a", 400); K(3, "a", 400); G.run(300)                 # HeartGold e SoulSilver procuram o líder
        K(2, "a", 400); K(0, "a", 400); K(3, "a", 400); K(0, "a", 600); G.run(300)   # entram, e o líder aceita cada um
        G.shot_all("grupo_de_4")
        K(0, "a", 700); G.run(500)                                 # "Is this group OK?" SIM: a arena
        ims = G.shot_all("arena")
        na_arena = [an.barras(im) != [] or g4.in_arena(im) for im in ims]
        print(f"as 4 janelas na arena: {na_arena}", flush=True)
        for i in range(4): G.key(i, "up", 60)
        G.run(90)
        for i, alvo in enumerate((("L", "T"), ("L", "B"), ("R", "T"), ("R", "B"))):
            ok = an.ir(G, i, alvo, 30)
            if not ok: alvo = (alvo[0], "T" if alvo[1] == "B" else "B"); ok = an.ir(G, i, alvo, 30)   # o companheiro ficou na marca dele: vai à outra
            print(f"  janela {i} ({JOGOS[i]}) na marca {alvo}: {ok}", flush=True)
        G.run(400)
        for i in range(4): K(i, "a", 200)                          # "Please choose the Pokémon to be entered" e a lista
        escolha = {0: [(), ("down",), ("up", "right")], 1: [(), ("down",), ("down",)], 2: [(), ("down",), ("down",)], 3: [(), ("down",), ("down",)]}
        for i in range(4):
            for mov in escolha[i]:
                for m in mov: K(i, m, 30)
                K(i, "a", 60); K(i, "a", 60)                        # abre o menu do Pokémon e ENTER
        G.shot_all("escolha")
        for i in range(4): K(i, "a", 100)                           # CONFIRM
        G.run(2100)
        ims = G.shot_all("fight")
        fight = [g4.fight_menu(im) for im in ims]
        for _ in range(12):                                         # pela rede a apresentação das equipes pode demorar mais
            if all(fight): break
            G.run(250); ims = G.shot_all("fight"); fight = [g4.fight_menu(im) for im in ims]
        print(f"o menu FIGHT apareceu nas 4: {fight}", flush=True)
        antes = [im.crop((0, 0, 256, 140)).copy() for im in ims]
        for i in range(4):                                          # um turno: FIGHT, o primeiro golpe e o primeiro alvo
            for _ in range(3): K(i, "a", 100)
        G.run(900)
        turno = False
        for rodada in range(40):                                    # as mensagens do turno, até o menu FIGHT voltar nas quatro
            ims = G.shot_all()
            if all(g4.fight_menu(im) for im in ims): turno = True; break
            for i in range(4): G.key(i, "a", 4)
            G.run(250)
        mudou = []
        for a0, im in zip(antes, ims):
            d = sum(abs(int(x) - int(y)) for x, y in zip(a0.convert("L").tobytes(), im.crop((0, 0, 256, 140)).convert("L").tobytes())) / (256 * 140)
            mudou.append(d > 1.5)
        print(f"o turno rodou e o menu FIGHT voltou nas 4: {turno} (a tela de cima mudou, informativo: {mudou})", flush=True)
        G.shot_all("turno")
        G.tap(0, 128, 176, 8); G.run(200)                           # RUN: desistir (o Diamond)
        for _ in range(4): K(0, "a", 200)
        voltou = [False] * 4
        for rodada in range(60):                                    # as quatro voltam à arena
            ims = G.shot_all()
            voltou = [g4.in_arena(im) and not g4.fight_menu(im) for im in ims]
            if all(voltou): break
            for i in range(4): G.key(i, "a", 4)
            G.run(250)
        ims = G.shot_all("final")
        voltou = [g4.in_arena(im) and not g4.fight_menu(im) for im in ims]
        ps = G.peers()
        for i, j in enumerate(JOGOS):
            print(f"  {j} perfil {PERFIS[i]}: FIGHT={fight[i]} voltou à arena={voltou[i]}; peers={ps[i][0]} (esperado 3) rxq_max={ps[i][1]} rxq_perdidos={ps[i][2]}")
        ok = all(fight) and turno and all(voltou) and all(p[0] == 3 and p[2] == 0 for p in ps)   # `mudou` é só informativo: o HP de um Pokémon muda pouco numa barra
        print("RESULTADO:", "ok" if ok else "FALHOU", f"({time.time() - t0:.0f} s)", flush=True)
        return 0 if ok else 1
    finally:
        G.quit()


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
