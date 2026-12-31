# Arquitetura

O código tem três camadas, e as dependências só apontam para dentro:

1. **Motor do sistema** (`systems/<sistema>/src`): emula o aparelho (CPU, memória, vídeo, som, cartão e save). Não conhece o SDL nem o menu.
2. **Código comum** (`common/src`): tudo o que não depende do aparelho, como configurações, menu, relógio, conexão entre janelas, controles,
   perfis e a janela dos aparelhos de uma tela. Fala com o motor por uma camada fina, a "máquina" (`machine.h` e `machine_hooks.h`).
3. **Jogo** (`games/Pokemon-<Jogo>/`): só identidade e dados (nome, ID, pasta de dados, ROM, ícone). Nenhum código.

```mermaid
flowchart TB
  subgraph jogo["Pokemon-&lt;Jogo&gt; (dados)"]
    conf["game.conf"]
    icon["icon.h + assets/"]
    rom["rom/ (fora do git)"]
  end
  subgraph comum["common/src (frontend)"]
    main["main_single.c (gb, gbc, gba)"]
    front["frontend.c: controles, turbo, perfil"]
    menu["menu.c + settings.c"]
    clock["clock.c"]
    link["link.c (gb, gbc, gba)"]
    res["resample.c"]
  end
  subgraph sis["systems/&lt;sistema&gt;/src"]
    mach["machine.h + machine_hooks.h"]
    motor["motor: cpu, bus, ppu, apu, ..."]
  end
  conf -->|Makefile gera game.h| main
  icon --> main
  main --> front & menu & link & res
  main --> mach
  menu --> clock
  mach --> motor
  link -.->|serial / SIO| motor
  rom -->|lida só pelo motor| motor
```

No DS o `main.c` próprio (`systems/nds/src/main.c`) faz o papel do `main_single.c`: duas telas, mouse como caneta e reinício da máquina.

## Estrutura de pastas

```
ROM-Capsule/
├── Makefile                  alvos: build, run, appimage, icon, test, test-roms, fuzz-clock, capturas, e2e-*
├── README.md                 resumo e comandos
├── .gitignore                bloqueia ROM, AppImage, build, saves
├── docs/                     esta documentação
├── common/
│   ├── src/                  clock, resample, font (gerado), settings, menu, layout, view, pace, link, frontend, main_single
│   ├── tests/                fuzz_clock, link_test, frontend_test, input_test_gb, e2e_perfil, e2e_link
│   ├── scripts/              appimage.sh, gen-icon.py, gen-font.py, mutation-check.py, capturas.sh, jogar
│   └── mutations.py          defeitos plantados nos arquivos comuns
├── systems/
│   ├── gb/   gbc/   gba/   nds/
│   │   ├── src/              o motor, machine.h (e machine_hooks.h nos aparelhos de uma tela)
│   │   ├── tests/            engine_test, input_test, ROMs de terceiros, e2e do DS
│   │   ├── scripts/          baixar ROMs de teste, gerar programas de teste do DS, verificar o reset do DS
│   │   ├── system.mk         dados do sistema: jogo de referência, geração do link, testes que rodam
│   │   └── mutations.py      defeitos plantados no motor
│   └── (build/ na raiz guarda binários dos testes, ROMs de teste baixadas, appimagetool e game.h gerados)
└── games/Pokemon-<Jogo>/           uma por jogo (20)
    ├── game.conf             identidade (ver construcao-e-empacotamento.md)
    ├── assets/               <binário>-src.png (original) e <binário>.png (gerado, 256x256)
    ├── icon.h                ícone da janela, 64x64 RGBA (gerado)
    ├── jogar                 link para common/scripts/jogar
    └── rom/  build/  dist/   ROM, binário e AppImage (ignorados pelo git)
```

## Como um jogo é montado

O Makefile liga as três camadas na hora de compilar `make GAME=<Jogo>`:

1. Lê `games/Pokemon-<Jogo>/game.conf` e descobre o sistema (`SYSTEM=gb|gbc|gba|nds`), depois lê `systems/<sistema>/system.mk`.
2. Gera `build/gen/<Jogo>/game.h` com a identidade do jogo (`GAME_NAME`, `GAME_ID`, `GAME_DIR`, `GAME_BIN`) e, nos sistemas com conexão
   entre janelas, a geração do link (`GAME_GEN`) e a janela de sincronismo (`GAME_LINK_WINDOW`).
3. Compila `systems/<sistema>/src/*.c` com os arquivos comuns (`clock`, `resample`, `settings`, `menu`, `layout`, `view`, `pace`, `frontend` e, nos sistemas com
   link, `link` e `main_single`) usando `-Icommon/src -Isystems/<sistema>/src -Ibuild/gen/<Jogo> -IPokemon-<Jogo>`. O `icon.h` do jogo
   entra pelo último `-I`.
