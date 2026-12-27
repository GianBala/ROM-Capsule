# Game Boy (Red e Blue)

O motor do Game Boy original (DMG) está em `systems/gb/src/`. Roda Pokémon Red e Blue (cartucho MBC3 sem relógio). O Yellow (MBC5) é nativo do
Color e, desde 12/11/2026, roda no motor do Game Boy Color, com as cores por tile do próprio jogo; ele continua trocando com o Red e o Blue porque
conecta nesta geração (`gb1`, ver [../conexao-entre-janelas.md](../conexao-entre-janelas.md)). Este é o primeiro motor do projeto e a base do motor
do Game Boy Color ([game-boy-color.md](game-boy-color.md)).

## O que é emulado

O núcleo reproduz o hardware o bastante para rodar o jogo sem boot ROM. Desde 20/10/2026 a CPU, o timer, o DMA de OAM e o STAT avançam **por ciclo de máquina** (cada acesso à memória leva um ciclo, e a CPU adianta o resto do aparelho a cada acesso); ver ../conformidade-2026-10-20.md.

| Área | O que faz |
| --- | --- |
| CPU SM83 | 256 opcodes + 256 do prefixo CB; flags Z N H C; DAA; EI com efeito após a próxima instrução (um `EI` logo depois de outro não adia); HALT com o halt bug (que não vale com um `EI` pendente: o byte seguinte não se repete); STOP tratado como NOP; **os 11 opcodes ilegais travam o aparelho** no mesmo endereço, com as interrupções desligadas (`illegal_op`) |
| Ciclos | cada leitura e escrita da CPU é um ciclo de máquina (`gb_cpu_read`, `gb_cpu_write`) e avança timer, DMA de OAM e vídeo; ciclos internos de `CALL`, `PUSH`, `ADD SP,e` e desvios são passos extras (`mstep`); despacho de interrupção = 5 ciclos |
| Estado pós-boot | A=01 F=B0 BC=0013 DE=00D8 HL=014D SP=FFFE PC=0100; LCDC=91, STAT=85, BGP=FC, OBP0/1=FF, TAC=F8, IF=01, contador interno do DIV = ABCC |
| Memória | ROM 0000–7FFF (banco 0 fixo e banco comutável), VRAM 8000–9FFF, RAM do cartucho A000–BFFF, WRAM C000–DFFF com eco, OAM FE00–FE9F, E/S FF00–FF7F, HRAM FF80–FFFE, IE FFFF; DMA de OAM por ciclo (o primeiro byte sai dois ciclos depois, e a ROM e a WRAM dividem o barramento com ele); registradores de E/S desconhecidos leem 0xFF |
| Cartuchos | MBC3 sem relógio (tipos 0x11–0x13) e MBC5 (0x19–0x1E, com ou sem vibração); outros tipos são recusados |
| Vídeo | 456 pontos por linha, 144 visíveis + 10 de VBlank; modo 2 (80 pontos), modo 3 (172 + 6 por sprite + `SCX & 7`), modo 0; a linha é desenhada na entrada no HBlank; a VRAM e a OAM ficam fora de alcance nos modos 2 e 3; a CPU lê o STAT, a VRAM e a OAM 3 pontos adiante do desenho (como nos testes de aparelho real do Gambatte), e uma escrita no STAT chega ao vídeo 2 pontos depois; a linha 153 lê LY = 153 só nos 8 primeiros pontos; o LCD ligado começa no modo 0; fundo, janela (com contador interno de linha), sprites 8x8 e 8x16 (no máximo 10 por linha, menor X vence, depois o menor índice na OAM; espelho e prioridade sobre o fundo); paletas BGP, OBP0, OBP1; STAT com interrupções dos modos 0, 1, 2 e LYC por detecção de borda; LCD desligado limpa a tela |
| Cores | 4 tons de cinza: FFFFFF, AAAAAA, 555555, 000000. Quando o `game.conf` do jogo traz `DMG_PAL="fundo sprites0 sprites1"` (Red e Blue; três paletas de quatro cores RGB555), o tom 0 a 3 que o jogo escolhe por BGP, OBP0 e OBP1 vira a cor da paleta, como o Color pintava um cartucho de Game Boy original pelo título (`ppu_palette_init`); `POKE_DMG_GRAY=1` volta ao cinza |
| Timer | DIV de 16 bits (+4 por ciclo de máquina); TIMA incrementa na borda de descida dos bits 9, 3, 5 ou 7 (escrever no DIV ou desligar o timer com o bit em 1 também conta um tique); ao estourar o TIMA lê 0 por um ciclo e só depois recebe o TMA e pede a interrupção (escritas nesses ciclos seguem as regras do aparelho); sair do HALT pela interrupção do timer custa um ciclo de máquina a mais (testes `tima` do Gambatte) |
| Joypad | registrador P1 com seleção nos bits 4 e 5 (ativo em nível baixo); interrupção ao pressionar |
| Serial | cabo link entre janelas (ver [conexao-entre-janelas.md](../conexao-entre-janelas.md)); sem par, a transferência interna termina em 4096 pontos com SB = 0xFF |
| Som | 2 canais de onda quadrada (o primeiro com sweep), 1 de onda programada, 1 de ruído; sequenciador de quadros a 512 Hz **dirigido pelo bit do DIV** (duração, sweep, envelope; os casos de borda do disparo, da varredura, da leitura e da escrita da onda com o canal ligado e dos registradores depois de desligar); máscaras de leitura NRxx; NR52 liga e desliga; mixagem estéreo por NR50 e NR51 |
| Saída de som | 44100 Hz, estéreo, 16 bits; filtro passa-alta com fator 0,996; ganho 46200 sobre a mixagem normalizada (nível do mGBA: razão de RMS de 1,003 a 1,018 nos três canais testados) |
| Quadro | 70224 pontos por quadro (59,7275 Hz); `gb_run_frame` termina no VBlank, ou após 2 quadros de ciclos se o LCD estiver desligado |
| Save | RAM da bateria (32 KiB nos três jogos) carregada ao iniciar e gravada quando o jogo desliga a RAM (escrita em 0000–1FFF com valor diferente de 0x0A) com dados alterados, e ao sair; gravação atômica (`.tmp` + `fsync` + `rename`); trava `flock` ao lado do save |

