# Revisão ampliada do código — 18/10/2026

## Resultado e escopo

Foram identificados **17 novos grupos de defeitos concretos**, além dos problemas gerais e gráficos do [relatório anterior](analise-2026-10-18.md). Todos os grupos abaixo têm ao menos uma reprodução executada; quando a extensão para outro motor decorre apenas da leitura, isso está explicitado. Alguns achados detalham limitações de temporização já mencionadas genericamente na documentação.

O maior risco continua sendo integridade dos dados e robustez do motor: há leitura fora da memória do processo, laços que não terminam, carregamento de dados inválidos, aritmética indefinida e perda de conteúdo de saves. Falhas de interrupção e temporização também podem aparecer para o jogador como defeitos de vídeo, áudio ou travamentos.

A revisão abrangeu os motores GB, GBC, GBA e NDS; CPU, barramentos, DMA, interrupções, BIOS, vídeo 2D/3D, áudio, RTC, cartuchos e saves; frontend, controles, menu, configurações, perfis, link local; Makefile e scripts de build/empacotamento/verificação. Foram lidos os testes para avaliar cobertura. Isso não equivale a executar todas as combinações de instruções nem todos os eventos dos 20 jogos.

**A implementação não foi modificada.** Foram acrescentados este relatório e os executores de evidência. Não foram usados saves pessoais nas reproduções.

## Achados priorizados

P1 = corrigir antes de ampliar o uso/distribuição; P2 = defeito importante, dependente de uma condição; P3 = manutenção ou impacto secundário. As prioridades consideram o projeto como aplicação local, não como serviço exposto à internet.

### C01 · P1 · Ponteiro do RTC do GBA ultrapassa os limites do processo

**Local:** `systems/gba/src/rtc.c:53–65`, `game_offset`.

O endereço lido do ponteiro de SaveBlock2 recebe `+0x98`. A validação posterior usa `a + 5 > 0x02040000`, com soma de 32 bits. Um endereço alto dá a volta na soma e passa no teste, sendo usado como deslocamento direto em `g->ewram`.

**Reprodução:** `rtc_off_kind=2`, ponteiro na IWRAM com valor `0xFFFFFF66`. O endereço final é `0xFFFFFFFE`; `a+5` vira 3. A chamada a `game_offset` causou **SEGV de leitura sob AddressSanitizer**, na linha 65.

**Impacto:** dados incorretos na memória emulada podem derrubar o processo hospedeiro. Não foi demonstrado que uma ROM comercial íntegra produza esse ponteiro.

**Correção:** validar a faixa inteira com aritmética sem transbordamento, inclusive os quatro bytes do endereço de origem. Preferir validação por subtração após conferir o limite inferior, ou somas de 64 bits; nunca converter endereço de convidado em ponteiro do hospedeiro antes da validação.

### C02 · P1 · Salto condicional Thumb para trás usa comportamento indefinido

**Local:** `systems/gba/src/cpu.c:608`.

O deslocamento é convertido para inteiro com sinal e deslocado à esquerda. Deslocar um número negativo à esquerda é comportamento indefinido em C.

**Reprodução:** executar `0xD1FE` (BNE com deslocamento -2), com Z desmarcado, na EWRAM. UBSan: `left shift of negative value -2`.

**Impacto:** o problema atinge uma instrução normal, usada em laços. O diagnóstico não prova que a compilação atual com `-O2` já salte errado; demonstra que o resultado não está protegido pelas regras da linguagem e pode variar com otimizações.

**Correção:** multiplicar o deslocamento assinado por 2 dentro de uma faixa segura e somar ao PC com a semântica de 32 bits. A CPU do NDS já usa multiplicação nesse caminho.

### C03 · P1 · BitUnPack e Huffman do BIOS do GBA podem prender a execução

**Locais:** `systems/gba/src/bios.c:124–146,149–162`.

`bit_unpack` não valida `sw`/`dw`. Com `sw=0`, `s += sw` nunca avança. `huff_uncomp` aceita largura zero e não limita a travessia de uma árvore sem folha alcançável; o total produzido pode nunca aumentar.

**Reprodução:** SWI `0x10` com comprimento 1, origem de largura 0 e destino de largura 8; SWI `0x13` com saída de 1 byte e largura 0. Ambos excederam o limite de 2 segundos sem retornar, coerentemente com os laços sem progresso no código.

**Impacto:** trava dentro de uma chamada do motor; o frontend deixa de processar eventos enquanto ela não retorna.

**Correção:** validar larguras, tamanhos e nós; impor um limite de trabalho para dados inválidos e retornar erro controlado. O NDS já possui proteções equivalentes e testes dessas situações; elas não foram levadas ao GBA.

