# Ferramentas da segunda revisão de conformidade (20/10/2026): CPU, E/S, DMA, temporizadores, BIOS

Diagnóstico fora do produto, como o resto desta pasta. O princípio é o mesmo do teste de vídeo: **o mesmo estado vai para a referência e para o nosso motor** (um programa aleatório, uma sequência de escritas em registradores)
e o resultado observável (registradores, memória, ciclos, imagens) é comparado. A referência é o **mGBA** (GBA e Game Boy) ou o **melonDS** (DS); nenhum código deles foi copiado, só executado.
Os resultados estão em [conformidade-2026-10-20.md](../../conformidade-2026-10-20.md#segunda-revisão-20102026).

Cada `build.sh` precisa de `SCR` (uma pasta com `ref/`, o mGBA compilado com `mgba/include`, `build/include` e `build/libmgba.a`, e `melon_ref/`, o melonDS com `src/` e `build/`) e de `PN` (este projeto; o padrão é
`~/Documents/Code/Pokemon-Native`). Os executores usam as ROMs ociosas de `../mk_idle.py` (`idle.gba`, `idle_dmg.gb`, `idle_cgb.gb`, `idle.nds`). A linha de uso de cada executor e de cada comparador está no começo do arquivo.
São rascunhos: servem para repetir a medida, não como interface estável.

## `gba/` (contra o mGBA)

| Arquivos | O que compara |
| --- | --- |
| `cpugen_gba.h`, `cpu_gba_mgba.c`, `cpu_gba_ours.c`, `cmp.py`, `cmp2.py`, `cls.py`, `regions.py`, `cgprog.*` | programas ARM e Thumb aleatórios (dados, desvios, multiplicação, bloco, SWP, PSR) a partir da IWRAM, da EWRAM, da ROM e dos outros trechos de memória: registradores e memória depois de cada instrução |
| `cyc.py`, `cycd.py`, `cycr.py`, `timing_vec.c` | **ciclos por instrução** dos mesmos programas, com `WAITCNT` sorteado (0000, 4317, 4014, 45B7, 5FFF...), buffer de pré-busca ligado e desligado e código em cada região |
| `dmagen.h`, `dma_mgba.c`, `dma_ours.c`, `dmacmp.py`, `dmadet.py`, `dmaone.sh`, `rundma.sh` | DMA com configuração sorteada: resultado na memória, ciclos, IF e registradores |
| `tmr_mgba.c`, `tmr_ours.c`, `tmrcmp.py`, `rtm.sh` | programas de temporizador (prescaler, cascata, recarga, leitura do contador) |
| `swigen.h`, `swi_gba_*.c`, `swicmp.py`, `swicyc.py`, `swireg.py`, `switab.py` | chamadas do BIOS (resultado, memória, ciclos); descompressão LZ77, RL, Huffman e diferença |
| `rstgen.h`, `rst_gba_*.c`, `rstcmp.sh` | (27/10/2026) `RegisterRamReset` por bit (1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0xFF) e `SoftReset` com o seletor em `0x03007FFA`: o mesmo estado sujo nos dois lados, e o que sobra nos registradores de E/S, nas memórias e no PC |
| `iofuzz_gba.h`, `io_gba_*.c`, `iomask_*.c` | leitura dos registradores de E/S depois de escrever 0, FFFF, AAAA e 5555 |
| `irq_*.c`, `vt_*.c`, `vstall_mgba.c` | entrada de interrupção; acessos à VRAM durante o desenho (espera até o encaixe livre) |

## `gb/` (contra o mGBA; DMG e CGB)

| Arquivos | O que compara |
| --- | --- |
| `cpugen_gb.h`, `cpu_gb_*.c`, `cmpgb.py`, `gbdet.py`, `rgb.sh`, `progprint.c` | programas SM83 aleatórios, com a contagem de ciclos de cada passo |
| `hdgen.h`, `hd_*.c`, `hdcmp.py` | HDMA e GDMA do Color |
| `hdl.h`, `hdl_*.c`, `hdt_*.c` | (21/10/2026) progresso do HDMA **por linha** (`HD_L`, `HD_N`, `HD_HB`) e as escritas da CPU em `FF40`, `FF4F` e `FF51`–`FF55` de um jogo, com quadro, LY e modo do PPU |
| `vb_*.c`, `it_*.c` | (21/10/2026) o instante (em ciclos de 4,19 MHz) de cada entrada nos vetores `0x40`, `0x48` e `0x50` e de cada ligar e desligar do LCD; e `(pc, opcode, tempo, ciclos de máquina)` de cada instrução numa janela de tempo. Em 22/10/2026 o `vb_*` ganhou `--press F:BOTÃO[:DUR]` (os quadros contam 70.224 ciclos mesmo com o LCD desligado, como no mGBA), o relógio fixo nos dois lados e `--sysclk` (o DIV logo depois da BIOS, só no nosso); o `it_ours` ganhou `IT_SYSCLK` |
| `io_gb_*.c`, `iocmp_gb.py` | leitura dos registradores de E/S depois de escrever padrões |
| `gambatte/` (`gam.sh`, `scan.sh`, `gap.py`, `gapf.py`, `passes.py`, `famtab.py`) | (21 a 22/10/2026) a bateria Gambatte em um minuto: `gam.sh` recompila o nosso motor e roda tudo; `scan.sh` varre definições `-D` (e roda o Mooneye); `gapf.py` lista o que só o mGBA ou só o nosso passa; `famtab.py` conta os passes por diretório. Foi assim que as fases de leitura do vídeo, o bloqueio das paletas, o atraso do STAT, o ciclo do HALT pelo timer e a pausa da troca de velocidade foram calibrados |
| `runsuite.py`, `anasuite*.py`, `runmealy.py`, `showrom.py`, `shot_*.c`, `trace_*.c`, `sram_mgba.c` | as baterias de ROMs de teste de terceiros (**não incluídas**: Gambatte e Mealybug Tearoom são GPLv2; baixe-as em `suites/`): dígito esperado no nome do arquivo, telas finais nos dois lados |

## `ds/` (contra o melonDS)

| Arquivos | O que compara |
| --- | --- |
| `dsgen.h`, `cpu_ds_*`, `cmpds2.py`, `cmpds.py`, `dsdet.py`, `cgprog.py`, `cls.py` | programas ARMv5 e ARMv4 aleatórios no ARM9 e no ARM7, com as instruções de CLZ, saturação, SMULxy e LDRD/STRD no ARM9; comparação por endereço (o melonDS às vezes executa duas instruções por chamada) |
| `dsswigen.h`, `swi_ds_*`, `cmpswi.py` | chamadas do BIOS (**sem valor como oráculo**: o BIOS livre do melonDS difere do real em divisão, raiz, `CpuFastSet`, CRC16 e descompressão de tamanho ímpar) |
| `io_ds_*`, `iocmp_ds.py` | leitura dos registradores de E/S do ARM9 e do ARM7 |
| `dsdmagen.h`, `dma_ds_*`, `cmpdma.py`, `showdma.py` | DMA do ARM9 e do ARM7 com configuração sorteada (fonte, destino, contagem, modo, repetição, tempo de início) |
| `boot_*` | a área de boot da memória principal (0x027FF800 a 0x027FFFFF) depois do boot direto |

Armadilhas aprendidas: o melonDS só implementa algumas leituras de registrador em 32 bits (o de 16 bits devolve 0); o ARM9 do DS tem a DTCM em 0x03000000 (um harness que lê pelo barramento da CPU não enxerga o que o DMA escreveu na WRAM
compartilhada: use o acesso de DMA); o melonDS trata o começo do código do ARM9 em 0x4000 a 0x7FFF da ROM como a área segura e a sobrescreve (ponha o código a partir de 0x8000); e `RunFrame` do melonDS termina no
fim da linha 262, não no começo do VBlank (por isso os executores do nosso motor que dependem de fase param depois do HBlank da linha 262).

**No Windows (MSYS2 MINGW64, refeito em 12/11/2026):** o mGBA liga com `-lm -lpthread -lws2_32 -lshlwapi -lz -lole32 -luuid -lshell32`; o nosso lado com `-lws2_32` e `-include pnport.h`; o `vb_ours` pede `-Wl,--wrap=gb_cpu_write -Wl,--wrap=time` (sem eles o `ld` reclama de `__real_gb_cpu_write`); com `MSYS2_ARG_CONV_EXCL='*'` os caminhos que vão ao `cc` têm de ser do Windows (`E:/...`). `DG_SANE=1` restringe o DMA do GBA a endereços plausíveis (sem ele só ~70% das sementes batem; com ele, 95,8%). O `hdcmp.py` quebra sem o `hdprint` compilado. Os executores que não terminam (`Halt`, `IntrWait`) não servem ao `swicmp.py`: rode só os números de `swigen.h` que voltam. Resultados em [conformidade-2026-11-11.md](../../conformidade-2026-11-11.md#ferramentas-de-cpu-refeitas-no-windows-12112026).

Também no Windows: o `rast_ours` (em `gba/`) pede `-Wl,--wrap=ppu_render_line`; o `hdt_ours` e o `vb_ours` pedem `-Wl,--wrap=gb_cpu_write -Wl,--wrap=time`; o `hdl_*` e o `it_*` comparam saídas de texto (`cmp` e `diff`; no `hdl` ignore a linha `LY 153`, que depende da instrução em que a amostra cai); no `vb_*` compare por vetor e não por posição (`0040`, `0048`, `0050`), e os marcadores `F` dependem da definição de quadro com o LCD apagado.
