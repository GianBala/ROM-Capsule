# Temporização do barramento do DS (DS-27): a opção `POKE_DS_TIMING=1`

Em 22/10/2026 o usuário decidiu que o motor do DS deve ter o tempo do barramento, das caches, do DMA e das chamadas do BIOS **como uma opção desligada por padrão**. Este documento diz o que a opção faz, como foi medida (por caixa-preta,
sem copiar nada do melonDS), o que ficou igual ao melonDS, o que não ficou e como repetir. Cada número marca o que foi **medido** (os dois lados rodando o mesmo programa), **derivado** (de uma leitura do tempo de cada instrução) ou **não
verificado**.

## Como ligar

```sh
POKE_DS_TIMING=1 ./Pokemon-Diamond/build/pokediamond "games/Pokemon-Diamond/rom/Pokemon - Diamond Version.nds"    # ou PokemonDiamond.AppImage: o ambiente é herdado
```

Só o valor `1` liga (lido em `nds_load_profile`, `systems/nds/src/sys.c`). **Sem a opção o motor é o mesmo de antes**: os testes, as 60 capturas de referência e as comparações com o melonDS não mudaram (`make capturas` IGUAIS).

**Por que fica desligada:** com a opção o jogo carrega **na velocidade do aparelho** (e do melonDS), isto é, mais devagar. Sem ela a tela de abertura liga 25 a 35 quadros antes do que no melonDS (tabela abaixo). A razão de existir é a
paridade dos contadores e dos temporizadores que dependem do tempo (o sorteio de uma batalha, por exemplo, que a comparação com o melonDS não conseguia explicar); o jogador não ganha nada visível.

## O que ela muda

Tudo em `systems/nds/src/timing.h` (funções `static inline`, para os executores de teste não precisarem de outro arquivo), ligado pelos ganchos em `cpu.c`, `sys.c`, `mem.c`, `cart.c` e `bios.c`. A unidade é o ciclo do ARM9 (o ARM7 e o
barramento andam à metade: o *tick* do barramento são 2 ciclos do ARM9).

| Peça | O que o motor faz com a opção ligada |
| --- | --- |
| **Busca de instruções do ARM9** | custo da palavra por região (TCM 1, WRAM, E/S, OAM e o resto 8, memória principal 18, VRAM e paleta 10); em Thumb a instrução da segunda metade de uma palavra não custa busca |
| **Acessos a dados do ARM9** | não sequencial e sequencial por região (principal 16/2 em meia palavra e 18/4 em palavra; WRAM 8/2; VRAM e paleta 8/2 e 10/4; TCM 1), combinados com a busca por `max(numC + numD − 6, max(numC, numD))` |
| **Instruções mais longas** | deslocamento por registrador e multiplicação +1, `SMLALxy` +1, `MRC` +3, `MCR` +2, em Thumb os deslocamentos por registrador e o `MUL` +1 |
| **Desvios** | `B`, `BL`, `BX`, `BLX` custam só o reenchimento (duas palavras ARM, ou uma palavra Thumb mais uma se o destino é ímpar); as outras escritas no `pc` (`MOV`, `LDR`, `LDM`, `POP`) custam o que custariam mais o reenchimento |
| **Caches do ARM9** | a unidade de proteção (`c2`, `c3`, `c5`, `c6`) e os bits do `c1` agora são guardados; uma região cacheável custa **um valor fixo** (busca 3 no começo de uma linha de 32 bytes ou depois de um desvio e 1 nas outras; dados 3). O melonDS também não guarda etiquetas, então não há acerto nem erro de verdade |
| **ARM7** | memória principal 8/1/9/2 (em ciclos do ARM7), VRAM 1/1/2/2, cartucho do GBA 10/6/16/12, o resto 1; a busca seguinte a uma instrução com acesso a dados é não sequencial; as combinações com a memória principal têm fórmulas próprias |
| **DMA** | a duração vem de uma tabela por classe da origem e do destino (principal, WRAM, E/S, VRAM, OAM, cartucho, paleta), por tamanho de unidade (16 ou 32 bits) e por passo (crescente, decrescente, fixo); o custo da instrução que liga um DMA imediato é **trocado** pela duração do DMA; um DMA por evento soma direto ao relógio |
| **SPI** (firmware, toque, energia) e **SPI da memória de backup** | o byte leva `64 << taxa` ticks (backup: `128 << taxa` ciclos), o bit de ocupado liga e cai no fim e a interrupção sai no fim |
| **Cartucho (leitura de ROM)** | o cartucho produz uma palavra a cada 42 ciclos (65 com o bit 27), numa fila de 2, independente da leitura; há o intervalo `gap2` depois de cada bloco de 0x200 bytes e o atraso inicial depois do comando (`2·xc·(8 + gap1 + gap2 + 4)`) |
| **Chamadas do BIOS (`SWI`)** | cada chamada cobra o custo medido no melonDS (que executa um BIOS livre em ARM de verdade), mais o que a região de cada acesso muda e o reenchimento do retorno; tabela abaixo |

