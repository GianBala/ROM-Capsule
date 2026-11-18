# Nintendo 3DS: tudo o que falta para a paridade com o Azahar e a experiência fiel

Lista de trabalho do motor `systems/3ds`, escrita em 31/10/2026. O estado atual e o que já existe estão em [nintendo-3ds.md](nintendo-3ds.md); aqui
está só o que **falta**, na ordem em que deve ser feito, com o critério de pronto de cada item.

**O que "paridade" quer dizer aqui.** Os outros motores (GB, GBC, GBA, DS) reproduzem o console de forma verificada: comparação contra uma referência
(0 pixels de diferença nos quadros, som conferido por RMS/pico/espectro), testes de CPU, mutações, sanitizadores, capturas determinísticas, AppImage e
`.exe`. Para o 3DS a referência é o **Azahar 2126.2** (`E:\Emuladores\Azahar 2126.2 - 3DS`), usado como oráculo (só medição; nenhum código dele entra no
repositório). Paridade = os 8 jogos fazem, no nosso motor, o que fazem no Azahar, do título até salvar e continuar, com imagem e som equivalentes e
com tudo isso **medido**, não suposto.

**Legenda de prioridade:** P0 = bloqueia qualquer jogo de chegar ao jogo de verdade; P1 = fidelidade visível/audível; P2 = experiência e
acabamento; P3 = polimento. **Estado:** ☐ não começou, ◐ parcial, ☑ feito (só para contexto).

---

## 0. Método e infraestrutura de verificação (fazer primeiro, destrava o resto)

Sem isso, os outros itens não têm como ser dados como prontos.

- ☐ **P0 – Captura atômica do Azahar.** Hoje fila GX, memória e alvo de renderização são lidos em instantes diferentes, e a comparação
  (`golden`) sai inválida (o alvo pode ser de outro quadro). Criar um procedimento único: ler a fila GX, as listas de comandos, a FCRAM/VRAM e o alvo no
  mesmo quadro (travar pelo contador de VBlank da memória compartilhada do GSP e repetir até duas leituras consecutivas baterem). Salvar o resultado como
  arquivo de "ouro" por cena (fora do repositório, como as ROMs).
- ☐ **P0 – Harness `golden` oficial** no `systems/3ds/tests` (ou `scripts/`): carrega uma captura, reexecuta fills + listas no nosso motor e compara
  com o alvo do Azahar pixel a pixel, imprimindo o primeiro pixel diferente, o desenho responsável e o estado do PICA nele. Hoje é só um rascunho no
  scratchpad.
- ☐ **P0 – Atalho do Azahar documentado e reproduzível.** Script versionado (`systems/3ds/scripts/azahar-*.py`) que ajusta o `qt-config.ini` com o
  Azahar fechado (`enable_rpc_server` e `graphics_api=0`, incluindo as linhas `\default`), abre o jogo, espera ~5 s, lê a memória e **restaura a
  configuração original** do usuário (cópia em `%TEMP%`). O Azahar reescreve o arquivo ao abrir e ao fechar.
- ☐ **P0 – Quadro parado dos dois lados.** Mecanismo para levar nosso motor e o Azahar ao mesmo ponto lógico (mesma tela, mesma fase da animação):
  por exemplo, comparar pelo contador de quadros da cena do jogo, ou injetar o mesmo estado (`POKE`) e fixar o relógio (`--clock`/`FIXTIME`). Sem isso
  o "37.365 pixels diferentes" da tela de idioma continua sendo só um teto.
- ☐ **P1 – Referência de som.** Gravar o áudio do Azahar (loopback ou saída do DSP) em pontos fixos e comparar com `--wav` do nosso motor: RMS, pico,
  ausência de clipping e espectro por faixa (mesmo critério do DS).
- ◐ **P1 – Painel de status em `docs/`** (5/11/2026): a tabela por jogo × cena está em [../jogos.md](../jogos.md#painel-de-status-do-3ds-5112026) (abre, abertura e título, nome do jogador, mundo, batalha,
  menu, salvar e continuar), com "visto / parcial / defeito conhecido / não alcançado". **Falta:** preenchê-la de verdade, o que depende de passar da primeira cena em cada jogo (itens 1 e seguintes).

## 1. Cenas que hoje saem erradas (corrigir com o método do item 0)

Para cada uma: capturar do Azahar (item 0), reexecutar no nosso motor, achar o primeiro desenho/registro/serviço que diverge, corrigir, **acrescentar
teste e mutação**.

- ◐ **P0 – X e Y: modelos 3D e fundo verde-água da tela de título.** **Feito em 3/11/2026:** o sentido do culling de faces estava ao contrário (quase todo modelo 3D do
  X e do Y usa `cull=2`), então a cena inteira sumia; com a correção aparecem o chão em grade e a cúpula da abertura (teste de regressão e duas mutações no `engine_test`).
  **Falta (a confirmar):** possivelmente o Professor Sycamore e os outros modelos com iluminação (`light=1`), que geram zero fragmentos em muitos desenhos: o shader de vértices deles foi
  desassemblado (chamadas, bones indexados por `a0`, `LOOP`, `IFU/IFC`) e o interpretador o executa de forma coerente, então a causa provável é a falta da iluminação por
  fragmento e/ou o dado dos vértices; o fundo verde-água do título e o desenho extra de 512x256 da lista do Azahar seguem sem causa. Dump de shader e uniformes: o rastro
  de GPU (`GPUFROM`/`GPUTO`) imprime `[sh]`, `[shcode]`, `[desc]` e `[unif]` por desenho, e `scratchpad/shdis.py` o desassembla. **Medido em 3/11/2026** (X, quadros 1500 e 1501, com um despejo local dos vértices, não versionado): dos 12 desenhos com iluminação, 8 geram 0 fragmentos. Em um deles (o 8º, 90 vértices) o shader é o de modelos com ossos, mas **todos os vértices têm índice de osso 0 e peso 0, e a matriz do osso 0 (`c25..c27`) só tem translação (rotação e escala zero)**, que é o jeito comum de **esconder** uma peça; ao menos esse desenho pode estar certo. Em 5 dos 6 que listei o primeiro vértice sai com w negativo (atrás da câmera, recortado). **Não há evidência de que falte algum modelo**: o "Sycamore ausente" era uma suposição minha, e não sei se ele aparece nesse trecho da abertura. Para decidir é preciso ver a mesma cena no Azahar (a pergunta mais barata, para quem vê o jogo: o que aparece na tela de cima durante "I am Augustine Sycamore…"?).
- ☑ **P0 – Omega Ruby e Alpha Sapphire: cena 3D/2D de abertura (Birch no palco).** **Resolvido em 5/11/2026:** a causa era o endereço de textura na VRAM física lido do FCRAM (veja "Terceira causa" em nintendo-3ds.md); o Professor Birch aparece no palco sob o holofote ("My name is BIRCH.", quadro 1.499) e a apresentação segue em 3D até o quadro 4.599 (floresta, Tropius, céu com um pássaro). **Também em 5/11/2026:** o erro fatal (`err:f`) do Omega Ruby depois do nome vinha do `svcCreateMemoryBlock` com a ordem dos registradores errada (e de `ControlMemory` PROTECT que perdia o ponteiro da página); corrigidos, o jogo passa do nome e chega ao AreaNav dentro do caminhão (quadro 9.500), onde só o A não o move; com os direcionais a porta abre, o jogador desce e a Mãe fala em Littleroot ("A! You're here at last!", quadros 10.200 a 12.390). Depois o jogo leva o jogador para dentro da casa (Mãe, Machoke da mudança) e, no quadro 14.000, ele ganha o controle com o AreaNav "Littleroot Town" na tela de baixo (a tela de baixo preta nas cenas é do jogo); o Alpha Sapphire dá as mesmas capturas. Falta andar fora, a escolha do inicial e comparar com o Azahar. Texto original:  A caixa de diálogo aparece, o fundo fica preto. Verificar se o jogo
  emite desenhos (lista de GX) e se o nosso rasterizador os apaga; se não emite, achar o serviço/estado que falta. Comportamento depende dos segundos
  do relógio (`FIXTIME` para reproduzir).
  **Medido em 5/11/2026 (`--headless --threads`, quadro 2.500):** nenhuma thread gira nem fica sem CPU: todas estão em esperas comuns (árbitros, notificações do `srv:` e do `APT:A`, a interrupção 2 do DSP) e só a do VBlank
  está pronta; **não é o problema de agendamento do X/Y**, então a cena preta vem do desenho ou do estado, não de thread faminta.
