# Nintendo DS (Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2 e White 2)

O motor do DS está em `systems/nds/src/`. É o maior dos quatro: dois processadores (ARM9 e ARM7), duas telas de 256x192, a de baixo sensível ao
toque (que o jogador faz com o botão esquerdo do mouse), 2D, 3D por software e som de 16 canais. Foi escrito do zero. Os arquivos `.3ds` são de
outro console e têm o seu próprio motor, em construção: [nintendo-3ds.md](nintendo-3ds.md).

## Os jogos

| Jogo | Código | Versão | ROM | Dados em `~/.local/share/` | AppImage |
| --- | --- | --- | --- | --- | --- |
| Pokémon Diamond | ADAE | 5 | 64 MiB | `pokediamond-native/` | 25,7 MiB |
| Pokémon Pearl | APAE | 5 | 64 MiB | `pokepearl-native/` | 25,7 MiB |
| Pokémon Platinum | CPUE | 0 | 128 MiB | `pokeplatinum-native/` | 46,4 MiB |
| Pokémon HeartGold | IPKE | 0 | 128 MiB | `pokeheartgold-native/` | 55,3 MiB |
| Pokémon SoulSilver | IPGE | 0 | 128 MiB | `pokesoulsilver-native/` | 55,3 MiB |
| Pokémon Black | IRBO | 0 | 256 MiB | `pokeblack-native/` | 100,3 MiB |
| Pokémon White | IRAO | 0 | 256 MiB | `pokewhite-native/` | 100,3 MiB |
| Pokémon Black 2 | IREO | 0 | 512 MiB | `pokeblack2-native/` | 137,4 MiB |
| Pokémon White 2 | IRDO | 0 | 512 MiB | `pokewhite2-native/` | 137,1 MiB |

O AppImage guarda a ROM comprimida (squashfs/zstd); o jogo lê a ROM direto de lá, sem extrair nada.

## Módulos (`systems/nds/src/`)

Todo o estado do console mora na struct `NDS` (só três buffers de rascunho do vídeo, refeitos a cada linha ou quadro, são `static`).

