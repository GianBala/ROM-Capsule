# Lições aprendidas

Os problemas abaixo apareceram na construção, custaram tempo e já estão corrigidos. Cada um traz o sintoma, a causa, o conserto e a lição.
Os defeitos de cada motor estão também nas páginas de [sistemas/](sistemas/); aqui estão reunidos por tema, para quem for repetir o trabalho.

## Método: como não se enganar

| Lição | De onde veio |
| --- | --- |
| **Validar o periférico com o que o jogo manda, não só com testes do mesmo autor.** Logar cada comando e cada borda de sinal que o jogo envia | o RTC do DS foi implementado duas vezes errado: no formato da GBA e depois lido um bit atrasado; os dois testes passavam porque seguiam a mesma suposição do código |
| **Validar o que o jogador vê.** Comparar a hora do jogo com `date`, olhar a imagem | o relógio do GBC e do GBA entregava a hora certa ao chip, mas os jogos mostram uma conta própria |
| **Medir pelo mesmo critério dos dois lados.** O nível do som parecia 7% (FireRed) e 18% (Emerald) baixo; a referência entrega o nível médio do conversor e o nosso motor o remove, então um sinal com envelope parecia mais fraco. Com o mesmo passa-altas nos dois, as razões foram 1,00 e 1,01 | conformidade de 20/10/2026, conformidade-2026-10-20.md |
| **Comparar cenas de jogo com busca de deslocamento de quadros.** Dois emuladores com temporização diferente mostram a mesma tela em quadros vizinhos; sem a busca, um fade parece um defeito de imagem (ou um defeito parece um fade). Foi assim que se separou "fase da animação" de "imagem errada" e se achou a tela de baixo do título de Black e White com lixo | idem |
| **Um buffer de pilha não inicializado é um defeito de imagem que depende do modo.** A captura de tela do DS lia a linha de 2D que só era calculada nos modos 0 e 1; com o motor A em modo de exibição da VRAM (título de Black e White) a captura gravava lixo. Nenhum teste de vídeo passava por esse modo | idem |
| **Rodar os jogos sob ASan e UBSan depois de reescrever um motor, não só as suítes.** Achou um deslocamento de valor negativo no mixer novo do GBA e outro, antigo, no salto Thumb; na segunda revisão, o mesmo erro no mixer novo do DS (`valor << n` com valor negativo: multiplicar por `1 << n`) | idem |
| **Uma tabela de dados pode não ser o que parece.** A tabela de volume do BIOS do DS tinha o formato de uma curva, mas é a mantissa do volume por faixa (o driver divide por 1, 2, 4 ou 16 conforme a faixa do índice). A tabela de outro projeto serviu para descobrir a estrutura, e uma fórmula curta reproduziu os 724 valores sem copiá-los | idem |
| **Verificação sem a comparação certa não vale.** Uma verificação antiga dizia que o relógio do Ruby "mostrou a hora do PC (10:00 AM)", mas 10:00 AM é o padrão da tela de acertar o relógio | correção em [data-e-hora.md](data-e-hora.md) |
| **Um script de verificação não pode reaproveitar a saída de execuções anteriores.** O `capturas.sh` mantinha as imagens antigas e dizia "IGUAIS" com o jogo falhando; hoje apaga tudo no começo, exige as 60 imagens e sai com erro | revisão independente de 18/10 |
| **Teste o comando documentado numa árvore sem artefatos.** `make GAME=Red` só gerava o `game.h` porque o primeiro alvo do Makefile era o `game.h` | revisão independente de 18/10 |
| **Sanitizadores com os vazamentos ligados, em todos os sistemas.** O DS foi revisado com ASan/UBSan/LSan; Game Boy, Color e GBA só foram rodados sob sanitizadores depois, e ali apareceram vazamentos e comportamento indefinido | revisão independente de 18/10 |
| **Valide os carregadores com arquivos truncados e de tamanho extremo.** Nem as suítes nem o fuzz do relógio os cobriam; uma ROM de 0x150 bytes derruba o GB e o GBC | revisão independente de 18/10 |
| **Um teste que passa de primeira merece desconfiança.** Planta-se defeito de propósito | no Game Boy original, três defeitos plantados derrubaram só 4 verificações; no GBC, três dos 12 defeitos passavam e ganharam testes |
| **Mutação precisa de base que passa e de recusa explícita.** Sem a base, um teste que já falhava fazia todo defeito parecer "pego"; sem recusar texto que não existe mais, nove mutações passaram em silêncio | o harness de mutação (nove estavam desatualizadas até a unificação) |
| **Mutação precisa de tempo limite e de leitura tolerante da saída.** Um defeito que trava o laço trava o teste; saída com stdout e stderr misturados quebrava UTF-8 | verificação do DS |
| **Teste de "laço que não termina" deve medir o consumo**, não só o fim | a leitura de memória fora da RAM acabava achando um byte que encerrava o laço |
| **Contar com a saída padrão apenas.** Misturar stdout e stderr junta linhas e subconta | uma contagem de 427 checagens no GBA era na verdade 428 |
| **Uma refatoração que não devia mudar o desenho prova-se pelo hash das capturas**, não a olho | unificação do código: 60 capturas idênticas antes, durante e depois |
| **Roteiro de teste também erra.** Parecia defeito do motor e era o roteiro: toques que digitavam espaços nas teclas vazias do teclado de nomes; estado salvo sem a SRAM mostrando "No windows available for popping." | DS e GBC |
| **Antes de culpar o motor, ler o código do jogo.** A troca "nunca conectava" porque faltava a Pokédex, os dois jogadores tinham de chegar quase juntos e a mesa da sala exigia virar o personagem | conexão entre janelas |
| **Compare com uma referência em cenas variadas, não só hashes de cenas fixas.** As 60 capturas de referência (quadros 400, 900 e 1399) nunca passam pela conversa do Oak nem pela introdução de Black/White: ficavam iguais enquanto o Oak sumia no FireRed e as figuras saíam pretas em Black/White. Comparar com o mGBA e o melonDS em centenas de cenas achou os dois em uma tarde | revisão de fidelidade de 18/10 (revisao-fidelidade-2026-10-18.md) |
| **Um hash de referência garante que nada mudou, não que está certo.** O hash do título do SoulSilver (quadro 900) guardava o Lugia quase ausente; só uma comparação com o melonDS mostrou. Gere as referências a partir de uma fonte externa, ou confira a imagem uma vez antes de congelar o hash | revisão de fidelidade de 18/10 |
| **Limite de lista silencioso esconde objetos que dependem da posição.** A lista de 2.048 polígonos do DS enchia com terreno fora da tela e descartava, sem aviso, os polígonos enviados depois (jogador e NPCs). Quando um limite descarta em silêncio, conte o que entra e compare com a referência | revisão de fidelidade de 18/10 |
| **"Verificado" sem comparar o desenho com algo é só "não travou".** As fichas diziam que o Oak do FireRed e o 3D da introdução do Black estavam verificados | revisão de fidelidade de 18/10 |
| **Para medir o quanto um emulador se parece com outro, aplique o mesmo estado aleatório aos dois.** Cenas de jogo cobrem pouco; escrever a mesma sequência de registradores e VRAM numa ROM ociosa deu, em horas, a distância exata de cada recurso (2D idêntico, 3D com 0,6% a 3% de diferença, bitmap do GBA com matriz errada). Restrinja as famílias para isolar a causa; estados degenerados (mapa cruzando 64 KB, quadrilátero côncavo) dão diferenças que jogo nenhum exercita | análise de referências de 18/10 ([analise-referencias-2026-10-18/](analise-referencias-2026-10-18/README.md)) |
| **Valide a referência antes de acusar o motor.** O mGBA abriu o Red em modo Super Game Boy (imagem de 256x224), o Yellow em modo Color, com volume 0; o melonDS começou à meia-noite de 1/1/2000. Quatro vezes a diferença era da referência | revisão de fidelidade de 18/10 |
| **Leia o código de saída do executor.** O modo sem janela aceita 256 apertos e 64 capturas e sai com a mensagem de uso se passarem; um script que só procurava diferenças dizia "0 diferenças" | revisão de fidelidade de 18/10 |
| **Comentário "medido no aparelho" sem aparelho é afirmação falsa.** Escrever "documentado, não conferido num aparelho" | revisão do DS |
| **Compare o *instante*, não só o estado.** Em 60 sementes por família o 2D do DS dava 0 de diferença, mas o motor desenhava a linha no começo dela e o melonDS no HBlank, 48 ciclos do barramento depois: uma escrita logo depois do início da linha caía na linha seguinte. Só um programa do ARM9 que escreve um registrador X ciclos depois de cada mudança de VCOUNT (`mk_raster.py`) mostrou | segunda revisão de 20/10 |
| **A fase do quadro do harness é parte do teste.** O `RunFrame` do melonDS termina no fim da linha 262 e o do nosso motor no começo do VBlank: o latch de duas linhas do `DISPCNT` fazia as linhas 0 e 1 da captura diferirem só pelo harness. Alinhe a fase antes de acusar o motor | segunda revisão |
| **`make capturas` compara os binários que já existem.** Depois de recompilar os 20 jogos (`make all-games`), três hashes mudaram (FireRed, White 2): o "IGUAIS" anterior era de binários velhos. Recompile antes de comparar e confira a imagem nova contra a referência (mGBA e melonDS) antes de refazer a impressão digital | segunda revisão |
| **A referência também tem defeitos: filtre o gerador antes de acusar o motor.** O melonDS não gira o `LDRH` desalinhado, grava o valor errado em `STM` com a base na lista, lê PC + 8 com deslocamento por registrador e só implementa a captura dos mixers; o mGBA dobra +1 ciclo em alguns acessos à SRAM. Cada um foi documentado e o gerador passou a evitá-lo | segunda revisão |
| **Um harness de DS que lê pelo barramento da CPU não vê o que o DMA escreveu.** A DTCM em 0x03000000 esconde a WRAM compartilhada: 100 de 100 sementes "diferentes" eram o harness; leia pelo acesso de DMA | segunda revisão |
| **Escrever 8 bits na VRAM do DS nem sempre vale.** O harness gravava a VRAM de 8 em 8 bits e os dois lados tratam o caso de forma diferente: grave em 16 bits | segunda revisão |
| **Um medidor de instante tem fase própria.** O laço que escreve um registrador X ciclos depois do VCOUNT roda 3 ciclos adiantado ou atrasado num emulador e no outro; a primeira medida parecia um defeito de renderização. Alinhe a fase (`RASPH_O`) antes de acusar o motor | terceira revisão |
| **O cache da referência pode esconder o que você quer medir.** O mGBA reaproveita a linha anterior quando nenhum registrador que ele acompanha mudou, e um fundo ligado no meio do quadro deixa pixels velhos; escrever um registrador inócuo entre as linhas obriga o redesenho | terceira revisão |
| **Um save gravado no meio do "Saving…" é inválido, e um save pré-existente muda a linha do tempo.** O melonDS foi parado durante a gravação do White 2 e o nosso motor, ao abrir o arquivo, começou um jogo novo; rode até a mensagem sumir e apague o `.sav` de trabalho antes de cada tentativa | terceira revisão |
| **Antes de perseguir uma diferença "não resolvida", compare o seu medidor consigo mesmo.** A caixa "Boy/Girl" do Crystal (quadros 640/641) ficou aberta na terceira revisão; o medidor tinha o array de capturas (256) estourado pelo script (441 pedidos) e o relógio livre, então as execuções não se repetiam. Com o relógio fixo nos dois lados e no máximo 256 capturas, 217 de 241 quadros ficam iguais ao mGBA (o resto é alinhamento da entrada) | fechamento de lacunas, 22/10/2026 |
| **Uma varredura de parâmetro precisa de um segundo juiz.** O deslocamento da leitura do vídeo do Game Boy foi escolhido contra a bateria Gambatte **e** o Mooneye ao mesmo tempo (`scan.sh`); só a primeira aceitaria valores que quebram a segunda. Algumas alavancas (latência constante do HALT por origem) melhoraram uma e quebraram a outra, e foram descartadas | fechamento de lacunas |
| **Compare também as linhas que *sumiram*.** Depois de editar o `run_all.sh`, uma quebra de linha se perdeu e o comentário engoliu o comando seguinte: uma família inteira deixou de rodar, e só o `diff` contra o resultado guardado (as linhas antigas têm de ficar idênticas) mostrou | fechamento de lacunas |
| **Não edite o código enquanto a mutação ou uma varredura roda.** Ambas copiam ou compilam a árvore a cada passo; uma edição no meio contamina os passos seguintes. Use outra cópia do repositório (`git worktree`) se precisar trabalhar | fechamento de lacunas |
| **Um mutante precisa acompanhar o texto que muda.** O `ppu.c` ganhou uma condição (`POKE_DMG_GRAY`) e a troca exata do mutante deixou de casar: o harness a recusou em vez de passar em silêncio, e foi corrigida | fechamento de lacunas |
| **Não copie o resíduo do BIOS substituto da referência.** `r0` a `r3` depois de `CpuSet` no mGBA (`r3 = 0x170`) vêm do BIOS livre dele, não do aparelho; sem o BIOS real não há o que conferir | fechamento de lacunas |
| **Calibre com o aparelho quando a referência é só um emulador.** O `DIV` inicial do Color no mGBA (`0x2F`) falha o Mooneye; os testes de aparelho real do Gambatte deram `0x1EAC` (os vizinhos `0x1EA8` e `0x1EB0` falham). Um conserto pode revelar uma lacuna que o erro escondia (o canal 2 do APU) | terceira revisão |
| **Meça com a região mudando, não só com tudo na memória rápida.** O custo das chamadas do BIOS do DS foi ajustado com os dados na TCM e parecia exato; ao pôr a origem e o destino na memória principal apareceram erros de 3 a 7%: o BIOS do melonDS lê uma **meia palavra** por volta no `GetCRC16`, grava **byte a byte** no `RLE` para a VRAM e lê o destino em todo byte copiado do `LZ77` para a VRAM. Nenhum desses detalhes aparece quando todo acesso custa 1 ciclo | temporização do DS |
| **Uma chamada longa do BIOS não pode ser indivisível para as interrupções.** O custo do `LZ77UnCompVram` do tileset da sala de troca (228.630 ciclos) era cobrado numa instrução só, e o cabo ficava um quadro sem atendimento: o Ruby, o Sapphire e o Emerald contam as transferências por VBlank e mostravam "Link error". O total de ciclos estava certo e os testes de custo passavam; só uma troca jogada com saves de verdade achou. Dá para medir o intervalo entre as interrupções, não só o total | troca do GBA (N5-23) |
| **O conserto que deixa um caso de fora deixa o defeito vivo.** O N5-23 cobriu uma chamada longa do BIOS e anotou que a chamada dentro de outra não tinha teste; era exatamente o que acontece nas batalhas, e 17 de 25 caíam. Ao fechar um defeito, teste também o caso aninhado | batalha do GBA (N5-25) |
| **Uma operação que termina na hora também é um defeito.** A leitura do cartucho do 3DS sem custo de tempo mudava a ordem entre as threads do jogo, e a memória enchia: tela preta em dois lugares do Ultra Sun | caça a defeitos de 29/12/2026 |
| **`--clock` fixa a hora de partida, não o andamento.** Duas gravações da mesma cena saíram com lutas diferentes, e parecia uma corrida no motor novo. `POKE_CLOCK_EMU=1` faz o relógio seguir o tempo emulado e a execução se repete | caça a defeitos de 29/12/2026 |
| **O BIOS lê da região de quem o chamou.** O tratador de `SWI` lê o número da chamada no byte da própria instrução, então chamar da memória principal custa 10 ciclos a mais por isso e 34 pelo reenchimento do retorno (44 no total, medidos); só um programa com o código fora da TCM mostrou | temporização do DS |
| **Confira que a execução foi no alvo que você pediu.** `bios_cmp.py 7` foi lido como "ARM9" (o argumento era um booleano) e imprimiu erro 0,15% sem estranheza; só a identidade do resultado com a execução anterior denunciou. O argumento agora é `1` (ARM9) ou `0` (ARM7) e o uso está no cabeçalho | temporização do DS |
| **A pasta de trabalho some, e o que a reconstrói tem de estar escrito.** O scratchpad com as referências compiladas desapareceu entre as sessões; o mGBA foi refeito pelo guia com o `cmake` do SDK do flatpak, e só linkou depois de `-DBUILD_LTO=OFF` (o GCC 15 do SDK gera LTO que o GCC 13 do sistema não lê) e de `flatpak run --filesystem=/tmp`, sem o que o sandbox não enxerga os scripts | robustez dos saves |
| **Rode os sanitizadores com os vazamentos ligados.** Com `detect_leaks=0` por meses, dois testes do DS que não liberavam o save passaram despercebidos; ligado, a suíte do DS achou os dois no primeiro uso (eram só dos testes, o motor estava limpo) | robustez dos saves |
| **Um conserto que muda o texto recusa os mutantes antigos.** Três mutantes (`alinha-ponteiro`, `tempo-reenchimento`, `tempo-dma-substitui`) viraram `RECUSADA` quando o código que eles trocavam mudou; só a rodada completa de mutação mostrou, e a recusa do harness é o que impede de contar um mutante que não existe mais | robustez dos saves |
| **Conferir contra a referência acha o que a leitura do documento não acha.** O `RegisterRamReset` parecia "só falta SIO, DMA e timers" nos relatórios; o mesmo estado sujo nos dois lados mostrou também o vídeo sempre em branco forçado, a RAM de onda e o IE, o IME e o WAITCNT, e o `SoftReset` lendo o seletor depois de apagá-lo | robustez dos saves |
| **Um teste de caixa-preta precisa de um programa que o próprio alvo consiga rodar.** `Div` por zero e `Div` de `0x80000000` por 1 travam o BIOS livre do melonDS, e o `Huffman` dele devolve sem decodificar: os custos dessas chamadas não existem para medir, e a documentação diz isso em vez de inventar um número | temporização do DS |

