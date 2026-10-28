# Nintendo 3DS (X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun e Ultra Moon)

O motor do 3DS está em `systems/3ds/`. É o quinto motor do projeto e o único **ainda incompleto**: a rodada 1 (28/10/2026) entregou o leitor da
ROM, a CPU (os dois núcleos ARM11), o kernel em alto nível (HLE), o IPC e os serviços mínimos, mais as 8 pastas de jogos; a rodada 2 (29/10/2026)
otimizou o interpretador e começou a fase de serviços (APT, FS com leitura do RomFS, CFG, fonte compartilhada). Falta tudo o que produz imagem e
som (GPU PICA200, DSP), o resto dos serviços (GSP, HID com dados, PTM, o carregador de módulos CRO...) e a janela. **Nenhum jogo de 3DS abre
ainda**: os 8 executam o código de partida, passam pelo APT, **montam o RomFS lendo o cabeçalho e as tabelas por conta própria**, e param: veja
"Onde cada jogo para". O plano completo está em "Roteiro" abaixo.

Este documento separa o que foi **verificado** (por teste ou por execução, com o resultado), o **derivado** da documentação pública do console
(3dbrew) e o **não verificado**.

## Decisões

| Tema | Decisão | Motivo |
| --- | --- | --- |
| Aparelho | 3DS "antigo": 2 núcleos ARM11 de 268,11 MHz, 128 MiB de FCRAM. Sem New 3DS | os 8 jogos rodam nele |
| Sistema operacional | HLE: kernel e serviços escritos em C, sem Process9 nem firmware | como os outros motores (o DS e o GBA já usam BIOS simulada) |
| ROM | só imagens **descriptografadas** (flag `NoCrypto` do NCCH); as criptografadas são recusadas com mensagem clara | o motor não usa nem guarda chaves; as 8 ROMs deste projeto já estão descriptografadas |
| Código de terceiros | nada do Citra é copiado: o comportamento vem da documentação pública e de medições; o Citra (nightly de 03/03/2024), o Azahar e o core libretro do Citra (`citra_libretro.dll`, de 07/06/2025, que dá para carregar num programa de teste e capturar os quadros de vídeo) serão o oráculo dos testes diferenciais; nenhum deles vai para o repositório (a pasta `3ds/` é ignorada) | o Citra é GPL-2.0 e o projeto ainda não tem licença ([decisoes.md](../decisoes.md)) |
| CPU | interpretador em C, portátil (mesmo estilo dos outros motores) | decisão do projeto; um JIT só entra se o desempenho não chegar (veja G1) |
| Telas | superior 400x240 (sem 3D estereoscópico) e inferior 320x240, com toque | o que os jogos usam |
| Conexão entre janelas | fora do escopo (`HAS_LINK 0`): o sem fio local e o StreetPass do 3DS não existem aqui | como o Wi-Fi do DS |

## Os jogos

Os dados vêm do ExHeader e do NCCH de cada ROM (conferidos pelo `engine_test` quando a ROM está em `Pokemon-<Jogo>/rom/`).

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

## O que existe (rodada 1)

| Arquivo (`systems/3ds/src/`) | Linhas | O que faz |
| --- | --- | --- |
| `n3ds.h` | 269 | a struct única `N3DS`, a API e as constantes |
| `arm11.c` | 926 | interpretador do ARM11 (despacho por tabela de 4096 entradas, com tratadores especializados nas classes quentes): ARM, Thumb, ARMv6 (SIMD de 8/16 bits, saturação, `PKH`, `SXT*/UXT*`, `REV*`, `SEL`, `USAD8`, multiplicações de meia palavra, duplas e de 64 bits, `LDREX/STREX`), CP15 mínimo |
| `vfp.c` | 318 | VFPv2: simples e dupla precisão, modo vetorial, comparação, conversões, transferências, `VLDM/VSTM`, arredondamento, "flush to zero" e NaN padrão |
| `mem.c`, `memfast.h` | 181 | tabelas de páginas de 4 KiB (leitura e escrita separadas), o FCRAM, a alocação de páginas |
| `kernel.c` | 590 | objetos e handles, agendador de dois núcleos, evento, mutex, semáforo, timer, árbitro de endereço, memória do processo e as SVC |
| `services.c` | 427 | `srv:`, APT (parâmetro de "acordar", eventos, fonte compartilhada), `fs:USER` e as sessões de arquivo (RomFS e NCCH próprio), CFG, GSP e HID mínimos e uma lista de serviços que só respondem sucesso (e contam as chamadas) |
| `loader.c` | 289 | NCSD/NCCH, ExHeader, ExeFS, descompressão do `.code`, RomFS (IVFC), leitura por deslocamento e tamanho |
| `sys.c`, `main.c`, `machine.h` | 176 | montagem do processo, laço do quadro, a linha de comando (só `--headless`) |

