# Plano: infravermelho (C-Gear > IR) da geração 5 entre duas janelas

Data: 26/11/2026. Continuação de `plano-conexao-ds-2026-11-17.md` (a conexão pelo Wi-Fi local, fases F0 a F4). Este plano trata só do **menu de infravermelho do C-Gear** de
Pokémon Black, White, Black 2 e White 2: trocar, batalhar, trocar Friend Codes e fazer o Feeling Check sem ir ao andar da Union Room do Centro Pokémon. O Poké Transfer
e o Pal Park ficam para depois que esta parte estiver validada por inteiro (decisão do usuário).

## 1. O que o jogo oferece

O C-Gear tem três modos. O de **IR** tem quatro opções (todas pedem para salvar o jogo antes): **Battle** (batalha rápida com o time atual; depois "Battles for Two" ou
"Battles for Four" e a regra: Single, Double, Triple ou Rotation), **Trade** (troca com os Pokémon do grupo e das caixas), **Friend Code Exchange** (cada lado registra o
outro no Friend Roster) e **Feeling Check** (minijogo de toque que dá a compatibilidade). O modo Wireless (Entralink e Xtransceiver, só verificados no fim: ver os limites) e o Wi-Fi (Game Sync, que precisa do
servidor) não são deste plano. Fonte do que cada opção faz: página do C-Gear da Serebii; o resto foi **medido nos jogos**.

## 2. O que o hardware faz (medido no código do Black)

Os cartuchos de HeartGold, SoulSilver, Black, White, Black 2 e White 2 trazem um transceptor de infravermelho no mesmo barramento SPI do save (AUXSPI). O motor já respondia
ao ID desse dispositivo (como o melonDS, que deixa `TODO: emulate actual IR comm`); **não existe oráculo para a comunicação**, então o protocolo foi lido do código do próprio
jogo (a camada de IR do ARM9, a partir de `0x0217A5xx` no Black), com um registro das transações do AUXSPI (`-DPOKE_IRLOG`, `POKE_IR_LOG=arquivo`: comando, bytes enviados, bytes
devolvidos, `pc` e `lr` do ARM9).

O primeiro byte de cada transação escolhe o que responde:

| Comando | O que é | Formato |
| --- | --- | --- |
| `0x00` | repassa o resto à memória de backup (a Flash do save) | como sempre |
| `0x08` | ID | devolve `0xAA` |
| `0x02` | **escrever** um quadro | os bytes do quadro vêm depois do comando, até a transação terminar |
| `0x01` | **ler** o quadro mais antigo | o primeiro byte devolvido é o comprimento `n` (de 0 a 181; acima disso o jogo trata como 0), depois os `n` bytes; com `n = 0` o jogo ainda lê um byte a mais |

O dispositivo é **transparente**: os bytes vão e voltam como estão. O que o jogo faz por cima, e que o motor não precisa saber:
- os pacotes de dados têm um cabeçalho de 4 bytes (tipo, indicador e um CRC de 16 bits) e a carga; **todos os bytes saem com XOR `0xAA`** (o jogo aplica na saída e na entrada);
- o **ping** de busca é o byte `0x56` mandado cru (a cada ~26 quadros); depois do XOR do receptor vira `0xFC`, o tipo "ping"; quem recebe responde com um pacote de tipo `0xFA`;
- no Trade entre dois Black, cada lado mandou 1 ping, dois quadros curtos e 11 quadros de 118 bytes (os dados das equipes), e o resto foi tela de seleção como na Union Room;
- depois do IR, na batalha, a barra do C-Gear mostra o **rádio (WIRELESS) aceso**: o IR identifica o parceiro e o Wi-Fi local, que já tínhamos, leva o resto.

## 3. Desenho

Um quadro escrito por um jogo (comando `0x02`) vai pelo `dslink` ao outro e fica numa fila de até 8 quadros; a leitura do outro (comando `0x01`) devolve o mais antigo quando ele
já "chegou". Os dois aparelhos estão sempre "de frente um para o outro" (não há alcance nem ângulo).

- **Mensagem nova** `DSLINK_IR_TX` (a partir de `DSLINK_DATA`, junto de `WIFI_TX` e `WIFI_MAC`): `t` = instante em que o jogo terminou de escrever, em tempo do link; `c` = comprimento; carga = os bytes.
- **Tempo no ar:** um byte leva 10 bits a 115.200 bit/s = **5.818 ciclos do ARM9** (suposição: o chip não foi medido); o quadro fica disponível em `t + base + max(comprimento × 5.818, 2W)`.
  O piso de **2W** é o invariante do lockstep (todo evento do aparelho dura pelo menos 2W para chegar, para quem recebe nunca já ter passado do instante em que ele existe), então a
  entrega não depende do tempo de parede e **duas rodadas iguais dão os mesmos saves**.