### C04 · P1 · Cabeçalho ARM7 do NDS não é validado antes do boot

**Locais:** `systems/nds/src/sys.c:356–360,368–374,466–473`.

O carregador verifica somente offset e tamanho do ARM9. Offset e tamanho do ARM7 são utilizados diretamente por `load_binary`, que preenche com zero quando a leitura ultrapassa o arquivo e pode executar bilhões de iterações. A soma `rom_off+i` também é de 32 bits.

**Reprodução:** ROM sintética de `0x4000` bytes, ARM9 válido, ARM7 em `0x5000` com tamanho 4: `nds_load=1`, código ARM7 substituído por zeros. Com tamanho ARM7 `0xFFFFFFFF`, a carga não terminou em 2 segundos.

**Impacto:** arquivo inválido aceito; falha posterior sem diagnóstico útil ou inicialização extremamente demorada. Não se trata de afirmar que o segundo caso seja matematicamente infinito.

**Correção:** validar ambas as imagens, soma em 64 bits, limites de tamanho, destinos permitidos e pontos de entrada antes de iniciar qualquer escrita no barramento. Acrescentar o ARM7 aos testes que hoje verificam só o ARM9.

### C05 · P2 · Saves incompatíveis são sobrescritos sem preservar o original

**Locais:** `systems/gb/src/bus.c:63–64`; `systems/gbc/src/bus.c:68–75`; `systems/gba/src/bus.c:425–426`.

GB/GBC/GBA leem até o tamanho esperado sem validar o tamanho total, diferenciar leitura incompleta de erro ou preservar dados incompatíveis. Depois de uma escrita emulada, salvam apenas o buffer esperado sobre o arquivo original.

**Reprodução no GB:** cartucho sintético com SRAM de 8.192 bytes e arquivo de save de 9.000 bytes. Após alterar um byte e fechar, o arquivo passou a ter 8.192 bytes, sem aviso nem backup. GBC e GBA têm a mesma política por inspeção; no GBC, os rodapés RTC legítimos precisam ser reconhecidos separadamente.

**Impacto:** perda de bytes de um arquivo importado/incorreto que poderia ser recuperado. Um arquivo truncado também é aceito e completado em memória com zeros ou `0xFF`.

**Correção:** reconhecer formatos/tamanhos suportados, distinguir arquivo inexistente de erro de leitura e preservar o original antes de qualquer recuperação. Reutilizar uma política compartilhada, corrigindo também C06.

### C06 · P2 · A recuperação de save do NDS pode apagar um backup anterior

**Local:** `systems/nds/src/cart.c:219–226`, `save_set_aside`.

A busca tenta `.invalido` e `.invalido1` até `.invalido99`. Quando todos existem, o laço termina sem sinalizar esgotamento e `rename` sobrescreve `.invalido99`.

**Reprodução:** 100 destinos preenchidos com `OLD BACKUP`. Ao carregar outro save inválido, `.invalido99` passou a conter `NEW INVALID SAVE`.

**Correção:** falhar de maneira controlada se não houver destino livre ou criar um destino exclusivo; não confiar em `access` seguido de `rename` como garantia de ausência de sobrescrita.

### C07 · P2 · SoftReset do GBA sempre escolhe a ROM

**Local:** `systems/gba/src/bios.c:215–219`.

O código limpa `iwram[0x7E00..0x7FFF]` antes de ler o seletor em `0x7FFA`; portanto o seletor sempre vale zero.

**Reprodução:** escrever 1 no seletor e executar SWI 0. PC obtido `0x08000000`; o retorno à RAM deveria ser `0x02000000`.

