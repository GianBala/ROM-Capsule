# Defeitos conhecidos

Catálogo dos defeitos encontrados nas revisões independentes de 18/10/2026, que **não** foram corrigidos (salvo onde está escrito). A causa, a
correção recomendada e o código de cada reprodução estão nos relatórios completos:

- analise-2026-10-18.md: problemas gerais (R1–R7) e gráficos (G1–G5);
- analise-codigo-2026-10-18.md: 17 grupos de defeitos de motor (C01–C17) e outras lacunas;
- evidencias-2026-10-18/: os executores de reprodução e o `resultados.txt`.
- conformidade-2026-10-20.md: o que foi corrigido em 20/10/2026 (F1 a F5, G1, G3, C09 a C11, C13 e quase todos os catálogos de fidelidade), com as medidas.

Os executores são **diagnósticos, não testes de aprovação**: erros de sanitizador e tempos esgotados são o resultado esperado no código atual. Não use
`reproduzir.py` como critério de integração contínua. Os 22 resultados foram reproduzidos de novo, com o mesmo resultado, ao preparar esta
documentação (`python3 docs/evidencias-2026-10-18/reproduzir.py`).

**Validação.** Os achados foram validados de forma independente em validacao-das-analises-2026-10-18.md (reproduções próprias, testes
Mooneye e referências de hardware). Resultado: 25 de 29 confirmados, 2 com ressalva, **1 contestado (G2)** e 1 plausível (G4). As colunas "P" abaixo são as dos relatórios;
a validação **revisou a prioridade para baixo** em vários itens (nenhum continua P1; ver a tabela de lá).

**Alcance.** São reproduções sintéticas (ROMs montadas à mão, chamadas diretas às funções): provam que o defeito existe no código, mas não dizem quais
cenas dos jogos de Pokémon o exercitam. Nenhuma ROM comercial íntegra foi demonstrada derrubando o programa. Mesmo assim, são o backlog de
robustez e de integridade dos saves do projeto. Prioridades: P1 = corrigir antes de ampliar o uso; P2 = importante, depende de uma condição;
P3 = manutenção ou impacto secundário.

## Resumo

| Estado | Itens |
| --- | --- |
| Corrigidos (18/10) | R4 (capturas aprovavam execução que falhou), R5 (`make GAME=<Jogo>` não compilava), R7 (documentos ausentes) |
| **Corrigidos (20/10, ver conformidade-2026-10-20.md)** | **F1, F2, F3, F4, F5** (o que o jogador via), G1, G3, C02, C09, C10, C11 (a temporização do Game Boy e do Color por ciclo de máquina: Mooneye de 25 para 60 de 75), C13; **parcial:** C08 (o som e o vídeo do `RegisterRamReset` já reiniciam; SIO, DMA e timers não) |
| Deixou de se aplicar | G4 (o 3D foi refeito segundo o melonDS; 0 de diferença na família de translucidez) |
| **Corrigidos (27/10, ver conformidade-2026-10-27.md)** | **R1, R3, C01, C03, C04, C05, C06, C07, C08 (inteiro), C12, C14 (os dois casos), C16, C17, G5** |
| **Corrigidos (27/10, checkup, ver checkup-2026-10-27.md)** | **J1 a J4** (a janela abre sem renderizador acelerado e sem servidor de som; `--scale` absurdo; textura nula) |
| Abertos | as lacunas; da quinta revisão **nenhum**. **R2, R6, C15 e N5-09 foram corrigidos em 11/11/2026** (`15bca5e`, `11390c1`, `05a6c6b`, `3aca43d`) |
| **Quinta revisão (11/11)**, ver a seção abaixo | **corrigidos:** N5-07, R2, R6, C15, `dma_vram_read`, a espera do `--link` sem janela (N5-15), N5-09, N5-17, N5-18 e N5-19; **fechados:** N5-10 e N5-13; N5-08 é do oráculo; **corrigidos em 12 e 13/11:** N5-20 (os afins do BIOS do GBA) N5-23 ("Link error" ao entrar na sala de troca do GBA: as chamadas longas do BIOS não deixavam as interrupções entrarem) e N5-24 (Pokémon recebido pelo cabo do Game Boy e do Color com bytes deslocados: o escravo descartava a partida seguinte do mestre); **abertos (P3, sem decisão, sem aparelho):** N5-21 (som mestre desligado) e N5-22 (teclado, modo E e máscara vazia) |
| Contestado | G2 (o motor segue mGBA e Tonc; ver a validação) |

## Problemas gerais (primeira revisão)

| ID | P | Onde | Sintoma | Estado |
| --- | --- | --- | --- | --- |
| R1 | P1 | `systems/gb/src/bus.c`, `systems/gbc/src/bus.c` | uma ROM de 0x150 bytes é aceita (zero bancos passa no teste de potência de 2); a primeira leitura da ROM dá `heap-buffer-overflow` sob ASan | aberto |
| R2 | P1 | `bus.c` (GB, GBC, GBA), `sys.c` (DS) | se o arquivo `<save>.lock` não pode ser aberto, ou `flock` falha por outro motivo que não `EWOULDBLOCK`, a carga segue sem trava: dois processos abrem o mesmo save. **Ressalva:** o código documenta isso como escolha ("qualquer outro erro abre sem trava") | **corrigido em 11/11/2026** (`15bca5e`: avisa o usuário, nos 4 motores) |
| R3 | P1 | funções de save dos quatro motores, `main_single.c` | erro ao gravar (disco cheio, permissão) só vai para o `stderr`; a interface fecha sem avisar e o jogo acha que salvou | aberto |
| R4 | P1 | `common/scripts/capturas.sh` | imagens de execuções anteriores podiam fazer o script dizer "IGUAIS" mesmo com o jogo falhando | **corrigido em 18/10/2026** (apaga os resultados anteriores no começo, exige as 60 imagens e sai com erro se algum jogo falhar) |
| R5 | P2 | `Makefile` | `make GAME=Red` só gerava o `game.h` e não compilava | **corrigido** (`.DEFAULT_GOAL := build` quando `GAME` é dado) |
| R6 | P2 | `main_single.c`, `nds/src/main.c`, `resample.c` | em 0,1x são necessárias cerca de 7.350 amostras de saída por quadro, mas o frontend só aceita 4.096: o excedente se acumula e a entrada é descartada; o som falha e a câmera lenta não mantém a velocidade. **Medido em 27/10/2026** com uma senoide: 0,1x sai com 55,7% das amostras, 46,5 Hz em vez de 44 e estalos; de 0,25x a 8x a saída é exata (checkup-2026-10-27.md) | **corrigido em 11/11/2026** (`11390c1`: o buffer de `pace_audio` comporta 0,05x) |
| R7 | P3 | `docs/` | referências a `manutencao.md` e `limitacoes-e-futuro.md` sem os arquivos | **corrigido** (os dois documentos existem); a verificação de links agora é o script `common/scripts/verifica-docs.py` |