- **Fila:** cheia, perde o mais antigo; quadro vazio ou maior que 181 bytes não entra; cartucho sem infravermelho (`save_ir` falso) não guarda nada.
- **Sem peça nova no rádio:** o Wi-Fi local (F0 a F4) segue como está; o IR só fornece o pareamento e os quadros do próprio IR.

## 4. O que foi implementado

- `systems/nds/src/cart.c`: o dispositivo (comandos `0x01` e `0x02` na camada do AUXSPI, `ir_fim`, `nds_ir_set`, `nds_ir_rx`) e o registro de depuração atrás de `POKE_IRLOG`.
- `systems/nds/src/nds.h`: `IR_MAXLEN`, `IR_QN`, `IR_CICLOS_BYTE`, `IrTx` e os campos da fila e da transação.
- `systems/nds/src/wifi_ar.h` e `wifi_ar.c`: `DSLINK_IR_TX`, `ar_ir_tx` (saída) e o tratamento na entrada (`pump`), ligados em `nds_link_init`.
- `systems/nds/tests/engine_test.c`: o dispositivo (escrita, leitura, tempo, fila cheia, comando desconhecido, sem saída) e o transporte (instante em tempo do link, base da conexão, piso de 2W,
  quadro inconsistente ignorado) e `systems/nds/mutations.py` (12 defeitos do IR, todos pegos).
- `docs/analise-referencias-2026-10-18/cenas/ds-pilotos/ir_par.py` e o tipo `irtroca`/`irbatalha`/`iramigo`/`irfeeling` do `par_ds.sh`: o piloto do menu de IR em dois processos reais.

## 5. Verificação

- **Unidade:** o `engine_test` do DS passa com os casos novos; o `dslink_test` também.
- **Mutação:** os 12 defeitos do IR e mais 11 do lockstep e do ar foram pegos (dois testes novos fecharam lacunas que escaparam).
- **Sanitizadores:** ASan e UBSan (clang 20, MSYS2 CLANG64) passam no `dslink_test` e no `engine_test`, sem relatório.
- **Determinismo:** a troca por IR de Black com White, rodada duas vezes, deu os saves dos dois lados **idênticos byte a byte**.
- **Jogo real, dois processos com `--link`:** ver a tabela abaixo (a prova da troca é por bytes, com `save45.py compare --max 649`; as outras opções são pela tela).

Resultados nos **16 pares ordenados** de Black, White, Black 2 e White 2 (A inicia, B responde; dois processos reais com `--link`, motores de produção; piloto `ir_par.py`, que sobe C-Gear > IR nas duas janelas):

| Opção | Resultado | Como foi conferido |
| --- | --- | --- |
| **Trade** | **16 de 16 confirmadas por bytes** nos dois saves (o Pokémon que sai de um save entra no outro, mesmo PID e espécie) | `save45.py compare --max 649`; o par Black 2 × Black 2 só fechou depois que o usuário encheu o grupo do Black 2 (antes o save tinha dois Pokémon e um tinha golpe de HM, que não sai do grupo: "It has learned an HM move. You cannot let it leave your party."; era regra do jogo, não do IR); agora o Volcarona de um lado e o Emboar do outro trocaram de save |
| **Battle** (Battles for Two, Single Battle) | **16 de 16**: os dois lados chegam ao comando de luta ("What will ... do?") | tela (`g5.luta` nos dois lados); o Black 2 e o White 2 gravam antes do menu e o piloto espera por isso |
| **Friend Code Exchange** | **16 de 16**: os dois lados mostram "Your friend has been registered in the Friend Roster! Registered Friends 1/32" | a caixa "Registered Friends" comparada com a do teste manual (diferença média de cor de no máximo 1 em 255) |
| **Feeling Check** | **16 de 16, o minijogo inteiro**: Begin Check, Rhythm Check (dez toques), Sync Check (dois polegares) e a tela de Results, com a mesma nota e o mesmo Rank nos dois lados (a imagem inteira das duas janelas é idêntica) | no piloto, o coração arco-íris da tela de baixo (6,4% de laranja e 6,5% de verde, que nenhuma outra fase tem) nos 32 lados; o ponto médio dos dois polegares vem de `tap` contínuo (ver o item do Feeling Check nos limites) |

Troca pelo IR entre jogos de versões diferentes (Black com White 2, Black 2 com White etc.) funciona da mesma forma que entre iguais. Tempos de uma troca completa: de 4 a 6 minutos de relógio com dois processos e o piloto de imagem.

## 6. Limites e o que falta

