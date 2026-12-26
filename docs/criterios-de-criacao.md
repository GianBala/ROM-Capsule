# Critérios de criação

Este documento reúne os critérios usados para criar cada peça do projeto: o que se decidiu antes de escrever, em que ordem se trabalhou e como
se soube que estava pronto. Há quatro partes: os princípios que valem para tudo, a criação de um **motor** (um sistema), a criação de um
**jogo** e a criação de um **recurso** do frontend. O catálogo de requisitos com identificadores está em [requisitos.md](requisitos.md).

## Princípios gerais

1. **Uso pessoal e local.** Nada é distribuído: a ROM é do usuário, vai dentro do AppImage gerado e nunca entra no repositório. O programa não
   usa a rede (só os scripts de empacotamento e de download das ROMs de teste).
2. **Código próprio, dependência mínima.** CPU, memória, vídeo, som, menu e conexão foram escritos aqui. A única dependência de código é o SDL2
   (embutida no AppImage); a fonte do menu é rasterizada de uma fonte livre e embutida como dados.
3. **O jogo é independente em execução; o código é um só.** Cada AppImage tem o seu save, a sua configuração, o seu perfil, o seu ícone e a sua
   entrada no menu. Isso não exige uma cópia do código por jogo (decisão de 18/10/2026, ver [decisoes.md](decisoes.md)).
4. **O motor não conhece a janela.** Roda sem SDL, em modo sem janela, nos testes e nas capturas. Todo o estado do aparelho fica numa estrutura
   só, para poder ser copiada e reposta.
5. **Recusar com clareza em vez de rodar errado.** É o critério: ROM ausente, pequena demais, com tamanho inválido ou com cartucho que o motor não suporta
   deve terminar com uma mensagem clara e código de saída 1, e um save com tamanho que o aparelho não tem não deve ser lido nem sobrescrito (no DS vai para
   `.invalido`). **Hoje o critério é cumprido só em parte:** cartucho sem suporte e ROM ausente são recusados, mas ROM truncada (GB, GBC), cabeçalho do ARM7
   inválido (DS) e save de tamanho inesperado (GB, GBC, GBA) não são validados; ver [defeitos-conhecidos.md](defeitos-conhecidos.md).
6. **Nunca pôr em risco os dados do usuário.** Gravação atômica (arquivo temporário, `fsync`, `rename`); trava para não abrir o mesmo save duas
   vezes (com os limites de [defeitos-conhecidos.md](defeitos-conhecidos.md): R2, R3, C05); configuração lida com tolerância; testes e capturas usam saves e configurações em pastas temporárias, e os saves reais são conferidos por
   hash antes e depois de qualquer trabalho que possa tocá-los.
7. **Medir antes de afirmar.** Toda afirmação sobre o comportamento é *verificada* (teste, ROM de terceiros, jogo executado), *derivada do código*
   ou *não verificada*, e o texto diz qual. Validar periféricos com o que o jogo realmente manda (logando), não só com testes escritos pelo mesmo
   autor; validar o que o jogador **vê** (comparar com `date`, olhar a imagem), não só o que o motor entrega.
8. **Desconfiar do teste que passa de primeira.** Planta-se defeito de propósito (mutação) para ver se algum teste falha.
9. **Reprodutível.** Downloads com SHA-256 fixo; compilação sem avisos; o mesmo código gera os 20 programas; o resultado de uma mudança que não
   devia alterar a imagem é conferido pelo hash das capturas.
10. **Idempotente e reversível.** A integração com o desktop pode rodar a cada execução; desfazê-la é apagar dois arquivos e um atributo.

## Criar um motor

### Escopo: o que o motor precisa fazer

O escopo de um motor é o que **os jogos de Pokémon daquele sistema e as ROMs de teste escolhidas** exigem, não o aparelho inteiro. Por isso:

- O Game Boy original só aceita os cartuchos que Red, Blue e Yellow usam (MBC3 e MBC5); o Color acrescentou MBC1, sem MBC e o relógio, que as
  ROMs de teste ou o Gold, Silver e Crystal exigem.
- O GBA tem a BIOS substituída por código (HLE) só nas chamadas que os jogos e as ROMs de teste usam; não tem EEPROM porque nenhum dos cinco
  jogos a usa.
- O DS tem Wi-Fi e microfone fictícios (só o que a biblioteca dos jogos confere), 3D por software aproximado e nenhum recurso do DSi.

### Ordem de trabalho

1. **CPU**, com a tabela de ciclos, testada com programas escritos à mão (e, onde existe, com ROMs de terceiros).
2. **Barramento e memória**: mapa completo, regiões mapeáveis, tamanho de acesso (8, 16 e 32 bits) respeitado em cada registrador.
3. **Temporizadores, interrupções e DMA.**
4. **Vídeo** (por linha) e **som** (com o filtro e o ganho de saída).
5. **Entrada**, **save** (o tipo que os jogos usam, com a máquina de estados real quando a biblioteca do jogo confere o chip) e **periféricos**
   (relógio, serial/link, toque).
6. **Estado de boot**: o que a BIOS deixaria, ou BIOS simulada, para os jogos começarem sem arquivo de BIOS.
7. **Frontend**: tabela de botões (`machine.h`), ganchos (`machine_hooks.h`) ou um `main.c` próprio.
8. **Verificação** (abaixo) e só então empacotar.

### Critérios de aceitação de um motor

Um motor está pronto quando todos os itens abaixo se cumprem:

| # | Critério | Como se mede |
| --- | --- | --- |
| 1 | compila sem avisos com `-Wall -Wextra` | `make` |
| 2 | o motor roda sem janela e sem ROM de jogo | `make test SYS=<sistema>` passa (suíte sintética) |
| 3 | a CPU concorda com ROMs de terceiros, quando existem | `make test-roms` passa (Color 23/23, GBA todas, DS 23/23) |
| 4 | o jogo de referência roda sem opcode ilegal nem instrução indefinida | `--headless --frames 2200` imprime `illegal_op=00` / `undefined=0` |
| 5 | o jogo mostra introdução, título e controle do personagem | capturas (`--shot`) olhadas |
| 6 | em tempo real com folga | 59 a 60 quadros por segundo em janela real; muito mais sem janela |
| 7 | o som não estoura nem corta | nível RMS, pico e ausência de clipping nos dados de saída |
| 8 | o save grava e relê | CONTINUE depois de reabrir; arquivo com o tamanho do cartucho |
| 9 | os testes detectam defeitos plantados | mutação: todos pegos, nenhuma recusada |
| 10 | sem comportamento indefinido | ASan/UBSan **com vazamentos habilitados** nas suítes e nos jogos (feito no DS e no fuzz do relógio; Game Boy, Color e GBA ainda não passam: C16 e os de [defeitos-conhecidos.md](defeitos-conhecidos.md)) |

### Por sistema: por que o motor tem este nível de fidelidade

| Sistema | Fidelidade escolhida | Motivo | Consequência |
| --- | --- | --- | --- |
| Game Boy | CPU completa, tempo por instrução, PPU por linha, som em 4 canais | os jogos de Pokémon do DMG funcionam assim; precisão de ciclo seria trabalho sem ganho aqui | sem testes de temporização fina; sem bloqueio de acesso à VRAM e à OAM |
| Game Boy Color | o mesmo mais modo Color, HDMA, velocidade dupla, relógio com a regra real do chip | Gold, Silver e Crystal usam tudo isso; o relógio é lido com valores fora da faixa em alguns casos | 23 ROMs de terceiros passam; som e temporização fina sem ROM de teste |
| Game Boy Advance | ARM7TDMI completo, BIOS HLE, DMA e temporizadores com cascata, PPU nos modos 0–5, 4 canais PSG + 2 FIFOs | os cinco jogos usam todos esses recursos | batalha, HBlank e clima só vistos em jogo no FireRed; sem EEPROM |
| Nintendo DS | dois processadores num só interpretador, boot direto, 2D completo, 3D por software, 16 canais, SPI (save, toque, RTC), Wi-Fi local (chip emulado, link entre duas janelas, slot 2 com cartucho de GBA, receptor do Download Play) | os nove jogos precisam de tudo isso para chegar ao controle do personagem | 3D aproximado, sem temporização do barramento, som não ouvido |