Mapa de memória do processo: código em `0x00100000`; heap em `0x08000000`; pilha termina em `0x10000000`; memória linear (FCRAM) em
`0x14000000`; VRAM em `0x1F000000`; página de configuração `0x1FF80000`, página compartilhada `0x1FF81000` e TLS `0x1FF82000` (derivado da documentação).

### CPU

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

O agendador roda cada núcleo por fatias de 4.000 ciclos; a prioridade vence, e prioridades iguais fazem rodízio; sem nada para rodar o tempo salta
para o próximo despertar. Duas threads de núcleos diferentes rodam "ao mesmo tempo" só no sentido de que cada fatia avança o relógio uma vez.

### O leitor da ROM

Verificado nas **8 ROMs reais**: o `.code` descomprimido tem exatamente o tamanho dos segmentos do ExHeader (as quatro comprimidas e as quatro
sem compressão), começa por um `bl`, e 73 a 74% dos alvos de `bl` caem em início de função ARM típico (nas sem compressão são 71%; num
descompressor errado são menos de 5%, e foi assim que se achou um erro de rodapé no primeiro rascunho); o RomFS tem de 653 a 747 arquivos e de
1,8 a 3,7 GiB; a lista de serviços do ExHeader (28 a 33) sai correta. Com um contêiner sintético completo (NCSD, NCCH, ExHeader, ExeFS, RomFS):
todos os campos, `lookup` de arquivos e pastas, nomes que só começam iguais, leitura além do fim, e carregar e **rodar** o programa do ExeFS. Recusas:
imagem criptografada (mensagem clara), formato desconhecido, arquivo inexistente ou menor que o cabeçalho, `.code` comprimido corrompido e
ROM dentro de outro arquivo (deslocamento e tamanho, o que o `.exe` e o AppImage vão usar).

### Desempenho (ponto de decisão G1)

Medido em 28 e 29/10/2026 num PC com 16 threads e `-O2` (MinGW-w64 15.1), no caso `bench_loop` do `engine_test` (carga, soma, ou exclusivo, gravação,
subtração com flags e desvio). O ARM11 do 3DS faz 268 milhões de ciclos por segundo por núcleo.

| Versão | Milhões de instruções por segundo | Em relação a um núcleo do 3DS |
| --- | --- | --- |
| rodada 1: `switch` de decodificação por instrução | 190 a 210 | 0,7 a 0,8x |
| rodada 2: tabela de 4096 entradas, tratadores especializados (processamento de dados com `op`/`S`/deslocamento fixos, `LDR/STR` pré e pós-indexados, `B/BL`), ponteiros das tabelas de páginas na própria `Cpu`, orçamento de ciclos como única condição do laço | **320 a 340** | **1,2 a 1,3x** |

**A meta do plano (1,5 vez um núcleo, cerca de 400 MIPS) ainda não foi atingida**; o piso de tempo real para um núcleo 100% ocupado (1,0x) foi.
Trocar de `-O2` para `-O3`, ou usar instruções mais novas do processador, não muda o resultado (medido): o limite agora é o despacho (uma chamada
indireta por instrução) e o `cpsr` em memória. O que falta, em ordem: medir com o código real dos jogos assim que houver cenas (hoje eles esperam),
uma tabela de despacho do Thumb, detectar laços de espera para não gastar ciclos neles e, só então, decidir sobre um JIT. O teste só falha abaixo
de 30 MIPS (para pegar uma regressão grosseira), não impõe a meta.

