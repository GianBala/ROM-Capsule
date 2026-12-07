# Ajustes do frontend (vários motores): feitos em 3/11/2026

Quatro ajustes pedidos em 31/10/2026 que atravessam o frontend comum e os cinco motores (Game Boy, Color, GBA, DS e 3DS). O comportamento
para quem joga está em [frontend-e-configuracoes.md](frontend-e-configuracoes.md); aqui estão o que foi feito, **como foi verificado**, as medidas
e o que **não** foi feito.

| # | Ajuste | Vale para | Estado |
| --- | --- | --- | --- |
| A1 | O toque segue a posição da tela de baixo | DS e 3DS (os únicos com tela de toque) | **feito**, conferido com cliques de verdade |
| A2 | Tela cheia e janela redimensionada sem faixas pretas, com a proporção exata | todos | **feito** (falta só o fundo opcional das faixas que sobram) |
| A3 | Vsync, FPS alto e turbo com som | todos | **feito e medido** num monitor de 144 Hz; o monitor de 60 Hz não foi medido |
| A4 | Menus mais folgados para opções grandes | todos | **feito** |

**Código novo, comum a todos** (`common/src`): `layout.c/.h` (onde a imagem fica e o toque), `view.c/.h` (filtro e vsync), `pace.c/.h` (ritmo e som no
turbo) e o esticamento no tempo em `resample.c`; o menu (`menu.c/.h`) foi reescrito. Os `layout.c` do DS e do 3DS, que eram cópias quase iguais,
foram removidos: o tamanho das telas vem do `machine.h` de cada sistema (`SCR_TOP_W`, `SCR_BOT_H`...). Os três laços de janela (`main_single.c`,
`nds/src/main.c`, `3ds/src/main.c`) usam os mesmos módulos.

## A1. O toque segue a posição das telas

**Causa.** O "Trocar as telas" do DS trocava o *conteúdo* dos dois retângulos na hora de desenhar, mas o toque continuava valendo no retângulo de baixo
da janela: com a troca, a tela de toque ia para cima e o clique em cima não tocava nada, enquanto o clique embaixo (agora a tela de cima) tocava. No 3DS o
ajuste "Trocar as telas" aparecia no menu e **não fazia nada** (o desenho o ignorava).

**Correção.** A troca passou a ser uma troca de **posições**: `layout_compute` devolve `top` e `bot` como "onde vai o conteúdo da tela de cima e o da
tela de baixo do aparelho", e o toque vale sempre em `bot`, esteja onde estiver. Vale para as três disposições (empilhadas, lado a lado e a nova **tela
grande**, em que a pequena fica ao lado, encostada embaixo; com a troca, a grande é a de toque) no DS e no 3DS.

**Verificação.** (1) `frontend_test`: em todas as disposições × troca × escalas × 16 tamanhos de janela, o centro e os cantos da tela de baixo são o
centro e os cantos do toque, clicar na outra tela nunca toca, o toque cresce de forma contínua, e a troca leva o toque junto. (2) **Janelas de verdade no
Windows**, com o cursor movido e o botão apertado pelo Windows (`SetCursorPos` e `mouse_event`) e o `--log-touch` lendo o toque que o jogo recebeu: no DS,
as seis combinações de disposição e troca (centro = (128,96), cantos = (0,0) e (255,191), clique fora = nada; na tela grande a pequena tem metade da
resolução e os cantos saem a 1 pixel) e **três em tela cheia 1920x1080** (empilhadas, tela grande trocada e lado a lado em escala inteira); no 3DS, empilhadas,
lado a lado e tela grande trocada (centro = (160,120), cantos a 1 ou 2 pixels; alguns cantos não registraram por cair na borda de redimensionar da janela). O script desses
testes não está no repositório: depende do Windows e de ROMs.

## A2. Tela cheia sem faixas pretas

**Causa.** Todos desenhavam só em **múltiplos inteiros** (`draw_game` nos aparelhos de uma tela; `layout_compute` no DS e no 3DS com o filtro "nítido"):
em 1920x1080 o Game Boy (160x144) usava 7x e o DS empilhado 2x (512x768 numa janela de 1080 de altura, um terço sem uso).

**Correção.** Três modos em "Tela e imagem > Tamanho da imagem": **Preencher** (padrão: a maior escala fracionária que cabe, sempre com a proporção
exata e centralizada), **Inteira** (o comportamento antigo) e **Mista** (a inteira quando aproveita pelo menos 90% do que Preencher aproveitaria). O
filtro virou independente da escala e ganhou o **Nítido suave** (padrão): amplia com pixels exatos até a escala inteira de cima e dali desce com
filtro linear; em escala inteira exata é idêntico ao nítido, e não borra nem serrilha nas escalas fracionárias (conferido a olho em 1920x1080 nas quatro
disposições e na prova de pixels do `frontend_test`). O layout é recalculado a cada volta do laço (redimensionar e F11 valem na hora). Um arquivo de
configurações antigo (`filter=sharp` sem `scale`) vira escala inteira, como era.

