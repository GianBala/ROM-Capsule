# Ferramentas da análise de referências (18/10/2026, ampliadas em 20/10/2026)

Em 20/10/2026 as ferramentas ganharam o teste diferencial **de som** (GBA, Game Boy e Color, DS), as famílias que isolam os defeitos das próprias referências e os resultados "depois" (conformidade-2026-10-20.md); os arquivos `*-antes.txt` guardam as medidas de 18/10.

Em 20/10/2026 (segunda revisão) a pasta ganhou os executores de captura de tela e de som, de BOX/POS/VEC_TEST, de tempo da linha e de efeito raster, de temporizadores e novas famílias de 2D e 3D (`run_all.sh`), e a subpasta [cpu/](cpu/README.md) com os diferenciais de CPU, ciclos, DMA, temporizadores, BIOS e E/S dos quatro sistemas.

Executores usados em ../analise-melonds-2026-10-18.md e ../analise-mgba-2026-10-18.md. **Não fazem parte do produto**: são diagnóstico.
A ideia é um **teste diferencial**: a mesma sequência de escritas nos registradores de vídeo vai para o emulador de referência e para o nosso motor (rodando uma ROM ociosa, que só gira
num laço), e as imagens são comparadas. Cada semente é um estado de vídeo diferente (modo, camadas, janelas, mistura, mosaico, sprites; no DS 3D, polígonos, texturas, luzes, névoa...).

## Layout e compilação

```
W/ref/           mgba/ (clone do mGBA) e build/ (cmake, ver ../revisao-fidelidade-2026-10-18/README.md)
W/melon_ref/     src/ (clone do melonDS) e build/ (cmake -DBUILD_QT_SDL=OFF ..., ninja core teakra)
```

```sh
MGBA=W/ref MELON=W/melon_ref ./build.sh      # compila os executores em ./bin e gera as ROMs ociosas (mk_idle.py)
./run_all.sh 60                              # 60 sementes por família; imprime a tabela de vídeo e de som (o resultado de referência está em resultados-fuzz.txt)
```

`build.sh` usa o código do projeto em `~/Documents/Code/ROM-Capsule` (`PN=` para outro caminho). Os executores do nosso motor são compilados **direto das fontes** de `systems/*/src`, então medem o que está no repositório.

## Como ler a saída

`iguais` conta as sementes em que menos de 0,1% dos pixels difere por mais de 8/255 em algum canal (o limiar `cmp.py` aceita outro: `cmp.py DIR SEMENTE0 N LIMIAR`; com 0 mede igualdade exata).
`média` e `pior` são a fração de pixels diferentes. As **famílias** são máscaras de bits que ligam recursos (ver os comentários de `run_all.sh` e os `enum` dos `*.h`); restringir as famílias é o que
isola a causa de uma diferença (por exemplo, sprites sem fundos, sem quebra de linha 2D, só 10 sprites para ficar abaixo do limite de ciclos).

## Arquivos

