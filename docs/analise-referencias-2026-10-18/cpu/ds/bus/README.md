# Temporização do barramento do DS (DS-27): ferramentas de medição

Tudo aqui mede o **melonDS como caixa-preta** (rodando ROMs de teste e comparando tempos) para que o modelo do nosso motor (`systems/nds/src/timing.h`, ligado por `POKE_DS_TIMING=1`) seja **escrito por nós** e conferido
número a número. Nenhuma tabela nem código do melonDS foi copiado (o projeto e o melonDS são GPL-3.0 ou posterior; a exceção conhecida, em outro arquivo, é o `gpu3d.c`). Como a unidade é sempre o *tick* do barramento (33,51 MHz, 2 ciclos do ARM9), os valores medidos
valem como estão.

## O que existe

| Ferramenta | Para quê |
| --- | --- |
| `../dsasm.py` | montador mínimo de ARM (modo ARM) e gerador de ROM de teste: `Asm`, `make_rom` |
| `../dsexp.py` | experimentos cronometrados com o timer 0 do ARM9 (código chamado de qualquer região; `build`) |
| `../tcpu_main_mel.inc`, `../tcpu_ours.c`, `../build_tcpu.sh` | **diferencial de tempo por instrução**: o mesmo programa aleatório (`../dsgen.h`) roda uma instrução por passo nos dois lados e grava `(pc, ciclos)` de cada passo |
| `../tcpu_run.sh`, `../cmp_tcpu.py`, `../cls_tcpu.py`, `../mm_tcpu.py`, `../mmr_tcpu.py`, `../trace_tcpu.py` | roda, resume, classifica por tipo de instrução, lista os passos diferentes (por opcode ou por região do acesso) e mostra um programa passo a passo |
| `../tprog.py` | programas escritos à mão (montados com `dsasm`) no mesmo diferencial: desvios, escritas no pc, coprocessador |
| `runrom.py`, `mk_dma.py`, `mk_spi.py`, `mk_cart.py` | ROMs que medem **DMA imediato**, **byte de SPI** e **leitura de ROM do cartucho** e a comparação lado a lado |
| `bios_cost.py`, `bios_decomp.py`, `bios_fit.py` | custo das chamadas do BIOS (o melonDS executa o BIOS livre dele como código ARM) somando o tempo das instruções; as de descompressão em função do conteúdo do fluxo, com o ajuste linear das parcelas |
| `bios_cmp.py` | o custo de cada chamada do BIOS no melonDS contra o do nosso motor com a opção ligada, com o código e os dados em regiões diferentes (`1` = ARM9, `0` = ARM7, e as regiões `tcm`, `main`, `wram`) |
| `e2e_boot.py` | linha do tempo do **boot de um jogo** (brilho médio das capturas) contra o melonDS |
| `../../../ds/pcs_mel.cpp`, `../../../ds/pcs_ours.c` | imprimem o pc do ARM9 e do ARM7 ao fim de cada quadro (diagnóstico de em que fase o jogo está) |

## O que foi medido e está **igual** ao melonDS

| Área | Verificação | Resultado |
| --- | --- | --- |
| ARM9, modo ARM e Thumb, sem cache | 600 a 3.000 programas aleatórios (24 passos cada, inclusive as instruções do ARMv5), código e dados em ITCM, DTCM, memória principal e WRAM, em 14 combinações | **0 passos diferentes** (276.000 passos) |
| ARM9 com cache | os mesmos programas com PU, I-cache e D-cache ligados e várias combinações de cacheabilidade | **0 passos diferentes** |
| ARM9, acessos a todas as regiões (endereços aleatórios) | 1.500 programas | 1.498 iguais (2 dependem de uma LDM que cruza o fim da memória principal) |
| ARM9, desvios e escritas no pc | 43 casos (BX, BLX, B, BL, MOV/ADD pc, LDR pc, LDM {pc}, POP {pc}) e 76 em Thumb | **todos iguais** |
| ARM7, modo ARM e Thumb | 600 a 3.000 programas, código e dados em WRAM e memória principal | ARM: 99,988% (8 de 69.000 passos: multiplicações com operandos raros); Thumb: **100%** |
| DMA imediato do ARM9 | 96 combinações (origem × destino × tamanho) × 4 contagens, os modos de passo e 3 regiões de código | **0 diferenças** nas combinações medidas; contagens longas ±1,5% (paradas periódicas da memória principal, aproximadas) |
| SPI (firmware, toque, energia) | os 4 ritmos × 3 dispositivos | **idêntico** (97, 163, 295 e 537 ticks) |
| Cartucho (leitura de ROM) | 5 tamanhos de bloco × 2 relógios × 3 intervalos | ±0,4% |
| Chamadas do BIOS | 36 chamadas no ARM9 e 33 no ARM7, o código e os dados na TCM, na memória principal e na WRAM | **pior erro 0,15%** (o ajuste linear do LZ77); as outras, exatas |
| Boot dos 9 jogos de DS | quadro em que a tela liga (`e2e_boot.py`) | Diamond e Pearl **1 quadro**; Platinum, HeartGold, SoulSilver, Black 2 e White 2 **0** (resolução de 1 a 6 quadros); Black e White 5 (resolução de 5); sem a opção, 25 a 35 quadros antes |

Sem a opção, o boot do Diamond liga a tela 30 quadros antes do melonDS; com cada peça do modelo ligada o erro foi caindo (CPU e DMA: 18; SPI com tempo: passou a +12; cartucho no ritmo do cartão: 1).

## O que **não** está igual (e por quê)

- **Chamadas do BIOS** (`SWI`): o melonDS executa um BIOS livre em ARM de verdade; o nosso motor as faz em C e, com a opção ligada, cobra o custo medido (tabela em [../../../../temporizacao-do-ds.md](../../../../temporizacao-do-ds.md)) mais o que a região de cada acesso muda. Ficam de fora: o `Huffman` (o BIOS do melonDS devolve sem decodificar), o `Div` por zero (trava o dele), o custo de um `IntrWait` cujo flag já estava ligado e o que se gasta ao acordar de um `Halt`/`IntrWait` (**derivado**, 185 ciclos no ARM9 e 25 no ARM7).
- **Entrada e saída de interrupção**: o BIOS do melonDS tem outro tratador de IRQ; o nosso usa um tratador de 9 instruções.
- **Disputa da memória principal** entre o ARM9, o ARM7 e o DMA, e a concorrência entre a CPU e um DMA disparado por HBlank/VBlank: não medidas.
- As paradas periódicas de uma leitura longa da memória principal (DMA): aproximadas.

## Como repetir (resumo)

```sh
SCR=<pasta com ref/ e melon_ref/> ../build_tcpu.sh                 # tcpu_mel e tcpu_ours
TCPU=./bin_tcpu IDLE=bin/idle.nds ../tcpu_run.sh 1 02001000 02002000 0 600     # ARM9, ARM, código e dados na memória principal
T_CTRL=0005707D T_CP15="600=3F,610=0200002B,200=2,201=2,300=2,502=33333333,503=33333333" ../tcpu_run.sh 1 02001000 02002000 1 600   # com caches
python3 mk_dma.py /tmp/d.nds 'main>wram,wram>wram' 2,4 1,2,16 && TIM=<pasta de tim_*> python3 runrom.py /tmp/d.nds
```

O `tim_mel`/`tim_ours` vêm de `../../../ds/tim_mel.cpp` e `tim_ours.c` (ver o README da pasta de cima).
