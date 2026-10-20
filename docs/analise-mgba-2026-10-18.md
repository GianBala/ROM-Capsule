# Análise do mGBA: o que o nosso Game Boy, Color e GBA ainda não fazem como ele

Continuação de [analise-melonds-2026-10-18.md](analise-melonds-2026-10-18.md), agora para os três sistemas da família Game Boy, com o **mGBA** como referência. Como lá, esta análise **não altera o código**:
cataloga as diferenças, mede o que cada uma custa e propõe a ordem.

**Referência:** mGBA (repositório oficial, commit `9660a66`), núcleos GB e GBA compilados como biblioteca, sem janela, **sem BIOS** (a mesma inicialização direta que o nosso motor usa). Licença **MPL-2.0**
(copyleft por arquivo; ver o fim deste documento). É um emulador de terceiros, não o aparelho, mas é o que mais se aproxima dele nesta família: passa 57 dos 75 testes Mooneye em modo DMG e 55 em modo CGB.

## Estado em 20/10/2026

**Tudo o que tinha teste ou medida foi feito**: ver [conformidade-2026-10-20.md](conformidade-2026-10-20.md). O resto do documento descreve os motores **como estavam em 18/10**.

| Itens | Estado |
| --- | --- |
| GB-01 a GB-06 (STAT, timer, `EI`, ciclo de máquina, DMA de OAM, E/S não usada) | **feitos**: Mooneye de 25 para **60 de 75** nos dois motores (mGBA: 57 e 55), 0 lacunas |
| GB-07, GB-08 (APU, `mem_timing`, `oam_bug`) | **feitos**: as 58 ROMs de Blargg dão a mesma tela do mGBA no motor do Game Boy |
| GB-11 | **feito** (1,003 a 1,018 do nível do mGBA) |
| GB-09 | tons do DMG mantidos (85/170, como o `dmg-acid2`); **SGB e paleta de Color para jogos DMG: decisão de produto do usuário** |
| GB-10 | decisão do usuário (fora do escopo dos seis jogos) |
| GB-12 | as duas referências falham também (outro modelo de aparelho) |
| GBA-01 a GBA-07, GBA-09, GBA-11 | **feitos**; GBA-09 (dado de tile só nos 64 KB de baixo) e GBA-11 (som em 9 bits, 0,995 a 1,000) com 0 de diferença |
| GBA-08 | a diferença é **defeito do mGBA** (tile parcialmente coberto pela borda de uma janela); não replicado |
| GBA-10 | `SoundBias` já era um no-op como no mGBA; `SoundDriverGetJumpList` é impossível sem as rotinas do BIOS |
| GBA-12 | não feito (nenhum teste falha; cenas em ±5 quadros) |
| GBA-13 | compatível nos dois sentidos |