| Arquivo | O que é |
| --- | --- |
| `gba/ppufuzz.h`, `gba/fuzz_mgba.c`, `gba/fuzz_ours.c` | GBA: gerador de estados, executor do mGBA e do nosso motor (`PF_LAYERS=0xN` força as camadas de fundo) |
| `gb/gbfuzz.h`, `gb/fuzz_mgba_gb.c`, `gb/fuzz_ours_gb.c` | Game Boy e Color (modelo DMG ou CGB conforme a família) |
| `ds/dsfuzz2d.h`, `ds/dsfuzz3d.h`, `ds/fuzz_ds_mel.cpp`, `ds/fuzz_ds_ours.c` | DS: 2D do motor A e 3D (comandos de geometria); o executor do melonDS implementa a camada `Platform` mínima; com `-DDS2D_B` o mesmo gerador compila para o **motor B** (a tela de baixo; `build.sh` gera `fuzz_ds2db_*`, `run_all.sh` imprime as linhas `DS2DB`) |
| `robustez/fuzz_rom.py` | (11/11/2026) **fuzz de ROM**: abre cada jogo compilado sem janela com ROMs truncadas, de cabeçalho e corpo estragados, de outro sistema e com lixo, e confere que o programa nunca cai nem trava (Windows: código `0xC...`; Linux: sinal) |
| `gba/afuzz.h`, `gba/afuzz_mgba.c`, `gba/afuzz_ours.c` | GBA, **som**: estados de PSG e FIFOs (canais 1 a 4, FIFO A e B, volumes e mistura sorteados, sem envelope, estado fixo); cada semente grava 30 quadros de áudio dos dois lados |
| `gb/gafuzz.h`, `gb/gafuzz_mgba.c`, `gb/gafuzz_ours.c` | Game Boy e Color, **som**: um canal por vez em estado fixo (quadrada de 440 Hz, onda, ruído, envelope) |
| `ds/dsafuzz.h`, `ds/dsafuzz_mel.cpp`, `ds/dsafuzz_ours.c` | DS, **som**: canais de PCM8, PCM16, ADPCM, PSG e ruído com dados aleatórios em memória, e um seno de 512 Hz; o melonDS entrega 48000 Hz |
| `cmp_audio.py` | razão de RMS (nosso / referência) e correlação do espectro em bandas; a referência passa pelo passa-altas de 28 Hz do nosso motor |
| `gba/rastprog.h`, `gba/rast_*`, `gba/rast_all.sh` | (21/10/2026) GBA, **efeito raster**: o mesmo programa ARM dos dois lados escreve um registrador de vídeo X ciclos depois de cada mudança de VCOUNT; `rast_all.sh` varre X de 0 a 1200 (`RASPH_O=3` alinha a fase do laço; limiar 9 na mistura) |
| `gba/winv*`, `gba/bgen*` | (21/10/2026) GBA: 12 cenários da janela vertical (trinco) e 27 do fundo ligado no meio do quadro, medidos com o cache de linhas do mGBA derrotado (escrevendo `BG3HOFS`) |
| `gba/dmarast.h`, `gba/dmar_*` | (21/10/2026) GBA: raster por **DMA de HBlank**, 17 alvos |
| `cpu/gba/dmap*` | (22/10/2026) GBA: **preempção de DMA** (um DMA imediato longo no canal 3 enquanto um DMA de HBlank no canal 0 pede uma palavra por linha; 120 tamanhos) |
| `mk_divtime.py` | (22/10/2026) DS: ROM do ARM9 que mede a espera do divisor e da raiz (bit de ocupado) nos dois lados |
| `cpu/gb/gambatte/` | (22/10/2026) a bateria Gambatte (3.524 ROMs de aparelho real) em um minuto e a varredura de parâmetros contra ela e o Mooneye; ver [cpu/README.md](cpu/README.md) |
| `ds/cap2d.h`, `ds/dsfuzz2d.h` | (22/10/2026) também a **FIFO de exibição**: família `T_FIFO` (modo de exibição 3) e, na captura, `CAPFIFO`/`CAPDMA` (fonte B pela FIFO, escrita pelo ARM9 ou alimentada por DMA de modo 4) |
| `cpu/ds/dsasm.py`, `cpu/ds/tcpu_*`, `cpu/ds/tprog.py`, `cpu/ds/bus/` | (22/10/2026) a **temporização do barramento do DS** (`POKE_DS_TIMING=1`): diferencial de tempo por instrução contra o melonDS, montador de ARM, ROMs de DMA, SPI e cartucho, custo das chamadas do BIOS (`bios_cmp.py`) e a linha do tempo do boot (`e2e_boot.py`); ver [cpu/ds/bus/README.md](cpu/ds/bus/README.md) e [../temporizacao-do-ds.md](../temporizacao-do-ds.md) |
| `../validacao-de-jogo/ds/mdump_mel.cpp` (+ `mel_platform.inc`), `../validacao-de-jogo/pair_ds.py` | (18/11/2026) **jogo real contra o melonDS**: o executor roda a ROM com `--save`, `--clock`, `--press`, `--touch` e despeja telas (`--shot`), a lista de polígonos 3D (`--polys`) e, com `--cmp`, o **melhor quadro** dele (todos, numa janela de ±W) para cada captura nossa; o `pair_ds.py` roda os dois motores com o mesmo roteiro e imprime a tabela. Achou o G6 (personagens sumidos na geração 5; ver [../defeitos-conhecidos.md](../defeitos-conhecidos.md)). Para achar a causa de uma diferença: o mesmo executor com uma cópia do `GPU3D.cpp` do melonDS que registra cada comando de geometria (fora do repositório) e o mesmo registro no nosso motor, e comparar os dois fluxos num quadro estável |
| `ds/pcs_mel.cpp`, `ds/pcs_ours.c` | imprimem o `pc` do ARM9 e do ARM7 ao fim de cada quadro (diagnóstico de em que fase o jogo está) |
| `mooneye_mgba.c` | roda ROMs Mooneye no mGBA (modelo DMG ou CGB) e diz passou ou falhou pelos registradores (3, 5, 8, 13, 21 e 34 em `ld b,b`) |
| `mk_idle.py` | gera as ROMs ociosas (`idle.gba`, `idle_dmg.gb`, `idle_cgb.gb`, `idle.nds`) |
| `cmp.py` | compara as imagens `m_N.ppm` (referência) e `o_N.ppm` (nosso) |
| `resultados-fuzz.txt`, `resultados-mooneye.txt`, `resultados-blargg.txt` | resultados de 20/10/2026 (`*-antes.txt`: os de 18/10/2026) |

