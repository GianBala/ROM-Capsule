# Janela, controles, menu e configurações

Este documento descreve o que o jogador vê e usa: a janela, a entrada, o menu (Esc), o turbo, o volume, os perfis, a trava do save, o
arquivo de configurações e a linha de comando. Vale para os 20 jogos; o que é só de um sistema está marcado.

## Janela

| Item | Comportamento |
| --- | --- |
| Título | o nome do jogo (`NAME` do `game.conf`); com `--perfil N` (N > 1), "<nome> (perfil N)"; com a conexão ligada, acrescenta o estado ("conectado com Pokémon Red", "aguardando outro jogo") |
| ID da janela | `ID` do `game.conf`, definido antes do `SDL_Init` (`SDL_VIDEO_X11_WMCLASS` e `SDL_VIDEO_WAYLAND_WMCLASS`) para a barra de tarefas achar o ícone certo |
| Ícone | o `icon.h` do jogo (64x64) |
| Tamanho inicial | Game Boy e Color: 4x (640x576); GBA: 4x (960x640); DS: a maior escala inteira (até 4x) que cabe na área útil do monitor; `--scale N` troca (de 1 a 32; um número maior vira 32 e texto ou negativo vira o tamanho padrão) |
| Renderizador | sem exigir aceleração: o SDL prefere o acelerado e cai para o de software (VM sem 3D, desktop remoto); se nem a janela, o renderizador ou as texturas puderem ser criados, o programa escreve o motivo no `stderr` e sai com 1 |
| Som | o áudio é iniciado à parte do vídeo: sem servidor de som o jogo abre mudo ("audio disabled" no `stderr`) em vez de não abrir |
| Tamanho mínimo | Game Boy e Color 160x144; GBA 320x312; DS 320x360 (o menu de remapeamento precisa de espaço) |
| Desenho | o quadro vai no maior múltiplo inteiro que cabe, centralizado, sem suavização (no DS, o menu escolhe nítido ou suave) |
| Tela cheia | F11 |
| Menu | Esc |
| Fechar | fechar a janela, ou "Sair do jogo" no menu; o save é gravado ao sair |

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
- O Select do controle é botão do jogo e não abre o menu; só o Esc abre.
- **DS: o mouse é a caneta.** O botão esquerdo do mouse, apertado dentro da tela de baixo, é um toque; enquanto estiver apertado, a caneta
  acompanha o mouse (presa à borda se ele sair da tela). O cursor vira uma cruz sobre a tela de toque.

## Menu (Esc)

O jogo pausa, a imagem escurece e o menu aparece por cima. Navegação: setas, Enter (ou Espaço) e Esc no teclado; D-pad, analógico, A (o
botão de baixo do controle) para confirmar e B para voltar. Esq/Dir ajustam valores.

| Item | Efeito |
| --- | --- |
| Voltar ao jogo | fecha o menu |
| Volume | de 0 a 100% em passos de 10; 0% mostra "Mudo"; cada ajuste toca um bipe de 100 ms (440 Hz) no volume novo |
| Velocidade do turbo | 0,1x, 0,25x, 0,5x, 0,75x, 1x, 1,25x, 1,5x, 2x, 3x, 4x (padrão), 6x, 8x, 16x e Máx ("Máx, mudo") |
| Modo do turbo | Segurar (vale enquanto o botão está apertado) ou Alternar (cada clique liga ou desliga) |
| Disposição das telas (DS) | Empilhadas (padrão) ou Lado a lado |
| Filtro da imagem (DS) | Nítido (escala inteira, padrão) ou Suave (preenche a janela com filtro linear) |
| Trocar as telas (DS) | inverte qual tela vai em cima |
| Data e hora | só nos jogos com relógio (da segunda geração em diante): ver [data-e-hora.md](data-e-hora.md) |
| Cabo link (Game Boy, Color e GBA) | liga ou desliga a conexão com outra janela (ver [conexao-entre-janelas.md](conexao-entre-janelas.md)) |
| Remapear teclado / controle | uma ação por linha; Enter captura a próxima tecla ou botão |
| Restaurar padrões | volta tudo (inclusive o relógio) ao padrão |
| Sair do jogo | fecha |

**Remapear.** Cada botão do aparelho e o turbo são ações. Captura a próxima tecla, botão ou gatilho; se a entrada já era de outra ação,
as duas trocam; Esc e F11 são reservados; Esc cancela a captura; sem controle conectado, avisa e não captura (o analógico esquerdo
continua direcional).

## Turbo, câmera lenta e som

- Com velocidade diferente de 1x aparece um indicador no canto (`>> 4.0x` ou `<< 0.5x`). Abaixo de 1x o turbo vira câmera lenta.
- O som acompanha a velocidade (mais agudo e rápido no turbo, mais grave e lento na câmera lenta), por reamostragem (**em 0,1x o buffer de 4096 amostras por quadro é
  insuficiente e o som falha**, R6); "Máx" roda o mais rápido
  possível e fica sem som. Com a conexão entre janelas ativa e conectada, o turbo fica de fora (o outro jogo não acompanharia).
