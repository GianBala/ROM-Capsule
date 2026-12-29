# Janela, controles, menu e configurações

Este documento descreve o que o jogador vê e usa: a janela, a entrada, o menu (Esc), o turbo, o volume, os perfis, a trava do save, o
arquivo de configurações e a linha de comando. Vale para os 20 jogos; o que é só de um sistema está marcado.

## Janela

| Item | Comportamento |
| --- | --- |
| Título | o nome do jogo (`NAME` do `game.conf`); com `--perfil N` (N > 1), "<nome> (perfil N)"; com a conexão ligada, acrescenta o estado, na língua do menu ("connected to Pokémon Red" e "waiting for another game" em inglês, o padrão; "conectado com Pokémon Red" e "aguardando outro jogo" em português) |
| ID da janela | `ID` do `game.conf`, definido antes do `SDL_Init` (`SDL_VIDEO_X11_WMCLASS` e `SDL_VIDEO_WAYLAND_WMCLASS`) para a barra de tarefas achar o ícone certo |
| Ícone | o `icon.h` do jogo (64x64) |
| Tamanho inicial | Game Boy e Color: 4x (640x576); GBA: 4x (960x640); DS: a maior escala inteira (até 4x) que cabe na área útil do monitor; `--scale N` troca (de 1 a 32; um número maior vira 32 e texto ou negativo vira o tamanho padrão). O launcher oferece outros em "Configuração do jogo > Tamanho da janela ao abrir" (a opção `--janela`): **último tamanho usado** (o que a janela tinha ao ser fechada, inclusive maximizada ou em tela cheia, também para quem nunca a usou de outro jeito), **pequena**, **média** e **grande** (50%, 70% e 90% do maior que cabe na área útil, na proporção exata do jogo), **maximizada** e **tela cheia**. A escolha fica nas configurações do jogo e vale também para quem abre pelo atalho; no grupo de janelas quem decide é a grade, e `--scale` manda mais. Trocar a disposição das telas (DS e 3DS) refaz a fração na proporção nova |
| Renderizador | no Windows, o Direct3D 11 (o que permite o G-Sync e o FreeSync; a variável `SDL_RENDER_DRIVER` escolhe outro). Sem exigir aceleração: o SDL prefere o acelerado e cai para o de software (VM sem 3D, desktop remoto); se nem a janela, o renderizador ou as texturas puderem ser criados, o programa escreve o motivo no `stderr` e sai com 1 |
| Som | o áudio é iniciado à parte do vídeo: sem servidor de som o jogo abre mudo ("audio disabled" no `stderr`) em vez de não abrir |
| Log da sessão | o jogo montado pelo launcher (com `--rom-offset`) aberto sem terminal (pelo launcher, pelo atalho ou com duplo clique) não tem onde mostrar o `stderr`: ele vai para `<save sem o .sav>.log`, ao lado do save (a pasta do "Explorar arquivos"), refeito a cada sessão e um por perfil. A primeira linha diz versão, jogo, data, sistema e versão do SDL; a segunda, os drivers de vídeo e som e o renderizador. Aberto de um terminal, ou com a saída redirecionada para um arquivo ou um cano, nada muda (`common/src/sessionlog.c`; o 3DS, que ainda não é distribuído, não tem) |
| Tamanho mínimo | Game Boy e Color 160x144; GBA 320x312; DS 320x360 (o menu de remapeamento precisa de espaço) |
| Desenho | o quadro fica centralizado e com a proporção exata, no tamanho que "Tamanho da imagem" dá: **preencher** (padrão: a maior escala, fracionária, que cabe, em janela redimensionada e em tela cheia), **inteira** (só múltiplos exatos, o comportamento de antes) ou **mista** (inteira quando aproveita pelo menos 90% do que preencher aproveitaria). O filtro ("Nítido", "Suave" ou "Nítido suave", o padrão) está em [Tela e imagem](#tela-e-imagem) |
| Taxa do monitor | seguida sempre, sem opção: cada quadro entra na atualização certa do monitor em que a janela está, a 1x e no turbo (veja [Turbo](#turbo-câmera-lenta-e-som)). Não há item de vsync (saiu em 7/12/2026) |
| G-Sync e FreeSync | automáticos no Windows, se estiverem ligados no painel da placa de vídeo: em tela cheia e, com a opção "tela cheia e janela" da NVIDIA, em janela de qualquer tamanho, para a que está em foco (veja [Turbo](#turbo-câmera-lenta-e-som)) |
| Tela cheia | F11 |
| Menu | Esc; no controle, R3 (o clique do analógico direito) |
| Fechar | fechar a janela, ou "Sair do jogo" no menu; o save é gravado ao sair |
| Reiniciar | "Reiniciar o jogo" no menu, sem fechar a janela (todos os aparelhos) |

Game Boy e Color: 160x144. GBA: 240x160. DS: duas telas de 256x192.

## Entrada

**Teclado padrão**

| Sistema | Mapeamento |
| --- | --- |
| Game Boy, Color | setas = direcional, Z = A, X = B, Enter = Start, Backspace = Select, Tab = turbo |
| GBA | idem, mais A = L e S = R |
| DS | idem, mais S = X, A = Y, Q = L e W = R |

**Controle** (`SDL_GameController`: Xbox, PlayStation, 8BitDo...; até 4 ao mesmo tempo, que podem ser ligados e desligados com o jogo
aberto)

- D-pad e analógico esquerdo (zona morta de 16000 em 32767) = direcional, sempre, além do que estiver mapeado.
- Os botões seguem a posição física no controle: o botão da direita faz o A do console e o de baixo o B (no SDL, o "B" do controle é o da
  direita e o "A" o de baixo, por isso o padrão mapeia SDL B para A do console). No DS, o de cima é X e o da esquerda, Y.
- LB e RB = L e R (GBA e DS); Start = Start; Back = Select; gatilho direito = turbo.
- Só responde com a janela em foco.

**Regras**
- Teclado e controle somam o estado: soltar um não solta o outro.
- Ao sair do menu, botões do controle que estavam apertados ficam ignorados até serem soltos, para o botão que confirmou o menu não virar
  ação do jogo.
- **R3 (o clique do analógico direito) abre o menu**, e apertado de novo o fecha, de qualquer tela dele. Nenhum dos aparelhos usa esse botão, nem o analógico direito, então ele não atrapalha o jogo. Pode ser
  trocado em "Remapear controle", na linha "Abrir menu" (um controle sem R3 pode usar o LT, por exemplo). Se for trocado por um dos botões que navegam no menu (direcional, A ou B), ele abre o menu e, lá dentro, navega.
- O Select do controle é botão do jogo e não abre o menu.
- **DS e 3DS: o mouse é a caneta.** O botão esquerdo do mouse, apertado dentro da tela de baixo, é um toque; enquanto estiver apertado, a caneta
  acompanha o mouse (presa à borda se ele sair da tela). O cursor vira uma cruz sobre a tela de toque. O toque vale **onde a tela de baixo estiver
  desenhada**: em qualquer disposição, com "Trocar as telas" e em tela cheia (conferido com cliques de verdade nas seis combinações de disposição e
  troca do DS e em algumas do 3DS)
- **3DS: a caneta presa (botão direito).** O Quick Link pede o toque nas duas janelas ao mesmo tempo, e há um mouse só: o botão direito prende a caneta naquele ponto, e outro clique a solta.
- **3DS: a câmera.** Quando o jogo a liga, a janela avisa; arraste um PNG, JPEG ou BMP para ela, ou copie a imagem e aperte Ctrl+V. Se houver um QR Code, ele aparece enquadrado.
- **DS: o segundo dedo (botão direito).** A tela de toque do aparelho é resistiva: com dois dedos ela devolve o **ponto médio** deles, e o Sync Check do Feeling Check
  (C-Gear > IR da geração 5) pede os dois polegares ao mesmo tempo e não anda com um só. O mouse só tem um ponteiro, então o **botão direito, dentro da tela de baixo,
  fixa um dedo onde o ponteiro está** (uma cruz branca marca o ponto) e **o botão esquerdo continua sendo o outro dedo**, que anda; com os dois, o jogo lê o ponto médio.
  Só o dedo fixo toca no ponto fixado, como um polegar parado. Outro clique direito (em qualquer lugar) solta o dedo fixo; o menu (Esc), perder o foco da janela e reiniciar
  o jogo também soltam os dois. No Feeling Check: clique direito no contorno da esquerda (o polegar esquerdo), depois, quando aparecer o contorno da direita, segure o
  esquerdo sobre ele até o Results. `--log-touch` mostra o ponto que o jogo recebe.

## Menu (Esc ou R3)

O jogo pausa, a imagem escurece e o menu aparece por cima. Navegação: setas, Enter (ou Espaço) e Esc no teclado; D-pad (que **repete** se for
segurado), analógico, A (o botão de baixo do controle) para confirmar e B para voltar. Esq/Dir ajustam valores. **Mouse:** passar sobre uma linha a
seleciona; clicar na metade esquerda de uma linha de valor diminui, na direita aumenta, e numa linha de ação a executa; o botão direito volta e a roda
sobe e desce. Page Up, Page Down, Home e End também andam pela lista.

O painel se ajusta ao texto: tem a largura da maior linha (nome, duas células de folga e valor), encurta com reticências o que não couber numa
janela estreita, **rola** a lista (com setas no canto) quando ela não cabe na altura e mostra, no rodapé, uma frase que explica o item selecionado. A de "Voltar ao
jogo", o item selecionado quando o menu abre, é a versão ("ROM Capsule 1.0", com a compilação entre parênteses quando não é a da release): quem
relata um defeito a acha sem procurar. Ela vem do arquivo `VERSION` da raiz, o mesmo do launcher, e do `BUILD_ID` (`common/src/app_version.h`).

| Item | Efeito |
| --- | --- |
| Voltar ao jogo | fecha o menu |
| Volume | de 0 a 100% em passos de 10; 0% mostra "Mudo"; cada ajuste toca um bipe de 100 ms (440 Hz) no volume novo |
| Turbo | abre a tela "Turbo" (abaixo) |
| Tela e imagem | abre a tela "Tela e imagem" (abaixo) |
| Idioma | troca a língua do menu entre inglês (o padrão) e português, na hora e sem reiniciar o jogo (setas, Enter e o mouse trocam; segurar o botão não fica trocando); grava `language`. O item se chama "Language" em inglês e "Idioma" em português: ver "Idioma do menu" abaixo |
| Data e hora | só nos jogos com relógio (da segunda geração em diante): ver [data-e-hora.md](data-e-hora.md) |
| Cabo link (Game Boy, Color e GBA) | liga ou desliga a conexão com outra janela (ver [conexao-entre-janelas.md](conexao-entre-janelas.md)) |
| Sem fio local (DS e 3DS) | o mesmo, para as janelas de DS e de 3DS da mesma geração; no 3DS vale também para o infravermelho, o StreetPass e o modo "Internet" dos jogos |
| Cartucho de GBA (DS) | escolhe o cartucho de GBA do slot 2 (Pal Park): esquerda e direita (ou Enter) passam por "Nenhum" e pelos `.gba` da pasta (a `slot2_dir` do arquivo de configurações ou, sem ela, a pasta `GameBoyAdvance` ao lado da pasta da ROM do DS); **cada passo grava a escolha em `slot2` e reinicia o jogo**, porque o jogo só vê o cartucho quando liga; o save do cartucho é `slot2-<nome do .gba>.sav` na pasta do save do DS (com a trava e a cópia `.bak` de `--slot2-save`); sem nenhum `.gba` na pasta (e sem cartucho ligado), só avisa. **O cartucho que o launcher (ou a linha de comando) pôs no aparelho** com `--slot2` também aparece na lista, já marcado (com o nome do arquivo, por exemplo `PokemonFireRed`), e continua oferecido depois de trocar por outro: voltar a ele traz de volta a faixa da ROM dentro do executável e o save de verdade do jogo de GBA. Ele não é gravado em `slot2` (vale só nesta sessão). Antes de 1/12/2026 a lista só tinha os `.gba` da pasta: com o launcher, o menu dizia "nenhum cartucho na pasta" e mostrava "Nenhum" mesmo com o cartucho ligado |
| Enviar pelo Poké Transfer (DS) | liga ou desliga, **só nesta sessão**, o modo em que esta janela envia Pokémon a um jogo de geração 5 pelo Poké Transfer (`--receber-download`: o nome vem do Download Play, em que esta janela é quem recebe o programa; para o jogador ela envia os Pokémon): reinicia o jogo, que não roda: o cliente do Download Play baixa o programa filho do jogo de geração 5 e roda o programa baixado com o cartão do jogo desta janela; precisa do "Sem fio local" ligado (senão o menu avisa e não liga); procura o distribuidor no ponto de encontro da geração 5 e tem endereço próprio, então pode estar no mesmo perfil dele; desligar reinicia o jogo de novo |
| Remapear teclado / controle | uma ação por linha; Enter captura a próxima tecla ou botão; a do controle tem no fim "Abrir menu" |
| Restaurar padrões | volta tudo (inclusive o relógio) ao padrão, **menos o idioma** (o menu não vira outra língua no meio do aviso) |
| Reiniciar o jogo | liga o jogo de novo sem fechar a janela, como desligar e ligar o aparelho com o mesmo cartucho e o mesmo save: grava o save que já estava no disco, solta a conexão com outra janela, libera o motor, carrega tudo de novo e refaz o relógio e a conexão do menu. **O que não foi salvo dentro do jogo se perde**, como no aparelho (a frase do rodapé avisa). Fica logo acima de "Sair do jogo" |
| Sair do jogo | fecha |

### Idioma do menu

O menu abre em **inglês**; o item "Language" passa para português (e "Idioma" volta para inglês). A escolha vale na hora e vai para o arquivo de configurações (`language=en` ou `language=pt`); um arquivo sem a chave, como os de antes do item existir, abre em inglês. **O que muda de língua:** os nomes e os valores de todas as telas (principal, turbo, tela e imagem, data e hora, remapeamento), as frases de ajuda do rodapé, os avisos, as dicas de teclas, o nome do item da conexão ("Link cable" e "Cabo link" no Game Boy, Color e GBA; "Local wireless" e "Sem fio local" no DS), os nomes das direções e dos botões do controle, o "Max" ("Máx") do turbo e do indicador de velocidade no canto e o aviso "Waiting for the other game (menu open)" ("Aguardando o outro jogo (menu aberto)"). **O título da janela e os avisos da conexão também seguem o idioma** (o `link.c` e o `dslink.c` têm o campo `lang`, que o laço principal copia do menu a cada volta; as notas "link: ..." do terminal saem na mesma língua). **O que não muda:** a ajuda da linha de comando, as outras mensagens do terminal e o launcher. Os documentos citam os nomes do menu em português: troque o idioma para vê-los assim.

| Português | English |
| --- | --- |
| Voltar ao jogo | Back to the game |
| Tela e imagem | Screen and image |
| Idioma | Language |
| Data e hora | Date and time |
| Cabo link (DS: Sem fio local) | Link cable (DS: Local wireless) |
| Cartucho de GBA | GBA cartridge |
| Enviar pelo Poké Transfer | Send via Poké Transfer |
| Remapear teclado / controle | Remap keyboard / controller |
| Abrir menu (em Remapear controle) | Open menu |
| Restaurar padrões | Restore defaults |
| Reiniciar o jogo | Restart the game |
| Sair do jogo | Quit the game |

### Turbo

| Item | Efeito |
| --- | --- |
| Velocidade | 0,1x, 0,25x, 0,5x, 0,75x, 1x, 1,25x, 1,5x, 2x, 3x, 4x (padrão), 6x, 8x, 16x e Máx ("Máx, mudo") |
| Modo | Segurar (vale enquanto o botão está apertado) ou Alternar (cada clique liga ou desliga) |
| Som no turbo | **Tom mantido** (padrão desde 7/12/2026: esticamento no tempo, o som anda mais rápido ou mais devagar sem mudar o tom; de 0,25x a 4x, fora disso usa o tom alterado), **Tom alterado** (o som acompanha a velocidade, mais agudo no turbo e mais grave na câmera lenta) ou **Mudo** |

### Tela e imagem

| Item | Efeito |
| --- | --- |
| Disposição das telas (DS e 3DS) | Empilhadas (padrão), Lado a lado ou **Tela grande** (uma tela inteira e a outra pela metade ao lado, encostada embaixo) |
| Trocar as telas (DS e 3DS) | troca as telas de lugar; **o toque vai junto com a tela de baixo** (na tela grande, a trocada é a de toque que fica grande) |
| Tamanho da imagem | Preencher (padrão), Inteira ou Mista (veja "Desenho" acima) |
| Filtro da imagem | Nítido (vizinho mais próximo), Suave (linear) ou **Nítido suave** (padrão: amplia com pixels exatos até a escala inteira de cima e dali desce com filtro linear, para os pixels não ficarem desiguais nem borrados; em escala inteira exata é igual ao nítido) |
| Resolução 3D (DS e 3DS) | **Automática** (padrão: a menor que cobre a janela), Original (1x) ou de 2x a 6x a resolução do aparelho; a cena é desenhada de novo (no 3DS pela placa de vídeo, no DS pelo processador, em várias threads), então as bordas e as texturas ganham detalhe de verdade em vez de só crescerem |
| Suavizar bordas (DS e 3DS) | Sim (padrão) ou Não: desenha com o dobro da resolução nos dois sentidos e reduz pela média, o que tira o serrilhado. "Original (1x)" com "Não" é a imagem do aparelho, sem nenhum custo. No 3DS, sem OpenGL 3.3, os dois itens mostram "Indisponível" e o jogo usa a imagem do aparelho; o DS não precisa de placa de vídeo |
| Quadro extra (GB, GBC, DS e 3DS) | Não (padrão) ou Sim: os jogos que desenham 30 imagens por segundo ganham uma no meio de cada duas, e o movimento fica mais liso. Atrasa a imagem em um quadro; só age em velocidade normal |
| Tamanho do menu | Pequeno, Normal (acompanha a janela) ou Grande (um degrau acima do normal; se a altura não bastar, a lista rola) |

**Remapear.** Cada botão do aparelho e o turbo são ações; no controle, também "Abrir menu" (no teclado o menu é sempre o Esc). Captura a próxima tecla, botão ou gatilho; se a entrada já era de outra ação,
as duas trocam; Esc e F11 são reservados; Esc cancela a captura; sem controle conectado, avisa e não captura (o analógico esquerdo
continua direcional).

## Turbo, câmera lenta e som

- Com velocidade diferente de 1x aparece um indicador no canto (`>> 4.0x` ou `<< 0.5x`). Abaixo de 1x o turbo vira câmera lenta. **O indicador mostra a velocidade
  que o jogo tem de verdade**: se o motor não alcança o pedido neste computador (menos de 90%), aparece `>> 2.1x (pedido 4.0x)`, e em "Máx", `>> Máx (38.2x)`. O DS,
  por exemplo, passa de ~2x a ~2,3x e não chega a 4x ([turbo-2026-11-13.md](turbo-2026-11-13.md)). Vale para todos os consoles; o 3DS mostrava só o pedido até 24/12/2026. O som sai na velocidade que o jogo tem (sem falhas), não na pedida.
- O som, no modo "Tom alterado", acompanha a velocidade (mais agudo e rápido no turbo, mais grave e lento na câmera lenta), por
  reamostragem (**em 0,1x o buffer de 4096 amostras por quadro é insuficiente e o som falha**, R6); em "Tom mantido" (o padrão) o esticamento no tempo
  (`resample.c`, WSOLA: janelas de 1024 quadros com a emenda escolhida por correlação) muda a velocidade sem mudar o tom, com uma latência de uma janela
  (cerca de 23 ms); em "Mudo" o turbo fica sem som. "Máx" roda o mais rápido possível e fica sem som, em qualquer modo. Com a conexão entre janelas
  ativa e conectada, o turbo fica de fora (o outro jogo não acompanharia).
- **O som não estala quando um quadro atrasa (24/12/2026).** Medido nos 3DS: o som que o motor gera não tem estalos; eles nasciam na entrega. Num carregamento, um quadro de 60 a 90 ms esvaziava a fila de 50 ms, e o
  SDL cortava a onda e emendava silêncio: um estalo na ida e outro na volta. São quatro mudanças:
  - **O que falta é preenchido** (`sound.c`). A saída é nossa, com o callback do SDL: sem som na fila, ela repete o trecho recente que mais se parece com o fim da onda (de 5 a 30 ms), cheio por 12 ms e sumindo até 70, e
    mistura a volta do som de verdade em 4 ms. O preenchimento é só para o som do jogo: o bipe do volume, no menu, acaba sozinho e entra por `snd_once`. Até 26/12/2026 o fim dele era tomado por uma falta, e cada
    toque no volume deixava 70 ms de chiado depois do bipe.
  - **A reserva é maior e se adapta** (`pace.c`): 4 quadros em vez de 3, mais um a cada falta, até 8. O extra some em um minuto por quadro, sem faltas.
  - **Cada quadro tem hora marcada.** O laço esperava a fila descer, e a placa a consome em blocos de uns 10 ms: os quadros saíam em intervalos de 11 a 23 ms. Agora a hora vem do relógio do sistema, corrigida pela fila.
    O desvio caiu de 6 a 7 ms para 1 a 1,5 ms (X e Black 2), e o movimento ficou mais regular.
  - **A thread do jogo e as de desenho passam à frente dos outros programas** (`pace_thread`). Com 14 dos 16 núcleos ocupados por outra tarefa, o X foi de 46 para 59 quadros por segundo e o som perdido em 1.200 quadros,
    de 6,1 s para 0,24 s; no Black 2 as falhas em 1.900 quadros foram de 82 para 4.
- **O som não pipoca no turbo (23/12/2026).** Com o turbo ligado a fila de som secava: ela guardava 3 quadros do jogo, que a 4x duram menos que uma oscilação comum do Windows. Agora a fila cresce para 8
  quadros enquanto a velocidade não é 1x e volta a 3 aos poucos; quando ela fica baixa, o esticamento alonga um pouco o som em vez de deixar um buraco; e ligar e desligar o turbo emenda o som no ponto em que
  as duas ondas se parecem, sem salto. Medido no Alpha Sapphire a 2x e 4x: de 62 e 66 falhas para nenhuma, na mesma velocidade; no Platinum a 4x, de 30 a 85 para de 4 a 7, sem buraco audível.
- **Apresentação: a taxa do monitor (26/12/2026).** `pace.c` numera as atualizações do monitor e põe cada quadro na sua. Com o jogo a menos quadros por segundo que o monitor (a 1x, e a 2x em 144 Hz), todos
  aparecem; com mais, exatamente um por atualização. Se dois cairiam na mesma, o segundo espera a seguinte (`pace_present_wait`), em vez de deixá-la vazia. No Windows a taxa exata (59,94 e não 59) e o instante de cada
  atualização vêm do compositor da tela (`view_refresh`), consultado duas vezes por segundo: a janela pode mudar de monitor, e a taxa pode mudar com o jogo aberto. Num segundo monitor de outra taxa, e no
  Linux, vale a taxa informada, sem o instante.
  - **O defeito que havia.** O turbo esperava a fila de som descer, e a placa a consome em blocos de uns 10 ms: os quadros saíam em rajadas, e a 2x o monitor recebia *menos* quadros que a 1x. Agora cada quadro do
    turbo também tem hora marcada, corrigida pela fila de som.
  - **Medido** num monitor de 144 Hz, com o motor de cada console, 8 s por linha (quadros por segundo na tela; entre parênteses, o maior intervalo sem quadro novo):

    | Velocidade | Red | Emerald | Diamond | X |
    | --- | --- | --- | --- | --- |
    | 1x (antes e depois) | 59 | 60 | 60 | 60 |
    | 2x antes | 53 (35 ms) | 60 (34 ms) | 53 (33 ms) | 65 (25 ms) |
    | 2x depois | 119 (13 ms) | 120 (13 ms) | 120 (13 ms) | 120 (12 ms) |
    | 4x antes | 86 (31 ms) | 119 (23 ms) | 80 (25 ms) | 104 (18 ms) |
    | 4x depois | 144 (11 ms) | 144 (10 ms) | 141 (15 ms) | 144 (13 ms) |

    A velocidade do jogo e o som não mudaram (nenhuma falha, inclusive ligando e desligando o turbo a cada 2 s). A 4x o DS roda no limite do motor. Com o relógio de outros monitores simulado (50, 59, 59,94, 60, 75,
    120, 165 e 240 Hz, Red), o turbo dá um quadro por atualização em todos, e a 1x em 60 Hz as atualizações com quadro repetido caíram de 4,3% para 1,2 a 1,5% (o mínimo com 59,7 quadros por segundo é 0,5%).
  - **O que não dá para mudar:** o jogo faz cerca de 60 quadros por segundo a 1x. Em 144 Hz cada um fica 2 ou 3 atualizações na tela; mais que isso seria inventar quadros.
- **G-Sync e FreeSync (26/12/2026).** O monitor espera o quadro do jogo, em vez de seguir um ritmo fixo: a 1x cada quadro fica na tela o tempo dele, e não ora 2, ora 3 atualizações de 144 Hz.
  - **O que faltava.** O SDL escolhia o Direct3D 9, que entrega a imagem por cópia. Com o Direct3D 11 e a imagem sincronizada (`view_vsync`) o G-Sync age. A imagem é igual ponto a ponto nos três filtros, e
    mudar o tamanho da janela custa 0,3 ms em vez de 1,8.
  - **Medido** contando as atualizações reais do monitor (RTX 4060, 144 Hz, G-Sync ligado), em tela cheia: Direct3D 9, 144,0 por segundo com o jogo a 59,7; agora Red 59,5, Diamond 60,0 e X 61,8 a 1x, e Red
    119,5 a 2x. A 4x há mais quadros que atualizações, e o monitor fica no máximo (Diamond 144,0, X 143,7).
  - **Em janela** faltava outra coisa: com os cantos arredondados do Windows 11 a imagem passa pelo compositor da tela, e o G-Sync só agia com a janela maximizada (nem a 1880x1000 em janela solta). O jogo pede
    cantos retos (`square_corners`), e ele age em qualquer tamanho: X 63,1, Red 62,2 e Diamond a 2x 120,0 atualizações por segundo, em janela pequena ou média. Com X e Diamond abertos juntos, 60 a 61, sem falha de som.
  - **Só a janela em foco** se sincroniza (`pace_monitor`), e só se todos os quadros cabem no monitor: as outras do grupo não ficam presas ao ritmo dela, e o turbo não espera pela entrega.
  - **O ritmo** (`Pace.leads`): com o monitor esperando o jogo, só importa a distância mínima entre duas imagens; com quadros de sobra, volta a valer a grade do ritmo máximo.
  - **Num monitor mais lento que o jogo** (50 Hz) a sincronia fica desligada: ela atrasaria o jogo.
  - **Não verificado:** FreeSync numa placa AMD (o caminho é o mesmo, o do Windows), um segundo monitor e Linux, onde nada mudou.
- **Quadros que ninguém vê não são compostos** (GBA e DS): o ritmo decide com um quadro de antecedência quais serão apresentados e o motor pula a composição da imagem
  dos outros, guardando só o estado que o desenho deixa. O jogo e a imagem dos quadros mostrados não mudam (`common/scripts/pular-desenho.sh` confere). No DS a captura
  de tela do jogo impede o pulo. O Game Boy e o Color não precisam, e o 3DS não pode.
- **A janela arrastada não para o jogo (23/12/2026).** No Windows, segurar a barra de título ou a borda, ou abrir o menu do sistema, prende o programa num laço do próprio Windows até soltar;
  como o jogo roda na mesma thread, ele congelava, e a outra janela de uma conexão parava junto. Agora a leitura de eventos roda numa fiber (`winpump.c`) e devolve a vez ao jogo no meio desse laço.
  Medido nesta máquina com o mouse de verdade: 60 quadros por segundo no Red, no Crystal, no Emerald, no Platinum e no X durante o arrasto, sem falha de som, e dois Crystal e dois Platinum conectados
  seguem juntos (antes, 3 s de arrasto somavam 3 s nas duas janelas). O que continua do Windows: **segurar** (não clicar) o botão de fechar, maximizar ou minimizar ainda para o jogo até soltar,
  e uma tecla **nova** apertada com a janela presa não chega ao jogo (soltar uma já apertada chega).
- **A janela acompanha o mouse (23/12/2026).** Só com a leitura de eventos, uma vez por quadro, ela mudava de lugar umas 40 vezes por segundo (e, com o jogo congelado, umas 200): num monitor de 144 Hz
  parecia travar. Agora as esperas do laço (`pump_wait`) e o meio do quadro do 3DS (`pump_tick`, por `n->breathe`) também dão a vez à janela, e ela já está no lugar novo quando a vez volta. Medido com o
  mouse de verdade no Red, no Platinum e no X: de 40 a 47 para 131 a 146 posições por segundo, e o atraso típico em relação ao cursor de 10 a 13 ms para 3 ms. O jogo segue a 60 quadros por segundo.
- **Redimensionar não corta o som (23/12/2026).** Cada tamanho novo faz o SDL recriar a superfície da janela (uns 4 a 5 ms por quadro); no 3DS, que já usa mais da metade do quadro para emular, a fila de
  som secava (até 7 falhas em cerca de 6 s puxando a borda depressa no Pokémon X). Enquanto o tamanho muda, e só com menos de 1,5 quadro de som na fila, um quadro deixa de ser apresentado, nunca dois
  seguidos (`pace_window` e `pace_present_due`, em `pace.c`), e a janela não recebe a vez no meio do quadro (`pace_resize_short`). O ritmo do jogo e do som não muda. A alternativa medida, uma reserva maior de som durante o gesto, também resolvia, mas o jogo acelerava para encher a fila.
- **Sem vsync** (a opção saiu em 7/12/2026: com o som como relógio ela não ajudava, e com o monitor a 60 Hz repetia um quadro de tempos em tempos). Uma linha
  `vsync=` de um arquivo de configurações antigo é ignorada, e `--vsync`/`--no-vsync` deixaram de existir.
- O áudio é o relógio do jogo: 44100 Hz (32728 Hz no 3DS), estéreo, 16 bits; a fila de som fica em cerca de 4 quadros (uns 67 ms).
- Ao sair, o programa imprime uma linha com os quadros por segundo, os apresentados, o tamanho médio e máximo da fila de som, quantas vezes ela secou (e quantos ms foram preenchidos) e o desvio do ritmo a 1x
  (as medidas de [ajustes-do-frontend.md](ajustes-do-frontend.md) saíram daí).
- **Volume:** curva quadrática (ganho = nível²: 50% é um quarto da amplitude), aplicada antes de qualquer reamostragem.

## Perfis e trava do save

- `--perfil N` (1 a 4) dá a cada janela o seu save: o perfil 1 usa o caminho de sempre e os outros acrescentam `-perfilN` antes da extensão
  (`pokemon-red-perfil2.sav`). Serve para abrir duas cópias do mesmo jogo ao mesmo tempo, por exemplo para trocar Pokémon entre elas. O
  AppImage tem a ação "Abrir perfil 2" no menu do ícone.
- `--perfil auto` escolhe o perfil sozinho: começa no 1 e, se o save dele estiver aberto em outra janela (a trava abaixo), tenta o 2, o 3 e o 4, e abre no primeiro livre. O
  segundo clique, com o primeiro jogo ainda aberto, cai portanto no perfil 2, na mesma pasta do save (`<ID>-perfil2.sav`), sem criar outra pasta nem copiar a ROM de novo. A
  troca de perfil aparece no terminal ("perfil 1 em uso; usando o perfil 2") e no título da janela ("(perfil 2)"). Com os quatro abertos o jogo mostra o aviso e sai; um
  `--perfil N` fixo continua recusado quando o save dele está aberto, sem tentar outro. No Windows o `.exe` cria **um só atalho**, `<Nome>.lnk`, na mesma pasta dele (a `dist\` do
  que o `windows.sh` gera), já com `--perfil auto`; por isso lá um clique repetido sem querer abre o perfil seguinte (um jogo novo, se esse perfil não tem save) em vez do aviso.
  Nada é criado no menu Iniciar: os atalhos que versões anteriores deixaram lá (`<Nome>`, `<Nome> (perfil 2)` e `<Nome> (troca)`) são apagados na integração. No Linux o ícone do
  AppImage continua sem argumento (recusa o clique duplo), com a ação "Abrir perfil 2". O perfil novo começa sem save (jogo novo).
- As configurações (`settings.cfg`) são as mesmas para todos os perfis; no DS o endereço MAC do Wi-Fi do console segue o perfil.
- Cada save tem uma trava (`flock` num arquivo `<save>.lock` ao lado). Abrir o mesmo save numa segunda janela é recusado com uma caixa de
  aviso do SDL (e a mesma frase no terminal) que explica como usar outro perfil; não corrompe nada. **Limite conhecido:** se o arquivo `.lock` não puder ser aberto
  (ou `flock` falhar por outro motivo que não "já travado"), a carga segue sem trava e duas janelas podem abrir o mesmo save
  ([defeitos-conhecidos.md](defeitos-conhecidos.md), R2).
- A gravação é atômica: grava num arquivo temporário, dá `fsync` e troca pelo save com `rename`. Uma queda no meio não deixa o arquivo pela metade. Se a gravação falha (disco cheio, permissão), uma **caixa de aviso** mostra o caminho e o motivo, uma vez por falha seguida; o jogo continua e o programa tenta de novo até dar certo (a caixa também aparece se a falha for na saída).
- Save com tamanho que o aparelho não tem (por exemplo o `.sav` de outro emulador, com rodapé) é movido para `<save>.invalido` e o jogo começa vazio (DS; nunca se sobrescreve um backup: com os 100 nomes ocupados o jogo roda sem gravar); no Game Boy, no Color e no GBA o conteúdo é **copiado para `<save>.orig`** (`.orig1`, `.orig2`...), o jogo usa o que cabe e o arquivo só é regravado com o tamanho certo quando o jogo salva (o Color aceita sem aviso o rodapé do relógio de 44 e de 48 bytes). Em todos os casos o usuário é avisado por uma caixa; se nem a cópia é possível, o jogo roda **sem gravar**. Uma ROM que não abre também mostra o motivo numa caixa.

## Onde ficam os arquivos do usuário

| O quê | Onde |
| --- | --- |
| Save pelo AppImage | `~/.local/share/<DIR>/<ID>.sav` (perfil 2: `<ID>-perfil2.sav`) |
| Save pelo `./jogar` ou pelo binário | `<nome da ROM>.sav` na pasta atual (ou o que `--save` indicar) |
| Configurações | `~/.local/share/<DIR>/settings.cfg` (ou `--config`) |
| Integração com o desktop | `~/.local/share/applications/<ID>.desktop` e `~/.local/share/icons/hicolor/256x256/apps/<ID>.png` |
| Ponto de encontro do link | `$XDG_RUNTIME_DIR/rom-capsule/link-<geração>.sock` (pasta 0700) |
| Depósitos do GTS e vídeos de batalha publicados (3DS) | `%APPDATA%\rom-capsule\gts-*.dat` e `gts-*-videos.dat` (Linux: `~/.local/share/rom-capsule/`), um de cada por geração |
| Fotos que o jogo de 3DS grava no cartão SD | pasta `<save>-photos`, ao lado do save |

O AppImage e o `./jogar` não compartilham o save, a menos que se use `--save` apontando para o mesmo arquivo.

## Arquivo de configurações

Texto simples, `chave=valor`, uma por linha, gravado a cada mudança no menu (arquivo temporário + `rename`). A primeira linha é um comentário
com o nome da pasta de dados.

| Chave | Valores | Sistemas |
| --- | --- | --- |
| `turbo_speed` | número (0,05 a 1000) ou `max` | todos |
| `turbo_mode` | `hold` ou `toggle` | todos |
| `volume` | 0 a 100 | todos |
| `link` | `on` ou `off` | Game Boy, Color, GBA |
| `slot2` | caminho do `.gba` do cartucho de GBA do slot 2 (vazio ou ausente: nenhum); um caminho que não cabe em 399 caracteres é ignorado, nunca cortado | DS |
| `slot2_dir` | a pasta onde o menu procura os `.gba` (ausente: a pasta `GameBoyAdvance` ao lado da pasta da ROM do DS) | DS |
| `clock` | `pc` ou `set` | todos (só tem efeito onde há relógio) |
| `clock_offset` | segundos somados ao relógio do PC (só vale com `clock=set`) | todos |
| `layout` | `vertical`, `horizontal` ou `large` | DS, 3DS |
| `swap` | `0` ou `1` | DS, 3DS |
| `scale` | `fill`, `integer` ou `mixed` | todos |
| `filter` | `sharp`, `smooth` ou `sharp-bilinear` | todos |
| `resolution` | `auto` (padrão) ou de `1` a `6` | 3DS |
| `smooth_edges` | `1` (padrão) ou `0` | 3DS |
| `extra_frame` | `0` (padrão) ou `1` | GB, GBC, DS e 3DS |
| `turbo_audio` | `pitch`, `keep` ou `mute` | todos |
| `menu_size` | `small`, `normal` ou `large` | todos |
| `window` | `default`, `last`, `small`, `medium`, `large`, `maximized` ou `fullscreen`: o tamanho em que a janela abre | todos |
| `window_last` | `LARGURAxALTURA,estado` (`normal`, `maximized` ou `fullscreen`) de quando a janela foi fechada da última vez; só isto é regravado ao fechar, para não desfazer o que outra janela do mesmo jogo mudou | todos |
| `language` | `en` (padrão) ou `pt`: a língua do menu | todos |
| `key.<ação>` | nome SDL da tecla (por exemplo `Return`, `Left Shift`) | todos |
| `pad.<ação>` | nome SDL do botão, `lefttrigger`, `righttrigger` ou `none` | todos |

As ações são as chaves da tabela `BUTTONS` do sistema (`up`, `down`, `left`, `right`, `a`, `b`, `start`, `select`; `l`, `r` no GBA e no DS;
`x`, `y` no DS) mais `turbo`; só no controle, `menu` (`pad.menu`, padrão `rightstick`). Num arquivo de antes dessa ação em que outra já usa o R3, a escolha do jogador fica e o menu abre
sem botão no controle ("(nenhum)"), até ele escolher um.

**Arquivo de antes dos ajustes de escala.** Um arquivo com `filter=sharp` e sem `scale` vira escala **inteira** (era o que "nítido" fazia) e com
`filter=smooth` e sem `scale`, **preencher**; uma linha `scale` vale sempre mais que essa conversão.

**Leitura tolerante.** Linhas inválidas (nome de tecla desconhecido, velocidade não numérica ou fora da faixa, volume fora de 0 a 100,
texto solto) são ignoradas; campos ausentes mantêm o padrão; arquivo inexistente não é erro. Um deslocamento de relógio que levaria a data
para fora de 2000–2099 volta para o relógio do PC. O fuzz do arquivo (`make fuzz-clock`) confere essas invariantes sob ASan/UBSan.

## Linha de comando

```
<binário> ROM [--scale N] [--save ARQUIVO] [--config ARQUIVO] [--perfil N|auto] [--clock AAAA-MM-DDTHH:MM]
          [--link | --no-link] [--link-sock CAMINHO] [--speed N|max]
          [--slot2 CAMINHO.gba [--slot2-save ARQUIVO] [--slot2-offset N --slot2-size M]]
          [--receber-download]
<binário> ROM --headless --frames N [--press QUADRO:BOTÃO[:DURAÇÃO]]... [--shot QUADRO:ARQUIVO.ppm]... [--touch QUADRO:X:Y[:DURAÇÃO]]...
```

| Opção | Efeito |
| --- | --- |
| `--scale N` | escala inicial da janela (1 a 32) |
| `--janela MODO` | o tamanho em que a janela abre: `padrao`, `ultimo`, `pequena`, `media`, `grande`, `maximizada` ou `cheia`; fica nas configurações (o launcher passa) |
| `--save`, `--config` | outro caminho para o save e para as configurações |
| `--perfil N` | perfil de 1 a 4 |
| `--perfil auto` | o primeiro perfil (1 a 4) cujo save não está aberto em outra janela; `common/scripts/perfil-auto.sh` confere com processos vivos ao mesmo tempo |
| `--clock AAAA-MM-DDTHH:MM` | relógio do console só nesta sessão (não vai para o arquivo; 2000 a 2099); no Game Boy Color muda o contador do save |
| `--speed N` ou `--speed max` | roda sempre na velocidade N (0,05 a 1000) ou o mais rápido possível, só nesta sessão, como um turbo que não desliga (serve para medir) |
| `--link`, `--no-link` | liga ou desliga a conexão com outra janela (valem mais que o arquivo); `--link-sock` troca o ponto de encontro (testes) |
| `--grupo I/N` | (com janela) esta é a janela I (1 a N) de um grupo de N janelas (2 a 4): cada uma toma o seu lugar numa grade simétrica da tela onde está o mouse, dentro da área útil, todas do mesmo tamanho, num tamanho intermediário (80% do maior que cabe, com folga em volta) e na proporção exata do jogo, sem faixa preta (a imagem preenche a janela, mesmo com a escala inteira nas configurações; `--scale` não vale). **No GB, Color e GBA** (o par ligado pelo cabo) cada janela fica no centro da sua metade da tela com o **tamanho escolhido** no launcher ou o padrão de 4x: só encolhe a que passa de 95% da metade, e "Maximizada" e "Tela cheia" abrem no maior tamanho que cabe; o tamanho do grupo não é lembrado como o último usado. Quem passa é o launcher; a conta é `group_cell`, `group_window` e `group_sized`, em `common/src/layout.c` |
| `--aparelho NOME`, `--gts ARQUIVO` | (3DS, testes) outra identidade do console no lugar da do jogo e do perfil; outro lugar para o depósito do GTS e os vídeos de batalha (sem janela eles ficam só na memória) |
| `--link-peers N` | (DS, modo sem janela) quantas outras janelas esperar no grupo antes do primeiro quadro (1 a 3; padrão 1): os pilotos de 3 e 4 janelas passam 2 e 3 |
| `--receber-download` | (DS, exige `--link`) esta janela é o outro aparelho do Poké Transfer: em vez de rodar o jogo, faz o papel do Download Play (baixa o programa filho do jogo de geração 5 que está distribuindo) e depois roda o programa baixado, com o cartão do jogo desta janela no slot 1; o item "Enviar pelo Poké Transfer" do menu faz o mesmo sem linha de comando (o nome do argumento é técnico: no Download Play esta janela *recebe* o programa; para o jogador, o jogo de geração 4 *envia* os Pokémon) (só na sessão: não vai para o arquivo de configurações) |
| `--slot2 CAMINHO.gba`, `--slot2-save ARQUIVO` | (DS) põe um cartucho de GBA no slot 2, para o Pal Park; o save é a Flash de 128 KiB (131.072 bytes) com trava (`ARQUIVO.lock`, a mesma do jogo de GBA, então o DS e o GBA nunca abrem o mesmo save juntos) e gravação atômica quando a Flash assenta e ao sair; antes da primeira gravação o original é copiado para `ARQUIVO.bak`; sem `--slot2-save` a Flash começa apagada e nada vai para o disco; `--slot2-offset N --slot2-size M` dizem onde a ROM está num executável de GBA com ela embutida; o reinício do jogo refaz o cartucho |
| `--show` | (DS; só com `--headless --remote`) abre uma janela só para ver o piloto de teste trabalhando: desenha todos os quadros no tempo real (`POKE_SHOW_SPEED=N` muda a velocidade) e ignora teclado e mouse |
| `--headless --frames N` | roda N quadros sem janela e sem som (os testes e as capturas usam este modo) |
| `--hires N` ou `--hires Ns` | (DS e 3DS; só com `--headless`) desenha também em N vezes a resolução do aparelho (no 3DS, na placa de vídeo; `s`: com as bordas suavizadas) e grava cada `--shot` também em `ARQUIVO.hr.ppm`; com N = 1 as duas imagens têm de ser quase iguais |
| `--restart QUADRO` | (só com `--headless` e sem `--link`) reinicia o jogo nesse quadro com a mesma rotina do item "Reiniciar o jogo" do menu; `common/scripts/reiniciar.sh` confere que o jogo volta como numa execução nova |
| `--press QUADRO:BOTÃO[:DURAÇÃO]` | aperta um botão (`up`, `down`, `left`, `right`, `a`, `b`, `start`, `select`, `l`, `r`, `x`, `y`, conforme o aparelho) no quadro indicado, por DURAÇÃO quadros (padrão 5); vale também na janela, por quadro do jogo e não por relógio (serve para testar o turbo, o som e o salvamento) |
| `--draw-every N` | (Game Boy, Color, GBA e DS; só com `--headless`) compõe a imagem de 1 quadro a cada N e dos de `--shot`; os outros só mantêm o estado, como o turbo faz (para testar) |
| `--shot QUADRO:ARQUIVO.ppm` | grava o quadro em PPM (no DS, as duas telas, uma sobre a outra) |
| `--touch QUADRO:X:Y[:DURAÇÃO]` | (DS) toca a tela de baixo no pixel X,Y (0–255, 0–191), por DURAÇÃO quadros (padrão 6) |
| `--log-touch` | (DS e 3DS) imprime o tamanho da janela, onde ficou a tela de toque e cada mudança da caneta, na hora (sem buffer; usado pelo teste de janela real) |

No modo sem janela, o programa imprime ao final uma linha com o estado do processador (`ran N frames, pc=... illegal_op=...` no Game Boy;
`pc`, `cpsr` e instruções indefinidas no GBA; `pc` das duas CPUs no DS). Um `illegal_op` ou `undefined` diferente de zero é um defeito do
motor ou da ROM.

Limites do modo sem janela: até 256 `--press` e 64 `--shot` nos aparelhos de uma tela; 4096 `--press`, 1024 `--touch` e 128 `--shot` no DS.

Para a tabela de teclas padrão, o texto de ajuda do próprio programa (`<binário>` sem argumentos) mostra a lista do sistema.
