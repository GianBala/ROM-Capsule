# Game Boy (Red, Blue e Yellow)

O motor do Game Boy original (DMG) está em `systems/gb/src/`. Roda Pokémon Red, Blue (cartucho MBC3 sem relógio) e Yellow (MBC5). É o
primeiro motor do projeto e a base do motor do Game Boy Color ([game-boy-color.md](game-boy-color.md)).

## O que é emulado

O núcleo reproduz o hardware o bastante para rodar o jogo sem boot ROM, com tempo por instrução (não por ciclo de barramento).

| Área | O que faz |
| --- | --- |
| CPU SM83 | 256 opcodes + 256 do prefixo CB; flags Z N H C; DAA; EI com efeito após a próxima instrução; HALT; STOP tratado como NOP; opcodes ilegais registrados em `illegal_op` |
| Ciclos | tabela de ciclos de máquina por opcode; desvio tomado soma +1 (JR, JP) ou +3 (CALL e RET condicionais); despacho de interrupção = 5 |
| Estado pós-boot | A=01 F=B0 BC=0013 DE=00D8 HL=014D SP=FFFE PC=0100; LCDC=91, STAT=85, BGP=FC, OBP0/1=FF, TAC=F8, IF=01, contador interno do DIV = ABCC |
| Memória | ROM 0000–7FFF (banco 0 fixo e banco comutável), VRAM 8000–9FFF, RAM do cartucho A000–BFFF, WRAM C000–DFFF com eco, OAM FE00–FE9F, E/S FF00–FF7F, HRAM FF80–FFFE, IE FFFF; DMA de OAM instantâneo |
| Cartuchos | MBC3 sem relógio (tipos 0x11–0x13) e MBC5 (0x19–0x1E, com ou sem vibração); outros tipos são recusados |
| Vídeo | 456 pontos por linha, 144 visíveis + 10 de VBlank; modo 2 (80), modo 3, modo 0 (a linha é desenhada aos 252 pontos); fundo, janela (com contador interno de linha), sprites 8x8 e 8x16 (no máximo 10 por linha, menor X vence, depois o menor índice na OAM; espelho e prioridade sobre o fundo); paletas BGP, OBP0, OBP1; STAT com interrupções dos modos 0, 1, 2 e LYC por detecção de borda; LCD desligado limpa a tela |
| Cores | 4 tons de cinza: FFFFFF, AAAAAA, 555555, 000000 |
| Timer | DIV de 16 bits (+4 por ciclo de máquina); TIMA incrementa na borda de descida dos bits 9, 3, 5 ou 7; recarga com TMA e interrupção |
| Joypad | registrador P1 com seleção nos bits 4 e 5 (ativo em nível baixo); interrupção ao pressionar |
| Serial | cabo link entre janelas (ver [conexao-entre-janelas.md](../conexao-entre-janelas.md)); sem par, a transferência interna termina em 4096 pontos com SB = 0xFF |
| Som | 2 canais de onda quadrada (o primeiro com sweep), 1 de onda programada, 1 de ruído; sequenciador de quadros a 512 Hz (duração, sweep, envelope); máscaras de leitura NRxx; NR52 liga e desliga; mixagem estéreo por NR50 e NR51 |
| Saída de som | 44100 Hz, estéreo, 16 bits; filtro passa-alta com fator 0,996; ganho 14000 sobre a mixagem normalizada |
| Quadro | 70224 pontos por quadro (59,7275 Hz); `gb_run_frame` termina no VBlank, ou após 2 quadros de ciclos se o LCD estiver desligado |
| Save | RAM da bateria (32 KiB nos três jogos) carregada ao iniciar e gravada quando o jogo desliga a RAM (escrita em 0000–1FFF com valor diferente de 0x0A) com dados alterados, e ao sair; gravação atômica (`.tmp` + `fsync` + `rename`); trava `flock` ao lado do save |

**MBC3** (Red, Blue): banco de ROM de 7 bits (0 vira 1); banco de RAM 0 a 3; a RAM liga com 0x0A; sem relógio (os registradores de relógio
leem `0xFF`); o tamanho da ROM em bancos precisa ser potência de 2; o tamanho da RAM vem do byte 0x149.

**MBC5** (Yellow): banco de ROM de 9 bits (2000–2FFF os 8 baixos, 3000–3FFF o bit 8; o banco 0 pode ser mapeado), banco de RAM de 4 bits (3
nos cartuchos com vibração, em que o bit 3 é o motor) e acesso à RAM limitado ao tamanho dela. O Yellow tem o byte 0x143 igual a 0x80
(compatível com Color): roda como Game Boy original, em cinza, sem nenhuma mudança.

## Módulos (`systems/gb/src/`)

