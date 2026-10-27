# Conformidade com as referências: fechamento das lacunas (22/10/2026)

Pedido do usuário depois da [terceira revisão](conformidade-2026-10-21.md) e de um relatório do que faltava para os três motores ficarem 100% pareados: "mande as opções de decisão e depois que eu escolher, cubra 100% todas as lacunas". As referências são as mesmas (mGBA `9660a668…` para Game Boy, Color e GBA; melonDS `906e9eb…` para o DS). As escolhas do usuário, que valem aqui:

| Item | Decisão |
| --- | --- |
| Red, Blue e Yellow em cores | **pintar a saída do motor original** com a paleta automática do Color pelo título, mantendo o motor do Game Boy original e o link |
| DS-27 (cache, barramento e DMA com tempo) | **sim, como opção desligada por padrão** → **feito** (`POKE_DS_TIMING=1`, ver [temporizacao-do-ds.md](temporizacao-do-ds.md)) |
| Divergências de propósito (tons do DMG, mistura em 5 bits, reamostragem, RAM de onda, ruído do canal 4, defeitos das referências) | **manter** |
| Escopo extra (outros MBCs, EEPROM e sensor solar do GBA, Wi-Fi e infravermelho completos) | **não**; só o que os 20 jogos usam (só o ID do infravermelho do DS entra) |
| Bit "ocupado" do `DIVCNT`/`SQRTCNT` e FIFO de exibição do DS | decididos em 21/10/2026: **feitos agora** |

Cada número marca o que foi **medido** (os dois lados rodados com a mesma entrada), **derivado do código** ou **não verificado**. As ferramentas novas estão em [analise-referencias-2026-10-18/](analise-referencias-2026-10-18/README.md); a bateria Gambatte, em
[`cpu/gb/gambatte/`](analise-referencias-2026-10-18/cpu/README.md).

## Resumo

- **Game Boy e Color:** o motor lê o vídeo **3 pontos adiante** (0 em velocidade dupla), as paletas do Color não respondem no desenho, uma escrita no STAT chega 1 ou 2 pontos depois, sair do HALT pelo timer custa 1 ciclo de máquina a mais e a troca de velocidade pausa 2050 ciclos.
  Na bateria Gambatte (testes de aparelho real, 3.524 ROMs) o Color foi de 1.333 para **1.404** acertos e o Game Boy original de 726 para **790** (o mGBA: 1.360 e 738); os resultados que **só o mGBA passa** caíram de 77 para **40**. As ROMs de teste de terceiros (`make test-roms`, Mooneye incluído) seguem em 72/72 (original) e 95/95 (Color).
- **Red, Blue e Yellow saem coloridos**, com as paletas que o Color aplicava (`POKE_DMG_GRAY=1` volta ao cinza; as ferramentas de comparação com o mGBA usam isso).
- **GBA:** o efeito raster está igual ao mGBA em mais 22 registradores (0 divergências em 29 instantes cada); a preempção de DMA foi medida e já existia (o documento dizia o contrário).
- **DS:** o divisor e a raiz têm o bit de ocupado e a espera; a **FIFO de exibição pela memória principal** (modo de exibição 3, DMA de modo 4 e fonte B da captura) passou a existir; o cartucho com infravermelho responde ao ID; quadriláteros côncavos do 3D e o título do Black 2 e do White 2
  (o "Kyurem") foram medidos e **estão iguais**.
- **DS-27 (feito depois, no mesmo dia): temporização do barramento como opção `POKE_DS_TIMING=1`, desligada por padrão.** Medida por caixa-preta contra o melonDS: 276.000 passos de CPU do ARM9 sem nenhuma diferença, ARM7 99,988%, DMA, SPI e cartucho, e o custo de 69 chamadas do BIOS com erro máximo de 0,15%. Com a opção o boot dos nove jogos fica a no máximo 1 quadro do melonDS nos de quarta geração (sem ela, 25 a 35 quadros antes). Tudo em [temporizacao-do-ds.md](temporizacao-do-ds.md).
- **Crystal, caixa "Boy/Girl" (640/641):** era **artefato do medidor**, não do motor (ver abaixo).

