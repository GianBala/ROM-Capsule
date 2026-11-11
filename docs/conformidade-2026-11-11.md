# Quinta revisão de conformidade, no Windows (6 a 11/11/2026)

Pedido do usuário: uma revisão **independente e adversarial** dos quatro motores (Game Boy, Color, GBA e DS; o 3DS ficou de fora), que tentasse provar que eles **não** são fiéis às referências, e depois: "faça os testes considerando ambiente Windows". Foi seguido o [guia da revisão](guia-revisao-de-conformidade.md) e a linha de base foi **refeita** (nenhum número dos documentos antigos foi tomado como verdade).

Três categorias, nunca misturadas: **MEDIDO** (os dois lados rodaram, com número), **DERIVADO DO CÓDIGO** (lido, não executado) e **NÃO VERIFICADO**. "100%" só vale onde a medida deu 0 de diferença.

## Resumo

- **A linha de base se reproduz no Windows.** O teste diferencial sintético (`run_all.sh 60`: vídeo de GBA, GB, Color e DS 2D/3D, captura, efeito raster, som, temporizadores) deu **123 das 124 linhas idênticas** ao `resultados-fuzz.txt` gerado no Linux. A que difere (`DS3DC`, sombras com quadriláteros côncavos) é **artefato do oráculo**: o melonDS compilado com o GCC 15 do MinGW difere do compilado com o g++ 13 do Linux nas mesmas 19 sementes, e contra o nosso motor o Linux dá 0 de 60.
- **Nenhum defeito P1 nem P2 de emulação foi achado.** O único defeito de motor (P3): o Color começava os registradores HDMA1 a HDMA4 em zero e o mGBA em `0xFF` (corrigido, N5-07).
- **O que a revisão achou de verdade foi em quem verifica**: a suíte (`make test`) **não compilava no Windows**; cinco mutantes estavam **recusados em silêncio** desde o refactor de 3/11 (as áreas de toque, janela mínima e renderizador não tinham mutação válida); dois mutantes escapavam quando o teste de "pasta sem permissão" era pulado no Windows; os `build.sh` do teste diferencial estavam defasados mesmo no Linux. Tudo corrigido, com testes e mutantes.
- **Cenas de jogo** (as 6 ROMs presentes: Red, Yellow, FireRed, HeartGold, Platinum e White 2) deram **0,00% de pixels diferentes** contra o mGBA e o melonDS, e as capturas deram **18 de 18 hashes iguais** a `docs/referencia` (gerados no Linux).
- **Só 6 dos 20 jogos puderam ser exercitados**: as outras 14 ROMs não existem nesta máquina. Tudo que depende delas está em "não verificado".

## Ambiente (o que foi preciso, e por quê)

O guia assume Linux. No Windows 11 foi usado o MSYS2 (shell MINGW64 para compilar, CLANG64 para os sanitizadores). Instalado com `pacman`: `cmake`, `ninja`, `pkgconf`, `zstd`, `libslirp`, `diffutils`, `python-numpy`, `python-pillow`, `clang` e `compiler-rt` (nada disso fica no repositório). A SDL2 para MinGW é a do próprio projeto (`build/tools/sdl2-mingw`), passada ao `make` por `SDL=`.

| Referência | Commit | Como foi compilada no Windows |
| --- | --- | --- |
| mGBA | `9660a668` (o do guia) | `cmake` com as opções do guia mais `-DLIBMGBA_ONLY=ON -DENABLE_DEBUGGERS=ON`; o `mref` com os **mesmos** `DEFINES` do `build.ninja` (sem `USE_PTHREADS`) |
| melonDS | `906e9ebb` (o do guia) | `ninja core teakra`; o `mref_ds` com `-lws2_32 -liphlpapi -lslirp -lzstd` |

Uma armadilha própria desta rodada: a primeira `libmgba` saiu **sem** `ENABLE_DEBUGGERS` e o `mref` foi compilado com ele (layout de `struct mCore` diferente). As cenas "batiam" por sorte de deslocamentos; o oráculo foi recompilado com os defines idênticos antes de qualquer número valer.

