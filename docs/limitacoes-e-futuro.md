# Limitações e trabalho futuro

O que o projeto **não** faz, o que **não** foi verificado e o que seria o próximo passo. Nada aqui é escondido nas outras páginas; esta reúne tudo.

> Além das limitações abaixo, as revisões independentes de 18/10/2026 reproduziram **defeitos de código** (ROM truncada aceita, trava do save que pode
> falhar em silêncio, erros de gravação que não chegam à interface, comportamento indefinido na CPU do GBA, entre outros). Estão catalogados, com
> prioridade e estado, em [defeitos-conhecidos.md](defeitos-conhecidos.md). **Eles têm precedência sobre o resto deste documento na ordem de trabalho.**
> A quinta revisão (11/11/2026, no Windows, com as 20 ROMs) não achou P1 nem P2. Em 11/11/2026 também foram **corrigidos R2, R6 e C15** e mais dois defeitos (o DMA do Color com origem na VRAM e a espera do `--link` sem janela, que levava 156 s no Windows); sobra **um P3 aberto**, o destino do DMA do Color além de `9FFF` (N5-09). Cada limitação deste documento tem classe, plano e resultado em [roteiro-limitacoes-2026-11-11.md](roteiro-limitacoes-2026-11-11.md); os números estão em [conformidade-2026-11-11.md](conformidade-2026-11-11.md) e o catálogo, em [defeitos-conhecidos.md](defeitos-conhecidos.md#quinta-revisão-no-windows-11112026).

## O que nunca foi verificado

| Item | Situação |
| --- | --- |
| Som ouvido por uma pessoa | só há verificações numéricas (razão de RMS e espectro contra o mGBA e o melonDS, pico, corte, DC). Em 11/11/2026 foram gerados **20 WAVs nossos e 20 da referência** em `build/wav/` (30 s de cada jogo, mesma entrada) para alguém ouvir lado a lado |
| Controle físico | só o controle virtual do SDL; um controle real foi reconhecido pelo SDL em um teste, mas nenhum botão real foi apertado |
| Aparência do ícone na barra de tarefas, na pasta e na área de trabalho | os 20 ícones de origem (256×256) foram **vistos** em 11/11/2026 e estão corretos; a aparência do `.ico` embutido no `.exe` e na barra de tarefas do Windows não foi vista |
| Outras distribuições Linux e glibc mais antiga | só o Zorin OS 18 (Ubuntu 24.04, glibc 2.39) |
| Comparação com aparelhos reais | nenhum motor foi comparado com um console |
| Jogos terminados do começo ao fim | nenhum |
| Qualquer coisa depois da abertura de cada jogo | as capturas e as cenas contra o mGBA e o melonDS cobrem os **primeiros 1.400 quadros** (abertura, título, começo do jogo novo); "0,00% nos 20 jogos" vale para isso, não para o jogo jogado |
| No Windows: janela de verdade com os 20 jogos, troca de Pokémon entre duas janelas, `e2e` (o Xephyr é do Linux, não há equivalente), controle físico, Windows anterior ao 10 1803 | a suíte (`make test`, `make test-roms`), a mutação, os sanitizadores (clang) e as capturas rodam no Windows desde 11/11/2026; o resto não foi feito ([conformidade-2026-11-11.md](conformidade-2026-11-11.md)) |

## Por jogo

- **Quinta revisão, 11/11/2026, os 20 jogos** ([conformidade-2026-11-11.md](conformidade-2026-11-11.md)): capturas **60 de 60** iguais; cenas contra o mGBA e o melonDS a **0,00%** nos primeiros 1.400 quadros e, estendidas a 3.900 quadros com entradas, 0,00% no Game Boy, no Color e no GBA e até 0,74% no DS (fase de animação); 40 sessões sob ASan e UBSan com 0 relatórios; fuzz de ROM com 1.042 variantes sem queda nem travamento; janela real nos 20 jogos sem falha de som. **Fechados:** N5-10 (artefato do medidor e conteúdo de energização da WRAM) e N5-13 (defeito do melonDS em acesso desalinhado do ARM7, 15 de 15). **Aberto (P3):** o destino do DMA do Color além de `9FFF` (N5-09).
- **Salvar e continuar** foi verificado em todos os jogos (HeartGold, SoulSilver, White, White 2 e Platinum em 21/10/2026, nas três combinações com o melonDS: nosso grava e nosso lê, nosso grava e o melonDS lê, o melonDS grava e nosso lê; ver a matriz em
  [testes-e-verificacao.md](testes-e-verificacao.md#matriz-do-que-foi-verificado) e [conformidade-2026-10-21.md](conformidade-2026-10-21.md#salvar-no-jogo-e-continuar-nos-jogos-de-ds)).
- **Batalha do DS comparada com o melonDS:** a do White (primeiro combate, por roteiro) é inconclusiva: os primeiros quadros diferem 0 a 4% e depois divergem pelo RNG do combate; falta um jeito de igualar o RNG nos dois lados.
- **Crystal, caixa "Boy/Girl" (quadros 640/641):** era **artefato do medidor** (o limite de 256 capturas estourava e o relógio era livre); com os dois lados determinísticos, 217 de 241 quadros são iguais ao mGBA e o que sobra são glifos de 3 pixels a um passo de texto de diferença ([conformidade-2026-10-22.md](conformidade-2026-10-22.md#crystal-caixa-boygirl-quadros-640641-artefato-do-medidor)).
- **Color, APU, canal 2:** `ch2_init_reset_length_counter_timing_nr52_1` e `_2` (Gambatte) falham: dependem do `DIV` no instante em que o som liga (o `DIV` inicial do Color foi corrigido pelos testes de aparelho real e o `DIV` errado escondia a lacuna). Sem efeito conhecido em jogo.
- **Game Boy e Color, Gambatte:** 39 resultados só o mGBA passa (Color 30 e original 9: `speedchange` 9, `halt` 12, `dma` 5, `lcd_offset` 3, `sound` 4, `cgbpal_m3` 2 e `frame0`/`frame1_m3stat_count_1` 4: bordas de sub-ciclo, o nosso núcleo anda em ciclos de máquina; os 4 de `m0enable` foram corrigidos em 11/11/2026) e 201 só o nosso passa (Color 104, original 97); Color 1.434 acertos contra 1.360 do mGBA e original 826 contra 738 (11/11/2026, com a bateria rodando no Windows); nenhum aparece em jogo ([conformidade-2026-10-22.md](conformidade-2026-10-22.md#diferenças-que-restam)).
- **DS, infravermelho:** o cartucho com IR (HeartGold, SoulSilver, Black, White, Black 2, White 2) responde ao ID `0xAA` e repassa o comando `0x00` à memória de backup, como o melonDS; o resto do protocolo de IR (o Pokéwalker de fato) **não** existe.
- **Batalha jogada** só foi vista no Gold e no FireRed.
- **HeartGold:** o menu Start não abre no quarto, **e o melonDS faz o mesmo** ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): é comportamento do jogo.
- **Relógio igual ao PC:** não conferido no Silver (mesmo código do Gold e do Crystal); em Sapphire e Emerald só a varredura da ROM e testes sintéticos;
  nos jogos de DS só o Diamond (Cartão de Treinador).
- **Saves de DS criados antes de 18/10/2026** mostram a data de início "Jan. 01, 2000" no Cartão de Treinador (defeito do RTC já corrigido; a data
  é gravada no save na criação do jogo, então só um jogo novo mostra a data certa).
- **Troca entre janelas:** a **conexão** foi medida em 11/11/2026 em 14 pares de jogos diferentes (Red↔Blue, Gold↔Crystal, Ruby↔Sapphire, Ruby↔FireRed, FireRed↔LeafGreen... e a Time Capsule, com `--link-sock` comum): 0,2 a 0,9 s. A **troca jogada na tela** só foi feita de verdade em Red↔Red, Gold↔Gold e Ruby↔Ruby; batalhas por cabo não foram testadas.

## Limitações dos motores

| Sistema | Limitação |
| --- | --- |
| Game Boy | só MBC3 e MBC5; sem Color (Red, Blue e Yellow saem coloridos pela paleta que o Color aplica, mas o Yellow ocidental, nativo do Color, usa uma paleta única em vez das cores por tile) nem Super Game Boy (os tons do DMG são 0/85/170/255, os do mGBA 0/82/173/255; `POKE_DMG_GRAY=1` volta ao cinza); sem relógio do cartucho; STOP como NOP. A CPU, o timer, o DMA de OAM, o STAT e o bloqueio da VRAM e da OAM são por ciclo de máquina (Mooneye 60 de 75; o mGBA passa 57) |
| Game Boy Color | as paletas automáticas que o Color aplica a ROMs só de Game Boy original ficam no motor do Game Boy (Red e Blue); Time Capsule: as janelas conectam entre Red, Blue, Yellow e Gold, Silver, Crystal com o mesmo `--link-sock`, mas a troca de verdade não foi verificada; sem Mystery Gift; MBC1, 3 e 5 apenas; o destino de um DMA que passa de `9FFF` dá a volta para `8000` e o do mGBA não (N5-09). Mooneye 60 de 75 (o mGBA 55) |
| Game Boy Advance | sem EEPROM nem sensor solar; temporização por ciclo como a do mGBA (esperas por região, pré-busca, DMA, temporizadores, estol da VRAM: totais iguais nos programas aleatórios, cenas a 0,00%; o DMA **preempta** como o do mGBA (medido em 22/10/2026: 107 de 120 tamanhos iguais, 13 com uma transferência de diferença no limite da linha); o instante em que cada linha é desenhada, a janela vertical, o fundo ligado no meio do quadro e 36 registradores de vídeo são iguais aos do mGBA, medidos por programas de efeito raster; `r0` a `r3` depois de `CpuSet`/`CpuFastSet` e `MidiKey2Freq` em overflow seguem o BIOS substituto do mGBA, não o real, e não foram copiados); sem `SoundDriverGetJumpList` (precisa das rotinas do BIOS); batalha, HBlank, clima e sprites afins só vistos em jogo no FireRed; escritas no RTC ignoradas (exceto o status) |
| Nintendo DS | a temporização do barramento, das caches, do DMA, do SPI, do cartucho e das chamadas do BIOS é uma **opção desligada por padrão** (`POKE_DS_TIMING=1`; [temporizacao-do-ds.md](temporizacao-do-ds.md)): sem ela o jogo chega à abertura 25 a 35 quadros antes do melonDS e um DMA de HBlank muito longo perde menos disparos (não é perda para o jogador); com ela o boot dos nove jogos fica a no máximo 1 quadro do melonDS nos de quarta geração e dentro da resolução da medida (5 quadros) nos de quinta; a linha, o HBlank, os objetos pré-desenhados, o latch do `DISPCNT`, as pilhas de matriz, o `BOX_TEST`, a captura de tela e de som e o mixer seguem o melonDS; sem a FIFO de comandos do 3D com tempo; o modo 3 da FIFO de exibição e a fonte B da captura pela memória principal existem (a alimentada por DMA de modo 4 difere nos 11 últimos pixels de algumas linhas: barramento); o divisor e a raiz têm o bit de ocupado e a espera do melonDS; o registrador de depuração `0x04FFFA20` do NO$GBA devolve 0; tabelas de seno, altura e volume da BIOS do ARM7 por fórmula (iguais às do BIOS livre do melonDS; não conferidas contra um dump do BIOS real); Wi-Fi sem rede, microfone fictício, recursos do DSi ignorados; reinício por SWI 0 zera a RAM (o aparelho preserva parte); save de Flash de 512 KB para os nove jogos (como a tabela do melonDS) |
| Nintendo 3DS | **nenhum dos 8 jogos passa da primeira cena**; música **muda** (sem o decodificador de AAC) e sem os efeitos do DSP; **não roda em tempo real** (o X anda a ~25 quadros/s com o pool de threads); GPU sem névoa, gás, sombras, mapa de normais, cubemaps, LOD e texturas procedurais; `SETEND BE` é ignorado (os dados seguem little-endian); a rotação do Y2R é aceita, mas não aplicada; **nenhuma comparação de imagem ou de som com o Azahar**; sem AppImage nem `.exe`; testado só no Windows/MinGW-w64 ([sistemas/nintendo-3ds-pendencias.md](sistemas/nintendo-3ds-pendencias.md)) |

## Fora do escopo

macOS; save states; trapaças; gravação de vídeo; distribuição de ROMs, BIOS ou AppImages; Super Game Boy; Wi-Fi e infravermelho do DS;
EEPROM e sensor solar do GBA; no 3DS, a conexão entre janelas (sem fio local e StreetPass), a rede, a câmera, o microfone, o 3D
estereoscópico e o New 3DS (o motor do 3DS está em construção: [sistemas/nintendo-3ds.md](sistemas/nintendo-3ds.md)).

## Trabalho futuro

Em ordem aproximada de valor para o jogador:

0. ~~Corrigir os defeitos P1 de [defeitos-conhecidos.md](defeitos-conhecidos.md)~~ (carregamento de ROM e de save, erros de gravação, travamentos e aritmética indefinida do GBA, cabeçalho do ARM7) e rodar as suítes sob sanitizadores **com** vazamentos habilitados: **feito em 27/10/2026** ([conformidade-2026-10-27.md](conformidade-2026-10-27.md)); R2, R6 e C15 foram corrigidos em 11/11/2026 ([roteiro-limitacoes-2026-11-11.md](roteiro-limitacoes-2026-11-11.md)).
1. **Completar a verificação em jogo** dos jogos marcados com "—" na matriz: uma batalha em cada sistema e o relógio no
   Silver, Sapphire, Emerald e em mais um jogo de DS. (Salvar e continuar já está completo.) **Desde 11/11/2026 as 20 ROMs estão na máquina**; o que falta é o **roteiro** que leva cada jogo de novo até a batalha ou até a tela do relógio, com a mesma entrada e o mesmo relógio fixo (`--clock`) nos dois lados, e a igualdade do RNG de combate no DS.
2. **Ouvir o som** e, se preciso, ajustar volume e tabelas (DS); testar com um controle físico.
3. **ROMs de teste que faltam:** uma suíte de temporização do GBA (as de som e de temporização do Game Boy já são usadas: `dmg_sound`, `cgb_sound`, Mooneye, `mem_timing`).
4. **Fundir os núcleos do Game Boy e do Color** num motor só, com o modo Color ligado pelo cabeçalho. Ganho: cerca de 1.200 linhas a menos e um motor só para
   as ROMs de teste. Risco: mexe em Red, Blue e Yellow (já verificados) e muda os tipos de cartucho aceitos pelo motor do Game Boy (MBC1 e sem MBC
   passariam a ser aceitos). Critério para fazer: capturas idênticas para os três jogos e os testes de cartucho atualizados de propósito.
5. **Unificar os testes de controles de GBA e DS** com os do Game Boy numa suíte guiada pela tabela `BUTTONS` (hoje só Game Boy e Color compartilham).
6. **Conexão entre jogos diferentes** (Gold↔Crystal, Ruby↔Sapphire, Ruby↔FireRed) e batalhas por cabo; Time Capsule (as janelas já conectam com o mesmo `--link-sock`, medido em 27/10/2026; falta uma troca de verdade para confirmar).
7. **Precisão do DS:** a temporização do barramento e das caches (DS-27) **está feita como opção desligada por padrão** (decisão de 22/10/2026, porque deixa o carregamento mais lento): ver [temporizacao-do-ds.md](temporizacao-do-ds.md), que lista o que ficou igual e o que não foi medido (entrada de interrupção, disputa da memória principal, DMA longo, `IntrWait`). Falta a FIFO de comandos do 3D com tempo (DS-11). O 3D já é igual ao do melonDS nos testes.
8. **EEPROM do GBA** (se algum jogo futuro a usar) e Super Game Boy.
9. **Repositório git:** o histórico existe desde 21/10/2026 (branch `main`, criado com 82 commits: 15 da base e 67 das duas primeiras revisões de conformidade, em Conventional Commits e
   um por unidade de trabalho; ver [conformidade-2026-10-20.md](conformidade-2026-10-20.md#commits); a terceira revisão, de 21/10/2026, acrescentou 9 commits e os documentos: [conformidade-2026-10-21.md](conformidade-2026-10-21.md#commits)). Os próximos commits seguem a mesma regra. O `.gitignore` da raiz foi conferido num espelho. Se houver integração contínua, ela pode rodar `make test`, `make test-roms`, `make fuzz-clock` e `make capturas BASE=docs/referencia`.
10. **Decididos em 21/10/2026 e feitos em 22/10/2026:** o bit "ocupado" de `DIVCNT`/`SQRTCNT` e a FIFO de exibição do DS iguais ao melonDS; Red, Blue e Yellow **coloridos**; o ID do infravermelho do DS. **Decidido que não:** outros MBCs. **Barramento e cache do DS:** opção desligada por padrão (item 7).
    **Pendente:** a licença e regerar os AppImages. Detalhes em [guia-revisao-de-conformidade.md](guia-revisao-de-conformidade.md#9-decisões-do-usuário-registradas).
11. **Outras distribuições Linux:** testar em mais de uma e, se precisar, embutir mais bibliotecas.
12. **Integração contínua nos dois sistemas** (Linux e Windows): `make test`, `make test-roms`, `make capturas BASE=docs/referencia` e a mutação (`mutation-check.py` com `MUT_SHARD`, que **tem de falhar** quando um mutante é recusado: cinco estiveram recusados de 3/11 a 11/11 sem ninguém ver). Itens 9 e 12 se juntam.
13. **Portar ao Windows os roteiros que ainda são do Linux** (`savetest2.sh`, `continuar_ds.sh`, `walkcmp.sh`, `newgame_ds.sh`, `e2e`), como foi feito com `capturas.sh`, e refazer os executores de CPU, DMA, temporizadores e BIOS de `analise-referencias-2026-10-18/cpu/` (compilam, mas não foram rodados na quinta revisão).
14. **Fechar o P3 que sobrou da quinta revisão:** o modelo do destino do DMA além de `9FFF` (N5-09: o Gambatte `dma_dst_wrap_1` e `_2` só diferem no bit 5 do `HDMA3` e esperam resultados opostos; nenhum modelo simples passa os dois). R2, C15 e R6 foram corrigidos em 11/11/2026.
