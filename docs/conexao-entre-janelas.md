# Conexão entre janelas (troca de Pokémon)

Quando duas janelas de jogos da **mesma geração** estão abertas, elas simulam o cabo link dos consoles, e o jogador pode trocar Pokémon
entre elas. Vale para Game Boy, Game Boy Color e Game Boy Advance. O DS não tem a conexão: o Wi-Fi e o infravermelho dele não são simuláveis
nem verificáveis aqui, e o código foi removido.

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

**Ponto de encontro.** Cada geração tem um socket Unix em `$XDG_RUNTIME_DIR/pokemon-native/link-<geração>.sock` (tipo `SOCK_SEQPACKET`,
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
- **Terceira geração, na tela (13/11/2026):** `cenas/troca_gen3.sh` e `troca_todas.sh 3`: os **25 pares ordenados** entre Ruby, Sapphire, Emerald, FireRed e LeafGreen (cada jogo com ele mesmo, os dois sentidos e os pares entre Hoenn e Kanto) conferem pelos bytes do grupo: a 6ª posição do líder foi para a 2ª do outro e vice-versa, com o PID e o treinador originais do outro lado e o resto do grupo igual. Na tela: "Bye-bye", a animação do cabo, "RoC sent over...", "Take good care of..." e "SAVING...". **Foi aqui que apareceu o N5-23** ("Link error" ao entrar na sala, consertado em `6f1733b`; ver [Defeitos e lições](#defeitos-e-lições)). Os saves do FireRed e do LeafGreen estão no Cable Club de Celadon diante da atendente do **meio** (a Union Room, sem fio: "your Wireless Adapter is..."); o roteiro anda 4 passos até a do cabo, à direita. O Emerald como líder só mostra a lista de escolha depois do quadro 3.800, e o líder de Hoenn espera o FRLG, que chega ao balcão mais tarde: por isso os apertos da sala começam num quadro comum (4.500).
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
| DS | não se aplica | não implementado |

Também há `make GAME=<Jogo> e2e-link` (Xephyr): abre duas janelas (perfis 1 e 2), confere que as duas mostram "conectado com ..." e que
fechar uma faz a outra voltar a "aguardando outro jogo". Passa em Red, Gold e Ruby.

**Conexão entre jogos diferentes, medida em 11/11/2026 (Windows, sem janela, `--link`):** Red↔Blue, Red↔Yellow, Gold↔Crystal, Gold↔Silver, Silver↔Crystal, Ruby↔Sapphire, Ruby↔Emerald, Ruby↔FireRed, FireRed↔LeafGreen e Emerald↔LeafGreen conectam pelo ponto de encontro padrão em 0,2 a 0,9 s; Red↔Gold, Red↔Crystal e Yellow↔Silver (a **Time Capsule**) conectam com um `--link-sock` comum, e sem ele esperam os 10 s previstos (cada geração tem o seu socket). A **troca jogada na tela** foi feita de verdade em todos os pares das três gerações e na Time Capsule (13/11/2026, ver acima); a conexão sem janela, por si, só prova o aperto de mão e o lockstep. Mystery Gift ficou de fora. **Time Capsule (27/10/2026):** o motor não bloqueia a conexão entre Red, Blue e Yellow e Gold, Silver e Crystal, mas cada geração usa o seu ponto de encontro; abra as duas janelas com o mesmo `--link-sock CAMINHO` (medido: Red e Crystal conectam em 0,17 s, e esperam o limite de 10 s sem isso). **A troca de verdade pela Time Capsule foi feita em 13/11/2026** (18 combinações, ver acima). Batalhas por cabo não foram
testadas. As trocas reais foram feitas com jogos novos criados para o teste (saves numa pasta de rascunho), nunca com os saves do usuário.

## Defeitos e lições

- **"A troca nunca conecta" não era do motor.** Na primeira geração faltava a Pokédex, os dois jogadores precisam chegar quase juntos e a mesa
  da sala exige virar o personagem; na terceira, a Pokédex e dois Pokémon. Antes de culpar o motor, ler o código do jogo.
- **"Link error" ao entrar na sala de troca do GBA era do motor (N5-23).** O jogo exige 9 transferências entre dois VBlanks (`gLinkStatus`, bit 16 = LAG_MASTER), e uma chamada longa do BIOS (a descompressão do tileset da sala, 228.630 ciclos) era cobrada numa instrução só, sem atender o cabo. Achado ligando um registro de PC e de `gLinkStatus` ao motor e lendo o tratador de erro do jogo (o `desm.py` no scratchpad não ficou no repositório); consertado em `6f1733b`. O sintoma (os dois jogos falam normalmente e, uns 260 quadros depois do último pacote, os dois mostram o erro) parecia defeito do cabo.
- **Troca com um Pokémon só não exercita o cabo (N5-24).** O escravo descartava a partida seguinte do mestre quando ela chegava com a anterior em curso; com poucos bytes quase nunca acontecia, e as trocas feitas antes com um Pokémon implantado passaram. Com o grupo cheio de 6 (uns 400 bytes) 16 de 4.843 transferências sumiam e o Pokémon recebido chegava com o apelido deslocado, e o resultado variava de uma execução para a outra. Teste a troca com o grupo cheio e confira a estrutura inteira de cada Pokémon, não só a espécie. Achado comparando o que o mestre mandou com o que o escravo recebeu, byte a byte, com um registro temporário na serial.
- **A hora real muda a troca da segunda geração.** O mesmo par com o mesmo roteiro completou numa execução e cancelou na seguinte; com `--clock` fixo duas execuções ficam idênticas quadro a quadro. Fixe o relógio (`PAR_ARGS`) em qualquer roteiro de troca.
- **BFS de rota precisa do mapa na chave.** Os scripts de teste que andam pelos jogos erraram por usar só (x, y) como estado: as coordenadas se
  repetem entre mapas e portas nunca eram detectadas. A chave precisa incluir o identificador do mapa e a detecção de porta precisa esperar o
  mapa novo carregar (pelo menos 40 quadros).
- **Eventos de história bloqueiam a rota** (a mãe intercepta na saída norte de Littleroot, a May bloqueia a saída sul de Oldale): é preciso
  passar pelos diálogos primeiro.