## Gráficos

| ID | P | Sistema | Sintoma | Onde |
| --- | --- | --- | --- | --- |
| G1 | P2 | GBA | sprites com tile ≥ 512 desaparecem nos modos bitmap (3 a 5): a base da VRAM de OBJ muda e o índice completo é somado | `ppu.c:97,134` |
| G2 | P2 | GBA | **contestado:** o relatório diz que a ordem da OAM deve vencer sempre; o motor deixa um sprite posterior cobrir o anterior só se a sua prioridade numérica for estritamente menor, como o **mGBA** e o **Tonc** descrevem. Não alterar sem teste de hardware | `ppu.c:140` |
| G3 | P2 | GBA | bitmaps ignoram deslocamento, rotação e escala de BG2 (matriz e pontos de referência) | `ppu.c:79–86` |
| G4 | P2 | DS | a transparência do 3D é perdida quando a mistura interna está desligada: o alpha vira 31 | `gpu3d.c:670` |
| G5 | P2 | DS | com a janela no tamanho mínimo (320x360) as telas são cortadas (12 pixels por borda na vertical, 96 na horizontal) | `main.c`, `common/src/layout.c` (`layout_min_window`) |
| G6 | P1 | DS (geração 5) | **personagens e NPCs sumidos** no mundo de Black e White (achado em 18/11/2026 no save do Black, no Battle Subway: 377 polígonos contra 381 no melonDS; os quatro que faltavam eram os quadriláteros do jogador e do NPC). Causa: a FIFO de comandos do 3D não tinha tempo (`GXSTAT` constante, DMA de modo 7 e interrupção imediatos), e o jogo, que escreve esses quadriláteros por escrita direta depois de esperar a FIFO ficar livre, misturava a escrita com a lista do mapa que um DMA ainda despejava; a matriz de recorte lida pelo jogo trazia o modelo empilhado e o quadrilátero saía atrás da câmera. **Corrigido em 18/11/2026** (DS-11); os testes antigos não pegavam porque nenhum comando de teste lia o `GXSTAT` e as cenas de jogo comparadas eram só a abertura e o jogo novo. **Atenção, o executável de um jogo já instalado leva o motor dentro de si:** o `PokemonBlack.exe` criado pelo launcher em 18/11 às 11:45 (antes da correção) continua com o defeito (a plataforma do Battle Subway aparece sem jogador nem NPCs no save do perfil 2) até o launcher ser refeito e a build atualizada ("Atualizar build"); com o motor do repositório a mesma cena, o interior do trem e a batalha mostram todos (conferido em 24/11/2026, também com `POKE_DS_TIMING=1` e com a composição pulada pelo turbo) | `gpu3d.c`, `sys.c`, `mem.c` |
| G7 | P2 | DS (opção `POKE_DS_TIMING=1`) | **tela preta no White** a partir do quadro 640 do jogo novo, só com o tempo do barramento ligado (achado em 18/11/2026 pela medida do tempo do barramento). Causa: a interrupção da FIFO 3D é de **nível** e o nosso reconhecimento do `IF` (`g3_irq_acked`) só reagendava eventos futuros; com o tempo ligado a fila já estava vazia no reconhecimento e a interrupção nunca mais vinha, o jogo esperava uma bandeira que só a rotina dela liga. Introduzido junto com o DS-11 e escondido porque os testes só exerciam a FIFO com o tempo desligado. **Corrigido em 18/11/2026**: o reconhecimento refaz a checagem, como o melonDS; três testes na `engine_test` e o mutante `fifo-ack-sem-reavaliar` | `gpu3d.c` |
| G8 | P1 | DS (Black 2 e White 2) | **o jogo travava em tela preta ao usar Fly** (achado em 24/11/2026 no save do perfil 2 do Black 2: Fly com o 2º Pokémon da equipe). Causa: o overlay do mapa confere o cartucho lendo por comando B7 blocos de 0x200 bytes em "capacidade do chip + X" e exige o mesmo CRC32 dos blocos em X (um chip de ROM não liga as linhas de endereço acima da sua capacidade, então o endereço dá a volta); o motor devolvia `0xFFFFFFFF` para tudo que passava do fim do arquivo (a ROM do Black 2 tem exatamente 512 MB), a conferência falhava e o jogo apagava a pilha e o próprio overlay (`MI_CpuFill32`) e chamava a rotina de terminação do SDK (ARM9 parado com as interrupções desligadas). O melonDS passa pela mesma conferência. **Corrigido em 24/11/2026:** `card_word` espelha o endereço pela capacidade do chip (menor potência de 2 que comporta a ROM, a mesma do ID do chip) antes da regra de "abaixo de 0x8000"; entre o fim de um arquivo menor que o chip e o fim do chip continua `0xFF`. Quatro casos novos na `engine_test` (falham sem a correção). Só o overlay do Fly do Black 2 foi visto fazendo essa conferência; o White 2 tem a mesma ROM de 512 MB e provavelmente o mesmo código, mas não foi exercitado (nenhum save com Fly), e o Black 1, com os saves que existem (dentro do Battle Subway, onde Fly é proibido), também não | `cart.c` |