| Módulo | O que faz |
| --- | --- |
| `nds.h` | tipos, constantes e a struct `NDS` com CPUs, memórias, vídeo, som, cartão e Wi-Fi |
| `cpu.c` | um interpretador para os dois processadores: ARM946E-S (ARMv5TE: CLZ, BLX, aritmética saturada, CP15 com ITCM e DTCM) e ARM7TDMI (ARMv4T), separados pelo campo `is9` |
| `cpu_core.inc` | o núcleo do interpretador, incluído três vezes por `cpu.c`: ARM9, ARM7 (as perguntas sobre o processador somem na compilação, e a TCM, a memória principal e a WRAM do ARM7 são lidas direto) e a versão da temporização do barramento, que passa sempre por `mem.c` e serve de referência para as outras duas nos testes |
| `mem.c` | barramentos do ARM9 e do ARM7: RAM principal, WRAM compartilhada (WRAMCNT), TCM, os bancos de VRAM mapeáveis, registradores de E/S e a janela do Wi-Fi; a BIOS do ARM9 devolve, na leitura de dados de `0xFFFF0020` a `0xFFFF00BB`, o logotipo da Nintendo do cabeçalho do jogo (o NitroSDK o copia e o ARM7 o compara com o do cartucho de GBA; sem isso o Pal Park nem aparece) |
| `sys.c` | boot direto sem BIOS (a área de boot da memória principal como a do melonDS, com o ID do chip pelo tamanho arredondado), temporizadores, DMA, interrupções, FIFO de IPC entre as CPUs, divisor e raiz quadrada por hardware (com o bit de ocupado e a espera do melonDS: 18 ou 34 ciclos do barramento no divisor e 13 na raiz, e o resultado só aparece ao fim), a FIFO de exibição pela memória principal (`DISP_MMEM_FIFO`, pedida por DMA de modo 4 a cada 8 pixels, avaliada por linha), o ID `0xAA` do infravermelho dos cartuchos cujo código começa com `I`, e o avanço de um quadro: cada linha dura 2130 ciclos do barramento e **o HBlank começa no ciclo 1584, quando a linha é desenhada**, e só então dispara o DMA de HBlank |
| `bios.c` | BIOS simulada (HLE): as chamadas SWI que os jogos usam (descompressão, CRC16, divisão, BitUnPack, Huffman...); com `POKE_DS_TIMING=1` cada uma cobra o custo medido no melonDS |
| `timing.h` | a temporização do barramento (opção `POKE_DS_TIMING=1`, desligada por padrão): custo das buscas e dos acessos do ARM9 e do ARM7, caches, desvios, DMA, SPI, cartucho e BIOS; ver [../temporizacao-do-ds.md](../temporizacao-do-ds.md) |
| `cart.c` | cartão (leitura da ROM por comando), save Flash por SPI, firmware sintético, o controlador de toque (TSC) e o relógio (RTC) no barramento SPI |
| `ppu.c` | os dois motores 2D (A e B) em 6 bits por canal como o aparelho: fundos de texto, afins, estendidos e o bitmap grande (modos 0 a 7), objetos (**desenhados no HBlank da linha anterior**, com mosaico), janelas com estado por linha, mistura com o alfa do pixel 3D, efeitos de cor e brilho mestre, modos de exibição (2D, VRAM, FIFO da memória principal) e a captura de tela (fonte B pela VRAM ou pela FIFO); **ligar camadas no `DISPCNT` só vale duas linhas depois** |
| `gpu3d.c` | motor 3D por software em **aritmética inteira**, como o aparelho: comandos de geometria, pilhas de matrizes (ponteiro de 6 bits, com o erro que ainda lê e grava), `BOX_TEST` pelo recorte das seis faces, iluminação bit a bit, recorte nos seis planos, rasterizador com interpolação de W, textura (inclusive 4x4), translucidez, sombras, bordas, névoa, anti-serrilhado, W-buffer |
| `hires.c`, `hires_rast.inc` | o 3D em alta resolução, só para a janela (ver "Alta resolução" abaixo): a cena, as texturas guardadas, a escolha da resolução e o desenho em si, compilado duas vezes (`hires_rast.c`, com o conjunto de instruções básico, e `hires_rast_avx2.c`) |
| `spu.c` | 16 canais de som (PCM, ADPCM, ruído, PSG) com volume e pan na aritmética do melonDS (deslocamento, `>> 10` do pan, `>> 8` no fim), partida adiada para o passo do mixer e passos mudos no começo dos canais PCM e ADPCM; captura de som (as duas unidades gravam a mistura na memória, como o driver de som do NitroSDK usa para o eco), saída direta dos canais 1 e 3, SOUNDBIAS e silêncio pelo POWCNT2 |
| `wifi.c` | o chip Wi-Fi sem rede: só o que a biblioteca WL dos jogos confere ao iniciar |
| `dsgroup.c` | o grupo de até 4 janelas, sobre o `dslink.c`: um lugar (0 a 3, por trava) e uma ligação por vizinho (ponto de encontro `<prefixo>-<a><b>.sock`), a formação do grupo (o que abriu o ponto dá o identificador), a entrada de uma janela nova em duas etapas (`GS_ALIGN`: roda sozinha até a fase do quadro bater e entra no tempo de um membro), o conflito de dois grupos (o de identificador maior se desfaz), o limite de avanço (o menor entre os vizinhos), a pausa e o espelho de estado que a casca lê (`n->link`); `--link-peers N` espera N outras janelas antes do primeiro quadro (modo sem janela) |
| `dlplay.c` | o cliente do Download Play (o papel que o firmware tem quando o jogador escolhe "DS Download Play"), no nível do quadro do ar e sem o chip: escuta os beacons de multiboot, autentica e associa, responde aos comandos do pai (nome, RSA, pacotes numerados, final) no instante em que o chip de um filho responderia e junta o programa baixado, sem conferir a assinatura RSA (`--receber-download` ou o item "Enviar pelo Poké Transfer" do menu; serve ao Poké Transfer) |
| `slot2.c` | o cartucho de GBA do slot 2 (Pal Park): ROM com espelho, Flash de 128 KiB com a máquina de comandos (identificação, gravar byte, apagar setor e chip, dois bancos), os direitos do `EXMEMCNT`, o save com trava, cópia de segurança e gravação atômica (`--slot2`, `--slot2-save`, ou o item "Cartucho de GBA" do menu com `slot2` e `slot2_dir` no arquivo de configurações); sem cartucho o barramento vazio de antes |
| `lineprof.c` | (só em build `-DPOKE_LINKSTAT`) custo de tempo de parede por linha de vídeo, no tempo comum do par: serve para achar onde um jogo pesa e o outro não |
| `main.c` | janela, a textura das duas telas, mouse como caneta, menu, turbo, volume, reinício da máquina (a posição das telas e o toque vêm de `common/src/layout.c`, o filtro e o vsync de `view.c`, o ritmo e o som no turbo de `pace.c`) |
| `machine.h` | tabela de botões (12 botões: A, B, X, Y, L, R, Start, Select e o direcional) |

O DS não usa `machine_hooks.h` nem o `main_single.c`: tem o seu `main.c` (duas telas e toque) e reaproveita `frontend.c`, `menu.c` e
`settings.c` do código comum (com `HAS_SCREENS = 1` e `HAS_LINK = 0`).

## Duas telas e toque