4. O resultado é `games/Pokemon-<Jogo>/build/<binário>`. O AppImage empacota esse binário e a ROM (ver
   [construcao-e-empacotamento.md](construcao-e-empacotamento.md)).

Como a identidade chega ao código só por `game.h`, o mesmo código-fonte produz os 20 programas, e uma identidade nunca fica escrita à mão
em arquivo de código.

## A camada da máquina

O código comum precisa saber poucas coisas do aparelho. Essas coisas ficam em dois arquivos por sistema:

**`machine.h`** (todos os sistemas) define:

| O quê | Para quê |
| --- | --- |
| `Buttons` | tipo da máscara de botões do aparelho (`uint16_t`) |
| `BUTTONS(DO)` | tabela dos botões do aparelho, uma linha por botão: sufixo da ação, chave no arquivo de configurações (também o nome em `--press`), nome no menu, tecla padrão, botão de controle padrão e máscara do aparelho. As ações (`ACT_UP`, `ACT_A`...), as chaves, os nomes, os padrões e as máscaras saem todos desta tabela |
| `HAS_LINK` | 1 se o aparelho tem conexão entre janelas: ativa o campo `link` das configurações e o item do menu |
| `HAS_SCREENS` | 1 se o aparelho tem duas telas: ativa `layout`, `filter` e `swap` (configurações e menu) |
| `MENU_REF_H` | altura de referência do menu, que define a escala do texto |

**`machine_hooks.h`** (Game Boy, Game Boy Color e GBA; o DS tem o seu `main.c`) define o que o `main_single.c` chama:

| Gancho | O que faz |
| --- | --- |
| `Machine` | o tipo do estado do aparelho (`GB` ou `GBA`) |
| `m_load`, `m_free`, `m_run_frame` | carregar a ROM e o save, liberar, rodar um quadro |
| `m_set_buttons` | entrega a máscara de botões ao aparelho |
| `m_ticks` | tempo emulado, no relógio do aparelho (a conexão entre janelas conta nele) |
| `m_save`, `m_save_dirty` | gravar o save quando o motor precisa (GBA e DS escrevem a Flash aos poucos) e saber se há o que gravar |
| `m_report` | linha final do modo sem janela (`pc`, `illegal_op`...) |
| `clock_menu_mode`, `clock_menu_note`, `clock_engine_apply` | como o relógio do menu chega ao motor (ver [data-e-hora.md](data-e-hora.md)) |
| `M_MIN_W`, `M_MIN_H`, `M_ROM_EXT`, `M_FRAME_SECONDS`, `M_USAGE_KEYS` | tamanho mínimo da janela, extensão da ROM, duração de um quadro e texto de ajuda |

Acrescentar um aparelho de uma tela, em tese, é escrever o motor, um `machine.h` e um `machine_hooks.h`.

## O código comum

| Arquivo | Responsabilidade |
| --- | --- |
| `clock.c/.h` | relógio do console: segundos de calendário sem fuso, deslocamento sobre o relógio do PC, faixa 2000–2099, campos e passos do menu |
| `settings.c/.h` | configurações em memória, leitura e gravação do arquivo, remapeamento (troca entradas repetidas), degraus de velocidade e curva de volume |
| `menu.c/.h` | máquina de estados do menu (principal, turbo, tela e imagem, teclado, controle, data e hora) com mouse, rolagem e repetição do d-pad; desenho com a fonte bitmap, painel da largura da maior linha e o indicador de turbo |
| `frontend.c/.h` | controles (`SDL_GameController`), turbo, volume, bipe do menu, título da janela, caminho do save por perfil, aviso de save ocupado, `--clock` |
| `layout.c/.h` | onde a imagem fica na janela (escala preencher, inteira ou mista; uma tela ou duas, com disposição, troca e tela grande) e a conversão do mouse em ponto de toque na tela de baixo, esteja ela onde estiver; só conta, sem SDL |
| `view.c/.h` | desenho da imagem com o filtro escolhido ("nítido suave" amplia em escala inteira e desce com filtro linear); o renderizador é criado sem vsync; `view_refresh` diz a taxa do monitor em que a janela está |
| `pace.c/.h` | ritmo do jogo: o som é o relógio, a apresentação segue as atualizações do monitor em qualquer velocidade, o som do turbo (tom alterado, tom mantido ou mudo) e as estatísticas da sessão |
| `sound.c/.h` | a saída de som: uma fila entregue à placa que, quando seca, continua a onda em vez de cortá-la |
| `winpump.c/.h` | os eventos da janela sem parar o jogo enquanto ela é arrastada ou redimensionada no Windows (a leitura de eventos roda numa fiber); fora do Windows é o `SDL_PollEvent` |
| `main_single.c` | janela, áudio, laço de tempo, menu, conexão entre janelas e modo sem janela dos aparelhos de uma tela |
| `link.c/.h` | conexão entre duas janelas por socket Unix (ver [conexao-entre-janelas.md](conexao-entre-janelas.md)); só Game Boy, Color e GBA. O **DS** tem o seu: `systems/nds/src/dslink.c/.h` (mensagens com carga, identificador próprio), `wifi_ar.c` (o "ar" do Wi-Fi sobre ele), `wifi.c` e `wifi_mac.c` (o chip), em teste (seção "Nintendo DS" do mesmo documento). Pela rede local, entre computadores, o DS usa `ds_net.c` e `wifi_lan.c` sobre `common/src/air.c`. O **3DS** também tem o seu: `common/src/air.c` (o ar entre até 4 janelas, ou até 4 computadores com `air_lan.inc`: sem fio local, infravermelho e StreetPass), `uds.c` (o sem fio local do console) e o servidor do próprio computador que faz o papel da internet (`http.c`, `nex.c`, `nexgame.c`, `gts.c`, `video.c`); nada sai para a rede (seção "Nintendo 3DS") |
| `reslimit.h` | o limitador da alta resolução do DS e do 3DS: quando descer e quando tentar subir de novo, pela espera e pela sobra do quadro |
| `resample.c/.h` | reamostragem do áudio para velocidades diferentes de 1x (tom alterado) e esticamento no tempo WSOLA (tom mantido) |
| `bandlimit.c/.h` | põe o som dos canais (GB, GBC, GBA) e a mistura do DS em 44,1 kHz sem chiado: cada mudança entra filtrada, na fração de amostra em que aconteceu |
| `font.h` | fonte 8x16 de 1 bit, Latin-1, gerada por `gen-font.py` |