| Arquivo | Responsabilidade |
| --- | --- |
| `gb.h` | estado único `GB` (registradores, memória, vídeo, som, serial), constantes (`SCREEN_W` 160, `SCREEN_H` 144, `T_PER_FRAME`, `JOY_*`) e a interface entre os módulos |
| `cpu.c` | `cpu_step`: executa uma instrução ou atende uma interrupção |
| `bus.c` | carga da ROM e do save, trava, MBC3 e MBC5, mapa de memória, registradores de E/S, timer, `gb_tick` e `gb_run_frame` |
| `ppu.c` | desenho por linha e interrupções de STAT e VBlank |
| `apu.c` | quatro canais, sequenciador de quadros e mixagem |
| `serial.c` | cabo link entre janelas |
| `machine.h`, `machine_hooks.h` | tabela de botões e ganchos do frontend (relógio escondido, nada a gravar) |

O motor não conhece o SDL: `gb_run_frame` produz o quadro em `g->fb` (ARGB) e o som em `g->apu.buf`.

## Interface com o frontend

- Botões (`JOY_*`): direita 1, esquerda 2, cima 4, baixo 8, A 16, B 32, Select 64, Start 128.
- `gb_load(g, rom, sav)`, `gb_save`, `gb_free`, `gb_run_frame`, `gb_set_joy(g, máscara, apertado)`.
- Sem relógio do cartucho: `clock_menu_mode` devolve `CLOCK_HIDDEN`.

## Testes

| Teste | O que cobre | Checagens |
| --- | --- | --- |
| `input_test` (`common/tests/input_test_gb.c`, também usado pelo Color) | controle virtual do SDL, remapeamento, menu, turbo, volume, reamostrador de áudio, salvar e carregar configurações, perfil, relógio e menu "Data e hora", e o carregamento dos cartuchos (MBC5, tipos recusados, vibração, banco de ROM de 9 bits com uma ROM sintética de 8 MiB) | 255 |
| `engine_test` | save atômico, trava entre janelas, janela sem ROM de jogo | 27 |
| `link_test` (comum) | a camada da conexão (sockets de verdade) | 36 |

Total do sistema: 318 verificações (`make test SYS=gb`). Mutação: 33 defeitos plantados (MBC3, MBC5, save, perfis, link, serial, relógio do
menu), todos pegos. Não há `make test-roms` para o motor DMG puro; as ROMs de terceiros do Game Boy rodam no motor do Color, que roda também
cartuchos DMG (ver [game-boy-color.md](game-boy-color.md)).

## Critérios usados para criar este motor

- **Escrever do zero, em C, sem dependência além do SDL2**, para ter controle do código e um binário pequeno (cerca de 90 KB no começo).
- **Rodar o jogo sem boot ROM**: o motor começa do estado pós-boot (tabela acima), o que evita fornecer a BIOS.
- **Tempo por instrução com PPU por linha**: suficiente para os jogos de Pokémon; testes de precisão (Blargg `mem_timing`, Mooneye) não foram
  usados neste motor. Se um jogo falhar, começar pela temporização fina da PPU e do timer.
- **Núcleo separado da janela**: o motor roda sem SDL, em modo `--headless`, nos testes e nas capturas.
- **Cartuchos só quando um jogo precisa**: MBC3 para Red e Blue, MBC5 para o Yellow; MBC1, sem MBC e relógio ficaram para quando outro cartucho
  precisar (o Color os tem).
- **Verificar medindo**: velocidade (59 a 60 quadros por segundo em janela real, cerca de 2700 sem janela, acima de 1000 no turbo Máx),
  áudio pelos dados (nível RMS, sem corte), layout do menu desenhado em três tamanhos, janela com `xprop`.

## Limitações

- Sem Game Boy Color nem Super Game Boy (a ROM do Yellow roda em cinza, sem moldura nem paletas do SGB).
- Sem relógio do cartucho, halt bug nem STOP completo (STOP é tratado como NOP).
- Sem bloqueio de acesso à VRAM e à OAM nem temporização por ciclo.
- O som foi verificado por dados, nunca ouvido; nenhum controle físico foi testado.
- Jogado de verdade: o Red até o Centro Pokémon (nos testes de troca entre janelas); Blue e Yellow até a abertura, o título e o diálogo do Prof. Oak.

- **Defeitos reproduzidos em revisão independente (18/10/2026), ainda abertos:** ROM truncada aceita com leitura fora do heap (R1), trava do save que pode falhar em silêncio (R2), erros de gravação sem aviso (R3), save de tamanho inesperado sobrescrito (C05), interrupção STAT do HBlank perdida (C09), `EI;EI` (C10), DIV/TAC sem borda (C11), vazamento nas falhas de carga (C16) e alocações sem conferência (C17). Detalhes e prioridade em [../defeitos-conhecidos.md](../defeitos-conhecidos.md).

Veja também [jogos.md](../jogos.md) para a ficha de cada jogo e [limitacoes-e-futuro.md](../limitacoes-e-futuro.md).
