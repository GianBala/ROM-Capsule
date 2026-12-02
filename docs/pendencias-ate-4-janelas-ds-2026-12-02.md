# Pendências para fechar as até 4 janelas do DS (2/12/2026)

O que já está feito e provado: [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds) e a seção 13 do [plano](plano-ate-4-janelas-ds-2026-12-01.md).
Os saves que o usuário prepara estão no [roteiro](roteiro-saves-ate-4-janelas-ds-2026-12-02.md). Este documento lista **só o que falta**, com quem faz e como se prova que fechou.

## Já provado com jogos de verdade (para não repetir)

Union Room de 2, 3 e 4 janelas nas duas gerações; troca de duas com as outras no grupo (no mundo e dentro da sala); na geração 4, com as outras duas na sala: batalha, **Greet, Draw (o traço de um aparece na lousa do outro) e Records**;
Spin Trade de 3; Multi Battle de 4 do Coliseu; Link Pokéathlon de 2; queda e entrada de uma janela no meio da sessão e no meio de uma troca; o Entralink abre nas 4 janelas da geração 5;
**geração 5, Union Room: Double, Triple e Rotation Battle** (2, 3 e 3 Pokémon por lado, FIGHT e um turno), além do Single.
Suítes: `dsgroup_test` 31 (agora com o pid no nome da pasta, para rodar várias ao mesmo tempo), `engine_test` 975, `input_test` 391, `frontend_test` 307, `dslink_test` 124, `launcher-ui-test` 189; 15 de 15 mutantes `dsgroup-*` pegos; Linux (WSL) com ASan, UBSan e LSan limpos.
Launcher: a seção "Jogar em grupo" foi vista desenhada (captura `21-jogar-em-grupo.png` do `make launcher-ui-shots`).

## Depende do usuário

| # | Pendência | O que fazer | Prova de pronto |
| --- | --- | --- | --- |
| U1 | **Poffin** e **concursos** (Hearthome City) | os saves do bloco 4 do roteiro: Diamond, Pearl e Platinum nos perfis 3 (Poffin House, de frente para o fogão, com Poffin Case e 4 bagas ou mais) e 4 (Contest Hall, de frente para a recepção) | cada recurso com 2 e 3 janelas, ou o registro "sem multijogador local" com a tela como prova |
| U2 | **Spin Trade de 4** | um 4º Ovo, de origem diferente dos três, num 4º save de Platinum, HeartGold ou SoulSilver (não há perfil livre: ou o perfil 3 do HeartGold deixa de ser o do Pokéathlon, ou um jogo é apagado e refeito) | `spin_n.py` com 4 janelas: os 4 Ovos giram, cada um para outra janela |
| U3 | **Link Pokéathlon de 3 e 4** | mais saves diante do balcão do **Link** Pokéathlon (não o da admissão), por exemplo HeartGold e SoulSilver em outro perfil | o grupo de 3 e de 4 se forma e todos chegam à escolha de Pokémon do percurso |
| U4 | **Tutorial do Entralink**, nos saves de Black 2 e White 2 | em cada save (o perfil que for usar), abrir C-Gear > WIRELESS > ENTRALINK, falar com o Entree e **aceitar uma missão**, até o fim das explicações, e salvar. Sem isso cada janela repete o tutorial ("First, talk to the Entree and accept a mission") e a visita entre jogadores e os Funfest não começam | N3 abaixo |
| U5 | Geração 5 na Union Room, **opcional** | devolver o Black 2 e o White 2 ao balcão da Union Room num perfil novo (ex.: perfil 3, copiando o perfil 1 e andando até o balcão), porque os de perfil 1 foram movidos ao ar livre. Sem isso os pilotos de par usam White × White | `run_g5bat_all.py` volta a passar com Black 2 |
| U6 | Poké Transfer, **opcional** | um perfil do White 2 de volta ao Laboratório do Poké Transfer (o perfil 1 saiu de lá) | a regressão do Poké Transfer com o White 2 |
| U7 | **Autorizar pacotes no WSL** | `sudo apt install xserver-xephyr python3-xlib libsdl2-dev pkg-config` (o `e2e-link` do Linux precisa deles) | N1 abaixo |

## Depende de trabalho nosso