## Cuidados

- O executor do melonDS escreve no FIFO de geometria e **roda quadros no meio** para o FIFO de 256 entradas esvaziar (o CPU real esperaria); o nosso motor executa os comandos na hora.
- O viewport precisa ser definido (o gerador 3D já o faz): sem ele o melonDS não desenha nada.
- Quadriláteros côncavos no 3D: o gerador os evita por padrão; com `D3_CONCAVE=1` (`run_all.sh`, famílias `DS3DC`) eles entram e dão **0 diferenças** (22/10/2026). O mapa de BG cruzando os 64 KB da VRAM do GBA agora também é igual (família `F_CROSS`).
- Os tons do DMG diferem em 3 níveis (85/170 contra 82/173): as famílias do Game Boy usam o limiar 8. Red, Blue e Yellow saem **coloridos**: os executores que rodam o motor do Game Boy original contra o mGBA ligam `POKE_DMG_GRAY=1`.
- O limite de **256** `--shot` dos medidores `frames_*` e `vb_*` (e de apertos) estoura em silêncio se o script passar mais; use no máximo 256 e o relógio fixo (`__wrap_time` no nosso lado, `RTC_FIXED` no mGBA) para as execuções se repetirem. As famílias de mistura de cores do GBA também (5 bits contra 8).
- Som: o `cmp_audio.py` precisa do `numpy`; a referência do GBA é de 32768 Hz, a do Game Boy 131072 Hz e a do DS 48000 Hz; para um tom único o espectro em bandas não vale (vale a frequência dominante, impressa).
- Os testes Mooneye e Blargg vêm de `make test-roms` (pasta `build/gbc-tests/`).

## No Windows (MSYS2 MINGW64)

`build.sh` e os `cpu/*/build.sh` aceitam, sem mudar o padrão do Linux, estas variáveis: `MGBA_DEFS` (os `DEFINES` de `mgba/build/build.ninja`, sem `USE_PTHREADS`), `MGBA_LIBS="-lws2_32 -lole32 -lshlwapi -luuid -lshell32 -lwinmm"`, `MELON_LIBS="-lws2_32 -liphlpapi -lslirp -lzstd"`, `OURS_LIBS=-lws2_32` e `PN_TMPDIR=.` (pasta dos saves de trabalho; o `build.sh` gera o `pnport.h` com `PN_TMP` e `setenv`). O mGBA precisa de `-DLIBMGBA_ONLY=ON -DENABLE_DEBUGGERS=ON` e o `mref` dos **mesmos** defines da biblioteca. Os `cpu/*/build.sh` compilam no próprio diretório: rode-os numa **cópia**. Veja [conformidade-2026-11-11.md](../conformidade-2026-11-11.md#como-repetir-no-windows).
