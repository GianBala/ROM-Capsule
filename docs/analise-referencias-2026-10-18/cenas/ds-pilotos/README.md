# Pilotos do DS: dois processos reais com `--link`

Ferramentas de **teste** (código nosso) que sobem **dois executáveis de verdade** de jogos do DS, conectados pelo `dslink` (lockstep), em modo remoto
(`--headless --remote PASTA`), e os dirigem como um jogador: apertam botões, tocam na tela e leem a imagem para saber em que cena estão. Servem para provar,
em jogo real, as etapas F2.7, F3 e F4 do plano (`docs/plano-conexao-ds-2026-11-17.md`): ver o outro jogador, trocar e batalhar, nas gerações 4 e 5.

| Arquivo | O que faz |
| --- | --- |
| `par_ds.sh TIPO ID PAR...` | porta de entrada: `troca4`, `troca5`, `batalha4` ou `batalha5` para pares `JOGOA-JOGOB`; resultado em `$DS_WORK/res/<TIPO>_lote.txt`, que termina com `FIM<ID>` |
| `live.py` | sobe o par (`serve`) e traduz os comandos (`run`, `key`, `tap`, `shot`, `save`, `info`, `quit`); copia os saves (nunca abre o original) |
| `lv.py` | classe `Live`: a mesma coisa como biblioteca Python |
| `g4.py`, `g4trade.py`, `g4hg.py`, `run_g4.py`, `run_g4trade.py`, `matriz_g4.py` | geração 4 (Diamond, Pearl, Platinum, HeartGold, SoulSilver): contato, troca e batalha pelo Coliseu |
| `g5.py`, `g5t_live.py`, `rot.py`, `run_g5trade2.py`, `run_g5trade_all.py`, `run_g5bat_all.py` | geração 5 (Black, White, Black 2, White 2): Union Room, troca e batalha na arena (juiz, posições, escolha dos Pokémon, FIGHT, KO ou desistência) |
| `ir_par.py JOGO_A JOGO_B trade|battle|friend|feeling|wireless` | o menu de infravermelho do C-Gear da geração 5 (`docs/plano-infravermelho-gen5-2026-11-26.md`): troca (por bytes), batalha, Friend Code, Feeling Check até o Results e o menu Wireless; `par_ds.sh irtroca|irbatalha|iramigo|irfeeling` roda os 16 pares |
| `hp_dump.py PASTA HP_A HP_B` | F3.4: o HP dos dois lados de uma batalha lido da **memória** pela `dump` do modo remoto (não pela imagem), antes e depois do primeiro turno |
| `neg_gen.py JOGO_A JOGO_B [leader|joiner]` | F4.7, o controle negativo no nível do jogo: um de geração 4 e um de geração 5 com o MESMO `--link-sock` conectam no link mas os jogos não se acham (o Coliseu não chega à arena e a Union Room não mostra um segundo avatar); com dois jogos de geração 5 é o controle positivo |
| `solo.py` | um jogo só no modo remoto (`serve PASTA EXE ROM SAVE [--slot2 GBA --slot2-save SAVE_GBA]`, depois `run`, `key`, `tap`, `shot`, `save`, `info`, `dump`, `quit`); usado nas cenas sem par |
| `palpark_migra.py PASTA EXE ROM_DS SAVE_DS ROM_GBA SAVE_GBA [--linha Y] [--colunas X,...] [--toques X:Y,...] [--abaixo N]` | F5.6, a migração do Pal Park: do título do Platinum (ou outro de geração 4) até "Six Pokémon safely migrated", escolhendo os 6 Pokémon por toques na caixa do GBA (por padrão a primeira linha da Box 1; para uma caixa com ícones espalhados passe a linha e as colunas); depois confira com `../party3.py --pal-park ANTES DEPOIS` e `--integro SAVE` e `../save45.py list` |
| `lab_distribui.py PASTA EXE ROM SAVE_COPIA PONTO_DE_ENCONTRO` | F6: leva um jogo de geração 5 (save no Laboratório do Poké Transfer, diante do cientista) até a tela do Download Play e o deixa distribuindo, com a sessão aberta |
| `par_transfer.py PASTA up ...` e `par_transfer.py PASTA run|key|tap|drag|shot|save|info|quit` | F6.6: o Poké Transfer entre duas janelas: o distribuidor (geração 5) e o receptor (geração 4 com `--receber-download`, perfil 2) em sessões remotas dirigidas em conjunto (lockstep); `up` anda até as caixas do jogo de geração 4; `shot` grava `PASTA/par.png` |
| `transfer_minijogo.py PASTA_DO_PAR [TIROS]` | F6.6: joga o minijogo do estilingue do Poké Transfer: com a caneta ainda apertada (a emulação para entre os comandos) mede a mira na tela e corrige a puxada até ela cobrir o Pokémon |
| `dl_ensaio.py` | F6.2 a F6.4: liga um receptor numa sessão de distribuidor já aberta e imprime o registro do cliente (`DLDUMP=1` grava a RAM no fim, `DLCARDLOG=N` o registro do cartão) |
| `palpark_captura.py PASTA EXE ROM_DS SAVE_DS ROM_GBA SAVE_GBA` | F5.6: o minijogo do Pal Park (Catching Show) do Platinum depois da migração: vaivém de duas casas na grama (enxerga os tufos), joga as Park Balls até o show acabar, a contagem de pontos, as caixas e o salvamento (o jogo grava em etapas: espera uns 3.000 quadros); depois confira com `save45.py compare` e `party3.py --integro` |
| `palpark_todas.py PASTA [DS...] [--gba G...] [--sem-oraculo] [--paralelo N]` | F5.7 e F5.8: a matriz da migração do Pal Park, os 5 jogos de geração 4 com os 5 de GBA (25 pares), no nosso motor e no oráculo (`PALPARK_ORACULO`, o `ds-wifi/palpark_mel.cpp` compilado com `build_oracle_win.sh exec`): 6 saem do save do GBA (somas dos setores certas), 6 entram no do DS (somas dos blocos certas) e o save do GBA do oráculo é idêntico ao nosso |
| `transfer_todas.py PASTA [GEN5...] [--gen4 G...] [--paralelo N]` | F6.7: a matriz do Poké Transfer, os jogos de geração 5 com o save no Laboratório (Black e White 2) com os 5 de geração 4 (10 pares): sobe o par, escolhe seis arrastando (confere cada arrasto pela imagem), responde às perguntas, joga o minijogo até o fim, e confere os dois saves (os mesmos Pokémon saem de um e entram no outro) |
| `f76_union.py greet|draw|records JOGO_A JOGO_B [PASSOS]` | F7.6: os outros itens do menu da Union Room da geração 4 (cumprimentar, desenhar, recordes) entre duas janelas; o A persegue o B e escolhe a opção, o B só aceita (A espaçado); grava as telas dos dois lados em `$DS_WORK/res/f76/` (no `draw` ainda desenha um traço em cada lado) e o resultado se confere olhando as telas. Fecha o Diário com B (os saves de hoje têm vários e três A não bastam) e avisa se um lado não chegou à sala |
| `f72_queda.py [JOGO_A JOGO_B [RODADAS]]` | F7.2: a queda do par na Union Room, em modo remoto: dois processos reais conectados, um é morto pelo PID, o outro segue sozinho (vivo, link de "conectado" para "aguardando", tela) e um jogo novo sobe; metade das rodadas mata o B e a outra metade o A. **Só vale para a primeira parte** (o sobrevivente fica vivo e volta a "aguardando"): a reconexão **não** se mede por aqui, porque no modo remoto cada lado roda 100 quadros e fica ocioso, e o que acaba primeiro passa de 10 s sem notícia do outro ("Sem resposta do outro jogo") e fecha a conexão. Use o `f72_livre.py` |
| `grupo_ds.py` (biblioteca) | F4 do plano de até 4 janelas: `Grupo(PASTA, [JOGOS...])` sobe 2 a 4 jogos em modo remoto ligados pelo grupo (`--link-peers`; o mesmo jogo repetido usa os perfis 2 a 4, com cópias do save), `run`, `key`, `tap`, `shot_all`, `peers()` (janelas no grupo e a fila de recepção do chip: `rxmax`, `rxlost`), `save`, `quit`; `drive(G, geradores)` dirige um gerador por janela |
| `ur_n.py PASTA JOGO JOGO [JOGO [JOGO]]` | TJ-UR-3 e TJ-UR-4 (e, com dois jogos de perfil 1, o TJ-ID-1): a Union Room com 2, 3 ou 4 janelas, geração 4 ou 5; cada janela entra na sala pelo roteiro do seu jogo, e o piloto confere que as N entraram, que cada uma tem as N-1 outras no grupo (`peers`) e que a fila do chip não perdeu quadro; mede também a velocidade com a sala cheia |
| `grupo_sessao.py serve PASTA JOGO[:PERFIL[:SAVE]] ...` e `grupo_sessao.py PASTA run N / key I B / tap I X Y / drag I X0 Y0 X1 Y1 / shot / info / save / rot entrar, mundo, persegue I, aceita I / quit` | sessão persistente de N janelas para EXPLORAR uma cena uma instrução por vez (`Grupo.anexar` liga o cliente a uma sessão que está de pé); aceita saves e perfis explícitos |
| `spin_n.py PASTA [SAVE_PT SAVE_HG SAVE_SS]` | TJ-SPIN-3: o Spin Trade da Union Room com 3 janelas (Platinum, HeartGold e SoulSilver, perfil 2, um Ovo cada); confere pelos bytes que os 3 Ovos giraram, cada um para outra janela |
| `multi_n.py PASTA [SAVES]` | TJ-COL-4: o Multi Battle de 4 janelas do Coliseu da geração 4 (Diamond e Pearl perfil 2, HeartGold e SoulSilver perfil 4): do líder e do JOIN GROUP até as marcas da arena, a escolha de 3 Pokémon, um turno nas 4 e a desistência; confere o FIGHT nas 4, o turno, a volta à arena, `peers=3` e 0 perdas |
| `draw5_n.py PASTA` | TJ-DRAW5: o Draw (lousa) da Union Room da geração 5 entre 2 janelas de White com outras 2 na sala (4 janelas): a janela 0 fala com a 2 e escolhe Draw, cada uma faz um traço e confere que aparece na lousa da outra, a 2 sai e a 0 volta à sala; confere `peers=3` e 0 perdas |
| `multi5_n.py PASTA [VIDEO.mp4]` | TJ-MULTI5: o "Battles for four" (Multi Battle, 2 contra 2) da Union Room da geração 5 com 4 janelas de White (perfis 1 a 4): o grupo de 4, as 4 marcas da arena (uma casa acima de onde o quadrado verde parece estar), 1 Pokémon cada (`SLOT=1..6`, padrão o 2º da lista: o 1º, um Absol Dark com golpe psíquico, não causa dano), FIGHT nas 4 e a luta completa até um lado vencer (`DESISTE=1`: a janela 0 desiste depois do 1º turno); confere `peers=3` e 0 perdas |
| `queda_n.py PASTA A|B` | TJ-QUEDA: A) Diamond, Pearl e HeartGold na Union Room, derruba o Pearl, abre um SoulSilver no meio, derruba-o e abre um Pearl novo (confere vizinhos e 0 perdas a cada passo); B) derruba o HeartGold no meio da troca de Pearl e Diamond e confere por bytes que a troca terminou |
| `sala_extras_n.py PASTA greet|draw|records` | TJ-SALA-EXTRAS: as outras opções do menu do contato da Union Room da geração 4 entre duas janelas com outras duas na sala (4 janelas); no draw confere que o traço de um aparece na lousa do outro |
| `chat_n.py PASTA` | TJ-CHAT: o bate-papo (Easy Chat) da Union Room da geração 4 com 4 janelas: o HeartGold escreve e a mensagem chega, igual, ao registro do Diamond e do Pearl |
| `batalha_sala_n.py PASTA` | TJ-BAT-SALA: a batalha da Union Room da geração 4 entre duas janelas com outras duas paradas na sala (FIGHT nos dois, um turno, os outros seguem na sala, `peers=3`) |
| `arena_n.py` | navegação por imagem na arena do Coliseu (as barras brancas ao lado das 4 marcas: `onde`, `falta`, `ir`, que contorna avatares parados) |
| `troca_n.py PASTA INICIA RESPONDE [OUTRO [OUTRO]]` | TJ-TROCA-N: a troca da Union Room da geração 4 entre duas janelas enquanto outras 1 ou 2 estão no grupo, paradas no mundo (`TROCA_N_SALA=1`: paradas dentro da sala, como avatares); confere com o `save45.py compare` que as duas trocaram um Pokémon e que as outras não mudaram nenhum, e o `peers`/`rxq` de cada janela |
| `mac_medida.py JOGO...` | F0.2 (TJ-MAC): o jogo guarda ou mostra o MAC? Roda o mesmo roteiro com o MAC de antes (A) e o novo (B) e depois o save que saiu da A com o MAC B; compara os bytes do save, as telas e procura os 6 bytes do MAC no save e na RAM |
| `f72_diag.py [JOGO_A JOGO_B [CICLOS [QUEM]]]` | o diagnóstico que mostrou isso: a cada passo, o estado do link dos dois lados e as linhas novas do stderr (com `DBG_EXE_DIR` apontando para executáveis de ensaio com `POKE_LINK_DEBUG`) |
| `f72_livre.py [JOGO_A JOGO_B [CICLOS [QUADROS [QUEM]]]]` | F7.2, a reconexão de verdade: os processos rodam SEM PARAR (`--headless --frames N --link`, como duas janelas), um acaba (como um processo que morre), sobe um novo, e as notas do link do que ficou mostram "Conectado" de novo, sem "Sem resposta"; `QUEM` diz quem morre (`b`, o cliente, ou `a`, o que abriu o ponto de encontro). Para ver as notas do que é encerrado pelo PID é preciso um executável de ensaio (`DBG_EXE_DIR`): o stderr do de produção só descarrega no fim |
| `f05_inventario.py JOGO=PASTA[:a|b]...` | F0.5: resume o registro `POKE_WIFI_LOG=1` (`WLOG=1` nos pilotos) de cada jogo e lista os registradores do chip fora da tabela da ficha |
| `medir_cpu.py`, `vel.py` | velocidade (x do tempo real) e CPU por modo de cada processo; `vel.py` compara executáveis na inicialização |
| `tmpl_talk.png`, `tmpl_check.png`, `tm_leader_dp.png`, `tm_leader_hg.png` | **não versionados** (ver "Os recortes de tela" abaixo): recortes da tela dos jogos que os pilotos procuram na imagem |
| `dspaths.py` | caminhos do ambiente, por variável (`DS_REPO`, `DS_WORK`, `DS_ROMS`, `DS_SAVES`, `DS_SDL2`) |

