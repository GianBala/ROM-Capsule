# Nintendo 3DS (X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun e Ultra Moon)

O motor do 3DS está em `systems/3ds/`. Existem: o leitor da ROM, a CPU (os dois núcleos ARM11 e o VFP), o kernel em alto nível (HLE) com IPC, os serviços (APT, FS com RomFS e saves
graváveis, CFG, HID com botões, círculo analógico e toque, GSP, DSP, CRO, FRD, Y2R), a **GPU PICA200 em software** (shaders de vértices e de geometria, rasterizador, texturas, combinador,
iluminação, névoa, testes e mistura), o **som** (DSP em alto nível, com decodificador AAC) e o frontend (janela, controles, toque, menu, turbo, volume, saves).

**Estado em 23/12/2026:** os 8 jogos são jogáveis no começo da história. Em cada um, a partir de um jogo novo, chegou-se ao mundo, venceu-se uma batalha, abriu-se o menu, salvou-se e
continuou-se do save, com imagem e som comparados ao Azahar num ponto do mundo e em tempo real no PC de teste. **A história inteira não foi percorrida.** O painel por jogo está em
[../jogos.md](../jogos.md#painel-de-status-do-3ds-23122026) e o que falta, em [nintendo-3ds-pendencias.md](nintendo-3ds-pendencias.md). As medições e investigações de outubro e novembro, com
os defeitos já corrigidos, foram para [nintendo-3ds-historico.md](nintendo-3ds-historico.md).

Este documento separa o que foi **verificado** (por teste ou por execução, com o resultado), o **derivado** da documentação pública do console
(3dbrew) e o **não verificado**.

## Decisões

| Tema | Decisão | Motivo |
| --- | --- | --- |
| Aparelho | 3DS "antigo": 2 núcleos ARM11 de 268,11 MHz, 128 MiB de FCRAM. Sem New 3DS | os 8 jogos rodam nele |
| Sistema operacional | HLE: kernel e serviços escritos em C, sem Process9 nem firmware | como os outros motores (o DS e o GBA já usam BIOS simulada) |
| ROM | só imagens **descriptografadas**: com a flag `NoCrypto` do NCCH ou, sem ela, com o conteúdo legível (há ferramentas que descriptografam e não ligam a flag; `ncch_plain` confere o ExHeader, o ExeFS e o RomFS); as criptografadas são recusadas com mensagem clara | o motor não usa nem guarda chaves; as 8 ROMs deste projeto já estão descriptografadas |
| Código de terceiros | nada do Citra é copiado: o comportamento vem da documentação pública e de medições; o Citra (nightly de 03/03/2024), o Azahar e o core libretro do Citra (`citra_libretro.dll`, de 07/06/2025, que dá para carregar num programa de teste e capturar os quadros de vídeo) são o oráculo dos testes diferenciais; nenhum deles vai para o repositório (a pasta `3ds/` é ignorada) | o Citra é GPL-2.0 e o projeto ainda não tem licença ([decisoes.md](../decisoes.md)) |
| CPU | interpretador em C, portátil (mesmo estilo dos outros motores) | decisão do projeto; um JIT não foi necessário (veja "Desempenho da CPU") |
| Telas | superior 400x240 (sem 3D estereoscópico) e inferior 320x240, com toque | o que os jogos usam |
| Conexão entre janelas | até 4 janelas (`HAS_LINK 1`): sem fio local, infravermelho, StreetPass e um servidor próprio no lugar da internet ([conexao-entre-janelas.md](../conexao-entre-janelas.md#nintendo-3ds-x-a-ultra-moon)) | feito em 25/12/2026, com decisão do usuário |

## Os jogos

Os dados vêm do ExHeader e do NCCH de cada ROM (conferidos pelo `engine_test` quando a ROM está em `games/Pokemon-<Jogo>/rom/`).

| Jogo | Pasta | Código | Memória do aplicativo | ROM | Save pedido | Serviços no ExHeader |
| --- | --- | --- | --- | --- | --- | --- |
| Pokémon X | `Pokemon-X` | CTR-P-EKJA | 64 MiB | 2 GiB | 1 MiB | 28 |
| Pokémon Y | `Pokemon-Y` | CTR-P-EK2A | 64 MiB | 2 GiB | 1 MiB | 28 |
| Pokémon Omega Ruby | `Pokemon-OmegaRuby` | CTR-P-ECRA | 64 MiB | 2 GiB | 1 MiB | 31 |
| Pokémon Alpha Sapphire | `Pokemon-AlphaSapphire` | CTR-P-ECLA | 64 MiB | 2 GiB | 1 MiB | 31 |
| Pokémon Sun | `Pokemon-Sun` | CTR-P-BNDA | 80 MiB | 4 GiB | 1.016 KiB | 33 |
| Pokémon Moon | `Pokemon-Moon` | CTR-P-BNEA | 80 MiB | 4 GiB | 1.016 KiB | 33 |
| Pokémon Ultra Sun | `Pokemon-UltraSun` | CTR-P-A2AA | 80 MiB | 4 GiB | 1.016 KiB | 33 |
| Pokémon Ultra Moon | `Pokemon-UltraMoon` | CTR-P-A2BA | 80 MiB | 4 GiB | 1.016 KiB | 33 |

X, Y, OR e AS têm o `.code` comprimido (LZ de trás para frente); os de sétima geração, não. As ROMs de 2 e 4 GiB são a imagem inteira do cartucho
(com preenchimento no fim): o uso real é de 1,8 a 3,7 GiB. Isso decide o empacotamento (veja "Empacotamento").

Cada pasta tem `game.conf` (com `SYSTEM=3ds`), `assets/<binário>-src.png` (a imagem original, quadrada, tratada como a dos outros jogos:
RGBA e, só no Omega Ruby, reduzida de 512 para 256 com LANCZOS), `assets/<binário>.png` e `icon.h` (gerados por `make GAME=<Jogo> icon`) e o
link `jogar`. Os 8 ícones passam no `icon-check` (contraste de 12 L* em 95% do contorno, sobre os 4 fundos e os 4 tamanhos).

## O que existe

| Arquivos (`systems/3ds/src/`) | Linhas | O que fazem |
| --- | --- | --- |
| `n3ds.h` | 389 | a struct única `N3DS`, a API e as constantes |
| `arm11.c`, `arm11_fast.inc` | 1307 | CPU: o interpretador simples (ARM, Thumb, ARMv6, CP15 mínimo) e o executor rápido do conjunto ARM, com as páginas de código pré-decodificadas |
| `vfp.c` | 326 | VFPv2: simples e dupla precisão, modo vetorial, conversões, transferências, arredondamento, "flush to zero" e NaN padrão |
| `mem.c`, `memfast.h` | 251 | tabelas de páginas de 4 KiB (leitura e escrita separadas), o FCRAM, a alocação de páginas |
| `kernel.c` | 656 | objetos e handles, agendador de dois núcleos, sincronização, memória do processo e as SVC |
| `services.c`, `fs_save.c`, `romfs_build.c`, `y2r.c` | 1821 | os serviços do sistema, os arquivos de save, os títulos de sistema sintéticos e a conversão YUV |
| `ro.c` | 390 | módulos CRO: carga, símbolos e relocações |
| `loader.c` | 301 | NCSD/NCCH, ExHeader, ExeFS, descompressão do `.code`, RomFS, leitura por deslocamento e tamanho |
| `gpu.c`, `pica.c`, `pica.h` | 1435 | comandos GX, registradores do PICA200, montagem dos triângulos, cache de texturas e a fila de desenho |
| `pica_sh.c`, `pica_sh.h`, `pica_sh8.inc` | 411 | os shaders de vértice e de geometria, de um em um e de oito em oito |
| `pica_rast.c`, `pica_rast.h`, `pica_rast.inc`, `pica_rast_avx2.c`, `pica_light.c` | 1008 | o rasterizador de oito pixels (SSE2 e AVX2), as texturas, a luz e a mistura |
| `dsp.c`, `aac.c`, `aac.h`, `aac_tab.h` | 1168 | o DSP em alto nível e o decodificador AAC-LC |
| `sys.c`, `script.c`, `main.c`, `machine.h` | 1343 | montagem do processo, laço do quadro, roteiros de teste, janela e linha de comando |

Mapa de memória do processo: código em `0x00100000`; heap em `0x08000000`; pilha termina em `0x10000000`; memória linear (FCRAM) em
`0x14000000`; VRAM em `0x1F000000`; página de configuração `0x1FF80000`, página compartilhada `0x1FF81000` e TLS `0x1FF82000` (derivado da documentação).

### CPU

O conjunto ARM roda no **executor rápido** (`arm11_fast.inc`). Cada página de código tem uma cópia decodificada, com uma entrada de 8 bytes por instrução (o tratador especializado e a palavra), feita
na primeira execução; o PC, o orçamento de ciclos e o `cpsr` andam em registradores do host, de um tratador para o outro, por chamadas de cauda. O que um tratador não resolve (operando PC, acesso que falha ou
cruza a página, SVC, instrução rara) vai para `arm_step`, o **interpretador simples**, que também roda o Thumb e é a referência dos testes. Uma página com código decodificado sai da tabela de escrita rápida:
a escrita nela passa por `mem.c`, que apaga as entradas atingidas (os CROs são mapeados com escrita, e as relocações chegam depois). A chamada de cauda vem do atributo `musttail` ou, nos compiladores que não
o têm, de `-foptimize-sibling-calls` (o `system.mk` passa a opção); sem garantia, ou com sanitizador, os tratadores devolvem o controle a um laço, com o mesmo resultado.

Os dois dão o mesmo resultado, ciclo a ciclo: o `engine_test` sorteia 300.000 sequências de instruções por rodada e compara registradores, flags, VFP, ciclos, falhas e memória, com código que se altera
enquanto roda (oito sementes conferidas em 23/12/2026). Ficam de fora só as formas que a arquitetura deixa imprevisíveis.

Verificado: 342 programas (ARM, Thumb, ARMv6, VFP e kernel) com as respostas calculadas por um modelo independente em Python
(`scripts/gen-test-progs.py`): flags de soma e subtração, os 14 códigos de condição em 8 pares de operandos, todos os deslocamentos
(incluindo 32 e mais, `RRX` e o carry), multiplicações, `SMLAxy` e variantes com o `Q`, `SMUAD` a `SMMLS`, saturação, os 108 casos de SIMD
(`S`, `Q`, `SH`, `U`, `UQ`, `UH` sobre `ADD16`, `ASX`, `SAX`, `SUB16`, `ADD8`, `SUB8`, com os bits GE), `SEL`, `USAD8`, extensão com rotação,
`REV*`, `CLZ`, carga e gravação desalinhadas, `LDM/STM` nos 4 modos, `LDRD/STRD`, `SWP`, os exclusivos, interworking ARM/Thumb, os formatos do
Thumb e o VFP (aritmética, FMA, conversões com os 4 arredondamentos, saturação, NaN, vetor com passo).

Aproximações e lacunas (não escondidas): **um ciclo por instrução**, com pequenos acréscimos para multiplicação, carga e `LDM/STM` (não há
tabela pública exata); só o modo de usuário (o kernel é HLE), então `SRS`, `RFE` e `CPS` não existem e uma falha de memória para o processo;
os bits de exceção acumulados do FPSCR (`IOC`, `DZC`...) **não são mantidos**; o monitor exclusivo é por núcleo e uma gravação comum de outro
núcleo não o limpa; o acesso desalinhado de `LDR/STR/LDRH/STRH` age como no ARMv6 com o bit `U` ligado (palavra desalinhada sem rotação,
derivado do 3DS), mas `LDM/STM`, `LDRD` e `LDREX` desalinhados não têm tratamento especial.

### Kernel e IPC

SVC implementadas (números e registradores da documentação pública; **os usados pelos jogos conferem**: nas 8 ROMs as chamadas do arranque são
`ControlMemory` 0x01, `CreateThread` 0x08, `CreateMutex` 0x13, `CreateEvent` 0x17, `CreateAddressArbiter` 0x21, `ArbitrateAddress` 0x22,
`CloseHandle` 0x23, `WaitSynchronization1/N` 0x24/0x25, `DuplicateHandle` 0x27, `GetSystemTick` 0x28, `ConnectToPort` 0x2D, `SendSyncRequest`
0x32, `GetResourceLimit` 0x38 e `GetResourceLimitCurrentValues` 0x3A, e nenhuma delas caiu em "não implementada"): memória (`ControlMemory`
com as operações FREE/COMMIT/MAP/UNMAP/PROTECT e a região linear, `QueryMemory`), threads (criar, sair, dormir, prioridade, núcleo),
sincronização (mutex, semáforo, evento, timer, árbitro de endereço e as esperas por um e por vários objetos, com tempo limite), `SendSyncRequest`
e `ConnectToPort`, `Break`, `OutputDebugString` e algumas de informação. As demais devolvem o erro "não implementado" (`0xD900182F`) e ficam
registradas em `n->svc_calls`.

Os códigos de resultado (`0x09401BFE` de tempo esgotado, `0xD8E007F7` de handle inválido, `0xD8E06406` de serviço não encontrado...) são da
documentação pública e **não foram conferidos** contra o Citra; só importam quando um jogo os testar.

Verificado (programas de guest com SVC): criar thread e esperar por ela, evento que acorda um esperador, tempo limite (`0x09401BFE`) e handle
inválido na espera, semáforo com liberação por outra thread, mutex com troca de dono, árbitro de endereço (esperar e acordar), `SleepThread` e
timer com a duração certa (10 ms e 5 ms em ticks do ARM11, com tolerância de uma fatia), `ControlMemory` (comprometer, escrever, sobreposição
recusada, liberar, região linear), IPC com `srv:` (`RegisterClient`, `GetServiceHandle` de um serviço que existe e de um que não existe, com
o cabeçalho da resposta) e uma SVC desconhecida.

O agendador roda cada núcleo por fatias de 4.000 ciclos; a prioridade vence e **não há rodízio entre prioridades iguais** (a thread que continua pronta só cede a uma de prioridade melhor, ou quando espera, dorme zero ou sai; a que acorda vai para o fim da fila da sua prioridade, como no Azahar); sem nada para rodar o tempo salta
para o próximo despertar. Uma thread melhor do mesmo núcleo que acorda (ou é criada) dentro de uma chamada de sistema **assume na hora**, no meio da fatia, e a interrompida continua depois com os ciclos que restarem, como no console (27/12/2026; antes a troca esperava o fim da fatia, e o Ultra Moon podia parar ao concluir uma troca).
Duas threads de núcleos diferentes rodam "ao mesmo tempo" só no sentido de que cada fatia avança o relógio uma vez.

### O leitor da ROM

Verificado nas **8 ROMs reais**: o `.code` descomprimido tem exatamente o tamanho dos segmentos do ExHeader (as quatro comprimidas e as quatro
sem compressão), começa por um `bl`, e 73 a 74% dos alvos de `bl` caem em início de função ARM típico (nas sem compressão são 71%; num
descompressor errado são menos de 5%, e foi assim que se achou um erro de rodapé no primeiro rascunho); o RomFS tem de 653 a 747 arquivos e de
1,8 a 3,7 GiB; a lista de serviços do ExHeader (28 a 33) sai correta. Com um contêiner sintético completo (NCSD, NCCH, ExHeader, ExeFS, RomFS):
todos os campos, `lookup` de arquivos e pastas, nomes que só começam iguais, leitura além do fim, e carregar e **rodar** o programa do ExeFS. Recusas:
imagem descriptografada sem a flag `NoCrypto`, imagem com o ExHeader, o ExeFS ou o RomFS criptografado (mensagem clara), formato desconhecido, arquivo inexistente ou menor que o cabeçalho, `.code` comprimido corrompido e
ROM dentro de outro arquivo (deslocamento e tamanho, o que o `.exe` do Windows usa).

### Desempenho da CPU

O caso `bench_loop` do `engine_test` (carga, soma, ou exclusivo, gravação, subtração com flags e desvio), num Ryzen 7 5800X3D com `-O2`. Um núcleo do 3DS faz 268 milhões de ciclos por segundo.

| Versão | Milhões de ciclos por segundo |
| --- | --- |
| rodada 1 (28/10/2026): `switch` de decodificação | 190 a 210 |
| rodada 2 (29/10/2026): tabela de 4.096 entradas | 320 a 340 |
| executor rápido (23/12/2026) | **910 a 955** |

Na tela de título do X, em que a CPU do jogo decodifica vídeo, o quadro caiu de 19,1 para 10,7 ms. Um JIT não foi necessário.

### Tempo por quadro

Medido em 23/12/2026 num Ryzen 7 5800X3D, com 8 threads de desenho, sem janela: 2.000 quadros a partir de um save, dentro do mundo. Tempo real pede menos de 16,7 ms por quadro **em média**; os jogos
alternam quadros leves e pesados (o mundo anda a 30 desenhos por segundo), por isso o percentil 95 passa disso sem que a imagem engasgue.

| Jogo | média (ms) | mediana | p95 | p99 | quadros por segundo |
| --- | --- | --- | --- | --- | --- |
| X | 8,6 | 4,2 | 16,5 | 17,3 | 116 |
| Y | 7,4 | 4,2 | 13,6 | 14,3 | 135 |
| Omega Ruby | 5,5 | 2,9 | 12,1 | 15,1 | 182 |
| Alpha Sapphire | 5,1 | 2,8 | 10,6 | 17,1 | 196 |
| Sun | 7,2 | 2,4 | 15,7 | 17,1 | 139 |
| Moon | 7,3 | 2,7 | 15,6 | 17,0 | 136 |
| Ultra Sun | 10,5 | 4,8 | 23,1 | 24,9 | 95 |
| Ultra Moon | 10,5 | 4,7 | 23,2 | 25,3 | 95 |

- O desenho leva de 60 a 72% do tempo, e a CPU do jogo, de 28 a 40%. Outros pontos: título do X, 10,7 ms por quadro; uma batalha do X, 95 quadros por segundo; a cena antes da batalha do Hau, no Sun, 83.
- **Na janela, em tempo real:** X, Sun e Ultra Sun ficam em 59,9 a 60,0 quadros por segundo no título e no mundo, com folga de 1,6 vez (Ultra Sun) a 2,3 vezes (Sun). Som sem interrupção, com uma exceção: uma falha
  curta em 35 s no Ultra Sun, durante um carregamento.
- **Os piores quadros são carregamentos**, isolados: 42 ms no primeiro desenho do mundo do Ultra Sun, 21 ms no Sun e no X, 18 ms no Omega Ruby (24/12/2026). Eram 63 ms no Ultra Sun e 28 ms no Sun. O que mudou: os nomes que
  um módulo exporta são procurados por um índice (`ro.c`; percorrer a tabela a cada nome tomava 22 ms de um quadro do Ultra Sun); as texturas grandes são decodificadas em paralelo, com um laço por formato (`pica.c`); e as contas
  simples da VFP têm um caminho direto (`vfpfast.h`), que entrega subnormais, NaN e outros arredondamentos ao geral. As imagens e o som são idênticos aos de antes.
- **A cena mais pesada conhecida é a escolha do Pokémon inicial** (Alpha Sapphire): três modelos grandes, quadro sim, quadro não. Duas mudanças de 24/12/2026 pesam nela. O shader de vértices faz 8 vértices de cada vez também
  quando eles tomam lados diferentes de um desvio (`pica_sh8.inc`, com uma máscara por vértice; antes o grupo voltava a um por vez). E as instruções de ponto flutuante têm tratadores próprios no executor rápido
  (`arm11_fast.inc`, `vfp_pick`). Na janela, com a imagem em 12x, a cena foi de 47 a 49 para 59 a 60 quadros por segundo e, no trecho de 3.400 quadros, as faltas de som foram de 114 para nenhuma.
- **Os vértices de uma cena de uma vez** (30/12/2026, relato de quedas no portão da primeira cidade e na escolha do inicial do Y, num notebook com Linux). O quadro com cena tem de 100 a 300 desenhos de poucos vértices,
  feitos um a um: quase tudo numa thread, com as outras acordando a cada um. Agora o desenho só guarda o que os seus vértices usam (`VtxDraw`, em `pica.c`), e `vtx_run` faz os da fila inteira em paralelo. Os programas de
  shader decodificados ficam guardados (`ShProg`, em `pica_sh.c`: os jogos trocam entre os mesmos dezenas de vezes por cena), e o laço paralelo distribui o trabalho sem trava, com as threads acordadas por mais 60
  microssegundos (`pool_for`, em `main.c`). Os vértices da tela do inicial foram de 4,4 para 1,4 ms por quadro no Ryzen e de 4,2 para 1,5 num notebook com Linux. Tela, memória de vídeo e memória principal são
  idênticas às da versão anterior em 3.500 quadros, e idênticas entre o Linux e o Windows.
- **Com menos threads de desenho** (o mesmo processador): com 4, o X faz 93 quadros por segundo no mundo e o Ultra Sun, 80; com **2, eles caem para 56 e 54, abaixo do tempo real**. O 3DS pede um processador de quatro
  núcleos ou mais.
- **No Linux** (WSL, o motor que vai no launcher, compilado com o GCC 9): X 99 e Ultra Sun 81 quadros por segundo.
- **Não medido:** outros computadores.

`--tempos` repete a medição (média, percentis, a parte da CPU e da GPU e os quadros mais lentos). O histórico das versões anteriores está em [nintendo-3ds-historico.md](nintendo-3ds-historico.md).

### Serviços

Resultados de comando e formatos da documentação pública (3dbrew), conferidos na prática: **o que cada jogo pede e o que faz com a resposta
aparece no traço** (`--trace`), e foi assim que se achou cada passo abaixo. Verificado pelo `engine_test` e pelas mutações.

| Serviço | O que responde | Estado |
| --- | --- | --- |
| `srv:` | `RegisterClient`, `EnableNotification` (semáforo), `GetServiceHandle` (nome de até 8 caracteres, exato), `Subscribe`, `ReceiveNotification` (nenhuma) | os jogos conectam em 5 a 8 serviços |
| `APT:U/A/S` | `GetLockHandle`, `Initialize` (dois eventos), `Enable` (dispara o evento de retomada e prepara o sinal de "acordar"), `GlanceParameter`/`ReceiveParameter` (remetente HOME, sinal 1), `InquireNotification`, **`GetSharedFont`** (bloco de 0x332000 bytes em `0x18000000`) | os jogos passam do APT |
| `fs:USER` | `OpenFileDirectly`, `OpenArchive`, `OpenFile`, `CloseArchive`, criar, renomear e apagar arquivos e pastas, `OpenDirectory`, formatar e consultar os archives de save, `IsSdmcDetected/IsSdmcWritable` (**há cartão**: os jogos de 7ª geração dão erro fatal sem ele); archive 3 (RomFS: caminho binário = o RomFS inteiro **sem os níveis de hash**; caminho ASCII = um arquivo da árvore) e `0x2345678A` (NCCH próprio: RomFS e arquivos do ExeFS). **A leitura leva tempo:** quem pediu espera 0,6 ms mais 95 ns por byte (`read_takes_time`), porque os jogos contam com ele para liberar memória | RomFS só leitura; `SaveData`, `ExtSaveData`, `SystemSaveData` e `SDMC` graváveis (`fs_save.c`: uma árvore em memória gravada num arquivo só) |
| sessão de arquivo e de pasta | `Read`, `Write`, `GetSize`, `SetSize`, `Flush`, `Close` e `OpenLinkFile`; a leitura de pasta devolve entradas de 0x228 bytes (nome em UTF-16, nome curto, atributos em +0x21C, tamanho em +0x220) | testados pelo IPC, com a ordem de palavras da documentação pública |
| `cfg:u` | blocos de configuração (idioma = inglês, os desconhecidos vêm zerados, até 0x1000 bytes; o jogo pede um de 0x800), região dos EUA, modelo comum | valores fixos de um console americano |
| `hid:USER` | `GetIPCHandles` (memória compartilhada de 4 KiB e 5 eventos); a cada quadro o índice da entrada mais recente do pad avança (8 entradas) e os eventos de pad e de toque disparam | botões, círculo e toque vêm do frontend |
| `gsp::Gpu` | `RegisterInterruptRelayQueue` (memória compartilhada e o evento de interrupção); `TriggerCmdReqQueue` consome a fila de comandos GX (15 comandos de 0x20 bytes em `+0x800`); a fila de interrupções (0x34 entradas a partir de `+0xC`) recebe PSC0/PSC1/PPF/P3D/DMA **40.000 ciclos (~150 us) depois** dos comandos executados e VBlank0/1 de cada quadro | a GPU de verdade é assíncrona: entregar na hora fazia o tratador de prioridade alta rodar antes do jogo montar as próprias estruturas, e entregar só no VBlank (como era até 29/10/2026) fazia cada etapa do desenho custar um quadro e o jogo rodar a metade da velocidade (15 quadros lógicos por segundo contra 30 no Azahar) |
| `dsp::DSP` | `LoadComponent` (diz que carregou, sem ler o firmware), `RegisterInterruptEvents`, `GetSemaphoreEventHandle`, pipe 2 (o comando de inicialização devolve a contagem 15 e os 15 endereços das estruturas na RAM do DSP, **medidos no traço do Citra**), `ConvertProcessAddressFromDspDram`; a cada quadro o evento do pipe 2 dispara | o som está em "Som", abaixo |
| `gsp::Gpu` (telas) | no VBlank, a atualização de framebuffer das duas telas (`+0x200` superior, `+0x240` inferior: flag "sujo" e duas entradas de 0x1C bytes) é aplicada: a flag é limpa e o endereço, o passo e o formato ficam em `n->fb[tela]` | o frontend desenha a partir daí |
| `ldr:ro` | `Initialize` (o módulo estático, CRS), `LoadCRO` (cmd 4 e 9: copia o arquivo para uma imagem na memória do anfitrião (fora do FCRAM da aplicação, como no console, que mapeia o módulo no lugar) e a mapeia no endereço do módulo, converte os deslocamentos das tabelas em endereços, entrega o segmento de dados e o bss ao buffer do jogo, resolve os símbolos nos dois sentidos e aplica as relocações internas), `LinkCRO`, `UnloadCRO`; relocações ABS32, REL32, desvio ARM, PREL31 e BL do Thumb | LoadCRR e a verificação de assinatura só respondem sucesso; o tamanho "corrigido" devolvido é o do módulo inteiro (o Citra devolve um menor quando o jogo pede); o formato do CRO0 foi conferido num CRO real do Sun (as tabelas e os tamanhos fecham) |
| `frd:u` | identidade própria por jogo e perfil, código de amigo e a lista de amigos: as janelas do mesmo ponto de encontro viram amigas quando se veem, e a lista fica com o save; o registro que X, Y, Omega Ruby e Alpha Sapphire oferecem ao sair da sala de batalha (cartão de apresentação, `0x33` a `0x35`) | `frd.c` |
| `nwm::UDS` | a rede local: anunciar, procurar, entrar, sair, expulsar, enviar e receber; até 4 janelas | `uds.c` e `common/src/air.c` |
| `ir:USER` | o infravermelho (IrNOP) da geração 6 | `ir.c` |
| `cecd:u` | as caixas do StreetPass, guardadas com o save e trocadas entre janelas abertas | `cecd.c` |
| `cam:u` | uma câmera de 640x480 que vê a imagem dada pelo jogador; sem ela, um cinza liso | `cam.c` e `picture.c` |
| `ac:u`, `soc:U`, `http:C`, `boss:U` | o modo "Internet" dos jogos, atendido dentro do programa, sem usar a rede do computador; sem conexão ligada, a resposta é a de um console com a rede desligada | `ac.c`, `soc.c`, `nex.c`, `nexgame.c`, `nexp2p.c`, `http.c`, `boss.c`, `gts.c`, `video.c` |
| miniaplicativos do sistema | o aviso de erro aparece por cima do jogo e fecha com A, B, START ou um toque; os outros respondem como se o jogador desistisse; "sair e abrir de novo" religa o aparelho | `applet.c` |
| `ptm:u` | tampa aberta, bateria cheia, sem carregador, pedômetro desligado, **histórico de passos zerado** (o buffer de 24 horas era deixado com o lixo da pilha do jogo) e contagem total zero | o resto responde sucesso, sem dados |
| os demais (`ndm:u`, `act:u`, `mic:u`, `nfc:u`, `news:u`, `dlp:*`...) | sucesso, sem dados; cada chamada é contada | o `--headless` lista no fim o que o jogo pediu e o motor não tem |

**A fonte compartilhada do sistema não vem nas ROMs** (é parte do firmware do console): o bloco leva uma fonte montada em código (`build_min_bcfnt`), com as
**medidas** da fonte do console (entrelinha e altura 30, largura 25, ascendente 25, célula de 24x30, linha de base 25) e as folhas de letras em branco. As medidas importam: o X e o Y juntam a fonte deles
(altura 28) com a do sistema, e a altura do par (a maior das duas) entra na escala do texto; com a fonte antiga, sem essas medidas, o texto saía 7% mais alto que no Azahar (corrigido em 23/12/2026).
**Limite:** um caractere que só exista na fonte do sistema sai em branco.

## GPU, som e frontend

**GPU.** `pica.c` lê a lista de comandos do PICA200 (cabeçalho de 32 bits, máscara de bytes, escrita consecutiva), carrega os atributos, monta e recorta os triângulos; `pica_sh.c` é o interpretador
dos shaders (vértices e geometria); `pica_light.c` prepara a iluminação; `pica_rast.inc` rasteriza; `gpu.c` tem MemoryFill, DisplayTransfer, TextureCopy e RequestDma. O que está feito:

- **Texturas:** os 11 formatos mais ETC1 e ETC1A4, os 4 modos de borda, filtro linear, mipmaps com bias, cubo, projeção, mapa de sombras e a textura procedural (unidade 3). Cada imagem é decodificada
  uma vez e fica guardada; o cache confere se o jogo trocou o conteúdo.
- **Triângulos:** os vértices são arredondados a 1/1024 de pixel (`SUBPX`, em `pica_rast.h`), o máximo que cabe na conta de 32 bits. Com 1/16, malhas com um vértice no meio da aresta da outra mostravam pontos do
  fundo nas emendas (o chão das batalhas do Sun). A precisão do console não é conhecida.
- **Fragmento:** o combinador de 6 estágios, a iluminação (direcional e posicional, tabelas D0, D1, Fresnel, reflexão, spot e atenuação, mapa de normais e de tangentes, sombra), a névoa, os testes de alfa,
  estêncil e profundidade (Z e W), a mistura, a operação lógica e a escrita em mapa de sombras.
- **Shader de geometria:** unidade própria, `SETEMIT`/`EMIT`, nos três modos: **ponto** (o que o X, o Y, o Omega Ruby e o Alpha Sapphire usam), primitiva variável e primitiva fixa. Os dois últimos seguem a
  documentação e têm teste, mas nenhum jogo os usou, então não foram vistos numa cena de verdade.

**Como ela chega ao tempo real.** Os desenhos entram numa fila e são rasterizados em faixas de 16 linhas pelo pool de threads que o frontend injeta (`n->parallel_for`), enquanto a CPU do jogo segue; qualquer
leitura do alvo espera a fila. O rasterizador e o shader de vértices trabalham em **8 pixels ou 8 vértices por vez** com os vetores do GCC, e o mesmo código é compilado duas vezes, para SSE2 (`pica_rast.c`) e
para AVX2 (`pica_rast_avx2.c`), escolhido ao abrir; `PN_SIMD=0` força o SSE2. Se um desvio do shader separa os 8 vértices, o grupo volta ao interpretador de um em um. **Os resultados são os mesmos bits** nos
dois conjuntos de instruções, com qualquer número de threads, e o `engine_test` confere os 8 vértices contra o interpretador em 3.000 programas aleatórios.

**Cobertura de testes (23/12/2026, `systems/3ds/scripts/cobertura.sh`, em Linux, sem ROM de jogo e sem o `main.c`, que depende do SDL):**

| arquivo | linhas | ramos |
| --- | --- | --- |
| `arm11.c` | 99,2% de 665 | 59,6% de 11.063 |
| `arm11_fast.inc` | 100% de 615 | 91,8% de 6.262 |
| `vfp.c` | 97,9% de 233 | 93,9% de 329 |
| `mem.c` | 82,5% de 143 | 64,6% de 164 |
| `kernel.c` | 96,8% de 496 | 90,9% de 636 |
| `services.c` | 97,4% de 816 | 95,9% de 635 |
| `fs_save.c` | 98,6% de 291 | 98,8% de 345 |
| `romfs_build.c` | 93,9% de 99 | 87,5% de 64 |
| `y2r.c` | 100% de 100 | 90,3% de 145 |
| `ro.c` | 89,9% de 258 | 85,3% de 299 |
| `loader.c` | 96,8% de 221 | 99,1% de 226 |
| `sys.c` | 100% de 114 | 100% de 86 |
| `gpu.c` | 100% de 127 | 92,4% de 210 |
| `pica.c` | 93,0% de 855 | 89,7% de 1.170 |
| `pica_light.c` | 100% de 68 | 100% de 57 |
| `pica_sh.c` | 100% de 140 | 87,5% de 769 |
| `pica_sh8.inc` | 100% de 128 | 87,6% de 1.553 |
| `pica_rast.inc` | 92,6% de 515 | 64,9% de 1.601 |
| `dsp.c` | 94,1% de 304 | 90,6% de 404 |
| `aac.c` | 96,4% de 308 | 93,3% de 417 |
| `script.c` | 98,6% de 290 | 98,6% de 415 |

O que sobra em `mem.c` e `ro.c` é diagnóstico (a vigia de endereços `PN_WATCH` e as mensagens do `--trace`). `pica_rast.inc` e `pica_sh8.inc` são compilados duas vezes, e a tabela mostra a versão que o teste
escolheu (AVX2); a de SSE2 é conferida rodando o `engine_test` com `PN_SIMD=0`. Linha executada **não** quer dizer verificada: o que garante o resultado são as asserções e as mutações.

**Arredondamento da GPU (23/12/2026):** o combinador, a mistura, a luz e a névoa **arredondam para o valor de 8 bits mais próximo**. Antes truncavam, e a geração 7, que mistura muitas camadas, saía cerca de
2 níveis mais escura que no Azahar. Com a mudança, as telas de baixo do Sun, do Ultra Sun e do Ultra Moon ficaram idênticas às do Azahar nas cenas comparadas. **Base:** os renderizadores de hardware do Azahar
arredondam cada estágio e o de software trunca; os dois não concordam, e nada aqui foi medido num console. Vale o comportamento dos de hardware, que são os que comparamos. A conversão para alvos de 5, 6 e 4
bits continua truncando.

**Som (`dsp.c`, `aac.c`)**: o DSP em alto nível roda a cada 160 amostras (32.728 Hz): 24 fontes, PCM8, PCM16, ADPCM e **AAC-LC** (só o X e o Y usam, nas músicas), fila de buffers (até 32), laço, ganhos,
as três interpolações (nenhuma, linear e a polifásica, com as tabelas do firmware), **filtros por fonte** (o simples, de um polo, em Q15, e o biquad em Q14) e volume mestre. O decodificador AAC é próprio, escrito
da especificação. **Sem** reverb, atraso, compressor nem surround: `PN_DSPSTAT=1` conta quem os pede, e nas introduções (6.000 quadros de cada jogo) nenhuma fonte ativa teve ganho nos barramentos auxiliares.
Como o motor conversa com o jogo, por ordem de descoberta:
(1) **os campos de 32 bits das estruturas compartilhadas** (endereço e tamanho dos buffers, posição de reprodução) têm as **duas metades de 16 bits trocadas** no hardware ("u32_dsp": o
endereço `0x235398A0` aparece como `0x98A02353`); o motor os lia como inteiros comuns, então os endereços dos jogos saíam inválidos e **os buffers de som reais eram descartados** (os testes
sintéticos escreviam no mesmo formato que liam e passavam); (2) o **estado de buffer** segue o do Azahar: o `current_buffer_id` é o buffer que toca, o `last_buffer_id` vale 0 enquanto a fila anda e
passa a ser o do último terminado quando ela esvazia (e o buffer atual volta a 0), o aviso de mudança só sobe no primeiro início de um buffer **da fila** (nem o embutido nem a repetição de um laço)
e ao esvaziar a fila, e a posição informada é a **dentro do buffer atual**; (3) o **pipe binário (canal 3)** responde ao pedido de 0x20 bytes do decodificador AAC (que as músicas do X e do Y usam): a decodificação devolve as 1.024 amostras de cada canal nos dois endereços que o
jogo passou; um codec desconhecido responde erro; (4) o **ciclo das duas regiões** da memória compartilhada: o DSP lê a região de contador maior (a que o jogo publicou), escreve a
saída na outra e **processa todas as fontes a cada tick**, tenha o jogo publicado região nova ou não, e **não escreve o contador de quadros** (quem o incrementa é o jogo, ao gravar a configuração
do quadro seguinte na região que o DSP acabou de preencher). O motor fazia o contrário (escrevia contador + 1 e, nos ticks sem região nova, devolvia silêncio sem avançar as fontes), então o jogo
só publicava a cada dois ticks e perdia os avisos de troca de buffer. Na janela o som vai ao dispositivo SDL com volume, reamostrador no
turbo e sincronia pelo áudio; no modo `--headless`, `--wav arquivo.wav` grava o som.

**Frontend (`main.c`; a posição das telas, o filtro e o ritmo vêm do código comum: `layout.c`, `view.c` e `pace.c`)**: janela com as duas telas (empilhadas 400x480, lado a lado 720x240 ou tela grande 560x240, com troca das telas e o toque na tela de baixo onde ela estiver), menu comum, turbo, mouse como toque, o
analógico esquerdo como círculo analógico (as teclas I/K/J/L inclinam o círculo por inteiro), controles, saves e `--headless` com `--press`,
`--touch`, `--shot`, `--hires`, `--restart`, `--wav`, `--perfil`, `--clock`, `--lang` (o idioma do console, só na sessão: `ja en fr de it es zh ko nl pt ru tw`; o padrão é o inglês; **a região do console acompanha o idioma**: `ja` Japão, `ko` Coreia, `zh` China, `tw` Taiwan, `de it nl ru` Europa e o resto as Américas, porque o Sun ignora o japonês, o coreano e os chineses numa região americana) e `--trace`.

**Alta resolução (`hires_gl.c`, 23/12/2026).** O 3DS desenha 400x240; ampliada, a imagem mostra degraus que nenhum filtro tira, porque o detalhe não está nela. Os emuladores resolvem desenhando a cena
numa resolução maior na placa de vídeo, e aqui é igual, com código próprio. **O motor continua o mesmo:** a GPU em software desenha na memória do jogo como sempre, e é essa imagem que o jogo lê e que os testes comparam.
A alta resolução é um espelho só para a janela: o motor avisa (`HrOps`, em `n3ds.h`) cada fila de triângulos, preenchimento, transferência e cópia, e o espelho repete tudo em OpenGL 3.3, numa janela escondida, com
os alvos N vezes maiores.

- **Confere com a memória:** cada imagem em alta guarda o resumo (hash) da memória que representa. Se o jogo escreveu ali por outro caminho, o par é refeito a partir da memória, em 1x, em vez de mostrar algo velho.
- **O contorno dos personagens** sai de uma leitura da profundidade e do estêncil como se fossem uma imagem RGBA8; o espelho faz a mesma conversão na placa (`depth_image`). A tela do
  inicial do X e do Y pede essa leitura 14 a 16 vezes por cena, e cada bit do estêncil era uma passada de tela cheia: mais de cem por imagem, 48 ms numa Intel integrada em 3x. Com a `ARB_stencil_texturing` são duas
  passadas, com o mesmo resultado; sem ela, o caminho antigo.
- **A leitura não segura o jogo:** a imagem é pedida quando o jogo termina a tela, antes de exibi-la, e já chegou quando a janela a quer. Se em 5 ms
  ela não chegou, a janela repete a anterior (no máximo duas vezes seguidas), em vez de parar o jogo e o som.
- **Um programa por configuração:** o shader que interpreta os registradores a cada pixel serve para tudo, mas custava de 13 a 16 ms por quadro em 6x com as bordas suavizadas. Agora cada combinação de
  registradores ganha um programa próprio, com as constantes já resolvidas, compilado em outra thread (`spec_thread`, com um contexto OpenGL compartilhado); enquanto ele não fica pronto, o geral desenha, e a
  imagem é a mesma. Uma cena usa de 21 a 28 programas, de uns 30 ms cada na primeira vez; depois o cache do
  driver, que é por executável, os devolve em menos de 1 ms. Enquanto faltam programas e a placa se atrasa (a espera passa de 4 ms, ou a imagem
  já se repetiu duas vezes), o desenho cai para 4x, por cerca de um segundo.
- **Trocar de escala não para o jogo** (24/12/2026): as imagens das duas escalas ficam prontas na placa. Antes elas eram refeitas a cada troca, e a cena da escolha do Pokémon inicial, que pede programas novos, parava até 174 ms
  à espera da placa. A espera da janela também respeita a hora do quadro (`pace_left`): se a imagem nova não chega a tempo, a anterior fica mais um quadro, e o jogo e o som seguem.
- **Armadilhas da thread de compilação** (medidas num driver da NVIDIA): `glFinish` nela segura o driver até a placa acabar o trabalho do jogo, e o jogo para junto (por isso a marca `glFenceSync`); compilar durante
  o envio das texturas também (os pedidos só saem no fim do desenho); e a `KHR_parallel_shader_compile`, no contexto do jogo, é pior: qualquer escrita de vértices espera a compilação, até 500 ms.
- **As cópias de memória também são espelhadas** (27/12/2026, relato do usuário no Alpha Sapphire): ao passar por uma porta, entrar numa batalha ou abrir o menu, o X, o Y, o Omega Ruby e o Alpha Sapphire guardam a cena pronta
  (`TextureCopy`, 512 KiB, da VRAM para a memória linear) e a devolvem a cada quadro (`RequestDma`) para escurecê-la. O espelho não ouvia essas cópias: via a memória mudar e recarregava a cena na resolução do aparelho, sem
  as bordas suavizadas, por 20 a 34 quadros. Agora `HrOps.copy` leva junto a imagem em alta (`copy`, em `hires_gl.c`). Só as cópias sem intervalo e contínuas no host são avisadas, que são as que os jogos fazem. Com o quadro
  extra, a cena guardada é a mesma nos dois conjuntos: ela está parada, e a do meio do caminho tremeria. O Ultra Sun e o Ultra Moon
  copiam a cena dentro da própria VRAM (`TextureCopy`, a cada quadro) para o borrão da entrada de uma batalha selvagem, e perdiam o detalhe ali do mesmo jeito.
- **Se a máquina não dá conta,** a resolução automática desce: o limitador (`common/src/reslimit.h`, o mesmo do DS) olha a espera pela imagem **e** o que sobra do quadro. Um excesso grande vai direto para a
  resolução que cabe, em cerca de 20 quadros (4, se o quadro já passa do tempo); um pequeno desce um degrau depois de 50. Depois de dez segundos com folga ele tenta subir um degrau, e espera o dobro se não der certo. No turbo ele não age.
- **Uma cena nova não para o jogo.** O primeiro uso do programa geral pode prender a placa por até 200 ms. Enquanto há programas por compilar a janela repete a imagem por até 20 quadros, e o jogo e o som seguem; fora
  disso são 2, e depois a placa é esperada. O atraso que começou numa cena nova conserva os 20 até a imagem chegar, mesmo que os programas fiquem prontos antes. A regra fica em `hires.h`.
- **O custo da cena nova é previsto** (30/12/2026, `gpuload.h`). O programa geral custa por pixel de 10 a 30 vezes o próprio: 20 ns contra 0,7 numa Intel integrada, 0,8 contra 0,05 numa RTX 4060. Na Intel, uma cena nova em 4x
  chegava a 400 ms por imagem; a fila da placa enchia, e o driver segurava o jogo no envio, por até 2,2 segundos na primeira entrada na vila. Agora a placa mede cada fila (`GL_TIME_ELAPSED`), e o motor
  sabe o custo antes de mandar: a cena nova sai na maior escala que cabe (4x, 3x ou 2x) e, se nem 2x cabe, com a imagem do aparelho, que já existe, por cerca de um segundo. Os programas que cobrem mais da tela são compilados primeiro.
  Depois, a mesma medida segura a resolução automática quando a placa passa de 85% do tempo ocupada, antes de o atraso aparecer. Numa placa rápida nada disso atua.
- **Armadilha: a espera no envio.** Com a fila cheia o driver segura o jogo em `glFlush`, e não na leitura da imagem. O limitador só via a leitura: o relatório dizia 0,01 ms de espera, e o jogo engasgava. O envio agora conta.
- **Medido no notebook** (Intel integrada, Linux, janela em 3x, sem nada no cache do driver): a tela do inicial foi de 32 para 58 a 60 quadros por segundo; o portão, de 57 para 60; e os quadros acima de 50 ms nos 110
  segundos até o inicial, de 46 para 5.
- **Armadilha: espera zero não quer dizer placa folgada.** Num quadro que já passou da hora a janela não espera pela imagem, e a queda para 4x, que só olhava a espera, não vinha: a cena da escolha do Pokémon inicial ia
  inteira para a placa em 12x com o programa geral, e o jogo parava de 100 a 300 ms por ela. Por isso as repetições também contam.
- **Traços nos desenhos 2D** (26/12/2026, relato do usuário no Alpha Sapphire): um fio escuro em cima do balão pontudo, que o aparelho não mostra. O jogo monta balões e botões em escala 1, e ali cada pixel lê no meio de
  um texel; as leituras a mais da alta resolução caem entre dois, e o filtro mistura o que o jogo nunca esperou mostrar. São dois casos, com uma regra cada em `hires.h`:
  a borda de uma imagem que se repete ou tem cor de fora (a ponta do balão recebia a sombra da outra ponta), em que a leitura para meio pixel antes (`hires_edges`); e a cor guardada nos texels transparentes,
  quase sempre branca, que contornava de cinza as molduras escuras (os botões dos menus do X/Y, Omega Ruby/Alpha Sapphire e Sun/Moon), em que a cor passa a pesar pela opacidade (`hires_weighted`).
- **Mais três cuidados da alta resolução (29/12/2026)**, também em `hires.h`: uma textura sem filtro lida bem na divisa de dois texels é empurrada 1/64 de texel, senão a placa escolhe um ou outro por erro na última casa
  (o chuvisco das pedras de Poni, `hires_nudge`); uma figura 2D que pinta o último pixel vai até a beira da tela (a linha preta da tela de apelido, `hires_reach`); e os vértices passam por um anel de quatro partes com
  sinal da placa, em vez de pedir memória nova a cada volta, que o driver guardava (a memória que crescia no voo livre).
  As duas valem só para desenhos 2D e texturas do jogo, e no centro dos pixels do aparelho não mudam nada: em 1x a imagem é a mesma de antes.
- **O que não tem:** textura de cubo, sombra e procedural, e o alvo de sombra. Um desenho que os use fica com a imagem do aparelho. Nenhum dos 8 jogos os pediu nas cenas medidas.
- **Prova:** em 1x a imagem da placa e a do motor têm de coincidir. Nos 8 jogos, no mundo, de 99,5% a 100% dos pixels diferem no máximo 2 níveis em 255; o resto são bordas de folhas recortadas por transparência. E a imagem
  do aparelho é idêntica, byte a byte, com o espelho ligado ou desligado.
- **Custo** (Ryzen 7 5800X3D e RTX 4060, 6x com as bordas suavizadas, ou seja, 12x em cada eixo): com os programas prontos, a espera pela placa é de cerca de 1,5 ms por quadro, e de 0,7 ms em 4x. No X, no Ultra Sun e
  no Omega Ruby a resolução fica cheia o tempo todo. Só com o programa geral, como era antes, a espera de 13 a 16 ms derrubava a resolução depois de alguns segundos.
  O que resta são engasgos curtos ao carregar uma cena, em que o próprio motor leva uns 80 ms num quadro: em 40 segundos de jogo o som secou de 2 a 4 vezes (0 a 4 na versão anterior).

**Roteiro de jogo (`script.c`; `--headless --roteiro ARQ.txt [--falha TELA.ppm]`)**: o `--press` por número de quadro desalinha a cada ajuste de ritmo (depois da correção do DSP o diálogo do Sun
passou a andar em outro compasso), então o roteiro é uma lista de **passos**, cada um com a condição que o encerra e o que apertar enquanto espera (`aperta`, `toca`, `spam`). As condições são a
**memória do jogo** (`mem ENDEREÇO ==|!=|>=|<=|& VALOR [MÁSCARA]`), um **recorte da tela** comparado com o de um `--shot` de referência (`tela REF.ppm X Y L A TOL`, diferença média por canal),
**tela parada** por N quadros, **tela que mudou** desde o início do passo e **quadros** no passo; `nao` inverte qualquer uma. Cada passo tem um limite (600 quadros por padrão): se estoura, o passo
falha, o programa sai com 1, a tela vai para o arquivo de `--falha` e o relatório diz o passo, a condição e o valor lido. Sai também a lista dos passos feitos e os quadros de cada um, que é o número
para acompanhar ("etapas alcançadas / total") em vez de olhar capturas. O formato completo está em `systems/3ds/src/script.h` e há um exemplo em `systems/3ds/scripts/exemplo-roteiro.txt`. As
referências de imagem são capturas do jogo e **ficam fora do repositório** (`3ds/roteiros/`, ignorada junto com as ROMs); as do motor medem avanço e regressão, **não igualdade com o Azahar**.
Verificado com 57 verificações no `engine_test` (fonte falsa de memória e de tela) e 43 mutações `script-*`.

**Serviços acrescentados depois da fase 3**: `fs:USER` com `SaveData`, `ExtSaveData`, `SystemSaveData` e `SDMC` graváveis (uma árvore em memória
gravada num arquivo só); arquivos de títulos do sistema por um RomFS sintético (`romfs_build.c`); `y2r:u` (YUV para RGB, BT.601, saída linear ou em
blocos 8x8); `ldr:ro` com as relocações também na cópia original do segmento de dados.

## Quadro extra (26/12/2026)

Os oito jogos entregam uma cena a cada dois quadros (30 por segundo, medido em todos). Com "Quadro extra" ligado (menu Vídeo, desligado por padrão), a janela mostra entre duas cenas uma no meio do caminho.

- **Vértices, e não pixels** (`pica_mid.h`). Os vértices de cada desenho, já em coordenadas de recorte, ficam guardados até a cena seguinte. O par de um desenho é o que usa os mesmos buffers, a mesma textura e o
  mesmo programa, na mesma tela, e entre malhas iguais (árvores, cercas) o mais perto. Nos oito jogos quase todo desenho tem par. A média das duas posições é a vista por uma câmera no meio, e o esqueleto já está aplicado.
- **O cenário diz como a câmera andou** (`mid_fit`). De uma cena para a outra, todo ponto parado muda pela mesma conta linear, também com a câmera girando. Ela sai dos desenhos que já têm par e serve para
  escolher entre malhas iguais e para as malhas feitas de muitos objetos (`mid_parts`): o capim que sai da tela volta noutro lugar do mesmo buffer, e a média das duas posições o poria na frente do personagem.
- **Só o espelho em alta resolução desenha o resultado** (`hires_gl.c`, um segundo conjunto de imagens). Por isso ele exige OpenGL 3.3, e em 1x o espelho fica ligado mesmo assim. A memória do jogo é a mesma.
- **O que não tem meio:** um desenho que andou demais, um personagem que se virou de uma vez (a média de duas poses opostas é um fio), uma letra trocada. Esses já aparecem como na cena nova. Se a maior parte do 3D está
  assim, a câmera mudou de lugar e a cena nova aparece na hora.
- **O ritmo** (`pace_present_later`, em `common/src/pace.c`). Um quadro com cena nova leva até 24 ms no Ultra Sun, e o seguinte 1 ms. Para as imagens saírem a cada 16,7 ms, a que está pronta espera a hora dela enquanto
  o quadro seguinte já roda, e é apresentada entre dois desenhos. Medido em 27/12/2026, com a alta resolução em 6x, intervalos acima de 20 ms em cerca de 2.030: 34 no Ultra Sun, 11 no X, 4 no Alpha Sapphire. Esperar parado,
  como antes, deixava 950 no Ultra Sun e o jogo abaixo da velocidade.
- **O preço:** um quadro de atraso (cerca de 17 ms) e o dobro do trabalho da placa de vídeo. Na resolução automática, uma placa que não acompanhe desce de resolução.
- As telas que já entregam uma cena por quadro (menus, títulos) ficam como estão, e no turbo ele se desliga.
- Os desenhos que passam pelo shader de geometria (partículas das telas de título) não ganham meio.
- Para testar sem janela: `--headless --hires 1 --extra`.

## O que não existe

- **GPU:** o gás (nenhum dos 8 jogos o pediu até onde se jogou) e o 3D estereoscópico. A precisão é a de `float` de 32 bits, não a
  de 24 bits do console.
- **Som:** reverb, atraso, compressor e a saída surround do DSP. Nas introduções dos 8 jogos nenhuma fonte ativa os usa (medido); o motor avisa se um jogo pedir.
- **Aparelho:** microfone (o Game Chat conecta, sem voz), giroscópio, acelerômetro, New 3DS. A conexão entre janelas, o infravermelho, o StreetPass e a câmera existem desde 25/12/2026: ver
  [conexao-entre-janelas.md](../conexao-entre-janelas.md#nintendo-3ds-x-a-ultra-moon).
- **Internet:** nenhuma. O modo online dos jogos liga só as janelas deste computador; Global Link, Game Sync, Rating Battles e competições oficiais não existem.
- **Fonte do sistema:** um caractere que só exista nela sai em branco (ela é parte do firmware e não vem nas ROMs).
- **Medição num console:** nenhuma. A referência é o Azahar.

## Empacotamento

As ROMs têm de 2 a 4 GiB, e o jogo sempre lê direto do arquivo, sem extrair nada. O launcher é o caminho normal: a biblioteca abre a ROM onde ela estiver, com o motor que ele leva dentro. Os pacotes de um
jogo só também existem:

- **`.exe` do Windows:** `make GAME=X windows` (ou `make windows-exes-3ds`, os oito). O `windows.sh` embute a imagem até o fim da última partição do NCSD (o preenchimento fica de fora), e os `.exe` ficam entre 1,71 e
  3,50 GiB. Ao abrir, o `winpack.c` roda o motor com `--rom-offset N --rom-size M`, lendo de dentro do próprio `.exe` com posições de 64 bits; nada vai para `%LOCALAPPDATA%`.
- **AppImage:** `make GAME=X appimage` (ou `make appimages-3ds`): a ROM vai comprimida em squashfs com zstd, e o jogo a lê do arquivo montado.
- `make windows-exes` e `make appimages` pulam o 3DS por causa do tamanho.

**Verificado em 23/12/2026:** o launcher do Windows e a AppImage dele levam os motores dos 28 jogos e passam no autoteste (241 verificações); o motor de Linux tirado dali desenha as 24 capturas idênticas às do Windows; a
AppImage do X (1,37 GB, montada no Ubuntu 24.04) abre pelo FUSE e pela extração, com a mesma imagem no quadro 500; o `.exe` do X com a ROM embutida dá o mesmo quadro que a ROM solta. Em 5/11/2026 os oito `.exe` tinham sido
conferidos assim. **Não verificado:** as AppImages dos outros sete, a janela e o som de verdade no Linux, e o SmartScreen e os antivírus com um `.exe` desse tamanho.

## Licença e conteúdo proibido (levantamento de 5/11/2026)

Feito por busca de texto no que o git versiona (`git ls-files` e `git grep`), não por revisão jurídica nem por comparação de similaridade de código:

- **Nenhum arquivo da Nintendo ou de jogo.** Não há ROM, imagem de cartucho, CIA, 3DSX ou CXI, nem extensão de chave, firmware ou boot ROM entre os arquivos versionados; `git grep` não acha nomes de chave
  (`keyX`, `keyY`, `normalkey`, `boot9`, `otp`, `movable.sed`) nem constante hexadecimal de 128 bits no motor e no código comum; o motor **recusa** imagem criptografada, então não precisa de chave. Também não há
  captura de tela nem áudio fora das pastas de ícones; o que se guarda das capturas são só os hashes (`docs/referencia/SHA256SUMS-3ds`).
- **Fonte e arquivos de sistema são nossos.** A fonte do sistema (BCFNT) é uma fonte montada em código, com as medidas da do console e sem desenho nenhum de letra (`build_min_bcfnt`, em `services.c`), e os RomFS dos títulos de sistema são sintéticos, montados
  em `romfs_build.c` e `services.c`. O maior arquivo do 3DS, `tests/engine_progs.h` (1,1 MB), é gerado por `scripts/gen-test-progs.py`, que é nosso.
- **O que o `.gitignore` bloqueia:** `/3ds/`, `rom/`, `dist/`, `build/`, `*.3ds`, `*.cia`, `*.cci`, `*.3dsx`, `*.exe`, `*.AppImage` e os saves; `git check-ignore` confirma para `3ds/Pokemon X (USA).3ds`,
  `Pokemon-X/rom/*.3ds` e `Pokemon-X/dist/PokemonX.exe`.
- **Citra e Azahar.** São 8 menções em 4 arquivos do motor (`pica_light.c`, `ro.c`, `services.c`, `sys.c`), todas descrevendo comportamento ou valores observados ("medido", "como no Citra", "o Citra devolve"); nenhuma
  cita função, arquivo ou trecho do código deles. Nenhum comentário diz ter medido em aparelho de verdade (a única ocorrência de "aparelho" é a máscara de botões em `machine.h`). A regra do projeto continua a de
  [decisoes.md](../decisoes.md): reimplementar o comportamento medido, sem portar código.
- **Leitura do código do Azahar (5/11/2026, a pedido do usuário).** Para tentar resolver o travamento do X/Y, li no Azahar 2126.2 o `thread.cpp` (o agendador: `PopNextReadyThread`, `SwitchContext`, `Reschedule`), o trecho
  do `svc.cpp` do `CreateThread` e o `DisplayTransfer` do `sw_blitter.cpp`, só para entender o comportamento. **Nada foi copiado**: a mudança no motor é uma troca de política do agendador (a thread que continua pronta não é revezada, a que acorda vai para o
  fim da fila) e a leitura da dimensão de saída do `DisplayTransfer` (metade em cada eixo reduzido), escritas à parte e cobertas por testes e mutações. A ideia vem dessa leitura, e isso fica registrado aqui como nos relatórios dos outros motores. O código lido é GPL-2.0.
  Depois li, na versão em desenvolvimento (branch `master`, não na 2126.2), o tratamento dos registradores de gatilho do buffer de comandos em `pica_core.cpp` e as definições de tamanho e endereço em `regs_pipeline.h`, também só para
  entender o comportamento (o salto substitui a lista em execução; tamanho em bytes/8 e endereço físico/8); o salto de `pica_process_list` é escrita à parte, coberta por testes e mutações `gpu-salto-*`.
- **Não resolvido:** o projeto tem licença GPL-3.0 ou posterior desde 17/11/2026 (`LICENSE`), mas os ícones são a arte de capa dos jogos, como nos outros 20, e não são cobertos por ela (`THIRD-PARTY-NOTICES.md`, seção 9), e uma revisão humana da origem de cada trecho
  não foi feita.

## Testes e como rodar

```sh
make test SYS=3ds                       # engine_test (14.688 verificações), input_test e frontend_test (precisam do SDL2)
common/scripts/mutation-check.py 3ds    # verificação por mutação (872 defeitos plantados)
make capturas-3ds                       # compila o X e confere as 24 capturas dos 8 jogos contra docs/referencia/SHA256SUMS-3ds (só vale na mesma plataforma e compilador)
sh systems/3ds/scripts/cobertura.sh     # cobertura de linhas e de ramos por módulo, medida pelo engine_test com o gcov (veja "Cobertura de testes")
sh systems/3ds/scripts/sanitizadores-linux.sh asan   # só Linux: asan, ubsan, tsan ou thr (rasterização em threads reais); o resultado está abaixo
sh systems/3ds/scripts/ubsan.sh         # engine_test com o UBSan (comportamento indefinido); no MinGW-w64 roda em modo armadilha e traduz o endereço (detalhes em nintendo-3ds-pendencias.md)
python3 systems/3ds/scripts/gen-test-progs.py   # só se mudar os programas (precisa de keystone-engine)
```

**Linux e sanitizadores (23/12/2026, Ubuntu 24.04, GCC 13.3):** ASan com UBSan e LeakSanitizer, TSan com o desenho em 4 threads e o modo `thr` (otimizado, com os tratadores do interpretador encadeados), todos com
0 falhas. No Windows, o mesmo teste passa com AVX2 e com `PN_SIMD=0`, e com quatro outras sementes de fuzz e de sequências de instruções. **O aplicativo inteiro, com as ROMs reais e dentro do
mundo:** os 8 jogos rodaram 1.800 quadros sob ASan e UBSan e 700 sob o TSan, com 4 threads, sem nenhum erro. O TSan achou uma corrida na escolha do rasterizador (feita dentro das threads no primeiro desenho; as duas
gravavam o mesmo valor), corrigida: hoje quem dispara as threads escolhe.

**Mutações (23/12/2026):** o catálogo tem **872** defeitos plantados (os do motor e os do código comum), e **todos são pegos**: 864 numa rodada completa e as 8 do frontend à parte. As sete `fe-esticar-*` e a `fe-versao-*`, do código comum, rodam no `frontend_test`.

**Capturas:** as 24 (três por jogo) saem idênticas à referência e não mudam com o conjunto de instruções nem com o número de threads. A referência é do Windows; ela muda quando uma correção muda a imagem, e cada
mudança foi conferida antes de trocar os hashes.

O `engine_test` confere também as ROMs reais **se** estiverem em `games/Pokemon-<Jogo>/rom/<arquivo do game.conf>`; sem elas, pula essa parte e diz quantas conferiu.
