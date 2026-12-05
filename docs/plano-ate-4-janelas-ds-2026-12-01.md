# Plano de ação: até 4 janelas simultâneas no Nintendo DS (1/12/2026; revisado em 2/12/2026)

Plano escrito a pedido do usuário (1/12/2026): "suporte a até 4 telas simultâneas conectadas localmente nos jogos de Nintendo DS, de forma que todas as mecânicas que se aproveitam disso,
como a Union Room e o Pokéathlon, sejam validadas". **Estado (2/12/2026): as decisões D1 a D9 foram aceitas como recomendadas (seção 2) e a implementação foi feita no que os saves de hoje permitem (seção 13): o MAC por jogo e perfil, o grupo de até 4 janelas, o chip com a fila de 16 e a Union Room de 2, 3 e 4 janelas nas gerações 4 e 5, tudo com teste. Falta o que depende de saves que só o usuário pode posicionar (seção 9) e o que ficou para depois (seção 13).** Ele **continua** o
[plano da conexão entre duas janelas](plano-conexao-ds-2026-11-17.md), que deixou o grupo de 4 como "caminho futuro" (seção 4.10 e decisão D8) e cuja base está feita e verificada: o chip de Wi-Fi, o link
`dslink` de um par, a Union Room, a troca e a batalha das gerações 4 e 5, o Pal Park e o Poké Transfer. As regras daquele plano valem aqui sem ser repetidas: a **regra de independência** (seção 2.2: o melonDS
é só oráculo, nada de copiar código), a **estratégia de testes** (seção 5), as **convenções das fases e a regressão obrigatória** (seção 6.0, oito itens) e o **modelo de ficha de tarefa** (seção 7).

Convenção de fontes: **[M]** medido (por execução; quando vem de um documento do projeto, ele é citado), **[D]** documentação pública, **[R]** lido no nosso repositório, **[H]** hipótese ainda não
verificada. **Nenhuma medição nova foi feita para escrever este plano**; o que é conta ou palpite está marcado, e é exatamente isso que a seção 6 transforma em teste.

## 1. Resumo executivo

**Objetivo.** Até 4 janelas do DS no mesmo PC, ligadas pelo "ar" simulado (sem rede), de modo que cada recurso do jogo que aceita mais de duas pessoas funcione e seja **provado por cena
automática**, com a bateria de duas janelas continuando igual byte a byte.

**Decisões aceitas (seção 2).** Malha de pares (D1); teto de 4 (D2); MAC por jogo e perfil, condicionado a uma medida (D3); quem abre o menu segura as outras, com aviso de quem (D4); infravermelho e
Download Play só entre pares (D5); só o jogo como oráculo (D6); você fornece as cópias dos saves (D7); jogos diferentes da mesma geração no mesmo grupo (D8); aviso de CPU e segue (D9).

**Desenho (seção 5).** Cada janela mantém até 3 conexões, uma por outra janela, e cada conexão é o `DsLink` que já existe e já foi testado. Uma camada nova, o `DsGroup`, difunde cada quadro do ar a todos os
pares, entrega os que chegam de vários pares numa **ordem fixa**, limita o avanço ao **menor** tempo entre os pares e dá ao grupo **uma só linha do tempo**, com a entrada de uma janela nova em duas fases (barreira).
O chip já foi escrito para isso (distingue os filhos pelo número de associação, AID), mas nunca foi exercitado com mais de um filho.

**Duas coisas vêm antes de tudo.** (1) **F0, as medidas:** o custo de CPU de 4 motores, o que cada recurso aceita (só o Multi de 4 do Coliseu está confirmado como exigindo 3 ou mais aparelhos) e o efeito de
mudar o MAC. (2) **F1, a identidade por jogo e perfil:** hoje o MAC só depende do perfil, então SoulSilver e HeartGold, cada um no perfil 1 (os seus saves de verdade), têm o mesmo endereço e **não se ligam nem
com duas janelas**. A F1 conserta isso e é entregue sozinha, antes do grupo.

**O que "validado" quer dizer aqui.** Para cada recurso que aceita 3 ou 4 pessoas (ou que muda quando há mais gente na sala), uma cena automática de 3 janelas e uma de 4, em duas rodadas iguais, com **prova pelos
bytes dos saves** quando o jogo grava e **pelas telas dos quatro lados** quando não grava, e com os saves de quem não participa **iguais** aos de antes. O que o jogo **não** oferece em grupo fica registrado como
"sem multijogador local", com a evidência, em vez de ficar sem resposta.

**Como as dúvidas viram testes.** A seção 6 lista 22 dúvidas, cada uma com o teste que a responde e o que muda no plano conforme o resultado; a seção 7 é o catálogo desses testes por camada; a seção 8 dá a
cadeia de testes e a prova de pronto de cada recurso.

**Fora do escopo:** 5 aparelhos (a Union Room e o Spin Trade de 5; o manual de Black 2 e White 2 fala em até 5), internet e Nintendo Wi-Fi Connection, infravermelho entre mais de dois (é um canal físico frente a
frente), mais de um receptor no Poké Transfer, o link do Game Boy, do Color e do GBA (não muda uma linha), o 3DS.

**Ordem.** F0 medir → F1 identidade (entrega própria) → F2 o grupo → F3 o ar e o chip com vários → F4 pilotos de N janelas → F5 geração 4 ‖ F6 geração 5 → F7 interface e launcher (em paralelo a partir da F3) → F8 endurecimento e entrega.

## 2. Decisões (aceitas em 2/12/2026)

| # | Decisão | Escolha aceita | O que isso significa na prática |
| --- | --- | --- | --- |
| D1 | Topologia | **Malha de pares**; memória compartilhada única só se a medida de CPU (F0.5) reprovar | até 3 `DsLink` por janela, um por vizinho; uma janela que cai derruba só a conexão dela |
| D2 | Teto | **4 janelas** | uma 5ª janela recebe `BUSY` com o aviso "grupo cheio"; a constante tem nome e as estruturas não impedem 5, mas 5 não é validado; Union Room e Spin Trade de 5 ficam sem cobertura |
| D3 | Identidade e perfis | **MAC por jogo e perfil**, condicionado à medida F0.2; se a medida mostrar efeito no jogo, vale só entre jogos iguais, com aviso nos outros | SoulSilver 1 e HeartGold 1 passam a se ver sem trocar de save; o perfil continua sendo o save do jogo e **não muda** (o `--perfil auto` e o launcher ficam como estão); o mesmo jogo duas vezes continua pedindo perfis diferentes |
| D4 | Pausa (menu Esc) | **Todos esperam** quem abriu o menu, com aviso de quem | o aviso nomeia o jogo e o perfil de quem pausou |
| D5 | IR e Download Play em grupo | **Só entre pares** | o quadro de IR vai só às janelas que também estão no modo IR; o Download Play não muda |
| D6 | Oráculo de N instâncias do melonDS | **Só o jogo** como oráculo; decidir de novo depois da F3 | sem comparação byte a byte com emulador de referência; a prova é o jogo aceitar ou recusar e os saves |
| D7 | Saves de teste | **Você fornece** cópias nos pontos certos | sem o save a linha fica "não validada", escrita como tal |
| D8 | Jogos diferentes no grupo | **Permitir** (mesma geração) | D, P, Pt, HG e SS juntos, ou B, W, B2 e W2 juntos; gerações diferentes não se veem (`nds4` e `nds5`) |
| D9 | Máquina que não sustenta 4 | **Aviso no launcher e segue** na velocidade do mais lento | sem "modo leve" e sem limite automático do grupo |

**Escolhas deste plano (minhas, revogáveis).** **N1:** a F1 (identidade) é entregue **sozinha e antes** do grupo, porque conserta já o caso de 2 janelas. **N2:** a entrada de uma janela no grupo é em **duas fases, com
barreira** (5.5), e não só "adotar o maior tempo", porque a segunda forma deixa uma brecha de quadro no passado. **N3:** o desempate da ordem de entrega usa os 24 bits baixos do MAC do emissor, que são únicos pela D3.
**N4:** todo teste mexe só em **cópias** de saves; os originais têm o hash conferido antes e depois.

## 3. Estado de partida: o que existe e o que falta [R]

| Peça | O que há hoje | O que falta para 4 |
| --- | --- | --- |
| Chip: ciclo multijogador (`wifi_mac.c`) | O filho com AID responde no intervalo do seu número (`(10 + Tc) µs` por filho de AID menor, contando a máscara do CMD); o pai fecha com o ACK e a lista dos que faltaram (`W_CMD_STAT`, um byte por filho, AIDs de 1 a 15). O `engine_test` já cobre **um pai e um filho** (100 rodadas) e o intervalo do segundo filho pela máscara | Nunca exercitado com **três** filhos nem com máquinas diferentes para cada AID: ordem das respostas, ACK com ausentes, CMD repetido, filho que sai no meio |
| Chip: recepção | Fila de 4 quadros ordenada pelo início; quadro igual em início fica na **ordem de chegada**; o excesso da fila some em silêncio; um quadro que começa com o chip já recebendo outro se perde | Com 3 emissores a ordem de chegada depende da pressa de cada processo: precisa de desempate fixo e de fila maior com contador do que se perdeu |
| Ar (`wifi_ar.c`) | `ar_tx` manda cada quadro ao **único** par (`DSLINK_WIFI_TX`); `pump` entrega; `WIFI_MAC` recusa MAC igual | Difundir a todos os pares, saber de quem veio cada quadro, entregar em ordem fixa |
| Link (`dslink.c`) | **Um** par por janela: um `fd`, `peer_t`, `base` (o tempo 0 é o instante da conexão, alinhado ao quadro), página de tempo compartilhada de 2 vagas, tempo limite de 10 s, pausa, `BUSY` para o segundo que chega; um ponto de encontro por geração (`nds4`, `nds5`) | Vários pares, uma só linha do tempo, ponto de encontro que deixe 4 janelas se acharem, entrada e saída de janela no meio |
| Motor (`main.c`, `nds.h`) | `nds_link_limit` limita ao `peer_t + W` do único par; `link_waiting`; título e avisos de um par | Limite = mínimo entre os pares; título e avisos para vários; pausa e queda por par |
| Identidade | MAC `00:09:BF:00:<papel>:<perfil>` (o receptor do Poké Transfer tem papel 1); dois iguais se recusam; o MAC está no bloco de Wi-Fi do firmware, com CRC16 conferido pela biblioteca do jogo; `POKE_FW_MAC` troca o MAC só para medir | **Já com 2 janelas:** dois jogos diferentes, cada um no perfil 1 (o save de verdade de cada um), têm o mesmo MAC e se recusam ("o mesmo perfil: use perfis diferentes"). O perfil é o **save** do jogo (`<jogo>.sav`, `<jogo>-perfil2.sav`...), então "trocar de perfil" para fugir do MAC abriria outro save. A identidade da ligação tem de deixar de depender só do perfil (D3). A medida do efeito de mudar o MAC (F0.6 do plano anterior) **nunca foi feita** |
| Testes e pilotos | `dslink_test` (um par), `engine_test` com duas máquinas no mesmo processo (`G` e `H`), `live.py serve A B`, `lv.Live` com os lados a e b, `drive()` com dois geradores, `par_ds.sh`, `medir_lockstep.sh`, o ensaio `link_ensaio` | Tudo isso para N (3 e 4) |
| Oráculo | O melonDS não é determinístico no multijogador local e o executor determinístico de duas instâncias (`mp2_mel.cpp`) **nunca foi escrito**; só existe o `palpark_mel.cpp` (uma instância) | Nada (D6: só o jogo) |
| Desempenho | O par roda a 1,5x a 1,7x do tempo real sem janela (White × White 2, W = 2.048) e com folga a 1x com janela [M, conexao-entre-janelas.md] | Medir 3 e 4 motores (F0.5) |
| O que já é de 2 e não muda | Pal Park (slot 2, uma janela), Poké Transfer (distribuidor mais um receptor), infravermelho do C-Gear | Regressão: têm de continuar iguais com mais janelas abertas e com os MACs novos |

