# Conexão entre janelas (troca de Pokémon)

Quando duas janelas de jogos da **mesma geração** estão abertas, elas simulam o cabo link dos consoles, e o jogador pode trocar Pokémon
entre elas. Vale para Game Boy, Game Boy Color e Game Boy Advance. **No Nintendo DS a conexão (Wi-Fi local, jogos de geração 4 e 5) está em teste desde 18/11/2026**: liga-se pelo item **"Sem fio local"** do menu (ou pela opção `link` do arquivo de configurações, ou por `--link` na linha de comando; `--no-link` desliga). A troca de Pokémon na Union Room e a batalha das gerações 4 e 5 funcionam (ver a seção "Nintendo DS (em teste)" no fim deste arquivo). O infravermelho do DS continua fora.

## Como usar

1. Abra um jogo e, noutra janela, abra o mesmo jogo com `--perfil 2` (no AppImage: botão direito no ícone, "Abrir perfil 2"). Cada perfil
   tem o seu save. Com `--perfil auto` (no Windows, o atalho "<Jogo>" que o `.exe` cria ao lado dele, na `dist\`, já abre assim) não é preciso escolher: a primeira janela abre no perfil 1 e a segunda, com
   a primeira ainda aberta, no perfil 2; o perfil novo começa sem save, então para trocar ele precisa ter Pokémon. Também funciona com dois jogos diferentes da mesma geração: **Red↔Blue, Red↔Yellow, Blue↔Yellow e Yellow↔Yellow foram trocados de verdade na tela** (12/11/2026); nos outros
   pares só a conexão foi medida (ver [Verificação](#verificação)).
2. A conexão vem **desligada**: nas duas janelas, abra o menu (Esc) e ligue "Cabo link" (a escolha fica gravada em `settings.cfg`; ou abra com `--link`). Ligada, o título da janela mostra o
   estado: "aguardando outro jogo" ou "conectado com <jogo>"; desligada, não aparece aviso nenhum.
3. Dentro do jogo, vá ao local de troca (Cable Club, sala de troca, balcão da troca) nas duas janelas e siga o fluxo da geração (abaixo).
4. `--no-link` desliga a conexão naquela janela; `--link` a liga e vale mais que o arquivo de configurações.

## Desenho

**Ponto de encontro.** Cada geração tem um socket Unix em `$XDG_RUNTIME_DIR/rom-capsule/link-<geração>.sock` (tipo `SOCK_SEQPACKET`,
pasta com permissão 0700, só o mesmo usuário, um único par; o terceiro a se conectar recebe `BUSY` com o nome de quem já está lá). Uma das
janelas abre o ponto de encontro e fica esperando (é o "pai" do cabo no GBA); a outra se conecta. Nada passa pela rede.

**Geração.** O código não compara ROM nem versão: o critério é só a geração (`SYS_GEN` do sistema, que vira `GAME_GEN` em `game.h`; o jogo pode pedir a de
outro sistema com `LINK_SYSTEM` no `game.conf`, como o Yellow, ver [abaixo](#o-yellow-roda-no-motor-do-color-e-conecta-como-game-boy)):

| Geração | Jogos | Janela W |
| --- | --- | --- |
| `gb1` | Red, Blue, Yellow (o Yellow roda no motor do Color) | 2048 pontos de 4,19 MHz |
| `gb2` | Gold, Silver, Crystal | 2048 pontos de 4,19 MHz |
| `gba3` | Ruby, Sapphire, Emerald, FireRed, LeafGreen | 1024 ciclos de 16,78 MHz |

Gerações diferentes nunca se conectam (nomes de socket diferentes). Se o par é aceitável para o jogo (por exemplo Ruby e FireRed trocarem)
é decisão do próprio jogo.

### O Yellow roda no motor do Color e conecta como Game Boy

Desde 12/11/2026 o Yellow (`SYSTEM=gbc`) roda no motor do Game Boy Color, para ter as cores por tile do próprio jogo ([sistemas/game-boy-color.md](sistemas/game-boy-color.md)).
A geração do link vem do **sistema**, então ele herdaria a `gb2` e deixaria de achar o Red e o Blue. O `game.conf` dele traz `LINK_SYSTEM=gb`: o Makefile copia
`SYS_GEN` e `SYS_LINK_WINDOW` do `systems/gb/system.mk` para o `game.h` do Yellow, que sai com o mesmo `GAME_GEN` e a mesma janela do Red e do Blue.

- **Copiar, não escrever de novo:** em `system.mk`, `SYS_GEN := gb1          # comentário` guarda os **10 espaços antes do `#`**; o `game.h` do Red, do Blue e dos
  builds já gerados tem `GAME_GEN "gb1          "`, e o nome do socket é `link-gb1          .sock`. Um `LINK_GEN=gb1` escrito à mão não conectaria com nenhum
  deles. Se alguém limpar os espaços, tem de ser nos três jogos ao mesmo tempo (builds antigos e novos deixam de conectar entre si).
- **Os dois motores falam o mesmo serial:** `systems/gb/src/serial.c` e `systems/gbc/src/serial.c` diferem em uma linha, o relógio rápido do Color (128 pontos por byte),
  que só vale com o bit 1 de `SC` ligado; o Yellow e o Red só escrevem `SC = 0x80` e `0x81` (varredura das ROMs por `ld a,N` seguido de escrita em `SC`: indicativa, não pega
  valores calculados em tempo de execução), então os dois lados usam 4096 pontos por byte.
- **A Time Capsule não muda:** o Yellow continua na `gb1` e o Gold, Silver e Crystal na `gb2`; conectam com um `--link-sock` comum, como o Red com o Gold (a troca na tela foi feita em 13/11/2026, ver abaixo).

**Verificado em 12/11/2026 (Windows, executáveis reais, sem janela):**

- Troca de 16 bytes pelo cabo, com ROMs sintéticas que gravam o que receberam na SRAM (o `.sav` é lido depois), nos quatro cenários: Red↔Red (motor gb dos dois lados),
  Yellow↔Yellow (gbc), **Red↔Yellow com o Red mestre e com o Yellow mestre**; todos recebem os bytes certos nos dois sentidos. A ROM do lado do Color leva o bit 0x80
  no cabeçalho, como o Yellow. Controle negativo: Red com Gold (gerações diferentes) **não** troca nada.
- Conexão com as ROMs dos jogos: Red↔Blue, Red↔Yellow, Blue↔Yellow e Yellow↔Yellow pelo ponto de encontro padrão, 0,7 a 0,8 s; Yellow↔Silver e Yellow↔Crystal (Time Capsule) com
  `--link-sock` comum.
- **Troca de Pokémon jogada na tela, Red↔Blue (12/11/2026, Windows, os executáveis reais sem janela, `--link`):** o `cenas/troca_gb1.sh` monta do zero um save de cada jogo
  (criar, laboratório, segundo combate do rival) e o leva até a atendente do Cable Club de Viridian: o `cenas/frames_poke.c` escreve na RAM em quadros marcados, dispara o aviso
  de voo do próprio jogo (`wd71a` = 1, Viridian, e o bit 3 de `wd732`; o jogo faz o warp sozinho) e liga o **bit 5 de `wd74b`**, que é o que a atendente testa como "tem a Pokédex"
  (medido ligando um bit por vez: só esse abre; sem ele ela diz "We're making preparations. Please wait."); o jogador anda até o Centro Pokémon, para em Y=3, X=11 e **salva pelo menu
  do jogo**. No Blue o Charmander vira Squirtle na RAM (`D164`, `D16B`) antes de salvar, para a troca ficar visível. Os dois saves (cópias) abrem o `pokered` e o `pokeblue`
  ligados: a atendente ("Welcome to the Cable Club!", "Before opening the link, we have to save the game."), o jogo salva, TRADE CENTER, a sala de troca, as listas ("RED
  CHARMANDER / BLUE SQUIRTLE" no Red e o inverso no Blue), STATS / TRADE, "CHARMANDER and SQUIRTLE will be traded.", a animação do cabo, "CHARMANDER went to BLUE. … BLUE sends
  SQUIRTLE.", a ficha "SQUIRTLE OT/BLUE IDNo. 05727", "Take good care of SQUIRTLE." e "Trade completed!"; depois a lista mostra SQUIRTLE no Red e CHARMANDER no Blue. **Prova em bytes:** o
  jogo grava o save sozinho ao fim da troca (nenhum SAVE pelo menu depois) e o script confere o `.sav` dos dois: grupo `01 B1 FF` no Red (era `01 B0 FF`) e `01 B0 FF` no Blue (era
  `01 B1 FF`), com o ID e o nome do treinador original do primeiro Pokémon trocados; 6 conferências, `TROCA CONFERIDA` em **duas execuções do zero**. **Armadilhas medidas:**
  (1) o lado da mesa de cada janela **não é fixo**: o Red ficou à esquerda no par com o Blue e à direita no par com o Yellow, com a mesma ordem de abertura (a causa não foi medida); um
  `right` fixo andou para longe da mesa e a troca não aconteceu, então o `roteiros/gb1_troca.txt` vira para a mesa, aperta `A` e, se a janela andou para fora, volta andando (`left` por 80
  quadros) e aperta `A` de novo, o mesmo roteiro para os dois lados; (2) o menu Start **dentro da sala de troca tem RESET no lugar de SAVE** (escolher o 5º item reiniciou o jogo);
  (3) "STATS / TRADE" é horizontal (`right`, não `down`); (4) o `B` não sai da lista de troca, o CANCEL (`down` e `A`) sai e devolve à sala; (5) o Blue pediu um `A` a mais na abertura
  (`roteiros/blue_lab_salvar1.txt`; a causa não foi medida).
- **Troca de Pokémon jogada na tela, Red↔Yellow (12/11/2026, o Yellow no motor do Color, o Red no do Game Boy):** `cenas/troca_gb1.sh Yellow`, mesmo fluxo e mesma prova em bytes, duas execuções
  do zero (`TROCA CONFERIDA`): o Red passa de `01 B0 FF` para `01 B1 FF` e o Yellow de `01 B1 FF` para `01 B0 FF`, com o ID do treinador original trocado (`165F` e `3E39`). O Yellow
  **não passou da cena do Oak**: o script o leva do quarto ao Centro Pokémon pelo voo do jogo e **implanta** na RAM o primeiro Pokémon do Red como Squirtle com outro ID
  (`cenas/implantar_grupo_gen1.py`); a RAM do Yellow tem deslocamento de −1 em relação à do Red (`wd71a` em `D719`, `wd732` em `D731`, a Pokédex no bit 5 de `D74A`; medido pelo voo). O
  nome do treinador original e o apelido não foram implantados nem conferidos (no Yellow esses blocos não ficam no mesmo deslocamento). O menu do Cable Club do Yellow tem uma opção
  a mais (COLOSSEUM2).
- **Blue↔Yellow e Yellow↔Yellow, na tela (12/11/2026):** `cenas/troca_par_gb1.sh` roda só a etapa da troca para dois saves já parados diante da atendente e confere por comparação com o que cada um
  tinha antes. Blue (Squirtle, ID `165F`) com Yellow (Bulbasaur, ID `1234`, um segundo Yellow montado com `YESP=99 YID=1234 troca_gb1.sh Yellow`) e Yellow (Squirtle, `165F`) com esse
  segundo Yellow: espécie e ID do treinador original do primeiro Pokémon trocados nos dois sentidos, `TROCA CONFERIDA` nos dois pares (uma execução de cada).
- **Primeira geração com os saves do usuário, na tela (13/11/2026):** `cenas/troca_gen1_saves.sh` e `troca_todas.sh 1`, com cópias dos saves de Red, Blue e Yellow já parados diante da atendente e o grupo **cheio de 6** (nada implantado na RAM): os **9 pares ordenados** (cada jogo com ele mesmo e os dois sentidos do ponto de encontro) conferem a estrutura de 44 bytes, o nome do treinador original e o apelido do Pokémon que chega (o escolhido sai, os de baixo sobem, o outro chega ao fim). **Foi esse teste que achou o N5-24**: antes do conserto 6 dos 9 pares falhavam (o Pokémon recebido chegava com o apelido deslocado, "STOISE").
- **Segunda geração, na tela (13/11/2026):** `cenas/troca_gen2.sh` e `troca_gen2_todas.sh` com cópias dos saves de Gold, Silver e Crystal diante da recepcionista da troca: os **9 pares ordenados** concluem, com "Trade completed!" nos dois lados (`gen2_fim.py`: fundo uniforme, branco no Gold e no Silver e azul-escuro no Crystal, só com a caixa de texto). O banco de cada jogador depende do par: o primeiro jogo fica à esquerda em sete pares e à direita em Gold↔Crystal e Silver↔Crystal (o Crystal senta à esquerda quando o outro é Gold ou Silver); o laço tenta os dois arranjos. A segunda geração **não grava o save ao fim da troca**, então a prova é a tela, não os bytes. A hora real do console muda a troca (sem `--clock` a mesma dupla trocou numa execução e cancelou na seguinte); com o relógio fixo duas execuções saem iguais quadro a quadro.
- **Terceira geração, na tela (13/11/2026):** `cenas/troca_gen3.sh` e `troca_todas.sh 3`: os **25 pares ordenados** entre Ruby, Sapphire, Emerald, FireRed e LeafGreen (cada jogo com ele mesmo, os dois sentidos e os pares entre Hoenn e Kanto) conferem pelos bytes do grupo: a 6ª posição do líder foi para a 2ª do outro e vice-versa, com o PID e o treinador originais do outro lado e o resto do grupo igual. Na tela: "Bye-bye", a animação do cabo, "RoC sent over...", "Take good care of..." e "SAVING...". **Foi aqui que apareceu o N5-23** ("Link error" ao entrar na sala, consertado em `651247f`; ver [Defeitos e lições](#defeitos-e-lições)). Os saves do FireRed e do LeafGreen estão no Cable Club de Celadon diante da atendente do **meio** (a Union Room, sem fio: "your Wireless Adapter is..."); o roteiro anda 4 passos até a do cabo, à direita. O Emerald como líder só mostra a lista de escolha depois do quadro 3.800, e o líder de Hoenn espera o FRLG, que chega ao balcão mais tarde: por isso os apertos da sala começam num quadro comum (4.500).
- **Time Capsule, na tela (13/11/2026):** `cenas/troca_capsula.sh` e `troca_capsula_todas.sh`: as **18 combinações** (Red, Blue e Yellow com Gold, Silver e Crystal, nos dois sentidos do ponto de encontro) conferem. No save do Gen 1 o Pidgeot do Gen 2 chega **convertido** (espécie 0x97, ID do treinador FB98 = o 64408 da ficha, HP 363, golpes 19/17/98/129, apelido e OT) e o Mew sai; o Gen 2 mostra "Trade completed!" e depois a lista com Charizard e Mew. **O grupo dos saves do usuário não passa na Time Capsule**: ela recusa a entrada se qualquer Pokémon do grupo é da segunda geração, sabe golpe da segunda geração ou segura item ("Sorry--FERALIGATR"; o único da primeira geração, o Pidgeot, sabe Steel Wing). Usei **cópias** com dois Pokémon compatíveis (Pidgeot com golpes da primeira geração e Charizard), feitas por `cenas/gen2_tc_save.py` (que refaz a soma de verificação, em `0x2D69` no Gold e no Silver e em `0x2D0D` no Crystal); os saves do usuário não foram alterados. O Gen 2 anda por baixo dos balcões (o pilar bloqueia a fileira do jogador) até a terceira atendente, salva, entra na sala e vai ao banquinho da esquerda; o Gen 1 vai ao TRADE CENTER.
- **Não verificado:** as batalhas por cabo; o Mystery Gift; os **bytes** do lado da segunda geração (ela não grava ao fim, só a tela); na Time Capsule, outras espécies, golpes, DVs e experiência além do Pidgeot e do Charizard dessas cópias, e uma troca que evolui o Pokémon (Kadabra, Machoke, Graveler, Haunter). As trocas de 12/11/2026 da primeira geração usaram Pokémon implantados na RAM; as de 13/11/2026 usam os saves do usuário.

**Mensagens.** Tamanho fixo (`LinkMsg`, para o `SOCK_SEQPACKET` preservar as fronteiras; qualquer outro tamanho derruba a conexão), com
magia `PKLN` e versão 1. Tipos: `HELLO` (nome do jogo e perfil), `TIME`, `PAUSE`, `RESUME`, `BYE`, `BUSY`; a partir de 16, mensagens do
aparelho (serial, SIO), que vão para uma fila de 64 posições. Se a fila encher (o aparelho não consome), a conexão cai em vez de perder
evento. Sem notícias do par por 10 s, a conexão cai por tempo limite (salvo se o par estiver em pausa).

**Passos travados (lockstep).** As duas máquinas contam o tempo na mesma unidade (ciclos) a partir do instante da conexão. Cada uma só
avança enquanto o seu tempo for menor que o último tempo informado pelo par mais a janela W. Todo evento do aparelho (por exemplo, o
mestre começar a transferir um byte) demora mais que W para chegar ao outro lado (a duração é de pelo menos 2W), então quem recebe nunca já
passou do instante em que o evento precisa valer. O motor para (`link_waiting`) quando o par ainda não chegou, e o laço espera sem desenhar.
O tempo informado é publicado a cada W/2 (ou na hora, quando a máquina está bloqueada).

**Pausa.** Com o menu aberto, a janela avisa `PAUSE`; o par espera e não conta o tempo limite. O texto "Aguardando o outro jogo (menu aberto)"
aparece na outra janela.

**Avisos.** Conectou, desconectou e "Conexão perdida" aparecem por 3 s no canto da janela e no título.

### Game Boy e Game Boy Color (`systems/gb*/src/serial.c`)

A porta serial (`SB` e `SC`) conversa com o par. Um lado é o **mestre** (relógio interno, `SC = 0x81`) e o outro o **escravo** (relógio externo,
`SC = 0x80`); cada transferência troca um byte nos dois sentidos e termina com a interrupção serial.

- O mestre manda `SER_START{t0, byte, duração}`. O escravo olha o próprio estado em t0: se estava armado, recebe o byte e completa em
  t0 + duração; se não estava, nada acontece.
- Cada lado manda `SER_STATE{t, SB, armado}` sempre que escreve em SB ou SC. Quando o mestre completa, usa o que o par tinha em t0: armado, devolve o
  SB dele; senão, `0xFF` (a linha fica no nível alto, como no aparelho sem cabo).
- Dois mestres ao mesmo tempo: nenhum troca nada, os dois leem `0xFF`. Cabo puxado no meio vira "sem par". Sem o par, uma transferência de
  mestre termina sozinha em 4096 pontos com `SB = 0xFF`.

### Game Boy Advance (`systems/gba/src/serial.c`)

Os jogos trocam e lutam pelo modo multijogador de 16 bits do SIO (`SIOCNT`, `SIOMULTI0..3`, IRQ no bit 14): o pai começa a transferência;
no fim, `SIOMULTI0` tem o valor do pai e `SIOMULTI1` o do filho (`0xFFFF` onde ninguém respondeu). O pai é a janela que abriu o ponto de
encontro; a outra é o filho 1. Mensagens `SIO_START{t0, valor, duração}` e `SIO_STATE{t, valor, em-multijogador}`; sem par, uma
transferência como pai termina sozinha (tudo 1) e como filho nunca termina.

## O que o jogo exige (descoberto no jogo real, não é defeito do motor)

Em todas as gerações, a conexão só "pega" quando o próprio jogo está num ponto de troca nas duas janelas ao mesmo tempo. Foi aqui que mais
tempo se perdeu: parecia que o motor não conectava, e era o jogo recusando.

1. **Primeira geração (Red, Blue, Yellow).** O atendente do Cable Club só funciona com a **Pokédex** (sem ela: "We're making preparations.
   Please wait."). Depois do "Welcome", o jogo tenta cerca de 90 quadros (mestre `SC = 0x81` e escravo `SC = 0x80` por quadro): os **dois
   jogadores precisam falar com o atendente quase juntos**, senão aparece "This area is reserved for 2 friends...". Em seguida: aviso de
   salvar → "Where would you like to go?" → TRADE CENTER. Na sala o jogo não abre o menu sozinho: cada jogador vira para a mesa (o mestre
   para a direita, o escravo para a esquerda) e aperta A; depois, A no Pokémon → STATS/TRADE → "will be traded" → animação → "Take good care of...".
2. **Segunda geração (Gold, Silver, Crystal).** A recepcionista só abre depois de um **evento da história** (flag de evento `0x1F`; sem ele:
   "TRADE MACHINE is being adjusted"). Ordem: A na recepcionista → "Would you like to trade?" (YES) → "Please wait." (precisa do outro lado
   quase junto) → aviso de salvar → "Please come in" → sala. Cada jogador anda até o **próprio banco** (o da esquerda: esquerda e cima três
   vezes e vira para a direita; o outro: direita duas vezes, cima três vezes e vira para a esquerda), A na mesa → tela de troca → A no
   Pokémon → STATS/TRADE → "Trade X for Y?" YES → animação → "Trade completed!".
3. **Terceira geração (GBA).** O balcão da troca só abre com a **Pokédex** (vem do Prof. Birch depois de vencer a May na Rota 103 e voltar ao
   laboratório; antes: "undergoing inspections"), e a **troca exige pelo menos dois Pokémon**. Depois do aviso de salvar, o líder vê "Start
   link with 2 players" e o outro "Awaiting linkup..."; na sala, cada avatar anda até o lado da cadeira (o primeiro passo numa direção nova
   só vira o personagem). Para testar, um Pokémon extra pode ser clonado na RAM, e o apelido de um dos lados mudado para identificar a troca.

## Verificação

| Geração | Teste automático | Jogo real |
| --- | --- | --- |
| GB | `link_test` (sockets de verdade, lockstep, pausa, tempo limite, mensagens inválidas, lixo aleatório; 36 checagens), programas sintéticos no `engine_test`, mutação | **Red↔Red**: a troca completou; espécie, apelido e treinador trocaram de lado nos dois processos; em 13/11/2026 os 9 pares ordenados de Red, Blue e Yellow com os saves do usuário (grupo de 6, estrutura de 44 bytes conferida) e a Time Capsule em 18 combinações com Gold, Silver e Crystal |
| GBC | idem, mais o teste de 64 transferências seguidas do N5-24 | **Gold↔Gold**: "Trade completed!"; os dois saves foram regravados com o Pokémon trocado; em 13/11/2026 os 9 pares ordenados de Gold, Silver e Crystal (só a tela: a segunda geração não grava ao fim da troca) |
| GBA | idem (SIO multijogador), mais o `engine_test` de chamada longa da BIOS (N5-23) | **Ruby↔Ruby** (20/10/2026): "Bye-bye, ...! / Take good care of ...!" nos dois lados; em 13/11/2026, depois do N5-23, os **25 pares ordenados** de Ruby, Sapphire, Emerald, FireRed e LeafGreen (`troca_gen3.sh`, bytes do grupo conferidos) |
| DS | `dslink_test` (48 checagens), `engine_test` do DS (chip do Wi-Fi, transmissão, recepção, beacon, ciclo multijogador do pai e do filho, **duas máquinas no mesmo processo**), mutação (`wifi-*`) | **HeartGold↔SoulSilver** (18/11/2026): a troca na Union Room completou e o primeiro Pokémon de cada save trocou de lado (conferido nos saves); Diamond↔Pearl: os dois se veem na Union Room e trocam mensagens do chat; geração 5 e batalha: pendentes (ver a seção do DS) |

Também há `make GAME=<Jogo> e2e-link` (Xephyr): abre duas janelas (perfis 1 e 2), confere que as duas mostram "conectado com ..." e que
fechar uma faz a outra voltar a "aguardando outro jogo". Passa em Red, Gold e Ruby.

**Conexão entre jogos diferentes, medida em 11/11/2026 (Windows, sem janela, `--link`):** Red↔Blue, Red↔Yellow, Gold↔Crystal, Gold↔Silver, Silver↔Crystal, Ruby↔Sapphire, Ruby↔Emerald, Ruby↔FireRed, FireRed↔LeafGreen e Emerald↔LeafGreen conectam pelo ponto de encontro padrão em 0,2 a 0,9 s; Red↔Gold, Red↔Crystal e Yellow↔Silver (a **Time Capsule**) conectam com um `--link-sock` comum, e sem ele esperam os 10 s previstos (cada geração tem o seu socket). A **troca jogada na tela** foi feita de verdade em todos os pares das três gerações e na Time Capsule (13/11/2026, ver acima); a conexão sem janela, por si, só prova o aperto de mão e o lockstep. Mystery Gift ficou de fora. **Time Capsule (27/10/2026):** o motor não bloqueia a conexão entre Red, Blue e Yellow e Gold, Silver e Crystal, mas cada geração usa o seu ponto de encontro; abra as duas janelas com o mesmo `--link-sock CAMINHO` (medido: Red e Crystal conectam em 0,17 s, e esperam o limite de 10 s sem isso). **A troca de verdade pela Time Capsule foi feita em 13/11/2026** (18 combinações, ver acima). Batalhas por cabo não foram
testadas. As trocas reais foram feitas com jogos novos criados para o teste (saves numa pasta de rascunho), nunca com os saves do usuário.

## Defeitos e lições

- **"A troca nunca conecta" não era do motor.** Na primeira geração faltava a Pokédex, os dois jogadores precisam chegar quase juntos e a mesa
  da sala exige virar o personagem; na terceira, a Pokédex e dois Pokémon. Antes de culpar o motor, ler o código do jogo.
- **"Link error" ao entrar na sala de troca do GBA era do motor (N5-23).** O jogo exige 9 transferências entre dois VBlanks (`gLinkStatus`, bit 16 = LAG_MASTER), e uma chamada longa do BIOS (a descompressão do tileset da sala, 228.630 ciclos) era cobrada numa instrução só, sem atender o cabo. Achado ligando um registro de PC e de `gLinkStatus` ao motor e lendo o tratador de erro do jogo (o `desm.py` no scratchpad não ficou no repositório); consertado em `651247f`. O sintoma (os dois jogos falam normalmente e, uns 260 quadros depois do último pacote, os dois mostram o erro) parecia defeito do cabo.
- **Troca com um Pokémon só não exercita o cabo (N5-24).** O escravo descartava a partida seguinte do mestre quando ela chegava com a anterior em curso; com poucos bytes quase nunca acontecia, e as trocas feitas antes com um Pokémon implantado passaram. Com o grupo cheio de 6 (uns 400 bytes) 16 de 4.843 transferências sumiam e o Pokémon recebido chegava com o apelido deslocado, e o resultado variava de uma execução para a outra. Teste a troca com o grupo cheio e confira a estrutura inteira de cada Pokémon, não só a espécie. Achado comparando o que o mestre mandou com o que o escravo recebeu, byte a byte, com um registro temporário na serial.
- **A hora real muda a troca da segunda geração.** O mesmo par com o mesmo roteiro completou numa execução e cancelou na seguinte; com `--clock` fixo duas execuções ficam idênticas quadro a quadro. Fixe o relógio (`PAR_ARGS`) em qualquer roteiro de troca.
- **BFS de rota precisa do mapa na chave.** Os scripts de teste que andam pelos jogos erraram por usar só (x, y) como estado: as coordenadas se
  repetem entre mapas e portas nunca eram detectadas. A chave precisa incluir o identificador do mapa e a detecção de porta precisa esperar o
  mapa novo carregar (pelo menos 40 quadros).
- **Eventos de história bloqueiam a rota** (a mãe intercepta na saída norte de Littleroot, a May bloqueia a saída sul de Oldale): é preciso
  passar pelos diálogos primeiro.

## Nintendo DS (em teste)

**Estado (24/11/2026):** o item **"Sem fio local"** do menu está ligado (`HAS_LINK 1` em `systems/nds/src/machine.h`), junto com a opção `link` do arquivo de configurações; `--link` e `--no-link` na linha de comando valem mais que o menu e o arquivo. Cada janela precisa do seu perfil (`--perfil 1` e `--perfil 2`). O plano, as medidas e as decisões
estão em [plano-conexao-ds-2026-11-17.md](plano-conexao-ds-2026-11-17.md); a especificação do chip, em `analise-referencias-2026-10-18/ds-wifi/ficha-chip-wifi.md`.

**Como o DS difere dos outros:** não há cabo; os jogos falam com o chip de Wi-Fi do DS (`systems/nds/src/wifi.c` e `wifi_mac.c`), que o motor emula como o aparelho: transmissão e recepção de quadros 802.11, beacons, filtros de
recepção, anel de recepção e o ciclo multijogador (CMD do pai, resposta de cada filho e ACK). O "ar" entre as duas janelas (`wifi_ar.c`) leva cada quadro transmitido ao outro lado como uma mensagem do link
próprio do DS (`systems/nds/src/dslink.c`), **separado do `link.c`** dos Game Boy e do GBA (que não foi tocado). O sincronismo é por lockstep: cada janela só avança até o tempo do par mais a janela W = 2.048 ciclos do ARM9, e só
roda fatias inteiras, então duas execuções iguais dão o mesmo resultado. **O tempo vai por memória compartilhada, não pelo socket** (27/11/2026): quem abriu o ponto de encontro cria uma página pequena (arquivo em `/dev/shm` no Linux, objeto de mapeamento com nome no Windows), oferece o nome por uma mensagem `SHM` e, depois da resposta, cada lado escreve ali o próprio tempo (uma escrita atômica a cada W/4 ciclos) e lê o do outro, sem chamada de sistema; o socket fica só para os eventos do aparelho, a pausa, o adeus e uma campainha (`TIME`) que acorda quem dorme à espera do par. A ordem entre evento e tempo se mantém por contadores: quem lê o tempo só o adota depois de ler do socket as mensagens que a página anuncia. Quem espera gira alguns µs olhando a página e depois cede a CPU, e então dorme no socket com a campainha armada. Sem a página (par antigo, recusa, pouca memória) tudo segue pelo socket como antes, e o resultado da emulação é o mesmo nos dois caminhos (os saves da troca por IR saíram idênticos byte a byte). **Conferido no Linux** (27/11/2026, Diamond, Black, Pearl e HeartGold, `e2e-link` e `dslink_test` nativo): o arquivo aparece em `/dev/shm` com modo 0600 e 192 bytes por 4 a 16 ms e some depois do aceite, enquanto os dois processos seguem com a página mapeada (`rw-s`, `(deleted)`); `/dev/shm` fica vazio depois de cada execução e depois de `kill -9` em qualquer das janelas, e a que sobrevive volta a "aguardando outro jogo" em 0,1 a 0,5 s sem travar e reconecta com um jogo novo em 0,1 a 0,2 s; `dslink_test` dá 102 checagens ok com e sem ASan, UBSan e LSan. **Sobra de anfitrião morto:** um `kill -9` (ou travamento) no anfitrião entre criar o arquivo e receber o aceite deixaria esse arquivo (192 bytes) em `/dev/shm`, porque o nome só sai no aceite. Por isso, antes de criar a sua página, toda oferta varre `/dev/shm` (`shm_sweep`, só Linux) e apaga os arquivos que sejam do mesmo usuário, comuns, com o nome exato que o código gera (prefixo, uid e 16 dígitos hexadecimais) e parados há mais de 30 s; uma ligação em curso tem nome por milissegundos, e se uma lenta fosse apagada o par responderia recusa e tudo cairia no socket. Testado com arquivos plantados (`dslink_test`: 110 checagens no Linux, 100 no Windows, onde a varredura não existe) e 7 mutantes `posix-dslink-shm-*`. **Com processos de verdade no Linux** (27/11/2026, Diamond e Black, `e610c8a`): um laço que mata o anfitrião assim que o arquivo aparece acertou a janela de milissegundos em 4 de 4 tentativas e deixou a sobra (modo 0600, 192 bytes); com 1 s de idade a conexão seguinte não a apagou (limite de 30 s), e depois de envelhecida com `touch -d` apagou; um órfão plantado some na conexão e na reconexão depois de um `kill -9`, enquanto o recente, o de outro uid e o de nome fora do padrão ficam, e a varredura roda na oferta (uma janela sozinha não apaga nada). Não medido: o efeito no tempo de conexão (0,1 a 0,2 s em todas), vários órfãos de uma vez e um arquivo de outro dono de verdade (só o filtro pelo nome foi testado).

**Como usar (testes):** `--link` nas duas janelas (ou os dois executáveis sem janela), com `--perfil 1` e `--perfil 2` (o endereço MAC do aparelho é derivado do perfil e dois aparelhos com o mesmo MAC se recusam);
`--link-sock CAMINHO` escolhe outro ponto de encontro. Jogos de geração 4 (Diamond, Pearl, Platinum, HeartGold, SoulSilver) conectam em `nds4` e os de geração 5 em `nds5`. Para repetir uma execução, use `POKE_CLOCK_EMU=1`
(o relógio do aparelho anda com o tempo emulado, não com o do PC). `POKE_WIFI_LOG=1` imprime o inventário do Wi-Fi e o tráfego do ar (linhas `air`).

**Na Union Room:** a atendente da Union Room fica no balcão do segundo andar do Centro Pokémon; dentro da sala os jogadores aparecem pelos beacons, uma conversa abre o menu (cumprimentar, desenhar, batalhar,
trocar, recordes, girar) e a troca segue o fluxo normal do jogo. A Union Room só aceita batalha com dois Pokémon de nível 30 ou menos; a batalha com qualquer nível é no Coliseu (outro atendente do balcão).
O mesmo treinador nos dois lados (o caso dos perfis 1 e 2 do mesmo jogo) funciona: troca e batalha passam com saves iguais ou diferentes. As falhas que apareceram no Black contra si mesmo em 25/11/2026 eram do piloto de teste, não do link (ver o estado abaixo).

**Estado em 25/11/2026:** a **troca da Union Room foi conferida nos saves em todos os pares**: geração 4 (Diamond, Pearl, Platinum, HeartGold e SoulSilver: os 20 pares ordenados entre jogos diferentes e os 5 do mesmo jogo) e geração 5 (Black, White, Black 2 e White 2: os 12 pares entre jogos diferentes, com qualquer um dos dois lados iniciando, e os 4 do mesmo jogo). Nos pares do mesmo jogo, cada lado oferece um Pokémon diferente. A **batalha da geração 4 funciona pelo Coliseu** (o atendente mais à direita do balcão; em HeartGold/SoulSilver, o quinto contando da parede esquerda), sem restrições, nos 19 pares testados. **A batalha da geração 5 também funciona** (25/11/2026): ao escolher Battle, Battles for two e Confirm, a Union Room leva os dois jogadores a uma arena, que é um **mapa jogável** (não uma tela parada): é preciso falar com o juiz ("Please take your designated position and start the battle") e andar até as marcas do campo, A à esquerda e B à direita; aparece então a escolha dos Pokémon (tocar nos Pokémon e em CONFIRM) e os dois lados chegam ao menu FIGHT, com os turnos iguais nas duas telas, o fim da batalha (WIN/LOSE e "The Battle Video has been saved") ou a desistência (RUN, YES) e a volta à arena. Testada em 25/11/2026 pelo piloto automático nos 16 pares (os 12 entre jogos diferentes e os 4 do mesmo jogo). O Black contra si mesmo falhou em duas tentativas com o relógio de partida fixo em 12:00 e chega à arena e ao FIGHT em todos os relógios testados (12:00 a 12:02 na batalha, 12:00 a 12:06 na troca) depois de corrigir duas falhas do piloto de teste (o outro avatar escondido a duas casas pela máscara do próprio sprite e a marca verde de entrada confundida com o outro jogador): o que falhava era a perseguição do avatar feita pelo piloto, não o link nem a batalha. Regressão com o Black iniciando: 19 de 19 trocas e 9 de 9 batalhas. Em 26/11/2026 o usuário também jogou à mão uma batalha de Black contra Black com dois saves diferentes, em janelas de verdade, sem problemas. Até esse dia a documentação dizia que a batalha da geração 5 "parava na arena": era o piloto de teste, que parava de apertar botões ao ver a arena. Quem repetir os testes: o primeiro jogador a entrar na Union Room só vê o outro algumas centenas de quadros depois de ele entrar (quem entra depois o vê na hora); isso é normal e igual em todas as versões.

**Infravermelho da geração 5 (26/11/2026):** em Black, White, Black 2 e White 2, o item **IR** do C-Gear funciona entre as duas janelas conectadas pelo "Sem fio local" **sem ir à Union Room**: na tela de toque, abra IR e escolha Battle, Trade, Friend Code Exchange ou Feeling Check nas duas janelas (o jogo pede para salvar antes: responda YES). O dispositivo de infravermelho do cartucho passa os quadros de um jogo ao outro pelo mesmo link, e o rádio leva o resto, como no aparelho. Verificado nos 16 pares ordenados dos quatro jogos: a troca (15 confirmadas por bytes; a de Black 2 com Black 2 trocou na tela, mas esse save só tem dois Pokémon e um não pode sair do grupo (move de HM), então os dois lados ofereceram o mesmo Pokémon), o Friend Code (16 de 16: os dois lados registram o outro), a batalha (16 de 16 chegam ao comando de luta) e o Feeling Check (16 de 16 chegam ao minijogo; no teste manual passa do Rhythm Check ao Sync Check). Protocolo, desenho, resultados por par e limites em `plano-infravermelho-gen5-2026-11-26.md`.

**Limitações conhecidas:** **janela:** com duas janelas de verdade e o link, o tempo do par vai por memória compartilhada (ver acima) e o par segura o tempo real: Black × White 59,84 a 59,88 quadros/s com 0 a 10 faltas de som em 50 s, HeartGold × SoulSilver dentro da Union Room 59,83 a 59,85 com 0 a 8 em 150 s, e a emulação por quadro caiu de 30% a 37% (de ~9,9 para ~6,2 ms) com 99,8% menos chamadas de sistema. Exceção medida: no Black 2 × White 2, numa cena 3D pesada (quadros ~880 a 1.130 de uma partida, 12 a 13 ms de emulação por quadro), metade das rodadas espera o par 4 a 7 ms por quadro (contra 2 a 3 nas outras) e passa a ~59,4 quadros/s com ~120 faltas de som, uma rajada de uns 2 s; a causa não foi achada (não é o W: 4.096 não muda; nem o posicionamento nos núcleos, que só piora com dois núcleos irmãos, 58,1 quadros/s). Com os dois jogos forçados no MESMO núcleo lógico a espera ativa chegou a 7,6 quadros/s; hoje ela gira poucos µs e cede a CPU, e esse caso extremo dá ~36 quadros/s (o original, sem espera ativa, dava ~15). Medidas e experimentos em `plano-conexao-ds-2026-11-17.md`, F2.8. Para testar com duas janelas use perfis diferentes: com o mesmo perfil o endereço MAC é igual e o link recusa a conexão ("O outro jogo tem o mesmo endereço"). **desempenho na batalha da geração 5:** sem janela e com a máquina livre, o par conectado (White×White 2, W = 2.048) roda a 1,66x na arena e 1,54x no menu de luta (medido em 26/11/2026), acima da meta de 1,3x do projeto; com outros programas disputando a CPU cai para perto de 1,0x (as medidas de 25/11/2026 foram feitas assim); com janela (vídeo, som e vsync) ainda não foi medido; cerca de um terço de cada núcleo vai para chamadas de sistema do lockstep (socket e espera), e uma janela maior as reduz (lote medido junto: W = 2.048 dá 1,53x na luta, 4.096 dá 1,83x, 8.192 dá 1,95x e 16.384 dá 2,29x), mas todo evento do rádio tem de durar pelo menos 2W e o quadro real mais curto (o ACK, 152 µs) limita W a cerca de 5.000 ciclos, então o W fica em 2.048 enquanto a meta for atendida; o canal de rádio é deduzido do que o jogo programa no chip (o firmware sintético traz as tabelas por canal; os jogos usam os canais 1, 7 e 13), mas as duas janelas ainda precisam estar no mesmo canal para se ouvir, como no aparelho; `VCOUNT` (alinhamento do vídeo) é aceito, mas a ambiguidade do valor escrito não foi conferida no oráculo; sem estatísticas de recepção; o ACK dos quadros individuais não é modelado (todo quadro dá certo); o
infravermelho e o Download Play (Poké Transfer) estão fora desta etapa; Pal Park e Poké Transfer dependem de decisão posterior.
