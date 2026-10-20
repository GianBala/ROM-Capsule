# Validação das análises de 18/10/2026

As duas revisões independentes ([analise-2026-10-18.md](analise-2026-10-18.md) e [analise-codigo-2026-10-18.md](analise-codigo-2026-10-18.md))
apontam defeitos de código, gráficos e de processo. Este documento diz **quais achados são válidos**, com que evidência, e onde a avaliação
de gravidade ou a correção recomendada merecem ressalva. A validação foi feita por outra pessoa que não escreveu os relatórios, sem usar os
executores deles como única prova.

## Método e níveis de evidência

| Nível | O que é |
| --- | --- |
| **A. Reprodução própria** | um programa meu, escrito do zero, compilado sob ASan/UBSan e executado contra o código atual (`validacao-2026-10-18/`) |
| **B. Teste de hardware de terceiros** | ROMs do Mooneye (`ei_sequence`, `timer/*`, `ppu/*`), que passam em aparelhos reais; o motor roda a ROM e o resultado é o do teste |
| **C. Referência documental** | GBATEK, Pan Docs, Tonc e o código-fonte do mGBA, para afirmações sobre o comportamento do hardware |
| **D. Leitura do código** | o trecho citado foi lido e o raciocínio conferido |
| **E. Repetição do executor da revisão** | `evidencias-2026-10-18/reproduzir.py` rodado de novo: os 22 resultados saíram iguais aos de `resultados.txt` (só mudam endereços e números de processo) |

Como reproduzir os itens do nível A e B: `bash docs/validacao-2026-10-18/reproduzir.sh` (saída arquivada em
[validacao-2026-10-18/resultados.txt](validacao-2026-10-18/resultados.txt); precisa de `make test-roms SYS=gbc` feito antes para os testes Mooneye). Os
executores são diagnósticos: erros de sanitizador, tempos esgotados e "FALHOU" são o resultado esperado no código atual.

## Resultado

Dos **29 achados numerados** (R1–R7, G1–G5, C01–C17): **25 confirmados** (a maioria por reprodução própria ou por teste de hardware), **2 confirmados com ressalva importante**
(R2, uma decisão documentada no código, e C02, comportamento indefinido formal sem efeito no GCC), **1 contestado (G2)** e **1 plausível, mas não validado contra jogo (G4)**. R4, R5 e R7
estavam corretos e já foram corrigidos. Das 8 lacunas adicionais da segunda revisão, 7 foram confirmadas e 1 é plausível; acrescentei 1 nova. A **gravidade** foi revista para baixo em vários itens
P1 e P2 (ver a tabela): quase todos exigem arquivo malformado ou dado fora do que um jogo real produz.

## Veredito por achado

Legenda: ✔ confirmado; ✔* confirmado com ressalva; ✘ contestado; ? plausível, sem validação própria. "P revisada" é a avaliação do impacto para um aplicativo local
de uso pessoal (não muda o que o relatório descreve, só a prioridade).

### Primeira revisão

| ID | Veredito | Evidência | P do relatório → revisada | Observação |
| --- | --- | --- | --- | --- |
| R1 ROM truncada | ✔ | A (GB e GBC: `heap-buffer-overflow`), D | P1 → **P2** | só acontece para ROM de 0x150 a 0x3FFF bytes (zero bancos); uma ROM de 0x6000 bytes não estoura. Entrada malformada, não um jogo real |
| R2 falha na trava | ✔* | A, D | P1 → **P3** | o comportamento existe (`.lock` como diretório, ou pasta sem escrita, abre sem trava), mas o código o **documenta como escolha** ("qualquer outro erro abre sem trava") e, numa pasta sem escrita, o save também não grava. A melhoria de avisar o usuário é válida |
| R3 erros de gravação não chegam à interface | ✔ | D | P1 → **P2** | `gb_save`, `gba_save`, `nds_save` são `void` e só escrevem no `stderr`; só perde progresso se a E/S falhar, mas falha em silêncio |
| R4 capturas aprovavam com imagens velhas | ✔ | A (no meu próprio script) | P1 | **corrigido** em 18/10 |
| R5 `make GAME=Red` não compilava | ✔ | A | P2 | **corrigido** (`.DEFAULT_GOAL`) |
| R6 0,1x perde áudio | ✔ | A (2.457.600 de 4.410.000 amostras; 589 chamadas com entrada descartada) | P2 → **P3** | só no degrau 0,1x; de 0,25x para cima a saída é 100% |
| R7 documentos ausentes | ✔ | D | P3 | existiam links sem os arquivos naquele momento; **corrigido** |