- **Disposição.** `common/src/layout.c` calcula onde ficam as telas: empilhadas (256x384, o padrão), lado a lado (512x192) ou tela grande (a de cima
  inteira e a de baixo pela metade ao lado, 384x192), com escala preencher (fracionária, o padrão), inteira ou mista, e a troca das telas (que muda as
  posições, não o que cada retângulo recebe). O menu (Esc, "Tela e imagem") escolhe disposição, troca, escala, filtro e vsync.
- **Mouse como caneta.** Um toque só começa com o botão esquerdo apertado dentro da tela de baixo; enquanto ele fica apertado, a caneta
  acompanha o mouse e, se o mouse sai da tela, fica presa à borda. `layout_touch` converte a posição da janela em pixel 0–255 por 0–191, sempre no
  retângulo da tela de baixo do aparelho (`ScreenRects.bot`), onde quer que a disposição e a troca o tenham posto.
- **O que o jogo vê.** O ARM7 lê o toque pelo controlador de toque (TSC) no barramento SPI: canal X (comando `0xD1`) e canal Y (`0x91`), com
  leitura = pixel x 16 + 8. A calibração do firmware sintético é a identidade, então o pixel que o jogo calcula é o pixel clicado. Se o CRC das
  configurações do firmware estiver errado, o jogo descarta a calibração e ignora o toque.
- **Qual tela é a de cima.** O motor A é a de cima quando o bit 15 de POWCNT1 está ligado; "Trocar as telas" inverte as posições das duas telas (a tela de toque
  vai junto: o toque passa a valer onde a tela de baixo foi parar).

## O que os jogos exigem do aparelho (descoberto rodando)

- **Estado deixado pela BIOS.** Sem BIOS, o motor monta o que ela deixaria: WRAMCNT = 3, DTCM em `0x03000000` com 16 KB, pilha do ARM9 em
  `0x03002F7C` (IRQ em `0x03003F80`, SVC em `0x03003FC0`) e controle do CP15 em `0x00052078`. O binário do ARM7 é carregado pelo barramento do ARM7,
  porque pode cair na WRAM em `0x037F8000`. Com WRAMCNT = 0, todos os jogos ficam em tela branca.
- **Save.** Flash de 512 KB por SPI. O comando `0x0A` (escrita de página) só sobrescreve os bytes enviados e **não** apaga a página, porque o
  Diamond grava rodapés no meio de páginas com dados (apagar corrompe o save e o jogo começa em NEW GAME); o `0x02` faz E bit a bit com o
  conteúdo. Soltar o bit de retenção no AUXSPICNT não encerra a transação; desligar a interface encerra. Tamanhos de arquivo aceitos: 512 B, 8, 32, 64,
  128, 256, 512 KiB e 1, 2, 4, 8 MiB; outro tamanho vai para `<save>.invalido` e o jogo começa vazio. Black 2 e White 2 foram presumidos como Flash
  de 512 KB (funcionou na prática).
- **Firmware.** O CRC16 das configurações do usuário e o do bloco de configuração do Wi-Fi (semente 0, guardado em `0x2A`) precisam bater; senão o
  jogo perde a calibração do toque ou o Wi-Fi se declara em erro fatal.
- **Wi-Fi.** O NitroSDK inicia o gerenciador de Wi-Fi (WM) ao apertar START no título quando existe save. Sem o chip, o jogo mostra "A communication
  error has occurred". O `wifi.c` responde o mínimo que a biblioteca confere: identificação `0xC340` (DS Lite) em `0x04808000`, registradores
  com máscara, banda base lida e escrita por `0x158`–`0x15E` e o estado de energia em `0x3C`. Nenhum quadro é enviado nem recebido, e a busca de
  redes termina sem achar nenhuma. O endereço MAC do console segue o perfil.
- **ARM9.** `LDM`/`STM` com lista vazia não transfere nada (só a base anda `0x40`); a TCM tem "modo de carga" (bits 17 e 19 do CP15), em que a leitura
  ignora a TCM; o divisor só acusa erro quando o denominador de 64 bits inteiro é zero (em 32 bits a palavra alta do quociente vem invertida).
- **Relógio.** Lido direto pelo RTC (S-35199A01); ver [../data-e-hora.md](../data-e-hora.md).
- **Reinício.** L+R+Start+Select nos jogos não usa o SWI 0 do BIOS: é o `OS_ResetSystem` do NitroSDK (handshake IPCSYNC, relê o cartão e salta para a
  entrada), que já funciona nos 9 jogos sem tratamento especial. `systems/nds/scripts/verifica-reset.sh <Jogo>` confere isso (roda duas vezes, uma sem apertar
  nada e outra com o combo, e compara as telas; conferido de novo no Diamond em 18/10/2026).