### Custo das chamadas do BIOS

Ciclos do próprio processador, com o código e os dados na TCM (ARM9) ou na WRAM do ARM7; a diferença de região é somada à parte, acesso a acesso (no ARM9 `max(D − 6, 0)`, com `D` o custo do acesso; no ARM7 a diferença de uma LDR/STR
com a busca no BIOS), mais a leitura do número da chamada (o tratador lê o byte da própria instrução `SWI`, na região de onde foi chamada) e o reenchimento do retorno.

| Chamada | ARM9 | ARM7 |
| --- | --- | --- |
| sem corpo (as não implementadas, `RegisterRamReset`, `SoftReset`...) | 200 (`IsDebugger` 224) | 43 (`SoundBias` 54, `IsDebugger` 46) |
| `WaitByLoop(n)` | 208 + 24·n | 44 + 3·n |
| `CpuSet`, por unidade | cópia de 32 bits 280 + 40·n, de 16 bits 272 + 40·n; preenchimento 296 + 32·n e 288 + 32·n | cópia 53 + 8·n (16 bits 52), preenchimento 57 + 5·n (56) |
| `CpuFastSet` (n arredondado para múltiplo de 8) | cópia 256 + 40·n, preenchimento 272 + 32·n | 50 + 8·n e 54 + 5·n |
| `GetCRC16` | 276 + 136 por byte (o BIOS lê uma meia palavra por volta) | 55 + 25 por byte |
| `Div` | 392 + 96 por bit do quociente (a divisão por zero trava o BIOS do melonDS) | não existe lá: custo sem corpo |
| `Sqrt` | 1.256 | 175 |
| `Diff8` (0x16), `Diff16` (0x18) | 200 + 48 por byte, 208 + 24 por byte | não existem lá: custo sem corpo |
| `LZ77` (0x11, 0x12) | 193 + 79,7 por literal + 95,4 por cópia + 55,9 por byte copiado + 26,3 por byte de flags (VRAM: 213, 119,7, 95,4, 95,9, 26,3) | 44,2, 13, 15,9, 10, 5,3 (VRAM 48,9, 17,5, 15,9, 14,5, 5,3) |
| `RLE` (0x14, 0x15 custam o mesmo: o BIOS do melonDS grava byte a byte nos dois) | 192 + 56 por corrida + 48 por byte repetido + 56 por bloco literal + 56 por byte literal | 44, 11, 7, 9, 10 |
| `BitUnPack` | 389 + 138 por unidade | 84 + 2 por byte de entrada + 19 por unidade + 1 por palavra de saída |
| `Huffman` (0x13) | só o custo sem corpo (o BIOS do melonDS devolve cedo, sem decodificar) | idem |
| `GetSineTable`, `GetPitchTable`, `GetVolumeTable` | não existem no ARM9 | 50, 52, 49 |
| `IntrWait`, `VBlankIntrWait`, `Halt` | entrada até parar: 174 (317 com descarte), 333, 150; ao acordar, 185 (**derivado**) | 32 (51), 53, 30; ao acordar 25 (**derivado**) |

Os coeficientes do LZ77 são um **ajuste linear** sobre fluxos de composição variada (erro máximo 7 ciclos no ARM9 e 1 no ARM7, em milhares de ciclos).

## O que foi medido, e ficou igual ao melonDS

Ferramentas e como repetir em [analise-referencias-2026-10-18/cpu/ds/bus/README.md](analise-referencias-2026-10-18/cpu/ds/bus/README.md).

| Área | Verificação | Resultado |
| --- | --- | --- |
| ARM9, modo ARM e Thumb, sem cache | 600 a 3.000 programas aleatórios (24 passos cada, com as instruções do ARMv5), código e dados na ITCM, DTCM, memória principal e WRAM, em 14 combinações | **0 passos diferentes** em 276.000 |
| ARM9 com cache | os mesmos programas, com a unidade de proteção, I-cache e D-cache ligados em várias combinações de cacheabilidade | **0 passos diferentes** |
| ARM9, acessos em todas as regiões | 1.500 programas com endereços aleatórios | 1.498 iguais (as 2 que diferem: uma `LDM` que cruza o fim da memória principal) |
| ARM9, desvios e escritas no `pc` | 43 casos em ARM (`BX`, `BLX`, `B`, `BL`, `MOV`/`ADD pc`, `LDR pc`, `LDM {pc}`, `POP {pc}`) e 76 em Thumb | **todos iguais** |
| ARM7 | 600 a 3.000 programas, código e dados na WRAM e na memória principal | ARM **99,988%** (8 de 69.000 passos: multiplicações com operandos raros); Thumb **100%** |
| DMA imediato do ARM9 | 96 combinações (origem, destino, tamanho) × 4 contagens, os modos de passo e 3 regiões de código | **0 diferenças**; contagens longas ±1,5% |
| SPI | 4 ritmos × 3 dispositivos | **idêntico** (97, 163, 295 e 537 ticks) |
| Cartucho (leitura de ROM) | 5 tamanhos de bloco × 2 relógios × 3 intervalos | relógio 0 **exato**, relógio 1 ±0,4% |
| **Chamadas do BIOS** | 36 chamadas no ARM9 e 33 no ARM7 (`bios_cmp.py`), em combinações de código e dados na TCM, na memória principal e na WRAM compartilhada (5 combinações no ARM9 e 4 no ARM7) | **pior erro 0,15%** (o resíduo do ajuste linear do LZ77); as demais, **exatas** |

