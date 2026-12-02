# Pendências para fechar as até 4 janelas do DS (2/12/2026)

O que já está feito e provado: [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds) e a seção 13 do [plano](plano-ate-4-janelas-ds-2026-12-01.md).
Os saves que o usuário prepara estão no [roteiro](roteiro-saves-ate-4-janelas-ds-2026-12-02.md). Este documento lista **só o que falta**, com quem faz e como se prova que fechou.

## Já provado com jogos de verdade (para não repetir)

Union Room de 2, 3 e 4 janelas nas duas gerações; troca de duas com as outras no grupo (no mundo e dentro da sala); batalha da geração 4 entre duas com as outras na sala;
Spin Trade de 3; Multi Battle de 4 do Coliseu; Link Pokéathlon de 2; queda e entrada de uma janela no meio da sessão e no meio de uma troca; o Entralink abre nas 4 janelas da geração 5.
Suítes: `dsgroup_test` 31, `engine_test` 975, `input_test` 391, `frontend_test` 307, `dslink_test` 124, `launcher-ui-test` 189; 15 de 15 mutantes `dsgroup-*` pegos; Linux (WSL) com ASan, UBSan e LSan limpos.

## Depende do usuário

| # | Pendência | O que fazer | Prova de pronto |
| --- | --- | --- | --- |
| U1 | **Poffin** e **concursos** (Hearthome City) | os saves do bloco 4 do roteiro: Diamond, Pearl e Platinum nos perfis 3 (Poffin House, de frente para o fogão, com Poffin Case e 4 bagas ou mais) e 4 (Contest Hall, de frente para a recepção) | cada recurso com 2 e 3 janelas, ou o registro "sem multijogador local" com a tela como prova |
| U2 | **Spin Trade de 4** | um 4º Ovo, de origem diferente dos três, num 4º save de Platinum, HeartGold ou SoulSilver (não há perfil livre: ou o perfil 3 do HeartGold deixa de ser o do Pokéathlon, ou um jogo é apagado e refeito) | `spin_n.py` com 4 janelas: os 4 Ovos giram, cada um para outra janela |
| U3 | **Link Pokéathlon de 3 e 4** | mais saves diante do balcão do **Link** Pokéathlon (não o da admissão): por exemplo HeartGold e SoulSilver em outro perfil, ou o Diamond/Pearl não servem (é do HGSS) | o grupo de 3 e de 4 se forma e todos chegam à escolha de Pokémon do percurso |
| U4 | Geração 5 na Union Room, **opcional** | devolver o Black 2 e o White 2 ao balcão da Union Room num perfil novo (ex.: perfil 3, copiando o perfil 1 e andando até o balcão), porque os de perfil 1 foram movidos ao ar livre. Sem isso os pilotos de par usam White × White | `run_g5bat_all.py` volta a passar com Black 2 |
| U5 | Poké Transfer, **opcional** | um perfil do White 2 de volta ao Laboratório do Poké Transfer (o perfil 1 saiu de lá) | a regressão do Poké Transfer com o White 2 |
| U6 | **Autorizar pacotes no WSL** | `sudo apt install xserver-xephyr python3-xlib libsdl2-dev pkg-config` (o `e2e-link` do Linux precisa deles) | N1 abaixo |

## Depende de trabalho nosso (não precisa de save novo)

| # | Pendência | Como fechar | Prova de pronto |
| --- | --- | --- | --- |
| N1 | **`e2e-link` no Linux** com 3 e 4 janelas | depois de U6: estender `common/tests/e2e_link.py` (hoje 2 janelas sob Xephyr) e rodar no WSL | as 3 e 4 janelas mostram "connected to ..." e fechar uma volta às outras ao estado certo |
| N2 | **Xtransceiver local** (C-Gear > WIRELESS > XTRANSCEIVER) não acha o par nem com 2 janelas | o jogo lê o beacon e decide não conectar (a regra que o casa com o Friend Roster não aparece nos dados: ver [plano-infravermelho-gen5-2026-11-26.md](plano-infravermelho-gen5-2026-11-26.md)). Caminhos: (a) oráculo, com duas instâncias do melonDS e o mesmo par de saves, só para saber se o par deveria se achar (o melonDS é só referência, sem copiar código); (b) rastrear no ARM9 as leituras do anel de recepção depois de cada beacon e ver qual comparação falha | as duas janelas se acham; depois 3 e 4 |
| N3 | **Entralink: visita entre jogadores** e **Funfest Missions** | com as 4 janelas ao ar livre (Black 2 e White 2, já provadas até "warped to the Entralink!"): um anfitrião e 1 a 3 visitantes; abrir uma missão | telas e o que a missão grava |
| N4 | **Geração 5, formatos de batalha** | o piloto escolhe o formato (`G5FORMATO`), mas a seleção de Pokémon só entra um; corrigir a seleção (Double 2, Triple 3, Rotation 3) e provar cada formato com 2 janelas | FIGHT nas duas para Double, Triple e Rotation |
| N5 | **Geração 5, "Battles for four"** e **Spin/Draw** da Union Room | 4 janelas (4 perfis do White, cópias do save do balcão, ou 4 jogos se U4 sair) | FIGHT nas 4; Spin e Draw com 2 e mais janelas |
| N6 | **Geração 4, extras da Union Room com 3 e 4 janelas** | bate-papo (Easy Chat), mistura de recordes e desenho entre duas com as outras na sala (greet, draw e records de `f76_union.py` hoje só com 2) | as telas do par mostram o resultado e as outras seguem na sala |
| N7 | **Roteiro manual com janelas reais** no Windows | rodar o `SHOW=1` (janelas de vídeo) com 3 e 4 jogos, olhar a fluidez e o aviso de CPU | anotação do que o usuário vê |
| N8 | **Launcher: ver a seção "Jogar em grupo" desenhada** | `make launcher-ui-shots` e olhar a captura (hoje só a lógica tem teste) | a captura nos dois idiomas |
| N9 | Ciclos sintéticos **TM-MP3 e TM-OVL** do chip (pai e 3 filhos) | testes no `engine_test`; opcional, porque os jogos reais com 3 e 4 janelas já exercitam esse caminho | os testes passam e os mutantes são pegos |
| N10 | **Mutação completa do `nds`** e `make test` de todos os sistemas | `common/scripts/mutation-check.py nds` (e `gb`, `gbc` e `gba` se o código comum mudou) antes do push | nenhum mutante escapa nem é recusado |

## Fora do escopo (decisão D2)

Teto de 5 janelas (Union Room e Spin Trade de 5): a constante tem nome, mas 5 não é validado.

## Como fechar

A ordem que mais reduz risco: N10 (garantir que nada quebrou), U1 e U2 (dão resultado sem trabalho de engenharia), N6 e N3 (usam os saves de hoje), N4 e N5 (formatos da geração 5),
U6 e N1 (Linux), N2 (o mais incerto, por último). Quando U1 a U3 chegarem, o piloto de cada cena sai de `grupo_sessao.py`, que já explora uma cena uma instrução por vez.