**Estado em 20/10/2026:** G1 e G3 estão corrigidos (sprites e fundos de bitmap reescritos); G4 deixou de se aplicar (3D refeito); G2 segue contestado; G5 segue aberto. A "faixa de ruído nos fades do título de Black e White 2", sem causa até 18/10, era a captura de tela do DS lendo
uma linha de 2D que não tinha sido calculada (achada e corrigida em 20/10: os fades batem com o melonDS); o W-buffer do 3D agora é respeitado.

## Motores e persistência (segunda revisão)

| ID | P | Sistema | Defeito |
| --- | --- | --- | --- |
| C01 | P1 | GBA | o ponteiro do relógio (`game_offset`, `rtc.c:53–65`) soma 0x98 com 32 bits e dá a volta: um endereço alto passa na validação e vira índice em `g->ewram` (SEGV sob ASan) |
| C02 | P1 | GBA | salto condicional Thumb para trás desloca à esquerda um valor negativo (`cpu.c:608`): comportamento indefinido em C (UBSan) |
| C03 | P1 | GBA | BitUnPack com largura de origem 0 e Huffman com largura 0 ou árvore sem folha travam no BIOS (`bios.c:124–162`); o DS já tem essas proteções |
| C04 | P1 | DS | o cabeçalho do ARM7 não é validado antes do boot (`sys.c:356–374`): deslocamento/tamanho fora do arquivo preenchem com zeros ou ficam em laço de bilhões de iterações |
| C05 | P2 | GB, GBC, GBA | um save com tamanho diferente do esperado é lido pela metade e regravado com o tamanho do cartucho, sem aviso nem backup (o DS já move para `.invalido`) |
| C06 | P2 | DS | quando os 100 nomes `.invalido`..`.invalido99` existem, o último backup é sobrescrito (`cart.c:219–226`) |
| C07 | P2 | GBA | SoftReset limpa a IWRAM antes de ler o seletor em 0x7FFA: sempre volta à ROM (`bios.c:215–219`) |
| C08 | P2 | GBA | RegisterRamReset não reinicia os periféricos efetivos (o bit de som zera `g->io`, mas o estado real está em `g->apu`; SIO e DMA/timers ficam de fora) |
| C09 | P2 | GB, GBC | a entrada no modo 3 não recalcula a linha STAT: com os modos 2 e 0 habilitados a interrupção do HBlank se perde (`ppu.c:111/119`) |
| C10 | P2 | GB, GBC | `EI` seguido de `EI` posterga a habilitação das interrupções (IME fica 0 após o segundo) |
| C11 | P2 | GB, GBC | escrever em DIV ou TAC não gera a borda do timer; a recarga de TIMA é imediata, sem a janela de um ciclo |
| C12 | P2 | DS | escrita de um byte nos timers (reload e controle) destrói o outro byte: `0x1234` + byte alto `0x56` vira `0x5600`; escrever 0 no byte alto do controle desliga o timer |
| C13 | P2 | GBA | `wave_pos` é um `int` que só cresce: estoura (comportamento indefinido) após cerca de 17 minutos emulados sem novo trigger do canal |
| C14 | P2 | GBA, DS | overflow assinado: `Div` com `INT32_MIN` / 1 (negação) e `SMLALxy` com acumulador no limite |
| C15 | P2 | GBC | rodapé de relógio inválido (bit alto ligado) dispara deslocamento indefinido antes de ser rejeitado (`rtc.c:195`) |
| C16 | P3 | GB, GBC, GBA | falhas de carga deixam a ROM alocada: o `input_test` do GB sob LeakSanitizer vaza 7.340.032 bytes em sete alocações |
| C17 | P2 | vários | `malloc`/`calloc` sem conferência (`bus.c`, `bios.c`, `gpu3d.c`); com `calloc` retornando NULL, a descompressão RLE do GBA escreve num ponteiro nulo |

**Estado em 20/10/2026:** C02 (salto Thumb para trás) deixou de deslocar um valor negativo; C09 (STAT), C10 (`EI`) e C11 (DIV e TAC) foram resolvidos pela temporização por ciclo de máquina do Game Boy e do Color, com os testes Mooneye correspondentes (`intr_2_*`, `ei_sequence`, `ie_push`, `tim*`, `div_write`, `tima_*`) passando; C13 (`wave_pos` do GBA) agora dá a volta em 64 amostras;
C08 está parcial. Os demais seguem como estavam.

**Estado em 27/10/2026:** R1, R3, C01, C03, C04, C05, C06, C07, C08, C12, C14, C16, C17 e G5 foram corrigidos, cada um com teste e mutante que o pega (a coluna "Onde" acima é o código de 18/10). O que mudou para o usuário: erro ao gravar o save e ROM recusada agora abrem uma
caixa de aviso; um save de tamanho inesperado é copiado para `<save>.orig` antes de ser regravado. Detalhes, medidas e commits em conformidade-2026-10-27.md.

## Revisão de fidelidade (18/10/2026)

Achados da comparação com o mGBA e o melonDS, em revisao-fidelidade-2026-10-18.md: são diferenças que o **jogador vê ou ouve**, não robustez de código. **Todos foram corrigidos em 20/10/2026** (a coluna "Onde" é o código de 18/10); o que mudou
e as medidas estão em conformidade-2026-10-20.md.

