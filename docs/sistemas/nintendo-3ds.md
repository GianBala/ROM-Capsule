# Nintendo 3DS (X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun e Ultra Moon)

O motor do 3DS está em `systems/3ds/`. É o quinto motor do projeto e o único **ainda incompleto**. Existem: o leitor da ROM, a CPU (os dois núcleos
ARM11 e o VFP), o kernel em alto nível (HLE) com IPC, os serviços (APT, FS com RomFS e saves graváveis, CFG, HID com botões, círculo analógico e
toque, GSP, DSP, CRO, FRD, Y2R), a **GPU PICA200 em software** (shader de vértices, rasterizador, texturas, combinador de textura, testes e mistura),
o **som** (DSP em alto nível) e o frontend (janela, controles, toque, menu, turbo, volume, saves). **Os 8 jogos chegam à seleção de idioma, desenham
as duas telas, aceitam entrada e gravam o save.** O que ainda falta para "100%" (cenas 3D, iluminação e névoa do PICA, a Sun parada numa cena
cinza, referência de pixels contra o Citra, Linux e AppImage) está em "O que não existe" e no "Roteiro".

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

O agendador roda cada núcleo por fatias de 4.000 ciclos; a prioridade vence e **não há rodízio entre prioridades iguais** (a thread que continua pronta só cede a uma de prioridade melhor, ou quando espera, dorme zero ou sai; a que acorda vai para o fim da fila da sua prioridade, como no Azahar); sem nada para rodar o tempo salta
para o próximo despertar. Duas threads de núcleos diferentes rodam "ao mesmo tempo" só no sentido de que cada fatia avança o relógio uma vez.

### O leitor da ROM

Verificado nas **8 ROMs reais**: o `.code` descomprimido tem exatamente o tamanho dos segmentos do ExHeader (as quatro comprimidas e as quatro
sem compressão), começa por um `bl`, e 73 a 74% dos alvos de `bl` caem em início de função ARM típico (nas sem compressão são 71%; num
descompressor errado são menos de 5%, e foi assim que se achou um erro de rodapé no primeiro rascunho); o RomFS tem de 653 a 747 arquivos e de
1,8 a 3,7 GiB; a lista de serviços do ExHeader (28 a 33) sai correta. Com um contêiner sintético completo (NCSD, NCCH, ExHeader, ExeFS, RomFS):
todos os campos, `lookup` de arquivos e pastas, nomes que só começam iguais, leitura além do fim, e carregar e **rodar** o programa do ExeFS. Recusas:
imagem criptografada (mensagem clara), formato desconhecido, arquivo inexistente ou menor que o cabeçalho, `.code` comprimido corrompido e
ROM dentro de outro arquivo (deslocamento e tamanho, o que o `.exe` do Windows usa).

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

### Tempo por quadro e para onde ele vai (`--tempos`, 5/11/2026)

`--headless --tempos` mede cada quadro com o relógio monotônico do SDL e imprime a média, a mediana, o p95, o p99 e o máximo, a divisão entre os comandos GX (a GPU em software), o DSP e o resto (CPU e
serviços), a média por faixa de 500 quadros e o que o jogo segura no fim (handles, threads e páginas da FCRAM). Os 8 jogos, 1.500 quadros cada, relógio fixo, 8 threads de rasterização, neste PC
(AMD Ryzen 7 5800X3D, 8 núcleos e 16 threads; Windows, GCC do MinGW-w64 com `-O2`), sem janela, sem saída de som e sem esperar o vsync:

| Jogo | média (ms) | quadros/s | mediana | p95 | p99 | máximo | GPU | CPU e serviços | DSP |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| X | 44,8 | 22,3 | 44,7 | 48,2 | 52,5 | 58,2 | 98% | 2% | 0% |
| Y | 44,5 | 22,5 | 44,5 | 48,1 | 51,5 | 60,9 | 98% | 2% | 0% |
| Omega Ruby | 35,8 | 27,9 | 35,7 | 38,4 | 40,5 | 44,3 | 97% | 3% | 0% |
| Alpha Sapphire | 36,6 | 27,3 | 36,5 | 39,8 | 42,4 | 51,6 | 97% | 3% | 0% |
| Sun | 22,5 | 44,4 | 5,4 | 47,8 | 49,9 | 53,6 | 95% | 4% | 0% |
| Moon | 22,6 | 44,2 | 5,8 | 48,0 | 50,0 | 56,8 | 96% | 4% | 0% |
| Ultra Sun | 29,6 | 33,8 | 10,5 | 62,4 | 65,0 | 74,1 | 96% | 3% | 0% |
| Ultra Moon | 29,6 | 33,8 | 10,1 | 62,6 | 65,3 | 74,5 | 96% | 3% | 0% |

Tempo real são 16,7 ms por quadro (60 quadros/s): **nenhum dos 8 chega lá nas cenas 3D** (a mediana do Sun, do Moon e dos Ultra, 5 a 10 ms, é das cenas leves; o p95 de 48 a 63 ms é das pesadas).
**O gargalo é a rasterização em software**: de 95% a 98% do tempo está nos comandos GX, e o DSP não chega a 1%; a CPU interpretada, nessas aberturas, quase não pesa (o jogo passa a maior parte do quadro
esperando). Isto vale para as primeiras cenas, não para uma partida inteira. "GPU" é tempo de relógio dentro dos comandos GX, inclusive a espera pelas threads de rasterização.
Por faixa de 500 quadros a média ficou entre 44,2 e 45,2 ms (X e Y), 35,7 e 36,8 (Omega Ruby e Alpha Sapphire), 21,5 e 23,1 (Sun e Moon) e 28,2 e 30,3 (Ultra Sun e Ultra Moon): nos quatro últimos a primeira faixa é cerca
de 7% mais leve e as duas seguintes são iguais; a parcela da GPU fica entre 94% e 98% em todas. Ao fim, os jogos seguram 39 a 40 handles e 9 a 11 threads, e a FCRAM da aplicação está quase cheia
(X, Y, Omega Ruby e Alpha Sapphire: 62,9 a 63,2 MiB de 64; Sun, Moon e os Ultra: 76,2 a 77,2 MiB de 80), o que é o jogo reservando a memória que pede, não um vazamento.

**Rodada longa (12.000 quadros, 3 min 20 s de jogo; o botão A a cada 400 quadros, relógio fixo).** O Sun levou 183 s (média 15,3 ms, p95 45,9, p99 48,0) e o X, 356 s (média 29,6 ms, p95 55,0, p99 65,3, máximo 100,9).
O tempo por quadro acompanha a cena e **não tem tendência de alta**: no X cai de 43 ms na abertura para 27,2 ms e fica nisso de cerca do quadro 4.000 até o 12.000 (8.000 quadros com a mesma média, por faixa de 500); no Sun
oscila de 8,8 a 22,8 ms conforme a cena (8,8 a 10 ms entre os quadros 2.000 e 7.000, 22,7 ms de 8.500 em diante). Ao fim do X: 44 handles (39 aos 1.500 quadros), 9 threads vivas e **55 mortas ainda na tabela** (a vaga de
uma thread morta só é reciclada quando falta vaga, em `kernel_create_thread`; uma primeira versão do relatório contava as mortas como vivas e mostrava 64, o `MAX_THREADS`, o que não é vazamento) e 62,9 MiB de FCRAM (igual aos
1.500 quadros). Ao fim do Sun: 41 handles (40), 11 threads e 77,2 MiB (iguais). **Nada cresce sem parar nesses 12.000 quadros.** Os ~50% de CPU e serviços do X depois do quadro 4.000 (contra 2% na abertura) são o **travamento da
abertura já descrito abaixo**: a captura do quadro 6.000 mostra só o chão em grade, sem caixa de texto (a do quadro 2.000 ainda mostra "Welcome to the world of Pokémon!"), e o custo é a thread do pool girando num laço
sem chamada de sistema; o A a cada 400 quadros não a destrava. O Sun passa a 22,7 ms constantes de 8.500 em diante, e **não conferi a cena**. **Limites:** 3 min 20 s não são as horas que o item pede,
só o X e o Sun foram rodados, e os contadores de 32 bits (tick e relógio) não foram levados perto do estouro.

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
| `gsp::Gpu` | `RegisterInterruptRelayQueue` (memória compartilhada e o evento de interrupção); `TriggerCmdReqQueue` consome a fila de comandos GX (15 comandos de 0x20 bytes em `+0x800`); a fila de interrupções (0x34 entradas a partir de `+0xC`) recebe PSC0/PSC1/PPF/P3D/DMA **40.000 ciclos (~150 us) depois** dos comandos executados e VBlank0/1 de cada quadro | a GPU de verdade é assíncrona: entregar na hora fazia o tratador de prioridade alta rodar antes do jogo montar as próprias estruturas, e entregar só no VBlank (como era até 29/10/2026) fazia cada etapa do desenho custar um quadro e o jogo rodar a metade da velocidade (15 quadros lógicos por segundo contra 30 no Azahar) |
| `dsp::DSP` | `LoadComponent` (diz que carregou, sem ler o firmware), `RegisterInterruptEvents`, `GetSemaphoreEventHandle`, pipe 2 (o comando de inicialização devolve a contagem 15 e os 15 endereços das estruturas na RAM do DSP, **medidos no traço do Citra**), `ConvertProcessAddressFromDspDram`; a cada quadro o evento do pipe 2 dispara | **sem som**: as estruturas ficam zeradas (fase 5) |
| `gsp::Gpu` (framebuffers) | no VBlank, a atualização de framebuffer das duas telas (`+0x200` superior, `+0x240` inferior: flag "sujo" e duas entradas de 0x1C bytes) é aplicada: a flag é limpa e o endereço, o passo e o formato ficam em `n->fb[tela]` | só guarda; ninguém desenha ainda |
| `ldr:ro` | `Initialize` (o módulo estático, CRS), `LoadCRO` (cmd 4 e 9: copia o arquivo para uma imagem na memória do anfitrião (fora do FCRAM da aplicação, como no console, que mapeia o módulo no lugar) e a mapeia no endereço do módulo, converte os deslocamentos das tabelas em endereços, entrega o segmento de dados e o bss ao buffer do jogo, resolve os símbolos nos dois sentidos e aplica as relocações internas), `LinkCRO`, `UnloadCRO`; relocações ABS32, REL32, desvio ARM, PREL31 e BL do Thumb | LoadCRR e a verificação de assinatura só respondem sucesso; o tamanho "corrigido" devolvido é o do módulo inteiro (o Citra devolve um menor quando o jogo pede); o formato do CRO0 foi conferido num CRO real do Sun (as tabelas e os tamanhos fecham) |
| `frd:u` | `HasLoggedIn` e `IsOnline` = não, `GetMyFriendKey` zerada | o resto responde sucesso |
| `ptm:u` | tampa aberta, bateria cheia, sem carregador, pedômetro desligado, **histórico de passos zerado** (o buffer de 24 horas era deixado com o lixo da pilha do jogo) e contagem total zero | o resto responde sucesso, sem dados |
| os demais (`ndm:u`, `ac:u`, `boss:U`, `cecd:u`...) | sucesso, sem dados; cada chamada é contada | a fazer, jogo a jogo |