**Correção:** guardar o seletor antes de zerar a memória e aplicar corretamente o estado pós-reset. A regra de destino está documentada na [GBATEK, funções de reset](https://rust-console.github.io/gbatek-gbaonly/#bios-reset-functions).

### C08 · P2 · RegisterRamReset não reinicia os periféricos efetivos do GBA

**Local:** `systems/gba/src/bios.c:197–207`.

O bit de som zera `g->io`, mas os registradores e canais reais estão em `g->apu`. O bit SIO (`0x20`) não é tratado; o bit de outros registradores (`0x80`) limpa somente a região de vídeo, deixando DMA, timers e interrupções fora do reset. A tela também só entra em forced blank nesse último caso.

**Reprodução do áudio:** ativar canal 1 e executar SWI 1 com `r0=0x40`. Depois da chamada, `SOUNDCNT_X=0x81`, `channel_on=1`, envelope `0xF0`: o estado que se queria reiniciar continua ativo. Os demais bits foram verificados por leitura.

**Correção:** resetar os estados efetivos de cada periférico, não apenas um espelho de bytes, e verificar cada bit individualmente. As categorias de reset são definidas também pela [libgba](https://github.com/devkitPro/libgba/blob/master/include/gba_systemcalls.h).

### C09 · P2 · GB/GBC perdem interrupções STAT na passagem pelo modo 3

**Locais:** `systems/gb/src/ppu.c:111`; `systems/gbc/src/ppu.c:119`.

A entrada no modo 3 altera `ppu_mode`, mas não chama `ppu_stat_update`. Se as fontes de modo 2 e modo 0 estiverem habilitadas, `stat_line` fica alto durante o modo 3; a borda que deveria ocorrer ao entrar em HBlank desaparece.

**Reprodução em ambos os motores:** `STAT=0x28`, modo inicial 2, LYC diferente de LY. Aos 80 pontos, modo 3 com `stat_line=1`; aos 252, IF continua 0 em vez de solicitar a interrupção STAT.

**Impacto:** efeitos por linha, sincronização e laços que esperam essa interrupção podem falhar. Este é outro problema capaz de produzir sintomas gráficos.

**Correção:** recalcular a linha STAT em toda mudança relevante de modo. Referências: [condições STAT](https://github.com/gbdev/pandocs/blob/master/src/STAT.md) e [interrupções por borda](https://github.com/gbdev/pandocs/blob/master/src/Interrupts.md).

### C10 · P2 · EI seguido de EI posterga a habilitação das interrupções

**Locais:** `systems/gb/src/cpu.c:182,247`; `systems/gbc/src/cpu.c:188,253`.

Cada EI substitui o atraso pendente por 2. O segundo EI elimina o compromisso do primeiro de habilitar IME ao final da próxima instrução.

**Reprodução em GB e GBC:** executar dois bytes `0xFB` seguidos. IME permanece 0 após a segunda instrução; deveria estar habilitado pelo primeiro EI.

**Correção:** representar separadamente a habilitação pendente e os efeitos da instrução corrente, preservando a precedência de DI e a entrada em interrupção. [Regra do atraso de EI](https://github.com/gbdev/pandocs/blob/master/src/Interrupts.md).

### C11 · P2 · Escrita em DIV/TAC não produz as bordas esperadas no timer

**Locais:** `systems/gb/src/bus.c:133,143,218–226`; `systems/gbc/src/bus.c:205,244` e `gb_tick`.

A escrita em DIV apenas zera `sysclk`; TAC é armazenado sem avaliar a transição do sinal do timer. O incremento existe somente durante avanço normal do relógio. A recarga de TIMA também é imediata, sem a janela de um ciclo de máquina do hardware.

**Reprodução em ambos:** `sysclk=8`, `TAC=5`, `TIMA=10`; escrever DIV=0 mantém TIMA=10, quando a borda deveria levá-lo a 11. A recarga imediata foi constatada por leitura, sem reprodução adicional nesta auditoria.

**Correção:** centralizar a detecção de borda nas alterações do contador e de TAC, com as diferenças entre modelos; modelar a recarga pendente. É uma lacuna concreta dentro da temporização fina já reconhecida pelo projeto. [Referência de DIV/TAC e recarga](https://github.com/gbdev/pandocs/blob/master/src/Timer_Obscure_Behaviour.md).

### C12 · P2 · Escritas de um byte destroem outro byte dos timers do NDS

**Locais:** `systems/nds/src/mem.c:232–233,373–374`.

O barramento calcula uma máscara de escrita, mas as chamadas `timer_write_reload` e `timer_write_ctrl` recebem o valor inteiro sem combinar os bytes não selecionados com o estado anterior.

**Reprodução nos dois processadores:** escrever reload `0x1234`, depois byte alto `0x56`: resultado `0x5600`, não `0x5634`. Ligar o timer pelo byte baixo de controle e escrever zero no byte alto desliga o timer indevidamente.

**Correção:** combinar com o estado de escrita anterior usando a máscara. O reload precisa ser combinado com o reload armazenado, não com o contador corrente lido pelo jogo.

### C13 · P2 · Contador de onda do GBA transborda durante reprodução contínua

**Local:** `systems/gba/src/apu.c:167`.

`wave_pos` é um `int` incrementado indefinidamente. A leitura usa apenas os 5 ou 6 bits baixos, mas o incremento não aplica esse limite.

**Reprodução:** iniciar canal de onda, posicionar o contador em `INT_MAX` e avançar 16 ciclos: UBSan acusa `2147483647 + 1`.

**Alcance:** pela frequência máxima implementada, são aproximadamente 2.097.152 incrementos por segundo; o limite chega em cerca de **1.024 segundos emulados (17 minutos)** de execução contínua sem novo trigger/reset do canal. Essa duração foi calculada a partir do código, não medida em uma sessão de jogo; os jogos podem reiniciar o canal antes disso.

**Correção:** manter a posição explicitamente em módulo 64, preservando a escolha do banco, ou usar contador sem sinal com wrap definido.

### C14 · P2 · Operações matemáticas têm overflow assinado não definido

**Locais:** `systems/gba/src/bios.c:39`; `systems/nds/src/cpu.c:480`.

Há dois casos independentes reproduzidos:

- BIOS GBA Div: numerador `INT32_MIN`, denominador 1; a divisão é válida, mas calcular `-q` para R3 não é. UBSan acusa negação de `-2147483648`.
- NDS SMLALxy: acumulador `0x7FFFFFFF:FFFFFFFF` e produto 1; soma assinada de 64 bits excede `INT64_MAX`. UBSan acusa overflow.

**Correção:** implementar o módulo/largura do hardware usando aritmética sem sinal e conversões controladas. Acrescentar valores extremos, não apenas casos numéricos pequenos, às verificações de instruções e BIOS.

### C15 · P2 · Rodapé RTC inválido do GBC dispara UB antes de ser rejeitado

**Local:** `systems/gbc/src/rtc.c:195`.

A parte alta do timestamp é convertida para `int64_t` e deslocada 32 bits. Quando o bit mais alto está ligado, o resultado não cabe no tipo assinado; a checagem de validade só vem depois.

**Reprodução:** rodapé de 48 bytes com `in[47]=0x80`. UBSan acusa deslocamento de 2147483648 por 32 posições não representável.

**Correção:** montar o timestamp como `uint64_t`, validar sua faixa e só então converter para o domínio assinado.

### C16 · P3 · Falhas de carregamento deixam a ROM alocada

**Locais:** `systems/gb/src/bus.c:43–55`; `systems/gbc/src/bus.c:44–56`; `systems/gba/src/bus.c:415–418`.

Depois de alocar a ROM, vários retornos de erro não liberam o buffer: leitura incompleta, tipo não suportado, bancos inválidos ou EEPROM não suportada. Uma nova chamada começa com `memset`, perdendo o ponteiro anterior.

**Reprodução:** a suíte `gb/input_test`, compilada com ASan/UBSan, foi interrompida pelo LeakSanitizer: **7.340.032 bytes em sete alocações** de `gb_load`. GBC e GBA possuem caminhos equivalentes por inspeção.

**Impacto:** testes e consumidores que reutilizem a API vazam memória. No executável atual, que encerra após falha de carga, o sistema operacional recupera a memória; isso limita o impacto imediato no usuário.

**Correção:** caminho único de cleanup para carga incompleta e contrato explícito de propriedade em sucesso/falha; manter a detecção de vazamentos ativa na validação.

### C17 · P2 · Falhas de alocação são usadas como se tivessem tido sucesso

**Locais representativos:** `systems/gb/src/bus.c:43–44`; `systems/gbc/src/bus.c:44–45`; `systems/gba/src/bus.c:415,421–422`; `systems/gba/src/bios.c:91,113,128,169`; `systems/nds/src/gpu3d.c:65–66`.

Vários `malloc`/`calloc` não são conferidos antes de leitura, escrita ou uso posterior. O GCC `-fanalyzer` também apontou os caminhos de ROM, save e descompressão.

**Reprodução:** interceptar `calloc` para retornar NULL e chamar descompressão RLE do GBA com saída de um byte. UBSan: `store to null pointer`, `bios.c:118`. A extensão para os outros locais decorre da leitura, não de injeção de falha em cada alocação.

**Correção:** propagar falha de alocação, desfazer carga parcial e impedir que a máquina seja apresentada como carregada. Não continuar com save ou listas de polígonos ausentes.

## Outras lacunas e melhorias observadas

Estes itens são análise de fluxo ou oportunidades de validação, sem o mesmo nível de reprodução isolada dos grupos anteriores:

- **Restaurar padrões não sincroniza o link em execução:** `menu.c:221` restaura `cfg.link=true`, mas retorna `MR_NONE`; `main_single.c:163` só chama `link_enable` para `MR_LINK`. Se o cabo estava desligado, o menu pode passar a mostrar a configuração ligada enquanto a conexão permanece desligada até outra ação. Propagar as mudanças efetivas de configuração ao restaurar os padrões.
- **Erros ao salvar configurações são descartados:** `menu.c:80–82` ignora o retorno de `settings_save`; a interface confirma alterações que podem desaparecer ao reiniciar. Há também truncamento de caminhos via `snprintf` sem diagnóstico em perfis/saves/configuração. Validar comprimento e informar falhas de persistência.
- **Critério de reset fraco:** `verifica-reset.sh` considera uma captura diferente suficiente para afirmar que o jogo reiniciou. Uma tela diferente não comprova retorno ao estado inicial. Comparar uma sequência de estados/telas esperada e conferir o status do executável, além da mera diferença visual.
- **Mutações que não compilam contam como sucesso:** `mutation-check.py` registra “pego (o build quebrou)”. Separar mutante inválido de defeito detectado por teste; caso contrário, a contagem superestima a capacidade de regressão da suíte.
- **CLI e capturas precisam de resultados verificáveis:** números entram por `atoi`/`sscanf`, sem faixas consistentes; capturas não propagam todos os erros de escrita e o headless retorna sucesso incondicionalmente. Há risco de falsos sucessos e somas/multiplicações extremas em quadros, duração de botões e escala. Faltam testes de entrada inválida e captura que não pôde ser gravada.
- **Recuperação de falha de vídeo:** criação de textura não é tratada como erro fatal e só se tenta renderizador acelerado. Validar recursos SDL e avaliar fallback por software para ambientes sem aceleração. Não foi reproduzida uma falha de driver nesta revisão.
- **Persistência deve ter uma implementação comum:** locks, validação de saves, criação exclusiva de temporários, backup, fsync, rename e erros aparecem repetidos e já divergem. A troca atômica do arquivo é útil, mas não substitui diagnóstico de falha nem validação do arquivo carregado.
- **Testar paridade entre implementações relacionadas:** as correções defensivas de BIOS e de deslocamento Thumb presentes no NDS não existem no GBA; GB/GBC compartilham os defeitos de EI/STAT/DIV. Compartilhar vetores de teste reduz esse desvio sem exigir fundir os motores.

## Verificações executadas

1. Na etapa anterior: `make test` nos quatro sistemas, **11 suítes**, passou; fuzz de relógio/configuração, **200.000 casos**, passou. Falhas de socket causadas pelo sandbox foram separadas dos bugs do projeto.
2. Nesta etapa: cópia de código sem ROMs comerciais em `/tmp/pokemon-native-code-review`; `make test` com `-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all` falhou no LeakSanitizer do GB.
3. Repetição da mesma suíte com `ASAN_OPTIONS=detect_leaks=0`: todas as 11 suítes passaram. Portanto, **não** há aprovação completa com sanitizadores: o vazamento continua presente e os executores específicos encontram defeitos que a suíte não cobre.
4. GCC 13.3 com `-fanalyzer` nos arquivos C dos motores, exceto frontends SDL e layout: sete avisos, concentrados em possíveis ponteiros NULL de alocações. Os avisos foram confrontados com o código; não são sete novos bugs contados separadamente.
5. Executores sintéticos de CPU, BIOS, timer, PPU/STAT, RTC, áudio, carregamento e persistência. Arquivos e resultados preservados em [evidências](evidencias-2026-10-18/resultados.txt); o script de reprodução usa uma pasta temporária e dispensa ROMs comerciais:

```sh
python3 docs/evidencias-2026-10-18/reproduzir.py
```

Esse comando é um executor de diagnóstico: erros de sanitizador e timeouts são resultados esperados no código revisado, **não** testes aprovados. Não deve ser utilizado diretamente como critério de CI. O teste de `wave_pos` injeta o valor próximo do limite; o de memória insuficiente injeta falha em `calloc`. Os executores de SMLAL e `game_offset` chamam diretamente funções internas.

## Limites e sequência recomendada

Não foram executadas campanhas completas, testes E2E de todas as janelas, controles físicos, escuta de áudio, AppImage em distribuições diferentes, nem todas as ROMs de conformidade e mutações. A revisão não identifica quais cenas comerciais acionam cada defeito sintético, nem prova ausência de outros bugs. Wi-Fi funcional, W-buffer, sombras/iluminação e outras aproximações já documentadas não são reapresentadas como descobertas novas.

A sequência recomendada é: **(1)** corrigir leitura fora da memória, travamentos e aritmética indefinida; **(2)** impedir perda silenciosa de save e backup, incluindo os problemas anteriores de trava e erro de gravação; **(3)** corrigir reset, interrupções, temporizadores e áudio; **(4)** acrescentar regressões que hoje falham e executar sanitizadores com vazamentos habilitados; **(5)** validar salvar/reabrir, batalha, transições e troca por jogo antes de ampliar a alegação de compatibilidade.
