"""F3.4 do plano da conexão: o HP dos dois lados de uma batalha lido da MEMÓRIA pela `dump` do modo remoto (não pela imagem).
Uso: hp_dump.py PASTA_DA_SESSAO HP_A HP_B      a sessão (ir_par.py ... battle com IR_FICA=1) está no comando de luta ("What will ... do?");
     HP_A e HP_B são os HP cheios (= máximo) do Pokémon da frente de cada lado, como a tela mostra (ex.: 171 152).
Faz a memória principal (4 MiB, ARM9) dos dois lados antes e depois do primeiro turno (FIGHT e o primeiro golpe nos dois lados) e procura, nos quatro despejos, os pares (HP, HP máximo) em
meias-palavras seguidas: o do Pokémon de A está na memória de A (o dele) e na de B (o do adversário), e o de B idem. Depois do turno, as duas cópias de cada Pokémon têm de mostrar o MESMO HP."""
import os, sys, struct
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D)
import numpy as np
from lv import Live

pasta, hpa, hpb = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); turnos = 1   # só o primeiro turno: o critério parte de (HP, HP) = cheio
L = Live(pasta); tmp = os.path.join(pasta, "ram").replace("\\", "/"); os.makedirs(tmp, exist_ok=True)

REANALISA = bool(os.environ.get("HP_REANALISA"))   # HP_REANALISA=1: só refaz a conta com os despejos que a rodada anterior deixou em PASTA/ram (sem mexer nos jogos)
def despeja(tag):
    if not REANALISA:
        for who in "ab": L.dump(who, 9, 0x02000000, 0x400000, f"{tmp}/{who}_{tag}.bin")
    return {who: np.fromfile(f"{tmp}/{who}_{tag}.bin", dtype="<u2") for who in "ab"}

def acha(mem, hp):                                     # posições (em meias-palavras) com (hp, hp) em seguida: antes do golpe, HP = HP máximo
    return np.flatnonzero((mem[:-1] == hp) & (mem[1:] == hp))

import g5
antes = despeja("0")
cand = {}
for nome, hp in (("A", hpa), ("B", hpb)):
    for who in "ab":
        cand[(nome, who)] = acha(antes[who], hp)
        print(f"antes: (HP, HP máximo) = ({hp}, {hp}) do Pokémon de {nome} na memória de {who.upper()}: {len(cand[(nome, who)])} posições")
resultado = {}
for t in range(1, turnos + 1):
    if not REANALISA:
        L.key("ab", "a", 4); L.run(60); L.key("ab", "a", 4); L.run(60)       # FIGHT e o primeiro golpe
        for _ in range(150):                                                   # passa os textos e as animações até os dois voltarem ao comando de luta
            a, b = L.shot()
            if g5.luta(a) and g5.luta(b): break
            L.key("ab", "a", 4); L.run(40)
        L.run(120)
    dep = despeja(str(t))
    ok = True
    for nome, hp in (("A", hpa), ("B", hpb)):
        # a estrutura do Pokémon guarda (HP máximo, HP) em meias-palavras seguidas: o par depois do golpe, nas posições achadas antes (as duas memórias têm o seu e o do adversário)
        pa = sorted((int(dep["a"][p]), int(dep["a"][p + 1])) for p in cand[(nome, "a")]); pb = sorted((int(dep["b"][p]), int(dep["b"][p + 1])) for p in cand[(nome, "b")])
        mud_a = [x for x in pa if x != (hp, hp)]; mud_b = [x for x in pb if x != (hp, hp)]
        print(f"turno {t}: Pokémon de {nome} (cheio {hp}): na memória de A {mud_a}, na de B {mud_b}")
        resultado[(t, nome)] = (mud_a, mud_b)
        if mud_a != mud_b or pa != pb: ok = False      # as duas memórias têm de mostrar exatamente os mesmos pares, mudaram ou não
    houve = any(resultado[(t, n)][0] for n in "AB")   # e pelo menos um dos dois levou dano (senão o turno não provou nada)
    print(f"turno {t}: a memória de A e a de B concordam com o HP depois do golpe: {ok}; houve dano em algum Pokémon: {houve}", flush=True)