## O que mudou no código

### Game Boy e Game Boy Color

| Mudança | Como foi achada | Efeito medido |
| --- | --- | --- |
| **A leitura da CPU enxerga o vídeo 3 pontos adiante** (0 em velocidade dupla): o STAT, a VRAM e a OAM mudam perto do fim do modo 3 como nos testes de aparelho real. A escrita vale no ponto do motor | varredura de um deslocamento (`scan.sh`) nos testes Gambatte, conferindo o Mooneye a cada valor | Color 1.333 → 1.380; Game Boy 726 → 768; `make test-roms` (Mooneye incluído) **72/72** e **95/95** |
| **Paletas do Color** (`BCPD`/`OCPD`): no desenho a leitura dá `0xFF` e a escrita se perde, com o índice automático andando | o mGBA também perde a escrita; testes `cgbpal_m3` que só ele passava | sobram 2 que só o mGBA passa na família |
| **Uma escrita no STAT chega ao vídeo 1 ponto (Color) ou 2 (original) depois**: a interrupção do modo 0 que sai nesse intervalo já saiu com o STAT de antes | famílias `m0enable` e `miscmstatirq` | Game Boy 768 → 775; Color 1.380 → 1.387 junto com as paletas da linha de cima; Mooneye intacto |
| **Sair do HALT pela interrupção do timer custa 1 ciclo de máquina a mais** | os testes `tima` | passes da família `tima`: 5 → 18; Mooneye intacto |
| **A pausa da troca de velocidade leva 2050 ciclos** (era 2049) | família `speedchange` (teste exato de 2051 ciclos da pausa) | Mooneye intacto |

Todas têm teste de unidade com o valor medido e mutante. As mudanças valem para os dois motores (`systems/gb` e `systems/gbc`), menos as paletas, a velocidade dupla e a pausa da troca, que só existem no Color.

### Cores em Red, Blue e Yellow

O `game.conf` de cada jogo tem `DMG_PAL="<fundo> <sprites 0> <sprites 1>"`, três paletas de quatro cores RGB555; o Makefile as passa ao motor em `GAME_DMG_PAL`. Os tons 0 a 3 que o jogo escolhe pelo `BGP`/`OBP0`/`OBP1` viram a cor da paleta.

| Jogo | Paletas (as que o Color aplica pelo título, na tabela do mGBA) |
| --- | --- |
| Red | fundo branco, rosa, vermelho-escuro, preto; sprites 0 verdes; sprites 1 como o fundo |
| Blue | fundo branco, azul-claro, azul, preto; sprites 0 avermelhados; sprites 1 como o fundo |
| Yellow | branco, amarelo, vermelho, preto nas três (a paleta do Pikachu japonês) |

**Limite do Yellow, dito com franqueza:** o Yellow ocidental é nativo do Color (o jogo escolhe cores por tile e por cena), e o motor do Game Boy original não tem atributos por tile. A paleta única é uma **aproximação**, não o que o mGBA mostra do Yellow em modo Color. Para igualar seria preciso rodar o Yellow
no motor Color, o que quebra o link com o Red e o Blue (decisão do usuário: manter o motor original). As capturas de referência dos três jogos foram regeradas depois de ver as imagens.

### Nintendo DS

- **Divisor e raiz com o bit de ocupado e a espera**: escrever o controle ou um operando liga o bit 15 e agenda a conclusão em 18 ciclos do barramento (36 do ARM9) no modo de 32 bits, 34 (68) nos outros e 13 (26) na raiz; o resultado só aparece ao fim, o flag de erro do `DIVCNT` é refeito na escrita e na conclusão.
  O tempo é o do ARM9 (`c9.time`), e a leitura dos registradores completa a conta vencida. **Medido** com uma ROM do ARM9 (`mk_divtime.py`): melonDS 20, 37, 37, 14 e 14 ticks do barramento; nosso 21, 36, 36, 15 e 15 (±1 tick do laço de leitura); resultados iguais.
