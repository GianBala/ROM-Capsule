# Quinta revisão de conformidade, no Windows (6 a 11/11/2026)

Pedido do usuário: uma revisão **independente e adversarial** dos quatro motores (Game Boy, Color, GBA e DS; o 3DS ficou de fora), que tentasse provar que eles **não** são fiéis às referências, e depois: "faça os testes considerando ambiente Windows". Foi seguido o [guia da revisão](guia-revisao-de-conformidade.md) e a linha de base foi **refeita** (nenhum número dos documentos antigos foi tomado como verdade).

**Atualização de 11/11/2026:** na primeira rodada (6/11) só existiam 6 ROMs. O usuário colocou as outras em uma pasta local de ROMs; as 14 que faltavam foram **copiadas** (a origem não foi tocada) para `Pokemon-<Jogo>/rom/` (ignorado pelo git), conferidas por SHA-256 contra a origem e por cabeçalho (todas americanas; os checksums de cabeçalho dos jogos de Game Boy conferem), e tudo que dependia delas foi medido. **Os números finais abaixo já são dos 20 jogos**; onde a rodada de 6/11 é citada, o texto diz.

Três categorias, nunca misturadas: **MEDIDO** (os dois lados rodaram, com número), **DERIVADO DO CÓDIGO** (lido, não executado) e **NÃO VERIFICADO**. "100%" só vale onde a medida deu 0 de diferença.

## Resumo

