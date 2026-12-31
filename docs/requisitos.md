# Catálogo de requisitos

Os requisitos usados para construir e aceitar o projeto, com identificadores estáveis. Nasceram na especificação do primeiro AppImage (o do
Pokémon Red) e foram ampliados a cada sistema e recurso. A coluna "Vale para" diz onde o requisito se aplica; "Valor ou critério" é o que
foi usado como régua. Os critérios de aceitação e o método de cada verificação estão em [testes-e-verificacao.md](testes-e-verificacao.md);
como criar um motor, um jogo ou um recurso, em [criterios-de-criacao.md](criterios-de-criacao.md).

## EMU: emulação do Game Boy (e do Color)

O núcleo reproduz o hardware o bastante para rodar o jogo sem boot ROM, com tempo por instrução. Detalhes em
[sistemas/game-boy.md](sistemas/game-boy.md) e [sistemas/game-boy-color.md](sistemas/game-boy-color.md).

| ID | Requisito | Valor ou critério | Vale para |
| --- | --- | --- | --- |
| EMU-01 | CPU SM83 completa | 256 opcodes + 256 do prefixo CB; flags Z N H C; DAA; EI com efeito após a próxima instrução; HALT; STOP; opcodes ilegais registrados em `illegal_op` | gb, gbc |
| EMU-02 | Ciclos | tabela de ciclos de máquina por opcode; desvio tomado soma +1 (JR, JP) ou +3 (CALL, RET condicionais); despacho de interrupção = 5 | gb, gbc |
| EMU-03 | Estado pós-boot | A=01 F=B0 BC=0013 DE=00D8 HL=014D SP=FFFE PC=0100; LCDC=91, STAT=85, BGP=FC, OBP0/1=FF, TAC=F8, IF=01, DIV interno = ABCC (Color: A = 0x11) | gb, gbc |
| EMU-04 | Mapa de memória | ROM, VRAM, RAM do cartucho, WRAM com eco, OAM, E/S, HRAM, IE; DMA de OAM instantâneo | gb, gbc |
| EMU-05 | Cartuchos | Game Boy: MBC3 sem relógio (0x11–0x13) e MBC5 (0x19–0x1E). Color: sem MBC, MBC1, MBC3 com relógio (0x0F–0x13) e MBC5; outros recusados | gb, gbc |
| EMU-06 | Vídeo (PPU) | 456 pontos por linha, 144 visíveis + 10 de VBlank; fundo, janela com contador interno, sprites 8x8 e 8x16 (10 por linha); STAT com interrupções dos modos e LYC por borda | gb, gbc |
| EMU-07 | Cores | Game Boy: 4 tons (FFFFFF, AAAAAA, 555555, 000000). Color: 8 paletas de fundo e 8 de sprites em RGB555, convertidas por `(x << 3) \| (x >> 2)` | gb, gbc |
| EMU-08 | Timer | DIV de 16 bits; TIMA incrementa na borda de descida dos bits 9, 3, 5 ou 7; recarga com TMA e interrupção | gb, gbc |
| EMU-09 | Joypad | P1 com seleção nos bits 4 e 5 (ativo em nível baixo); interrupção ao pressionar | gb, gbc |
| EMU-10 | Serial | com cabo link: troca de byte com o par; sem par, a transferência interna termina em 4096 pontos com SB = 0xFF e interrupção 3 | gb, gbc |
| EMU-11 | Som (APU) | 2 canais quadrados (um com sweep), 1 de onda, 1 de ruído; sequenciador de quadros a 512 Hz; máscaras de leitura NRxx; mixagem estéreo | gb, gbc |
| EMU-12 | Saída de som | 44100 Hz, estéreo, 16 bits; passa-alta com fator 0,996; ganho 14000 | gb, gbc |
| EMU-13 | Quadro | 70224 pontos por quadro (59,7275 Hz); `gb_run_frame` termina no VBlank | gb, gbc |
| EMU-14 | Modo Color | VRAM com 2 bancos, WRAM com 8, atributos de tile, GDMA e HDMA, velocidade dupla (KEY1 + STOP, 2050 ciclos), infravermelho sem aparelho | gbc |
| EMU-15 | Relógio do MBC3 | cinco contadores crus com a regra real de "vai um"; `.sav` com 48 bytes extras (5 registradores, 5 travados, `time()` de 64 bits) | gbc |

