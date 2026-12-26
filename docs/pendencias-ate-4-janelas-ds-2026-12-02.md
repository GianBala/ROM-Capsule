# Pendências para fechar as até 4 janelas do DS (2/12/2026)

O que já está feito e provado: [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds) e a seção 13 do [plano](plano-ate-4-janelas-ds-2026-12-01.md).
Os saves que o usuário prepara estão no [roteiro](roteiro-saves-ate-4-janelas-ds-2026-12-02.md). Este documento lista **só o que falta**, com quem faz e como se prova que fechou.

## Já provado com jogos de verdade (para não repetir)

Union Room de 2, 3 e 4 janelas nas duas gerações (na geração 5, também o **Battles for four completo**: grupo de 4, as 4 marcas, escolha de Pokémon, FIGHT, a luta completa até um lado vencer, `multi5_n.py`; e o **Draw** entre duas com outras duas na sala, `draw5_n.py`); na geração 4, o **Poffin em grupo** e o **Super Contest ligado** de Hearthome City com 2, 3 e 4 janelas, o concurso até o fim (`hearthome_n.py`); troca de duas com as outras no grupo (no mundo e dentro da sala); na geração 4, com as outras duas na sala: batalha, **Greet, Draw, Records e bate-papo (Easy Chat)**;
Spin Trade de 3; Multi Battle de 4 do Coliseu; ciclo do chip com pai e 3 filhos e 4 emissores sobrepostos (sintético); Link Pokéathlon de 2; queda e entrada de uma janela no meio da sessão e no meio de uma troca; o Entralink abre nas 4 janelas da geração 5 e o tutorial com a primeira missão se faz por piloto; a **Funfest Mission em grupo de 2, 3 e 4 janelas** com treinadores diferentes (o anfitrião começa no Entree e as outras entram pelo Tag Log da C-Gear, `entralink_n.py`);
**geração 5, Union Room: Single, Double, Triple e Rotation Battle**, cada um até o turno e a desistência.
**Linux real:** o `e2e-link` de 2 janelas e o novo `e2e-link-grupo` com 3 e 4 janelas passam (HeartGold, SDL sob Xephyr).
**Mutação completa do `nds`: 495 mutantes, 490 pegos, 0 escaparam** (5 recusados foram atualizados e reexecutados: pegos).
Suítes: `dsgroup_test` 37 (com o pid no nome da pasta, para rodar várias ao mesmo tempo), `engine_test` 979, `input_test` 391, `frontend_test` 329, `dslink_test` 124, `launcher-ui-test` 236; 15 de 15 mutantes `dsgroup-*` pegos; Linux (WSL) com ASan, UBSan e LSan limpos.
Launcher: a seção "Jogar em grupo" foi vista desenhada (captura `21-jogar-em-grupo.png` do `make launcher-ui-shots`). Desde 6/12/2026 o painel foi repaginado e o grupo aceita o **mesmo jogo duas vezes, em perfis diferentes** (ver [launcher.md](launcher.md)): o teto de janelas por recurso deixa de ser o número de jogos diferentes (Spin Trade de 4, Poffin e concursos de 4 e Link Pokéathlon de 3 e 4 passam a poder ser abertos pelo launcher).

## Depende do usuário