- **A linha de base se reproduz no Windows.** O teste diferencial sintético (`run_all.sh 60`: vídeo de GBA, GB, Color e DS 2D/3D, captura, efeito raster, som, temporizadores) deu **123 das 124 linhas idênticas** ao `resultados-fuzz.txt` gerado no Linux. A que difere (`DS3DC`, sombras com quadriláteros côncavos) é **artefato do oráculo**: o melonDS compilado com o GCC 15 do MinGW difere do compilado com o g++ 13 do Linux nas mesmas 19 sementes, e contra o nosso motor o Linux dá 0 de 60.
- **Nenhum defeito P1 nem P2 de emulação foi achado.** O único defeito de motor (P3): o Color começava os registradores HDMA1 a HDMA4 em zero e o mGBA em `0xFF` (corrigido, N5-07).
- **O que a revisão achou de verdade foi em quem verifica**: a suíte (`make test`) **não compilava no Windows**; cinco mutantes estavam **recusados em silêncio** desde o refactor de 3/11 (as áreas de toque, janela mínima e renderizador não tinham mutação válida); dois mutantes escapavam quando o teste de "pasta sem permissão" era pulado no Windows; os `build.sh` do teste diferencial estavam defasados mesmo no Linux. Tudo corrigido, com testes e mutantes.
- **Os 20 jogos foram exercitados.** As cenas deram **0,00% de pixels diferentes** contra o mGBA e o melonDS em todos eles, as capturas deram **60 de 60 hashes iguais** a `docs/referencia` (gerados no Linux), os sanitizadores deram 0 relatórios nas 40 sessões (20 jogos × 2) e o fuzz de ROM 1.042 variantes sem queda nem travamento.
- **O que as ROMs ainda não bastam para medir** (roteiros de jogo, RTC dentro do jogo, batalhas, compatibilidade de save, Gambatte) está em "não verificado", com o motivo de cada um.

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
| A. Vídeo, cenas de jogo (±120 GB, ±150 GBA e DS; só vale até o quadro 1.200, ver abaixo) | Red, Blue, Yellow, Gold, Silver, Crystal: 0,00% | Ruby, Sapphire, Emerald, FireRed, LeafGreen: 0,00% | Diamond, Pearl, HeartGold, SoulSilver, Platinum, Black, White, Black 2, White 2: 0,00% |
| A. Vídeo, capturas dos 20 jogos (3 quadros cada, limiar 0, contra hashes gerados no Linux) | igual (18 de 18) | igual (15 de 15) | igual (27 de 27) |
| A. Efeito raster, janelas, DMA de HBlank | **refeito em 12/11/2026** (`hdl_*` 70 de 70, `it_*` 37.478 instruções sem diferença, `hdt_*` 300 de 300 escritas, `vb_*` com o nosso 4 pontos depois no VBlank em 86%; [seção abaixo](#ferramentas-de-cpu-refeitas-no-windows-12112026)) | **refeito em 12/11/2026** (`rast_*` 1.537 pares, `dmar*` 17 de 17, `winv*` 12 de 12 e `bgen*` 27 de 27, **0 divergências**; [seção abaixo](#ferramentas-de-cpu-refeitas-no-windows-12112026)) | igual (linhas `DSRAS` e `DSTIM` do `run_all.sh`) |
| B. Som (razão de RMS e espectro) | igual à baseline | igual à baseline | igual à baseline (captura de som bit a bit: 6 famílias iguais) |
| B. Estalos, DC, clipping, latência, ouvido | estalos, DC e corte **medidos em 12/11/2026** ([abaixo](#ferramentas-de-cpu-refeitas-no-windows-12112026)); latência medida antes (fila de som média de 43 ms); **ouvido: não** | idem | idem |
| C. Salvar (gravação atômica, `.orig`, trava, pasta sem escrita) | igual (testes de unidade) e `.exe` real | igual (testes de unidade) | igual (testes de unidade) |
| C. Compatibilidade de save com a referência, salvar no jogo, RTC | **não** (a ROM agora existe; falta o roteiro, que é do Linux) | **não** | **não** |
| D. CPU (registradores, memória e ciclos) | DMG igual (2.000); Color 1.999 de 2.000 e 5.994 de 6.000 (ver N5-07 a N5-11) | igual (3.000 ARM e 3.000 Thumb; só registradores) | ARM9 igual (2.000 ARM, 2.000 Thumb); ARM7 Thumb igual; ARM7 ARM 1.985 de 2.000 (**±**, N5-13) |
| D. DMA, temporizadores, E/S, BIOS (ferramentas de `cpu/`) | **refeito em 12/11/2026** (HDMA/GDMA e E/S; ver [a seção abaixo](#ferramentas-de-cpu-refeitas-no-windows-12112026)) | **refeito em 12/11/2026** (BIOS, reset, E/S, DMA e temporizadores; N5-20) | **não** refeito (o BIOS do melonDS não é oráculo) |
| D. ROMs de terceiros (`make test-roms`) | igual: 72/72 (GB), 95/95 (Color); Gambatte e Mealybug **não** (as ROMs não estão aqui) | igual: 9/9 | igual: 23/23 |
| E. Hardware usado por cada um dos 20 jogos | **não** | **não** | **não** |
| F. Teclas, menu, layout, filtros, ritmo (sem janela) | igual (307 + 145 verificações) | igual (286 + 145) | igual (331 + 170) |
| F. Conexão entre janelas | igual (`link_test`); troca de Pokémon **não** | igual (`link_test`); troca **não** | não se aplica |
| F. Janela de verdade, e2e, controle físico | **não** | **não** | **não** |
| G. ASan e UBSan | igual: `engine_test` e os 6 jogos × 2 sessões, 0 relatórios | igual: `engine_test` e os 5 jogos × 2 | igual: `engine_test` e os 9 jogos × 2 |
| G. ROMs truncadas, corrompidas, de tipo errado | igual: 426 variantes, 0 quedas | igual: 355, 0 quedas | igual: 261, 0 quedas |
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
| `make capturas` | **60 de 60 IGUAIS** a `docs/referencia` (os 20 jogos; na rodada de 6/11, 18 de 18 dos 6 jogos que existiam); uma base adulterada é recusada |
| cenas de jogo (`mref`/`mref_ds`, entradas iguais nos dois lados) | 20 jogos × 6 pontos (quadros 200 a 1.100 no Game Boy e no GBA, 200 a 1.200 no DS): **0,00%** de pixels com diferença acima de 24 (limiar do executor). O último ponto (1.399) não é comparável: o `mref` só compara um quadro quando já rodou a janela inteira depois dele |
| `run_all.sh 60` | 123 de 124 linhas idênticas à baseline; a restante é o oráculo (N5-08) |
| fuzz de CPU | GBA 3.000 + 3.000; DMG 2.000; Color 2.000 + 6.000 (7 diferenças, todas classificadas abaixo); DS ARM9 2.000 + 2.000; ARM7 2.000 + 2.000 (15 diferenças, ver N5-13) |
| mutação | executada nos 4 sistemas em paralelo (`MUT_SHARD`): GB 113, Color 130, GBA 145 e DS 222 mutantes avaliados; **todos pegos por teste** depois de corrigir 5 recusados e de rodar `link-pasta-modo` no Linux; 1 por tempo esgotado (`bios-bitunpack-zero` do DS, como antes); mais o `hdma-repouso`, novo |
| ASan + UBSan (clang, sem vazamentos) | `engine_test` dos 4 sistemas: **0 relatórios**; **os 20 jogos**, cada um com o roteiro das capturas (1.400 quadros) e com uma sessão de entradas aleatórias (6.000 quadros no Game Boy e no Color, 4.000 no GBA, 2.500 no DS; 250 a 900 teclas, semente fixa): 40 sessões, **0 relatórios** |
| fuzz de ROM | **1.042 variantes** nos 20 jogos (cortes de 0 byte a tamanho−1, cabeçalho e corpo estragados, ROM de outro sistema, zeros, lixo, texto): rodou 723, recusada 319, **0 quedas, 0 travamentos** (na rodada de 6/11, 294 variantes dos 6 jogos que existiam: igual) |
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
| N5-09 | P3 | Color | DMA, destino além de `9FFF` | semente 1030 e Gambatte `dma_dst_wrap_1`/`_2` | o nosso destino dava sempre a volta de `9FFF` para `8000` e o do mGBA descarta sempre; os dois testes só diferem no bit 5 do `HDMA3` (`DF` e `FF`) e esperam resultados opostos | **corrigido** em `9eb20fb`: o bit 5, ignorado no endereço inicial, decide ao passar de `9FFF` (desligado: volta para `8000`; ligado: o resto se perde); os dois testes passam e o Color vai a 1.435; a semente 1030 continua diferindo do mGBA, que descarta sempre | — |
| N5-10 | P3 (fechado) | Color | DMA em andamento | sementes 3128 (OAM) e 7489 (WRAM `D000`–`D7FF`) | **fechado em 11/11:** a 3128 era o harness lendo a OAM crua (o mGBA lê pela visão da CPU); a 7489 escreve `3` em `FF70` e lê um banco de WRAM nunca escrito (conteúdo de energização: o mGBA usa um padrão, o nosso zeros; indefinido no aparelho) | harness corrigido (`gb_cpu_read`); Game Boy 7.998 de 8.000 e Color 7.994 de 8.000, com as diferenças classificadas | `7b39bac` |
| N5-11 | — (explicado) | Color | E/S e barramento | 2779: `LD A,(FF04)` dá `0x66` e o mGBA `0x77` (+`0x11`); 3276 e 7325: leitura de `A4xx` (RAM do cartucho desligada), mGBA `0x00`, nosso `0xFF`; 7690: `LD A,(FF56)`, mGBA `0xFF`, nosso `0x3E` | DIV inicial do mGBA no Color (`0x2F`, o aparelho: `0x1EAC`) é a diferença `0x11` (conferida só pela aritmética, **não** medida à parte); barramento da SRAM desligada e porta de infravermelho são simplificações do mGBA, ambas já listadas na seção 8 do guia | nenhuma (o nosso lado segue o aparelho) | — |
| N5-12 | P3 (documentação) | todos | números dos docs | `testes-e-verificacao.md`: `input_test` 259/259/238/285; medido: **307/307/286/331** | os documentos não acompanharam os commits de novembro | tabela atualizada com os números medidos | (commit de documentos) |
| N5-14 | P3 (ferramenta) | todos | `capturas.sh` com as 20 ROMs | o script acusou "DIFERENTES" nas **60** imagens com os hashes iguais | `docs/referencia/SHA256SUMS` tem fim de linha CRLF no checkout do Windows e o script comparava as linhas com o CR (o caminho com `JOGOS` passava por um `grep` do MSYS que descarta o CR, por isso só apareceu sem o filtro). A primeira correção usou um CR literal dentro do script, que o bash do MSYS2 descarta ao ler o arquivo (o `tr` virava `tr -d ''`, um no-op) | `tr -d '\015'` (octal). Medido: 60 de 60 IGUAIS | `43031a6` |
| N5-13 | P3 (fechado) | DS (ARM7) | CPU, acesso desalinhado | `cpu_ds_*` ARM7 em modo ARM, 2.000 programas: 15 diferentes | **fechado em 11/11 como defeito do melonDS:** os 15 satisfazem a relação do ARM7TDMI para acesso desalinhado (`LDRH` gira a meia palavra 8 bits, `LDRSH` dá o byte do endereço ímpar com sinal); o melonDS devolve a meia palavra crua | nenhuma | — |

## Segunda rodada, 11/11/2026: corrigir e mitigar as limitações conhecidas

Pedido: corrigir o erro já documentado, montar um roteiro para as demais limitações (sem o 3DS) e aplicá-lo. O roteiro, com a classe, o plano e o resultado de **cada** limitação, está em [roteiro-limitacoes-2026-11-11.md](roteiro-limitacoes-2026-11-11.md).

**Corrigido** (todos com teste de unidade e mutante pego; a suíte do Windows passou de 611, 722, 816 e 1.049 para **615, 739, 819 e 1.051**):

| O quê | Commit | Evidência |
| --- | --- | --- |
| C15, deslocamento indefinido no rodapé de relógio do Color | `d30eb87` | sem a correção o UBSan acusa `rtc.c:195`; com ela 237 verificações limpas; mutante `ubsan-*` pego sob UBSan |
| R2, a trava do save que não pôde ser criada agora avisa (4 motores) | `39d8cf7` | teste e mutante nos 4; o aviso da trava e o de tamanho inesperado aparecem juntos |
| R6, som a 0,1x | `93248ef` | o teste de 3 quadros a 0,1x falha sem a correção (a fila recebia ~49 KB em vez de ~88 KB) |
| DMA do Color com origem na VRAM copia `0xFF` | `b83d7ee` | Gambatte do Color 1.404 → **1.405** acertos; `dma_vram_read` passa |
| N5-17, desligar o bit do modo 0 no STAT (Color, velocidade simples) chegava cedo demais | `7d3c560` | varredura do deslocamento da escrita (1 a 5 pontos, por valor de `SCX`): com **4 pontos só ao desligar o bit 3, em velocidade simples**, o Gambatte do Color vai de 1.405 a **1.410 acertos, sem perder nenhum**; com 4 em todas as escritas perdia 9 (a velocidade dupla e o ligar ficam em 1); `disable_scx2/3/4/7_2` e `disable_2` passam; 3 testes novos e 3 mutantes pegos (mais o `stat-escrita-sem-atraso`, que ficou recusado até o texto ser atualizado) |
| N5-18, sair do HALT pelo STAT do modo 0 sem IME (Color) ignorava o passo a mais quando o fim do desenho cai no último ponto de um passo | `a599f7c` | varredura por fase do ponto (`mode0_dot & 3`) e por IME: **1 ciclo de máquina a mais** só com o Color, sem IME e fase 3: Gambatte do Color 1.410 → **1.415**, sem perda; o modo do original da bateria fica em 790; com IME o mesmo ciclo perdia `hdma_start_scx3_1` e não foi adotado; 3 verificações e 2 mutantes pegos |
| N5-19, ligar o LCD começava a linha 0 no ponto 5 (Color em velocidade simples e original) | `76f344d`, `37a6bd5` | varredura do ponto inicial (1 a 9) contra o Gambatte: o **3** dá, no Color, 1.415 → **1.434** (21 a mais, 2 a menos) e, no original, 790 → **826** (38 a mais, 2 a menos: `frame0` e `frame1` `m3stat_count_1`); a velocidade dupla fica em 5 (com 3 perdia casos `ds`); `make test-roms` 72/72 e 95/95, capturas de Red, Blue, Yellow, Gold, Silver e Crystal iguais à base, salvar e continuar de Red, Silver e Crystal em 0,00%; 1 verificação e 1 mutante no original, 2 verificações e 2 mutantes no Color |
| N5-15, `--link` sem janela esperava **156 s** no Windows | `32608e1` | o `WSAPoll` de 1 ms dorme ~15,6 ms e eram 10.000 voltas; agora são 10 s de relógio real (um jogo sozinho sai em 10,1 s) |
| `Makefile`: o `clang` no Windows não ligava o Winsock | `71418d1` | o alvo dele é `x86_64-w64-windows-gnu`, sem "mingw" |

**Medido (mitigação das limitações que não se corrigem):**

| Limitação | Resultado |
| --- | --- |
| "0,00% só nos primeiros 1.400 quadros" | estendido a **3.900 quadros** com Start e A repetidos, 9 pontos, os 20 jogos: Game Boy, Color e GBA **0,00%** em todos; DS 0,00% exceto HeartGold 0,69%, White 0,74%, Black 2 0,26% e White 2 0,04% (fase de animação, dentro dos 1,42% documentados) |
| Troca entre jogos diferentes | **14 pares conectam** em 0,2 a 0,9 s (Red↔Blue, Red↔Yellow, Gold↔Crystal, Gold↔Silver, Silver↔Crystal, Ruby↔Sapphire, Ruby↔Emerald, Ruby↔FireRed, FireRed↔LeafGreen, Emerald↔LeafGreen e a **Time Capsule**, com `--link-sock` comum); a troca jogada na tela foi **feita em todos os pares** das três gerações e na Time Capsule: primeira geração em 12/11/2026 (Pokémon implantados) e em 13/11/2026 com os saves do usuário (9 pares ordenados), segunda geração (9 pares, só a tela), terceira (25 pares, bytes do grupo) e Time Capsule (18 combinações, com cópias de dois Pokémon compatíveis); ver [conexao-entre-janelas.md](conexao-entre-janelas.md#verificação). A rodada achou o N5-23 ("Link error" na sala do GBA) e o N5-24 (bytes deslocados no Pokémon recebido no Game Boy e no Color), os dois consertados |
| Janela de verdade no Windows | os 20 jogos, 240 quadros em tempo real, `rc=0`, 59 a 60,5 quadros/s, fila de som média de 43 ms e **0 falhas de som** |
| Aparência do ícone | os 20 ícones de origem foram **vistos** e estão corretos; o `.ico` do `.exe` e a barra de tarefas não |
| Som nunca ouvido | **20 WAVs nossos e 20 da referência** em `build/wav/` (30 s, mesma entrada) para ouvir lado a lado; sem DC (≤ 2), corte só em 3 amostras do HeartGold e do SoulSilver; razão de RMS com o mesmo passa-altas de 28 Hz: Game Boy e Color 1,01 a 1,07, GBA 0,98 a 0,99, DS 0,97 a 1,09; **correlação WAV a WAV** (`audio/aud_wavcmp.py`): envelope de **0,91 a 0,99** e espectro médio de **0,85 a 0,996** nos 20 jogos (GBA os melhores: 0,98 a 0,99 e 0,987 a 0,996); algumas janelas de 0,5 s ficam baixas (Crystal −0,16, HeartGold −0,03, SoulSilver 0,08, Black 0,06) |
| Gambatte | a bateria **reproduz** no Windows os números do guia (Color 1.404, original 790, 40 resultados que só o mGBA passa; **depois das correções N5-17 a N5-19: Color 1.435 e original 826, 38 que só o mGBA passa**); sobram **39**, todos bordas de sub-ciclo. **Em 12/11/2026**, a latência de escrita em LYC e HDMA5 (4 pontos) e no STAT que desliga o LYC (3 pontos) levou o Color a **1.449** (+14, nenhum perdido; `b50bd6b`), e a lista dos que só o mGBA passa ficou em **36**; **em 13/11/2026** uma tabela por SCX & 7 no fim do desenho (4 e 7: um ponto antes, 6: dois; achada por varredura, empírica, sem modelo do buscador; `f9c86a3`) levou o Color a **1.455** (+6, nenhum perdido: `m0irq_m0stat_scx4_2` e cinco `*_scx6/7_m3stat_ds_1`), o original ficou em 826 |
| Mutação completa, de novo, depois de todas as correções | GB **118**, Color **136** (depois das correções N5-17 e N5-18: **140**, 139 pegos e só o `link-pasta-modo` escapando no Windows, nenhum recusado), GBA **149** e DS **224** mutantes avaliados (12 processos em paralelo): **todos pegos por teste**, **nenhum recusado** e a base passa; o `link-pasta-modo` (código POSIX do `link.c`) escapa no Windows e é pego no Linux; dois são pegos por tempo esgotado (`bios-bitunpack-zero` do DS, como antes, e `fe-link-espera-sem-prazo`, que trava o teste de propósito). Era um risco real: as correções de save mexeram em linhas onde há mutantes antigos |
| Fuzz de CPU | Game Boy original **7.998 de 8.000**, Color **7.994 de 8.000** (as 6 diferenças: DIV inicial do mGBA, RAM de cartucho desligada, `FF56`, banco de WRAM não escrito e o destino do DMA) |
| Salvar no menu do jogo e continuar, no Windows, **os 11 jogos de Game Boy, Color e GBA** (Red, Blue, Yellow; Gold, Silver, Crystal; Ruby, Sapphire, Emerald, FireRed, LeafGreen) **e HeartGold e SoulSilver** | cada motor cria o save pelo menu do jogo (nome, quarto, Start → SAVE → YES) com a **mesma entrada**; o nosso jogo continua nos dois saves e a tela, depois de carregar, fica em **0,00%** do mGBA lendo o mesmo save, nas duas direções (`cenas/salvar_continuar.sh`; FireRed 0,65% num quadro, igual nas duas direções). **HeartGold**: as três combinações com o melonDS (`cenas/salvar_hgss.sh`, agora portável) continuam do ponto salvo, nosso lendo o nosso contra o melonDS lendo o mesmo save em **0,00%** e nosso lendo o save do melonDS em 0,19%. **SoulSilver**: as três continuam no quarto, mas o quadro do melonDS lendo o nosso save difere (99%), porque o melonDS carrega em outro instante e a mesma sequência de apertos cai em outro ponto da fala (nosso lendo o nosso e o do melonDS: 0,00% entre si); é linha do tempo, não save. Os saves do GBA têm 131.072 bytes; o do mGBA no Sapphire e no Emerald traz 16 bytes a mais (rodapé), e o nosso o lê sem problema. Os saves não são idênticos byte a byte: o mGBA enche o SRAM novo com `0xFF`, o nosso com `0` (Silver: 5.019 bytes diferentes, 32.816 nos dois) |
| Relógio dentro do jogo, **Emerald e Sapphire** | depois de acertar o relógio de parede do quarto e reabri-lo, com `--clock 2026-03-02T21:30` o relógio analógico mostra **9:30 PM**; o mGBA, com o RTC fixo no mesmo instante (`mref --clock 1772497800`, novo), mostra **10:00 AM**, o horário que o jogador acertou. É o "relógio igual ao PC" do nosso motor (o deslocamento do relógio do jogo é reescrito), não defeito; medido pela primeira vez **no jogo** (antes só pela ROM). O Sapphire dá o mesmo: 9:30 PM contra 10:00 AM do mGBA; o **Ruby** (só o nosso lado) também mostra 9:30 PM |
| Relógio dentro do jogo, **Gold** | o mesmo roteiro do Silver, com `--clock 2026-03-02T21:30`: a Pokégear mostra "MONDAY 9:30 PM". **Crystal**: com a rota ajustada (a mãe só fala quando se anda até a porta), a Pokégear também mostra "MONDAY 9:30 PM" |
| Relógio dentro do jogo, **Silver** | com `--clock 2026-03-02T21:30` a Pokégear mostra "MONDAY 9:30 PM"; o mGBA, no mesmo roteiro, mostra "SUNDAY 10:04 AM" (o que o jogador acertou na abertura): é a diferença de projeto do `rtc_align` (o relógio do jogo segue o do console), não defeito. A tela de **continuar** (antes de o jogo carregar o início) mostra a hora crua do PC, igual ao mGBA |
| Batalha jogada, **Red (GB)** | a rota até o rival (escada, porta, Pallet Town, grama do Oak, laboratório, Charmander e apelido) leva ao combate (Charmander contra Squirtle, Scratch, HP 16/19); o mGBA no modo original dá **0,00%** em 6 quadros do combate (14.000 a 17.000); para isso o `down` de saída do laboratório se repete, porque o mGBA fica ~55 quadros atrás |
| Batalha jogada, **FireRed (GBA)** | a rota até o rival (escada, porta, Pallet Town, grama do Oak, laboratório, Bulbasaur e apelido) leva ao combate com o rival; com as mesmas entradas o mGBA dá **0,00%** em 4 quadros do combate (12.400 a 13.900) e 0,16% em outro (14.900): a interface, os textos e o HP (16/19) saem iguais; um quadro de transição (14.400) fica em 29%, fora da janela de ±150 quadros |
| Batalha jogada, **White (DS)** | depois da escolha do inicial, o combate com o Cheren (Tepig contra Snivy) e o da Bianca (contra Oshawott) rodam até o fim nos dois motores com a mesma interface e as mesmas falas; só o HP e as rolagens diferem (Tepig 18/22 no nosso e 14/22 no melonDS no mesmo ponto): RNG, como a matriz de 21/10 já dizia |
| Salvar e continuar, **Pearl e Platinum (DS)** | o mesmo `roteiros/diamond_criar.txt` serve aos dois: A x C **0,00%**, A x B e B x C **0,17%**; no Platinum o quarto sai com a paleta própria dele e o save de 71.860 bytes não zero. **Com Diamond, White 2, Black 2, Black, White, HeartGold e SoulSilver, os 9 jogos de DS e os 11 de GB, Color e GBA salvam e continuam no Windows** |
| Salvar e continuar, **Diamond (DS)** | `roteiros/diamond_criar.txt`: o tutorial do Rowan pede toque em YES, `down` `down` `A` na lista (NO INFO NEEDED) e toque no botão do meio da Poké Bola; depois nome (OK por toque), rival, quarto, `X`, SAVE; as 3 combinações com o melonDS continuam no quarto salvo: A x C **0,00%**, A x B e B x C **0,17%** |
| Salvar e continuar, **White 2 (DS)** | `roteiros/white2_criar.txt` (toques no teclado de nome e no OK; o genérico digitava números): o nosso motor e o melonDS salvam e continuam nas 3 combinações com o quarto no ponto salvo; A x C **0,00%**, A x B e B x C **0,33%** (pequena diferença de animação) |
| Salvar e continuar, **Black 2 (DS)** | `roteiros/black2_criar.txt`: o roteiro genérico leva ao quarto, `X`, toque em SAVE e `A`; o nosso motor e o melonDS salvam e continuam nas 3 combinações: **0,00% entre elas**, com o quarto no ponto salvo |
| Salvar e continuar, **White e Black (DS)** | o nosso motor e o melonDS criam o save pelo menu (`cenas/salvar_ds.sh`, toque em SAVE e `A`, o mesmo roteiro nos dois jogos) e o continuam nas 3 combinações: **0,00% entre elas**, com o jogo no quarto, no ponto salvo |
| Mealybug Tearoom (as ROMs, GPLv2, só na pasta de trabalho) | **nenhuma ROM do Color passa** (nem a nossa nem a do mGBA); no Game Boy original passamos **1 de 24** e o mGBA 0 de 24 (pixels diferentes: nosso 126.080, mGBA 159.926); Color C: nosso 148.694, mGBA 124.589; Color D: nosso 127.555, mGBA 101.604. Os dois renderizam por linha; passar essas ROMs pede o PPU de FIFO de pixels, fora do escopo |

**Decisões que ficam com o usuário** (não implementadas): EEPROM do GBA (nenhum dos 20 jogos a usa), escrita no RTC do GBA (o nosso é **igual ao mGBA**: aceita os bytes e devolve a hora do computador), `STOP` do Game Boy, FIFO do 3D com tempo (sem efeito visível medido nas cenas 3D).

**Impossível aqui:** aparelho real, jogo terminado, controle físico, o protocolo do Pokéwalker, Windows anterior ao 10 1803, outras distribuições Linux, ouvir o som.

**Ainda "não verificado" no Windows:** batalha do DS igual ao melonDS quadro a quadro (o combate do White rodou, mas o HP difere pelo RNG) e as batalhas por cabo (a troca jogada na tela foi **feita em todos os pares** das três gerações e na Time Capsule, em 12 e 13/11/2026, ver [conexao-entre-janelas.md](conexao-entre-janelas.md#verificação) e o [roteiro](roteiro-limitacoes-2026-11-11.md)).

## Ferramentas de `cpu/` refeitas no Windows (12/11/2026)

A matriz acima dizia "não refeito" para as comparações de BIOS, E/S, DMA e temporizadores de `docs/analise-referencias-2026-10-18/cpu/`. Foram recompiladas (o nosso lado no motor atual; o mGBA, a mesma biblioteca de sempre) e rodadas com o mesmo estado nos dois lados:

| Medida | Resultado | Leitura |
| --- | --- | --- |
| **GBA, chamadas do BIOS** (`swi_gba_*`, 300 sementes cada) | `Div`, `DivArm`, `Sqrt`, `ArcTan`, `ArcTan2`, `CpuSet`, `CpuFastSet`, `BitUnPack`, LZ77 (2), `Huffman`, RL (2), `Diff` (3) e `MidiKey2Freq`: **0 divergências**. `BgAffineSet` 300 de 300 e `ObjAffineSet` 294 de 300 diferem | **N5-20** em [defeitos-conhecidos.md](defeitos-conhecidos.md): arredondamento (o nosso, ao mais próximo; o mGBA, truncando) e o deslocamento do `BgAffineSet`; **corrigido no mesmo dia** (`bios.c`, testes e mutantes: 0 divergências em 5.000 sementes de cada chamada), alinhado ao mGBA; sem o BIOS real não sei se o mGBA está certo. As chamadas que não terminam (`Halt`, `IntrWait` e afins) não entram nesta medida, e a `GetBiosChecksum` não foi rodada |
| **GBA, `RegisterRamReset` e `SoftReset`** (`rstcmp.sh`; 9 combinações de bits e 2 seletores) | diferem só nas leituras que já diferiam sem reset (máscara de `0x002`, porta serial `0x120` a `0x134`, `0x158`) e, no `SoftReset`, no modo final (mGBA em usuário `0x10`, o nosso em sistema `0x1F`) | **igual ao que está em [conformidade-2026-10-27.md](conformidade-2026-10-27.md#registerramreset-e-softreset-contra-o-mgba)**; o modo do `SoftReset` segue como lá |
| **GBA, E/S** (`io_gba_*`, 2.000 sementes) | 744 sementes com alguma leitura diferente: `0x002` (130), `0x004` (91, o instante dos sinalizadores de VBlank e HBlank), porta serial `0x120` a `0x134` (100 a 135 cada), `0x158` (210), `0x202` (`IF`, 22), `0x140` e `0x156` (3 e 2, da mesma porta) e **os de som `0x062`, `0x072`, `0x078`, `0x07C` (1 semente cada) e `0x082` (4)** | os de `0x002`, `0x004`, serial e `0x158` são os já catalogados. **Explicados em 12/11/2026** (lendo as escritas sorteadas de cada semente): os 22 do `IF` são **20** com o bit 7 (interrupção serial: uma escrita em `SIOCNT` com início e interrupção ligados; a nossa porta serial, que tem cabo, termina a transferência sem parceiro e o mGBA não), **1** com o bit 12 (teclado: `KEYCNT` com interrupção ligada, modo E e máscara vazia: o mGBA dispara, o nosso não) e **1** com `0x0006` contra `0x0086` (também serial); os 8 de som são a **política de escrita com o som mestre desligado** (o mGBA aceita e guarda escritas em `0x062`, `0x072`, `0x078` e `0x07C` feitas com o mestre desligado, o nosso as ignora: com o mestre ligado antes das escritas sobram só 4 das 8) e, em `0x082` (3 casos), o mGBA **zera o nibble baixo** de `SOUNDCNT_H` quando o mestre é desligado e o nosso o mantém. **Sem o aparelho não decido** qual política está certa (a de som e a do teclado ficam como divergências abertas, P3) |
| **GBA, DMA** (`dma_*`, configurações sorteadas) | com `DG_SANE=1` (endereços plausíveis): **2.874 de 3.000** iguais (95,8%); sem o filtro, 697 de 1.000 | igual ao "~95% das configurações plausíveis" de [conformidade-2026-10-20.md](conformidade-2026-10-20.md); os 126 que diferem: ciclos (63), bytes em IWRAM, EWRAM, OAM, VRAM e PAL (59) e os dois (4); o documento de 20/10 os atribui a DMAs de contagem 0 que correm além da memória (**não reclassificado agora**) |
| **GBA, temporizadores** (`tmr_*`) | **1.000 de 1.000** iguais | |
| **Color, HDMA e GDMA** (`hd_*`, 3.000 sementes) | 1.572 iguais; o resto: o fim da transferência alguns ciclos depois no nosso (544; nos exemplos, de 4 a 24), bytes na VRAM (546), os dois (309) e outros 29 | compatível com o "± 8 ciclos de máquina por bloco contra ~7,5 do mGBA" e com os bytes perdidos com o LCD ligado de [conformidade-2026-10-20.md](conformidade-2026-10-20.md) (**não classificado caso a caso**; a ferramenta é bruta, sem filtro de configurações plausíveis) |
| **Game Boy e Color, E/S** (`io_gb_*`) | CGB 12 registradores e DMG 16 diferem: `FF04` (o instante), `FF51` a `FF54` (o mGBA devolve o valor gravado; o nosso `FF`) e a RAM de onda `FF30` a `FF3F` (padrão de energização) | os já catalogados ("DMG igual, menos a onda; CGB só onde o mGBA simplifica") |
| **Color, HDMA por linha** (`hdl_*`; 7 linhas de início × 5 tamanhos × 2 modos = 70 configurações) | **70 de 70** iguais (o progresso de blocos em cada mudança de `LY`); a única diferença bruta é a amostra de `LY` 153, que depende de a instrução cair nos poucos ciclos em que ela dura | |
| **Color, instrução por instrução** (`it_*`, Crystal, os primeiros 300.000 ciclos) | **37.478 instruções, 0 diferenças** (instrução, ciclos de máquina e instante) | |
| **Color, entrada nos vetores** (`vb_*`, Crystal, 1.500 quadros, agora com um comparador por vetor) | vetor `0040` (VBlank): 1.487 entradas nos dois, **1.279 (86%) com o nosso 4 pontos depois** (um ciclo de máquina) e o resto de 1 a 16 pontos; `0048` (STAT): 209.821 contra 209.822 entradas (uma a mais no nosso no começo), o nosso 4 pontos depois na maior parte dos pares; `0050`: 398 nos dois. Os marcadores `F` de quadro diferem pela **definição de quadro com o LCD apagado** (ver o [guia](guia-revisao-de-conformidade.md)), não pelo motor | **causa medida em 12/11/2026** no trace instrução por instrução (janela com o LCD ligado): a saída do `HALT` por uma interrupção STAT começa o atendimento 1 ciclo de máquina depois no nosso (t=909956 contra 909952 no mGBA, e o vetor em 909976 contra 909972). **Não** é a mudança do `HALT` de 11/11 (ela só vale para a saída pelo timer e para um caso estreito do STAT sem IME): é o PPU andar em passos de 4 pontos, de modo que o fim do desenho e a interrupção só valem no fim do passo; é a mesma causa dos 4 `late_m0irq_halt_m0stat_scx{2,3}_{3,4}a` do Gambatte que só o mGBA passa (uma varredura do instante do fim do desenho piorou a bateria e foi descartada) |
| **GBA, raster por DMA de HBlank** (`dmar_all.sh`, 17 alvos × 8 sementes) | **17 de 17** iguais (pior 0,02%) | |
| **GBA, janela vertical** (`winv_*`, 12 cenários) e **fundo ligado no meio do quadro** (`bgen_*`, 27 cenários) | **12 de 12** e **27 de 27** iguais | |
| **Color, escritas da CPU em `FF40`, `FF4F` e `FF51` a `FF55`** (`hdt_*`, Crystal, 3.000 quadros, 300 escritas) | **300 de 300** iguais em pc, registrador, valor e ordem; o `LY` e o modo do PPU no instante da escrita iguais em 226 (75%) | o resto cai em linha ou modo vizinhos (os instantes diferem de alguns pontos e o jogo escreve perto de uma fronteira); **não classificado caso a caso** |
| **Som: estalos, DC e corte** (`build/wav/`, os 20 jogos, 30 s cada, nosso contra a referência) | **DC** do nosso ~0 em todos (a referência chega a 0,0126 nos de GBA e a 0,0043 nos de Game Boy); **corte** (amostras a 0,999 ou mais): 0 em 18 jogos e **3 em HeartGold e 3 em SoulSilver** (pico 1,000; a referência 0,996 e 0,982); **maior salto entre amostras vizinhas** (um proxy de estalo): o nosso é maior que o da referência em **14 dos 20**, em até **0,12** (Yellow 0,918 contra 0,798; Emerald 0,382 contra 0,264; White 0,363 contra 0,264); **razão de RMS** nosso/referência entre **0,96 e 1,08 em 16 dos 20**, **0,836 em Ruby e Sapphire e 0,838 em Emerald** (a referência é mais alta) e 1,094 no Platinum; fração de silêncio igual (até 0,02) exceto FireRed e LeafGreen (0,16 contra 0,26) | **não examinados**: os saltos maiores (podem ser transientes mais fortes ou estalos) e o silêncio de FireRed e LeafGreen; sem ouvido, isto é só numérico |
| **GBA, raster por escrita da CPU** (`rast_all.sh`, 53 alvos de registradores, memórias e OAM × 29 instantes de escrita na linha × 8 sementes; cerca de 50 minutos) | **1.537 pares (alvo, instante) com 0 divergências**, o pior com 0,02% de pixels (`WIN0H` e `WIN1H`); inclui BG, janelas, mistura (limiar 9), mosaico, paleta, VRAM, afim e OAM | o `rast_all.sh` listava todo instante como divergente no Windows (o `sed` não casava a linha com "média"); corrigido para `grep -o` e conferido com um alvo; este resultado vem da leitura do `pior` de cada instante |


## O que foi medido e **não** é igual, e por quê (resumo honesto)

- **DS3DC fam 9216**: não é do nosso motor (N5-08).
- **Color, HDMA**: o destino do DMA (N5-09) foi corrigido; a semente 1030 do fuzz continua diferindo do mGBA porque o mGBA descarta sempre; os dois casos de DMA em andamento (N5-10) foram fechados.
- **DS ARM7 modo ARM**: 15 de 2.000 (N5-13), com o padrão de um defeito conhecido do melonDS, não confirmado um a um.

## O que **não** foi verificado, e o próximo passo

| Item | Por quê | Próximo passo |
| --- | --- | --- |
| Qualquer coisa além dos primeiros 1.400 quadros de cada jogo (cenas fora da introdução, menus, mapa) | as cenas e as capturas só cobrem a abertura e o começo do jogo novo; "0,00%" vale para isso | roteiros de jogo novo até o mapa, nos 20 jogos (ver `walk.py`, `newgame_ds.sh`) |
| Relógio dentro do jogo (Silver, Sapphire, Emerald), RTC, virada de dia/mês/ano | as ROMs agora existem (11/11), mas falta o roteiro que leva cada jogo até a tela do relógio | roteiro com `--clock` fixo nos dois lados |
| Compatibilidade de save nos dois sentidos e "salvar no menu do jogo e continuar" (Gen 3 a 5) | refeito no Windows para as Gen 1 a 3 e para o HeartGold e o SoulSilver; os roteiros dos outros jogos de DS (`continuar_ds.sh`, `newgame_ds.sh`) são do Linux | calibrar com `cenas/calibrar.sh` e rodar `cenas/salvar_continuar.sh` |
| Batalha, evolução e captura no GBA e no DS | exigem um roteiro de jogo novo até a primeira batalha com o mesmo RNG nos dois lados | roteiro novo a partir de `walk.py` e `newgame_ds.sh` |
| Preempção de DMA do GBA, fonte B da captura do DS por DMA de modo 4, FIFO e `GXSTAT` do 3D com tempo (DS-11) | as ferramentas (`dmar`, `cap2d`) compilam, mas as famílias de DMA e raster do GBA **não** fazem parte do `run_all.sh` e não foram rodadas | rodar `gba/rast_all.sh` e `gba/dmar*` |
| Gambatte (39 resultados) | rodado de novo depois das correções (ver acima); sobram bordas de sub-ciclo | núcleo com meio ciclo de máquina; sem plano |
| Mealybug Tearoom | medido (ver acima): nenhum do Color passa, nem no mGBA | PPU de FIFO de pixels; fora do escopo |
| Ciclos por instrução do GBA, DMA, temporizadores, E/S e BIOS (`cpu/gba`, `cpu/ds`) | os executores compilam (`cpu/gb` 19 de 20: falta `hdprint.c`; `cpu/ds/build.sh` referencia `fuzz_ds_ours.c` e `fuzz_ds_mel.cpp`, que ficam em `ds/`), mas as comparações **não** foram rodadas | corrigir esses dois `build.sh`, rodar `cyc.py`, `dmacmp.py`, `tmrcmp.py`, `swicmp.py` |
| Hardware realmente usado por cada jogo (item E) | as 20 ROMs agora existem, mas o levantamento (instrumentar cada motor para registrar o que cada jogo toca) não foi feito | levantar o uso de vídeo, som, DMA, timers, link, RTC, toque e microfone por jogo |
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
| `43031a6` | `build: capturas.sh ignora o fim de linha CRLF da base de hashes` |

## Como repetir no Windows

```sh
# shell MSYS2 MINGW64 (bash -l com MSYSTEM=MINGW64); SDL = a do projeto, em modo console
D=$PWD/build/tools/sdl2-mingw/SDL2-2.30.11/x86_64-w64-mingw32
SDL="$($D/bin/sdl2-config --cflags) $($D/bin/sdl2-config --static-libs | sed 's/-mwindows/-mconsole/')"
make test SYS=gb SDL="$SDL"                  # idem gbc, gba, nds; make test-roms SYS=... SDL="$SDL"
sh common/scripts/capturas.sh /pasta/de/trabalho docs/referencia                 # os 20 jogos (60 imagens); JOGOS="Red Yellow" restringe
MUT_MAKE_ARGS="SDL='$SDL'" MUT_SHARD=0/2 python common/scripts/mutation-check.py gba   # e 1/2, em paralelo
python docs/analise-referencias-2026-10-18/robustez/fuzz_rom.py --seed 1 --trials 24
# teste diferencial: ver as variáveis MGBA_DEFS, MGBA_LIBS, MELON_LIBS, OURS_LIBS e PN_TMPDIR no começo de docs/analise-referencias-2026-10-18/build.sh
```