**A fonte compartilhada do sistema não vem nas ROMs** (é parte do firmware do console): o bloco é entregue **zerado**. Se algum jogo precisar dela
para desenhar texto, será preciso outra solução (não redistribuir a fonte da Nintendo).

### Travamento da abertura do X e do Y

**RESOLVIDO em 5/11/2026: a causa era o agendamento.** O motor revezava, a cada fatia de 4.000 ciclos, as threads de mesma prioridade; o Azahar **não** faz isso: a thread que está rodando só cede a uma de
prioridade estritamente melhor, e a que acorda entra no fim da fila (lendo o `thread.cpp` do Azahar 2126.2 para entender o comportamento, veja "Licença"). O X depende disso: com o rodízio a thread de polling (`t66`) ficava girando
e a abertura parava depois de "We live together…"; sem ele, `t66`, `t67` e `t68` terminam. **O mecanismo exato não foi isolado** (a hipótese é que o jogo conta com não ser interrompido
no meio de uma seção crítica por uma thread irmã); o experimento antigo de dar **mais** fatia às threads famintas ia na direção contrária. Com o
agendamento cooperativo a abertura segue e o X chega à **tela de nome** ("Your name?", com o teclado na tela de baixo), a cena do `DllStrInput` que o Azahar carrega e o nosso
motor nunca carregava (o A apertado em sequência digita `!` e dá "You can't enter that name.", como se espera). Das 24 capturas, 18 ficaram idênticas (as 12 do Sun, Moon, Ultra Sun e Ultra Moon e 6 do X, Y, Omega Ruby e Alpha Sapphire); mudaram
X e Y (quadro 1.000) e Omega Ruby e Alpha Sapphire (quadros 500 e 1.499). O histórico da investigação, que descartou o som, a entrada, o relógio e o núcleo das threads, fica abaixo.

**Segundo defeito, achado logo depois (5/11/2026): o `DisplayTransfer` com escala escrevia o dobro.** Com o X destravado, digitando o nome pela tela de baixo (toque nas teclas e na tecla de confirmar), a abertura segue até a fala
final com a porta 3D ("Go and meet many Pokémon and people…", quadro 7.000) e o motor parava no quadro **7.527**: acesso à memória em `0x8` (ponteiro nulo mais 8) na thread principal, `pc=0x483150`, numa função do jogo
que percorre um vetor de objetos e lê um ponteiro em `[objeto+0x34]`. O objeto (`0x1562D1D8`, no heap linear que o jogo gerencia sozinho) estava **inteiro zerado**, e o `PN_WATCH` mostrou que a CPU não o zerou: foi
uma escrita do sistema, do `gsp::Gpu`, de uma página inteira, no quadro 7.526. A origem era um `DisplayTransfer` com **escala 2:1 nos dois eixos** e dimensões de entrada e de saída iguais a 128×256, com destino no
heap linear (`0x15624500`): o motor tratava a dimensão de saída ao pé da letra e escrevia 128 KiB, mas o jogo reservou só a saída real, de **64×128** (32 KiB), e os 96 KiB a mais zeravam os objetos vizinhos. No Azahar
(`sw_blitter.cpp`) o registrador de dimensão de saída guarda o tamanho **antes** da redução e a saída real é essa dimensão deslocada pela escala em cada eixo reduzido. Corrigido (2 mutações `gpu-saida-sem-dividir-*`
e um teste que confere que nada é escrito depois da saída real). **O X agora roda 12.000 quadros sem parar** (digitando o nome, aparece a fala da porta e depois uma tela totalmente preta, a mesma classe do "3D preto"
do Omega Ruby e do Alpha Sapphire).