### Boot dos nove jogos (o que o jogador veria)

O quadro em que a tela de abertura liga (brilho médio das capturas, `e2e_boot.py`): quantos quadros **antes** do melonDS o nosso liga. A última coluna é o passo entre as capturas, a resolução da medida.

| Jogo | sem a opção | com a opção | resolução |
| --- | --- | --- | --- |
| Diamond (melonDS: quadro 113) | 30 | **1** | 1 (com a opção) e 5 (sem) |
| Pearl (113) | 30 | **1** | 1 e 5 |
| Platinum (138) | 25 | **0** | 1 e 5 |
| HeartGold (196) | 35 | **0** | 6 e 5 |
| SoulSilver (196) | 35 | **0** | 6 e 5 |
| Black (255) | 30 | **5** | 5 |
| White (255) | 30 | **5** | 5 |
| Black 2 (250) | 30 | **0** | 5 |
| White 2 (250) | 30 | **0** | 5 |

Com a opção, o boot dos nove jogos acompanha o do melonDS em **no máximo 1 quadro no Diamond e no Pearl e dentro da resolução da medida nos outros** (até 5 quadros no Black e no White). O custo do BIOS **não** mexeu nessa linha do tempo: nos primeiros 120 quadros do
Diamond o BIOS quase não é usado (`Halt`, `WaitByLoop`, `CpuSet` e o CRC); ele pesa na **carga de dados no jogo** (descompressão). Cada peça do modelo foi ligada por vez no Diamond: só a CPU e o DMA aproximaram o boot (de 30 para 18 quadros), o SPI
com tempo exato o afastou (+12) e o ritmo do cartão de ROM o fechou (1). Os nove jogos rodam 1.500 quadros com a opção sem erro (5 a 13 s), e as suítes e os jogos passam sob ASan e UBSan com a opção ligada e desligada.

## O que **não** está igual

- **Entrada e saída de interrupção:** o BIOS do melonDS tem outro tratador de IRQ; o nosso executa um de 9 instruções (o ARM9 já paga a busca de 8 ciclos de cada uma). A diferença de ciclos por interrupção **não foi medida**.
- **`IntrWait`/`VBlankIntrWait`/`Halt`:** o custo até a CPU parar foi medido; o que se gasta ao acordar (185 ciclos no ARM9, 25 no ARM7) é **derivado** do tempo de cada instrução do BIOS, sem medida de ponta a ponta. O custo de um `IntrWait` cujo flag já estava ligado **não foi medido** (nos experimentos o BIOS do melonDS parou sempre, e não confirmei onde ele procura o flag).
- **Disputa da memória principal** entre o ARM9, o ARM7 e o DMA, e a concorrência entre a CPU e um DMA disparado por HBlank/VBlank: **não medidas**.
- **Paradas periódicas** de uma leitura longa da memória principal (DMA): aproximadas (`t += t/244·8`); contagens longas diferem até ±1,5%.
- **Chamadas do BIOS feitas em Thumb:** só o reenchimento difere (uma palavra mais uma se o destino é ímpar); medido só com chamadas em ARM.
- **ARM7 com código ou dados na VRAM ou no cartucho do GBA:** os programas aleatórios só cobriram a WRAM e a memória principal, então esses valores **não foram verificados** com o mesmo grau; as multiplicações de operandos raros diferem em 0,012% dos passos.
- **Caches:** são só custo fixo, como no melonDS (sem etiquetas); uma instrução que invalida ou limpa linhas não muda o tempo.
- **`Huffman`:** o BIOS livre do melonDS não decodifica (devolve com 216 ciclos); o nosso decodifica e cobra o mesmo custo.

## Verificação no repositório

- `make test SYS=nds`: **806** `ok:` (eram 745); os 61 novos são da temporização (`timing_tests` em `systems/nds/tests/engine_test.c`, com valores medidos no melonDS: CPU do ARM9 e do ARM7, DMA, SPI, SPI do backup, cartucho e as 17 do BIOS).
- Mutação (`systems/nds/mutations.py`): **42** defeitos `tempo-*` novos (24 da CPU, DMA, SPI e cartucho e 18 do BIOS), **todos pegos por teste**; DS 106 → 148.
- `make test-roms` (DS 23/23) e as 60 capturas (**IGUAIS**) não mudam: a opção está desligada.
- As ferramentas de comparação ficam em `docs/analise-referencias-2026-10-18/cpu/ds/` (diferencial de tempo por instrução, montador de ARM, ROMs de DMA, SPI e cartucho, `bios_cmp.py` e `e2e_boot.py`).