### Gráficos

| ID | Veredito | Evidência | P | Observação |
| --- | --- | --- | --- | --- |
| G1 sprites nos modos bitmap | ✔ | D, C (GBATEK: nos modos 3 a 5 só valem os tiles 512–1023, e a base de OBJ é 0x14000) | P2 → **P3** | o endereço soma a base e o índice completo (tile 512 vai a 0x18000, que `vb()` lê como 0); além disso, tiles 0–511 são desenhados quando deviam ser ignorados. Os jogos usam pouco os modos bitmap |
| **G2 ordem dos sprites** | **✘** | C (mGBA e Tonc), D | P2 → **não confirmado** | ver abaixo |
| G3 bitmaps sem transformação afim | ✔ | D, C (GBATEK: "bitmaps são o BG2, com rotação/escala") | P2 → **P3** | `bitmap_bg` lê direto com as coordenadas da tela |
| G4 alpha do 3D sem mistura | ? | D, C (GBATEK, via resumo) | P2 → P3 | o código grava alpha 31 quando `DISP3DCNT` bit 3 está desligado; o GBATEK indica que o valor do polígono, inclusive o alpha, deve ser gravado. Coerente, mas não confirmei numa cena real nem num teste de hardware |
| G5 janela mínima corta as telas | ✔ | A (`y` de -12 a 372 na vertical; `x` de -96 a 416 na horizontal, em 320x360) | P2 → **P3** | só quando a janela é encolhida ao mínimo com o filtro nítido |

#### Por que G2 é contestado

O relatório afirma que o sprite de menor índice na OAM sempre vence, e que o motor erra ao deixar um sprite posterior com prioridade numérica menor cobrir um anterior.
Isso se apoia numa frase genérica do GBATEK ("OBJ0 é sempre prioritário sobre OBJ1-127"). Os outros dois referenciais que conferi dizem o contrário para o GBA:

- **mGBA** (código-fonte de `software-obj.c`): o pixel de um sprite novo substitui o existente quando `(atual & FLAG_ORDER_MASK) > flags`, com `flags` vindo dos bits de prioridade do atributo 2. Ou seja,
  um sprite posterior só cobre um anterior se a sua prioridade numérica for **estritamente menor**; com prioridade igual, vale o de menor índice.
- **Tonc** (referência clássica de programação de GBA): os bits de prioridade valem primeiro, e a ordem na OAM desempata.

O motor (`systems/gba/src/ppu.c`, `prio < line[x].prio`) faz exatamente isso. A referência que o próprio relatório cita é da seção do **DS**, e o relatório
diz que a regra do DS é "diferente", mas descreve como esperado justamente o comportamento do DS. Sem um aparelho ou uma ROM de teste de hardware para decidir, a recomendação é
**não alterar** o motor por causa de G2.

### Segunda revisão (motores e persistência)