## Alta resolução (23/12/2026)

O DS desenha o 3D em 256x192. Ampliada, a imagem mostra degraus, e na geração 5 os Pokémon e os personagens, que são modelos pequenos com textura, perdem pontos que só existem na textura. A alta
resolução desenha os mesmos polígonos de novo, com mais pontos por pixel, e põe por cima as mesmas camadas 2D. Os itens "Resolução 3D" e "Suavizar bordas" do menu a controlam; o padrão é a
automática com as bordas suavizadas.

- **Nada volta para o motor.** O jogo, a captura de tela, os testes e o `--shot` continuam com a imagem de 256x192 de `gpu3d.c`. O `engine_test` confere que o motor desenha o mesmo com e sem ela.
- **O quadro.** No VBlank o `gpu3d.c` entrega a cena (`hires_build`: as posições de tela **sem arredondar**, as texturas, a névoa, o contorno e a tabela de realce) e o desenho começa em outras threads,
  enquanto o motor roda o quadro seguinte. A cada linha o `ppu.c` anota o que fica por cima e por baixo do 3D em cada pixel e com que mistura (`hires_line`). No VBlank seguinte as duas partes se juntam
  (`hires_frame`). A imagem não atrasa em relação à do aparelho.
- **A hora do desenho (29/12/2026).** A lista de polígonos e os registradores valem a partir da linha 192, mas o 3D só começa a desenhar na linha 214 (`g3_start`), como no aparelho. É nesse intervalo que os jogos trocam as
  texturas e as paletas; desenhando já na linha 192, a troca aparecia um quadro atrasada, e os Pokémon piscavam fora de ordem nos golpes. Vale para a imagem do aparelho e para a de alta resolução.
- **As regras são as do aparelho:** profundidade por Z ou W, IDs de polígono, sombras com estêncil, decalque, realce, névoa, translúcidos, janelas, misturas e brilho mestre. O contorno mantém a largura de um
  pixel do aparelho, e na beira da tela se mistura com a cor do próprio ponto, como no aparelho (até 29/12/2026 ele se misturava com preto, e aparecia uma moldura). Uma linha ou um ponto (polígono sem área) mantém a espessura de um pixel.
- **Processador, e não placa de vídeo.** As regras do DS (o estêncil por linha, a comparação de IDs, a mistura do 3D com o 2D por pixel) não cabem no pipeline fixo da placa sem aproximação, e a cena do DS é pequena. O
  desenho usa vetores (8 pontos por vez com AVX2, 4 sem) e até 8 threads, além da do motor; num grupo de janelas, cada uma fica com a sua parte. As duas versões dão a mesma imagem.
- **Se a máquina não dá conta,** a automática desce. O limitador (`common/src/reslimit.h`, o mesmo do 3DS) olha a espera pelo desenho (até 5 ms) **e** o que sobra do quadro: antes só a espera contava, e com 4 threads
  o 6x passava do tempo do quadro sem que nada mudasse. Um excesso grande vai direto para a resolução que cabe, em cerca de 20 quadros (4, se o quadro já passa do tempo); um pequeno desce um degrau depois de 50. Depois de dez segundos com folga
  ele tenta subir um degrau, e espera o dobro se não der certo. Mudar o tamanho da janela ou o item do menu também dá outra chance.
- **3D nas duas telas.** Alguns jogos trocam o motor A de tela a cada quadro e mostram na outra a captura do quadro anterior, que tem a resolução do aparelho. Metade dos quadros em alta resolução faria a imagem
  tremer, então nesse caso as duas telas ficam na do aparelho.
- **O que não melhora:** os Pokémon da batalha da geração 4 são desenhados na proporção de um ponto da textura para um pixel, então saem iguais; e tudo o que é 2D (textos, menus, a tela de baixo) continua o mesmo.
- **Custo medido** (Ryzen 7 5800X3D, com as threads): em Nimbasa, no Black 2, 2,2 ms por quadro em 3x e 7 ms em 6x, com as bordas suavizadas. No turbo máximo, a janela foi de 123 para 114 quadros por segundo. Quatro
  janelas em grupo (Black 2, Platinum, HeartGold e Black) mantiveram 59,9 quadros por segundo cada uma.

Para medir e conferir: `--hires N[s]` com `--headless` (grava `ARQUIVO.hr.ppm`), `PN_THREADS=N` (1 = tudo na thread do motor) e `PN_SIMD=0` (a versão sem AVX2).

## Quadro extra (26/12/2026)

Andando, os jogos do DS desenham uma cena 3D a cada dois quadros e repetem cada uma: 30 imagens por segundo. Com "Quadro extra" ligado (menu Vídeo, desligado por padrão), a repetição dá lugar a uma
cena no meio do caminho, só na imagem em alta resolução da janela. O motor, a captura e o `--shot` não mudam.