## Criar um jogo

Um jogo novo de um sistema que já existe **não tem código novo**: é identidade e dados. O roteiro e os critérios:

1. **Ler o cabeçalho da ROM** e confirmar o sistema, o tipo de cartucho (Game Boy: byte 0x147; GBA: assinatura da biblioteca de save na ROM; DS:
   tamanho do save) e se o motor o suporta. Se não suporta, o trabalho é no motor (e o critério de recusa com mensagem clara continua valendo).
2. **Escolher a identidade** (`game.conf`):
   - `NAME`: o nome que o jogador vê, com acento ("Pokémon Red");
   - `ID`: minúsculas, sem acento nem espaço (`pokemon-red`); é a classe da janela, o nome do `.desktop` e do ícone no tema;
   - `DIR`: `<binário>-native`, a pasta de dados do usuário;
   - `BIN`: nome do binário e dos arquivos internos;
   - `APPIMAGE`: `Pokemon<Jogo>.AppImage`.
   Os quatro precisam ser únicos entre os jogos. **Depois de publicados, `ID`, `DIR` e `APPIMAGE` não mudam** (quebram saves e atalhos).
3. **Preparar o ícone**: uma imagem quadrada de 256x256 com transparência em `assets/<binário>-src.png`; `make GAME=<Jogo> icon` aplica o arredondamento
   (22%) e o contorno duplo; **critério de aceitação:** `icon-check` passa (contraste de pelo menos 12 L* em 95% do contorno, sobre os quatro fundos e os
   quatro tamanhos). Antes dessa regra, quatro ícones falhavam sobre fundo claro.
4. **Compilar e rodar sem janela**: sem avisos; `--headless --frames 600 --shot` mostra o jogo; sem `illegal_op` nem `undefined`.
5. **Rodar com janela**: imagem, som, teclado, controle, menu, turbo, volume.
6. **Gerar o AppImage** e verificá-lo (ROM embutida idêntica por SHA-256; roda de outra pasta; janela com título, classe e ícone certos).
7. **Verificar o jogo em níveis**, anotando o que foi e o que não foi feito (matriz em [testes-e-verificacao.md](testes-e-verificacao.md)):
   introdução → salvar e CONTINUE → uma batalha → relógio (onde há) → troca (onde há).