**A tela preta depois da porta (X, 5/11/2026): três causas achadas e corrigidas (o `LoadCRO` sem memória, o salto de buffer de comandos da GPU e o endereço de textura na VRAM).** O jogo estava **vivo** (leituras de 8 KiB do RomFS a cada ~25 quadros, o ritmo de uma música em streaming),
mas o motor **não recebia nenhum comando de GPU** nos quadros 9.501 a 12.000 e a thread principal acabava num laço de erro do próprio jogo, em `0x3569CC` (`while (1) { cb = pool->callback; if (cb) cb(arg); }`, alcançado por um
caminho de asserção). O `--trace` com o rastro de `ldr:ro` mostrou o que falhava: no quadro **8.742** o X pede o `LoadCRO` do módulo **`DllField`** (o mundo: 1.302.528 bytes, 318 páginas, 2.976 símbolos anônimos) e o motor devolvia `RO_E_NOMEM`,
porque copiava a imagem para páginas livres do FCRAM da aplicação e o X já usa **62,9 dos 64 MiB**. No console o módulo é mapeado no lugar, sem cópia. A imagem agora fica na **memória do anfitrião** (`RoModule.host`, liberada no `UnloadCRO` e em `n3ds_free`),
com um teste que esgota o FCRAM e confere o `LoadCRO` e o `UnloadCRO` (e a mutação `ro-imagem-no-fcram`, pega por ele). **Efeito verificado no jogo (12.000 quadros):** o `DllField` carrega e logo depois o `DllUSMirror` (12 KiB),
o jogo cria entre os quadros 8.742 e 8.846 54 threads do pool (entrada `0x132AA4`, prioridades 48 a 51; 53 terminam sozinhas e só a `t234` fica), a GPU volta a trabalhar (84% do tempo, antes 0%) e a **tela de baixo mostra o menu do PSS**
("Friends", "Acquaintances", "Passersby") com um fade de ~300 quadros; o `--tempos` cai para ~17 ms por quadro. As 24 capturas dos 8 jogos continuam idênticas à base.
**Segunda causa: o salto de buffer de comandos da GPU (`CMDBUF_JUMP`).** Com o `DllField` carregado o jogo funcionava de verdade (o Start abre o menu; o diálogo de salvar mostra "Vaniville Town"), mas a **tela de cima ficava toda preta**:
o jogo limpava o alvo e fazia a transferência com **zero fragmentos** (as 36 execuções de desenho por quadro eram todas da tela de baixo). O rastro de registradores (`PN_GPU_FROM`/`PN_GPU_TO`, novo) mostrou listas que só preparavam estados e
shaders, e algumas gravavam os registradores `0x238` a `0x23C`: o X põe os desenhos em **buffers de comandos separados** e manda a GPU executá-los escrevendo em `CMDBUF_JUMP0/1` (tamanho em bytes/8 em `0x238/0x239`, endereço físico/8 em
`0x23A/0x23B`). O motor ignorava esses registradores, então esses desenhos nunca rodavam. Do Azahar (`pica_core.cpp` e `regs_pipeline.h`, lidos só para entender o comportamento, nada copiado) saiu que o salto **substitui** a lista em
execução e o resto dela se perde. Corrigido em `pica_process_list` (limite de 4.096 saltos por lista), com 4 verificações e 6 mutações `gpu-salto-*`. **Efeito verificado no X:** a abertura mostra o Professor Sycamore e a fala ("I am Augustine
Sycamore, the Kalos region's very own Pokémon Professor.", quadro 1.499, onde antes só havia o fundo) e ele de novo diante da porta (quadro 7.000); no quadro 8.500 aparece o quarto do jogador com o Fletchling na janela; no 10.000, o
jogador em pé num cômodo com uma TV, ainda escuro (não se sabe se é o estado certo do jogo ou falta de iluminação, névoa ou gás). As capturas dos outros seis jogos (até o quadro 1.499) seguem idênticas; as do X e do Y mudam. **Custo:** com o 3D de fato
desenhado o X cai de ~35 para ~14 quadros por segundo (GPU em software = 95% do tempo). **O Y**, rodado à parte até o quadro 10.000 com o mesmo roteiro (A a cada 200 quadros e os dois toques do nome), dá **as mesmas seis capturas do X** (5.400, 5.700, 5.990, 7.000, 8.500 e 9.999: hashes idênticos) a 22,9 quadros/s. **Terceira causa: o endereço de textura na VRAM física (o cômodo escuro).** No quadro 10.000 o cômodo aparecia ~100 vezes mais escuro do que devia (com um realce ×12 dava para ver a mobília inteira, com mediana de 2 em 255
nos pixels não pretos). A decomposição foi: despejo do alvo depois de cada desenho (`PN_DRAWDUMP` e `PN_DRAWFRAME`: o cômodo já nasce escuro, não é uma camada que o apaga), cor de vértice certa (0,17 a 1,0), luz por fragmento certa
(`pfrag` branco, ambiente 0,996), combinador de 2 estágios (textura × cor do vértice × luz) e, no pixel de teste, **textura devolvendo 2** onde o bloco ETC1 certo dá `(163, 72, 14)`. O diagnóstico de amostragem mostrou
`base=FCRAM+41BF880` e o bloco de 8 bytes zerados: a textura está na **VRAM física** (`0x181BF880`) e a função `phys()` tratava como virtual linear todo endereço entre `0x14000000` e `0x1C000000` com página mapeada de mesmo
número; no X há uma página mapeada ali e a leitura ia para uma região zerada do FCRAM. Os registradores da GPU guardam endereços físicos, mas o Sun e o Moon os escrevem como virtuais (o heap linear deles passa de `0x18000000`, pela região
de aplicativo maior do `ExHeader`): a **primeira versão da correção, "VRAM sempre vence", apagou os quatro jogos de 7ª geração (tudo cinza `0x4D4D4D`)** e foi vista nas 24 capturas antes do commit. A regra final: um endereço dentro da VRAM física
vale como VRAM quando cai **fora do heap linear do aplicativo** (`0x14000000` mais o tamanho da região); dentro dele, vale o virtual mapeado, como antes, **salvo se o endereço está dentro de um alvo de renderização que a GPU já usou** (cor ou profundidade): o Sun e o Moon renderizam o modelo da conversa para alvos em VRAM física que depois são a textura da janela. Verificado: o teste dos dois casos (região de 64 e de 80 MiB) e a mutação
`gpu-textura-vram-vence`; as capturas de Sun, Moon, Ultra Sun e Ultra Moon ficaram iguais às de antes. **Efeito:** o quarto do X aparece **completo e iluminado** (cama de lençol azul, estante, janela com cortinas laranja, abajur, TV, console e
tapete), o Sycamore ganha a textura da camisa e da gravata, e o **Omega Ruby e o Alpha Sapphire passam do fundo preto para o Professor Birch no palco** sob o holofote ("My name is BIRCH.", quadro 1.499).
**Andar (5/11/2026, verificado só no quarto):** com os direcionais segurados por 90 quadros cada (para baixo, esquerda, para baixo, direita e para cima, a partir do quadro 10.000) o personagem **anda pelo quarto**, a câmera o segue e a cena rola
(estante, mesa com cadeira, escada, porta); sem entrada as capturas ficam **idênticas** (mesmo hash), e na última o espelho de pé mostra o **reflexo** do personagem (o efeito do módulo `DllUSMirror`). **Descer a escada e a sala (5/11/2026):** com uma sequência mais longa de direcionais e A (a cada 250 quadros, do quadro 10.000 ao 15.500) o personagem **desce a escada** e chega à sala, onde a Mãe fala "You sure slept well! All rested up from the move?" e depois
"Go have a look at yourself in the mirror, and change out of your pajamas." (a história de verdade, com as caixas de texto de 3D renderizadas; quadros 11.000 a 13.500). O espelho (o armário azul ao lado da escada) **não foi alcançado** em três tentativas
(o personagem fica no tapete diante da Mãe). **Falta:** chegar ao espelho (a troca de roupa, que é a criação do personagem), sair de casa e andar fora, e comparar com o Azahar. Comandos de serviço sem implementação nessa fase (todos com resposta de sucesso): `fs:file 0x0808` (Flush, 6 vezes)
e `0x080A`, `fs:USER 0x080D` (ControlArchive), `0x0861` e `0x0862`, `APT:U 0x43` (NotifyToWait) e `0x4B` (AppletUtility, 4 vezes), `gsp::Gpu 0x16` e `0x0B` (SetLcdForceBlack), `frd:u`, `boss:U` e `ndm:u`.
Ferramentas para continuar: `PN_DUMP`/`PN_DUMP_RANGE` e o `capstone` do venv (desmontar), `PN_WATCH` (quem escreve onde, inclusive o sistema), `--threads` e `--trace` (que imprime as criações de thread e os `ControlMemory`).

**Omega Ruby e Alpha Sapphire: o erro fatal depois do nome (5/11/2026).** Com o nome digitado pelo toque, o Omega Ruby chegava a um `err:f` (erro fatal do jogo) por volta do quadro 9.330. Duas coisas foram corrigidas, nesta ordem. (1) O motor guarda agora o ponteiro do anfitrião de cada página do espaço virtual (`hpg`), inclusive das páginas sem acesso: `ControlMemory` PROTECT com permissão nenhuma e de volta não perde mais o conteúdo da página (testado com ida e volta e com FREE; mutação `kernel-protect-perde-ponteiro`). (2) O `svcCreateMemoryBlock` estava com a **ordem dos registradores errada**: no kernel, `r0` é a permissão dos outros, `r1` o endereço, `r2` o tamanho, `r3` a permissão do processo e o identificador volta em `r1`; com o endereço de um trecho já mapeado o bloco passa a ser **uma visão da memória existente** (não aloca páginas novas do FCRAM). O programa de teste `k_memory_block` também usava a ordem errada e foi corrigido junto (mutação `kernel-shmem-aloca-novo`). O `err:f` ganhou diagnóstico legível: o Throw imprime tipo, resultado, endereço do programa, o texto, o comando bruto, o buffer, o quadro, o `lr` e a pilha (mutação `errf-resultado-errado`). **Verificado:** o Omega Ruby com A a cada 200 quadros e toque em (52, 146) e (270, 112), 12.400 quadros com `--clock`, **sem nenhum `err:f`**: passa do nome (tela preta no quadro 6.800), das cenas dentro do **caminhão de mudança** (caixas, um boneco, o aparelho amarelo na mão do jogador no quadro 8.000) e chega, no quadro 9.500, ao jogador de cabelo branco no caminhão sob a luz da porta, com o **AreaNav** (o mapa de Hoenn) na tela de baixo; **dali em diante a captura é idêntica** (mesmo SHA-256 nos quadros 9.500 a 12.390) enquanto o roteiro só aperta A: a cena espera o **movimento** do jogador. **Com os direcionais** (direita, cima, esquerda e baixo por 90 quadros a partir do 9.600, depois A e direita e cima por 200) as capturas mudam a cada passo: a porta do caminhão abre (quadro 10.200: o céu azul com uma nuvem e um rastro de avião, as árvores e a casa de Littleroot, o jogador de costas), o jogador desce e a **Mãe fala em Littleroot** diante do caminhão aberto, com as caixas ao fundo: "A! You're here at last!" (quadro 11.100) e "Wasn't it tough riding in the back of the bumpy moving truck all that way?" (quadro 12.390), com as caixas de texto de 3D renderizadas. **Mais adiante (A a cada 100 quadros depois do 10.400, até o 16.000):** a Mãe leva o jogador para dentro da casa ("The moving company's Pokémon even help with the unpacking and cleanup.", quadro 12.500), um Machoke da mudança carrega caixas na sala (quadro 13.500) e, **do quadro 14.000 em diante**, o jogador ganha o controle ao lado da Mãe, na sala de Littleroot, e a **tela de baixo volta com o AreaNav** ("Littleroot Town", o mapa de Hoenn com o ponto do jogador); a captura fica idêntica de 14.000 a 16.000, parada à espera de entrada. **A tela de baixo preta era o comportamento do jogo**, que a desliga nas cenas e a religa quando o jogador ganha o controle (o único `SetLcdForceBlack` chamado traz o parâmetro 0, ou seja, não força preto): não é defeito do motor, mas também não há comparação com o Azahar. **O Alpha Sapphire dá capturas idênticas às do Omega Ruby** (os mesmos 13 SHA-256 de 9.500 a 16.000), o que é esperado: a introdução é a mesma nos dois (as bases de 1.000 e 1.499 já coincidiam). **Falta:** andar fora da casa, a escolha do inicial e comparar com o Azahar.

Medido em 3/11/2026 (executável real em modo sem janela, A a cada 200 quadros, 12.000 quadros em 8,5 minutos com o pool de threads): a abertura passa pela fala do Professor Sycamore, pela pintura emoldurada e por "We live together…", e **depois não mostra mais nenhuma caixa de texto**. O que se sabe:

- A thread principal (prio 48) acorda uma vez por quadro (sincronizada pela thread 4, prio 26, que sinaliza o `ArbitrateAddress` a cada VBlank) e executa um quadro inteiro de lógica (~214 mil instruções, 13 mil endereços diferentes): o jogo **não está travado em espera**, está num estado de cena que não avança.
- Uma thread do pool (nº 66, prio 48) gira o tempo todo num laço de ~46 instruções, **sem nenhuma chamada de sistema** (`do { blx r1 } while ([sl+0x6c])`, chamando uma função em `0x110910` que lê as flags `0x5AF191..193` e `0x5D08ED`/`F4`/`F5`; todas valem 0). Ela gasta ~2,4 milhões de instruções por quadro e as duas threads de prio 49 criadas depois dela **nunca chegam a rodar**.
- Dar uma fatia às threads famintas (experimento descartável no `kernel.c`) **não** destrava a abertura: ela só muda de ritmo e para no mesmo ponto. O núcleo pedido na criação das threads é o padrão (-2, núcleo 0) e o processador ideal do ExHeader também é 0.
- **O som não é a causa** (medido em 3/11/2026, depois das quatro correções do DSP descritas em "Som"). Antes, o fluxo de música em AAC parava: só havia pedidos de decodificação na pré-carga (quadros 305 e ~522) e um por buffer consumido até o quadro ~534, o contador de buffers da voz (`0x640A30`, metade alta da palavra +4) ficava em 26, e a thread de som (6) não entregava mais buffers. Com a correção do ciclo das regiões o contador **cresce sem parar** (81 aos 600 quadros, 394 aos 1.000, 1.178 aos 2.000) e a música é reposta (muda, pois o AAC devolve silêncio), **e a abertura continua parando no mesmo ponto** ("…live and prosper.", conferido até o quadro 7.200, 24 capturas). A abertura chega a mostrar "Welcome to the world of Pokémon!", que antes nunca aparecia, mas o travamento é o mesmo.
- No Azahar, os mesmos endereços (`0x5D08E8..`, `0x5AF190..`, ponteiro `0x10D4DC`) têm os **mesmos valores** do nosso estado parado, então o estado ocioso do laço é igual ao do console de referência. Falta saber o que, no Azahar, faz a cena seguir (ele não pôde ser observado até lá: com o renderizador de software ele **cai** logo ao sair da tela de título, depois de um erro de FS, e com o Vulkan a memória de vídeo não é sincronizada com a CPU, então as capturas por RPC saem embaralhadas).

- O log do Azahar (3/11/2026, A a cada 3 s) dá a ordem em que o jogo carrega os módulos: `DllLangSelect` (3,6 s) → `DllTitle` + `DllBackGround` + `DllSequence` (29,8 s) → descarrega os três e carrega `DllIntro` (33,7 s) → **`DllStrInput` (a entrada de nome) aos 86,7 s**, ~53 s depois. No nosso motor o `DllStrInput` **nunca** é carregado (12.000 quadros). O endereço de cada módulo bate com o nosso.
- Com `enable_rpc_server` ligado e o Vulkan, a **memória** do jogo se lê bem no Azahar (só o vídeo não). Comparado o `.data/.bss` (`0x580000..0x700000`) do Azahar aos 85 s com o nosso estado parado: a tabela de **vozes de som** (registros de 0x6C bytes a partir de `0x6400DC`: volume 1,0, pan 0,7071) tem 11 vozes ativas no Azahar e 2 no nosso; a estrutura do pool de threads em `0x5D10D8` é quase igual nos dois; as flags que o laço da thread 66 lê valem 0 também no Azahar durante todo o intervalo. Nada disso aponta sozinho a causa.
- O Azahar devolve em `LoadCRO` um tamanho "corrigido" menor que o do módulo (`fixed_end` = fim das tabelas mantidas arredondado à página: para o `DllIntro`, `+0xE000` de `+0xF000`) e zera o resto, que no arquivo contém a tabela de relocações internas e a imagem inicial do `.data`. O nosso `ldr:ro` devolve o tamanho inteiro e não zera; não se mudou, porque o teste de `ldr:ro` mostra que o jogo recopia o `.data` da imagem e a mudança pode quebrá-lo.

- **Nem entrada nem relógio destravam** (5/11/2026, testado no X): com o jogo já parado (quadro 3.299), o **toque** no meio da tela de baixo e cada um dos **11 botões** (Start, B, X, Y, Select, as quatro
  direções, L e R), aplicados um de cada vez com 150 quadros entre eles, **não mudam o quadro seguinte** (o único quadro que muda é o da primeira medida, de `f4c495be…` para `e22c4887…`, o fim da caixa de texto,
  e isso também acontece nas execuções só com o A a cada 200 quadros: não é resposta ao toque). Com o relógio do console em 15/6/2026 09:00, 15/6/2026 21:30, 1/1/2000 e 31/12/2099, os quadros 3.000 e 5.000 são
  **idênticos** nas quatro e iguais ao estado parado das medidas anteriores: **a hora do dia não importa**. O jogo está num estado que não espera entrada: o que ele espera é um evento ou uma resposta
  assíncrona que não chega (compatível com o laço da thread 66 acima), e a causa continua sem ser achada.

- **O que cada thread faz no travamento** (5/11/2026; `--headless --threads` imprime a tabela no fim, e `--trace` anota cada `CreateThread` com o núcleo pedido). X parado (quadros 2.600 e 4.000, iguais): `t1` (a principal,
  prio 48) espera no árbitro `0x5ACCA4` e acorda a cada quadro; `t2` (prio 24) espera as notificações do `srv:`; `t3` (prio 47) espera as notificações do `APT:U` (e um evento que o jogo criou); `t4` (prio 26, a que sinaliza o VBlank) fica pronta; `t5` (prio 35) espera no árbitro `0x6480FC`;
  `t6` (prio 36) espera a **interrupção 2 do DSP** (o motor a sinaliza a cada quadro de áudio de 4,1 ms, então é a espera normal do quadro seguinte, não prova nada); **`t66` (prio 48) está sempre "pronta", girando; `t67` e `t68` (prio 49) foram criadas
  e nunca rodaram** (`pc` na entrada `0x132AA4`, `lr=0`). Todas as que esperam estão em esperas comuns de serviço; **as suspeitas são só a `t66` e as duas sem CPU**. No quadro 1.400 (antes de a caixa de texto sumir) só
  existe a `t66`: `t67` e `t68` aparecem depois. As threads do X pedem o núcleo `-2` (o do processo, 0 no motor) e a `t6` pede o 0. Pista aberta: o que deveria tirar a `t66` do laço (a flag `[sl+0x6c]`) é, talvez,
  trabalho das `t67` e `t68`, que ficam sem CPU por terem prioridade menor que a dela no mesmo núcleo; o experimento de dar fatia às threads famintas, feito antes, não destravou, então falta achar **quem** limpa essa flag. Outro teste, 5/11/2026: com **todas** as threads em "qualquer núcleo" (o motor tem dois núcleos e as famintas poderiam rodar em paralelo à `t66`; experimento
  temporário, revertido), o X para no **mesmo quadro** (`e22c4887…`): o núcleo pedido não é a causa.

- **O que se escreve na estrutura do pool (`0x5D10D8`) e nas flags** (5/11/2026; `PN_WATCH="lo-hi,..."` imprime cada escrita da CPU nas faixas, com quadro, thread, pc, lr e valor): (1) o endereço que a `t66`
  testa no laço, `[sl+0x6c] = 0x5D1144`, **não é uma flag: é um ponteiro de função (`0x0010D4DC`), escrito uma vez, no quadro 2** (`pc=0x10AB10`), e nunca mais; o laço é "chama o callback enquanto ele existir", e nada
  o zera; (2) a thread principal escreve um contador em `0x5D1140` todo quadro (1 a 10, depois 0, `pc=0x111F04` e `0x111F2C`); (3) as flags que a função da `t66` lê (`0x5AF190..193` e `0x5D08E8..F8`) só
  são escritas **nos primeiros 20 quadros**: o módulo de código em `0x324B74` (chamado de `0x430010` e de `0x1D662C`) posta os bits `04` e `02` em `0x5AF192` nos quadros 16 e 18, e `0x110934` e `0x127AE0` os consomem
  e zeram; depois disso **nada as escreve em 3.200 quadros**, então a cena não está posando os eventos que o laço processaria; (4) o X cria **67 threads**: 54 de prioridade 49 que rodam e terminam, `t65` e `t66`
  (prioridade 48) e, por último, `t67` e `t68` (49), que não rodam; todas pedem o núcleo `-2` (menos uma, que pede o 0); (5) amostrando o `pc` da thread principal no fim de cada fatia de um quadro parado, as amostras se
  espalham por dezenas de endereços (`0x48B9C4`, `0x183124`, `0x1943F4`, `0x144F58`, `0x152314`...): ela **executa o laço principal inteiro normalmente**, não gira num ponto, então a máquina de estados da abertura
  não avança por uma razão que está fora do que se mediu. Achar essa razão pede engenharia reversa da cena (o desmontador `capstone` está no venv de `build/tools/venv`).

**Próximos passos possíveis:** (1) obter uma captura de tela do Azahar na mesma cena (por exemplo, com o renderizador OpenGL e uma captura da janela ou do `--shot` dele, se houver); (2) achar o escritor dos bits de evento em `0x5AF192` (só se achou a função que os limpa, `0x127ACC`; o que os liga deve escrever por `strh`/`strex` ou por outro ponteiro); (3) comparar as threads criadas e as chamadas de serviço do X entre os dois motores.

### Onde cada jogo para

Medido em 29/10/2026 com as 8 ROMs reais (modo sem janela, de 1.500 a 4.600 quadros, A apertado a cada 150 a 200 quadros): **os 8 jogos passam da seleção
de idioma, gravam o save e entram na primeira cena do jogo**. Verificado a olho com `--shot`. O que se vê:

| Jogos | O que aparece | O que falta |
| --- | --- | --- |
| X e Y | a abertura inteira (a pintura emoldurada, a bola de Poké sobre o chão em grade, o Professor Sycamore falando e diante da porta), a escolha do nome pelo toque, o **quarto do jogador** (cama, estante, janela, TV, espelho com reflexo), o personagem **andando** (a câmera o segue), a **escada** e a **sala** com a Mãe falando ("Go have a look at yourself in the mirror, and change out of your pajamas."), com a tela de baixo do PSS; a tela de título tem o vídeo de abertura (Xerneas) na tela de baixo, a 30 quadros por segundo; o mundo roda a ~24 quadros/s | o fundo verde-água da tela de título (em cima) ainda sai preto; falta chegar ao espelho da sala (a troca de roupa), sair de casa e andar fora, e não há comparação de pixels com o Azahar nessas cenas. O Y dá as mesmas capturas do X. O antigo travamento depois de "We live together…" (quadro ~2.900) foi resolvido: veja "Travamento da abertura do X e do Y" |
| Omega Ruby e Alpha Sapphire | a apresentação do Birch: o **Professor Birch no palco** sob o holofote ("My name is BIRCH.", quadro 1.499, depois da correção do endereço de textura na VRAM: antes o fundo ficava preto) e, mais adiante (até o quadro 4.599), a floresta com "We humans live alongside Pokémon…", o Tropius e o céu com um pássaro, a 15 quadros/s; a tela de baixo fica preta nesses quadros | depois do nome e do caminhão de mudança (5/11/2026, Omega Ruby, 12.400 quadros, sem `err:f`) o jogador sai do caminhão e a **Mãe fala em Littleroot** ("A! You're here at last!", quadros 10.200 a 12.390, com os direcionais; só com A o jogo fica parado no AreaNav a partir do 9.500); a casa de Littleroot (a Mãe e um Machoke da mudança) e, no quadro 14.000, o jogador com o controle e o AreaNav na tela de baixo (a tela de baixo fica preta nas cenas, como no jogo); **o jogador anda pela casa** (6/11/2026: com os direcionais ele vai da Mãe até a mesa de jantar, com a cozinha, a TV e a escada à vista, quadro 14.800, e o A não muda mais a cena dali); o Alpha Sapphire dá as mesmas capturas; falta andar fora, a escolha do inicial e comparar com o Azahar |
| Sun, Moon, Ultra Sun e Ultra Moon | a cena do Professor Kukui até o nome do jogador (teclado na tela de baixo), agora com o **Professor Kukui na janela da conversa** (5/11/2026: de boné e óculos, com o laboratório ao fundo, animado; antes a janela ficava cinza `0x4D4D4D`), a 56 a 64 quadros/s | depois da pergunta da foto do Passaporte de Treinador ("So which photo should I use for your Trainer Passport?", que **não** bloqueia: com direcionais e A o jogo segue, medido em 5/11/2026) vêm a **escolha do avatar** (uma grade de 8 retratos na tela de cima, com o fundo de ondas) e "You OK with the one you chose, yeah?" com Yes/No (quadro 7.100). **Mais adiante (Sun, 5/11/2026, até o quadro 12.390):** "All right then, I'll let you spell out your name for me." e o teclado na tela de baixo (o A só digita "!" na tecla marcada, e o jogo recusa com "You can't enter that name."; o nome entra
pelo **toque**: a tecla `a` em (52, 144) e o Enter em (270, 112), a partir do quadro ~7.700, depois de o teclado aparecer), "So, you go by Aaa?" (Yes/No), a ligação do Kukui com o Rowlet e o retrato do avatar, e as cenas 3D de Alola: uma TV, uma revista aberta e a **Lillie correndo numa estufa
de vidro com palmeiras, céu com nuvens e vegetação** (3D com textura e transparência). **Depois (Sun, 6/11/2026, toque do nome em 7.700 e 7.900 e A a cada 250 quadros, até o quadro 20.000, sem `err:f`; capturas vistas nos quadros 13.000, 15.000, 16.000, 17.000, 18.000 e 19.990):** a estufa vista de cima (13.000), o **logotipo "Pokémon Sun — Presented by Game Freak"** com o sol e o céu ao fundo (15.000), a **vista aérea da ilha de Melemele** com o mar, a cratera e as casas (16.000), uma **casa de Alola à noite** com varanda, caixa de correio e palmeiras (17.000), a **Mãe com um Meowth** ("The first day spent under Alola's sun! It's so warm and bright here!", com a caixa de nome "Mom", 18.000) e o **quarto do jogador** (escrivaninha com um globo, livros e uma cadeira giratória, janelas com cortinas amarelas, quadro 19.990). **Suspeita, não investigada:** só na captura do quarto (as outras cenas vistas, inclusive a vista aérea e a Mãe, saem limpas) aparecem **listras verdes verticais finas** sobre a imagem inteira; pode ser um efeito do próprio jogo (raios de sol pelas janelas) ou erro de renderização (textura, mistura ou o filtro da cena), e **não há comparação com o Azahar** para dizer qual. A tela de baixo fica preta em todas essas cenas. Falta andar pelo mundo, sair de casa e uma batalha. Falta passar dessa abertura (o mundo, a casa). **As duas causas foram de endereçamento:** (1) o endereço do buffer de comandos do salto (`CMDBUF_JUMP`) é **virtual linear** nesses jogos e só se convertia como físico, então os desenhos do modelo se perdiam; (2) o alvo de renderização do modelo, em VRAM física (`0x18100000` e `0x18300000`), usado como textura da janela, caía no heap linear deles (região de 80 MiB) e era lido como virtual, o que deixava listras pontilhadas no lado esquerdo do Sun |

**O oráculo.** O Azahar 2124.3 (`E:\Emuladores\Azahar - 3DS`) roda os 8 jogos neste PC com o renderizador de software (`graphics_api=0` no
`qt-config.ini`) e o servidor RPC ligado (`enable_rpc_server=true`; só se pode ler a memória depois de a ROM carregar, ~5 s, senão ele cai). Com
`scripting/citra.py` lê-se qualquer endereço do processo, inclusive os quadros de vídeo (a memória compartilhada do GSP traz os endereços) e todo o
`.data`/`.bss`; as teclas vão por `PostMessage(WM_KEYDOWN)` à janela do Azahar (o foco do Windows bloqueia `SendInput`). **Comparando o `.data`/`.bss`
dos dois motores no mesmo ponto do jogo** achou-se, em poucos minutos, a causa de a câmera 3D virar NaN: o bloco `0x00050005` do `cfg:u` (ajustes da tela
estereoscópica, 8 floats) vinha zerado e o jogo divide por ele. Depois da correção os 8 jogos desenham modelos 3D sem NaN (antes, 99,9% dos vértices do X
saíam NaN a partir do quadro 400). A mesma comparação mostra que o `.text` e o `.rodata` carregados são idênticos aos do Azahar (4 a 9 páginas de 960
diferem, escritas pelo próprio jogo).

**Comparação de pixels.** Na tela de idioma do X (tela de cima, 400x240) o nosso quadro e o do Azahar diferem em 37.365 de 96.000 pixels (média de 3,6 níveis
por canal; 2.525 pixels acima de 32), mas os dois quadros **não estão na mesma fase da animação** (o Pikachu, as setas e o fundo se mexem), então o número
é um teto, não uma medida do erro do rasterizador. Para medir de verdade falta um quadro parado nos dois lados.

**Desempenho da GPU (3/11/2026).** O X anda a cerca de 25 quadros/s com o pool de threads (e a 9 quadros/s com uma thread só): o motor é **20 MIPS efetivos** contra os ~300 do interpretador no
benchmark, então a CPU do jogo não é o gargalo. Um amostrador de RIP no X (1.500 quadros da abertura, uma thread) mostrou **70% do tempo no pipeline de fragmentos** (combinador de textura 29%,
interpolação e testes 10%, amostragem de textura 12%, iluminação 13%), 9% na CPU do jogo, 6% em vértices e 3% em cópias. Quatro mudanças de resultado idêntico por construção levaram os 1.500 quadros de
**159,0 s para 131,1 s (−17,6%)** numa medição e de **180,4 s para 155,4 s (−13,9%)** noutra, com a máquina mais lenta: o ganho é de **14 a 18%**, conforme o estado da máquina: os parâmetros das luzes decodificados uma vez por desenho (`pica_light_prepare`; antes eram `ldexpf` e conversões a cada fragmento, 10,6% sozinhos), a mistura padrão com
alfa parcial calculada direto, o texel vizinho lido sem a repetição quando os quatro estão dentro da imagem, e a seleção dos operandos do combinador por ponteiro (sem inicializar 16 cores por fragmento).
Verificado: a captura do quadro 1499 do X e as 21 capturas dos outros 7 jogos (4.600 quadros) **idênticas byte a byte**, mais 18 mutações e 20 verificações novas. **Continua longe do tempo real**: o ganho das
threads (2,7×) bate com a lei de Amdahl para ~30% de trabalho serial (CPU, vértices e cópias), então o próximo ganho grande é **sobrepor a rasterização à CPU** (rasterização assíncrona, que precisa
sincronizar antes de qualquer leitura do alvo: cópias de tela e texturas renderizadas), uma mudança de arquitetura. Escrever esses testes também achou um **defeito do motor**: o cache de blocos de textura
tinha `largura × altura` entradas, mas cada bloco 8x8 guarda 64, então uma textura com largura ou altura que não é múltipla de 8 (2x2, 4x4, 16x4...) fazia a decodificação escrever fora do buffer e
**corromper o heap** (agora `blocos × 64`).

**Desempenho do mundo do X depois do salto de buffer (5/11/2026).** Com o 3D de fato desenhado, o X no mundo (quadros 9.000 a 10.000 do roteiro do nome, 8 threads) caiu para **14,2 quadros/s (70,2 ms)**. O `--tempos` ganhou
o tempo por tipo de comando GX, os fragmentos e desenhos por quadro e o tempo dentro dos desenhos (`PN_TEMPOS_FROM=N` mede só a partir do quadro N; `PN_THREADS=N` força o número de threads): **50 desenhos e 370 mil fragmentos por quadro**
(317 mil são a interface da tela de baixo: cerca de quatro camadas de fundo de tela cheia com textura ETC1 pequena), **26,1 ms em vértices e montagem** (uma thread só) e **44,6 ms em rasterização**. Três mudanças de resultado idêntico
(as capturas ficam byte a byte iguais): o shader de vértices roda em **blocos de 192 vértices no pool** (cada vértice é independente), a rasterização divide **só as linhas que os triângulos tocam** (o alvo do X tem 512 linhas e cada
tela usa parte delas) e **não acorda o pool** quando a área das caixas não passa de 4.096 pixels por faixa, e as faixas passam a ter **o mesmo trabalho estimado** (largura das caixas por linha) e não o mesmo número de linhas:
**70,2 → 45,3 → 42,9 ms por quadro (14 → 22 → 23 quadros/s)**, vértices 26,1 → 10,7 ms e rasterização 44,6 → 29,5 ms; depois, com o fragmento interpolando e lendo só o que o combinador usa (a cor só nos atalhos que a leem, as texturas só nas unidades em uso, a profundidade só com teste ligado), **41,9 ms (23,9 quadros/s)** e rasterização 28,1 ms. A soma dos tempos das faixas é 163 ms e a da mais lenta de cada desenho é 29 ms: com faixas ideais seriam ~20 ms.
**Medido e descartado:** um pool com giro curto antes de dormir (hipótese: a latência de acordar uma thread no Windows custava mais que a rasterização de um desenho pequeno) **não deu ganho** (44,5 contra 45,3 ms) e foi revertido.
**O que não se explica:** a soma das faixas com 8 threads (163 ms) é maior que a rasterização com uma thread só (97 ms); as threads rendem menos por unidade de trabalho (frequência com todos os núcleos ativos, caches e memória compartilhados;
as medidas com 1, 2, 4 e 8 threads, 97,2, 91,1, 58,1 e 33,8 ms, **não são limpas**: as de 1, 2 e 4 rodaram ao mesmo tempo). **Perfil de uma thread** (X até o quadro 6.100, instrumentado por ciclos): **838 ciclos por pixel sombreado**,
dos quais o combinador de textura 557 (a amostragem de textura 202 e o resto do combinador 355), 280 em interpolação, testes e escrita, e 39 na varredura. **Próximos ganhos possíveis, nenhum feito:** especializar o combinador (os casos
de 1 a 3 estágios), teste de profundidade antes do sombreamento quando não há teste de alfa, e menos camadas de fundo (nenhuma forma de saber se uma camada será coberta). Meta de 30 quadros/s no mundo: **não atingida**.

Outros defeitos achados nessa rodada (corrigidos): o `y2r:u` usava os números de comando errados para largura, linhas e alfa e ignorava os
intervalos entre os pedaços da transferência (as imagens saíam listradas); a tabela de threads (64) enchia no X porque as threads terminadas nunca
liberavam a vaga (o jogo cria uma por tarefa e parava num `Break`).

## Fases 4 a 6: GPU, som e frontend

**GPU (`pica.c`, `gpu.c`)**: a lista de comandos do PICA200 (cabeçalho de 32 bits, máscara de bytes, escrita consecutiva), o carregador de atributos,
o shader de vértices completo, o recorte, a rasterização com interpolação em perspectiva, 11 formatos de textura mais ETC1/ETC1A4 (com cache de
blocos 8x8), o combinador de 6 estágios (aritmética inteira de 8 bits), alfa, estêncil, profundidade, mistura e operação lógica, e a inversão
vertical do framebuffer. MemoryFill, DisplayTransfer, TextureCopy e RequestDma ficam em `gpu.c`. A rasterização roda em faixas em paralelo por um pool
de threads que o frontend injeta (`n->parallel_for`); o resultado é idêntico com e sem as threads (verificado). **Iluminação por fragmento** (`pica_light.c`, 3/11/2026): luzes direcionais e posicionais, difusa, ambiente, as tabelas D0, D1, Fresnel, reflexão RGB,
spot e atenuação com a interpolação do hardware, as oito configurações, fatores geométricos, dois lados e o quatérnion; entra no combinador como as cores
primária e secundária do fragmento. **Sem** sombras e **sem mapa de normais** (bump). **Shader de geometria** (3/11/2026): unidade própria (registradores 0x280 a 0x2AD, com programa, descritores e uniformes separados
dos do shader de vértices), ligada por `0x229` (bits 0-1 = 2), com `SETEMIT` e `EMIT`: o vértice de destino, a flag de primitiva e o bit que inverte o sentido da face.
O **modo ponto** (um disparo por vértice de entrada) é o que o X, o Y, o Omega Ruby e o Alpha Sapphire usam e está coberto por teste; nos modos de primitiva variável e fixa o hardware
entrega os vértices em registradores de uniforme, e o que há aqui (registradores de entrada) é uma aproximação **sem verificação e provavelmente errada**: nenhum jogo os usou. **Não implementados:** névoa, gás, sombras, LOD/mipmaps,
texturas procedurais e cubemaps.

**Levantamento de uso da GPU (3/11/2026).** Antes de implementar os recursos que faltam, contei o que os jogos pedem: os 8 jogos rodaram 3.000 quadros (A a cada 200, `--clock` fixo, `--trace`) e se
contaram os valores distintos dos registradores do rastro de cada desenho (46.664 desenhos no X, 46.488 no Y, 39.265 no Omega Ruby, 39.763 no Alpha Sapphire, 29.077 no Sun e no Moon, 33.164 no Ultra Sun
e no Ultra Moon). **O modo de névoa (bits 0 a 2 do registrador `0xE0`) é 0 em todos eles**: névoa e gás não são usados nas introduções. **A iluminação por fragmento só aparece no X e no Y** (13.380
desenhos, 29%; o mesmo número de desenhos tem `cull=2`). Os desenhos de sombra, mapa de normais e cubemap **não foram contados** (o rastro não imprime esses registradores) e **só as introduções foram vistas**: o mundo, as
batalhas e os menus podem pedir outros recursos, então isto serve para ordenar o trabalho, não para descartar nada. Também chama a atenção a parcela de desenhos **sem nenhum fragmento**: 28% no X e no Y, 14% no Omega Ruby, 13% no Alpha Sapphire, 20% no Sun e no Moon e 14% no Ultra Sun e no Ultra Moon. No X e no Y o total (13.027 e 13.018) é próximo ao de desenhos com iluminação (13.380); no desenho 8 do quadro 1500 do X os vértices têm osso 0 e a matriz do osso 0 só tem translação (a peça está escondida), então **zero fragmentos ali é o esperado** e não prova que falte um modelo (veja a pendência do X e do Y); no Omega Ruby e no Sun os grupos mais frequentes são quadros pequenos de interface (6 vértices, texturas de 64x64 a 128x128), que podem ser legítimos (alfa zero, fora do recorte); não os conferi um a um.

**Cobertura de testes (4/11/2026, `systems/3ds/scripts/cobertura.sh`).** O `engine_test` (sem o `main.c`, que depende do SDL, e sem as ROMs de jogo) executa cerca de **93% das 5.027 linhas** dos
16 módulos do motor (eram 89% em 3/11). Por módulo:

| módulo | linhas | ramos |
| --- | --- | --- |
| `loader` | 100,0% de 218 | 100,0% de 220 |
| `y2r` | 100,0% de 100 | 90,2% de 143 |
| `sys` | 99,0% de 99 | 100,0% de 68 |
| `dsp` | 98,9% de 184 | 90,4% de 208 |
| `script` | 98,6% de 290 | 98,6% de 413 |
| `kernel` | 96,2% de 470 | 91,3% de 600 |
| `vfp` | 95,3% de 233 | 92,1% de 329 |
| `romfs_build` | 93,9% de 99 | 87,5% de 64 |
| `mem` | 93,8% de 97 | 97,0% de 66 |
| `gpu` | 93,6% de 109 | 88,5% de 156 |
| `services` | 93,2% de 766 | 94,4% de 568 |
| `fs_save` | 92,0% de 263 | 92,3% de 313 |
| `pica` | 90,7% de 860 | 88,3% de 1.200 |
| `pica_light` | 90,6% de 128 | 85,0% de 147 |
| `arm11` | 90,2% de 882 | 70,4% de 5.157 |
| `ro` | 87,8% de 229 | 82,1% de 257 |

Os ramos do `arm11.c` aparecem baixos porque as tabelas de decodificação são macros que o `gcov` conta uma vez por instrução; as linhas são a medida que vale. **Meta proposta: 90% das linhas por módulo,
e 15 dos 16 a cumprem.** O `ro` (87,8%) é o único abaixo: o que sobra nele são as mensagens do `--trace` e a entrega de símbolos anônimos ao módulo estático (`H_STATA`), cuja semântica nenhum teste verifica.
O que subiu em 4/11/2026 foi o `kernel` (de 83% para 96%, com programas de SVC escritos à mão), o `vfp` (de 85% para 95%, com o lote de dupla precisão), o `gpu` (de 82% para 94%, com o fuzz e o teste
de transferência), o `y2r` (de 88% para 100%), o `ro` (de 78% para 88%) e o `arm11` (de 84% para 90%, com os lotes de memória, saturação, SIMD e Thumb). Linha executada **não** quer dizer verificada: o que
garante o resultado são as asserções e as mutações, e a cobertura só mostra onde nenhum teste passa.

**Chamadas sem implementação (3/11/2026).** Para a auditoria de serviços o motor anota **cada comando de serviço (ou `svc`) que o jogo chama e ele só responde com sucesso**, com a contagem (antes só
guardava o último), e imprime a lista no fim do `--headless` (`svc_miss` e `svc_miss_report`). Nos 3.000 primeiros quadros dos 8 jogos (A a cada 200) a lista tem de 26 a 29 linhas e é quase a mesma em todos:
**nenhum serviço que não existe foi pedido e nenhum `svc` sem implementação foi chamado.** Em volume, quase tudo são chamadas por quadro: o `gsp::Gpu` `0x0008` (1.500 a 2.100 vezes) e o `dsp::DSP` `0x0013` e
`0x0014` (2.200 e 4.200 vezes no X e no Y; só o `0x0013`, 360 a 420 vezes, nos outros), que **provavelmente** são operações de cache (a memória do motor é coerente, então não há o que fazer; é a numeração que conheço do 3dbrew, **não conferida no Azahar**). O resto são
chamadas únicas de inicialização: `ndm:u` (`0006`, `0007`, `0014`), `boss:U` (`0001`, `0003`, `002F`, `0030`), `frd:u` (`0008`, `0011`, `0017`, `0032`), `APT` (`0043`, `004B`, e `0055` no Omega Ruby, no
Alpha Sapphire e nos de Alola), `fs:USER` (`0861`, `0862`, `080D`), `fs:file` (`0808`, `080A`), `ldr:ro` `0002` e `dsp::DSP` `0007` e `0017`. Só no X e no Y aparece o `y2r:u` (`000D` 81 a 82 vezes,
`002B` e `002C`) e só no Sun, no Moon, no Ultra Sun e no Ultra Moon o `gsp::Gpu` `001F` (178 a 218 vezes). **Falta decidir cada uma** (implementar ou documentar o porquê de o stub bastar), o que
pede o nome e o efeito do comando no Azahar; isto cobre só as introduções, e o mundo e as batalhas devem chamar outros.

**Som (`dsp.c`)**: o DSP em alto nível roda a cada 160 amostras (32.728 Hz): 24 fontes, PCM8, PCM16 e ADPCM, fila de buffers (até 32), laço, ganhos e
interpolação linear, **filtros por fonte** (o simples, de um polo, em Q15, e o biquad em Q14; 6/11/2026), volume mestre. **Sem** reverb, atraso, compressor e **sem decodificador AAC**. **O que os jogos pedem ao DSP (medido em 6/11/2026, 6.000 quadros de cada um dos 8 jogos, `PN_DSPSTAT=1`):** nenhuma fonte ativa teve ganho nos dois barramentos auxiliares (por onde o reverb e o atraso recebem som), então esses efeitos não têm entrada nas introduções; o X, o Y, o Omega Ruby e o Alpha Sapphire nunca escrevem configuração de filtro; o Sun, o Moon e os dois Ultra escrevem (no Sun, 22 vezes: em 18 ligam os dois filtros numa fonte e em 4 só o biquad). Os formatos saem dos próprios dados: no filtro simples `b0 + a1 = 32767` (ganho 1 em frequência zero, Q15: um passa-baixas de uns 1,9 kHz) e no biquad o numerador é (g, −2g, g) e `a1` passa de 1,9 (só cabe em Q14: um passa-altas de uns 230 Hz), com os polos estáveis; juntos formam um passa-faixa. Onde ficam na configuração da fonte: o campo de filtros ligados em `+58` (bit 0 o simples, bit 1 o biquad), o simples em `+60` e `+62` e o biquad de `+64` a `+72` (a2, a1, b2, b1, b0), com os bits 22, 23 e 24 de "sujo". **Testado** contra a recorrência escrita no `engine_test` (6 casos, 9 verificações novas) e contra duas propriedades que não dependem do código (o passa-baixas deixa passar a entrada constante; o passa-altas a zera). **Não verificado:** a ordem dos dois filtros e o arredondamento contra o Azahar, e o efeito audível (o som nunca foi ouvido). As 14 mutações `dsp-filtro-*` estão escritas e têm texto único, mas **ainda não foram rodadas** (a rodada foi interrompida por falta de memória). Quatro correções de 3/11/2026, achadas ao ver o X e o Y parados:
(1) **os campos de 32 bits das estruturas compartilhadas** (endereço e tamanho dos buffers, posição de reprodução) têm as **duas metades de 16 bits trocadas** no hardware ("u32_dsp": o
endereço `0x235398A0` aparece como `0x98A02353`); o motor os lia como inteiros comuns, então os endereços dos jogos saíam inválidos e **os buffers de som reais eram descartados** (os testes
sintéticos escreviam no mesmo formato que liam e passavam); (2) o **estado de buffer** segue o do Azahar: o `current_buffer_id` é o buffer que toca, o `last_buffer_id` vale 0 enquanto a fila anda e
passa a ser o do último terminado quando ela esvazia (e o buffer atual volta a 0), o aviso de mudança só sobe no primeiro início de um buffer **da fila** (nem o embutido nem a repetição de um laço)
e ao esvaziar a fila, e a posição informada é a **dentro do buffer atual**; (3) o **pipe binário (canal 3)** responde ao pedido de 0x20 bytes do decodificador AAC (que as músicas do X e do Y usam):
inicialização e demais comandos dão sucesso, a decodificação devolve o quadro padrão (48 kHz, 2 canais, tamanho do pedido, 1.024 amostras) com **silêncio** nas duas saídas; um codec desconhecido
responde erro. O formato da mensagem vem da definição pública do protocolo; **a música do jogo sai muda** até haver um decodificador de verdade; (4) o **ciclo das duas regiões** da memória compartilhada: o DSP lê a região de contador maior (a que o jogo publicou), escreve a
saída na outra e **processa todas as fontes a cada tick**, tenha o jogo publicado região nova ou não, e **não escreve o contador de quadros** (quem o incrementa é o jogo, ao gravar a configuração
do quadro seguinte na região que o DSP acabou de preencher). O motor fazia o contrário (escrevia contador + 1 e, nos ticks sem região nova, devolvia silêncio sem avançar as fontes), então o jogo
só publicava a cada dois ticks e perdia os avisos de troca de buffer. Na janela o som vai ao dispositivo SDL com volume, reamostrador no
turbo e sincronia pelo áudio; no modo `--headless`, `--wav arquivo.wav` grava o som.

**Frontend (`main.c`; a posição das telas, o filtro e o ritmo vêm do código comum: `layout.c`, `view.c` e `pace.c`)**: janela com as duas telas (empilhadas 400x480, lado a lado 720x240 ou tela grande 560x240, com troca das telas e o toque na tela de baixo onde ela estiver), menu comum, turbo, mouse como toque, o
analógico esquerdo como círculo analógico (as teclas I/K/J/L inclinam o círculo por inteiro), controles, saves e `--headless` com `--press`,
`--touch`, `--shot`, `--wav`, `--perfil`, `--clock`, `--lang` (o idioma do console, só na sessão: `ja en fr de it es zh ko nl pt ru tw`; o padrão é o inglês; **a região do console acompanha o idioma**: `ja` Japão, `ko` Coreia, `zh` China, `tw` Taiwan, `de it nl ru` Europa e o resto as Américas, porque o Sun ignora o japonês, o coreano e os chineses numa região americana) e `--trace`.

**Roteiro de jogo (`script.c`; `--headless --roteiro ARQ.txt [--falha TELA.ppm]`)**: o `--press` por número de quadro desalinha a cada ajuste de ritmo (depois da correção do DSP o diálogo do Sun
passou a andar em outro compasso), então o roteiro é uma lista de **passos**, cada um com a condição que o encerra e o que apertar enquanto espera (`aperta`, `toca`, `spam`). As condições são a
**memória do jogo** (`mem ENDEREÇO ==|!=|>=|<=|& VALOR [MÁSCARA]`), um **recorte da tela** comparado com o de um `--shot` de referência (`tela REF.ppm X Y L A TOL`, diferença média por canal),
**tela parada** por N quadros, **tela que mudou** desde o início do passo e **quadros** no passo; `nao` inverte qualquer uma. Cada passo tem um limite (600 quadros por padrão): se estoura, o passo
falha, o programa sai com 1, a tela vai para o arquivo de `--falha` e o relatório diz o passo, a condição e o valor lido. Sai também a lista dos passos feitos e os quadros de cada um, que é o número
para acompanhar ("etapas alcançadas / total") em vez de olhar capturas. O formato completo está em `systems/3ds/src/script.h` e há um exemplo em `systems/3ds/scripts/exemplo-roteiro.txt`. As
referências de imagem são capturas do jogo e **ficam fora do repositório** (`3ds/roteiros/`, ignorada junto com as ROMs); as do motor medem avanço e regressão, **não igualdade com o Azahar**.
Verificado com 57 verificações no `engine_test` (fonte falsa de memória e de tela) e 43 mutações `script-*`.
**Primeira medição (3/11/2026, X, `--clock 2026-01-15T12:00`):** o roteiro `3ds/roteiros/X/abertura.txt` (cinco passos: três falas conferidas por recorte da caixa, a caixa que fecha e a que abre) chega a
**4 de 5 passos** (909, 320, 970 e 8 quadros) e **falha no quinto, a caixa que deveria abrir depois de "We live together…"**, com a tela de falha igual à do travamento descrito acima; duas execuções com
o mesmo relógio deram os mesmos quadros por passo e a mesma tela de falha (0 bytes de diferença). É o travamento do X virado em teste que roda sozinho, sem olhar capturas.

**Serviços acrescentados depois da fase 3**: `fs:USER` com `SaveData`, `ExtSaveData`, `SystemSaveData` e `SDMC` graváveis (uma árvore em memória
gravada num arquivo só); arquivos de títulos do sistema por um RomFS sintético (`romfs_build.c`); `y2r:u` (YUV para RGB, BT.601, saída linear ou em
blocos 8x8); `ldr:ro` com as relocações também na cópia original do segmento de dados.

## O que não existe

- Névoa, gás, sombras, mapa de normais (bump), LOD e texturas procedurais do PICA, e os modos de primitiva variável e fixa do shader de geometria: as cenas 3D que dependerem deles sairão
  diferentes do console. Nenhum jogo foi levado além da seleção de idioma, então não se sabe ainda quais deles cada cena usa.
- **Cenas que ainda saem erradas** (veja "Onde cada jogo para"): os modelos 3D com iluminação do X e do Y (talvez o Professor Sycamore, **não confirmado**, e o fundo da tela de título), a cena de
  abertura do Omega Ruby e do Alpha Sapphire (o Birch no palco) e a janela do Professor Kukui nos jogos de 7ª geração.
  **Achado de 3/11/2026 (corrigido):** o rasterizador descartava as faces do lado errado, porque o sentido do culling estava ao contrário (`edge()` devolve o negativo do
  produto vetorial, então `area > 0` é sentido horário e o código mantinha o oposto do que o registrador pede). Como quase todo modelo 3D do X e do Y usa `cull=2`
  (manter anti-horário) e só os logotipos e a bola usam `cull=0`, a cena 3D inteira sumia: eram cerca de 8.600 desenhos com zero fragmentos num quadro de 2.000. Com
  a correção aparecem o chão em grade e a cúpula da abertura do X e do Y (conferido a olho contra o Azahar), e o `engine_test` tem seis casos de culling (horário,
  anti-horário e sem culling nos três modos) e duas mutações (`pica-culling-horario` e `pica-culling-antihorario`). **Sobre as hipóteses anteriores:** a medida de que
  a lista do Azahar tem "um desenho a mais" ainda vale (a lista do Azahar tem um primeiro desenho de 512x256 com a constante `0x00FFFFFF` que a nossa não emite), mas o
  fundo preto do título não se explica só por ela: uma parte grande vinha do culling. O que falta nos modelos do X e do Y é o shader de vértices ter os dados certos (os
  desenhos com `light=1` ainda têm muitos casos de zero fragmentos) e a iluminação por fragmento.
  Os vídeos funcionam desde que o motor passou a tratar o **modo imediato do PICA** (vértices pelos registradores de atributo fixo, índice 15).
- Referência de pixels e de som contra o Citra: o core libretro precisa de contexto OpenGL, que o harness de teste ainda não cria. O critério de
  "0 pixels de diferença" do plano **não foi medido**; o renderizador de software e o do Citra (OpenGL) nem teriam como bater bit a bit.
- Efeitos do DSP (reverb, atraso, compressor) e AAC; câmera, microfone, giroscópio, acelerômetro, StreetPass e Wi-Fi.
- Linux: o aplicativo compila e roda em modo `--headless` (GCC 13 no WSL, com o SDL2 compilado localmente só com drivers `dummy`; 24 capturas idênticas às do Windows, ASan, UBSan e TSan limpos; veja "Testes e como rodar"). **Não foram conferidos** janela e som de verdade em Linux; o AppImage só foi montado para o X (veja "Empacotamento").
- AppImage dos jogos de 3DS (`make appimages` e `make capturas` pulam o 3DS). O `.exe` do Windows existe e os oito foram empacotados e abertos em modo sem janela (veja "Empacotamento").
- CPU: 1,2 a 1,3x um núcleo do 3DS (meta de 1,5x não atingida).

## Roteiro

| Fase | O quê | Estado |
| --- | --- | --- |
| 0 | pastas, imagens, leitor da ROM, testes | **feita (28/10/2026)** |
| 1 | CPU ARM11 e VFP | **feita**; G1: 1,2 a 1,3x um núcleo, **abaixo da meta de 1,5x**, veja acima |
| 2 | memória e kernel HLE | **feita** |
| 3 | serviços | **feita para o que os 8 jogos pedem até a seleção de idioma**; o resto depende das fases seguintes dos jogos |
| 4 | GPU PICA200 em software | **parcial**: veja "Fases 4 a 6" (faltam iluminação, névoa e o resto) |
| 5 | som (DSP em alto nível) | **parcial**: sem efeitos e sem AAC; **nunca ouvido com a música de um jogo** (só testes sintéticos) |
| 6 | frontend: janela, controles, toque, menu, configurações, save | **feita**; testada por `input_test` (sem janela de verdade: driver de vídeo `dummy`) |
| 7 | compatibilidade jogo a jogo (X, Y, OR, AS, S, M, US, UM) | **parcial**: todos na seleção de idioma; Sun parada numa cena cinza |
| 8 | AppImage e `.exe`, capturas, mutações comuns, sanitizadores | **parcial**: `.exe` do Windows (os 8 testados sem janela), capturas por cena (também em Linux, idênticas), mutações, UBSan, e ASan, LeakSanitizer e TSan em Linux; o AppImage do X foi montado e abre em Linux, faltam os outros sete e a abertura com FUSE |

## Empacotamento

As ROMs têm de 2 a 4 GiB. O AppImage vai comprimir (squashfs com zstd) e o jogo lê direto do arquivo montado (**feito só para o X**, em 5/11/2026: 59 s e 1,37 GB para a imagem de 2 GiB, a captura do quadro 299 igual à do Windows com `--appimage-extract-and-run`; os outros sete e a abertura com FUSE não foram feitos).

**`.exe` do Windows (feito em 5/11/2026).** Ele não extrai nada: o `windows.sh` embute só a parte da imagem até o fim da última partição da tabela do NCSD (o preenchimento
depois dela fica de fora; os oito `.exe` ficam entre 1,71 e 3,49 GiB) e a identificação do trailer é o SHA-256 do cabeçalho de 16 KiB mais o tamanho, sem ler os gigabytes. Ao abrir,
o `winpack.c` roda o motor com `<o próprio .exe> --rom-offset N --rom-size M --save <save>`, e a `RomSource` lê por `fseek` de 64 bits de dentro do `.exe`; nada vai para
`%LOCALAPPDATA%`, então a ROM ocupa o disco uma vez só. `make windows-exes-3ds` monta os oito; `make windows-exes`, `make appimages` e `make capturas` pulam o 3DS (`GAMES_PKG`
no `Makefile`), porque cada `.exe` tem alguns gigabytes.

- **Verificado:** o X (1,71 GiB) e o Sun (3,04 GiB, com posições bem acima de 2^31) empacotados e abertos com `--headless --frames`, com `APPDATA` e `LOCALAPPDATA` de uma pasta de
  rascunho: a captura do último quadro (X no 299º, Sun no 399º) tem o **mesmo SHA-256** da execução direta da ROM, o save do X (com `--clock` fixo) também, nada foi extraído e
  o save foi para a pasta certa. Um arquivo composto (1 MiB de lixo antes, ROM cortada e uma cauda depois) com `--rom-offset` e `--rom-size` dá a mesma captura e o mesmo save.
- **Verificado também (5/11/2026):** Em 5/11/2026 foram empacotados e abertos também o Y (1,72 GiB), o Omega Ruby e o Alpha Sapphire (1,80 GiB), o Moon (3,03 GiB), o Ultra Sun (3,48 GiB) e o Ultra Moon (3,50 GiB, o maior, abaixo de 4 GiB): a captura do quadro 299 do `.exe` é **igual** à da execução direta da ROM nos seis. Foram empacotados com o mesmo bloco do `windows.sh`, fora de `dist/` (para não sobrescrever o `PokemonY.exe` antigo de 3/11, que já existia em `Pokemon-Y/dist/`), e abertos com `APPDATA` e `LOCALAPPDATA` de rascunho: nada foi criado no Menu Iniciar nem no `AppData` reais.
- **Não verificado:** abrir o `.exe` com janela de verdade por duplo clique, SmartScreen e antivírus com um PE desse tamanho, e o pareamento do `--integrate` com a pasta do Menu Iniciar do usuário (não rodado de propósito: criaria atalhos reais).

## Licença e conteúdo proibido (levantamento de 5/11/2026)

Feito por busca de texto no que o git versiona (`git ls-files` e `git grep`), não por revisão jurídica nem por comparação de similaridade de código:

- **Nenhum arquivo da Nintendo ou de jogo.** Não há ROM, imagem de cartucho, CIA, 3DSX ou CXI, nem extensão de chave, firmware ou boot ROM entre os arquivos versionados; `git grep` não acha nomes de chave
  (`keyX`, `keyY`, `normalkey`, `boot9`, `otp`, `movable.sed`) nem constante hexadecimal de 128 bits no motor e no código comum; o motor **recusa** imagem criptografada, então não precisa de chave. Também não há
  captura de tela nem áudio fora das pastas de ícones; o que se guarda das capturas são só os hashes (`docs/referencia/SHA256SUMS-3ds`).
- **Fonte e arquivos de sistema são nossos.** A fonte do sistema (BCFNT) é uma fonte mínima montada em código (`build_min_bcfnt`, em `services.c`), e os RomFS dos títulos de sistema são sintéticos, montados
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
make test SYS=3ds                       # engine_test (2.332 programas e as demais verificações: 14.175 com a ROM do X visível e algumas a menos sem ela) e input_test (precisa do SDL2)
common/scripts/mutation-check.py 3ds    # verificação por mutação (637 defeitos plantados; veja abaixo o que foi repetido)
make capturas-3ds                       # compila o X e confere as 24 capturas dos 8 jogos contra docs/referencia/SHA256SUMS-3ds (só vale na mesma plataforma e compilador)
sh systems/3ds/scripts/cobertura.sh     # cobertura de linhas e de ramos por módulo, medida pelo engine_test com o gcov (veja "Cobertura de testes")
sh systems/3ds/scripts/sanitizadores-linux.sh asan   # só Linux: asan, ubsan, tsan ou thr (rasterização em threads reais); o resultado está abaixo
sh systems/3ds/scripts/ubsan.sh         # engine_test com o UBSan (comportamento indefinido); no MinGW-w64 roda em modo armadilha e traduz o endereço (detalhes em nintendo-3ds-pendencias.md)
python3 systems/3ds/scripts/gen-test-progs.py   # só se mudar os programas (precisa de keystone-engine)
```

**Linux, ASan, LeakSanitizer e TSan (5/11/2026).** O WSL deste PC passou a funcionar (Ubuntu 24.04, GCC 13.3, `libasan`, `libubsan` e `libtsan`; sem `sudo`, então nada foi instalado, e sem o `libsdl2-dev`, então
só o `engine_test` roda lá, não o aplicativo). `systems/3ds/scripts/sanitizadores-linux.sh asan|ubsan|tsan|thr` compila e roda o `engine_test` com cada sanitizador. **O que o `engine_test` achou em Linux:**
(1) **um uso depois de liberar no motor**, em `n3ds_free`, num fuzz do IPC: o motor guarda ponteiros para eventos que também estão na tabela de handles do jogo (o semáforo do DSP, o evento do Y2R, as notificações
do srv, os eventos do APT, do GSP, do HID e do pipe do DSP) e descartava a referência do motor; se o jogo pedisse o mesmo evento de novo e fechasse um handle, o objeto era liberado com o ponteiro do motor ainda apontando
para ele (**corrigido**: cada ponteiro tem a sua referência, `kobj_keep`, e `n3ds_free` as solta; 5 mutações `*-referencia-do-motor`); (2) `process_obj` e `reslimit_obj` **vazavam** em cada `n3ds_init` (corrigido);
(3) três defeitos só do teste: o fuzz do IPC passava 64 palavras de comando quando o motor usa 80 (com os buffers estáticos), um caso do `MSR CPSR_f` declarava uma expectativa a mais do que tinha e o teste não liberava
o que criava. **Resultado depois das correções:** ASan, UBSan e LeakSanitizer sem nenhum erro nem vazamento no `engine_test` (14.153 verificações sem ROM e 14.164 com a ROM do X visível, o mesmo número do Windows) e em **8 sementes de fuzz** (`FUZZ_SEED` de 1 a 8,
`FUZZ_IN=2000`, `FUZZ_TIMES=3`); o **TSan, com a rasterização em 4 threads de verdade** (modo `PN_THREAD_TEST` do teste, que roda todos os desenhos e o fuzz da GPU em threads), **sem nenhuma corrida de dados**; e as mesmas
verificações passam com as threads sem sanitizador (a rasterização em faixas dá o mesmo que em série). O TSan do GCC 13 recusa o mapeamento aleatório de endereços de kernels novos: o script usa `setarch -R`,
que não precisa de root. **Repetido depois do shader de vértices em blocos paralelos (5/11/2026):** TSan com 4 threads de verdade (14.178 verificações, nenhuma corrida de dados), o modo `thr` (14.179) e ASan, UBSan e LeakSanitizer (14.179, sem vazamento), todos com 0 falhas; o teste novo de 900 vértices com blocos em ordem inversa exercita os blocos de vértices e as faixas. **O aplicativo inteiro, em Linux (5/11/2026).** Compila sem avisos (GCC 13.3) contra o SDL2 2.30.11 compilado do código-fonte oficial só com os drivers `dummy`, dentro do diretório do usuário e sem root
(`systems/3ds/scripts/sdl2-linux-local.sh`; o hash do tarball está fixado no script e foi o mesmo em duas baixadas, mas não há fonte independente para ele). O `make test SYS=3ds` completo passa (o `engine_test` com
14.153 verificações sem ROM e o `input_test`), o aplicativo abre as ROMs reais, e **as 24 capturas dos 8 jogos saem idênticas, byte a byte, à base do Windows** (GCC 13 com `-O1` em Linux contra o GCC do MinGW-w64
com `-O2`): o que o motor desenha não depende da plataforma nem do nível de otimização. Sob **ASan e UBSan** os 8 jogos rodaram 1.500 quadros cada sem nenhum erro (com as mesmas 24 imagens); sob o **TSan**,
com o pool de threads de rasterização do SDL, o X e o Sun rodaram 400 quadros cada sem nenhum aviso. **Não verificado:** janela e som de verdade em Linux (o SDL local só tem os drivers `dummy`), o AppImage, mais
de 400 quadros sob o TSan (o X leva 5 minutos nisso), os vazamentos do aplicativo (o LeakSanitizer só roda no `engine_test`) e a mesma conferência com um compilador diferente do GCC.

**Mutações:** a rodada completa de 3/11/2026 plantou **333 defeitos e pegou os 333**, sem escapes e sem mutações recusadas. Depois dela entraram as mutações do DSP, do roteiro, do shader, do loader, de `--lang`, do
código otimizado da GPU e, em 4/11/2026, as dos lotes aleatórios (carga e gravação, saturação, SIMD, Thumb, VFP de dupla precisão), do kernel, do Y2R e do carregador de módulos. **Em 4/11/2026 a rodada completa foi
repetida numa cópia do repositório com as 429 mutações de então: 424 pegas, 4 recusadas e 1 escape.** As recusadas (`codigo-de-timeout`, `cfg-idioma`, `fs-nao-encontrado` e `pica-logica-copia`) mudavam um texto
que as otimizações da GPU, o `--lang` e o registro de chamadas faltantes tinham reescrito; o escape (`pica-tev-textura`) aconteceu porque o laço de formatos de textura herdava, de um teste anterior, a iluminação
ligada, que desliga o atalho do combinador, e então nenhum teste exercitava o atalho. Os cinco foram corrigidos (textos reescritos e a iluminação desligada no teste) e, rodados de novo, são todos pegos. **Em 5/11/2026 repeti a rodada completa** numa cópia do repositório com as 597
mutações do catálogo de então (534 do motor e 63 comuns; cerca de 6 horas): **596 pegas, nenhum escape e uma recusada** (`ro-copia-dados`, que apontava para o texto do `LoadCRO` reescrito quando corrigi o
deslocamento dos dados: reescrita e pega). Os prefixos acrescentados depois da primeira rodada (`cg-`, `sat-`, `simd-`, `thumb-`, `svc-`, `vfpd-`, `y2r-`, `ro-`, `gpu-`, `save-`, `mistura-`, `logica-`,
`alfa-teste-`, `mascara-cor-`, `estencil-`, `profundidade-`, `combinador-`, `etc1-`, `alvo-` e `borda-`) entraram nela; as 9 mutações `raster-` vieram depois da cópia e foram rodadas por filtro, **todas pegas**.
Hoje o catálogo tem **649** (586 do motor e 63 comuns) e **a rodada completa não foi repetida com as 40 últimas juntas** (as 9 `raster-`, as 15 novas `gpu-` da transferência de exibição e da cópia de textura, as 8 `regiao-` do idioma, as 3 `relogio-` as 5 `*-referencia-do-motor`, a do `LoadCRO` no anfitrião e as 6 `gpu-salto-*`, todas pegas por filtro). `main.c` e `layout.c` do 3DS ainda não têm mutações próprias. **Cuidado no Windows:** o `mutation-check.py` precisa de caminho absoluto (um caminho relativo resolve contra o processo pai), e o `input_test` precisa do SDL2 (`pkg-config`), que o ambiente Windows do projeto não tem: lá ele foi compilado à mão com as flags do SDL2 do MinGW.

O `engine_test` confere também as ROMs reais **se** estiverem em `games/Pokemon-<Jogo>/rom/<arquivo do game.conf>`; sem elas, pula essa parte e diz quantas conferiu.