### Serviços (fase 3, em andamento)

Resultados de comando e formatos da documentação pública (3dbrew), conferidos na prática: **o que cada jogo pede e o que faz com a resposta
aparece no traço** (`--trace`), e foi assim que se achou cada passo abaixo. Verificado pelo `engine_test` e pelas mutações (129, todas pegas).

| Serviço | O que responde | Estado |
| --- | --- | --- |
| `srv:` | `RegisterClient`, `EnableNotification` (semáforo), `GetServiceHandle` (nome de até 8 caracteres, exato), `Subscribe`, `ReceiveNotification` (nenhuma) | os jogos conectam em 5 a 8 serviços |
| `APT:U/A/S` | `GetLockHandle`, `Initialize` (dois eventos), `Enable` (dispara o evento de retomada e prepara o sinal de "acordar"), `GlanceParameter`/`ReceiveParameter` (remetente HOME, sinal 1), `InquireNotification`, **`GetSharedFont`** (bloco de 0x332000 bytes em `0x18000000`) | os jogos passam do APT |
| `fs:USER` | `OpenFileDirectly`, `OpenArchive`, `OpenFile`, `CloseArchive`, `IsSdmcDetected/IsSdmcWritable` (**há cartão**: os jogos de 7ª geração dão erro fatal sem ele); archive 3 (RomFS: caminho binário = o RomFS inteiro **sem os níveis de hash**; caminho ASCII = um arquivo da árvore) e `0x2345678A` (NCCH próprio: RomFS e arquivos do ExeFS) | só leitura; o archive de save ainda não existe |
| sessão de arquivo | `Read` (deslocamento de 64 bits, tamanho, buffer), `GetSize`; `Close` e o resto respondem sucesso | verificado |
| `cfg:u` | blocos de configuração (idioma = inglês, os desconhecidos vêm zerados, até 0x1000 bytes; o jogo pede um de 0x800), região dos EUA, modelo comum | valores fixos de um console americano |
| `hid:USER` | `GetIPCHandles` (memória compartilhada de 4 KiB e 5 eventos); a cada quadro o índice da entrada mais recente do pad avança (8 entradas) e os eventos de pad e de toque disparam | botões soltos e sem toque (os controles são da fase 6) |
| `gsp::Gpu` | `RegisterInterruptRelayQueue` (memória compartilhada e o evento de interrupção); `TriggerCmdReqQueue` consome a fila de comandos GX (15 comandos de 0x20 bytes em `+0x800`); a fila de interrupções (0x34 entradas a partir de `+0xC`) recebe PSC0/PSC1/PPF/P3D/DMA dos comandos executados e VBlank0/1 de cada quadro | **sem GPU**: os comandos só geram a interrupção; ela fica pendente até o fim do quadro (a de verdade é assíncrona, e entregá-la na hora fazia o tratador de prioridade alta rodar antes do jogo montar as próprias estruturas) |
| `dsp::DSP` | `LoadComponent` (diz que carregou, sem ler o firmware), `RegisterInterruptEvents`, `GetSemaphoreEventHandle`, pipe 2 (o comando de inicialização devolve a contagem 15 e os 15 endereços das estruturas na RAM do DSP, **medidos no traço do Citra**), `ConvertProcessAddressFromDspDram`; a cada quadro o evento do pipe 2 dispara | **sem som**: as estruturas ficam zeradas (fase 5) |
| `gsp::Gpu` (framebuffers) | no VBlank, a atualização de framebuffer das duas telas (`+0x200` superior, `+0x240` inferior: flag "sujo" e duas entradas de 0x1C bytes) é aplicada: a flag é limpa e o endereço, o passo e o formato ficam em `n->fb[tela]` | só guarda; ninguém desenha ainda |
| `ldr:ro` | `Initialize` (o módulo estático, CRS), `LoadCRO` (cmd 4 e 9: copia o arquivo para o endereço do módulo, converte os deslocamentos das tabelas em endereços, entrega o segmento de dados e o bss ao buffer do jogo, resolve os símbolos nos dois sentidos e aplica as relocações internas), `LinkCRO`, `UnloadCRO`; relocações ABS32, REL32, desvio ARM, PREL31 e BL do Thumb | LoadCRR e a verificação de assinatura só respondem sucesso; o tamanho "corrigido" devolvido é o do módulo inteiro (o Citra devolve um menor quando o jogo pede); o formato do CRO0 foi conferido num CRO real do Sun (as tabelas e os tamanhos fecham) |
| `frd:u` | `HasLoggedIn` e `IsOnline` = não, `GetMyFriendKey` zerada | o resto responde sucesso |
| os demais (`ndm:u`, `ptm:u`, `ac:u`, `boss:U`, `cecd:u`...) | sucesso, sem dados; cada chamada é contada | a fazer, jogo a jogo |

