# Pendências para fechar as até 4 janelas do DS (2/12/2026)

O que já está feito e provado: [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds) e a seção 13 do [plano](plano-ate-4-janelas-ds-2026-12-01.md).
Os saves que o usuário prepara estão no [roteiro](roteiro-saves-ate-4-janelas-ds-2026-12-02.md). Este documento lista **só o que falta**, com quem faz e como se prova que fechou.

## Já provado com jogos de verdade (para não repetir)

Union Room de 2, 3 e 4 janelas nas duas gerações (na geração 5, também o **Battles for four completo**: grupo de 4, as 4 marcas, escolha de Pokémon, FIGHT, a luta completa até um lado vencer, `multi5_n.py`; e o **Draw** entre duas com outras duas na sala, `draw5_n.py`); na geração 4, o **Poffin em grupo** e o **Super Contest ligado** de Hearthome City com 2, 3 e 4 janelas, o concurso até o fim (`hearthome_n.py`); troca de duas com as outras no grupo (no mundo e dentro da sala); na geração 4, com as outras duas na sala: batalha, **Greet, Draw, Records e bate-papo (Easy Chat)**;
Spin Trade de 3; Multi Battle de 4 do Coliseu; ciclo do chip com pai e 3 filhos e 4 emissores sobrepostos (sintético); Link Pokéathlon de 2; queda e entrada de uma janela no meio da sessão e no meio de uma troca; o Entralink abre nas 4 janelas da geração 5 e o tutorial com a primeira missão se faz por piloto;
**geração 5, Union Room: Single, Double, Triple e Rotation Battle**, cada um até o turno e a desistência.
**Linux real:** o `e2e-link` de 2 janelas e o novo `e2e-link-grupo` com 3 e 4 janelas passam (HeartGold, SDL sob Xephyr).
**Mutação completa do `nds`: 495 mutantes, 490 pegos, 0 escaparam** (5 recusados foram atualizados e reexecutados: pegos).
Suítes: `dsgroup_test` 31 (com o pid no nome da pasta, para rodar várias ao mesmo tempo), `engine_test` 979, `input_test` 391, `frontend_test` 307, `dslink_test` 124, `launcher-ui-test` 189; 15 de 15 mutantes `dsgroup-*` pegos; Linux (WSL) com ASan, UBSan e LSan limpos.
Launcher: a seção "Jogar em grupo" foi vista desenhada (captura `21-jogar-em-grupo.png` do `make launcher-ui-shots`).

## Depende do usuário

| # | Pendência | O que fazer | Prova de pronto |
| --- | --- | --- | --- |
| U1 | **Poffin** e **concursos** (Hearthome City) | **FECHADO em 4/12/2026:** os saves foram entregues (Diamond, Pearl e Platinum nos perfis 3 e 4) e **os dois recursos têm multijogador local**: o Poffin em grupo (IN A GROUP) e o Super Contest ligado, ambos com 2, 3 e 4 janelas (a 4ª é um 2º Platinum), `hearthome_n.py` (ver [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds)). O concurso foi jogado **até o fim** (Visual, Dance, Acting, resultados e a volta ao salão) | feito |
| U2 | **Spin Trade de 4** | um 4º Ovo, de origem diferente dos três, num 4º save de Platinum, HeartGold ou SoulSilver (não há perfil livre: ou o perfil 3 do HeartGold deixa de ser o do Pokéathlon, ou um jogo é apagado e refeito) | `spin_n.py` com 4 janelas: os 4 Ovos giram, cada um para outra janela |
| U3 | **Link Pokéathlon de 3 e 4** | mais saves diante do balcão do **Link** Pokéathlon (não o da admissão), por exemplo HeartGold e SoulSilver em outro perfil | o grupo de 3 e de 4 se forma e todos chegam à escolha de Pokémon do percurso |
| U4 | **Primeira missão do Entralink**, nos saves de Black 2 e White 2 | em cada save: C-Gear > WIRELESS > ENTRALINK, deixar o tutorial passar (A várias vezes), subir até a **árvore no alto da fonte** (o Entree; o careca ao lado só repete o tutorial), ACCEPT A FUNFEST MISSION, "The First Berry Search!", BEGIN A MISSION, YES, e salvar | N3 abaixo: com as missões liberadas, um anfitrião e visitantes |
| U5 | Geração 5 na Union Room, **opcional** | devolver o Black 2 e o White 2 ao balcão da Union Room num perfil novo (ex.: perfil 3, copiando o perfil 1 e andando até o balcão), porque os de perfil 1 foram movidos ao ar livre. Sem isso os pilotos de par usam White × White | `run_g5bat_all.py` volta a passar com Black 2 |
| U6 | Poké Transfer, **opcional** | um perfil do White 2 de volta ao Laboratório do Poké Transfer (o perfil 1 saiu de lá) | a regressão do Poké Transfer com o White 2 |
| U7 | **Roteiro manual com janelas reais** (Windows, com o launcher) | abrir o launcher, escolher 3 jogos de geração 4 em "Jogar em grupo" e jogar; olhar: (a) o título de cada janela diz "connected to ..." com os nomes; (b) a fluidez e o aviso de CPU se o PC tiver poucos núcleos; (c) entrar todos na Union Room e se ver; (d) fechar uma janela e ver as outras seguirem; (e) abrir uma 4ª janela com a sala em uso; (f) a 5ª recebe "Grupo cheio (4 janelas)" | anotar o que viu (e o que travou) |
| U8 | **Spin da geração 5** (Union Room) | um save de White ou Black (ou de Black 2 e White 2) com **um Ovo** no grupo, diante da atendente da Union Room, em pelo menos 2 perfis (de origem diferente); fabricar o Ovo editando o save eu não faço: exigiria refazer as somas de verificação do formato da geração 5 e um erro corrompe o save | `spin5_n.py` com 2 a 4 janelas: os Ovos giram, cada um para outra janela |