| # | Pendência | O que fazer | Prova de pronto |
| --- | --- | --- | --- |
| U1 | **Poffin** e **concursos** (Hearthome City) | **FECHADO em 4/12/2026:** os saves foram entregues (Diamond, Pearl e Platinum nos perfis 3 e 4) e **os dois recursos têm multijogador local**: o Poffin em grupo (IN A GROUP) e o Super Contest ligado, ambos com 2, 3 e 4 janelas (a 4ª é um 2º Platinum), `hearthome_n.py` (ver [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds)). O concurso foi jogado **até o fim** (Visual, Dance, Acting, resultados e a volta ao salão) | feito |
| U2 | **Spin Trade de 4** | **FECHADO em 6/12/2026, com um save fabricado a pedido do usuário:** `cenas/save4_ovo.py` troca o PID e o treinador original do Ovo numa CÓPIA do save do Platinum (recifra o Pokémon e refaz o CRC do bloco geral; o jogo o aceitou); `ds-pilotos/spin_n.py PASTA --4` o usa numa 4ª janela (2º Platinum, perfil 3) e os **4 Ovos giram, cada um para outra janela** (uma rotação perfeita, `peers=3`, 0 quadros perdidos, 191 s) | feito |
| U3 | **Link Pokéathlon de 3 e 4** | **FECHADO em 6/12/2026, só com cópias dos saves do balcão:** `ds-pilotos/pokeathlon_n.py PASTA N` (N = 2, 3 ou 4; HeartGold e SoulSilver nos perfis 3 e 4) forma o grupo (um líder; os outros entram um de cada vez) e as 2, 3 e 4 janelas chegam à escolha de Pokémon do percurso Speed & Jump com `peers=N-1` e 0 perdas (192, 251 e 292 s). **7/12/2026, o percurso INTEIRO** (`EVENTO=1`): as 2, 3 e 4 janelas escolhem 3 Pokémon cada (arrastando), correm os eventos (Hurdle Dash, Lamp Jump, o 3º e o Relay Run), o placar final sai igual em todas (com 4: 198, 208, 201 e 208 pontos, e o do 1º evento, 146,1 / 147,1 / 154,1 / 161,9 s) e todas voltam ao salão com `peers=N-1` e 0 perdas (427, 484 e 497 s); 3 execuções do piloto de 3 janelas até a escolha repetiram o mesmo resultado, então a falha única antiga não se repete | feito |
| U4 | **Primeira missão do Entralink**, nos saves de Black 2 e White 2 | **FECHADO em 4/12/2026:** feito nos perfis 2 de Black 2 e White 2; com as missões liberadas o N3 foi investigado (abaixo) | feito |
| U5 | Geração 5 na Union Room, **opcional** | devolver o Black 2 e o White 2 ao balcão da Union Room num perfil novo (ex.: perfil 3, copiando o perfil 1 e andando até o balcão), porque os de perfil 1 foram movidos ao ar livre. Sem isso os pilotos de par usam White × White | `run_g5bat_all.py` volta a passar com Black 2 |
| U6 | Poké Transfer, **opcional** | um perfil do White 2 de volta ao Laboratório do Poké Transfer (o perfil 1 saiu de lá) | a regressão do Poké Transfer com o White 2 |
| U7 | **Roteiro manual com janelas reais** (Windows, com o launcher) | **FECHADO em 6/12/2026 pelo usuário:** correu bem no geral. O único incômodo, uma janela isolada que entra num grupo já formado conectava, caía e reconectava antes de valer, era um defeito real (a base de tempo "negativa" de quem entra tarde: `dslink_time` devolvia 0, a janela publicava o tempo 0 e todas travavam até o limite de 10 s), corrigido em `8a90d88` (teste novo e mutante `dslink-tempo-base-negativa`) | feito |
| U8 | **Spin da geração 5** (Union Room) | **FECHADO em 6/12/2026, com Ovos fabricados a pedido do usuário:** `cenas/save5_ovo.py` vira Ovo (com PID próprio) um membro da equipe numa CÓPIA do save do White e refaz o CRC do bloco da equipe, a entrada na tabela de somas, o CRC da tabela e a cópia de reserva (os dois layouts da geração 5 foram achados nos saves reais; sem atualizar a tabela e a reserva o jogo ignorava o Ovo: "You need an Egg"); `ds-pilotos/spin5_n.py PASTA N` passa com **2, 3 e 4 participantes** (175, 425 e 657 s): quem entra toca no ícone do Spin e fala com o líder, e cada Ovo vai para outra janela (rotação perfeita, `peers` 1, 3 e 3, 0 quadros perdidos) | feito |
| U9 | **Treinadores diferentes para a Funfest Mission de 3 e 4** | **FECHADO em 4/12/2026, sem saves novos:** a pedido do usuário, `cenas/save5_treinador.py` troca o nome e o ID de **cópias** do save e refaz as somas de verificação (bloco do treinador, tabela de somas e espelho); o jogo aceitou as cópias (Beatriz, Gabriel e Camilla) e o número de participantes chegou a 4 | feito |
| U10 | **Roteiro manual do 3DS e da aba Transferir** (Windows, com o launcher) | **ABERTO desde 25/12/2026.** O roteiro completo está em [Testes manuais do 3DS](#testes-manuais-do-3ds-u10), no fim deste documento | cada item marcado, ou a descrição do que falhou |

(O pacote do WSL para o `e2e-link` do Linux já foi instalado: `xserver-xephyr python3-xlib libsdl2-dev pkg-config xvfb`.)

## Depende de trabalho nosso

| # | Pendência | Estado e como fechar | Prova de pronto |
| --- | --- | --- | --- |
| N10 | **Mutação completa do `nds`** | **FECHADO em 2/12/2026:** 4 fatias (`MUT_SHARD`), 495 mutantes, **490 pegos e 0 escaparam**; 5 foram recusados (o texto mudou com a refatoração do `wifi_ar.c` para o grupo), atualizados e reexecutados: todos pegos. As 5 suítes do DS passam (input 391, frontend 307, engine 975, dslink 124, dsgroup 31). `make test` dos outros sistemas não foi refeito (o código comum não mudou; o 3DS tem mudanças do usuário no `pica.c`) | feito |
| N2 | **Xtransceiver local** (C-Gear > WIRELESS > XTRANSCEIVER) não acha o par nem com 2 janelas | **FECHADO em 7/12/2026: não era o motor, eram os saves de teste e o roteiro; com 2, 3 e 4 janelas o jogo acha os amigos, chama, conversa e joga o minijogo.** (1) Só quem CHAMA abre o Xtransceiver (a ajuda do jogo diz isso): a busca só escuta os beacons da C-Gear dos amigos e lista os que estão na **lista de amigos da DWC**; quem recebe fica no campo ou no menu Wireless e atende tocando no painel do Xtransceiver quando ele pisca com o nome de quem chama. Todos os testes anteriores (e o oráculo do melonDS) tinham as duas janelas buscando: ninguém transmite, por desenho. (2) Os saves de 26/11 tinham a lista da DWC (bloco 0x1AA00) VAZIA: o Friend Code pelo IR grava a lista na RAM, mas ela só vai para o save no salvamento completo (menu > SAVE), que nenhum teste fazia; o nome do amigo que aparecia vinha de outro bloco (0x23C00). (3) Para 3 e 4 janelas com cópias de um save, `cenas/save5_treinador.py` troca também a identidade da DWC (`troca_dwc`). (4) Com 4 apareceu um defeito real do chip, corrigido: o pedido de autenticação de quem atendia saía no preâmbulo do CMD do pai e se perdia ("Communication error"); o chip agora sente a portadora e respeita o NAV do CMD antes de mandar um quadro de LOC, de forma determinística (`wifi_mac.c`, `meio_ocupado_ate`, e `sys.c`; testes "acesso ao meio" do `engine_test` e os mutantes `chip-cca-*`, `chip-nav-*` e `chip-decisao-*`). Resta: dois atendimentos no MESMO quadro de vídeo colidem e o perdedor desiste (sem ACK nem repetição, aproximação V5 da ficha). Piloto: `ds-pilotos/xt_n.py PASTA N`. A investigação inteira está no [plano do infravermelho](plano-infravermelho-gen5-2026-11-26.md) | feito |
| N3 | **Entralink: visita entre jogadores** e **Funfest Missions em grupo** | **FECHADO em 4/12/2026** (a missão não foi jogada até o fim). O Entralink não mostra os outros jogadores (cada janela vê só o próprio personagem e o careca, que explica que se entra na missão de outro jogador **pelo Tag Log da C-Gear**): não há visita a provar. **Funfest Mission em grupo de 2, 3 e 4 janelas: PROVADA** (`entralink_n.py`, White 2 com treinadores diferentes: C-Gear > IR > FRIEND CODE registra cada uma no Friend Roster do anfitrião; o anfitrião começa uma missão no Entree; a barra do Tag Log das outras rola "FUNFEST MISSION!"; tocando, "Do you want to join ...?" e YES; o anfitrião e as que entraram mostram **Participants N**). O jogo só conta treinadores diferentes: com cópias do mesmo save o número fica em 2; as cópias com outro nome e ID saem de `cenas/save5_treinador.py`. Só o White 2 × White 2 foi usado (o Black 2 detecta o White 2 e o contrário não: ver N2) | feito |
| N5 | **Geração 5: Spin e outras ordens das 4 marcas** (a arena do "Battles for four" está **FECHADA em 3/12/2026**: `multi5_n.py`, 335 s sem janela, 4 janelas de White até o fim da luta, com dano; o **Draw** está **FECHADO em 4/12/2026**: `draw5_n.py`, 80 s) | o menu do contato da geração 5 tem Greet, Battle, Trade, Draw, **Spin** e Cancel; só a janela que inicia mexe no menu (as outras aceitam com A). O **Spin da geração 5 está FECHADO em 6/12/2026** (U8). **As outras ordens das 4 marcas estão FECHADAS em 7/12/2026:** `multi5_n.py` ganhou `TROCA13=1` (as janelas 1 e 3 trocam de marca) e `TROCA02=1` (a líder e a parceira trocam); as 3 ordens novas (`TROCA13`, `TROCA02` e as duas juntas) passaram, cada uma com as 4 janelas até o fim da luta, `peers=3` e 0 quadros perdidos (305 a 311 s sem janela). O que era preciso não era um caminho novo por ordem: os avatares partem de lugares fixos e a marca de cada janela só depende de quantas casas ela anda, então trocar quem vai para onde basta trocar os alvos da caminhada | (nada: as 4 ordens provadas, a original e as 3 novas) |
| N9 | Ciclos sintéticos **TM-MP3 e TM-OVL** do chip (pai e 3 filhos) | **FECHADO em 2/12/2026:** `trio_test` no `engine_test` (100 rodadas, pai com 3 filhos, com faltas em ciclo e determinismo) e o caso de 4 emissores sobrepostos no `fila_tests`; `engine_test` 979; 2 mutantes novos pegos | feito |

## Fora do escopo (decisão D2)

Teto de 5 janelas (Union Room e Spin Trade de 5): a constante tem nome, mas 5 não é validado.

## Como fechar

A ordem que mais reduz risco: U2 (dá resultado sem trabalho de engenharia), U7 (olho humano), N5, N2 (o mais incerto, por último).
Quando U2 e U3 chegarem, o piloto de cada cena sai de `grupo_sessao.py`, que explora uma cena uma instrução por vez (`rot entrar`, `persegue`, `persegue5`, `aceita`, `drag`).

## Testes manuais do 3DS (U10)

Tudo abaixo já passou sem janela, com saves de teste. Falta o que só o olho e as janelas de verdade mostram: o toque com o mouse, o som, a fluidez e os avisos na tela.
**Antes de começar:** use perfis novos ou cópias dos saves; duas janelas do **mesmo jogo** precisam de perfis diferentes; deixe "Data e hora" igual em todas (o amigo com o relógio adiantado aparece apagado); se algo falhar, anote o jogo, o perfil, a tela e a hora, e guarde o `.log` ao lado do save.

### A. Abrir as janelas

- [ ] **Jogar em grupo:** no launcher, na página de um jogo de 3DS, monte um grupo de 2 e outro de 4. As janelas abrem lado a lado, do mesmo tamanho, já com "Sem fio local" ligado.
- [ ] **Menu pelo controle:** num jogo de cada console, clique no analógico direito (R3): o menu abre e o jogo pausa; clique de novo e o jogo volta. Em Remapear controle, troque "Abrir menu" por outro botão e confira que o novo abre.
- [ ] **Jogo na frente:** com o navegador maximizado atrás do launcher, abra um jogo de 3DS e um de Game Boy. A janela do jogo tem de aparecer na frente do navegador, e o launcher se minimiza logo depois.
- [ ] **Tamanho da janela:** em "Configuração do jogo", escolha "Grande" e abra o jogo; depois "Último tamanho usado", mude o tamanho com o mouse, feche e abra de novo: a janela volta igual. Repita com a tela cheia (F11).
- [ ] **Som sem chiado:** com a build atualizada, ouça a música de um jogo de GBA, um de Game Boy Color e um de DS, de preferência com fone. O chiado de TV atrás da música deve ter sumido; no GBA resta um som levemente áspero, que é do próprio aparelho.
- [ ] **Turbo na taxa do monitor:** num jogo de cada console, ande por uma rota com o turbo a 2x e a 4x. O movimento tem de ser liso, sem trancos, e o som sem falhas; ligue e desligue o turbo várias vezes. Se tiver dois monitores de taxas diferentes, passe a janela de um para o outro com o jogo aberto.
- [ ] **G-Sync:** em janela e em tela cheia (F11), ande por uma rota a 1x: a câmera tem de deslizar sem trancos. O contador de atualizações do próprio monitor, se ele tiver, deve marcar perto de 60, e perto de 120 a 2x. Passe de tela cheia para janela e volte.
- [ ] **Launcher pelo controle:** sem tocar no mouse, escolha um jogo, troque o perfil (LT/RT), jogue (Start), feche o jogo e volte ao launcher; troque para Transferir (LB/RB), escolha dois Pokémon e leve-os (X). Com o jogo aberto, os botões não podem mexer no launcher.
- [ ] **Uma por uma:** abra dois jogos da mesma geração e ligue **Esc > Sem fio local** nas duas. O título de cada janela muda de "aguardando" para "conectado".
- [ ] **Desempenho com 4 janelas:** imagem e som sem engasgos. Se engasgar, tente Esc > Resolução 3D > Original (1x).
- [ ] **Fechar uma janela no meio de uma troca:** a outra mostra um aviso de erro por cima do jogo; ele fecha com A, B, START ou um toque, e o Pokémon continua no save.
- [ ] **L + R + START:** o jogo reinicia na mesma janela, sem fechá-la.

### B. Geração 6 (X, Y, Omega Ruby, Alpha Sapphire): PSS

- [ ] **Encontro:** na primeira vez, o outro jogador aparece em **Passersby** numa das janelas. Salve, feche e abra de novo: agora aparece em **Friends**.
- [ ] **Troca e batalha** pelo ícone do outro jogador; confira o Pokémon trocado nos dois saves.
- [ ] **X ou Y com Omega Ruby ou Alpha Sapphire:** uma troca e uma batalha.
- [ ] **Multi Battle** com 4 janelas.
- [ ] **O-Power, "Nice!" e mensagem (Shout-Out)** de uma janela para a outra.
- [ ] **Game Chat:** conecta e desliga sem erro. É mudo de propósito.
- [ ] **Infravermelho:** escolha Infrared nas duas janelas ao mesmo tempo.
- [ ] **Friend Safari** (X ou Y, em Kiloude City): há um safári com o nome do amigo.
- [ ] **StreetPass:** ative-o nas duas janelas. X e Y mostram as novidades no Holo Caster; Omega Ruby e Alpha Sapphire, no BuzzNav (com o PSS na internet, as notícias também chegam por ele). Fique **fora** de uma Secret Base.
- [ ] **Secret Bases:** a base de uma janela aparece no mapa da outra.
- [ ] **Secret Base por QR Code:** salve o QR Code da base (ele vai para a pasta `<save>-photos`) e, na outra janela, arraste a imagem quando o jogo abrir a câmera.
- [ ] **Battle Maison em dupla:** no salão, escolha a Multi Battle e jogar com outra pessoa, nas duas janelas ao mesmo tempo.
- [ ] **Pokémon-Amie** (X e Y): com as duas janelas ligadas, o Pokémon da outra vem visitar a sala.
- [ ] **Concurso em grupo** (Omega Ruby e Alpha Sapphire): fale com a recepcionista da **esquerda** no salão; uma janela é "Become a leader" e as outras, "Join a group". Precisa do Contest Pass.

### C. Geração 7 (Sun, Moon, Ultra Sun, Ultra Moon): Festival Plaza

- [ ] **A outra janela aparece** na Festival Plaza como visitante.
- [ ] **Troca, batalha Single, Multi Battle e Battle Royal** (as duas últimas com 4 janelas).
- [ ] **Sun ou Moon com Ultra Sun ou Ultra Moon:** troca e batalha. Quem escolhe as regras é a janela de Ultra Sun ou Ultra Moon.
- [ ] **Quick Link:** clique e segure com o **botão direito** na tela de baixo da primeira janela (o toque fica preso) e toque na segunda. Outro clique solta.
- [ ] **Missão da Festival Plaza** (praça em nível alto): fale com a recepcionista à esquerda da escada do castelo; uma janela escolhe "Host a Mission" e a outra, "Join a Mission". O placar soma os dois.
- [ ] **Battle Tree em dupla:** escolha a Multi Battle, responda "Yes" (vem marcado "No") e una as janelas pelo Quick Link.
- [ ] **Battle Agency** (Ultra Sun e Ultra Moon): alugue um Pokémon nas duas janelas, saia da praça e entre de novo, escolha o outro jogador entre os convidados e lute com ele.
- [ ] **QR Scanner:** arraste uma imagem de QR Code, ou copie-a e aperte Ctrl+V. A janela avisa quando a câmera está ligada.

### D. O modo "Internet"

Ligue "Sem fio local" nas duas janelas e toque no ícone de internet do jogo (PSS na geração 6, Festival Plaza na 7). Nada sai do seu computador.

- [ ] **Convite de troca e de batalha** entre as duas janelas, já conectadas à internet. Teste também X ou Y com Omega Ruby ou Alpha Sapphire.
- [ ] **Wonder Trade** nas duas ao mesmo tempo.
- [ ] **GTS:** deposite um Pokémon numa janela, **feche-a**, e na outra procure e troque. Reabra a primeira: o Pokémon recebido está lá. Só dá para pedir espécies já vistas.
- [ ] **Battle Spot** (partida livre) entre X e Y, entre Omega Ruby e Alpha Sapphire, entre Sun e Moon, ou entre Ultra Sun e Ultra Moon. Outros pares não se encontram, como no aparelho. O tempo restante aparece na escolha do time e na batalha.
- [ ] **Vídeos de batalha** (precisa do Vs. Recorder): salve o vídeo no fim de uma batalha e torne-o público. Na outra janela, procure pelo código e assista. Na geração 6 é o próprio Vs. Recorder, ligado na internet; na 7, o computador dentro do castelo da Festival Plaza.
- [ ] **Mystery Gift > Internet:** responde que não há presentes; ao sair, o jogo reinicia sozinho.

### E. A aba Transferir do launcher

- [ ] **Geração 6 para 7:** transfira um Pokémon e veja-o no PC do jogo de destino (golpes, item, Poké Ball, lugar de captura).
- [ ] **A caixa de onde ele saiu:** abra também o jogo de origem, sobretudo um de 3DS. A vaga tem de estar vazia, sem um ovo no lugar.
- [ ] **Mesma geração, ida e volta:** um Pokémon com item vai e volta igual.
- [ ] **O mesmo jogo em dois perfis**, com o jogo de destino fechado.
- [ ] **De um Game Boy, GBA ou DS para o 3DS:** um Pokémon de cada, visto dentro do jogo.
- [ ] **Do Gold, Silver ou Crystal para um jogo de GBA:** um Pokémon com fruta (ela vai junto) e um com TM (ele volta para a mochila). Retire os dois do PC do GBA e use-os numa batalha.
- [ ] **Do Gold, Silver ou Crystal para o 3DS, com item:** o item reaparece na mochila do Game Boy, ou no PC do jogador se ela estiver cheia.
