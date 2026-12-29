# Game Boy Advance (FireRed, LeafGreen, Ruby, Sapphire e Emerald)

O motor do GBA está em `systems/gba/src/`. É um motor novo, escrito do zero: o GBA usa uma CPU ARM7TDMI de 32 bits, não a SM83 do Game Boy,
então nenhum arquivo do motor do Game Boy serve. Só o frontend comum (configurações, menu, relógio do menu, link, controles) é reaproveitado.

## Os jogos

| Jogo | Código | Versão | Save | Relógio | Dados em `~/.local/share/` |
| --- | --- | --- | --- | --- | --- |
| Pokémon FireRed | BPRE | 1.0 | Flash 128 KiB | não | `pokefirered-native/` |
| Pokémon LeafGreen | BPGE | 1.0 | Flash 128 KiB | não | `pokeleafgreen-native/` |
| Pokémon Ruby | AXVE | 1.2 (rev. 2) | Flash 128 KiB | sim | `pokeruby-native/` |
| Pokémon Sapphire | AXPE | 1.2 (rev. 2) | Flash 128 KiB | sim | `pokesapphire-native/` |
| Pokémon Emerald | BPEE | 1.0 | Flash 128 KiB | sim | `pokeemerald-native/` |

Todas as ROMs têm 16 MiB e a mesma biblioteca de save (`FLASH1M_V103`). Janela padrão de 4x (960x640), mínimo de 320x312.

## O que é emulado

Sem BIOS oficial: a BIOS é substituída por código (HLE), então não há arquivo de BIOS para fornecer.

| Módulo | O que faz |
| --- | --- |
| `gba.h` | estado único `GBA`, enums e as APIs entre os módulos |
| `cpu.c` | ARM7TDMI com ARM e Thumb, modos com registradores sombreados, exceções e IRQ (entrada em 2 ciclos); **custo por ciclo** de cada instrução (`1 + S` da busca mais os extras de cada formato), o modelo da pré-busca da ROM e o estol da CPU na VRAM durante o desenho |
| `bus.c` | mapa de memória, E/S byte a byte, DMA de 4 canais (inclusive som; leitura com o último dado, barramento aberto do DMA), temporizadores com cascata (prescaler na fase do relógio da máquina, leitura com 2 ciclos de atraso), as tabelas de espera N e S por região atualizadas pelo `WAITCNT`, o HBlank no ciclo 1008, o barramento sem nada (open bus), carga da ROM, trava e gravação atômica do save, `gba_run_frame` |
| `bios.c` | BIOS HLE: SWI 0x00–0x18 e 0x1F (SoftReset, RegisterRamReset, Halt/Stop, IntrWait e VBlankIntrWait, Div, DivArm, Sqrt, ArcTan, ArcTan2, CpuSet, CpuFastSet, GetBiosChecksum, BgAffineSet, ObjAffineSet, BitUnPack, LZ77 para WRAM e VRAM, HuffUnComp, RLUnComp, filtros de diferença, MidiKey2Freq), stub de IRQ e os valores que a BIOS devolve quando lida de fora; **o custo de cada chamada** (entrada e saída mais o de cada laço) e a descompressão em fluxo como a BIOS; o custo das chamadas de 1.024 ciclos ou mais corre **depois** da instrução, em fatias de 32 ciclos e com as interrupções liberadas (a BIOS de verdade as deixa entrar no meio; sem isso o cabo ficava um quadro parado e o jogo mostrava "Link error", N5-23); uma chamada longa feita dentro de uma interrupção que cortou outra entra numa pilha, e as duas continuam em fatias (N5-25) |
| `save.c` | detecta o tipo de save pela assinatura da biblioteca na ROM (`FLASH1M_V`, `FLASH512_V`, `FLASH_V`, `SRAM_V`, `EEPROM_V`) e implementa SRAM e Flash de 64 e 128 KiB com a máquina de estados real (IDs, programar, apagar setor ou chip, troca de banco); EEPROM não |
| `ppu.c` | modos 0 a 5, fundos de texto e afins (o dado de tile só dos 64 KB de baixo da VRAM; o mapa da VRAM inteira), fundos de bitmap com matriz, ponto de referência e mosaico, sprites normais e afins com o orçamento de ciclos da linha, o mapeamento 1D e 2D e a janela de OBJ, janelas WIN0/WIN1, alpha, brilho, mosaico e prioridades; **idêntico ao mGBA** (0 pixels de diferença) nas famílias do teste diferencial, salvo defeitos dele (ver ../conformidade-2026-10-20.md) |
| `apu.c` | 4 canais PSG e 2 FIFOs alimentadas por DMA e temporizador; mistura em unidades de 9 bits como o aparelho (soma presa em torno do SOUNDBIAS, 48 por unidade) e dona do SOUNDBIAS e do `RegisterRamReset` do som; saída em 44100 Hz; nível igual ao do mGBA (razão de RMS de 0,995 a 1,000) |
| `rtc.c` | relógio S-3511A pela porta GPIO do cartucho (só Ruby, Sapphire e Emerald) e o alinhamento com o horário do console (ver [../data-e-hora.md](../data-e-hora.md)) |
| `serial.c` | modo multijogador do SIO para a conexão entre janelas (ver [../conexao-entre-janelas.md](../conexao-entre-janelas.md)) |
| `machine.h`, `machine_hooks.h` | tabela de botões (com L e R) e ganchos do frontend |

