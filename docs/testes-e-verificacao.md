# Testes e verificação

Este documento descreve como o projeto é verificado, como rodar cada verificação, o que cada uma prova e o que continua sem verificação.
A regra que vale em tudo: **relatar o que foi teste automático, o que foi jogo real e o que não foi verificado, sem misturar.** Um teste
que passa de primeira merece desconfiança; por isso existe a verificação por mutação.

## Os níveis

| Nível | O que é | O que prova | O que não prova |
| --- | --- | --- | --- |
| 1. Testes do motor | programas e cartuchos sintéticos, sem ROM de jogo nem janela | a semântica de cada peça (CPU, memória, DMA, save, relógio...) conforme o autor a entendeu | que o aparelho real se comporta assim |
| 2. ROMs de terceiros | Blargg, Matt Currie, SameSuite, jsmolka, rockwrestler | que a emulação concorda com quem já a conferiu num aparelho | jogos específicos |
| 3. Capturas determinísticas | 1400 quadros sem janela de cada jogo, hash das imagens | que uma mudança não alterou o que os jogos desenham | que o que desenham está certo (só que não mudou) |
| 4. Jogo real | executar o jogo (sem janela, com um executor que injeta botões e salva quadros, ou em janela) e olhar | que o jogo funciona até aquele ponto | o resto do jogo |
| 5. Janela real | Xephyr + python-xlib com a janela de verdade | que perfil, link e toque funcionam no laço da janela | som, controle físico |
| 6. Mutação | planta defeitos conhecidos numa cópia e confere que algum teste falha | que os testes de verdade detectam o defeito | defeitos que ninguém imaginou |

Nunca foram verificados por uma pessoa: o som (só medido por números), os controles físicos (só o controle virtual do SDL) e a aparência do ícone
na barra de tarefas. Nenhum motor foi comparado com um aparelho real.

## Como rodar

```sh
make test                  # nível 1: as suítes dos 5 sistemas (SYS=nds para uma só); a do 3ds inclui net_test, server_test e cam_test, da conexão
make test-roms             # nível 2: ROMs de terceiros (baixa na primeira vez; SYS= para uma só)
make fuzz-clock            # fuzz do relógio e das configurações sob ASan/UBSan
make all-games             # compila os 20 (precisa antes das capturas)
make capturas DEST=/tmp/cap BASE=docs/referencia     # nível 3: compara com a referência
common/scripts/mutation-check.py gb                  # nível 6 (gb, gbc, gba, nds, 3ds); filtro opcional por nome
make GAME=Red e2e-perfil e2e-link                    # nível 5 (PYTHON=/caminho/do/venv/bin/python)
make GAME=Diamond e2e                                # nível 5: toque do mouse no DS
make docs-check                                      # links, âncoras e tabelas desta documentação
common/scripts/ci.sh                                 # tudo de uma vez, para integração contínua (variáveis no cabeçalho do script); sai com 1 se algo falhar
```

## Nível 1: as suítes do motor

`make test SYS=<sistema>` compila e roda quatro executáveis (`link_test` só nos sistemas com conexão entre janelas; o `frontend_test` é novo, veja abaixo). Contagens de 22/10/2026 (depois do fechamento de lacunas; linhas `ok:` de `make test`; o DS passou de 745 para 806 com a temporização, ver [temporizacao-do-ds.md](temporizacao-do-ds.md), e os quatro sistemas cresceram em 27/10/2026 com os testes de save, de carga e do BIOS, ver conformidade-2026-10-27.md, e com quatro verificações da janela e do `--scale` (checkup), ver checkup-2026-10-27.md):

| Sistema | `input_test` | `engine_test` | `link_test` | Total |
| --- | --- | --- | --- | --- |
| Game Boy | 308 | 125 | 36 | 469 |
| Game Boy Color | 308 | 239 | 36 | 583 |
| Game Boy Advance | 287 | 355 | 36 | 678 |
| Nintendo DS | 331 | 549 | — | 880 |

(Medidas em 11/11/2026, no Linux (WSL) e no Windows; o `frontend_test` tem 146 verificações no Game Boy, no Color e no GBA e 171 no DS, e não entra na coluna "Total". Os números de 22 e 27/10/2026 que estavam aqui (259, 259, 238, 285 de `input_test`) estavam defasados: os commits de novembro acrescentaram 48 verificações a cada `input_test` de Game Boy e GBA e 46 ao do DS. Em 11/11/2026 entraram mais: a espera do `--link` sem janela (1 em cada `input_test` de Game Boy, Color e GBA), o som a 0,1x (1 em cada `frontend_test`) e, nos `engine_test`, o aviso da trava do save (1 em cada motor), o HDMA de repouso, o DMA com origem na VRAM e o rodapé de relógio do Color (+4 no Color). **No Windows** o `link_test` tem 35 verificações: a da pasta `XDG_RUNTIME_DIR` (duas) é do Linux e o teste da mensagem truncada ganhou uma variante de fluxo; os totais do Windows são GB 615, Color 739, GBA 823 (+4 em 12/11/2026, os afins do BIOS, N5-20) e DS 1.051 (`make test`; o Color ganhou 3 do atraso de 4 pontos ao desligar o modo 0 no STAT, 3 do ciclo a mais ao sair do HALT pelo STAT 2 do ponto inicial ao ligar o LCD e 3 do destino do DMA além de 9FFF; o Game Boy ganhou 1 desse último). Ver [conformidade-2026-11-11.md](conformidade-2026-11-11.md).)

(Os totais que os documentos de cada sistema traziam, 529 no GBA e 715 no DS, e a tabela antiga desta página, 452 e 687, estavam desatualizados: a diferença de 8 e 2 já existia **antes** da terceira revisão e bate com os dois últimos commits de teste da segunda, `0811e2d` e `977bfc5`. A terceira revisão acrescentou 51 verificações ao GBA e 2 ao Color; o fechamento de lacunas de 22/10/2026, 14 ao Game Boy, 19 ao Color e 28 ao DS (2.166 → 2.227 no total): a fase de leitura do vídeo, as paletas do Color no desenho, a escrita no STAT, o HALT pelo timer, a pausa da troca de velocidade, as cores de jogo, o divisor e a raiz com espera, a FIFO de exibição e o ID do infravermelho.)

- **`input_test`**: controle virtual do SDL (`SDL_JoystickAttachVirtual`) e eventos simulados; remapeamento, menu (incluindo "Data e hora"),
  turbo, volume, reamostrador de áudio, configurações (leitura tolerante, gravação), perfil, relógio e, no Game Boy e Color, o carregamento
  dos tipos de cartucho. Inclui o `main` real (`#include "main_single.c"`) para alcançar as funções do frontend. Roda sem janela
  (`SDL_VIDEODRIVER=dummy`) e só abre dispositivos virtuais, para não quebrar com um controle de verdade plugado.
- **`frontend_test`** (`common/tests/frontend_test.c`, o mesmo para os cinco sistemas, compilado com o `machine.h` de cada um): sem janela de verdade, confere
  a **posição da imagem** (`layout.c`: preencher, inteira e mista; proporção exata, centralização e ocupação da janela em dezesseis tamanhos, de 160x144 a 4K,
  retratos e ultrapanorâmicos), as **duas telas** (todas as disposições, com e sem troca, em todas as escalas: dentro da janela, sem sobreposição, proporção de
  cada tela, e o **toque**: centro, cantos, clique na outra tela, continuidade e a troca levando o toque junto), os **filtros** (`view.c`, num renderizador de
  software: nítido só com cores exatas, suave misturando, "nítido suave" mantendo o centro dos pixels e igual ao nítido em escala inteira), o **esticamento no tempo**
  (`resample.c`: de 0,25x a 4x a duração é a esperada, o tom fica em 440 Hz, a amplitude se preserva, sem estalos, saída idêntica com qualquer divisão da entrada e a
  1x idêntica à entrada nos dois canais), o **ritmo** (`pace.c`: apresentação limitada fora de 1x, sem limite em 1x, espera dos quadros, e o som com um dispositivo
  do driver "dummy" pausado: tamanhos exatos da fila em cada modo do turbo, mudo esvaziando a fila, fora da faixa do esticamento voltando ao tom alterado), as
  **configurações de imagem** (gravar e ler, valores inválidos, conversão do arquivo antigo) e o **menu** (texto em células e reticências, largura pela maior
  linha, rolagem com a seleção sempre visível em janelas de 160x144 a 640x576, mouse com e sem tela de alta densidade, roda, repetição do d-pad). 147 verificações
  no DS e no 3DS, 123 nos outros.
  **A janela mudando de tamanho** (`pace_window`; 23/12/2026): quando um quadro deixa de ser apresentado para o som não secar, e quando não (mutações `fe-borda-*`).
  **Eventos com a janela presa** (`winpump.c`, só no Windows; 23/12/2026): uma janela oculta com um laço igual ao do arrasto confere que o jogo segue rodando, a tecla solta, o controle, um mouse
  que não deixa a fila esvaziar, o turbo, a janela andando nas esperas e no meio do quadro, e o encerramento no meio do laço; as mutações `win-arrasto-*` são puladas fora do Windows. As contagens acima são anteriores a esses.