Sem sanitizadores no `gcc` do MinGW; o ASan do Windows (clang) **não detecta vazamentos**. O WSL só foi usado para o que é do Linux por natureza (o ramo POSIX do `link.c`) e para separar "defeito do motor" de "artefato do oráculo".

## Tabela área × sistema

Legenda: **igual** = medido, 0 de diferença (ou idêntico à baseline registrada); **±** = diferença medida e explicada; **não** = não verificado.

| Área | GB e Color (mGBA) | GBA (mGBA) | DS (melonDS) |
| --- | --- | --- | --- |
| A. Vídeo, estado aleatório (60 sementes por família) | igual (as famílias com defeito do mGBA saem como na baseline) | igual | igual; **±** `DS3DC` sombras côncavos (oráculo, N5-08) |
| A. Vídeo, cenas de jogo (±120 GB, ±150 GBA e DS) | Red, Yellow: 0,00% | FireRed: 0,00% | HeartGold, Platinum, White 2: 0,00% |
| A. Efeito raster, janelas, DMA de HBlank | **não** refeito (os medidores de HDMA por linha e de interrupções, `cpu/gb/hdl*`, `vb_*`, `it_*`, compilam mas não foram rodados) | **não** refeito (`gba/rast_*`, `dmar*` e `winv*` não fazem parte do `run_all.sh`) | igual (linhas `DSRAS` e `DSTIM` do `run_all.sh`) |
| B. Som (razão de RMS e espectro) | igual à baseline | igual à baseline | igual à baseline (captura de som bit a bit: 6 famílias iguais) |
| B. Estalos, DC, clipping, latência, ouvido | **não** | **não** | **não** |
| C. Salvar (gravação atômica, `.orig`, trava, pasta sem escrita) | igual (testes de unidade) e `.exe` real | igual (testes de unidade) | igual (testes de unidade) |
| C. Compatibilidade de save com a referência, salvar no jogo, RTC | **não** (sem Gold, Silver, Crystal) | **não** | **não** |
| D. CPU (registradores, memória e ciclos) | DMG igual (2.000); Color 1.999 de 2.000 e 5.994 de 6.000 (ver N5-07 a N5-11) | igual (3.000 ARM e 3.000 Thumb; só registradores) | ARM9 igual (2.000 ARM, 2.000 Thumb); ARM7 Thumb igual; ARM7 ARM 1.985 de 2.000 (**±**, N5-13) |
| D. DMA, temporizadores, E/S, BIOS (ferramentas de `cpu/`) | **não** refeito | **não** refeito | **não** refeito (o BIOS do melonDS não é oráculo) |
| D. ROMs de terceiros (`make test-roms`) | igual: 72/72 (GB), 95/95 (Color); Gambatte e Mealybug **não** (as ROMs não estão aqui) | igual: 9/9 | igual: 23/23 |
| E. Hardware usado por cada um dos 20 jogos | **não** | **não** | **não** |
| F. Teclas, menu, layout, filtros, ritmo (sem janela) | igual (307 + 145 verificações) | igual (286 + 145) | igual (331 + 170) |
| F. Conexão entre janelas | igual (`link_test`); troca de Pokémon **não** | igual (`link_test`); troca **não** | não se aplica |
| F. Janela de verdade, e2e, controle físico | **não** | **não** | **não** |
| G. ASan e UBSan | igual: `engine_test` e 2 jogos × 2 sessões, 0 relatórios | igual: `engine_test` e FireRed × 2 | igual: `engine_test` e 3 jogos × 2 |
| G. ROMs truncadas, corrompidas, de tipo errado | igual: 140 variantes, 0 quedas | igual: 70, 0 quedas | igual: 84, 0 quedas |
| G. Compilação sem avisos, mutação | igual (ver abaixo) | igual | igual |
| H. AppImage e `.exe` dos 20 jogos | **não** | **não** | **não** |

