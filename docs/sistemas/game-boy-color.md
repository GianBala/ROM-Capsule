# Game Boy Color (Gold, Silver, Crystal e Yellow)

O motor do Game Boy Color está em `systems/gbc/src/`. É o motor do Game Boy original acrescido do modo Color, do relógio do cartucho
(MBC3 com timer), de mais tipos de cartucho e da prova com ROMs de terceiros. A CPU é a mesma SM83, e por isso este motor roda também
cartuchos de Game Boy original (é com ele que as ROMs de teste de DMG rodam).

## Os jogos

| Jogo | Cabeçalho (0x143) | Cartucho | Dados em `~/.local/share/` |
| --- | --- | --- | --- |
| Pokémon Gold | 0x80 (Color ou original) | MBC3 + relógio + bateria, 2 MiB, RAM de 32 KiB | `pokegold-native/` |
| Pokémon Silver | 0x80 | igual | `pokesilver-native/` |
| Pokémon Crystal | 0xC0 (só Color) | igual | `pokecrystal-native/` |
| Pokémon Yellow | 0x80 (Color ou original) | MBC5 + bateria, 1 MiB, RAM de 32 KiB, sem relógio | `pokeyellow-native/` |

O motor liga o modo Color quando o cabeçalho tem o bit 7. Sem ele, roda como Game Boy original.

