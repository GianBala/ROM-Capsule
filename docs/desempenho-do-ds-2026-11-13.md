# Desempenho do DS contra o DeSmuME do RetroArch (13/11/2026)

O usuário notou que o turbo do RetroArch com o DeSmuME rende mais que o do nosso DS e pediu que se descobrisse o porquê e se corrigisse **sem risco de mudar o comportamento**. Este documento registra o
que se mediu, o que o código do DeSmuME faz diferente, o que foi mudado no nosso motor e como se provou que a saída não mudou. A parte do turbo (indicador, som, desenho pulado) está em
[turbo-2026-11-13.md](turbo-2026-11-13.md).

## Resumo

- O turbo do RetroArch deste PC é **ilimitado** (`fastforward_ratio = 0.000000`, `fastforward_frameskip = false`, no `retroarch.cfg`). O multiplicador dele é a velocidade bruta do núcleo, e o núcleo do DeSmuME
  (com as opções do usuário: interpretador, `advanced_timing`, 512x384) rodou a **7,0x a 7,4x** os primeiros 3000 quadros do HeartGold; o nosso DS fazia **4,9x a 5,0x**.
- O RetroArch não faz nenhum truque: o resultado é o mesmo com a flag de avanço rápido ligada ou desligada, e ele desenha todos os quadros. O núcleo do DeSmuME é que é cerca de 1,4x mais rápido que o
  nosso nas duas metades do trabalho (desenhar, ~42% do tempo dele, e emular o processador).
- Com as mudanças abaixo o nosso DS passou, nos mesmos trechos, de 4,9x para **6,1x no HeartGold (+24%)**, de 3,9x para 4,5x no Platinum (+13%) e de 2,4x para 2,6x no White (+9%), com a **saída
  idêntica** à de antes em todos os quadros testados. Ainda não alcança o DeSmuME (7,2x no HeartGold): a diferença caiu de 1,45x para ~1,2x, e o resto está sobretudo na emulação do ARM (ver "O que não foi feito").

## Medição

Mini-hospedeiro libretro (carrega a `desmume_libretro.dll` do RetroArch com o `DeSmuME.opt` do usuário e roda quadros sem limite de tempo, sem vídeo e sem áudio) contra o nosso motor em modo
`--headless`, nos mesmos primeiros 3000 quadros do HeartGold, 3 tentativas cada, PC livre:

| | Quadros/s | Multiplicador (nativo = 59,8) |
| --- | --- | --- |
| DeSmuME (núcleo do RetroArch) | 420 a 441 | 7,0x a 7,4x |
| Nosso DS antes | 292 a 304 | 4,9x a 5,1x |

Variando o frameskip do DeSmuME (0, 4 e 9: 7,0x, 10,2x e 11,4x) estima-se que ele gasta ~42% do tempo desenhando; o nosso, pelo perfil, ~44%. A flag de avanço rápido que o RetroArch passa ao núcleo
não muda nada (7,0x com e sem).

## Onde o nosso tempo ia

Perfil (`gprof`, descontado o custo da própria instrumentação) dos mesmos 3000 quadros: **composição do 2D ~44%** (`render_engine_line`, `draw_text`, objetos), **emulação do ARM ~41%**, 3D ~6%,
escalonador ~5%, som ~2%. É a abertura do jogo, onde o 3D pesa pouco; dentro do jogo a conta muda.

## O que o código do DeSmuME faz diferente

Lido o código do núcleo libretro (`libretro/desmume`, commit de 20/09/2026; o `Makefile.libretro` usa `-O3` no padrão):

| Ponto | DeSmuME | Nosso (antes) |
| --- | --- | --- |
| Decodificar a instrução ARM | tabela `arm_instructions_set[2][4096]` indexada por 12 bits (`armcpu.h:51`), uma função por variante (`arm_instructions.cpp:869`) | `arm_exec`: cascata de comparações de máscara (7 só no ARM9) antes do `switch` |
| ARM9 e ARM7 | `armcpu_exec<PROCNUM>` e `_MMU_read32` são *templates*: cada CPU vira código próprio | um código só, com `is9` e `tmode` testados a cada acesso |
| Buscar instrução | inline, duas comparações e leitura direta da RAM (`MMU.h:786`) | função em outro arquivo (`mem.c`), ~260 milhões de chamadas em 3000 quadros |
| Desenho do 2D | laços por *template* para cada modo (`GPU.h:1474`), SSE2, ponteiro de tile resolvido **uma vez por tile** (`GPU.cpp:4621`) | tradução de endereço da VRAM, teste de espelhamento e de modo de cor **por pixel** |
| Flags | `-O3` | `-O2` |