- Em velocidade v o vídeo desenha 1 de cada v/2 quadros (em Máx, 1 de cada 8), para o desenho não ser o gargalo.
- O áudio é o relógio do jogo: 44100 Hz, estéreo, 16 bits; o laço espera a fila de som baixar para cerca de 3 quadros (uns 50 ms).
- **Volume:** curva quadrática (ganho = nível²: 50% é um quarto da amplitude), aplicada antes de qualquer reamostragem.

## Perfis e trava do save

- `--perfil N` (1 a 4) dá a cada janela o seu save: o perfil 1 usa o caminho de sempre e os outros acrescentam `-perfilN` antes da extensão
  (`pokemon-red-perfil2.sav`). Serve para abrir duas cópias do mesmo jogo ao mesmo tempo, por exemplo para trocar Pokémon entre elas. O
  AppImage tem a ação "Abrir perfil 2" no menu do ícone.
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
| Ponto de encontro do link | `$XDG_RUNTIME_DIR/pokemon-native/link-<geração>.sock` (pasta 0700) |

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
| `clock` | `pc` ou `set` | todos (só tem efeito onde há relógio) |
| `clock_offset` | segundos somados ao relógio do PC (só vale com `clock=set`) | todos |
| `layout` | `vertical` ou `horizontal` | DS |
| `filter` | `sharp` ou `smooth` | DS |
| `swap` | `0` ou `1` | DS |
| `key.<ação>` | nome SDL da tecla (por exemplo `Return`, `Left Shift`) | todos |
| `pad.<ação>` | nome SDL do botão, `lefttrigger`, `righttrigger` ou `none` | todos |

As ações são as chaves da tabela `BUTTONS` do sistema (`up`, `down`, `left`, `right`, `a`, `b`, `start`, `select`; `l`, `r` no GBA e no DS;
`x`, `y` no DS) mais `turbo`.

**Leitura tolerante.** Linhas inválidas (nome de tecla desconhecido, velocidade não numérica ou fora da faixa, volume fora de 0 a 100,
texto solto) são ignoradas; campos ausentes mantêm o padrão; arquivo inexistente não é erro. Um deslocamento de relógio que levaria a data
para fora de 2000–2099 volta para o relógio do PC. O fuzz do arquivo (`make fuzz-clock`) confere essas invariantes sob ASan/UBSan.

## Linha de comando

```
<binário> ROM [--scale N] [--save ARQUIVO] [--config ARQUIVO] [--perfil N] [--clock AAAA-MM-DDTHH:MM]
          [--link | --no-link] [--link-sock CAMINHO]
<binário> ROM --headless --frames N [--press QUADRO:BOTÃO[:DURAÇÃO]]... [--shot QUADRO:ARQUIVO.ppm]... [--touch QUADRO:X:Y[:DURAÇÃO]]...
```

| Opção | Efeito |
| --- | --- |
| `--scale N` | escala inicial da janela (1 a 32) |
| `--save`, `--config` | outro caminho para o save e para as configurações |
| `--perfil N` | perfil de 1 a 4 |
| `--clock AAAA-MM-DDTHH:MM` | relógio do console só nesta sessão (não vai para o arquivo; 2000 a 2099); no Game Boy Color muda o contador do save |
| `--link`, `--no-link` | liga ou desliga a conexão com outra janela (valem mais que o arquivo); `--link-sock` troca o ponto de encontro (testes) |
| `--headless --frames N` | roda N quadros sem janela e sem som (os testes e as capturas usam este modo) |
| `--press QUADRO:BOTÃO[:DURAÇÃO]` | aperta um botão (`up`, `down`, `left`, `right`, `a`, `b`, `start`, `select`, `l`, `r`, `x`, `y`, conforme o aparelho) no quadro indicado, por DURAÇÃO quadros (padrão 5) |
| `--shot QUADRO:ARQUIVO.ppm` | grava o quadro em PPM (no DS, as duas telas, uma sobre a outra) |
| `--touch QUADRO:X:Y[:DURAÇÃO]` | (DS) toca a tela de baixo no pixel X,Y (0–255, 0–191), por DURAÇÃO quadros (padrão 6) |
| `--log-touch` | (DS) imprime cada mudança da caneta (usado pelo teste de janela real) |

No modo sem janela, o programa imprime ao final uma linha com o estado do processador (`ran N frames, pc=... illegal_op=...` no Game Boy;
`pc`, `cpsr` e instruções indefinidas no GBA; `pc` das duas CPUs no DS). Um `illegal_op` ou `undefined` diferente de zero é um defeito do
motor ou da ROM.

Limites do modo sem janela: até 256 `--press` e 64 `--shot` nos aparelhos de uma tela; 4096 `--press`, 1024 `--touch` e 128 `--shot` no DS.

Para a tabela de teclas padrão, o texto de ajuda do próprio programa (`<binário>` sem argumentos) mostra a lista do sistema.