- **Polígonos, e não pixels.** O `gpu3d.c` guarda os polígonos antes do recorte, com a posição no modelo, que é a mesma de uma cena para a outra. Os que usam a mesma matriz formam um grupo; cada grupo é
  casado com o dele na cena anterior (`mid_match`) e os vértices andam em linha reta de uma à outra. O que acabou de aparecer anda com a câmera. Se quase nada casa, a tela mudou de lugar e a cena nova aparece logo.
- **O preço é um quadro de atraso** (cerca de 17 ms) mais uns 3 ms do ritmo, abaixo. Um jogo que já manda uma cena por quadro fica como está.
- **Quando o jogo atrasa** (o HeartGold para de 2 a 3 quadros a cada pedaço do mapa que carrega), a imagem segue adiante na velocidade que a câmera vinha, 30% mais devagar, até o jogo ficar de novo
  uma cena à frente. Só com a câmera em velocidade constante, e uma cena adiante no máximo (`mid_vblank`).
- **Ritmo.** Um quadro com cena nova demora mais que o outro, e com G-Sync essa diferença aparecia: 14 e 20 ms alternados. `pace_present_even` apresenta todos à mesma distância da hora em que começaram.
- Fica de fora no turbo e na câmera lenta. As camadas 2D (caixas de texto, menus) continuam no ritmo do jogo.
- Para testar sem janela: `--headless --hires 1 --extra`.

## Desempenho (24/12/2026)

O tempo do motor caiu de 16 a 20% nos jogos de Pokémon (8% no Mario 64), com a imagem, o som, a memória e os registradores iguais quadro a quadro aos de antes, em 8 jogos, com e sem a temporização do barramento:

- o interpretador é compilado para cada processador (`cpu_core.inc`), e a condição das instruções sai de uma tabela;
- com os dois processadores parados à espera de uma interrupção, o motor vai direto ao próximo evento (`run_slice`); com um só parado não pode, porque o outro o acorda a qualquer momento;
- a composição das camadas 2D (`ppu.c`) faz vermelho e azul numa conta só e pula as prioridades sem objeto na linha.

**O 3D do aparelho em várias threads (30/12/2026).** A imagem de 256x192 ainda era desenhada na thread do motor, de 3 a 6 ms por cena. Agora `g3_render` a divide em 12 faixas de 16 linhas nas threads da alta resolução
(`g3_set_parallel`, em `main.c`), e o desenho cai para perto de 1 ms. No quadro com cena, medido em 3x com 4 threads (Ryzen 7 5800X3D, mediana de três rodadas): Black 2 de 8,0 para 6,8 ms, HeartGold de 12,8 para 10,2.

- **O resultado é o mesmo, bit a bit.** Cada linha só depende dela e, na passada final, das vizinhas: a primeira e a última linha de cada faixa ficam para o fim. A exceção é o estêncil das sombras, que o aparelho não
  apaga em toda linha. `bands_free` percorre a cena antes, e se uma sombra usa o que ficou de outra linha, o desenho é feito em ordem (nos jogos medidos, menos de 1 em 10 cenas).
- **Texturas prontas:** com a alta resolução ligada, cada ponto lê a textura que ela já decodificou (`hires_texture`), em vez de decodificar o texel da VRAM. O desenho em alta só começa depois do original.
- Um desenho pequeno (`BAND_FEW`) não acorda as threads, e num grupo de janelas cada uma usa a sua parte delas. Sem threads (`PN_THREADS=1`, `--headless` sem `--hires`) tudo segue na do motor.
- **Prova:** tela, 3D e imagem em alta iguais aos da versão anterior nos 9 jogos (2.800 quadros cada); 240 cenas ao acaso no `engine_test` (`bands_tests`), também com threads de verdade (`-DPN_THREAD_TEST`).

## Testes