- **FIFO de exibição pela memória principal** (`DISP_MMEM_FIFO`, `0x04000068`): 16 pixels circulares; o controlador de vídeo amostra 8 pixels por vez a cada linha visível e pede o DMA de modo 4 a cada 8; a FIFO nunca esvazia (repete a cada 16 pixels) e volta ao começo no VBlank.
  **Modo de exibição 3** mostra a FIFO e a **fonte B da captura** (bit 25) lê dela. **Medido** contra o melonDS: modo 3, 3 famílias × 60 sementes, **0 pixels de diferença**; captura com a FIFO como fonte B, 3 seleções × 100 sementes, **300 de 300 iguais**.
  Com o DMA de modo 4 alimentando a FIFO, **65 a 66 de 100** capturas iguais (39 e 40 de 60 no `run_all.sh`): só os **11 últimos pixels** de algumas linhas diferem, e isso é temporização de barramento (o melonDS entrega a última palavra do DMA depois de amostrar), que é o DS-27.
- **Cartucho com infravermelho** (código do jogo começando com `I`: HeartGold, SoulSilver, Black, White, Black 2, White 2): o primeiro byte do SPI escolhe o que está do outro lado; `0x00` repassa o resto para a memória de backup e `0x08` devolve o ID `0xAA`. Conferido: o White 2 continua do save com o IR ligado.

## O que foi medido e **ficou igual** (sem mudar código)

| Área | Verificação | Resultado |
| --- | --- | --- |
| **GBA** raster, os registradores que faltavam | `BG1`–`BG3` (`HOFS`, `VOFS`, `CNT`), `WIN1H`, `WIN1V`, `BG2CNT` afim, `BG3Y`, `BG3PA`–`PD`, atributo 2 e parâmetro afim da OAM, `BG0CNT` modo de cor, paleta de fundo e de OBJ: 29 valores de X cada | **0 divergências** em todos |
| **GBA** preempção de DMA | um DMA imediato longo (canal 3) enquanto um DMA de HBlank (canal 0) pede uma palavra por linha: 120 tamanhos (`dmap_*`) | o nosso **já preempta**; 107 de 120 iguais e 13 com **1 transferência a menos ou a mais** no limite de uma linha (o medidor tem ruído de ±100 ciclos). O documento antigo dizia "o DMA roda inteiro de uma vez": estava errado |
| **DS** 3D, quadriláteros côncavos ou de lados cruzados | 8 famílias, 640 sementes, `D3_CONCAVE=1` | **0 pixels de diferença** (a lista antiga os tinha como diferença que nenhum jogo exercita) |
| **DS** título do Black 2 e do White 2 (o "Kyurem", 12,6% no quadro 1.100) | 148 quadros comparados, de 10 em 10 | **0 quadros acima de 0,3%**: não reproduz mais |
| **DS** cenas dos nove jogos (3.000 quadros, um ponto a cada 100, janela ±150) | `cmp_ds.sh` | Diamond, Pearl, HeartGold e SoulSilver 0,00%; Platinum 1 ponto (0,40%); White 1 (0,34%); Black 4 (até 1,07%); Black 2 2 (até 0,40%); White 2 4 (até 1,42%). Os que olhei (White 2 quadro 2.600) são a **pose do sprite do Minccino**, fase de animação |
| **DS** DMA do ARM9 | 1.500 sementes | 1.498 iguais; as 2 que diferem: DMA de HBlank longo (DS-27) e uma leitura do registrador de depuração `0x04FFFA20` do NO$GBA (ver abaixo) |

## Crystal, caixa "Boy/Girl" (quadros 640/641): artefato do medidor

A diferença que a terceira revisão deixou aberta **não é do motor**. Medido:

1. os medidores `frames_ours` e `frames_mgba` aceitam **256** `--shot` e os scripts passavam 441: o array estourava e, com o relógio livre, as execuções não se repetiam. Com no máximo 256 capturas e o relógio fixo nos dois lados
   (`__wrap_time` no nosso, `RTC_FIXED` no mGBA), as execuções são **determinísticas**;