**Save.** A Flash de 128 KiB responde com os IDs do chip (Sanyo, 128 KiB; Macronix, 64 KiB), aceita programar byte, apagar setor e chip e trocar de
banco. O arquivo `.sav` tem 131072 bytes nos cinco jogos. O motor grava no disco quando o save "assenta" (cerca de 1 s depois da última escrita,
porque a Flash é escrita aos poucos), ao abrir o menu e ao sair.

**Relógio.** FireRed e LeafGreen não leem a hora; no menu, "Data e hora" aparece como "(sem relógio)". Ruby, Sapphire e Emerald usam o relógio
virtual (o do PC ou um horário específico), com o deslocamento do save alinhado ([../data-e-hora.md](../data-e-hora.md)).

## Teclado e controle

Z = A, X = B, A = L, S = R, Enter = Start, Backspace = Select, Tab = turbo, Esc = menu. No controle: botão da direita = A, de baixo = B, LB e
RB = L e R, Back = Select, gatilho direito = turbo.

## Testes

| Teste | O que cobre | Checagens |
| --- | --- | --- |
| `input_test` | controle virtual do SDL, remapeamento, menu, turbo, volume, L e R, KEYINPUT e KEYCNT, configurações, perfil, relógio | 234 |
| `engine_test` | memória, SRAM e Flash, DMA (inclusive FIFO e o barramento aberto), temporizadores, BIOS (inclusive o custo de cada chamada), CPU (salto Thumb para trás, `MSR`, o tempo das instruções e o estol da VRAM, com valores medidos no mGBA), o barramento sem nada, os registradores de E/S, PPU, APU (mistura de 9 bits, volume do PSG, preso em 9 bits, RegisterRamReset), RTC e seu alinhamento, save, uma chamada longa da BIOS com interrupção no meio | 359 |
| `link_test` (comum) | camada da conexão | 36 |
| `make test-roms` (`gba_roms`) | 9 ROMs de [jsmolka/gba-tests](https://github.com/jsmolka/gba-tests) (MIT), baixadas por `systems/gba/scripts/fetch-gba-tests.sh` com SHA-256 fixo: arm, thumb, memory, bios, save none, sram, flash64, flash128 e unsafe | todas passam (`r12 == 0`, pc estável, tela escrita) |

Total de `make test SYS=gba`: 588 verificações. Mutação: 73 defeitos plantados, todos pegos (depois de acrescentar testes para as lacunas que
apareceram e mutações para o código novo do som e do vídeo; a terceira revisão, de 21/10/2026, acrescentou 20: a recarga do ponto de referência por eixo, a janela vertical e o fundo ligado no meio do quadro).

## Critérios usados para criar este motor

- **Motor novo e sem BIOS oficial**: HLE da BIOS cobrindo as chamadas que os jogos usam, medidas por ROMs de teste e pelos próprios jogos.
- **Provar com terceiros**: as 9 ROMs do jsmolka cobrem CPU, memória, BIOS e os tipos de save.
- **Save como o cartucho**: a Flash com a máquina de estados real, porque a biblioteca do jogo confere os IDs do chip.
- **Relógio configurável por leitura do código do jogo**, sem tabela de endereços, para valer para Ruby, Sapphire e Emerald.
- **O motor não depende do SDL** e roda nos testes sem janela.
- **Verificar em jogo real o que dá**: batalha, HBlank, clima e sprites afins só foram vistos em jogo real no FireRed.

## Verificado em jogo

- **FireRed:** boot, logo da Game Freak, batalha de abertura, título, tela de controles, fala do Oak, quarto, cozinha, Pallet Town, cena do Oak no
  capim, laboratório, escolha do Bulbasaur, tela de apelido e batalha contra o rival com Tackle e barra de HP descendo. O save em Flash gerou 131072
  bytes e CONTINUE carregou o jogo ao reabrir. No AppImage em janela real: 59,75 quadros por segundo.
- **LeafGreen:** título, Oak e batalha de abertura; 59,81 quadros por segundo.
- **Ruby:** sem o RTC aparecia "clock-based events will no longer occur"; com o RTC vai direto à introdução do Birch e ao nome; 59,83
  quadros por segundo; relógio alinhado com o PC; troca real Ruby↔Ruby; jogado até o Centro Pokémon de Oldale nos testes de troca.
- **Sapphire e Emerald:** chegam à introdução do Birch e à tela de nome; 59,84 e 59,99 quadros por segundo.
- Em todos os AppImages: a ROM embutida tem o mesmo SHA-1 da original, o `.DirIcon` é idêntico ao ícone, rodam de outra pasta e cada jogo grava na
  sua pasta de dados.

## Defeitos que o motor teve (lista de conferência para o próximo jogo)

| Sintoma | Causa e correção |
| --- | --- |
| `cmp` com Rd = r15 e S desviava errado | copiar SPSR para CPSR nesse caso |
| save em SRAM/Flash gravava no lugar errado | escrita de 16 ou 32 bits no cartucho grava o byte exato, com o valor deslocado |
| teste de BIOS falhava | a BIOS lida de fora devolve a última instrução buscada (0xE129F000 após o boot, 0xE3A02004 após SWI, 0xE25EF004 em IRQ, 0xE55EC002 depois dela) |
| IRQ de teclas disparava sozinha | avaliar KEYCNT só quando o byte alto (0x133) é escrito, não por meia-palavra |
| som estourava ou distorcia | acumulador de amostras em `int64`; `apu_step` em fatias de 64 ciclos |
| não compilava com `-std=c11` | `M_PI` e `strdup` não existem em C11 estrito (usar constante e `SDL_strdup`); `rtc.c` pede `_POSIX_C_SOURCE 200809L` |

## Limitações

- Batalha, HBlank, clima e sprites afins só foram vistos em jogo real no FireRed; nos outros quatro, apenas as introduções.
- O som foi medido contra o mGBA (razão de RMS de 0,995 a 1,000 em PSG e PCM; FireRed 1,00 e Emerald 1,01 em 40 s de jogo), não ouvido. O ruído (canal 4) começa em tudo 1 como o aparelho, e o mGBA 15 passos à frente: só se vê em ruído muito lento.
- Nenhum controle físico foi testado; a aparência do ícone na barra e na pasta não foi vista.
- Sem EEPROM (nenhum dos cinco jogos a usa), sem sensor solar; a temporização é por ciclo como a do mGBA (esperas por região, pré-busca, DMA, temporizadores e estol da VRAM: ver conformidade), o DMA preempta como o do mGBA (medido em 22/10/2026: 107 de 120 tamanhos iguais, 13 com uma transferência de diferença no limite da linha); sem suíte de temporização de terceiros; sem `SoundDriverGetJumpList` (precisa das rotinas do BIOS).
- Ruby, Sapphire e Emerald usam a hora do computador; escritas no RTC são ignoradas, exceto o registrador de status.
- O alinhamento do relógio em Sapphire e Emerald foi verificado só pela varredura da ROM e por testes sintéticos.
- Os cinco jogos usam o mesmo ponto de encontro do link (`gba3`), mas só Ruby↔Ruby foi trocado de verdade.

- **Defeitos reproduzidos em revisão independente (18/10/2026), ainda abertos:** ponteiro do relógio que dá a volta na soma (C01), BitUnPack e Huffman que travam (C03), save de tamanho inesperado sobrescrito (C05), SoftReset que sempre volta à ROM (C07), RegisterRamReset sem SIO, DMA e timers (C08; o som e o vídeo já reiniciam), overflow assinado no `Div` (C14), ordem de sprites (G2, contestado), além de R2, R3, C16 e C17. Detalhes e prioridade em [../defeitos-conhecidos.md](../defeitos-conhecidos.md). Corrigidos em 20/10/2026: o salto Thumb para trás (C02), o contador de onda (C13), os sprites com tile ≥ 512 nos modos bitmap (G1) e os bitmaps sem transformação afim (G3).