## Números finais

Medidos em 6 e 11/11/2026, no Windows 11 (MSYS2, `gcc` 15.1; sanitizadores com `clang` 20.1.7):

| Verificação | Resultado |
| --- | --- |
| `make test` (soma de `ok:`) | GB **611**, Color **722**, GBA **816**, DS **1.049**; 0 falhas. Cada um dos três primeiros diz "ignorado" numa verificação que só existe no Linux (a pasta `XDG_RUNTIME_DIR` com modo 0700) |
| mesmas suítes no Linux (WSL) | `input_test` 307/307/286/331, `frontend_test` 145/145/145/170, `engine_test` 124/235/350/548, `link_test` 36/36/36 (os do Windows são iguais, menos o `link_test`: 35, ver N5-01) |
| `make test-roms` | GB 72/72, Color 95/95, GBA 9/9, DS 23/23 (o do DS leva 3 min 49 s) |
| compilação dos 20 jogos com `-Wall -Wextra` | **0 avisos** |
| `make capturas` (só os 6 jogos com ROM) | **18 de 18 IGUAIS** a `docs/referencia`; uma base adulterada é recusada |
| `run_all.sh 60` | 123 de 124 linhas idênticas à baseline; a restante é o oráculo (N5-08) |
| fuzz de CPU | GBA 3.000 + 3.000; DMG 2.000; Color 2.000 + 6.000 (7 diferenças, todas classificadas abaixo); DS ARM9 2.000 + 2.000; ARM7 2.000 + 2.000 (15 diferenças, ver N5-13) |
| mutação | executada nos 4 sistemas em paralelo (`MUT_SHARD`): GB 113, Color 130, GBA 145 e DS 222 mutantes avaliados; **todos pegos por teste** depois de corrigir 5 recusados e de rodar `link-pasta-modo` no Linux; 1 por tempo esgotado (`bios-bitunpack-zero` do DS, como antes); mais o `hdma-repouso`, novo |
| ASan + UBSan (clang, sem vazamentos) | `engine_test` dos 4 sistemas: **0 relatórios**; Red, Yellow, FireRed, HeartGold, Platinum e White 2, cada um com o roteiro das capturas (1.400 quadros) e com uma sessão de entradas aleatórias (6.000 quadros no Game Boy, 4.000 no GBA, 2.500 no DS; 250 a 900 teclas, semente fixa): **0 relatórios** |
| fuzz de ROM | 294 variantes (cortes de 0 byte a tamanho−1, cabeçalho e corpo estragados, ROM de outro sistema, zeros, lixo, texto): rodou 193, recusada 101, **0 quedas, 0 travamentos** |
| duas instâncias com o mesmo save (`.exe` real) | a segunda é recusada com a mensagem e `rc=1`; depois de matar a primeira à força o save reabre (`rc=0`) |
| `make docs-check` | 0 problemas |

Não foi medido nesta rodada: sementes acima das 60 por família (a baseline antiga já tem 300), `make fuzz-clock` (precisa do binário sanitizado do relógio; o `clang` agora o compila, mas não foi rodado), vazamentos (o ASan do Windows não os detecta; a rodada de 27/10, no Linux, os mediu: 0).

## Achados

Severidade: P1 corrompe save, trava ou gráfico visível; P2 perceptível em condição específica; P3 sutil ou raro. **Nenhum P1 e nenhum P2.**