- ☑ **P0 – Sun, Moon, Ultra Sun e Ultra Moon: janela da conversa cinza.** **Resolvido em 5/11/2026:** o Professor Kukui aparece animado na janela. Duas causas de endereçamento: o endereço do buffer do salto de comandos é virtual linear nesses jogos e o alvo de renderização do modelo (VRAM física) era lido como virtual (veja "Terceira causa" em nintendo-3ds.md). Depois da pergunta da foto do Passaporte (que **não** bloqueia: com direcionais e A o jogo segue; a câmera não é pedida) vêm a escolha do avatar (grade de 8 retratos), "You OK with the one you chose, yeah?", o nome pelo toque e as cenas 3D de Alola (a Lillie correndo na estufa de vidro, até o quadro 12.390); falta passar dessa abertura. Texto original: **Medido em 5/11/2026 (Sun, quadros 2.000 a 2.003, com o salto de buffer):** o jogo desenha só interface na tela de cima (fundo, ícones, barra de título e texto), **nenhum modelo 3D** nem outro alvo de renderização; o cinza é a cor da limpeza do alvo; **nenhuma chamada a `cam:u`** nos 2.000 primeiros quadros (só na pergunta da foto, ~4.600, a janela vira o visor da câmera, que não é emulada). O jogo não emite desenhos 3D para ele. Comparar a sequência
  de serviços/IPC e de comandos GX com a do Azahar; suspeitos: carregamento assíncrono de recursos (threads de leitura de arquivo, `fs` com
  `ReadFile` paralelo), `gsp` (ordem das interrupções PSC/PPF/P3D), páginas compartilhadas, `hid`, SD/`ExtSaveData`.
  **Medido em 5/11/2026 (`--headless --threads`, quadro 3.000, Sun e Ultra Sun):** todas as threads esperam em árbitros ou em notificações e só a do VBlank está pronta; **nenhuma gira nem fica sem CPU**, então não é
  thread faminta (o descarte vale para o agendamento: o carregamento assíncrono continua suspeito por outras razões). Os comandos do `gsp::Gpu` sem implementação nessa cena (identificados pela tabela pública, não conferidos no Azahar) são `FlushDataCache` (1.498
  vezes), `StoreDataCache` (178), `AcquireRight` e `SetLcdForceBlack` (1 cada): cache e posse da GPU, que não mudam o que se desenha num motor que não tem cache.
- ◐ **P0 – Passar da primeira cena em todos os 8 jogos.** **Estado em 6/11/2026 (só por capturas, sem comparação com o Azahar):** o X e o Y passam do nome, andam pelo quarto, descem a escada e chegam à sala com a Mãe falando do espelho; o Omega Ruby e o Alpha Sapphire passam do nome, do caminhão de mudança e da saída (a Mãe em Littleroot) e entram na casa, onde o jogador ganha o controle no quadro 14.000 e **anda até a mesa de jantar**; o Sun passa do nome, das cenas 3D de Alola (a Lillie na estufa), do **logotipo do jogo** e da vista aérea de Melemele e da **Mãe com um Meowth**, e chega à **casa de Alola à noite** e ao **quarto do jogador** (quadro 19.990, com listras verdes verticais que podem ser efeito do jogo ou defeito de renderização); o Moon, o Ultra Sun e o Ultra Moon chegam ao nome do jogador. **Nenhum chegou ainda** ao mundo aberto fora das cenas iniciais, a uma batalha ou a salvar pelo menu do jogo. Antes (3/11/2026): os 8 chegavam à primeira cena e paravam ali (teclado de nome, texto do Birch, título).
  Meta por jogo: criar personagem, entrar no mundo, andar, abrir o menu, iniciar uma batalha, salvar, fechar e continuar do save. Cada passo falho vira
  uma pendência numerada nesta lista. **Medição (3/11/2026):** o executor de roteiro (`--headless --roteiro`, em [nintendo-3ds.md](nintendo-3ds.md), parágrafo "Roteiro de jogo") está feito e o roteiro do X (`3ds/roteiros/X/abertura.txt`, fora do repositório) chega a **4 de 5 passos**, falhando na caixa que deveria abrir depois de "We live together…". **Falta:** os roteiros dos outros 7 jogos, condições de memória (endereços achados comparando com o Azahar) e ir além da primeira cena.
- ☐ **P1 – Diferença de pixels na tela de idioma do X** (37.365 de 96.000) e em todas as telas estáveis: reduzir a 0 onde o PICA for determinístico, ou
  documentar a causa residual (ver itens 2 e 3).
- ◐ **P1 – Determinismo entre execuções** (5/11/2026): no motor, `time(NULL)` só é lido ao fixar o relógio do console; depois o tempo do jogo é a soma de ticks emulados. Com `--headless --clock` eram duas
  leituras (uma para calcular o deslocamento e outra dentro de `n3ds_set_clock`): se o segundo virasse entre as duas, o jogo começava 1 s depois. Hoje é um instante só (`n3ds_set_clock_at`, testado com
  valor exato; 2 verificações e 3 mutações `relogio-*`). O resto do motor não lê o relógio do PC (busca por `time(`, `SDL_GetTicks` e `rand`: só o `main.c` usa para o ritmo e as estatísticas). **Evidência:** as 24
  capturas saem idênticas à base em execuções de dias diferentes e depois de cada mudança que não devia alterar o desenho (3/11 a 5/11/2026), com a rasterização em 8 threads. **Falta:** provar que o resultado
  não depende do número de threads do pool (não há como fixá-lo sem mexer no código) nem de endereços do host, e o Omega Ruby **sem** `--clock`, que começa na hora do PC e por definição não se repete.

## 2. GPU PICA200 (fidelidade visual)

Recursos ainda **não implementados** em `pica.c`/`gpu.c` (cada um precisa de teste sintético, comparação com o Azahar e mutação):