## Empacotamento e desktop

| Sintoma | Causa | Correção |
| --- | --- | --- |
| a classe da janela continuava com o nome do binário | o SDL lê `SDL_VIDEO_X11_WMCLASS` durante o `SDL_Init`, não na criação da janela | definir as variáveis antes do `SDL_Init` |
| `SDL_HINT_APP_ID` não compila | é do SDL3 | no SDL2, `SDL_VIDEO_X11_WMCLASS` e `SDL_VIDEO_WAYLAND_WMCLASS` |
| o tema de ícones não achava o ícone instalado | um `icon-theme.cache` antigo vale enquanto `hicolor` não for mais nova; `gtk-update-icon-cache` falha sem `index.theme` | `touch` na pasta `hicolor` |
| `xprop -name` mostrava a classe `mutter-x11-frames` | pega a moldura de decoração, não a janela | achar a janela filha com `xwininfo -root -tree` e usar `xprop -id` |
| o heredoc do `AppRun` terminava antes da hora | o script de empacotamento escreve um `AppRun` que tem outro heredoc | delimitadores diferentes (`'APPRUN'` por fora) |
| `Text file busy` ao refazer um AppImage | o arquivo estava aberto ou montado (`--appimage-mount` esquecido) | fechar o jogo ou encerrar o processo (por PID) e repetir |
| os quatro ícones das fontes diferiam dos outros 16 | tinham sido gerados por uma versão mais antiga do `gen-icon.py` e nunca regerados | um só script, regerado para todos |
| ícones de Gold, SoulSilver, White 2 e Blue sumiam sobre fundo claro | arredondamento sem contorno | contorno duplo e `icon-check` |