| ID | P | Sistema e jogos | Área | Evidência (reproduzível) | Causa | Correção, teste e mutante | Commit |
| --- | --- | --- | --- | --- | --- | --- | --- |
| N5-01 | P3 | todos (infraestrutura) | testes no Windows | `make test SYS=gb` no MinGW: `SDL.h`, `sys/socket.h`, `setenv` não existem; `engine_test`, `input_test` e `link_test` não compilam | os testes usavam `/tmp`, `socketpair`, `setenv`, `mkdir` de 2 argumentos, `chmod`, `S_ISSOCK`; o `link.c` precisava de `-lws2_32`; o guia já dizia "a suíte nunca rodou no Windows" | `common/tests/testcompat.h` (PN_TMP, `socketpair` AF_UNIX como o `link.c`, `setenv`, `memmem`...); `-lws2_32` no Makefile. A mensagem truncada do `link_test` vira "espera o resto" no fluxo (`SOCK_STREAM`) e cai quando o lixo completa a mensagem; a pasta XDG (modo 0700) é Linux por natureza e diz "ignorado". No Linux nada mudou (124/234/350/548 e 36 como antes) | `e9c8a0a`, `51afdc6` |
| N5-02 | P3 | GB, Color e GBA (11 jogos) | build no Windows | `make GAME=Red build` no MinGW: `undefined reference to ioctlsocket`, `WSAPoll` | a regra que compila o jogo não passava `-lws2_32` (só o alvo `build-win` passava) | `$(WINLIBS)` na regra; os 20 jogos compilam com 0 avisos | `b1f7b22` |
| N5-03 | P3 | todos | `capturas.sh` no Windows | rodar o script: nenhuma imagem gravada (`--shot 400:/c/...` não é convertido); `diff` ausente; `sha256sum` marca ` *` | jogo nativo recebe caminho MSYS; MSYS2 mínimo sem `diffutils`; modo binário | `cygpath -m`, `comm` no lugar de `diff`, formato do hash normalizado; `JOGOS="Red Yellow"` limita execução e comparação (sem ele, os 20 continuam obrigatórios, guarda do R4). Teste negativo: base adulterada recusada, `rc=1` | `48455e7` |
| N5-04 | P2 (verificação) | DS e os 3 de Game Boy/GBA | mutação | `mutation-check.py nds`: `toque-mapa`, `layout-janela-minima-vertical`, `layout-janela-minima-lado-a-lado`, `janela-so-acelerada` (DS e comum) **RECUSADA: o texto aparece 0 vez(es)** | o commit `eada763` (3/11) moveu o renderizador para `common/src/view.c` e trocou `192`, `320`, `360` por `SCR_BOT_H`, `SCR_MIN_W`, `SCR_MIN_H`; o script imprime "recusada" e a execução continua | textos atualizados em `common/mutations.py` e `systems/nds/mutations.py`. Os cinco são pegos: "meio da tela de baixo = (128,96)", "na menor janela permitida as duas telas cabem inteiras" (vertical e lado a lado), "a janela abre e roda 3 quadros sem renderizador acelerado e sem som" (GB, Color, GBA e DS) | `58d91a6` |
| N5-05 | P3 (verificação) | GB, Color e GBA | mutação no Windows | com o teste de "pasta sem permissão" pulado (`chmod` não existe), `save-copia-falha-grava` e `save-sem-caminho-grava` **ESCAPARAM** | pular o teste abriu um buraco real de cobertura | `pn_dir_lock`/`pn_dir_unlock`: `chmod` no Linux, ACE de negação (`icacls`) no Windows. Os `engine_test` do Windows voltam a 124, 234 e 350 (o do Color passa a 235 com o teste novo do N5-07), iguais aos do Linux, e os dois mutantes são pegos | `69c198a` |
| N5-06 | P3 (ferramentas) | todos | teste diferencial | `build.sh`: `undefined reference to pn_gmtoff`, `pn_flock`, `pn_rename`, também no Linux | desde 27/10 o `clock.c` e o motor usam `compat.c` e nenhum script o incluía; saves em `/tmp` fixo (43 literais) | `compat.c` em todos; `PN_TMP`, `pnport.h` gerado pelo `build.sh`; `MGBA_DEFS`, `MGBA_LIBS`, `MELON_LIBS`, `OURS_LIBS`, `XC` (padrão do Linux igual). Os 41 executores compilam | `8be0d9a` |
| N5-07 | P3 | Color (Gold, Silver, Crystal; **não medido em jogo**: sem ROM) | HDMA, valor de repouso | `cpu_gb_*` Color, semente 1030: o programa faz `LD C,L` (`C=0x55`) e `LD (FF00+C),A` com `A=0x34`, ou seja, `HDMA5 = 0x34` sem programar HDMA1–4; o nosso copia ROM[0…] para VRAM[8000…], o mGBA copia de `FFF0` para `9FF0` | HDMA1–4 só de escrita não têm valor de repouso documentado; o mGBA os inicia em `0xFF` (lido em `memory.c` e `io.c`), o nosso em 0. Nenhum jogo depende (sempre programam antes), mas vale "seguir a referência onde o aparelho é indefinido" | `hdma_src = 0xFFF0; hdma_dst = 0x1FF0` na inicialização do Color. Teste: "GDMA sem origem nem destino programados copia FFF0-FFFF para 9FF0-9FFF" (**falha sem a correção**); mutante `hdma-repouso` pego. Medido: os 16 bytes de `9FF0` a `9FFF` saem idênticos aos do mGBA. `make test SYS=gbc` 722, `test-roms` 95/95 | `c3bd543` |
| N5-08 | — (oráculo) | DS (3D, sombras côncavas) | referência | `run_all.sh 60`, linha `DS3DC sombras côncavos fam 9216`: 55 de 60 iguais (baseline: 60 de 60); a 0 de limiar, 19 sementes, sempre nas colunas ~86–99 | **o melonDS compilado no MinGW/GCC 15 difere do compilado no Linux/g++ 13**: no Linux ele dá **0 de 60** diferenças contra o nosso motor, e o nosso motor é bit a bit igual no Windows e no Linux (0 de 60). Nem o commit de 22/10 (`1559877`) concorda com o oráculo do MinGW (19 de 60), o que descarta regressão nossa | nada a corrigir no motor. Registrado como defeito/indefinição **do oráculo**: os números do DS com sombras côncavas dependem do compilador do melonDS | — |
| N5-09 | P3 (aberto, já conhecido) | Color | DMA, destino além de `9FFF` | semente 1030, depois de N5-07: sobram 57 bytes em `8101`–`8151` | o nosso destino dá a volta de `9FFF` para `8000`; o mGBA segue além. É o Gambatte `dma_dst_wrap_2`, já listado em [conformidade-2026-10-22.md](conformidade-2026-10-22.md) como "só o mGBA passa" | **não** corrigido: sem as ROMs do Gambatte aqui não há como provar qual das duas leituras é a do aparelho | — |
| N5-10 | P3 (aberto, **não isolado**) | Color | DMA em andamento | sementes 3128 (OAM `FE38`–`FE9F`: mGBA `FF`, nosso `00`; `LD (C),A` com `C=0x46` e `A=0xA5`, OAM DMA da página `A5`, cartucho desligado) e 7489 (WRAM `D000`–`D7FF`) | a memória é lida no fim dos 32 passos com um DMA ainda correndo; a causa exata não foi isolada. Provável artefato da leitura durante o DMA | **não** corrigido; a investigação continua em aberto | — |
| N5-11 | — (explicado) | Color | E/S e barramento | 2779: `LD A,(FF04)` dá `0x66` e o mGBA `0x77` (+`0x11`); 3276 e 7325: leitura de `A4xx` (RAM do cartucho desligada), mGBA `0x00`, nosso `0xFF`; 7690: `LD A,(FF56)`, mGBA `0xFF`, nosso `0x3E` | DIV inicial do mGBA no Color (`0x2F`, o aparelho: `0x1EAC`) é a diferença `0x11` (conferida só pela aritmética, **não** medida à parte); barramento da SRAM desligada e porta de infravermelho são simplificações do mGBA, ambas já listadas na seção 8 do guia | nenhuma (o nosso lado segue o aparelho) | — |
| N5-12 | P3 (documentação) | todos | números dos docs | `testes-e-verificacao.md`: `input_test` 259/259/238/285; medido: **307/307/286/331** | os documentos não acompanharam os commits de novembro | tabela atualizada com os números medidos | (commit de documentos) |
| N5-13 | P3 (aberto) | DS (ARM7) | CPU, acesso desalinhado | `cpu_ds_*` ARM7 em modo ARM, 2.000 programas: 15 diferentes (11 `LDRH/LDRSH/LDRB`, 1 `DP3`, 1 `DP0s`, 1 `LDRB`, 1 `STRH`), valores rotacionados ou truncados | o padrão é o do defeito do melonDS que o guia lista (`LDRH` desalinhado sem rotação); **não** foi isolado caso a caso | nenhuma | — |