(O pacote do WSL para o `e2e-link` do Linux já foi instalado: `xserver-xephyr python3-xlib libsdl2-dev pkg-config xvfb`.)

## Depende de trabalho nosso

| # | Pendência | Estado e como fechar | Prova de pronto |
| --- | --- | --- | --- |
| N10 | **Mutação completa do `nds`** | **FECHADO em 2/12/2026:** 4 fatias (`MUT_SHARD`), 495 mutantes, **490 pegos e 0 escaparam**; 5 foram recusados (o texto mudou com a refatoração do `wifi_ar.c` para o grupo), atualizados e reexecutados: todos pegos. As 5 suítes do DS passam (input 391, frontend 307, engine 975, dslink 124, dsgroup 31). `make test` dos outros sistemas não foi refeito (o código comum não mudou; o 3DS tem mudanças do usuário no `pica.c`) | feito |
| N2 | **Xtransceiver local** (C-Gear > WIRELESS > XTRANSCEIVER) não acha o par nem com 2 janelas | o jogo lê o beacon e decide não conectar (a regra que o casa com o Friend Roster não aparece nos dados: ver [plano-infravermelho-gen5-2026-11-26.md](plano-infravermelho-gen5-2026-11-26.md)); reconfirmado em 2/12 com 2 White 2 e em 4/12 com Black 2 × White 2 (treinadores diferentes, amigos registrados pelo IR): o MAC dos quadros de IR é igual ao dos beacons (descartado) e nenhum ID de 32 bits passou por r0 ou r1 em 6 milhões de instruções do ARM9 (ver o plano do infravermelho). Caminhos: (a) oráculo, com duas instâncias do melonDS e o mesmo par de saves, só para saber se o par deveria se achar (o melonDS é só referência, sem copiar código; exige compilar o melonDS); (b) rastrear no ARM9 as leituras do anel de recepção depois de cada beacon e ver qual comparação falha | as duas janelas se acham; depois 3 e 4 |
| N3 | **Entralink: visita entre jogadores** e **Funfest Missions em grupo** | o tutorial e a primeira missão passam por piloto; a missão se joga no mundo (fora do Entralink: achar 5 frutas em 3 minutos) e a participação em grupo não foi provada. Depois de U4: um anfitrião e 1 a 3 visitantes | telas e o que a missão grava |
| N5 | **Geração 5: Spin e outras ordens das 4 marcas** (a arena do "Battles for four" está **FECHADA em 3/12/2026**: `multi5_n.py`, 335 s sem janela, 4 janelas de White até o fim da luta, com dano; o **Draw** está **FECHADO em 4/12/2026**: `draw5_n.py`, 80 s) | o menu do contato da geração 5 tem Greet, Battle, Trade, Draw, **Spin** e Cancel; só a janela que inicia mexe no menu (as outras aceitam com A). O Spin pede um Ovo e os saves de White não têm (ver U8). As outras ordens das 4 marcas pedem um caminho novo para cada ordem (os pontos de partida dos avatares diferem), e só uma ordem foi provada | Spin com Ovos (U8); uma segunda ordem das 4 marcas, com o mesmo resultado |
| N9 | Ciclos sintéticos **TM-MP3 e TM-OVL** do chip (pai e 3 filhos) | **FECHADO em 2/12/2026:** `trio_test` no `engine_test` (100 rodadas, pai com 3 filhos, com faltas em ciclo e determinismo) e o caso de 4 emissores sobrepostos no `fila_tests`; `engine_test` 979; 2 mutantes novos pegos | feito |

## Fora do escopo (decisão D2)

Teto de 5 janelas (Union Room e Spin Trade de 5): a constante tem nome, mas 5 não é validado.

## Como fechar

A ordem que mais reduz risco: U2 e U4 (dão resultado sem trabalho de engenharia), U7 (olho humano), N5 e N3 (depois de U4), N2 (o mais incerto, por último).
Quando U2 e U3 chegarem, o piloto de cada cena sai de `grupo_sessao.py`, que explora uma cena uma instrução por vez (`rot entrar`, `persegue`, `persegue5`, `aceita`, `drag`).