## 4. As mecânicas que se aproveitam de mais de duas janelas

Fonte: a pesquisa de 18/11/2026 (seção 3.1.1 do plano anterior; a Bulbapedia e o Project Pokémon recusam leitura automática, então parte vem de resumo de busca, marcada [busca] lá) mais o que
foi medido nas fases de 2 janelas. **O que está em branco é de verdade desconhecido**; a F0.3 e a F0.4 o preenchem.

### 4.1 Geração 4 (Diamond, Pearl, Platinum, HeartGold, SoulSilver)

| Recurso | Jogos | Pessoas | Cena de validação com 3 e 4 janelas | Prova |
| --- | --- | --- | --- | --- |
| Union Room: presença | os 5 | os presentes na sala | todas entram; cada uma vê os outros avatares (3 em 4 janelas); conversa pelo Easy Chat chega a todas | telas dos 4 lados; texto do chat em cada lado |
| Union Room: troca | os 5 | 2 (1 de cada vez) | duas das janelas trocam com as outras paradas na sala; depois outro par | bytes: o par troca, os saves das outras não mudam |
| Union Room: batalha | os 5 | 2, com restrições (2 Pokémon, nível até 30) | idem, uma batalha entre duas com as outras na sala | FIGHT nos dois; saves das outras iguais |
| Spin Trade | Pt, HG, SS | de 2 a 5 [busca] | 3 e 4 janelas no mesmo giro, cada uma com pelo menos 1 Ovo | bytes: os Ovos mudaram de dono, nos 3 ou 4 saves |
| Coliseu: batalha Multi | os 5 | 4 (2 contra 2), exige 3 Pokémon [busca] | 4 janelas: líder, três entram, escolhem os Pokémon e chegam ao FIGHT | FIGHT nos 4, turnos iguais, fim (vitória, derrota ou desistência); HP lido da memória como no `hp_dump.py` |
| Coliseu: outros modos | os 5 | não informa | primeiro com **2** (a batalha em dupla nunca foi testada), depois com o grupo | idem |
| Pokéathlon | HG, SS | **desconhecido** | a F0.3 e a F0.4 dizem se existe multijogador local e quantos; se existir, os eventos que o jogo oferecer | telas dos lados; pontos ou medalhas no save, se gravarem |
| Poffin (cozinhar) | D, P, Pt | **sim, em grupo** (provado em 4/12/2026 com 2, 3 e 4 janelas) | idem, na casa do Poffin | Poffins novos e bagas gastas nos saves |
| Concursos (comunicação) | D, P, Pt | **sim, o Super Contest ligado** (provado em 4/12/2026 com 2, 3 e 4 janelas, até o fim: Visual, Dance, Acting e os resultados) | idem | telas, resultados e o save |
| Subterrâneo | D, P, Pt | a bandeira é de 2; o "de 2 a 8" antigo não tinha fonte | a bandeira com 2 (regressão) e, se for local, o que mais houver | telas; save |
| Battle Tower e Battle Frontier multi | D, P, Pt | 2 humanos, dupla contra 2 treinadores do jogo | **não muda**; fica como regressão | igual ao que dá hoje |

### 4.2 Geração 5 (Black, White, Black 2, White 2)

| Recurso | Jogos | Pessoas | Cena de validação | Prova |
| --- | --- | --- | --- | --- |
| Union Room | os 4 | os presentes; formatos de batalha: não informa | presença com 3 e 4; troca e batalha entre dois com os outros na sala; os formatos que o jogo oferecer (simples, em dupla, em trio, rotação, Multi) com 2 e, se existir, com 4 | telas, bytes, FIGHT |
| Xtransceiver | B2, W2 | até 3 amigos, 4 no total (manual, p. 13) | 3 e 4 janelas. **Hoje o Xtransceiver nem acha o par com 2 janelas** (aberto desde a etapa do infravermelho): é pré-requisito | telas dos lados |
| Entralink e Funfest Missions | os 4 | um hospeda e os outros visitam; o manual fala em até 5 aparelhos no sem fio | anfitrião e 2 ou 3 visitantes, ao ar livre | telas e o que as missões gravam |
| Musical | B2, W2 | sem evidência de multijogador | só se a F0.4 achar | telas |
| Join Avenue | B2, W2 | assíncrona | não depende de janelas simultâneas | — |
| C-Gear IR, Poké Transfer, Pal Park | — | 2 | **não mudam**; regressão com 4 janelas abertas | igual a hoje |

### 4.3 Fechar as lacunas com duas janelas antes de ir a quatro

Várias linhas acima nunca foram tentadas nem com duas janelas (a batalha em dupla, o Pokéathlon, o Poffin, os concursos, o Subterrâneo, o Spin Trade com 2, o Xtransceiver). Se uma delas falhar com duas, a causa
pode ser do chip ou do jogo-par, e não do tamanho do grupo; só vale medir 4 janelas sobre o que já funciona com 2. A **F0.3** faz isso e, de quebra, diz quais recursos **não existem** como multijogador local
(e não entram na validação).

## 5. Desenho

### 5.1 Princípios

1. **Com um par nada muda.** A janela 2 abre o mesmo `DsLink`; só o nome do ponto de encontro ganha um sufixo. A prova é a **comparação por bytes** dos saves das cenas de 2 janelas, antes e depois (com o relógio
   fixo duas execuções iguais saem iguais, seção 2.1 do plano anterior), mais as matrizes que já passaram (teste **TC-PAR**).
2. **Reaproveitar o que está testado.** Um `DsLink` por par, com a página de tempo, o tempo limite e a pausa que já existem; o código novo é a camada de cima.
3. **Identidade é o endereço MAC, e tem de ser única por janela do grupo** (dois iguais se recusam, como hoje). A D3 o faz depender do jogo, do perfil e do papel, sem trocar ninguém de save.
4. **Uma linha do tempo para o grupo** (5.5) e **ordem fixa** onde vários pares entregam ao mesmo tempo (5.7): é o que mantém o determinismo.
5. **O ar é só difusão.** Cada receptor decide, olhando o próprio estado (rádio, canal, filtros), se ouve cada quadro, como hoje.

### 5.2 Topologias consideradas (D1: A)

| Opção | Como é | A favor | Contra | Veredito |
| --- | --- | --- | --- | --- |
| **A. Malha de pares** | até 3 `DsLink` por janela, um para cada outra | reaproveita o par testado; sem relé; cada par cai sozinho | 6 conexões no total; N-1 leituras de tempo por janela; ponto de encontro e linha do tempo comum | **escolhida (D1)** |
| B. Estrela com relé | todas se ligam à primeira, que repassa | 3 conexões; um ponto de encontro só | a primeira janela é ponto único de falha e faz o relé de quadros e de tempo; fechá-la derruba o grupo | descartada |
| C. Memória compartilhada única | uma região com uma vaga e um anel por janela, todas leem todas | sem socket nem relé | reescreve o transporte; Windows e Linux diferentes; entrada de janela mais delicada | **plano B**, só se a F0.5 reprovar a malha |
| D. Processo "ar" à parte | um servidor que todas as janelas procuram | simples de raciocinar | é um segundo programa para o jogador abrir | descartada |

### 5.3 Identidade: MAC por jogo e perfil (D3)

- **Formato.** `00:09:BF:<jogo>:<papel>:<perfil>`: os três primeiros bytes (o prefixo da Nintendo) não mudam; o **byte do jogo** sai do código de 4 letras do cabeçalho do cartão (uma tabela com os nove jogos e as
  variantes de região, não um hash, para a unicidade ser conferida por teste); o **papel** continua 0 (normal) ou 1 (receptor do Poké Transfer); o **perfil** é 1 a 4.
- **O que o jogo vê.** O MAC de cada save passa a ser **estável e próprio**: o mesmo save sempre tem o mesmo MAC, e um save de outro jogo, outro. Para os saves de hoje o valor muda **uma vez** (o byte do jogo
  era 0). A medida **F0.2** diz se isso muda algo: procura os 6 bytes do MAC dentro do save e da RAM depois de cada tela que fala de rede, e compara título, "continuar", Cartão de Treinador, Union Room e as
  configurações de Wi-Fi com e sem o MAC novo.