| ID | Veredito | Evidência | P do relatório → revisada | Observação |
| --- | --- | --- | --- | --- |
| C01 ponteiro do relógio (GBA) | ✔ | A (SEGV com o ponteiro `0xFFFFFF66`; controle com ponteiro normal devolve 86400), D | P1 → **P3** | só com um ponteiro corrompido na IWRAM; um jogo íntegro escreve um ponteiro válido |
| C02 salto Thumb com deslocamento de negativo | ✔* | D, E (UBSan) | P1 → **P3** | é comportamento indefinido formal em C, mas o GCC o define (deslocamento aritmético); não há miscompilação conhecida. O conserto (multiplicar por 2) é trivial e vale a pena |
| C03 BitUnPack e Huffman travam | ✔ | A (as duas chamadas passam de 2 s), D | P1 → **P3** | entradas inválidas; um aparelho real também ficaria preso. A correção (validar larguras e limitar o trabalho) é adequada |
| C04 cabeçalho do ARM7 sem validação | ✔ | D, E | P1 → **P2** | ROM inválida aceita ou laço de até 4 bilhões de iterações |
| C05 save de tamanho inesperado sobrescrito | ✔ | D, E | P2 | decisão de projeto discutível; o DS já move o arquivo para `.invalido` |
| C06 `.invalido99` sobrescrito | ✔ | D, E | P2 → P3 | só depois de 100 saves inválidos seguidos |
| C07 SoftReset ignora o seletor | ✔ | A (seletor 1 → `pc=08000000`), D | P2 → **P3** | o seletor mora na área que o próprio código zera antes de ler; o seletor perde o sentido. Os Pokémon de GBA reiniciam para a ROM |
| C08 RegisterRamReset incompleto | ✔ | A (som continua ligado; `IE`/`IME`/timer intactos), C (mGBA: 0x20 reinicia SIO, 0x40 o som, 0x80 vídeo, DMA, timers e interrupções) | P2 | |
| C09 STAT perde a borda do HBlank | ✔ | A (com `STAT=0x28`: **5 interrupções em 5 quadros**, contra 720 no controle `STAT=0x08`), C (Pan Docs: a linha é o OR das fontes e a interrupção sai na borda de subida; o modo 3 não tem fonte) | P2 | o relatório descreve "a borda desaparece"; a medida mostra que a linha **fica presa em 1** e só sobra uma interrupção por quadro (hardware: cerca de 288) |
| C10 `EI` seguido de `EI` | ✔ | A, **B** (Mooneye `ei_sequence`: o motor devolve o endereço de retorno `01B3`; o aparelho `01A2`) | P2 | confirmado por um teste que passa em todos os modelos de hardware |
| C11 DIV/TAC sem borda; recarga de TIMA | ✔ | **B** (Mooneye: `tim00_div_trigger`, `rapid_toggle`, `tima_reload`, `tima_write_reloading`, `tma_write_reloading` falham; `div_write` passa) | P2 → P3 | é a temporização fina que o projeto já declarava não ter; os testes Mooneye mostram exatamente onde |
| C12 byte nos timers do DS | ✔ | A (`0x1234` + byte alto `0x56` vira `0x5600`; escrever 0 no byte alto do controle desliga o timer) | P2 → **P3** | jogos escrevem os timers em 16 bits; o byte isolado é raro |
| C13 `wave_pos` estoura | ✔ | A (UBSan) | P2 → **P3** | cerca de 17 minutos emulados sem novo trigger do canal; na prática o `int` dá a volta |
| C14 overflow assinado (`Div` e `SMLALxy`) | ✔ | A (`Div` com `INT32_MIN`/1), E (`SMLALxy`) | P2 → **P3** | só com valores extremos; sem efeito visível no GCC |
| C15 rodapé de relógio inválido (GBC) | ✔ | D, E | P2 → **P3** | deslocamento indefinido antes de a faixa ser validada; o resultado é descartado depois |
| C16 vazamento nas falhas de carga | ✔ | A (`input_test` do GB sob LeakSanitizer: **7.340.032 bytes em 7 alocações**, o mesmo número do relatório), D | P3 | |
| C17 alocações sem conferência | ✔ | D, E (injeção de falha), análise estática (GCC 13.3 `-fanalyzer`: 8 avisos na minha execução contra 7 no relatório, todos em `gba/bios.c`) | P2 → P3 | |

### Outras lacunas (segunda revisão)

| Item | Veredito | Evidência |
| --- | --- | --- |
| "Restaurar padrões" não sincroniza o link | ✔ | D: `MI_RESET` chama `settings_defaults` e devolve `MR_NONE`; o `main` só chama `link_enable` em `MR_LINK` |
| (novo) "Restaurar padrões" também não reaplica o relógio | ✔ | D: o relógio volta ao do PC nas configurações, mas `clock_engine_apply` só roda em `MR_CLOCK`; o motor segue com o horário antigo até o próximo "Aplicar" |
| `settings_save` ignora o retorno | ✔ | D (`save()` em `menu.c`) |
| `verifica-reset.sh` com critério fraco | ✔ (concordo) | D: uma tela diferente não prova o retorno ao estado inicial |
| "pego (o build quebrou)" superestima a mutação | ✔ | D; já registrado em [testes-e-verificacao.md](testes-e-verificacao.md) |
| modo sem janela devolve sucesso incondicionalmente | ✔ | D (`headless` sempre faz `return 0`) |
| falha de textura/renderizador sem fallback | ? | D (não reproduzi uma falha de driver) |
| persistência em quatro versões que divergem | ✔ (opinião fundamentada) | D: `save_lock`, validação e gravação existem em `gb`, `gbc`, `gba` e `nds` com diferenças reais |
| paridade entre motores (proteções do DS ausentes no GBA) | ✔ | D (C03 mostra isso) |