2. trocar o `DIV` inicial do Color (`0x1EAC` por `0x2F04`, o do mGBA) **não muda** o número de quadros iguais: o contador não explica a diferença;
3. com as teclas deslocadas em **um quadro** no nosso lado, **217 de 241** quadros ficam iguais ao mGBA (181 sem o deslocamento); o que sobra são diferenças de até 3 pixels em glifos de texto: **alinhamento de entrada de ±1 quadro entre os dois medidores**, não um defeito do vídeo.

O `DIV` inicial do Color continua `0x1EAC` (calibrado pelo hardware, ver a [terceira revisão](conformidade-2026-10-21.md)).

## Diferenças que restam

### Game Boy e Color: 40 resultados de aparelho real que só o mGBA passa

A bateria tem 3.524 ROMs; cada uma roda no modo Color e, quando o nome traz `dmg08`, também no original. Os 40 resultados são 34 ROMs diferentes (as 6 de `halt` aparecem nos dois modelos).
Depois desta rodada, o Color acerta **1.404** de 2.125 com resultado esperado conhecido (o mGBA, 1.360) e o original, **790** de 1.150 (o mGBA, 738). Na terceira revisão os "só o mGBA" eram 52 no Color e 25 no original (77).

| Família | Resultados | O que se sabe |
| --- | --- | --- |
| `speedchange` | 9 (Color) | todos de `tima`: a relação do contador do timer com o instante da troca de velocidade; a pausa de 2050 ciclos e a variação de alguns ciclos em torno dela não resolvem |
| `halt` | 12 (6 ROMs × 2 modelos) | nenhuma latência constante resolve: um ciclo a mais por origem da interrupção (modo 0 do STAT, VBlank) **quebra o Mooneye**; só a do timer (feita) é consistente |
| `dma` | 6 (Color) | HDMA em torno da troca de velocidade (4), `dma_dst_wrap_2` e `dma_vram_read` |
| `m0enable` | 4 (Color) | `disable_scx2/3/4/7`: corrida entre a escrita no STAT e a interrupção do modo 0 (o original está resolvido) |
| `lcd_offset` | 3 (Color) | contagem de `m0stat` com `scx` 0 e 1 depois do deslocamento do LCD |
| `sound` | 4 | canal 2 (`nr52_1`, `nr52_2`) e canal 3 no Color, canal 1 (`sweep_counter_timing_nr52_1`) no original: dependem do `DIV` no instante em que o som liga |
| `cgbpal_m3` | 2 (Color) | leitura da paleta no começo do desenho em velocidade dupla e com `lcdoffset1` |

Nenhuma é visível em jogo. Em sentido contrário, **136 resultados só o nosso passa** (defeitos do mGBA, entre eles `speedchange` 21, `sprites` 22, `tima` 28, `oamdma` 20), e o resultado dos dois é igual no resto.

### GBA

- **`r0`–`r3` depois de `CpuSet`/`CpuFastSet` e `MidiKey2Freq` em overflow**: o mGBA roda o **BIOS substituto dele**, e o resíduo é o dessa implementação (`r3 = 0x170`, por exemplo); o BIOS real do aparelho não está disponível para conferir e nenhum jogo lê esses registradores depois da chamada. **Não copiado.**
- **DMA de contagem 0 que corre além da memória**: configuração que nenhum jogo usa.

### Nintendo DS