## Interface e entrada

| Sintoma | Causa | Correção |
| --- | --- | --- |
| mensagem sobreposta à última opção do menu | posições calculadas de baixo para cima com número fixo de linhas | calcular de cima para baixo (título, itens, mensagem, dicas; altura = itens + 6 linhas) |
| Select do controle abria o menu e atrapalhava o jogo | Select é botão do jogo em vários títulos | o menu abre com o Esc e, no controle, com um botão que nenhum aparelho usa (o R3) |
| o botão que confirmou o menu virava ação no jogo | continuava apertado ao voltar | ignorar os botões que estavam apertados ao sair do menu até soltarem |
| espera de áudio terminava cedo na câmera lenta | o limite de espera (40 ms) era menor que um quadro lento | escalar o limite e o tamanho da fila com a velocidade |
| gatilho "apertado pela metade" no teste | no SDL o repouso do gatilho é o valor mínimo (-32768), não 0 | soltar o gatilho virtual em -32768 |
| o teste quebrou ao plugar um controle de verdade | supunha que o primeiro controle aberto era o virtual | só abrir dispositivos virtuais (`SDL_JoystickIsVirtual`) |
| o reamostrador contava amostras erradas | aceita até 4096 quadros por chamada | alimentar um bloco por quadro de vídeo (cerca de 735) |
| testes em paralelo colidiam | o `input_test` usava um arquivo fixo em `/tmp` | um arquivo por processo |
| `strdup` e `M_PI` indefinidos | `-std=c11` estrito não declara extensões POSIX | `SDL_strdup` e uma constante (o projeto usa `gnu11`) |