### Lacunas de processo (primeira revisão)

| Item | Veredito |
| --- | --- |
| definir o que significa "rodar um jogo" e tornar a aceitação por jogo obrigatória | ✔ válido: a matriz de [testes-e-verificacao.md](testes-e-verificacao.md) já separa os níveis, mas não bloqueia a entrega |
| ampliar testes nas fronteiras (arquivos truncados, falhas de E/S) | ✔ válido: foi o que os achados R1, C04, C05 mostram |
| CI e ROMs pessoais fora dele | ✔ válido: não há CI versionada |
| medir a experiência (som, controle, latência) | ✔ válido e já declarado como não verificado |
| delimitar a portabilidade ("sem instalar nada") | ✔ válido: o AppImage precisa de FUSE e de bibliotecas do sistema (a documentação já diz) |
| explicar o termo "nativo" | ✔ válido: é um executável Linux próprio que emula o console, **não** uma recompilação do código dos jogos (esclarecido em [visao-geral.md](visao-geral.md)) |
| unificar a persistência antes de fundir GB e GBC | ✔ concordo (ver [defeitos-conhecidos.md](defeitos-conhecidos.md)) |

## As correções recomendadas são adequadas?

Em geral sim: validar tamanho e número de bancos (R1), propagar o resultado da gravação até a interface (R3), recalcular a linha STAT em toda mudança de modo (C09),
separar a habilitação pendente do `EI` (C10), combinar os bytes com o valor anterior nos timers (C12), usar aritmética sem sinal onde o valor vem de arquivo
(C01, C14, C15), ler o seletor antes de zerar (C07), validar larguras e limitar o trabalho nos descompressores (C03).

Ressalvas:

- **G2:** não aplicar a correção sugerida (ver acima).
- **R2:** "recusar a abertura gravável quando não houver trava" pode impedir de jogar numa pasta sem escrita (onde o jogo funcionaria sem salvar). O melhor é avisar o usuário
  de forma explícita e deixar o modo sem persistência claro, como o próprio relatório admite.
- **C11:** a correção de DIV/TAC deve ser guiada pelos testes Mooneye que falham hoje (`tim00_div_trigger`, `rapid_toggle`, `tima_*`), e não só pelo cenário do relatório,
  porque o `div_write` simples já passa.
- **R6:** drenar toda a saída antes do próximo quadro resolve, mas é mais simples limitar o degrau mínimo de velocidade ou aumentar o buffer de saída para 7.350 quadros estéreo.

## Validação das minhas mudanças de código (18/10/2026)

| Mudança | Como foi validada | Resultado |
| --- | --- | --- |
| `Makefile`: `.DEFAULT_GOAL := build` quando `GAME` é dado | `make GAME=Red` e `make GAME=Diamond` numa árvore com o binário apagado | compilam; com tudo em dia, "Nada a ser feito para 'build'" |
| `common/scripts/capturas.sh` (apaga resultados anteriores, exige as 60 imagens, sai com erro se um jogo falhar) | cenário do relatório: binário que sempre falha + imagens antigas iguais à referência | sai com código 1 e não gera hashes; o caminho feliz dá "IGUAIS a docs/referencia" |
| `common/scripts/verifica-docs.py` | três problemas plantados (arquivo e âncora inexistentes, linha de tabela com coluna a mais) | os três detectados, código de saída 1; sem os problemas, 0 |
| `systems/nds/scripts/verifica-reset.sh <Jogo>` | rodado no Diamond | "OK: o jogo reiniciou depois do combo" |
| a unificação do código (estrutura em `systems/` e `common/`) | `make test` (318, 417, 428, 670 checagens), `make test-roms`, fuzz, mutações (177), 60 capturas idênticas, e2e sob Xephyr, AppImages | passou em todos; ver [testes-e-verificacao.md](testes-e-verificacao.md) |

## O que esta validação não cobre

Não rodei campanhas de jogo, AppImages em outras distribuições, controle físico nem escuta de áudio; não reproduzi C05, C06 e C04 com programas próprios (confirmados por leitura e pela
repetição do executor da revisão); não houve aparelho real, então G4 e G2 continuam sem decisão por hardware.