Defeitos do **próprio mGBA** que o teste diferencial achou e o nosso motor **não** copia: sprite com prioridade de fundo aparecendo atrás dele (GB e GBC), sprites que não são alvo da mistura escurecidos com a janela de OBJ ligada (GBA) e tile cortado pela borda de janela (GBA);
a lista com as famílias que as isolam está em [conformidade-2026-10-20.md](conformidade-2026-10-20.md#divergências-de-propósito).

## Resumo

- **Imagem do Game Boy e do Color: exata.** Fundo, rolagem e janela dão imagem **idêntica em 60 de 60** estados aleatórios nos dois motores; os sprites diferem em no máximo 0,23% dos pixels, em poucos estados.
  Cores do Color idênticas bit a bit; no Game Boy original os tons de cinza diferem do mGBA em até 3 níveis (escolha de projeto).
- **Temporização do Game Boy e do Color: é onde está a distância.** Dos 75 testes Mooneye, o mGBA passa 57 (DMG) e 55 (CGB); o nosso motor passa **25 e 25**. Há **32 (DMG) e 30 (CGB) testes que o mGBA passa e o nosso não**: temporização por ciclo de
  máquina das instruções, DMA de OAM, interrupções do STAT, o temporizador, `EI` e o som (17 das 26 ROMs de som de Blargg dão tela diferente da do mGBA).
- **GBA: fundos exatos, sprites e bitmap com lacunas.** Fundos de texto, afins e com mosaico idênticos em 60 de 60; janelas e mistura quase sempre. As divergências medidas são de borda (limite de ciclos de sprites, quebra de linha do
  mapeamento 2D, sprites de 256 cores no mapeamento 2D, modos bitmap com matriz afim e com sprites, o fundo como alvo de mistura) e **uma delas já vista pelo jogador (F1)**.
- **Som:** conteúdo igual (espectro 0,93 a 0,98), nível 10 dB mais baixo nos três ([F3](revisao-fidelidade-2026-10-18.md#f3-nível-do-som)).

## Método

| Evidência | O que é |
| --- | --- |
| **L** | lido no código do mGBA (arquivo e linha) e comparado com o nosso |
| **M** | medido: o mesmo estado de vídeo aplicado aos dois motores e as imagens comparadas, ou o mesmo teste de hardware rodado nos dois ([ferramentas](analise-referencias-2026-10-18/README.md)) |
| **I** | inferido |

Teste diferencial de vídeo: ROM ociosa e um gerador que escreve a mesma sequência de registradores, VRAM e OAM nos dois motores; a fração de pixels com diferença maior que 8/255 mede a distância.
Resultados completos em [analise-referencias-2026-10-18/resultados-fuzz.txt](analise-referencias-2026-10-18/resultados-fuzz.txt). 60 sementes por família:

| Sistema | Família | Sementes iguais | Média | Pior |
| --- | --- | --- | --- | --- |
| GB | fundo, rolagem e janela | 60 de 60 | 0,00% | 0,00% |
| GB | fundo + 10 sprites 8x8 / + 40 sprites | 60 / 54 de 60 | 0,00% / 0,05% | 0,07% / 0,23% |
| GBC | fundo, rolagem e janela | 60 de 60 | 0,00% | 0,00% |
| GBC | fundo + 10 sprites 8x16 / + 40 sprites | 60 / 58 de 60 | 0,00% / 0,02% | 0,07% / 0,18% |
| GBA | fundos de texto, afins, mosaico | 60 de 60 em cada | 0,00% | 0,00% |
| GBA | texto + janelas / + mistura | 57 / 58 de 60 | 0,02% / 0,11% | 0,64% / 6,23% |
| GBA | modo 3, matriz identidade | 60 de 60 | 0,00% | 0,00% |
| GBA | modo 3, matriz aleatória (G3) | 29 de 60 | 51,6% | 99,99% |
| GBA | modo 3 + 10 sprites (G1) | 5 de 60 | 5,02% | 16,45% |
| GBA | 10 sprites sem quebra 2D / com quebra 2D | 60 / 52 de 60 | 0,00% / 0,31% | 0,00% / 6,20% |
| GBA | 10 sprites de 256 cores, sem quebra 2D | 46 de 60 | 1,05% | 11,40% |
| GBA | 128 sprites (limite de ciclos) | 47 de 60 | 0,07% | 0,50% |

**Cenas de jogo** (mesmas entradas, ±6 quadros): Red, Blue, Yellow, Gold, Silver, Crystal, Ruby, Sapphire e Emerald dão imagem idêntica; FireRed e LeafGreen diferem em 34 de 62 pontos (F1).
**Saves**: os de Game Boy, Color e dos cinco jogos de GBA criados e abertos nos dois sentidos com o mGBA.

## Game Boy e Game Boy Color

Testes de hardware: [resultados-mooneye.txt](analise-referencias-2026-10-18/resultados-mooneye.txt) e [resultados-blargg.txt](analise-referencias-2026-10-18/resultados-blargg.txt).

| ID | P | O que o mGBA faz | O que o nosso faz | Efeito para o jogador | Evidência |
| --- | --- | --- | --- | --- | --- |
| GB-01 | P2 | interrupções do STAT e do LCD no ciclo certo: `intr_2_mode0`, `intr_2_mode3`, `intr_2_oam_ok`, `stat_lyc_onoff`, `vblank_stat_intr` passam | as cinco falham (a entrada no modo 3 não recalcula o STAT; ver C09) | efeitos de linha de varredura e jogos que dependem do HBlank por STAT | M |
| GB-02 | P2 | temporizador com borda de DIV, recarga de TIMA e janela de um ciclo: `tim00` a `tim11_div_trigger`, `tima_reload`, `tima_write_reloading`, `tma_write_reloading` passam | os sete falham (C11) | tempo de jogos que usam o temporizador | M |
| GB-03 | P2 | `EI` com atraso de uma instrução e `IE` na pilha: `ei_sequence`, `ie_push` passam | falham (C10) | interrupções em sequências raras | M |
| GB-04 | P3 | cada acesso à memória no ciclo de máquina certo: 15 testes de temporização de `call`, `jp`, `ret`, `rst`, `push`, `pop`, `ld hl,sp+e`, `add sp,e` passam | contamos ciclos por instrução, não por acesso; os 15 falham | nenhum visto nos jogos; é a exatidão de ciclo | M |
| GB-05 | P3 | DMA de OAM: `oam_dma_restart`, `oam_dma_timing`, `oam_dma/sources-GS` passam | as três falham | detalhe de DMA | M |
| GB-06 | P3 | bits não usados dos registradores de E/S: `unused_hwio-GS` passa (DMG) | falha | leitura de registradores | M |
| GB-07 | P2 | som exato nas bordas: disparo, varredura de frequência, `len ctr during power`, leitura e escrita da onda com o canal ligado, registradores depois de desligar | **17 das 26 ROMs de som de Blargg** (`dmg_sound`, `cgb_sound`) dão tela diferente da do mGBA | timbres e cortes de notas em casos de borda; 5 vezes menos do que em jogo comum | M |
| GB-08 | P3 | `mem_timing`, `mem_timing-2` e `oam_bug` com o resultado do aparelho | telas diferentes nas 8 ROMs de `mem_timing` e em 2 das 9 de `oam_bug` | só exatidão | M |
| GB-09 | P3 | DMG em tons `0, 82, 173, 255`; **jogos DMG no Color recebem paleta por jogo** (tabela de títulos), Yellow colorido; suporte a Super Game Boy (`overrides.c:756`) | cinza `0, 85, 170, 255` fixo nos dois motores; sem paleta de Color para jogos DMG e sem SGB | Red, Blue e Yellow em cinza (o Yellow é colorido no Color e no mGBA) | L, M |
| GB-10 | P3 | MBC1, 2, 3, 5, 6, 7, HuC1, HuC3, TAMA5 e outros (`gb/mbc/`) | Game Boy só MBC3 e MBC5; Color MBC1, 3 e 5 | nenhum para os seis jogos | L |
| GB-11 | P2 | saída de som com ganho maior (pico perto do fundo de escala) | pico de −11,6 dBFS contra −1,1 dBFS | som 10 dB mais baixo ([F3](revisao-fidelidade-2026-10-18.md#f3-nível-do-som)) | M |
| GB-12 | P3 | `boot_div`, `boot_hwio`, `serial/boot_sclk_align`, `oam_dma_start`, `lcdon_timing`, `rapid_toggle` passam só em alguns modelos | falham | nenhum: as duas referências falham também (outro modelo de aparelho) | M |

**Conforme (medido):** PPU em modo DMG e CGB (fundo, rolagem, janela, sprites 8x8 e 8x16, 10 por linha e prioridade); `cpu_instrs` (12 ROMs), `instr_timing`, `halt_bug` e `interrupt_time` de Blargg com tela idêntica; cores do Color idênticas bit a bit.
Os sprites diferem em no máximo 0,23% dos pixels em 6 de 60 estados (DMG) e 2 de 60 (CGB); a causa não foi investigada.

## Game Boy Advance

| ID | P | O que o mGBA faz | O que o nosso faz | Efeito para o jogador | Evidência |
| --- | --- | --- | --- | --- | --- |
| GBA-01 | P1 | matrizes de BG2 e BG3 em 0x100 depois da inicialização (`PA`, `PD`) | começam em 0 (`bus.c:435`, `bios.c:208`) | Oak e Pokémon da introdução do FireRed e LeafGreen não aparecem ([F1](revisao-fidelidade-2026-10-18.md#f1-matrizes-de-fundo-afim-do-gba-começam-em-zero)) | L, M |
| GBA-02 | P2 | os **modos bitmap 3, 4 e 5 aplicam a matriz e o ponto de referência de BG2** (`software-bg.c:107-228`) | ignoram (G3; `ppu.c:79-91`) | imagens bitmap giradas ou escaladas; 31 de 60 estados diferem (até 100%); com matriz identidade a imagem é idêntica | L, M |
| GBA-03 | P2 | sprites com tile 512 ou mais aparecem nos modos bitmap: os de tile abaixo de 512 são pulados (`software-obj.c:173`) | a base da VRAM de OBJ muda e o índice completo é somado (G1; `ppu.c:97`) | sprites sobre fundo bitmap; 55 de 60 estados diferem (até 16%) | L, M |
| GBA-04 | P3 | no mapeamento **2D** a coluna do tile **dá a volta nos 32** tiles da linha (`maskLo`, `software-obj.c:171`) | soma sem quebra (`ppu.c:133`) | sprite posto perto da borda direita da página lê tiles da linha errada; 8 de 60 estados (até 6,2%) | L, M |
| GBA-05 | P3 | em 256 cores e mapeamento 2D o **bit 0 do tile é ignorado** (`software-obj.c:169`) | usa o tile como veio | sprites de 256 cores com tile ímpar; 14 de 60 estados com 256 cores diferem (até 11,4%); a causa é a provável, a correção não foi testada | L, M |
| GBA-06 | P3 | **limite de ciclos de sprites por linha**: 1.210 (954 com HBlank livre), custo por largura e dobro nos afins, 2 por sprite desligado (`video-software.c:623`, `:1035-1064`) | sem limite | em linhas com muitos sprites o mGBA corta os últimos; 13 de 60 estados com 128 sprites (até 0,5%); jogos reais raramente passam do limite | L, M |
| GBA-07 | P3 | o **pano de fundo como primeiro e segundo alvo** da mistura alfa não mistura consigo mesmo (`video-software.c:937-965`) | mistura, clareando o fundo | tela de fundo liso mais clara; 2 de 60 estados (até 6,2%; até 97% com janelas e todos os alvos ligados) | L, M |
| GBA-08 | P3 | janelas: bordas e `x1 > x2` como o aparelho | 3 de 60 estados diferem (até 0,64%) | detalhe de borda, causa não investigada | M |
| GBA-09 | P3 | mapa de BG de texto que cruza os 64 KB da VRAM lê da VRAM de OBJ | difere | nenhum jogo põe mapa ali | M |
| GBA-10 | P3 | `SoundBias` (0x19) e `SoundDriverGetJumpList` (0x2A) no BIOS HLE (`bios.c`) | tratamos de 0x00 a 0x18 e 0x1F | nenhum visto (os jogos de Pokémon usam o motor de som próprio) | L |
| GBA-11 | P2 | saída de som com ganho 3 vezes maior (`audio.c`: `* 3 >> 4` por amostra) | 0,30 do nível do mGBA | som 10 dB mais baixo ([F3](revisao-fidelidade-2026-10-18.md#f3-nível-do-som)); envelope 0,986 e espectro 0,983 | L, M |
| GBA-12 | P3 | prefetch, estados de espera, DMA e barramento aberto com tempo | contagem simplificada (`bus.c`); itens C07, C08 | nenhum visto: 6.200 quadros do FireRed ficam em ±6 quadros do mGBA | M |
| GBA-13 | P3 | save de Flash e SRAM; Ruby, Sapphire e Emerald acrescentam 16 bytes de relógio ao `.sav` | sem o rodapé; carregamos os dois | compatível nos dois sentidos | M |

**Conforme (medido):** fundos de texto, afins e com mosaico (60 de 60); janelas e mistura em 57 e 58 de 60; sprites normais e afins, tabela de formas e prioridade, sem quebra 2D (60 de 60); modos bitmap com matriz identidade;
cenas dos cinco jogos. As suítes de terceiros de ARM, Thumb, memória, BIOS e save passam (ver [testes-e-verificacao.md](testes-e-verificacao.md)).

## Como ficar igual

1. **Primeiro o que o jogador vê:** GBA-01 (F1, patch pronto); depois GBA-02 e GBA-03 (modos bitmap), que são de poucas linhas cada e têm teste diferencial pronto (famílias de modo 3).
2. **Sprites do GBA** (GBA-04, GBA-05, GBA-06, GBA-07): correções de uma linha cada, mais o limite de ciclos; todas com família de teste (de 60 para 60 iguais).
3. **Temporização do Game Boy e do Color** (GB-01 a GB-05): é a obra grande. Os testes Mooneye pedem um **núcleo que avance temporizador, PPU e DMA a cada acesso à memória** (ciclo de máquina), não a cada instrução.
   Meta objetiva: passar os mesmos 57 (DMG) e 55 (CGB) que o mGBA passa. As interrupções do STAT (GB-01), o temporizador (GB-02) e o `EI` (GB-03) já estão catalogados como C09, C11 e C10 e são os de maior retorno.
4. **Som** (GB-07, GBA-11, GB-11): bordas do APU e ganho; as ROMs de Blargg e o espectro contra o mGBA servem de critério.
5. **Decisões de produto** (GB-09): cores para Red, Blue e Yellow no Color.
6. **Critério de aceitação:** `run_all.sh` com 0 pixels de diferença nas famílias corrigidas, os Mooneye que o mGBA passa, as 60 capturas de referência e os testes do motor.

**Licença:** o mGBA é **MPL-2.0**: copiar arquivos dele obriga a manter **esses arquivos** sob a MPL (e a publicar as modificações neles), mas não contamina o restante do projeto. Reescrever a partir da especificação e usar o mGBA como oráculo evita a questão.
O projeto não tem arquivo de licença hoje; vale decidir isso junto com o que foi dito sobre o melonDS (GPL-3.0) em [analise-melonds-2026-10-18.md](analise-melonds-2026-10-18.md#como-ficar-igual).

## Fora do alcance

Não foram comparados: HDMA e troca de velocidade do Color (sem teste de hardware disponível), a serial e o cabo link entre emuladores, o infravermelho, as sub-rotinas de temporização do GBA (prefetch, DMA, barramento) além do que as cenas de jogo
cobrem, o Super Game Boy, os cartuchos fora dos seis jogos e o áudio ouvido por uma pessoa.
O Blargg foi medido pela tela final (o resultado aparece em texto), no motor do Color; o motor do Game Boy original recusa essas ROMs (MBC1 e sem MBC) e ficou de fora.
