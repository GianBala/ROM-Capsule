# Plano de ação: conexão entre duas janelas no Nintendo DS (17/11/2026)

Plano feito pelo Opus para ser executado pelo Sonnet, em tarefas separadas, e aplicado só depois da decisão do usuário. **Nada deste plano foi
implementado.** (**Atualização de 18/11/2026: a implementação está em andamento; ver o "Estado" abaixo e as seções "Resultados da F0", "F1", "F2" e "F3".**) Ele reverte as linhas "Wi-Fi do DS fictício" e "Sem conexão entre janelas no DS" de [decisoes.md](decisoes.md) (já revertidas em 18/11/2026).

**Estado (18/11/2026):** o usuário respondeu as decisões D1 a D8 (seção 8.4): aplicar **F0 a F4 agora**; F5 (Pal Park) e F6 (Poké Transfer) ficam em espera,
decididas depois com os resultados de F0.8, F0.9 e F4. **Também decidido no mesmo dia:** o DS usa um **arquivo de link próprio** (`systems/nds/src/dslink.c`), com o
`common/src/link.c` intacto (D10), e o grupo tem teto de **4 janelas** simultâneas, como os 4 perfis do projeto (D8). A pesquisa de quantas pessoas cada recurso aceita
está na seção 3.1.1.

**Estado da implementação (fim de 18/11/2026):** F0 feita (salvo o oráculo do chip, F0.2, e a linha de base completa), **F1 (chip do Wi-Fi) com os passos 1 a 5 e 7 a 12 da ficha**, **F2 (link) com o `dslink`, as gerações, o "ar" (`wifi_ar.c`), o gancho no laço do motor e o `--link`**, e **F3 com a primeira troca real entre duas janelas (HeartGold↔SoulSilver, conferida nos saves)**. Faltam: batalha (Coliseu ou Union Room com Pokémon de nível baixo), as outras combinações da geração 4, a F4 (geração 5; **sem saves**), os passos 6 e 13 da ficha (canal pelo rádio e `VCOUNT`), as medidas contra o melonDS (F2.6) e de desempenho (F2.8), e a decisão sobre ligar o item do menu (`HAS_LINK`). Nada commitado.

Convenção de fontes usada em todo o documento: **[M]** medido (por execução; quando a medida é de um documento do projeto, ele é citado), **[D]** documentação
pública (GBATEK, Bulbapedia, Serebii e afins), **[L]** lido no código da referência (melonDS, commit `906e9eb`; ponteiros no Apêndice A, sem código colado),
**[R]** lido no nosso repositório, **[H]** hipótese ainda não verificada. **Nenhuma medição nova foi feita para escrever este plano**: os números marcados [M]
vêm dos documentos citados; as contas da janela W (seção 3.4) são cálculo, não medida.

## 1. Resumo executivo e o que o plano não cobre

**Objetivo.** Duas janelas do DS abertas no mesmo PC conversam pelo sem fio local do aparelho, como hoje o Game Boy, o Color e o GBA conversam pelo cabo:
mesmo ponto de encontro local (socket Unix por geração, um único par, nada de rede), passos travados (lockstep), `--link`, `--link-sock`, `--perfil`. Alvos:
troca e batalha na geração 4 (Diamond, Pearl, Platinum, HeartGold, SoulSilver) e na geração 5 (Black, White, Black 2, White 2), mais o **Pal Park**
(GBA para geração 4) e o **Poké Transfer** (geração 4 para geração 5).

**O que a pesquisa mostrou (detalhes na seção 3).**

- A troca e a batalha locais das duas gerações passam pela biblioteca de sem fio do NitroSDK (WM: pai e filhos, quadros MP). Hoje o `wifi.c` é um
  esboço de 87 linhas que só faz a inicialização passar [R]. É preciso escrever o **controlador do chip Wi-Fi** (MAC: transmissão, recepção, contador de
  microssegundos, beacons, o ciclo MP pai/filho, interrupções), a escrita em `VCOUNT` e o canal tirado dos registradores do rádio. É a maior obra do plano.
- O transporte atual (`LinkMsg` de 64 bytes, fila de 64) não carrega quadros de até 2.376 bytes. O plano cria um **link próprio do DS**
  (`systems/nds/src/dslink.c`, mensagens de tamanho variável) e deixa o `common/src/link.c` **intacto**: o Game Boy, o Color e o GBA nem compilam o arquivo novo.
- O sincronismo é o mesmo lockstep, com **W = 2.048 ciclos do ARM9 (30,6 µs)**: o evento mais curto do ar é o preâmbulo curto de 96 µs, e a regra do
  projeto pede latência de pelo menos 2W. Isso dá cerca de 65 mil mensagens de tempo por segundo em cada sentido; com o DS a ~2,3x do tempo real,
  **o custo do lockstep com duas instâncias é o primeiro risco a medir** (fase F0).
- O **Pal Park** é o slot 2: o jogo de DS lê a ROM e escreve a Flash de 128 KiB de um cartucho de GBA. O motor do DS hoje devolve "barramento vazio" no
  slot 2 [R]. É trabalho de porte médio, e o melonDS serve de oráculo (ele aceita um cartucho de GBA com save no slot 2 [L]).
- O **Poké Transfer** usa o **DS Download Play**: o jogo de geração 5 distribui um programa; o outro DS, com o cartucho de geração 4 no slot 1, roda o
  Download Play **do menu do DS (firmware)**, recebe o programa, e esse programa lê e altera o save do cartucho de geração 4 [D]. O nosso motor não tem
  firmware de verdade (partida direta, decisão NDS-02). A recomendação é um **receptor próprio do Download Play** escrito a partir do GBATEK (seção 4.8),
  e o oráculo do melonDS para essa fase só existe com dumps de BIOS e firmware do usuário (decisão D4).

**Fases** (seção 6): F0 preparação, oráculo e medidas de risco (M); F1 chip Wi-Fi numa instância (GG); F2 transporte e lockstep com programas sintéticos
(G); F3 geração 4 (G); F4 geração 5 (G); F5 Pal Park (G); F6 Poké Transfer (GG); F7 endurecimento (G). Cada fase termina com o projeto funcionando,
os nove jogos de DS iguais nas capturas e a conexão do Game Boy, do Color e do GBA intacta. O Sonnet implementa; o Opus revisa os pontos marcados; o
usuário decide os itens da seção 8.3.

**O que o plano não cobre** (fora do escopo, salvo decisão em contrário):

- Wi-Fi pela internet (WFC/DWC): Wi-Fi Club, GTS, Global Link, Dream World, Wi-Fi Plaza, batalhas e trocas on-line. Os servidores foram desligados e o
  requisito NF-08 proíbe rede em execução.
- Mais de dois aparelhos: o link fica com um único par agora; o caminho futuro, com teto de 4 janelas (os 4 perfis do projeto), está na seção 4.10.
  A batalha Multi de 4 e o que mais exigir 3 ou mais aparelhos ficam de fora; o resto funciona com dois (seção 3.1.1).
- Infravermelho: o IR do C-Gear (geração 5) e o Pokéwalker (HeartGold e SoulSilver). Ver a decisão D6.
- Outros jogos e aparelhos: Pokémon Ranger (ovo de Manaphy), My Pokémon Ranch e Battle Revolution (Wii), Dream Radar e Relocator, Mystery Gift por
  cartucho de distribuição.
- O modo DSi (`DSi_NWifi.cpp`), o 3DS e o macOS.
- Aplicar o plano: este documento só planeja.

## 2. Premissas, regra de independência e registro de exceções

### 2.1 Premissas