- **`engine_test`**: o motor com cartuchos e programas sintéticos. No DS, programas ARM/Thumb escritos à mão em
  `systems/nds/tests/engine_progs.txt`; no GBA e no Color, ROMs montadas na hora. Cada seção usa uma máquina nova.
- **`link_test`** (`common/tests/link_test.c`): a camada da conexão com sockets Unix de verdade: encontro, lockstep, pausa, tempo limite,
  mensagens inválidas e lixo aleatório.
- Os testes escrevem arquivos temporários com nome único por processo (um arquivo fixo em `/tmp` fez testes em paralelo colidirem).

Uma saída com mensagens como `error: unsupported cartridge type 0x00` ou `error: cannot write save` é **esperada**: são os próprios testes
provocando o erro. O que conta é a linha final (`todos os testes passaram`) e o código de saída.

**Como contar as checagens.** Cada checagem imprime `ok: <descrição>` ou `FALHOU: <descrição>`. Conte com a saída padrão apenas
(`./build/gba/engine_test 2>/dev/null | grep -c '^ok:'`): misturar stdout e stderr pode juntar duas linhas e subcontar uma.

## Nível 2: ROMs de terceiros

| Sistema | Pacote | Itens | Resultado |
| --- | --- | --- | --- |
| Game Boy Color | [c-sp/game-boy-test-roms](https://github.com/c-sp/game-boy-test-roms) v7.0; SHA-256 do zip fixo | Blargg `cpu_instrs` (11), `instr_timing`, `halt_bug`, `dmg_sound` e `cgb_sound`; `cgb-acid2`, `dmg-acid2`; `mbc3-tester`; `rtc3test` (3); SameSuite `dma` (4); Mooneye (os que o motor passa: 60 de 75 em CGB) | 95 de 95 |
| Game Boy (DMG) | as mesmas ROMs, cada uma copiada com o tipo de cartucho trocado para MBC3 (`gb_roms`, desde 20/10/2026) | `dmg-acid2`, Blargg (`cpu_instrs`, `instr_timing`, `halt_bug`, `mem_timing`, `oam_bug`, `interrupt_time`, `dmg_sound`) e Mooneye (60 de 75 passam; o mGBA passa 57) | 72 de 72 |
| Game Boy Advance | [jsmolka/gba-tests](https://github.com/jsmolka/gba-tests) (MIT) | arm, thumb, memory, bios, save none, sram, flash64, flash128, unsafe | todas passam |
| Nintendo DS | rockwrestler ([RockPolish/rockwrestler](https://github.com/RockPolish/rockwrestler), commit b0067a06) | testes de CPU, memória, VRAM, TCM, DMA... | 23 de 23 |

As ROMs são baixadas por `systems/<sistema>/scripts/fetch-*-tests.sh` para `build/<sistema>-tests/` com o SHA-256 conferido (se não bater, o
arquivo é apagado e o script falha) e nunca entram no repositório. O rockwrestler não tem licença declarada, por isso só existe em `build/`.
Não há outra ROM útil de terceiros para o DS (a lista do GameTechWiki estava bloqueada pelo Cloudflare); para o DS e para o GBA o teste diferencial contra o melonDS e o mGBA (abaixo) faz esse papel. Cada ROM de Mooneye que o mGBA passa também passa no nosso motor (0 lacunas; ver
[analise-referencias-2026-10-18/resultados-mooneye.txt](analise-referencias-2026-10-18/resultados-mooneye.txt)); as ROMs que só falham no nosso motor Color são seis `dmg_sound` rodando como Color e o `interrupt_time`, em que o nosso passa e o mGBA falha.

**Bateria Gambatte (medida, fora do `make test`; GPLv2, as ROMs ficam só na pasta de trabalho).** 3.524 ROMs de aparelho real, cada uma com o dígito esperado no nome; a imagem do 15º quadro é lida e comparada com ele, no modo Color e (as que trazem `dmg08`) no original. `docs/analise-referencias-2026-10-18/cpu/gb/gambatte/gam.sh` recompila os executores e roda tudo em cerca de um minuto; `gap.py`, `gapf.py` e `famtab.py` listam os testes que só uma das duas emulações passa, `scan.sh` varre uma definição de compilação (`-DFLAG=...`) contra a bateria e o Mooneye ao mesmo tempo. Em 22/10/2026: Color **1.404** acertos de 2.125 com resultado esperado conhecido (o mGBA, 1.360) e original **790** de 1.150 (o mGBA, 738); 40 resultados só o mGBA passa e 136 só o nosso passa (conformidade-2026-10-22.md). Para comparar o Game Boy original com o mGBA em modo de tons de cinza, os medidores rodam com `POKE_DMG_GRAY=1` (sem ele, Red, Blue e Yellow saem coloridos).

## Sanitizadores (ASan, UBSan, LeakSanitizer)

- **DS:** na revisão de 17/10, as suítes, a ROM de teste e os nove jogos passaram sob ASan/UBSan/LeakSanitizer sem acesso fora dos limites nem vazamento.
- **DS, link e infravermelho (26/11/2026):** o `dslink_test` e o `engine_test` (com os testes do `dslink`, do ar do Wi-Fi e do dispositivo de infravermelho) passaram sob **ASan e UBSan do clang 20** no Windows (MSYS2 CLANG64: `make SYS=nds CC=clang SDL=x CFLAGS="-O1 -g -std=gnu11 -fsanitize=address,undefined -fno-sanitize-recover=undefined"`, com `ASAN_OPTIONS=detect_leaks=0`), sem nenhum relatório. O gcc do MSYS2 não traz o `libubsan`. **Com vazamentos (26/11/2026, mesma tarde):** no WSL Ubuntu (gcc 13, que traz ASan, UBSan e LeakSanitizer), `make SYS=nds T=/tmp/lsan-ds SDL=x CC=gcc CFLAGS="-O1 -g -std=gnu11 -fsanitize=address,undefined -fno-sanitize-recover=undefined" /tmp/lsan-ds/dslink_test /tmp/lsan-ds/engine_test` (o `T` em pasta do WSL, para não misturar objetos Linux na árvore) e `ASAN_OPTIONS=detect_leaks=1`: o `dslink_test` passa limpo e o `engine_test` apontou **uma alocação de 3D de 1,5 MB sem liberação, do próprio teste** (o `reset()` deixava o 3D alocado no fim do `main` e o `chip_up_n` zerava a máquina inteira com o 3D de `G` ainda alocado; o motor libera tudo em `nds_free`); os dois pontos foram corrigidos no teste e as duas suítes passam sem relatório nenhum (51 e 811 `ok:`).
- **DS, alinhamento da ligação e slot 2 (29/11/2026):** no Windows `input_test` 370, `frontend_test` 199, `engine_test` 857 (3 verificações do alinhamento da base da ligação e 43 do slot 2) e `dslink_test` 108; no WSL com ASan, UBSan e LeakSanitizer, `dslink_test` 118 `ok:` e `engine_test` 857, sem relatório e sem arquivo esquecido em `/dev/shm`. Mutantes novos, todos pegos: `dslink-base-sem-alinhar`, `dslink-base-negativa`, `link-align-zero`, `link-align-na-linha` e `link-align-sem-alinhar-no-poll`; três mutantes antigos estavam com o texto desatualizado (`dslink-espera-nao-bloqueia`, `ds-relogio-do-console` e `wifi-mac-cmd-repetido`): foram ajustados e rodados, pegos, e o texto dos 268 mutantes do DS foi conferido contra o código (nenhum ausente nem repetido). Pilotos de dois processos com os executáveis novos: troca da geração 5 15/16 (o 16º, Black × Black, era o piloto do Black e foi corrigido: agora 11/11 nesse par e 6/6 com o Black iniciando contra os outros), troca por IR 16/16, batalha da geração 5 4/4 e batalha da geração 4 25/25 (detalhes e ressalvas no plano, F2.8). O slot 2 só foi exercitado com um jogo real até o boot (o Platinum do usuário com o Emerald: a leitura do cabeçalho e a vigia do ARM7); o Pal Park em si ainda não foi rodado (falta o save diante do atendente).
- **DS, Pal Park completo, Poké Transfer em matriz e interface (1/12/2026):** no Windows `input_test` 370, `frontend_test` 229 (30 verificações novas, do menu e das configurações do slot 2), `engine_test` 956 (24 novas: o endereço MAC próprio do receptor do Poké Transfer e o CRC16 do bloco de Wi-Fi do firmware, onde o MAC está) e `dslink_test` 108; o launcher: `launcher-test` 7.017 e 406 verificações e `launcher-ui-test` 158 (o passo 4, cartucho de GBA e Poké Transfer, na lógica e com o mouse), todos sem falhas. Mais 3 mutantes `dlplay-mac-*`, pegos. Mutantes: 19 novos do código comum (agora 143), todos pegos: 10 `fe-slot2-*` (itens escondidos, ciclo por "Nenhum", lista vazia, recepção, segurar o botão não repete), 7 `settings-slot2-*` (gravar, ler, o limite do caminho, o padrão) e 2 `settings-recepcao-*` (a recepção não vai para o arquivo e começa desligada). Pilotos: **Pal Park**, o Catching Show do Platinum com o Emerald jogado até o fim e gravado (`palpark_captura.py`: os 6 vão do bloco do Pal Park para as caixas, as quatro somas de bloco fecham e o save do GBA fica íntegro); o limite de 24 h (no mesmo dia o jogo recusa, no dia seguinte aceita); a matriz de **25 de 25** com os saves do usuário (`palpark_todas.py`) e o save do GBA **idêntico byte a byte** ao do melonDS nos 25 pares (`ds-wifi/palpark_mel.cpp`; o save do DS com 0 bytes de diferença em 19 pares e 3 em 6); **Poké Transfer**, a matriz de **10 de 10** (`transfer_todas.py`: Black e White 2 com os 5 de geração 4) e, como o launcher abre, com os dois jogos no perfil 1 e cada um no ponto de encontro padrão (`--perfil1`: Black e White 2 com Platinum e SoulSilver, 4 de 4, o que achou o ponto de encontro errado do receptor, o MAC repetido e o CRC do bloco de Wi-Fi); o executável de GBA que o launcher monta, usado como cartucho do Platinum com a ROM de verdade, deixa os saves idênticos aos da migração com o `.gba`. Corrigido no `save45.py`: o rodapé dos blocos tem 20 bytes no Diamond, Pearl e Platinum (as somas "não batiam") e o bloco geral e o de armazenamento têm contadores independentes (o `compare` lê a cópia vigente de cada um). Não foram refeitos nesta etapa: os sanitizadores no WSL (não há SDL2 lá para o `frontend_test` e o `input_test`, e o `engine_test` não mudou) e a porteira de semelhança (nenhum arquivo copiado: o oráculo `palpark_mel.cpp` só usa as interfaces públicas do melonDS).
- **DS, fuzz, idioma do menu, queda do par e verificação cruzada (1/12/2026):** no Windows `engine_test` 964 (de 956: os 3 fuzz e o teste do segundo quadro RSA), `dslink_test` 124 e `link_test` 43 (os blocos novos "idioma dos avisos e do título da janela"), e o DS com `input_test` 381 e `frontend_test` 300 (o item Idioma: 11 e 71 verificações novas); Game Boy e Color `input_test` 340 e `frontend_test` 243, GBA 318 e 243, 3DS 97 e 264; launcher `launcher-test` 7.017 e 406 e `launcher-ui-test` 158; todos sem falhas. No WSL com ASan, UBSan e LeakSanitizer: `engine_test` 964 e `dslink_test` 134 `ok:`, 0 relatórios. **Fuzz com semente fixa** (chip do Wi-Fi, cliente do Download Play e slot 2): achou o defeito do segundo quadro RSA do `dlplay.c` (escrita além do buffer), corrigido e coberto por teste e pelo mutante `dlplay-rsa-novo-reescreve-o-mapa` (pego). **Idioma:** 15 mutantes `fe-idioma-*` (padrão, gravar, ler, setas, Enter, repetição, "Restaurar padrões", nome da conexão, nomes dos botões, "Max", botões do controle, indicador de velocidade, valores Ligado e Desligado, título), todos pegos no Game Boy e no DS (um escapou, o do título, e ganhou um teste); mais 15 dos avisos e do título da conexão (`fe-idioma-link-*` e `fe-idioma-dslink-*`), todos pegos; e 10 mutantes antigos com o texto desatualizado (Color, GBA e 3DS) foram atualizados e são pegos (o do `MapMemoryBlock` do 3DS escapava e ganhou um teste). **Pilotos** (`cenas/ds-pilotos`, executáveis finais): troca da geração 4 16 de 16, batalha da geração 4 16 de 16, troca da geração 5 4 de 4 e batalha da geração 5 4 de 4, em duas rodadas (HeartGold × HeartGold só com o relógio 12:01 ou 12:02: no 12:00 o piloto que persegue o avatar não faz o contato); Pal Park 25 de 25 e Poké Transfer 10 de 10; a queda do par (`f72_queda.py`, 4 de 4 sobreviventes) e a reconexão sem passos (`f72_livre.py`, 3 ciclos para cada lado); os outros itens da Union Room, Greet, Draw e Records (`f76_union.py`); hashes dos 25 saves do usuário iguais antes e depois. Fica de fora: a mutação completa do `nds` e do comum, os sanitizadores do `frontend_test` e do `input_test` (sem SDL2 no WSL) e as matrizes com o Platinum, o Black e o White 2 na Union Room (os saves foram reposicionados).
- **DS, até 4 janelas (2/12/2026):** no Windows, `dsgroup_test` (novo, 31 verificações: as 24 ordens de entrada de 4 janelas com relógios e fases do quadro diferentes, sem quadro atrasado nem tempo que recue; reunião por sockets de verdade com 4 janelas abertas em ordens e atrasos sorteados; conflito de dois grupos; pausa com o nome de quem pausou; lugares e "grupo cheio"; fuzz das mensagens do grupo; passou 11 vezes seguidas, porque a primeira versão tinha falhas intermitentes), `engine_test` 975 verificações (o MAC dos 72 endereços `00:09:BF:<jogo>:<papel>:<perfil>` com o CRC do bloco de Wi-Fi fechando e a fila de recepção de 16 com desempate pelo emissor e contadores), `input_test` 391 (o menu do cartucho de GBA com o cartucho do launcher) e `frontend_test` 307; mutantes novos `mac-*` (7, todos pegos), `nds-slot2-*` (7) e `dsgroup-*` e `chip-fila-*` (20, ver o resultado no plano). Com as janelas de verdade (`cenas/ds-pilotos/ur_n.py`, saves de verdade copiados, sem janela de vídeo): a Union Room com 2 (SoulSilver e HeartGold, os dois no perfil 1: o caso que antes se recusava), 3 e 4 janelas nas gerações 4 e 5, todas entram na sala e cada uma tem as outras no grupo, sem quadro perdido na fila do chip; a medida do MAC nos 9 jogos (`mac_medida.py`). **No Linux** (WSL, gcc, com `TMPDIR=/tmp`: os sockets Unix não nascem no `/mnt/e`) o `dsgroup_test` passa 31 de 31 com `flock` e SEQPACKET de verdade e, sob ASan, UBSan e LeakSanitizer, `dsgroup_test` (3 rodadas), `dslink_test` (134) e `engine_test` (975) dão 0 relatórios. **Regressão do par com os executáveis novos:** troca da geração 5 em 3 pares (White × Black 2, Black 2 × White, White × White), troca da geração 4 entre duas janelas com uma e com duas outras ligadas ao grupo (`troca_n.py`: as duas trocaram um Pokémon e as outras não mudaram nenhum), batalhas da geração 4 (Diamond × Pearl, HeartGold × SoulSilver, Diamond × Diamond), batalha da geração 5 (arena, escolha, FIGHT e desistência), Poké Transfer do White 2 para o Diamond e para o HeartGold, Pal Park Diamond × Emerald. **O que falhou e por quê:** os saves do usuário foram jogados depois do plano (Black, HeartGold, White 2, FireRed, Platinum mudaram em 2/12), então o Poké Transfer do Black (já não está no Laboratório), o Pal Park do HeartGold (**falha igual com o executável antigo**) e a batalha com o Platinum (está na Rota 221) ficaram sem prova; e o "turno" da batalha da geração 5 só falhava porque o sorteio da batalha depende do MAC (a batalha acabava no primeiro golpe: o piloto agora aceita). Detalhes e números em [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds).
- **DS, logotipo da BIOS, migração do Pal Park e Poké Transfer (29/11 a 1/12/2026):** no Windows `input_test` 370, `frontend_test` 199, `engine_test` 932 (6 do logotipo da BIOS do ARM9, 1 do `nds_save` sem a Flash suja e 68 do cliente do Download Play) e `dslink_test` 108; no WSL com ASan, UBSan e LeakSanitizer, `dslink_test` 118 e `engine_test` 932, sem relatório e sem arquivo esquecido em `/dev/shm`; a porteira de semelhança contra o melonDS dá 0 corridas longas em `dlplay.c`, `slot2.c` e `lineprof.c` (e nos `.h`), e nos arquivos alterados só a corrida de 60 tokens do CRC-16 de `sys.c`, que já existia no último commit. Mutantes novos, todos pegos: 4 `bios9-logo-*`, 12 `slot2-*` (um escapou, `slot2-grava-sem-estar-suja`, e ganhou um teste) e 23 `dlplay-*`; o texto dos 307 mutantes do DS foi conferido contra o código. Pilotos: a migração do Pal Park do Platinum com o Emerald e o FireRed (os 6 saem do save do GBA, cuja soma de verificação dos 14 setores fecha nas duas cópias, e chegam ao do DS com os mesmos PID, TID, SID, golpes e apelidos); o minijogo do Pal Park até a contagem de pontos, as caixas e o pedido para salvar (6 capturados, Pokédex de 222 para 228; o save do DS depois do minijogo foi conferido em 1/12/2026, abaixo); o Poké Transfer entre o Black e o Platinum (4 de 6 capturados no estilingue: saíram do Platinum e entraram no Black, por `save45.py compare`).
- **3DS, alta resolução, relógio, reinício e som no turbo (23/12/2026):** as suítes dos cinco sistemas passam no Windows e no WSL (`engine_test` do 3DS: 14.702 verificações, também sob ASan, UBSan e TSan, 0
  relatórios). As imagens sem janela dos 28 jogos são idênticas às de antes. A imagem da placa de vídeo em 1x foi comparada com a do motor nos 8 jogos, no mundo (`--hires 1`): de 99,5% a 100% dos pixels a no
  máximo 2 níveis; no Linux, só o Pokémon X, com o OpenGL por software forçado (`PN_HIRES_SOFT=1`). Entraram 14 mutações `hires-*`, `resumo-*` e `relogio-*` do 3DS, 8 `fe-hires-*` e 9 do som no turbo, todas pegas.
  O `hires_gl.c` em si não tem teste automático, porque precisa de uma placa: a conferência dele é a comparação em 1x. O `input_test` cobre a falta de OpenGL e o botão de fechar (com a janela escondida da
  placa, o SDL deixa de mandar o `SDL_QUIT`).
- **Desempenho da alta resolução e busca de defeitos de imagem no 3DS (23 e 24/12/2026):** as suítes dos cinco sistemas passam no Windows e no WSL (`engine_test` do 3DS: 14.747 verificações), sem relatório de ASan e
  UBSan (3DS com a alta resolução em OpenGL por software; DS nos testes e em jogo) nem de TSan (DS). As 24 capturas do 3DS e as imagens sem janela dos 28 jogos são idênticas às de antes. O motor e a placa, em 1x, diferem
  em mais de 2 níveis em 0,005% dos pixels no X, 0,001% no Omega Ruby e 0,48% no Ultra Sun. As mutações do 3DS passaram a 834, as do DS a 421 e as comuns a 239; as novas são todas pegas. O limitador (`reslimit.h`) tem
  teste próprio no `frontend_test`; os programas por configuração, como o resto do `hires_gl.c`, só têm a comparação em 1x. Com janela de verdade, em 40 segundos: Black 2 com 2 threads, o som secou 26 a 32 vezes (132
  antes); com 3, 5 (58 antes).
- **Som sem estalos, ritmo e desempenho (24/12/2026):** as suítes dos cinco sistemas passam no Windows e no WSL (`engine_test` do 3DS: 14.897 verificações), sem relatório de ASan, UBSan e TSan. As 24 capturas do 3DS e as
  imagens sem janela dos 28 jogos são idênticas às de antes. O `frontend_test` cobre o preenchimento do som que falta (nenhum degrau na onda, a melodia seguida nos primeiros 8 ms, o fim em 70 ms) e o ritmo com hora marcada; o
  `engine_test` do 3DS compara 400 mil contas da VFP pelos dois caminhos, as texturas com e sem as threads e a ligação de um módulo de 32 nomes. As mutações são 848 no 3DS, 420 no DS e 260 nas comuns; as novas são todas
  pegas. Com janela de verdade, em 1.900 quadros: Ultra Sun, 2 faltas de som, preenchidas (24 ms ao todo; 8 antes); X em 4x, nenhuma; Black 2 com 2 threads, 2 (15 ms; 17 antes).
- **Revisão de desempenho do DS e do 3DS (24/12/2026):** a prova principal compara, quadro a quadro, a imagem, o som, a memória e os registradores com os da versão anterior: 8 jogos de DS (3.000 quadros cada; com e sem a
  temporização do barramento) e 3 de 3DS, todos iguais; as 24 capturas do 3DS e as imagens dos 28 jogos também. Testes novos: no DS, 30 mil sequências de instruções sorteadas nos dois processadores, contra a versão que passa
  sempre pelo barramento (com a TCM por cima da memória principal e no modo de carga), as 15 condições pela definição e um processador parado que o outro acorda; no 3DS, as sequências sorteadas ganharam as instruções de ponto
  flutuante, e 6.000 programas de shader sorteados comparam 8 vértices de cada vez com um por vez. Sem relatório de ASan e UBSan. As mutações passaram a 886 no 3DS, 448 no DS e 263 nas comuns; as novas são todas pegas.
- **Parada do 3DS na escolha do Pokémon inicial (24/12/2026):** as suítes dos cinco sistemas passam no Windows e no WSL. A regra que decide quantas vezes a janela repete a imagem, e quando a cena nova cai para 4x, saiu do
  `hires_gl.c` para funções em `hires.h`, e o `input_test` do 3DS a confere (103 verificações, também sob ASan e UBSan). As 24 capturas são idênticas às de antes, e a imagem da placa (`--hires`, X em 1x e Alpha Sapphire em
  6x) também. As mutações do 3DS passaram a 894; as 8 novas são pegas. Com janela de verdade, em 6x com as bordas suavizadas, 3.000 quadros do Alpha Sapphire, quatro vezes (duas com o cache de programas do driver
  vazio): de 6 a 14 ms de som preenchido, contra 66 a 263 ms antes, e a imagem parada por 11 a 13 quadros, contra cerca de 20 e a parada do jogo. Numa das quatro sobrou uma espera de 51 ms depois da volta a 12x: com a
  cena já conhecida, a placa atrasada é esperada de propósito. O X e o Ultra Sun, da abertura ao quadro 1.500, seguem a 59,9 quadros por segundo e sem falta de som.
- **3DS, conexão entre janelas (24 a 26/12/2026):** três testes novos em `systems/3ds/tests`: `net_test` (265 verificações: o ar, o sem fio local, o infravermelho, o StreetPass e os amigos), `server_test` (1215: o servidor local que faz o
  papel da internet) e `cam_test` (51: a câmera e a leitura de imagens). Passam no Windows e no WSL sob ASan e UBSan, sem relatório. As suítes dos cinco sistemas passam no Windows e no WSL, as do launcher também, e as 24 capturas do 3DS são
  idênticas às de antes. Entraram 72 mutações da conexão, todas pegas: na primeira rodada, de 80, escaparam 28; 20 ganharam teste e 8 saíram por não mudarem nada que se possa observar. São 966 no 3DS: sete antigas, com o texto desatualizado pelas mudanças no `services.c`, foram ajustadas, e as 171 dos arquivos do motor que já existiam e mudaram rodaram de novo, todas pegas. No jogo, com 2 a 4 janelas sem
  tela, cada mecânica foi jogada até o fim ou até onde a tabela de [conexao-entre-janelas.md](conexao-entre-janelas.md) diz. Quatro jogos da 7ª geração ao mesmo tempo, na praça e sem janela, fazem cerca de 400 quadros por
  segundo cada um (o jogo pede 60) e usam uns 260 MB cada. Uma lição: mudar `common/` pede as suítes dos cinco sistemas, porque uma mudança para o 3DS deixou Game Boy, Color e GBA sem compilar por um dia.
- **Traços nos desenhos 2D do 3DS em alta resolução (26/12/2026):** a cena do relato (Alpha Sapphire, balão "Wait!") foi refeita com uma cópia do save; o fio some em 2x, 3x, 4x e 6x. Antes e depois comparados nos 8
  jogos (mundo e menus; no Alpha Sapphire também os dois tipos de balão e uma batalha), sem nenhuma piora vista; a imagem do aparelho e a do espelho em 1x são idênticas às de antes, e o tempo de execução também. As regras (`hires_edges` e
  `hires_weighted`) têm teste no `input_test` e 22 mutações, todas pegas; o programa da placa que as aplica só tem a comparação das imagens.
- **A cena que voltava à resolução do aparelho nas transições do 3DS (27/12/2026):** reproduzido com o Alpha Sapphire em 2x e 4x, sem janela, medindo a cada quadro o detalhe que só a alta resolução tem. Antes: 21 quadros
  crus na porta do laboratório (o mesmo no Omega Ruby), 33 na entrada de uma batalha selvagem e, no X, 34 ao abrir o menu. Depois: nenhum em todos esses casos (na porta do Alpha Sapphire e no menu do X, também com o quadro extra), e nenhum em cinco caminhadas de uns 4.000
  quadros. A imagem do aparelho é idêntica à de antes, e a do espelho em 1x difere dela em no máximo 1 nível. O aviso das cópias (`HrOps.copy`) tem teste no `engine_test` e 11 mutações `hires-copia-*`, todas
  pegas; a cópia dentro da placa, como o resto do `hires_gl.c`, só tem a comparação das imagens. No Ultra Sun, a entrada de uma batalha selvagem tinha 28 quadros crus
  e agora não tem nenhum; no Ultra Moon o defeito também foi medido (32), mas só antes da correção. O Y, o Sun e o Moon não chegaram a uma transição dessas.
- **DS, alta resolução do 3D (23/12/2026):** as suítes dos cinco sistemas passam no Windows e no WSL (no DS, no Windows: `input_test` 400, `frontend_test` 419, `engine_test` 1.052). A prova principal são 210 cenas ao acaso
  (polígonos retos em pixels inteiros, com todos os modos do 3D e do 2D): nelas a imagem em alta resolução tem de ser, ponto por ponto, a do aparelho com cada pixel repetido, e a do motor tem de ser a mesma com e sem ela. O
  `hires_tests` também confere a forma sem arredondar, o contorno, a perspectiva, as texturas que mudam na VRAM, a troca de resolução com o jogo parado e a igualdade entre a versão básica e a de AVX2; o `input_test` confere o que
  a janela mostra. Sob ASan e UBSan (testes, Platinum, HeartGold, Black e Black 2) e TSan (`input_test` e Platinum, com threads de verdade), 0 relatórios. As imagens sem janela dos 28 jogos são idênticas às de antes. No jogo, 55 quadros
  de um golpe no Black 2 e 55 no Platinum foram comparados com os do aparelho: no máximo 0,19% da imagem difere além do detalhe novo. Entraram 54 mutações `hires-*` do DS, todas pegas, e as 8 `fe-hires-*` passaram a valer também
  para o DS. As mutações mostraram um defeito antigo dos testes: `pads_close` não esquecia o controle fechado, e com um controle de verdade ligado o `input_test` travava às vezes.
- **Game Boy, Color e GBA:** as suítes não tinham sido rodadas com sanitizadores. Uma revisão independente de 18/10 as rodou: com `ASAN_OPTIONS=detect_leaks=0` as 11
  suítes passam; com os vazamentos ligados, o `input_test` do Game Boy falha (7.340.032 bytes vazados nas falhas de carga, C16). Não há aprovação completa com
  sanitizadores nesses sistemas, e os executores de reprodução acharam comportamento indefinido que as suítes não cobrem
  ([defeitos-conhecidos.md](defeitos-conhecidos.md)).
- **Rodada de 27/10/2026:** as suítes dos quatro sistemas (415, 525, 620 e 829 `ok:`) e os 20 jogos passam sob ASan e UBSan com os **vazamentos ligados**, 0 relatórios (o `input_test` do Game Boy deixou de vazar).
- **Checkup de 27/10/2026:** os 20 jogos passam sob ASan e UBSan com os vazamentos ligados em sessões longas (62.000 quadros no Game Boy, no Color e no Emerald; 30.000 nos outros GBA; 6.000 no DS), 28 ROMs truncadas ou corrompidas não derrubam nenhum motor, e o reinício do DS recarrega sem vazar; os `input_test` agora abrem a janela de verdade (`window_loop`) com o vídeo `dummy` e sem servidor de som. Ver checkup-2026-10-27.md.
- **Temporização do DS (22/10/2026, `POKE_DS_TIMING`):** as suítes dos quatro sistemas (393, 501, 588 e 806 `ok:`) e os nove jogos de DS (1.400 quadros, com entradas aleatórias) **com a opção ligada e desligada** passam sob ASan e UBSan com 0 relatórios.
- **Rodada de 22/10/2026 (depois do fechamento de lacunas):** as suítes dos quatro sistemas (393, 501, 588 e 745 `ok:`) e os 20 jogos (3.000 quadros nos de Game Boy e Color, 1.400 nos de GBA e DS, com entradas aleatórias) passam sob ASan e UBSan com 0 relatórios (vazamentos desligados).
- **Rodada de 20/10/2026 (depois de reescrever vídeo, som e temporização):** as suítes dos quatro sistemas passam sob ASan e UBSan (vazamentos desligados), e os 20 jogos rodam 1.400 quadros sem erro; Diamond, Platinum, HeartGold, SoulSilver, Black, White 2, FireRed, Red e Crystal rodaram também 5.000 quadros
  com A apertado em ritmo fixo, sem erro. A rodada achou dois comportamentos indefinidos, ambos corrigidos: o salto condicional Thumb para trás (C02, antigo) e um deslocamento de byte negativo no mixer novo do GBA. **Não** foi rodada com os vazamentos ligados.
- Para repetir: compile as suítes com `-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all` e rode **sem** desligar a detecção de vazamentos.

## Fuzz do relógio e das configurações

`make fuzz-clock` compila `common/tests/fuzz_clock.c` com `-fsanitize=address,undefined` e roda 50.000 casos por sistema: datas, passos de campo,
deslocamentos enormes e arquivos de configuração aleatórios, conferindo as invariantes (data sempre dentro de 2000–2099, dia dentro do mês,
leitura tolerante). Achou um estouro com deslocamentos enormes (corrigido com aritmética sem sinal e um teste de regressão).

## Nível 3: capturas determinísticas

`common/scripts/capturas.sh DESTINO [BASE]` (ou `make capturas`) roda cada um dos 20 jogos sem janela por 1400 quadros, apertando Start (quadro
300), A (500), A (800) e Start (1000), e grava três imagens PPM (quadros 400, 900 e 1399). O `SHA256SUMS` com os 60 hashes é a impressão digital do
comportamento. Saves e configurações vão para `DESTINO`, nunca para os do usuário.

`common/scripts/reiniciar.sh DESTINO` confere o "Reiniciar o jogo" do menu nos jogos de Game Boy, Color, GBA e DS: `--restart 600` faz, sem janela, o mesmo reinício do item (grava, libera o motor e carrega o mesmo cartucho e save de novo, com o relógio fixo) e o quadro 1200 tem de ser igual ao quadro 600 de uma execução nova e diferente do 1200 de quem não reiniciou. Rodado em 13/11/2026 em Red, Gold, Ruby e Platinum: igual nos quatro. O `ci.sh` tem a etapa `reiniciar`. O `input_test` de cada sistema também empurra Esc, cima, cima e Enter para a fila de eventos da janela real (driver de vídeo dummy) e confere que o tempo do aparelho volta ao zero.

`common/scripts/perfil-auto.sh DESTINO` confere o `--perfil auto` com processos de verdade, sem janela, porque a trava do save (`flock`/`LockFileEx`) só se prova com vários vivos ao mesmo tempo. Para um jogo de cada sistema (padrão: o primeiro de GB, Color, GBA e DS; `JOGOS="Y"` inclui o 3DS), com o mesmo `--save`: com tudo livre o `auto` abre no perfil 1; com o perfil 1 aberto, três `auto` seguidos vão para o 2, o 3 e o 4 (cada um pega a trava do save do seu perfil e avisa "perfil N em uso; usando o perfil N+1"); com os quatro abertos, um quinto `auto` e um `--perfil 1` fixo saem com 1 (o fixo sem tentar outro perfil); fechado o perfil 1, um novo `auto` volta para ele. Rodado em 13/11/2026 no Windows, nos executáveis reais, em Red, Yellow, Ruby, White e Y (3DS): igual nos cinco, sem processo sobrando. O `ci.sh` tem a etapa `perfil-auto`. O `input_test` de cada sistema confere a leitura do argumento (`1` a `4` e `auto`, e o que se recusa) e a decisão de qual perfil tentar; seis mutantes `perfil-*` cobrem essas duas funções (o laço de cada `main` só o script cobre). O atalho ao lado do `.exe` foi conferido à parte, uma vez, com um programa descartável (fora do repositório) que inclui o `winpack.c`, aponta `APPDATA` para uma pasta de teste e chama `integrate_shortcut()` com um `.exe` numa pasta `dist` de teste: numa instalação limpa sai um só `.lnk`, `<Nome>.lnk` com `--perfil auto`, e nenhuma pasta do menu Iniciar é criada; com os três atalhos que versões anteriores deixaram no menu (`<Nome>` sem argumento, `(perfil 2)` e `(troca)`), a integração apaga os três de lá e cria o novo ao lado do `.exe`; uma segunda chamada não regrava nada; renomear o `.exe` muda o alvo, e levá-lo a outra pasta faz o atalho nascer lá; uma pasta que não existe (como uma sem permissão de escrita) não derruba nada e a remoção (`--unintegrate`) não deixa atalho nenhum, nem os antigos. O menu Iniciar real do usuário foi comparado antes e depois e não mudou. **Fora do teste:** o clique de verdade no atalho com o `.exe` empacotado e a caixa de aviso, que o modo sem janela não mostra.

`common/scripts/pular-desenho.sh DESTINO` confere que **não compor o que o turbo não mostra** (GBA e DS) não muda nada: cada cena roda duas vezes sem janela, uma compondo todo quadro e outra com `--draw-every 1000` (só os quadros de `--shot` são compostos), e as imagens desses quadros e o save têm de sair iguais byte a byte. Cenas: Emerald (jogo novo), FireRed (do quarto à batalha com o rival), Diamond (tutorial do Rowan) e Black2 (jogo novo); no DS o relógio do aparelho é o do PC e duas execuções iguais já diferem em alguns pixels, então a referência roda duas vezes e só se comparam os quadros em que as duas coincidem. Resultado e mutantes em [turbo-2026-11-13.md](turbo-2026-11-13.md#verificação); o `ci.sh` tem a etapa `pular-desenho` (cerca de 15 minutos).

`common/scripts/salvar-turbo.sh DESTINO` salva o jogo pelo menu (Red, Gold e Emerald, em cópias dos saves) sem janela e na janela a 1x, 4x e sem limite, confere o save com as somas do próprio jogo (`validar_save.py`) e corta o jogo em dezenas de quadros durante o salvamento; resultado em [turbo-2026-11-13.md](turbo-2026-11-13.md#salvar-com-o-jogo-acelerado). Precisa das cópias em `build/saves_usuario/` e não está no `ci.sh`.

**O script não aprova por imagens velhas.** No começo ele apaga imagens, logs, saves, configurações e hashes de execuções anteriores em `DESTINO`; se
algum jogo não tiver binário ou ROM, sair com erro ou não deixar as três imagens, ele sai com código 1 e **não** gera os hashes. (Uma versão anterior mantinha as
imagens antigas e podia dizer "IGUAIS" com o jogo falhando; corrigido em 18/10/2026 depois de apontado numa revisão independente.)

- A referência está em [referencia/SHA256SUMS](referencia/SHA256SUMS). `make capturas DEST=/tmp/cap BASE=docs/referencia` roda tudo e diz
  "IGUAIS" ou lista os hashes que mudaram.
- É determinística: o mesmo resultado em execuções feitas horas depois (os relógios não entram nesses quadros).
- **Quando a referência deve mudar:** uma mudança que altera de propósito o que um jogo desenha (por exemplo, um conserto de vídeo) muda os hashes
  daquele jogo. Confira as imagens e só então regere a referência: rode `make capturas DEST=/tmp/cap` (numa pasta fora do projeto, porque as 60
  imagens ocupam vários MiB) e copie só o `/tmp/cap/SHA256SUMS` para `docs/referencia/`.
- Em 22/10/2026 os hashes de Red, Blue e Yellow mudaram de propósito (`ae1d0f1`: os jogos passaram a sair coloridos); as imagens foram vistas antes de regerar a referência e as dos outros 17 jogos ficaram idênticas.
- Os hashes só valem para as ROMs listadas em [jogos.md](jogos.md#as-roms-usadas).
- Foi esta verificação que provou que a unificação do código (de 20 cópias para um motor por sistema) não mudou nada: as 60 capturas ficaram
  idênticas antes, durante e depois.

## Nível 6: verificação por mutação

`common/scripts/mutation-check.py <sistema> [filtro]` planta defeitos conhecidos numa cópia mínima do código (Makefile, `common/`, o sistema e o
jogo de referência), compila, roda as suítes e diz, para cada defeito, "pego" (algum teste falhou, o build quebrou ou os testes travaram) ou
"ESCAPOU" (nenhum teste falhou).

- **As listas:** `systems/<sistema>/mutations.py` (defeitos no motor) e `common/mutations.py` (nos arquivos comuns: relógio, configurações, menu,
  link, perfil). Cada entrada é `(nome, arquivo, texto antes, texto depois)`. Uma entrada de `common/mutations.py` com um quinto item (conjunto de
  sistemas) só vale para esses (o link, por exemplo, só para `gb`, `gbc` e `gba`); sem ele, vale para todos e cada suíte tem de pegá-la.
- **O arquivo `src/<x>`** vale para `systems/<sistema>/src/<x>` ou, se não existir lá, `common/src/<x>`.
- **A troca é exata:** o texto antes precisa aparecer **uma única vez**. Se o código mudar e o texto sumir, a mutação é `RECUSADA` (conta como
  falha), em vez de passar em silêncio. Nove mutações antigas estavam assim, sem que ninguém notasse, até a unificação.
- **A base tem de passar:** antes de tudo, o harness roda a base sem defeito; se ela falhar, nenhuma mutação vale (código de saída 2). Sem
  isso, um teste que já falhava faria todo defeito parecer "pego".
- **Tempo limite:** cada suíte tem 120 s; um defeito que trava o laço (por exemplo, BitUnPack com largura 0) conta como "pego (os testes travaram)".
- **Defeitos acrescentados em 27/12/2026 (quadro extra):** 163 em GB, GBC, DS e 3DS, todos pegos por teste: a montagem da imagem do meio, a freada da geração 1, o ritmo da janela, a opção e o menu (o filtro `extra` roda só esses). Cerca de 50 escapavam na primeira rodada, e os testes que faltavam foram escritos. Nove antigos, recusados porque o texto do código mudou, voltaram a valer. As 3.268 mutações dos cinco sistemas são aceitas; as antigas não foram rodadas de novo. `hires_gl.c` e o laço da janela do 3DS continuam fora do alcance.
- **Defeitos acrescentados em 26/11/2026 (link e infravermelho do DS):** o DS ganhou 23 defeitos, todos pegos por teste: 10 do `dslink` e do ar (janela do lockstep larga demais, bloqueio por um, tempo do par que anda para trás, pausa e retomada ignoradas, fila cheia sem derrubar, `BYE` ignorado, publicação rara do tempo, quadro que ignora o limite, instante do quadro sem a base da conexão na entrada e na saída) e 12 do infravermelho (dispositivo: leitura que ignora o tempo no ar, que não tira da fila, escrita sem saída, fila cheia que não descarta, ID errado, comandos 0x01 e 0x02 trocados, leitura deslocada; transporte: sem o piso de 2W, sem a duração no ar, sem a base nos dois sentidos, comprimento que não confere). Dois testes novos fecharam lacunas que escaparam (o aviso de fechamento `BYE` e a base do tempo do quadro do ar), e dois defeitos antigos do IR (`ir-id`, `ir-prefixo-nao-repassa`) foram reescritos para o código novo. Rodar: `MUT_MAKE_ARGS='CC=gcc SDL="<flags da SDL2 com -lole32 -loleaut32 -luuid -lshell32>"' common/scripts/mutation-check.py nds <padrão>`, com `TMP`, `TEMP` e `TMPDIR` em estilo Windows passados por `env`.
- **Contagens de 27/10/2026 (depois do checkup):** Game Boy 62, Color 78, GBA 93 e DS 160 defeitos (**393** ao todo), todos pegos por teste. Os 16 novos (`janela-so-acelerada`, `audio-obrigatorio`, `escala-sem-limite` e `escala-negativa`, 4 por sistema) foram rodados e pegos; a soma é **derivada** das contagens abaixo, porque os demais não foram rodados de novo (o código que mutam não mudou; só os três `perfil`, que moram no arquivo alterado, foram rodados de novo).
- **Contagens de 27/10/2026 (depois da robustez dos saves e do BIOS do GBA):** Game Boy 58, Color 74, GBA 89 e DS 156 defeitos (**377** ao todo, contando o mutante comum `save-copia-sobrescreve` nos três sistemas que o rodam), todos pegos por teste (o `bios-bitunpack-zero` do DS, por tempo esgotado). 41 novos; três mutantes antigos (`alinha-ponteiro`, `tempo-reenchimento`, `tempo-dma-substitui`) foram **recusados** pelo harness depois que o código mudou e foram atualizados.
- **Contagens de 22/10/2026 (depois da temporização do DS):** o DS passou de 106 para **148** defeitos (**336** ao todo): 42 `tempo-*` novos (24 da CPU, do DMA, do SPI e do cartucho e 18 das chamadas do BIOS), todos pegos por teste; a primeira rodada deixou escapar 8 (tabela e passo do DMA, bit de ocupado do SPI, SPI da memória de backup e o cartucho), o que apontou os testes que faltavam. O filtro `tempo` (nome contém o texto) roda só esses.
- **Contagens de 22/10/2026 (depois do fechamento de lacunas):** Game Boy 50, Color 65, GBA 73 e DS 106 defeitos (**294** ao todo), todos pegos por teste (o `bios-bitunpack-zero` do DS, como antes, por tempo esgotado). Os 38 novos: 9 do Game Boy (fase de leitura do vídeo, escrita no STAT, cores do jogo, HALT pelo timer), 12 do Color (as mesmas mais paletas no desenho, velocidade dupla e pausa da troca) e 17 do DS (espera do divisor e da raiz, FIFO de exibição, infravermelho). Uma mutação foi recusada na primeira rodada porque o `ppu.c` ganhou uma condição (`POKE_DMG_GRAY`) e a troca exata deixou de casar; o texto foi atualizado.
- **Contagens de 21/10/2026 (depois da terceira revisão):** Game Boy 41, Color 53, GBA 73 e DS 89 defeitos (**256** ao todo), todos pegos por teste (a terceira revisão acrescentou 20 do GBA, da recarga do ponto de referência por eixo, da janela vertical e do fundo ligado no meio do quadro, e 1 do Color, o `DIV` inicial).
- **Contagens de 20/10/2026 (depois da segunda revisão):** Game Boy 41, Color 52, GBA 53 e DS 89 defeitos (235 ao todo), todos pegos (a segunda revisão acrescentou mutações para o código novo e, no caminho, achou um teste do canal de onda do GBA que não ligava o som, então a mutação escapava, e o custo errado do acesso de 32 bits à SRAM) (a reescrita dos motores tornou três mutações do DS obsoletas, `RECUSADA`, e foram refeitas; 25 mutações novas cobrem o código novo). **Ressalva:** "pego (o build quebrou)" conta como pego; se um
  mutante simplesmente não compila, a contagem superestima a detecção por testes (separar mutante inválido de defeito detectado é trabalho futuro).

**Como acrescentar uma mutação:** ache o trecho que um teste deveria proteger, escreva a troca que o quebra, rode
`common/scripts/mutation-check.py <sistema> <nome>` e confira que o resultado é "pego por: <teste>". Se escapar, o que falta é um teste, não a
mutação.

## Nível 5: janelas reais

Precisam de `Xephyr` e `python-xlib` num venv (`PYTHON=/caminho/do/venv/bin/python`). Cada teste abre o seu servidor X, injeta eventos e
confere o que a janela mostra, com `HOME`, `XDG_DATA_HOME` e `XDG_RUNTIME_DIR` desviados para não tocar nos saves do usuário.

| Alvo | O que confere | Jogos em que passou |
| --- | --- | --- |
| `e2e-perfil` | abre o mesmo jogo duas vezes com o mesmo save: a segunda janela mostra a caixa de aviso; com `--perfil 2` abre normal, com "(perfil 2)" no título (e "conectado" nos sistemas com link) | Red, Crystal, Ruby, Diamond |
| `e2e-link` | duas janelas (perfis 1 e 2) se conectam e mostram "conectado com ..." ou "connected to ..." (a língua do menu); fechar uma faz a outra voltar a "aguardando outro jogo" ou "waiting for another game" | Red, Gold, Ruby, Diamond e Black (os dois do DS em 27/11/2026, numa cópia limpa do repositório no Linux); depois do canal de memória compartilhada, de novo em Diamond, Black, Pearl e HeartGold no Linux (27/11/2026, HEAD 05077de), conferindo em /proc/PID/maps que os dois processos mapearam a página (o teste só confere os títulos, não uma troca nem uma batalha) |
| `e2e-link-grupo` | só no DS, sob `xvfb-run -a`: o mesmo jogo aberto 3 ou 4 vezes (perfis 1 a N, `JANELAS=3` ou `4`); cada janela nova conecta todas, fechar de trás para a frente mantém as outras conectadas e a última volta a esperar | HeartGold, com 3 e com 4 janelas, no Linux (WSL) |
| `e2e` (DS) | o clique do mouse na tela de baixo vira o toque que o jogo registra (`touch down`, `touch up` com as coordenadas) | Diamond |

## Verificação do AppImage

Para cada AppImage gerado (feito em 18/10/2026 para os 20):

1. `--appimage-extract` e comparar o SHA-256 da ROM embutida (`usr/share/<binário>/rom.*`) com o da ROM original;
2. rodar sem janela com `HOME`, `XDG_DATA_HOME` e `XDG_RUNTIME_DIR` desviados e `SDL_VIDEODRIVER=dummy`:
   `<AppImage> --headless --frames 300 --save /tmp/x.sav --shot 299:/tmp/x.ppm` deve imprimir a linha final sem `illegal_op` nem `undefined`;
3. conferir os saves reais do usuário por hash antes e depois (`sha256sum -c` a partir de `~/.local/share`);
4. com janela: abrir a partir de outra pasta, conferir a janela (`xwininfo -root -tree`, `xprop -id <janela> WM_NAME WM_CLASS _NET_WM_ICON`) e o
   ícone (`gio info -a metadata::custom-icon`, `desktop-file-validate`).

## Critérios de aceitação medidos (Pokémon Red, na criação)

Referência para comparar ao repetir com outra ROM de Game Boy; os números são de 15–16/10/2026 e variam com a máquina.

| Verificação | Resultado |
| --- | --- |
| núcleo roda o jogo (`--headless --frames 2200` com capturas) | sem opcode ilegal; tela de copyright, luta de abertura, título e o diálogo do Prof. Oak |
| velocidade | 59,0 quadros por segundo em janela real (AppImage 58,6 a 59,0); cerca de 2700 sem janela; acima de 1000 no turbo Máx |
| som (por dados) | 37,0 s para 2200 quadros; mudo antes da música; RMS cerca de 1800; sem corte |
| entrada, menu, remapeamento, turbo, volume | testes automáticos; três defeitos introduzidos de propósito foram detectados |
| laço real da janela | 180 quadros: normal 3,1 s; 2x 1,7 s; 0,5x 5,8 s; 16x 1,2 s; toque no modo Alternar 1,7 s contra 3,0 s no modo Segurar |
| som acelerado | 2x e 4x: correlação 1,0000 com a decimação ideal; 0,5x: tom exatamente pela metade |
| volume | energia a 80, 50 e 30%: 0,642, 0,254 e 0,091 do nível de 100% (esperado 0,64, 0,25 e 0,09); 0% sem som |
| janela | título "Pokémon Red", classe `pokemon-red`, ícone 64x64 |
| layout do menu | cabe em 320x288; acentos corretos (desenhado com renderizador de software em três tamanhos) |

## Teste diferencial contra as referências

Além dos níveis acima, há um teste **diferencial** (18/10/2026, ampliado em 20/10/2026): o mesmo estado aleatório é aplicado ao nosso motor e ao mGBA ou ao melonDS, rodando uma ROM ociosa, e as saídas são comparadas. **Vídeo:** registradores, VRAM, OAM e, no DS, comandos de geometria; limiar 0 = pixel a pixel.
**Som:** registradores de som e dados em memória; razão de RMS e correlação do espectro (a referência passa pelo mesmo passa-altas do nosso motor). Ele mede a distância por recurso e é o critério de aceitação para igualar os motores às referências; as ferramentas e os resultados estão em
[analise-referencias-2026-10-18/](analise-referencias-2026-10-18/README.md), os catálogos em analise-melonds-2026-10-18.md e analise-mgba-2026-10-18.md e o resumo do que foi igualado em conformidade-2026-10-20.md.
**Resultado de 20/10/2026:** 0 pixels de diferença (60 sementes por família) em todas as famílias de 2D e 3D do DS, de fundos, bitmap e sprites do GBA e de fundo, rolagem e janela do Game Boy e do Color; as exceções são defeitos do próprio mGBA e os tons do DMG (divergências).
Os testes Mooneye (75 ROMs) foram rodados também no mGBA: nosso motor 60 de 75 (DMG e CGB), mGBA 57 e 55, **0** testes que o mGBA passa e o nosso não (eram 32 e 30).
Também há a comparação de **cenas de jogo** com busca do melhor deslocamento de quadros (ver o documento de conformidade).
**Segunda revisão (20/10/2026):** o diferencial passou a cobrir o que o jogador sente além da imagem e do som: **programas aleatórios** (ARM, Thumb, SM83, ARMv5) com a contagem de **ciclos** a cada passo, DMA, temporizadores, chamadas do BIOS e leitura da E/S ([cpu/](analise-referencias-2026-10-18/cpu/README.md)); no DS,
os testes de caixa, posição e vetor e as pilhas de matriz do 3D, a captura de tela e de som, o tempo da linha e **programas que escrevem em instantes escolhidos da linha** (efeito raster), os temporizadores, e famílias novas de 2D e 3D (mosaico e janela de OBJ, paleta estendida, modos 6 e 7, matriz de textura, variantes de comando de vértice, texturas de todos os tamanhos). Os resultados estão na seção
segunda revisão do documento de conformidade e o comando `docs/analise-referencias-2026-10-18/run_all.sh 60` os reproduz.

## Matriz do que foi verificado

Legenda: ✓ verificado; — não verificado; n/a não se aplica. "Introdução" = chegou à introdução, ao título ou ao controle do personagem;
"Troca" = troca real entre duas janelas.

| Jogo | AppImage | Introdução | Salvar e continuar | Batalha | Relógio igual ao PC | Troca | Imagem × referência |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Red | ✓ | ✓ | ✓ | ✓ (rival, Windows 12/11/2026: 0,00% contra o mGBA) | n/a | ✓ | ✓ mGBA |
| Blue | ✓ | ✓ | ✓ | — | n/a | — | ✓ mGBA |
| Yellow | ✓ | ✓ | ✓ | — | n/a | — | ✓ mGBA (cinza, no motor do Game Boy); no motor do Color (Windows, 12/11/2026): título e menu 0,00% e salvar e continuar **0,00% no quadro exato** nas duas direções (com apertos de 30 quadros; o adiantamento de 2 a 4 quadros do título→menu vem de o quadro com o LCD desligado durar 2 no `gb_run_frame` e some com 1 quadro por quadro; o piscar do Pikachu 1 quadro depois e o desvio de 1 a 4 quadros da abertura tinham a mesma causa, a definição de quadro no liga e desliga do LCD, e somem com `frames_ours.c --regra-mgba` (1.197 de 1.200 quadros idênticos de 300 a 1.499), ver [guia](guia-revisao-de-conformidade.md)) |
| Gold | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ mGBA |
| Silver | ✓ | ✓ | ✓ | — | ✓ (Pokégear, 11/11/2026) | — | ✓ mGBA |
| Crystal | ✓ | ✓ | ✓ | — | ✓ | — | ✓ mGBA |
| FireRed | ✓ | ✓ | ✓ | ✓ (rival, Windows 12/11/2026: 0,00% contra o mGBA) | n/a | — | ✓ mGBA (F1 corrigido) |
| LeafGreen | ✓ | ✓ | ✓ | — | n/a | — | ✓ mGBA (F1 corrigido) |
| Ruby | ✓ | ✓ | ✓ | — | ✓ | ✓ | ✓ mGBA |
| Sapphire | ✓ | ✓ | ✓ | — | ✓ (relógio do quarto, 11/11/2026) | — | ✓ mGBA |
| Emerald | ✓ | ✓ | ✓ | — | ✓ (relógio do quarto, 11/11/2026) | — | ✓ mGBA |
| Diamond | ✓ | ✓ | ✓ (de novo no Windows: 3 combinações com o melonDS, 0,00% a 0,17%) | — | ✓ | n/a | ✓ melonDS (F5 corrigido) |
| Pearl | ✓ | ✓ | ✓ (save antigo; de novo no Windows: 3 combinações com o melonDS, 0,00% a 0,17%) | — | — | n/a | ✓ melonDS |
| Platinum | ✓ | ✓ | ✓ (3 combinações com o melonDS; de novo no Windows, 0,00% a 0,17%) | — | — | n/a | ✓ melonDS |
| HeartGold | ✓ | ✓ | ✓ (3 combinações com o melonDS) | — | — | n/a | ✓ melonDS |
| SoulSilver | ✓ | ✓ | ✓ (3 combinações com o melonDS) | — | — | n/a | ✓ melonDS (F5 corrigido) |
| Black | ✓ | ✓ | ✓ (de novo no Windows: 3 combinações com o melonDS, 0,00%) | — | — | n/a | ✓ melonDS (F2 corrigido) |
| White | ✓ | ✓ | ✓ (3 combinações com o melonDS; de novo no Windows, 0,00%) | ✓ roteiro (Cheren e Bianca; comparação inconclusiva: o RNG muda o HP) | — | n/a | ✓ melonDS (F2 corrigido) |
| Black 2 | ✓ | ✓ | ✓ (de novo no Windows: 3 combinações com o melonDS, 0,00%) | — | — | n/a | ✓ melonDS (F2 corrigido) |
| White 2 | ✓ | ✓ | ✓ (3 combinações com o melonDS; de novo no Windows, 0,00% a 0,33%) | — | — | n/a | ✓ melonDS (F2 corrigido) |

"Gravou" (já sem uso na tabela): salvou pelo menu do jogo, mas o CONTINUE depois de reabrir não foi anotado. "Imagem × referência": a imagem concorda com o mGBA (Game Boy, Color, GBA) ou com o melonDS (DS) nas cenas exercitadas pela revisão de revisao-fidelidade-2026-10-18.md; F1, F2 e F5 foram os defeitos de imagem achados lá e estão **corrigidos** (20/10/2026); desde então os nove jogos de DS, os cinco de GBA e Red, Blue e Yellow foram recomparados com busca de deslocamento de quadros (ver conformidade-2026-10-20.md). Red, Blue e Yellow: save real do usuário; FireRed a Emerald: save criado no jogo por roteiro e aberto nos dois motores; Pearl: save de outra sessão (não criado agora). "Só pela ROM": o endereço do deslocamento do relógio foi achado na ROM e testado em memória sintética, mas o jogo não foi rodado até mostrar a hora.
"3 combinações com o melonDS" (21/10/2026): o nosso motor grava o save pelo menu do jogo e o nosso o abre; o nosso grava e o melonDS abre; o melonDS grava e o nosso abre; nos três o jogo continua do ponto salvo (ver conformidade-2026-10-21.md). "Batalha ✓ roteiro": a luta contra o Cheren foi jogada por roteiro nos dois motores, mas a comparação de imagens é inconclusiva (o RNG da batalha diverge).
"AppImage" significa: gerado, ROM embutida conferida e executado sem janela. "Batalha" é uma batalha jogada pelo jogador (a luta de abertura do Oak não conta).

## Ferramentas de depuração fora do produto

Durante a construção foram usadas ferramentas que **não** estão no repositório (viviam numa pasta de rascunho): executores interativos de cada
motor (um comando por linha: rodar N quadros, apertar botão, tocar a tela, salvar captura, ler memória, salvar e carregar estado), um
desmontador SM83 mínimo, instrumentações do motor que logam tudo o que o jogo manda a um periférico (foi assim que se achou o formato do RTC do DS),
e roteiros que andam pelo jogo com busca em largura. Duas lições valem para quem recriá-las:

- o **estado salvo** de teste precisa incluir a SRAM e refazer-se a cada mudança na struct do motor (estado antigo dá comportamento absurdo);
- a busca de rota precisa do **identificador do mapa na chave** do estado, e a detecção de porta precisa esperar o mapa carregar.

## O que nenhuma verificação cobre

Carregadores de ROM e de save com arquivos truncados, tamanhos extremos e falhas de E/S (as suítes e o fuzz não os cobrem; ver
[defeitos-conhecidos.md](defeitos-conhecidos.md)); velocidades mínima e máxima do frontend (0,1x); som ouvido por uma pessoa; controle físico; a aparência do ícone no desktop; outras distribuições Linux e versões mais antigas da glibc; jogos
terminados do começo ao fim; recursos que o motor não tem (Wi-Fi e infravermelho do DS, EEPROM e sensor solar do GBA, Super Game Boy); comparação
com aparelhos reais. Veja [limitacoes-e-futuro.md](limitacoes-e-futuro.md).