- **DS-27 (cache, barramento e DMA com tempo)**: feito como opção (`POKE_DS_TIMING=1`); o que sobra (entrada de interrupção, disputa da memória principal, DMA longo, `IntrWait` com o flag ligado) está em [temporizacao-do-ds.md](temporizacao-do-ds.md#o-que-não-está-igual). **DS-11 (FIFO de comandos do 3D com tempo)**: ver [o que não foi feito](#o-que-não-foi-feito).
- **Registrador de depuração `0x04FFFA20`/`0x04FFFA24`** (contador de ciclos do NO$GBA, que o melonDS responde e o nosso devolve 0): um DMA decrescente que sai do começo da paleta cai nele. Nenhum jogo lê; o valor é função do tempo do barramento. **Não implementado.**
- **Batalha comparada com o melonDS**: continua inconclusiva. O sorteio da batalha depende de contadores e temporizadores que variam com o tempo do barramento (DS-27); a comparação precisa do mesmo RNG nos dois lados.

## O que não foi feito

| Item | Estado |
| --- | --- |
| **DS-27: cache, barramento e DMA com tempo (opção desligada por padrão)** | **feito** (`482df34`, `1559877`, ferramentas em `3beaba1`), como o usuário decidiu: opção `POKE_DS_TIMING=1`, **desligada por padrão** (sem ela o motor não mudou: as 60 capturas seguem iguais). Medido por **caixa-preta** (ROMs de tempo e o diferencial por instrução nos dois lados), sem copiar tabelas do melonDS (GPL-3.0). O que modela, a tabela do BIOS, os resultados e o que não está igual: [temporizacao-do-ds.md](temporizacao-do-ds.md). **Não verificado com a opção ligada:** a batalha com a mesma semente de RNG, o DMA longo de HBlank e os 11 últimos pixels da FIFO de exibição (as ferramentas de comparação ainda rodam o nosso lado sem a opção) |
| **DS-11: FIFO de comandos do 3D com tempo, `GXSTAT` e DMA modo 7** | **não feito.** Hoje os comandos de geometria executam na hora (a FIFO nunca enche, `GXSTAT` é constante, o DMA de modo 7 é imediato); o melonDS tem uma FIFO de 256 entradas com fila de 4, o tempo de cada comando e a geometria parada até o VBlank depois de `SWAP_BUFFERS`. O 3D já é igual ao dele em 18 famílias e 8 de quadriláteros côncavos; o que falta é só o **tempo** (e o IRQ da FIFO), que nenhum jogo observado usa. Mesma ressalva de licença: só por medição |
| Yellow com as cores por tile (modo Color nativo) | fora do que o usuário decidiu (manter o motor original); a paleta única é uma aproximação |

## Verificações finais

Comparação com a revisão anterior:

| | 21/10/2026 | 22/10/2026 |
| --- | --- | --- |
| `make test` | GB 379, GBC 482, GBA 588, DS 717 (2.166 `ok:`) | GB **393**, GBC **501**, GBA **588**, DS **745** (**2.227** `ok:`, nenhuma falha); **depois do DS-27:** DS **806** (**2.288**) |
| `make test-roms` | GB 72/72, GBC 95/95, DS 23/23, GBA todas | **igual** |
| `make all-games` e `make capturas BASE=docs/referencia` | IGUAIS (60 imagens) | **IGUAIS** (60 imagens; os hashes de Red, Blue e Yellow foram regerados de propósito em `f9d2970`, depois de ver as imagens, e os dos outros 17 jogos não mudaram) |
| mutação | 256 defeitos (GB 41, GBC 53, GBA 73, DS 89) | **294** (GB 50, GBC 65, GBA 73, DS 106), **todos pegos por teste** (o `bios-bitunpack-zero` do DS por tempo esgotado, como antes); 38 novos; **depois do DS-27:** **336** (DS 148, mais 42 `tempo-*`, todos pegos) |
| `run_all.sh 60` | 109 linhas | as **109 antigas idênticas byte a byte**, mais 15 novas (DS2D FIFO 2, DS3DC 8, DSCAPF 5); ver [resultados-fuzz.txt](analise-referencias-2026-10-18/resultados-fuzz.txt) |
| Gambatte | Color 1.333, original 726 | Color **1.404**, original **790** |
| sanitizadores | as suítes e os 20 jogos sem erro | **igual** (e, depois do DS-27, as quatro suítes e os nove jogos de DS com a opção ligada e desligada, 0 relatórios): as suítes dos quatro sistemas (393, 501, 588 e 745 `ok:`) e os 20 jogos (3.000 quadros nos de Game Boy e Color, 1.400 nos de GBA e DS, com entradas aleatórias) sob ASan e UBSan, **0 relatórios** (vazamentos desligados, como antes) |
| `make docs-check` | 0 problemas | 0 problemas |
| saves reais (`sha256sum -c`) | iguais, salvo as duas diferenças esperadas | **iguais**, salvo as mesmas duas: `pokediamond-native/settings.cfg` (`13aa13c9…`, de 18/10) e `pokered-native/pokemon-red.sav` (`3a907295…`, regravado pelo usuário em 21/10 às 00:52); nenhuma ferramenta desta rodada apontou para eles |

Uma mutação (`cor-sem-paleta-do-jogo`) foi **recusada** na primeira execução da mutação: o `ppu.c` ganhou a condição `POKE_DMG_GRAY` e a troca exata deixou de casar. O harness avisou em vez de passar em silêncio; a troca foi atualizada (`04a579b`) e a mutação é pega.
E o `run_all.sh` perdeu, numa edição minha, a linha da captura com cena 3D do DS (um comentário a engoliu): só o `diff` contra o resultado guardado mostrou; corrigido em `0ee5d25` e a família deu 60 de 60 iguais.

## Commits

Vinte commits de código e ferramentas (os três últimos, do DS-27, vieram depois da primeira versão deste documento), um por unidade de trabalho, mais os dos documentos:

1. `2378443` `fix(gb,gbc)`: a leitura da CPU enxerga o vídeo 3 pontos adiante (STAT, VRAM e OAM).
2. `ea067ad` `fix(gbc)`: os registradores de dados das paletas não respondem no desenho.
3. `2b22e1a` `fix(gb,gbc)`: uma escrita no STAT chega ao vídeo 1 ponto (Color) ou 2 (original) depois.
4. `f9d2970` `feat(gb)`: Red, Blue e Yellow saem com as paletas do Color (`POKE_DMG_GRAY=1` volta ao cinza).
5. `2a49159` `test(gb,gbc)`: medidores com relógio fixo e `DIV` inicial ajustável, entradas nos medidores de interrupção, comparação em cinza.
6. `aa608df` `feat(nds)`: o divisor e a raiz têm o bit de ocupado e a espera.
7. `106e0e4` `test(nds,gba)`: ROM que mede a espera do divisor e da raiz, e medidor da preempção de DMA do GBA.
8. `beffe9e` `test(gba)`: o efeito raster cobre os demais 22 registradores.
9. `993b229` `feat(nds)`: FIFO de exibição pela memória principal (modo 3, DMA de modo 4, fonte B da captura).
10. `cbfb327` `test(nds)`: família de exibição pela FIFO no gerador 2D e FIFO e DMA de modo 4 na captura.
11. `4f590d9` `feat(nds)`: o cartucho com infravermelho responde ao ID `0xAA`.
12. `ca60a5c` `fix(gb,gbc)`: sair do HALT pela interrupção do timer custa um ciclo de máquina a mais.
13. `c6b760b` `fix(gbc)`: a pausa da troca de velocidade leva 2050 ciclos.
14. `0f54527` `test(nds)`: o gerador 3D aceita quadriláteros côncavos (`D3_CONCAVE=1`).
15. `04a579b` `test(gb)`: o mutante da paleta do jogo acompanha o texto atual do `ppu.c`.
16. `8e43bf5` `test`: a bateria Gambatte e as famílias novas no `run_all.sh`, com os medidores do Game Boy em tons de cinza.
17. `0ee5d25` `test`: o `run_all.sh` volta a rodar a captura com cena 3D do DS.
18. `482df34` `feat(nds)`: temporização do barramento da CPU, do DMA, do SPI e do cartucho (`POKE_DS_TIMING=1`).
19. `1559877` `feat(nds)`: o custo medido de cada chamada do BIOS, com a diferença da região de cada acesso e do retorno.
20. `3beaba1` `test(nds)`: as ferramentas da temporização (diferencial por instrução, montador de ARM, ROMs de DMA, SPI e cartucho, custo do BIOS, boot).

(Onze são correções ou recursos e nove são testes e ferramentas.)