**A fonte compartilhada do sistema não vem nas ROMs** (é parte do firmware do console): o bloco é entregue **zerado**. Se algum jogo precisar dela
para desenhar texto, será preciso outra solução (não redistribuir a fonte da Nintendo).

### Onde cada jogo para

Medido em 29/10/2026, 400 quadros sem janela, com as 8 ROMs reais:

| Jogos | O que fazem | Onde param |
| --- | --- | --- |
| X, Y, Omega Ruby, Alpha Sapphire | iniciam, APT, RomFS, `cfg:u`, `hid:USER`, **fonte compartilhada** (o jogo espera o estado 2 e depois religa os ponteiros do BCFNT; a fonte entregue é uma fonte mínima válida, `CFNU` já relocada, com glifos em branco), GSP, DSP, `ldr:ro` (CRS), `frd:u`, `boss:U`, `ptm:u` | terminam com `err:f` (`0xC8804471`) ao abrir, pelo archive NCCH, **arquivos de títulos do sistema que não vêm nas ROMs** (lista de palavras proibidas `0x000400DB00010302` e lista de países `0x0004009B00010402`). O motor entrega um RomFS vazio válido; o jogo lê o cabeçalho e as tabelas de hash, não acha o arquivo que procura e dá o erro fatal. Falta descobrir o nome e o formato dos arquivos (o Citra usa substitutos embutidos) |
| Sun, Moon, Ultra Sun, Ultra Moon | o mesmo, mais `fs:USER` com o SD, `dsp::DSP` (carregam o componente, registram o pipe e leem os endereços), `ldr:ro` (CRS/CRR), `gsp::Gpu` (a fila de interrupções e **2 comandos GX**: `FlushCacheRegions` e `ProcessCommandList`), `hid:USER`, `frd:u`, `boss:U` | **desenham**: com a flag de atualização do framebuffer limpa no VBlank (o jogo espera ela voltar a zero), chegam `MemoryFill` (fundo cinza `4D4D4DFF`), `ProcessCommandList` e `DisplayTransfer` para a VRAM. Com o CRO `LangSelect` carregado, **rodam sem parar a tela de seleção de idioma** (cerca de 1 `DisplayTransfer` por quadro) e esperam entrada (toque ou botões); não há GPU, então nada aparece |

Nenhum chega a uma imagem. Três problemas de método ficaram registrados: o desmontador usado para ler o código dos jogos precisa da mesma
descompressão do motor (uma versão antiga dele mostrou instruções inventadas), a ordem das linhas do traço só vale com `stderr` sem buffer, e
**o formato de cada comando IPC vem da documentação pública e do traço do Citra**: o mesmo código de resultado que o jogo recebe pode ser o nosso
próprio (o `0xE0E01BF2` do `err:f` era a recusa do `cfg:u` a um bloco de mais de 256 bytes). O traço do motor (`--trace`) mostra os comandos de
serviço, os comandos GX (`[gx]`) e as esperas de endereço (`[arb]`).

## O que não existe

GPU (fila do GSP, shader PICA, rasterizador, texturas, combinador, iluminação), DSP e o som, a janela e o frontend (menu, controles, toque,
`--shot`), o save (o archive de save de `fs:USER`), os serviços com dados de verdade (GSP, HID, PTM, LDR, DSP...), o carregador de módulos CRO
(X, Y, OR e AS), o giroscópio e o relógio. Por isso `--headless` roda e mostra `pc`, e uma execução com janela devolve um aviso e o código 1.

