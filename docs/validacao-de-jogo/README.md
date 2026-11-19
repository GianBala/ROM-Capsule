# Validação em jogo real contra as referências

Este diretório guarda o que se construiu depois do G6 (o defeito gráfico da geração 5 do DS, [DS-11](../analise-melonds-2026-10-18.md)) para que um defeito desse tipo não volte a passar sem ser visto, em nenhum dos quatro sistemas (Game Boy, Game Boy Color, GBA e DS). Está escrito para quem for continuar o trabalho: o que cada ferramenta faz, o que já se mediu (com números), o que se achou e corrigiu no caminho, como rodar tudo e, no fim, **o que continua sem cobertura** e que estratégias novas podem fechar cada lacuna.

> **Regra que vale para tudo aqui.** Os emuladores de referência (mGBA, melonDS, e os núcleos do RetroArch) só **validam**: rodam o mesmo jogo, o mesmo save e as mesmas entradas e dizem se o nosso resultado concorda. Nenhum código deles entra no projeto. As cópias instrumentadas ficam fora do repositório (em `ROM-Capsule-refs`), e o que está aqui são os programas que as conduzem e as instrumentações em forma de *script* que se aplicam sobre uma cópia. E **nenhum dos referees é o aparelho**: quando todos concordam com o nosso motor, a evidência é forte, mas não é prova de hardware.

## Por que os testes anteriores não viram o G6

Os testes de unidade conferiam cada comando 3D isolado e o diferencial contra a referência comparava cenas **paradas** (uma tela de abertura, um menu). O G6 era um erro de **tempo**: o nosso motor 3D consumia a fila de comandos instantaneamente, e o jogo da geração 5 usa o `GXSTAT` e o DMA de modo 7 para sincronizar duas threads. Resultado certo, ordem errada, só aparece quando a cena roda por segundos. A lição virou o desenho de tudo abaixo: **comparar o que o jogo faz com o hardware ao longo do tempo (registradores lidos, fluxo de operações, estado de vídeo em muitos pontos de uma sessão real), e não só a imagem final de poucas cenas**.

## As sete estratégias e o estado de cada uma

| | Estratégia | Ferramentas | O que vê que as outras não veem | Estado |
|---|---|---|---|---|
| E1 | **Auditoria de registradores**: lista os registradores de status que um lado lê com valor constante e o outro com valor variável | [`audit_compare.py`](audit_compare.py), `iotrace.c` nos quatro motores, [`ds/iot_melon.h`](ds/iot_melon.h), [`gba/mgba_instrumentar.py`](gba/mgba_instrumentar.py) | hardware **não modelado** (um bit de status que nunca muda no nosso) | feita nos 4 sistemas |
| E2 | **Fluxo de operações de E/S**: compara a sequência de leituras e escritas num quadro, não os pixels | [`trace_compare.py`](trace_compare.py), `POKE_IOTRACE=trace\|...` | erros de **ordem e de tempo** (foi assim que se achou o G6) | feita no DS |
| E3 | **Injeção de estado**: captura o estado de vídeo do nosso motor num quadro e o injeta na referência, ociosa, para comparar a imagem | `statecap.c`, [`ds/replay_ds_mel.cpp`](ds/replay_ds_mel.cpp), [`gba/replay_gba_mgba.c`](gba/replay_gba_mgba.c), [`gb/replay_gb_mgba.c`](gb/replay_gb_mgba.c) | a renderização em **qualquer** ponto de uma sessão longa, sem depender de a referência chegar lá | feita nos 4 sistemas (2D e 3D) |
| E4 | **Corpus guiado por recursos de hardware**: sessões reais de vários jogos, com a cobertura medida em recursos de vídeo (não em minutos) | [`validar.py`](validar.py), [`features.py`](features.py), [`roteiro_aleatorio.py`](roteiro_aleatorio.py) | quais recursos **nunca** foram exercitados | feita; a cobertura é o achado (veja abaixo) |
| E5 | **Determinismo e medida do tempo de barramento** (`POKE_DS_TIMING=1`) | [`pair_ds.py`](pair_ds.py) | quanto o tempo ligado se afasta da referência | medida; achou e corrigiu um defeito (A1) |
| E6 | **Segundo árbitro**: o mesmo jogo em outros núcleos, para separar defeito nosso de defeito da referência | [`segundo_arbitro.py`](segundo_arbitro.py), [`libretro/mdump_libretro.c`](libretro/mdump_libretro.c) | onde as referências **discordam entre si** | feita para GB e GBA; DS limitado |
| E7 | **Governança**: um comando, a integração contínua, os mutantes | [`validar.py`](validar.py) `--exigir`, `CI_VALIDACAO` em `common/scripts/ci.sh`, [`build_instr.sh`](build_instr.sh) | que isto não apodreça | feita (a etapa de CI é opcional) |