| Teste | O que cobre | Checagens |
| --- | --- | --- |
| `input_test` | teclado, controle, remapeamento, menu, turbo, configurações, disposição das duas telas e conversão do mouse em toque (controle virtual do SDL e eventos simulados) | 279 |
| `engine_test` | CPU ARMv4 e ARMv5 com programas escritos à mão (`systems/nds/tests/engine_progs.txt`, montados em `engine_progs.h` por `systems/nds/scripts/gen-test-progs.py`), memória e TCM, `LDM`/`STM` vazios, IRQ e IPC, temporizadores e DMA, divisão e raiz, RTC e SPI, Wi-Fi e firmware, save, cartão, boot, 2D (inclusive o atraso do `DISPCNT`, os objetos pré-desenhados e o mosaico de OBJ, com programas do ARM9 que escrevem no meio do quadro), 3D (pilhas, `BOX_TEST`, `VEC_TEST`), som e BIOS, divisor e raiz com espera, FIFO de exibição, infravermelho | 466 |
| `make test-roms` (`nds_roms`) | ROM de teste de terceiros: rockwrestler (SHA-256 fixo em `systems/nds/scripts/fetch-nds-tests.sh`; baixada para `build/`, nunca versionada; sem licença declarada) | 23 de 23 |
| `make GAME=Diamond e2e` | Xephyr e python-xlib: o clique do mouse na tela de baixo vira o toque que o jogo registra | passa no Diamond |
| `common/scripts/mutation-check.py nds` | 106 defeitos (divisão por zero, prescaler, FIFO, DMA, CLZ, Flash, toque, CRC do firmware, Wi-Fi, TCM, `LDM` vazio, boot da WRAM, prioridade de objetos, 3D, som, BIOS, mapa do toque, registradores escritos por byte, IRQ do teclado, tamanho e trava do save, RTC, captura de tela, tabela de volume do BIOS, captura de som, espera do divisor e da raiz, FIFO de exibição, infravermelho...) | todos pegos |

`engine_progs.h` já está pronto no projeto; só para regerá-lo (depois de mudar `engine_progs.txt`) é preciso o módulo Python `keystone`
(`pip install keystone-engine`, num venv).

Total de `make test SYS=nds`: 745 verificações. Um dos defeitos plantados é pego por tempo esgotado (o defeito trava o laço), por isso a verificação por
mutação tem tempo limite.

## Critérios usados para criar este motor

- **Mesmos entregáveis dos outros sistemas**: AppImage por jogo, testes sem ROM de jogo, ROM de terceiros, mutação, documentação.
- **Duas telas e toque pelo mouse** foram requisitos desde o início (pedido do usuário).
- **Boot direto sem BIOS**, com BIOS simulada e firmware sintético: nada de arquivo de BIOS nem de firmware para fornecer.
- **Registradores de 16 e 8 bits respeitam a máscara de bytes do acesso** (uma escrita de meia-palavra não pode apagar a vizinha): um teste por registrador.
- **Nunca confiar em "medido no aparelho"**: nada foi medido num aparelho; os comentários dizem "documentado, não conferido num aparelho".
- **Revisão do código com instrumentos**: leitura completa do motor, ASan, UBSan e LeakSanitizer em suítes, na ROM de teste e nos nove jogos (2.500 quadros
  com botões e toques aleatórios e 9.000 de jogo corrido), e três fuzzers (barramentos e registradores com SWIs e código aleatório nas duas CPUs, 3D com
  matrizes e atributos extremos, e zerado versus padrão de variáveis locais). Não apareceu acesso fora dos limites nem vazamento; os erros de lógica e
  de comportamento indefinido achados foram corrigidos e cobertos por teste.
- **Estado mutável nunca em `static`** (o SPU tinha um buffer estático que quebrava o estado salvo do depurador).

## Defeitos que os jogos e os instrumentos revelaram

| Sintoma | Causa | Conserto |
| --- | --- | --- |
| tela branca em todos os jogos | WRAMCNT = 0 no boot | boot com WRAMCNT = 3, DTCM e pilhas como a BIOS deixa |
| save corrompido; jogo começa em NEW GAME | comando `0x0A` da Flash apagava a página inteira | só sobrescreve os bytes enviados; `0x02` faz E bit a bit |
| "A communication error has occurred" ao apertar START | biblioteca WL do ARM7 sem chip Wi-Fi e CRC16 do firmware errado | `wifi.c` e CRC do bloco de configuração |
| toque ignorado | CRC das configurações do usuário errado | CRC16 correto no firmware sintético |
| divisão por zero com resultado errado | flag de erro e palavra alta do quociente em 32 bits | erro só com denominador de 64 bits zero; palavra alta invertida em 32 bits |
| ARM9 divergente no modo de carga da TCM e no `LDM` vazio | não tratados | a leitura ignora a TCM no modo de carga; `LDM`/`STM` vazios só movem a base |
| ROM de teste não rodava o ARM7 | o binário do ARM7 era copiado só para a RAM principal | `load_binary` carrega pelo barramento do ARM7 |
| registradores de 16 ou 8 bits escritos como palavra (toon, cores de borda, CLEAR_DEPTH, IPCSYNC, IPCFIFOCNT, AUXSPICNT, EXMEMCNT, SPICNT, RTC) | uma metade apagava a vizinha | máscara de bytes do acesso em todo registrador; um teste por registrador |
| `.sav` com tamanho que o DS não tem (por exemplo o do DeSmuME, com rodapé) | save lido com tamanho errado e arquivo do usuário sobrescrito | só tamanhos reais; senão vai para `.invalido`; gravação com `fsync` antes do `rename` |
| duas janelas com o mesmo save | a que gravasse por último apagava o progresso da outra | trava `flock` ao lado do save |
| reset L+R+Start+Select sem efeito | tela preta travada depois do fade | o jogo chama o `OS_ResetSystem`; o motor atende ao pedido de reinício da máquina |
| IRQ do teclado repetida a cada quadro | interrupção em excesso | só na borda |
| som com estalo | conversão para 16 bits sem prender o valor | clip depois do filtro passa-altas |
| cor de paleta com o bit 15 virava a marca de transparente | buraco no fundo | máscara `0x7FFF` |
| BitUnPack com largura 0 e Huffman sem folha alcançável | laço infinito no emulador | validação das larguras e limite de passos |
| 3D com aresta de milhões de pixels, 1/w zerado e matrizes absurdas | conversão indefinida, linha com buracos, NaN na textura | recorte da aresta em double, 1/w limitado, acumuladores sem sinal, 64 bits (o 3D foi refeito em 20/10/2026 em aritmética inteira; os testes dessas entradas foram mantidos) |
| RTC no formato errado e lido um bit atrasado | ver [../data-e-hora.md](../data-e-hora.md) | formato do S-35199A01 e bit entregue na descida do relógio |