**Medido** em 1920x1080 e em tela cheia real: Game Boy 1200x1080 (antes 1120x1008); DS empilhado 720x540 por tela (antes 512x384); DS lado a lado em
escala inteira 768x576 por tela (3x) e em preencher 960x720.

**Não feito.** O **fundo** (cor ou borrado) para as faixas que sobram quando a proporção da janela não bate com a das telas: continua preto. Em 16:9 o
empilhado ainda deixa faixas dos lados (a proporção de duas telas empilhadas é 256:384); a disposição **lado a lado** e a **tela grande** aproveitam melhor
essas janelas, e é para isso que elas servem.

## A3. Vsync, FPS alto e turbo com som

**Feito.**
- **Vsync** (removido em 7/12/2026, ver [decisoes.md](decisoes.md); na época: padrão desligado, `--vsync` e `--no-vsync` valiam na sessão): só vale na velocidade normal. Ligado, o laço presenta o quadro e o SDL espera o
  monitor; fora de 1x o vsync é desligado enquanto durar (com ele cada quadro esperaria o monitor e o turbo ficaria preso a 60 quadros).
- **Apresentação por tempo** (`pace.c`): fora de 1x só se apresenta o que o monitor mostraria (um quadro por 0,9 de período do monitor), no lugar de "1 de
  cada v/2 quadros".
- **Som no turbo**, três modos (menu "Turbo > Som no turbo"): *Tom alterado* (o de antes: reamostragem), *Tom mantido* (esticamento no tempo WSOLA novo,
  de 0,25x a 4x) e *Mudo*. "Máx" fica sem som em todos.
- **Estatísticas** impressas ao sair: quadros por segundo, apresentados, fila de som média e máxima, vezes em que ela secou.
- `--speed N|max` roda a sessão numa velocidade fixa, só para medir.

**Medidas** (Game Boy, Pokémon Red, janela de verdade no Windows, **monitor de 144 Hz**, 6 s por linha; emulados = quadros emulados por segundo, apres. =
quadros apresentados por segundo, fila = tamanho médio da fila de som em ms; em nenhuma linha a fila secou):

| Velocidade | Emulados | Apres. (vsync desligado) | Apres. (vsync ligado) | Fila (tom alterado) | Fila (tom mantido) | Mudo: apres. |
| --- | --- | --- | --- | --- | --- | --- |
| 0,5x | 29,6 | 29,3 | 29,3 | 94 | 92 | 29,8 |
| 1x | 59,3 | 59,3 | 59,3 | 44 | 44 | |
| 2x | 119,4 | 85,8 | 85,6 (vsync cai sozinho) | 44 | 46 | 119,4 |
| 4x | 238,7 | 86,4 | 86,2 (idem) | 44 | 46 | 119,5 |
| 8x | 479 | 86,2 | | 44 | 44 | 132,9 |
| Máx | 2.620 | 156 | 156 | sem som | sem som | 156 |

O que isso mostra: a velocidade de emulação é a pedida (59,3 fps é a média de 20 s a 1x com a abertura incluída), o som nunca secou nem encheu além de ~50 ms em
nenhum modo (94 ms em 0,5x, porque o alvo da fila acompanha a velocidade) e a apresentação passa de 60 por segundo num monitor de 144 Hz, que o "1 de cada v/2"
antigo não faria. As ~86 apresentações por segundo no turbo (e não 144) vêm de os quadros chegarem em grupos depois da espera do som: o que cai dentro do mesmo
período do monitor não é apresentado; "Mudo" não espera o som e apresenta quase todos.

**Qualidade do som no esticamento** (`frontend_test`, onda de 440 Hz): a 0,25x, 0,5x, 1x, 1,5x, 2x, 3x e 4x o tom medido fica dentro de 3% de 440 Hz, a amplitude
dentro de 15%, sem saltos além de 900 (o natural é 500) e com a duração esperada; a 1x o som sai idêntico ao que entrou nos dois canais. O esticamento custa a
latência de uma janela (1024 quadros, ~23 ms) e, em música com muitos instrumentos, pode deixar um chiado leve nas emendas (não ouvido com os jogos: só medido
com ondas sintéticas). **Um defeito achado no caminho:** depois de descartar entrada, o índice da janela anterior ficava negativo e era confundido com
"ainda sem janela anterior", o que desligava a busca de alinhamento (o tom saía 9% fora); o teste de frequência o pegou.