| ID | P | Sistema | Sintoma | Onde |
| --- | --- | --- | --- | --- |
| F1 | P1 | GBA | em FireRed e LeafGreen o Oak e o Pokémon da introdução não são desenhados: `BG2PA/PD` e `BG3PA/PD` começam em 0 em vez de 0x100 (é a parte de vídeo de C08, agora com consequência visível) | `bus.c:435`, `bios.c:208` |
| F2 | P1 | DS | em Black, White, Black 2 e White 2 as figuras da introdução saem como silhuetas pretas: um pixel 3D opaco é misturado com `BLDALPHA` = 0 em vez de usar o alfa do pixel | `ppu.c:403,411` |
| F5 | P1 | DS | o jogador e os NPCs somem em partes de Twinleaf Town (relato do usuário) e o Lugia do título do SoulSilver quase não aparece: `emit_poly` recorta só nos planos próximo e distante, e o terreno fora da tela enche a lista de 2.048 polígonos (316 na referência); o que é enviado depois é descartado | `gpu3d.c:134` |
| F3 | P2 | todos | o som sai 10 a 14 dB mais baixo que no mGBA e no melonDS (pico de −11,6 dBFS no Game Boy contra −1,1) | `apu.c:208–236` e equivalentes |
| F4 | P2 | DS | derivado do código, sem cena que o mostre: a névoa do 3D liga pelo bit 6 de `DISP3DCNT` (modo) em vez do bit 7 (habilita) | `gpu3d.c:798` |

Também esclarecido: o menu Start do HeartGold não abrir no quarto acontece igual no melonDS (comportamento do jogo, não defeito). Os 60 hashes de referência das capturas **não** pegavam F1, F2 nem F5 (o do título do SoulSilver, quadro 900, até guardava a tela errada). Depois das correções a referência foi regenerada depois de conferir as imagens;
mudaram os de Red e Blue (quadro 400, agora iguais aos do mGBA), do SoulSilver e dos títulos de Black, White, Black 2 e White 2 (a tela de baixo tinha lixo).

## Catálogos de referência (melonDS e mGBA)

Duas análises de 18/10/2026 compararam o código e o comportamento dos quatro motores com o melonDS e o mGBA e catalogaram as diferenças com medida e prioridade. Elas **não são
defeitos reproduzidos em jogo** (a não ser onde dizem), e sim a lista do que falta para o motor se comportar como a referência. Os itens que já tinham ID aqui ficam com o mesmo
nome; os novos têm IDs próprios. **Em 20/10 quase todos foram feitos**: o estado de cada um está no começo dos dois documentos.

| Documento | Itens | Os de maior peso (P1) |
| --- | --- | --- |
| analise-melonds-2026-10-18.md (DS) | DS-01 a DS-30 | DS-01 (F5), DS-04 e DS-13 (geometria e arestas inteiras), DS-15 (teste de profundidade), DS-24 (F2) |
| analise-mgba-2026-10-18.md (GB, GBC, GBA) | GB-01 a GB-12, GBA-01 a GBA-13 | GBA-01 (F1); GB-01, GB-02 e GB-03 correspondem a C09, C11 e C10 |

## Outras lacunas observadas

- **Restaurar padrões não sincroniza o link nem o relógio em execução:** o menu volta `link = desligado` e o relógio ao do PC, mas só chama `link_enable` para `MR_LINK` e
  `clock_engine_apply` para `MR_CLOCK`; se o cabo estava ligado (ou o relógio fixado num horário), a configuração mostra o padrão enquanto o motor continua com o valor antigo
  até outra ação. (O item do relógio foi achado na validação, não nos relatórios.)
- **Erros ao salvar as configurações são descartados** (`menu.c`, o retorno de `settings_save` é ignorado), e há truncamento de caminhos longos
  sem diagnóstico.
- **`verifica-reset.sh`:** uma tela diferente depois do combo não prova o retorno ao estado inicial; o critério é fraco.
- **Mutações que não compilam contam como "pegas"** (`pego (o build quebrou)`): a contagem de 177 pode superestimar a capacidade de detecção;
  separar mutante inválido de defeito detectado por teste é trabalho futuro.
- **Linha de comando e modo sem janela:** números entram por `atoi`/`sscanf` sem faixas consistentes; o modo sem janela devolve sucesso mesmo com
  falha ao gravar uma captura; faltam testes de entrada inválida.
- **Vídeo:** falha ao criar a textura não é tratada como fatal e só se tenta renderizador acelerado (sem fallback por software).
- **Persistência repetida:** trava, validação do save, temporário exclusivo, backup, `fsync` e `rename` existem em quatro versões que já divergem; uma
  implementação comum evitaria isso (e deveria vir antes de qualquer fusão dos núcleos GB e GBC).
- **Paridade entre motores:** as proteções do BIOS e do deslocamento Thumb que o DS tem não existem no GBA; GB e GBC compartilham EI, STAT e DIV. Vetores
  de teste compartilhados reduziriam esse desvio.

## Sanitizadores: o que está e o que não está verificado

- **DS:** na revisão de 17/10 as suítes, a ROM de teste e os nove jogos (2.500 e 9.000 quadros) passaram sem acesso fora dos limites e sem vazamento, e
  os erros achados foram corrigidos (ver [sistemas/nintendo-ds.md](sistemas/nintendo-ds.md)). A segunda revisão de 18/10 ainda achou C04, C06, C12 e
  C14 no DS (nenhum é acesso fora dos limites).
- **Game Boy, Color e GBA:** as suítes **não** foram rodadas com sanitizadores antes de 18/10. Sob ASan/UBSan com os vazamentos desligados (`ASAN_OPTIONS=detect_leaks=0`)
  as 11 suítes passam; com os vazamentos ligados, o `input_test` do Game Boy falha por C16. Por isso **não** há aprovação completa com sanitizadores
  nesses três sistemas.
- **Rodada de 20/10/2026:** depois de reescrever os motores, as suítes dos quatro sistemas e os 20 jogos (1.400 quadros; nove deles com 5.000) passam sob ASan e UBSan com os vazamentos desligados; ela achou e corrigiu C02 e um deslocamento de byte negativo no mixer novo do GBA. Com os vazamentos ligados não foi rodada.
- **Rodada de 27/10/2026:** as suítes dos quatro sistemas (415, 525, 620 e 829 `ok:`) e os 20 jogos (3.000 quadros no Game Boy e no Color, 1.400 no GBA e no DS, o DS também com `POKE_DS_TIMING=1`) passam sob ASan e UBSan **com os vazamentos ligados**, 0 relatórios. Ela achou duas ROMs de teste do DS que não liberavam o save (só dos testes) e confirmou que o C16 do motor está fechado.
- **Fuzz do relógio e das configurações:** 50.000 casos por sistema (200.000) passam sob ASan/UBSan; ele não cobre os carregadores de ROM e de save.
- O compilador também aponta, com `-fanalyzer`, avisos de ponteiros nulos possíveis em alocações: sete no relatório e oito na minha execução (GCC 13.3, `-O1`), todos em `gba/bios.c` (não são defeitos independentes).