## EMU-GBA e EMU-NDS: os outros sistemas

| ID | Requisito | Valor ou critério | Vale para |
| --- | --- | --- | --- |
| GBA-01 | CPU ARM7TDMI | ARM e Thumb, modos com registradores sombreados, exceções e IRQ | gba |
| GBA-02 | BIOS por código (HLE) | SWI 0x00–0x18 e 0x1F, stub de IRQ e valores da BIOS lida de fora; nenhum arquivo de BIOS | gba |
| GBA-03 | Barramento | mapa de memória, E/S byte a byte, DMA de 4 canais (inclusive som), temporizadores com cascata, tempos de espera | gba |
| GBA-04 | Vídeo | modos 0–5, fundos de texto e afins, sprites normais e afins, janelas, alpha, brilho, mosaico, prioridades | gba |
| GBA-05 | Som | 4 canais PSG + 2 FIFOs por DMA e temporizador; 44100 Hz | gba |
| GBA-06 | Save | SRAM e Flash de 64 e 128 KiB com a máquina de estados real; tipo detectado pela assinatura na ROM; EEPROM fora | gba |
| GBA-07 | Relógio S-3511A | porta GPIO em 0x080000C4; só Ruby, Sapphire e Emerald | gba |
| NDS-01 | CPUs | ARM946E-S (ARMv5TE, CP15 com ITCM e DTCM) e ARM7TDMI num só interpretador | nds |
| NDS-02 | Boot sem BIOS | WRAMCNT=3, DTCM em 0x03000000, pilhas e CP15 como a BIOS deixa; BIOS simulada e firmware sintético | nds |
| NDS-03 | Memória e sistema | barramentos separados, TCM, VRAM mapeável, WRAM compartilhada, FIFO de IPC, DMA, temporizadores, divisor e raiz por hardware | nds |
| NDS-04 | Vídeo | dois motores 2D (A e B) e 3D por software | nds |
| NDS-05 | Som | 16 canais (PCM, ADPCM, ruído, PSG), volume e pan | nds |
| NDS-06 | Cartão e SPI | leitura da ROM por comando; save Flash de 512 KB; toque (TSC); RTC (S-35199A01) | nds |
| NDS-07 | Duas telas e toque | empilhadas ou lado a lado; o mouse é a caneta na tela de baixo | nds |
| NDS-08 | Wi-Fi | chip de Wi-Fi emulado como o aparelho (registradores, transmissão e recepção de quadros, beacons, ciclo multijogador) e conexão entre duas janelas pela linha de comando (`--link`), em teste (18/11/2026); sem rede de verdade e sem infravermelho | nds |
| NDS-09 | Slot 2 (cartucho de GBA) | `--slot2 CAMINHO.gba` põe um cartucho de GBA no slot 2: a ROM em 0x08000000 (espelhada pela capacidade do chip) e a Flash de 128 KiB do save em 0x0A000000 (identificação Sanyo, gravar byte, apagar setor e chip, dois bancos), com os direitos do EXMEMCNT; `--slot2-save` com trava, cópia de segurança e gravação atômica; sem cartucho o barramento vazio de sempre; serve ao Pal Park (migração conferida pelos bytes com os 5 jogos de geração 4 e os 5 de GBA, e igual ao melonDS no save do GBA; 1/12/2026); item "Cartucho de GBA" no menu e opções `slot2` e `slot2_dir` no arquivo de configurações | nds |
| NDS-10 | Receptor do Download Play (Poké Transfer) | `--receber-download` (com `--link`): a janela faz o papel do Download Play do firmware, baixa o programa filho que um jogo de geração 5 distribui (beacons, autenticação, associação, nome, RSA, pacotes, final) e dá a partida nele com o cartão do slot 1; serve ao Poké Transfer (conferido pelos bytes dos dois saves com o Black e o White 2 e os 5 jogos de geração 4; 1/12/2026); item "Enviar pelo Poké Transfer" no menu (só na sessão) | nds |
| NDS-11 | Grupo de até 4 janelas | De 2 a 4 janelas da mesma geração se ligam por uma malha de pares (`dsgroup.c`, um `DsLink` por vizinho; um lugar de 0 a 3 pego por uma trava que cai se a janela morrer; sem lugar livre, "grupo cheio"), com uma só linha do tempo (entrada em duas etapas: a janela nova roda sozinha até a fase do quadro dela bater com a do grupo e entra no tempo de um membro), limite de avanço = o menor entre os vizinhos, quadros do ar difundidos a todos, fila de recepção do chip de 16 com desempate pelo emissor e contador do que se perde, menu aberto de uma segura as outras com aviso de quem. O MAC passou a ser `00:09:BF:<jogo>:<papel>:<perfil>` (cada jogo tem o seu byte), então dois jogos diferentes no perfil 1 (os saves de verdade) se ligam. Conferido: `dsgroup_test` (as 24 ordens de entrada, reunião por sockets de verdade, pausa, conflito de grupos, lugares, fuzz), `engine_test` (MAC e fila) e a Union Room com 2, 3 e 4 janelas nas gerações 4 e 5 (`ur_n.py`); 2/12/2026 | nds |