Uma hipótese que **não** se confirmou: que a chamada de função entre arquivos (`nds_fetch32`) fosse a causa. Compilar com `-flto` sozinho não mudou nada (4,97x contra 4,93x).

## O que foi mudado

Só mudanças cuja equivalência se consegue provar, em `systems/nds`:

1. **`cpu.c`, `arm_exec`:** os sete padrões especiais (BX, BLX, CLZ, QADD e afins, SMUL e afins, LDRD/STRD, BKPT) exigem os bits 27 a 25 da instrução em `000`; um guarda
   `((op >> 25) & 7) == 0` pula as comparações nas outras classes.
2. **`ppu.c`, `draw_text`:** a linha de um tile (4 bytes em 16 cores, 8 em 256) começa alinhada ao próprio tamanho, então cabe numa página de 16 KB; a tradução de endereço da VRAM é feita uma vez por
   linha de tile em vez de por pixel, o teste de modo de cor sai do laço de pixels, e uma linha de tile toda zero vira transparente de uma vez. Página não mapeada continua valendo 0.
3. **`ppu.c`, `compose_line` (extraída de `render_engine_line`):** com `(bldcnt & 0x3F3F) == 0` (nenhum alvo de mistura), `composite()` devolve sempre `c1`; então só a camada de cima importa e ela é achada
   percorrendo **camada por camada** e preenchendo só os pontos sem dono, em vez de ponto por ponto. Com mistura, o laço antigo segue igual.
4. **`system.mk` do DS:** `-O3` só para o DS (um `CFLAGS` dado na linha de comando, como o dos sanitizadores, continua valendo).

Não foi feito, de propósito: o despacho do ARM por tabela de 4096 entradas, que seria o maior ganho no processador mas é uma reescrita grande e arriscada para a precisão que o motor já tem.

## Como se provou que a saída não mudou

Ferramentas em [analise-referencias-2026-10-18/equivalencia-ds](analise-referencias-2026-10-18/equivalencia-ds/README.md).

- **Hash de tudo, quadro a quadro.** `dsdigest` roda cada ROM por 6000 quadros com entrada determinística e relógio fixo e faz o hash das duas telas, do som e dos registradores das duas CPUs. As 9 ROMs de DS
  e a `rockwrestler` deram **hash idêntico** ao do código de antes, em todos os pontos de controle e no final, com `-O2` e com `-O3`. O próprio comparador foi conferido: duas execuções do código antigo dão hash
  igual, e versões deliberadamente quebradas (guarda do ARM, ordem dos nibbles do 4 bits, prioridade de objeto, um bit de cor) mudam o hash em pelo menos um jogo cada.
- **Provas direcionadas.** Guarda do ARM por força bruta nas 2^32 instruções nos dois processadores (0 divergências); `composite()` sem alvo de mistura, 54,5 milhões de combinações (0); `draw_text` novo contra
  o antigo em 20 milhões de linhas aleatórias (0); `compose_line` novo contra o antigo em 10 milhões de linhas, com janela, 3D, objetos e mistura (0).
- **Suítes do repositório (já com `-O3`).** `make test-sys` do DS: 1103 verificações, 0 falhas (`input_test`, `frontend_test`, `engine_test`); `make test-roms-sys`: 23 de 23 testes das ROMs de terceiros; capturas
  dos 9 jogos (27 imagens) **idênticas** à base `docs/referencia`; compilação sem nenhum aviso com `-Wall -Wextra`, em `-O2` e `-O3`.