## Nintendo 3DS (23/12/2026)

O motor do 3DS é o mais novo; a lista do que falta verificar está em [sistemas/nintendo-3ds-pendencias.md](sistemas/nintendo-3ds-pendencias.md). Defeitos **abertos**:

- **Y2R: a rotação é aceita e guardada, mas não aplicada:** a conversão nunca gira a imagem (nenhum dos 8 jogos a pediu até onde se jogou).
- **`SETEND BE` é ignorado:** a flag E do cpsr liga, mas leituras e escritas seguem little-endian (nenhum jogo deveria usar dados em big-endian).
- **Caracteres que só existem na fonte do sistema** saem em branco: a fonte é parte do firmware e não vem nas ROMs.

Os defeitos que estavam abertos em 3/11/2026 foram corrigidos: a abertura do X e do Y parava (agendador), as cenas 3D do Omega Ruby e do Alpha Sapphire saíam pretas, a janela do modelo 3D dos jogos da
geração 7 ficava cinza, a música do X e do Y era muda (faltava o AAC) e nenhum jogo rodava em tempo real. A história de cada um está em [sistemas/nintendo-3ds-historico.md](sistemas/nintendo-3ds-historico.md).

Defeitos **corrigidos** em 3/11/2026 (todos com teste e mutação): o sentido do culling de faces estava ao contrário (todo modelo 3D com culling sumia); o DSP lia os campos de 32 bits sem trocar as
metades de 16 bits (os buffers de som reais eram descartados), tinha o estado de buffer diferente do console e o ciclo das duas regiões errado; o **cache de blocos de textura corrompia o heap** em textura
com largura ou altura que não é múltipla de 8; laços e IFs aninhados do shader sem limite global, e um IF com destino para trás que recursava até estourar a pilha; conversões de `float` para inteiro com NaN
e infinito, o deslocamento da unidade de mídia vindo da imagem, **contagens de tabela do CRO sem validar** (uma contagem de milhões de entradas prendia o `LoadCRO`), o **deslocamento dos dados do CRO
dando a volta em 32 bits** (a cópia lia fora do buffer) o **`DisplayTransfer` com largura ou altura que não é múltipla de 8** em imagem em blocos (escrevia além do buffer) a **máscara de escrita do estêncil**, que era ignorada (o estêncil era sempre gravado inteiro), o **buffer de cor RGB8**, que não era tratado (lido e gravado como 16 bits), e a **profundidade D16**, em que o valor lido replicava os bits e o do fragmento não (um empate virava "menor"), o **pixel sobre uma aresta compartilhada**, contado nos dois triângulos (a diagonal de um quadrado era misturada duas vezes), e o **recorte "só fora"**, que era ignorado.

Busca de defeitos de imagem em **23/12/2026** (o motor contra a documentação da GPU, contra o espelho em OpenGL e contra o Azahar): nenhum defeito visível nos jogos. As divergências achadas são de recursos que
os 8 jogos não usaram nas cenas vistas, e foram **corrigidas**, com teste e mutação:

- **Saídas do shader de vértices:** a máscara de saída salta registradores; os atributos seguintes iam para o lugar errado quando ela tinha um buraco.
- **Atributos do vértice:** o alinhamento dentro do buffer, e um atributo marcado como fixo que também estava no buffer (o fixo ganha).
- **Shader de geometria:** os modos de primitiva variável e fixa eram uma aproximação errada; o booleano 15 não ficava ligado depois da primeira execução.
- **Quarta unidade de shader:** sem shader de geometria, o que se escreve nas unidades de vértices vale também para ela.
- **`TextureCopy`:** o tamanho é copiado de 16 em 16 bytes, e sem intervalo a largura da linha não conta.
- **Mapa de sombras:** a leitura comparava um texel só; agora compara os quatro em volta e mistura os resultados.

Achados jogando 12 jogos em **28 e 29/12/2026** e **corrigidos** em 29/12, todos com teste e mutação:

- **Tela preta sem volta no Photo Club e no Hall da Fama (Ultra Sun, Ultra Moon):** a leitura do cartucho terminava na hora. O jogo pede os arquivos em outra thread e conta com o tempo dela para liberar a
  memória do anterior; sem esse tempo, a memória enchia. Agora cada leitura faz a thread que a pediu esperar (0,6 ms mais 95 ns por byte, cerca de 10 MB/s): é a média
  medida por terceiros em consoles O3DS e O2DS; nós não a medimos. O carregamento até o mundo ficou de 1 a 1,7 s mais longo.
- **Pokémon invisível no Surf e no Strength (X, sem alta resolução):** a profundidade 1,0 num buffer de 24 bits dava a volta e virava 0.
- **Pontinhos nas emendas do cenário (Sun, Ultra Sun):** os vértices eram arredondados a 1/16 de pixel. Quando o vértice de uma malha cai no meio da aresta de outra, o arredondamento abria uma fresta. Agora é 1/1024.
  A precisão do console não é conhecida; o Azahar supõe 1/16.
- **Só na alta resolução:** o chuvisco nas pedras de Poni (Sun), a linha preta na tela de apelido (X) e a memória que crescia a cada voo livre (Alpha Sapphire, de 971 para 449 MB no primeiro voo). Ver
  [sistemas/nintendo-3ds.md](sistemas/nintendo-3ds.md).

Nos jogos de DS, na mesma busca: a piscada fora de ordem nas batalhas e a borda preta de um ponto em volta da tela na alta resolução ([sistemas/nintendo-ds.md](sistemas/nintendo-ds.md)).