## UI: interface

| ID | Requisito | Valor ou critério | Vale para |
| --- | --- | --- | --- |
| UI-01 | Janela | título = `NAME`; redimensionável; mínimo 160x144 (GB, GBC), 320x312 (GBA), 320x360 (DS); padrão 4x; quadro no maior múltiplo inteiro que cabe, centralizado, sem suavização; F11 alterna tela cheia | todos |
| UI-02 | Identificação da janela | ícone 64x64 embutido; classe da janela = `ID`, definida antes do `SDL_Init` | todos |
| UI-03 | Teclado padrão | setas, Z = A, X = B, Enter = Start, Backspace = Select, Tab = turbo, Esc = menu, F11 = tela cheia; GBA: A = L, S = R; DS: S = X, A = Y, Q = L, W = R | todos |
| UI-04 | Controle | até 4 (`SDL_GameController`), D-pad ou analógico (zona morta 16000 de 32767), botão da direita = A, de baixo = B, Start, Back = Select, gatilho direito = turbo, R3 (clique do analógico direito) = menu; só com a janela em foco | todos |
| UI-05 | Entrada somada | teclado e controle somam o estado; ao sair do menu, botões do controle apertados ficam ignorados até soltarem | todos |
| UI-06 | Menu | Esc abre, e no controle o R3 (que também fecha); jogo pausa e a imagem escurece; navegação por teclado ou controle; itens: Voltar, Volume, Velocidade do turbo, Modo do turbo, (DS: Disposição, Filtro, Trocar telas), Data e hora, (GB/GBC/GBA: Cabo link), Remapear teclado, Remapear controle, Restaurar padrões, (GB/GBC/GBA/DS: Reiniciar o jogo), Sair | todos |
| UI-07 | Select do controle | não abre o menu (é botão do jogo) | todos |
| UI-08 | Remapear | uma ação por botão do aparelho mais o turbo e, só no controle, o botão do menu; captura a próxima entrada; entradas repetidas trocam; Esc e F11 reservados; sem controle, avisa | todos |
| UI-09 | Velocidade do turbo | 0,1x a 16x e Máx; padrão 4x; abaixo de 1x é câmera lenta; Máx sem som | todos |
| UI-10 | Modo do turbo | Segurar ou Alternar; indicador no canto fora de 1x | todos |
| UI-11 | Som fora da velocidade normal | acompanha a velocidade; o áudio é o relógio; fila de cerca de 4 quadros (~67 ms), até 8 depois de uma falta | todos |
| UI-12 | Volume | 0 a 100% em passos de 10; curva quadrática; bipe de 100 ms a 440 Hz a cada ajuste | todos |
| UI-13 | Taxa do monitor | em qualquer velocidade, no máximo um quadro por atualização do monitor em que a janela está: com o jogo mais lento que o monitor todos aparecem; com ele mais rápido (turbo), um por atualização, e os outros não são desenhados | todos |
| UI-14 | Texto do menu | fonte bitmap 8x16 de 1 bit (Latin-1) em escala inteira; painel de 38 colunas | todos |
| UI-15 | Toque pelo mouse | o botão esquerdo, dentro da tela de baixo, é um toque; acompanha o mouse apertado, preso à borda | nds |
| UI-16 | Disposição das telas | empilhadas ou lado a lado; nítido ou suave; trocar as telas | nds |
| UI-17 | Idioma do menu | o menu (Esc), as dicas e os avisos têm duas línguas: inglês (o padrão) e português; o item "Language" ("Idioma") troca na hora, sem reiniciar o jogo, e grava `language=en` ou `language=pt`; "Restaurar padrões" não muda o idioma; o título da janela e os avisos da conexão seguem o mesmo idioma | todos |
| UI-18 | G-Sync e FreeSync | no Windows, sem opção no menu: Direct3D 11 com a imagem sincronizada, só na janela em foco e só se todos os quadros cabem no monitor; em tela cheia e em janela | todos |
| UI-19 | Tamanho da janela ao abrir | padrão, último usado, pequena, média, grande (50, 70 e 90% do que cabe), maximizada ou tela cheia; escolhido no launcher (`--janela`) e guardado nas configurações do jogo; `--scale` e o grupo de janelas mandam mais | todos |
| UI-20 | Quadro extra | opção do menu Vídeo, desligada por padrão; ligada, só muda a imagem da janela: a do aparelho, a memória e o save são os mesmos | gb, gbc, nds, 3ds |