## O que foi medido e **não** é igual, e por quê (resumo honesto)

- **DS3DC fam 9216**: não é do nosso motor (N5-08).
- **Color, HDMA**: o resíduo do destino (N5-09) e dois casos de DMA em andamento (N5-10) continuam abertos.
- **DS ARM7 modo ARM**: 15 de 2.000 (N5-13), com o padrão de um defeito conhecido do melonDS, não confirmado um a um.

## O que **não** foi verificado, e o próximo passo

| Item | Por quê | Próximo passo |
| --- | --- | --- |
| 14 dos 20 jogos (Blue, Gold, Silver, Crystal, Ruby, Sapphire, Emerald, LeafGreen, Diamond, Pearl, SoulSilver, Black, White, Black 2) | as ROMs não existem aqui (só Red, Yellow, FireRed, HeartGold, Platinum e White 2) | colocar as ROMs em `Pokemon-<Jogo>/rom/` e rodar `JOGOS="..." make capturas` e as cenas |
| Relógio dentro do jogo (Silver, Sapphire, Emerald), RTC, virada de dia/mês/ano | sem as ROMs | idem, com `--clock` fixo |
| Compatibilidade de save nos dois sentidos e "salvar no menu do jogo e continuar" (Gen 1 a 5) | não refeito nesta rodada; os roteiros (`savetest2.sh`, `continuar_ds.sh`) são do Linux | portar os roteiros como foi feito com `capturas.sh` |
| Batalha, evolução e captura no GBA e no DS | exigem um roteiro de jogo novo até a primeira batalha com o mesmo RNG nos dois lados | roteiro novo a partir de `walk.py` e `newgame_ds.sh` |
| Preempção de DMA do GBA, fonte B da captura do DS por DMA de modo 4, FIFO e `GXSTAT` do 3D com tempo (DS-11) | as ferramentas (`dmar`, `cap2d`) compilam, mas as famílias de DMA e raster do GBA **não** fazem parte do `run_all.sh` e não foram rodadas | rodar `gba/rast_all.sh` e `gba/dmar*` |
| Gambatte (40 resultados) e Mealybug Tearoom | as ROMs (GPLv2) não estão aqui | baixar para a pasta de trabalho (nunca para o repositório) e rodar `cpu/gb/gambatte/gam.sh` |
| Ciclos por instrução do GBA, DMA, temporizadores, E/S e BIOS (`cpu/gba`, `cpu/ds`) | os executores compilam (`cpu/gb` 19 de 20: falta `hdprint.c`; `cpu/ds/build.sh` referencia `fuzz_ds_ours.c` e `fuzz_ds_mel.cpp`, que ficam em `ds/`), mas as comparações **não** foram rodadas | corrigir esses dois `build.sh`, rodar `cyc.py`, `dmacmp.py`, `tmrcmp.py`, `swicmp.py` |
| Hardware realmente usado por cada jogo (item E) | exige as 20 ROMs | levantar o uso de vídeo, som, DMA, timers, link, RTC, toque e microfone por jogo |
| Estalos, descontinuidades, DC, clipping, aliasing, latência e underrun do som; som ouvido por uma pessoa; esticamento 0,25x a 4x além do `frontend_test` | nenhum teste numérico novo foi escrito; **o som nunca foi ouvido por uma pessoa** | gerar WAVs de cenas-chave (título, batalha, cry do Pikachu, m4a, SDAT) para o usuário ouvir |
| Janela de verdade, `e2e` (Xephyr), controle físico, troca real de Pokémon entre duas janelas | só o `input_test` com o driver `dummy`; o equivalente do Xephyr no Windows não existe | automação de janela do Windows, e um teste manual de troca |
| AppImage e `.exe` dos 20 jogos, `windows.sh` | regerar `.exe` e AppImage é decisão do usuário (não foi pedida) e faltam 14 ROMs | com o ok do usuário, guardando cópia dos antigos |
| Vazamentos de memória no Windows | o ASan do Windows não os detecta | repetir no Linux com `detect_leaks=1` |
| `make fuzz-clock` | não rodado | compilar com `clang` (CLANG64) e rodar |
| Aparelho real, jogo jogado até o fim | nunca foi possível | — |
| Mais sementes por família (300) | só 60 por família, o do guia | `run_all.sh 300` |