Dois efeitos que parecem defeito e **não são**, porque o Azahar mostra o mesmo: os pontos brancos na cena do caminhão do Omega Ruby e o corte reto na explosão do Tackle.

Verificação com sanitizadores: ASan, UBSan, LeakSanitizer e TSan (com a rasterização em threads de verdade) passam no `engine_test` no Linux, e o UBSan em modo armadilha no Windows, também em campanhas de fuzz
(listas de comandos da GPU, contêineres, comandos IPC, módulos CRO e filas GX). Os números de cada rodada estão em [sistemas/nintendo-3ds.md](sistemas/nintendo-3ds.md#testes-e-como-rodar).

## Quinta revisão, no Windows (11/11/2026)

Erros detectados pela revisão independente de [conformidade-2026-11-11.md](conformidade-2026-11-11.md) (IDs `N5-xx`, os mesmos de lá). **Nenhum P1 nem P2.** O que ainda está aberto vem primeiro.

| ID | P | Sistema | Erro | Estado |
| --- | --- | --- | --- | --- |
| N5-09 | P3 | Color | o destino de um DMA que passa de `9FFF` (Gambatte `dma_dst_wrap_1` e `_2`): os dois testes só diferem no bit 5 do `HDMA3` (`DF` e `FF`) e esperam resultados opostos; os modelos "volta" e "descarta" passavam um de cada. Semente 1030 do fuzz de CPU | **corrigido** em `3aca43d`: o bit 5 do `HDMA3` não conta no endereço inicial, mas decide o que acontece ao passar de `9FFF` (desligado: o destino volta para `8000`; ligado: o resto se perde; em repouso, `0xFF`, o bit está ligado). Os dois testes passam (Color 1.434 → 1.435, sem perdas); 3 verificações e 4 mutantes. Explicação de aparelho: nenhuma além do resultado medido; a semente 1030 do fuzz contra o mGBA continua diferindo, pois o mGBA descarta sempre |
| N5-10 | P3 | Color | duas sementes do fuzz de CPU (3128 e 7489) divergiam na leitura da memória com um DMA em andamento | **fechado** (`af50c71`): a 3128 era o harness lendo a OAM crua (com `gb_cpu_read` fica igual); a 7489 escreve `3` em `FF70` e lê um banco de WRAM nunca escrito (conteúdo de energização: indefinido no aparelho) |
| N5-13 | P3 | DS (ARM7) | `cpu_ds_*` em modo ARM: 15 de 2.000 programas diferem do melonDS | **fechado como defeito do melonDS**: os 15 satisfazem a relação do ARM7TDMI para acesso desalinhado (`LDRH` gira a meia palavra 8 bits; `LDRSH` dá o byte do endereço ímpar com sinal); o melonDS devolve a meia palavra crua |
| N5-08 | — | DS (oráculo) | o **melonDS compilado com o GCC 15 do MinGW** difere do compilado com o g++ 13 do Linux em `DS3DC sombras côncavos` (19 de 60 sementes); contra o nosso motor o Linux dá 0 de 60 | **registrado**: não é defeito do motor; confira um resultado estranho do oráculo compilando-o também no Linux |
| N5-07 | P3 | Color | os registradores HDMA1 a HDMA4 começavam em `0x00`; o mGBA os inicia em `0xFF` (origem `FFF0`, destino `9FF0`); um GDMA sem origem nem destino programados copiava ROM para a VRAM | **corrigido** em `3439cbf`, com teste e mutante |
| N5-15 | P3 | todos (`--headless --link`) | no Windows um jogo sozinho com `--link` levava **156 s** para desistir de esperar o par (no Linux, ~10 s); sem a pasta do ponto de encontro o laço girava sem dormir | **corrigido** em `776b7de`: `link_wait_peer` espera 10 s de relógio real; teste e mutante |
| N5-16 | P3 | Color | o DMA com origem em `8000–9FFF` copiava o conteúdo da VRAM; no aparelho a leitura devolve `0xFF` (Gambatte `dma_vram_read`, que só o mGBA passava) | **corrigido** em `6b45157` (Color 1.404 → 1.405 acertos no Gambatte), com teste e mutante |
| N5-17 | P3 | Color | desligar o bit do modo 0 no STAT (`FF41`, bit 3) logo antes do fim do desenho chegava cedo demais em velocidade simples: a interrupção do modo 0 não saía, e no aparelho ela sai (Gambatte `m0enable/disable_scx2`, `3`, `4`, `7` `_2` e `disable_2`) | **corrigido** em `865b36a` (atraso de 4 pontos só ao desligar o bit, só no Color em velocidade simples; achado por varredura do deslocamento contra a bateria); Color 1.405 → 1.410 acertos sem perda; 3 testes e 3 mutantes |
| N5-18 | P3 | Color | sair do HALT por uma interrupção STAT do modo 0, sem IME, quando o fim do desenho cai no último ponto de um passo de máquina, devolvia o controle um passo cedo (Gambatte `late_m0int_halt_m0stat_scx3_*`, `late_m0irq_halt_m0stat_scx3_1b`, `m0irq_m0stat_scx3_2` e `_ds_2`) | **corrigido** em `f7e6e71` (1 ciclo a mais, só Color, sem IME, `mode0_dot & 3 == 3`): 1.410 → 1.415 acertos, sem perda; 3 verificações e 2 mutantes; **regra empírica** (achada por varredura), sem explicação de aparelho além da sincronização com o passo; com IME ela perdia um teste e não foi adotada |
| N5-19 | P3 | Color, original | a primeira linha depois de ligar o LCD começava no ponto 5, e o desenho 75 pontos depois da escrita; no aparelho são 77 (Gambatte `frame0_*`, `frame1_*`, `late_m0irq_vs_tima`, `m0int_m3stat` e outros, 21 só no Color e 38 no original) | **corrigido** em `ed9061c` (Color, velocidade simples) e `f346d81` (original): ponto inicial 3; Color 1.415 → 1.434, original 790 → 826, com 2 perdas nos dois (`frame0` e `frame1` `m3stat_count_1`); a velocidade dupla segue em 5; achado por varredura do ponto inicial |
| N5-20 | P3 | GBA | `BgAffineSet` (`SWI 0x0E`) e `ObjAffineSet` (`0x0F`) diferem do mGBA no último bit: o nosso arredonda ao mais próximo (`lrint`) os parâmetros 8.8, o mGBA **trunca em direção a zero** (float de 32 bits), e o mGBA calcula o deslocamento inicial do `BgAffineSet` com os coeficientes **sem** truncar (o nosso usa os truncados; caso medido: x0 = −705.149 no mGBA, −704.980 no nosso, exato −705.149,7). Em 3.000 sementes o `ObjAffineSet` diverge em 98% dos casos (com truncamento sobram 36 em precisão dupla e 27 com `sinf`/`cosf`); no `BgAffineSet` os `pa` a `pd` ficam iguais com truncamento e os deslocamentos diferem de 1 a 169 (em 8.8) | **corrigido em 12/11/2026**: `affine_set` (`systems/gba/src/bios.c`) passou ao mesmo cálculo do mGBA (float de 32 bits, parâmetros 8.8 divididos por 256, resultado vezes 256 truncado em direção a zero, deslocamento do Bg a partir dos coeficientes sem truncar); **0 divergências em 5.000 sementes de cada chamada**, com entradas pequenas e aleatórias (antes 98% e 100%). 4 verificações novas em `engine_test` (vetores medidos no mGBA, inclusive os que separam truncar de arredondar e do piso) e 3 mutantes (`bios-afim-desloca-truncado`, `bios-afim-arredonda`, `bios-afim-angulo-completo`), todos pegos; as 15 capturas dos 5 jogos de GBA seguem **iguais**. **Ressalva:** o alvo foi o mGBA (o oráculo do projeto); nenhum dos dois foi comparado com o BIOS do aparelho (tabela de seno de 1.14 e inteiros), então, se o BIOS real divergir do mGBA, o N5-20 volta. As outras 17 chamadas medidas (`Div`, `DivArm`, `Sqrt`, `ArcTan`, `ArcTan2`, `CpuSet`, `CpuFastSet`, `BitUnPack`, LZ77 ×2, `Huffman`, RL ×2, `Diff` ×3, `MidiKey2Freq`) davam **0 divergências em 300 sementes cada** |
| N5-21 | P3 | GBA | **som mestre desligado**: o mGBA aceita e guarda escritas nos registradores de PSG (`0x062`, `0x072`, `0x078`, `0x07C`) feitas com `SOUNDCNT_X` bit 7 desligado, e o nosso as ignora; e ao desligar o mestre o mGBA zera os bits 0 a 3 de `SOUNDCNT_H` (`0x082`), o nosso os mantém. Medido em 12/11/2026 na leitura de E/S: 8 de 2.000 sementes (com o mestre ligado antes das escritas sobram 4) | **aberto, sem decisão**: sem o aparelho não sei qual política está certa; não conferi se algum dos 5 jogos de GBA escreve nesses registradores com o som desligado |
| N5-22 | P3 | GBA | `KEYCNT` com a interrupção ligada, modo E (bit 15) e máscara de teclas vazia: o mGBA dispara a interrupção de teclado (bit 12 do `IF`), o nosso não. 1 de 2.000 sementes | **aberto, sem decisão**: sem o aparelho não sei se a condição vazia dispara; não conferi se algum dos 5 jogos de GBA usa o teclado como interrupção nesse modo |
| N5-23 | P2 | GBA, cabo | **"Link error" ao entrar na sala de troca** do Cable Club (Ruby, Sapphire e Emerald; medido em Ruby↔Ruby, Ruby↔Sapphire, Ruby↔Emerald e Sapphire↔Emerald com cópias dos saves do usuário, 13/11/2026). O motor cobrava o custo de uma chamada longa do BIOS numa instrução só e não atendia nenhuma interrupção nesse tempo: o `LZ77UnCompVram` do tileset da sala custa 228.630 ciclos, quase um quadro, e nele o temporizador 3 e a serial do cabo ficavam parados. O jogo conta as transferências entre dois VBlanks e exige 9; com menos marca LAG_MASTER (bit 16 do `gLinkStatus`) e mostra o erro 262 quadros depois do último pacote. A troca jogada em Ruby↔Ruby, dada como feita na primeira versão deste catálogo, deixou de passar sem que teste nenhum visse (o custo de tempo das chamadas do BIOS entrou em `e96b0c5`, de 20/10/2026; não bisseccionei) | **corrigido em 13/11/2026** (`651247f`): o custo das chamadas de 1.024 ciclos ou mais corre depois da instrução, em fatias de 32 ciclos e com a CPU parada no retorno dela, e uma interrupção entra entre as fatias (o resto do custo volta quando o tratador devolve a CPU); o total de ciclos de cada chamada não muda. `engine_test`: durante uma chamada de 20.461 ciclos o tratador do TM0 roda 96 vezes (uma por 256 ciclos medidos) e o intervalo medido no TM1 é o mesmo de antes; sem interrupção ou com o bit I ligado a chamada não é interrompida. 4 mutantes (`bios-longa-atomica`, `bios-fatia-ignora-interrupcao`, `bios-custo-perdido`, `bios-custo-repetido`), todos pegos; as 15 capturas dos 5 jogos de GBA e as ROMs de teste seguem **iguais**; as três trocas passam em `troca_gen3.sh`. **Ressalva:** que o BIOS de verdade deixa as interrupções entrarem vem do tratador de `SWI` como o conheço (modo System com o bit I de quem chamou), não de uma medida no aparelho; e aqui uma interrupção espera no máximo 32 ciclos, no aparelho depende da instrução em curso. O caso de uma chamada longa feita dentro de um tratador, com outra ainda em curso, repunha o resto na hora: era o N5-25 |
| N5-25 | P1 | GBA, cabo | **"Link error" na batalha pelo cabo** da terceira geração (achado em 29/12/2026): 17 das 25 combinações ordenadas caíam, no começo ou no meio da luta; as trocas passavam. O jogo está numa chamada longa da BIOS (uma descompressão), o VBlank entra no meio e o tratador dele faz outra (um `CpuSet` de 2.402 ciclos). O motor só guardava uma chamada e cobrava o resto da primeira de uma vez, sem atender ninguém. Se o resto passava de uns 18.600 ciclos, duas interrupções do cabo viravam uma, a soma do pacote não batia e os dois jogos mostravam o erro. No teste sintético, 17 interrupções atendidas de 29 | **corrigido em 29/12/2026**: as chamadas longas formam uma pilha (`bios_call`, até 8, em `systems/gba/src/bus.c`), e cada uma continua em fatias quando a de cima termina. 6 verificações novas no `engine_test`, 18 mutantes `bios-*` pegos; as **25 batalhas** ordenadas entre Ruby, Sapphire, Emerald, FireRed e LeafGreen foram até o fim com o mesmo resultado nos dois lados, e 4 trocas foram conferidas nos bytes |
| N5-24 | P2 | Game Boy, Color (cabo) | **O Pokémon recebido numa troca com o grupo cheio chegava com bytes deslocados**: o apelido saía como "STOISE" no lugar de "BLASTOISE" e o nome do treinador original, os atributos e as strings de OT ficavam fora do lugar (visto no jogo ao abrir o grupo do Red depois da troca, com os saves do usuário, 13/11/2026). O escravo do cabo (`serial.c`) completava uma partida do mestre por vez e **descartava** a que chegava com a anterior ainda em curso no tempo dele (o lockstep deixa um lado uma janela à frente do outro); com o grupo de 6 da primeira geração (uns 400 bytes) 16 de 4.843 transferências se perdiam numa troca Red↔Blue, e o resultado mudava de uma execução para a outra, porque dependia de quando a mensagem chegava. Com um Pokémon só quase nunca acontecia, por isso as trocas feitas antes com um Pokémon implantado passaram | **corrigido em 13/11/2026** (`476f82f`, os dois motores): as partidas esperam numa fila de 8 e o escravo decide se estava armado quando o próprio tempo chega a t0 (o mesmo estado que o mestre consulta), completando em t0 mais a duração se ainda armado. `engine_test` do Game Boy e do Color: 64 transferências seguidas, o escravo recebe 1 a 64 e o mestre 0x81 a 0xC0 na ordem (o mutante que volta a descartar deixa 63 fora do lugar); 3 mutantes por motor, todos pegos; as 18 capturas dos seis jogos e as 167 ROMs de teste ficam iguais. Medido: os nove pares ordenados entre Red, Blue e Yellow com os saves do usuário conferem a estrutura de 44 bytes, o nome do treinador e o apelido do Pokémon que chega. O GBA tem o mesmo padrão de uma partida por vez e **não perde nenhuma** (48.000 partidas, 0 descartadas, contador temporário que não ficou no código). **Ressalva:** o Color (segunda geração) tem o mesmo código e o mesmo conserto, mas a segunda geração não grava o save ao fim da troca, então a prova nos bytes é só da primeira |
| N5-04 | P2 (verificação) | todos | cinco mutantes (`toque-mapa`, `layout-janela-minima-vertical` e `-lado-a-lado`, `janela-so-acelerada` comum e do DS) estavam **recusados** desde o refactor de 3/11: o texto trocado não existia mais, então toque, janela mínima e renderizador não tinham mutação válida | **corrigido** em `15be5ce` |
| N5-05 | P3 (verificação) | GB, Color, GBA | no Windows, pular o teste de pasta sem permissão deixava escapar dois mutantes de save | **corrigido** em `0a00c59` (ACL no lugar de `chmod`) |
| N5-01 a N5-03, N5-06, N5-14 | P3 (ferramentas) | todos | a suíte não compilava no Windows; o build dos jogos sem `-lws2_32`; `capturas.sh` quebrado no Windows e com **falso "DIFERENTES"** quando a base de hashes tem CRLF; `build.sh` do teste diferencial sem `compat.c` (também no Linux) | **corrigidos** (`06e34c7`, `583eef7`, `4a33114`, `4491740`, `149c63f`, `1a4405e`) |
| N5-12 | P3 (documentação) | todos | as contagens de `input_test` de `testes-e-verificacao.md` estavam 48 abaixo do medido | **corrigido** |

**Corrigidos em 11/11/2026:** **R2** (a trava que não pôde ser criada agora avisa, nos 4 motores: `savefile_lock_failed`), **C15** (o carimbo de 64 bits do rodapé do Color sem deslocamento com sinal; provado sob UBSan) e **R6** (o som a 0,1x não descarta mais amostras). Todos com teste, e os mutantes são pegos (o do C15 só roda com `MUT_UBSAN=1`).

## Ordem sugerida de correção

(Com as prioridades revisadas na validação; G2 fica de fora.)

1. ~~Carregamento de ROM e de save: R1, C04, C05, C06, C16, C17~~ (feitos em 27/10).
2. Gravação e trava: ~~R3~~ (feito em 27/10), ~~R2~~ (feito em 11/11) e, junto, a implementação comum de persistência (o `common/src/savefile.h` é o primeiro pedaço).
3. Interrupções e reset com teste de hardware: ~~C10, C09, C08, C07~~ (feitos).
4. Travamentos e aritmética indefinida: ~~C01, C02, C03, C13, C14, C15~~ (feitos).
5. Temporizadores e áudio: ~~C11, C12~~ (feitos), ~~R6~~ (feito em 11/11).
6. Gráficos: ~~F1 a F5, G1, G3, G5~~ (feitos).
7. Rodar as suítes sob sanitizadores **com** vazamentos, e acrescentar os executores desta revisão e da validação como testes de regressão que falham hoje.
8. Só então ampliar a afirmação de compatibilidade (salvar e reabrir, batalha, troca em cada jogo).