## Resultados desta rodada

### E3 e E4: 12 jogos, 1.488 estados, nenhuma diferença

Passeio aleatório determinístico (semente 1, 9.000 quadros, uma captura a cada 60 a partir do quadro 1.500), sobre **cópias** dos saves do usuário. O estado de cada captura foi injetado na referência e a imagem comparada (a diferença conta se algum canal passar de 24; o limite do relatório é 0,1% dos pixels).

| Sistema | Jogos | Estados | Telas comparadas | Com diferença |
|---|---|---|---|---|
| Game Boy | Red, Blue | 124 por jogo | 124 por jogo | **0** |
| Game Boy Color | Gold, Crystal | 124 por jogo | 124 e 123 | **0** |
| GBA | FireRed, LeafGreen, Emerald | 124 por jogo | 124 por jogo | **0** |
| DS | Diamond, Pearl, Platinum, HeartGold, Black | 124 por jogo | 246 a 248 (duas telas) | **0** |

O DS foi **repetido com o motor já corrigido do G7 e com `POKE_DS_TIMING=1` ligado** (620 estados dos cinco jogos, 248 telas por jogo): também 0 diferenças, e a cobertura do DS subiu de 39 para 44 recursos porque a sessão do Black andou de outro jeito com o tempo ligado.

O que isto prova: nas cenas que um jogador distraído alcança nas primeiras horas, o nosso renderizador 2D e 3D produz a imagem que a referência produz **quando recebe o mesmo estado**. O que **não** prova: que o jogo chega a esse estado do mesmo jeito (isso é E1/E2) e que os recursos fora do corpus estão certos (isso é a cobertura, a seguir).

### E4: a cobertura é estreita, e é isso que importa

[`features.py`](features.py) lê cada estado capturado e diz quais recursos de vídeo ele usa. Somando os 1.488 estados:

| Sistema | Recursos de vídeo que o corpus usou | Recursos que **nunca** apareceram |
|---|---|---|
| Game Boy | 9 de 14 | janela com `0x9C00` do fundo, tiles em `0x8000`, sprites 8x16, sprites atrás do fundo, espelhamento vertical |
| Game Boy Color | 10 de 15 | os mesmos cinco |
| GBA | 10 de 40 | **modos 1 a 5**, fundos afins, mosaico, janela de objetos, fusão modos 2 e 3, sprites afins, sprites de 256 cores, modo de objeto semitransparente e de janela, a maioria das formas e tamanhos de sprite |
| DS | 44 de 128 | **modos de fundo 1 a 6**, janelas, paletas estendidas, mosaico, sprites afins e em bitmap, `DISPCAPCNT`, telas `exibe_vram` e `exibe_fifo`, brilho modo 1, e a maior parte dos formatos de textura, da névoa, do toon e da sombra 3D |

O relatório que o [`validar.py`](validar.py) grava em `SAIDA/relatorio.md` traz a lista completa dos recursos que faltam, jogo a jogo. **Esta tabela é a lista de lacunas mais importante do diretório**: 0 diferenças em 1.488 estados vale para 25% a 35% dos recursos do GBA e do DS, e para o resto o que protege o motor é só a suíte sintética (testes de unidade, ROMs de terceiros, mutantes). Ver "Lacunas" abaixo.

### E1: auditoria de registradores