**A armadilha de teste que custou tempo:** os toques de um robô no teclado de nomes do Black digitavam espaços nas teclas em branco, e isso pareceu
defeito do motor; era o roteiro de teste. Evite tocar as teclas vazias ao varrer a tela.

## Verificado em jogo

- Os nove jogos chegam à introdução ou ao controle do personagem, com as duas telas atualizadas.
- O toque funciona nas interfaces das gerações 4 e 5 (no Diamond, o botão YES e a bola de Poké; no Black, a introdução e o teclado de nomes).
- Salvar e continuar foi verificado no Diamond (quarto), no Black e no Black 2. O Cartão de Treinador do Diamond mostra a data do PC num jogo novo.
- O 3D foi visto no quarto do Diamond e na introdução e em Nuvema do Black.
- Em 24/12/2026 o motor ficou 10% mais rápido (Black 2: de 6,65 para 6,03 ms por quadro): a máscara dos registradores de E/S virou uma tabela (`mem.c`) e os eventos são varridos menos vezes por fatia (`sys.c`).
- Velocidade sem janela: cerca de 220 quadros por segundo em Diamond e Black 2 (medida em 20/10/2026 com o 3D em aritmética inteira, rodando ao lado de outras tarefas; o jogo precisa de 60).

## Limitações

- **Som:** nunca foi ouvido por uma pessoa; foi medido contra o melonDS (Diamond 1,03 e Black 2 0,97 do nível; seno de 512 Hz exatamente igual; PCM8, PCM16, ADPCM, PSG e ruído 1,01 a 1,07, a diferença é o reamostrador). As tabelas de seno, altura e volume da BIOS do ARM7 são por fórmula e
  **iguais** às do BIOS livre do melonDS (o seno em `round(32767·sen)`, a altura em `65536·(2^(i/768) − 1)` e o volume como mantissa por faixa); não foram conferidas contra um dump do BIOS real.
- **Cobertura de jogo:** salvar e continuar foi verificado nos nove jogos (HeartGold, SoulSilver, White, White 2 e Platinum em 21/10/2026, nas três combinações com o melonDS; também o White 2 com o infravermelho ligado em 22/10/2026). No HeartGold o
  menu Start não abre no quarto, **como no melonDS** (comportamento do jogo). Platinum e Pearl precisaram de toques manuais durante a verificação.
- **Fidelidade (20/10/2026):** o 3D e o 2D são iguais aos do melonDS (0 pixels de diferença em 15 famílias de 3D e 9 de 2D, e cenas de jogo dos nove jogos com a fase da animação como única diferença); os defeitos F2, F4, F5 e o som baixo (F3) da revisão de 18/10 foram corrigidos, e o título de Black, White, Black 2 e White 2
  deixou de ter lixo na tela de baixo (captura de tela no modo de exibição da VRAM); ver ../conformidade-2026-10-20.md.