1. **Nada de rede.** O ponto de encontro é o socket Unix local que já existe (`%LOCALAPPDATA%\rom-capsule\` no Windows, `$XDG_RUNTIME_DIR/rom-capsule/`
   no Linux) [R]. O "ar" do Wi-Fi é simulado entre os dois processos.
2. **Os dois lados são o nosso motor.** Não é preciso conversar com um DS real nem com o melonDS no produto; o melonDS só entra nos testes.
3. **O que vale é o que o jogo exige** (critério de [criterios-de-criacao.md](criterios-de-criacao.md)): emula-se o que a biblioteca do jogo lê e confere;
   aproxima-se o resto e escreve-se a aproximação. Exemplos já previstos: não cifrar WEP (o melonDS também não cifra [L]; os dois lados são nossos), não
   simular rádio (potência, ruído, perda de quadro).
4. **Determinismo por construção.** Cada efeito do ar é aplicado no instante do link que a mensagem carrega, nunca no instante em que ela chegou; com o
   relógio emulado dos testes (tarefa F0.3) duas execuções da mesma cena têm de sair iguais quadro a quadro.
5. **Os saves do usuário nunca são alterados.** Toda cena usa cópias (como `cenas/par_saves.sh`); os scripts conferem por hash, antes e depois, a pasta
   de onde as cópias saíram.
6. **Sem regressão.** Em toda fase: as 60 capturas iguais à `docs/referencia/SHA256SUMS` (as 27 do DS incluídas), `make test` nos cinco sistemas,
   `link_test`, as trocas reais do Game Boy, do Color e do GBA (`troca_todas.sh`, `troca_capsula_todas.sh`), a mutação do `nds` e do código comum, os
   sanitizadores.
7. **Windows primeiro, Linux também.** O trabalho recente roda no Windows (MSYS2 MINGW64, CLANG64 para os sanitizadores) [R]; o link tem caminhos
   diferentes nos dois (SEQPACKET no Linux, fluxo no Windows), então o `dslink_test` roda nos dois sempre que o `dslink.c` mudar (e o `link_test`, se alguém tocar no `link.c`, o que este plano não prevê).

### 2.2 Regra de independência (decisão do usuário, obrigatória)

Os emuladores (melonDS, mGBA e outros) são **referência para teste e validação**. A implementação é escrita a partir da especificação do hardware
(GBATEK e documentação pública), do que os jogos exigem (logado no nosso motor) e do comportamento **medido** no melonDS rodando como caixa-preta, nunca
traduzida do código dele. É o método que já deu certo na temporização do DS (`docs/analise-referencias-2026-10-18/cpu/ds/bus/README.md`: "mede o melonDS
como caixa-preta ... nenhuma tabela nem código do melonDS foi copiado") e o que o guia de conformidade pede desde 20/10/2026 ("a referência é um oráculo,
não uma fonte de código"). A análise de 18/10/2026 já recomendava que a reescrita fosse feita "por quem não o leu"; este plano adota essa separação.

**Divisão de papéis (sala limpa):**

| Papel | Quem | Pode ler o código do melonDS? | Produz |
| --- | --- | --- | --- |
| Especificador | Opus (ou uma tarefa Sonnet marcada "especificação") | Sim, para entender um comportamento medido e decidir **onde** instrumentar | a **ficha de comportamento** de cada peça, em palavras próprias e nomes do GBATEK, com os **vetores de teste medidos** no oráculo; cita arquivo:linha só como ponteiro |
| Construtor do oráculo | Sonnet | Só as interfaces públicas que o executor usa (`Platform.h`, `NDS.h`, `Args.h`, `GBACart.h`, `net/MPInterface.h`); **não** os arquivos de comportamento da área (`Wifi.cpp`, `WifiAP.cpp`, `net/LocalMP.cpp`, `GBACart.cpp`, `NDSCart*.cpp`, `GPU.cpp`) | executores e scripts de medida em `docs/analise-referencias-2026-10-18/` (código nosso, não distribuído) |
| Implementador | Sonnet | **Não.** Trabalha com o GBATEK, a ficha de comportamento, os vetores de teste e os logs do nosso motor | o código do produto (`systems/nds/src`, `common/src`) e os testes |
| Revisor | Opus | Sim | aprova a tarefa, roda a porteira de semelhança (abaixo) e decide as escaladas |

**Regras para o implementador:**

1. Fonte de verdade, em ordem: (1) os vetores de teste medidos (o que o oráculo fez); (2) o GBATEK; (3) os logs do que o jogo escreve e lê no nosso motor.
   Quando (1) e (2) discordam, **pare e escale** (o melonDS também erra; ver a regra "seguir o aparelho quando conhecido, a referência quando
   indefinido" do guia de conformidade, seção 5.1).
2. Não abrir arquivos do clone `ROM-Capsule-refs/melonDS` que não sejam os de interface da tabela acima; nunca copiar estrutura, nomes internos,
   comentários ou ordem de código de lá.
3. Constantes que são fatos do aparelho (o preâmbulo de 96 µs, os endereços dos registradores, o relógio de 33,51 MHz) vêm do GBATEK e são citadas assim
   no comentário.
4. Travou (um vetor não fecha, o GBATEK não diz, o jogo desconecta e ninguém sabe por quê): **escala ao Opus** com o relatório da ficha (seção 7). O Opus
   mede mais no oráculo e amplia a ficha. Só se isso falhar o caso vai ao usuário, como pedido de exceção.

**Porteira de semelhança (a cada fase).** A ferramenta de janelas de tokens que mostrou a derivação do `gpu3d.c` (`similaridade.py`, citada em
[decisoes.md](decisoes.md); não ficou no repositório) é refeita na tarefa F0.4 e roda no fim de cada fase sobre os arquivos novos ou mudados contra os
arquivos de comportamento do melonDS da mesma área. Critério: nenhuma sequência longa em comum além de coincidências estruturais (o mesmo limiar que
classificou o resto do DS como "só coincidências estruturais" em `THIRD-PARTY-NOTICES.md`, seção 11). Achou: o trecho é reescrito a partir da ficha
antes de a fase fechar, ou vira pedido de exceção.

### 2.3 Registro de exceções

Uso direto de código da referência só em caso extremo, **com aprovação explícita do usuário**, e sempre declarado. Cada exceção recebe uma linha nesta
tabela (que passa a ser o registro vivo; quando o plano for aplicado, ela continua aqui e é resumida em `decisoes.md`):

| ID | Data | Nosso arquivo e função | Origem no melonDS (arquivo:linha, commit) | O que foi usado (tradução, tabela, constante) | Por que a especificação não bastou | Aprovado por | Semelhança medida (antes, depois) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| (nenhuma) | | | | | | | |

**Onde documentar cada exceção aprovada** (os quatro, no mesmo commit da exceção):

1. no **cabeçalho do arquivo** nosso, como no `gpu3d.c`: o que veio do melonDS, de que arquivos, o commit e o aviso de copyright e licença dele;
2. em **`THIRD-PARTY-NOTICES.md`, seção 11** ("Code derived from melonDS"): um parágrafo novo com arquivo, origem, extensão (medida de semelhança) e o
   motivo;
3. em **`docs/decisoes.md`**: uma linha "Exceção ao só oráculo", com a alternativa descartada e o motivo, como a de 17/11/2026;
4. nesta tabela.

Exceções previsíveis que **não** são exceção: usar a API pública do melonDS nos executores do oráculo (código de teste, não distribuído, como hoje); citar
um comportamento medido ("o melonDS devolve X") num comentário ou documento.

## 3. Achados da pesquisa

### 3.1 O que cada recurso exige

"Offline?" = dá para fazer sem rede nenhuma, só entre duas janelas. "WM" = biblioteca de sem fio local do NitroSDK no ARM7 do jogo (pai e filhos, quadros MP).

| Recurso | Jogos | Mecanismo | O que o hardware precisa | Offline? | Fase | Fonte |
| --- | --- | --- | --- | --- | --- | --- |
| Union Room: ver o outro, troca, batalha (e recordes, desenho, conversa) | D, P, Pt, HG, SS | sem fio local, WM (pai/filho, MP) | chip Wi-Fi completo (beacons, varredura, autenticação, MP), link entre janelas | sim | F3 | uso local sem fio: [D] (Bulbapedia, Union Room); que seja a WM/MP do NitroSDK: [H] forte, confirmado em F0.5 pelo log dos registradores |
| Colosseum (batalha sem fio no 2º andar do Centro Pokémon) | D, P, Pt, HG, SS | WM | idem | sim | F3 | [H] (mesmo caminho da Union Room; confirmar em F3) |
| Wi-Fi Club, GTS, Battle Tower e Wi-Fi Plaza on-line | D, P, Pt, HG, SS | WFC/DWC (internet) | ponto de acesso e servidores da Nintendo | **não** (servidores desligados; NF-08) | fora | [D] |
| Pal Park (migrar do GBA) | D, P, Pt, HG, SS | **slot 2**: cartucho de GBA (Ruby, Sapphire, Emerald, FireRed, LeafGreen) lido pelo jogo de DS; 6 Pokémon por vez; em D, P e Pt uma vez a cada 24 h por save de GBA, em HG e SS sem esse limite | leitura da ROM do GBA em `0x08000000`, Flash de 128 KiB em `0x0A000000` (comandos de identificação, apagar setor, gravar byte, troca de banco), `EXMEMCNT` (qual CPU tem o slot), RTC | sim | F5 | regras do jogo: [D] (Bulbapedia via busca, Serebii); só DS e DS Lite (DSi e 3DS não têm slot 2): [D]; o melonDS aceita cartucho de GBA com Flash no slot 2 e responde `62/13` (Sanyo) à identificação de 128 KiB: [L]; o nosso GBA responde o mesmo para 128 KiB: [R] (`systems/gba/src/save.c`) |
| Subterrâneo (D, P, Pt), concursos, Poffin, Spin Trade e Pokéathlon (HG, SS), Battle Frontier em dupla, troca de recordes | geração 4 | WM; o "de 2 a 8" que este plano trazia não tinha fonte (3.1.1) | chip Wi-Fi | sim; Battle Frontier e Battle Tower multi e a bandeira do Subterrâneo são de 2 pessoas (3.1.1) | F7 (melhor esforço) | [D] para a existência; números e fontes em 3.1.1 |
| Pokéwalker | HG, SS | infravermelho do cartucho + o aparelho Pokéwalker | IR do cartucho e um Pokéwalker simulado | — | fora (D6) | [D]; o nosso cartucho só responde ao ID `0xAA` do IR [R] |
| Union Room (troca e batalha; a batalha de 4 não foi confirmada, 3.1.1) | B, W, B2, W2 | WM | chip Wi-Fi completo | sim | F4 | [D] (Bulbapedia via busca: na geração 5 a Union Room substitui o Colosseum para as batalhas sem fio locais) |
| C-Gear "Wireless": Entralink e Funfest Missions, Xtransceiver (B2W2); a Join Avenue e o Battle Subway multi entram só como visita e parceiro (3.1.1) | B, W, B2, W2 | WM; até 5 aparelhos pelo manual de Black 2 e White 2, p. 14 (3.1.1); o "de 2 a 10" que este plano trazia não tinha fonte | chip Wi-Fi | sim; um hospeda e o outro entra | F7 (melhor esforço) | [D] para a existência; manual oficial e Serebii em 3.1.1 |
| C-Gear "IR": troca, batalha, Feeling Check, códigos de amigo | B, W, B2, W2 | infravermelho do cartucho (SPI com prefixo de comando) | IR do cartucho e o "ar" do IR entre as janelas | sim | fora por padrão (D6) | [D]; o melonDS **não** emula a comunicação por IR (a função do IR tem um "TODO: emulate actual IR comm"): [L]; logo, sem oráculo |
| C-Gear "Wi-Fi", Global Link, Dream World, GTS | geração 5 | internet | servidores | **não** | fora | [D] |
| **Poké Transfer** (geração 4 para 5) | B, W, B2, W2 com D, P, Pt, HG, SS | **DS Download Play**: o jogo de geração 5 (Laboratório do Poké Transfer, Rota 15, depois da história) distribui um programa; o **outro DS, com o cartucho de geração 4 no slot 1, escolhe "DS Download Play" no menu do DS** (firmware), recebe o programa, que lê as caixas do save de geração 4, manda 6 Pokémon (sem HM, sem ovo, o item volta para a mochila) e os tira do save de geração 4 | chip Wi-Fi com MP; **cliente do Download Play** (é código do firmware, que o nosso motor não tem); o programa baixado precisa enxergar o cartão do slot 1 (cabeçalho e save por SPI); RAM de partida que o Download Play deixa (dados do beacon em `27FFC40h` a `27FFC7Eh`) | sim | F6 | dois DS e "DS Download play application": [D] (Serebii) e o manual oficial de Black 2 e White 2, p. 11-12 (o outro DS escolhe "DS Download Play" no menu do DS e seleciona o "Poké Transfer ID" do jogo da geração 5); menu do DS e "DS Download Play" no melonDS com duas instâncias e arquivos externos de BIOS e firmware: [D] (guia "Pokejourney"); protocolo, pacotes, assinatura RSA e área de RAM da partida: [D] (GBATEK, "DS Wifi Nintendo DS Download Play"); o que o programa baixado faz com o cartão do slot 1: **NÃO verificado** (o GBATEK não diz) |
| Ovo de Manaphy (Ranger), Ranch, Battle Revolution, Dream Radar, Relocator, Mystery Gift local | vários | outros jogos ou consoles | — | — | fora | [D] |

### 3.1.1 Quantas pessoas cada recurso aceita (pesquisa de 18/11/2026)

Feita em fontes públicas para responder o que a seção 3.1 deixava como "NÃO verificado" e para a decisão D8 (teto de 4 janelas). **Limites:** a Bulbapedia e o
Project Pokémon recusam leitura automática (403) e o ManualsHive bloqueia; as fontes **lidas** foram o **manual oficial de Black 2 e White 2** (PDF da Nintendo)
e páginas do Serebii. **[busca]** marca o que veio do resumo de uma busca sobre a página (Bulbapedia, manual do HeartGold e SoulSilver, texto do Platinum),
não da leitura dela, e vale menos. Nada foi medido em jogo.

**Geração 4 (Diamond, Pearl, Platinum, HeartGold, SoulSilver)**

| Recurso | Pessoas | Como interagem | Com 2? | Fonte |
| --- | --- | --- | --- | --- |
| Union Room: entrar | exige pelo menos 2 Pokémon | condição para entrar na sala | — | [busca] |
| Union Room: troca | 2, uma de cada vez | cada jogador procura outro na sala e combinam entre si | sim | [busca] Bulbapedia |
| Union Room: batalha | 2 | só 1 contra 1 e com restrições (2 Pokémon, até o nível 30); sem restrição, vai ao Colosseum | sim | [busca] Bulbapedia |
| Union Room: conversa | os presentes na sala | mensagens do "Easy Chat" para os demais | sim, com 1 pessoa | [busca] Bulbapedia |
| Spin Trade (Pt, HG, SS) | de 2 a 5 | quem fala com outro jogador abre o "Spin" e outros podem entrar; todos trocam Ovos ao mesmo tempo e cada um precisa de pelo menos 1 Ovo | sim | [busca] Bulbapedia e manual do HG/SS ("Up to 5 Players") |
| Colosseum: batalha Multi | 4 | 2 contra 2; exige pelo menos 3 Pokémon | **não** | [busca] texto do jogo (Platinum) |
| Colosseum: outros modos | não informa | não informa | provável | sem fonte |
| Subterrâneo (D, P, Pt): bandeira | 2 ("você e um amigo") | um vai à base do outro pegar a bandeira e o dono põe armadilhas | sim | Serebii |
| Subterrâneo: máximo e outras atividades | não informa | não informa | não informa | sem fonte (o "de 2 a 8" antigo não tinha) |
| Battle Tower (DP) e Battle Frontier (Pt): multi | 2 humanos | dupla contra 2 treinadores do jogo | sim | Serebii |
| Pokéathlon, concursos, Poffin | não informa | as páginas não citam multijogador local | não informa | Serebii |

**Geração 5 (Black, White, Black 2, White 2)**

| Recurso | Pessoas | Como interagem | Com 2? | Fonte |
| --- | --- | --- | --- | --- |
| Limite do sem fio (B2W2) | **até 5 aparelhos e 5 cartuchos** | regra geral do "DS Wireless Play" | sim | manual oficial, p. 14 e capa ("Wireless DS Multi-Card Play 2-5") |
| Xtransceiver (B2W2) | até 3 amigos (4 no total) | conversa e minijogos pelo aparelho | sim | manual, p. 13 |
| Entralink e Funfest Missions | não informa | quem aceita a missão tem objetivo e recompensa; outros entram pelo "Tag Log" na missão de alguém; um hospeda e os outros visitam | sim | manual, p. 13, e Serebii |
| Join Avenue (B2W2) | não se aplica | assíncrona: visitantes chegam por qualquer conexão e as lojas abrem depois | sim | Serebii |
| Battle Subway: Multi | 2 humanos, ou 1 humano com parceiro do jogo | dupla contra treinadores | sim | Serebii |
| Union Room: formatos de batalha | não informa | o manual não descreve a Union Room; a batalha de 4 não foi confirmada | não informa | sem fonte |
| Poké Transfer | 2 aparelhos | um DS com o jogo da 5 e outro com o cartucho da 4 usando o **DS Download Play do menu do DS** (confirma o mecanismo da seção 4.8) | só funciona com 2 | manual, p. 11-12 |
| C-Gear infravermelho | 2 | frente a frente (fora do escopo, D6) | sim | manual, p. 12 |

**Modos de interação** (síntese deste plano, não de uma fonte): (1) **sala com pares**: a Union Room é compartilhada e a troca e a batalha são sempre 1 contra 1;
(2) **grupo ao mesmo tempo**: Spin Trade, Xtransceiver e a batalha Multi de 4; (3) **anfitrião e visitantes**: Entralink e Funfest Missions; (4) **visita
assíncrona**: Join Avenue.

**O que fica sem número e como medir.** Sem número: a capacidade da Union Room, o máximo e as atividades do Subterrâneo, os modos do Colosseum da geração 4 além
do Multi de 4, a batalha de 4 na Union Room da geração 5, o máximo do Entralink e das Funfest Missions, o Pokéathlon, os concursos e o Poffin. Como medir:
(1) o log da F0.5, e depois o da F3.1 e da F4.1, pode registrar o que cada recurso anuncia ao abrir o grupo (o NitroSDK passa um máximo de filhos ao iniciar o
pai; como isso aparece no ar **não foi verificado**) [H]; (2) ler as mensagens do próprio jogo nas ROMs do usuário, só leitura (F0.8); (3) o usuário colar o texto
das páginas bloqueadas.

**Consequência para o escopo.** Com o teto de 4 janelas, o único recurso confirmado que exige 3 ou mais aparelhos é a batalha Multi de 4. A Union Room e o Spin Trade
de 5 ficam 1 acima do teto; o resto funciona com 2, só com o grupo reduzido à outra pessoa.

### 3.2 O que o nosso motor tem hoje [R]

| Peça | Estado | Onde |
| --- | --- | --- |
| Chip Wi-Fi | só identificação (`0xC340`, DS Lite), registradores com máscara, banda base e rádio por `0x158`–`0x180`, `W_RANDOM`, estado de energia, 8 KiB de RAM; nenhum quadro, nenhuma interrupção (`IRQ_WIFI` existe em `nds.h` e nunca é disparada), nenhum temporizador | `systems/nds/src/wifi.c` (87 linhas), `nds.h` (`Wifi`) |
| Janela do Wi-Fi no barramento | `0x04800000` em diante, só com o bit 1 de `POWCNT2`; escrita de 8 bits junta com a metade vizinha | `mem.c` (`is_wifi`, `wifi_bus_read`, `wifi_bus_write`) |
| Firmware sintético | MAC `00:09:BF:00:00:<perfil>`; bloco de configuração do Wi-Fi com CRC certo, mas **tabelas de calibração e de canais zeradas**; apelido "Player" em todos os perfis | `cart.c` (`fw_init`) |
| Slot 2 (GBA) | leitura de `0x08`/`0x09` devolve tudo 1, `0x0A` devolve `0xFF`, escrita ignorada; `EXMEMCNT` guardado, mas o bit 7 (qual CPU tem o slot) não muda nada | `mem.c` (`mem9_read`, `mem7_read`) |
| `VCOUNT` | escrita ignorada (não há caso para `0x04000006`) | `mem.c` |
| Agenda de eventos | `ev[24]` com 15 ids em uso (`EV_LINE` a `EV_AUXSPI`); `run_slice` roda o ARM9 e depois o ARM7 até `min(agora + 128, próximo evento)`; o tempo é em ciclos do ARM9 (67,03 MHz) | `sys.c`, `nds.h` |
| ARM7 | 1 ciclo por instrução por padrão; a temporização do barramento é a opção `POKE_DS_TIMING=1` | `timing.h`, [temporizacao-do-ds.md](temporizacao-do-ds.md) |
| BIOS | HLE; um SWI desconhecido é ignorado sem aviso | `bios.c` (`default: break`) |
| RTC e `--clock` | o relógio é `time(NULL)` + deslocamento: **anda com o relógio do PC**, não com o tempo emulado (só os testes usam `clock_now` fixo) | `cart.c` (linha do `clock_naive`), `main.c` |
| Cartão do slot 1 | comandos `0x00` (cabeçalho), `0x90`, `0xB8`, `0xB7`; save Flash de 512 KiB por SPI; o prefixo de comando do IR | `cart.c` |
| Conexão entre janelas | `HAS_LINK 0`; `main.c` do DS sem nenhum código de link; `system.mk` sem `SYS_GEN` | `machine.h`, `main.c`, `systems/nds/system.mk` |
| Desempenho | o motor do DS não passa de ~2,3x do tempo real no HeartGold (55% do tempo é o ARM9) [M] | [turbo-2026-11-13.md](turbo-2026-11-13.md), [desempenho-do-ds-2026-11-13.md](desempenho-do-ds-2026-11-13.md) |

### 3.3 O que o melonDS faz (lido para planejar a medida; ponteiros no Apêndice A) [L]

- **Interface de várias instâncias:** o núcleo chama `Platform::MP_Begin`, `MP_End`, `MP_SendPacket`, `MP_RecvPacket`, `MP_SendCmd`, `MP_SendReply`,
  `MP_SendAck`, `MP_RecvHostPacket` e `MP_RecvReplies`, todas com o `UserData` da instância. Os nossos executores atuais já implementam essas funções
  como vazias (`ds/fuzz_ds_mel.cpp`, `cenas/mref_ds_spu.cpp`) [R]. Um executor nosso pode implementá-las de verdade.
- **Sincronismo do LocalMP:** não é lockstep. O pai, depois de mandar o comando MP, **bloqueia** esperando as respostas até um tempo limite de relógio real
  (25 ms por padrão); o filho, em modo MP, bloqueia esperando quadros do pai; respostas com carimbo de tempo mais de 32 µs anterior ao comando são
  descartadas. Consequência: duas instâncias do melonDS não são determinísticas, e o FAQ do próprio melonDS diz que o multijogador local é instável
  pelas exigências de tempo [D].
- **Relógio do chip:** um evento a cada 8 µs avança o contador de microssegundos e as fases de transmissão.
- **Tempo de ar:** preâmbulo de 192 µs (1 Mbit/s, ou preâmbulo longo) ou 96 µs (preâmbulo curto); o GBATEK documenta as taxas de 1 e 2 Mbit/s [D].
- **Canal:** o canal atual é deduzido comparando os registradores do rádio com a tabela por canal do firmware; com o canal desconhecido o chip **não
  transmite**, e quadros de outro canal são descartados. Como o nosso firmware tem a tabela zerada [R], isso tem de ser resolvido na F1.
- **WEP:** não cifra nem decifra (o código marca como "TODO").
- **Tamanho máximo de quadro** no transporte local: `0x948` (2.376) bytes.
- **`VCOUNT`:** a escrita é aceita e vale no começo da linha seguinte (a ordem de operações está comentada no código) [L]; o GBATEK diz que a biblioteca
  de Wi-Fi da Nintendo usa a escrita para alinhar o vídeo de vários aparelhos [D].
- **Slot 2:** cartucho de GBA com ROM e save (SRAM, Flash, EEPROM); Flash de 128 KiB com identificação Sanyo.
- **IR:** só o ID e o repasse à memória de backup.

### 3.4 As contas da janela W

A unidade de tempo do nosso motor (e portanto do link) é o **ciclo do ARM9: 67.027.964 Hz**; o ARM7 e o chip andam a 33.513.982 Hz [R] (`nds.h`).
1 µs = 67,03 ciclos do ARM9.

| Grandeza | Valor | Conta |
| --- | --- | --- |
| Menor latência de um evento do ar (um lado transmite, o outro percebe o início da recepção) | 96 µs = 6.435 ciclos do ARM9 | preâmbulo curto [D][L] |
| Regra do lockstep do projeto | duração do evento ≥ 2W | [conexao-entre-janelas.md](conexao-entre-janelas.md) |
| W máximo | 48 µs = 3.217 ciclos do ARM9 | 6.435 / 2 |
| **W proposto** | **2.048 ciclos do ARM9 = 30,6 µs** (1.024 do ARM7) | potência de 2 abaixo do máximo, com folga de 35 µs |
| Comparação | o GBA usa 1.024 ciclos de 16,78 MHz = 61 µs | [R] (`systems/gba/system.mk`) |
| Mensagens de tempo | uma a cada W/2 = 15,3 µs: ~65.500 por segundo em cada sentido a 1x | o GBA, ~33.000 |
| Tempo de ar de um comando MP típico | ~370 µs (96 µs + 68 bytes × 4 µs a 2 Mbit/s) | ilustrativo; o tamanho real sai do log da F0.5 |

Consequências para o desenho: (1) o `run_slice` não pode passar do limite do par: o alvo de cada fatia passa a ser `min(agora + 128, próximo evento,
tempo do par + W)`; (2) o custo do lockstep tem de ser medido antes de tudo (F0.7); (3) se for alto, a otimização é uma janela larga enquanto o chip
dos dois lados está desligado (F7.1), que exige prova de que nenhum quadro pode sair antes do aviso.

### 3.5 O que ficou NÃO verificado

- Que a Union Room e o Colosseum da geração 4 e a Union Room da geração 5 usam a WM com quadros MP (forte hipótese; F0.5 confirma pelo log).
- O que cada jogo exige para abrir esses lugares (ponto da história, Pokédex, quantos Pokémon), como se descobriu nas gerações 1 a 3 (F3.1 e F4.1).
- Se os jogos escrevem `VCOUNT` (F0.5), quais SWIs a WM usa (F0.5) e se algum laço de espera da WM conta voltas em vez de usar temporizador (sensível ao
  ARM7 de 1 ciclo; F1 e F3).
- Se a WM usa WEP nos jogos de Pokémon (F0.5).
- Se mudar o MAC de um save existente muda algo visível no jogo (D2; F0.6).
- O que exatamente o jogo de DS confere no cartucho de GBA no Pal Park (cabeçalho, logotipo, identificação da Flash) e em que ordem grava (F5.1, pelo log).
- Se o programa filho do Poké Transfer está guardado como arquivo identificável na ROM de geração 5, e o que ele faz com o cartão do slot 1 (F0.8 e F6.1).
- Se o melonDS, no executor de duas instâncias com agendamento determinístico (seção 5.2), completa uma troca de Pokémon (F2.6).
- Nenhuma conta desta seção foi medida: o custo real do lockstep, o tamanho real dos quadros e o tempo de ar são medidos em F0.

## 4. Desenho proposto

### 4.1 Visão geral

```
 janela A (ex.: Diamond, perfil 1)                          janela B (ex.: Pearl, perfil 1)
 +---------------------------------+                        +---------------------------------+
 | ARM7 do jogo (WM do NitroSDK)   |                        | ARM7 do jogo (WM do NitroSDK)   |
 |   | registradores 0x048xxxxx    |                        |   | registradores 0x048xxxxx    |
 | chip Wi-Fi (wifi.c, wifi_mac.c) |                        | chip Wi-Fi (wifi.c, wifi_mac.c) |
 |   | quadros com instante t0     |                        |   | quadros com instante t0     |
 | o "ar" (wifi_ar.c)              |                        | o "ar" (wifi_ar.c)              |
 |   | LinkMsg + carga             |                        |   | LinkMsg + carga             |
 | dslink.c (lockstep, W = 2048)   | <== socket Unix local => | dslink.c (lockstep, W = 2048)   |
 +---------------------------------+   link-nds4.sock       +---------------------------------+
```

O chip de cada janela é completo e funciona sozinho (sem par, o que ele transmite se perde, como num aparelho sozinho na sala). O "ar" é a única
peça que conhece o link: transforma cada quadro transmitido numa mensagem com o instante em que ele começou e, do outro lado, agenda o começo e o fim
da recepção. O lockstep garante que a mensagem chega antes desses instantes.

### 4.2 O chip Wi-Fi

**Arquivos.** O `wifi.c` atual vira três módulos do motor (sem SDL, como o resto), para que cada tarefa do Sonnet caiba num arquivo:

| Arquivo | Responsabilidade |
| --- | --- |
| `systems/nds/src/wifi.c` | registradores (mapa do GBATEK "DS Wifi I/O Map"), máscaras, energia (`W_POWERSTATE`, `W_POWERFORCE`, `POWCNT2`), interrupções (`W_IF`, `W_IE` e a linha `IRQ_WIFI` do ARM7), contador de microssegundos (`W_US_COUNT`, comparação, pré-beacon, intervalo de beacon), banda base e rádio (o que já existe), canal atual |
| `systems/nds/src/wifi_mac.c` | transmissão (posições LOC1 a LOC3, comando MP, beacon, resposta MP; `W_TXREQ`; cabeçalho de hardware de 12 bytes; estado e contadores de erro; número de sequência), recepção (filtros, anel de recepção na RAM do chip, cursores, cabeçalho de recepção, estatísticas), o ciclo MP do pai (comando, janela de respostas, ACK automático) e do filho (resposta automática no intervalo do seu AID, recepção do ACK) |
| `systems/nds/src/wifi_ar.c` | a ponte com o link: quadro transmitido vira mensagem; mensagem recebida vira eventos de recepção; meio-duplex (quem transmite não recebe); queda do par |

**Tempo por eventos, não por varredura.** Um id novo `EV_WIFI` na agenda (`nds.h`, `sys.c`) é marcado para o próximo instante em que o chip precisa
agir: fim de uma fase de transmissão, começo e fim de uma recepção, igualdade do contador com a comparação, hora do beacon, fim da janela de respostas
do MP. O contador de microssegundos é calculado a partir do tempo do motor quando lido (como os temporizadores, `timer_read`), não incrementado a cada
8 µs. Com o chip desligado não há evento nenhum, então o custo para quem não usa a conexão é zero.

**O que entra, e em que ordem.** O conjunto de registradores e de comportamentos a implementar é o que a F0.5 registrar que os nove jogos usam
(inventário), não o GBATEK inteiro. Ficam de fora, escritos como limitação: WEP e WPA (o melonDS também não cifra), potência e ruído de rádio, perda de
quadro, colisão além do meio-duplex.

**Canal.** O canal sai dos registradores do rádio comparados com a tabela por canal do firmware (GBATEK "DS Firmware Wifi Calibration Data"). Por isso
o firmware sintético (`cart.c`, `fw_init`) ganha uma **tabela de calibração completa e plausível** (valores distintos por canal, CRC refeito). Quadro
transmitido leva o canal; o receptor descarta quadro de outro canal. Mudar o firmware pode mudar a inicialização da WM: a F1 confere as capturas e a
cena "continuar e iniciar o Wi-Fi" dos nove jogos antes de aceitar.

**`VCOUNT`.** A escrita em `0x04000006` passa a valer no começo da linha seguinte (GBATEK; ordem de operações medida no oráculo, F1.9). Só se aplica se o
jogo escrever; a F0.5 mede se algum jogo escreve fora do multijogador (se nenhum escrever, as capturas não mudam).

### 4.3 Transporte e link

**Link próprio do DS (decisão D10, 18/11/2026).** O DS não usa o `common/src/link.c`: ganha `systems/nds/src/dslink.c` e `dslink.h`, que só o DS compila. O
Makefile já inclui o `link.c` apenas para sistemas com `SYS_GEN` (linha 67), e a F2.2 acrescenta uma guarda para o DS não receber o `link.c` nem o `main_single.c`.
O `link.c` e o `link.h` ficam **sem uma linha alterada**; a prova é o `git diff` vazio nos dois e o `make -n` dos jogos de GB, GBC e GBA idêntico antes e depois.

Motivo [R]: o `link_send` do `link.c` manda 64 bytes fixos, com 12 úteis (`a`, `b`, `c`); o campo `text` só vale para `HELLO` e `BUSY`; e a fila de 64
mensagens derruba a conexão quando enche (`link.c:136-146` e `:268-271`). Um quadro de 500 bytes ocuparia umas 42 posições e o máximo de 2.376 bytes umas 198, que
não cabem. A primeira proposta deste plano era estender o `link.c` (negociação no `HELLO`, mensagem com carga, anel); o arquivo próprio tira o risco para os outros
motores **por construção**, e não por teste.

O que o `dslink` faz:

1. **Mesmo desenho, formato próprio.** `HELLO`, `TIME`, `PAUSE`, `RESUME`, `BYE` e `BUSY`; ponto de encontro por geração (`nds4`, `nds5`); lockstep com `peer_t`
   e `window`; tempo limite de 10 s; pausa. Um **identificador de mensagem próprio** (não o `PKLN` do `link.c`): um DS nunca conversa com um Game Boy, um Color
   ou um GBA por engano, nem com um `--link-sock` comum.
2. **Mensagem com carga.** Cabeçalho fixo de 64 bytes mais N bytes de carga, com N em `c` (0 a 4.096). No Linux (SEQPACKET) é um registro só de 64 + N bytes; no
   Windows (fluxo) o receptor junta o cabeçalho e depois os N bytes. Tamanho fora da faixa, N fora da faixa ou carga que não bate com o cabeçalho derruba a
   conexão ("Mensagem inválida"), como hoje.
3. **Fila e anel.** Fila de eventos e anel de cargas de 64 KiB no `DsLink`; `dslink_pop` devolve o evento e um ponteiro para a carga, válido até o próximo
   `dslink_pop`. Fila ou anel cheio derruba a conexão (um evento do aparelho nunca se perde em silêncio).
4. **Teto de 4 janelas (D8).** Estruturas dimensionadas para até 3 pares (4 janelas, como os 4 perfis do projeto), com **só o par 0 ativo** agora; o caminho para
   mais de um par está na seção 4.10. Recomendação a confirmar pelo Opus na revisão da F2.
5. **Custo conhecido.** Cerca de 400 linhas parecidas com as do `link.c` (Winsock, ponto de encontro, `BUSY`); um defeito achado numa cópia pode existir na
   outra. Mitigação: o `dslink_test` repete os cenários do `link_test` (conexão, pausa, tempo limite, mensagens inválidas, lixo aleatório) e acrescenta os da
   carga, e toda correção feita numa das duas cópias é revista para saber se vale para a outra.
6. **Plano B do transporte (risco R1, 18/11/2026).** Se a F0.7 mostrar que os ~65.500 avisos de tempo por segundo, por sentido, não cabem em socket (sobretudo no
   Windows), o `dslink` pode trocar o socket por **memória compartilhada**: um anel único com o tempo e os quadros, e contadores atômicos publicados depois de gravar
   o dado. A ordem entre quadro e tempo se mantém porque os dois ficam no mesmo anel (com um socket para o tempo e outro para os quadros ela se perderia). Só o
   ponto de encontro, o `HELLO`, o `BUSY` e o tempo limite continuariam num socket ou objeto nomeado. É possível porque o DS tem link próprio (o `link.c` segue
   intacto). Custo: mapeamento de arquivo e eventos no Windows, e espera por semáforo ou `futex` no Linux, que o `dslink_test` teria de cobrir nos dois.
   **Não foi testado nem desenhado em detalhe**; só se faz se a F0.7 reprovar.

**Tipos do DS** (a partir de `DSLINK_DATA`, 16): `WIFI_TX{t0, a = canal, taxa e preâmbulo, b = duração no ar em ciclos, c = N}` + o quadro (cabeçalho 802.11
e dados, sem o cabeçalho de hardware); `WIFI_MAC{a, b}` com o endereço do aparelho, uma vez, logo depois da conexão. Não há mensagem de "estado" como
no GBA: no Wi-Fi tudo o que um lado sabe do outro chega por quadro, inclusive a
resposta MP, que é um quadro transmitido pelo filho no instante certo.

**Janela.** `SYS_LINK_WINDOW := 2048u` (ciclos do ARM9; seção 3.4).

### 4.4 Sincronismo e o laço do motor

```
 tempo do link (ciclos do ARM9) --->
 pai   |==== CMD no ar (t0 .. t0+d) ====|  janela de respostas  |== ACK ==|
       ^ manda WIFI_TX{t0} na hora em que começa a transmitir
 filho        ^ RX começa em t0+96µs (>= 2W depois: a mensagem já chegou)
                                         ^ RX termina: o chip do filho agenda a resposta automática para o intervalo do seu AID
                                           |== REPLY no ar ==|  (WIFI_TX{t1} mandado quando o filho chega a t1)
 pai                                          ^ começa a receber em t1+96µs
```

- **Gancho no laço.** No começo de cada `run_slice`, com a conexão ligada: publica o tempo (a cada W/2), lê o socket (a cada W/4 ou quando bloqueado),
  entrega as mensagens ao "ar" (que agenda `EV_WIFI`), e **limita o alvo da fatia** a `tempo do par + W`. Se já chegou ao limite: `link_waiting = true`
  e o `nds_run_frame` devolve o controle no meio do quadro; o `main.c` espera o par e chama de novo, continuando o mesmo quadro (como o `main_single.c`
  faz no Game Boy e no GBA, inclusive no modo sem janela).
- **Instante de cada mensagem.** Uma transmissão iniciada pelo ARM7 leva o tempo do ARM7 naquele acesso (`c7.time`); uma automática do chip leva o
  instante do evento. As mensagens saem antes de o tempo publicado passar delas, então o par nunca está além de `t0 + W`.
- **Decisão na hora da recepção.** O receptor decide se ouve o quadro no instante em que a recepção começa (`t0 + preâmbulo`), olhando o próprio estado
  naquele instante (rádio ligado, canal, filtros, não estar transmitindo). Como esse instante está sempre no futuro de quem recebe, não é preciso
  histórico de estados (o GBA precisa, `hist_at`, porque lá o efeito é imediato).
- **Pausa.** Menu aberto manda `PAUSE`, como hoje; o par espera sem contar o tempo limite.
- **Queda do par.** A conexão fecha; recepções em andamento são descartadas; o chip continua funcionando, agora sozinho. O jogo percebe como um aparelho
  que saiu do alcance (o erro de comunicação é dele).
- **Turbo.** Desligado enquanto conectado, como no `main_single.c`.
- **Base de tempo.** O tempo 0 do link é o instante da conexão em cada lado; os contadores de microssegundos dos dois chips são independentes, como em
  dois aparelhos ligados em horas diferentes.

### 4.5 Gerações e pontos de encontro

| Proposta (recomendada, D1) | Alternativa |
| --- | --- |
| Duas gerações: `nds4` (Diamond, Pearl, Platinum, HeartGold, SoulSilver) e `nds5` (Black, White, Black 2, White 2). `systems/nds/system.mk` ganha `SYS_GEN := nds4` e cada `game.conf` da geração 5 ganha `LINK_GEN=nds5` (variável nova do Makefile, que vale mais que `SYS_GEN`; a linha **sem comentário**, para não carregar os espaços que o Make guarda, ver a armadilha do `gb1` em [conexao-entre-janelas.md](conexao-entre-janelas.md)) | uma geração só, `nds`: fisicamente todos os DS se ouvem e o jogo filtra pelo identificador da sua rede; mas um par da geração 4 e um da 5 abertos ao mesmo tempo disputariam o mesmo ponto de encontro (um par só) e uma janela da 4 se ligaria a uma da 5 sem nada a fazer |

**Poké Transfer, como a Time Capsule.** A janela da geração 4 entra no modo "receber pelo Download Play" (item de menu ou `--receber-download`), e
nesse modo procura o ponto de encontro **`nds5`**; ou, como na Time Capsule, as duas janelas abrem com o mesmo `--link-sock CAMINHO`. As duas formas
ficam: a automática para o jogador, a explícita para os testes.

### 4.6 Integração (menu, launcher, perfis, MAC)

- `machine.h` do DS: `HAS_LINK 1` **só quando a F3 for aceita**; antes disso a conexão existe apenas por `--link` (para os testes), sem item de menu.
- Menu: o item usa o texto "Sem fio local" (o `main_single.c` usa "Cabo link"); a chave `link` do `settings.cfg` é a mesma.
- `main.c` do DS: `--link`, `--no-link`, `--link-sock`, título com o estado, aviso de 3 s, a mensagem "Aguardando o outro jogo (menu aberto)", espera do
  par no modo sem janela (até 10 s) e `--restart` recusado junto com `--link`, tudo como no `main_single.c` (o DS tem `main.c` próprio por decisão
  registrada; os auxiliares são copiados de lá, que é código nosso).
- Launcher: nada muda para troca e batalha (o jogador liga no menu). Para o Pal Park e o Poké Transfer, ver D5 e a F7.
- **MAC por jogo e perfil (D2).** Hoje o MAC é `00:09:BF:00:00:<perfil>`: Diamond perfil 1 e Pearl perfil 1 teriam o **mesmo** endereço, e a WM não
  distingue dois aparelhos iguais. Proposta: os bytes 3 e 4 passam a ser derivados do código do jogo no cabeçalho, o último continua sendo o perfil. O
  MAC vai ao par numa mensagem do aparelho logo depois do `HELLO` (`WIFI_MAC`, seção 4.3; o `HELLO` não tem espaço para 6 bytes) e a conexão recusa
  dois iguais com um aviso claro. Mudar o MAC de saves existentes pode ter efeito no jogo (F0.6 mede).

### 4.7 Pal Park (slot 2)

```
 janela do DS (ex.: Platinum)                        arquivos
 +-------------------------------+   --slot2       +-------------------------------------------+
 | ARM9/ARM7 -> 0x08000000 (ROM) | <-------------- | executável do jogo de GBA (ROM embutida) ou .gba |
 |            -> 0x0A000000 (Flash 128 KiB)  <---> | save do GBA (cópia nos testes), com trava |
 +-------------------------------+   --slot2-save  +-------------------------------------------+
```

- Módulo novo `systems/nds/src/slot2.c`: ROM do GBA (leitura de 16 bits, até 32 MiB, fora da faixa devolve o padrão do barramento que o GBATEK
  descreve), Flash de 128 KiB com a máquina de estados (identificação, apagar setor e chip, gravar byte, troca de banco), direitos do `EXMEMCNT` bit 7
  (a CPU sem o slot lê o que o GBATEK diz; medido no oráculo). **Sem cartucho, o comportamento é exatamente o de hoje** (as capturas não podem mudar).
- A Flash do nosso GBA (`systems/gba/src/save.c`) é código nosso e pode ser a base; mas mover para `common/` mexe no GBA. Decisão do Opus na F5.2
  (recomendação: escrever a do DS à parte, com os mesmos vetores de teste, e não tocar no GBA).
- De onde vem o cartucho: `--slot2 CAMINHO` aceita um `.gba` ou um executável de jogo nosso (a ROM é achada pelo trailer, `common/src/packfmt.h` e
  `romsrc.h`, sem extrair nada); `--slot2-save CAMINHO` é o save do jogo de GBA. O DS pega a **mesma trava** (`<save>.lock`) que o jogo de GBA usa, então
  os dois nunca abrem o mesmo save juntos. A gravação é atômica, quando a Flash "assenta" e ao sair, como no GBA.
- O limite de 24 h do D, P e Pt depende do RTC: os testes usam `--clock` e o relógio emulado (F0.3).

### 4.8 Poké Transfer: opções e recomendação

O que acontece no aparelho [D]: o jogo de geração 5 vira um **distribuidor de Download Play**; o outro DS, com o cartucho de geração 4 no slot 1, é
ligado no **menu do DS**, escolhe "DS Download Play", recebe o programa (assinado com RSA), que roda na RAM, encontra o cartucho de geração 4, mostra
as caixas, manda 6 Pokémon pelo sem fio para o jogo de geração 5 (que roda o minijogo de captura) e os tira do save de geração 4.

| Opção | Como | Custo | Risco | Fidelidade | Oráculo |
| --- | --- | --- | --- | --- | --- |
| A. Firmware de verdade | a janela da geração 4 dá a partida pelo menu do DS (BIOS e firmware do usuário) | M no motor (partida pelo firmware, que hoje não existe), mas exige arquivos que o projeto decidiu não pedir (NDS-02) | alto: muda a partida, depende de arquivos do usuário | máxima | melonDS com os mesmos arquivos |
| **B. Receptor próprio do Download Play (recomendada)** | modo "receber pelo Download Play" na janela da geração 4: código C nosso, escrito pelo GBATEK ("DS Wifi Nintendo DS Download Play"), que ouve os beacons do distribuidor, se associa, pede e recebe os pacotes (cabeçalho, ARM9, ARM7), **não** confere a assinatura RSA, monta a RAM de partida que o Download Play deixa e dá a partida no programa recebido **com o cartucho de geração 4 no slot 1**. Daí em diante é emulação comum (o programa usa a WM dele) | GG | médio: protocolo documentado, com lacunas ("supposedly", "unknown") no GBATEK | alta (o programa de transferência e o jogo de geração 5 rodam de verdade; só o cliente do firmware é substituído) | só com A disponível (D4); sem isso, oráculo apenas das peças comuns com F3 e F4 |
| C. Carga direta do programa filho | tirar o programa filho da ROM de geração 5 e dar a partida nele sem baixar | M | alto: o distribuidor pode esperar a fase de download antes de aceitar a conexão de transferência; não se sabe se o programa está como arquivo identificável (F0.8) | média | idem |
| D. Conversor de saves | uma ferramenta lê o save de geração 4 e escreve no de geração 5 | M | alto (corromper saves) | baixa: não é conexão entre janelas, pula o jogo | não se aplica |

**Recomendação: B.** Mantém o critério do projeto (o jogo faz o trabalho; o motor só fornece o aparelho), não pede arquivos de BIOS nem de firmware, e o
protocolo está na documentação pública. A opção C entra só como **atalho de diagnóstico** na F6 (para separar defeito do download de defeito da
transferência), nunca como produto. D fica descartada, salvo decisão do usuário.

Fluxo da opção B, como na Time Capsule:

```
 janela Black (geração 5)                       janela Platinum (geração 4), modo "receber pelo Download Play"
 jogo: Laboratório do Poké Transfer             receptor nosso (C): varre beacons, associa, recebe pacotes
   | distribui o programa (WM, MP)  ==link nds5==>   | monta a RAM de partida e dá a partida no programa
   | recebe 6 Pokémon               <==link nds5==   | programa recebido (código do jogo) lê o save do slot 1 (Platinum)
   | minijogo, caixas                                | tira os 6 do save do Platinum e grava
```

### 4.9 Analogia com a Time Capsule

| | Time Capsule (geração 1 com 2) | Poké Transfer (geração 4 para 5) | Pal Park (GBA para geração 4) |
| --- | --- | --- | --- |
| Quem converte os dados | o jogo de geração 2 [R] | o programa baixado e o jogo de geração 5 [D] | o jogo de geração 4 [D] |
| Ponto de encontro | `--link-sock` comum (cada geração tem o seu) | automático (`nds5`) no modo de recepção, ou `--link-sock` comum | não há link: o cartucho de GBA vai no slot 2 da mesma janela |
| Saves de teste | cópias feitas por `gen2_tc_save.py` (soma refeita) | cópias dos saves do usuário (D3) | cópias do save do DS e do save do GBA |
| Prova por bytes | `party1.py --capsula` no save da geração 1 | verificador de geração 4 (os 6 saíram das caixas) e de geração 5 (os 6 chegaram) | `party3.py` ampliado às caixas (os 6 saíram) e verificador de geração 4 (os 6 chegaram) |
| Restrições do jogo | recusa grupo com Pokémon, golpe ou item da geração 2 | sem HM, sem ovo; item volta à mochila; 6 por vez | 6 por vez; em D, P e Pt uma vez por 24 h por save de GBA |

### 4.10 Um par basta?

Para troca e batalha de dois, sim: é o que o aparelho faz com dois DS. O que um par deixa de fazer, segundo a pesquisa de 18/11/2026 (tabelas na seção 3.1.1):

- **Confirmado que exige 3 ou mais aparelhos:** só a **batalha Multi de 4** do Colosseum da geração 4 [busca, texto do Platinum]. Pode haver minijogos de 3 a 5 que a
  pesquisa não achou.
- **Funciona com dois, só com o grupo menor:** a Union Room com várias pessoas na sala (a troca e a batalha dela são sempre de 1 contra 1), o Spin Trade (de 2 a 5),
  o Xtransceiver (até 3 amigos), o Entralink e as Funfest Missions (um hospeda, os outros entram).
- **São de 2 pessoas e não são afetados:** Battle Frontier e Battle Tower multi (dupla contra 2 treinadores do jogo), a bandeira do Subterrâneo, o Battle Subway multi.
- **Sem evidência de multijogador local:** Pokéathlon, concursos e Poffin (e o Musical; a Join Avenue é assíncrona).

Aumentar para mais aparelhos mudaria o `dslink.c` e não foi pedido agora; fica registrado em `limitacoes-e-futuro.md` na F7.

**Caminho futuro para mais de dois aparelhos (decisão D8, 18/11/2026: um par agora; teto de 4 janelas simultâneas, como os 4 perfis do projeto).** Hoje o
`--perfil auto` escolhe o primeiro perfil livre entre 1 e 4 e cada perfil tem a sua trava de save [R]; o teto de 4 janelas por grupo é o da estrutura que já
existe. O manual de Black 2 e White 2 fala em até 5 aparelhos (p. 14), então o teto fica 1 abaixo do que o jogo aceita: a Union Room e o Spin Trade de 5 não são
cobertos. O que habilitar de 3 a 4 janelas pediria a quem retomar:

- **`dslink.c`** (só o DS: nada aqui toca no Game Boy, no Color nem no GBA). Até 3 pares por janela (um socket por par, ou o pai aceitando até 3 filhos em vez de
  responder `BUSY` ao segundo), o lockstep contra o **menor** tempo informado entre todos os pares (cada máquina só avança enquanto o seu tempo for menor que o
  menor `peer_t` mais W), mensagens que dizem de qual aparelho vieram, e tempo limite e pausa por par. Em malha completa de 4 janelas cada uma fala com 3, ou
  ~196 mil avisos de tempo por segundo (3 vezes os ~65.500 de um par; conta deste plano, não medida); uma estrela em volta do pai reduziria isso e não foi desenhada.
- **Chip Wi-Fi.** O ciclo MP do aparelho distingue os filhos por um número de associação (AID) [D]. **Recomendação de projeto, a confirmar pelo Opus na revisão da
  F1:** escrever o chip (F1) e o transporte (F2) com as respostas dos filhos indexadas por esse número, usando um filho só por enquanto, para que habilitar mais
  janelas não obrigue a reescrever o chip; a ficha da tarefa da F1 (seção 7) deve citar isso.
- **Jogos.** A batalha Multi de 4 e o que mais exigir 3 ou 4 só têm sentido depois de F3 e F4 prontas com dois.
- **Operação.** Quatro janelas são quatro motores completos no mesmo PC: se um não sustenta 1x, o lockstep faz as quatro andarem na velocidade dele (o DS roda a
  ~2,3x do tempo real no HeartGold [M]). O desempate das respostas de vários filhos na mesma janela do MP precisa de uma regra igual nas máquinas, senão as cenas
  deixam de reproduzir.
- **Regressão.** Como o `dslink.c` é só do DS, a regressão do Game Boy, do Color e do GBA não depende dele (só do Makefile compartilhado, ver F2.2). A etapa que
  habilitasse isso rodaria o `dslink_test` com 3 pares, 4 processos sem janela e as capturas 60/60.

## 5. Estratégia de testes

### 5.1 Os níveis

| Nível | O que é | Onde | Prova | Não prova |
| --- | --- | --- | --- | --- |
| 1. Unitário e sintético | registradores, máscaras, contador, interrupções, TX e RX com quadros injetados, MP do pai e do filho; **duas máquinas `NDS` no mesmo processo** ligadas por um `socketpair` (determinístico) rodando programas de ARM7 escritos para o teste; `link_test` com carga | `systems/nds/tests/engine_test.c`, `engine_progs.txt`, `common/tests/link_test.c` | a semântica conforme a ficha e os vetores medidos | que o jogo funciona |
| 2. Diferencial contra o melonDS | os mesmos programas de ARM7 nos dois motores: uma instância com captura e injeção de quadros; duas instâncias com o executor determinístico (5.2) | `docs/analise-referencias-2026-10-18/ds-wifi/` (pasta nova) | que o chip se comporta como o do oráculo nos casos medidos | o aparelho real |
| 3. Cenas reais | os executáveis de verdade, sem janela, dois processos com `--link` (e `--slot2`, `--receber-download`), cópias dos saves, roteiros de botões e toques, relógio fixo e emulado; prova por bytes dos saves e por telas | `docs/analise-referencias-2026-10-18/cenas/` (`par_ds.sh`, `troca_gen4.sh`, `troca_gen5.sh`, `palpark.sh`, `transfer.sh`) | que a troca, a batalha, a migração e a transferência acontecem e ficam gravadas | o jogo inteiro |
| 4. Comparação de cenas com o melonDS | as mesmas cenas no executor de duas instâncias do melonDS; compara o resultado (bytes dos Pokémon movidos) e telas em pontos escolhidos | idem | que o resultado do jogo é o mesmo | tempo exato (ver 5.3) |
| 5. Regressão | capturas, suítes, trocas do Game Boy, do Color e do GBA, mutação, sanitizadores, `make docs-check`, `ci.sh` | já existem | que nada do que funcionava quebrou | — |
| 6. Janelas reais | duas janelas do DS lado a lado; `e2e-link` no Xephyr (Linux) | `common/tests/e2e_link.py` | o laço da janela, o menu, o aviso | som, controle físico |

**Determinismo como critério.** Com o relógio emulado (F0.3) e `--clock`, **toda cena de dois processos roda duas vezes e as telas capturadas e os saves
finais têm de sair idênticos**. Uma cena que não reproduz é defeito do link (efeito aplicado na chegada da mensagem, e não no instante dela) até prova
em contrário.

### 5.2 Como montar o oráculo

**Compilação, fora do clone e fora do repositório.** O clone em `E:\Documentos\Code\ROM-Capsule-refs\melonDS` é **só leitura** e nada roda de dentro
dele. A tarefa F0.1 faz uma cópia limpa do commit (`git -C <clone> archive 906e9ebb27da8c6a715cd7abab4abfe8a8d29427 | tar -x -C <SCR>/melon_ref/src`) na
pasta de trabalho do guia de conformidade (`SCR`, efêmera, fora do repositório), confere o commit e compila **só o núcleo** como na análise de outubro
(`cmake -DBUILD_QT_SDL=OFF`, `ninja core teakra`, renderizador por software, sem JIT) em `<SCR>/melon_ref/build`. No Windows valem as variáveis de
`build.sh` já documentadas (`MELON_LIBS`, `PN_TMPDIR`) e a armadilha do GCC 15 (seção 14 do guia). Qualquer alteração local no melonDS (como o `DBGTEX`
de outubro) é proibida, salvo aprovação do Opus, e fica registrada no README da pasta. **Linha de base:** `run_all.sh 60` tem de reproduzir
`resultados-fuzz.txt` antes de qualquer medida nova (passo 1 do roteiro do guia).

**Executor de uma instância com captura e injeção (`wifi1_mel.cpp`, `wifi1_ours.c`).** A ROM de teste traz um programa de ARM7 (montado com o
`cpu/ds/dsasm.py`, que já monta ARM7) e um ARM9 ocioso. O executor implementa as funções `Platform::MP_*`:

- as de envio **gravam** cada quadro (bytes, carimbo de microssegundos, tipo: comum, comando MP, resposta, ACK);
- as de recepção **devolvem quadros de um roteiro** (arquivo texto: instante em µs, tipo, bytes) quando o tempo da instância passa do instante marcado;
- no fim, despeja a região de resultados da RAM e o log de interrupções.

O lado nosso faz o mesmo com o "ar" em modo de teste (`wifi_ar.c` lendo o roteiro e gravando o que sai). `cmpwifi.py` compara.

**Executor de duas instâncias, determinístico (`mp2_mel.cpp`).** Duas instâncias `melonDS::NDS` no mesmo processo (o melonDS 1.x permite várias, com o
`UserData` de cada uma), **cada uma na sua thread, com um bastão: só uma roda por vez**. As funções `MP_*` são do executor: um envio vai para a fila da
outra instância com o carimbo de tempo; uma recepção sem bloqueio devolve o que houver; uma recepção **com** bloqueio (o pai esperando respostas, o
filho esperando o pai) passa o bastão à outra instância, que roda até mandar um quadro ou até o fim da sua fatia (um quadro de vídeo), e só então o
bastão volta. Firmware gerado com um MAC por instância, o mesmo `RTC.SetDateTime`, BIOS livre (como os executores atuais). Para a F5, cartucho de GBA
no slot 2 da instância do DS. Saídas: log dos quadros, telas nos quadros pedidos, saves no fim, roteiros de botões e toques por instância.

- Por que não o LocalMP com duas janelas do Qt: não é determinístico (tempo limite de relógio real), exige a interface Qt e não roda sem janela. Fica
  como verificação manual opcional.
- O que o executor **não** mede: o tempo físico do ar (o bastão muda a ordem em que as instâncias avançam). Por isso a comparação de duas instâncias é de
  **resultado**, não de instante (5.3).
- Critério do próprio executor: duas execuções iguais byte a byte. Se não forem, o executor está errado (antes de comparar qualquer coisa com ele).

**Ponte melonDS com o nosso (opcional, F3.8).** O mesmo executor com uma instância do melonDS e uma do nosso motor (compilado em C dentro do executor,
como os executores de captura já incluem `sys.c`). Serve para separar defeito do nosso chip de defeito do nosso jogo-par: se o nosso Diamond troca com o
Diamond do melonDS, o nosso chip fala "a língua" certa. Custo M; o Opus decide depois da F2.

**Instrumentação do nosso motor (`POKE_WIFI_LOG=arquivo`).** Registra cada acesso do ARM7 a `0x048xxxxx` (instante, endereço, tamanho, valor, leitura
ou escrita), as escritas em `VCOUNT`, `POWCNT2` e `EXMEMCNT`, os SWIs chamados com o Wi-Fi ligado, os acessos ao slot 2, e cada quadro que entra e sai
do "ar". É a ferramenta de "validar periféricos com o que o jogo manda" (decisão de processo do projeto). Desligada, custo zero.

### 5.3 O que é "igual ao melonDS"

| Caso | Critério de igualdade | Tolerância |
| --- | --- | --- |
| Programa sintético, uma instância | mesma sequência de quadros transmitidos (bytes iguais), mesmos valores lidos pelo programa (RAM de resultados), mesma sequência de interrupções | instantes lidos do contador de µs: ±2 µs no começo (o Opus fixa o valor na F1.1 pela dispersão medida da entrada de interrupção); a duração de cada transmissão e o intervalo de beacon, exatos |
| Programa sintético, duas instâncias | mesmos quadros trocados, na mesma ordem, e os mesmos resultados finais nos dois programas | nenhuma no conteúdo; tempo não comparado |
| Troca no jogo | troca concluída nos dois lados; nos saves decifrados, o Pokémon que saiu de um lado é **byte a byte** o que chegou ao outro, e o resto do grupo e das caixas igual ao de antes; o nosso resultado igual ao do melonDS com os mesmos saves e roteiros | campos que dependem da hora ou do RNG listados um a um na ficha da fase (por exemplo, a data de recebimento), e só eles |
| Batalha no jogo | os dois lados do nosso terminam com o **mesmo** resultado (sem dessincronia); contra o melonDS, as mesmas telas até a primeira decisão aleatória | o RNG de batalha contra o melonDS segue inconclusivo (como no White, [limitacoes-e-futuro.md](limitacoes-e-futuro.md)) |
| Pal Park | o save do GBA depois da migração igual ao do melonDS byte a byte; os 6 Pokémon convertidos no save do DS iguais aos do melonDS | data e hora (relógio fixo dos dois lados) |
| Telas em pontos escolhidos | a ferramenta de cenas já usada (melhor quadro numa janela de ±150) | 0,00% a 0,5% nos menus; acima disso, explicar (fase de animação, como na conformidade) |

Sem `POKE_DS_TIMING=1` o nosso ARM7 é mais rápido que o do melonDS e o jogo chega antes a cada ponto: por isso as cenas comparam **resultado e
telas por melhor quadro**, não quadro exato. Toda cena de jogo roda também com `POKE_DS_TIMING=1` (risco das esperas calibradas da WM, seção 8).

### 5.4 Saves de teste e verificação por bytes

- **De onde vêm.** Cópias dos saves do usuário em `build/saves_usuario/` (prática atual), com o SHA-256 da origem registrado antes e conferido depois
  de cada rodada. A lista do que é preciso (abaixo) vai ao usuário (D3). Nada de editar save para "pular" a história, salvo onde a soma de verificação for
  refeita e o jogo abrir o resultado sem reclamar (como o `gen2_tc_save.py` fez na Time Capsule).

| Para | Precisa |
| --- | --- |
| F3 | cada jogo de geração 4 com pelo menos 2 Pokémon e acesso à Union Room e ao Colosseum, parado diante do balcão |
| F4 | idem na geração 5 (Union Room) |
| F5 | um save de geração 4 com a Pokédex Nacional (D, P, Pt) ou com o Pal Park liberado (HG, SS), e saves de Ruby, Sapphire, Emerald, FireRed e LeafGreen com pelo menos 6 Pokémon nas caixas, sem HM |
| F6 | um save de geração 5 depois da história com o Laboratório do Poké Transfer aberto, e um de geração 4 com pelo menos 6 Pokémon nas caixas, sem HM e sem ovo |

- **Verificadores** (ferramentas de teste, código nosso, escritos a partir de documentação pública da estrutura dos saves e dos Pokémon, como a do
  Project Pokémon e a da Bulbapedia; o PKHeX é GPL-3.0, e a regra de independência vale também aqui: não copiar):
  - `cenas/save45.py`: geração 4 e 5. Confere as somas de cada bloco, escolhe a cópia mais nova pelo contador, decifra os Pokémon do grupo e das caixas
    (PID, embaralhamento dos blocos pelo PID, cifra por um gerador semeado com a soma do Pokémon) e lista espécie, PID, ID do treinador original, apelido e nível;
    `--confere A0 A B0 B posições` como o `party3.py`; `--transfer` e `--palpark` para as fases 5 e 6.
  - `party3.py` ampliado às caixas do PC da geração 3 (`--caixas`), para provar que os 6 saíram no Pal Park.
  - Validação dos verificadores antes de usá-los como prova: a lista que eles imprimem tem de bater com a tela do jogo (grupo e uma caixa) em pelo
    menos dois jogos de cada geração.

### 5.5 Critérios de aceite comuns a todas as fases

1. A tarefa tem teste automático (nível 1) e, quando o teste não alcança, uma cena (nível 3); e uma mutação nova que o teste pega.
2. O diferencial da área (nível 2) dentro da tolerância da tabela 5.3, ou a divergência explicada e registrada (defeito da referência ou aparelho
   conhecido).
3. Regressão obrigatória (seção 6.0) completa.
4. Porteira de semelhança sem achado.
5. Documentos atualizados no mesmo conjunto de commits, em Conventional Commits, um por unidade de trabalho, sem coautoria do Claude.

## 6. Fases

### 6.0 Convenções das fases

**Tamanho.** P: uma tarefa curta, um ou dois arquivos, até ~200 linhas. M: até ~5 tarefas, ~200 a 800 linhas. G: 6 a 12 tarefas, ~800 a 2.000 linhas
ou muitas cenas. GG: mais que isso, ou com a maior incerteza técnica. **Quem:** toda tarefa é do Sonnet, salvo as marcadas **[Opus]** (o Opus faz),
**[Opus revisa]** (o Sonnet faz e o Opus aprova antes de a próxima começar) e **[Usuário]** (decisão da seção 8.3 antes de começar).

**Regressão obrigatória** (no fim de toda fase, e de toda tarefa que mexa em `systems/nds/src` ou `common/src`):

1. `make all-games` e `make capturas BASE=docs/referencia`: **60 de 60 IGUAIS** (as 27 do DS incluídas). Uma mudança de captura só é aceita com a
   imagem vista, a causa explicada e a aprovação do Opus.
2. Cenas do DS contra o melonDS dos primeiros 1.400 quadros (`cenas/cmp_ds.sh`) nos nove jogos: **0,00%**, como na quinta revisão.
3. `make test` nos cinco sistemas, com o `link_test` de GB, GBC e GBA (no Windows e no Linux quando o `link.c` mudar).
4. As trocas reais do Game Boy, do Color e do GBA: `troca_todas.sh 1`, `troca_gen2_todas.sh`, `troca_todas.sh 3` e `troca_capsula_todas.sh` (o que a
   fase tocar em `link.c` exige as quatro; o resto, uma de cada como fumaça).
5. `common/scripts/mutation-check.py nds` e, se o código comum mudou, `gb`, `gbc` e `gba`: nenhum mutante escapa nem é recusado.
6. ASan e UBSan (CLANG64 no Windows): suítes e os nove jogos (1.400 quadros com entradas aleatórias); nas fases com link, também a cena de dois processos.
7. `make docs-check` e `common/scripts/ci.sh` sem falhas.
8. Saves do usuário: hash de origem igual antes e depois.

**Documentos a atualizar** em toda fase: este plano (estado da fase, o registro de exceções e o que não foi verificado), `docs/testes-e-verificacao.md`
(contagens e níveis), `docs/sistemas/nintendo-ds.md`. As fases que mudam decisão ou requisito atualizam também `decisoes.md`, `requisitos.md`,
`conexao-entre-janelas.md` e `limitacoes-e-futuro.md`, como cada uma diz. `THIRD-PARTY-NOTICES.md` só muda se houver exceção aprovada (seção 2.3).

### F0. Preparação, oráculo e medidas de risco (M)

**Objetivo.** Ter o oráculo funcionando, as ferramentas de medida e de prova, e **descobrir cedo** o que pode inviabilizar o plano (custo do lockstep,
Poké Transfer, saves de teste). **Entrega:** executores do melonDS montados e na linha de base; relógio emulado; porteira de semelhança; inventário do
que os jogos fazem com o Wi-Fi; números do custo do lockstep; estudo do Poké Transfer; verificadores de save. **Nada muda para o jogador.**

| # | Tarefa | Arquivos prováveis | Entrada | Saída | Pronto quando |
| --- | --- | --- | --- | --- | --- |
| F0.1 | Montar o oráculo fora do clone e do repositório (5.2) e refazer a linha de base | `<SCR>/melon_ref/`, README da pasta `analise-referencias-2026-10-18` (nota da versão e das opções) | clone (só leitura), `build.sh` | `libcore.a` e executores atuais | `run_all.sh 60` igual a `resultados-fuzz.txt` |
| F0.2 | Executor de uma instância do melonDS com captura e injeção de quadros, formato do roteiro de quadros e `cmpwifi.py` | `analise-referencias-2026-10-18/ds-wifi/wifi1_mel.cpp`, `cmpwifi.py` (com o formato do roteiro documentado no cabeçalho), `mkwifi.py` (gera a ROM de teste com o `dsasm.py`) | `Platform.h`, `Args.h` (só interface) | um programa de ARM7 que liga o chip e transmite um quadro gera o arquivo de quadros | duas rodadas iguais; o quadro gravado tem o tamanho programado |
| F0.3 | **Relógio emulado** nos testes: com `POKE_CLOCK_EMU=1` (ou `--clock-emulado`, só sem janela) o RTC é o `--clock` mais o tempo emulado, não o do PC | `systems/nds/src/cart.c`, `main.c`, `engine_test.c`, `mutations.py` | `clock.h` | opção nova; padrão inalterado | duas execuções sem janela de Diamond, 3.000 quadros, com `--clock` e a opção: hashes de tela iguais quadro a quadro (o `dsdigest.c` serve); capturas 60/60 |
| F0.4 | Refazer a porteira de semelhança (janelas de tokens, sem comentários, identificadores normalizados) | `analise-referencias-2026-10-18/independencia/similaridade.py` | os arquivos do melonDS (só como dado de entrada da medida) | relatório por arquivo | reproduz o achado de `THIRD-PARTY-NOTICES.md`, seção 11 (3,9% no `gpu3d.c`, só coincidências estruturais no resto do DS) |
| F0.5 | **Inventário** do que os jogos fazem com o Wi-Fi: `POKE_WIFI_LOG` (5.2) e rodadas dos nove jogos do título ao "continuar" e até o balcão da Union Room, com cópias de saves | `systems/nds/src/wifi.c`, `mem.c`, `bios.c` (só o log), `analise-referencias-2026-10-18/ds-wifi/inventario/` | saves de teste (D3) ou os que existirem | lista de registradores lidos e escritos por jogo, SWIs, escritas em `VCOUNT`, uso de WEP, quadros que a WM tenta mandar (tamanho, taxa) | relatório revisado **[Opus revisa]**; o log desligado não muda capturas |
| F0.6 | Medir o efeito de mudar o MAC (D2): cópias de saves de cada jogo abertas com um MAC diferente (variável de teste) | `cart.c` (só a variável de teste) | saves de teste | telas do título, do "continuar", do Cartão de Treinador e das configurações de Wi-Fi do jogo, com e sem a troca | relatório: "nada muda" ou a lista do que muda, para o usuário decidir D2 |
| F0.7 | **Medida do custo do lockstep** (risco 1): gancho mínimo no `run_slice` atrás de `POKE_DS_LINK_ENSAIO=1`, só com mensagens de tempo, entre dois HeartGold sem janela, com W de 1.024, 2.048 e 3.072 | `sys.c`, `main.c` (atrás da variável), script de medida | `link.c` atual, **só compilado no executável de medida** (as mensagens de tempo não precisam de carga) e sem alterá-lo; o `dslink` nasce na F2 | quadros por segundo sozinho e em par, uso de CPU, mensagens por segundo | tabela; decisão do Opus: seguir com W fixo, ou planejar a janela adaptativa (F7.1) já na F2 **[Opus revisa]** |
| F0.8 | Estudo do Poké Transfer: lacunas do GBATEK sobre o Download Play; procurar, **só lendo** as ROMs de geração 5 do usuário, um programa filho (cabeçalho de DS dentro do sistema de arquivos da ROM) | script de leitura em `analise-referencias-2026-10-18/ds-wifi/`, relatório neste plano | ROMs (só leitura) | lista das lacunas; achou ou não o programa filho | **[Opus]** decide se a F6 segue pela opção B como planejado |
| F0.9 | Saves de teste: pedir ao usuário (D3) os da tabela 5.4; copiar para `build/saves_usuario/` com hashes | `build/` (fora do git) | saves do usuário | cópias e `SHA256SUMS` da origem | cópias conferidas |
| F0.10 | Verificadores: `save45.py` e `party3.py --caixas` (5.4) | `analise-referencias-2026-10-18/cenas/` | documentação pública das estruturas | listagens | a listagem bate com a tela do jogo em 2 jogos de cada geração |
| F0.11 | Opção de teste `--dump FRAME:ENDEREÇO:TAMANHO:ARQUIVO` no modo sem janela do DS (despeja a memória principal), para ler resultados de programas sintéticos e o estado do jogo | `systems/nds/src/main.c`, `input_test.c` | — | arquivo com os bytes | teste do `input_test`; recusada sem `--headless` |

**Testes reais:** F0.3 e F0.7 nos executáveis. **Comparação com o melonDS:** F0.1 (linha de base) e F0.2 (o primeiro quadro capturado). **Critérios de
aceite:** os "pronto quando" acima; nenhuma mudança visível (capturas 60/60). **Riscos e plano B:** o melonDS não compila no MinGW atual: compilar no
Linux (o guia já registra diferença de compilador, seção 14); a WM não chega a ligar o chip em nenhum jogo sem um par: então o inventário da F0.5 fica
para a F1.10 e o Opus monta as fichas só com o GBATEK e os programas sintéticos. **Documentos:** README de `analise-referencias-2026-10-18/` (pastas
novas), este plano (resultados de F0.5 a F0.8 e as decisões). **Regressão:** 6.0, itens 1, 3, 5 e 7.

#### Resultados da F0 (execução iniciada em 18/11/2026)

**Ambiente de trabalho.** ROMs de DS em `E:\Jogos_Emulador\Nintendo DS\` (as nove), saves em `E:\Documentos\PokemonCapsule\<Jogo>\saves\` (do DS só o do HeartGold; o
White tem um em `AppData\Roaming\pokewhite-native`), SDL2 do MinGW-w64 reaproveitada do build antigo (`Pokemon-Native\build\tools\sdl2-mingw`). Windows 11, MSYS2 MINGW64
(gcc 15.1), 16 núcleos. O `make` com o comando único do gcc falhou aqui com "Cannot create temporary file in C:\WINDOWS\" (causa não investigada); o contorno é
`docs/analise-referencias-2026-10-18/ds-wifi/build_ds_win.sh` (compila cada fonte para `.o` e liga depois). Os saves são sempre cópias.

**F0.7, custo do lockstep (medido em 18/11/2026).** Gancho `link_ensaio.c`, compilado só com `-DDS_LINK_ENSAIO` (o build de produção não muda), usando o `common/src/link.c`
sem alterá-lo, só com mensagens de tempo, dois HeartGold sem janela em cópias do save do usuário, 4.000 quadros (Start e A apertados para sair do título e entrar no jogo),
`ds-wifi/medir_lockstep.sh`:

| Configuração | Tempo de parede | Velocidade (x do tempo real) | Avisos de tempo enviados (por processo) | Leituras do socket |
| --- | --- | --- | --- | --- |
| HeartGold sozinho (inclui a carga da ROM) | 26,8 s | **2,5x** | — | — |
| Par, W = 1.024 | 88,8 s | **0,75x** | ~8,4 a 9,5 milhões | ~16,7 a 18,2 milhões |
| Par, W = 2.048 (o proposto na seção 3.4) | 62,8 s | **1,07x** | ~4,3 a 5,0 milhões | ~8,5 a 9,2 milhões |
| Par, W = 3.072 | 47,3 s | **1,42x** | ~2,8 a 3,2 milhões | ~5,6 a 6,0 milhões |

Os dois processos terminaram sincronizados (tempo do par ≈ 4,48 bilhões de ciclos do ARM9 = 4.000 quadros). **Leitura do resultado:**

- O custo é quase todo de chamadas de sistema: ~64 mil avisos e ~127 mil leituras por segundo de jogo, e a sobrecarga de ~0,53 s por segundo de jogo em W = 2.048 dá
  cerca de 2,8 µs por chamada (conta deste plano a partir das medidas, não uma medida direta).
- **W = 2.048 não cumpre a meta da F2.8** (par com folga de 30%, isto é, 1,3x): fica em 1,07x. **W = 3.072** (45,8 µs, abaixo do máximo de 48 µs da seção 3.4) dá 1,42x.
- A cena medida é título e entrada no jogo; o DS sozinho cai para ~2,3x em cena pesada (3D), então o par ficaria perto de 1,3x com W = 3.072. A F2.8 mede de novo numa
  cena pesada.
- **Proposta do implementador (a confirmar pelo Opus na revisão da F0, junto da decisão pedida na própria F0.7):** (1) a F2 parte de W = 3.072, a confirmar pela F0.5 (se os
  jogos só usarem o preâmbulo longo, de 192 µs, o máximo sobe a ~6.400 ciclos); (2) o `dslink` lê o socket de forma **preguiçosa**, só quando o tempo chega perto do
  limite do par, o que deve cortar a maior parte das ~127 mil leituras por segundo (não medido); (3) a **memória compartilhada** (4.3, item 6) deixa de ser "só se
  reprovar" e passa a plano B provável se (1) e (2) não derem folga numa cena pesada.

**F0.7, segunda rodada: `dslink` e leitura preguiçosa (medida em 18/11/2026).** Mesmo cenário, o executável de medida com o `dslink` (`build_ds_win.sh` com `ENSAIO=2`) e a estratégia
de leitura escolhida por `POKE_ENSAIO_LAZY`: a de sempre lê o socket a cada W/4 (como o GBA); a **preguiçosa** só lê quando o alvo da fatia passaria do limite do par que já se conhece
(segura no lockstep: toda mensagem ainda não lida foi mandada depois da última que se leu, então só vale 2W depois do último tempo conhecido do par, e o limite impede de chegar lá sem ler):

| Configuração | W = 1.024 | W = 2.048 | W = 3.072 |
| --- | --- | --- | --- |
| `link.c`, leitura a cada W/4 (primeira rodada) | 0,75x | 1,07x | 1,42x |
| `dslink`, leitura a cada W/4 | não medido | **1,06x** | não medido |
| `dslink`, leitura preguiçosa | **1,10x** | **1,52x** | **1,71x** |

(O HeartGold sozinho faz 2,5x.) **Conclusões medidas:** (1) o `dslink` em si não custa nada a mais (1,06x contra 1,07x); (2) **a leitura preguiçosa dá o ganho**: as leituras do socket caem de ~8,5 milhões para
~2,5 a 4 milhões e a velocidade em W = 2.048 sobe de 1,07x para **1,52x**, acima da meta de 1,3x da F2.8; (3) **o W = 2.048 da seção 3.4 se mantém** e a memória compartilhada (4.3, item 6) **não é necessária por
ora** (volta a ser plano B se uma cena pesada, a medir na F2.8, ficar abaixo de 1,3x). A proposta (1) da primeira rodada (partir de W = 3.072) fica como folga, não como necessidade. A decisão formal
pedida na própria F0.7 ("W fixo ou janela adaptativa") fica para o Opus rever; os números sugerem **W fixo de 2.048 com leitura preguiçosa**.

**F2.1, `dslink` (adiantada, feita e testada).** `systems/nds/src/dslink.c` e `dslink.h` (cópia do desenho do `link.c` com mensagem com carga até 4.096 bytes, cabeçalho de 64 bytes com `len` próprio,
identificador `PKDS`, fila com a carga junto de cada evento, recepção do Windows que junta cabeçalho e carga, `dslink_limit`) e `systems/nds/tests/dslink_test.c`: **44 verificações, 0 falhas, no Windows**
(os cenários do `link_test` mais os da carga: tamanhos de 0 a 4.096, 4.097 recusado por quem manda, carga em mensagem de controle, carga intercalada com o tempo, fila cheia, comprimento inválido,
identificador do link de GB/GBC/GBA recusado). **O `common/src/link.c`, o `link.h` e o `link_test.c` não foram tocados** (`git status` limpo neles). Desvio do texto da seção 4.3: o comprimento da carga
fica em `len` (campo novo do cabeçalho) e não em `c`; `a`, `b` e `c` ficam livres para os argumentos do evento. **Falta da F2.1:** a mutação (mutantes do `dslink`), a rodada no Linux (o ambiente aqui é só Windows), e
as estruturas de até 3 pares (a recomendação da 4.3, item 4, ficou de fora: o código usa um par só, e o Opus decide na revisão da F2). Como o Makefile compila todo `systems/nds/src/*.c`, o `dslink.c` já entra no
motor do DS (código ainda sem uso; precisa de `-lws2_32` no Windows, que o Makefile já passa); a guarda do Makefile da F2.2 continua necessária, porque a D1 adotou `nds4` e `nds5` e o `SYS_GEN := nds4` faria o Makefile incluir também o `link.c` e o `main_single.c` no DS.

**Regressão das capturas do DS depois da F0 e da F2 (feita, 18/11/2026).** Recompilados os nove jogos de DS (as ROMs copiadas para `games/Pokemon-<Jogo>/rom/`, pasta ignorada pelo git) e rodadas as
27 capturas (1.400 quadros, Start e A em quadros fixos, três imagens por jogo): **os 27 hashes batem exatamente com `docs/referencia/SHA256SUMS`**. Vale para o motor com o log do Wi-Fi, o relógio emulado,
o `--dump`, os ganchos de medida e o `dslink` (todos inertes sem as variáveis de ambiente). O `common/scripts/capturas.sh` não gerou o arquivo de hashes porque reclamou de 11 jogos de GB, GBC e GBA sem
binário mesmo com `JOGOS=` (causa não investigada); os hashes foram comparados à mão.

**Ficha de comportamento do chip (entregue pelo Opus em 18/11/2026).** `docs/analise-referencias-2026-10-18/ds-wifi/ficha-chip-wifi.md`, 1.201 linhas, escrita em palavras próprias com os nomes do GBATEK (sem código nem
estrutura do melonDS; os ponteiros "(L: arquivo:linha)" são só para o revisor): 160 linhas de registradores (cerca de 200 portas de 16 bits, prioridades A, B e C), o modelo do chip em máquinas de estado numeradas (energia,
contador de µs, transmissão, recepção, MP do pai e do filho, beacon, canal, banda base e rádio), a fronteira com o "ar", o que a biblioteca WM confere, os programas sintéticos **P1 a P12** (43 subprogramas) e **14 passos de
implementação** (seção 8). **Achados que mudam o que se sabia:** os padrões `5A5A`/`A5A5` do inventário não são calibração: são um teste de leitura e escrita de 27 registradores; o registrador `0x19C` que o HeartGold lê
240.000 vezes é o `W_RF_PINS`; o firmware sintético tem `[042h]` = 28h e as tabelas de canais zeradas, então todo canal programa o rádio do mesmo jeito. **23 divergências entre o GBATEK e o melonDS** (V1 a V25, seção 7.2),
das quais as mais graves: a repetição do CMD (o melonDS a desligou), o ACK do 802.11 (o melonDS não o tem), o `W_RANDOM`, o instante da IRQ15 e a condição para o `W_POWERSTATE` valer; mais duas do nosso código contra os dois
(a escrita de 8 bits e os registradores fixos da banda base). **Perguntas devolvidas ao Opus (Q1 a Q22):** a mais séria é a **Q3: a tolerância de ±2 µs do plano não fecha**, porque o oráculo trabalha em passos de 8 µs e, fora do MP,
atrasa a recepção em até 512 µs; é preciso decidir uma tolerância (a ficha sugere pelo menos 8 µs) antes de os vetores de tempo valerem. Também em aberto: o que a WM espera em `W_RF_PINS` (Q1), se a WM escreve o modo 3 em
`W_MODE_WEP` antes de pedir para ligar o transceptor (Q2), se o CMD é retransmitido (Q4), e como o pai sabe qual filho respondeu (Q5). Ainda **não houve medida no oráculo**: tudo na ficha vem do GBATEK, da leitura do melonDS e do
inventário do HeartGold.

**P12b / Q1 da ficha, respondida lendo o código do próprio HeartGold (medida em 18/11/2026, sem o melonDS).** O log do `POKE_WIFI_LOG` agora guarda o PC do ARM7 das leituras de `0x19C` e `0x214` e as 36 palavras de código em volta,
capturadas na hora da primeira leitura (a região é VRAM mapeada ao ARM7 e some do mapa até o fim da execução). As 240.000 leituras de `W_RF_PINS` vêm todas do mesmo PC, `0x0600EF34`, dentro de uma rotina de 7 instruções ARM:
`ldr r1,=0x0480819C; mov r2,#4000; ... ldrh r0,[r1]; tst r0,#0x80; bxne lr; sub r2,r2,#1; cmp r2,#0; bne ...; bx lr`. **A WM espera até 4.000 leituras que o bit 7 (`RX.ON`) de `W_RF_PINS` ligue**, e retorna ao ligar ou
ao esgotar. Isso é o estado "recepção ociosa" (`0084`) da seção 3.a da ficha, depois do pedido de ligar o transceptor. **Consequência para o passo 3:** o tempo para o transceptor ficar pronto (a ficha, pelo melonDS, diz
2.048 µs, a medir) tem de caber nas 4.000 voltas do laço; com o ARM7 de 1 ciclo por instrução (`POKE_DS_TIMING` desligado) 4.000 voltas valem só ~24.000 ciclos (~0,7 ms), menos que 2.048 µs; com a temporização do barramento ligada
cada volta custa mais. Se o laço estourar antes de o transceptor ligar, é o risco R3 e a decisão D9 (ligar a temporização enquanto conectado). O `W_RF_STATUS` (`0x214`) é lido 60 vezes por um PC só, `0x0600A0F8`.

**F1, passos 1 e 2 da ficha (feitos).** `systems/nds/src/wifi.c` reescrito a partir da tabela 2.2 da ficha: 188 registradores com valor ao ligar, máscara e tipo (`K_RW`, `K_R`, `K_W`, `K_SP`); o log da F0.5 foi
preservado; `W_IF` (escrever 1 limpa), `W_IE`, `W_IF_SET` e a **regra da borda** da linha `IRQ_WIFI` (`wifi_raise`), `W_PREAMBLE` (leitura só dos bits 0 e 1). Ficou **como estava** o que depende dos passos 3 a 12: a
energia do transceptor (o `W_POWERSTATE` do esboço, agora lendo `W_POWER_US`), o contador de µs, a transmissão, a recepção, o beacon e o MP. `engine_test` do DS: **580 verificações, 0 falhas** (13 novas;
a máscara de `W_MODE_WEP` passou de `003F` do esboço para `007F` da ficha, e a biblioteca continua passando porque escreve valores já mascarados).

**F1, passos 3 e 4 da ficha (feitos, 18/11/2026).** `wifi.c`: **energia do transceptor** (estados E0 recém-ligado, E1 desligado, E2 ligando e E3 recepção ociosa; `W_MODE_RST.0` sobe e cai, `W_POWERFORCE = 8001` desliga na hora,
`W_POWERSTATE` bit 1 pede para ligar com a regra do GBATEK, `W_POWER_US = 0` e `W_MODE_RST.0 = 1`, com IRQ11 no pedido e o transceptor pronto 2.048 µs depois; `W_RF_STATUS` 9 e `W_RF_PINS` `0046` desligado, 1 e `0084`
ligado) e **contador de µs** (`W_US_COUNT` calculado na leitura, sem evento por µs; virada de "ms" de 1.024 µs, `W_BEACON_COUNT` com recarga, `W_POST_BEACON`, comparador, IRQ13, IRQ14 com suas ações, IRQ15 `W_PRE_BEACON` µs antes,
IRQ14 forçada, `W_CMD_COUNT`), agendados por um id novo **`EV_WIFI`** na agenda (`nds.h`, `sys.c`), com custo zero enquanto o relógio do chip ou o contador estão parados. Gancho `wifi_power_changed` no `POWCNT2` (`mem.c`).
Nenhum quadro ainda: o beacon, a transmissão, a recepção e o MP são os passos 7 a 12. `engine_test` do DS: **605 verificações, 0 falhas** (25 novas dos passos 3 e 4). **No jogo (HeartGold com o save do usuário, 5.000 quadros):** a
tela final e as contagens de SWI do ARM7 ficam **idênticas** às de antes, com e sem `POKE_DS_TIMING=1`. As 240.000 leituras de `W_RF_PINS` (4.000 por ciclo) **continuam**: o laço (P12b acima) estoura antes dos 2.048 µs do
transceptor; sem a temporização do barramento 4.000 voltas valem ~0,7 ms, e com ela o HeartGold fez 420.096 leituras em 106 ciclos (~3.960 por ciclo, ou seja, também estoura quase sempre). A biblioteca segue sem erro, então o
estouro não é fatal na busca sem par; fica **a medir** (P2b) se o tempo real de ligar é menor e se a conexão exige que o transceptor esteja pronto antes (R3 e D9). O `W_BEACON_COUNT` nunca é escrito pelo HeartGold sem par.

**F1, passos 5, 7 e 8 da ficha (feitos, 18/11/2026).** **Passo 5, portas de dados:** `W_RXBUF_RD_DATA` (lê em `W_RXBUF_RD_ADDR`, anda 2, volta de END a BEGIN e salta o GAP; no DS Lite o `W_RXBUF_GAPDISP`
vira 0 depois de usado; `W_RXBUF_COUNT` decrementa e dá a IRQ09 ao zerar), `W_TXBUF_WR_DATA` (com o GAP e a IRQ08) e `W_RXCNT.0` (esvazia o anel). O `W_RANDOM` ficou como no esboço (um passo por leitura): a decisão V3 é do Opus.
**Passos 7 e 8, o ar e a transmissão:** `wifi_mac.h` (o quadro no ar, `WifiAirFrame`, e o estado do MAC, sem dependências) e `wifi_mac.c`: **a fronteira com o ar é um callback** (`wifi_air_set`; sem callback o quadro some) que recebe o
evento de saída no instante `t0` do início do preâmbulo (canal, taxa, preâmbulo de 96 ou 192 µs, duração `P + L·tb`, bytes sem o TXHDR); a transmissão de LOC1 a LOC3 com as fases F1 (RF_STATUS 3, RF_PINS `0044`), F2 (IRQ07 no fim do
preâmbulo, RF_PINS `0046`, número de sequência `seqno << 4` nos bytes 22 e 23 e `W_TX_SEQNO` + 1) e F3 (TXHDR[00h] = `0001`, bit 15 da posição cai, `W_TXSTAT` `0001`/`1001`/`2001`, `W_TXBUSY`, IRQ01, volta a E3); a ordem LOC3, LOC2,
LOC1; a transmissão pedida com o transceptor desligado fica pendente e começa quando ele liga; pedir para desligar com um quadro em curso termina o quadro e então desliga (T8); `W_TX_HDR_CNT.2` desliga o número de sequência;
`W_TXREQ_SET`, `W_TXREQ_RESET`, `W_TXBUF_RESET`. **Provisório:** o canal é sempre 1 até o passo 6 (dedução pelo rádio e o firmware novo); o atraso de troca RX para TX é 0 (a medir, P3b); o FC, o FCS e o TIM não são ajustados
(prioridade C). `engine_test` do DS: **631 verificações, 0 falhas** (26 novas dos passos 5, 7 e 8). Regressão: as **27 capturas do DS iguais à referência depois dos passos 1 a 4** (rodadas em um retrato dos fontes) e o HeartGold com
o save do usuário idêntico depois do passo 8 (mesma tela final e mesmas contagens de SWI).

**F1, passo 9 da ficha, recepção (feito, 18/11/2026).** `wifi_air_rx` (a entrada do ar) põe o quadro numa fila ordenada por início (4 posições); em `tr = t0 + preâmbulo` o chip **decide** se ouve (R1: transceptor em E3,
`W_RXCNT.15`, `BEGIN` ≠ `END`, canal conhecido e igual) e então dá a IRQ06, `W_RF_STATUS` 6, `W_RF_PINS` `0087` e `W_RXTX_ADDR` = WRCSR + 6; em `tf = t0 + duração` (R3, o fim da transmissão e não o fim sem o FCS, divergência V9 da
ficha) aplica os **filtros** da ficha 3.e (endereço 1, WEP, gestão por subtipo, PS-Poll, dados por `W_RXFILTER2` e por subtipo, retry, CMD/ACK/REPLY por endereço, CMD repetido sem guardar) e grava o RXHDR de 12 bytes (tipo, bit 4,
fragmentos, BSSID igual, `0040`, taxa, comprimento sem o FCS pelo `W_RX_LEN_CROP`, RSSI `4080`; bytes 4 e 5 intactos) e o quadro no anel, com a volta e o espaço até o READCSR (anel cheio: quadro perdido, sem IRQ00); WRCSR + total
alinhado a 4 bytes; IRQ00; volta a E3 (ou desliga se pediram) e começa a transmissão pendente. Transmitindo ou recebendo, o chip não ouve outro quadro. **Provisório:** estatísticas (`W_RXSTAT`, IRQ02/IRQ04) em zero (prioridade C);
os bytes só entram na RAM no fim (a leitura de `W_RXTX_ADDR` durante a recepção não mostra o progresso: simplificação aceita pela ficha); o canal ainda é o provisório do passo 8. `engine_test` do DS: **667 verificações, 0 falhas**
(36 novas do passo 9).

**F1, passos 10 a 12 da ficha, beacon e multijogador (feitos, 18/11/2026).** A transmissão virou genérica (`tx_go`: LOC, beacon, CMD, REPLY, ACK; quadro da RAM do chip ou gerado pelo chip em `synth`) e ganhou:
**beacon** (`wifi_mac_beacon` chamado pela IRQ14 de `wifi.c`; começa na hora se o transceptor está livre, senão espera; `W_TXBUSY.4`; carimbo = `W_US_COUNT` no fim do preâmbulo, no ar e na RAM; usa sempre o número de sequência do
chip; `W_TXSTAT` `0301` e IRQ01 só com `W_TXSTATCNT.15`; o bit 15 da posição fica) e **sincronização pelo beacon** no receptor (BSSID igual: `W_US_COUNT` := carimbo + tempo de ar dos dados, `wifi_us_set`);
**pai do MP** (CMD com `W_TXREQ.1` e `W_TXBUF_CMD.15`, este só aceito com `W_CMD_COUNT` ≠ 0; confere se cabe no que resta de `W_CMD_COUNT` e, se não cabe, falha quando o restante chega a 100 µs: TXHDR `0005`, `W_TX_SEQNO` + 1, IRQ12;
fim do CMD com `W_TXSTAT` `0800`, estado E6; janela `tC + 16 + (10 + T)·N`; as respostas contam para o k-ésimo AID da máscara pelo intervalo em que começam; **ACK gerado pelo chip** com FC `0218`, endereço 1 fixo, restante de
`W_CMD_COUNT` e filhos que faltaram; no fim: TXHDR do CMD `0001`/`0005` e filhos faltantes, `W_TX_SEQNO` + 1, `W_CMD_STAT` por filho (um byte, zera ao ler), `W_TXSTAT` `0B01`, IRQ12, bit 15 do CMD e `W_TXBUSY.1` caem; sem repetição
do CMD, como manda a ficha V11; o pai ouve as respostas também em E6); **filho do MP** (`W_AID_LOW` ≠ 0: ao receber o CMD do seu BSSID, também o repetido, passa REPLY1 para REPLY2, marca a antiga como feita, soma `TXHDR[04h]`,
põe o número de sequência na RAM e agenda a resposta em `tC + 16 + (10 + T)·k` com k = filhos de AID menor na máscara; a resposta vazia automática de 28 bytes quando não há preparada ou ela não cabe em T; fora da máscara nada vai
ao ar; `W_TXSTAT` `0401` e IRQ01 só com `W_TXSTATCNT.12`). Os instantes batem com a tabela do exemplo numérico da ficha (CMD de 68 bytes, T = 262 µs, 1 filho, resposta de 40 bytes: ACK em tC + 288 µs, fim do ciclo 880 µs após o CMD).
**Provisório (a medir ou do melonDS pela ficha, marcados V10/V12 nela):** o atraso de troca RX para TX é 0; o corpo[0] do ACK é o restante de `W_CMD_COUNT`; sem repetição do CMD; a resposta usa sempre 2 Mbit/s; o canal continua o
provisório 1 (passo 6 feito em 24/11/2026: ver a rodada de 24/11); `VCOUNT` (passo 13) não feito (a escrita segue ignorada). `engine_test` do DS: **702 verificações, 0 falhas** (35 novas dos passos 10 a 12). HeartGold com o save do usuário: tela final e contagens de SWI
idênticas depois do passo 12.

**F2.3 e F2.4, o ar sobre o `dslink` e o laço do motor (feitos, 18/11/2026).** `wifi_ar.c/.h`: o quadro que o chip transmite vira a mensagem `WIFI_TX` do `dslink` (t = t0 em tempo do link, a = canal | taxa << 8
| tipo << 16 | preâmbulo << 24, b = duração no ar, c = comprimento, carga = os bytes do quadro sem o TXHDR) e a que chega vira `wifi_air_rx` no instante certo; `WIFI_MAC` (uma vez, depois da conexão) com recusa de dois
aparelhos com o mesmo MAC (o mesmo perfil); validação das mensagens do aparelho (duração tem de bater com o preâmbulo, a taxa e o comprimento; o que não faz sentido é ignorado sem derrubar a conexão). `run_slice` ganhou o
gancho (`nds_link_limit`: publica o tempo, lê o socket só quando o alvo passaria do limite conhecido, **só roda fatias inteiras** e espera quando a fatia não cabe), `nds_run_frame` volta no meio do quadro com `link_waiting`,
e o `main.c` ganhou `--link`, `--no-link`, `--link-sock`, a espera do par no modo sem janela, o laço de espera, o título e o aviso da janela, a pausa do menu e a recusa de `--restart` com `--link` (o item do menu continua
oculto: `HAS_LINK` 0 até a F3 ser aceita). **Decisão de projeto:** encurtar a fatia até o limite do par (o que o `link.c` do GBA faz) muda o intercalamento ARM9/ARM7 conforme o tempo do par e as rodadas deixam de ser
iguais; como a fatia (128 ciclos) é muito menor que W (2.048), rodar só fatias inteiras não gera impasse. Com isso e `POKE_CLOCK_EMU=1` as rodadas repetidas dão capturas idênticas (20 de 20). F2.5 em versão reduzida:
`engine_test` com **duas máquinas no mesmo processo** (o ar de uma entregue à outra): 100 rodadas de MP pai e filho com dados que mudam a cada rodada e uma rodada com o filho ausente, e a segunda rodada de tudo dá o
mesmo resultado; **705 verificações, 0 falhas**. Mudanças no chip nascidas do teste real: o acerto do comparador (`W_US_COMPARE`) recarrega `W_BEACON_COUNT` com `W_BEACONINT` (a biblioteca de Wi-Fi do jogo nunca escreve
`W_BEACON_COUNT`; sem isso só sai um beacon; **dedução a levar ao Opus**) e a semente do `W_RANDOM` depende do perfil (duas janelas do mesmo jogo não sorteiam a mesma sequência; o perfil 1 fica como estava).

**F3 (Gen 4), primeiro resultado: TROCA REAL ENTRE DUAS JANELAS (18/11/2026).** HeartGold (perfil 1) e SoulSilver (perfil 2), dois processos com `--link`, cópias dos saves do usuário, sem janela: ambos entram na Union Room
(a atendente da Union Room é a segunda do balcão da 2F do Centro Pokémon; os saves já estavam de frente a ela), **se veem** (o avatar do outro aparece, por beacons: 270 enviados e cerca de 190 ouvidos por lado em 130 s),
um fala com o outro (autenticação e associação por quadros de gestão, depois o ciclo MP com CMD, REPLY e ACK de ~1,1 ms), aparecem as telas "Talking to...", "Hello!", o menu (GREET, DRAW, BATTLE, TRADE, RECORDS, SPIN,
CANCEL) e o cartão de treinador do outro; escolhendo TRADE, o outro lado recebe o convite, aceita, os dois escolhem um Pokémon, cada lado mostra o Pokémon do outro ("Trade X in return for Y?"), confirmam, a animação
de troca roda e a mensagem final aparece nos dois ("... sent over ..."). **Conferido nos saves com o `save45.py`:** o primeiro Pokémon de cada save passou para o outro (as espécies e os PID trocaram de lugar), o resto do grupo
e as caixas ficaram iguais, e os saves originais do usuário não foram tocados (só cópias). Com a mesma cópia de save nos dois lados, a descoberta mútua falhava de forma intermitente (antes da semente do `W_RANDOM`
por perfil): para testes, usar saves de treinadores diferentes. Pendente da F3: batalha, as outras combinações da geração 4 (Diamond, Pearl, Platinum), o teste em janela (não só sem janela), a regressão completa e
as mutações; F4 (geração 5) continua bloqueada por falta de saves.

**F2.9, mutantes do chip (18/11/2026):** 22 mutantes novos `wifi-*` em `systems/nds/mutations.py` (ordem das posições de transmissão, preâmbulo curto, número de sequência, `W_TXSTAT`, janela do ACK, vez do filho, AID, filtros de endereço, de WEP e de `W_RXFILTER2`, anel cheio, comprimento do RXHDR, CMD repetido, sincronia e carimbo do beacon, "só ouve livre", corpo do ACK, FC da resposta vazia, CMD que não cabe, falha do CMD, recarga do comparador e semente do `W_RANDOM`) e o antigo `wifi-mascara` refeito. **Todos pegos**; um escapou na primeira rodada (`wifi-mac-filtro2-indice`: faltava testar o filtro de dados FromDS e dos dois) e virou teste novo. **Fora desta cobertura:** o `wifi_ar.c` (ainda sem teste de unidade com dois `dslink`: só os testes reais de dois processos o exercitam) e o `dslink` (o `dslink_test` tem os seus). `engine_test` do DS: **738 verificações, 0 falhas**.

**Porteira de independência (18/11/2026, `similaridade.py`, K = 25, corrida longa >= 60 tokens, contra os 540 arquivos do melonDS):** `wifi_mac.c` 0,0%, `wifi_ar.c` 0,0%, `dslink.c` 0,0%, `main.c` 0,0%; `wifi.c` 0,9% (uma
corrida de 63 tokens nas linhas 17 a 19: a tabela de nomes e endereços dos registradores, **fato do hardware** tirado do GBATEK); `sys.c` 0,9% (o CRC16 padrão, já conhecido); `nds.h` 11,1% (as constantes de tela e de teclas do
hardware e as listas de protótipos do barramento, estrutura e não código, já existentes antes desta etapa). **Nenhuma corrida é cópia; nenhuma exceção à regra de independência foi usada** (nada a declarar na seção 11 do
`THIRD-PARTY-NOTICES.md`). O achado antigo `ppu.c:315-324` continua para revisão humana.

**F4 (geração 5), primeiro resultado: TROCA REAL ENTRE DUAS JANELAS (19/11/2026).** White (perfil 1) e White 2 (perfil 2), dois processos com `--link`, cópias dos saves do usuário (que já estavam diante da
atendente do "Pokémon Wireless Club Union Room" no Centro Pokémon), sem janela, `POKE_CLOCK_EMU=1`. Na geração 5 a Union Room começa por uma conversa de "título" com a atendente (só apertos de A), grava o jogo, e
entra numa sala verde onde **cada janela vê o avatar e o chat do outro** ("I've entered the Union Room." com os nomes dos dois treinadores; beacons de 192 bytes). Um fala com o outro (o avatar do visitante está em posição
fixa; "Talking to...", menu Greet, Battle, Trade, Draw, Spin, Cancel), escolhendo Trade o outro lado recebe o convite ("Will you accept this trade offer?") e **tudo daí por diante é por toque** (`--touch`): tocar
no Pokémon da lista abre o painel com SHOW (oferecer); o botão rosa confirma a oferta (até três Pokémon); duas perguntas de SIM; cada lado toca no Pokémon oferecido pelo outro e em TRADE; a pergunta final "Is it OK to
trade X for your Y?" com o botão TRADE; a animação roda e as mensagens finais saem ("... sent over ..."). **Conferido nos saves:** em cada save saiu um Pokémon (PID e espécie) e entrou o do outro, o resto igual; os
originais do usuário não foram tocados. Cruza versões da geração 5 (Black/White com Black 2/White 2): White↔White 2 funcionou. Pendente da F4: batalha, Black e Black 2 (os saves estão fora da Union Room), regressão
completa e desempenho.

**Batalha da geração 4: funciona (24/11/2026).** Pelo Coliseu (o atendente mais à direita do balcão da 2F; nos três de DPPt é o da direita, em HG/SS a casa 5 contada da parede esquerda), com "No Restrictions": **HeartGold↔SoulSilver,
Diamond↔Pearl e Platinum↔Pearl** chegam à arena, cada lado pisa na sua marca, a luta começa ("... sent out ...", "What will X do?"), vários turnos rodam com os mesmos PS nos dois lados, o Pokémon que desmaia é trocado pela lista do
grupo (tocar a seta de voltar, o card e SHIFT), e RUN encerra ("fled" / "Got away safely", LOSE/WIN, pergunta do Battle Video), voltando os dois ao Coliseu. Gatilho: em HG/SS basta chegar à marca (o líder à esquerda, o outro à direita); em
DPPt a marca só vale pisando nela de cima para baixo (subir 1 e descer 1). **Defeito achado e corrigido no modo remoto de teste:** o laço ocioso do `remote_loop` (entre dois comandos de quem dirige) não avisava pausa nem atendia o socket;
o par estourava o tempo limite em tempo real ("Sem resposta do outro jogo") e a conexão caía e se refazia no meio da sessão (7 vezes numa batalha). Agora a instância ociosa chama `dslink_set_paused` e `nds_link_poll`; a sessão mantém
uma conexão só, mesmo com 20 s de espera. *Geração 4, Union Room:* só aceita batalha com dois Pokémon de nível 30 ou menos e o Coliseu dispensa isso.

**Matriz de testes cruzados (24/11/2026).** *Batalha, geração 4, pelo Coliseu, piloto automático (`scratchpad/nav/g4.py`, `matriz_g4.py`): 19 pares, 19 com a tela de luta nas duas janelas* e uma conexão por lado, sem quedas. Pares distintos (o primeiro entra
no grupo, o segundo é o líder): Platinum×HeartGold, Diamond×SoulSilver, Pearl×HeartGold, HeartGold×Platinum, SoulSilver×Diamond, Diamond×Pearl, Diamond×Platinum, Pearl×Platinum, Platinum×Pearl, HeartGold×SoulSilver, SoulSilver×HeartGold,
Diamond×HeartGold, Pearl×SoulSilver, Platinum×SoulSilver; mesmo jogo nos dois lados: Diamond, Pearl, Platinum, HeartGold e SoulSilver. Cobre a família DPPt com a HGSS nos dois sentidos. Turnos completos, troca por desmaio e RUN foram conferidos
à mão em HG×SS, Diamond×Pearl e Platinum×Pearl. *Troca (Union Room):* conferida e verificada nos saves em HG×SS (19/11) e White×White 2 (19/11); Diamond×Pearl à mão (os dois grupos trocaram na tela, o save de Pearl registrou a troca);
White 2×White (a tela volta ao grupo já trocado: Metagross num lado, Rayquaza no outro; o verificador de saves só enxerga uma das direções) e White×White (animação e retorno completos; mesmo Pokémon nos dois lados, sem diferença nos saves).
**Não coberto:** troca nos demais pares da geração 4 (o piloto de troca, `g4trade.py`, faz a perseguição do avatar por imagem e chegou ao contato, mas a sessão de DP reconectou o link várias vezes e o Diamond acabou com "A communication error has occurred";
em batalha isso não acontece, e um teste controlado em HG×SS com comandos só para A não derrubou o link, então a causa está na cena da Union Room de DP, a investigar); White 2×White 2 e White×White 2 com os roteiros atuais (o avatar do outro mudou de lugar com as mudanças de temporização e a
perseguição na geração 5 ainda não é confiável); **Black e Black 2** (os saves estão fora de um Centro Pokémon: Black no Battle Subway, Black 2 na rua; precisam ser deixados diante da atendente da Union Room); batalha da geração 5 (abaixo).
**Defeitos achados e corrigidos nesta rodada:** (1) laço ocioso do `remote_loop` derrubava a conexão (acima); (2) `dslink_set_path` truncava em silêncio caminhos acima de 107 bytes: duas sessões com caminhos diferentes e o mesmo começo viravam o
mesmo socket (agora recusa com aviso "caminho do ponto de encontro longo demais"; `dslink_test` 48 verificações, 0 falhas, e os mutantes `dslink-caminho-108` e `dslink-caminho-truncado` são pegos). **Ferramentas de depuração novas no modo remoto:**
`regs` (r0 a r14, pc e cpsr dos dois núcleos) e `dump CPU ENDEREÇO TAMANHO ARQUIVO`; `info` mostra o `POWCNT1`.

**Pendência aberta (19/11/2026), geração 5 (White↔White 2):** o fluxo chega longe e **para na arena**: Battle, "Battles for two",
tela de regras (Battle Format, Battle Rules, Wonder Launcher, Confirm), o outro lado aceita ("Will you accept a Single Battle with no restrictions?"), os dois entram na arena da Union Room e ficam ali, com a tela de baixo em
listras azuis, **sem resposta a A nem a toque**, por mais de 3.000 quadros. O que se mediu: o link está vivo (cerca de 120 ciclos MP por segundo, com CMD de 492 e de 34 bytes, respostas de 122 e de 30 e ACK; **nenhum
quadro perdido**, nenhum CMD repetido descartado, o pai recebe a resposta do filho dentro de T = 590 µs em todos os ciclos); o ARM9 está no laço ocioso de sempre; trocar quem inicia (e então quem é o pai) dá o mesmo
resultado; o aspecto de A mostrar o adversário com a aparência do próprio treinador é a diferença BW1 contra B2W2 do jogo, não do link. Hipóteses a investigar: (1) o jogo espera algo que o chip ou a BIOS ainda não dão (por
exemplo uma interrupção, o `VCOUNT` sincronizado pelo beacon, que não está feito, ou o relógio de microssegundos sincronizado entre os dois), (2) um defeito gráfico/3D da tela de baixo dessa cena que esconde a interface, (3) um
protocolo de MP do jogo que depende de um detalhe ainda não conferido contra o aparelho. **Medidas adicionais (19/11/2026):** os quadros de dados do MP (CMD de 492 bytes, resposta de 122) têm conteúdo diferente a cada ciclo (contadores): o protocolo do jogo está ativo, não parado; nas duas instâncias o ARM9 e o ARM7 ficam nos mesmos laços ociosos de sempre; os registradores de vídeo na parada mostram o motor A (em cima) com 3D no BG0 e o motor B (embaixo) com BG0, BG1, BG2 e objetos ligados mas **sem a interface carregada** (a tela de baixo mostra só listras), ou seja, o jogo habilitou a camada e espera algo antes de enviar os gráficos; `POKE_DS_TIMING=1` muda a linha do tempo e não permitiu comparar. **Medidas de 24/11/2026 na parada (White↔White 2, quadro 12400, `regs`/`dump` do modo remoto, desmontagem com o capstone).** O ARM9 está na **thread ociosa do NitroSDK** (`mcr p15,0,r0,c7,c0,4` num laço, estado de sistema, ARM): as threads do jogo estão todas bloqueadas esperando um evento por software; o ARM7 também está no `halt` (`swi 6`). Nada pendente no hardware: nenhum DMA ativo, FIFOs do IPC vazias, ROMCTRL ocioso, IME ligado, timers correndo; os IRQs pendentes (VBlank, fim de cartão, FIFO da geometria) estão mascarados pelo IE ou são os normais do fim do quadro. Do lado do Wi-Fi o IE do chip não cobre as flags pendentes. A lista de threads do SDK tem só a thread ociosa e uma thread de prioridade 17 terminada (estado 2); as demais estão em filas de espera que não localizei. Conclusão: a parada é uma **espera por evento de software (provavelmente um retorno assíncrono do ARM7/WM ou da camada de comunicação do jogo)**, não um defeito de DMA, cartão, 3D ou protocolo MP; descobrir qual evento exige as filas de espera do SDK ou o oráculo (F2.6).

**Diagnóstico de 24/11/2026 (arena da geração 5, ainda sem correção).** Reproduzido com um piloto determinístico (`scratchpad/nav/g5.py`, `run_g5.py`) em White×White 2 e **White×White (mesma versão): a parada é geral**, não vem de BW1×B2W2. *Descartado:* núcleo parado (o PC "fixo" do `regs` era artefato de amostragem: os quadros terminam sempre no VBlank); DMA, cartão e 3D; perda de quadros no ar (nenhum quadro perdido ou recusado, o pai registra a resposta do filho em 100% dos ciclos, ACK sem falha); fase relativa entre as janelas (B esperando 53, 117, 181 e 247 quadros; vídeo de B defasado em 97 linhas); interpretação "a linha seguinte tem o valor escrito" para a escrita em `VCOUNT` (a do melonDS; muda o tráfego, a arena continua parada). *Medido:* o jogo roda (a thread principal acorda a cada VBlank, o ARM9 executa ~140 mil instruções e atende ~280 IRQs de HBlank por quadro, as outras threads do SDK estão em espera), mas a imagem é idêntica pixel a pixel entre capturas. O tráfego MP é igual ao do melonDS no começo (mesmos quadros de 492/34 bytes do pai e 122/30 do filho), mas **no melonDS os quadros grandes de 492 bytes cessam depois de uns 300 quadros e no nosso motor continuam em um por quadro para sempre**. O primeiro halfword do corpo de cada quadro de dados é montado pelo WM do ARM7 (`0x02FE8840`: `OR #0x8000` se `[sb+0x1C] == 1`, com `sb` = estrutura do WM em `0x02247420`): no nosso motor o bit fica fixo em 1 nos dois lados; no melonDS fica em 0 quase sempre e sobe só em rajadas. `[sb+0x1C]` é posto em 1 em `0x02FE7D0C` quando `[sb+0xD8] <= 0x7F`, e esse valor sai da rotina de sincronismo de quadro do WM (`0x02FE7C0C`), que lê `W_US_COUNT`, `VCOUNT` e o halfword de WRAM `[0x0380FFF0]`; este último é gravado a cada quadro em `0x02FE7FA4` com `(2·µs − 127·VCOUNT) >> 7` (a defasagem entre o contador de µs e o vídeo, em passos de linha). No nosso motor `[sb+0xD8]` fica em 0x25 e no melonDS em ~0xB8E; no melonDS, `[sb+0xD0]` e `[sb+0xD4]` (duas leituras consecutivas) são iguais, no nosso não. A hipótese de trabalho é que o WM do ARM7 nunca sai do estado de sincronismo de quadro porque a relação entre o contador de µs e o vídeo no nosso chip difere da do aparelho. Falta confirmar. *Ferramentas* (só em builds `CFX=-DPOKE_TRACE` do `build_ds_win.sh`, sem custo no normal): comandos remotos `trace`, `step`, `dump` e `regs` ampliado; variáveis `POKE_AIR_LOG`, `POKE_WIFI_EV_*`, `POKE_WATCH`, `POKE_WATCH7`, `POKE_PCLOG`, `POKE_LINE_OFFSET`, `POKE_VCOUNT_SEM`. O **oráculo de duas instâncias** (`cenas/mref_ds_pair.cpp`, melonDS no mesmo processo, mesma interface remota, multijogador local nosso) conecta e faz o contato na Union Room, mas o contato é por rota manual (o avatar do outro cai em outro ponto) e eu não cheguei com ele à arena.

**Matriz de trocas da geração 5 (24/11/2026), Union Room, piloto automático (`scratchpad/nav/g5.py`, `run_g5trade_all.py`), conferida nos saves** (`save45.py compare ... --max 649`; sem `--max 649` a conferência não via as espécies acima de 493 e deu falsos "sem troca"). **Troca verificada nas duas direções** (o Pokémon de cada lado sai de um save e entra no outro, mesmo PID e espécie): White×White 2, White 2×White, Black×White, White×Black, White 2×Black, White 2×Black 2, Black 2×White 2, White×Black 2, Black 2×White, Black 2×Black. Com o Black iniciando contra White 2 ou Black 2 o contato não fecha (o outro avatar não fica no ponto esperado), mas as combinações são as mesmas das duas últimas linhas com o outro lado iniciando. **Mesma versão nos dois lados** (White×White, White 2×White 2, Black×Black, Black 2×Black 2): a oferta aparece e a troca roda, mas os dois saves são idênticos, então o save não prova nada. Três armadilhas do piloto, para quem for repetir: (1) o avatar do outro cai em pontos diferentes conforme o par, por isso o piloto varre colunas e espera a caixa "Talking to..."; (2) o primeiro Pokémon da lista fica em pontos diferentes por jogo e às vezes "não pode ser trocado" (no Black 2 é o primeiro; no White 2 o toque em `(107,33)` cai num assim), então a oferta tenta posições até o painel abrir e o SHOW aceitar; (3) a cor do painel muda com o Pokémon (roxo no Kyurem), então o detector do painel não pode depender de azul.

**Matriz de trocas da geração 4, família DPPt (24/11/2026), Union Room, piloto `scratchpad/nav/g4trade.py` (persegue o avatar por imagem; o menu de contato da DPPt já vem aberto: GREET, DRAW, BATTLE, TRADE, RECORDS, CANCEL; na sala de troca vale A, baixo, A e depois A repetido, porque o "Communicating..." demora).** Verificada pelo save do Pearl, que grava ao fim da troca (o Diamond e o Platinum só gravam quando o jogador salva, então o save deles não muda): **Diamond↔Pearl nos dois papéis** (Pearl perde o Empoleon e recebe o Drifblim do Diamond, TID do Diamond), **Pearl↔Platinum nos dois papéis** (Pearl perde o Empoleon e recebe o Infernape do Platinum, TID do Platinum). **Platinum iniciando com Diamond:** conferido pela tela (a lista do Platinum passa a ter o Drifblim e a do Diamond o Infernape). Diamond iniciando com Platinum não fechou o contato, mas é o mesmo par. **Não cobertos:** a troca entre as famílias (DPPt×HGSS) e HGSS×HGSS fora do par HeartGold×SoulSilver de 19/11, porque o piloto da família HGSS não está escrito como gerador. As quedas do link ("Sem resposta do outro jogo" a cada 10 s) apareceram só quando rodei outra sessão em paralelo (a máquina disputando tempo real): com a máquina livre, a sessão Diamond×Pearl não derrubou o link nenhuma vez.

**Próximo passo recomendado:** descobrir por que o `[sb+0xD8]` fica em 0x25 no nosso motor (comparar com o melonDS a leitura de `W_US_COUNT` na mesma rotina, a relação µs/linha do vídeo e o momento da escrita em `VCOUNT`), e levar o oráculo à arena para comparar o tráfego depois dela.

**Rodada de 24/11/2026 (tarde): menu, teste do ar, desempenho e canal.**

- **F3.9, `HAS_LINK 1` (feito).** `machine.h` do DS liga o item **"Sem fio local"** do menu e a opção `link` do arquivo de configurações. A conexão sobe com o jogo quando a opção está ligada; `--link` e `--no-link` na linha de comando
  valem mais que o menu e o arquivo (`g_link_cli` em `main.c`: -1 segue o menu, 0 = `--no-link`, 1 = `--link`). `input_test`, `frontend_test`, `engine_test` e `dslink_test` passam (as quatro suítes do DS). **Não feito:** o `e2e-link`
  no Linux com o Diamond (a máquina desta rodada é Windows) e a página do manual do jogador sobre o item.
- **Teste de unidade do `wifi_ar.c` (feito).** `wifi_ar_tests()` no `engine_test` (18 verificações, dois lados de verdade em `socketpair` + `dslink`): a saída leva o quadro ao par com instante em tempo do link, comprimento,
  duração e a carga sem o cabeçalho de hardware; quadro vazio não sai; a entrada válida vai à fila de recepção (canal 14, 1 Mbit/s e preâmbulo longo também valem); canal 0 e 15, taxa 0 e 3, tipo inválido, preâmbulo 100, duração
  ou comprimento que não batem, vazio e grande demais são ignorados sem derrubar a conexão; MAC diferente é aceito e **MAC igual derruba**; sem conexão a saída some e o limite não restringe; o limite de lockstep (par + W) passa
  e bloqueia onde deve. **4 mutantes novos** (`ar-canal-maximo`, `ar-sem-duracao`, `ar-mac-igual`, `ar-tipo-sem-limite`), todos pegos. Isto fecha a lacuna "o `wifi_ar.c` só é exercitado pelos testes reais" da F2.9.
- **F2.8, desempenho do par (medido).** Dois processos, sem janela, com e sem conexão (velocidade em múltiplos do tempo real do DS, 59,83 quadros/s; três trechos de 1.200 quadros cada, W = 2.048). Sem conexão = dois jogos
  rodando soltos ao mesmo tempo na máquina. **Com a conexão, em todos os pares medidos, o par fica acima da meta de 1,3x:** White×White 2 no mundo parado (3D) 3,74x sem conexão e **1,80x com**, e na Union Room (3D, os dois
  conversando) **2,03x**; HeartGold×SoulSilver no mundo parado 3,50x sem e **1,84x com**; Diamond×Pearl 4,13x sem e **1,75x com** (cena do título ao mundo; o piloto não confirmou o mundo carregado nesta medida). O custo do
  lockstep é então de ~50% da velocidade, como na F0.7. **Não medido:** a janela a 1x (a janela acrescenta o custo de desenho; com 1,75x de folga sem janela a meta se mantém por larga margem, mas a medida na janela fica
  pendente) e a cena de batalha (a batalha da geração 5 não passava da arena, mas era o piloto: ver a Correção de 25/11/2026 em F0; a da geração 4 não foi cronometrada).
- **Passo 6 da ficha (canal pelo rádio e firmware novo): feito.** `fw_init` (`cart.c`) passou a gravar o bloco de Wi-Fi do tipo 3 no leiaute do GBATEK: `[042h]` = `29h` (41 valores iniciais), `[0F7h]` = 2 índices de banda-base e
  `[043h]` = 2 índices de rádio por canal, cada um com 14 dados **sintéticos nossos e distintos por canal** (rádio: índice 6 com `40h + c` e índice 7 com `A0h + 3c`; banda-base: `1Eh`/`1Fh` com `30h + c` e `50h + c`), o resto do
  bloco `FFh`, `[162h]` = `1Ah` e o CRC refeito. `wifi_channel()` (`wifi.c`) deduz o canal: lê do firmware os índices de rádio e as 14 duplas e acha o canal cuja dupla bate com o que a WM gravou (`W_RF_DATA1`/`W_RF_DATA2`,
  comando 5); nenhuma bate = canal 0 (a máquina de transmissão anda, mas nada vai ao ar nem se ouve); sem tabelas de rádio no firmware (só de teste) vale 1. `channel_of()` do `wifi_mac.c` chama `wifi_channel()`. **A WM do White
  programa os canais 1, 7 e 13** (índice 6 com `40h`, `46h` e `4Ch`; índice 7 com `A0h`, `B2h` e `C4h`: confirmado no rastro de escritas), então as tabelas nossas são lidas e usadas como a ficha previa (risco R5 da ficha:
  nenhuma mudança de comportamento sem par). 18 verificações novas no `engine_test` (`wifi_canal_tests`: firmware e CRC, as 14 duplas, só um índice bate, índices de canais diferentes, dedução pelos registradores, canal 0
  sem ar e sem ouvir, canal 7 ouve só o 7, canal 13 transmite no 13) e **4 mutantes novos** (`canal-so-um-indice`, `canal-desconhecido-vale-1`, `canal-deslocamento-rf`, `canal-fixo`), todos pegos. Os testes antigos do chip
  passaram a programar o canal 1 antes (`prog_canal`), como a WM faria. Depois da mudança: **White→White 2 e Diamond→Pearl continuam trocando nos saves** (as janelas se enxergam, conversam e trocam).

**Matriz de trocas da geração 4 completa (24 e 25/11/2026), com o firmware novo (passo 6).** Pilotos em `scratchpad/nav`: `g4trade.py` (DPPt) e `g4hg.py` (família HGSS: o outro avatar anda pelo lado esquerdo da sala; o menu de contato abre sozinho como na DPPt; a sala de troca tem a mesma estrutura: A seleciona, depois SUMMARY, TRADE e CANCEL, então A, baixo, A; um A cedo demais cai no SUMMARY). **Os 20 pares ordenados entre jogos diferentes estão verificados:** todos os que envolvem HeartGold ou SoulSilver (HG×SS nos dois sentidos e cada um com Diamond, Pearl e Platinum nos dois sentidos: 16 pares) foram conferidos nos saves, com o Pokémon de cada lado saindo de um save e entrando no outro (os jogos que gravam sozinhos, HeartGold, SoulSilver e Pearl, passam a ter o Pokémon com o ID de treinador do parceiro); Diamond↔Pearl e Pearl↔Platinum nos dois papéis também. **Platinum e Diamond só gravam quando o jogador salva**, então Diamond×Platinum e Platinum×Diamond foram conferidos pela tela (a lista do Diamond passa a ter o Infernape do Platinum e a do Platinum o Drifblim do Diamond); o save do Diamond muda também por outros motivos (é o mesmo conjunto de mudanças com qualquer parceiro), então a diferença de save dele não prova a troca. **Detector do outro avatar:** o primeiro era "mediana dos pixels que não são piso" e se perdia com a faixa da parede e com o anel amarelo do ponto de entrada (que fica fixo no mundo depois que o jogador anda); passou a ser por componentes conexos do tamanho de um sprite (6 a 28 px de largura, 10 a 36 de altura, com pelo menos 3 pixels de contorno escuro, sem tocar a borda da tela), escolhendo o mais próximo. Os três pares DPPt iniciando contra o HeartGold, que antes estouravam o tempo, passaram a fechar. **Mesmo jogo nos dois lados:** nos pares com saves iguais o lado B passa a oferecer outro Pokémon (o 2º da lista na geração 4, outro ícone na 5), para a troca deixar rastro. No HeartGold×HeartGold o contato não fechou: a sala fecha para um dos lados e o outro avatar demora ~2.200 quadros para aparecer, o que parece vir do treinador idêntico nos dois saves (a Union Room não distingue); um jogador real usa saves diferentes.

**Rodada de 25/11/2026: matriz da geração 5 completa, paridade Black x White e novos descartes da arena.**

- **Geração 5, 16 de 16 pares de troca verificados nos saves, com o piloto final e o firmware com canal:** os 12 pares ordenados entre jogos diferentes (Black, White, Black 2 e White 2, incluindo o **Black iniciando** contra os outros três) e os 4 do mesmo jogo (o lado B oferece outro Pokémon que o A, para a troca deixar rastro: White 376 e 359, White 2 579 e 497, Black 381 e 639, Black 2 561 e 500). Geração 4: 25 de 25 (ver a matriz acima). Cada rodada leva uns 200 s por par; os testes passaram a rodar **em paralelo** (3 a 4 pares ao mesmo tempo na máquina de 8 núcleos, sem nenhuma queda de link), cada par com pasta e socket próprios.
- **Por que o Black parecia "demorar a ver o outro" (investigado a pedido, "paridade entre as versões").** (1) **A ROM não é a causa:** os cabeçalhos e os CRCs do cabeçalho e do logo dos 11 dumps estão corretos e o tamanho é compatível com o usado; o **ARM7 é idêntico (mesmo md5, 167.812 bytes) em Black, White, Black 2 e White 2**, então a biblioteca de Wi-Fi (WM) é a mesma e só o ARM9 (o jogo) difere. (2) **O motor é simétrico:** medindo o quadro em que cada lado entra na sala e o quadro em que passa a ver o outro, o primeiro a entrar vê o outro **110 quadros (Black x Black 2) ou 160 quadros (White x White 2) depois de o outro entrar**, e quem entra depois o vê em até 900 quadros (na prática, na hora); Black x White deu 650 a 1.210 quadros nos dois sentidos. A "demora" é a espera pelo outro entrar, igual nas duas versões. (3) **O que fazia o Black falhar era o save:** o `pokemon-black.sav` original foi regravado em 25/11 às 02:11 (o jogo foi aberto e salvo em testes manuais com duas janelas) com o personagem **virado para baixo** em vez de para a atendente, então o piloto apertava A para ninguém por 20.000 quadros. O piloto passou a virar para cima uma vez quando nada acontece (se a atendente está na casa de cima, só vira), e o Black entra no quadro 4.740 contra 4.490 do White. **Cuidado para quem for repetir:** jogar com os saves originais os muda; a posição inicial dos testes depende deles. O piloto também passou a esperar o outro avatar aparecer **parado** (por diferença de imagem, que funciona para qualquer cor de sprite) e a falar só quando o avatar está colado e não na diagonal (cada tentativa de falar custa ~1.000 quadros, tempo em que o outro avatar sai andando).
- **Arena da geração 5: novos descartes (White x White, trace).** (a) Vídeo defasado em 97 linhas **nos dois lados**: `[sb+0xD8]` do filho continua pequeno (0x65) e a flag `[sb+0x1C]` em 1, porque o vídeo e o contador de µs deslocam juntos; a arena segue parada. (b) **Flag forçada a 0** no filho (gancho `POKE_FORCE7="0224743C:1:0"`, só em `-DPOKE_TRACE`, que troca o valor de uma escrita de 32 bits do ARM7): a flag vai a 0, o bit 15 deixa de subir e a arena **continua parada**. **A hipótese do sincronismo de quadro (flag e bit 15) está descartada como causa.** Fatos novos: só o **filho** executa a rotina de sincronismo (`[sb+0xD8]` = 0x56, `D0` = `D4` = 0x9438 no controle; no pai os campos ficam em zero); as quatro suítes do DS passam depois do gancho (`engine_test` 788, `dslink_test` 48, `input_test` 351, `frontend_test` 199). **PXI (FIFO IPC) na parada, medido em White x White (`POKE_PXI_LOG`, só em `-DPOKE_TRACE`):** nos dois lados, no último quarto do tempo, **todas** as palavras do WM (tag 10) do ARM7 para o ARM9 são a mesma, `0x891F480A` (ponteiro `0x02247D20`, a área de indicação do WM), repetida 14.846 vezes no pai e 17.770 no filho: uma indicação de MP por ciclo (apiid 0x0E, `errcode` 0; estado 0x0B no pai e 0x0D no filho), sem nenhuma outra mensagem; no sentido oposto o ARM9 manda 2.900 a 5.800 pedidos em anel (`0x854C480A`, `0x854C880A`, ... a +0x100 de ponteiro). O buffer de recepção do pai (`0x022431A0`) mostra a resposta do filho com um primeiro halfword `0x8014` e o resto em zero, isto é, **respostas quase vazias**: o filho não está devolvendo dados de jogo. Isso desloca a suspeita do fluxo de indicações (que é normal) para o **conteúdo que o ARM9 do filho entrega ao WM** (`WM_SetMPData`) e a **recepção, pelo ARM9 do filho, do quadro grande do pai** (o buffer de recepção do filho traz os bytes do quadro 802.11 com o cabeçalho `BF 09 00`, isto é, o quadro chega). **O que falta:** achar o evento de software que a thread principal do jogo espera na arena (as filas de espera do SDK no ARM9) e quem deveria sinalizá-lo (uma indicação do WM do ARM7 ao ARM9 por PXI que o nosso chip nunca provoca). Candidatos: a indicação de fim de ciclo do MP no pai, o preenchimento do buffer de recepção do filho, e a transição de estado do WM depois do envio dos quadros grandes.

**F1, passo 13 da ficha, `VCOUNT` (feito, 19/11/2026).** Na Union Room e na batalha da geração 5 o ARM7 escreve em `VCOUNT` (57 a 140 escritas por rodada; **nenhum** jogo escreve sem par: as 27 capturas não mudam).
O motor passou a aceitar a escrita (ARM9 e ARM7, 9 bits, valor até 262; o resto é ignorado): no começo da linha seguinte a contagem passa a ser o valor escrito e segue dali (`vcount_next` em `nds.h`, `ev_line` em
`sys.c`, `vcount_write` em `mem.c`; `POKE_WIFI_LOG=1` registra cada escrita). **Ambiguidade [H]:** a ficha diz só "vale no começo da linha seguinte"; as escritas observadas são sempre iguais à linha atual (203 em 203, 208
em 208), o que torna as duas leituras ("a linha seguinte repete o valor escrito" e "a contagem segue do valor escrito") diferentes só para um valor distinto do atual; escolhi a segunda (escrever o valor atual não muda nada), a
conferir no oráculo (P9). `engine_test`: 5 verificações novas, **748 no total, 0 falhas**. A batalha da geração 5 **continua parando na arena** com o `VCOUNT` implementado (as escritas são no-ops), então a causa é outra.

**F2.2, gerações e guarda do Makefile (feita).** `systems/nds/system.mk`: `SYS_GEN := nds4` (sem comentário na linha), `SYS_OWN_LINK := 1`, `SYS_LINK_WINDOW := 2048u`, `dslink_test` em `SYS_TESTS`; `Makefile`: a linha
das fontes comuns não inclui `link.c` nem `main_single.c` quando `SYS_OWN_LINK` está definido, `LINK_GEN` do `game.conf` vale mais que o `SYS_GEN` (`GAME_GEN_VAL`), e a regra do `dslink_test`; `game.conf` de
Black, White, Black 2 e White 2: `LINK_GEN=nds5`. **Prova de isolamento: `make -n -B GAME=<Jogo> build` e `test-sys` dos 11 jogos de GB, GBC e GBA ficaram IDÊNTICOS antes e depois** (e o `git status` do `link.c`,
`link.h` e `link_test.c` continua limpo). No DS só mudou o esperado: `game.h` ganha `GAME_GEN "nds4"` (Diamond) e `"nds5"` (Black) e `GAME_LINK_WINDOW 2048u`, e o alvo do `dslink_test` aparece; as fontes do DS não
ganharam `link.c` nem `main_single.c`. `HAS_LINK` continua 0 em `machine.h`. **Regressão: `make test SYS=nds` passa nas quatro suítes (`input_test`, `frontend_test`, `engine_test`, `dslink_test`)**, com as mudanças
da F0 (log do Wi-Fi, relógio emulado, `--dump`, ganchos de medida) e da F2. Não rodei ainda: a mutação, as 60 capturas, o `make test` dos outros sistemas, a rodada no Linux.

**F0.1, oráculo (parcial).** O núcleo do melonDS no commit `906e9eb` compilou fora do clone, em `ROM-Capsule-refs/melon-build` (CMake e Ninja, sem Qt, OpenGL nem JIT; MinGW-w64):
`libcore.a` (2,1 MB) e `libteakra.a`. Script: `ds-wifi/build_oracle_win.sh` (`nucleo` e `exec`). O executor `mref_ds` (o `cenas/mref_ds_spu.cpp`, código nosso) compilou contra ele e **o oráculo
está validado**: HeartGold com o save do usuário em cópia, quadro 1799 (a abertura): **0,00% de pixels diferentes** entre o nosso motor com `POKE_DS_TIMING=1` e o melonDS (sem a temporização
o desvio é de 31% no mesmo quadro, e 7,5% com o melhor deslocamento, que passa do limite de 60 quadros; é o boot adiantado já documentado). **Consequência:** as comparações de imagem com o
melonDS usam `POKE_DS_TIMING=1`. **Falta** a linha de base completa (as 27 capturas de DS contra `resultados-fuzz.txt`).

**F0.3, relógio emulado (feito).** `POKE_CLOCK_EMU=1` (só sem janela): o RTC do DS passa a ser a base mais o tempo emulado (`n->now / ARM9_HZ`), e o `--clock` vale a partir do
instante 0. Duas execuções do HeartGold (3.600 quadros, `--clock 2026-11-18T12:00`) deram capturas idênticas. `engine_test` do DS: **567 verificações, todas passaram**, incluindo duas
novas do relógio emulado; mutante `ds-relogio-emulado` acrescentado em `systems/nds/mutations.py` (a mutação ainda **não foi rodada**). O padrão (sem a variável) não mudou.
Armadilha do ambiente: com `TMPDIR` num caminho do MSYS (`/c/Users/...`) o `engine_test` sai com código 2 em `mkdtemp`; use `TMPDIR=C:/Users/...`.

**F0.5, inventário (HeartGold, save do usuário em cópia; só ele tem save).** `POKE_WIFI_LOG=1` (log no `wifi.c`, `bios.c` e `mem.c`, inerte sem a variável). 5.000 quadros apertando Start e A
até entrar no jogo (o personagem para diante de um Centro Pokémon, o menu aberto):

- O jogo **usa o Wi-Fi**: religou o chip 60 vezes (`W_POWERSTATE`, `0x03C`, 60 leituras e 60 escritas), escreveu na banda base 2.253 vezes (`0x158`/`0x15A`) e no rádio 280 vezes
  (`0x17C`/`0x17E`), e leu o registrador `0x19C` 240.000 vezes (uma espera; o que ele é fica para a ficha da F1).
- **`VCOUNT`: 0 escritas** (ARM9 e ARM7) neste trecho. Não há SWI de Wi-Fi: o ARM7 chamou `WaitByLoop` (SWI 03) 17.915 vezes, `Halt` (06) 46.366 vezes, `CpuSet` (0B) uma vez,
  `GetCRC16` (0E) duas e os de som (1B, 1C) 166.060 vezes cada; o ARM9 só `WaitByLoop` (03) 60 vezes e `CpuSet` (0B) uma.
- Registradores tocados: ~90, entre eles `W_MODE_RST` (`0x004`), `W_MODE_WEP` (`0x006`, 15 escritas: o jogo configura o modo WEP), `W_IF`/`W_IE` (`0x010`/`0x012`, máscaras `E0BF` e `E0FF`),
  a faixa dos endereços e filtros (`0x018` a `0x074`), os de transmissão e recepção (`0x0AC` a `0x0DA`), e a calibração (`0x120` a `0x150`, com valores de teste `5A5A`/`A5A5`).
- **Ainda falta** (F0.5 completa): a Union Room e o Colosseum (o jogo ainda não tentou transmitir quadro nenhum), os outros oito jogos (sem save) e o log dos quadros que a biblioteca tenta mandar.

**F0.4, porteira de semelhança (feita).** `docs/analise-referencias-2026-10-18/independencia/similaridade.py` (janelas de 25 tokens, comentários fora, identificadores e cadeias
normalizados, **valores numéricos mantidos**, corrida longa a partir de 60 tokens). Calibrada contra o achado conhecido: `gpu3d.c` contra os arquivos 3D do melonDS dá **4,8%** em
11 corridas (o aviso da seção 11 diz 3,9% e "dez faixas", com parâmetros que não ficaram registrados; os dois são de um dígito). Com os números todos normalizados a ferramenta dava
falsos positivos (14% no esboço do `wifi.c`, por tabelas de constantes), por isso os valores ficam. Contra os 540 fontes do núcleo do melonDS: `bios.c`, `cart.c`, `cpu.c`, `mem.c`,
`spu.c`, `wifi.c` e `link_ensaio.c` **0,0%**; `sys.c` 0,9% (linhas 443 a 446: o CRC16 padrão, constantes públicas do algoritmo); **`ppu.c` 1,0%: linhas 315 a 324**, a função `composite`
(mistura das camadas 2D e 3D) tem 95 tokens iguais a um trecho do melonDS. **Achado para revisão humana:** o aviso da seção 11 do `THIRD-PARTY-NOTICES.md` diz que, fora o `gpu3d.c`, o DS
só tem coincidências estruturais; este trecho pode ser uma tradução (a análise de outubro cita o patch DS-24, que mexe nessa mistura) ou uma convergência natural das flags do hardware.
Não foi alterado nada; a decisão (reescrever, declarar ou manter) é do usuário.

**F0.10, verificador de saves (geração 4 feita e conferida; geração 5 não).** `docs/analise-referencias-2026-10-18/cenas/save45.py` (`blocks`, `list`, `compare`). Escrito a partir de
documentação pública e **conferido num save real**: no do HeartGold do usuário (cópia), as somas dos quatro blocos fecham (**CRC16-CCITT, valor inicial 0xFFFF, sobre o bloco sem o
rodapé de 16 bytes**), o espelho atual é o de contador maior (o de 0x40000, contador 0x33B contra 0x33A), e os Pokémon são achados por validade (soma própria de cada registro): o grupo
tem **6 Pokémon** (níveis de 53 a 100; o nível decifrado dos 100 bytes de batalha é plausível) e há mais de 380 nas caixas. O jogo também guarda um Pokémon fora do grupo no bloco geral
(provavelmente a creche). Rodapés falsos de áreas extras aparecem em `blocks` como "SOMA NÃO BATE" e não afetam a escolha do espelho. **Falta** (condições do plano): conferir a lista contra
a tela do jogo (o grupo e uma caixa) e em mais de um jogo, e a geração 5 (a estrutura dos saves é outra; o registro de 136 bytes é o mesmo e o varredor por validade vale, mas não há save para validar).
**Consequência para a F3:** o save do usuário tem 6 Pokémon, então serve para a Union Room, e um grupo com PIDs distintos permite provar uma troca entre duas cópias dele (a cópia A manda o
Pokémon 1 e recebe o 2 da cópia B, que recebe o 1: cada cópia fica com um PID repetido).

**F2.8 na cena de batalha da geração 5 (medido em 25/11/2026, sem janela, com conexão, W = 2.048, três a cinco trechos de 600 quadros): White×White 2 na arena (mapa 3D, antes das posições) 1,07x e no menu de luta 0,99x a 1,01x do tempo real. Está ABAIXO da meta de 1,3x** (a mesma dupla ficou em 1,80x no mundo parado e 2,03x na Union Room): a cena de batalha é a mais pesada medida e o custo do lockstep (~50% da velocidade) a deixa em ~1x. Com a janela (desenho e vsync) é de se esperar queda de quadros em batalha na máquina de teste; não medido na janela. Se for preciso ganhar velocidade: janela W maior ou adaptativa enquanto o ar está livre (F7.1) ou otimizar o 3D por software; ambos exigem decisão (fidelidade do MP × velocidade).

**Correção de 25/11/2026 (tarde): a batalha da geração 5 funciona; a "parada na arena" era o piloto de teste.** O que se chamava de arena parada é o mapa jogável do Colosseum: o piloto automático parava de apertar botões ao detectar a arquibancada (`g5.arena`) e o jogo esperava os jogadores. Provas: o X abre o menu do jogo e o A abre o resumo de um Pokémon (a imagem "100% estática" era só ninguém se mexer); os avatares andam e cada tela mostra o movimento do outro (a posição trafega pelo link); falando com o juiz aparece "Please take your designated position and start the battle."; com os dois nas marcas do campo (a partir da fileira do juiz: três linhas abaixo e três colunas para fora, A à esquerda e B à direita) aparece "Please wait a moment... Press the B Button to cancel." e a tela de escolha dos Pokémon (NOT ENTERED, CONFIRM); com os Pokémon tocados e CONFIRM, **os dois lados chegam ao menu FIGHT**. Em seguida o turno é trocado (texto, golpe e PP iguais nas duas telas), a batalha termina de forma natural (WIN/LOSE espelhado e "The Battle Video has been saved") ou por desistência (RUN, YES), e os dois voltam à arena. Piloto: `scratchpad/nav/run_g5bat_all.py` (um par por vez; `run_g5bat_par.sh` para vários em paralelo). **Resultado (piloto, 25/11/2026): 16 dos 16 pares ordenados** (os 12 entre jogos diferentes e os 4 do mesmo jogo). O Black contra si mesmo falhou nas duas primeiras tentativas; a explicação "mesmo treinador nos dois lados" que constava aqui estava errada (ver a correção da noite, logo abaixo). Tudo o que este plano registrou de 19/11 a 25/11 como causa da parada (sincronismo de quadro do WM, bit 15 do cabeçalho, `[sb+0xD8]`, `VCOUNT`, fase do vídeo, quadros grandes de 492 bytes, indicações MP repetidas) **nunca foi um defeito observável**: o tráfego que parecia parado é o jogo esperando a entrada dos jogadores (três sincronizações entre os jogos e depois quadros vazios). Lição: antes de depurar uma parada, conferir se o jogo responde a entradas e ler o que a cena pede; um detector de cena que dá "sucesso" no piloto pode esconder uma etapa que ainda exige ação. As seções acima ficam como registro histórico.

**Correção de 25/11/2026 (noite): o Black contra si mesmo não tem defeito do link; a instabilidade era a perseguição de imagem do piloto.** O usuário passou um save de Black de outro treinador (veio como savestate `.dst` do DeSmuME, não como save com bytes extras: cabeçalho `DeSmuME SState`, zlib a partir do byte 32; o save de bateria de 512 KiB está na seção de versão 61, a partir do deslocamento 0x907eb1 do fluxo descomprimido, e foi conferido por 50 Pokémon com soma válida e pelo jogo, que o carrega) e pediu o teste só com ele. **Resultado do piloto, Black×Black, troca:** save novo nos dois lados 7 de 7 (relógios 12:00 a 12:06); save antigo nos dois lados 5 de 7 pela perseguição de imagem (falhou em 12:00 e 12:05) e 7 de 7 quando as duas falhas rodam com a varredura de colunas (`G5VARRE=1`); um save de cada lado (os dois sentidos) 4 de 4. **Batalha:** save novo 2 de 2 completas; save antigo chegou à arena e ao FIGHT em 12:01 a 12:04 e em 12:00 (esta com a varredura). O item `turno` do piloto deu falso com o save antigo porque o time dele (Pokémon fortes e iguais nos dois lados) encerra a luta por KO: a imagem mostra o placar, "The Battle Video has been saved." e a volta à arena, ou seja, o fim da batalha foi exercitado; o critério "voltou ao menu de luta" é que não vale nesse caso. **O que foi descartado:** (1) "mesmo treinador": o save novo também é o mesmo treinador nos dois lados e passa; (2) a oscilação do outro avatar medida em 300 em 300 quadros: com fotos a cada 4 quadros o avatar está sempre na tela, e as "ausências" são falsos negativos do detector `g5.outro2` (aparecem também no White×White); não é defeito gráfico do motor. **Lições de método:** (a) com `--clock` fixo e entradas reativas ao que a tela mostra, cada combinação de saves é determinística: repetir a mesma combinação (as quatro execuções em paralelo de cada rodada) não é amostra nova, e o "falhou 6 de 8" desta frente era em boa parte o mesmo cenário repetido; para amostras independentes, variar o minuto de `--clock` (variável `CLOCK` do `live.py`); (b) antes de tratar uma medida como defeito do motor, olhar a imagem em que ela dá falso; (c) um `.dst` do DeSmuME é um savestate, não um save. **Causas encontradas no piloto e corrigidas (mesma noite):** (1) em 12:00 o outro avatar ficava a duas casas, escondido pelas máscaras do próprio sprite, o piloto o tratava como "colado em nós", tentava falar nas quatro direções e, ao falhar, zerava a última posição vista e se afastava (além disso, só descia quando o outro estava a mais de 60 px abaixo; o limiar passou a 30 px); a correção anda mais uma casa na direção em que o avatar foi visto e tenta de novo; (2) em 12:05 o detector tomou a **marca verde de entrada** da Union Room por "o outro avatar" (100% de pixels verde-limão e 227 a 235 px de área, contra 0% e 46 a 139 px nos avatares reais) e o piloto andou até ela, o que leva a sair da sala; os dois detectores (`outro` e `outro2`) passaram a excluir esse verde e o anel em volta. **Resultado depois das correções, sem a varredura de colunas:** os três cenários que falhavam (trocas de 12:00 e 12:05, batalha de 12:00) passam; regressão ampla com o Black iniciando e relógios de 12:00 a 12:06: **19 de 19 trocas** (Black×Black com o save antigo em 7 relógios e com o novo em 3, Black×White, Black×Black 2 e Black×White 2 em 3 cada) e **9 de 9 batalhas** com arena e FIGHT nos dois lados (Black×Black em 3 relógios; Black×White, Black×Black 2 e Black×White 2 em 2), zero erros. O `turno` falso do Black×White e de parte do Black×Black é o fim da luta por KO já descrito, igual ao das rodadas anteriores. **Impacto para o usuário:** nenhum defeito do produto; dois jogadores do mesmo jogo, com o mesmo treinador ou não, trocam e batalham. O piloto de teste fica fora do repositório (`scratchpad/nav/g5.py`).

**Correção de 26/11/2026: o "1,0x" da F2.8 na batalha da geração 5 foi medido com a máquina carregada; o desempenho limpo é 1,5x a 1,7x.** Medida com o executável de produção, um par White×White 2, W = 2.048, sem janela, só o par rodando (`scratchpad/nav/medir_cpu.py`): **arena 1,66x e menu de luta 1,54x** (CPU por processo: cerca de 52% em modo usuário e 38% em modo núcleo), acima da meta de 1,3x. As medidas de 24 e 25/11 (1,0x) coincidiram com carga de fundo na máquina (a carga total chegou a 37% a 82% com só um par rodando): só valem comparações feitas no mesmo lote. **Onde o tempo vai:** cada processo usa de 85% a 94% de um núcleo, dos quais cerca de 35% são chamadas de sistema do lockstep (a cada W/2 um envio; a cada mensagem uma leitura e outra que volta vazia; esperas por `WSAPoll`), o que o contador `POKE_LINKSTAT` confirma (em W = 2.048, cerca de 24 milhões de envios e 40 milhões de leituras por processo no percurso). **Janela W, lote medido junto (arena / luta):** 2.048: 1,48x / 1,53x; 4.096: 1,88x / 1,83x; 8.192: 2,15x / 1,95x; 16.384: 2,40x / 2,29x; o tempo de núcleo cai de 33-43% para 14-17% e os envios caem na proporção de 1/W. **Limite de W:** o invariante da seção do lockstep exige que todo evento do rádio dure pelo menos 2W; o quadro real mais curto é o ACK de 14 bytes (152 µs, cerca de 10.190 ciclos do ARM9), o que limita W a cerca de 5.000 ciclos, e 3.072 é o maior valor que vale até para um quadro teórico de 1 byte (preâmbulo curto de 96 µs); com 8.192 ou 16.384 um quadro curto pode chegar depois de o receptor já ter passado do instante dele, e o resultado deixaria de ser reprodutível. **Decisão:** W continua 2.048 (meta atendida, nenhuma regressão a verificar); W = 4.096 é a opção de folga (cerca de +20% de velocidade) e pediria refazer as matrizes de troca e de batalha das gerações 4 e 5. **Armadilha de medida:** o `build_ds_win.sh` só recompila o que mudou e reaproveita a pasta de objetos `build/dsobj/<Jogo>-x`; um build `CFX=-DPOKE_LINKSTAT` depois de um `CFX=-DPOKE_TRACE` ficou com 27 objetos do `POKE_TRACE` (0,1x a 0,7x): apagar a pasta `-x` antes de trocar de definição e conferir a velocidade com `scratchpad/nav/vel.py` (produção e build limpo: 1,69x a 0,94x nos mesmos trechos de inicialização). A janela com vídeo, som e vsync segue sem medida.

**Fechamento das pendências até a F4 (26/11/2026).** **Feito:** (1) **F2.7:** os pilotos de dois processos reais foram para o repositório (`docs/analise-referencias-2026-10-18/cenas/ds-pilotos/`, com `par_ds.sh`, `dspaths.py` e README; caminhos por variável de ambiente); a cópia versionada refez a troca Black×White por bytes. (2) **F3.7 e F4.7:** as matrizes com `POKE_DS_TIMING=1`: geração 5, 16 de 16 trocas conferidas por bytes; geração 4, 25 de 25 rodadas, 16 conferidas por bytes e as 9 que envolvem o Platinum sem conferência por bytes (o Platinum não grava o save dentro da janela de teste, **igual à rodada sem temporização: nenhuma regressão**). **Controle negativo:** Diamond e Black com os pontos de encontro padrão nunca se conectam (cada um "aguarda outro jogo da mesma geração" e, em 10 s, "segue sozinho"); forçados ao mesmo ponto (`--link-sock`) se conectam no nível do link (`link=2`), como o plano previa; que "o jogo não se acha" não foi conferido no nível do jogo. (3) **F2.9, F3.10 e F4.8:** 23 defeitos novos (lockstep, ar e infravermelho) pegos, com dois testes novos para as lacunas que escaparam (`BYE` e base do tempo do quadro do ar); ASan e UBSan (clang 20) limpos no `dslink_test` e no `engine_test`; porteira de semelhança com 0,0% de corridas longas em `cart.c`, `dslink.c`, `wifi_ar.c` e `wifi_ar.h` (o `nds.h` mostra 10,6% em listas de constantes do hardware que já existiam, fora das linhas novas); `jogos.md` e `testes-e-verificacao.md` atualizados. (4) **"Duas rodadas iguais":** a mesma troca por infravermelho rodada duas vezes deu os saves dos dois lados idênticos byte a byte. **Continua aberto:** F3.4 pela `--dump` (grupo e HP finais lidos da memória; os pilotos conferem pela imagem); comparação com o melonDS (F2.6, F3.6, F4.6); o relatório da F0.5 (inventário do Wi-Fi); F0.8 (Poké Transfer, adiado a pedido do usuário); programas sintéticos P1 a P9 e `cmpwifi.py` (F0.2 e F1.1; o chip foi validado por testes de unidade e pelos jogos); `e2e-link` no Linux (há WSL Ubuntu com gcc e make; o Xephyr não foi conferido); vazamentos (LeakSanitizer) nesta rodada; F2.8 com janela. O infravermelho da geração 5 tem plano próprio: `plano-infravermelho-gen5-2026-11-26.md`. **F0.6, efeito do MAC (medido em 26/11/2026):** o perfil só muda o último byte do MAC (e o nome do arquivo do save); cada um dos nove jogos do DS, com a mesma cópia do save e `POKE_CLOCK_EMU=1`, foi aberto duas vezes com o mesmo MAC (controle: telas **idênticas** nos três quadros, 1.500, 3.000 e 4.400) e uma vez com outro MAC: **as telas mudam** nas fases de introdução e do título em todos os nove, ou seja, o MAC não é neutro (provavelmente semeia a aleatoriedade e as animações do jogo), mas o save abre e continua com qualquer um dos MACs (todas as trocas e batalhas dos testes usam dois MACs diferentes e funcionam), o que basta para a decisão D2 (um MAC por perfil).

**Fechamento final da etapa (26/11/2026, fim da tarde).** O que ficou aberto no bloco acima e foi feito depois, com as ferramentas em `cenas/ds-pilotos/`:

- **Vazamentos (LeakSanitizer):** `dslink_test` e `engine_test` passam sem relatório no WSL Ubuntu (gcc 13: ASan, UBSan e LSan ligados; comando em `docs/testes-e-verificacao.md`). O LSan achou 1,5 MB de 3D sem liberação **no próprio teste** (o `reset()` deixava o 3D alocado no fim e o `chip_up_n` zerava `G` com o 3D alocado), corrigido; o motor libera tudo em `nds_free`.
- **F0.5, inventário do Wi-Fi nos nove jogos** (`f05_inventario.py` sobre o `POKE_WIFI_LOG=1` de uma troca de cada jogo, Union Room ou C-Gear): **nenhum registrador do chip é tocado fora da tabela da ficha** (188 registradores; os jogos tocam de 90, o Diamond que só chegou a procurar, a 129); **não há SWI de Wi-Fi** em nenhum (o ARM9 só usa `WaitByLoop` 03 e `CpuSet` 0B; o ARM7, 03, `Halt` 06, 0B, `GetCRC16` 0E e os do som 1B e 1C); **`VCOUNT`: o ARM9 nunca escreve e o ARM7 escreve de 14 (Platinum) a 268 vezes (Black 2)**, escrita que o nosso motor ainda ignora e que não impediu nenhuma troca nem batalha; `W_MODE_WEP` recebe os mesmos valores de teste nos nove (`003F`, `001A`, `0025`, `0034`...) e `W_IE` as máscaras `E0BF`, `E0FF` e `703F`; `W_TXREQ_SET` e `W_RXCNT` mostram o uso real do ar (de dezenas de escritas no Diamond a dezenas de milhares nas salas de espera de Pearl, HeartGold, SoulSilver, Black e Black 2).
- **F3.4, o HP lido da memória** (`hp_dump.py`, batalha por IR Black 2 × White 2, nível 50, a `dump` do modo remoto): antes do golpe o par (HP, HP máximo) de cada Pokémon da frente aparece em duas estruturas de cada memória; depois do primeiro turno **a memória de A e a de B mostram o mesmo HP nas mesmas estruturas** (Emboar 171 → 117 nas duas memórias, 2 estruturas em cada; em outra rodada manual, 171 → 50 e 152 → 78, também iguais nas duas), e **duas rodadas iguais dão os mesmos pares**. O que **não** foi feito: jogar a batalha até o último nocaute lendo o grupo no fim (o grupo da Flash não muda numa batalha de nível ajustado).
- **Infravermelho completo:** troca por bytes **16 de 16** (o Black 2 × Black 2 fechou com o grupo novo do usuário), Feeling Check até o Results nos 16 pares (nota e Rank iguais), Entralink funcionando ao ar livre (os dois entram, "... warped to the Entralink!") e o Xtransceiver abrindo nos dois lados mas **sem achar o par** em 70 s emulados mesmo com os dois registrados como amigos pelo Friend Code (sem oráculo para dizer se é o jogo ou o nosso rádio; fica registrado como aberto). Detalhes em `plano-infravermelho-gen5-2026-11-26.md`.
- **Segundo dedo no frontend** (botão direito do mouse; o jogo lê o ponto médio, como na tela resistiva): `pen_point` em `main.c`, 19 verificações novas no `input_test` (370), 14 mutantes pegos.
- **Velocidade com janela (F2.8, medida e corrigida em 26/11/2026; janelas de verdade, vsync ligado, som mudo, monitor de 144 Hz, escala 2, 3.000 quadros do título ao mundo com o mesmo roteiro de botões, o White com a cópia do save do perfil 2):** Black sozinho, sem link: **59,89 quadros/s (1,00x), o motor alcança 2,2x e nenhuma falta de som**. Black × White com link, **antes**: **57,5 a 59,75 quadros/s (típico 58,3, ou 0,97x) e de 39 a 476 faltas de som em 51 s** (7 rodadas). **Para onde ia o tempo** (build com `-DPOKE_LINKSTAT`, contadores no laço da janela, ms por quadro de 16,7 ms): Black 11,0 emulando (contra 7,6 sozinho: o sincronismo custa ~3,4 ms em ~1.070 envios e ~1.970 leituras por quadro), 3,7 esperando o par, 0,36 desenhando e 1,5 esperando o ritmo; White 9,9 + 6,2 + 0,34 + 0,26. Cada espera pelo par (146 a 241 por quadro) custava cerca de **25 µs, a latência de acordar de um `WSAPoll` bloqueado**; com a emulação e a espera somando perto do orçamento do quadro, sobravam ~0 ms de folga e cerca de um terço dos quadros estourava os 16,7 ms (o som, que é o relógio de cada janela, secava). O som real mudo versus o driver dummy não explica nada (o dummy faz o ritmo cair para ~42 quadros/s por outro motivo, e não representa o uso). **Correção:** `dslink_wait` gira até **50 µs lendo o socket sem bloquear** antes de bloquear no `poll` (`DS_SPIN_US`; desligada com uma CPU só). Só muda *quando* o jogo espera, nunca o corte das fatias: duas rodadas da troca por IR deram os saves dos dois lados idênticos byte a byte. **Depois: 59,3 a 59,9 quadros/s (de 98,9% a 99,8% do tempo real) e de 1 a 115 faltas de som** (13 rodadas, com o executável de produção também); as rodadas caem em dois grupos (≈59,4 quadros/s com ~100 faltas, ou ≈59,85 com ~10), qualquer que seja o executável, o que era uma fase fixa entre as duas janelas sorteada na largada: a do VCOUNT no tempo da ligação (achada e corrigida em 28/11/2026, ver o bloco do canal compartilhado). Sem custo de CPU: 79% e 73% de um núcleo sem a espera ativa, 74% e 74% com ela. **Outros pares (27/11/2026, perfis diferentes: com o mesmo perfil o endereço MAC é igual e o link derruba a conexão com o aviso "O outro jogo tem o mesmo endereço (o mesmo perfil)", o que só aparece quando o rádio liga):** HeartGold × SoulSilver dentro da Union Room (9.000 quadros, ~1.000 envios por quadro; o SoulSilver com `--perfil 2` e a cópia do save chamada `NOME-perfil2.sav`), espera ativa desligada (`POKE_LINK_SPIN=0`, só em build de ensaio) contra ligada: **49,9 e 54,2 quadros/s com 3.473 a 4.912 faltas de som, contra 57,5 e 59,2 com 405 a 1.036** (a geração 4 com o rádio ativo é mais pesada, 10 a 14 ms de emulação por quadro; a correção ajuda mas não chega ao tempo real); Black 2 (perfil 2) × White 2 (perfil 1), 6.000 quadros: **57,5 contra 58,7 quadros/s e 349–385 contra 251–266 faltas**. Com o rádio desligado (HeartGold × SoulSilver no mundo, ~0,13 envio por quadro) a geração 4 não tem o problema (59,8 quadros/s com ou sem a espera ativa). Ressalvas: o Black × White é uma cena só (o quadro 3.000 não foi conferido por imagem), sem batalha na janela, uma máquina só, e os outros pares têm duas rodadas por configuração; o ramo Linux da espera ativa passa no `dslink_test` (ASan, UBSan e LSan no WSL), mas só o do Windows tem mutantes e medida de janela. O driver dummy (sem janela na tela) limita a ~45–49 quadros/s com ou sem link e não serve para essa medida. Primeira tentativa errada: com `--perfil 2` o arquivo do save é `NOME-perfil2.sav`, e o White abriu um save em branco por eu ter passado `b.sav`.

- **Canal do tempo por memória compartilhada (F2.8, 27/11/2026): feito e validado (commit `7c17e9d`).** *Por quê:* o sincronismo custava ~1.000 envios e ~2.000 leituras de socket por quadro (~3,4 ms) mais a latência de cada espera, e a espera ativa de 50 µs só encurtava a espera. *O quê:* depois do `HELLO` (bit 0 de `b` = sabe usar), quem abriu o ponto de encontro cria uma página de 192 bytes (arquivo em `/dev/shm` no Linux, objeto de mapeamento com nome no Windows), oferece o nome por `DSLINK_SHM`, o outro abre e responde repetindo o nome; a partir daí cada lado publica o tempo (escrita atômica a cada W/4) e lê o do outro, sem chamada de sistema. O socket fica só para evento do aparelho, pausa e adeus, mais uma **campainha** (`TIME`) que acorda quem dorme (o que espera marca `want` e dorme no `poll`; quem publica e vê `want` toca uma vez). **A ordem entre evento e tempo** (o evento vai pelo socket, o tempo pela página) se mantém por contadores `nev`: quem lê o tempo só o adota depois de ler do socket as mensagens anunciadas; sem isso passaria do instante em que o evento precisa valer. Sem a página (par antigo, recusa, falha ao criar) tudo segue pelo socket. *O resultado da emulação não depende de QUANDO o tempo do par chega* (fatias inteiras): **a troca por IR Black × White deu os dois saves idênticos byte a byte aos da rodada com os executáveis antigos.** *Medida* (janelas de verdade, vsync, som mudo, o canal contra o socket com a mesma espera ativa, rodadas intercaladas): chamadas de sistema do sincronismo **-99,8%** (HeartGold × SoulSilver na Union Room: 14.901 envios contra 9,6 milhões em 9.000 quadros); emulação por quadro **-30% a -37%** (~9,9 para ~6,2 ms); Black × White **59,84 a 59,88 quadros/s com 0 a 10 faltas de som**; HeartGold × SoulSilver na Union Room **59,83 a 59,85 com 0 a 8** (com o socket e a espera ativa o mesmo conjunto ficou em 57,5 e 59,2 na primeira bateria, com a máquina mais ocupada, e em 59,82 a 59,84 com 5 a 14 faltas na segunda, intercalada com o canal; sem a espera ativa, 49,9 e 54,2); Black 2 × White 2 **59,85 com 0 a 13 faltas ou ~59,4 com ~120**, conforme a rodada (ver abaixo). Caso extremo: com os dois processos forçados no **mesmo núcleo lógico** a espera ativa de 50 µs derrubou a janela a 7,6 quadros/s (sem ela, 14,9; no socket com ela, 7,6): ela agora gira ~64 voltas só olhando a página e depois cede a CPU (`SwitchToThread`/`sched_yield`), e esse caso dá **35,9 quadros/s** (o original dava 14,9); em núcleos separados não mudou nada. *Validação:* `dslink_test` 100 (Windows) e 102 (Linux, ASan, UBSan e LSan, sem vazamento nem arquivo esquecido em `/dev/shm`), com as seções de par rodadas **nos dois caminhos** (socket e página) e testes novos da negociação, da ordem evento/tempo (com a página forjada para anunciar mensagem ainda não lida), da campainha com **dois fios**, da recusa e do par que some sem avisar; **14 mutantes novos** (`dslink-shm-*`), todos pegos, e um antigo (`dslink-publica-raro`) adaptado; `input_test` 370, `frontend_test` 199, `engine_test` 811. *Matrizes com os executáveis novos:* **batalha da geração 4 pelo Coliseu 25 de 25** (os 25 pares ordenados: 16 com os saves de sempre e 9 com o Diamond, que usaram uma cópia do save do Pearl no lado do Diamond porque o save atual do Diamond voltou do jogo à mão em outro lugar, "Started from Solaceon Town", e não está diante do balcão como o piloto precisa: isso valida o motor, o link e a ROM do Diamond, não o save atual dele); **troca por IR da geração 5 16 de 16**; **batalha da geração 5** (amostra de 4 pares: Black×White, White2×Black2, Black2×White, White×White2) chega à arena, ao menu FIGHT e à desistência nos 4 (o critério "turno" dá falso nos que têm o time forte do save: a luta acaba por KO, como já documentado). *Antes não explicado, agora corrigido:* no Black 2 × White 2, numa cena 3D pesada (quadros ~880 a 1.130 da partida, 12 a 13 ms de emulação por quadro) cerca de metade das rodadas esperava o par 4 a 7 ms por quadro (contra 2 a 3 nas outras) e a fila de som secava numa rajada (~120 faltas, uns 2 s). **Causa achada e corrigida em 28/11/2026 (o que era "não explicado"): a fase do vídeo entre as duas janelas.** A ligação marcava o instante zero no tempo local de cada lado no momento em que o `HELLO` era lido, ou seja, num ponto qualquer do quadro de vídeo; então o VCOUNT 0 das duas máquinas caía em instantes diferentes do tempo comum, uma diferença sorteada pela largada (medida: o resto da `base` da ligação pelo quadro de 1.120.380 ciclos era 817.920 nas duas janelas nas rodadas boas, e 647.424 ou 575.620 na janela A nas ruins, com a B sempre em 817.920). Com as fases iguais, o trabalho de fim de quadro das duas (desenhar, apresentar e esperar o som) acontece junto; com as fases diferentes, o fim de quadro de uma trava a outra em série (a outra só anda W à frente e dorme), e o par precisava de ~18 ms por quadro. Medida (Black 2 × White 2, janelas de verdade, vsync, som mudo, 1.500 quadros, trecho pesado, mesmo executável): **antes do alinhamento, num lote de 8 rodadas, 2 ficaram em 16,73 ms por quadro com 5 a 7 faltas de som (as duas em que a base da janela A caiu no mesmo ponto do quadro que a da B) e 6 em 17,85 a 18,08 ms com 201 a 221 faltas no trecho (a base da A fora do ponto)**; **depois, 8 de 8 rodadas em 16,72 a 16,73 ms com 1 a 8 faltas**, com as duas bases no mesmo ponto. Descartado pelo caminho: o tamanho de W (2.048 e 16.384 caem nos dois estados), a espera ativa (400 µs piora: ~18 ms e ~215 faltas), a campainha do canal compartilhado (16 campainhas perdidas em ~4.800 estouros de `poll` de uma janela; os estouros são esperas de verdade enquanto o par faz o fim de quadro, com o som dormindo) e o posicionamento nos núcleos. **Correção:** `DsLink.align` (quanto do quadro de vídeo já passou no tempo local de quem lê o `HELLO`; `wifi_ar.c`, `poll_aligned`) e `base = local_now - align`: o instante zero da ligação é o VCOUNT 0 mais recente de cada lado, e as duas janelas ficam com o LCD em fase. A conexão passa a ter, no começo, uma diferença de até um quadro entre os tempos das duas (o que está adiantado espera um instante). **Regressão com os executáveis de produção novos (29/11/2026, pilotos de dois processos, até 5 pares ao mesmo tempo, `--link`, `POKE_CLOCK_EMU=1`):** troca da geração 5 pela Union Room **15 de 16** na primeira passada: a que falhou, Black × Black com o relógio em 12:00, falhava **igual com o código anterior ao alinhamento, com o do HEAD `26676e0` e com o de 25/11 (`231e213`)**, e com o save do perfil 2 (o de 25/11) no lado B falhava em outro relógio (perfil 1 nos dois lados: 12:00 e 12:01; perfil 2 no lado B: 12:04), sempre com o link conectado e o menu da Union Room nunca abrindo. **Era o piloto do Black, e foi corrigido em 29/11/2026:** a perseguição pela imagem tomava a NPC de cabelo castanho da sala pelo outro jogador, perdia o jogador de verdade de perto (a máscara do próprio sprite o escondia), gastava ~1.000 quadros virando e apertando A para ninguém e passava direto (visto com as janelas abertas, `SHOW=1`). Agora segue o **anel ciano** do outro jogador (vermelho 0; o muro azul tem vermelho de 69 para cima e a NPC não tem anel), uma casa por vez (`g5.py`, `anel` e `persegue_anel`; 16 px por casa na horizontal e 17 na vertical): Black × Black **11 de 11** (12:00 a 12:06 com o perfil 1 nos dois lados; 12:00, 12:01, 12:03 e 12:04 com o perfil 2 no lado B) e o Black iniciando contra White, Black 2 e White 2, **6 de 6** (12:00 e 12:02); troca da geração 5 pelo infravermelho **16 de 16**; batalha da geração 5 **4 de 4** (arena, menu FIGHT e desistência; o critério "turno" dá falso em 2 pelo time forte do save, como já documentado); batalha da geração 4 pelo Coliseu **25 de 25** (16 com os saves de sempre e 9 com o Diamond, com a cópia do save do Pearl no lado dele, porque o save atual do Diamond não está diante do balcão; os pares com o Diamond que falharam na primeira passada foram o piloto atropelando as pastas dos outros em paralelo, e passaram sozinhos). Experimentos que **não** a explicavam (e a explicação que ficou errada): W = 4.096 (rodadas de 59,3 a 59,6 com 80 a 147 faltas, igual a W = 2.048), a espera ativa (a maior parte da espera é sono de ~1 ms enquanto o par faz trabalho longo, sem emulação, como a renderização do 3D), o desencontro de fase entre os quadros das duas janelas medido no relógio de parede (3 a 7 ms estável, igual nas rodadas boas e ruins; o que importa é a fase do VCOUNT no tempo emulado, que não é o mesmo número) e o posicionamento nos núcleos (núcleos distintos fixados: 59,85/1, 59,39/126 e 59,09/172 faltas; irmãos do mesmo núcleo físico sempre piores: 58,1 quadros/s e ~310 faltas). Hipótese que ficou antes da correção (a renderização do 3D ora em paralelo, ora em série) não se confirmou: o que ficava em série era o fim de quadro (desenho, apresentação e espera do som), por causa da fase do VCOUNT; não é preciso mexer no 3D. *Ferramentas:* `POKE_LINK_SHM=0|1`, `POKE_LINK_SPIN`, `POKE_LINK_DIV`, `POKE_LINK_W` e `POKE_LINK_TRACE=arquivo` (um CSV por quadro e por jogo: emulação, espera do par, desenho, ritmo, fila de som antes da entrega e o relógio do sistema) só em build `-DPOKE_LINKSTAT`. *Linux de verdade (27/11/2026, outro chat, HEAD 05077de):* `make test SYS=nds` sem falhas e sem avisos, `dslink_test` 102 ok com e sem sanitizadores, `e2e-link` ok em Diamond, Black, Pearl e HeartGold com a página mapeada pelos dois processos, `/dev/shm` limpo depois de cada execução e de `kill -9` (detalhes em `conexao-entre-janelas.md`); não rodado: comparação direta com o Windows, desempenho novo contra o antigo, e `xvfb-run`. O `kill -9` do anfitrião na janela de 4 a 16 ms foi provocado de verdade depois (4 de 4 tentativas): a sobra que ele deixa em `/dev/shm` passou a ser varrida na oferta seguinte (`shm_sweep`, `e9a62ff`), conferida no Linux em `e610c8a` com `e2e-link` em Diamond, Black, Pearl e HeartGold e `dslink_test` 110 ok, com e sem sanitizadores.

**Fica aberto de propósito:** (a) **comparação com o melonDS (F2.6, F3.6, F4.6) e os programas P1 a P9 com o `cmpwifi.py`**: exigem um executor do melonDS dirigido por piloto (o `mref_ds_pair.cpp` só observa pacotes) e o próprio plano já registrava que duas instâncias dele não são determinísticas (R7); o que o oráculo provaria (que o chip se comporta como o dele) já está coberto pelos 41 + 16 resultados por bytes nos jogos reais e pelo inventário acima; (b) ~~`e2e-link` no Linux~~ **feito em 27/11/2026** por outra sessão numa máquina Linux de verdade (Xephyr, SDL2 2.30, python-xlib num venv): **Diamond e Black passam nas três etapas** ("aguardando outro jogo", dois "conectado com ...", e a primeira volta a "aguardando" ao fechar a segunda), repetido no Diamond, sem sobras (nenhum Xephyr, jogo ou arquivo em /dev/shm). Ressalva que sobra: o teste só confere os títulos das janelas. **Repetido depois com o canal do tempo por memória compartilhada (`05077de`) e com a varredura das sobras (`e610c8a`)** nos quatro jogos do DS (Diamond, Black, Pearl e HeartGold), com o caminho do Linux (arquivo em /dev/shm) exercitado em janelas reais e sob sanitizadores; (c) ~~a rajada de faltas de som do Black 2 × White 2 numa cena 3D pesada~~ **achada e corrigida em 28/11/2026**: a base da ligação não estava no começo do quadro de vídeo, então o VCOUNT 0 das duas janelas caía em instantes diferentes (ver o bloco do canal compartilhado); o custo de sincronismo em si foi resolvido pelo canal por memória compartilhada; (d) o Xtransceiver (investigado em 27/11/2026 sem resolver: o rádio e o beacon estão certos, idênticos aos da Union Room, e cada beacon chega ao par, mas o jogo nunca tenta conectar; a regra que casa o beacon com o Friend Roster é código do jogo e só se acha desmontando-o ou com um oráculo; detalhes em `plano-infravermelho-gen5-2026-11-26.md`); (e) o Pal Park e o Poké Transfer (D7): **em andamento desde 29/11/2026** (ver o estado da F5 e da F6; a F0.8 está respondida).

### F1. Chip Wi-Fi numa instância, sem par (GG)

**Objetivo.** O chip do nosso DS faz, sozinho, o que o do melonDS faz nos programas sintéticos: registradores, energia, interrupções, contador e beacon,
transmissão, recepção de quadros injetados, o ciclo MP do pai e do filho, canal, `VCOUNT`. **Entrega:** `wifi.c`, `wifi_mac.c`, `wifi_ar.c` (só o modo de
teste: grava o que sai e injeta o que entra, sem link), `EV_WIFI`, firmware com calibração, escrita em `VCOUNT`. **Para o jogador:** nada muda (sem par
não há o que achar); os nove jogos têm de iniciar o Wi-Fi como hoje, sem "erro de comunicação".

**Antes de cada bloco, [Opus]: ficha de comportamento** (registradores e energia; contador e beacon; TX; RX; MP do pai; MP do filho; canal e firmware;
`VCOUNT`), escrita a partir do GBATEK e do inventário da F0.5, com os **vetores medidos** no executor da F0.2 para os programas da F1.1.

| # | Tarefa | Arquivos prováveis | Pronto quando |
| --- | --- | --- | --- |
| F1.1 | Programas sintéticos P1 a P9 (P1 identificação, máscaras e energia; P2 contador, comparação e interrupção; P3 transmissão de um quadro por LOC1; P4 recepção de um quadro injetado: anel, cursores, cabeçalho, interrupção; P5 beacon periódico; P6 MP do pai com respostas injetadas e ACK; P7 MP do filho com comando injetado, resposta automática e ACK; P8 troca de canal; P9 escrita em `VCOUNT` em linhas escolhidas) e o executor do lado nosso (`wifi1_ours.c`) | `ds-wifi/progs/*.py`, `wifi1_ours.c` | os nove programas rodam no melonDS e geram os vetores; o Opus fixa a tolerância de tempo (5.3) **[Opus revisa]** |
| F1.2 | Estrutura do chip, mapa de registradores, máscaras de leitura e escrita, energia, `W_IF`/`W_IE` e a linha `IRQ_WIFI` do ARM7 | `wifi.c`, `nds.h`, `engine_test.c` | P1 igual ao oráculo; testes de unidade com os vetores |
| F1.3 | Contador de microssegundos (calculado do tempo do motor), comparação, pré-beacon, intervalo de beacon; `EV_WIFI` na agenda | `wifi.c`, `sys.c`, `nds.h` | P2 e P5 iguais dentro da tolerância **[Opus revisa]** |
| F1.4 | Firmware sintético com calibração e tabela de canais plausíveis (CRC refeito); canal deduzido do rádio | `cart.c` (`fw_init`), `wifi.c` | P8 igual; capturas 60/60; os nove jogos iniciam o Wi-Fi a partir de um save (cena `wifi_init_ds.sh`: título, continuar, balcão) sem "erro de comunicação" e com as mesmas telas de antes |
| F1.5 | Transmissão: posições LOC1 a LOC3, beacon, comando, resposta; cabeçalho de hardware; `W_TXREQ`; estado e contadores; número de sequência; duração no ar (preâmbulo e taxa) | `wifi_mac.c`, `wifi_ar.c` (modo de teste) | P3 igual (bytes e duração) |
| F1.6 | Recepção: filtros, anel na RAM do chip, cursores de escrita e leitura, cabeçalho de recepção, estatísticas, interrupções de começo e fim | `wifi_mac.c` | P4 igual **[Opus revisa]** |
| F1.7 | MP do pai: comando, janela de respostas por AID, ACK automático, estados e interrupções | `wifi_mac.c` | P6 igual |
| F1.8 | MP do filho: reconhecer o comando para o seu AID, mandar a resposta preparada no intervalo certo, receber o ACK | `wifi_mac.c` | P7 igual |
| F1.9 | Escrita em `VCOUNT`: o valor vale no começo da linha seguinte, com os efeitos no VBlank que a ficha disser | `mem.c`, `sys.c` | P9 igual; capturas 60/60; cenas a 0,00% |
| F1.10 | Os nove jogos sozinhos: do título à Union Room (ou ao C-Gear), procurar e não achar ninguém, como hoje; com o log, o que a WM pede ao chip agora (comparar com o inventário da F0.5) | cenas novas | sem regressão de comportamento; diferenças do log explicadas **[Opus revisa]** |
| F1.11 | Mutantes `wifi-*` (um por comportamento novo), sanitizadores, porteira de semelhança, documentos | `systems/nds/mutations.py` | todos pegos; porteira limpa |

**Testes reais:** F1.4 e F1.10 nos executáveis. **Comparação com o melonDS:** P1 a P9 (5.3, primeira linha). **Critérios de aceite:** P1 a P9 dentro da
tolerância; nenhuma captura mudou; os nove jogos iniciam o Wi-Fi sem erro. **Riscos e plano B:** (1) mudar o firmware muda a inicialização e alguma
captura: comparar com o melonDS a imagem nova antes de qualquer coisa; se for só tempo de carga, o Opus decide; (2) o contador por cálculo diverge do
oráculo em bordas: aceitar um evento periódico só enquanto o chip estiver ligado; (3) o jogo usa algo fora do inventário: ampliar a ficha.
**Documentos:** `sistemas/nintendo-ds.md` (o chip deixa de ser "mínimo"), `requisitos.md` (NDS-08 reescrito: "chip Wi-Fi com MAC, contador, beacon, MP;
sem rede"), este plano. **Regressão:** 6.0 completa.

### F2. Transporte e lockstep com duas instâncias de programas sintéticos (G)

**Objetivo.** Dois processos do DS conversam pelo link com lockstep e quadros com carga; programas sintéticos de pai e filho trocam dados nos dois
motores e o resultado é o mesmo do melonDS de duas instâncias. **Entrega:** `dslink.c` e `dslink.h` (link próprio do DS, D10), `wifi_ar.c` com link, gancho no `run_slice`,
`main.c` com `--link`, gerações `nds4` e `nds5`, MAC por jogo e perfil (se D2), executor de duas instâncias do melonDS. **Para o jogador:** ainda nada no
menu (`HAS_LINK 0`); `--link` existe para os testes.

| # | Tarefa | Arquivos prováveis | Pronto quando |
| --- | --- | --- | --- |
| F2.1 | `systems/nds/src/dslink.c` e `dslink.h` (4.3): ponto de encontro, `HELLO`, `TIME`, `PAUSE`, lockstep, mensagem com carga, anel de cargas, junção no Windows, estruturas para até 3 pares com só o par 0 ativo; `dslink_test` novo: os cenários do `link_test` (conexão, pausa, tempo limite, mensagens inválidas, lixo aleatório) mais cargas de 1, 2.376 e 4.096 bytes, 4.097 recusada, comprimento corrompido, carga intercalada com `TIME`, fila e anel cheios e identificador próprio (uma conexão de GB com o DS é recusada); **o `common/src/link.c` e o `link.h` não mudam** | `systems/nds/src/dslink.c`, `dslink.h`, `systems/nds/tests/dslink_test.c`, `systems/nds/mutations.py` | `dslink_test` passa no Windows e no Linux; `git diff` vazio em `link.c` e `link.h`; o `link_test` de GB, GBC e GBA igual ao de antes **[Opus revisa]** |
| F2.2 | Gerações e a guarda do Makefile: `LINK_GEN` (vale mais que `SYS_GEN`), `systems/nds/system.mk` com `SYS_GEN := nds4`, `SYS_OWN_LINK := 1` e `SYS_LINK_WINDOW := 2048u`, `LINK_GEN=nds5` nos quatro jogos da geração 5; com `SYS_OWN_LINK`, a linha 67 do Makefile (`$(if $(SYS_GEN),common/src/link.c common/src/main_single.c)`) **não** inclui esses dois arquivos no DS | `Makefile`, `systems/nds/system.mk`, `games/Pokemon-{Black,White,Black2,White2}/game.conf` | os nove `game.h` com a geração certa (conferido por script); **`make -n` dos jogos de GB, GBC e GBA idêntico ao de antes da guarda** (conferido por script); o `dslink_test` compila para o DS |
| F2.3 | "Ar" com link: quadro transmitido vira `WIFI_TX`; mensagem recebida agenda começo e fim de recepção; meio-duplex; queda do par | `wifi_ar.c` | testes de unidade com dois `Link` ligados por `socketpair` |
| F2.4 | Gancho no `run_slice` (publicar, ler, entregar, limitar o alvo a `tempo do par + W`), saída antecipada do `nds_run_frame`, laços da janela e do modo sem janela no `main.c` (espera do par, aviso, título, `--link`, `--no-link`, `--link-sock`, `--restart` recusado com `--link`); `WIFI_MAC` e recusa de MAC igual; MAC por jogo e perfil se D2 | `sys.c`, `nds.h`, `main.c`, `cart.c`, `input_test.c` | dois processos sem janela se conectam e ficam em lockstep; `input_test` cobre as opções novas **[Opus revisa]** |
| F2.5 | `engine_test` com **duas máquinas no mesmo processo** rodando um par de programas sintéticos (P10: beacon do pai, varredura do filho, associação simplificada, 100 trocas MP com dados que mudam a cada rodada; P11: o pai some no meio) | `engine_test.c`, `engine_progs.txt` | resultado esperado nos dois lados; duas rodadas iguais |
| F2.6 | Executor de duas instâncias do melonDS (5.2) e o mesmo P10 e P11 nele | `ds-wifi/mp2_mel.cpp` | o executor é determinístico (duas rodadas iguais); P10 dá os mesmos quadros e resultados que o nosso **[Opus revisa]** |
| F2.7 | Script de dois processos do DS (`par_ds.sh`, irmão do `par_saves.sh`) e P10 nos executáveis de verdade com `--link` e `--dump` | `cenas/par_ds.sh` | igual ao F2.5; duas rodadas iguais |
| F2.8 | Desempenho: P10 e dois jogos parados lado a lado conectados (sem troca), na janela a 1x e sem janela | script de medida | tabela; o par conectado sustenta 1x com folga de pelo menos 30% (meta inicial, revista pelo Opus com F0.7) |
| F2.9 | Mutantes do `dslink` e do "ar", sanitizadores nos dois processos, porteira, documentos | `mutations.py` | todos pegos |

**Testes reais:** F2.7 e F2.8. **Comparação com o melonDS:** P10 e P11 (5.3, segunda linha). **Critérios de aceite:** P10 igual ao oráculo; duas
rodadas iguais; GB, GBC e GBA sem diferença nos bytes do link nem nas trocas; desempenho conforme F2.8. **Riscos e plano B:** custo do lockstep alto
(F0.7 já terá dito): janela adaptativa (F7.1) antecipada; o executor do melonDS com bastão não completa o MP (o pai desiste antes de o filho responder):
dar ao filho a fatia até o carimbo do comando mais a janela de respostas antes de devolver o bastão, e registrar a regra no README. **Documentos:**
`conexao-entre-janelas.md` (seção "Nintendo DS" com o protocolo, ainda como "em teste"), `arquitetura.md` (o link passa a valer para o DS), este
plano. **Regressão:** 6.0 completa; as quatro baterias de troca de GB, GBC e GBA rodam uma de cada como fumaça, porque o `link.c` não muda (só o Makefile compartilhado, F2.2).

### F3. Geração 4: Union Room, troca e batalha (G)

**Objetivo.** Duas janelas de geração 4 se veem na Union Room, trocam um Pokémon e lutam; o resultado é provado pelos bytes dos saves e comparado com o
melonDS. **Entrega:** cenas e roteiros, o item "Sem fio local" no menu do DS (`HAS_LINK 1`), documentação de uso. **Para o jogador:** a conexão do DS
passa a existir na geração 4.

| # | Tarefa | Arquivos prováveis | Pronto quando |
| --- | --- | --- | --- |
| F3.1 | Descobrir o que o jogo exige (como em "O que o jogo exige" de `conexao-entre-janelas.md`): requisitos de história, balcão, fala, salvar antes, quantos Pokémon; com o log de quadros do "ar" | relatório na seção do DS de `conexao-entre-janelas.md` | o fluxo de cada jogo escrito, com a fonte (jogo rodado) |
| F3.2 | **Ver o outro jogador:** Diamond com Diamond (perfis 1 e 2), os dois entram na Union Room e um aparece na tela do outro | `cenas/troca_gen4.sh` (primeira etapa), roteiros | captura das duas telas com o avatar do outro; duas rodadas iguais **[Opus revisa]** |
| F3.3 | **Troca** Diamond com Pearl: os dois escolhem e confirmam; o jogo grava; prova por bytes com `save45.py --confere` | `cenas/troca_gen4.sh`, roteiros | troca conferida pelos bytes nos dois saves; duas rodadas iguais |
| F3.4 | **Batalha** (Union Room e Colosseum): os dois lados terminam com o mesmo resultado; o grupo e o HP finais lidos pela `--dump` | `cenas/batalha_gen4.sh` | mesmo vencedor e mesmo HP final nos dois lados; duas rodadas iguais |
| F3.5 | Matriz: os 25 pares ordenados de Diamond, Pearl, Platinum, HeartGold e SoulSilver (cada um com ele mesmo e os dois sentidos do ponto de encontro) na troca; batalha em 5 pares | `cenas/troca_gen4_todas.sh` | 25 de 25 trocas conferidas; 5 de 5 batalhas sem dessincronia |
| F3.6 | Comparação com o melonDS: os mesmos saves e roteiros no executor de duas instâncias | `ds-wifi/mp2_mel.cpp` (roteiros) | o Pokémon que muda de lado é byte a byte o mesmo nos dois motores (5.3) **[Opus revisa]** |
| F3.7 | As mesmas cenas com `POKE_DS_TIMING=1` | — | as 25 trocas passam também com a temporização ligada |
| F3.8 | (opcional, **[Opus]** decide depois da F2) ponte melonDS com o nosso | `ds-wifi/ponte.cpp` | o nosso Diamond troca com o Diamond do melonDS |
| F3.9 | Menu: `HAS_LINK 1`, texto "Sem fio local", `input_test` e `frontend_test` do DS atualizados, `e2e-link` no Linux com o Diamond | `machine.h`, `main.c`, `menu.c` se preciso, testes | testes passam; `e2e-link` passa no Diamond |
| F3.10 | Mutantes das cenas não se aplicam; mutantes do menu e do laço; sanitizadores na cena F3.3; porteira; documentos | — | todos pegos |

**Testes reais:** F3.2 a F3.5 e F3.7. **Comparação com o melonDS:** F3.6. **Critérios de aceite:** 25 de 25 trocas conferidas pelos bytes, duas
rodadas iguais; batalhas sem dessincronia; resultado igual ao do melonDS. **Riscos e plano B:** (1) o jogo desconecta com "erro de comunicação": ler o
log do "ar" e o da WM, comparar com o executor do melonDS rodando a mesma cena (quem mandou o quê, quando); se o problema for tempo (esperas
calibradas), testar com `POKE_DS_TIMING=1` e, se só passar assim, decidir com o usuário se a opção liga automaticamente durante a conexão; (2) o filho
precisa de `VCOUNT` alinhado e a F1.9 não bastou: medir no executor do melonDS as escritas; (3) a troca só falha com o grupo cheio (lição do N5-24):
testar sempre com 6 Pokémon e conferir a estrutura inteira. **Documentos:** `conexao-entre-janelas.md` (seção do DS, como usar, o que o jogo exige,
verificação), `decisoes.md` (substitui as linhas "Wi-Fi do DS fictício" e "Sem conexão entre janelas no DS" pela decisão nova), `requisitos.md` (LNK-01 a
LNK-04 valem para `nds`; LNK-04 com as trocas da geração 4), `limitacoes-e-futuro.md`, `jogos.md` (fichas), `testes-e-verificacao.md` (matriz:
coluna "Troca" do DS). **Regressão:** 6.0 completa.

### F4. Geração 5: Union Room, troca e batalha (G)

**Objetivo e entrega:** o mesmo da F3 para Black, White, Black 2 e White 2. **Para o jogador:** conexão na geração 5.

| # | Tarefa | Arquivos prováveis | Pronto quando |
| --- | --- | --- | --- |
| F4.1 | Descobrir o que o jogo exige (Union Room no Centro Pokémon; o que o C-Gear "Wireless" oferece) | `conexao-entre-janelas.md` | fluxo escrito |
| F4.2 | Ver o outro jogador (Black com Black) | `cenas/troca_gen5.sh` | capturas; duas rodadas iguais |
| F4.3 | Troca Black com White; prova por bytes | idem | bytes conferidos |
| F4.4 | Batalha (2 jogadores) | `cenas/batalha_gen5.sh` | sem dessincronia |
| F4.5 | Matriz: 16 pares ordenados na troca; batalha em 4 | `cenas/troca_gen5_todas.sh` | 16 de 16; 4 de 4 |
| F4.6 | Comparação com o melonDS | `mp2_mel.cpp` | bytes iguais **[Opus revisa]** |
| F4.7 | `POKE_DS_TIMING=1`; controle negativo: uma janela de geração 4 e uma de geração 5 **não** se conectam (pontos de encontro diferentes) e, com `--link-sock` comum, conectam mas o jogo não se acha | — | como descrito |
| F4.8 | Sanitizadores, porteira, documentos | — | — |

**Critérios de aceite:** 16 de 16 trocas pelos bytes, duas rodadas iguais; batalhas sem dessincronia; igual ao melonDS. **Riscos e plano B:** os da F3;
a geração 5 tem 3D na Union Room e é mais pesada: medir o desempenho do par (F2.8) nesta cena. **Documentos:** os mesmos da F3. **Regressão:** 6.0.

**Estado de F4.7 (29/11/2026): o controle negativo no nível do jogo está feito.** `cenas/ds-pilotos/neg_gen.py JOGO_A JOGO_B [leader|joiner]` sobe um jogo de geração 4 e um de geração 5 com o **mesmo** `--link-sock` (o piloto sempre usa um ponto de encontro só), dá o fluxo do Coliseu (líder ou participante) ao de geração 4 e põe o de geração 5 na Union Room, olhando a sala a cada 100 quadros por 4.000 quadros. **O link conecta** nas duas pontas ("Conectado com ..."), mas **os jogos não se acham**: com o HeartGold líder e o Black na Union Room, e com o Black e o HeartGold participante, o Coliseu fica em "Awaiting contact from your friend / 1 more needed" (a arena não aparece em 20.700 quadros) e a Union Room do Black mostra só o próprio avatar (0 de 40 olhadas com um segundo avatar). **Controle positivo, o mesmo roteiro com dois jogos da geração 5** (White e Black): o outro avatar aparece em 32 e em 27 de 40 olhadas. Com os pontos de encontro padrão (`nds4` e `nds5`) as duas janelas nem chegam a se conectar (medido em 26/11/2026). **Ampliado no mesmo dia, com os outros jogos:** Platinum líder × White 2, SoulSilver líder × Black 2, Pearl participante × White e Black 2 × SoulSilver participante deram o mesmo resultado (link conectado nas duas pontas, arena nunca, 0 de 40 olhadas com um segundo avatar; as capturas finais do Platinum e do Pearl foram conferidas: "Awaiting contact from your friend / 1 more needed" e a lista 01 a 05 vazia, com o White 2 e o White sozinhos na sala); controle positivo White 2 × Black 2: o outro avatar em 27 e em 22 de 40. No total, 5 pares de geração 4 × geração 5 (HeartGold, Platinum, SoulSilver e Pearl contra Black, White, Black 2 e White 2) nos dois papéis; o Diamond não entrou (o save atual dele não está diante do balcão).

### F5. Pal Park: slot 2 com cartucho de GBA (G)

**Objetivo.** Uma janela de geração 4 com um cartucho de GBA no slot 2 migra 6 Pokémon; o save do GBA perde os 6, o do DS os recebe; o resultado é igual
ao do melonDS. **Entrega:** `slot2.c`, `--slot2` e `--slot2-save` com trava, cenas e verificação. **Para o jogador:** Pal Park (a forma de escolher o
cartucho na interface depende de D5).

| # | Tarefa | Arquivos prováveis | Pronto quando |
| --- | --- | --- | --- |
| F5.1 | Medir o que o jogo faz no slot 2: um `slot2.c` mínimo só de leitura da ROM com log de cada acesso (endereço, largura, CPU, `EXMEMCNT`) e o executor do melonDS com o mesmo cartucho e save, gravando o save de GBA depois da migração (vetor de prova) | `slot2.c` (log), `ds-wifi/palpark_mel.cpp` | lista dos acessos de cada jogo; save de GBA de referência **[Opus revisa]** |
| F5.2 | **[Opus]** Ficha do slot 2 (ROM, padrão de barramento sem dado, `EXMEMCNT` bit 7, Flash de 128 KiB) e a decisão de não compartilhar a Flash com o GBA | este plano | ficha pronta |
| F5.3 | ROM do GBA no slot 2, direitos do `EXMEMCNT`; **sem cartucho, exatamente o comportamento de hoje** | `slot2.c`, `mem.c`, `engine_test.c` | testes de unidade; capturas 60/60 |
| F5.4 | Flash de 128 KiB (identificação Sanyo `62/13`, apagar setor e chip, gravar byte, banco) | `slot2.c`, `engine_test.c` | vetores da ficha; os mesmos casos que o `gba_roms` do jsmolka exercita na Flash do GBA reescritos como testes do DS |
| F5.5 | Linha de comando e arquivos: `--slot2` (`.gba` ou executável nosso, pelo trailer), `--slot2-save`, a trava do save do GBA, gravação atômica quando assenta e ao sair | `main.c`, `slot2.c`, `input_test.c` | um GBA aberto com o mesmo save impede o DS de pegá-lo e vice-versa (`perfil-auto.sh` serve de modelo) |
| F5.6 | Cena: Platinum com Emerald: migrar 6; `party3.py --caixas` prova que os 6 saíram do save do GBA; `save45.py --palpark` que chegaram ao do DS; depois o minijogo de captura (roteiro de toques), e os 6 nas caixas | `cenas/palpark.sh`, roteiros | bytes conferidos; duas rodadas iguais |
| F5.7 | Matriz: os 5 jogos de geração 4 com os 5 de GBA (25 combinações) na etapa de migração; o limite de 24 h de D, P e Pt (relógio emulado: a segunda migração no mesmo dia é recusada, a do dia seguinte aceita) | `cenas/palpark_todas.sh` | 25 de 25; o limite conferido |
| F5.8 | Comparação com o melonDS: os mesmos saves e roteiros | `palpark_mel.cpp` | save do GBA igual byte a byte; os 6 convertidos iguais (5.3) |
| F5.9 | Interface (D5), mutantes `slot2-*`, sanitizadores, porteira, documentos | `launcher/` se D5 | — |

**Riscos e plano B:** o jogo confere algo do cartucho que a F5.1 não mostrou (por exemplo, um tempo de acesso): comparar o log nosso com o que o
melonDS precisaria (ler os acessos no executor pelo cartucho de teste); a cópia do save do GBA é corrompida por uma gravação parcial: gravação
atômica e teste de corte (como o `salvar-turbo.sh`). **Documentos:** `sistemas/nintendo-ds.md` (slot 2), `requisitos.md` (requisito novo NDS-09: slot 2
com cartucho de GBA), `conexao-entre-janelas.md` (seção Pal Park), `frontend-e-configuracoes.md` (opções novas), `limitacoes-e-futuro.md`, `decisoes.md`.
**Regressão:** 6.0 completa.

**Estado (29/11/2026): F5.3 a F5.5 feitas e o primeiro dado da F5.1 medido; faltam a cena (F5.6, com um save do usuário) e o oráculo (F5.8).** `slot2.c` e `slot2.h` (código nosso, do GBATEK): a ROM do GBA em `0x08000000` a `0x09FFFFFF` (32 MiB endereçáveis, espelhada pela menor potência de 2 que comporta a ROM; depois do fim do arquivo, 0xFF), a Flash de 128 KiB em `0x0A000000` (janela de 64 KiB repetida; a leitura larga repete o byte e a escrita larga só leva o byte do endereço), identificação Sanyo `62/13`, a máquina de comandos AA, 55 e o comando (identificar, sair com F0, gravar um byte só zerando bits, apagar setor de 4 KiB e o chip, trocar de banco) e os direitos do `EXMEMCNT` bit 7 (quem não tem o slot lê 0). **Sem cartucho o barramento vazio é o de antes.** `--slot2 CAMINHO.gba` (ou um executável de GBA com a ROM embutida, por `--slot2-offset` e `--slot2-size`) e `--slot2-save ARQUIVO` (131.072 bytes): a trava `ARQUIVO.lock` é a mesma do jogo de GBA, a gravação é atômica quando a Flash assenta e ao sair, o original vai para `ARQUIVO.bak` antes da primeira gravação e um save de tamanho errado é guardado em `.orig`; o reinício do jogo refaz o cartucho. 43 verificações novas no `engine_test`, limpas sob ASan, UBSan e LeakSanitizer no WSL. **F5.1, o que o jogo faz no slot 2, medido no Platinum do usuário com o Emerald** (build `-DPOKE_TRACE`, `POKE_S2_LOG=arquivo|máximo`): no boot o ARM9 lê o cabeçalho da ROM (`0x08000080` a `0x080000BE`, halfwords), o byte `0x080000B2` (o valor fixo 0x96), o halfword `0x080000BE` e o código do jogo (`0x080000AC`, 4 bytes); depois o ARM7, que fica com os direitos do slot, **repete a leitura de `0xB2`, `0xBE` e `0xAC` (duas vezes) a cada ~11,2 milhões de ciclos (~10 quadros)**, a vigia de "cartucho retirado"; nenhuma escrita e nenhum acesso à Flash até o jogo usar o Pal Park. Os saves de GBA do usuário (Emerald, FireRed, LeafGreen, Ruby e Sapphire) têm de 170 a 414 Pokémon nas caixas, quase todos aceitos pelo Pal Park (`party3.py --caixas`: sem ovo e sem golpe de HM; `party3.py --pal-park ANTES DEPOIS` confere uma migração). **O que falta e depende do usuário:** um save de geração 4 **diante do atendente do Pal Park** (o Platinum do usuário mostra 222 espécies no "Continue", mais que as 210 da Pokédex de Sinnoh, então o Nacional deve estar ativo; não conferido no jogo), para a cena F5.6, e dizer quais jogos de GBA entram na matriz da F5.7.

**Estado (29/11/2026, à noite): a migração do Pal Park está feita com o Emerald e com o FireRed, conferida pelos bytes dos dois saves; falta o minijogo de captura.** O Pal Park não aparecia, e a causa não era o slot 2: a opção "MIGRATE FROM <JOGO>" do menu inicial do Platinum só surge se o cartucho de GBA for **reconhecido**, e o NitroSDK o reconhece assim: o ARM9 (`CTRDG_Init`) copia o logotipo da Nintendo (156 bytes) da **BIOS do ARM9, em `0xFFFF0020`**, para o buffer `0x021D0204` e manda ao ARM7 uma mensagem de PXI (etiqueta `0x0D`, endereço `0x021D0200`); o ARM7 compara o logotipo do cartucho (`0x08000004` em diante, 78 halfwords) com essa cópia e grava o resultado no bit 0 do byte `0x027FFC35` (informação do módulo em `0x027FFC30`; `0x027FFF9B` diz que há cartucho). A nossa BIOS simulada tem a rotina de IRQ em `0x18` a `0x3B` e zeros no resto, então a cópia vinha sem logotipo e o jogo concluía "isto não é um cartucho de GBA". **Correção em `mem.c`:** a leitura de dados de `0xFFFF0020` a `0xFFFF00BB` devolve o logotipo do cabeçalho do próprio jogo (`0xC0`, o mesmo que a BIOS de verdade guarda nos jogos comerciais), e a busca de instrução, por outro caminho, continua vendo a rotina de IRQ; não há cópia da imagem da Nintendo no código. Seis verificações novas no `engine_test` (leitura de 8, 16 e 32 bits, as duas pontas da faixa e o que fica fora dela) e quatro mutantes `bios9-logo-*`, todos pegos. **O roteiro** (`cenas/ds-pilotos/palpark_migra.py`, sobre o `solo.py`, com cópias dos saves): título, "MIGRATE FROM EMERALD" (ou FIRERED), toque em YES (224, 74), aviso de que o Pokémon não volta ao cartucho, pergunta do cartão de DS, "Please choose the six Pokémon", a caixa do GBA na tela de toque (a de cima fica preta mesmo; um toque no ícone o marca e o jogo mostra a espécie e o nível), "The six chosen Pokémon will migrate", YES, "Pokémon CANNOT be returned to the Game Boy Advance Game Pak. OK?", YES e "Six Pokémon safely migrated to the Pokémon Platinum Game Card." **Resultado em bytes:** no Emerald saíram das caixas os 6 (`party3.py --pal-park ANTES DEPOIS`), o jogo gravou a Flash pelo nosso slot 2 (contador do save de 69 para 70, trocando a cópia vigente) e `party3.py --integro` confere que os 14 setores das duas cópias têm assinatura e soma de verificação certas; no Platinum os 6 apareceram no bloco geral do save (`save45.py list`) com PID, TID, SID, experiência, golpes e apelidos iguais aos que saíram do GBA. No FireRed a mesma coisa, com outros 6 (de nível 50 a 70) e o save do FireRed igualmente íntegro (14 de 14 setores). Isso exercita pelo jogo real o caminho todo do slot 2 que os testes de unidade só cobriam em partes: a leitura do cabeçalho, a vigia do ARM7, a identificação da Flash, o apagar de setor e a gravação de byte. **O que falta da F5.6:** o minijogo (o atendente da Rota 221 com os 6 migrados, o "Catching Show") e os 6 nas caixas; a matriz F5.7 (os 5 jogos de geração 4 com os 5 de GBA e o limite de 24 h) e o oráculo F5.8.

**Estado (1/12/2026): F5.6 a F5.9 feitas; o Pal Park está completo, conferido pelos bytes e igual ao melonDS na migração.**

- **Minijogo (F5.6).** `cenas/ds-pilotos/palpark_captura.py` joga o Catching Show do Platinum: do atendente da Rota 221 (com as 6 Park Balls) a um vaivém de duas casas na grama (deslocamento líquido zero, para o jogador não sair do campo), até o jogo mostrar o botão BALL; joga a bola, repete até o fim do show, passa a contagem de pontos, manda os Pokémon às caixas e grava. O salvamento do Platinum é em etapas ("Saving a lot of data...") e leva uns 3.000 quadros: só depois disso o save vale (copiar antes pega uma gravação pela metade). Conferido pelos bytes: as quatro somas de bloco do save do DS fecham; os 6 Pokémon que a migração pôs no bloco do Pal Park estão, depois do show, nas caixas, com os mesmos PID, TID, SID, golpes e apelidos; o save do GBA continua íntegro (14 setores com a soma certa nas duas cópias) e igual ao de depois da migração.
- **Limite de 24 h (F5.7).** Platinum com o Emerald, depois do show: no mesmo dia (23 minutos depois) o jogo recusa com "A full day hasn't passed since Pokémon migrated from this Game Pak." e o save do GBA não muda; no dia seguinte (24 h 23 min depois) migra os 6 (a regra é por cartucho).
- **Matriz (F5.7).** `cenas/ds-pilotos/palpark_todas.py`: os 5 jogos de geração 4 (Diamond, Pearl, Platinum, HeartGold e SoulSilver: os cinco oferecem "MIGRATE FROM" no menu inicial) com os 5 de GBA (Ruby, Sapphire, Emerald, FireRed e LeafGreen), com os saves do usuário: **25 de 25**. Em cada par, 6 Pokémon saem das caixas do save do GBA (as somas dos 14 setores fecham nas duas cópias) e 6 entram no save do DS (as somas dos quatro blocos fecham). A posição de "MIGRATE FROM" no menu depende do save (Diamond: 3 vezes "para baixo", porque o Mystery Gift está liberado; Pearl e Platinum: 2; HeartGold e SoulSilver: 4, com "Connect to Pokéwalker" e "Mystery Gift"), e a caixa que o Pal Park abre é a **atual** do save do GBA (a Box 1, menos no FireRed do usuário, cuja caixa atual é a 13, "TIME").
- **Oráculo (F5.8).** `ds-wifi/palpark_mel.cpp` (executor nosso; uma instância do núcleo do melonDS, BIOS livre, firmware gerado e partida direta, com o cartucho de GBA e o save no slot 2, só pelas interfaces públicas `NDS.h`, `Args.h`, `NDSCart.h`, `GBACart.h` e `Platform.h`; fala os mesmos comandos do modo remoto, então o mesmo piloto roda nos dois). Com o mesmo roteiro e o mesmo relógio nos 25 pares: **o save do GBA depois da migração é idêntico byte a byte** ao do nosso motor em todos; o save do DS tem os mesmos Pokémon e difere em 0 bytes (19 pares) ou em 3 bytes (6 pares: um contador de 32 bits do bloco geral que difere em 1 unidade, vindo do tempo emulado, e a soma que o cobre). O endereço MAC do chip foi igualado nos dois (o jogo o grava no save). O minijogo não foi comparado com o melonDS: o oráculo cobre a migração.
- **Verificador de saves.** O `save45.py` calculava a soma dos blocos com rodapé de 16 bytes, que é o do HeartGold e do SoulSilver; no Diamond, Pearl e Platinum o rodapé tem 20 bytes (as somas "não batiam" e o espelho atual saía errado), e o bloco geral e o de armazenamento têm contadores independentes (vale a cópia de contador maior de cada um). Corrigido: `compare` lê a cópia vigente de cada bloco e `blocks` fecha as somas nos cinco jogos.
- **Interface (F5.9, D5 a).** Item "Cartucho de GBA" no menu do DS: esquerda, direita e Enter passam por "Nenhum" e pelos `.gba` da pasta `slot2_dir`; cada passo grava `slot2` no arquivo de configurações e reinicia o jogo; o save do cartucho é `slot2-<nome>.sav` ao lado do save do DS. Testes: `frontend_test` de 199 para 229; 19 mutantes novos do código comum, todos pegos (10 `fe-slot2-*`, 7 `settings-slot2-*` e 2 `settings-recepcao-*`). Uma janela com `slot2=` no arquivo de configurações sobe com o cartucho (conferido: o jogo lê a ROM do GBA no slot 2). **Falta (F7.5):** o launcher oferecer o cartucho (D5 b).

### F6. Poké Transfer (GG)

**Objetivo.** Uma janela de geração 5 no Laboratório do Poké Transfer e uma janela de geração 4 no modo "receber pelo Download Play" (opção B da seção
4.8) completam a transferência: o save de geração 4 perde os 6, o de geração 5 os recebe. **Entrega:** o receptor do Download Play, a partida do
programa recebido com o cartucho de geração 4 no slot 1, cenas e verificação. **Para o jogador:** Poké Transfer entre duas janelas.

| # | Tarefa | Arquivos prováveis | Pronto quando |
| --- | --- | --- | --- |
| F6.1 | **[Opus]** Ficha do receptor: GBATEK, lacunas da F0.8 e os **quadros reais** que o nosso Black manda no Laboratório (capturados pelo "ar" depois da F4) | este plano | ficha com a sequência de quadros e o formato dos pacotes |
| F6.2 | Modo de recepção: `--receber-download` (e item de menu quando D5 permitir); a janela procura o ponto de encontro `nds5`; a máquina fica parada enquanto o receptor trabalha | `main.c`, `dlplay.c` (novo) | as duas janelas se conectam |
| F6.3 | Protocolo: escolher o distribuidor pelos beacons, associar, pedir e receber os pacotes (cabeçalho, ARM9, ARM7), controlar os que faltam | `dlplay.c`, testes com quadros gravados da F6.1 | o programa inteiro recebido; o tamanho bate com o cabeçalho **[Opus revisa]** |
| F6.4 | Partida: binários nos endereços do cabeçalho, a RAM de partida que o Download Play deixa (dados do beacon) conforme o GBATEK, o cartão do slot 1 (a ROM e o save desta janela) acessível | `dlplay.c`, `sys.c` | o programa roda e mostra a primeira tela |
| F6.5 | Diagnóstico (opção C, só se a F0.8 achou o programa filho): dar a partida nele direto, para separar defeito do download de defeito da transferência | ferramenta de teste | usada só para depurar |
| F6.6 | Cena: Black com Platinum: escolher 6, transferir, minijogo (roteiro de toques), conferir pelos bytes os dois saves | `cenas/transfer.sh` | bytes conferidos; duas rodadas iguais |
| F6.7 | Matriz: os 4 de geração 5 com os 5 de geração 4 (20 combinações) até a transferência | `cenas/transfer_todas.sh` | 20 de 20 |
| F6.8 | Comparação com o melonDS **só se D4** permitir os dumps no oráculo: a segunda instância dá a partida pelo firmware | `mp2_mel.cpp` | os 6 Pokémon que chegam iguais byte a byte |
| F6.9 | Mutantes `dlplay-*`, sanitizadores, porteira, documentos | — | — |

**Riscos e plano B:** (1) o distribuidor exige algo que o GBATEK não documenta (a resposta do cliente com o nome do usuário, por exemplo): comparar
com os quadros do jogo e, com D4, com o melonDS; (2) o programa baixado confere o estado do cartão do slot 1 (modo do cartão depois do menu do DS): o
log do cartão mostra o comando; ajustar o estado inicial do cartão nesse modo; (3) inviável no prazo: entregar F0 a F5 e deixar a F6 registrada como
"não feita" em `limitacoes-e-futuro.md`, sem a opção D. **Documentos:** `conexao-entre-janelas.md` (seção Poké Transfer, como a da Time Capsule),
`sistemas/nintendo-ds.md` (receptor do Download Play), `requisitos.md` (NDS-10: receptor do Download Play), `decisoes.md` (opção B e o porquê),
`limitacoes-e-futuro.md`. **Regressão:** 6.0 completa.

**Estado (29/11/2026): F0.8 respondida, o programa filho existe como arquivo.** `ds-wifi/f08_procura_filho.py` (só lê a ROM) achou no NitroFS de cada ROM da geração 5 os arquivos `/dl_rom/child_r_eng.srl` e `/dl_rom/child2_r_eng.srl`: dois programas de DS completos (cabeçalho com o logotipo da Nintendo e o tamanho conferido). Black e White: título `SYACHI_MB`, 765.952 e 741.888 bytes; Black 2 e White 2: título `SKEL`, 726.080 e 656.448 bytes; há ainda um terceiro, `NINTENDO` de 296.956 bytes, fora do NitroFS e igual nas quatro ROMs. Com isso a opção C (dar a partida direto no filho, com o cartucho de geração 4 no slot 1) serve de atalho de diagnóstico (F6.5) e a opção B só precisa do **cliente** do Download Play, porque o programa baixado vem do próprio jogo de geração 5 pelo ar. **O protocolo está no GBATEK** ("DS Wifi Nintendo Beacons" e "DS Wifi Nintendo DS Download Play"): beacon do tipo 0x0B com 10 trechos de propaganda; Auth e Assoc com o SSID derivado do beacon; comandos do pai por MP (NameRequest, RSA, Data com pacotes numerados de até 0x1F8 bytes, Final) e respostas do filho (Username, Rsa, Data com o próximo pacote que falta, GotAll, Final); endereços de destino fixos `03:09:BF:00:00:00` (comando), `...:10` (resposta) e `...:03` (ACK); a RAM de partida em `0x027FFC40` e seguintes. **Desenho (F6.2 a F6.4):** `dlplay.c` age no nível do quadro do ar, antes do chip: com `--receber-download` a máquina não dá partida no jogo; ela escuta os beacons que chegam pelo link, escolhe o único distribuidor, manda Auth e Assoc, responde aos comandos MP no tempo emulado, junta os pacotes pelo mapa de recebidos, monta cabeçalho, ARM9 e ARM7 nos destinos do quadro RSA (sem conferir a assinatura) e dá a partida com a RAM de partida e o cartão de geração 4 no slot 1. **Próximos passos:** (1) capturar do ar o que o Black manda no Laboratório do Poké Transfer (F6.1; precisa de um save de geração 5 com o Laboratório aberto, diante do balcão); (2) o codec (beacon, Auth e Assoc, comando e resposta) com testes sobre os vetores do GBATEK e os quadros capturados; (3) o laço do receptor e a partida do programa.

**Estado (29/11/2026, à noite): F6.1, os quadros reais do distribuidor, capturados com o Black e o White 2 no Laboratório.** Com os dois jogos no Laboratório (executáveis `-DPOKE_TRACE`, `AIRLOG=1` no `live.py`, que liga `POKE_AIR_LOG`), a fala do cientista leva a "Do you have a second DS system that you can use?", "Once you bring a Pokémon here, you can't send it back. Do you still want to do it?", "DS Wireless Communications will be launched.", ao pedido de salvar o jogo (o save é gravado) e à tela "Please insert a Pokémon Diamond, Pearl, Platinum, HeartGold, or SoulSilver Version Game Card in the other DS system and turn it on. Then select "Poké Transfer ID: NNNNN" from "DS Download Play."" (o número de cinco dígitos é diferente em cada jogo; não se sabe ainda se muda a cada sessão). Daí em diante o jogo **só manda beacons** (sem receptor, nada responde). `ds-wifi/f61_beacons.py REGISTRO_DO_AR` decodifica e confere: **298 quadros dos dois jogos, 0 somas de verificação erradas, os 10 trechos remontam**. O que o jogo real manda: beacon com o endereço do emissor igual ao BSSID (o MAC do nosso aparelho emulado, `00:09:BF:00:00:01` e `...:02` pelos perfis 1 e 2: o distribuidor não impõe um MAC próprio), destino de difusão, intervalo de 211 TU no Black e de 204 TU no White 2 (o GBATEK diz `00Cxh` a `00Dxh`; 14.482.330 ciclos entre beacons conferem), capacidade `0x0021`, taxas `82 84`, **canal 7 nos dois**, TIM `00 02 00 00 00`, **sem o elemento de SSID** e o elemento do fabricante `0xDD` de 136 bytes. Os campos do `0xDD`, comparados com o GBATEK: passo `0x000A` (igual), sincronia do LCD 0, o que o GBATEK chama de "Fixed ID" vale **`0x00010001`** aqui (e não `0x00400001`: é o par número mágico e versão do WM do NitroSDK, 1 e 1), o "Game ID" é **`0x00001380` nos dois jogos** (e não `0x0040xxxx`: o GGID do Poké Transfer), o código de fluxo aleatório muda por jogo (`012C` e `0218`), o tipo do beacon é **`0x03`** (entrada aceita e multiboot; o GBATEK dá `0x0B` para o aplicativo da própria Nintendo), tamanho do CMD `0x0100` e da resposta `0x0008`, e 112 bytes de informação do usuário no formato do multiboot (o GGID de novo, o número do trecho, a soma de verificação com a fórmula do GBATEK, o número do trecho de novo e o maior, `09`, o tamanho do trecho `0x62`, e os dados). **Os dois primeiros beacons são "vazios"** (80 bytes, sem informação do usuário) e depois os trechos 0 a 9 se repetem em ciclo, um por beacon, com a soma do GBATEK: o ciclo todo leva uns 2,2 s. A propaganda remontada (trechos 0 a 8, 856 bytes) traz o ícone, a cor favorita e o nome do usuário (das configurações do firmware), o máximo de jogadores (2), **o nome do jogo "Poké Transfer ID: NNNNN"** e a descrição **"Pokémon Black Version" (ou "Pokémon White Version 2") e "Poké Transfer Program"**. Os quadros de Auth, Assoc e os comandos de MP **ainda não existem no registro**: dependem de um cliente, e é isso que o `dlplay.c` (F6.2 a F6.4) vai fornecer; o jogo é o oráculo: aceita ou recusa, e a tela do Laboratório mostra o andamento. **Decisão de desenho a partir da captura:** o cliente não pode esperar o MAC `00:09:BF:00:00:00` do GBATEK nos beacons (é o endereço de destino dos comandos), e o SSID da associação tem de ser derivado do `0xDD` (GGID e código de fluxo), como diz o GBATEK; a conferência é a resposta do jogo.

**Estado (1/12/2026): F6.2 a F6.6 feitas com o Black e o Platinum do usuário; o Poké Transfer completa e está verificado pelos bytes dos dois saves.** `systems/nds/src/dlplay.c` e `dlplay.h` (código nosso, do GBATEK e do que o chip já modela do lado do filho, `wifi_mac.c`): o cliente do Download Play no nível do quadro do ar. Escuta os beacons do distribuidor (os "vazios" e os trechos de soma errada não contam), espera os 10 trechos de propaganda, autentica (sistema aberto) e associa (SSID de 32 bytes: ggid, código de fluxo e zeros; AID 1), responde a cada CMD no instante em que o chip de um filho responderia (fim do CMD + 16 µs, mais (10 + Tc) µs por AID menor): o nome em 5 trechos (NameRequest), o RSA (sem conferir a assinatura; só os destinos, tamanhos e entradas), os pacotes (de `cmd_size - 6` = 250 bytes aqui, em qualquer ordem, com mapa de recebidos; o cabeçalho ocupa 2 pacotes, o ARM9 559.272 bytes e o ARM7 167.812: 2.912 pacotes), "recebi tudo" a todo comando vazio depois do último pacote (o Black fica mandando comandos vazios até ouvir isso), o Final e a desautenticação com razão 3. **Integração:** `--receber-download` (exige `--link`; a janela não roda o jogo, só o cliente), `nds_dl_start` (`wifi_ar.c`: as CPUs ficam paradas e os quadros do ar vão ao cliente em vez do chip), `nds_boot_download` (`sys.c`: escreve o cabeçalho, o ARM9 e o ARM7 nos destinos do quadro RSA, monta a RAM de partida em `0x027FFC40` com o indicador 2 e dá a partida pelos mesmos registradores do jogo, sem mexer em tempo, eventos nem chip: a ligação com o distribuidor não vê o relógio voltar). **Achados que custaram a ferramenta de depuração:** (1) o `crt0` do ARM7 do programa baixado, com o indicador 2, copia 0x160 bytes de **`0x027FE940`** para `0x027FFA80` (o cabeçalho do cartão do slot 1; é dali que o filho confere o código do jogo: sem isso, "No compatible Game Card is inserted") e 0x20 bytes de `0x027FE904` para `0x027FFBE0` (deixados zerados); (2) o receptor é o perfil 2 e o save dele é `<nome>-perfil2.sav` (se não existir nasce em branco: "Error reading the save file"); (3) depois que um receptor sai no meio, o Black não aceita outra autenticação: cada tentativa precisa de um distribuidor novo. **Resultado medido** (`cenas/ds-pilotos/par_transfer.py`): Black no Laboratório distribuindo ("Poké Transfer ID" na tela do Download Play) e o Platinum em `--receber-download`: autenticação e associação aceitas, programa inteiro recebido em ~2.900 quadros, o filho roda, lê o save de geração 4 (o código do jogo, a Flash de 512 KiB pelo AUXSPI e as caixas) e mostra "Please choose the six Pokémon to transfer and slide them to the frame to the right" enquanto o Black mostra "Please select Pokémon in the other DS system"; os seis Pokémon são arrastados da caixa para o quadro (comando novo `drag` do modo remoto: a caneta anda em linha reta, com parada opcional, e `release` solta), "The six chosen Pokémon will be transferred." (YES), o minijogo do estilingue (jogado por `transfer_minijogo.py`, que mede a mira na tela com a caneta ainda apertada, porque a emulação para entre os comandos, e corrige a puxada até a mira cobrir o Pokémon: 4 dos 6 capturados em ~200 tiros), "Pokémon CANNOT be returned once they transfer. Transfer these Pokémon?" (YES), "Saving..." nas duas janelas e "Would you like to use Poké Transfer again?" (NO). **Conferido pelos bytes** (`save45.py compare`): no Platinum **saíram das caixas os 4 Pokémon capturados** (por PID, TID e SID) e não saiu nenhum dos 2 que não foram capturados; no Black **entraram os mesmos 4**, com os mesmos PID, TID e SID, nas duas cópias do save (o relatório mostra "x2"); os 2 "ENTROU" que o relatório dá no Platinum são os dois Pokémon que já estavam no espelho atual e agora estão nos dois espelhos (o save de 512 KiB é gravado em dois espelhos). **Testes:** 68 verificações novas no `engine_test` (um distribuidor de mentira: beacons com os formatos medidos, a autenticação e a associação, o nome em 5 trechos, o tempo da resposta por AID, o RSA recusado quando absurdo, pacotes fora de ordem, repetidos e fora da faixa, o Final antes da hora e o desfecho); 23 mutantes `dlplay-*`, todos pegos; `engine_test` em 932. **O que falta:** F6.7 (a matriz dos 4 jogos de geração 5 com os 5 de geração 4), F6.8 (oráculo do melonDS, só com dumps), F6.9 (sanitizadores no WSL, a porteira de semelhança e a interface: item de menu e a escolha do cartão, D5), e repetir com o Black 2 e o White 2 (o filho deles é o `child2_r_eng.srl`, outro programa).

**Estado (1/12/2026, à noite): F6.7 feita para os jogos de geração 5 com o save no Laboratório (Black e White 2): 10 de 10; F6.8 não feita (D4); F6.9 e a interface (D5 a) feitas.**

- **Matriz (F6.7).** `cenas/ds-pilotos/transfer_todas.py`: Black e White 2 (distribuidores, no Laboratório do Poké Transfer) com Diamond, Pearl, Platinum, HeartGold e SoulSilver (receptores com `--receber-download`, perfil 2), com os saves do usuário, **10 de 10**. Em cada par o mesmo conjunto de Pokémon (mesmos PID, TID e SID) sai do save de geração 4 e entra no de geração 5, nada entra no de geração 4 e as somas dos quatro blocos dele fecham: Black com 3, 3, 3, 2 e 4 Pokémon transferidos (Diamond, Pearl, Platinum, HeartGold, SoulSilver) e White 2 com 2, 3, 4, 2 e 5, na última rodada com os executáveis finais (o minijogo é de pontaria, então o número muda de uma rodada para outra, de 2 a 5; o que sobra no estilingue continua no save de origem). O White 2 distribui o programa filho `child2_r_eng.srl` (a família do Black 2) e o Black o `child_r_eng.srl`; **White e Black 2 não foram rodados**, porque os saves deles não estão no Laboratório (o programa filho do White é um binário diferente do do Black).
- **O piloto.** Escolhe os seis por tentativa (cada arrasto é conferido pela imagem: o programa recusa o Pokémon com golpe de HM e as vagas vazias), responde às perguntas achando os botões SIM pela cor, joga o minijogo até a tela voltar à grade verde-água e acaba de um de dois jeitos: com a pergunta "Would you like to use Poké Transfer again?" (a resposta é NÃO) ou, quando sobram menos de seis Pokémon no save de origem (o do SoulSilver do usuário tem 15), **sem ela**, em "Poké Transfer will close"; o piloto reconhece o fim pelos dois saves pararem de mudar. `par_transfer.py` passou a usar um ponto de encontro por pasta (dá para rodar vários pares ao mesmo tempo).
- **F6.8 não feita.** Comparar com o melonDS exigiria a BIOS e o firmware do aparelho (a segunda instância dá a partida pelo firmware) e a decisão D4 só aceita dumps do próprio usuário, que não existem nesta máquina; fica registrada em [limitacoes-e-futuro.md](limitacoes-e-futuro.md).
- **Interface (D5 a).** Item "Enviar pelo Poké Transfer" no menu do DS (chamava-se "Receber Poké Transfer" até 2/12/2026: o nome descrevia o papel no Download Play, não o que o jogador faz, e confundia, porque o jogo de geração 4 é quem envia os Pokémon): liga o modo de recepção só nesta sessão (não vai para o arquivo de configurações), reinicia o jogo e precisa do "Sem fio local" ligado. **Falta (F7.5):** o launcher oferecer o Poké Transfer (D5 b).

### F7. Endurecimento (G)

| # | Tarefa | Pronto quando |
| --- | --- | --- |
| F7.1 | Desempenho: se a F0.7 ou a F2.8 pedirem, **janela larga enquanto os dois chips estão desligados** (cada lado avisa que o seu chip está desligado e quanto tempo a ligação leva antes de transmitir; o limite volta a W no primeiro aviso de ligação). Exige prova escrita **[Opus revisa]** de que nenhum quadro sai antes de o par saber | o par sustenta 1x com folga em todas as cenas; as trocas continuam iguais e reprodutíveis |
| F7.2 | Pausa e queda do par: menu aberto no meio da troca; fechar uma janela no meio; reconectar | nenhuma queda do motor; o outro jogo mostra o erro dele; reconectar funciona |
| F7.3 | Fuzz: mensagens com carga aleatória no `dslink_test`; programas de ARM7 aleatórios escrevendo no chip, sob ASan e UBSan | 0 relatórios |
| F7.4 | Mutação completa (`nds`, comum) e sanitizadores nas cenas de dois processos | todos pegos; 0 relatórios |
| F7.5 | Launcher, se D5: "inserir cartucho de GBA" e "receber Poké Transfer" | `launcher-test` e `launcher-ui-test` passam |
| F7.6 | Outros recursos sem fio com dois jogadores (melhor esforço): troca de recordes, Poffin, concurso, Musical, Entralink | lista do que funciona e do que não, em `conexao-entre-janelas.md` |
| F7.7 | Janelas reais: duas janelas do DS no Windows (teste manual do usuário, roteiro escrito) e `e2e-link` no Linux | roteiro cumprido |
| F7.8 | Verificação cruzada final: todas as matrizes (F3.5, F4.5, F5.7, F6.7) de novo no build final, duas rodadas cada; hashes dos saves do usuário | tudo conferido |
| F7.9 | Documentos finais: `decisoes.md`, `conexao-entre-janelas.md`, `limitacoes-e-futuro.md` (o que ficou de fora: mais de dois, IR, internet), `requisitos.md` (NDS-08 a NDS-10, LNK), `criterios-de-criacao.md` (a linha do DS: "Wi-Fi mínimo" vira "Wi-Fi local"), `testes-e-verificacao.md`, `jogos.md`, `sistemas/nintendo-ds.md`, `README.pt-BR.md` e `README.md`; `THIRD-PARTY-NOTICES.md` só com exceção | `make docs-check` limpo |

**Estado (1/12/2026): F7.5 feita (D5 b).** O passo 4 do launcher (`launcher/ui`): nos cinco jogos de DS de geração 4, o seletor "Cartucho de GBA" (passa por "Nenhum" e pelos jogos de GBA com build pronta; guarda `cartucho_gba` no `launcher.ini`) e o botão "Enviar pelo Poké Transfer". **Jogar** com um cartucho abre o DS com `--slot2 <executável do jogo de GBA> --slot2-offset <rom_offset do trailer> --slot2-size <rom_size> --slot2-save <save do perfil escolhido do GBA>` (o save de verdade, com a trava do motor); o botão abre com `--perfil N --link --receber-download`. Recusa, com o motivo, o cartucho que está aberto em outra janela ou que perdeu a build. Provas: `launcher-test` (7.017 e 406 verificações, 0 falhas), `launcher-ui-test` (158, 0 falhas: a lógica com ROMs sintéticas de GBA e de DS, e a interface com o mouse) e um ensaio com a ROM de verdade: o executável do Emerald montado como o launcher monta, usado como cartucho do Platinum (`PALPARK_GBA_FAIXA`), deixa o save do GBA e o do DS **idênticos byte a byte** aos da migração com o `.gba`. O ensaio do uso real achou três defeitos do receptor, **corrigidos**: (1) `--receber-download` procurava o ponto de encontro `nds4` (o do DS de geração 4) em vez do `nds5` onde o Black e o White distribuem, e só funcionava porque os testes davam o mesmo `--link-sock` aos dois; (2) dois jogos no mesmo perfil têm o mesmo endereço MAC (`00:09:BF:00:00:<perfil>`) e se recusam, o que impedia o uso real (o save de verdade dos dois está no perfil 1): o receptor passou a ter `00:09:BF:00:01:<perfil>`; (3) o MAC fica no bloco de Wi-Fi do firmware, cujo CRC16 a biblioteca WL confere, e mudar o MAC sem refazer o CRC dava "Communication error" (o teste do `engine_test` agora confere o CRC). Medido com `transfer_todas.py --perfil1` (os dois jogos no perfil 1 e cada um no ponto de encontro padrão, sem `--link-sock`): Black e White 2 com Platinum e SoulSilver, 4 de 4. `engine_test` de 932 para 956 e 3 mutantes `dlplay-mac-*` pegos. **Falta:** o AppImage do launcher (Linux, no contêiner) e a validação no Linux (F7.7).

**Estado (1/12/2026): F7.2, F7.3, F7.6, F7.8 e F7.9 feitas no que os saves e a máquina permitem; ficam a F7.7 e o AppImage.**

- **F7.2, queda e reconexão.** A queda do par na Union Room (4 de 4) e a reconexão com processos contínuos (3 ciclos para cada lado) estão provadas; a reconexão pelo modo remoto não vale (ver [conexao-entre-janelas.md](conexao-entre-janelas.md)). Não testado: o menu (Esc) aberto no meio de uma troca.
- **F7.3, fuzz.** Três fuzz com semente fixa no `engine_test` (de 956 para 964 verificações): o chip do Wi-Fi (80 rodadas, 34.454 acessos de 8, 16 e 32 bits, 5.686 quadros do ar e 7.530 eventos), o cliente do Download Play (150 rodadas, 34.272 quadros aleatórios; 98 rodadas aceitaram o distribuidor, 81 aceitaram um quadro RSA e 5 completaram o programa) e o slot 2 (16 rodadas, 48.000 acessos nas duas CPUs com comandos de Flash certos e quebrados, e 154 combinações de deslocamento e tamanho ao carregar a ROM, de 0 a 2^64-1). **Achou um defeito real em `dlplay.c`:** `take_rsa` gravava os tamanhos do quadro RSA em `d->rsa` antes de checar se já havia um RSA aceito, então um segundo quadro RSA com outros tamanhos mudava o limite de `take_packet` e o último pacote do ARM9 escrevia além do buffer alocado com os tamanhos do primeiro (`memcpy` fora do limite, pego pelo ASan e, sem ele, uma queda). Em uso normal o quadro repetido é idêntico e o defeito nunca apareceu. Corrigido (o quadro é lido para uma cópia e só vale o primeiro; falha de alocação libera o que foi alocado), com um teste de regressão e o mutante `dlplay-rsa-novo-reescreve-o-mapa`, pego. Sob ASan, UBSan e LeakSanitizer no WSL: `engine_test` 964 e `dslink_test` 118 `ok:`, 0 relatórios, nenhuma sobra em `/dev/shm`. **Não feito:** programas aleatórios de ARM7 (o fuzz do chip é por acessos ao barramento, não por instruções).
- **F7.4.** Mutantes novos, todos pegos: 1 do `dlplay`, 15 do idioma do menu e 15 dos avisos e do título da conexão (7 do `link.c` no Game Boy, no Color e no GBA; 8 do `dslink.c` e do `wifi_ar.c` no DS). A conferência dos textos achou 10 mutantes que já não casavam com o código, de etapas anteriores (`stat-modo3-duracao` do Color, `fundo-religar-conta` e `fundo-sem-contagem` do GBA, cujo texto aparece 2 vezes porque o caminho de "ninguém verá a linha" do turbo repete a conta, e 7 do 3DS); todos foram atualizados e rodados, e **foram pegos**, menos o `svc-bloco-sem-permissao` do 3DS, que escapava porque nenhum teste conferia a permissão pedida no `MapMemoryBlock`: o teste foi acrescentado e o mutante passou a ser pego. A conferência dos textos de todos os mutantes dos cinco sistemas dá 0 pendências. A mutação completa do `nds` e do código comum não foi refeita inteira.
- **F7.6, outros recursos sem fio.** Ver [conexao-entre-janelas.md](conexao-entre-janelas.md): Greet, Draw e Records da Union Room da geração 4 (Diamond e Pearl) funcionam; Entralink funciona ao ar livre e o Xtransceiver não achava o par (resolvido em 7/12/2026: ver N2 em pendencias-ate-4-janelas-ds-2026-12-02.md); Poffin, concurso e Musical ficam sem prova.
- **F7.8, verificação cruzada (duas rodadas, a segunda com os executáveis finais já com o idioma).** Só com os jogos cujo save de hoje ainda está diante dos balcões da Union Room (o Platinum, o Black e o White 2 foram reposicionados para o Pal Park e o Poké Transfer): **troca da geração 4** 16 de 16 pares (Diamond, Pearl, HeartGold e SoulSilver entre si e cada um com ele mesmo), **batalha da geração 4** 16 de 16, **troca da geração 5** 4 de 4 e **batalha da geração 5** 4 de 4 (White e Black 2), nas duas rodadas; **Pal Park 25 de 25** (o save do GBA idêntico ao do melonDS nos 25 pares) e **Poké Transfer 10 de 10** com os executáveis finais. O par HeartGold × HeartGold falha no relógio de partida padrão (12:00) nas duas rodadas e passa nos relógios 12:01 e 12:02: o que falha é o piloto que persegue o avatar (os dois jogos estão na Union Room e se veem), não a troca. **Os hashes dos 25 saves do usuário são os mesmos antes e depois.** As matrizes que dependem do Platinum, do Black e do White 2 na Union Room não foram refeitas (os saves não estão mais lá).
- **F7.9, documentos.** README (inglês e português), `criterios-de-criacao.md` ("Wi-Fi local"), `decisoes.md`, `jogos.md` e `requisitos.md` (UI-17).
- **Faltam:** F7.7 (o roteiro manual das duas janelas reais no Windows e o `e2e-link` no Linux com o Pal Park, o Poké Transfer e o launcher), o AppImage do launcher e as matrizes com Platinum, Black e White 2 na Union Room.

**Regressão:** 6.0 completa, com as quatro baterias de troca do Game Boy, do Color e do GBA.

## 7. Modelo de ficha de tarefa para o Sonnet

Cada tarefa da seção 6 vai ao Sonnet com este texto preenchido (o que está entre `<>`):

```text
TAREFA <F?.?>: <título>                                   Tamanho: <P/M/G>   Revisão: <nenhuma / Opus revisa / Opus decide antes>

CONTEXTO
Projeto ROM Capsule (E:\Documentos\Code\ROM-Capsule), motores em C, GPL-3.0 ou posterior. Plano: docs/plano-conexao-ds-2026-11-17.md
(leia as seções 2, 4 e a da fase <F?>). Estado de partida: <commit>. O que já existe e importa: <arquivos e funções>.
Ficha de comportamento: <seção ou arquivo>; vetores de teste: <arquivo>.

O QUE FAZER
<descrição em passos curtos>

ARQUIVOS
Pode mudar: <lista>. Pode criar: <lista>. Não toque: tudo o mais (em especial saves do usuário, docs/referencia/, outros sistemas).

REGRA DE INDEPENDÊNCIA (obrigatória)
- Fontes permitidas: GBATEK, a ficha de comportamento, os vetores medidos, os logs do nosso motor, o código do nosso repositório.
- Proibido abrir no clone do melonDS: Wifi.cpp, WifiAP.cpp, net/LocalMP.cpp, GBACart.cpp, NDSCart*.cpp, GPU.cpp, SPI_Firmware.cpp.
  (Tarefas de oráculo: só as interfaces Platform.h, NDS.h, Args.h, GBACart.h, net/MPInterface.h.)
- Nada de copiar nomes internos, estrutura, comentários ou ordem de código de emulador nenhum. Constante de hardware: cite o GBATEK.
- Nada roda de dentro do clone. O oráculo compilado fica em <SCR>/melon_ref/ (fora do clone e do repositório).
- Travou (vetor que não fecha, GBATEK omisso, comportamento que só o código da referência explicaria): PARE e relate (formato abaixo).
  Não procure a resposta no código da referência.

TESTE QUE PROVA
- Nível 1: <testes de unidade novos, com os valores da ficha>.
- Nível 2/3/4: <programa sintético, cena, comparação; comando exato>.
- Mutante novo: <nome> em <mutations.py>, pego por <teste>.
- Regressão: seção 6.0 do plano, itens <lista>.
- Pronto quando: <critério mensurável copiado da tabela da fase>.

NÃO FAZER
- Não usar os saves do usuário: só cópias em build/saves_usuario/ ou em pastas temporárias; conferir os hashes da origem no fim.
- Não mudar o comportamento sem par/sem cartucho (capturas 60/60 têm de continuar IGUAIS).
- Não mudar os bytes do link de Game Boy, Color e GBA.
- Não rodar "make clean"; não usar rm, sleep ou pkill -f do jeito comum (guia de conformidade, seção 3).
- Não commitar ROM, save, build/ nem binários. Commits em Conventional Commits, um por unidade de trabalho, sem coautoria do Claude.
- Não ampliar o escopo: o que faltar vira nota no relatório.

COMO RELATAR
1. O que foi feito (arquivos, commits).
2. Resultado de cada teste: comando, número de ok, o que falhou.
3. Comparação com o oráculo: igual / diferente (quanto, onde) / não comparado (por quê).
4. Separar: medido, derivado do código, NÃO verificado.
5. Dúvidas e bloqueios (se parou pela regra de independência: o que falta na ficha, qual vetor, o que o GBATEK diz).
6. Porteira de semelhança: resultado do similaridade.py nos arquivos tocados.
```

## 8. Riscos, ordem de ataque e decisões em aberto para o usuário

### 8.1 Riscos gerais

| # | Risco | Chance | Impacto | Como se descobre cedo | Plano B |
| --- | --- | --- | --- | --- | --- |
| R1 | **Custo do lockstep com dois DS**: W de 30,6 µs dá ~65 mil mensagens de tempo por segundo em cada sentido, e o DS já está a ~2,3x do tempo real no HeartGold; o par pode não sustentar 1x | média | alto (injogável) | F0.7 (antes de qualquer outra coisa) | se o inventário (F0.5) mostrar que os jogos só usam preâmbulo longo (192 µs), W pode dobrar; janela larga com os chips desligados (F7.1) antecipada para a F2; fatias maiores entre leituras do socket; **plano B: memória compartilhada no lugar do socket** (4.3, item 6) |
| R2 | **Poké Transfer**: o cliente do Download Play é código do firmware, que não temos; o GBATEK tem lacunas; sem dumps, não há oráculo do melonDS para essa fase | média | alto para a F6, nenhum para o resto | F0.8 e F6.1 (quadros reais do nosso Black) | entregar F0 a F5 e registrar a F6 como não feita; opção A só com decisão do usuário |
| R3 | **Fidelidade de tempo do MP**: ARM7 de 1 ciclo, BIOS HLE, esperas calibradas da WM, `VCOUNT` dos filhos; o jogo desconecta | média | alto | F1.10 (jogos sozinhos), F3.2 (primeira conexão de verdade) | `POKE_DS_TIMING=1` nas cenas; se só passar com ela, D9; comparar o log do "ar" com o executor do melonDS na mesma cena |
| R4 | **Saves de teste**: F5 e F6 precisam de saves depois da história (Pokédex Nacional, Laboratório do Poké Transfer) | alta, se o usuário não os tiver | alto para F5 e F6 | F0.9 | o usuário fornece (D3); senão, F5 e F6 ficam com a prova só até onde os saves permitirem |
| R5 | **O firmware com calibração muda a inicialização da WM** e alguma captura ou cena muda | baixa | médio | F1.4 (fazer logo depois da F1.2) | comparar a imagem nova com o melonDS; se a mudança for só de tempo de carga, o Opus decide; senão, calibração mínima |
| R6 | **Independência**: código do produto parecido com o do melonDS | baixa (com a sala limpa) | alto (obra derivada não declarada) | porteira de semelhança (F0.4) em toda fase | reescrever a partir da ficha; exceção só com o usuário (2.3) |
| R7 | **O executor do melonDS com bastão não completa o MP** (o pai desiste antes da resposta) | média | médio (perde o oráculo de duas instâncias) | F2.6 | regra de fatia até o fim da janela de respostas; ponte (F3.8); verificação manual com o melonDS de janela |
| R8 | **Mudar o MAC afeta saves existentes** | baixa | médio | F0.6 | D2: manter o MAC por perfil e recusar pares com MAC igual, com aviso |
| R9 | **O `dslink.c` diverge do `link.c`** (defeito corrigido numa cópia e não na outra; fluxo do Windows junta bytes errado no DS) e **a guarda do Makefile muda o build do GB, do Color ou do GBA** | baixa | médio (o `link.c` não é tocado, então os outros motores não correm o risco que a primeira proposta tinha) | F2.1 (`dslink_test` com os cenários do `link_test`, no Windows e no Linux), F2.2 (`make -n` dos jogos de GB, GBC e GBA idêntico antes e depois da guarda) | se a guarda não ficar idêntica, o DS passa a ter o seu próprio fragmento de Makefile em `systems/nds/system.mk` |
| R10 | **Determinismo**: o RTC anda com o relógio do PC | certa hoje | médio (cenas que não reproduzem) | F0.3 | relógio emulado nos testes |
| R11 | **Save de GBA do usuário no slot 2**: o Pal Park escreve nele | média | alto (dado do usuário) | F5.5 | gravação atômica, trava compartilhada com o jogo de GBA e cópia de segurança antes da primeira escrita (D5) |

### 8.2 Ordem de ataque (o que testar primeiro para descobrir cedo se algo inviabiliza)

1. **F0.7, custo do lockstep** (R1): se dois DS em par não sustentam 1x nem com W maior, o desenho muda antes de qualquer código do chip.
2. **F0.5, inventário** (R1, R3): confirma que é WM com quadros MP, diz o preâmbulo e a taxa usados (que fixam o W), se há `VCOUNT`, WEP e quais SWIs.
3. **F0.8, Poké Transfer** (R2) e **F0.9, saves** (R4): decidem se F5 e F6 entram no compromisso (D7).
4. **F0.1 e F0.2, oráculo na linha de base**: sem oráculo confiável, nenhuma comparação vale.
5. **F1.4, firmware** (R5), logo depois da F1.2: a única mudança da F1 que pode mexer no que os jogos fazem sem par.
6. **F2.6, executor de duas instâncias do melonDS** (R7): se ele não fecha um MP sintético, a comparação das F3 e F4 passa a ser só de resultado pela ponte ou manual.
7. **F3.2, ver o outro jogador**: o primeiro ponto em que o desenho inteiro é posto à prova com um jogo; só depois dele vale investir nas matrizes.

### 8.3 Decisões em aberto para o usuário

**Respondidas em 18/11/2026: ver a seção 8.4.** A tabela abaixo fica como registro das opções e das recomendações.

| # | Decisão | Opções | Recomendação |
| --- | --- | --- | --- |
| D1 | Pontos de encontro | (a) `nds4` e `nds5` separados, Poké Transfer pelo modo de recepção (automático) ou `--link-sock` comum; (b) um só, `nds` | **(a)**: um par de cada geração pode existir ao mesmo tempo e uma janela de geração 4 nunca se liga por engano a uma de geração 5; é o desenho da Time Capsule |
| D2 | Endereço MAC | (a) por jogo e perfil (os saves existentes passam a ver outro MAC); (b) por perfil, como hoje, e recusa com aviso quando os dois lados têm o mesmo (o jogador abre um deles com `--perfil 2`) | **(a) se a F0.6 mostrar que nada muda no jogo**; senão (b) |
| D3 | Saves de teste | (a) o usuário fornece cópias nos pontos da tabela 5.4; (b) o projeto produz por roteiro ou por edição de save | **(a)**: chegar ao fim da história por roteiro é inviável, e editar save de geração 4 e 5 tem risco |
| D4 | Poké Transfer | opção B (receptor próprio), A (firmware de verdade), C (carga direta), D (conversor de saves); e se o oráculo da F6 pode usar dumps de BIOS e firmware **do próprio usuário**, guardados fora do repositório, nunca distribuídos | **B**, com C só para depurar; dumps no oráculo **sim, se o usuário já os tiver**; sem eles a F6 é aceita sem comparação com o melonDS |
| D5 | Como o jogador põe o cartucho de GBA e recebe o Poké Transfer | (a) linha de comando e um item no menu do DS ("Cartucho de GBA", "Enviar pelo Poké Transfer"); (b) também no launcher ("Jogar com cartucho de GBA", listando as builds de GBA e o perfil) | **(a) na F5 e na F6, (b) na F7**; em qualquer caso, cópia de segurança do save do GBA antes da primeira escrita |
| D6 | Infravermelho (IR do C-Gear, Pokéwalker) | fora; ou uma fase extra, sem oráculo (o melonDS não emula o IR) | **fora**: troca e batalha da geração 5 já saem pelo sem fio na F4 |
| D7 | Compromisso e ordem | (a) aplicar F0 a F4 (troca e batalha), e decidir F5 e F6 com os resultados de F0.8, F0.9 e F4; (b) tudo de uma vez | **(a)** |
| D8 | Mais de dois jogadores | fora (um par); ou N pares no `link.c` (opção original; com a D10, seria no `dslink`) | **fora**: não foi pedido; no desenho original mudaria o `link.c` de todas as gerações |
| D9 | (condicional) Se alguma cena só passar com `POKE_DS_TIMING=1` | (a) ligar a temporização automaticamente enquanto conectado; (b) deixar a cargo do jogador | **(a)**, avisando no título; o custo é um carregamento mais lento só durante a conexão |

### 8.4 Decisões tomadas (18/11/2026)

| # | Resposta do usuário | O que muda no plano |
| --- | --- | --- |
| D1 | `nds4` e `nds5` separados | A seção 4.5 vale como escrita: `SYS_GEN := nds4` no `system.mk` do DS (linha sem comentário) e `LINK_GEN=nds5` nos `game.conf` de Black, White, Black 2 e White 2. Ainda não há build do DS com link, então não há compatibilidade a preservar; depois do primeiro build distribuído, trocar o nome faria builds velhos e novos deixarem de conectar. |
| D2 | decidir depois da medida | A F0.6 entrega o relatório. Regra combinada: se nada mudar no jogo, MAC por jogo e perfil; se mudar, MAC por perfil, recusando par com MAC igual, com aviso. |
| D3 | o usuário fornece as cópias | Na F0.9 o usuário entrega as cópias da tabela 5.4. Por ora só as da F3 e da F4: cada jogo de geração 4 e de geração 5 com pelo menos 2 Pokémon, com acesso à Union Room e ao Colosseum, parado diante do balcão. Vão para `build/saves_usuario/` com o `SHA256SUMS` da origem; os originais nunca são alterados. |
| D4 | receptor próprio do Download Play (opção B) | Registrada para a F6, que só entra se a D7 mudar. Fica em aberto, para essa hora, se o oráculo da F6 pode usar dumps de BIOS e firmware do próprio usuário. |
| D5 | não perguntada | Só importa se a F5 ou a F6 entrar. |
| D6 | infravermelho fora | O IR do C-Gear e o Pokéwalker ficam fora do escopo (seção 1). |
| D7 | F0 a F4 agora | F5 e F6 em espera; a decisão sobre elas usa os resultados de F0.8 (Poké Transfer), F0.9 (saves) e da F4. As duas fases continuam descritas na seção 6, sem prazo. |
| D8 | um par agora; mais de dois documentado, com **teto de 4 janelas** (pedido de 18/11/2026, igual aos 4 perfis do projeto) | Seção 4.10: caminho futuro para 3 a 4 janelas, com estruturas para até 3 pares e a recomendação de indexar as respostas dos filhos desde a F1; só o par 0 fica ativo. A F7 repete o registro em `limitacoes-e-futuro.md`. |
| D9 | condicional | Não disparada. Só se alguma cena passar apenas com `POKE_DS_TIMING=1`. |
| D10 | link próprio do DS (`systems/nds/src/dslink.c`), com o `common/src/link.c` intacto | Seções 4.3, F2.1, F2.2, F2.9, F7.3, R9 e o Apêndice B reescritos. A prova de isolamento é o `git diff` vazio no `link.c` e `link.h` e o `make -n` dos jogos de GB, GBC e GBA idêntico antes e depois da guarda do Makefile. Custo aceito: cerca de 400 linhas parecidas, com o `dslink_test` repetindo os cenários do `link_test`. |

**Próximo passo:** o usuário dar a partida na F0 e entregar as cópias de saves da F3 e da F4 (F0.9). A F0 começa pelas medidas que podem inviabilizar o plano
(F0.7, custo do lockstep, e F0.5, inventário do que os jogos fazem com o Wi-Fi), na ordem de ataque da seção 8.2.

## 9. Apêndices

### Apêndice A: ponteiros no melonDS

Só para o especificador e o construtor do oráculo consultarem comportamento (seção 2.2). Commit `906e9ebb27da8c6a715cd7abab4abfe8a8d29427`, caminhos a
partir de `src/`. Nenhum trecho foi copiado para este plano.

| Assunto | Onde |
| --- | --- |
| Interface de várias instâncias (`MP_Begin` a `MP_RecvReplies`) | `Platform.h:299-307` |
| Interface do transporte e tempo limite padrão de 25 ms | `net/MPInterface.h:46-77` (o valor em `:73`) |
| Envio genérico, recepção com e sem bloqueio, espera das respostas, descarte de resposta velha (32 µs) | `net/LocalMP.cpp:152`, `:211`, `:299`, `:334` |
| Tamanhos das filas e do maior quadro (`0x948`) | `net/LocalMP.h:37-39` |
| Argumentos de uma instância (firmware, BIOS, cartuchos) | `Args.h:86` |
| MAC padrão e campo do MAC no firmware | `SPI_Firmware.h:37`, `:287` |
| Chip: reinício, evento periódico de 8 µs | `Wifi.cpp:106`, `:319`; `Wifi.h:185` |
| Energia e início e fim do multijogador | `Wifi.cpp:331` (`MP_Begin` e `MP_End` em `:357` e `:365`), `:462` |
| Interrupções | `Wifi.cpp:376-453` |
| Preâmbulo por taxa | `Wifi.cpp:570` |
| Envio de um quadro, canal no quadro, tipos de envio | `Wifi.cpp:607` (`:651`, `:659-675`) |
| Posições de transmissão: LOC, comando, beacon; disparo | `Wifi.cpp:680`, `:700`, `:738`, `:757` |
| Respostas MP do filho e ACK do pai | `Wifi.cpp:802`, `:835`, `:896` |
| Fases da transmissão e janela de respostas do pai | `Wifi.cpp:945` (espera em `:957-968`, chamada de `MP_RecvReplies` em `:1064`) |
| Recepção, fim da recepção, resposta do cliente, filtro de canal | `Wifi.cpp:1217`, `:1245`, `:1523`, `:1564` (`:1613`) |
| Temporizadores de milissegundo e microssegundo | `Wifi.cpp:1733`, `:1759` |
| Canal pelos registradores do rádio e a tabela do firmware | `Wifi.cpp:1944` (tabelas lidas em `:159-184`) |
| Leitura e escrita dos registradores | `Wifi.cpp:2006`, `:2109` |
| Escrita em `VCOUNT` e a ordem das operações no começo da linha | `GPU.cpp:391-495` (chamadas), `:1376` (`SetVCount`), comentário em `:1217-1235` |
| Cartucho de GBA: classes, Flash (identificação Sanyo, leitura, escrita) | `GBACart.h:61-302`; `GBACart.cpp:216-217`, `:349`, `:379` |
| IR do cartucho (só ID e repasse; "TODO") | `NDSCart/CartRetailIR.cpp:86` |
| Os nossos executores que já implementam `MP_*` vazias | `docs/analise-referencias-2026-10-18/ds/fuzz_ds_mel.cpp:73-81` (do nosso repositório) |

### Apêndice B: arquivos do repositório que as fases tocam

| Arquivo | Fases | O quê |
| --- | --- | --- |
| `systems/nds/src/wifi.c` | F0, F1 | log; registradores, energia, interrupções, contador, canal |
| `systems/nds/src/wifi_mac.c` (novo) | F1 | TX, RX, MP |
| `systems/nds/src/wifi_ar.c` (novo) | F1, F2 | modo de teste; ponte com o link |
| `systems/nds/src/slot2.c` (novo) | F5 | ROM e Flash do GBA |
| `systems/nds/src/dlplay.c` (novo) | F6 | receptor do Download Play e partida |
| `systems/nds/src/nds.h` | F1, F2, F5, F6 | estruturas, `EV_WIFI`, `link_waiting`, `Link` na máquina |
| `systems/nds/src/sys.c` | F0, F1, F2, F6 | agenda, `VCOUNT`, gancho do link, partida do programa recebido |
| `systems/nds/src/mem.c` | F0, F1, F5 | log, `VCOUNT`, slot 2, `EXMEMCNT` |
| `systems/nds/src/cart.c` | F0, F1, F2 | relógio emulado, firmware com calibração, MAC |
| `systems/nds/src/bios.c` | F0 | log dos SWIs |
| `systems/nds/src/main.c` | F0, F2, F3, F5, F6 | `--dump`, `--link`, laços, menu, `--slot2`, `--receber-download` |
| `systems/nds/src/machine.h` | F3 | `HAS_LINK 1` |
| `systems/nds/system.mk`, `Makefile`, `games/Pokemon-{Black,White,Black2,White2}/game.conf` | F2 | `SYS_GEN`, `LINK_GEN`, `SYS_LINK_WINDOW` |
| `systems/nds/src/dslink.c`, `systems/nds/src/dslink.h` (novos) | F2, F3 | link próprio do DS (D10); `common/src/link.c` e `link.h` **não são tocados** |
| `common/src/menu.c` | F3 (se preciso) | texto do item |
| `systems/nds/tests/dslink_test.c` (novo), `common/tests/e2e_link.py` | F2, F3 | cenários do `link_test` e a carga; DS no `e2e-link` (só se o script servir sem mudar o `link.c`) |
| `common/mutations.py`, `systems/nds/mutations.py` | todas | mutantes novos, os do `dslink` em `systems/nds/mutations.py`; `common/mutations.py` só se algum arquivo comum mudar |
| `systems/nds/tests/engine_test.c`, `engine_progs.txt`, `engine_progs.h`, `input_test.c` | todas | testes |
| `docs/analise-referencias-2026-10-18/ds-wifi/` (nova), `independencia/` (nova), `cenas/` | todas | oráculo, porteira, cenas, verificadores |
| `launcher/` | F7 (se D5) | interface do slot 2 e do Poké Transfer |
| `docs/decisoes.md`, `conexao-entre-janelas.md`, `limitacoes-e-futuro.md`, `requisitos.md`, `sistemas/nintendo-ds.md`, `testes-e-verificacao.md`, `jogos.md`, `criterios-de-criacao.md`, `arquitetura.md`, `frontend-e-configuracoes.md`, `README.pt-BR.md`, `README.md` | F2 a F7 | documentação |
| `THIRD-PARTY-NOTICES.md` | só com exceção aprovada | seção 11 |

### Apêndice C: glossário

| Termo | Significado |
| --- | --- |
| WM | Wireless Manager, a biblioteca de sem fio local do NitroSDK (no ARM7 do jogo, com a parte de cima no ARM9): procura, anuncia, associa e troca dados entre um pai e até 15 filhos |
| MP | modo multijogador do chip: o pai manda um **comando** a cada ciclo, cada filho responde automaticamente no seu intervalo com dados já preparados, e o pai fecha com um **ACK**; o hardware cuida do tempo |
| KeyShare e DataSharing | camadas da WM em cima do MP para dividir entradas (teclas) ou um bloco de dados entre todos a cada quadro; usadas em jogos que rodam em passo com os outros |
| Beacon | quadro periódico do pai que anuncia a rede e o jogo (identificador do jogo, nome); os filhos o acham ao varrer os canais |
| AID | número de associação de cada filho; escolhe o intervalo da resposta MP |
| Union Room | sala do Centro Pokémon (gerações 3 a 5) onde jogadores próximos se veem e trocam, lutam, conversam |
| Colosseum | sala de batalhas por cabo ou sem fio (na geração 4, sem fio no 2º andar do Centro Pokémon) |
| C-Gear | aparelho da geração 5 na tela de baixo, com os modos "Wireless" (sem fio local), "IR" (infravermelho) e "Wi-Fi" (internet) |
| Entralink | modo sem fio da geração 5 que liga os mundos de vários jogadores |
| DWC/WFC | Nintendo Wi-Fi Connection: o serviço pela internet (desligado); fora do escopo |
| DS Download Play | modo em que um DS manda um programa pelo ar para outro DS sem o cartucho daquele jogo; o receptor é o menu do DS (firmware) |
| Slot 1 e slot 2 | a entrada do cartucho de DS e a do cartucho de GBA (só DS e DS Lite) |
| Pal Park | parque da geração 4 que recebe, 6 por vez, Pokémon migrados de um cartucho de GBA no slot 2 |
| Poké Transfer | laboratório da geração 5 que recebe, 6 por vez, Pokémon de um jogo de geração 4 por Download Play |
| Lockstep, janela W | as duas máquinas só avançam até o tempo do par mais W; todo evento leva pelo menos 2W para valer do outro lado |
| Ficha de comportamento | a especificação de uma peça escrita pelo especificador (seção 2.2), com os vetores de teste medidos no oráculo |
| Porteira de semelhança | a medida de janelas de tokens entre os nossos arquivos e os da referência, rodada no fim de cada fase |