8. **Atualizar a referência** das capturas ([testes-e-verificacao.md](testes-e-verificacao.md#nível-3-capturas-determinísticas)) e a ficha em
   [jogos.md](jogos.md).

**Definição de pronto de um jogo:** compila sem avisos; AppImage com a ROM conferida; roda sem janela sem opcode ilegal; mostra introdução ou
controle do personagem; grava e relê o save onde foi possível; janela com título, ID e ícone certos; ícone aprovado; testes do sistema e capturas passam;
o que ficou sem verificar está escrito na ficha.

### Critérios que cada família de jogos exigiu

| Família | Critério próprio |
| --- | --- |
| Red e Blue | cartucho MBC3 sem relógio; `0x143 = 0x00`; receita original |
| Yellow | MBC5 com RAM e bateria (0x1B); o motor passou a aceitar 0x19–0x1E (0x1C–0x1E são os com vibração); o byte 0x143 = 0x80 não liga o Color neste motor |
| Gold e Silver | cabeçalho 0x80; relógio do MBC3; o contador do cartucho é corrigido para o jogo mostrar a hora do console |
| Crystal | cabeçalho 0xC0 (só Color); endereços do relógio diferentes, achados pelo padrão de código |
| FireRed e LeafGreen | Flash de 128 KiB; sem relógio; o item "Data e hora" aparece como "(sem relógio)" |
| Ruby, Sapphire e Emerald | Flash de 128 KiB; relógio S-3511A; o deslocamento do save é achado pelo padrão de código (Emerald por ponteiro) |
| Os nove do DS | save Flash de 512 KB; o RTC no formato do NitroSDK; o chip de Wi-Fi emulado (sem rede de verdade; entre duas janelas, pelo link próprio do DS); o toque pelo mouse |

## Criar um recurso do frontend

Cada recurso nasceu de um pedido e foi aceito pelos critérios abaixo. Quando um recurso precisa de algo do aparelho, a diferença vai para
`machine.h` (dado) ou `machine_hooks.h` (comportamento), nunca para um `#if` espalhado pelo código comum.

| Recurso | Critérios de criação |
| --- | --- |
| Menu (Esc; no controle, R3, remapeável) | pausa o jogo; navegável por teclado e controle; o Select do controle **não** abre o menu (é botão do jogo); testável com eventos simulados; cabe em 320x288 |
| Remapeamento | todas as ações remapeáveis; trocar duas ações quando a entrada já era de outra; Esc e F11 reservados; arquivo tolerante; o analógico esquerdo é sempre direcional |
| Turbo, câmera lenta, volume | o som acompanha a velocidade (reamostragem); "Máx" sem som; curva de volume quadrática; abaixo de 1x é câmera lenta; o áudio é o relógio |
| Perfis e trava do save | cada perfil tem o seu save; abrir o mesmo save duas vezes é recusado com aviso, sem corromper; o AppImage oferece "Abrir perfil 2" |
| Data e hora | o jogador escolhe PC ou horário específico que segue andando; o que **o jogo mostra** tem de bater com o escolhido (verificado comparando com `date`) |
| Conexão entre janelas | só a mesma geração; sem rede (socket Unix 0700); passos travados; cada janela sobrevive à outra desaparecer; verificado com troca real |
| Ícone | cantos arredondados e contorno visível em qualquer fundo; verificado numericamente |
| Integração com o desktop | idempotente; o AppRun reescreve o `.desktop` com o caminho real; reversível |
| Modo sem janela | determinístico; imprime o estado do processador no fim; serve para testes e capturas |
| Gravação do save | atômica; sem perder progresso numa queda; um arquivo `.lock` ao lado |

Um recurso **só é considerado pronto quando** tem um teste automático (sem janela), uma verificação em janela ou jogo real quando o teste não
alcança, e uma mutação que o protege.

## Critérios de decisão recorrentes

- **Emular ou aproximar?** Emula-se o que o jogo (ou a ROM de teste) lê e confere; aproxima-se o resto e escreve-se a aproximação como
  limitação (3D do DS, banda base do Wi-Fi, tabelas da BIOS do ARM7).
- **Quando acrescentar um teste?** Quando um defeito escapou da suíte (o teste vem junto do conserto), quando uma mutação escapa e quando um
  periférico passa a ser validado contra o que o jogo manda.
- **Quando recusar?** Cartucho sem suporte, save de tamanho impossível, argumento de linha de comando inválido, ROM inexistente.
- **Quando mexer no motor e quando no frontend?** Se o jogo vê a diferença (hora, toque, save), é no motor; se só o jogador a vê (menu, atalho,
  janela), é no frontend.
- **Quando não unificar?** Quando unir mexe em jogos já verificados sem benefício claro para o jogador (os núcleos do Game Boy e do Color
  continuam separados, ver [limitacoes-e-futuro.md](limitacoes-e-futuro.md)).