## O que não foi mexido

Nenhuma ROM, AppImage, binário, `build/`, `dist/` ou save foi commitado; nenhum `make clean`; `docs/analise-2026-10-18.md`, `docs/analise-codigo-2026-10-18.md` e `docs/evidencias-2026-10-18/` ficaram como estavam; nada foi enviado com `push`. Os saves do usuário (`%APPDATA%\poke*-native`) não foram tocados: toda execução usou `--save` e `--config` em pasta de trabalho. Os arquivos de `systems/3ds/` que aparecem modificados no `git status` são de **outra sessão** e não entraram em nenhum commit desta revisão.

## Commits

Todos direto no `.git` do projeto, com Conventional Commits:

| Commit | O quê |
| --- | --- |
| `e9c8a0a` | `test: porta a suíte de testes para o Windows (MinGW)` |
| `51afdc6` | `test: adiciona memmem ao shim dos testes no Windows` |
| `b1f7b22` | `build: liga o Winsock no build nativo dos jogos no Windows` |
| `48455e7` | `build: roda capturas.sh no Windows e aceita um subconjunto de jogos` |
| `69c198a` | `test: injeta a pasta sem escrita no Windows por ACL em vez de pular` |
| `71cfda8` | `build: deixa o mutation-check rodar no Windows` |
| `58d91a6` | `test: atualiza os cinco mutantes que o refactor do frontend recusava` |
| `141c906` | `build: deixa o mutation-check rodar em paralelo com MUT_SHARD=K/N` |
| `8be0d9a` | `build: faz as ferramentas do teste diferencial compilarem no Windows` |
| `5c8491b` | `test: fuzz de ROM com truncamento, corrupção, tipo errado e lixo` |
| `c3bd543` | `fix(gbc): HDMA1 a HDMA4 valem 0xFF depois da BIOS, como na referência` |

## Como repetir no Windows

```sh
# shell MSYS2 MINGW64 (bash -l com MSYSTEM=MINGW64); SDL = a do projeto, em modo console
D=$PWD/build/tools/sdl2-mingw/SDL2-2.30.11/x86_64-w64-mingw32
SDL="$($D/bin/sdl2-config --cflags) $($D/bin/sdl2-config --static-libs | sed 's/-mwindows/-mconsole/')"
make test SYS=gb SDL="$SDL"                  # idem gbc, gba, nds; make test-roms SYS=... SDL="$SDL"
JOGOS="Red Yellow FireRed HeartGold Platinum White2" sh common/scripts/capturas.sh /pasta/de/trabalho docs/referencia
MUT_MAKE_ARGS="SDL='$SDL'" MUT_SHARD=0/2 python common/scripts/mutation-check.py gba   # e 1/2, em paralelo
python docs/analise-referencias-2026-10-18/robustez/fuzz_rom.py --seed 1 --trials 24
# teste diferencial: ver as variáveis MGBA_DEFS, MGBA_LIBS, MELON_LIBS, OURS_LIBS e PN_TMPDIR no começo de docs/analise-referencias-2026-10-18/build.sh
```