| Sistema | Jogo e roteiro | Resultado |
|---|---|---|
| Game Boy e Color | Red e Gold, 9.000 quadros | **nenhuma divergência** (só um acesso a `0xFFFC`, fora do mapa de E/S) |
| GBA | FireRed, passeio aleatório e roteiro de menus | **3 pontos**, todos classificados abaixo; os falsos positivos de PSG e de `SOUNDCNT_L` eram um artefato (A2) |
| DS | os 5 jogos, passeio aleatório | divergências em registradores de tempo, de controle de fundo (Black) e do 3D (Pearl), **todas em passeios que já tinham divergido entre os dois lados**: sem roteiro determinístico não dá para classificá-las (P3, abaixo). A do Pearl é a pista P1 |

Três pontos do GBA, todos com o oráculo lido (só para entender) e **nenhum verificado no aparelho**, por isso nenhum foi mudado:

1. **`SIOCNT` (`0x04000128`), bit 2.** O mGBA lê SI = 1 com o GBA sozinho (sem cabo, o terminal SI fica em nível alto, o aparelho se vê como "filho"); o nosso devolve 0 e só liga o bit com o cabo conectado (`systems/gba/src/serial.c`, `sio_read_cnt`). Divergência **consistente** nas duas execuções. Só aparece sem cabo. Candidata a correção quando houver uma ROM de teste de hardware do SIO.
2. **`SIOMULTI0..3` (`0x04000120`).** Nosso: `0xFFFF` desde o início (tabela de valores iniciais de E/S em `bus.c`); mGBA: 0. Os nossos valores iniciais vêm de um levantamento anterior e não foram reverificados nesta rodada. Candidata, sem evidência de hardware.
3. **`IE` (`0x04000200`), bit 0.** Mudou **de lado** entre as duas execuções (só a referência numa, só nós na outra): não é defeito de modelo, é ruído de amostragem de leitura.

### E5: determinismo e tempo de barramento

- **Determinismo.** Duas execuções do mesmo roteiro no mesmo motor só coincidem se o relógio do console for fixo: no DS, com `POKE_CLOCK_EMU=1` (o `validar.py` já o liga); nos outros, `--clock`. Sem isso, o RTC anda com o relógio de parede e nada se compara.
- **Medida.** Com `POKE_DS_TIMING=1`, o intervalo entre quadros fica a **menos de 1%** do melonDS, a um custo de **cerca de 33% mais CPU**. Continua **desligado por padrão**: é decisão de produto trocar velocidade por fidelidade, e este diretório não a toma.
- **Defeito achado (A1, abaixo).** Com o tempo ligado, o White parava em tela preta; era um defeito do nosso modelo da FIFO 3D, não do tempo. Corrigido.

### E6: segundo árbitro

O RetroArch desta máquina tem núcleos prontos: Gambatte, SameBoy, mGBA, VBA-Next, gpSP e melonDS 0.9.3 (o DeSmuME **não carrega**: dá falha de segmentação em `retro_init`). [`libretro/mdump_libretro.c`](libretro/mdump_libretro.c) roda qualquer um deles sem janela, com save e entradas. [`segundo_arbitro.py`](segundo_arbitro.py) alinha cada núcleo (acha o atraso de inicialização), roda o mesmo roteiro e compara as telas duas a duas.

Roteiro de **menus** (determinístico, 14 telas), diferença média em % de pixels:

| Jogo | nosso × A | nosso × B | nosso × C | entre as referências |
|---|---|---|---|---|
| Red | Gambatte **0,19** | SameBoy **0,17** | mGBA 0,80 | 0,36 a 0,81 |
| FireRed | mGBA 1,05 | VBA-Next 1,08 | gpSP **0,85** | 0,87 a 1,13 |

Lendo: o nosso motor concorda com **dois árbitros independentes** no Game Boy; no GBA as três referências divergem entre si na mesma ordem de grandeza em que divergem do nosso (cerca de 1%, fase de animação), portanto não há divergência sistemática. O 1,33% recorrente do Red aparece só na coluna do mGBA e é a fase do cursor piscante.

**Lição que custou caro (A3):** um passeio **aleatório** não serve para comparar núcleos diferentes. O RNG do jogo nasce de `DIV` e do ciclo de inicialização, e os encontros aleatórios fazem o estado final divergir por completo (75% de pixels diferentes aos 3.900 quadros, com todos os núcleos "corretos"). Entre o nosso motor e o mGBA o passeio funciona porque os dois começam nos mesmos ciclos. **Para o segundo árbitro use sempre um roteiro determinístico** ([`roteiros/`](roteiros/)).