**MBC3** (Red, Blue): banco de ROM de 7 bits (0 vira 1); banco de RAM 0 a 3; a RAM liga com 0x0A; sem relógio (os registradores de relógio
leem `0xFF`); o tamanho da ROM em bancos precisa ser potência de 2; o tamanho da RAM vem do byte 0x149.

**MBC5**: banco de ROM de 9 bits (2000–2FFF os 8 baixos, 3000–3FFF o bit 8; o banco 0 pode ser mapeado), banco de RAM de 4 bits (3
nos cartuchos com vibração, em que o bit 3 é o motor) e acesso à RAM limitado ao tamanho dela. Foi feito para o Yellow, que tem o byte 0x143 igual a
0x80 (compatível com Color). Até 11/11/2026 ele rodava aqui como Game Boy original, com uma paleta única (`DMG_PAL`: amarelo, vermelho e preto), que era uma
aproximação das cores por tile que o jogo escolhe num Color; hoje o Yellow roda no motor do Color e o MBC5 deste motor continua aceito e testado (ROM
sintética de 8 MiB), mas nenhum dos jogos que rodam aqui o usa.

## Módulos (`systems/gb/src/`)

| Arquivo | Responsabilidade |
| --- | --- |
| `gb.h` | estado único `GB` (registradores, memória, vídeo, som, serial), constantes (`SCREEN_W` 160, `SCREEN_H` 144, `T_PER_FRAME`, `JOY_*`) e a interface entre os módulos |
| `cpu.c` | `cpu_step`: executa uma instrução ou atende uma interrupção, acessando a memória ciclo a ciclo |
| `bus.c` | carga da ROM e do save, trava, MBC3 e MBC5, mapa de memória, registradores de E/S, timer (com o estado do estouro do TIMA), DMA de OAM, `gb_tick` e `gb_run_frame` |
| `ppu.c` | fases da linha por ciclo de máquina (`ppu_tick`), bloqueio da VRAM e da OAM, desenho por linha e interrupções de STAT e VBlank |
| `apu.c` | quatro canais, sequenciador de quadros e mixagem |
| `serial.c` | cabo link entre janelas |
| `machine.h`, `machine_hooks.h` | tabela de botões e ganchos do frontend (relógio escondido, nada a gravar) |