**Ver o piloto trabalhando:** `SHOW=1` (por exemplo `SHOW=1 CLOCK=2026-11-18T12:00 par_ds.sh troca5 id Black-Black`) abre as duas janelas, com o título "(perfil N) - o piloto dirige esta janela", e desenha todos os quadros no tempo real (`POKE_SHOW_SPEED=N` muda a velocidade; o motor aceita `--headless --remote DIR --show`). Teclado e mouse são ignorados, e o resultado é o mesmo do modo sem janela (a falha do Black × Black de 12:00 reproduziu igual nas duas formas). No Black, `G5LOG=arquivo` e `G5SNAP=pasta` (só fora do `par_ds.sh`, que os desliga) gravam as decisões do piloto e uma captura por iteração; `G5ANTIGO=1` volta ao detector antigo do Black, para comparar.

A prova de que uma troca aconteceu é **por bytes**: `../save45.py compare ANTES DEPOIS` lista os Pokémon que saíram e entraram em cada save (use `--max 649` na geração 5).

## O que precisa existir
- Os motores compilados (`games/Pokemon-<Jogo>/build/<bin>.exe`, por `build_ds_win.sh` ou `make`); com `DBG_EXE_DIR=pasta` o `live.py` usa `<bin>_dbg.exe` dessa pasta.
- As ROMs e os saves do desenvolvedor (não estão no repositório): `DS_ROMS` e `DS_SAVES`. Os pilotos supõem o personagem diante da atendente da Union Room (geração 5) ou do
  Coliseu (geração 4) no save de origem.
