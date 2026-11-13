# Guia da revisão de conformidade com as referências (para uma quinta revisão)

Este guia explica **tudo o que foi feito** nas quatro revisões de conformidade (as duas de 20/10/2026, a de 21/10/2026 e o fechamento de lacunas de 22/10/2026), **como** foi feito e **quais parâmetros** considerar se o usuário pedir uma quinta. Quem for continuar (outra conversa,
outra pessoa) deve conseguir retomar só com ele, com [conformidade-2026-10-20.md](conformidade-2026-10-20.md), [conformidade-2026-10-21.md](conformidade-2026-10-21.md) e [conformidade-2026-10-22.md](conformidade-2026-10-22.md) (os resultados) e com a pasta [analise-referencias-2026-10-18/](analise-referencias-2026-10-18/README.md) (as ferramentas).

## 1. Para que serve e como ler

- **Objetivo do usuário:** que cada emulador do projeto (Game Boy, Game Boy Color, GBA, DS) se comporte como a sua **referência** (mGBA para os três primeiros, melonDS para o DS), "para garantir 100% de fidelidade à experiência de quem vai jogar".
  "100%" só vale onde a medida deu 0 de diferença; onde não deu, o documento diz quanto falta e por quê.
- **As exceções são as divergências de propósito** (defeitos da própria referência, tons do DMG, reamostragem do som...): estão em [conformidade-2026-10-20.md](conformidade-2026-10-20.md#divergências-de-propósito) e na [seção 8](#8-divergências-de-propósito-e-defeitos-das-referências) deste guia.
- **Ordem de leitura:** a seção 3 (regras do usuário, obrigatórias), a 4 (ambiente), a 5 (método), a 6 (armadilhas) e a 11 (roteiro). As seções 7 a 10 dizem o que já está coberto e o que falta.

## 2. Resumo do que foi feito

| Rodada | Pedido do usuário | O que foi coberto | Resultado |
| --- | --- | --- | --- |
| 1 (20/10/2026) | "preencher essas lacunas nos 4 consoles e garantir 100% de conformidade com a nossa referência" | vídeo (2D, 3D, sprites, janelas), som, temporização por ciclo de máquina do Game Boy e Color, APU, ROMs de teste de terceiros, cenas de jogo | 0 pixels de diferença nas famílias de vídeo (menos defeitos do mGBA e tons do DMG), Mooneye 60 de 75, som a 0,995 a 1,018 do nível da referência |
| 2 (20/10/2026) | "tirando as divergências de propósito, mais uma revisão para garantir que os códigos estão parelhos com as referências" | CPU e ciclos por instrução, memória e E/S, DMA, temporizadores, BIOS, 3D (testes de caixa, pilhas), captura de tela e de som, instante de desenho da linha, objetos pré-desenhados, mosaico, modos de fundo, mixer | ver [a seção da segunda revisão](conformidade-2026-10-20.md#segunda-revisão-20102026); 46 commits |
| 3 (21/10/2026) | "a terceira revisão de conformidade ... para garantir que a experiência de quem joga seja a mesma" | efeito raster do GBA (escrita de registrador em X ciclos de cada linha), janela vertical, fundo ligado no meio do quadro, DMA de HBlank, motor B do DS, HDMA por linha e interrupções do Game Boy, `DIV` do Color, salvar e continuar nos cinco jogos de DS que faltavam | ver [conformidade-2026-10-21.md](conformidade-2026-10-21.md); 4 correções, 5 commits de ferramentas e testes |
| 4 (22/10/2026) | "mande as opções de decisão e depois que eu escolher, cubra 100% todas as lacunas" | as decisões da seção 9 (cores do Game Boy, bit "ocupado" do divisor, FIFO de exibição, ID do infravermelho), a fase de leitura do vídeo, o HALT e a troca de velocidade do Game Boy e do Color, o raster dos demais registradores e a preempção de DMA do GBA, quadriláteros côncavos e o título do Black 2 e do White 2 no DS, e o Crystal 640/641 | ver [conformidade-2026-10-22.md](conformidade-2026-10-22.md); 17 commits (9 correções ou recursos, 8 de testes e ferramentas) |

Números finais (22/10/2026, depois do fechamento de lacunas): `make test` 393 (GB), 501 (GBC), 588 (GBA) e 745 (DS) verificações; `make test-roms` GB 72/72, GBC 95/95, DS 23/23, GBA todas; capturas dos 20 jogos **IGUAIS** à referência (a de Red, Blue e Yellow regerada de propósito: saem coloridos);
ASan e UBSan limpos nas suítes e nos 20 jogos (3.000 quadros nos de Game Boy e Color, 1.400 nos de GBA e DS, com entradas aleatórias); mutação com 294 defeitos plantados (GB 50, GBC 65, GBA 73, DS 106), **todos pegos por teste** (um do DS por tempo esgotado); Gambatte: Color 1.455 (1.435 até 12/11/2026 e 1.449 até 13/11/2026) e original 826 acertos (1.404 e 790 antes das correções N5-17 a N5-19 de 11/11/2026); `make docs-check` com 0 problemas. (Os números da terceira revisão eram 379, 482, 588 e 717, e 256 defeitos, GB 41, GBC 53, GBA 73, DS 89; os da segunda, 379, 480, 529 e 715, e 235 defeitos.)

## 3. Regras de trabalho do usuário (valem sempre)

Estas regras vêm de pedidos feitos durante as revisões. **Releia antes de qualquer ação.**

- **Responder em português do Brasil.**
- **Commits:** **um commit por unidade de trabalho**
  (uma funcionalidade, uma correção, um refactor), sem misturar mudanças não relacionadas; título em Conventional Commits (`feat`, `fix`, `refactor`, `perf`, `test`, `docs`, `build`, `ci`, `chore`), resumo em minúsculas, no presente da terceira
  pessoa ("corrige", "adiciona"), sem ponto final, numa linha só. Antes de escrever, olhar o `git log`: se já houver outra convenção, vale a dele.
- **Nunca tocar nos saves reais do usuário** (`~/.local/share/poke*-native/`). Toda ferramenta usa **cópias** (`--save` num arquivo de trabalho, `SAVE=` nos scripts de cena). Para provar que nada foi tocado, de dentro de `~/.local/share`:
  `sha256sum -c <pasta>/saves-usuario.sha256` (cópia durável em `~/Documents/Code/Pokemon-Native-commits/baseline-saves-2026-10-18/`, com um backup dos arquivos). As diferenças esperadas são `pokediamond-native/settings.cfg`, anterior às revisões, e `pokered-native/pokemon-red.sav`, regravado em 21/10/2026 às 00:52 quando o próprio usuário abriu o Red (só a área de rascunho de sprites, `0x0040–0x03FB`, mudou; os dados do jogador, `0x2598–0x3523`, são idênticos ao backup). Se outra diferença aparecer, confira o horário do arquivo contra o das ferramentas antes de concluir qualquer coisa.
- **Nunca `make clean`** (apaga o `appimagetool` e as ROMs de teste baixadas).
- **Nunca commitar ROMs, AppImages, binários, `build/`, `dist/`, saves ou credenciais** (o `.gitignore` da raiz já bloqueia). As ROMs de teste de terceiros (Gambatte, Mealybug Tearoom: GPLv2) ficam só na pasta de trabalho.
- **Não mexer no repositório REA** (`~/Documents/Code/rea`): ele tem o `alvo/` (27 GB de ROMs, nunca commitar) e duas wheels soltas (`python_xlib`, `six`) que aguardam a confirmação do usuário para serem apagadas.
- **Não editar** `docs/analise-2026-10-18.md`, `docs/analise-codigo-2026-10-18.md` e `docs/evidencias-2026-10-18/` (pertencem a outra sessão).
- **Sem subagentes** nestas tarefas. Matar processos **por PID** (um `pkill -f padrão` pode matar o próprio shell). O harness bloqueia `rm` com variável de shell (use diretórios novos) e `sleep` solto (use `until` em segundo plano).
- **Relatar com honestidade:** o que foi medido, o que foi derivado do código, o que não foi verificado. Nunca afirmar medição que não foi feita.
- **Mudanças fora do pedido** (por exemplo, produto: cores, MBCs, licença) são **decisões do usuário**: perguntar, não decidir.

## 4. As referências e o ambiente de trabalho

### 4.1 Versões usadas

| Referência | Versão usada | Para quê |
| --- | --- | --- |
| mGBA | clone raso de `https://github.com/mgba-emu/mgba.git`, commit `9660a668f2093cb4aba5983f52bebf8878dc5b8b` (17/10/2026) | Game Boy, Game Boy Color, GBA (só a biblioteca, sem Qt nem SDL) |
| melonDS | clone raso de `https://github.com/melonDS-emu/melonDS.git`, commit `906e9ebb27da8c6a715cd7abab4abfe8a8d29427` (24/08/2026, versão 1.1) | DS (só o núcleo, renderizador por software, sem JIT) |

O melonDS usado tem **uma alteração local sem efeito**: um `fprintf` de depuração em `GPU3D_Soft.cpp` guardado por uma variável de ambiente (`DBGTEX`). As opções do `cmake` e a compilação dos executores
`mref` (mGBA) e `mref_ds` (melonDS) estão em [revisao-fidelidade-2026-10-18/README.md](revisao-fidelidade-2026-10-18/README.md). Se uma versão nova da referência for usada, **refaça a linha de base** (seção 11, passo 1) antes de comparar.

### 4.2 Pasta de trabalho

A pasta de trabalho (`SCR` nos scripts) fica **fora do repositório** e é **efêmera**: pode sumir entre conversas. Tudo o que vale ficou em `docs/analise-referencias-2026-10-18/` (e subpastas `ds/`, `gba/`, `gb/`, `cpu/`, `cenas/`), mais
as ferramentas de [revisao-fidelidade-2026-10-18/](revisao-fidelidade-2026-10-18/README.md). Para recriar:

| Pasta | Conteúdo |
| --- | --- |
| `SCR/ref/` | `mgba/` (clone), `build/` (cmake), `mref.c` e `mref` (executor sem janela do mGBA) |
| `SCR/melon_ref/` | `src/` (clone), `build/`, `mref_ds.cpp`, `mref_ds` |
| `SCR/bin_all/` | saída de `docs/analise-referencias-2026-10-18/build.sh` (todos os executores do teste diferencial) |
| `SCR/cpufuzz/`, `gbfuzz/`, `dsfuzz2/` | cópias de trabalho de [cpu/gba](analise-referencias-2026-10-18/cpu/README.md), `cpu/gb` e `cpu/ds` |
| `SCR/dsfuzz3/` | cópia de trabalho de `ds/` (vídeo, 3D, captura, tempo da linha, efeito raster, temporizadores do DS), com ganchos de ambiente de depuração |
| `SCR/fid/` | scripts de cenas de jogo ([cenas/](analise-referencias-2026-10-18/cenas/)); espera `../ref/mref` e `../melon_ref/mref_ds` ao lado |
| `SCR/asan_tree/` | cópia do projeto compilada com sanitizadores (`asan_run.sh`, `asan_long.sh`); ressincronizar com `rsync -a --delete $PN/systems/ systems/` antes de rodar |
| `SCR/units/units.git`, `ug.sh`, `splitc.py` | repositório "sombra" onde cada unidade foi commitada enquanto o `.git` do projeto não tinha commits (ver seção 13) |

Variáveis dos scripts: `SCR` (a pasta de trabalho), `PN` (o projeto; padrão `~/Documents/Code/Pokemon-Native`), `MGBA` e `MELON` (as referências, para o `build.sh`). Requisitos: `cc`, `g++` (C++17), `cmake`, `ninja`, Python 3 com `numpy` e `Pillow`, SDL2 (para compilar os jogos).

### 4.3 ROMs de teste de terceiros

Baixadas por scripts do próprio projeto (`systems/*/scripts/fetch-*.sh`, com SHA-256 fixo): Mooneye, Blargg, dmg-acid2 e cgb-acid2, jsmolka (GBA), rockwrestler (DS). Rodam em `make test-roms`. As de Gambatte e Mealybug Tearoom
(GPLv2) foram usadas só na pasta de trabalho (`suites/`), para medir, e **não** devem ser commitadas.

## 5. Método

### 5.1 Princípios

1. **A referência é um oráculo, não uma fonte de código.** O mGBA (MPL-2.0) e o melonDS (GPL-3.0) foram **lidos** para entender o comportamento e **executados** para medir; o código do projeto foi escrito aqui. O projeto ainda não tem LICENSE.
   (Ver a ressalva jurídica na [seção 9](#9-decisões-do-usuário-registradas).)
2. **O critério de aceitação é a diferença medida** entre os dois lados com a mesma entrada, não a leitura do código. "Parece igual" não vale.
3. **A referência também erra.** Antes de acusar o motor, validar a referência (ela abriu o Red em modo Super Game Boy, o Yellow em modo Color, com volume 0; o melonDS começou à meia-noite de 1/1/2000; vários defeitos próprios estão listados na seção 8).
   Onde a referência é sabidamente errada ou o aparelho é desconhecido, a regra adotada foi: **seguir o aparelho quando ele é conhecido; seguir a referência quando é indefinido**, e registrar a divergência.
4. **Compare o instante, não só o estado.** Testes de estado estático (60 sementes de registradores) davam 0 de diferença enquanto o motor desenhava a linha 48 ciclos cedo demais. Só programas que escrevem registradores em instantes escolhidos da linha mostraram isso.
5. **Toda correção vira teste de unidade** com o valor medido na referência, e **todo comportamento novo ganha um mutante** que o teste precisa pegar.

### 5.2 O ciclo de cada achado

1. **Medir** com o teste diferencial da área (tabela da seção 5.3) e achar uma família, uma semente ou um programa que difere.
2. **Isolar:** reduzir ao menor caso (fixar parâmetros por variável de ambiente, imprimir a primeira instrução divergente, despejar memória e comparar por região, montar imagens lado a lado e a máscara de diferença, testar cada operação separada).
3. **Entender** lendo o código da referência e, se houver, a documentação do aparelho; **decidir**: defeito do motor, defeito da referência, ou artefato do harness (a causa mais frequente de "diferença" foi o harness: fase do quadro, DTCM, escritas de 8 bits na VRAM, leituras de 16 bits que a referência não implementa).
4. **Implementar** no lugar certo (um defeito do motor se corrige em `systems/<sistema>/src`, nunca em cópia; algo comum, em `common/src`).
5. **Provar:** o teste diferencial volta a 0; escrever o teste de unidade com o valor medido; rodar `make test`, `make test-roms`, **`make all-games`** e `make capturas BASE=docs/referencia` (ver armadilhas).
6. **Plantar um mutante** em `systems/<sistema>/mutations.py` e rodar `common/scripts/mutation-check.py <sistema> <nome>`; se escapar, falta um teste.
7. **Commitar uma unidade** (correção e testes juntos; ferramentas e documentos em commits separados).

### 5.3 Os tipos de verificação e onde estão as ferramentas

| Verificação | O que faz | Ferramentas (em `docs/analise-referencias-2026-10-18/`) |
| --- | --- | --- |
| Vídeo por estado aleatório | gera registradores, VRAM e OAM (no DS 3D, comandos de geometria) por semente; roda numa ROM ociosa nos dois lados; compara as imagens (limiar 0) | `build.sh`, `run_all.sh N`, `cmp.py`, `mk_idle.py`, `gba/`, `gb/`, `ds/` |
| Som | mesmo estado de registradores e dados; razão de RMS e correlação do espectro, com o **mesmo passa-altas de 28 Hz** nos dois lados | `cmp_audio.py`, `*afuzz*` |
| Captura de som e de tela do DS | compara a memória capturada (bit a bit) | `ds/acap*`, `ds/cap2d*`, `ds/cap3d*`, `cmpacap.py`, `cmpcap.py` |
| BOX, POS e VEC_TEST do DS | compara os registradores de resultado depois de matrizes aleatórias | `ds/box3d*`, `cmpbox.py` |
| Programas aleatórios de CPU | ARM, Thumb, SM83 e ARMv5; compara registradores, memória e **ciclos** a cada passo | [cpu/](analise-referencias-2026-10-18/cpu/README.md) |
| DMA, temporizadores, E/S, BIOS | mesmo estado aplicado nos dois lados; compara resultado, ciclos, IF | [cpu/](analise-referencias-2026-10-18/cpu/README.md), `ds/tmr*`, `cmptmr.py` |
| Programas dentro do emulador | um laço do ARM9 (copiado para a ITCM) mede o período da linha e do HBlank, ou escreve BG0HOFS e a OAM X ciclos depois de cada mudança de VCOUNT | `mk_timing.py`, `mk_raster.py`, `ds/tim*`, `ds/ras*`, `cmptim.py` |
| Efeito raster do GBA (21/10) | o mesmo programa ARM na IWRAM dos dois lados escreve um registrador de vídeo X ciclos depois de cada mudança de VCOUNT (X de 0 a 1200); vale também com DMA de HBlank | `gba/rastprog.h`, `gba/rast_*`, `gba/dmar*`, `gba/winv*`, `gba/bgen*` |
| HDMA por linha, interrupções e instruções do Game Boy (21/10) | progresso do HDMA a cada linha; instante de cada entrada nos vetores de interrupção; instrução por instrução com o tempo; comparação por quadro com 1 quadro mesmo com o LCD desligado | `cpu/gb/hdl*`, `hdt_*`, `vb_*`, `it_*`, `cenas/frames_*` |
| Salvar e continuar no DS (21/10) | cada motor grava o save pelo menu do jogo com a mesma linha do tempo; o save de cada um abre nos dois | `cenas/continuar_ds.sh`, `cenas/salvar_hgss.sh`, `cenas/mash2.py` |
| ROMs de terceiros | Mooneye, Blargg, acid2, jsmolka, rockwrestler; Gambatte e Mealybug só medidos | `make test-roms`, `mooneye_mgba.c`, `gb/runsuite.py` |
| Cenas de jogo | as mesmas entradas nos dois lados; para cada quadro nosso, o melhor quadro da referência numa janela de ±150 (DS e GBA) ou ±120 (GB) | [cenas/](analise-referencias-2026-10-18/cenas/) (`cmp_ds.sh`, `cmp_game.sh`, `walkcmp.sh`, `newgame_ds.sh`, `sbs.py`) |
| Testes de unidade | codificam os valores medidos na referência | `systems/*/tests/engine_test.c` |
| Mutação | planta defeitos conhecidos numa cópia e confere que os testes falham | `common/scripts/mutation-check.py`, `systems/*/mutations.py` |
| Sanitizadores | ASan e UBSan nos testes e nos jogos | `SCR/asan_tree` (ver 4.2) |

### 5.4 Parâmetros usados

| Parâmetro | Valor |
| --- | --- |
| Sementes por família de vídeo | 60 (mais, 100 a 300, ao isolar uma diferença) |
| "Iguais" no vídeo | menos de 0,1% dos pixels com diferença acima do limiar; **limiar 0** (pixel a pixel), 8 só onde a linha da tabela diz (mistura de 5 contra 8 bits no GBA, tons do DMG) |
| Programas de CPU | 6.000 por modo no DS; milhares por região de memória no GBA e no GB (o número exato de cada execução não foi registrado) |
| DMA | 1.500 sementes por processador no DS |
| Temporizadores | 6.500 programas (GBA); 200 sementes por processador (DS) |
| Estol da VRAM (GBA) | 6.000 programas |
| BOX, POS e VEC_TEST | 2.300 sementes |
| Captura de tela e de som | 100 e 60 sementes por família |
| Cenas de jogo | 1.400 a 6.000 quadros, um ponto a cada 100 a 300 quadros; janela de busca ±150 quadros (DS, GBA) |
| Quadros do harness de vídeo | 4 de aquecimento, a escrita dos registradores e 3 quadros antes de ler a imagem |
| Som | razão de RMS nosso/referência e correlação do espectro; valores obtidos: razão de 0,995 a 1,043 e espectro de 0,99 a 1,000 (não há limiar fixo; a diferença de 3 a 5% em ruído branco é o reamostrador e foi aceita) |

### 5.5 Técnicas de isolamento que funcionaram

- **Ganchos de ambiente** nos geradores e executores (`TXMODE`, `NOMAT`, `MTXOP`, `CAPSB`, `CAPSRC`, `D2_MODE`, `D2_LAYERS`, `DAFIXPER`, `DAMAXCH`, `ACAPPER`, `RASX`, `NOGO`, `FORCE`): fixam um parâmetro para achar qual operação causa a diferença.
- **Despejar memória** nos dois lados e comparar por região (`CAPDUMP`, `DMPREG`) e descobrir o padrão (as duas primeiras linhas, um bloco de 16 KB, só os bytes de uma palavra).
- **Imagens lado a lado** (`cenas/sbs.py`) com a máscara de diferença; **histogramas** das diferenças (desvio constante = fase; múltiplos = prescaler).
- **Reproduzir o gerador em Python** para imprimir a configuração de uma semente.
- **Variar um instante** (o X do programa de efeito raster) e classificar cada resultado como "linha atual" ou "linha seguinte": mostra a fronteira exata.

## 6. Armadilhas conhecidas

| Onde | Armadilha |
| --- | --- |
| Todas | **`make capturas` usa os binários que já existem**: rode `make all-games` antes, ou o "IGUAIS" não vale. Compare uma imagem nova com a referência (mGBA, melonDS) **antes** de regenerar a impressão digital |
| Todas | **Não use `rm`, `sleep` nem `pkill -f`** do jeito comum (ver seção 3); comandos longos devem ir para segundo plano com a saída em arquivo; o `mutation-check.py` só imprime no fim quando a saída é um arquivo |
| mGBA | abre o Red em modo Super Game Boy (imagem 256×224) e o Yellow em modo Color; use `--dmg` no `mref` para forçar o modo do Game Boy original; o volume começa em 0 (`volume=256`); taxas de 65.536 Hz (GBA) e 131.072 Hz (GB) |
| mGBA | para o Game Boy precisa do logo da Nintendo na ROM para o `mCoreFind` aceitar |
| melonDS | começa à meia-noite de 1/1/2000 (use `RTC.SetDateTime`); saída de som a 48.000 Hz; o 3D exige viewport definido e a FIFO esvaziada (rode quadros entre os comandos, por exemplo a cada 24) |
| melonDS | **`RunFrame` termina no fim da linha 262**; o do nosso DS, no começo do VBlank. Executores que dependem de fase incluem `sys.c` e avançam o nosso motor até depois do HBlank da linha 262 |
| melonDS | trata o início do código do ARM9 em 0x4000 a 0x7FFF da ROM como área segura e o sobrescreve: ponha o código de teste a partir de 0x8000 |
| melonDS | só implementa algumas leituras de registrador em 32 bits (a de 16 devolve 0); escritas de 8 bits na VRAM não valem do mesmo jeito dos dois lados; o BIOS livre difere do real (por isso as chamadas de BIOS do DS não são oráculo) |
| DS (nosso motor) | a DTCM em 0x03000000 esconde a WRAM compartilhada de um harness que lê pelo barramento da CPU: use `dma_rd` e `dma_wr`; `nds_load` trava o arquivo de save (use um caminho por processo ao rodar em paralelo) |
| GBA | o gerador de vídeo não pode deixar o mapa de um fundo de texto cruzar 64 KB; quadriláteros côncavos geram diferença irreal; `CgProg.words` tem 64 entradas |
| Mutação | a troca é exata e precisa aparecer **uma única vez**; se o código mudou, a mutação é recusada; a base precisa passar; rode depois de mudar testes |
| Sanitizadores | ressincronize `asan_tree` com `rsync` antes; compile cada jogo com `CFLAGS` dos sanitizadores; `detect_leaks=0` nos jogos longos |
| Contagem de testes | os totais da documentação são as linhas `ok:` de `make test SYS=<sistema>` (some `engine_test`, `input_test`, `link_test`) |
| Jogos | o nome da ROM tem espaços: sempre entre aspas (`"$ROM"`) |
| GBA (raster) | a fase do laço do medidor difere em 3 ciclos entre o mGBA e o nosso motor (`RASPH_O=3`); o cache de linhas sujas do mGBA deixa pixels velhos (escreva `BG3HOFS` entre as linhas para forçar o redesenho) |
| `mref` | a janela de busca padrão é de **±6** quadros (`--win`); os documentos falam em ±120 e ±150: passe `--win`. **`--win 0` mais `--dump` compara o quadro EXATO e grava o quadro exato do mGBA** (sem isso o `--dump` grava o melhor da janela, não a sequência); uma janela grande esconde diferenças de 2 a 4 quadros, como as que um aperto curto (4 quadros) revela: no Yellow do Color o `A` de 4 quadros caía numa fresta e dava 6,33%, e com apertos de 30 quadros deu 0,00% exato (`cenas/salvar_continuar.sh` aceita `JANELA=0`). **Causa do adiantamento de 2 a 4 quadros do nosso título→menu** (medida em 12/11/2026): o `gb_run_frame` do produto deixa um quadro com o **LCD desligado** durar 2 quadros (não há VBlank), e a abertura do Yellow tem alguns; com o `cenas/frames_ours.c` (1 quadro por quadro, `--win 0`) o título e o menu ficam em **0,00% no quadro exato** em 1250, 1310, 1400, 1440 a 1448, 1450, 1451, 1453, 1454, 1456, 1460 e 1500. **Resto, medido em 12/11/2026 com a mesma ferramenta e `--win 0` (o nosso quadro q+s contra o do mGBA em q; vale o s que dá mais quadros idênticos)**: na abertura animada o nosso relógio fica **atrás** do mGBA por 1 quadro (quadros ~300 a 540), 2 (540 a 660), 3 (660 a 780) e 4 (800 a 1040, 117 de 120 quadros idênticos com s=4), e o piscar do Pikachu (82 pixels nos olhos; 126→102→38→102→126 de pixels escuros por rajada) chega **1 quadro depois** no nosso (1434 contra 1433, 1437 contra 1436 etc.); o título e o menu respondem ao `A` no mesmo quadro nos dois, então um roteiro de teclas a partir do título não sente isso. Não depende do `DIV` inicial (`--sysclk 0x2F04` não muda). **Causa achada (12/11/2026): a definição de quadro quando o LCD liga e desliga, não o motor.** O desvio crescia cerca de 1 quadro a cada 150 a 250 na abertura porque o mGBA reinicia o prazo do quadro (70.224 ciclos) no instante em que o LCD é desligado (a escrita que o desliga não termina o quadro), e o `frames_ours` terminava o quadro `T_PER_FRAME` ciclos depois do fim do anterior: a cada liga e desliga da abertura (4 em 420 quadros, 10 em 850) ele partia um quadro em dois e ganhava 1 a mais. Com **`cenas/frames_ours.c --regra-mgba`** o quadro **exato** do Yellow (motor do Color) fica idêntico em 1.197 de 1.200 quadros (300 a 1.499; os 3 restantes, 808, 840 e 842, são 12 a 20 pixels de um elemento pequeno em movimento) e a piscada do Pikachu deixa de atrasar; no Red (motor do Game Boy, `mref --dmg`) os quadros 300 a 419 passaram de 75 para 120 de 120 e os 780 a 899 de 107 para 117 (os 3 restantes, 870, 878 e 886, diferem em tons de cinza, 85 contra 82 e 170 contra 173, e não em posição). Nenhuma mudança no produto: o `gb_run_frame` com o LCD desligado durando 2 quadros só muda em que quadro um aperto de tecla cai, não o que o jogo faz |
| Game Boy | `gb_run_frame` com o LCD desligado dura 2 quadros (o mGBA, 1): para comparar por quadro use `cenas/frames_ours.c`; para **escrever na RAM do jogo** (ligar um evento, disparar o voo do próprio jogo) e salvar pelo menu use `cenas/frames_poke.c`; a troca Red↔Blue ou Red↔Yellow jogada na tela é `cenas/troca_gb1.sh [Blue ou Yellow]` (o lado da mesa de cada janela não é fixo; o menu Start da sala de troca tem RESET no lugar de SAVE; a RAM do Yellow tem deslocamento de −1) |
| Save do DS | rode até o "Saving…" sumir (um save gravado no meio é incompleto e o jogo o trata como inválido) e **apague o `.sav` de trabalho antes de cada tentativa** (com um save, o roteiro cai em "Continue" e a linha do tempo muda) |

## 7. O que foi coberto e o que não foi

Legenda: **igual** = 0 de diferença medido; **±** = diferença conhecida e explicada; **não** = não verificado.

| Área | GB e GBC (contra o mGBA) | GBA (mGBA) | DS (melonDS) |
| --- | --- | --- | --- |
| CPU e ciclos | igual em programas SM83; `make test-roms` 72/72 (original) e 95/95 (Color), Mooneye incluído; Gambatte: Color 1.435 e original 826 acertos contra 1.360 e 738 do mGBA, e 38 resultados que só o mGBA passa (bordas de sub-ciclo) | igual (ciclos, esperas, pré-busca) | igual (6.000 programas, ± defeitos do melonDS); **sem** cache e barramento (DS-27, decisão: não fazer) |
| Memória e E/S | igual (DMG; CGB ± simplificações do mGBA) | igual | máscaras de leitura iguais; `DIVCNT`/`SQRTCNT` com o bit de ocupado e a espera (±1 tick); ± registradores iniciais (AUXSPICNT, ROMCTRL, matriz de recorte) |
| DMA | HDMA e GDMA igual; progresso do HDMA por linha igual (15 casos de HBlank); ± 8 contra ~7,5 ciclos por bloco; Gambatte `dma`: 6 resultados só do mGBA (HDMA em torno da troca de velocidade, `dma_dst_wrap_2`, `dma_vram_read`) | igual (95% das configurações plausíveis; o resto, DMA de contagem 0); raster por DMA de HBlank igual (17 alvos); **preempção** de DMA medida: 107 de 120 tamanhos iguais, 13 com uma transferência de diferença no limite da linha | 1.498/1.500 e 1.500/1.500; ± custo de barramento |
| Temporizadores | igual (Mooneye) | 6.500/6.500 | IF e controle idênticos; contadores a poucas contagens |
| Vídeo 2D | igual (± defeito do mGBA) | igual (± defeitos do mGBA); instante de desenho da linha igual ao ciclo (raster de 14 registradores, X de 0 a 1200); janela vertical e fundo ligado no meio do quadro iguais | igual; linha no HBlank, latch do `DISPCNT`, objetos pré-desenhados, mosaico de OBJ; **motor B** igual (11 famílias × 30 sementes) |
| Vídeo 3D | não se aplica | não se aplica | igual (18 famílias, BOX/POS/VEC_TEST, pilhas; quadriláteros côncavos: 8 famílias, 0 diferenças); ± FIFO e `GXSTAT` com tempo (DS-11) |
| Captura de tela | não se aplica | não se aplica | igual (fonte B pela VRAM, modo de exibição 3 e fonte B pela FIFO escrita pelo ARM9); fonte B pela FIFO alimentada por DMA de modo 4: só os 11 últimos pixels de algumas linhas (barramento, DS-27) |
| Som | igual em nível (1,003 a 1,018); APU e Blargg iguais | nível 0,995 a 1,000; ± início do ruído | captura bit a bit; mixer, partida de canal e PSG iguais; ± reamostrador |
| BIOS | não se aplica | igual (custo e resultado) | **não** comparado (o BIOS livre do melonDS não é oráculo) |
| Saves | os saves reais abrem no mGBA; save e continuar verificados | ida e volta com o mGBA nos 5 jogos | Flash de 512 KB; salvar e continuar verificados nos nove jogos; nos cinco últimos (HeartGold, SoulSilver, White, White 2, Platinum) nas **três combinações** com o melonDS ([conformidade-2026-10-21.md](conformidade-2026-10-21.md#salvar-no-jogo-e-continuar-nos-jogos-de-ds)) |
| Cenas de jogo | Red, Blue, Yellow, Gold, Silver, Crystal: poucos quadros acima de 0,5% (transições); **Crystal 640/641** (caixa "Boy/Girl"): era artefato do medidor (com os dois lados determinísticos, 217 de 241 quadros iguais) | 0,00% em todos os pontos | nove jogos, 3.000 quadros: Diamond, Pearl, HeartGold e SoulSilver sem ponto acima de 0,3%; Platinum 1, White 1, Black 4, Black 2 2 e White 2 4 (até 1,42%, fase de animação); título do Black 2 e do White 2 (o "Kyurem"): igual; batalha do White: inconclusiva (RNG, DS-27) |
| Som ouvido, aparelho real, jogos até o fim | **não** | **não** | **não** |

## 8. Divergências de propósito e defeitos das referências

A lista completa, com os números, está em [conformidade-2026-10-20.md](conformidade-2026-10-20.md#divergências-de-propósito) e em [achados sobre as próprias referências](conformidade-2026-10-20.md#achados-sobre-as-próprias-referências). Em resumo:

- **Defeitos do mGBA que não foram copiados:** tile espelhado cortado pela borda de uma janela; sprite de prioridade de fundo aparecendo onde não devia; sprites escurecidos com a janela de OBJ e a mistura; ruído do GBA com o registrador de deslocamento a 15 passos; ciclo a mais em gravações na SRAM e em `SWP`; padrão de energização da RAM de onda; barramento da SRAM desligada.
- **Defeitos do melonDS que não foram copiados:** `LDRH` desalinhado e `SWP` sem rotação; `STM` com a base na lista; leitura de `PC` + 8 com deslocamento por registrador; `EORS` com `LSR` ímpar mapeado para `ROR`; flag C de `MUL` indefinida; só captura de som dos mixers; leituras de 16 bits de alguns registradores.
- **Diferenças de propósito do nosso lado:** tons do DMG 0/85/170/255 (iguais ao resultado do `dmg-acid2`), mistura do GBA em 5 bits, reamostragem para 44.100 Hz com passa-altas de 28 Hz, DS com CPU ideal (sem cache nem barramento).
- **Achados da terceira revisão sobre as referências** ([detalhes](conformidade-2026-10-21.md#achados-sobre-as-próprias-referências)): o mGBA falha o Mooneye `boot_div-dmgABCmgb` e usa `DIV` inicial `0x2F` no Color (o aparelho: `0x1EAC`, pelos testes do Gambatte); o cache de linhas sujas do mGBA ignora o contador `enabled` do fundo; a mistura de 8 bits do mGBA difere até 9 níveis da de 5 bits do aparelho (limiar 9 no `rast_all.sh`); HDMA do mGBA com ~7,5 ciclos por bloco.
- **Onde o aparelho é indefinido**, ficou o comportamento da referência (erro de pilha do 3D que ainda lê e grava, `VEC_TEST` fora de −1,0 a 1,0), dito no documento.

## 9. Decisões do usuário registradas

Registradas em 21/10/2026 e **implementadas em 22/10/2026** (onde a resposta mudou depois, a linha diz). Quando for mexer de novo, perguntar antes se algo mudou.

| Item | Decisão | Notas para quem for implementar |
| --- | --- | --- |
| `DIVCNT`/`SQRTCNT` do DS (bit "ocupado") | **Igualar ao melonDS** → **feito** (`aa608df`) | Escrever o controle ou um operando liga o bit 15; a conclusão vem 18 ciclos do barramento depois no modo 32/32 e 34 nos outros (36 e 68 do ARM9), 13 (26) na raiz; o resultado só aparece ao fim (a conta vencida é completada quando um registrador é lido ou escrito: `div_sync`/`sqrt_sync` em `sys.c`); só os bits 0 e 1 de `DIVCNT` guardam o que se escreve, e o 14 e o 15 são refeitos. Medido com uma ROM do ARM9 (`mk_divtime.py`): ±1 tick do laço de leitura contra o melonDS, resultados iguais |
| Captura de tela com fonte B pela memória principal e modo de exibição 3 do DS | **Igualar ao melonDS** → **feito** (`993b229`) | `DISP_MMEM_FIFO` (0x04000068, 16 pixels circulares), `DISPCNT` bits 16 a 17 = 3, `DISPCAPCNT` bit 25 e DMA de modo 4 (uma palavra a cada 8 pixels, avaliado por linha em `ev_line`; a FIFO volta ao começo no VBlank). Modo 3: 3 famílias × 60 sementes, 0 pixels de diferença; fonte B pela FIFO: 300 de 300 iguais; DMA de modo 4 alimentando a FIFO: só os 11 últimos pixels de algumas linhas (barramento, DS-27). Executores: `ds/cap2d.h` (`CAPFIFO`, `CAPDMA`) e a família `T_FIFO` do gerador 2D |
| Jogos de Game Boy coloridos (Red, Blue, Yellow) | **Sim**: pintar a saída do motor original com a paleta automática do Color pelo título → **feito** (`f9d2970`) | `DMG_PAL="fundo sprites0 sprites1"` em `Pokemon-<Jogo>/game.conf` (RGB555, quatro cores por paleta) chega ao motor como `GAME_DMG_PAL`; `ppu_palette_init` monta `g->shade[3][4]`; `POKE_DMG_GRAY=1` volta aos tons de cinza (as comparações com o mGBA e as ROMs de teste usam isso). O link entre os três é preservado. **Limite:** o Yellow ocidental é nativo do Color (cores por tile); a paleta única dele é uma aproximação. As capturas de referência de Red, Blue e Yellow foram regeradas depois de ver as imagens |
| DS-27 (temporização do barramento e do cache do DS) | Em 21/10/2026 a primeira resposta foi "não fazer"; **revista em 22/10/2026: fazer, como opção desligada por padrão** → **feito** | `POKE_DS_TIMING=1` (`systems/nds/src/timing.h`); desligada, o carregamento fica como era. Sem copiar código do melonDS (GPL-3.0): só medição por caixa-preta (diferencial de tempo por instrução, ROMs de DMA, SPI e cartucho, custo de cada chamada do BIOS). Boot dos nove jogos a no máximo 1 quadro do melonDS (4ª geração) e dentro da resolução de 5 quadros (5ª). Detalhes, o que ficou igual e o que não foi medido em [temporizacao-do-ds.md](temporizacao-do-ds.md) |
| Outros MBCs do Game Boy (GB-10) | **Não** | Fora do escopo dos seis jogos |
| Licença do projeto | **Decidir depois** | Sem LICENSE, o padrão legal é "todos os direitos reservados". Nenhum código do mGBA ou do melonDS foi copiado, mas o comportamento foi **estudado lendo o código deles**: se for publicar, peça uma opinião jurídica sobre a independência, principalmente por causa da GPL-3.0 do melonDS |
| Regerar os AppImages (`make appimages`) | **Sem resposta** | Os de `dist/` são de 18/10 e não têm nenhuma das correções. Fazer só com o ok do usuário; guardar uma cópia dos antigos |
| `alvo/` e as wheels soltas no REA | **Sem resposta** | Não apagar nada sem o ok do usuário |

## 10. Pendências técnicas já identificadas

Além das decisões acima:

- **Robustez (27/10/2026):** feita; sobram R2 (trava do save sem aviso), R6 (som a 0,1x) e C15, e as verificações em jogo que faltam (batalha no GBA e no DS; relógio no Silver, Sapphire e Emerald; troca real pela Time Capsule). Ver [conformidade-2026-10-27.md](conformidade-2026-10-27.md).
- **DS-11:** FIFO de comandos do 3D com tempo e `GXSTAT` com tempo (hoje os comandos executam na hora).
- **DS-27, o que sobrou** (lista completa em [temporizacao-do-ds.md](temporizacao-do-ds.md#o-que-não-está-igual)): entrada e saída de interrupção, `IntrWait` com o flag já ligado, disputa da memória principal entre ARM9, ARM7 e DMA, concorrência da CPU com DMA de HBlank/VBlank, paradas periódicas do DMA longo (±1,5%), ARM7 com código na VRAM ou no cartucho do GBA.
- **DS, valores de repouso:** `AUXSPICNT` (0x8000 no melonDS, 0 no nosso), `ROMCTRL` (0x20000000 contra 0) e a matriz de recorte inicial (zero contra identidade); o estado de 0x027FF880/884 (7 e 6 no nosso, 0 no melonDS) é o que o firmware real deixa.
- **DS, resíduos:** 2 de 1.500 sementes de DMA (um DMA de HBlank longo, que a opção `POKE_DS_TIMING=1` aproxima, e a leitura do registrador de depuração `0x04FFFA20` do NO$GBA, que ninguém usa); contadores dos temporizadores a poucas contagens. O Kyurem do título do Black 2 e do White 2 **não reproduz mais** (0 de 148 quadros acima de 0,3% em 22/10/2026).
- **GBA:** registradores r0 a r3 sujos depois de `CpuSet`/`CpuFastSet` e `MidiKey2Freq` em overflow são o resíduo do **BIOS substituto do mGBA** (sem o BIOS real não há o que conferir; não copiado); `SoundDriverGetJumpList` é impossível sem as rotinas do BIOS; os **programas de efeito raster** cobrem 36 registradores (14 na terceira revisão, 22 em 22/10/2026, X de 0 a 1200, e por DMA de HBlank); o DMA **já preempta** (o texto antigo, "roda inteiro de uma vez", estava errado).
- **GB e GBC:** saída do `HALT` e `STOP` com fração de ciclo de máquina; Gambatte (38 resultados só o mGBA passa: `speedchange` 9, `halt` 12, `dma` 4, `lcd_offset` 3, `sound` 4, `cgbpal_m3` 2 e `frame0`/`frame1_m3stat_count_1` 4; os `m0enable` foram corrigidos) e Mealybug Tearoom (ambos falham, renderizadores por linha).
- **Cenas:** batalhas do GBA e do DS não foram comparadas com sucesso (a do White, por roteiro, é inconclusiva por causa do RNG); salvar e continuar nos cinco jogos de DS que faltavam **foi verificado** em 21/10/2026.
- **Em aberto desde a terceira revisão:** o canal 2 do APU do Color (`ch2_init_reset_length_counter_timing_nr52_*`, depende do `DIV` no instante em que o som liga); o `gb_run_frame` de 2 quadros com o LCD desligado. **Fechados em 22/10/2026:** a caixa "Boy/Girl" do Crystal (artefato do medidor) e o ID do infravermelho do DS.

## 11. Roteiro para a próxima revisão

1. **Linha de base.** Recrie a pasta de trabalho (seção 4), compile as referências nas versões da seção 4.1, rode `build.sh` e `run_all.sh 60` e confira que o resultado **é igual** a [resultados-fuzz.txt](analise-referencias-2026-10-18/resultados-fuzz.txt). Se não for, descubra a causa (versão, ambiente) antes de seguir.
2. **Escolha o alvo.** Candidatos, em ordem de valor para o jogador: (a) DS-11 e o que sobrou do DS-27 (seção 10), as únicas decisões de 21/10/2026 que sobraram; (b) as pendências da seção 10; (c) **ampliar** as famílias existentes (mais sementes, programas mais longos, novas combinações de bits; o motor B do DS e o raster do GBA já foram feitos na terceira revisão);
   (d) rodar as mesmas verificações contra **versões novas** das referências; (e) as áreas "não" do mapa da seção 7.
3. **Para cada área, defina as dimensões a medir** antes de escrever código: estado estático, **instante** (quando o jogo escreve), **fase** do quadro, **meio do quadro** (escritas no meio da linha), **casos de erro** e comportamento indefinido, **estado inicial** depois do boot, **ciclos**, **compatibilidade de save**, **desempenho**.
4. **Siga o ciclo da seção 5.2** e as regras da seção 3. Registre achados que sejam defeitos da referência (seção 8) em vez de copiá-los.
5. **Feche com as verificações finais** (seção 12) e atualize: [conformidade-2026-10-20.md](conformidade-2026-10-20.md) (ou um documento novo da revisão, com a data), [resultados-fuzz.txt](analise-referencias-2026-10-18/resultados-fuzz.txt), a lista de mutantes, os números de [testes-e-verificacao.md](testes-e-verificacao.md) e [limitacoes-e-futuro.md](limitacoes-e-futuro.md).
6. **Registre o que não foi medido** com a mesma honestidade das seções 7 e 10.

## 12. Verificações finais (como repetir)

```sh
cd ~/Documents/Code/Pokemon-Native
make test                                            # 4 sistemas; conte as linhas ok: de cada um
make test-roms                                       # baixa as ROMs de teste na primeira vez
make all-games && make capturas BASE=docs/referencia # recompile ANTES; deve dar IGUAIS
common/scripts/mutation-check.py gb|gbc|gba|nds      # em segundo plano; só imprime no fim
make docs-check
# sanitizadores: ressincronize SCR/asan_tree e rode asan_run.sh e asan_long.sh
# saves: cd ~/.local/share && sha256sum -c <pasta>/saves-usuario.sha256
```

## 13. Histórico de commits

O `.git` do projeto não tinha commits até 21/10/2026. Durante as revisões, cada unidade foi commitada num repositório **sombra** (21 commits na primeira rodada e 46 na segunda, mais a base). Em 21/10/2026 o histórico foi criado no repositório do projeto: **15 commits que dividem a base** (raiz, código comum, cada emulador, os jogos, a documentação e as ferramentas) e, por cima, os 67 das duas revisões, com as mesmas mensagens, autor e datas (82 na criação). A série também está como patches em
`~/Documents/Code/Pokemon-Native-commits/` (com um `LEIA-ME.txt`). **A partir daqui, os commits vão direto para o `.git` do projeto** (o repositório sombra deixou de ser a fonte); detalhes em [conformidade-2026-10-20.md](conformidade-2026-10-20.md#commits).

**Terceira revisão (21/10/2026):** 9 commits direto no `.git` do projeto (4 correções: `BG2X`/`BG3X`, janela vertical, fundo ligado no meio do quadro, `DIV` do Color; 5 de ferramentas e testes: raster, DMA, motor B do DS, medidores do Game Boy e roteiros de salvar e continuar) e 1 de documentos; a lista está em [conformidade-2026-10-21.md](conformidade-2026-10-21.md#commits).

**Fechamento de lacunas (22/10/2026):** 17 commits direto no `.git` do projeto (9 correções ou recursos e 8 de testes e ferramentas), mais os dos documentos; a lista está em [conformidade-2026-10-22.md](conformidade-2026-10-22.md#commits).

## 14. Quinta revisão, no Windows (6 a 11/11/2026)

Resultado e achados em [conformidade-2026-11-11.md](conformidade-2026-11-11.md). O que muda para quem for repetir:

- **Sem WSL nem Linux:** shell MSYS2 MINGW64 para compilar e CLANG64 para ASan e UBSan (o `gcc` do MinGW não os tem, e o ASan do Windows não detecta vazamentos). `make test`, `make test-roms`, `capturas.sh` (com `JOGOS="..."` para quem não tem as 20 ROMs), `mutation-check.py` (com `MUT_MAKE_ARGS` e `MUT_SHARD=K/N`) e o teste diferencial (variáveis `MGBA_DEFS`, `MGBA_LIBS`, `MELON_LIBS`, `OURS_LIBS` e `PN_TMPDIR` do `build.sh`) rodam lá; os testes usam `common/tests/testcompat.h`.
- **Armadilhas novas:** (1) a `libmgba` e o `mref` têm de ser compilados com os **mesmos** `DEFINES` (`ENABLE_DEBUGGERS` muda o layout de `struct mCore`); (2) o melonDS compilado com o GCC 15 do MinGW **difere** do compilado com o g++ 13 do Linux em `DS3DC sombras côncavos` (19 de 60 sementes; o Linux dá 0 contra o nosso motor): confira um resultado estranho do oráculo compilando-o também no Linux; (3) quando o texto de um mutante envelhece o `mutation-check.py` imprime "RECUSADA" no meio de centenas de linhas e só sai com código 1 no fim da execução, que dura horas (cinco estavam assim desde o refactor de 3/11 e ninguém viu): **leia a lista de recusadas** e rode o script em integração contínua; (4) um programa nativo do Windows não recebe `N:/c/...` convertido pelo MSYS: use `cygpath -m`; (5) o `/tmp` fixo das ferramentas virou `PN_TMP`.
- **ROMs:** na rodada de 6/11 só existiam Red, Yellow, FireRed, HeartGold, Platinum e White 2; em 11/11 as outras 14 foram copiadas de uma pasta local de ROMs para `Pokemon-<Jogo>/rom/` e as capturas (60 de 60), as cenas, o fuzz de ROM e os sanitizadores foram feitos nos 20. O que exige roteiro de jogo (relógio, batalha, salvar no jogo) segue "não verificado".
- **Fim de linha:** no Windows o checkout deixa os `SHA256SUMS` com CRLF; um CR literal dentro de um script também é descartado pelo bash do MSYS2 (use `'\015'` e, no Bash tool, `chr(92)` ao gerar o texto).