## Emulação

| Sistema | Sintoma | Causa e correção |
| --- | --- | --- |
| Game Boy | tabela de máscaras de leitura do APU deslocada 1 byte; NR43 lido no registrador errado | erro de indexação (NR43 é o byte 0x12 a partir de FF10); conferir endereço por endereço e testar com o jogo tocando |
| Game Boy | o Yellow era recusado | cartucho MBC5 (0x1B); acrescentado o MBC5, e uma ROM sintética de 8 MiB prova o bit 8 do banco |
| Game Boy Color | `No windows available for popping` depois de salvar | o estado de teste não incluía a SRAM, onde o jogo guarda a pilha de janelas |
| GBA | `cmp` com Rd = r15 e S desviava errado | copiar SPSR para CPSR nesse caso |
| GBA | save em SRAM/Flash gravava no lugar errado | escrita de 16 ou 32 bits no cartucho grava o byte exato, com o valor deslocado |
| GBA | IRQ de teclas disparava sozinha | avaliar KEYCNT só quando o byte alto é escrito |
| GBA | som estourava ou distorcia | acumulador `int64` e `apu_step` em fatias de 64 ciclos |
| GB, GBC, GBA e DS | chiado de TV atrás da música | duas causas. (1) O som dos canais é uma escada e era lido ponto a ponto a 44,1 kHz (no DS, com retas entre os pontos): o que passa de 22 kHz dobra para dentro do audível. `bandlimit.c` entrega cada degrau já filtrado. (2) Só no GBA: com a CPU parada o motor anda até 512 ciclos por passo e a amostra da música (1.254 ciclos) trocava no começo do passo, um tanto adiantada a cada vez; agora o som anda até o estouro do temporizador antes da troca. Fora do tom e dos múltiplos dele sobravam −20 dB; hoje −62 dB na música e −86 dB nas quadradas (26/12/2026). O que resta no GBA é do jogo: música de 8 bits a 13,4 kHz |
| todos | chiado ao mexer no volume no menu | não era o motor nem o filtro do som: o preenchimento de falhas (`sound.c`, 24/12/2026) tomava o fim do bipe por um quadro atrasado, repetia o último pedaço por 70 ms e contava uma falta, que ainda aumentava a reserva de som do jogo. Um som que acaba sozinho tem de dizer isso (`snd_once`). Gravar a saída com o driver `disk` do SDL mostrou o que os testes da função isolada não viam |
| todos | o conversor de taxa do SDL 2 perde uma fração de amostra por bloco, o que chia | não afeta os jogos: no Windows (WASAPI e DirectSound) quem converte para a taxa da placa é o sistema, conferido vendo com que taxas o SDL cria o conversor. Reconferir ao trocar a versão do SDL |
| todos | o turbo a 2x mostrava menos quadros que o jogo normal (53 por segundo em 144 Hz) | o laço esperava a fila de som descer, e ela desce em blocos: rajadas de quadros e buracos de até 38 ms. O número de quadros emulados estava certo, e o resumo da sessão não mostrava o defeito; só a hora de cada apresentação, comparada com as atualizações do monitor, mostrou (26/12/2026) |
| todos | o G-Sync não agia em tela cheia | o Direct3D 9 do SDL entrega a imagem por cópia; o Direct3D 11 resolve. Numa área de trabalho oculta o Direct3D 9 não abre e o SDL passa para o 11 sem avisar: as medidas feitas ali não eram do renderizador que o usuário usava. Conferir sempre o nome em `SDL_GetRendererInfo` (26/12/2026) |
| todos | o G-Sync não agia em janela solta, só maximizada | os cantos arredondados do Windows 11 obrigam a passar pelo compositor; `DwmSetWindowAttribute` com cantos retos resolve em qualquer tamanho (26/12/2026) |
| DS | tela branca em todos os jogos | WRAMCNT = 0 no boot; os jogos usam a WRAM em `0x037F8000` no ARM7 |
| DS | save corrompido, jogo começa em NEW GAME | o comando `0x0A` da Flash apagava a página; deve só sobrescrever os bytes enviados |
| DS | toque ignorado | CRC das configurações do usuário errado no firmware sintético |
| DS | "A communication error has occurred" | biblioteca WL sem chip Wi-Fi e CRC16 do firmware errado |
| DS | registrador de 16 bits escrito como palavra apagava a vizinha | máscara de bytes do acesso em todo registrador |
| DS | estado salvo do depurador dava comportamento absurdo | estado mutável em `static` (o SPU); estado antigo depois de mudar a struct |
| DS | `BOX_TEST` dava verdadeiro para caixas que o melonDS descarta | o teste era "todos os cantos fora do mesmo plano"; passou a recortar as seis faces |
| DS | uma camada ligada no `DISPCNT` aparecia duas linhas cedo demais; o mosaico de OBJ não existia | ligar fundos e OBJ só vale duas linhas depois; mosaico de OBJ (vertical e horizontal) implementado |
| DS | o som do canal PCM começava dois passos cedo e a saída direta do canal 1 pesava um oitavo | os canais PCM e ADPCM começam mudos por 2 e 10 passos; a saída direta pesa o mesmo da mistura |
| GB | um opcode ilegal executava como NOP | trava o aparelho no mesmo endereço, como o hardware |
| 3DS | em alta resolução, um fio escuro em cima do balão de fala e contornos cinza nos botões, que o aparelho não mostra | entre dois texels o filtro mistura a outra ponta da imagem que se repete e a cor escondida nos texels transparentes. A comparação em 1x não vê isso: procurar linhas finas que só a imagem ampliada tem |