- Python com `numpy`, `scipy` e `Pillow`.

## Os recortes de tela (não estão no repositório)
Os quatro PNG são pedaços minúsculos da tela dos próprios jogos (arte da Nintendo), então o `.gitignore` os deixa de fora, como as ROMs e os saves. Quem for rodar os pilotos refaz
cada um com uma captura do próprio jogo (`live.py PASTA shot` grava `PASTA/shots/a_NNNN.png`, a tela de cima seguida da de baixo, 256x192 cada), salvando o recorte em RGB nesta pasta:

| Arquivo | Tamanho | O que é | Quem usa |
| --- | --- | --- | --- |
| `tmpl_talk.png` | 86x22 | o rótulo **TALK** do botão do canto inferior direito da tela de toque, que aparece quando o mundo carregou (recorte `(170, 360, 256, 382)` de uma captura de 256x384, tela de cima e de baixo empilhadas) | `lv.py` (`label` e `espera_mundo`: decide se o botão diz TALK ou CHECK) |
| `tmpl_check.png` | 86x22 | o mesmo botão quando diz **CHECK** (mesmo recorte) | `lv.py` |
| `tm_leader_dp.png` | 85x46 | as três linhas do menu do líder do Coliseu da geração 4 da família Diamond, Pearl e Platinum (**JOIN GROUP**, **BECOME LEADER**, **EXIT**) | `g4.py` |
| `tm_leader_hg.png` | 245x145 | o mesmo menu no HeartGold e no SoulSilver (com a linha selecionada em vermelho) | `g4.py` |

Sem eles o `lv.py` e o `g4.py` nem carregam (abrem os arquivos ao importar).

## Cuidados
- **Determinismo:** com o relógio de partida fixo, cada combinação de saves repete o mesmo resultado. Para amostras independentes, varie `CLOCK` (minuto). Os pares do mesmo
  jogo partem de cópias do mesmo save (o lado B oferece outro Pokémon).
- **Máquina carregada:** a velocidade medida cai bastante se outros programas usam a CPU; compare só medidas do mesmo lote.
- **Sessão:** dê sempre `quit` antes de subir outra do mesmo par; um processo esquecido segura o ponto de encontro.
- **Build de ensaio:** o `build_ds_win.sh` só recompila o que mudou e reaproveita `build/dsobj/<Jogo>-x`; ao trocar o `CFX` apague essa pasta, ou o executável fica com objetos do `POKE_TRACE` (muito mais lento).