- ◐ **P1 – Iluminação por fragmento** (3/11/2026): feita em `pica_light.c` (luzes, tabelas, oito configurações, geometria, dois lados, quatérnion; 17 verificações e 11 mutações `luz-*`) e ligada ao combinador; a abertura do X mostra agora a pintura com os Pokémon. **Falta:** sombras (`enable_shadow`), mapa de normais (`bump_mode`) e comparar pixels com o Azahar.
- ☐ **P1 – Névoa** (tabela de névoa, modo de profundidade, cor) e **gás** (modo de densidade e de cor).
- ☐ **P1 – Sombras** (textura de sombra, projeção) e **cubemaps** / texturas de projeção (unidade de textura 3 com cubo e projeção).
- ◐ **P0 – Abertura do X e do Y para** depois de "We live together…" (histórico em [nintendo-3ds.md](nintendo-3ds.md#travamento-da-abertura-do-x-e-do-y)): **causa achada e corrigida em 5/11/2026**: o motor
  fazia rodízio entre threads de mesma prioridade e o Azahar não; com o agendamento cooperativo a abertura segue e o **X chega à tela de nome** (`DllStrInput`). 4 verificações e 3 mutações `kernel-agenda-*`. **Depois:** o X digita o nome, vê a fala da
  porta e, no quadro 7.527, o motor parava por um defeito do `DisplayTransfer` com escala (a saída era o dobro do que o jogo reservava e zerava objetos vizinhos), **corrigido** (veja "Travamento" em nintendo-3ds.md);
  depois disso a tela ficava preta com o jogo num laço de erro, e a causa era o **`LoadCRO` do `DllField`** (quadro 8.742) sem páginas livres no FCRAM da aplicação: **corrigido** (a imagem do módulo fica na memória do anfitrião; veja nintendo-3ds.md). O X agora carrega o mundo, a GPU volta a trabalhar e a tela de baixo mostra o menu do PSS. A **tela de cima** continuava preta porque o motor ignorava o **salto de buffer de comandos da GPU** (`CMDBUF_JUMP`, registradores `0x238` a `0x23D`): o X põe os desenhos em buffers separados; **corrigido** (veja nintendo-3ds.md): o X mostra o Professor Sycamore, o quarto do jogador e o personagem no mundo. **Falta:** chegar ao espelho da sala (a troca de roupa), sair de casa e andar fora (verificados: andar no quarto, descer a escada e a fala da Mãe sobre o espelho), criar personagem/mundo, a lentidão (de ~14 para ~24 quadros/s no mundo, meta 30) e comparar com o Azahar. **O Y já foi conferido à parte** (5/11/2026): as mesmas seis capturas do X até o quadro 10.000.
- ◐ **P1 – Shader de geometria** (3/11/2026): a unidade própria, `SETEMIT`/`EMIT` (posição do vértice, flag de primitiva, inversão do sentido), os uniformes booleanos, inteiros e de ponto
  flutuante, a permutação de entrada e o modo ponto estão feitos (9 verificações e 12 mutações `gs-*`); com ele o Omega Ruby passa a desenhar o logo da abertura e a bola de Poké (o X e o Y também usam o modo ponto). **Falta:**
  os modos de primitiva variável e fixa (o hardware entrega os vértices em registradores de uniforme, como o `libctru` descreve; a aproximação atual provavelmente está errada e nenhum jogo os usou ainda),
  a estratégia de recorte da geometria emitida e comparar pixels com o Azahar.
- ◐ **P1 – LOD, mipmaps e filtros** (nível de detalhe, bias, filtro mipmap, borda/wrap/espelho em todas as unidades). **Feito em 5/11/2026:** os 4 modos de borda (prender, cor de borda, repetir, espelhar)
  nos dois eixos, 16 combinações, 64 pixels cada, com a amostragem do vizinho mais próximo na unidade 0, contra a conta feita no teste (6 mutações). **Falta:** o nível de detalhe, o `bias`, os mipmaps e
  o filtro entre níveis (o motor não os tem: sempre amostra o nível 0), o filtro linear nas bordas com cada modo, e as unidades 1 e 2.
- ☐ **P1 – Texturas procedurais** (unidade 3) e **modo de textura com coordenadas de outra unidade**.
- ◐ **P1 – Todos os modos do combinador** (5/11/2026): **testados contra um modelo com números reais escrito no `engine_test`**: as 8 funções (substituir, modular, somar, somar com sinal, interpolar,
  subtrair, multiplicar e somar, somar e multiplicar) de A, B e C (a cor primária, a constante do estágio e o buffer) com as escalas 1, 2 e 4, em RGB e em alfa; os **10 operandos de cor** e os **8 de alfa**
  ("um menos", alfa, vermelho, verde e azul); o **produto escalar** (DOT3_RGB e DOT3_RGBA); 11 mutações. A tolerância é 1 mais o fator da escala, porque a conta de 8 bits do motor trunca antes de escalar
  (o erro de 1 vira 2 ou 4): isso vale para o arredondamento do motor, não para o do console. Nenhum defeito do motor apareceu. **Falta:** a aritmética de 8 bits exata contra o Azahar (arredondamento e
  saturação: aqui só há tolerância), a escala aplicada ao DOT3 (o motor não a aplica; a documentação consultada não diz), o corte entre a soma e a multiplicação em "somar e multiplicar" (o motor corta a soma em
  1,0 antes de multiplicar), as seis fontes com todas as combinações de operandos, e os atualizadores do buffer (`0xE0` a `0xFD`) em sequência de vários estágios.
- ◐ **P1 – Teste de alfa, estêncil, profundidade e escrita por canal / mistura / operações lógicas** (5/11/2026): **testados contra um modelo escrito no `engine_test`** (a partir da documentação pública do
  PICA200, não de outro emulador): a **mistura inteira** (5 equações x 15 fatores de origem x 15 de destino, em RGB e em alfa, com a cor constante; tolerância de 2 em 255 porque a conta do motor trunca cada
  termo), as **16 operações lógicas** por nome, as **8 funções do teste de alfa** contra a referência -1, igual e +1, as **16 máscaras de cor**, as **8 funções do teste de profundidade** contra menor, igual e
  maior (e a escrita da profundidade desligada pelos dois bits que a controlam), as **8 funções do estêncil**, as **8 operações do estêncil nos 3 pontos** (falha do estêncil, falha da profundidade, passou) com
  0, 5 e 255 (saturação e volta) e a **máscara de escrita do buffer de estêncil**; 26 mutações. **Achado e corrigido:** o motor ignorava a máscara de escrita do estêncil (bits 8 a 15 do registrador do teste) e
  gravava sempre o byte inteiro; as 24 capturas dos 8 jogos continuam com os mesmos hashes. **Falta:** a máscara de entrada do estêncil (bits 24 a 31) com valores que não sejam 0xFF, a profundidade em D16 e
  D24 (os testes usam D24S8), a mistura nos alvos RGB565, RGB5A1 e RGBA4 (a conta fica em 8 bits e o arredondamento na gravação não foi conferido), a exatidão dos 8 bits contra o Azahar (aqui só há
  tolerância) e os modos reservados das equações (5 a 7 viram soma).
- ◐ **P1 – Formatos de alvo de renderização** (RGBA8, RGB8, RGB565, RGB5A1, RGBA4 e profundidade 16/24/24+8) e **texturas HILO8, A4, L4, LA4 etc.** (5/11/2026): **ETC1 e ETC1A4 testados** contra um
  decodificador de referência escrito a partir da especificação do formato (64 tiles aleatórios de cada um, modos individual e diferencial, as duas orientações, as oito tabelas; 12 mutações): a textura
  desenhada dá os mesmos 64 pixels da mesma imagem em RGBA8; blocos do modo diferencial fora da faixa (base mais delta fora de 0 a 31) são proibidos pela especificação e o motor os trunca em 5 bits, sem
  teste. Os demais formatos de textura (RGBA8 a A4) têm o teste de um pixel por formato (8x8, filtro mais próximo). **Alvos de renderização** (5/11/2026): os cinco formatos de cor (RGBA8, RGB8, RGB5A1, RGB565, RGBA4) têm o
  teste de onde cada campo cai nos bytes da memória, o RGB8 também o da leitura do destino, e a profundidade D16, D24 e D24S8 o da função "menor" com a gravação; **achados e corrigidos:** o RGB8 não era
  tratado (era lido e gravado como 16 bits) e em D16 a profundidade lida replicava os bits e a do fragmento não (um empate virava "menor"); as 24 capturas dos 8 jogos não mudaram. **Falta:** os formatos de
  textura em larguras e alturas que não são múltiplas de 8 (e em todos os alinhamentos de bloco), a conferência de todos os texels dos formatos que não são ETC1, a ordem de bytes do ETC1A4 (o alfa em nibbles,
  coluna por coluna, é a que o motor assume e nenhum documento consultado confirma), o arredondamento da conversão para 5, 6 e 4 bits (o motor trunca) e o alvo em tamanhos que não são 8x8.
- ◐ **P1 – Regras de rasterização do hardware** (5/11/2026): **testados contra a conta feita no teste:** o mesmo quadrado como lista, tira, leque e com índices de 8 e de 16 bits (inclusive índices acima
  de 255) cobre cada um dos 64 pixels exatamente uma vez (com mistura aditiva, uma lacuna dá 0 e uma cobertura dupla dá 128), com o culling ligado (a tira troca a ordem dos triângulos pares); o par de
  triângulos que divide uma aresta horizontal; e os três modos do recorte (desligado, só dentro e só fora). **Achados e corrigidos:** o pixel cujo centro cai sobre uma aresta compartilhada era contado nos
  dois triângulos (a diagonal de um quadrado era misturada duas vezes: agora vale a regra do triângulo que "possui" a aresta) e o modo 1 do recorte (só fora) era ignorado. A regra mudou 10 a 27 pixels por
  imagem em 8 das 24 capturas dos jogos, que foram refeitas (`docs/referencia/SHA256SUMS-3ds`). 9 mutações. **Falta:** qual dos dois triângulos o hardware escolhe numa aresta compartilhada (a regra aqui é
  consistente, não medida: só afeta atributos de pixels de aresta), a cobertura em subpixel (o motor decide no centro do pixel, em ponto flutuante), o `viewport` com deslocamento e escala fora do padrão, o
  deslocamento de profundidade e o `Draw*` com a ordem de atributos permutada, e medir tudo isso contra o Azahar.
- ◐ **P1 – Interpretador de shader** (3/11/2026): um teste por instrução e por modo de endereçamento no `engine_test` (67 verificações, com `pica_run_vs` exposta só para teste):
  `ADD`, `MUL` (com `0*inf=0`), `DP3`, `DP4`, `DPH`, `DST`, `EX2`, `LG2`, `RCP`, `RSQ`, `SGE`, `SLT`, `FLR`, `MAX`, `MIN`, `MOV`, `MOVA` (`a0.x` e `a0.y`), as variantes invertidas
  (`DPHI`, `DSTI`, `SGEI`, `SLTI`), `MAD` e `MADI`, negação e swizzle por operando, máscara de destino, `CMP` (seis comparações) com `IFC` (as quatro combinações de condição),
  `IFU`, `CALL`/`CALLC`/`CALLU`, `LOOP` com `aL` (início e passo), `BREAK`, `BREAKC`, `JMPC`, `JMPU` (e o bit de inversão), `NOP` e `END`; 28 mutações `sh-*`.
  **Falta:** `LITP` (a implementação atual não foi conferida contra o console), a precisão float24 (hoje o interpretador usa `float` de 32 bits), NaN e infinito além do `0*inf`, `MOVA` com valores
  negativos e fora de faixa, o limite de profundidade das chamadas, a ordem das saídas (`outmap`) e a comparação com o Azahar.
- ◐ **P1 – Transferência de exibição** (5/11/2026; **a dimensão de saída com escala é a de antes da redução, achada pelo X: a saída real é a metade em cada eixo reduzido**): **testada contra um modelo escrito à parte** (Morton escrito por entrelaçamento de bits, média por canal da caixa de pixels, canais curtos expandidos
  repetindo os bits altos): 300 casos de dados aleatórios de semente fixa (5 formatos de entrada × 5 de saída × escala 1:1, 2:1 na horizontal e 2:1 nas duas direções × inversão × saída linear e em blocos),
  comparados byte a byte, inclusive o que fica depois do fim da saída; a **cópia crua** (bit 3) também. O **`TextureCopy`** passou a tratar a cópia como um fluxo contínuo de `size` bytes (larguras e intervalos
  diferentes na entrada e na saída; antes pulava o resto da linha mais larga) e tem o modelo de fluxo no teste (8 casos). 15 mutações `gpu-*` novas, todas pegas. **Falta:** conferir contra o Azahar o
  arredondamento da média na redução (o modelo e o motor truncam), o tamanho copiado na cópia crua com dimensões diferentes, o valor 3 do campo de escala (tratado como 2:1 nas duas direções) e o `TextureCopy`
  com tamanho que não fecha uma linha: o modelo vem da leitura da especificação pública, não de uma medição.
- ☐ **P1 – 3D estereoscópico** (opcional, controle em 0 por decisão): garantir que `GSP` entrega o segundo framebuffer e que, com o controle 3D em 0, o
  jogo desenha uma só vez; não quebrar jogos que checam o `cfg`.
- ◐ **P2 – Desempenho do rasterizador** (3/11/2026): **medido e melhorado em 14 a 18%** (conforme o estado da máquina), ainda longe do tempo real. Na abertura do X, uma thread, 70% do tempo é o pipeline de fragmentos e só 9% é a CPU do
  jogo; quatro mudanças sem alteração de resultado levaram 1.500 quadros de 159,0 s a 131,1 s, ou de 180,4 s a 155,4 s noutra medição (capturas idênticas byte a byte nos 8 jogos), e o ganho de 2,7× das threads bate com a lei de Amdahl para 30% de
  trabalho serial. Detalhes em [nintendo-3ds.md](nintendo-3ds.md), parágrafo "Desempenho da GPU". **Falta:** medir outras cenas (batalha, mundo aberto, que o motor ainda não alcança) e a **rasterização
  assíncrona**, que é o próximo ganho grande. Original: medir quadros/s por cena (batalha, mundo aberto) em PC comum; meta de 60 quadros/s sustentados com o rastreio
  desligado (ponto de decisão G2 do plano). Se não bater, caches por estado, rasterização em blocos, SIMD portátil, e só depois pensar em JIT.
- ☐ **P2 – Resolução interna maior** (opcional): 2× e 3× da resolução nativa, como no Azahar; **não** é requisito de fidelidade.

## 3. Som (DSP)

- ◐ **P1 – Efeitos** (6/11/2026): **feitos os filtros por fonte** (simples e biquad; os jogos de 7ª geração os ligam, medido; testados contra a recorrência e duas propriedades, mutações escritas e ainda não rodadas); **medido** que nenhuma fonte ativa dos 8 jogos tem ganho nos barramentos auxiliares nas introduções (6.000 quadros cada), então reverb e atraso não têm entrada ali e seguem **não feitos** junto com o compressor/limite. Original: reverb, atraso (`delay`), compressor/limite e o filtro de um e dois polos por fonte (biquad); ganhos por barramento; a mistura de
  saída (3 barramentos intermediários) fiel ao DSP real.
- ◐ **P1 – AAC** (3/11/2026): o **protocolo** do pipe binário (canal 3) está feito, com resposta de sucesso e silêncio (4 verificações novas e 12 mutações `dsp-*`), o que destravou a música do X/Y no que tocava ao jogo esperar a resposta; **falta o decodificador de verdade** (AAC-LC em C portátil, sem biblioteca). Original: decodificador do DSP (usado pelas músicas de vários dos 8 jogos). Verificar com o traço de serviços quais jogos o pedem (`dsp::DSP`
  `DecodeAAC`/`Sleep`/`Wakeup`); implementar sem biblioteca externa (política do projeto), em C portátil, com teste sintético de quadros AAC-LC.
- ☐ **P1 – Música real nos 8 jogos**: hoje o som só foi testado com programas sintéticos. Gravar, nos mesmos pontos de cena, a saída do Azahar e a
  nossa e comparar espectro e duração; checar loops, cortes na troca de faixa, volume relativo música × efeitos.
- ☐ **P1 – Latência e sincronia**: som estável sem estalos com o `--turbo`, com o jogo pesado (quadros perdidos) e ao pausar/despausar; fila de
  amostras com tamanho fixo e nenhuma alocação no caminho da saída.
- ☐ **P2 – Volume, mudo e `--wav`** idênticos em todos os modos; teste de integração com a janela (`input_test`).

## 4. Serviços do sistema, kernel e CPU

- ◐ **P0 – Auditoria de serviços contra o Azahar.** **Ferramenta e primeiro levantamento feitos (3/11/2026):** o motor anota cada comando que o jogo chama e ele não implementa e o `--headless` lista no fim; nos 3.000 primeiros quadros dos 8 jogos são 26 a 29 comandos, nenhum serviço inexistente e nenhum `svc` faltando (a lista e a leitura estão em [nintendo-3ds.md](nintendo-3ds.md), parágrafo "Chamadas sem implementação"). **Falta** o resto abaixo: decidir cada comando contra o Azahar, e olhar além das introduções. Para cada jogo, comparar a lista (e a ordem) de portas/serviços abertos e comandos IPC chamados
  (`--trace`) com o log do Azahar (`Service.*` em `*:Trace`, ou o rastro do kernel). Todo serviço que o Azahar atende e nós só respondemos "sucesso"
  precisa de decisão: implementar de verdade, ou documentar por que o stub é suficiente. Lista mínima: `srv:`, `apt:U/S/A`, `fs:USER`, `cfg:u/s/i`,
  `hid:USER`, `gsp::Gpu`, `dsp::DSP`, `y2r:u`, `ldr:ro`, `ptm:u/sysm`, `ac:u`, `am:*`, `boss:U`, `cecd:u`, `frd:u`, `ndm:u`, `nwm`, `mic:u`, `ir:u`,
  `cam:u`, `news:u`, `nim:aoc`, `err:f`, `act:u`, `gpio`, `i2c`, `mcu`, `pdn`, `ns:s`, `pm:app`, `ps:ps`.
- ☐ **P0 – `apt`**: máquina de estados completa (suspensão, `HOME`, desligar, trocar de aplicação, `JumpToHomeMenu`, `Applet` de teclado de software,
  `LibraryApplet`, parâmetros iniciais, `Wrap/Unwrap`, notificações). O teclado de nome (que os jogos usam) é um applet no console real; hoje o jogo
  chega nele — conferir que a entrada e a saída (nome escolhido) batem com o Azahar.
- ☐ **P0 – `fs:USER` completo**: `OpenFile`/`OpenDirectory`/`CreateFile`/`DeleteFile`/`RenameFile`, `FormatSaveData`, `ReadFile` com `offset` e
  tamanhos de 64 bits, arquivos de arquivo (`OpenArchive`) de todos os tipos que os jogos pedem (RomFS, SaveData, ExtSaveData, SystemSaveData,
  `SDMC`, `NAND`, `NAND RO`, `GameCardSaveData`), `GetFormatInfo`, `GetFreeBytes`, `CheckPermission`, `SetSaveDataSecureValue` e o `Dummy`s que o
  Azahar responde de forma específica. Saves: o formato em disco tem de ser **intercambiável com o do Azahar** (`sdmc/`, `data/` por `title id`), ou
  a diferença deve ser documentada e a conversão oferecida.
- ◐ **P1 – `cfg`** (3/11/2026): **o idioma já é selecionável por `--lang`** (12 códigos, só na sessão; 6 verificações e 7 mutações `lang-*`; conferido no X: com `fr` as falas saem em francês, "Bienvenue dans le monde des Pokémon !"). **Falta** `--region` separado do idioma (a região hoje segue o `--lang`, 5/11/2026), os demais blocos, a escrita persistente por perfil e guardar o idioma por perfil. Original: todos os blocos que o Azahar entrega (idioma, país, região, data de nascimento, nome do usuário, ajuste do console, tela
  estereoscópica, `CountryInfo`, `ParentalControl`, `EULA`), escrita em `cfg:i`/`cfg:s` persistente por perfil; idioma e região selecionáveis
  (`--lang`, `--region`) em vez de fixos.
- ☐ **P1 – `hid`**: circle pad com zona morta e tabela de escala do console, toque com pressão/`Touch` (X, Y, validade e filtro), acelerômetro e
  giroscópio (entrada simulada por mouse/teclas/analógico direito; valor neutro por padrão), `Home/Power/Wifi`, `ir:u` (para o `Circle Pad Pro`: fora
  do escopo), e a **frequência de amostragem** do HID (a memória compartilhada tem um anel de 8 entradas; conferir `index`, `prev`, contadores e
  `tick`).
- ◐ **P1 – `ptm`/`mcu`/`gpio`**: o `ptm:u` responde com valores fixos (tampa aberta, bateria cheia, sem carregador, sem passos; o histórico de 24 horas vem zerado em vez de lixo da pilha,
  4 verificações e 5 mutações `ptm-*`). **Falta:** fechar a tampa = suspender, brilho, `mcu`/`gpio`, e conferir os valores com o Azahar.
- ◐ **P1 – `y2r:u`** (4/11/2026): **testados** os quatro conjuntos de coeficientes (BT.601 e BT.709, faixa total e limitada), a entrada em planos de 8 bits (4:2:0) e a entrada YUYV empacotada, a saída
  RGB32, RGB24, RGB555 com alfa e RGB565, linear e em blocos 8x8, a leitura e a escrita em pedaços com intervalo, o alfa, o evento de fim e o pacote de parâmetros numa mensagem só (100% das linhas e 90% dos ramos
  do módulo). **Falta:** a **rotação** (`SetRotation` é aceito e guardado, mas a conversão não gira a imagem), as entradas de 16 bits e as 4:2:2 em planos (sem teste), `SetBlockAlpha`, e a tabela de coeficientes igual
  à do console (hoje há 4 conjuntos, de fórmulas públicas, sem comparação com o Azahar).
- ☐ **P1 – Câmera (`cam:u`), microfone (`mic:u`), `nwm`/`ac`, StreetPass (`cecd:u`), SpotPass (`boss:U`) e `frd:u`**: respostas corretas "sem
  câmera"/"sem rede"/"sem amigos" que o jogo trata sem travar (Pokémon Refresh/Poké Pelago/Festival Plaza chamam alguns); sem rede real.
- ◐ **P1 – `ldr:ro` (CRO)** (4/11/2026): **testado com módulos sintéticos** (um CRS e um CRO que se importam): as relocações ABS32, REL32, desvio ARM, PREL31 e BL do Thumb, a importação por nome, por índice e
  anônima, a exportação por nome e por índice, o rebase, `UnloadCRO`, `LinkCRO` (e `LoadCRO` sem ligar sozinho) e as recusas (assinatura, tabela fora da imagem, deslocamento dos dados fora da imagem); fuzz
  com 23 mil módulos; 88% das linhas e 12 mutações novas. **Nos primeiros 1.500 quadros de X, Y, Omega Ruby e Alpha Sapphire o traço não mostra nenhum "ro: sem resolver"** (só o módulo estático e o
  `DllLangSelect` carregam nesse trecho; os módulos seguintes, como o `DllTitle`, não foram alcançados). **Falta:** os tipos de relocação que nenhum teste usa, a entrega de símbolos anônimos ao módulo
  estático (`H_STATA`: o rebase da leva usa o endereço do módulo novo e não o do estático, e nenhum teste verifica qual é o certo), `Fixup`, `LoadCRR` com a verificação de assinatura (hoje sempre
  sucesso) e a conferência dos módulos que o X e o Y carregam depois da abertura.
- ◐ **P1 – Kernel** (4/11/2026): **testados com programas escritos à mão** (a cobertura de linhas do `kernel.c` foi de 83% para 96%): `QueryMemory`, `ControlMemory` (COMMIT, FREE, MAP, UNMAP, PROTECT,
  operação inválida e endereço desalinhado), os blocos de memória (criar mapeado ou não, desmapear, mapear de novo), `SetTimer`, `CancelTimer` e `ClearTimer`, prioridade e núcleo de thread, `GetProcessId`,
  `GetSystemInfo` e `GetProcessInfo` (que devolvem sempre zero), os limites de recurso (limite e valor atual), `Break`, `OutputDebugString` e `ExitProcess`, com 19 mutações. **Nenhum dos 8 jogos chamou um
  `svc` sem implementação** nos primeiros 1.500 quadros. **Falta:** os `svc` que o motor não tem (afinidade e processador ideal do processo e da thread, `GetHandleInfo`, `GetThreadInfo`, `SignalAndWait`,
  `OpenProcess`, `OpenThread`, `GetProcessIdOfThread`, `GetThreadContext`, `ControlProcessMemory` e `MapProcessMemory`; os jogos não os chamaram), `WaitSynchronizationN` com `wait_all` sem teste próprio,
  tempo de espera exato, prioridades em 2
  núcleos (o 3DS antigo tem o núcleo 1 só para o sistema; New 3DS fora do escopo), `TLS`, `fastmem`, **justiça do agendador** igual ao do Horizon
  (as interrupções do GSP e as threads do jogo dependem dessa ordem — já houve travamento no Omega Ruby por causa disso).
- ◐ **P1 – CPU** (4/11/2026): **cerca de 1.960 programas aleatórios** de semente fixa (`gen-test-progs.py`, com o resultado vindo de um modelo em Python escrito à parte do motor: processamento de dados, multiplicações de 64 bits, VFP de precisão simples e dupla, carga e gravação, SIMD, saturação e Thumb; o detalhamento está no item "Testes de CPU em escala") **passam todos**, e sete programas escritos à mão cobrem `MRS`, `MSR`, o CP15 (ID principal e MPIDR), `SETEND`, `BXJ` e a espera de interrupção. **Lacuna achada, não corrigida:** `SETEND BE` liga a flag E do cpsr mas **o motor não a consulta**, então as leituras e escritas de dados seguem little-endian (na arquitetura o `LDR` depois dela devolveria os bytes trocados); nenhum jogo de 3DS deveria usar dados em big-endian, e implementar custa um teste da flag a cada acesso à memória. Original: conferir ARMv6K e VFPv2 contra o Azahar em milhões de entradas aleatórias (instrução a instrução, estados dos registradores e
  flags); cobrir os casos de **FPSCR** (modo flush-to-zero, arredondamento, exceções), vetores com sobreposição, `LDM/STM` com a base na lista,
  `LDRD/STRD`, `SWP`, `UMAAL`, `PLD`, `CLREX`, `MRC/MCR` de CP15 (barreiras, TLS, contadores) e Thumb-1 completo.
- ☐ **P2 – Desempenho da CPU**: hoje 1,2 a 1,3× um núcleo do 3DS (meta 1,5×, G1 não atingida). Plano: tabela de despacho do Thumb, detecção de
  laços de espera (`wfi`/`mcr` de espera de interrupção e laços curtos de teste de flag), `cpsr` em registrador local, cache de traduções de
  endereço; **só depois** avaliar JIT. Medir com o código real dos jogos (hoje o `bench_loop` é sintético).
- ◐ **P2 – Medição de CPU por cena** (5/11/2026): `--headless --tempos` imprime a divisão do tempo entre CPU e serviços, GPU (comandos GX) e DSP, e a média por faixa de 500 quadros. Nos 8 jogos, nos 1.500
  primeiros quadros: **GPU de 95% a 98%, CPU e serviços de 2% a 4%, DSP 0%** (tabela em [nintendo-3ds.md](nintendo-3ds.md#tempo-por-quadro-e-para-onde-ele-vai---tempos-5112026)). **Falta:** medir por cena
  (a unidade hoje é uma faixa de quadros, não uma cena), separar a rasterização dos vértices e do combinador dentro da GPU e medir depois da primeira cena, que nenhum jogo passa.

## 5. Frontend, entrada e experiência

- ◐ **P1 – Layouts** (conferido em 3/11/2026 contra o `input_test` e o `frontend_test`, que passam): **feito e testado**: vertical, lado a lado e "tela de cima grande + baixo pequeno", troca das telas (o
  toque vai junto), escala inteira, preenchimento e mista, filtros nítido e suave, janela mínima que cobre as telas e o menu, e o mouse como caneta (coordenadas nos cantos, arrasto preso à borda, só o botão
  esquerdo). **Falta:** o fundo atrás das telas, o toque por tela sensível do dispositivo (SDL touch) e conferir o cursor numa janela real (o teste não o cobre).
- ◐ **P1 – Controles** (conferido em 3/11/2026 contra o `input_test`): **feito e testado**: o mapeamento de teclado e de controle (A/B/X/Y, L/R, Start, Select, direcional, vários botões juntos),
  remapeamento com troca quando a tecla já está em uso, teclas reservadas (Esc e F11), círculo analógico com zona morta e inclinação proporcional (e as teclas de inclinação somando por cima), turbo no
  gatilho, `--speed` (câmera lenta e máximo) e `--vsync`/`--no-vsync`, e o controle desconectado sem deixar botão preso. **Fora do escopo:** `ZL`/`ZR` e o stick direito (são do New 3DS, que o projeto não
  emula; o teste confirma "o 3DS antigo não tem ZL"). **Falta:** o toque com o botão do meio do mouse e a pausa (nenhum teste os cobre).
- ◐ **P1 – Menu e configurações** iguais ao dos outros motores (volume, layout, turbo, perfis, `--perfil`, `--config`, `--scale`, `--clock`,
  `--save`, `--shot`, `--press`, `--touch`, `--headless`, `--frames`, `--wav`), com os rótulos e os valores salvos no mesmo formato. **Feito** (3/11/2026): todas essas opções existem no `main.c` (conferidas
  no `usage` e no código), mais `--roteiro`, `--falha`, `--speed`, `--vsync` e `--no-vsync`, e o menu e as configurações são os comuns (`menu.c`, `settings.c`), que o `frontend_test` cobre na geometria.
  **Falta:** conferir a olho, numa janela real, que os rótulos e os valores salvos são os mesmos dos outros motores (nenhum teste olha isso).
- ◐ **P1 – Perfis e saves** (5/11/2026): **feito e testado:** a gravação por arquivo temporário e troca atômica (agora com `fsync` antes da troca), a **trava** contra duas janelas no mesmo save
  (`<save>.lock` com `flock`, como no Game Boy, no GBA e no DS: a segunda janela recusa com "outra janela deste jogo já está usando este save"), a **cópia de segurança** (`<save>.orig`) de um arquivo que não é
  um save deste motor ou está truncado (o original não é mais regravado por cima em silêncio; arquivo vazio não gera cópia) e o `.tmp` abandonado por uma queda de energia (ignorado na carga e consumido
  pela gravação seguinte): 16 verificações no `engine_test` e 4 mutações novas (`save-sem-trava`, `save-trava-ocupada-passa`, `save-sem-copia-do-danificado` e `save-copia-do-vazio`). **Queda de energia de
  verdade:** `systems/3ds/scripts/queda-de-energia.sh APP ROM [VEZES]` roda o jogo com `--save-lento MS[:DEPOIS]` (uma pausa de teste entre o `.tmp` pronto e a troca, a partir da gravação `DEPOIS`+1), espera
  o jogo ficar parado numa gravação, mata o processo à força e confere que o save que estava no disco tem o mesmo hash e carrega sem aviso de dano: **três quedas no X, depois de 5, 8 e 2 gravações
  (saves intermediários de 415.365, 415.402 e 415.284 bytes), deixaram o save intacto.** **Falta:** o `fsync` em si não tem teste (só a execução real o exercita, e o disco pode mentir), a queda com a
  gravação em andamento fora da pausa de teste (o intervalo real entre o `.tmp` e a troca é de milissegundos), o `--perfil` com dois processos reais e importar e exportar o save no formato do Azahar.
- ◐ **P1 – Data e hora** (5/11/2026): **o que existe:** o item "Data e hora" do menu comum está ligado ao motor (`MR_CLOCK` chama `n3ds_set_clock`; sincronizar com o PC ou um horário específico que
  continua andando), `--clock AAAA-MM-DDTHH:MM` vale só na sessão, e o relógio entra na página compartilhada (hora do PC em milissegundos desde 1900 mais o deslocamento; o `engine_test` confere com +1 dia).
  Todas as medições e capturas deste documento usam `--clock` fixo para dar os mesmos quadros. **Não verificado:** o menu em janela de verdade, o horário que o jogo mostra e os eventos que dependem de data
  (marés, bayas, eventos diários): nenhum dos 8 jogos passa da primeira cena, então não há onde ver o relógio do jogo.
- ☐ **P2 – Gravação de vídeo/captura** (`--shot` determinístico em quadros-chave de cada jogo, como `make capturas` nos outros sistemas).
- ☐ **P2 – Acessibilidade e idiomas da interface** conforme o resto do projeto.
- ◐ **P2 – Idiomas do jogo** (5/11/2026): **achado e corrigido:** no Sun, `--lang ja`, `ko` e `zh` davam as mesmas imagens que o inglês, porque o motor devolvia sempre a região das Américas (`cfg:u`
  comandos 2 e 4; mudar os dois juntos resolveu, não separei qual dos dois o jogo lê) e o jogo só usa esses idiomas na região deles. A região agora acompanha o idioma (`ja` Japão, `ko` Coreia, `zh` China, `tw` Taiwan, `de it nl ru` Europa, o resto as Américas) e o comando 4
  (`GetRegionCanadaUSA`) só vale nas Américas; 3 verificações e 8 mutações `regiao-*`. **Verificado no Sun** (quadro 3.000, o A a cada 200 quadros): francês, japonês (「ポケモンは ほんとうに ふしぎな いきもの でね」),
  coreano, chinês simplificado e chinês tradicional saem em cada idioma, com a fonte do próprio jogo (a fonte compartilhada do sistema continua a mínima sintética; nada da Nintendo no repositório). O Moon, o Ultra Sun e o Ultra Moon foram conferidos em
  japonês (o Moon dá a mesma imagem do Sun; os dois Ultra, a mesma entre si, com a cena de fundo deles). **Falta:** conferir o coreano e os chineses no Moon e nos Ultra e os jogos do X, Y, Omega Ruby e Alpha Sapphire
  nos idiomas que a ROM traz, o alemão, o italiano e o espanhol, comparar com o Azahar e a cena que usa a fonte compartilhada do sistema.

## 5b. Ajustes de frontend comuns a vários motores

Os quatro ajustes pedidos em 31/10/2026 (toque que segue a posição das telas, tela cheia sem faixas pretas, vsync com turbo e som, menus mais folgados) **não são
do 3DS**: valem para vários motores e **foram feitos em 3/11/2026**; o que mudou, como foi verificado e o que ficou de fora está em
[../ajustes-do-frontend.md](../ajustes-do-frontend.md). No 3DS o que muda é só o tamanho das telas (400×240 em cima e 320×240 embaixo) e o custo do turbo, porque a GPU
roda em software (por isso o turbo só pula a apresentação, nunca a rasterização). O "Trocar as telas" do 3DS, que antes não fazia nada, agora funciona.

## 6. Qualidade, testes e verificação (paridade com os outros motores)

- ◐ **P0 – Rodada de mutação completa** (5/11/2026): a de 4/11 (429 mutações) achou 4 recusadas por texto desatualizado e 1 escape, todos corrigidos. **A de 5/11, com as 597 mutações do catálogo de então
  (534 do motor e 63 comuns; cerca de 6 horas), deu 596 pegas, nenhum escape e uma recusada** (`ro-copia-dados`, texto reescrito por uma correção; já refeita e pega). O catálogo tem hoje **637** (574 do
  motor e 63 comuns): as 9 mutações `raster-`, as 15 novas `gpu-`, as 8 `regiao-`, as 3 `relogio-` e as 5 `*-referencia-do-motor` vieram depois da cópia e foram pegas por filtro. **Falta:** repetir a rodada completa a cada mudança de código e criar mutações para `main.c` e `layout.c` do 3DS.
- ◐ **P0 – `make test SYS=3ds` e `make test` (todos os sistemas) verdes** e `python common/scripts/verifica-docs.py` limpo antes de cada commit; os
  **60 hashes de `docs/referencia/SHA256SUMS`** dos outros motores continuam iguais (nada em `common/` pode mudar o comportamento dos outros sistemas).
  **Verificado em 5/11/2026:** `make test SYS=3ds` passa (o `engine_test` e o `input_test`, este com o SDL2 do MinGW-w64 e um `pkg-config` de mentira) e o `verifica-docs.py` está limpo.
  `make test` dos outros sistemas **não compila neste Windows** (o `input_test_gb.c` usa `setenv` e `unsetenv`, que o MinGW-w64 não tem; defeito anterior a este trabalho, em arquivo que não foi
  tocado), então **não foi rodado**. O que se sabe: desde o começo desta etapa nada mudou fora de `systems/3ds` e `docs/` além de **um comentário** em `common/scripts/capturas.sh`, o que
  não pode alterar o comportamento nem os 60 hashes dos outros sistemas. **Falta:** rodar `make test` e `make capturas BASE=docs/referencia` no Linux.
- ☐ **P1 – Testes diferenciais contra o Azahar** (nas cenas do item 1): 0 pixels de diferença onde o PICA é determinístico; tolerância documentada
  e justificada onde não for (arredondamento de interpolação).
- ◐ **P1 – Testes de CPU em escala** (4/11/2026): **feito com modelo independente em Python** (`gen-test-progs.py`, semente fixa, resultado calculado à parte do motor com o deslocador, as flags, frações exatas
  e os quatro modos de arredondamento): **cerca de 1.960 dos 2.332 programas são aleatórios.** Processamento de dados com deslocamento e flags, multiplicações de 64 bits, **VFP de precisão simples e dupla**
  (+ - * /, VMLA e família, VNMUL, comparações, NaN quieto e sinalizador com e sem DN, operações inválidas, conversões, VLDM e VSTM), **carga e gravação** (LDR/STR de byte, meia palavra e palavra, com sinal,
  imediato e registrador deslocado, três modos de índice, LDM/STM nos quatro modos, e o equivalente em Thumb), SIMD paralelo, saturação (QADD a QDSUB, SSAT/USAT com deslocamento e `asr #32`, 16 bits, Q pegajoso) e
  **Thumb** (ALU, deslocamentos por registrador, soma e subtração, registradores altos). **Todos passam: o modelo e o motor concordam, nenhum defeito do motor apareceu.** Cada lote tem mutações (hoje 637 no
  catálogo, 101 delas dos lotes). **Falta:** instruções de coprocessador e de sistema em escala, o restante do VFP (vetores com `LEN` e `STRIDE`, flush-to-zero com subnormais, `VCVT` com ponto fixo) e a comparação com o
  Azahar (por RPC: escrever o código na memória, executar, ler os registradores).
- ☐ **P1 – Programas de teste de terceiros** (3DSX/CXI de domínio público, versões fixadas por SHA-256, baixados por `scripts/fetch-3ds-tests.sh`, nunca
  versionados): um por área (CPU, VFP, GPU, DSP, hid).
- ◐ **P1 – Sanitizadores** (3/11/2026): **UBSan feito**. O `engine_test` roda limpo (`systems/3ds/scripts/ubsan.sh`) e o **app completo roda limpo nas 8 ROMs** (2.000 a 2.500 quadros cada, com o pool de
  threads), com `undefined`, `float-cast-overflow` (NaN e infinito para inteiro), `bounds-strict` e `float-divide-by-zero`. Achou três deslocamentos à esquerda de valor negativo (ADPCM, PCM8 e o desvio
  condicional Thumb), indefinidos em C11 e já corrigidos; nenhum estouro, desalinhamento ou acesso fora do vetor. O GCC do MinGW-w64 não traz o `libubsan`, então aqui ele roda em **modo armadilha**
  (a execução para no erro e o `addr2line` traduz o endereço). **ASan, LeakSanitizer e TSan feitos em 5/11/2026 no Linux do WSL** (o `engine_test` achou e corrigiu um uso depois de liberar em `n3ds_free` e dois vazamentos; o aplicativo, nos 8 jogos, rodou 1.500 quadros sob ASan e UBSan e 400 sob TSan sem nenhum erro; detalhes em [nintendo-3ds.md](nintendo-3ds.md#testes-e-como-rodar)). **Falta:** o LeakSanitizer no aplicativo, o TSan por mais quadros, o UBSan no `input_test`, e mais quadros por jogo (o mundo e as batalhas
  ainda não são alcançados).
- ◐ **P1 – Fuzz** de entrada não confiável (3/11/2026): **a GPU e o leitor de contêiner estão feitos.** O `engine_test` roda 300 listas de comandos determinísticas (um prólogo válido de desenho com mutações: NaN, infinito,
  valores de canto, registradores e código de shader aleatórios) e `FUZZ_N`/`FUZZ_SEED` rodam campanhas maiores; com o UBSan (`systems/3ds/scripts/ubsan.sh`) foram **30 mil listas em 15
  sementes** no código final (e outras sementes antes das correções, que foi como os defeitos apareceram). Achou e corrigiu: (1) três famílias de conversão de `float` para inteiro com NaN, infinito ou valor enorme (`raster_triangle`, `depth_to_int`, a amostragem de textura e o `clampf`
  da iluminação, indefinidas em C); (2) **laços aninhados do shader sem limite global** (cada `LOOP` e `IF` recomeçava o limite de 20.000 instruções: agora há um orçamento de 100.000 por execução);
  (3) **recursão sem limite** (um `IFU` falso com destino anterior a ele chamava a si mesmo até **estourar a pilha**: agora a profundidade máxima é 32). O fuzz do **contêiner** (`FUZZ_CN`: 150 imagens
  por padrão, mutações nos cabeçalhos NCSD, NCCH, ExHeader, ExeFS e RomFS, truncamento, e depois consulta ao RomFS, carga do processo e execução do código) rodou **16.500 imagens em 11 sementes** sob o
  UBSan e achou (4) o **deslocamento da unidade de mídia** (`0x200 << flags[6]`, com o byte vindo da imagem até 255; deslocar por 32 ou mais é indefinido): agora acima de 12 a imagem é recusada com
  mensagem. Seis mutações novas e quatro testes.
  O fuzz de **IPC** (`FUZZ_IN`: 800 comandos por padrão, com identificador, contagens, endereços válidos e inválidos e descritores de buffer aleatórios, para 12 serviços) rodou **120 mil comandos em
  6 sementes** sob o UBSan **sem nenhum achado** (a cobertura é rasa: ele não monta sessões de arquivo nem as sequências que um jogo faz).
  O fuzz do **carregador de módulos** (`FUZZ_RO`: 300 pares CRS e CRO sintéticos por padrão, com palavras trocadas nos cabeçalhos, nas tabelas e nas relocações; `FUZZ_TIMES=1` grava o par da iteração em
  `build/3ds/fuzz_ro_*.bin`) e o da **fila de comandos GX** (`FUZZ_GX`: 400 filas por padrão, com identificador, endereços e tamanhos aleatórios, válidos, inválidos e enormes) rodaram **23 mil módulos e 23 mil filas
  em 5 sementes** sob o UBSan e acharam (5) a **contagem de tabela sem validar** (uma contagem de milhões de módulos importados prendia o `LoadCRO`; agora cada tabela, e as de cada módulo importado, tem de caber na
  imagem), (6) o **deslocamento dos dados em 0xFFFFFFFF** (a soma com o tamanho dava a volta em 32 bits e a cópia lia fora do buffer) e (7) o **`DisplayTransfer` com largura ou altura que não é múltipla de 8**
  em imagem em blocos 8x8 (o índice passava do fim do buffer; agora o comando é ignorado). Cada um tem teste de regressão e mutação.
  **Falta:** 3DSX (o motor não tem carregador de 3DSX; o item "Programas de teste de terceiros" continua aberto) e o ASan no aplicativo (feito em 5/11/2026 em Linux nos 8 jogos, 1.500 quadros cada, sem nenhum erro).
- ◐ **P1 – Cobertura de linhas e de ramos** (4/11/2026): **medida** por `systems/3ds/scripts/cobertura.sh` (93% das linhas no conjunto; a tabela por módulo está em [nintendo-3ds.md](nintendo-3ds.md), parágrafo "Cobertura de testes"). **Meta proposta: 90% das linhas por módulo; 15 dos 16 a cumprem.** Abaixo dela só o `ro`, com 87,8% (mensagens do `--trace` e a entrega de símbolos anônimos ao módulo estático). **Falta:** subir o `ro`, cobrir o `main.c` (depende do SDL) e medir com as ROMs reais.
- ◐ **P1 – Teste de regressão por cena** (4/11/2026): feito por `systems/3ds/scripts/capturas.sh APP DESTINO [BASE]` (`APP` é qualquer binário de jogo de 3DS; as ROMs vêm de `games/Pokemon-<Jogo>/rom/`
  ou de `3ds/`): 1.500 quadros por jogo, sem janela, com `--clock 2026-01-15T12:00` e o A apertado em quadros fixos, três imagens por jogo (quadros 500, 1000 e 1499) e o SHA-256 das 24 imagens. A base
  versionada é [`docs/referencia/SHA256SUMS-3ds`](../referencia/SHA256SUMS-3ds); com `BASE` o script compara e sai com erro se algum hash mudou. **Duas execuções seguidas deram os 24 hashes idênticos** (cada
  uma leva cerca de 6 minutos). **Limites:** só vale na plataforma e no compilador em que foi verificado (Windows, GCC do MinGW-w64; em outra plataforma uma diferença não prova regressão, e a base
  deve ser refeita lá); cobre só o começo de cada jogo (nenhum passa da primeira cena); **quatro das 24 imagens são pretas por inteiro** (X e Y no quadro 500, Omega Ruby e Alpha Sapphire no 1000), que ainda
  detectam mudança mas não dizem nada sobre o conteúdo; os gêmeos (X e Y, Sun e Moon, Ultra Sun e Ultra Moon) geram várias imagens idênticas. Depois de uma mudança que deva alterar o que o jogo desenha, a
  base é refeita de propósito e o motivo vai para a mensagem do commit.
- ◐ **P2 – Teste de longa duração** (5/11/2026): feitas duas rodadas de **12.000 quadros** (3 min 20 s de jogo) do Sun e do X com `--tempos`, o botão A a cada 400 quadros: o tempo por quadro não tem tendência de
  alta, e ao fim o X tem 44 handles (39 aos 1.500 quadros), 9 threads vivas, 55 mortas na tabela e a mesma FCRAM; o Sun, 41 handles (40), 11 threads e a mesma FCRAM. Nada cresce sem parar. A busca achou que o relatório
  contava thread morta como viva (64 = `MAX_THREADS`): as vagas mortas só são recicladas quando falta, então não é vazamento. **Falta:** horas de jogo simulado (não 3 min), os outros seis jogos, levar os contadores de
  32 bits (tick, relógio) perto do estouro e conferir a cena do Sun a partir do quadro 8.500 (o X, depois do quadro 4.000, está no travamento da abertura: o ~50% de CPU é a thread do pool girando).
- ◐ **P2 – Teste de estresse de desempenho** (5/11/2026): feito o tempo por quadro (média, mediana, p95, p99 e máximo) dos 8 jogos em 1.500 quadros, com 8 threads de rasterização, num PC só (Ryzen 7 5800X3D):
  de **22,3 quadros/s (X) a 44,4 (Sun)** de média e p99 de 40 a 65 ms, ou seja, **abaixo do tempo real (16,7 ms) em todas as cenas 3D**. **Falta:** medir em outra máquina (a de referência), com janela e vsync, e depois
  da primeira cena.

## 7. Portabilidade, empacotamento e entrega

- ◐ **P0 – Linux** (5/11/2026): **o aplicativo compila e roda em Linux** (GCC 13.3, Ubuntu 24.04 no WSL2) em modo `--headless`: sem avisos, `make test SYS=3ds` completo passa (14.153 verificações sem ROM, 14.164 com a ROM do
  X, mais o `input_test`), abre as 8 ROMs reais e **as 24 capturas saem idênticas à base do Windows**. O SDL2 vem compilado do código-fonte oficial, só com drivers `dummy` e sem root (`sdl2-linux-local.sh`). O motor lê a ROM por
  `fopen`/`fseeko` de 64 bits, sem `mmap`. **Falta:** janela e som de verdade em Linux (precisam do `libsdl2-dev` e de um servidor gráfico), os controles, o AppImage, e resolver o `pkg-config` ausente (o `Makefile` aceita
  `SDL="..."` na linha de comando como contorno). A ordem de bytes continua implícita (o motor assume little-endian).
- ◐ **P1 – AppImage dos 8 jogos** (`make appimages-3ds`; 5/11/2026): **só o do X foi montado e testado.** No WSL (Ubuntu 24.04, sem `sudo` e sem FUSE: o `appimagetool` rodou com `APPIMAGE_EXTRACT_AND_RUN=1`, o SDL2
  compartilhado foi compilado do código-fonte oficial no diretório do usuário e um `pkg-config` de mentira devolveu as flags) o `common/scripts/appimage.sh X` levou **59 s** e gerou **1,37 GB** para a imagem inteira de
  2 GiB (squashfs/zstd, a imagem inteira, sem cortar o preenchimento do fim). O AppImage, aberto com `--appimage-extract-and-run` e `--headless`, **deu a mesma captura do quadro 299 que o Windows** (SHA-256
  `d561b6b4…`), achou a ROM em `usr/share/pokex/rom.3ds` e criou o save e os arquivos de integração no `HOME` pedido. O alvo `make appimages-3ds` (os 8) existe, e só a simulação com `make -n` foi conferida.
  **Falta:** montar e abrir os outros sete (a tentativa de montar os oito de uma vez foi interrompida quando o sistema ficou com pouca memória e não foi repetida), abrir com FUSE de verdade (a ROM lida direto do squashfs
  montado: o tempo de abertura e a leitura aleatória de 2 a 4 GiB não foram medidos), e o AppImage numa máquina Linux de verdade, com janela e som.
- ◐ **P1 – `.exe` do Windows dos 8 jogos** (`make windows-exes-3ds`; 5/11/2026): **o essencial está feito.** O `.exe` leva a ROM cortada na última partição do NCSD
  (de 1,71 a 3,49 GiB, conforme o jogo) e o motor lê direto de dentro dele (`--rom-offset` e `--rom-size`; o `winpack.c` não extrai nada). Testado com o X e com o Sun
  (3,04 GiB, posições acima de 2^31): a captura do último quadro tem o **mesmo SHA-256** da execução direta da ROM, e o save do X também. Em 5/11/2026 foram empacotados e abertos também o Y (1,72 GiB), o Omega Ruby e o Alpha Sapphire (1,80 GiB), o Moon (3,03 GiB), o Ultra Sun (3,48 GiB) e o Ultra Moon (3,50 GiB, o maior, abaixo de 4 GiB): a captura do quadro 299 do `.exe` é **igual** à da execução direta da ROM nos seis. Foram empacotados com o mesmo bloco do `windows.sh`, fora de `dist/` (para não sobrescrever o `PokemonY.exe` antigo de 3/11, que já existia em `Pokemon-Y/dist/`), e abertos com `APPDATA` e `LOCALAPPDATA` de rascunho: nada foi criado no Menu Iniciar nem no `AppData` reais. **Falta:** abrir com janela de verdade
  (duplo clique), conferir SmartScreen e antivírus com um PE desse tamanho, e o `jogar` equivalente ao dos outros jogos. **Atenção:** o `.exe` antigo do Y e a ROM de 2 GiB que ele extraiu em
  `%LOCALAPPDATA%\pokey-native` (de 3/11) ocupam disco à toa; o `.exe` novo não extrai nada. Eu não mexi neles.
- ◐ **P1 – Capturas determinísticas** (4/11/2026): o 3DS tem o próprio script (`systems/3ds/scripts/capturas.sh`) e a própria base (`docs/referencia/SHA256SUMS-3ds`), **separados** de `make capturas`
  para não mexer nos 60 hashes dos outros sistemas, que continuam valendo. **Feito em 5/11/2026:** `make capturas-3ds` compila o X e confere as 24 imagens (testado: IGUAIS). **Rodado em Linux em 5/11/2026: IGUAIS à base do Windows** (veja o item "Linux"). **Falta:** conferir com outro compilador.
- ◐ **P2 – Compilação sem avisos** em GCC, Clang e MSVC (se aplicável) com `-Wall -Wextra`; sem `-w`. **GCC feito** (3/11/2026): os 16 arquivos do motor (menos o `main.c`, que depende do SDL) compilam sem nenhum aviso com `-std=c11 -Wall -Wextra -Wpedantic -Wshadow`; os 27 avisos de `-Wpedantic` eram enumeradores fora do intervalo de `int` (códigos de resultado e bits do cpsr), hoje macros, e dois locais sombreavam outros. **Falta:** Clang e MSVC (não instalados aqui), o `main.c` e os testes (o `input_test` avisa `main redefined` por causa do `SDL_main.h`).
- ◐ **P2 – Reprodutibilidade do build** (5/11/2026): compilar o `engine_test` duas vezes com as mesmas flags, na mesma máquina e no mesmo caminho, dá binários que **diferem só no carimbo de hora do
  cabeçalho PE**; com `-Wl,--no-insert-timestamp` os dois saem **idênticos bit a bit**. O `Makefile` ainda não usa essa flag, e a reprodução entre máquinas, caminhos e versões do compilador não foi
  verificada.
- ◐ **P2 – Ícones e `icon-check`** (4/11/2026): o `icon-check` (contorno visível em 4 fundos e 4 tamanhos, ≥ 12 L* em 95% do contorno) **passa nos 8 jogos** (`make GAME=<Jogo> icon-check`; no Windows com
  `PYTHON=python`, porque o venv do projeto não tem o PIL). **Falta:** conferi-los de novo lado a lado com os dos outros sistemas, a olho.

## 8. Documentação e conformidade

- ◐ **P1 – Fichas por jogo em `docs/jogos.md`** (3/11/2026): as fichas dos 8 jogos existem na seção "Nintendo 3DS" (verificado, defeito conhecido e não verificado), e a seção "Os jogos de 3DS" deixou de dizer que nenhum abre. **Falta:** a versão do Azahar e a data da comparação (não há comparação ainda) e atualizar a cada passo da lista abaixo. Original: (X, Y, OR, AS, S, M, US, UM): o que funciona, o que não, verificado / derivado / não verificado, versão
  do Azahar usada e data.
- ☐ **P1 – `docs/sistemas/nintendo-3ds.md`** atualizado a cada fase (estado, mapa de memória, serviços, números medidos) e este arquivo reduzido a
  medida que os itens forem concluídos (marcar ☑ com a data e o commit).
- ☐ **P1 – Revisão de conformidade e de fidelidade** do 3DS no mesmo formato dos relatórios de `docs/` (`conformidade-*.md`,
  `revisao-fidelidade-*.md`), com evidências guardadas.
- ☑ **P1 – `docs/defeitos-conhecidos.md` e `docs/limitacoes-e-futuro.md`** (3/11/2026: a seção "Nintendo 3DS" de defeitos conhecidos e a linha do 3DS na tabela de limitações; atualizar a cada mudança). Original: com o que ainda for limitação do 3DS.
- ◐ **P2 – Política de licença** (5/11/2026): levantamento por busca de texto feito: 8 menções ao Citra/Azahar em 4 arquivos do motor, todas descrevendo comportamento medido; nenhum comentário diz "medido no
  aparelho" (detalhes em [nintendo-3ds.md](nintendo-3ds.md#licença-e-conteúdo-proibido-levantamento-de-5112026)). **Falta:** uma pessoa precisa revisar a origem de cada trecho (o projeto tem licença GPL-3.0 ou posterior desde 17/11/2026).
- ◐ **P2 – Legal** (5/11/2026): **conferido por busca de texto:** nenhuma ROM, chave, firmware, fonte da Nintendo, captura ou áudio no que o git versiona; o motor recusa imagem criptografada; a pasta `3ds/`
  continua no `.gitignore` (e `git check-ignore` confirma). **Falta:** revisão jurídica, que não é coisa de código.

---

## Ordem sugerida de execução

1. **Item 0** (captura atômica, harness `golden`, script do Azahar, quadro parado dos dois lados).
2. **Item 1** (as 3 cenas erradas), na ordem X/Y, OR/AS, Sun/Moon/US/UM; em seguida levar cada jogo até salvar e continuar.
3. **Item 4** (auditoria de serviços e `apt`/`fs`/`cfg`), em paralelo ao 1, porque as cenas erradas são provavelmente de estado/serviço.
4. **Item 2** (recursos do PICA), começando pelos que as cenas reais usarem (iluminação e névoa primeiro).
5. **Item 3** (efeitos do DSP e AAC), com a música real dos jogos como critério.
6. **Itens 5 e 6** (frontend, mutações, sanitizadores, fuzz, regressão por cena).
7. **Item 7** (Linux, AppImage, `.exe`, capturas) e o **item 8** (documentação e fichas), fechando com a revisão de conformidade.

## Critério de "100% fiel"

O motor só é declarado completo quando, para **cada um dos 8 jogos**: (a) a introdução, o mundo, uma batalha, o menu e salvar/continuar funcionam
do início ao fim; (b) quadros-chave batem com o Azahar com tolerância documentada e a diferença residual tem causa conhecida; (c) o som bate nos
pontos de comparação; (d) todos os testes, mutações, sanitizadores e fuzz passam; (e) AppImage e `.exe` abrem o jogo a partir de um arquivo só; (f)
a documentação diz, jogo a jogo, o que é verificado e o que não é.