## PER: persistência

| ID | Requisito | Valor ou critério | Vale para |
| --- | --- | --- | --- |
| PER-01 | Save do cartucho | carregado ao iniciar se existir; gravado quando o jogo o fecha (GB), quando "assenta" (GBA e DS: ~1 s) e ao sair | todos |
| PER-02 | Local do save | AppImage: `~/.local/share/<DIR>/<ID>.sav`; binário ou `./jogar`: `<ROM>.sav` na pasta atual; `--save` escolhe | todos |
| PER-03 | Configurações | `settings.cfg` na pasta de dados (`SDL_GetPrefPath`); `--config` escolhe | todos |
| PER-04 | Formato | linhas `chave=valor` ([frontend-e-configuracoes.md](frontend-e-configuracoes.md#arquivo-de-configurações)) | todos |
| PER-05 | Gravação atômica | arquivo temporário, `fsync`, `rename` | todos |
| PER-06 | Leitura tolerante | linhas inválidas ignoradas; campos ausentes mantêm o padrão; arquivo inexistente não é erro | todos |
| PER-07 | Trava do save | `flock` num `<save>.lock`; a segunda janela é recusada com aviso | todos |
| PER-08 | Save inválido | tamanho que o aparelho não tem: o arquivo vai para `<save>.invalido`, o jogo começa vazio | nds |
| PER-09 | Perfis | `--perfil N` (1 a 4): save `-perfilN`; configurações compartilhadas | todos |
| PER-10 | Perfil automático | `--perfil auto`: o primeiro perfil (1 a 4) cujo save não está aberto em outra janela; com os quatro abertos, aviso e saída; um `--perfil N` fixo ocupado continua recusado | todos |

## PKG: empacotamento

| ID | Requisito | Valor ou critério |
| --- | --- | --- |
| PKG-01 | Saída | `games/Pokemon-<Jogo>/dist/<APPIMAGE>`, executável, com a ROM dentro (2 a 137 MiB) |
| PKG-02 | Conteúdo do AppDir | `usr/bin/<binário>`, `usr/lib/libSDL2-2.0.so.0` (via `ldd`), `usr/share/<binário>/rom.<ext>`, `<binário>.png`, `<binário>.desktop`, `AppRun` |
| PKG-03 | AppRun | `LD_LIBRARY_PATH` da SDL embutida; integra com o desktop; cria a pasta de dados; executa `<binário> <rom> --save <dados>/<ID>.sav "$@"`; `--integrate` só integra |
| PKG-04 | Integração com o desktop | idempotente, exige `$APPIMAGE`: ícone em `hicolor/256x256/apps/<ID>.png`, `<ID>.desktop` (com a ação "Abrir perfil 2"), `touch` em `hicolor`, `metadata::custom-icon` |
| PKG-05 | Nome | acento só no `NAME`; identificadores técnicos sem acento |
| PKG-06 | Ícone | 256x256, cantos arredondados (22%), contorno duplo; 64x64 embutido no executável; passa no `icon-check` |
| PKG-07 | Ferramenta | `appimagetool` 1.9.1 em `build/tools/`, SHA-256 conferido, apagado se não bater |
| PKG-08 | Compilação | `cc -O2 -std=gnu11 -Wall -Wextra`, SDL2 por `pkg-config`, `-lm`; sem avisos |
| PKG-09 | Desfazer | apagar `<ID>.desktop` e `<ID>.png` e `gio set -t unset <arquivo> metadata::custom-icon` |

## CLK e LNK: relógio e conexão

| ID | Requisito | Valor ou critério | Vale para |
| --- | --- | --- | --- |
| CLK-01 | Relógio virtual | PC (local) ou horário específico + deslocamento, segue andando; faixa 2000–2099 | gbc, gba, nds |
| CLK-02 | O jogo mostra o horário escolhido | verificado comparando com `date` em jogo | gbc, gba (Ruby), nds |
| CLK-03 | Menu "Data e hora" | modo, dia, mês, ano, hora, minuto, aplicar, voltar; campos dão a volta | gbc, gba, nds |
| CLK-04 | `--clock` | só na sessão, não vai para o arquivo | gbc, gba, nds |
| LNK-01 | Só a mesma geração | socket por geração em `$XDG_RUNTIME_DIR/rom-capsule/` (0700), um par | gb, gbc, gba |
| LNK-02 | Passos travados | cada lado só avança até o tempo do par + W; eventos demoram mais que W | gb, gbc, gba |
| LNK-03 | Pausa e desconexão | menu aberto pausa o par; tempo limite de 10 s; fila cheia derruba a conexão | gb, gbc, gba |
| LNK-04 | Troca real | verificada em Red↔Red, Gold↔Gold, Ruby↔Ruby | gb, gbc, gba |

## NF: não funcionais

| ID | Requisito | Valor medido |
| --- | --- | --- |
| NF-01 | Tempo real | 58,3 a 60 quadros por segundo em janela real, com o áudio como relógio |
| NF-02 | Folga | Game Boy: cerca de 2700 quadros por segundo sem janela; DS: 150 a 250 em cenas 3D |
| NF-03 | Latência de som | cerca de 67 ms, até 130 ms enquanto o som falta; 44100 Hz, estéreo, 16 bits |
| NF-04 | Tamanho | AppImage de 2 MiB (Game Boy) a 137 MiB (DS), incluindo a ROM comprimida |
| NF-05 | Dependências em execução | SDL2 embutida; o resto vem do sistema; `libfuse2` para abrir AppImages |
| NF-06 | Portabilidade | Linux x86_64 (testado só no Zorin OS 18) e Windows 10 x64 (1903 ou mais novo para caminhos com acento) (`.exe` por MinGW-w64; a suíte de testes roda só no Linux) |
| NF-07 | Robustez | **objetivo:** ROM ausente, pequena, com tamanho inválido ou cartucho sem suporte: erro claro e saída 1; configuração corrompida não impede o jogo; controle desconectado com botão apertado não deixa nada preso. **Estado:** cartucho sem suporte e ROM ausente são recusados; uma ROM truncada (GB, GBC) e um cabeçalho do ARM7 inválido (DS) **não** são validados ([defeitos-conhecidos.md](defeitos-conhecidos.md): R1, C04) |
| NF-08 | Sem rede em execução, a não ser a pedido | só os scripts de empacotamento e de download das ROMs de teste usam a rede; o jogo abre conexões **só** quando aberto com `--lan` (**Jogar em rede**), e só na rede local |
| NF-09 | Código | compila sem avisos; a lógica de entrada, menu e configurações é testável sem janela; a janela do SDL só no `main` |
| NF-10 | Sem comportamento indefinido | **objetivo.** **Estado:** verificado com ASan/UBSan nas suítes, na ROM de teste e nos nove jogos só no DS (17/10), e no fuzz do relógio (todos); a revisão de 18/10 reproduziu comportamento indefinido no GBA, no GBC e no DS e um vazamento nas falhas de carga do Game Boy ([defeitos-conhecidos.md](defeitos-conhecidos.md)) |