### E7: governança

- [`validar.py`](validar.py) roda E1, E3 e E4 num comando e escreve `relatorio.md`; com `--exigir` sai com 1 se algum quadro diferir.
- `common/scripts/ci.sh` ganhou a etapa `validacao`, **só com `CI_VALIDACAO=<corpus.json>`** (ela precisa das referências compiladas e dos saves, que não vão no repositório).
- [`build_instr.sh`](build_instr.sh) compila o motor de um sistema com os ganchos ligados (`-DPOKE_STATECAP -DPOKE_IOTRACE`) sem tocar no executável do produto. Os ganchos viram `((void)0)` sem essas definições.
- A `engine_test` do DS e o mutante `fifo-ack-sem-reavaliar` cobrem o defeito A1 (G7 em [defeitos-conhecidos.md](../defeitos-conhecidos.md)). Os 17 mutantes que casam com `fifo` (os de FIFO 3D, de FIFO de exibição e de captura) foram todos pegos depois da correção, nenhum escapou nem foi recusado.
- Prova de que a correção não mudou o que os jogos desenham no modo padrão: as 27 capturas de referência dos 9 jogos de DS (`common/scripts/capturas.sh`, quadros 400, 900 e 1399) saem **idênticas** a `docs/referencia/SHA256SUMS`. As suítes de unidade de Game Boy, Color e GBA (667, 805 e 881 verificações) e a do DS passam com os ganchos de captura e de traço compilados fora.

## Defeitos e lições desta rodada

**A1 (G7): o White parava em tela preta com `POKE_DS_TIMING=1` (corrigido).** A interrupção da FIFO 3D é de **nível**: ao reconhecer o pedido no `IF` com a condição ainda verdadeira (FIFO vazia ou abaixo de metade), ele tem de voltar na hora. O nosso `g3_irq_acked` só reagendava eventos futuros; sem tempo de barramento a fila ainda tinha entradas no instante do reconhecimento e escondia a falta, com o tempo ligado ela já estava vazia e a interrupção nunca mais chegava (o jogo esperava uma bandeira que só essa rotina liga). O melonDS refaz a checagem a cada escrita no `IF`, e foi **lendo isso no oráculo** que se confirmou a regra. Correção em `systems/nds/src/gpu3d.c` (`g3_irq_acked` chama `g3_irq_check`), três testes novos na `engine_test` e o mutante `fifo-ack-sem-reavaliar`. Achado por E5 (a medida com tempo ligado) e localizado olhando o estado da FIFO e do `IF` quadro a quadro. **Lição:** um modelo de tempo novo precisa ser exercido também **com o tempo do barramento ligado**; o nosso teste só o fazia desligado.

**A2: falsos positivos de granularidade na auditoria.** O FireRed lê os registradores de som por **byte** (`0x04000069`); o mGBA converte a leitura de byte do E/S em leitura de meia-palavra alinhada e registra os 16 bits, o nosso registra só o byte lido. O comparador via, no GBA, "bits que só a referência faz variar" que o nosso lado nunca leu. O `audit_compare.py` agora compara só os bytes que **os dois** leram.

**A3: o passeio aleatório é caótico entre núcleos** (acima, em E6).

## Como rodar

Tudo vive em `ROM-Capsule-refs` (fora do repositório) e nos saves do usuário (sempre **cópias**). Este é o caminho que se usou, em MSYS2 MINGW64 no Windows.