**Não medido / limites.**
- **Monitor de 60 Hz:** não havia um à mão. Com 60 Hz e jogo a 59,7 a 59,8 quadros por segundo, o vsync repete um quadro de tempos em tempos (e o som, que é o
  relógio, não acompanha); a análise está em [frontend-e-configuracoes.md](frontend-e-configuracoes.md#turbo-câmera-lenta-e-som). Com 144 Hz o vsync a 1x não
  mudou o desempenho nem a fila de som, e a cadência de cada quadro é de 2 ou 3 atualizações do monitor.
- **Turbo adaptativo no 3DS** (pular o desenho dos quadros não apresentados) **não foi feito** de propósito: a rasterização do PICA roda dentro do quadro e o
  jogo lê alvos de renderização (a janela do Kukui, por exemplo); pular um quadro mudaria o que o jogo vê. Só se pula a apresentação (cópia para a textura e
  `RenderPresent`).
- `SDL_RenderSetVSync` pede SDL 2.0.18; antes disso o vsync só vale se estava ligado na abertura. As texturas com filtro por textura pedem SDL 2.0.12 (com um SDL
  mais antigo vale o filtro da criação).
- O **Linux** não foi compilado neste PC (só o MinGW-w64): o código novo usa SDL e C padrão, mas não foi rodado fora do Windows.

## A4. Menus mais folgados

**Causa.** O painel tinha 38 colunas fixas: "Disposição das telas" (20) + "< Lado a lado >" (15) já passava de 38 e o valor encostava no nome, e as linhas que
não cabiam na altura eram cortadas.

**Correção** (`menu.c`): (1) o painel tem a largura da maior linha (nome + 2 células de folga + valor + margens); (2) o que não cabe numa janela estreita vira
reticências (nome até 4 células, depois o valor); (3) a lista **rola** com setas no canto quando não cabe na altura, e a seleção fica sempre visível;
(4) o menu principal ficou **enxuto**: as opções do turbo e as de imagem foram para telas próprias ("Turbo" e "Tela e imagem"), então o menu de um Game Boy
de 4x (640x576) continua cabendo inteiro na escala que sempre teve; (5) uma linha de ajuda no rodapé explica o item selecionado; (6) **mouse** (passar seleciona,
clicar na metade esquerda ou direita diminui ou aumenta, botão direito volta, roda rola); (7) o d-pad e o analógico do controle **repetem** quando
segurados; Page Up, Page Down, Home e End; (8) "Tamanho do menu": pequeno, normal (acompanha a janela) e grande (um degrau acima; a lista rola se a altura não bastar). A mutação mostrou que o "grande" do primeiro desenho era igual ao normal no Game Boy e no GBA; foi corrigido.

**Verificação.** `frontend_test`: texto em células com acentos e reticências sem partir um caractere; a tela de imagem passa de 38 colunas e o painel cresce;
em seis janelas de 160x144 a 640x576, nas seis telas do menu e nos três tamanhos, a linha selecionada está sempre visível, as linhas cabem na janela e a
rolagem nunca passa do começo ou do fim; o mouse (inclusive com 2 pixels de renderização por pixel de janela, que é o caso de monitores de alta densidade), a roda
e a repetição do d-pad (400 ms de espera, 70 ms entre repetições, solta ao soltar). Nos `input_test` de todos os sistemas, a navegação das telas novas e a gravação
de cada opção no arquivo.

## Verificação por mutação

Sessenta e quatro defeitos plantados (`fe-*` em `common/mutations.py`) nos arquivos novos: escalas e limiares, posições e troca das telas, toque, janela mínima,
filtros e razão de ampliação, ritmo e modos do som no turbo, esticamento, conversão do arquivo de configurações, rolagem, mouse, repetição e largura do menu,
e a linha de comando. Rodados em 3/11/2026 com um executor próprio (o `make` completo não compila os `input_test` POSIX no Windows): **todos pegos** no DS (63 de
uma vez e as correções abaixo), os de menu, configurações e linha de comando também no Game Boy (25) e os dois exclusivos do 3DS no 3DS; **não rodados** nos
outros sistemas de uma tela (GBC e GBA usam os mesmos arquivos e o mesmo `frontend_test`) nem no GBA/GBC por inteiro.

**O que a primeira rodada achou (e foi corrigido):** cinco escapes. Um defeito de teste: nada conferia uma razão de ampliação entre 0,5 e 1 (agora confere 0,8). Um
equivalente: tirar a saída antecipada de `view_set_vsync` só muda uma chamada redundante ao SDL; foi retirado da lista. E três que mostraram fragilidades reais:
o teste de largura do menu era satisfeito pelas dicas do rodapé (agora confere a maior linha: 41 colunas no DS e no 3DS, o nome da conexão no Game Boy e no
GBA), e o teste do tamanho do menu aceitava "grande" igual a "normal", o que era verdade no Game Boy e no GBA (o "maior que cabe" coincidia com o normal): agora
o grande é um degrau acima do normal e o pequeno um abaixo, e o teste exige os três diferentes.

**Pendência antiga, não deste trabalho:** `mutation-check.py 3ds` recusa 6 mutações antigas do motor (`dsp-quadro-de-audio`, `hid-indice-volta`, `fs-romfs-vazio`,
`pica-tev-textura`, `pica-aresta`, `dsp-ligar-flag`) porque o texto delas já não existe no código; precisam ser reescritas.