- A velocidade de 115.200 bit/s é suposição; nada observado depende dela (só o instante em que o quadro aparece para o outro jogo).
- **HeartGold e SoulSilver** têm o mesmo dispositivo (para o Pokéwalker): o relé funciona entre duas janelas mas não há nada do outro lado; o Pokéwalker em si não é deste plano.
- **Pass By mode** (IR com o aparelho dormindo) não foi tratado.
- **Battle:** as regras Double, Triple e Rotation também chegam ao comando de luta nos dois lados (Black × White e White 2 × Black 2; na Triple cada tela mostra três Pokémon de cada lado), e a batalha foi jogada à mão até o nocaute, a escolha do próximo Pokémon no lado derrotado, uma segunda rodada e a desistência (RUN), com os dois voltando ao mapa (Black × White). "Battles for Four" exige quatro jogadores e não se aplica a duas janelas.
- **Feeling Check:** o minijogo inteiro funciona, até a tela de Results (nota e Rank iguais nos dois lados). O Sync Check pede **dois polegares ao mesmo tempo**: a tela de toque do aparelho é resistiva e, com dois dedos, devolve o **ponto médio** deles; o jogo mostra os dois círculos e segue. O piloto reproduz isso com um toque contínuo que pula do polegar esquerdo (35,150) para o ponto médio (122,127) dos dois contornos. **No app, o botão direito do mouse fixa um dedo onde o ponteiro está (uma cruz branca marca) e o esquerdo é o outro dedo; o jogo lê o ponto médio** (`pen_point` em `systems/nds/src/main.c`; testes no `input_test`, 14 mutantes pegos; descrito em `docs/frontend-e-configuracoes.md`). Falta só jogar à mão numa janela de verdade.
- **Janela de verdade:** os testes são sem janela (dois processos sem janela, dirigidos por piloto); falta jogar à mão numa janela de verdade com o `.exe` do launcher regenerado (inclusive o segundo dedo do Feeling Check).
- **Modo Wireless do C-Gear:** o menu abre nos dois lados e o painel mostra "C-Gear Detected: YES", ou seja, o rádio vê o outro aparelho. O **Entralink** recusa dentro do Centro Pokémon ("You can't warp to the Entralink here!", regra do jogo) e **funciona ao ar livre** (os dois jogadores saem do Centro, abrem Wireless > Entralink e o jogo anuncia "... warped to the Entralink!" nos dois lados; o Entree abre com "Receive Pass Power" e "Check Status"). O **Xtransceiver** abre nos dois lados (vídeo de estática e "Searching for your friends...") mas **não achou o par em 70 s emulados, mesmo com os dois registrados como amigos pelo Friend Code por IR**; o rádio transmite durante a busca (milhares de escritas em `W_TXREQ_SET`), mas não há oráculo para dizer se o jogo exige algo que não emulamos, e o recurso fica como aberto. **Investigado em 27/11/2026 (Black × White, registro do ar e do IR; sem resolver):** (1) na busca os dois jogos só trocam **beacons** (quadro 0x0080 de 192 bytes, canais 1, 7 e 13 em rodízio, uns 12 por canal em ~107 s emulados) e **cada beacon chega ao par** (100% dos transmitidos foram recebidos e guardados pelo outro lado); não há sondagem, autenticação, associação nem dados. (2) O beacon é **idêntico em estrutura ao da Union Room** (elemento do fabricante Nintendo, OUI 00-09-BF; ggid 0x1380; o nome do jogador em UTF-16, a saudação "Hello!" e um ID de 4 bytes por jogador); na Union Room, depois de ouvir o par, o jogo autentica (0xB0), associa (0x00) e entra no ciclo de dados (22 mil trocas), no Xtransceiver nunca tenta, então **a decisão de não conectar é do jogo, depois de ler o beacon**. (3) Registrar os amigos pelo Friend Code por IR não muda nada no rádio. (4) Os quadros de IR dessa troca levam o **endereço MAC de cada aparelho** (00:09:BF:00:00:0N) e um ID de 4 bytes por jogador (4d 94 39 05 num lado, 5c 7b 43 0e no outro), que não aparecem com esse valor nos beacons (cujos IDs são outros); a regra com que o jogo casa o beacon com o Friend Roster não está nos dados que vimos. Próximos passos, se for retomado: desmontar o código do jogo que consome a lista de varredura (rastrear no ARM9 as leituras do anel de recepção depois de cada beacon e ver qual comparação falha) ou conseguir um oráculo (duas instâncias do melonDS com o mesmo par de saves). **Reinvestigado em 4/12/2026 (Black 2 × White 2, saves de treinadores diferentes, registrados como amigos pelo IR: "Registered Friends 1/32" nos dois; ainda sem resolver):** (1) **O endereço MAC não é a causa:** os quadros de IR (mascarados com XOR 0xAA; o log vem do `POKE_IR_LOG` com `-DPOKE_IRLOG`) levam `00:09:BF:08:00:01` (Black 2) e `00:09:BF:09:00:01` (White 2), e são exatamente os endereços do emissor e do BSSID dos beacons da busca. (2) Cada quadro de IR traz dois IDs de 4 bytes (`2d 3a 04 08` do Black 2 e `25 bf 51 27` do White 2); eles **não** aparecem nos beacons, cujos campos próprios de cada treinador são outros (`08 24 08 3e` e o `08 24` antes do nome "Michael" no Black 2; `93 df 53 55` e o `93 df` antes de "Antonio" no White 2). (3) Rastro de 6 milhões de instruções do ARM9 do White 2 durante a busca: nenhum dos quatro valores de 32 bits (nem nas duas ordens de bytes) passou por r0 ou r1, e o código ficou quase todo em 0x207A000, 0x1FF8000 e 0x2070000 (provavelmente a animação de estática); a comparação, se existe, é por byte ou fora dessa janela. (4) Com os perfis 1 e 2 do White 2 (cópias do mesmo treinador) os dois beacons saem idênticos (mesmo nome e mesmos IDs, só o MAC e um contador mudam), caso degenerado que não vale como teste. A busca continua em "Searching for your friends..." depois de mais de 2 minutos emulados. Para avançar faltam o oráculo (duas instâncias do melonDS) ou desmontar a rotina que lê a lista de varredura (os endereços de rastro acima são o ponto de partida; o `capstone` está instalado no Python).
- **Xtransceiver, rastreio das leituras do ARM9 (6/12/2026; ainda sem resolver, mas o defeito deixou de ser "não sei onde"):** com Black 2 (Michael) × White 2 (Antonio), os saves de 26/11 com os amigos registrados pelo IR (`build/tmp/ds-irmat/live/ir_Black2_White2_friend_iramigo3/a.sav` e `b-perfil2.sav`), motores `-DPOKE_TRACE`, o vigia `POKE_WATCHR` (agora por janela: `GRUPO_ENV_<i>` no `grupo_ds.py`) e o comando `dump` da RAM. (1) **Os dados batem:** o Friend Roster fica no save em 0x23C08 (reserva +0x26000) e traz o nome do amigo, a saudação, o `93 df` (16 bits do ID que o beacon do White 2 repete antes do nome) e o resto do registro idêntico ao do beacon; a hipótese de IDs que não aparecem nos beacons estava incompleta. (2) **O caminho da aceitação do beacon foi achado e os dois jogos passam por ele inteiro** (endereços do Black 2; o White 2 tem a mesma função com deslocamento diferente): o callback da varredura (0x2174790, estado PARENT_FOUND) copia cada BSS de 0xC0 bytes; a validação 0x2174744 pede o game info entre 0x10 e 0x80 bytes e igual ao tamanho do usuário + 0x10, magic 1, **ggid igual ao do próprio jogo (0x1380)** e `(atributo & 3) == 1`; o callback 0x21734A0 chama a decisão 0x21733DC, que pede os bytes +7 e +5 do dado do usuário iguais a 0, o **CRC16 dos 0x6E bytes a partir de +2 igual ao u16 em +0**, o u16 em +2 igual ao do próprio jogo, o byte +4 igual ao modo do jogo (ou um gancho do jogo aceitar) e a capacidade do byte +6; e então guarda o beacon (memcpy de 0xC0 bytes) numa lista de até 16 entradas com validade de 600 quadros. Todos os valores lidos passaram. (3) **O que não aparece:** nenhuma leitura do ARM9 das entradas guardadas além da conferência de BSSID da própria biblioteca, em ~3000 quadros de busca; o MAC (já descartado), o RSSI (fixo em 0x4080 pelo chip emulado) e o conteúdo do beacon deixam de ser suspeitos. O defeito está depois da biblioteca aceitar o beacon: na lógica do jogo que consome a lista (e a casa com o Friend Roster) ou no que a dispara. O "C-Gear Detected" continua assimétrico (nesta rodada o White 2 diz YES e o Black 2 NO) mesmo com os dois aceitando o beacon na biblioteca. Próximos passos: rastrear a EXECUÇÃO do ARM9 (comando `trace`) durante a busca para achar a função do jogo que chama a API da lista e ver o que ela espera, ou o oráculo (duas instâncias do melonDS).
- As posições do botão IR no C-Gear mudam com o jogo: Black (65, 58), White (65, 93), Black 2 e White 2 (68, 60), na tela de toque.