1. **Referências instrumentadas.** `ds/build_oracle_instr.sh` e `gba/build_oracle_gba.sh` compilam o executor do melonDS e do mGBA com a instrumentação de `ds/melon_instrumentar.py` e `gba/mgba_instrumentar.py` (que escrevem cópias de `GPU3D.cpp`, `NDS.cpp`, `io.c` instrumentadas, ligadas **antes** da biblioteca da referência).
2. **Nosso motor com ganchos.** `build_instr.sh SISTEMA JOGO SAIDA`. O DS no Windows precisa de `SDL2_PREFIX`; veja o cabeçalho do script.
3. **Um comando.** Copie [`corpus.exemplo.json`](corpus.exemplo.json), ajuste os caminhos (executáveis, ROMs ociosas, ROMs e saves) e rode `python validar.py corpus.json --quadros 9000 --passo 60 --ini 1500 --sementes 1 --auditoria`. O relatório fica em `SAIDA/relatorio.md`.
4. **Segundo árbitro.** `python segundo_arbitro.py corpus.json Red --roteiro roteiros/menus_gb.txt --quadros 3600 --ini 1500 --passo 150`. O campo `libretro` do `corpus.json` aponta a pasta dos núcleos e o `mdump_libretro.exe`.
5. **Comparar dois traços de E/S** (E2): `POKE_IOTRACE=trace|ARQ|F0|F1` nos dois lados e `python trace_compare.py NOSSO.txt REFERENCIA.txt`.
6. **Na integração contínua:** `CI_VALIDACAO=corpus.json sh common/scripts/ci.sh` (junto das demais etapas).

**Armadilhas desta máquina**, que custaram tempo (as de build do DS estão em [`../sistemas/nintendo-ds.md`](../sistemas/nintendo-ds.md)):

- O DS exige `--clock` (o melonDS começa à meia-noite de 2000) e, no nosso, `POKE_CLOCK_EMU=1`.
- Valores de variável de ambiente com `:` são reescritos pelo MSYS (por isso o separador do `POKE_IOTRACE` é `|`). `MSYS2_ARG_CONV_EXCL='*'` desliga a conversão, mas **quebra** o `gcc` que recebe caminhos `/e/...`; use-o só ao **rodar** executáveis nativos, não ao compilar.
- Nosso motor aceita no máximo 64 `--shot` por execução; o `segundo_arbitro.py` já roda em lotes.
- O limite de linha de comando do Windows (cerca de 32 mil caracteres) estoura com centenas de `--shot`: use nomes curtos e `cwd` na pasta.
- Heredoc do `bash` tira as barras invertidas de *scripts* Python e de strings C: escreva arquivos de patch com a ferramenta de edição, não com `cat <<EOF`.

## Lacunas: o que ainda não está coberto e que estratégia fecharia

Ordenadas pelo que um defeito não visto custaria. Cada uma nomeia a estratégia nova que a fecharia.