- **O que o MAC alimenta.** O bloco de Wi-Fi do firmware (**com o CRC16 refeito**, senão o jogo mostra "erro de comunicação"), o endereço dos quadros, a mensagem `WIFI_MAC` do link e o desempate da ordem de entrega (N3).
- **Se a F0.2 mostrar efeito.** Vale a opção (a) da D3: o MAC fica só por perfil e a ligação entre jogos diferentes no mesmo perfil continua recusada, com o aviso, mas agora o aviso diz o que fazer ("abra um
  deles em outro perfil: é outro save"). O efeito medido vai para `limitacoes-e-futuro.md`.
- **O aviso de MAC repetido** passa a dizer "o mesmo jogo e o mesmo perfil", que é o que sobra de colisão possível.

### 5.4 A malha: ponto de encontro e entrada

- **Ponto de encontro por identidade.** Cada janela escuta em `<geração>-<identidade>.sock` (ou `<--link-sock>-<identidade>` nos testes) e procura as outras. Com o MAC da D3 são até 5 jogos × 4 perfis × 2 papéis = 40
  identidades por geração; a F2.2 escolhe entre tentar cada caminho e **listar uma pasta de pontos de encontro por geração**, o que for mais barato e seguro nos dois sistemas.
  **Regra de quem liga:** a identidade **maior** conecta à menor, e a menor aceita; assim cada par tem uma conexão só, sem coordenar nada. Tentativas como as de hoje (a cada 2 s). Dois processos com a mesma identidade veem
  o caminho ocupado e recusam com o aviso de hoje.
- **Quem pertence ao grupo.** O `HELLO` ganha o **identificador do grupo** (um número sorteado na primeira conexão e herdado por quem entra), o MAC, o nome do jogo, o perfil e o **tempo do grupo** que a janela conhece.
- **Dois grupos que se encontram.** Duas janelas de grupos diferentes (identificadores diferentes) e ambas já com pares **não se juntam**: `BUSY`, com aviso. Janelas do mesmo grupo se ligam livremente (é o que
  acontece quando duas entram quase juntas: as duas herdaram o identificador da mesma janela). **Grupo cheio** (4 janelas): `BUSY` com "grupo cheio".
- **Saída e queda.** Um par que cai fecha só aquela conexão; o resto do grupo segue (o jogo da janela que perdeu o par mostra o erro dele, como hoje). Reconectar é entrar de novo (5.5).

### 5.5 A linha do tempo única do grupo e a entrada em duas fases **[Opus decide antes, com prova escrita]**

**O problema.** Hoje o tempo 0 do link é "o instante da conexão" em cada lado, alinhado ao começo de um quadro. Com 3 pares, se cada um escolhesse a sua base na hora em que conectou, os quadros de dois vizinhos
deixariam de ser comparáveis e a ordem entre eles ficaria errada.

**Proposta.** O grupo tem **um tempo do link**, `T = tempo local - base`, com **uma base por janela** (não por par). Uma janela **sozinha** que conecta à primeira começa em `T = 0` (como hoje).

**Entrada em duas fases (N2).** Adotar só "o maior T dos vizinhos" tem uma brecha: enquanto o `HELLO` está a caminho, uma janela do grupo pode ter avançado (ela só é limitada pelos vizinhos que já conhece) e a
recém-chegada começaria "no passado" dela. Por isso:

1. **Fase 1 (barreira).** A que entra (`J`) conecta a cada membro e troca `HELLO`. Cada membro `M`, ao aceitar `J`, **segura o avanço** no seu tempo atual, responde com esse tempo e com a lista dos outros membros que ele conhece.
2. **Fase 2 (liberação).** `J` espera a resposta de todos os membros da lista, escolhe `T_inicio` = o **maior** tempo informado, arredondado de modo a **manter o alinhamento ao quadro** de `J` (a causa das faltas de som
   da etapa anterior), e manda `JOINED(T_inicio)` a todos. Cada membro passa a contar `peer_t(J) = T_inicio` e solta o avanço.
3. **Falha.** Se `J` não terminar em 2 s, os membros soltam o avanço e fecham a conexão de `J`; ninguém fica preso. **Duas entradas ao mesmo tempo:** cada membro segura enquanto houver qualquer entrada pendente, e o
   resultado tem de ser o mesmo nas duas ordens.

**A invariante a provar.** Um quadro transmitido em `s` chega ao receptor com início `s + 96 µs` (6.435 ciclos do ARM9, mais que `2W = 4.096`), e o receptor só passa de `T` quando todo vizinho já informou tempo
`≥ T - W`; como a conexão entrega na ordem, o quadro já chegou. A prova tem de cobrir (a) 3 e 4 janelas; (b) entrar, sair e reentrar sem o tempo andar para trás em nenhuma janela; (c) duas entradas ao mesmo tempo;
(d) a janela pausada, que não conta no limite; (e) com um par, o comportamento de hoje. Sem a prova escrita, a F2.3 não começa; o teste **TU-LT** a exercita com todas as ordens.

### 5.6 Sincronismo

- **Limite de avanço = o mínimo.** Cada janela só avança até `min(peer_t dos pares) + W` (em tempo local, pela base única). Com 1 par é a regra de hoje.
- **Pausa (menu aberto, D4).** Hoje o par espera ("Aguardando o outro jogo (menu aberto)"). Com 4, **uma janela com o menu aberto segura as outras três**; o aviso diz de quem ("Aguardando o SoulSilver, perfil 1
  (menu aberto)"), com o nome vindo do `HELLO`.
- **Tempo limite por par.** Os 10 s sem notícia valem para cada par; a pausa de um par não conta para os outros, e uma janela **lenta para abrir** não pode derrubar as que já estão rodando (teste **TP-ESCALONADO**).
- **Turbo** continua desligado enquanto houver par.
- **Leitura do tempo.** A página de tempo compartilhada de cada par já evita chamadas de sistema; com 3 pares são 3 páginas por janela. O custo é medido na F0.5.

### 5.7 O ar com vários emissores

- **Difusão.** Cada quadro transmitido vai a todos os pares (uma cópia por conexão); cada receptor decide por canal, filtros e estado como faz hoje.
- **De quem veio.** `WifiAirFrame` ganha o campo `from` (os 24 bits baixos do MAC do emissor, únicos pela D3). Serve ao desempate.
- **Ordem fixa.** Quadros com o mesmo início de recepção ficam ordenados por `from`, e não pela ordem de chegada no processo; a fila de recepção do chip passa de 4 para 16 quadros, com um contador do que se
  perdeu (hoje o excesso some em silêncio) e outro do máximo ocupado.
- **Sobreposição.** Dois emissores que transmitem ao mesmo tempo no mesmo canal: o receptor **fica com o que começou primeiro** e perde o outro (o que o chip já faz); no aparelho de verdade haveria colisão, o que
  o jogo trata com a retransmissão dele. É uma aproximação e fica escrita. **Não se sabe se importa**: a F0.5 conta quantos quadros se sobrepõem numa Union Room de 4.
- **Ciclo multijogador com vários filhos.** O chip já usa AID e máscara; a F3 prova pai e 3 filhos com programas sintéticos e depois com os jogos.

### 5.8 O que é de dois e como convive (D5)

- **Infravermelho do C-Gear.** Com mais de duas janelas, o quadro de IR vai **só aos pares que também estão no modo IR**; se houver mais de dois em IR ao mesmo tempo, vale o par de menores identidades e as outras
  recebem um aviso. Não é objetivo deste plano além de não regredir.
- **Download Play (Poké Transfer).** O distribuidor difunde os beacons a todos; só quem está no modo de recepção os escuta. Sem mudança, além do MAC novo do receptor.
- **Pal Park.** Não usa o link.

### 5.9 Interface, perfis e launcher

- **Título e avisos:** "conectado com A, B e C" e um aviso por entrada ou saída, nas duas línguas (`TR`); o aviso "(menu aberto)" nomeia quem pausou.
- **Menu:** o item "Sem fio local" é o mesmo; nada novo.
- **Perfis.** O `--perfil auto` e a escolha de perfil no launcher **não mudam**: cada jogo abre no perfil que o jogador escolheu (a D3 tirou a necessidade de perfis distintos entre jogos diferentes).
- **Launcher:** ganha "Jogar em grupo (2 a 4 janelas)": escolhe os jogos (iguais ou diferentes da mesma geração) e abre as janelas em sequência, com intervalo, cada uma no perfil escolhido para o jogo (o mesmo jogo
  duas vezes, em perfis diferentes); mostra o aviso de CPU (D9) e recusa se faltar save ou ROM. Jogos de **gerações diferentes** não se veem (`nds4` e `nds5`), e o launcher avisa.

### 5.10 Desempenho

Quatro motores completos no mesmo PC: o grupo anda na velocidade do mais lento. Referências [M]: o DS roda a ~2,3x do tempo real no HeartGold e o par conectado a 1,5x a 1,7x sem janela. O custo novo por janela é
ler 3 páginas de tempo e mandar cada quadro 3 vezes. **Meta da F0.5:** 4 janelas sem janela de vídeo a pelo menos 1,3x (a meta do plano anterior) neste PC (16 threads) e, com janelas e vsync, 1x com folga e **sem
faltas de som novas**; se não bater, a topologia C e o valor de W voltam à mesa antes de a F2 começar.

## 6. Dúvidas abertas e os testes que as respondem

Cada linha é uma coisa que **não sei** (ou que sei só por conta) e que decide desenho, escopo ou risco. Os testes estão descritos na seção 7.

| # | Dúvida | Por que importa | Teste que responde | Se der certo / se der errado | Fase |
| --- | --- | --- | --- | --- | --- |
| Q1 | 4 motores em lockstep sustentam o ritmo neste PC? | decide malha × memória compartilhada e o aviso de CPU | TD-1 (2, 3 e 4 processos sintéticos), TD-2 (Union Room de 4 real) | ≥ 1,3x sem janela e 1x com janela: segue a D1. Menos: plano B (memória compartilhada), W maior ou aviso mais forte | F0.5 |
| Q2 | Mudar o MAC de um save existente muda algo no jogo? | decide a D3 | TJ-MAC-1 (varredura dos bytes do MAC no save e na RAM), TJ-MAC-2 (telas com MAC antigo e novo), TJ-MAC-3 (saves depois de "continuar e salvar") | nada muda: MAC por jogo e perfil. Muda: só entre jogos iguais, com aviso | F0.2 |
| Q3 | Quantos aparelhos cada recurso aceita de verdade? | escopo da validação | TJ-CAP-1 (o máximo de filhos que o jogo passa à biblioteca, lido nos beacons e no CMD), TJ-CAP-2 (mensagens da ROM, só leitura), conferência com o manual | tabelas 4.1 e 4.2 com um número, ou "sem multijogador local" |  F0.4 |
| Q4 | Pokéathlon, Poffin, concursos, Subterrâneo, Spin Trade e batalha em dupla funcionam com 2 janelas? | sem isso 3 e 4 não têm o que provar | TJ-LAC-1 a TJ-LAC-6 | funciona: entra na matriz. Falha por causa nossa: conserta antes. Não existe: registra "sem multijogador local" | F0.3 |
| Q5 | Por que o Xtransceiver não acha o par com 2 janelas? | pré-requisito da geração 5 em grupo | TJ-XT-1 (log do ar do Xtransceiver × Union Room, mensagens do jogo) | causa achada e corrigida, ou registrada como limite | F0.3 |
| Q6 | A entrega em ordem fixa independe da pressa dos processos? | determinismo e reprodutibilidade | TU-6, TM-6, TD-DET | duas execuções com os mesmos bytes; senão o desempate está errado | F2, F3 |
| Q7 | A linha do tempo única vale em qualquer ordem de entrada e saída, sem quadro no passado e sem relógio recuar? | risco R2 | prova escrita (F0.6), TU-LT (todas as ordens), TP-LT (processos reais) | invariante vale; senão a barreira muda de desenho | F0.6, F2 |
| Q8 | Quantos quadros se sobrepõem numa Union Room de 4, e isso derruba beacons a ponto de as janelas não se verem? | risco R3 | TM-OVL (4 emissores com beacons gravados), contadores lidos em TJ-UR-4 | perda irrelevante: segue. Relevante: atraso determinístico por identidade no beacon | F0.5, F3 |
| Q9 | A fila de recepção de 4 quadros basta? | hoje o excesso some em silêncio | TM-FILA, contadores `rxq_max` e `rxq_perdidos` em TJ-UR-4 e TJ-COL-4 | `rxq_perdidos` = 0 com a fila de 16; senão aumentar mais | F3 |
| Q10 | O ciclo multijogador funciona com pai e 3 filhos (AIDs 1 a 3)? | Coliseu Multi, Spin Trade | TM-MP3, depois TJ-COL-4 | passa; senão corrigir o chip | F3 |
| Q11 | A pausa de uma janela, ou uma janela lenta para abrir, causa "Sem resposta" nas outras? | os 10 s de tempo limite por par | TP-PAUSA, TP-ESCALONADO | nenhum tempo limite espúrio; senão o tempo limite ignora o par certo | F2 |
| Q12 | Quatro janelas abertas em qualquer ordem se acham? Quanto demora? | risco R6 (mutex nomeado, tentativas a cada 2 s) | TP-REUN (24 ordens × atrasos de 0, 1 e 5 s) | todas se acham em até 10 s; senão ajustar o intervalo de tentativa | F2 |
| Q13 | Windows (fluxo) e Linux (SEQPACKET) se comportam igual com N conexões? | risco R9 | TU-9 nos dois, TO-1 (`e2e-link` com N) | igual; senão tratar a diferença no transporte | F2, F8 |
| Q14 | Uma janela cai no meio de uma troca ou batalha entre duas outras: as duas terminam? | robustez | TJ-QUEDA-N | terminam | F8 |
| Q15 | Uma 4ª janela entra com a Union Room em uso sem atrapalhar as três? | a barreira de adesão | TJ-ENTRADA | as três continuam; a nova se vê com todas | F8 |
| Q16 | A adesão preserva o alinhamento ao quadro (a causa das faltas de som da etapa anterior)? | qualidade do áudio | TD-3 (faltas de som com janelas, som e vsync, em 4) | a mesma taxa de zero faltas | F2, F8 |
| Q17 | Jogos misturados da mesma geração se veem e trocam com 3 e 4? | D8 | TJ-MIX | sim; senão a combinação que falha vira limite | F5, F6 |
| Q18 | Jogos diferentes, cada um no perfil 1 com o save de verdade, se ligam? (o problema de hoje) | D3 | TJ-ID-1 (SoulSilver 1 × HeartGold 1) | ligam | F1 |
| Q19 | Com 2 janelas nada mudou, byte a byte? | risco R8 | TC-PAR | iguais; qualquer diferença bloqueia a fase | F1, F3, F8 |
| Q20 | Poké Transfer, infravermelho e Pal Park continuam iguais com mais janelas abertas e com os MACs novos? | regressão | TJ-REG-2 | iguais | F1, F8 |
| Q21 | O título, os avisos e o aviso de quem pausou aparecem certos nas duas línguas e cabem? | UI | TL-TXT (`link_test`, `dslink_test`, `frontend_test`) | cabem; senão encurtar | F7 |
| Q22 | O launcher abre 4 janelas sem colisão e avisa quando a CPU não dá? | D9 | TL-GRUPO (autoteste) e o roteiro manual | ok | F7 |

## 7. Catálogo de testes

Nomes e critérios; a coluna "Onde" diz o arquivo ou a ferramenta (os existentes estão em **negrito**). Toda sigla é usada nas fases (seção 10).

### 7.1 Unidade do link (`dsgroup_test.c`, novo; e o **`dslink_test.c`**, que não pode mudar)

| ID | O que prova | Critério |
| --- | --- | --- |
| TU-1 | Com 1 par o grupo se comporta como o `dslink` de hoje | o `dslink_test` passa sem mudança; `dsgroup_test` com 1 par dá as mesmas mensagens e tempos |
| TU-2 | N = 2, 3 e 4 por `socketpair` e por sockets de verdade: limite = mínimo, avanço, tempo por par | nenhuma janela passa de `min(peer_t) + W` |
| TU-LT | Linha do tempo: as 24 ordens de entrada de 4 janelas, saídas, reentradas e entradas simultâneas | nenhum quadro com início anterior ao tempo local de quem recebe; tempo local nunca recua; a barreira conclui ou expira em 2 s sem prender os outros; resultado igual nas duas ordens de duas entradas |
| TU-4 | Grupo: identificador, dois grupos → `BUSY`, 5ª janela → `BUSY` ("grupo cheio") | recusas com o aviso certo nas duas línguas |
| TU-5 | Reunião: regra de quem liga; identidade repetida recusada | cada par com uma conexão só |
| TU-6 | Ordem fixa: eventos de 3 emissores entregues por threads com atrasos aleatórios | a sequência entregue é idêntica em 1.000 execuções |
| TU-7 | Pausa e tempo limite por par | par pausado não conta; par silencioso por 10 s cai **só ele** |
| TU-8 | Fuzz de `HELLO` (grupo, tempo, identidade, nome) e de mensagens com origem, truncadas, duplicadas, fora de ordem | sem queda de processo e sem relatório dos sanitizadores |
| TU-9 | Tudo acima nos dois sistemas operacionais | Windows e Linux iguais |

### 7.2 Motor e chip (`engine_test.c`, o harness de máquinas no mesmo processo)

| ID | O que prova | Critério |
| --- | --- | --- |
| TM-REG | Os testes de duas máquinas de hoje (as 100 rodadas do ciclo multijogador, a máscara de dois filhos, o ACK com ausente) | passam sem mudar uma linha |
| TM-1 | Harness de **N máquinas** (generaliza `G` e `H`); base dos demais | 3 e 4 máquinas sobem, andam e param |
| TM-MP3 | Pai e 3 filhos (AIDs 1 a 3): ordem das respostas por intervalo, ACK com ausentes (`W_CMD_STAT` por filho), CMD repetido, filho que sai no meio, filho que entra | cada resposta no seu intervalo; o pai conta cada falta no filho certo; 100 rodadas com dados diferentes sem erro |
| TM-OVL | Beacons de 3 e 4 emissores (os gravados da Union Room): ordem, sobreposição, perdas contadas | contagem registrada e documentada; ordem estável |
| TM-FILA | Fila de 16 com contador de perdidos e de máximo; desempate por `from` | nada some em silêncio; ordem por (início, `from`) |
| TM-MAC | Bloco de Wi-Fi com CRC válido para todo (jogo, papel, perfil); unicidade de todos os MAC possíveis (9 jogos × 4 perfis × 2 papéis); o MAC do receptor e o do distribuidor do Poké Transfer diferem | 0 colisões; 0 CRC inválido |
| TM-6 | Determinismo: hash de todo o tráfego do ar (quadro, início, emissor) de uma sessão sintética repetida | hashes iguais |

### 7.3 Processos reais, sem jogo (o ensaio `link_ensaio` e o `medir_lockstep.sh`)

| ID | O que prova | Critério |
| --- | --- | --- |
| TP-REUN | 4 janelas abertas em todas as 24 ordens e com atrasos de 0, 1 e 5 s se acham | todas conectadas em até 10 s; sem processo preso |
| TP-LT | Linha do tempo em processos reais: entradas, saídas e reentradas | os critérios do TU-LT, medidos no ensaio |
| TP-PAUSA | Uma janela pausada por 15 s | as outras esperam sem "Sem resposta" |
| TP-ESCALONADO | Janelas abertas com 8 s de intervalo | nenhuma derruba a anterior |
| TP-QUEDA | Uma janela morta pelo PID e uma reaberta (processos contínuos; o modo remoto não mede reconexão) | o grupo segue; a nova volta ao grupo |
| TP-DOIS-GRUPOS | Dois grupos de 2 no mesmo ponto de encontro | não se juntam; avisam |
| TP-ID | Identidade repetida | a segunda recusa com o aviso |

### 7.4 Desempenho

| ID | O que mede | Critério |
| --- | --- | --- |
| TD-1 | CPU e velocidade por janela, 2, 3 e 4 processos sintéticos, 60 s cada | ≥ 1,3x sem janela de vídeo; a conta de avisos de tempo por segundo na malha completa (estimada em ~196 mil/s, **não medida**) |
| TD-2 | O mesmo numa Union Room de 4 com jogos de verdade | idem |
| TD-3 | Faltas de som e quadros perdidos com janelas, som e vsync, em 4 | 1x com folga e zero faltas novas |
| TD-DET | Duas execuções da mesma cena (3 e 4 janelas) com o relógio fixo | saves e tráfego do ar iguais |

### 7.5 Jogos reais (os pilotos em `cenas/ds-pilotos`; saves sempre cópias)

| ID | Cena | Prova |
| --- | --- | --- |
| TJ-MAC-1 a 3 | Medida do MAC (Q2): para cada jogo, cópia do save aberta com o MAC de hoje e com o novo (`POKE_FW_MAC`); varredura dos 6 bytes no save e na RAM; telas de título, continuar, Cartão e Wi-Fi; bytes do save depois de continuar e salvar | relatório: "o jogo não guarda nem mostra o MAC" ou o que muda |
| TJ-CAP-1 e 2 | Capacidade de cada recurso (Q3) | número por linha das tabelas 4.1 e 4.2 |
| TJ-LAC-1 a 6 | Lacunas com 2 janelas (Q4): batalha em dupla, Pokéathlon, Poffin, concursos, Subterrâneo, Spin Trade; e os formatos da Union Room da geração 5 | funciona, falha com causa, ou "não existe" com evidência |
| TJ-XT-1 | Xtransceiver com 2 janelas (Q5) | causa achada |
| TJ-ID-1 | SoulSilver 1 × HeartGold 1; Diamond 1 × Pearl 1; Platinum 1 × HeartGold 1; o mesmo jogo duas vezes (perfis 1 e 2) (Q18) | ligam; troca e batalha completam; saves conferidos por `save45.py` |
| TJ-UR-3 e TJ-UR-4 | Union Room de 3 e de 4 janelas, geração 4 e geração 5 | cada janela vê as outras (telas dos 4 lados); chat chega a todas; `rxq_perdidos` = 0 |
| TJ-TROCA-N e TJ-BAT-N | Troca e batalha de duas com as outras paradas na sala | bytes: o par muda e os outros não; FIGHT nos dois |
| TJ-SPIN-3 e 4, TJ-COL-4, TJ-PKA-n, TJ-POF-n, TJ-CON-n, TJ-SUB-n | As mecânicas da seção 4.1 que a F0.3 e a F0.4 confirmarem | a "Prova" da tabela 4.1 |
| TJ-XTR-n, TJ-ENT-n, TJ-FUN-n | Xtransceiver, Entralink e Funfest da geração 5 | a "Prova" da tabela 4.2 |
| TJ-MIX | Jogos misturados da mesma geração (D+P+Pt+HG, HG+SS+D+P, e o mesmo jogo repetido) com 3 e 4 | os saves de quem não participa iguais |
| TJ-QUEDA-N, TJ-ENTRADA, TJ-PAUSA-N | Queda no meio de uma troca, 4ª janela entrando com a sala em uso, menu aberto no meio de uma troca de outras duas | as outras terminam; ninguém cai |
| TJ-REG-2 | Pal Park (25 de 25), Poké Transfer (10 de 10) e infravermelho com 4 janelas abertas e com os MACs novos | iguais aos de hoje |

### 7.6 Regressão, mutantes, fuzz, launcher e Linux

| ID | O que | Critério |
| --- | --- | --- |
| TC-PAR | **Linha de base do par:** hash dos saves de saída das cenas de 2 janelas (troca e batalha das gerações 4 e 5, Pal Park, Poké Transfer), com o relógio fixo, guardados na F0.1 e comparados byte a byte ao fim de F1, F3 e F8; mais os oito itens da regressão obrigatória | tudo igual |
| TX | Mutantes (`mutations.py`, com o texto conferido contra o código): famílias `mac-*`, `dsgroup-*` (ordem, mínimo, barreira, pausa, grupo cheio), `chip-multi-*` (AID, ACK, fila de 16, `from`), `grupo-texto-*` (títulos e avisos nas duas línguas) | nenhum escapa nem é recusado |
| TF | ASan, UBSan e LeakSanitizer (WSL) em `engine_test` e `dsgroup_test`; fuzz de TU-8 e do chip com vários filhos | 0 relatórios |
| TL-TXT | Os textos novos nas duas línguas (`TR`) | cabem na linha do menu e na do título |
| TL-GRUPO | Autoteste do launcher: "Jogar em grupo" abre N processos, com intervalo, cada um no perfil escolhido, recusa o que falta e avisa de CPU e de gerações diferentes | `launcher-ui-test` sem falha |
| TO-1 | `e2e-link` no Linux (Xephyr) com 3 e 4 janelas | passa |

## 8. Cadeia de testes e prova de pronto por recurso

**Definição de pronto de uma mecânica:** (1) a cena de 3 janelas e a de 4 passam em **duas rodadas** com o mesmo resultado (TD-DET); (2) os saves de quem não participa têm o **hash igual** ao de antes; (3) uma rodada sob
sanitizadores; (4) o resultado, ou "sem multijogador local" com a evidência, escrito em `conexao-entre-janelas.md`.

| Recurso | Testes, em ordem | Prova de pronto |
| --- | --- | --- |
| Identidade (D3) | TJ-MAC-1 a 3 → TM-MAC → TJ-ID-1 → TJ-REG-2 → TC-PAR | SoulSilver 1 × HeartGold 1 ligam; nada do que passava deixou de passar |
| Union Room: presença (gerações 4 e 5) | TM-OVL → TJ-UR-3 → TJ-UR-4 → TJ-MIX | telas dos 4 lados com os 3 avatares; chat; `rxq_perdidos` = 0 |
| Troca e batalha com outros na sala | TJ-TROCA-N, TJ-BAT-N | bytes do par mudam e os dos outros não; FIGHT nos dois |
| Spin Trade | TM-MP3 → TJ-LAC-6 (com 2) → TJ-SPIN-3 → TJ-SPIN-4 | os Ovos mudaram de dono nos 3 ou 4 saves |
| Coliseu Multi (4) | TM-MP3 → TJ-LAC-1 (dupla com 2) → TJ-COL-4 | FIGHT nos 4, turnos iguais, HP da memória, fim |
| Pokéathlon, Poffin, concursos, Subterrâneo | TJ-CAP-1 e 2 → TJ-LAC-2 a 5 → TJ-PKA-n, TJ-POF-n, TJ-CON-n, TJ-SUB-n | a "Prova" da tabela 4.1, ou "sem multijogador local" |
| Xtransceiver | TJ-XT-1 → TJ-XTR-n | telas dos lados |
| Entralink e Funfest | TJ-ENT-n, TJ-FUN-n | telas e o que as missões gravam |
| O grupo em si (entrada, queda, pausa) | TU-LT, TP-LT, TP-QUEDA, TP-PAUSA → TJ-ENTRADA, TJ-QUEDA-N, TJ-PAUSA-N | as outras janelas terminam o que faziam |
| Desempenho | TD-1 → TD-2 → TD-3 | 1x com folga e zero faltas de som novas, ou o limite escrito e avisado |

## 9. Saves e dados de teste **[Usuário]**

Os saves de hoje, os que servem e os que precisam ser reposicionados (sempre **cópias**; os scripts conferem o hash dos originais antes e depois):

| Para | Jogo | Estado necessário | Situação hoje |
| --- | --- | --- | --- |
| Union Room (geração 4) | Diamond, Pearl, HeartGold, SoulSilver | diante do balcão da Union Room | **servem** |
| Union Room (geração 4) | Platinum | idem | está diante do atendente do Pal Park (Rota 221). **Só precisa ser reposicionado para os casos com o Platinum** (mistura com ele, Spin Trade do Platinum): os outros quatro jogos já bastam para 4 janelas |
| Union Room (geração 5) | White, Black 2 | diante do balcão | **servem** |
| Union Room (geração 5) | Black, White 2 | idem | estão no Laboratório do Poké Transfer e **servem à regressão do Poké Transfer, então não devem sair de lá**. Para 3 e 4 janelas na sala bastam **cópias** do White e do Black 2 em outro perfil (`<jogo>-perfil2.sav`, sem jogar nada: a D3 dá um MAC diferente a cada perfil). Só se você quiser o Black ou o White 2 na sala: copie o save para o perfil 2 e salve no Centro Pokémon por ele |
| Spin Trade | HG, SS e Platinum | cada um com pelo menos 1 Ovo | **fornecer** |
| Coliseu Multi | os 5 | 3 Pokémon cada, no Coliseu | **fornecer** |
| Pokéathlon | HG e SS | na Pokéathlon Dome, ou antes dela | **fornecer** |
| Poffin e concursos | D, P ou Pt | bagas na casa do Poffin; Pokémon inscritos | **fornecer** |
| Xtransceiver, Entralink, Funfest | Black 2 ou White 2 | com esses recursos liberados | **fornecer** |
| Poké Transfer (regressão) | Black e White 2 (no Laboratório) | como estão | **servem** |

**O passo a passo, perfil por perfil, está em [roteiro-saves-ate-4-janelas-ds-2026-12-02.md](roteiro-saves-ate-4-janelas-ds-2026-12-02.md).**

Para a medida do MAC (F0.2) servem os mesmos saves, abertos com o MAC de hoje e com o novo. Sem o save de uma linha, essa linha fica registrada como "não validada".

## 10. Fases

Tamanhos e responsáveis como na seção 6.0 do plano anterior (P, M, G, GG; **[Opus]**, **[Opus revisa]**, **[Usuário]**). A **regressão obrigatória** daquela seção (oito itens) vale ao fim de toda fase e de toda tarefa que
mexa em `systems/nds/src` ou `common/src`, com o acréscimo do **TC-PAR**. Cada fase termina num **portão**: lista do que precisa estar verde antes da seguinte.

**Dependências.** F0 → F1 (só F0.1 e F0.2) e F0 → F2 (F0.5 e F0.6); F2 → F3 → F4 → F5 ‖ F6; F7 começa depois da F3.3; F8 por último. **A F1 não depende de F2 a F8 e pode ser entregue antes.**

### F0. Medidas e linha de base (M)

| # | Tarefa | Responde | Pronto quando |
| --- | --- | --- | --- |
| F0.1 | **Linha de base do par** (TC-PAR): rodar as cenas de 2 janelas com o relógio fixo, guardar o hash dos saves de saída e repetir uma vez | Q19 | tabela de hashes em `build/` e duas rodadas idênticas |
| F0.2 | **Medida do MAC** (TJ-MAC-1 a 3) com cópias dos saves de cada jogo **[Usuário confere]** | Q2 | relatório por jogo: "não guarda nem mostra", ou o que muda; decide a D3 |
| F0.3 | **Lacunas com duas janelas** (TJ-LAC-1 a 6, TJ-XT-1): um piloto por recurso | Q4, Q5 | para cada recurso: funciona, falha (com a causa) ou **não existe como multijogador local** (com a evidência); a causa do Xtransceiver |
| F0.4 | **Capacidades** (TJ-CAP-1 e 2): o que cada recurso anuncia ao abrir o grupo (o máximo de filhos), as mensagens das ROMs (só leitura), conferência com o manual e o Serebii | Q3 | tabelas 4.1 e 4.2 com um número, ou "sem multijogador local", em cada linha |
| F0.5 | **Custo e sobreposição** (TD-1, TM-OVL com beacons gravados): 2, 3 e 4 processos sintéticos (estender `medir_lockstep.sh` e `link_ensaio`) e a contagem de quadros sobrepostos numa Union Room de 4 | Q1, Q8 | velocidade e CPU por janela; a decisão malha × memória compartilhada registrada **[Opus lê]** |
| F0.6 | **Prova da linha do tempo com a barreira** (5.5) | Q7 | prova escrita nos casos (a) a (e) **[Opus]** |

**Portão F0:** relatório com as respostas de Q1 a Q5, Q7, Q8 e Q19; o plano ajustado onde alguma resposta pedir (a D3 em particular).

### F1. Identidade: MAC por jogo e perfil (M) — entrega própria

| # | Tarefa | Arquivos | Pronto quando |
| --- | --- | --- | --- |
| F1.1 | Tabela jogo → byte pelo código de 4 letras do cartão (os nove jogos e as regiões) e o MAC `00:09:BF:<jogo>:<papel>:<perfil>` no bloco de Wi-Fi, com o **CRC16 refeito** | `cart.c`, `wifi_ar.c` | TM-MAC verde (0 colisões, 0 CRC inválido) |
| F1.2 | Receptor do Poké Transfer e distribuidor com os MACs novos; aviso de MAC repetido reescrito ("o mesmo jogo e o mesmo perfil") nas duas línguas | `wifi_ar.c`, `dslink.c` | `engine_test` e `dslink_test` atualizados passam |
| F1.3 | Os pilotos de pares com a combinação do usuário: SoulSilver 1 × HeartGold 1, Diamond 1 × Pearl 1, Platinum 1 × HeartGold 1, e o mesmo jogo nos perfis 1 e 2 | `cenas/ds-pilotos` | TJ-ID-1: ligam, troca e batalha completam |
| F1.4 | Regressão: Pal Park 25 de 25, Poké Transfer 10 de 10, infravermelho, troca e batalha das gerações 4 e 5 | — | TJ-REG-2 e TC-PAR iguais |
| F1.5 | Mutantes `mac-*`; documentos (D3 registrada, `conexao-entre-janelas.md`, `limitacoes-e-futuro.md`, `requisitos.md`) | `mutations.py`, docs | nenhum mutante escapa; `docs-check` limpo |

**Portão F1:** a regressão obrigatória completa, TC-PAR iguais, TJ-ID-1 verde. **Commit próprio.** Se a F0.2 mostrar efeito no jogo: no lugar de F1.1, só o aviso reescrito (5.3, opção a) e a limitação documentada.

### F2. O grupo: ligação (G)

| # | Tarefa | Arquivos | Pronto quando |
| --- | --- | --- | --- |
| F2.1 | `dsgroup.c` e `dsgroup.h`: até 3 `DsLink` por janela, a base única, o mínimo dos tempos, pausa e tempo limite por par; `DsLink` sem uma linha de comportamento mudada para o par | `dsgroup.*` | TU-1, TU-2, TU-7; o `dslink_test` igual |
| F2.2 | Ponto de encontro por identidade e a regra de quem liga (tentar cada caminho × pasta por geração); recusa de identidade repetida e de grupo cheio | `dsgroup.c` | TU-4, TU-5, TP-REUN, TP-ID, TP-DOIS-GRUPOS |
| F2.3 | Identificador do grupo e **entrada em duas fases** com a barreira **[Opus decide e revisa]** | `dsgroup.c`, `dslink.c` | a prova da F0.6 transcrita nos testes TU-LT e TP-LT; TP-PAUSA e TP-ESCALONADO |
| F2.4 | Fuzz e os dois sistemas operacionais | `dsgroup_test.c` | TU-8, TU-9; TF sem relatórios |
| F2.5 | Mutantes `dsgroup-*` | `mutations.py` | todos pegos |

**Portão F2:** TD-1 repetido com o `dsgroup` real (4 processos sintéticos por 60 s, sem tempo limite espúrio); TU-LT e TP-LT verdes; **ainda sem jogo**.

### F3. O ar e o chip com vários (G)

| # | Tarefa | Arquivos | Pronto quando |
| --- | --- | --- | --- |
| F3.1 | `from` no `WifiAirFrame`; entrega em ordem fixa; fila de recepção de 16 com contadores de perdidos e de máximo (TM-FILA) | `wifi_ar.c`, `wifi_mac.c`, `nds.h` | TM-FILA, TU-6 verdes |
| F3.2 | `wifi_ar.c` usa o grupo: difusão a todos os pares, recepção com origem | `wifi_ar.c` | **TC-PAR: 2 janelas com os bytes da F0.1**; TD-DET com 3 e 4 sintéticas |
| F3.3 | `nds_link_limit` e o laço do `main.c` com o mínimo; título e avisos por par, nas duas línguas; aviso de quem pausou | `main.c`, `dslink.c` | cena de 4 sintéticas sem travar nem estourar o tempo limite; TL-TXT |
| F3.4 | Harness de N máquinas (TM-1), pai e 3 filhos (TM-MP3) e beacons de 3 e 4 (TM-OVL) | `engine_test.c` | verificações novas passam; contagem de sobreposição registrada |
| F3.5 | Sanitizadores e mutantes `chip-multi-*` e `grupo-texto-*` | `mutations.py` | TF sem relatórios; nenhum mutante escapa |

**Portão F3:** TC-PAR igual; TM-REG igual; TD-DET igual em 3 e 4 sintéticas; reavaliar a D6 (o oráculo de N instâncias) com o que se aprendeu.

### F4. Pilotos de N janelas (G)

| # | Tarefa | Arquivos | Pronto quando |
| --- | --- | --- | --- |
| F4.1 | `live.py serve` para N jogos, `lv.Live` e `drive()` com N lados; `grupo_ds.sh` (a regra de sempre: um processo por vez na pasta, caminho absoluto, parar só por PID) | `cenas/ds-pilotos` | 4 sessões sobem, andam em lockstep e fecham |
| F4.2 | Entrada nas Union Rooms (as gerações 4 e 5) com N lados e o `entrar_union` que fecha o Diário | `g4.py`, `g5.py` | TJ-UR-3 e TJ-UR-4: cada janela dentro da sala, vendo as outras |
| F4.3 | Verificador por bytes para N saves (`save45.py compare` em lote: quem mudou e quem não pode ter mudado) | `save45.py` | relatório por janela |
| F4.4 | Os contadores do motor (`rxq_max`, `rxq_perdidos`, sobreposições) lidos pelos pilotos | `main.c`, pilotos | valores impressos no fim de cada cena |

**Portão F4:** TJ-UR-3 e TJ-UR-4 em duas rodadas iguais; TD-2 e TD-3 medidos.

### F5. Geração 4 em grupo (GG)

Uma tarefa por linha da seção 4.1 que a F0.4 confirmar, cada uma com a cadeia de testes da seção 8:

| # | Tarefa | Pronto quando |
| --- | --- | --- |
| F5.1 | Union Room com 3 e 4: presença, chat, troca e batalha de dois com os outros na sala | TJ-UR-3/4, TJ-TROCA-N, TJ-BAT-N |
| F5.2 | **Spin Trade** com 3 e 4 | TJ-SPIN-3/4: os Ovos mudaram de dono |
| F5.3 | **Batalha Multi de 4** do Coliseu (e a dupla com 2, se a F0.3 a liberou) | TJ-COL-4: FIGHT nos 4, turnos iguais, HP da memória, fim |
| F5.4 | **Pokéathlon, Poffin, concursos e Subterrâneo**, conforme o que existir | TJ-PKA/POF/CON/SUB-n ou "sem multijogador local" com a evidência |
| F5.5 | **Matriz mista** (D+P+Pt+HG, HG+SS+D+P, e o mesmo jogo repetido), duas rodadas | TJ-MIX: os saves de quem não participa iguais |

**Portão F5:** cada linha da seção 4.1 tem "funciona" (com a prova) ou "não existe como multijogador local" (com a evidência).

### F6. Geração 5 em grupo (G)

| # | Tarefa | Pronto quando |
| --- | --- | --- |
| F6.1 | Union Room com 3 e 4, e os formatos de batalha que o jogo oferecer (com 2 e, se existir, com 4) | TJ-UR-3/4, TJ-LAC-6, TJ-BAT-N |
| F6.2 | **Xtransceiver** (com a causa de hoje resolvida na F0.3) | TJ-XTR-n |
| F6.3 | **Entralink e Funfest Missions** com visitantes | TJ-ENT-n, TJ-FUN-n |
| F6.4 | Matriz mista da geração 5, duas rodadas | TJ-MIX |

**Portão F6:** cada linha da seção 4.2 como no portão da F5.

### F7. Interface e launcher (M) — pode andar em paralelo, depois da F3.3

| # | Tarefa | Arquivos | Pronto quando |
| --- | --- | --- | --- |
| F7.1 | Título e avisos de vários pares e o aviso de quem pausou nas duas línguas; "grupo cheio" e "gerações diferentes" | `dslink.c`, `main.c` | TL-TXT; mutantes `grupo-texto-*` |
| F7.2 | "Jogar em grupo (2 a 4 janelas)" no launcher: escolha dos jogos, abertura em sequência com intervalo, cada um no perfil escolhido; aviso de CPU (D9); recusa com o motivo se faltar save ou ROM | `launcher/ui` | TL-GRUPO: `launcher-ui-test` e `launcher-test` sem falha |
| F7.3 | Documentos: `frontend-e-configuracoes.md`, `launcher.md` | docs | `docs-check` limpo |

**Portão F7:** o launcher abre 4 janelas de jogos diferentes e iguais e elas se veem (roteiro manual **[Usuário]**).

### F8. Endurecimento e entrega (G)

| # | Tarefa | Pronto quando |
| --- | --- | --- |
| F8.1 | Entrada e saída no meio da sessão: a 4ª janela entra com a Union Room em uso; uma sai no meio da troca de outras duas | TJ-ENTRADA, TJ-QUEDA-N: as outras terminam; ninguém cai |
| F8.2 | Pausa de uma das 4, queda do processo e reconexão (processos contínuos) | TP-PAUSA, TP-QUEDA, TJ-PAUSA-N com o resultado escrito |
| F8.3 | Desempenho com janelas de verdade, vsync e som, em 4 | TD-3: 1x com folga e zero faltas novas, ou o limite escrito e avisado |
| F8.4 | Fuzz do grupo e do chip com vários; **mutação completa** do `nds`; sanitizadores | TF sem relatórios; nenhum mutante escapa |
| F8.5 | **Regressão do par**: bytes das cenas de 2 janelas iguais aos da F0.1; matrizes de troca, batalha, Pal Park e Poké Transfer; as suítes dos cinco sistemas; `make docs-check` | TC-PAR e TJ-REG-2 iguais |
| F8.6 | Linux: `e2e-link` com 3 e 4 janelas (Xephyr) e o roteiro manual das janelas reais no Windows **[Usuário]** | TO-1 passa; roteiro cumprido |
| F8.7 | Documentos finais: este plano (estado), `decisoes.md`, `requisitos.md` (NDS-11: grupo de até 4 janelas), `limitacoes-e-futuro.md`, `testes-e-verificacao.md`, `sistemas/nintendo-ds.md` | `make docs-check` limpo |

## 11. Riscos

| # | Risco | O que fazer |
| --- | --- | --- |
| R1 | **CPU**: 4 motores em lockstep não sustentam 1x neste PC ou em PCs menores | F0.5 mede antes de desenhar; plano B é a memória compartilhada única e a janela W; aviso no launcher (D9) |
| R2 | **Linha do tempo e entrada de janela**: erro sutil de base faz quadros chegarem "no passado" ou o relógio recuar | prova escrita (F0.6) antes do código; barreira em duas fases; TU-LT com todas as ordens |
| R3 | **Sobreposição de quadros** derruba beacons numa Union Room de 4 e as janelas não se veem | contar na F0.5 e na F3.4; se importar, atraso determinístico (por identidade) no instante do beacon |
| R4 | **Capacidade desconhecida**: Pokéathlon, Poffin, concursos e Subterrâneo podem não ter multijogador local, ou ter só 2 | F0.3 e F0.4 decidem o escopo; "sem multijogador local" é um resultado válido, com evidência |
| R5 | **Identidade**: a medida do MAC (F0.2) mostra efeito no jogo, e o MAC por jogo e perfil não pode ser usado | D3 cai para só entre jogos iguais, com aviso claro de como resolver; o efeito vai para as limitações |
| R6 | **Concorrência de abertura**: várias janelas abrindo juntas disputam o mutex nomeado do `start()` (espera de até 1 s) e as tentativas de 2 s | abrir em sequência com intervalo; TP-REUN mede o tempo de reunião |
| R7 | **Pausa de uma segura as outras três** e parece travamento | aviso na tela de quem pausa, com jogo e perfil (D4) |
| R8 | **Regressão do par** por mexer no `wifi_ar.c` e no laço | TC-PAR (F0.1, F1, F3, F8) e a regra "com um par nada muda" |
| R9 | **Windows e Linux** têm transportes diferentes (fluxo e SEQPACKET): N conexões podem se comportar diferente | TU-9 nos dois; TO-1 na F8 |
| R10 | **Saves do usuário** nos pontos certos para cada mecânica | seção 9; sem o save, a linha fica "não validada", escrita como tal |
| R11 | **Faltas de som** voltam por causa do alinhamento da base na entrada | `T_inicio` arredondado ao quadro (5.5); TD-3 |

## 12. Documentos a atualizar

Em toda fase: este plano (estado, o que não foi verificado), `testes-e-verificacao.md` e `sistemas/nintendo-ds.md`. Nas fases que mudam decisão ou requisito: `decisoes.md`, `requisitos.md` (um requisito novo, NDS-11:
grupo de até 4 janelas), `conexao-entre-janelas.md`, `limitacoes-e-futuro.md`, `frontend-e-configuracoes.md` e `launcher.md`. `THIRD-PARTY-NOTICES.md` só muda se houver exceção aprovada (seção 2.3 do plano anterior).

## 13. Resultados da implementação (2/12/2026)

Feito com os saves como estavam; as cópias dos saves de verdade nunca foram abertas pelo emulador. Os números e as capturas estão em [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds).

| Tarefa do plano | Estado | Como foi conferido |
| --- | --- | --- |
| F0.1 linha de base do par | **adaptada** | O MAC entra no save do jogo, então comparar os bytes de saves de um executável antigo com os de um novo não faz sentido. Os executáveis antigos ficaram guardados em `build/tmp/exe_antigo` e o TC-PAR virou a regressão das matrizes do par com os executáveis novos (abaixo) |
| F0.2 medida do MAC | **feita** (`mac_medida.py`, 9 jogos) | Os nove guardam o MAC no save e o reescrevem em silêncio; Continue e Union Room iguais com os dois MAC. Decisão D3 mantida |
| F0.3 lacunas com 2 janelas, Xtransceiver | **não feita** | falta save posicionado (batalha em dupla, Pokéathlon, Poffin, concursos, Subterrâneo, Spin Trade); o Xtransceiver não foi investigado |
| F0.4 capacidades | **feita pelas mensagens da ROM** (Platinum e HeartGold; a geração 5 não foi lida) | Union Room: troca, batalha de 2 Pokémon até o nível 30, bate-papo, misturar recordes e desenhar (até 5), **Spin Trade com um Ovo por jogador (até 5)**; Multi Battle de **4**; concursos de **2 a 4**; Link Pokéathlon existe no HeartGold e no SoulSilver (sem número no texto); o Poffin com amigos aparece ligado ao Wi-Fi Club |
| F0.5 custo e sobreposição | **medidos com jogos de verdade** | 4 janelas na sala, sem janela de vídeo: geração 4 a 1,51x do tempo real, geração 5 a 2,22x; a fila do chip chegou a 2 quadros e não perdeu nenhum |
| F0.6 prova da linha do tempo | **provada por teste** | `dsgroup_test` (24 ordens de entrada); achou e corrigiu o defeito do arredondamento ao quadro |
| F1 MAC por jogo e perfil | **feita** | `engine_test` (72 endereços, CRC), 7 mutantes `mac-*` pegos, SoulSilver 1 × HeartGold 1 se ligam. **Efeito achado na regressão:** o sorteio da batalha muda com o MAC (a batalha de White × Black 2 acabou no primeiro golpe com o MAC novo e seguia com o antigo; o executável de ensaio `-DPOKE_MAC_LEGACY` confirmou que é só o MAC); o piloto de batalha passou a aceitar o fim da batalha |
| F2 o grupo | **feita** | `dsgroup.c`, `dsgroup_test` (31 verificações; 11 execuções seguidas sem falha), mutantes `dsgroup-*` (resultado abaixo) |
| F3 ar e chip com vários | **feita, menos TM-MP3 e TM-OVL** | `from`, difusão, limite = mínimo, fila de 16 com contadores, título e pausa por vizinho; **não feitos:** o ciclo multijogador sintético com pai e 3 filhos e os beacons gravados de 4 aparelhos (o que cobre isso hoje é a Union Room real com 4 janelas) |
| F4 pilotos de N janelas | **feita** | `grupo_ds.py`, `ur_n.py`, `troca_n.py`, o comando `info` com `peers`, `rxmax` e `rxlost`; o verificador por bytes é o `save45.py compare` por janela |
| F5 geração 4 em grupo | **parcial** | Union Room com 3 e 4 janelas e a troca de duas com as outras ligadas ao grupo, no mundo e **dentro da sala** (3 e 4 janelas, conferida por bytes, 0 perdas no chip); **Spin Trade com 3 janelas, Multi Battle de 4 e Link Pokéathlon com 2 provados com os saves do roteiro** (abaixo); sem save: Poffin, concursos, Subterrâneo e o Spin Trade de 4; a batalha com as outras **na sala** pede um roteiro que escolha o avatar certo |
| F6 geração 5 em grupo | **parcial** | Union Room com 3 e 4 janelas; Xtransceiver: o modo local (C-Gear > WIRELESS) não acha o par nem com 2 janelas (causa aberta); Entralink abre; falta a visita de outro jogador, os Funfest e os formatos de batalha |
| F7 interface e launcher | **feita** | título com os nomes, aviso de quem pausou, "Grupo cheio", `--link-peers`; o launcher ganhou o **"Jogar em grupo"** (três seletores dos outros jogos da mesma geração, o botão que abre todos com `--link`, cada um no perfil escolhido, o aviso de CPU quando o PC tem menos núcleos que o dobro das janelas); autoteste `run_group` (178 verificações do `launcher-ui-test`, 20 novas; **189** depois de o cartucho em uso deixar de recusar o jogo de DS: ele abre sem o cartucho e avisa). **Não visto na tela:** o desenho da seção no painel (só a lógica tem teste) |
| F8 endurecimento | **parcial** | a entrada em qualquer ordem, a pausa e o conflito estão no `dsgroup_test`; **não feitos:** queda e entrada no meio de uma sessão com os jogos, roteiro das janelas reais, `e2e-link` no Linux |

**Corrigido no caminho (o teste achou):** (1) arredondar o tempo de entrada ao quadro adiantava a janela nova em até um quadro, e os quadros dos outros chegavam "no passado" dela; agora ela roda sozinha até a fase bater; (2) entrar num grupo e formar outro ao mesmo tempo dividia a sala em dois grupos; (3) o vencedor do conflito fechava a ligação antes de o perdedor ler o HELLO, e os dois grupos ficavam separados para sempre; agora o vencedor espera; (4) um `FORM` com identificador 0 deixava a ligação "no grupo" sem grupo.

**Mutação do grupo (`dsgroup-*`, 15 mutantes): 15 pegos, 0 escaparam, 0 recusados.** A rodada achou três lacunas nos testes, as três fechadas: dois mutantes do conflito estavam com o texto desatualizado e o `dsgroup-membro-novo-sem-a-base-do-grupo` escapava porque o teste só deixava o grupo correr 600 ciclos antes da terceira janela chegar (menos de um quadro de vídeo, de 1,12 milhão de ciclos), e então a base provisória da ligação nova coincidia com a do grupo e trocá-la não mudava nada; agora o teste espera 5000 ciclos e o mutante é pego.

**Linux (WSL, gcc):** o `dsgroup_test` parecia nunca convergir (as 4 janelas ficavam com `gid=0` e nenhuma ligação), e a causa não era o grupo: os sockets Unix não nascem no `/mnt/e` (sistema de arquivos do Windows montado no WSL). O teste agora usa o `TMPDIR` quando ele existe; com `TMPDIR=/tmp` passa 31 de 31, com `flock` e SEQPACKET de verdade, e sob ASan, UBSan e LeakSanitizer (3 rodadas) não relata nada. O aviso `-Wformat-truncation` de `dsgroup.c` sumiu (o `snprintf` do prefixo virou `memcpy`, que já estava protegido pelo teste de tamanho).

**Com os saves do roteiro (2/12/2026, perfis novos copiados dos saves do usuário):** (1) **Spin Trade com 3 janelas** (Platinum, HeartGold e SoulSilver, cada um com um Ovo no último lugar): o piloto `spin_n.py` passa em 175 s; pelos bytes, cada janela perdeu o próprio Ovo e ganhou o de outra, numa rotação perfeita (o Charmander do Platinum foi para o HeartGold, o Staryu do HeartGold para o SoulSilver e o Squirtle do SoulSilver para o Platinum), com `peers=2` e 0 quadros perdidos. O Spin Trade é a opção **SPIN** do menu do contato da Union Room (GREET, DRAW, BATTLE, TRADE, RECORDS, SPIN, CANCEL); a terceira janela entra falando com um membro do par ("We're going to do a Spin Trade now" e "Do you want to join us?"). (2) **Multi Battle de 4 janelas no Coliseu** (Diamond e Pearl no perfil 2, HeartGold e SoulSilver no perfil 4): o piloto `multi_n.py` passa em 300 s. O grupo de 4 se forma pelo Wi-Fi local (BECOME LEADER, JOIN GROUP, "Let X join your group?", "Is this group OK?" com "4 Players"), as 4 vão às marcas da arena (navegação por imagem, `arena_n.py`), cada uma escolhe 3 Pokémon, as 4 chegam ao menu FIGHT, um turno inteiro roda nas 4, o Diamond desiste e as 4 voltam à arena, com `peers=3`, fila máxima 1 e 0 perdas. (3) **Link Pokéathlon** (HeartGold e SoulSilver, o balcão do Link Pokéathlon): usa o mesmo grupo local (líder e JOIN GROUP), aceita **2 jogadores** ("2 Players... START WITH MEMBERS") e as 2 chegam à escolha de Pokémon do percurso Speed & Jump; 3 e 4 jogadores não foram provados (faltam saves na Pokéathlon Dome). (4) **Geração 5, com Black 2 e White 2 ao ar livre (4 janelas, `peers=3`)**: o Xtransceiver está na mochila (Itens-chave) e a C-Gear tem, em **WIRELESS**, os botões **ENTRALINK** e **XTRANSCEIVER**. Pelo item da mochila o Xtransceiver só abre a lista de contatos do jogo (Professor, Jerry, Cheren, Bianca, Mom), com caixas para marcar até 4 pessoas numa chamada com personagens; o modo de rede local é o botão XTRANSCEIVER da C-Gear. Com 2 janelas nesse botão a busca fica em "Searching for your friends..." por mais de 4 mil quadros e não acha o par (a mesma lacuna registrada antes: a causa continua aberta). O ENTRALINK abriu em cada White 2 ("warped to the Entralink!", a praça com a fonte e a NPC), mas visitar outro jogador e os Funfest Missions não foram testados.

**Queda e entrada com jogos de verdade, batalha com os outros na sala e geração 5 (2/12/2026, 3ª rodada):** (1) `queda_n.py A` (752 s): Diamond, Pearl e HeartGold na Union Room (2 vizinhos cada); derrubar o Pearl (o processo morre de uma vez) deixa as outras duas com 1 vizinho e rodando; um SoulSilver abre com a sessão em andamento e entra no grupo e na sala (as 3 ficam com 2 vizinhos); derrubar o SoulSilver e abrir um Pearl novo no lugar dele também funciona (o lugar é reaproveitado), sempre com 0 quadros perdidos. (2) `queda_n.py B` (130 s): o HeartGold, também na sala, é derrubado no meio da troca entre Pearl e Diamond; a troca termina nas duas (pelos bytes, 1 Pokémon saiu e 1 entrou em cada) e cada uma fica com 1 vizinho. (3) `batalha_sala_n.py` (122 s): a batalha da Union Room da geração 4 entre Diamond e Pearl com o HeartGold e o SoulSilver parados na sala (4 janelas, `peers=3`): o menu FIGHT aparece nos dois, um turno roda (o HP muda: 133 para 80 e 99 para 64) e os outros dois seguem na sala, com 0 perdas. (4) **Union Room da geração 5:** o menu do contato tem Greet, Battle, Trade, Draw, **Spin** e Cancel; Battle abre "Battles for two" e "Battles for four" (o Multi de 4 da geração 5, ainda não testado); "Battles for two" abre as opções Battle Format (**Single, Double, Triple e Rotation Battle**), Battle Rules e Wonder Launcher. O piloto da geração 5 ganhou `G5FORMATO` (0 a 3) para escolher o formato; com o Double ele chega à arena nas duas janelas, mas a seleção de Pokémon do piloto só entra um (a escolha de 2 não foi resolvida), então **só o Single está provado**. **Os pilotos de par da geração 5 com Black 2 e White 2 de perfil 1 pararam de servir:** esses saves foram movidos ao ar livre (a janela do Black 2 aparece no lobby do Centro Pokémon, não na sala); White × White (perfil 1 e a cópia) continua servindo.

**Opções da Union Room da geração 4 com 4 janelas, formatos da geração 5 e o launcher (2/12/2026, 4ª rodada):** (1) `sala_extras_n.py` com o Pearl falando com o Diamond e o HeartGold e o SoulSilver parados na sala: **Greet** (194 s), **Records** (199 s) e **Draw** (169 s) passam, as 4 janelas seguem na sala, `peers=3`, 0 perdas; no Draw, o traço de um lado aparece na lousa do outro (a mesma contagem de pixels, 1346, nas duas) e a saída pede duas confirmações ao líder ("stop drawing?" e "If the leader leaves, the group will disband"). (2) **Geração 5, Double, Triple e Rotation Battle** (White × White, `G5FORMATO` 1 a 3): o piloto escolhe o formato (Battle Format > lista), entra 2, 3 e 3 Pokémon (tocar no slot e em ENTER) e chega ao FIGHT com 2, 3 e 3 Pokémon por lado e um turno rodando; o Rotation também volta à arena pela desistência, o Double e o Triple ainda não. O piloto antigo só entrava um Pokémon e só funcionava no Single porque o último toque caía no ENTER. (3) **4 janelas de White** (perfis 1 a 4, cópias do save do balcão): formam o grupo (`peers=3`) e cada uma vê os outros 3 avatares; o "Battles for four" não foi concluído. (4) **Entralink** nas 4 janelas: abre, mas cada save repete o tutorial do Entree da primeira vez, e é preciso aceitar uma missão (ação do usuário) antes de testar visitas e Funfest. (5) **Launcher:** a seção "Jogar em grupo" aparece certa no painel (captura `21-jogar-em-grupo.png`). (6) **`dsgroup_test`:** passou a pôr o pid no nome da pasta, porque duas execuções começando no mesmo segundo colidiam (a mutação em fatias expôs isso).

**Fechamento de pendências (2/12/2026, 5ª rodada):** (1) **`e2e-link` no Linux com 3 e 4 janelas:** instalados no WSL o Xephyr, o python-xlib, o SDL2 e o pkg-config; o `e2e-link` de 2 janelas passa com o HeartGold real (SDL sob Xephyr) e o novo `systems/nds/tests/e2e_link_n.py` (alvo `make e2e-link-grupo`, `JANELAS=3` ou `4`, sob `xvfb-run -a`) passa com 3 e com 4 janelas: cada janela nova faz todas ficarem "connected to ...", fechar de trás para a frente mantém as que sobram conectadas e a última volta a "waiting for another game". (2) **Geração 5, formatos de batalha:** Double, Triple e Rotation chegam ao FIGHT (2, 3 e 3 Pokémon por lado), rodam um turno e **desistem e voltam à arena** nos três (o piloto aperta B várias vezes antes do RUN, porque o menu pode ser o do 2º ou do 3º Pokémon, que não tem RUN). (3) **Bate-papo (Easy Chat) da Union Room da geração 4** com 4 janelas (`chat_n.py`, 133 s): o HeartGold escreve "AGREE ! Hello!" (CHAT, a lista de palavras com A no campo, a palavra, CONFIRM, YES) e a mensagem aparece, igual, no registro do Diamond e do Pearl; as 4 seguem na sala, `peers=3`, 0 perdas. (4) **Entralink:** o tutorial pode ser feito por piloto (A de 10 quadros, cerca de 50 vezes, porque o A curto perde toques durante o texto); o Entree é a **árvore no alto da fonte** (o careca ao lado só repete o tutorial); falando com ela abre ENTREE (Total Level, Pass Powers, ACCEPT A FUNFEST MISSION) e a lista de missões; foi aceita "The First Berry Search!" (coletar 5 frutas em 3 minutos) e o jogo respondeu "Good! You've managed to receive a mission.". A visita entre jogadores e o Funfest em grupo não foram provados (a missão se joga no mundo, fora do Entralink). (5) **"Battles for four" da geração 5:** o líder escolhe Battle e Battles for four (o formato fica fixo em Multi Battle, com Battle Rules e Wonder Launcher) e Confirm, e a tela vira "Seeking Multi Battle participants! ... 2 more needed. Awaiting participating members..." com os dois primeiros listados; as outras janelas recebem a dica "Touch the Battle icon if you want to battle!" (tocar no ícone de batalha da barra de baixo o acende), mas falar com um membro só mostra a saudação dele, e não achei o caminho que faz o 3º e o 4º entrarem.

**6ª rodada (2/12/2026): ciclo do chip com 3 filhos e a entrada no "Battles for four" da geração 5:** (1) **TM-MP3:** o `engine_test` ganhou `trio_test`, 100 rodadas do ciclo multijogador de um pai com **três filhos** (AIDs 1 a 3, quatro instâncias do `NDS`): as respostas chegam nos intervalos da ordem dos AIDs com os dados da rodada, o CMD chega aos três, e nas 20 últimas rodadas, em ciclo, falta o filho 2, o 3, o 1 ou os três (o TXHDR do CMD fica 0005, o TXHDR[02h] marca quem faltou, o `W_CMD_STAT` conta um por filho, e o pai gasta 2 números de sequência por rodada), com o mesmo resultado numa segunda execução. **TM-OVL:** o `fila_tests` ganhou o caso de 4 emissores sobrepostos (ordenados pelo início e, no mesmo início, pelo emissor). `engine_test`: 979 verificações. Dois mutantes novos do chip (`chip-mp3-pai-so-dois-filhos` e `chip-mp3-cmd-stat-so-dois-filhos`, que só enxergam os AIDs 1 e 2) são pegos só por esse teste. (2) **"Battles for four" da geração 5, como entrar:** o líder fala com um parceiro e escolhe Battle > Battles for four > Confirm (o formato é fixo, Multi Battle, 1 a 3 Pokémon, Wonder Launcher ligado) e o parceiro aceita; o líder fica em "Seeking Multi Battle participants! ... 2 more needed". Cada um dos outros dois **toca no ícone de batalha da barra de baixo** e **fala com o avatar do LÍDER** (falar com um membro só mostra a saudação dele): aparece "Cody: We're about to have a Multi Battle.", depois "Oh! X, would you join us in the Multi Battle?" (SIM), e o líder recebe "X has contacted you. Add to your group?" (SIM). Com os quatro, o líder mostra "0 more needed" e "Is this group OK?" (SIM), e as 4 janelas chegam à arena com os 4 avatares em fila e o juiz. Foi feito à mão com 4 janelas de White (perfis 1 a 4) e se repete igual (determinístico: `rot entrar`, `rot persegue5 0`, e as teclas e esperas de cada janela); a ordem de chegada ao grupo (líder, parceiro, 1º e 2º a entrar) é a ordem dos avatares na fila da arena, da esquerda para a direita. (3) **A arena do Multi Battle da geração 5, o que se achou (e o que falta):** os 4 avatares começam em fila na borda de baixo da quadra e descer a partir dali leva à saída ("Communication will end. Is that OK?": responder NO ou B); a quadra tem **4 marcas** (quadrado verde-claro de uns 14x10 pixels com uma barra fina ao lado, voltada para o meio) em 2 colunas e 2 fileiras, e o juiz fica no alto à direita; a câmera segue o jogador. **Falando com o juiz** (de pé na casa à ESQUERDA dele, virado para a direita, A) aparece "Please take your designated position and start the battle.". A primeira tecla numa direção nova só vira o avatar (hold 8); as seguintes andam uma casa. A mensagem "Please wait a moment... Press the B Button to cancel." que aparece aqui e ali **não indica posição**: aparece quando o avatar fica colado em outro avatar ou no juiz (é o pedido de contato do jogo; B cancela). **Resolvido em 3/12/2026, com um vídeo das 4 janelas (gravado com uma ferramenta local, fora do repositório):** o que travava era só a posição. Alinhando pela imagem do quadrado verde, os avatares ficavam parados **uma casa abaixo** da marca (o sprite é alto e cobre o quadrado mesmo estando uma casa antes), com os quatro aparentemente "em cima" das marcas e o jogo esperando. Quem viu o vídeo apontou que faltava **subir uma casa**; com as 4 uma casa mais acima o jogo mostra "Please select up to three Pokémon" nas 4 janelas, sem o juiz ter falado com ninguém. Três testes anteriores (as 4 "nas marcas" uma casa abaixo, com e sem o juiz ter falado, e com o líder e o parceiro trocados) esperaram 25 s e não abriram nada: eram o mesmo erro de posição, e não regra de jogador ou de juiz. A primeira tecla numa direção nova às vezes só vira o avatar e às vezes anda, então o roteiro repete o passo que faltou (J0 e J1 só viram na 1ª tecla para cima; J2 e J3 sobem). **`multi5_n.py` (771 s com as janelas abertas e vídeo, a luta completa):** as 4 janelas de White entram na Union Room, formam o grupo de 4 e chegam à arena; vão às 4 marcas (líder embaixo à esquerda, parceiro em cima à esquerda, janela 1 em cima à direita, janela 3 embaixo à direita); cada uma escolhe 1 Pokémon (o 2º da lista, o Falco: cartão e ENTER) e CONFIRM; as 4 chegam ao menu FIGHT (Multi Battle, 2 contra 2); FIGHT, 1º golpe e alvo, e o turno roda nas 4 **com dano** (Wing Attack do Falco; as barras caem). Com o 1º da lista (Absol, Dark, golpe psíquico) o turno saía sem dano, porque o golpe não afeta outro Absol, e o piloto ainda desistia depois do 1º turno (RUN e YES): quem viu o vídeo apontou os dois defeitos em 4/12/2026. Agora os turnos seguem (A em tudo) **até um lado vencer**: as janelas 0 e 2 ganham ("Player defeated Cody and Cody!"), as 1 e 3 perdem ("Player lost to Cody and Cody!"), vem o placar e as 4 voltam à arena; as 4 voltam à arena, com `peers=3` e 0 quadros perdidos nas 4. Só esta ordem das 4 nas marcas foi provada. A mensagem "Please wait a moment... Press the B Button to cancel." que aparece quando um avatar encosta em outro (ou no juiz) é o pedido de contato do jogo e atrapalha: B cancela. O juiz diz "Please take your designated position and start the battle." a quem fala com ele de pé à esquerda dele, mas isso não é necessário. **Draw da geração 5 (`draw5_n.py`, 80 s sem janela, 4 janelas de White):** a janela 0 fala com a 2, abre o menu do contato (Greet, Battle, Trade, Draw, Spin, Cancel), escolhe Draw (3 vezes para baixo) e a lousa abre nas duas (as outras duas seguem na sala); o traço de uma aparece na lousa da outra e vice-versa (752 pixels depois do traço da 0 e 1346 depois do da 2, iguais nas duas lousas); a 2 sai (QUIT e YES), a 0 vê "Cody has left." e volta à sala; `peers=3` e 0 quadros perdidos nas 4.

**7ª rodada (4/12/2026): o Poffin em grupo e o Super Contest ligado de Hearthome City (U1, `hearthome_n.py`).** Com os saves do usuário (Diamond, Pearl e Platinum: perfil 3 na Poffin House, de frente para a cozinheira; perfil 4 no Contest Hall, de frente para a recepção dos concursos ligados), **os dois recursos TÊM multijogador local** e funcionam com 2 e com 3 janelas. (1) **Poffin:** o menu do fogão pergunta se se cozinha sozinho ou com outras pessoas (ALONE, IN A GROUP, INFO, EXIT); IN A GROUP pede para salvar e abre o menu JOIN GROUP / BECOME LEADER; uma janela vira líder, as outras entram e o líder aceita cada uma ("X has contacted you. Let X join your group?") e confirma o grupo; cada janela escolhe uma baga e o cozimento corre até o RESULTS, **igual nas janelas** (com a colher parada: 01:00:00, 0 transbordos, 19 queimadas, 3 Foul Poffin). (2) **Concurso:** o balcão é o dos "linked Super Contests" (ENTER, INFO, EXIT); depois de salvar, a categoria (COOL a TOUGH), o Pokémon e o mesmo grupo; as janelas se inscrevem ("Your Pokémon has been accepted for entry!"), trocam de roupa, vão ao palco ("entry number 4!", com um quarto participante do próprio jogo) e começam a **Visual Competition** com o mesmo tema ("The Shapely") e o mesmo cronômetro, cada uma com o seu Pokémon. (3) **Armadilha:** duas janelas pedindo para entrar no grupo ao mesmo tempo dão "There appears to be a problem..." à segunda; uma de cada vez funciona (o piloto espera a caixa do aceite no líder). (4) **Prova, completa em 4/12/2026:** `hearthome_n.py PASTA poffin|concurso [N]` com 2, 3 e **4** janelas (a 4ª é uma **segunda cópia do Platinum**, com o mesmo save e outro número de perfil, porque o MAC é por jogo e perfil): Poffin em 217 s, 176 s e 251 s; concurso **até o fim** (Visual, Dance, Acting, os resultados por categoria, a coroação e a volta ao Contest Hall, com todas as janelas juntas no salão) em 686 s, 751 s e 748 s; todos com `peers=N-1` e 0 quadros perdidos; os saves do usuário não mudaram (o piloto abre cópias). (5) **Armadilhas do concurso:** a Dance segue sozinha sem toque (só pontua pior); no Acting o último golpe usado fica acinzentado e o cursor FICA nele (o piloto volta ao canto de cima à esquerda antes de escolher e alterna os golpes); depois do golpe vem a escolha do jurado; os placares diferem entre as janelas porque cada uma destaca o próprio jogador (a conferência é a volta de todas ao salão). Dois jogadores com o mesmo save (mesmo nome e ID) entram sem problema. O jogo aceita **4 jogadores humanos** no concurso: a 4ª janela recebe "There appears to be a problem..." na 1ª tentativa, e dispensando o aviso e escolhendo o líder de novo o líder recebe o pedido e o grupo de 4 funciona. O Poffin em grupo com 4 janelas também funciona (as 4 telas de RESULTS iguais).

**8ª rodada (4/12/2026): a Funfest Mission em grupo do Entralink (N3, `entralink_n.py`) e uma pista para o Xtransceiver (N2).** Com os saves do usuário (Black 2 e White 2 no perfil 2, com a primeira missão aceita): (1) o Entralink abre nas duas janelas ("X warped to the Entralink!") mas **não mostra os outros jogadores**: cada janela vê só o próprio personagem e o careca, que explica que a missão de outro jogador se entra **pelo Tag Log da C-Gear**; não há "visita" a provar. (2) **Funfest Mission em grupo de 2 janelas, provada:** as duas trocam o Friend Code pelo infravermelho (C-Gear > IR > FRIEND CODE, salvar YES: "Your friend has been registered in the Friend Roster!"); o anfitrião vai ao Entree (a árvore no alto da fonte), ACCEPT A FUNFEST MISSION, escolhe uma missão, BEGIN A MISSION e YES, e a missão começa no mundo; na outra janela a barra do meio da C-Gear (o Tag Log) passa a rolar "FUNFEST MISSION!"; tocando nela o jogo pergunta "Do you want to join ...?" (CHECK, YES, NO); com YES as duas mostram o mesmo placar, "joined the mission!" e **Participants 2** (o anfitrião só atualiza o número com atraso, porque os dados da missão viajam nos beacons). `entralink_n.py PASTA 2` passa em 244 s. (3) **Com 3 e 4 janelas não fechou:** todas as janelas recebem a pergunta do Tag Log e respondem YES, mas o número de participantes fica em **2** nas telas (também com todas amigas entre si, `ENTRALINK_TODOS=1`); o jogo aceita **até 100 participantes** (Serebii e Bulbapedia), então o 2 não é regra: com `ENTRALINK_JOGOS=White2,White2,Black2` (treinadores diferentes) a janela do 2º White 2 passou a mostrar **3** (Antonio, Antonio e Michael), o anfitrião e o Black 2 ficaram em 2; a contagem parece depender de os treinadores serem diferentes (as janelas são cópias do mesmo treinador, "Antonio") e de quem detecta quem (N2: o White 2 não detecta o Black 2). O log de rádio de 3 janelas mostra que o anfitrião recebe os beacons dos dois visitantes (a hipótese de colisão no rádio foi descartada). Provar 3 e 4 pede saves de treinadores diferentes (333 s e 382 s). A missão não foi jogada até o fim. (4) **Pista para o N2:** depois de registrar amigos pelo IR, o menu WIRELESS mostra "C-Gear Detected: YES" só de um lado: o Black 2 detecta o White 2 e o White 2 não detecta o Black 2 (nas duas ordens de janela); com dois White 2 as duas detectam; com dois Black 2 só uma. O log de rádio mostra que o White 2 recebe os beacons do Black 2 e mesmo assim diz NO; no IR, os quadros 3 e 4 do White 2 levam os MACs e os do Black 2 levam zeros. O Xtransceiver segue em "Searching for your friends..." com o par registrado.

**O que falta, com quem faz e como se prova: [pendencias-ate-4-janelas-ds-2026-12-02.md](pendencias-ate-4-janelas-ds-2026-12-02.md).**

**O que o usuário precisa dar para cobrir o resto:** os saves da seção 9. Com eles, as cenas de Spin Trade, Coliseu Multi, Pokéathlon, Poffin, concursos, Xtransceiver, Entralink e Funfest podem ser feitas com o `grupo_ds.py` e os roteiros de cada jogo.

## Apêndice: arquivos que as fases tocam

`systems/nds/src/cart.c` (o MAC e o CRC), `dslink.c` e `dslink.h` (só se a F2.1 e a F2.3 pedirem; o par não muda), `dsgroup.c` e `dsgroup.h` (novos), `wifi_ar.c` e `wifi_ar.h`, `wifi_mac.c` e `wifi_mac.h`
(`from`, fila de 16, contadores), `nds.h`, `main.c`, `link_ensaio.c`; testes `dsgroup_test.c` (novo), `dslink_test.c`, `engine_test.c`; `systems/nds/mutations.py`; `docs/analise-referencias-2026-10-18/ds-wifi/medir_lockstep.sh`;
pilotos em `docs/analise-referencias-2026-10-18/cenas/ds-pilotos` (`live.py`, `lv.py`, `g4.py`, `g5.py`, `save45.py`, `grupo_ds.sh` novo); `launcher/core` e `launcher/ui` (o "Jogar em grupo");
`common/src/frontend` e `menu` só se o título e os avisos pedirem; os documentos da seção 12.