- **Sanitizadores.** O código novo sob ASan e UBSan (clang): HeartGold, Platinum, White, Black 2 e Diamond por 2000 quadros, mais 1 milhão de linhas aleatórias de `draw_text` e 500 mil de
  `compose_line`: 0 relatórios e 0 diferenças.
- **Mutação.** Os 158 mutantes do DS mais os comuns que se aplicam a ele (262 no total): 262 pegos, 0 escaparam, 0 recusados. Nenhum dos textos que os mutantes trocam deixou de existir nos arquivos
  que mudaram.

**Limites:** nos 6000 quadros de abertura dos 9 jogos nenhum usa janela do 2D (medido: `com_janela=0`), então a máscara de janela só é coberta pelas provas direcionadas; e o corpus é a abertura e o
começo de cada jogo, não uma partida longa. A equivalência vale para o que foi exercitado e para as provas; não é uma prova formal do motor inteiro.

## Resultado de velocidade

Velocidade bruta (`--headless`, sem janela nem áudio), primeiros 3000 quadros de cada jogo, 3 tentativas, um jogo por vez no PC (carga de CPU de 14 a 23% por outras sessões durante a medição):

| Jogo | Antes (`-O2`) | Código novo, `-O2` | Código novo, `-O3` (o que a build do DS usa agora) |
| --- | --- | --- | --- |
| HeartGold | 4,90x | 5,32x (+8%) | **6,09x (+24%)** |
| Platinum | 3,92x | 4,05x (+3%) | **4,45x (+13%)** |
| White (3D pesado) | 2,40x | 2,56x (+7%) | **2,62x (+9%)** |

O ganho é maior onde o 2D pesa mais (a abertura do HeartGold) e menor no White, onde o 3D domina; o 3D não foi mexido. É a velocidade do motor sozinho: o turbo na janela também depende do que
[turbo-2026-11-13.md](turbo-2026-11-13.md) descreve (composição pulada, som, apresentação), e o ganho aqui se soma a isso. Numa medição anterior, com o PC mais livre e antes da última mudança, o
HeartGold chegou a 5,8x.

## No mapa do jogo (HeartGold)

O mapa é o que o usuário mais joga e onde o turbo "mal passa de 2x". Medido numa **cópia** do save do usuário (o original não é tocado), andando em quadrado depois de fechar o menu, 3700 quadros, com um
perfilador por amostragem (uma thread lê o ponteiro de instrução do motor a cada ~1 ms; não instrumenta o código):

| Parte | Desenho normal | Desenho pulado (como o turbo) |
| --- | --- | --- |
| ARM (interpretador e memória) | 61% | 89% |
| 3D | 21% | 6% |
| 2D | 14,5% | ~0% |
| Escalonador e som | 3% | 4% |

- **O gargalo no mapa é o interpretador do ARM, não o 3D.** O 3D é ~21% e o `plot_point` (rasterizador) sozinho 11%, espalhado por dezenas de linhas (nenhuma passa de 1,5%): mesmo de graça, o 3D daria no máximo 1,26x.
- Pular o desenho leva o mesmo mapa de 2,1x para 3,1x sem janela. Na janela de verdade (drivers `dummy`, som em tempo real) com o código novo: `--speed 2` 2,04x, `--speed 4` 2,68x, `--speed max` 2,77x.
- **O DeSmuME do RetroArch, na mesma cena** (mesmo save, mesmas teclas, a imagem conferida) **faz 1,91x**, mais devagar que o nosso (2,1x): os 7,2x contra 5x da abertura não valem para o mapa.
- Os `.exe` e AppImages já gerados não têm o desenho pulado nem estas otimizações; o turbo no mapa só melhora depois de regenerá-los.

## O que não foi feito

- **Despacho do ARM por tabela** (a tabela de 4096 entradas do DeSmuME). É o maior ganho que resta: a emulação do ARM é ~41% do tempo na abertura e 61% (89% com o desenho pulado) no mapa. Mas é uma reescrita grande do
  interpretador e não dá para provar equivalente com a mesma folga das mudanças acima; ficou de fora por decisão do usuário.
- **3D.** Não foi tocado. O teto de ganho é pequeno (ver acima) e o `plot_point` não tem linha dominante.