O motor não conhece o SDL: `gb_run_frame` produz o quadro em `g->fb` (ARGB) e o som em `g->apu.buf`.

## Interface com o frontend

- Botões (`JOY_*`): direita 1, esquerda 2, cima 4, baixo 8, A 16, B 32, Select 64, Start 128.
- `gb_load(g, rom, sav)`, `gb_save`, `gb_free`, `gb_run_frame`, `gb_set_joy(g, máscara, apertado)`.
- Sem relógio do cartucho: `clock_menu_mode` devolve `CLOCK_HIDDEN`.

## Quadro extra (26/12/2026)

Andando, os jogos das gerações 1 e 2 movem a câmera 2 pixels a cada dois quadros: 30 passos por segundo, medido nos seis jogos. Com "Quadro extra" ligado (menu Vídeo, desligado por padrão) ela anda 1 pixel por quadro.
O código é um só para o Game Boy e o Color, `common/src/halfstep.h`.

- **A rolagem, e não os pixels.** O PPU guarda a rolagem de cada linha e a OAM dos últimos quadros. No VBlank, o que acabou de andar depois de um quadro parado é desenhado de novo na metade do passo. O que já
  anda todo quadro fica como está, e um salto de mais de 8 pixels não é um passo.
- **Um personagem é seguido inteiro** (`half_find`). Para trocar a perna de quem anda, os jogos o espelham, e as metades trocam de lugar na OAM: seguida só pelo lugar, cada uma parecia andar 8 pixels, e o personagem saía
  partido por um quadro. Vale o passo que explica o maior número de partes do corpo. Conferido em 27/12/2026 nos seis jogos, e no Yellow também com o Pikachu por cima do personagem.
- **O que não anda junto fica como o jogo o desenhou.** Quem está no mesmo lugar da OAM com o mesmo desenho é o mesmo, e quem não saiu do lugar está parado. Se dois sprites dizem ter vindo do mesmo, o corpo mudou de pose, e ele
  aparece inteiro, sem meio. Sem isso, o ícone escolhido no menu de Pokémon da geração 2 saía espremido, e a ave do título do Gold, partida (varredura de 27/12/2026, seis jogos).
- **A tela apagada aparece apagada:** o jogo desliga o vídeo nas portas e nas trocas de tela, e a última imagem do meio do caminho não fica no lugar dela.
- **Só vale se o quadro se refaz igual.** Antes, o mesmo código redesenha o quadro como ele é; se o resultado não for idêntico à imagem do aparelho (a VRAM mudou no meio da tela), a janela mostra a do aparelho.
- **O preço é meio passo de atraso** na câmera. A imagem do aparelho, a memória e o `--shot` não mudam.
- **A freada da geração 1** (`half_walk`, `half_late`, `half_skip`). Red, Blue e Yellow andam 16 pixels em 16 quadros e param um: é do jogo, e sem o quadro extra não se nota. A 1 pixel por quadro virava uma freada, 3,5 vezes
  por segundo. As 16 imagens passam a ocupar o tempo dos 17 quadros, e a do quadro parado não sai (a troca de perna que houver nela aparece no quadro seguinte). Medido no Red em 27/12/2026: o maior intervalo entre dois pixels caiu de 33,6 para 18,4 ms (percentil 99). A imagem
  atrasa até um quadro a mais no fim de cada quadrado do mapa. Num monitor fixo de 60 Hz a parada continua: são 16 imagens para 17 atualizações.
- Para testar sem janela: `--headless --extra`.

## Testes

| Teste | O que cobre | Checagens |
| --- | --- | --- |
| `input_test` (`common/tests/input_test_gb.c`, também usado pelo Color) | controle virtual do SDL, remapeamento, menu, turbo, volume, reamostrador de áudio, salvar e carregar configurações, perfil, relógio e menu "Data e hora", e o carregamento dos cartuchos (MBC5, tipos recusados, vibração, banco de ROM de 9 bits com uma ROM sintética de 8 MiB) | 255 |
| `engine_test` | save atômico, trava entre janelas, janela sem ROM de jogo, temporização por ciclo de máquina (32 opcodes), estouro do TIMA, borda do DIV, `EI; EI`, `IE` na pilha, DMA de OAM, modos do STAT e bloqueios da VRAM e da OAM (com a leitura adiantada e a escrita atrasada), linha 153, opcode ilegal, `EI` e `HALT` (também pelo timer), cores do jogo | 102 |
| `link_test` (comum) | a camada da conexão (sockets de verdade) | 36 |

