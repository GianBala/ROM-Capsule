# Conformidade com as referências, terceira revisão (21/10/2026)

Pedido do usuário: uma **terceira** revisão de conformidade contra as referências (mGBA `9660a668…` para Game Boy, Color e GBA; melonDS `906e9eb…` para o DS), "para garantir que a experiência de quem joga seja a mesma". Esta é a continuação de
[conformidade-2026-10-20.md](conformidade-2026-10-20.md) (as duas primeiras); o roteiro seguido é o de [guia-revisao-de-conformidade.md](guia-revisao-de-conformidade.md). As ferramentas novas estão em
[analise-referencias-2026-10-18/](analise-referencias-2026-10-18/README.md) (pastas `gba/`, `cpu/gb/`, `cenas/` e `ds/`). Cada número abaixo está marcado como **medido** (rodei os dois lados), **derivado do código** (li a referência e o nosso código) ou **não verificado**.

## Resumo

- **Linha de base antes de mexer em qualquer coisa**: `run_all.sh 60` saiu **idêntico byte a byte** a `resultados-fuzz.txt`; os testes, as ROMs de teste, as capturas e o `docs-check` passavam (ver [verificações finais](#verificações-finais)).
- **Quatro correções de comportamento, todas com teste e mutante**: três no vídeo do GBA, achadas por um programa que escreve um registrador em X ciclos de cada linha (a novidade desta revisão), e uma no Game Boy Color (o `DIV` logo depois da BIOS).
- **O instante em que cada linha do GBA é desenhado é o do mGBA, ao ciclo** (medido: `BG0HOFS` e vários outros, X de 970 a 1012 ciclos; as diferenças aparentes eram fase do próprio medidor, ver [armadilhas](#armadilhas-aprendidas)).
- **DS, motor B (a tela de baixo)**: 11 famílias × 30 sementes, **0 pixels de diferença** com o melonDS (antes só o motor A era comparado).
- **Salvar no jogo e continuar, nos cinco jogos de DS que faltavam** (HeartGold, SoulSilver, White, White 2 e Platinum): o save que **o nosso motor grava abre no melonDS**, e o que **o melonDS grava abre no nosso**, nos cinco.
- **Defeito que não consegui resolver**: a caixa "Boy/Girl" do Crystal nos quadros 640/641 (ordem dos terços do mapa), ver [diferenças que restam](#diferenças-que-restam).

## Método

- **Programa que roda dentro do emulador** (`gba/rastprog.h`): o mesmo código de máquina ARM, na mesma IWRAM, nos dois lados. Espera o VCOUNT mudar, gasta X ciclos no temporizador 0 e escreve `linha × K` num registrador. A imagem mostra **em qual linha cada escrita passou a valer**, o que os
  testes de estado estático não enxergam. `rast_all.sh` varre X de 0 a 1200. Um trenó de 16 `NOP` (`RASPH_M`, `RASPH_O`) alinha a fase do laço nos dois lados.
- **Cenas aleatórias de jogo com cópias dos saves reais** (`cenas/walkcmp.sh`): 24 execuções de 60 quadros, nunca no save de verdade.
- **Salvar e continuar** (`cenas/continuar_ds.sh`, `cenas/salvar_hgss.sh`, `cenas/mash2.py`): cada motor grava o seu save pelo menu do jogo, com a **mesma linha do tempo de entradas** nos dois; depois o save de cada um é aberto nas três combinações (nosso grava e nosso lê; nosso grava e melonDS lê; melonDS grava e nosso lê).
- **Sanitizadores** (ASan e UBSan) nos testes dos quatro sistemas e nos 20 jogos com entradas aleatórias.

## O que mudou no código

### Game Boy Advance (3 correções)

| Defeito (nosso) | Como foi achado | Correção |
| --- | --- | --- |
| Escrever em `BG2X`/`BG3X` zerava também o contador Y do ponto de referência (e `BG2Y`/`BG3Y` o X) | `rast_all.sh` com `BG2X`, `BG2Y` e `BG3X` escritos no meio do quadro | cada escrita recarrega **só o seu eixo** (`ref_load` em `bus.c`); mutante `afim-ref-so-do-eixo` |
| A janela vertical era uma comparação direta `Y1 ≤ y < Y2` com os registradores do momento, então uma troca no meio do quadro valia na linha seguinte | `winv.h`: 12 cenários medidos no mGBA | a janela vertical é um **trinco**: liga na linha `Y1` e desliga na `Y2`, a cada linha (`win_on[2]` em `ppu_render_line`); uma troca no meio do quadro só vale quando a nova linha chega; mutantes `janela-*` |
| Ligar um fundo no `DISPCNT` no meio do quadro valia já na linha seguinte | `bgen.h`: 27 cenários | o fundo ligado **aparece 3 linhas depois (2 nos modos de bitmap)**; religar dentro de 2 linhas depois de desligar vale já; estado `bg_wait[4]`/`bg_reen[4]`, `bg_vis`, `next_y` e `ppu_dispcnt_hi`; 14 mutantes `fundo-*` |

Os 27 cenários de fundo foram medidos **derrotando o cache de linhas do mGBA** (ver [achados sobre as referências](#achados-sobre-as-próprias-referências)): escrevendo `BG3HOFS` entre as linhas, o mGBA redesenha de verdade. Sem isso a medida mostraria pixels velhos.
O teste do projeto passou de 537 para **588** verificações no GBA.

### Game Boy Color (1 correção)

- **`DIV` logo depois da BIOS do Color vale `0x1EAC`** (`sysclk = g->cgb ? 0x1EAC : 0xABCC` em `bus.c`). O mGBA usa `0x2F`; o valor do aparelho foi **calibrado pelos testes de aparelho real do Gambatte** (`div/start_inc_*_cgb04c`, que esperam o `DIV` em `1E`/`1F`): os valores vizinhos `0x1EA8` e `0x1EB0` falham. Mutante `div-inicial-color`; teste novo (GBC: 482 verificações).
- **Efeito na bateria Gambatte** (3.524 ROMs, medido): CGB 1.332 → **1.333** (passam 2 testes de `ch1` que o mGBA falha; 1 piora: `ch2_init_reset_length_counter_timing_nr52_2`, uma lacuna do APU do Color que o `DIV` errado escondia). Antes e depois, o mGBA fica em 1.360 (CGB) e 738 (DMG); o nosso DMG fica em 726.

## O que foi medido e **ficou igual** (sem mudar código)

| Área | Verificação | Resultado |
| --- | --- | --- |
| **GBA** instante de desenho da linha | `BG0HOFS`, `BG0CNT`, `DISPCNT` (forçado a branco e às janelas), `WIN0H`, `WININ`/`WINOUT`, `BLDALPHA`, `MOSAIC`, paleta, VRAM, OAM, `BG2P*`, modo 4: X de 0 a 1200 | **iguais em todo X**; `BG0HOFS` e vizinhos com X de 970 a 1012 iguais **a 1 ciclo** |
| **GBA** raster por DMA de HBlank | 17 alvos (registradores de vídeo, paleta, OAM, bloco afim de 4 palavras): `dmar_all.sh` | **17 de 17 iguais** |
| **DS** 2D do motor B (tela de baixo) | 11 famílias × 30 sementes (`ds/dsfuzz2d.h` com `-DDS2D_B`) | **0 pixels de diferença** (motor A inalterado) |
| **GB e GBC** HDMA por linha | 15 casos de HBlank: progresso do HDMA a cada linha (`cpu/gb/hdl*`) | **idêntico** em todos |
| **Jogos**, passeios aleatórios | 24 execuções × 60 quadros, cópias dos saves reais | quase tudo ≤ 0,5%; ver as duas exceções em [diferenças que restam](#diferenças-que-restam) |
| **`run_all.sh 300`** (300 sementes em vez de 60, executores reconstruídos) | todas as famílias | tudo igual, salvo os defeitos do mGBA já registrados e o limiar da mistura (abaixo) |
| **ASan e UBSan** | testes dos 4 sistemas (GB 379, GBC 482, GBA 588, DS 717) e **20 jogos** (3.000 quadros nos de Game Boy e Color; 1.400 nos de GBA e DS; entradas aleatórias) | **0 relatórios**, código de saída 0 |

**Limiar da mistura de cores do GBA: 8 → 9.** Com 300 sementes, 2 de 300 passaram do limiar 8 na família de mistura (nosso 5 bits contra os 8 bits do mGBA; a diferença chegou a 9 níveis de 255). Não é defeito: é a aritmética de 5 bits do aparelho. O `run_all.sh` continua com 8 (o resultado de 60 sementes não muda); `rast_all.sh` usa 9.

## Armadilhas aprendidas

Para quem repetir a medida (estão também no [guia](guia-revisao-de-conformidade.md#6-armadilhas-conhecidas)):

- **Fase do medidor**: a diferença de 3 ciclos entre o laço do mGBA e o do nosso motor parece uma diferença de renderização. `RASPH_O=3` alinha a fase; sem isso a primeira medida de `BG0HOFS` parecia errada por 3 ciclos.
- **Cache de linhas "sujas" do mGBA**: o mGBA reaproveita a linha anterior quando nenhum registrador que ele acompanha mudou, e o contador `enabled` do fundo **não entra** na conta; um fundo ligado no meio do quadro fica com pixels velhos. Escrever `BG3HOFS` entre as linhas obriga o redesenho.
- **`mref` tem janela padrão de ±6 quadros** (`--win`); os documentos antigos falam em ±120 ou ±150: passe `--win 120` (Game Boy) ou `--win 150` (DS).
- **`gb_run_frame` com o LCD desligado dura 2 quadros** no nosso motor e 1 no mGBA. Não afeta o jogo (o produto não conta quadros por tecla), mas um roteiro de teclas por quadro cai em outro instante. `cenas/frames_ours.c` usa 1 quadro, como o mGBA, só para comparar.
- **Save do DS gravado no meio do "Saving…"** é incompleto: o `.sav` já tem quase todos os bytes e o jogo o trata como inválido. Rode até a mensagem sumir (no Platinum, ~1.200 quadros depois do `YES`).
- **Save pré-existente muda a linha do tempo**: depois que um `.sav` é gravado, a próxima execução do mesmo roteiro já abre com "Continue" e tudo muda de lugar. **Apague o `.sav` de trabalho antes de cada tentativa.**
- **Botão direcional e toque precisam de duração**: `down` com 4 quadros às vezes não move o cursor; use `down:20` com 100 quadros de intervalo e toques de 15 a 20 quadros.
- **Cada `A` extra muda o resto da linha do tempo** (acelera a digitação do texto): meça o quadro em que um menu aparece **com as mesmas entradas** antes de pôr as próximas.

## Achados sobre as próprias referências

| Referência | Ponto |
| --- | --- |
| mGBA (GB) | falha o Mooneye `boot_div-dmgABCmgb` (o `DIV` inicial); no Color usa `0x2F` onde o aparelho dá `0x1EAC` (Gambatte) |
| mGBA (GBA) | o cache de linhas sujas não considera o contador `enabled` do fundo; mistura em 8 bits contra os 5 do aparelho (até 9 níveis); os defeitos de janela e de sprite já registrados na segunda revisão |
| mGBA (GB, HDMA) | ~7,5 ciclos de máquina por bloco (o nosso e o documento do aparelho: 8); +2 *dots* por bloco |

## Diferenças que restam

| Onde | Diferença | Estado |
| --- | --- | --- |
| **Crystal** (Game Boy Color), caixa "Boy/Girl" nos quadros **640/641** | a ordem em que os três terços do mapa são copiados difere: o jogo copia o mapa de fundo num ciclo de 3 quadros e a **fase** desse ciclo é outra | **não resolvido.** Medido: as contagens de interrupção são iguais (437 VBlank, 61.205 STAT, 117 timer) e o HDMA por linha também; não é HDMA nem contagem de VBlank. A primeira divergência no tempo é uma interrupção de timer, cerca de 100 *dots* de diferença (tempo do `IF` do timer e do `DIV`). A causa final não foi esgotada |
| **Red e Blue** nos quadros 960 e 1040 (passeio aleatório) | a tela de título mostra outro Pokémon | o título sorteia pelo `DIV`, e o `DIV` do mGBA no DMG é o de um modelo diferente; não é defeito nosso |
| **Gold, Silver e Crystal** nos quadros 400 e 640 | diferença na transição de cena | o roteiro pega a transição em fases diferentes (o Crystal em 640 é o caso da linha acima) |
| **Game Boy Color**, APU, canal 2 | `ch2_init_reset_length_counter_timing_nr52_2` (Gambatte) passou a falhar depois da correção do `DIV` | lacuna do APU do Color escondida pelo `DIV` errado; **não corrigida** (sem teste de jogo que a exerça) |
| **Game Boy e Color**, Gambatte `hdma` | 10 discordâncias, todas em *speed change* e em *wraps* | não investigadas além da classificação |
| **GBA**, DMA espalhado no tempo | o nosso DMA não distribui a transferência ao longo dos ciclos como o mGBA | **não medido** nesta revisão (só o raster por HBlank, que é igual) |
| **DS**, batalha | o primeiro combate do White (contra Cheren), por roteiro, nos primeiros quadros 0 a 4%; depois diverge pelo RNG da batalha | **inconclusivo**: 1 execução, 91 quadros, 56 acima de 0,3%; a comparação precisa de RNG igual nos dois lados |
| **DS**, infravermelho (HeartGold e Black/White) | o nosso `save_byte` ignora o prefixo `0x00` e funciona; falta o ID do IR (`0x08` → `0xAA`) | só o Pokéwalker usa; não feito |

**Estado em 22/10/2026** (detalhes em [conformidade-2026-10-22.md](conformidade-2026-10-22.md)): a caixa do Crystal era **artefato do medidor** (limite de 256 capturas estourado e relógio livre), e com os dois lados determinísticos 217 de 241 quadros são iguais; as linhas "Red e Blue" e "Gold, Silver e Crystal" ficam como estão. O APU do canal 2 e o `hdma`
seguem entre os 40 resultados do Gambatte que só o mGBA passa. O **DMA do GBA preempta** (medido: 107 de 120 tamanhos iguais, 13 com uma transferência de diferença no limite da linha; a linha acima, "não distribui", estava errada). O **ID do infravermelho foi feito**. A batalha do DS segue inconclusiva
(depende do tempo do barramento, DS-27).

## Salvar no jogo e continuar, nos jogos de DS

Antes desta revisão a coluna "Salvar e continuar" estava vazia para HeartGold, SoulSilver, White, White 2 e Platinum. Agora está preenchida ([matriz](testes-e-verificacao.md#matriz-do-que-foi-verificado)).
Em cada jogo: jogo novo por roteiro (nosso motor e melonDS **com as mesmas entradas**), salvar pelo menu do jogo, e abrir o save nas três combinações com só `A` e `Start` por 6.000 quadros. Em todos os cinco, as **três combinações continuam do mesmo ponto** (telas iguais a olho em quatro instantes por combinação: 2.500, 3.500, 4.500 e 5.990).

| Jogo | Roteiro (quadros aproximados) | Onde o save foi feito |
| --- | --- | --- |
| HeartGold e SoulSilver | `mash_ds.py` até ~6.900; sair do quarto com `right,right,up,up,left` em 7.100; a mãe; menu de toque, `SAVE` em (122, 72), `YES` em (226, 94). Nomes sorteados pelo roteiro (`Lonny`/`Brad` no HeartGold, `A`/`Dion` no SoulSilver) | em casa, depois de falar com a mãe |
| White | `mash_ds.py` até 8.950; `down:20` em 9.850 e `A` abre a caixa e escolhe o Tepig; duas batalhas; ~25.000 `x` abre o menu; toque em `SAVE` (183, 92); "Saving…". O melonDS precisou de uma linha do tempo própria (o `X` em 27.500) | depois da batalha, no quarto |
| White 2 | `mash_ds.py` até 4.300; nome: o teclado recusa mais de **4 dígitos** ("Numbers may contain only up to four digits"), então 3 toques em `DELETE` (148, 172) e `OK` (200, 172) em 4.640; `A` a cada 45 quadros até 12.100 (o rival recebe o nome padrão); `x` em 12.300 abre o menu; toque em `SAVE` (64, 92) em 12.450; `A` em 12.750 (`YES`) | quarto, em Aspertia |
| Platinum | `mash2.py` até 2.450; `A` em 3.800 e em 4.600; `down:20` em 4.800 e 4.900 e `A:8` em 5.050 (**NO INFO NEEDED**); toque na Poké Ball (128, 96) em 7.600 depois do prompt; `A` a cada 60 quadros até ~11.700; `start` em 12.400 confirma o nome do amigo; `A` até 17.400; `x` em 17.600, `down:20` em 17.800 e 17.900, `A:8` em 18.000 e 18.300 (`SAVE`, `YES`); `A` a cada 200 quadros até 21.400 | quarto, em Twinleaf |

O White 2 teve a única surpresa: a **primeira** execução do melonDS terminou durante o "Saving…" e o save dele estava incompleto (o nosso motor, ao abri-lo, começou um jogo novo); rodando 1.600 quadros a mais, o save saiu completo (diferia em 867 bytes do incompleto) e as três combinações continuaram. Não é defeito do nosso motor.
Os saves gravados pelos dois motores **não são idênticos** (medido: White 2, 10.967 de 524.288 bytes diferentes; Platinum, 487); não investiguei quais campos (nome sorteado pelo roteiro, horário e sementes são os candidatos), e cada motor abre o save do outro.

## Verificações finais

Resultados na [seção correspondente do guia](guia-revisao-de-conformidade.md#2-resumo-do-que-foi-feito) e em [testes-e-verificacao.md](testes-e-verificacao.md). Comparação com a revisão anterior:

| | 20/10/2026 | 21/10/2026 |
| --- | --- | --- |
| `make test` | GB 379, GBC 480, GBA 529, DS 715 | GB **379**, GBC **482**, GBA **588**, DS **717** (2.166 `ok:`, nenhuma falha) |
| `make test-roms` | GB 72/72, GBC 95/95, DS 23/23, GBA todas | **igual** |
| `make capturas BASE=docs/referencia` | IGUAIS | **IGUAIS** (60 imagens) |
| mutação | 235 defeitos (GB 41, GBC 52, GBA 53, DS 89), todos pegos | **256** (GB 41, GBC 53, GBA 73, DS 89), **todos pegos por teste**: os 21 novos são 20 do GBA (1 de `BG2X`/`BG3X`, 5 da janela vertical, 14 do fundo ligado no meio do quadro) e 1 do Color (`div-inicial-color`) |
| `make docs-check` | 0 problemas | 0 problemas |

A diferença de contagem entre o que o documento anterior dizia (GBA 529, DS 715) e o que a primeira medida desta revisão deu (GBA 537, DS 717), **antes** de qualquer mudança minha, bate com os dois últimos commits de teste da segunda revisão (`a06592a` e `7e19bbc`), feitos depois de o número ser escrito.

## Não verificado

Som ouvido por uma pessoa; qualquer comparação com aparelho real (a referência é emulador; a única exceção é o `DIV` do Color, calibrado por testes de aparelho real do Gambatte); batalhas até o fim; o resto do que já constava em [conformidade-2026-10-20.md](conformidade-2026-10-20.md#não-verificado),
**menos** salvar e continuar nos jogos de DS (agora verificado). Decisões do usuário que ainda não tinham sido tomadas nesta revisão e foram resolvidas em [22/10/2026](conformidade-2026-10-22.md): o bit "ocupado" do `DIVCNT`/`SQRTCNT` e a FIFO de exibição do DS (feitos); Red, Blue e Yellow coloridos (feito); DS-27 (opção desligada por padrão); outros MBCs (não). Continuam pendentes: a licença e regerar os AppImages.

## Como reproduzir

```sh
# executores (opções do cmake que faltam no README antigo: mGBA -DM_CORE_DS=OFF -DBUILD_GL=OFF -DBUILD_GLES2=OFF -DBUILD_GLES3=OFF -DUSE_ELF=OFF -DUSE_MINIZIP=OFF -DBUILD_UPDATER=OFF ; melonDS -DUSE_CCACHE=OFF)
docs/analise-referencias-2026-10-18/gba/rast_all.sh      # efeito raster (BG0HOFS etc.) com X de 0 a 1200
docs/analise-referencias-2026-10-18/gba/dmar_all.sh      # raster por DMA de HBlank
SCR=<pasta de trabalho> docs/analise-referencias-2026-10-18/cenas/continuar_ds.sh JOGO PASTA 6000   # continuar o save nas três combinações
```

## Commits

Nove commits, um por unidade de trabalho, mais o dos documentos:

1. `fix(gba)`: escrever em `BG2X`/`BG3X` recarrega só o contador X, e em `BG2Y`/`BG3Y` só o Y.
2. `fix(gba)`: a janela vertical liga em `Y1` e desliga em `Y2` a cada linha, como no mGBA.
3. `fix(gba)`: um fundo ligado no meio do quadro aparece 3 linhas depois (2 nos modos de bitmap).
4. `test(gba)`: efeito raster, janela vertical e atraso de habilitação de fundo contra o mGBA.
5. `test(gba)`: efeito raster por DMA de HBlank contra o mGBA.
6. `fix(gbc)`: o `DIV` logo depois da BIOS do Color vale `0x1EAC`.
7. `test(nds)`: diferencial 2D do motor B contra o melonDS.
8. `test(gb,gbc)`: medidores de HDMA por linha, de interrupções e de instruções, e comparação por quadro igual ao do mGBA.
9. `test(nds)`: roteiros de salvar no jogo e continuar o save nos dois motores.