1. **Recursos de vídeo que nenhum jogo do corpus usa (maior lacuna).** 30 de 40 do GBA e 84 de 128 do DS (tabela de E4). *Estratégia E8: ROMs de teste de vídeo.* Pegar ou escrever ROMs mínimas que exercitem **um** recurso por vez (modos 1 a 5 e fundos afins do GBA, mosaico, janelas, fusão, objetos afins e semitransparentes; no DS, os modos 1 a 6, captura de vídeo, paletas estendidas, formatos de textura, toon, névoa, sombra) e comparar com a referência por E3. Já há as de terceiros do Game Boy (cgb-acid2, dmg-acid2) no `make test-roms`; **faltam equivalentes para GBA e DS**. Para o DS a saída é gerar a ROM de teste a partir de um *script* (`mk_raster.py` e `mk_timing.py` já fazem isso para o raster e o tempo).
2. **Cenas de jogo além das primeiras horas.** Saves só cobrem o começo (cidade inicial, primeiros caminhos). Batalhas, o mapa-múndi do GBA, concursos, a Pokédex 3D, o Pal Park e as trocas usam justamente os modos que faltam (1 e 2 do GBA, 3D com texturas do DS). *Estratégia E9: saves avançados e roteiros temáticos*, com saves de fim de jogo (ou produzidos pelas ferramentas de edição de save que já existem) e roteiros que abram batalha, mochila, Pokédex, loja, concurso.
3. **Escritas no meio do quadro (raster) na injeção de estado.** O E3 só injeta o estado do **início** do quadro e descarta quadros "sujos" (com mudança durante o quadro). Efeitos por linha (ondulação, janelas por linha, HDMA de paletas, a névoa de profundidade da batalha) ficam de fora. *Estratégia E10: reprodução com escritas datadas* (o `iotrace` já grava os registradores com o quadro; falta o instante dentro do quadro e um reprodutor na referência que escreva na linha certa).
4. **Geometria 3D só validada por igualdade da lista de polígonos e por fluxo de comandos.** Matrizes, recorte, iluminação e cálculo de vértices estão cobertos pela suíte e pelo fluxo de comandos, mas a **imagem 3D** só é comparada onde o jogo a desenha de fato (cenas de campo e de batalha). *Estratégia E11: fuzz diferencial de comandos 3D*: gerar sequências aleatórias de comandos (com o `gen-test-progs.py`) e comparar a imagem com o melonDS.
5. **Áudio nunca é comparado em cena real.** Só a CPU e o vídeo. A suíte de áudio é sintética. *Estratégia E12: gravar a saída de áudio de cenas fixas dos dois lados e comparar espectro e envelope* (`analise-referencias-2026-10-18/cmp_audio.py` é o ponto de partida).
6. **Estado final entre núcleos diferentes (RNG, batalhas).** O passeio livre é caótico (A3), então não se compara estado de jogo, só roteiros determinísticos. *Estratégia E13: semear o RNG igual nos dois lados* (no mGBA e no melonDS dá para fixar o valor de `DIV` e do timer de semente), para poder comparar batalhas, e não só menus.
7. **O segundo árbitro do DS.** O DeSmuME não carrega e o melonDS libretro é da mesma linhagem do oráculo principal, então o DS tem **uma** referência só. *Estratégia E14: um segundo árbitro independente do DS* (compilar o DeSmuME de fonte, que é o outro candidato conhecido, ou o NooDS) e rodar `segundo_arbitro.py` com o roteiro de menus do DS.
8. **Verdade de hardware.** Todas as referências são emuladores. Onde duas referências concordam e o nosso motor também, o risco é as três errarem do mesmo jeito. *Estratégia E15: ROMs de teste cujo resultado esperado vem de aparelhos de verdade* (o `mooneye` já é assim para o Game Boy; no GBA, a `AGS Aging Cartridge` não é redistribuível, e as ROMs de terceiros que já rodam em `make test-roms` são de CPU e memória, não de vídeo; no DS, o `rockwrestler`, que já roda no `make test-roms`).
9. **BIOS HLE e BIOS real.** Os dois lados usam BIOS de alto nível no GBA; a diferença de tempo e de registradores de inicialização entre o HLE e a BIOS real (o `SIOCNT` de P2 é um caso) só se vê com a BIOS original. *Estratégia E16: rodar com a BIOS real nos dois lados* (se o usuário a fornecer) e comparar a inicialização.
10. **Wi-Fi, link e Pal Park.** A conexão entre janelas é testada por ensaio (`dslink_test`), não contra a referência. *Estratégia E17: tráfego de rede do DS capturado na referência e reproduzido contra o nosso `wifi_mac`* (`analise-referencias-2026-10-18/ds-wifi/` guarda o início disso).
11. **Opções de tempo.** `POKE_DS_TIMING` foi medido com a FIFO corrigida só no White; falta o corpus inteiro com ele ligado (os 5 jogos do DS, por `timing_ds` no `corpus.json`). Baixo risco, barato de rodar.
12. **3DS.** Fora de escopo (em construção).

**Pistas abertas (a investigar antes de virarem defeito):**

- **P1.** No Pearl, o nível da FIFO 3D (`GXSTAT`, bits 16 a 24) chega a 32 e 64 entradas na referência e nunca no nosso, em passeio aleatório. Pode ser estado de jogo diferente (o passeio é caótico) ou o custo por comando nosso menor que o do melonDS em alguma sequência. Ver com o fluxo de comandos (`DBG_COST` do `melon_instrumentar.py`) numa cena fixa do Pearl.
- **P2.** `SIOCNT` bit 2 e valor inicial do `SIOMULTI` no GBA (E1, pontos 1 e 2).
- **P3.** A auditoria do DS (E1) foi feita só com passeio aleatório. Repetir com um roteiro determinístico de menus do DS, como já se fez no GBA (onde isso separou o artefato A2 do que é real), para classificar as divergências do Black e do Pearl.