- **Tempo:** a temporização do barramento (DS-27) é a opção `POKE_DS_TIMING=1`, **desligada por padrão**. Sem ela, a abertura do jogo chega 25 a 35 quadros antes do que no melonDS (o jogo carrega mais depressa; sem efeito visível além disso) e o DMA que alimenta a FIFO de exibição entrega a última palavra um pouco antes (os 11 últimos pixels de algumas linhas diferem na captura); com ela, o boot dos nove jogos fica a no máximo 1 quadro do melonDS nos de quarta geração e dentro da resolução da medida (5 quadros) nos de quinta (tabela, o que foi medido e o que não foi em [../temporizacao-do-ds.md](../temporizacao-do-ds.md)). Estado em ../conformidade-2026-10-22.md.
- **FIFO de comandos do 3D com tempo (18/11/2026, DS-11):** os comandos continuam valendo na hora (o estado das matrizes e as listas de polígonos andam como antes), mas o **tempo** da FIFO é modelado: uma fila de instantes de saída
  (FIFO de 256 entradas e PIPE de 4, a retirada leva um ciclo do barramento e cada comando custa o que diz a tabela de tempos do GBATEK, ex.: `MTX_PUSH` 17, `MTX_MULT_4x4` 35, `VTX_16` 9, `SWAP_BUFFERS` 392) dá ao `GXSTAT` o nível da
  FIFO, os bits 25 e 26 (abaixo de metade, vazia), o bit 27 (motor ocupado) e os bits 14 e 0 (pilha e teste pendentes); a interrupção do GXFIFO (modo 1: abaixo de metade; modo 2: vazia) sai nas retiradas que reabastecem o PIPE e é **de nível**: reconhecer o pedido no `IF` com a condição ainda verdadeira o traz de volta na hora (o melonDS refaz a checagem a cada escrita no `IF`; sem isso, com `POKE_DS_TIMING=1` o White parava em tela preta, porque a fila já estava vazia no reconhecimento e nenhuma retirada futura chamava a interrupção de novo);
  o DMA de modo 7 transfere 112 palavras por vez e só com a FIFO abaixo de metade; o processador espera quando a FIFO está cheia; o `SWAP_BUFFERS` para o motor até o VBlank (o que o jogo escreve depois já é do quadro seguinte: a bancada
  de polígonos troca na hora do comando). **Por que importa:** o Black e o White desenham os personagens como quadriláteros por escrita direta, lendo a matriz de recorte (`0x04000640`) depois de esperar o `GXSTAT`
  ficar livre, enquanto outra parte despeja as listas do mapa por DMA e interrupção; com o `GXSTAT` constante os dois lados se misturavam, a matriz lida ainda trazia o modelo empilhado e o billboard saía com W negativo
  (no save do Black, no Battle Subway, 4 dos 381 polígonos sumiam: os dois personagens). Os instantes são aproximados (sem o pipeline de vértices do aparelho); o que se mede é a ordem dos comandos, igual à do melonDS.
- **3D e captura:** o modo 3 da FIFO de exibição e a fonte B da captura pela memória principal existem e são iguais ao melonDS (modo 3 e fonte B escrita pelo ARM9: 0 diferenças); quadriláteros côncavos do 3D são iguais (640 sementes, 0 diferenças). O registrador de depuração `0x04FFFA20` do NO$GBA devolve 0.
- **Cartucho: leitura além do fim do chip:** o comando B7 espelha o endereço pela capacidade do chip (a menor potência de 2 que comporta a ROM, a mesma do ID do chip), antes de aplicar a regra de "abaixo de 0x8000 devolve 0x8000 em diante" e depois da volta a cada 4 KB; o que está entre o fim de um arquivo menor que o chip e o fim do chip é `0xFF`. **Por que importa:** o overlay do Fly do Black 2 lê "capacidade + X" por registradores e exige o mesmo CRC32 dos blocos em X; com `0xFFFFFFFF` ali o jogo se apagava e terminava (G8 em [../defeitos-conhecidos.md](../defeitos-conhecidos.md)).
- **Infravermelho:** o cartucho responde ao ID `0xAA` e repassa o comando `0x00` à memória de backup; o resto do protocolo (o Pokéwalker) não existe.
- **Hardware que não existe:** o Wi-Fi não tem rede, o microfone é fictício, os recursos extras do DSi são ignorados; não há troca entre janelas.
- **Reinício:** o reinício por SWI 0 reinicia tudo do zero (RAM zerada), enquanto o aparelho preserva parte da RAM; foi testado com uma ROM mínima sob ASan e
  o combo L+R+Start+Select foi conferido por `verifica-reset.sh` (Diamond).
- **ROMs de teste:** só uma de terceiros (rockwrestler) serviu; o teste diferencial contra o melonDS (vídeo e som) fez o papel das que faltam.
- Nenhum controle físico foi testado.

- **Defeitos reproduzidos em revisão independente (18/10/2026):** o cabeçalho do ARM7 (C04), o backup `.invalido99` (C06), a escrita de um byte nos timers (C12), o overflow do `SMLALxy` (C14), a janela mínima que cortava as telas (G5), o erro de gravação só no terminal (R3) e as alocações sem conferência (C17) foram **corrigidos em 27/10/2026** (../conformidade-2026-10-27.md); segue aberto o R2. Detalhes em [../defeitos-conhecidos.md](../defeitos-conhecidos.md).