Do código comum o motor só usa o relógio (`clock.c`) e a conexão (`link.c`); o resto chama o motor pela camada da máquina. O `settings.c` é
o único que mexe no arquivo de configurações e o motor é o único que mexe na ROM e no save.

## Um quadro de jogo (aparelhos de uma tela)

1. O `main_single.c` trata os eventos do SDL (teclas, controles, janela, menu) e combina teclado e controle numa máscara de botões.
2. `m_set_buttons` entrega a máscara ao motor; `m_run_frame` executa instruções e avança vídeo, som e temporizadores até o fim do quadro.
3. O quadro vira textura (no maior múltiplo inteiro que cabe na janela, centralizado). O som do quadro recebe o volume e, se a velocidade
   não for 1x, passa pelo reamostrador.
4. O som entra na fila de `sound.c`, que preenche o que faltar. A 1x cada quadro tem hora marcada, corrigida aos poucos pela fila (cerca de 4 quadros de som, uns 67 ms): o som é o relógio do jogo; sem dispositivo de áudio,
   um temporizador faz esse papel.
5. Com a conexão ligada, antes de cada quadro o `main_single.c` publica o tempo do aparelho; se o par ainda não chegou ao tempo permitido,
   o motor para (`link_waiting`) e o laço espera sem desenhar.

No DS (e no 3DS) o laço é parecido, com três diferenças: o quadro tem duas telas (desenhadas conforme a disposição escolhida), o mouse vira a caneta
(`layout.c` converte a posição da janela em pixel do toque, na tela de baixo onde ela estiver) e o pedido de reinício do jogo (L+R+Start+Select)
recarrega a máquina. Nos cinco aparelhos o desenho passa por `layout.c` e `view.c`, e o ritmo e o som por `pace.c`.

## Quem toca em quê

| Recurso | Dono | Quem pode usar |
| --- | --- | --- |
| ROM e save | o motor (`gb_load`, `gba_load`, `nds_load_profile`) | só o motor |
| Arquivo de configurações | `settings.c` | o menu e o `main` |
| Relógio do console | `clock.c` (valor) e o motor (como o jogo o lê) | menu, `main`, motor |
| Socket do link | `link.c`; no DS, `dslink.c`; no 3DS, `air.c` | o motor (serial/SIO, Wi-Fi) e o `main` (aviso, pausa) |
| Janela, textura, áudio | o `main` | ninguém mais |
| Identidade do jogo | `game.conf` (origem), `game.h` (gerado) | o código comum e o motor, só leitura |

## Dependências entre pastas (resumo das regras)

- Os arquivos do motor (tudo em `systems/*/src`, menos `machine*.h` e, no DS e no 3DS, `main.c`, que é do frontend) nunca incluem
  `menu.h`, `settings.h`, `frontend.h`, `layout.h`, `view.h`, `pace.h` nem `resample.h`; só `link.h`, `clock.h` e `bandlimit.h`.
- `common/src` nunca inclui um motor diretamente; inclui `machine.h` e `machine_hooks.h` do sistema escolhido pelo `-I`.
- Um jogo nunca contém código.
- Os testes do motor (`engine_test`, ROMs de terceiros) compilam só o motor (sem SDL); os testes de controles (`input_test`) compilam
  o frontend e rodam com um controle virtual do SDL e eventos simulados.