## Relógio

| Sintoma | Causa | Correção |
| --- | --- | --- |
| o jogo de Game Boy Color mostrava hora errada com "Igual ao PC" | o jogo soma um "início" guardado no save ao contador | o motor acha o `FixTime` na ROM e corrige o contador |
| o jogo de GBA mostrava hora errada | o jogo mostra `chip − deslocamento` | o chip diz horário do console mais o deslocamento |
| Cartão de Treinador do DS com "Jan. 01, 2000" | o RTC era lido um bit atrasado | o chip entrega o bit na descida do relógio |
| estouro com deslocamentos enormes | soma com sinal | aritmética sem sinal e teste de regressão |

## Conexão entre janelas

| Sintoma | Causa | Correção |
| --- | --- | --- |
| a rota automática nunca achava uma porta | o estado da busca era só (x, y), que se repete entre mapas | a chave inclui o identificador do mapa |
| portas não eram detectadas | esperar pouco depois de andar | esperar pelo menos 40 quadros para o mapa novo carregar |
| a busca estourava a memória | busca irrestrita no mapa inteiro | restringir aos mapas permitidos |
| o personagem andava para o lugar errado no GBA | o primeiro passo numa direção nova só vira o personagem | um toque extra a cada mudança de direção |

## Trabalho com o código

- Editar **um** lugar: um defeito do motor é corrigido em `systems/<sistema>/src`; um do menu, relógio, configurações ou link em `common/src`. Na
  época das 20 cópias, o `rsync --delete` apagava edições feitas num irmão.
- Não usar `make clean` por reflexo: apaga o `appimagetool` e as ROMs de teste baixadas.
- Ao conferir saves por hash, rodar o `sha256sum -c` de dentro de `~/.local/share` (os caminhos são relativos).
- Um teste de unidade que simula um periférico deve reproduzir a **ordem das operações** do jogo, não só os valores.