## Roteiro

| Fase | O quê | Estado |
| --- | --- | --- |
| 0 | pastas, imagens, leitor da ROM, testes | **feita (28/10/2026)** |
| 1 | CPU ARM11 e VFP | **feita**; G1: 1,2 a 1,3x um núcleo, **abaixo da meta de 1,5x**, veja acima |
| 2 | memória e kernel HLE | **feita** |
| 3 | serviços (APT, GSP, HID, FS, CFG, PTM, LDR/CRO, DSP) | **em andamento**: APT, FS (RomFS), CFG, fonte compartilhada, DSP mínimo, fila do GSP e FRD feitos; faltam o que os jogos esperam depois (veja "Onde cada jogo para"), HID com dados, CRO, o archive de save |
| 4 | GPU PICA200 em software | não começou |
| 5 | som (DSP em alto nível) | não começou |
| 6 | frontend: janela, controles, toque, menu, configurações, save | não começou |
| 7 | compatibilidade jogo a jogo (X, Y, OR, AS, S, M, US, UM) | não começou |
| 8 | AppImage e `.exe`, capturas, mutações comuns, sanitizadores | não começou |

## Empacotamento (decisão para a fase 8)

As ROMs têm de 2 a 4 GiB. O AppImage comprime (squashfs com zstd) e o jogo lê direto do arquivo montado. O `.exe` do Windows **não** pode extrair
4 GiB por jogo para `%LOCALAPPDATA%`: o plano é a `RomSource` ler a ROM de dentro do próprio `.exe` (a camada de deslocamento e tamanho já
existe e está testada), cortando o preenchimento do fim da imagem; falta confirmar que um PE com 3 a 4 GiB de sobreposição abre bem. Enquanto
não há janela, `make appimages` e `make windows-exes` **pulam** os jogos de 3DS (`GAMES_PKG` no `Makefile`) e `make capturas` também.

## Testes e como rodar

```sh
make test SYS=3ds                       # engine_test: 342 programas e as demais verificações (1.424 sem ROM de jogo; 1.512 com as 8 ROMs)
common/scripts/mutation-check.py 3ds    # verificação por mutação: 79 defeitos plantados, os 79 são pegos
python3 systems/3ds/scripts/gen-test-progs.py   # só se mudar os programas (precisa de keystone-engine)
```

**Mutações: 79 de 79 pegas, 0 escaparam** (29/10/2026; em 28/10 eram 61 de 61, e as 18 novas cobrem o despacho por tabela, o APT, o FS, o CFG e a fonte compartilhada). Dez delas escaparam na primeira rodada válida e cada uma apontou um buraco: faltavam testes de `PC` como
primeiro operando com deslocamento por registrador, de `LDM` que carrega um endereço Thumb no `PC`, de `BL` do Thumb com mais de 4 KiB de distância
(nos dois sentidos), da página reaproveitada voltar zerada, do dono de um mutex, da fronteira do árbitro de endereço (igual não espera), de handle
inválido pequeno, de um nome de serviço que só começa igual e do cabeçalho de 5 bytes do `.code`; o último achado também revelou que o kernel não soltava os
mutexes de uma thread que termina (agora solta, como o real). Uma mutação foi retirada por não ser testável sem ler fora do arquivo (o limite do tamanho
comprimido do `.code`): a verificação existe para a segurança de memória. **Cuidado no Windows:** uma primeira rodada deu 62 "escaparam" porque o
`mutation-check.py` rodava um caminho relativo que o Windows resolve contra a pasta do processo pai, isto é, o binário da base; o script passou a usar o
caminho absoluto.

O `engine_test` confere também as ROMs reais **se** estiverem em `Pokemon-<Jogo>/rom/<arquivo do game.conf>` (parse, `.code`, RomFS, os
serviços e 30 quadros de execução sem falha por jogo); sem elas, pula essa parte e diz quantas conferiu. As mutações comuns de relógio, menu e
configurações só entram quando houver frontend (fase 6).
