# Levantamento: mecânicas online e multijogador dos jogos de 3DS (24/12/2026)

Pesquisa pedida pelo usuário para que os oito jogos de 3DS tenham, como os dos outros consoles, tudo o que se joga com outra pessoa: da passagem de um Pokémon do DS
para o 3DS às trocas e batalhas dentro do 3DS.

> **Situação em 26/12/2026: feito.** O usuário aprovou a conexão entre janelas em 25/12/2026, e as fases F0 a F7 estão implementadas. O que funciona, como usar e os limites estão em
> [conexao-entre-janelas.md](conexao-entre-janelas.md#nintendo-3ds-x-a-ultra-moon); o roteiro manual do usuário, em [pendencias-ate-4-janelas-ds-2026-12-02.md](pendencias-ate-4-janelas-ds-2026-12-02.md#testes-manuais-do-3ds-u10).
> As seções abaixo guardam o levantamento como foi escrito, antes da implementação; o que a prova mudou está na [seção 11](#11-o-que-a-implementação-mostrou).

Fontes: **[M]** medido ou lido nos jogos (código, módulos, textos em inglês e execução do nosso motor em cópias de saves), **[N]** manual eletrônico oficial da Nintendo,
**[D]** outra documentação pública, **[L]** lido no código do Azahar (só referência, nada copiado), **[R]** nosso repositório, **[H]** hipótese a verificar.

## 1. Resumo

- **O caminho principal é o sem fio local (`nwm::UDS`).** Ele leva troca, batalha (também Multi e Battle Royal, de 4), O-Power, Contest em grupo, Festival Plaza e missões.
- **Os jogos já procuram vizinhos sozinhos.** Com um save carregado, X, Alpha Sapphire, Sun e Ultra Sun abrem e fecham uma rede local e escutam as dos outros o tempo todo,
  sem ninguém pedir [M]. O nosso motor responde "sucesso" sem dados; falta existir alguém do outro lado.
- **Deve ser mais simples que no DS.** Lá foi preciso emular o chip de Wi-Fi com passos travados. No 3DS o jogo pede ao sistema para enviar e receber pacotes prontos [L], e as janelas
  talvez não precisem andar travadas [H].
- **O DS → 3DS nunca foi uma conexão direta.** É o Poké Transporter mais o Pokémon Bank, dois aplicativos que dependem de servidor. O serviço do Bank **fecha em 25/02/2027** [D].
  A proposta é uma transferência própria, local, com as mesmas regras.
- **O que só existia pela internet** (GTS, Wonder Trade, Battle Spot, Global Link) pede um servidor local nosso. É a parte mais cara e com mais incerteza; fica por último e com decisão à parte.

## 2. O que existe em cada jogo

"Entre janelas" diz se dá para fazer com os nossos jogos abertos no mesmo PC, e em que fase da [seção 6](#6-ordem-proposta).

### 2.1 Geração 6: X, Y, Omega Ruby e Alpha Sapphire

Quase tudo sai do PSS (Player Search System), na tela de baixo. Até 4 aparelhos; os quatro jogos aparecem uns para os outros [N].

| Mecânica | Jogos | Meio | Pessoas | Entre janelas |
| --- | --- | --- | --- | --- |
| Lista do PSS: Friends, Acquaintances e Passersby | todos | local ou internet [N] | até 100 ícones | sim, F1 |
| Link Trade | todos | infravermelho, local ou internet [N] | 2 | sim, F2 (local) e F4 (infravermelho) |
| Link Battle Single, Double, Triple e Rotation, com e sem regras | todos | infravermelho, local ou internet [N] | 2 | sim, F2 e F4 |
| Link Battle Multi | todos | os mesmos [M] | 4 | sim, F3 |
| O-Power: dar e receber | todos | local ou internet [N] | 2 | sim, F2 |
| Shout-Out, perfil, favoritos, "Nice!" | todos | local ou internet [N] | todos à vista | sim, F2 |
| Game Chat (voz, só entre Friends) | todos | local ou internet [N] | 2 | pede microfone; decisão D6 |
| Trainer PR Video | X e Y no manual [N]; textos também no ORAS [M] | local ou internet | 2 | sim, F2 |
| Battle Maison com um amigo | X e Y | texto do jogo: "team up with friends" [M] | 2 | F3; falta ver se é a pessoa ou só a equipe dela [H] |
| Battle Institute em dupla, com Friend ou Acquaintance | ORAS | idem [M] | 2 | F3, mesma dúvida [H] |
| Contest Spectacular em grupo | ORAS | só local [N] | até 4 | sim, F3 |
| Pokémon de jogos vizinhos no Pokémon-Amie | X, Y (texto [M]) | a confirmar [H] | todos à vista | F2 |
| Friend Safari | X e Y | lista de amigos do console [D] | um safári por amigo | sim, F5 |
| Holo Caster: dados de quem passou por perto | X e Y | StreetPass [N] | sem limite prático | sim, F5 |
| BuzzNav, Secret Bases e Mirage spots de outros jogadores | ORAS | StreetPass, PSS local ou internet [N] | sem limite prático | sim, F2 (PSS) e F5 (StreetPass) |
| Secret Base por QR Code | ORAS | câmera [N] | 1 | sim, F5, com imagem no lugar da câmera |
| Mystery Gift | todos | local, internet, infravermelho e código [M] | 1 | F5 (local); depende do arquivo do presente |
| Pokémon Link: presentes do Bank | todos | programa do próprio console [M] | 1 | possível porta da F6 (seção 3.2) |
| GTS, Wonder Trade | todos | só internet [N] | 2 | só com servidor local, F7 |
| Battle Spot (Free, Rating, Online Competition) | todos | só internet; Rating e Competition pediam o Global Link [N] | 2 | Free: F7; o resto, ver a seção 5 |
| Vs. Recorder: enviar e procurar vídeos | todos | só internet [N] | 1 | F7 |
| Game Sync e Global Link | todos | site e servidor próprios [N] | 1 | não proposto |
| Holo Caster por SpotPass; demonstração do Battle Test | X e Y; todos | internet [N][M] | 1 | não proposto |

### 2.2 Geração 7: Sun, Moon, Ultra Sun e Ultra Moon

| Mecânica | Jogos | Meio | Pessoas | Entre janelas |
| --- | --- | --- | --- | --- |
| Quick Link: troca ou batalha rápida com quem está perto | todos | só local [N] | 2 | sim, F2 |
| Festival Plaza: visitantes, Guests, VIP e Friends | todos | local ou internet [N] | até 4 no local | sim, F2 |
| Link Trade | todos | local ou internet [M] | 2 | sim, F2 |
| Link Battle Single e Double | todos | local ou internet [M] | 2 | sim, F2 |
| Link Battle Multi e Battle Royal | todos | local ou internet [M] | 4 | sim, F3 |
| Missões da Festival Plaza: organizar ou entrar | todos | local ou internet [M] | até 4 no local [N] | sim, F3 |
| Battle Agency com Pokémon dos visitantes | US e UM | usa quem está na praça [M] | 1, com dados de 2 | sim, F3 |
| Battle Tree em dupla com outro jogador | todos | "communicate with another player" [M] | 2 | sim, F3 |
| Mystery Gift | todos | local, internet, infravermelho e código [M] | 1 | F5 (local); depende do arquivo |
| Digital Player ID e regras de competição por infravermelho | todos | infravermelho [M] | 1 | F4, só se houver quem envie [H] |
| QR Scanner e Island Scan | todos | câmera [N] | 1 | sim, F5, com imagem |
| GTS, Wonder Trade, Battle Spot, vídeos de batalha | todos | só internet [M] | 2 | F7 |
| Global Missions, Game Sync, times alugados por QR, Rating e competições | todos | Global Link, fechado em 24/02/2020 [D] | 1 | não proposto |

- **O código principal da geração 7 não cita o StreetPass (`cecd:`), e nenhum módulo examinado (Sun e Ultra Sun) cita** [M]; por isso ela não aparece na F5 do StreetPass.
- O Download Play (`dlp:`) está declarado pelos oito jogos, mas não aparece no código principal de nenhum nem nos módulos examinados [M]. Não há sinal de que seja preciso.

### 2.3 Quem conversa com quem

| Par | Troca e batalha |
| --- | --- |
| X, Y ↔ Omega Ruby, Alpha Sapphire | sim [N], menos com itens, Mega Evolutions e golpes que o X e o Y não conhecem [D] |
| Sun, Moon ↔ Ultra Sun, Ultra Moon | sim, menos com o que só existe nos Ultra [D] |
| geração 6 ↔ geração 7 | **não** existe: o manual do Sun diz que ele não troca nem batalha com jogos anteriores [N]; só pelo Bank |
| DS ↔ 3DS | **não** existe direto; só pelo Transporter e pelo Bank, em uma direção |

No launcher isso dá dois grupos novos, como `nds4` e `nds5`: `3ds6` e `3ds7`.

## 3. Do DS para o 3DS

### 3.1 Como era no aparelho

1. O **Poké Transporter** lê a **BOX 1** de um Black, White, Black 2 ou White 2, na entrada de cartuchos, e envia os Pokémon pela internet para o Transport Box do Bank [N].
2. O **Pokémon Bank** (100 caixas, serviço pago) passa os Pokémon para o X, o Y, o Omega Ruby ou o Alpha Sapphire [N] e, depois de uma atualização, para a geração 7 [N].

Regras confirmadas: só ida, e os Pokémon somem do jogo de DS [N]; não passam ovos, Black Kyurem e White Kyurem; o item segurado volta para a mochila; golpes HM podem ir [D].
O Transporter também lê os jogos de geração 1 e 2 do **Virtual Console**, com regras próprias: Hidden Ability, Nature pela experiência, três IVs no máximo [D].

**Não havia um método direto, como o Pal Park (3 → 4) e o Poké Transfer (4 → 5).** Os textos do X, ORAS, Sun e Ultra Sun não têm tela para ligar um jogo de DS [M], o Sun diz que não troca
com jogos anteriores [N] e o Transporter diz que não se comunica direto com o X, o Y nem outro Pokémon [N].

A cadeia que já temos (GBA → DS pelo Pal Park, geração 4 → 5 pelo Poké Transfer) ganharia o último elo: **um Pokémon do Ruby chegaria ao Ultra Moon**.

### 3.2 Os caminhos possíveis

| | A. Transferência própria (**recomendada**) | B. Rodar o Transporter e o Bank de verdade |
| --- | --- | --- |
| O que é | tela no launcher: escolhe o save de geração 5, mostra a BOX 1, escolhe o destino e a caixa; converte e grava | os dois aplicativos no nosso motor, com um servidor do Bank escrito por nós |
| Do que depende | das regras de conversão, que precisam de fonte campo a campo | de cópias dos dois aplicativos, tiradas de um 3DS que já os tenha: não estão na pasta de jogos [M], e a loja fechou para novas aquisições em 2023 [D] |
| Rede | nenhuma | servidor local que imita o da Nintendo, inclusive a conta |
| Fidelidade | o resultado, não as telas | telas e resultado, se o servidor for fiel |
| Risco | escrever no save do 3DS | grande e com muito desconhecido |

Pontos a resolver na opção A, antes de qualquer tela:

- **Regras de conversão** (identidade, brilho, habilidade, bola, origem, fitas): é o que falta (abaixo).
- **Conferência do save de geração 7:** resolvida em 24/12/2026 (ver a prova da escrita, abaixo).
- **Segurança:** cópia automática dos dois saves e gravação "tudo ou nada". O Pokémon só sai do DS depois de o destino ser relido e conferido.

**Uma porta que já existe na geração 6: o Pokémon Link.** No menu do título, o X, o Y e o ORAS recebem Pokémon e itens de "programas para baixar do 3DS", direto nas caixas; o jogo pede seis vagas [M].
Servia para presentes do Bank, como o Celebi [D], não para os Pokémon do jogador. Se der para entregar por ali os convertidos, o próprio jogo os recebe e salva, sem mexermos nas caixas [H];
a verificar na F0: de onde ele lê, quantos aceita e se mantém o treinador original. Não aparece nos textos da geração 7 [M].

**Desenho aprovado pelo usuário (24/12/2026):** opção A, numa tela do launcher com duas caixas lado a lado (DS à esquerda, 3DS à direita), arrastando de uma para a outra. Só do DS para o 3DS,
sem editar nada, com os dois jogos fechados. **Todas as caixas** do jogo de DS ficam liberadas, não só a BOX 1. Nada é gravado antes do botão "Transferir". O Pokémon Link vira o plano B.

**Prova da escrita no save: passou nas duas gerações [M].** Em cópias de saves, um Pokémon da equipe foi copiado para a primeira vaga das caixas, e o jogo foi aberto:

| Save | Y e Omega Ruby | Sun e Ultra Sun |
| --- | --- | --- |
| original | abre | abre |
| caixa alterada, sem refazer a soma | "The saved game data is corrupted" | idem |
| caixa alterada, soma refeita | **abre** | recusado: há uma assinatura além da soma |
| soma e assinatura refeitas | (não tem assinatura) | **abre** |

- O arquivo `main` termina com uma tabela de blocos (tamanho, número e soma). A soma é um CRC-16 com valor inicial FFFF: polinômio 1021 na geração 6 (todos os blocos dos 5 saves conferidos batem);
  A001 refletido, com o resultado invertido, na geração 7 (todos os blocos batem; o 36, que guarda a assinatura, é somado com ela em zero).
- As caixas têm 30 vagas de 232 bytes. Bloco 53 no X e Y (31 caixas), 56 no ORAS (31) e 14 na geração 7 (32).
- A assinatura da geração 7 tem 128 bytes: o SHA-256 da tabela e um bloco cifrado (AES-128 e RSA de 768 bits). O método foi lido **no código do próprio jogo**, que assina ao salvar, e
  a nossa versão refaz **byte a byte** as assinaturas de quatro saves gravados pelo Sun, Moon, Ultra Sun e Ultra Moon. A chave está na ROM do usuário; o launcher deve lê-la de lá, sem guardá-la no repositório.
- **Ida e volta:** nos quatro jogos, depois de abrir o save alterado e salvar pelo menu, o Pokémon continua na vaga, as somas batem e a assinatura que o jogo gravou é igual à nossa.
- **O lado do DS também foi lido [M]:** em cópias dos saves do usuário (Black, White, Black 2 e White 2), as 24 caixas começam em 0x400, uma a cada 0x1000 bytes, com 30 vagas de 136 bytes.
  Todas as vagas decifram, sem nenhuma ilegível (696 Pokémon num só save), e a soma da caixa 1 (CRC-16, polinômio 1021) está em 0x13F2.
- **Pokémon convertido, na tela do PC e em batalha:** visto depois, nas duas gerações (ver 3.4).

**O que falta: as regras de conversão.** As páginas que as documentam (Project Pokémon e Bulbapedia) recusam leitura automática. Do que a busca mostrou [D]: a constante de cifra recebe o valor de
personalidade antigo; esse valor muda um bit em alguns casos, para o Pokémon não virar brilhante; a habilidade fica presa à vaga que tinha; o local de encontro é mantido; as fitas de Contest e de Tower
viram uma fita de lembrança cada. Falta o detalhe de cada campo (fitas, felicidade, memórias, treinador atual).

**Como a assinatura da geração 7 é montada**, lido no código do Sun e conferido contra os quatro saves:

1. `corpo` = SHA-256 da tabela de blocos (a partir de 0x6BC00, 0x140 bytes, no Sun e Moon; de 0x6CA00, 0x150 bytes, nos Ultra).
2. `texto` = 88 zeros + os 8 primeiros bytes do SHA-1 de (`corpo` + 88 zeros).
3. Chave AES-128 = os 16 primeiros bytes do SHA-1 de (chave pública em DER, 126 bytes + `corpo`). A chave pública é a que faz par com a única chave privada RSA de 768 bits da ROM.
4. Cifra dos 6 blocos em três passos: CBC com vetor zero; XOR de todos com `S`, o dobro em GF(2^128) (constante 0x87) do XOR entre o primeiro e o último; e, do último para o primeiro, cifra de cada um,
   XOR com o bloco seguinte de antes dessa cifra (zero no último).
5. Zera o bit mais alto do resultado e aplica o RSA com a chave privada. `corpo` + esses 96 bytes são a assinatura, gravada em 0x100 do bloco 36.

### 3.3 O prazo

O anúncio de 13/08/2026 dá **25/02/2027, 19 h do Pacífico** (26/02, 0 h em Brasília) como fim do Bank; as notícias divergem se o Transporter para no mesmo instante [D]. **Se você tem um 3DS com o Bank
instalado**, vale fazer antes disso algumas transferências de teste e guardar os saves de antes e depois. É a única prova de que a nossa conversão dá o mesmo resultado; depois da data, ela
não pode mais ser obtida.

### 3.4 Conversão provada (fase 1, 24/12/2026)

Protótipo fora do repositório, em cópias de saves. Dezoito Pokémon vindos de saves de geração 5 (origens Sapphire, Emerald, FireRed, HeartGold, SoulSilver, Platinum, Colosseum/XD, Black e Black 2) foram
convertidos e postos na equipe e na caixa 1 de um Y, Omega Ruby, Sun e Ultra Sun.

| O que foi visto | Geração 6 | Geração 7 |
| --- | --- | --- |
| o jogo abre o save | Y e Omega Ruby [M] | Sun e Ultra Sun [M] |
| tela de resumo: nome, golpes, habilidade, atributos, brilho, Pokérus, marcas, fitas e texto de origem | Y [M] | Sun [M] |
| batalha com o convertido | Omega Ruby [M] | Sun e Ultra Sun [M] |
| caixa no PC | Omega Ruby [M] | Sun [M] |
| salvar no jogo e reler | Omega Ruby: as 18 vagas voltam iguais byte a byte e todas as somas batem [M] | Sun: idem, e a assinatura gravada pelo jogo é igual à nossa [M] |

- **Conta geral:** 2.122 Pokémon de dez saves de geração 5 (730 diferentes; alguns saves são cópias uns dos outros) convertidos para os quatro destinos. Todos decifram de volta e nenhum mudou de brilho [M]. A habilidade mudou em três casos: o Gengar na geração 7 e o Basculin azul, porque a espécie mudou de habilidade, e um Eelektross que tinha no save uma habilidade que não é da espécie.
- **Fitas:** as 40 fitas comuns da geração 5, mais o primeiro e o último bit de cada grupo de Contest, foram lidas pelo nome no Black 2, uma por Pokémon, e batem com a tabela da conversão [M].
- **Obediência:** o convertido de nível 100 desobedece a quem não tem insígnias, como um Pokémon trocado [M].
- **Pokédex:** o jogo não registra sozinho quem aparece na caixa [M]; quem grava tem de registrar. Com o registro, o Y mostra a ficha completa e o Sun conta a espécie como obtida [M].
  As formas têm listas à parte, na ordem de uma tabela que está no código de cada jogo: sem elas, um Burmy de lixo aparece no Y como o de folhas; com elas, aparece certo [M]. Na geração 7 o bit
  da forma é `maior espécie + primeira posição + forma − 1`, confirmado no jogo [M]. Se o Bank registrava do mesmo jeito não foi verificado.
- **Save do DS:** a equipe do Black 2 foi alterada, com a soma no bloco, a cópia da soma na tabela do fim e a segunda cópia do save (em 0x26000), e o jogo abriu [M].
- **Não há prova de que o resultado seja idêntico ao do Transporter:** sem um 3DS, o que se prova é a aceitação pelos jogos.

### 3.5 A transferência no launcher (fases 2 a 5, 24/12/2026)

Feita: núcleo em `launcher/core` (`pkmrom`, `pkmsign`, `pkmsave`, `pkmconv`, `pkmview`, `pkmfront`, `pkmmodel`, `transfer`) e a aba Transferir em `launcher/ui`. O uso está em [launcher.md](launcher.md#a-aba-transferir).

| Prova | Resultado |
| --- | --- |
| o C contra o protótipo, em 80 pares de saves reais | saves de DS idênticos nos oito destinos; os de 3DS idênticos em Y, Sun e Moon (nos outros, o preparo do teste ligou a Pokédex) [M] |
| pela aba, os 32 pares (4 jogos de DS × 8 de 3DS), com cópias | todos transferem e relêem; o White 2 usou uma cópia do save do Black 2, porque o próprio só tinha o Kyurem fundido [M] |
| lendo builds criadas pelo launcher (Black, Black 2, Alpha Sapphire e Sun) | iguais às ROMs soltas [M] |
| Black e Black 2 abrem o save de onde os Pokémon saíram | mundo, menu e mochila, com os itens devolvidos [M] |
| ícones contra o protótipo | todos os dos 8 jogos de 3DS e os de macho e fêmea dos 4 de DS, sem diferença; formas e ovos do DS conferidos a olho [M] |
| queda em cada passo da gravação, saves danificados, ASan e UBSan | sem perda de Pokémon e sem erro de memória [M] |

Fatos medidos que a conversão e a tela usam:

- **Save da geração 5:** Black e White têm as cópias em 0x0 e 0x24000 (rodapé em 0x23F00); Black 2 e White 2, em 0x0 e 0x26000 (rodapé em 0x25F00). A mochila começa em 0x18400: itens em +0 (310 vagas), itens-chave em +0x4D8 (83), TMs em
  +0x624 (109), remédios em +0x7D8 (48) e frutas em +0x898 (64). O bolso de cada item está na ROM (`a/0/2/4`, bits 7 a 9 do u16 em +8), e o item devolvido entra no fim do bolso.
- **"Já tem a Pokédex":** X e Y, 0x17A00 bit 1; Omega Ruby e Alpha Sapphire, 0x18400 bit 1; Sun e Moon, 0x4200 bit 17; Ultra Sun e Ultra Moon, 0x462C bit 16.
- **Vaga vazia:** nos saves de 3DS é um Pokémon cifrado sem espécie [M]. Tudo em zeros **não** serve: o jogo mostra um "Egg" de "Mystery Zone" na vaga (Moon e Alpha Sapphire [M]) e mantém os zeros ao salvar [M]. Até 26/12/2026 a aba
  gravava assim a vaga de quem saía de um jogo de 3DS; agora grava a vaga cifrada, e a próxima transferência conserta as que a versão antiga deixou nos dois saves. Não foi testado chocar nem soltar esse ovo.
- **Equipes de batalha da geração 7:** 36 lugares de 2 bytes (seis equipes de seis) a 0x4C4 dos nomes das caixas: 0x4CC4 no Sun e no Moon, 0x50C4 no Ultra Sun e no Ultra Moon [M]. O primeiro byte é a vaga e o segundo a caixa; FFFF é ninguém
  [M, equipe montada no Moon]. Elas guardam o lugar, não o Pokémon: quem sai pela aba deixa a equipe, senão o próximo a ocupar a vaga entraria nela. **Não verificado:** equipes trancadas por uma competição.
- **Ícones do DS** (`a/0/0/7`): a tabela de paletas está no arm9 e é achada pela assinatura dos primeiros 24 bytes; ovo em 650 (Black e White) ou 683 (Black 2 e White 2), o ovo do Manaphy a seguir, e as formas depois deles, pela posição em `personal` +0x1E.
- **Ícones do 3DS:** uma tabela no código, 16 bytes por espécie (macho, fêmea, lista de formas, quantidade); o ovo é o último. Na geração 7 o desenho é o quadro de 40 × 30 em (12, 1).
- **Textos** (espécie, item, habilidade, natureza): `a/0/0/2`, 70, 54, 182 e 24 (Black e White) e 90, 64, 374 e 27 (Black 2 e White 2); `a/0/7/4`, 80, 98, 34 e 47 (X e Y); `a/0/7/3`, 98, 116, 37 e 51 (Omega Ruby e Alpha Sapphire);
  `a/0/3/2`, 55, 36, 96 e 87 (Sun e Moon) e 60, 40, 101 e 92 (Ultra Sun e Ultra Moon).

**Não verificado:** a aba com o mouse numa janela de verdade (os testes usam cliques e arrastos sintéticos, sem janela); a igualdade com o Transporter (falta um 3DS).

**Defeito achado de passagem, no motor de 3DS, corrigido:** o bloco de configuração 0x000B0000 (`systems/3ds/src/services.c`) estava com os bytes na ordem errada, e os jogos registravam o país 0. Um save começado antes
continua com o país que gravou.

### 3.6 Geração 3 para 4 e 4 para 5 (24/12/2026)

A mesma aba faz o papel do Pal Park e do Poké Transfer. Aqui há com o que comparar: os dois funcionam no nosso emulador, então a conversão foi conferida contra o que os próprios jogos gravaram.

| Prova | Resultado |
| --- | --- |
| 120 migrações reais do Pal Park (os cinco de GBA, vários destinos) | iguais byte a byte; diferem só os campos que o jogo põe na captura [M] |
| captura no show do Pal Park (Platinum, seis Pokémon) | os campos da captura e os 26 bytes que mudaram na Pokédex são iguais aos nossos [M] |
| 23 transferências reais do Poké Transfer (Black; Diamond, Pearl, Platinum, HeartGold e SoulSilver de origem) | iguais byte a byte [M] |
| Pokédex do Black depois de seis dessas transferências | igual, fora o contador e a soma do bloco, que mudam a cada salvamento [M] |
| os 45 pares (25 da 3 para a 4, 20 da 4 para a 5), com cópias de saves reais | todos gravam e relêem [M] |
| os nove jogos de DS abrindo um save que recebeu Pokémon | todos chegam ao mundo, sem aviso de save estragado [M] |
| ROMs dentro das builds criadas pelo launcher | lidas iguais às soltas [M] |
| queda em cada passo, saves danificados, bytes ao acaso, ASan e UBSan no Linux | sem perda e sem erro de memória [M] |

Fatos medidos:

- **Pal Park:** a espécie passa pela tabela nacional da ROM de GBA; amizade 70; habilidade da tabela de espécies da geração 3; PP cheio, com os PP Ups; a marca de apelido só sai se o idioma é o da ROM e o nome é o da espécie; o Deoxys
  toma a forma do cartucho de origem (Ruby e Sapphire normal, FireRed ataque, LeafGreen defesa, Emerald velocidade). O item é traduzido pela tabela de itens da geração 4, que guarda o número da 3, e 145 deles são recusados. Golpes recusados: 15, 19, 57, 70, 127, 148, 249 e 291.
- **Na captura:** lugar de encontro 55 (em 0x80; no Platinum, HeartGold e SoulSilver também em 0x46), a data do dia e o nível atual; no HeartGold e SoulSilver a bola vai também em 0x86.
- **Poké Transfer:** item fora; amizade 70; a natureza passa a ter um byte próprio (PID mod 25); os nomes trocam de alfabeto por uma tabela de 2.815 pares do programa que o Black manda ao outro DS (`dl_rom/child_r_eng.srl`); lugar 30001 (Celebi do evento 30010, os cães brilhantes do evento 30012).
  Golpes recusados: 15, 19, 57, 70, 127, 249, 431 e, conforme a origem, 432 (Diamond, Pearl e Platinum) ou 250 (HeartGold e SoulSilver). O Arceus com placa e a Giratina com a esfera voltam à forma normal, porque o item não vai.
- **Pokédex da geração 4:** o jogo recalcula o sexo pelo PID em vez de ler o que está no Pokémon, e um dos vetores de idioma tem o alemão antes do italiano.

**Não verificado:** o Poké Transfer do White 2 como prova (o piloto de teste não chega ao laboratório com o save que há), então Black 2 e White 2 foram conferidos pela abertura do save; a captura em Diamond, Pearl, HeartGold e SoulSilver, cujos campos vêm da leitura do código do jogo [D].

### 3.7 Gerações 1 e 2, nos dois sentidos (24/12/2026)

A aba faz o papel da Time Capsule. Ela funciona no nosso emulador, então as regras foram medidas nela, com a memória e os saves dos dois jogos, e a conversão foi comparada com o resultado.

| Prova | Resultado |
| --- | --- |
| trocas reais na Time Capsule (seis pares de jogos trocaram os grupos, mais seis trocas completas) contra a conversão | 462 campos iguais, nenhum diferente [M] |
| Pokédex depois da troca, partindo de zerada (três pares) | as duas formas de quem evoluiu ficam como vistas e capturadas; é o que gravamos [M] |
| pares com cópias de saves reais, nos dois sentidos | todos gravam e relêem [M] |
| os jogos abrindo as caixas que recebemos (Red, Blue, Gold, Silver e Crystal, pelo PC) | listas, fichas, retirada e troca de caixa certas; o Yellow foi só até o mundo [M] |
| os 1.200 desenhos dos seis jogos | conferidos à vista [M] |
| queda em cada passo, saves danificados, bytes ao acaso, ASan e UBSan no Linux | sem perda e sem erro de memória [M] |

Fatos medidos:

- **1 para 2:** golpes, PP, número do treinador, experiência, esforço e DVs passam iguais. O item é o byte de captura, trocado por uma tabela da ROM (`19→92 2D→53 32→AE`, e `5A 64 78 87 BE C3 DC FA FF→AD`). Amizade 70, sem Pokérus e sem dados de captura.
- **2 para 1:** o byte de captura recebe o item; os tipos são os da geração 1 (o Magnemite volta a ser só Elétrico); a espécie vira o número interno.
- **Evolução por troca:** Kadabra, Machoke, Graveler e Haunter evoluem na chegada, nos dois sentidos. A Everstone impede na geração 2; a geração 1 não a conhece. Quem evolui por troca com item não evolui. Sem apelido, o nome passa a ser o da forma nova.
- **Recusas:** a geração 2 recusa o grupo com espécie acima de 151, golpe acima de 165 ou carta (lista na ROM), e trata como estranho quem chega com um tipo que não é o da espécie, menos o Magnemite e o Magneton, que o código pula. Aqui a recusa vale para o Pokémon, não para o grupo.
- **Save da geração 1:** a caixa de agora fica à parte, e a cópia dela entre as doze está velha. O bit 7 do número da caixa diz se o jogador já trocou de caixa; enquanto não, o jogo **apaga as doze** na primeira troca. Ao gravar numa delas fazemos o mesmo antes: esvaziar e ligar o bit.
- **Save da geração 2:** a caixa de agora fica nos dois lugares, e o resto tem uma segunda cópia (cinco pedaços no Gold e no Silver, um no Crystal), usada quando a soma da primeira não bate.

**Deduzido:** o bit da Pokédex (evento 0x25 na geração 1, bit 0 dos estados na 2) vem do código do menu, que o consulta; não foi testado apagando-o num save.

### 3.8 Do Virtual Console para a geração 7 (24/12/2026)

A aba faz o papel do Poké Transporter com o Red, Blue, Yellow, Gold, Silver e Crystal; recebem o Sun, o Moon, o Ultra Sun e o Ultra Moon. O aplicativo original não roda aqui, então **não houve com o que comparar a conversão**: as regras vêm de guias lidos, e a prova é a leitura do resultado pelos próprios jogos.

| Prova | Resultado |
| --- | --- |
| sete Pokémon montados (brilhantes, Mew GF, Celebi, Unown, apelido com letras juntas) abertos no Sun e no Ultra Sun | fichas certas: natureza, habilidade, brilho, sexo, marca de Game Boy e "from the Kanto region in the good old days"; o Mew e o Celebi, com "a fateful encounter" [M] |
| os dois jogos salvando depois | as 960 vagas e o grupo voltam iguais, byte a byte [M] |
| cópias dos saves reais para os quatro jogos | as 20 combinações com Pokémon nas caixas gravam e relêem; a caixa do Yellow está vazia [M] |
| teste sintético, queda em cada passo, bytes ao acaso, ASan e UBSan no Linux | sem perda e sem erro de memória [M] |

Regras com fonte:

- **Natureza:** a experiência total, módulo 25. **Experiência:** volta ao começo do nível.
- **Potencial:** três valores em 31 e o resto sorteado; cinco no Mew e no Celebi. **Esforço:** zero.
- **Habilidade:** a oculta; quem não tem uma própria (na tabela da ROM ela repete a primeira) fica com a comum.
- **Brilho:** pelos DVs, como na geração 2. **Sexo:** pelo DV de ataque. Aqui as fontes divergem: Serebii e Smogon dizem que é sorteado, e a PokéBase, que uma versão mais nova passou a seguir a geração 2. Fica a segunda.
- **Origem:** o jogo de onde saiu, Poké Ball, número secreto zero, país e aparelho de quem recebe. O local é o texto 30013 (Kanto) ou 30017 (Johto). O Sun e o Moon sem a atualização não têm o 30017 e mostram "a distant land"; no Ultra Sun aparece "the Johto region" [M].
- **Recusas:** ovos; o Mew que não é o de distribuição (treinador GF, número 22796); o Celebi abaixo do nível 30; quem nasce do Odd Egg e sabe Dizzy Punch; quem segura uma carta.
- **Item (diferente do original, decisão do usuário de 26/12/2026):** a Smogon diz que ele impede a ida. Aqui o Pokémon vai e o item volta para a mochila do jogo de origem; se ela está cheia, vai para o PC do jogador (seção 3.12).

Deduzido, sem fonte lida:

- PP cheio com os PP Ups mantidos, amizade da espécie, dados de quem recebe iguais aos do caminho DS → 3DS, letra do Unown pela conta da geração 2.
- Sem apelido, o nome passa a ser o da geração 7 ("Farfetch’d"); com apelido, as letras juntas viram duas ("'s", "PK").
- Quem nasce do Odd Egg é reconhecido pela espécie, evoluções inclusive, e pelo golpe.
- O que era sorteado sai aqui de uma conta sobre o próprio Pokémon e o treinador que recebe: refazer a transferência dá sempre o mesmo resultado, e a aba mostra antes o que vai chegar.

**Não refeito:** o exame do Transporter contra Pokémon adulterados, que nenhuma das páginas lidas descreve.

Fontes: [Serebii](https://www.serebii.net/bank/poketransporter.shtml), [guia da Smogon](https://www.smogon.com/ingame/guides/pokemon_transfer_guide), [fórum da Smogon](https://www.smogon.com/forums/threads/pokemon-bank-update-gen-1-tms.3593429/), [PokéBase](https://pokemondb.net/pokebase/401401/anything-happens-pokemon-transfer-virtual-console-pokemon). Da Bulbapedia só se leu o que a busca mostrou.

### 3.9 A imagem de frente de cada Pokémon (24/12/2026)

A aba mostra a imagem de frente nas caixas e no cartão, em todas as gerações, lida da ROM do usuário. O código está em `pkmfront` (qual imagem) e `pkmmodel` (o desenho a partir do modelo 3D).

| Jogos | De onde vem |
| --- | --- |
| gerações 1 e 2 | o desenho da batalha; o fundo é tirado a partir da borda |
| geração 3 | a tabela de 440 desenhos e as duas de paletas (normal e brilhante) |
| geração 4 | `poketool/pokegra/pokegra.narc` (`pl_pokegra` no Platinum, `a/0/0/4` no HeartGold e no SoulSilver) e o pacote das outras formas |
| geração 5 | `a/0/0/4`, 20 arquivos por espécie |
| X e Y | nenhum desenho no jogo: o modelo em `a/0/0/7` |
| Omega Ruby e Alpha Sapphire | os desenhos de `a/2/6/3`; os cortados e os ovos, do modelo em `a/0/0/8` |
| Sun e Moon; Ultra Sun e Ultra Moon | os desenhos de `a/2/4/0` e `a/2/4/4`; os cortados e os ovos, do modelo em `a/0/9/4` |

Fatos medidos:

- **Desenhos cortados pelo próprio jogo:** uns 90 por jogo do Omega Ruby em diante encostam na borda do quadro de 128 × 128 e perdem uma ponta (as asas do Moltres, a cauda do Mega Charizard Y). A borda é conferida em cada desenho, e esses saem do modelo.
- **Fundo do Game Boy:** o branco do Pokémon e o do fundo são a mesma cor. A volta da cauda do Raichu fica presa e o branco da Blissey vaza pelo contorno. Os casos foram vistos um a um nos seis jogos, e uma tabela com 92 pontos os acerta.
- **Pacote de modelos:** o arquivo 0 diz, por espécie, o primeiro modelo, quantos são e se a fêmea é outra. Na geração 6 cada modelo ocupa oito arquivos (0 = modelo, 2 e 3 = texturas, 5 = animações); na 7, nove, a partir do arquivo 1 (0 = modelo, 1 e 2 = texturas, 4 = animações). O último modelo é o ovo.
- **Formato da geração 6:** BCH, com uma tabela de realocação; o Omega Ruby e o Alpha Sapphire usam uma versão mais nova, com mais uma área de dados. Na animação, posição, rotação e escala vêm nesta ordem.
- **Formato da geração 7:** seções com o nome em claro (`gfmodel`, `material`, `mesh`, `texture`, `shader`). As listas de comandos da GPU, os programas e os parâmetros de cada material são os mesmos da geração 6. A rotação da
  animação é um eixo cujo comprimento é a metade do ângulo; as outras seções movem as texturas (3, a expressão dos olhos), trocam cores (5) e escondem malhas (6, a língua comprida do Gengar). Conferido nos 1.154 modelos do Ultra Moon: a leitura das seções e dos materiais acaba no byte esperado.
- **Câmera e luz:** no X, a ficha mostra o modelo virado 20,8 graus, com uma luz de cima e da frente. Nos desenhos da geração 7 o modelo está uns 22 graus para o outro lado (medido pela silhueta de 16 deles), com a mesma luz.
- **Peças que só servem aos golpes:** o modelo da geração 6 traz todas ligadas (o escudo do Chesnaught, a varinha da Delphox, o olho fechado do Froakie). No arquivo 5, as partes 2 em diante dizem quais aparecem em cada animação e as 20 em diante, que pedaço da textura vai na boca e nos olhos; vale a primeira de cada, a da espera.
- **Ordem de desenho:** dentro de uma camada, a ordem em que o modelo lista as malhas. Em outra ordem, a névoa cobre o rosto do Spiritomb e o globo do olho cobre as pupilas do Venomoth.
- **Textura 2 (`...Nor`):** não é relevo. Guarda para onde a superfície olha no modelo em repouso, com metade do comprimento (correlação de 0,80 a 0,85 com a normal, eixo por eixo, em 6.825 malhas do X), e a luz a usa sem normalizar. Só vale nos materiais marcados com `0x0201` em `0xA6`. Contra os desenhos prontos, a diferença média de cor caiu de 31,5 para 28,0 no Omega Ruby (232 Pokémon) e de 29,2 para 25,3 no Ultra Moon (91).
- **Quadro da animação:** o primeiro, a não ser que outro mostre bem mais do Pokémon (asas abertas). Quem é fino visto de frente é visto um pouco de cima.

| Prova | Resultado |
| --- | --- |
| todas as espécies, formas e sexos, normais e brilhantes, nos 28 jogos | todas com imagem, inclusive os ovos [M] |
| os modelos do X contra o que o jogo desenha na ficha | mesmas cores, mesmo contorno, à vista [M] |
| as 984 imagens do X, vistas uma a uma | sem peça sobrando, sem rosto faltando e sem mancha de sombra [M] |
| os 95 desenhos cortados do Ultra Moon e os 93 do Sun, refeitos do modelo | inteiros, vistos um a um, normais e brilhantes no Ultra Moon [M] |
| arquivos com bytes trocados ou cortados, com ASan e UBSan no Linux | sem erro de memória; o pior desenho levou meio segundo [M] |

**Limites:** o Spinda sai sem as manchas, que dependem do número de cada um; os Pokémon de modelo e os de desenho pronto do mesmo jogo não têm exatamente a mesma pose.

### 3.10 Os stats e os golpes no cartão (24/12/2026)

Na caixa o jogo não guarda os stats: ele os calcula quando o Pokémon sai dela. O cartão faz a mesma conta, com as bases da ROM, o potencial, o esforço, a natureza e o nível [M]:

| Gerações | Conta (o HP soma o nível e 10 no lugar do 5) |
| --- | --- |
| 1 e 2 | `((base + DV) x 2 + raiz(esforço) / 4) x nível / 100 + 5`; na 1 os dois especiais são um só |
| 3 a 7 | `(2 x base + IV + EV / 4) x nível / 100 + 5`, e a natureza muda 10% para cima e para baixo; o Shedinja tem sempre 1 de HP |

- **Formas:** na geração 4 elas têm linhas próprias depois das espécies, sem nada que aponte para elas: Deoxys 496 a 498, Wormadam 499 e 500 e, do Platinum em diante, Giratina 501, Shaymin 502 e Rotom 503 a 507 [M, nas ROMs]. No GBA a tabela traz o Deoxys normal, e os stats da forma de cada jogo estão à parte: foram achados no Emerald, no FireRed e no LeafGreen [M].
- **Golpes:** os nomes vêm da ROM. São 165, 251, 354, 467, 559, 617 (X e Y), 621 (ORAS), 719 (Sun e Moon) e 728 (Ultra), nos 28 jogos sem nome vazio [M].

| Prova | Resultado |
| --- | --- |
| os stats calculados contra os que o jogo gravou na equipe, em saves de 24 jogos | iguais em 166 de 183; os outros 17 estão explicados abaixo [M] |

Os 17: oito do Red e do Yellow já estavam no nível 100 quando ganharam mais esforço, e na geração 1 o jogo só refaz a conta ao subir de nível ou ao tirar da caixa [D]; oito são os mesmos dois ovos em quatro perfis do Diamond, e o cartão não mostra stats de ovo; um é de um save de teste, com números inventados.

**Os tipos (25/12/2026).** Os das espécies estão nos dados de cada uma (bytes 6 e 7; 7 e 8 na geração 2) e os dos golpes na tabela dos golpes, com três numerações [M]:

| Gerações | Numeração | Tipo do golpe |
| --- | --- | --- |
| 1 e 2 | os especiais começam no 20; o Aço é 9 e o "???" do Curse é 19 | byte 3 de linhas de 6 (na 1) e 7 bytes (na 2) |
| 3 e 4 | 0 a 17, com o "???" no 9 | byte 2 de linhas de 12 bytes; na 4, byte 4 de `waza_tbl` |
| 5 a 7 | sem o "???", e a Fada (17) da 6 em diante | byte 0 do registro de cada golpe |

Conferidos nas 28 ROMs com espécies e golpes conhecidos, inclusive os que mudaram de tipo (o Bite na geração 2, o Charm e o Clefairy na 6). O tipo do Arceus e o do Silvally saem do número da forma [M para o primeiro; D para o segundo]. Os símbolos são desenhados pelo launcher; não saem das ROMs.

**Os ícones dos itens [M].** Vistos em folhas de contato: os 20 jogos que os têm dão um ícone para todos os itens.

| Jogos | Ícones | De item para arquivo |
| --- | --- | --- |
| gerações 1 e 2, Ruby e Sapphire | não existem | o cartão usa uma mochila desenhada (as bolas do Ruby e do Sapphire vêm da batalha) |
| Emerald, FireRed, LeafGreen | 24 x 24, comprimidos | tabela com os endereços da imagem e da paleta |
| Diamond, Pearl, Platinum / HeartGold, SoulSilver | `itemtool/itemdata/item_icon.narc` / `a/0/1/8` | a mesma tabela que dá o número do item no GBA |
| geração 5 | `a/0/2/5` | tabela no código; o item 0 aponta para o ícone vazio do fim do pacote |
| X e Y / ORAS / geração 7 | `a/0/9/4` / `a/0/9/2` / `a/0/6/1`, 32 x 32 | tabela no código, com um arquivo por item |

**Não verificado:** o treino especial da geração 7 (o Bottle Cap), porque nenhum save tem um Pokémon treinado; nenhuma equipe tinha Deoxys, Shedinja ou as outras formas da geração 4.

**A Poké Ball e o lugar da captura (25/12/2026) [M].** Lidos do Pokémon e dos textos da ROM; conferidos nos saves de teste das sete gerações: nenhum lugar ficou sem nome no jogo que o numera (no 3DS, com o inicial da equipe de um jogo de cada par: Aquacorde Town, Route 101, Iki Town e Route 1).

| Geração | Bola | Lugar, nível e data | Nomes dos lugares |
|---|---|---|---|
| 1, Gold e Silver | não guarda | não guarda | |
| Crystal | não guarda | bytes 29 e 30: hora e nível; sexo do treinador e lugar | tabela no código, com 95 lugares |
| 3 | 4 bits em 0x46 | 0x45; nível em 0x46; sem data | tabela do mapa: Hoenn (0 a 87) no Ruby e no Sapphire, Kanto (88 a 196) no FireRed e no LeafGreen, as duas e os lugares novos (197 a 212) no Emerald |
| 4 | 0x83; no Platinum, no HeartGold e no SoulSilver vale antes o 0x86 | 0x80 (0x46 no Platinum e nos dois de Johto); 0x84; 0x7B | três arquivos: do jogo, 2000 em diante (trocas) e 3000 em diante (eventos) |
| 5 | 0x83 | 0x80; 0x84; 0x7B | quatro arquivos: do jogo, 30001 (trocas e regiões), 40001 (eventos) e 60001 (pessoas) |
| 6 e 7 | 0xDC | 0xDA; 0xDD; 0xD4 | os mesmos quatro |

- As bolas 1 a 16 são os itens 1 a 16; as 17 a 24, os itens 492 a 499; a 25 é o 576 (Dream Ball) e a 26 o 851 (Beast Ball).
- O Ruby e o Sapphire não têm ícone de item, mas têm o desenho das doze bolas usado na batalha, e o cartão usa esse.
- A numeração dos lugares muda de geração para geração. Quando o Pokémon veio de outra, o cartão mostra a região do jogo de origem [D].
- Que 126 e 127 são presente e evento no Crystal, e 253 a 255 ovo, troca e evento no GBA, não foi visto num save [não verificado].

### 3.11 Da geração 6 para a 7 e entre jogos da mesma geração (25/12/2026)

Decisão do usuário: a aba cobre também a 6 → 7 e os jogos da mesma geração, sem evolução por troca ("a aba só muda o Pokémon de lugar"). Isto não é a conexão entre janelas (seção 6): nada acontece dentro do jogo.

**6 → 7.** Segue o Pokémon Bank [D, Bulbapedia, "Pokémon Bank"]: só de ida, e não vão ovos, fundidos nem a Pikachu fantasiada. No Bank o item ia para a mochila e se perdia se ela estivesse cheia; aqui o Pokémon não vai. O registro quase não muda: some o que só a geração 6 usa (bolsa de treino, tipo de encontro), as marcas passam a dois bits cada, e a habilidade e os PP são refeitos com as tabelas do destino. **Não verificado:** o que o Bank fazia com os dados do Super Training (mantidos).

**Quem está com o Pokémon (3DS).** Com outro treinador, entram o nome e o sexo dele, a amizade recomeça na da espécie, a afeição em 0, e o lugar entra no histórico. De volta ao dono (mesmo número, nome e sexo), vale de novo o que ele tinha. O número do treinador lido do save é o mesmo do inicial da equipe em cinco saves [M].

**Mesma geração.** Até a 5 os bytes gravados são idênticos aos de origem. Fica quem o outro jogo não conhece; as quantidades são as de cada ROM [M]:

| | Itens | Golpes |
| --- | --- | --- |
| Diamond e Pearl / Platinum / HeartGold e SoulSilver | 465 / 468 / 537 | iguais |
| Black e White / Black 2 e White 2 | 627 / 639 | 560 |
| X e Y / Omega Ruby e Alpha Sapphire | 718 / 776 | 618 / 622 |
| Sun e Moon / Ultra Sun e Ultra Moon | 921 / 960 | 720 / 729 |

As formas de cada espécie também saem da ROM: o Black e o White não têm as formas Therian, a Resolute do Keldeo nem as do Kyurem.

**Mochila da geração 6 [M].** Em `main + 0x400`; cada entrada tem 4 bytes (item e quantidade):

| Bolso | X e Y | Omega Ruby e Alpha Sapphire |
| --- | --- | --- |
| Itens | 0 (400) | 0 (400) |
| Itens importantes | 0x640 (96) | 0x640 (96) |
| TM e HM | 0x7C0 (106) | 0x7C0 (108) |
| Remédios | 0x968 (64) | 0x970 (64) |
| Berries | 0xA68 (72) | 0xA70 (72) |

O bolso de cada item está na ROM (`a/2/2/0` no X e Y, `a/1/9/7` nos outros), no mesmo lugar do registro que no DS.

**Pokédex do GBA [M].** No setor 0: pegos em 0x28 e vistos em 0x5C, com mais duas cópias dos vistos (Ruby e Sapphire 0x938 e 0x3A8C, Emerald 0x988 e 0x3B24, FireRed e LeafGreen 0x5F8 e 0x3A18), iguais entre si em cinco saves reais.

| Prova | Resultado |
| --- | --- |
| 12 Pokémon com 12 itens levados ao Sun, e o save de origem aberto no nosso emulador (X e Omega Ruby) | o jogo mostra os 12 nos bolsos certos, e a Potion soma à que já havia [M] |
| cópias de saves reais, até 60 Pokémon por par: HeartGold → Diamond, Diamond → Platinum, Black → Black 2, Emerald → FireRed, FireRed → Ruby, Crystal → Gold e Red → Blue | todos chegaram, com os bytes iguais [M] |
| o mesmo com X → Sun, X → Omega Ruby e Ultra Moon → Sun (caixas cheias por transferência) | 60 de 60 em cada, relidos sem erro [M] |
| todos os pares, com ROMs e saves sintéticos | `pkm_test` [M] |

**Não visto em jogo:** os Pokémon destas rotas novas na caixa do Sun, porque o save disponível ainda não chegou a um PC.

### 3.12 Da geração 2 para a 3, e o item na 2 → 7 (26/12/2026)

Nenhum jogo nem aplicativo oficial leva um Pokémon da geração 2 para a 3. **As regras abaixo são nossas**, aprovadas pelo usuário, e seguem as do Virtual Console para a geração 7 onde dá. Vale do Gold, Silver e Crystal para o Ruby, Sapphire, Emerald, FireRed e LeafGreen, só de ida. Da geração 1, passa-se antes pela 2.

| O quê | Regra |
| --- | --- |
| quem vai | os 251, sem evoluir na chegada; não vão ovos nem quem segura carta |
| o que fica igual | espécie, nível, experiência, golpes, PP Ups, apelido, treinador, número, sexo, brilho e letra do Unown |
| natureza | a experiência total, módulo 25 |
| habilidade | uma das comuns da espécie |
| IVs | o dobro do DV mais 1 (0 a 15 vira 1 a 31); o Special serve aos dois |
| EVs | zero: na geração 2 a conta é outra |
| item | vai junto se a geração 3 o tem; se não (e todo TM), volta para a mochila |
| origem | Poké Ball, "de uma troca", o jogo que recebe, número secreto zero, amizade da espécie, sem Pokérus |

A aba mostra tudo isso antes de confirmar. Natureza, sexo, brilho e letra do Unown saem, na geração 3, de um só número; ele é procurado por uma conta sobre o próprio Pokémon, e refazer dá sempre o mesmo resultado.

**Medido nas ROMs [M].** As 251 espécies têm os mesmos stats base, curva de crescimento e proporção de sexos nas duas gerações, e os 251 golpes, os mesmos PP; por isso nível e experiência passam sem conta. Dos itens, 108 têm par: 96 com o mesmo nome, dois que só mudam a grafia (Elixer e Max Elixer) e as dez frutas antigas, que viram as de mesmo efeito (Berry, Oran Berry; Gold Berry, Sitrus Berry; e assim por diante).

**A mochila da geração 2 [M].** O bolso de cada item está na ROM (tabela de 7 bytes por item, achada por assinatura). No save há contagem de TMs, 20 itens, 25 itens-chave e 12 bolas, e 50 vagas no PC do jogador. O item devolvido soma à pilha que já existe, até 99; sem lugar na mochila, vai para esse PC; sem lugar nos dois, o Pokémon não vai.

| Prova | Resultado |
| --- | --- |
| cópias de saves reais de Gold e Crystal para os cinco jogos de GBA | as dez combinações gravam e relêem; no FireRed e no LeafGreen foram seis por vez, o que cabia nas caixas [M] |
| Emerald, Ruby e FireRed abertos no nosso emulador, com seis dos que chegaram | fichas certas: natureza, habilidade, número, brilho do Unown, apelido com letras juntas, item e stats iguais aos que a aba mostrou; o lugar aparece como "obtained in a trade" ou "Met in a trade" [M] |
| Emerald e Ruby salvando com os Pokémon na caixa | "saved the game", sem aviso de erro [M] |
| TM19 e Pink Bow devolvidos, vistos no Gold e no Crystal | aparecem nos bolsos; no Crystal, com os 20 itens ocupados, o Pink Bow foi para o PC (lido no save) [M] |
| os do Crystal seguindo do Emerald para o Platinum | gravam e relêem com os mesmos stats, e as frutas vão junto [M] |
| 2 → 7 com item, do Crystal para o Sun e o Ultra Moon | gravam, e o item volta para a origem [M] |
| teste sintético, queda em cada passo, bytes ao acaso, ASan e UBSan no Linux; 28 defeitos plantados | sem falha; 27 pegos, e o que sobra não muda o resultado (só a pressa da busca) [M] |

**Não verificado:** o Mew obedecendo em batalha (o bit que o jogo exige é gravado, mas nenhuma luta foi jogada), e a equipe das fichas foi montada na cópia do save, sem retirar os Pokémon pelo PC do jogo.

## 4. O que falta no nosso motor

| Serviço | Para quê | Hoje [R] | Trabalho |
| --- | --- | --- | --- |
| `nwm::UDS` | sem fio local | responde sucesso, sem dados | **a peça central**: criar, achar, entrar e sair de uma rede; anúncio; envio e recepção; quem está conectado. Até 16 nós no sistema [L]; os jogos usam até 4 [N] |
| `frd:u` | identidade e amigos | "não conectado", chave zerada | identidade estável **por perfil**: duas janelas não podem parecer o mesmo console; depois, a lista de amigos |
| `cfg:u` | nome e identificador do console | iguais para todos ("PLAYER") | valores por perfil |
| `ir:USER` | infravermelho | vazio | envio, recepção e conexão entre janelas. O Azahar deixa sem implementar parte desses comandos [L]: **não há com quem comparar** |
| `cecd:u` | StreetPass (geração 6) | vazio | caixas de mensagens em disco e entrega entre perfis, mesmo sem as duas janelas abertas ao mesmo tempo |
| `cam:u` | QR Code | vazio | entregar ao jogo uma imagem escolhida no menu, no formato da câmera |
| `mic:u` | Game Chat (geração 6) | vazio | microfone real, ou responder "silêncio" |
| `ac:u`, `act:u`, `soc:U`, `ssl:C`, `http:C` | internet | vazio | só para a F7 |

**O que os jogos já pedem hoje**, com um save no mundo e sem abrir menu de conexão [M]:

| Jogo | Quadros | Abrir rede (`001D`) | Fechar rede (`0008`) | Escutar (`000F`) |
| --- | --- | --- | --- | --- |
| Pokémon X | 3.000 | 45 | 44 | 107 |
| Pokémon Alpha Sapphire | 2.800 | 32 | 31 | 77 |
| Pokémon Sun | 3.000 | 41 | 40 | 108 |
| Pokémon Ultra Sun | 3.000 | 40 | 39 | 105 |

Sem carregar o save (medido no Alpha Sapphire), o rádio não é chamado. Os quatro usam os mesmos comandos, então uma implementação deve servir aos oito.

**Desempenho com várias janelas.** Início de jogo, 1.600 quadros, sem janela, duas rodadas (a diferença entre elas foi de 2 quadros por segundo no máximo), no Ryzen 7 5800X3D [M]. O tempo real pede 60:

| Juntos | Quadros por segundo de cada um |
| --- | --- |
| X sozinho; Ultra Sun sozinho | 125; 114 |
| X e Y | 109 e 120 |
| Ultra Sun e Ultra Moon | 98 e 98 |
| X, Y, Omega Ruby e Alpha Sapphire | 92, 100, 154 e 157 |

Há folga para 4 neste computador. **Não foi medido**: com as janelas abertas, com a alta resolução na placa de vídeo, em batalha de 4, nem com quatro jogos de geração 7, os mais pesados.

## 5. O que só existia pela internet

- **Os servidores:** o jogo online do 3DS acabou em 8/04/2024, e o Global Link, em 24/02/2020 [D].
- **GTS, Wonder Trade, Battle Spot Free e vídeos** poderiam funcionar entre janelas com um servidor local nosso. Os jogos usam a biblioteca de rede NEX da Nintendo [M]; o servidor teria de
  imitar conta, entrada, formação de pares e armazenamento, e a ligação direta entre os jogos.
- **O ganho é menor do que parece:** trocar e batalhar já funciona pelo sem fio local. O que se ganha são as telas e a surpresa do Wonder Trade, com no máximo 4 participantes.
- **Rating, competições, Global Missions e Game Sync** dependiam também do site. Fora da proposta.
- **O servidor comunitário Pretendo** não atende a geração 7, e o estado da geração 6 não está claro [D]. Usá-lo quebraria o requisito [NF-08](requisitos.md) (nenhuma rede durante o jogo).

## 6. Ordem proposta

Cada fase termina com os oito jogos iguais nas comparações de imagem e com a conexão do Game Boy, do GBA e do DS intacta.

| Fase | Entrega | Como se prova |
| --- | --- | --- |
| **F0** Preparação | registro do que os jogos trocam com `nwm::UDS`, `frd:u` e `ir:USER`; identidade por perfil; prova da escrita no save de geração 6 e 7 | um save alterado por nós abre no jogo, sem aviso |
| **F1** Rede local entre 2 janelas | um jogo aparece no PSS e na Festival Plaza do outro | X vê Y; Sun vê Moon; janela que fecha some da lista |
| **F2** Troca e batalha de 2 | Link Trade, Link Battle, Quick Link, O-Power, mensagens; os pares da seção 2.3 | troca conferida nos dois saves; batalha até o fim; queda no meio não duplica nem perde Pokémon |
| **F3** Até 4 janelas | Multi, Battle Royal, missões, Contest em grupo, duplas da Maison, do Institute, da Tree e da Agency | uma partida de cada, com 4 janelas |
| **F4** Infravermelho | troca e batalha da geração 6 | igual à F2, por outro meio |
| **F5** Encontros e QR | StreetPass, Friend Safari, Secret Base e QR por imagem, Mystery Gift local | dado de um perfil aparece no outro |
| **F6** DS → 3DS | transferência da BOX 1 (seção 3) | conversão conferida com transferências reais, se houver |
| **F7** Servidor local | GTS, Wonder Trade, Battle Spot Free, vídeos | só depois de um estudo próprio |

**A F6 não depende das outras** e pode vir antes; a F0 já tira a maior dúvida dela. O launcher ganha "Jogar em grupo" para o 3DS a partir da F2.

## 7. Riscos

| Risco | Tratamento |
| --- | --- |
| O jogo espera o tempo real do outro lado, e o turbo ou uma janela lenta derruba a conexão | medir na F1; se preciso, travar o turbo enquanto houver conexão, ou os passos, como no DS |
| Perder ou duplicar Pokémon numa queda | testes que cortam a conexão em cada etapa; cópia do save antes de cada sessão |
| Infravermelho sem referência para comparar | só a conduta dos próprios jogos; por isso vem depois da rede local |
| Saves de teste no começo da história: várias mecânicas só abrem mais tarde | aproveitar os saves do usuário, em cópia, ou combinar um roteiro como o do DS |
| Fase grande demais para conferir de uma vez | cada fase é entregue e testada sozinha |

O Azahar serve de comparação na rede local: o projeto Citra, de que ele deriva, anunciou troca e batalha funcionando no X, Y, ORAS, Sun e Moon; Ultra Sun e Ultra Moon não foram citados [D].

## 8. Decisões do usuário

| # | Decisão | Recomendação |
| --- | --- | --- |
| D1 | Reverter "conexão entre janelas fora do escopo" no 3DS e aprovar a F0 à F3 | **sim**: é onde está quase todo o valor. **Aprovada em 25/12/2026** |
| D2 | DS → 3DS: transferência própria (A) ou os aplicativos originais (B) | **A, aprovada em 24/12/2026** |
| D3 | Você tem um 3DS com o Bank e o Transporter instalados? | se tiver, guardar transferências de teste **antes de 25/02/2027** |
| D4 | Quando fazer a F6 | logo depois da F2, ou antes se for a sua prioridade |
| D5 | Servidor local para GTS, Wonder Trade e Battle Spot (F7) | **feito em 25/12/2026**, com o servidor dentro do programa e nenhuma rede externa |
| D6 | Game Chat por voz | deixar de fora: as janelas estão no mesmo computador |
| D7 | Geração 1 e 2 → 3DS com os nossos Red, Blue, Yellow, Gold, Silver e Crystal (no aparelho, só as versões do Virtual Console) | **aprovada; feita em 24/12/2026** (seção 3.8) |

## 9. O que não foi verificado

- **Nenhuma troca de dados entre duas janelas foi tentada.** As fases são proposta, não resultado.
- As páginas do 3dbrew e da Bulbapedia recusaram a leitura automática; delas só há o que a busca mostrou. As regras de conversão campo a campo seguem sem fonte lida.
- Não há manual lido do Y, do Ultra Sun e do Ultra Moon (os endereços testados não existem). O que se diz dos Ultra vem dos textos do jogo e da Serebii.
- Não achar algo nos textos não prova que não existe: o Contest em grupo do ORAS, por exemplo, só apareceu no manual.
- Dos módulos carregados à parte, foram examinados os do X, Alpha Sapphire, Sun e Ultra Sun.

## 10. Fontes

- Manuais oficiais [N]: [Omega Ruby](https://csassets.nintendo.com/noaext/image/private/t_KA_PDF/manual-3DS-pokemon-omega-ruby-version-en),
  [Pokémon X](https://csassets.nintendo.com/noaext/image/private/t_KA_PDF/manual-3DS-pokemon-x-version-en),
  [Pokémon Sun](https://csassets.nintendo.com/noaext/image/private/t_KA_PDF/manual-3DS-pokemon-sun-en),
  [Pokémon Bank](https://csassets.nintendo.com/noaext/image/private/t_KA_PDF/manual-3DS-pokemon-bank-en),
  [Poké Transporter](https://csassets.nintendo.com/noaext/image/private/t_KA_PDF/manual-3DS-poke-transporter-en).
- Transferência: [Serebii, Poké Transporter](https://www.serebii.net/bank/poketransporter.shtml).
- Fim do Bank: [Kotaku](https://kotaku.com/pokemon-3ds-bank-transporter-app-shutdown-online-services-2000724131), [RPG Site](https://www.rpgsite.net/news/21103-pokemon-bank-will-be-completely-shut-down-on-february-25-2027),
  [gaming.net](https://www.gaming.net/pokemon-bank-ends-service-in-february-2027-as-the-pokemon-company-completes-its-move-off-the-3ds/).
- Fim da rede e do Global Link: [Nintendo Network](https://en.wikipedia.org/wiki/Nintendo_Network), [Nintendo Everything](https://nintendoeverything.com/pokemon-global-link-service-ending-late-february-2020/).
- Compatibilidade: [Serebii, Ultra Sun e Ultra Moon](https://www.serebii.net/ultrasunultramoon/compatibility.shtml), [Serebii, Battle Maison](https://serebii.net/omegarubyalphasapphire/battlemaison.shtml).
- Friend Safari: [PokéCommunity](https://www.pokecommunity.com/threads/pokemon-x-y-faq.344637/). Proteção do save da geração 7: [GBAtemp](https://gbatemp.net/threads/pokemon-sun-and-moon-save-editor.445376/post-6767651).
- Emulação e servidor comunitário: [Citra](https://citra.azahar-emu.org/entry/announcing-networking-support/), [fórum do Pretendo](https://forum.pretendo.network/t/pokemon-x-y-oras/20019).

## 11. O que a implementação mostrou

Tudo medido nos jogos, sem janela, com saves de teste, em 25 e 26/12/2026 [M].

| Dúvida do levantamento | Resposta |
| --- | --- |
| As janelas precisam andar travadas, como no DS? | não: cada jogo anda no próprio passo, e só dividem a hora comum e as caixas de mensagens |
| Battle Maison com um amigo é a pessoa ou só a equipe dela? | é a pessoa, em X/Y **e também** em Omega Ruby/Alpha Sapphire; o par se acha pelo infravermelho |
| Battle Institute em dupla | não há como chegar lá: em X e Y a dupla é só para as "Download Tests", provas distribuídas pela rede; Omega Ruby e Alpha Sapphire têm o texto, mas não o lugar |
| Pokémon de vizinhos no Pokémon-Amie | aparecem na sala (X e Y) |
| Missões da Festival Plaza | sem fio local e internet; os dois jogadores somam no mesmo placar |
| Battle Agency | usa o jogador da outra janela, se ele já alugou um Pokémon; a batalha com ele não foi jogada |
| Battle Tree em dupla | é a outra pessoa; o par se forma pelo Quick Link |
| Digital Player ID e regras de competição | o jogo abre, espera pelo infravermelho e cancela; ninguém envia essas regras aqui |
| X e Y falam com Omega Ruby e Alpha Sapphire pela internet? | as mensagens entre consoles têm formatos diferentes (abertas e cifradas), e o programa traduz uma para a outra |
| Battle Spot junta X/Y com Omega Ruby/Alpha Sapphire? | não: cada dupla de jogos pede uma sala própria. O mesmo vale para Sun/Moon e Ultra Sun/Ultra Moon |
| O BuzzNav recebe notícias sem StreetPass? | sim, pela internet do PSS: cada jogo guarda a sua no servidor e pede as dos outros pelo número. O servidor recusava esse pedido (método 48 do [Data Store da geração 6](https://nintendo-wiki.pretendo.network/docs/nex/protocols/datastore/pokemon-generation-6)); corrigido em 26/12/2026 e provado com a entrega do StreetPass desligada |
| As partidas que tinham só começado chegam ao fim? | sim (26/12/2026). Omega Ruby × Alpha Sapphire: Battle Spot Triple e Rotation, até a desistência. Sun × Moon: Double, até a desistência, e Battle Royal com 4 janelas, até o fim natural. X × Omega Ruby: batalha de 2 pela internet, até o fim. O-Power e "Nice!" recebidos de uma janela na outra |
| Funciona no Linux? | sim: Omega Ruby × Alpha Sapphire na internet (com as notícias) e uma Wonder Trade completa entre X e Y, sem janela, no WSL |

**Sem como verificar aqui:** receber um Mystery Gift de verdade e comparar com o servidor oficial, que não existe mais; os tempos oficiais do Battle Spot da geração 7; e a Battle Agency num save que chegou lá jogando.

**Não verificado:** batalha com quatro janelas da geração 7 abertas na placa de vídeo, em alta resolução; é o item de desempenho do roteiro manual.