| # | Pendência | Estado e como fechar | Prova de pronto |
| --- | --- | --- | --- |
| N10 | **Mutação completa do `nds`** e `make test` de todos os sistemas | **rodando em 4 fatias** (`MUT_SHARD`). A primeira tentativa falhou na base porque o `dsgroup_test` usava só os segundos no nome da pasta e as fatias começavam juntas (corrigido com o pid). `common/scripts/mutation-check.py nds`; nenhum mutante deve escapar nem ser recusado (as mudanças em `main.c`, `wifi_ar.c` e `cart.c` podem ter deixado mutantes antigos desatualizados) | as 4 fatias terminam com 0 escapados e 0 recusados |
| N1 | **`e2e-link` no Linux** com 3 e 4 janelas | depois de U7: estender `common/tests/e2e_link.py` (hoje 2 janelas sob Xephyr) e rodar no WSL | as 3 e 4 janelas mostram "connected to ..." e fechar uma volta às outras ao estado certo |
| N2 | **Xtransceiver local** (C-Gear > WIRELESS > XTRANSCEIVER) não acha o par nem com 2 janelas | o jogo lê o beacon e decide não conectar (a regra que o casa com o Friend Roster não aparece nos dados: ver [plano-infravermelho-gen5-2026-11-26.md](plano-infravermelho-gen5-2026-11-26.md)). Caminhos: (a) oráculo, com duas instâncias do melonDS e o mesmo par de saves, só para saber se o par deveria se achar (o melonDS é só referência, sem copiar código); (b) rastrear no ARM9 as leituras do anel de recepção depois de cada beacon e ver qual comparação falha | as duas janelas se acham; depois 3 e 4 |
| N3 | **Entralink: visita entre jogadores** e **Funfest Missions** | as 4 janelas entram no Entralink e o Entree abre o tutorial da primeira vez; falta o que vem depois dele (depende de U4): um anfitrião e 1 a 3 visitantes, aceitar e rodar uma missão | telas e o que a missão grava |
| N4 | **Geração 5, desistência nos formatos com vários Pokémon** | Double, Triple e Rotation chegam ao FIGHT e rodam um turno (o piloto agora entra cada Pokémon com "tocar no slot e em ENTER"); só a sequência RUN > YES do piloto não volta à arena nesses formatos (no Rotation voltou) | `run_g5bat_all.py` com `desistiu` verdadeiro em Double e Triple |
| N5 | **Geração 5, "Battles for four"**, **Spin** e **Draw** | as 4 janelas de White (perfis 1 a 4, cópias do save do balcão) formam o grupo e se enxergam; falta o fluxo "Battles for four" (o líder contata um, escolhe, os outros se juntam falando com um membro, como no Spin Trade). As janelas paradas também iniciam contatos sozinhas se receberem A: o piloto precisa dar A só a quem deve | FIGHT nas 4; Spin e Draw com 2 e mais janelas |
| N6 | **Geração 4, bate-papo (Easy Chat)** da Union Room com 3 e 4 janelas | Greet, Draw e Records já passam com 4 janelas; falta o bate-papo: escolher palavras no Easy Chat e ver a mensagem no registro das outras | a mensagem aparece nas outras janelas |
| N7 | **Roteiro manual com janelas reais** no Windows | rodar o `SHOW=1` (janelas de vídeo) com 3 e 4 jogos, olhar a fluidez e o aviso de CPU | anotação do que o usuário vê |
| N9 | Ciclos sintéticos **TM-MP3 e TM-OVL** do chip (pai e 3 filhos) | testes no `engine_test`; opcional, porque os jogos reais com 3 e 4 janelas já exercitam esse caminho | os testes passam e os mutantes são pegos |

## Fora do escopo (decisão D2)

Teto de 5 janelas (Union Room e Spin Trade de 5): a constante tem nome, mas 5 não é validado.

## Como fechar

A ordem que mais reduz risco: N10 (garantir que nada quebrou; está rodando), U1, U2 e U4 (dão resultado sem trabalho de engenharia), N5 e N6, N3 (depois de U4), U7 e N1 (Linux), N2 (o mais incerto, por último).
Quando U1 a U3 chegarem, o piloto de cada cena sai de `grupo_sessao.py`, que explora uma cena uma instrução por vez (`rot entrar`, `persegue`, `persegue5`, `aceita`, `drag`).