Total do sistema: 393 verificações (`make test SYS=gb`). Mutação: 50 defeitos plantados (MBC3, MBC5, save, perfis, link, serial, relógio do
menu, temporização do timer, do DMA e do STAT, fase de leitura do vídeo, cores do jogo, HALT pelo timer), todos pegos. **`make test-roms SYS=gb`** (`systems/gb/tests/gb_roms.c`, desde 20/10/2026) roda 72 ROMs de terceiros no motor DMG, cada uma com o tipo de cartucho trocado para MBC3 numa cópia temporária:
dmg-acid2, Blargg (`cpu_instrs`, `instr_timing`, `halt_bug`, `mem_timing`, `oam_bug`, `interrupt_time`, `dmg_sound`; o 10 do `dmg_sound` falha também no mGBA e fica de fora) e a maior parte do Mooneye (60 de 75 passam; o mGBA passa 57): 72 de 72.

## Critérios usados para criar este motor

- **Escrever do zero, em C, sem dependência além do SDL2**, para ter controle do código e um binário pequeno (cerca de 90 KB no começo).
- **Rodar o jogo sem boot ROM**: o motor começa do estado pós-boot (tabela acima), o que evita fornecer a BIOS.
- **Tempo por instrução com PPU por linha** foi a escolha inicial, suficiente para os jogos de Pokémon. Em 20/10/2026 o motor passou à temporização **por ciclo de máquina** para ficar igual ao mGBA nos testes de precisão (Mooneye, Blargg); o custo foi cerca de 20% de velocidade (Red: 2.580 quadros/s sem janela).
- **Núcleo separado da janela**: o motor roda sem SDL, em modo `--headless`, nos testes e nas capturas.
- **Cartuchos só quando um jogo precisa**: MBC3 para Red e Blue, MBC5 para o Yellow (que depois passou ao motor do Color); MBC1, sem MBC e relógio ficaram
  para quando outro cartucho precisar (o Color os tem).
- **Verificar medindo**: velocidade (59 a 60 quadros por segundo em janela real, cerca de 2700 sem janela, acima de 1000 no turbo Máx),
  áudio pelos dados (nível RMS, sem corte), layout do menu desenhado em três tamanhos, janela com `xprop`.

## Limitações

- Sem Game Boy Color nem Super Game Boy (sem moldura nem paletas do SGB; as cores de Red e Blue são as que o Color aplicava a cartuchos de Game Boy original; o Yellow, nativo do Color, roda no motor do Color).
- Sem relógio do cartucho nem STOP completo (STOP é tratado como NOP).
- Os tons do DMG são 0/85/170/255 (iguais ao resultado do `dmg-acid2`); o mGBA usa 0/82/173/255.
- O som foi verificado por dados, nunca ouvido; nenhum controle físico foi testado.
- Jogado de verdade: o Red até o Centro Pokémon (nos testes de troca entre janelas); o Blue até a abertura, o título e o diálogo do Prof. Oak.

- **Defeitos reproduzidos em revisão independente (18/10/2026), ainda abertos:** ROM truncada aceita com leitura fora do heap (R1), trava do save que pode falhar em silêncio (R2), erros de gravação sem aviso (R3), save de tamanho inesperado sobrescrito (C05), vazamento nas falhas de carga (C16) e alocações sem conferência (C17). Corrigidos em 20/10/2026: interrupção STAT do HBlank perdida (C09), `EI;EI` (C10), DIV/TAC sem borda (C11). Detalhes e prioridade em [../defeitos-conhecidos.md](../defeitos-conhecidos.md).

Veja também [jogos.md](../jogos.md) para a ficha de cada jogo e [limitacoes-e-futuro.md](../limitacoes-e-futuro.md).