**O Yellow neste motor (desde 12/11/2026).** O Yellow ocidental é nativo do Color: no arranque (A = 0x11) o jogo grava as paletas e os atributos de tile que o
Color usa, e é isso que dá a ele as cores por tile (sombra azul do logo, piso e móveis de cores próprias, água azul na abertura). No motor do Game Boy original
ele saía com uma paleta única (amarelo, vermelho e preto), só uma aproximação. O `game.conf` dele tem `SYSTEM=gbc` e `LINK_SYSTEM=gb`: o jogo roda aqui, mas
conecta na **geração `gb1`** do link, a do Red e do Blue, e não na `gb2` do Gold, Silver e Crystal, para continuar trocando com o Red e o Blue
([../conexao-entre-janelas.md](../conexao-entre-janelas.md#o-yellow-roda-no-motor-do-color-e-conecta-como-game-boy)). O save é o mesmo arquivo de 32 KiB.

## O que o modo Color acrescentou

| Área | O que faz |
| --- | --- |
| Arranque | A = 0x11 (é como o jogo sabe que está num Color) e paletas brancas |
| Memória | VRAM com 2 bancos (FF4F); WRAM com 8 bancos (FF70, 0 vale 1; C000–CFFF fixo; o eco segue o banco) |
| Vídeo | atributos de tile no banco 1 da VRAM (paleta 0–7, banco do tile, espelho em X e em Y, fundo na frente); 8 paletas de fundo e 8 de sprites em RGB555 (FF68–FF6B, com autoincremento; durante o desenho, o modo 3, a leitura dos registradores de dados dá 0xFF e a escrita se perde, mas o índice avança); a CPU lê o STAT, a VRAM e a OAM 3 pontos adiante do desenho (0 em velocidade dupla) e uma escrita no STAT chega ao vídeo 1 ponto depois (testes de aparelho real do Gambatte); sprites com prioridade só pela ordem na OAM; o bit 0 do LCDC só tira a prioridade do fundo |
| DMA | GDMA e HDMA (um bloco de 16 bytes por HBlank, na hora se começar em HBlank ou com a tela desligada): **os bytes passam durante a transferência** (2 por ciclo de máquina) e se perdem com o LCD ligado durante o desenho; a CPU fica parada 8 ciclos de máquina por bloco (o mGBA, cerca de 7,5) |
| Velocidade | KEY1 mais STOP troca para velocidade dupla (a pausa leva 2050 ciclos de máquina depois do STOP, como nos testes `speedchange` do Gambatte); timer e CPU dobram, vídeo e som seguem o relógio fixo, então um quadro continua com 70224 ciclos |
| Outros | porta de infravermelho (sem aparelho na frente), registradores só do Color leem 0xFF no modo original, halt bug; sair do HALT pela interrupção do timer custa um ciclo de máquina a mais (testes `tima` do Gambatte) |
| Cartuchos | sem MBC, MBC1, MBC3 (com relógio nos tipos 0x0F e 0x10; MBC3 de 4 MiB usa 8 bits de banco) e MBC5; outros são recusados |
| Cor | de 5 para 8 bits por `(x << 3) \| (x >> 2)`, a conta das imagens de referência dos testes |

## Relógio e save (`rtc.c`)

O relógio do MBC3 guarda os cinco contadores crus do chip e segue a regra real de "vai um" (detalhes em
[../data-e-hora.md](../data-e-hora.md)). O `.sav` tem a RAM de 32 KiB mais 48 bytes no fim (5 registradores, 5 travados e o `time()` de 64
bits; aceita também o formato de 44 bytes com `time()` de 32 bits). Ao reabrir, soma o tempo que passou desde o save.

A gravação é atômica (`.tmp` + `fsync` + `rename`), porque Gold, Silver e Crystal desligam a RAM a cada menu que abrem e o save é regravado o
tempo todo: uma queda no meio não pode deixar o arquivo pela metade. Há trava `flock` ao lado do save.

O motor ainda **alinha o contador do relógio com o horário do console**, achando no código do jogo a rotina `FixTime` (ver
[../data-e-hora.md](../data-e-hora.md)).

## Módulos (`systems/gbc/src/`)

Os mesmos do Game Boy (`cpu.c`, `bus.c`, `ppu.c`, `apu.c`, `serial.c`, `gb.h`) com o modo Color, mais `rtc.c` (relógio do MBC3 e alinhamento com
o console) e `machine.h`/`machine_hooks.h`. O `apu.c` é idêntico ao do Game Boy original. `cpu.c` ganha a velocidade dupla e o halt bug; `bus.c`
(371 linhas contra 236) traz o mapa de memória do Color, o HDMA e os tipos de cartucho.

## Quadro extra (26/12/2026)

Igual ao do Game Boy, com o mesmo código (`common/src/halfstep.h`): ver [game-boy.md](game-boy.md). No Gold, no Silver e no Crystal a câmera passa a andar exatamente 1 pixel por quadro.

## Testes

| Teste | O que cobre | Checagens |
| --- | --- | --- |
| `input_test` (comum com o Game Boy) | controles, remapeamento, menu, turbo, volume, configurações, perfil, relógio, cartuchos | 255 |
| `engine_test` | modo Color, DMA, velocidade dupla, MBC1/MBC3/MBC30, relógio (vai-um, fração do segundo, valores fora da faixa), save com relógio gravado de forma atômica, halt bug, alinhamento do contador, e a temporização por ciclo de máquina (opcodes, estouro do TIMA, DIV, `EI`, DMA de OAM, modos do STAT e bloqueios da VRAM e da OAM com a leitura adiantada, paletas bloqueadas no desenho, escrita atrasada no STAT, opcode ilegal, `EI` e `HALT` (também pelo timer), pausa da troca de velocidade, HDMA) | 210 |
| `link_test` (comum) | camada da conexão | 36 |
| `make test-roms` (`gbc_roms`) | 95 ROMs do pacote [c-sp/game-boy-test-roms](https://github.com/c-sp/game-boy-test-roms) v7.0 (SHA-256 do zip fixo em `systems/gbc/scripts/fetch-gbc-tests.sh`) | 95 de 95 |

As 95 ROMs: as 23 de antes (Blargg `cpu_instrs` (11), `instr_timing` e `halt_bug`; `cgb-acid2` e `dmg-acid2`; `mbc3-tester`; `rtc3test`; SameSuite `dma` (4)), mais as ROMs de som de Blargg (`dmg_sound`, `cgb_sound`, conferidas pelo resultado que deixam na RAM do cartucho) e os testes Mooneye que o motor passa
(60 de 75 em modo CGB; o mGBA passa 55 e nenhuma ROM que ele passa falta ao nosso motor).

Total de `make test SYS=gbc`: 501. Mutação: 65 defeitos (prioridade de sprite, HDMA, vai-um do relógio, SVBK, paleta, halt bug, STOP, espelho, cor,
alinhamento do relógio, temporização do timer, do DMA e do STAT, fase de leitura do vídeo, paletas no desenho, HALT pelo timer, pausa da troca de velocidade...), todos pegos; três deles passavam nos testes unitários e ganharam checagens (HDMA imediato, valores fora da faixa,
fração do segundo).

## Critérios usados para criar este motor

- **Reaproveitar o motor do Game Boy original**: a CPU é a mesma, então o trabalho novo ficou no modo Color, no relógio e na prova.
- **Provar com terceiros, não só com testes próprios**: 95 ROMs de teste (Blargg, Matt Currie, SameSuite, Mooneye) passam, inclusive as de som e de temporização fina que no começo não eram usadas.
- **Relógio com a regra real do chip** (contadores crus), porque os jogos dependem de valores fora da faixa em alguns casos e de "vai um" exato.
- **O que o jogador vê é o critério**: o relógio foi corrigido depois que o jogo mostrou a hora errada ([data-e-hora.md](../data-e-hora.md)).
- **Salvar de forma atômica**, porque a RAM é regravada o tempo todo.

## Verificado em jogo

- **Gold:** introdução, novo jogo com o acerto do relógio, quarto, salvar, CONTINUE, cozinha com a mãe, New Bark Town, laboratório do Elm,
  escolha do Cyndaquil, Rota 29 e uma batalha com um Pidgey selvagem (transição, sprites coloridos, barras de HP, Tackle); troca real
  Gold↔Gold; relógio alinhado com o PC.
- **Silver e Crystal:** introdução (a do Crystal tem o Suicune), novo jogo, quarto, salvar e CONTINUE ("SUNDAY DAY 10:00" no Silver); o relógio
  do Crystal foi alinhado e conferido.
- **Yellow (12/11/2026, no motor do Color):** o roteiro de novo jogo (`cenas/roteiros/yellow_criar.txt`) roda até o quarto do jogador, com as cores por tile na abertura,
  no título e no quarto, e grava um save de 32 KiB. As três capturas de referência dele foram regeradas de propósito; as das outros cinco jogos de Game Boy e Color
  seguem iguais. **Não** foi comparado com o mGBA em modo Color nesta rodada.
- Os três aguentaram 60000 quadros (cerca de 17 minutos de jogo) de botões apertados ao acaso, sem opcode ilegal.
- AppImages: a ROM embutida tem o mesmo SHA-1 da original; entre 58,9 e 59,3 quadros por segundo em janela real.

**A armadilha que mais custou tempo:** Gold, Silver e Crystal guardam a pilha de janelas dos menus na RAM do cartucho. O executor de teste
salvava o estado do motor sem a SRAM; ao recarregar com um menu aberto, o jogo mostrou "No windows available for popping." Parecia defeito
do motor e era do teste. Estados de teste precisam incluir a SRAM.

## Limitações

- O som não foi ouvido; foi medido contra o mGBA (razão de RMS de 1,003 a 1,018 por canal) e pelas ROMs de som de Blargg.
- A CPU, o timer, o DMA de OAM e o STAT são por ciclo de máquina e a VRAM e a OAM têm bloqueio por modo (desde 20/10/2026); o HDMA ainda trata o bloco de 16 bytes de uma vez.
- Silver e Crystal não foram jogados além do quarto; batalha só foi vista no Gold. Nenhum jogo foi terminado.
- ROMs só de Game Boy original rodam em tons de cinza neste motor, sem as paletas automáticas do Color (Red e Blue as recebem no motor do Game Boy, ver [game-boy.md](game-boy.md)).
- Sem Mystery Gift. A Time Capsule funciona entre Red, Blue ou Yellow (outra geração de cabo) e Gold, Silver ou Crystal, pela seção **Time Capsule** do launcher ou com o mesmo `--link-sock` nas duas janelas: feita na tela em 18 combinações em 13/11/2026.
- Nenhum controle físico foi testado.

- **Defeitos reproduzidos em revisão independente (18/10/2026), ainda abertos:** os mesmos do Game Boy (R1, R2, R3, C05, C16, C17; C09, C10 e C11 foram corrigidos em 20/10/2026) e o rodapé de relógio inválido com deslocamento indefinido (C15). Detalhes e prioridade em [../defeitos-conhecidos.md](../defeitos-conhecidos.md).
