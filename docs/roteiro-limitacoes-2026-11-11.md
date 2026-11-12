# Roteiro para as limitações conhecidas (sem o 3DS), 11/11/2026

Origem: cada linha de [limitacoes-e-futuro.md](limitacoes-e-futuro.md) e de [defeitos-conhecidos.md](defeitos-conhecidos.md) que vale para Game Boy, Color, GBA e DS. O 3DS ficou de fora (outra frente). Para cada limitação: **classe**, **plano** e **resultado** da tentativa de mitigar. Resultados com número foram **medidos**; os "pelo código" foram só lidos. Relatório com os números: [conformidade-2026-11-11.md](conformidade-2026-11-11.md).

Classes:

- **Corrigir** — defeito do nosso motor, com teste e mutante.
- **Medir** — faltava evidência; rodou-se a medida e o documento passa a dizer o número.
- **Mitigar** — não dá para eliminar sem hardware ou sem decisão, mas dá para reduzir o risco ou ampliar a evidência.
- **Decisão** — mudança de produto: é do usuário (o guia manda perguntar).
- **Impossível** — exige aparelho real, pessoa ouvindo ou jogando, ou um protocolo que não existe documentado.

## Ordem em que foi executado

1. Os erros P3 e os defeitos P2 já catalogados (C15, R2, R6, N5-09, N5-10, N5-13).
2. A bateria Gambatte no Windows (a fonte de verdade de aparelho que temos) e o que ela deixa corrigir.
3. As verificações que só pediam as 20 ROMs.
4. O som: ouvir não dá, mas dá para medir e gerar WAVs.
5. Os recursos que faltam: implementar ou documentar o motivo.

## Erros já catalogados

| ID | Limitação | Classe | Resultado |
| --- | --- | --- | --- |
| C15 | rodapé de relógio do Color com deslocamento indefinido | Corrigir | **feito** (`d30eb87`): carimbo montado em `uint64_t`; sem a correção o UBSan acusa `rtc.c:195`, com ela 237 verificações limpas; mutante `ubsan-*` pego (só roda com `MUT_UBSAN=1`) |
| R2 | a trava do save que não pôde ser criada segue sem aviso | Corrigir | **feito** (`39d8cf7`): `savefile_lock_failed` avisa e `savefile_warn_addf` **acrescenta** ao aviso; os 4 motores; teste e mutante nos 4 |
| R6 | som a 0,1x perdia amostras | Corrigir | **feito** (`93248ef`): buffer de saída de `pace_audio` para 0,05x; o teste novo falha sem a correção |
| N5-09 | destino do DMA do Color além de `9FFF` (Gambatte `dma_dst_wrap_*`) | Medir e corrigir | **corrigido** (`9eb20fb`): o bit 5 do `HDMA3` é ignorado no endereço inicial e decide o que acontece ao passar de `9FFF` (desligado: volta para `8000`; ligado: o resto se perde); os dois testes passam, 1.435 no Color, sem perdas; a primeira tentativa (14 bits no endereço todo) quebrava o teste de máscara do motor, e a segunda (só o excesso) não |
| N5-10 | leituras do Color durante um DMA em andamento (sementes 3128 e 7489) | Medir | **fechado** (`7b39bac`): a 3128 era o harness lendo a OAM crua (com `gb_cpu_read` fica igual); a 7489 escreve `3` em `FF70` e lê um banco de WRAM nunca escrito (o mGBA enche com um padrão, o nosso com zeros: indefinido no aparelho) |
| N5-13 | DS ARM7, 15 de 2.000 programas | Medir | **fechado como defeito do melonDS**: os 15 satisfazem a relação do ARM7TDMI para acesso desalinhado (`LDRH` gira a meia palavra 8 bits; `LDRSH` vira o byte do endereço ímpar com sinal); o melonDS devolve a meia palavra crua |

## Gambatte (aparelho real), Game Boy e Color

| Limitação | Classe | Resultado |
| --- | --- | --- |
| 40 resultados que só o mGBA passa | Medir | a bateria **reproduz** os números do guia no Windows (Color 1.404, original 790); `dma_vram_read` corrigido (**1.405**, `b83d7ee`: origem em VRAM lê `0xFF`); `m0enable` `disable_scx*_2` corrigido (**1.410**: desligar o bit do modo 0 no STAT chega 4 pontos depois, só no Color em velocidade simples); sair do HALT pelo STAT sem IME custa 1 ciclo a mais com o fim do desenho no último ponto de um passo (**1.415**, `a599f7c`); ligar o LCD começa a linha 0 no ponto 3 em vez de 5, no Color em velocidade simples e no original (**1.434** no Color e **826** no original, `76f344d` e `37a6bd5`; 21 a mais e 2 a menos no Color, 38 a mais e 2 a menos no original); sobram **38** que só o mGBA passa (Color 29, original 9; o `dma_dst_wrap_2` saiu da lista com o N5-09, `9eb20fb`; os 2 que a mudança perdeu entram: `frame0_m3stat_count_1` e `frame1_m3stat_count_1`) |
| `speedchange` 9, `halt` 12, `lcd_offset` 3, `sound` 4, `cgbpal_m3` 2, `dma` 5 | Mitigar | **não corrigidos** (tentativa por varredura de um parâmetro contra a bateria, com o executor só do nosso lado: `m0enable` e `halt` deram certo no que a varredura alcançou (`halt` com IME ligado foi varrido por fase do ponto (15 máscaras): nenhuma ganha sem perder (a melhor, a fase 3, dá +3 e perde `hdma_start_scx3_1`), então a regra ficou só sem IME; `halt` ainda tem 6 casos que só o mGBA passa: `ifandie`, `noime_ifandie`, `late_m0irq_halt_scx2/3_3a/4a`); `speedchange` (a pausa de 2.046 a 2.054 ciclos de máquina e a fase do `DIV` de 0 a 8) **não mudou nada** de líquido (o que falta não está nesses dois números); `cgbpal_m3` (o limite do bloqueio da paleta em velocidade dupla, 78 a 84) **sem ganho** (de 79 a 84 não muda, 78 perde 2); `lcd_offset`: a base do modo 3 (170 a 174) piora (de 1.434 para 1.377 a 1.424) e o ponto inicial do LCD já foi varrido (N5-19), mas os 3 casos seguem; `sound`: o desconto do contador de duração no gatilho (4 variantes por fase do sequenciador) troca 6 casos por 5 sem ganho líquido; `dma`: o destino foi corrigido (N5-09, **1.435**), e os 4 de troca de velocidade com HDMA ficam sem parâmetro isolado achado, só leitura do código): são bordas de sub-ciclo (o nosso núcleo anda em ciclos de máquina de 4 pontos); o APU do Color já deriva o sequenciador do bit do `DIV` e trata o "pular o primeiro passo" ao ligar; o que falta pede meio ciclo de máquina. Em `m0enable` a varredura do deslocamento achou a regra (4 pontos ao desligar, só em velocidade simples) |
| Mealybug Tearoom (ambos falham) | Medir | **medido** (ROMs só na pasta de trabalho): nenhuma ROM do Color passa, nem no mGBA; original: nós 1 de 24, mGBA 0 de 24 (126.080 contra 159.926 pixels diferentes); Color C: 148.694 contra 124.589; Color D: 127.555 contra 101.604. Ambos são por linha; passar pede o PPU de FIFO de pixels |

## Verificações que só pediam as ROMs

| Limitação | Classe | Resultado |
| --- | --- | --- |
| "0,00% nos 20 jogos" só valia para os primeiros 1.400 quadros | Medir | **estendido a 3.900 quadros** (Start e A repetidos, 9 pontos, 20 jogos): Game Boy, Color e GBA **0,00%** em todos; DS 0,00% menos HeartGold 0,69% (quadro 1.000), White 0,74% (2.200), Black 2 0,26% (3.400) e White 2 0,04% (3.400), dentro dos 1,42% de fase de animação já documentados |
| Troca entre janelas só em Red↔Red, Gold↔Gold e Ruby↔Ruby | Medir | **14 pares conectam** (0,2 a 0,9 s): Red↔Blue, Red↔Yellow, Gold↔Crystal, Gold↔Silver, Silver↔Crystal, Ruby↔Sapphire, Ruby↔Emerald, Ruby↔FireRed, FireRed↔LeafGreen, Emerald↔LeafGreen; **Time Capsule** (Red↔Gold, Red↔Crystal, Yellow↔Silver) conecta com `--link-sock` comum; gerações diferentes sem socket comum esperam os 10 s previstos. **A troca jogada na tela continua não verificada** |
| `--link` sem janela esperava 156 s (Windows) | Corrigir | **achado e corrigido** (`32608e1`): `link_wait_peer` com prazo em tempo real; um jogo sozinho sai em 10,1 s |
| Aparência do ícone | Mitigar | **vista**: os 20 ícones (256×256) estão corretos e coerentes com o jogo; a aparência **na barra de tarefas do Windows** (o `.ico` do `.exe`) não foi vista |
| Janela de verdade nos 20 jogos no Windows | Medir | **feito**: janela real, 240 quadros, `rc=0`, 59 a 60,5 quadros/s e fila de som com média de 43 ms, máxima de 50 ms e **0 falhas de som** em todos |
| Salvar e continuar no Windows | Medir | **os 11 jogos de Game Boy, Color e GBA feitos** (`cenas/salvar_continuar.sh`, nas duas direções com o mGBA, telas 0,00%) **e HeartGold e SoulSilver** (`cenas/salvar_hgss.sh`, três combinações com o melonDS); **White, Black, Black 2 e White 2 feitos** (`cenas/salvar_ds.sh`; `roteiros/white_criar.txt` serve ao White e ao Black, e `roteiros/black2_criar.txt` ao Black 2 e `roteiros/white2_criar.txt` ao White 2): o nosso motor e o melonDS criam o save pelo menu e o continuam nas três combinações, **0,00% entre elas** em cada jogo (o ponto era o `down` depois do diálogo, que leva à caixa do inicial; o roteiro genérico parava ali). **White 2** só funcionou com um roteiro próprio (o genérico digitava números no nome); no A x B a diferença é de 0,33% (animação) e A x C de 0,00%. **Tentados e não concluídos:** **Diamond, Pearl e Platinum** (a entrada genérica passa do aviso de saúde e chega às falas do Rowan, que abrem um tutorial com perguntas SIM/NÃO na tela de baixo: "Do you understand everything so far?" pede SIM `(118,78)` e "Would you like to know more about anything else?" pede NÃO `(118,111)`; só SIM ou só NÃO, e uma troca por tempo fixo (SIM até 6.450, NÃO depois), ficam em laço no tutorial e não chegam ao nome nem ao quarto; falta um toque sincronizado com cada pergunta). (o Pearl e o Platinum com a mesma entrada: o Platinum para na fala do Rowan e no SIM/NÃO do toque). A matriz do Linux de 21/10/2026 já cobre todos |
| Relógio dentro do jogo | Medir | **Silver, Emerald e Sapphire feitos**: com `--clock` o jogo mostra a hora configurada (Silver: Pokégear "MONDAY 9:30 PM"; Emerald e Sapphire: relógio do quarto 9:30 PM); o mGBA mostra o que o jogador acertou ("SUNDAY 10:04 AM"; 10:00 AM), diferença de projeto. **Ruby** (9:30 PM), **Gold** e **Crystal** (Pokégear "MONDAY 9:30 PM") também feitos, só do nosso lado (no Crystal a mãe só fala quando se anda até a porta) |
| Batalha jogada (GB, GBA e DS) | Medir | **feita no Red (GB), no FireRed (GBA) e no White (DS)**. **Red**: a rota (`roteiros/red_batalha.txt`: escada, porta, Pallet Town, grama do Oak, laboratório, Charmander, apelido, rival) chega ao combate com o rival (Charmander contra Squirtle, Scratch, HP 16/19) e o mGBA no modo do Game Boy original dá **0,00%** em todos os quadros comparados (14.000, 14.600, 15.200, 15.800, 16.400 e 17.000, com deslocamentos de 0 a 38 quadros nos de combate). **FireRed**: a rota (escada, porta, Pallet Town, grama do Oak, laboratório, Bulbasaur, apelido, rival; `roteiros/firered_batalha.txt`) chega ao combate com o rival, e o mGBA com as mesmas entradas dá **0,00%** nos quadros 12.400, 12.900, 13.400 e 13.900 e 0,16% no 14.900 (um quadro de transição, o 14.400, dá 29% pela janela). **White**: depois da escolha do inicial vêm o combate com o Cheren e o da Bianca (Tepig contra Snivy e depois contra Oshawott), jogados até o fim; no melonDS o mesmo combate sai com a mesma interface e as mesmas falas, e só o HP e as rolagens diferem (Tepig 18/22 contra 14/22), então a comparação quadro a quadro fica em 3% a 92% pelo RNG e pela linha do tempo. **Antes, tentada sem concluir** no Emerald: a primeira batalha fica depois do quarto, do relógio, da cena da TV e da Route 101; a partir do save da sala a mãe **bloqueia a porta** até a visita ao quarto (`down` por 160 quadros só dispara a fala dela), então a rota passa pelo roteiro do relógio e ainda volta pela escada; o executor aceita 256 apertos (`--press`), o que obriga o `A` de 60 em 60 quadros. Nos dois lados a igualdade do RNG de combate segue sem prova. **No Red** a primeira tentativa parou ao lado da segunda casa de Pallet Town (o `up` não passa: é preciso ir à abertura de grama, um pouco à direita e acima); ficou resolvida com a mesma geometria do FireRed. No DS o roteiro genérico do White parava na cena do Cheren e da Bianca: o que faltava era um `down` depois do diálogo, que leva à caixa do inicial |
| Crystal 640/641 (caixa Boy/Girl) | Mitigar | **não feito** |
| Troca jogada na tela entre jogos diferentes | Mitigar | **tentada no Red e não concluída**. Fiz a rota real: bedroom → Oak → Charmander → combate com o rival (2 vezes: o save no laboratório antes de sair repete o desafio) → **save depois do combate** (952 bytes não zero) → saída de Pallet pela abertura da Route 1 (pela fileira de cima: `right:170`, `up:250`, achada com a imagem ampliada) → combate com um Pidgey selvagem → Route 1, parando no morro da primeira placa. O que impede de terminar **não é o motor, é o jogo**: o atendente do Cable Club do Game Boy só funciona com a **Pokédex** (entrega do pacote do Oak: Viridian, Pallet, Viridian), o do Color só depois de um evento da história (flag `0x1F`) e o do GBA só com a Pokédex (ver [conexao-entre-janelas.md](conexao-entre-janelas.md#o-que-o-jogo-exige-descoberto-no-jogo-real-não-é-defeito-do-motor)); depois é preciso chegar ao Centro Pokémon, subir e **os dois jogadores falarem com o atendente quase juntos**, com dois processos em rotas idênticas e o limite de 256 apertos do executor (emendando saves). Estimativa: dezenas de milhares de quadros e várias centenas de apertos por jogo. Só a conexão foi medida (14 pares) e Red↔Red foi jogada na tela na primeira geração |

## Som

| Limitação | Classe | Resultado |
| --- | --- | --- |
| Som nunca ouvido por uma pessoa | Impossível (ouvir) / Mitigar | **20 WAVs nossos e 20 da referência** em `build/wav/` (30 s de cada jogo, mesma entrada) para ouvir lado a lado; medido: nenhum DC (≤ 2), corte só em 3 amostras do HeartGold e do SoulSilver, razão de RMS com o mesmo passa-altas de 28 Hz: Game Boy e Color 1,01 a 1,07, GBA 0,98 a 0,99, DS 0,97 a 1,09 (Diamond, Pearl e Platinum a +8% e +9%: o melonDS não interpola por canal e reamostra a 48 kHz, o nosso reamostra linearmente a 44,1 kHz); R6 corrigido |

## Recursos que faltam

| Limitação | Classe | Resultado |
| --- | --- | --- |
| GBA: ROM com save EEPROM é recusada | Decisão | **mantida**: nenhum dos 20 jogos a usa (a recusa já traz uma mensagem clara); implementar exigiria uma ROM de teste de EEPROM para validar contra o mGBA |
| GBA: escritas no RTC ignoradas (exceto o status) | Decisão | **igual ao mGBA** (lido no `gpio.c`: aceita os bytes de data e hora mas devolve sempre a hora do computador); o relógio do jogo segue o do PC ou o `--clock` |
| Game Boy: `STOP` como `NOP` | Decisão | **mantida**: nenhum jogo do projeto usa; o `STOP` da troca de velocidade do Color é tratado à parte |
| DS: FIFO de comandos do 3D com tempo (DS-11) | Mitigar | **sem efeito visível medido**: as cenas 3D dos 9 jogos (título, abertura, 3.900 quadros) ficam em 0,00% a 0,74% contra o melonDS; fica como opção futura |
| DS: infravermelho (Pokéwalker), Wi-Fi, microfone real, DSi | Impossível | o protocolo do Pokéwalker não existe documentado a ponto de implementar; Wi-Fi e DSi estão fora do escopo decidido |
| Super Game Boy, outros MBCs, macOS, save states, trapaças, vídeo | Decisão (já decidido) | nada a fazer |
| Controle físico; aparelho real; jogo terminado; outras distribuições Linux; Windows anterior ao 10 1803 | Impossível | nada a fazer aqui |

## O que fica para a próxima

Roteiros de jogo (batalha, relógio, salvar no jogo) com o mesmo RNG e o mesmo `--clock` nos dois lados; as 39 bordas de sub-ciclo do Gambatte; o modelo do destino do DMA (N5-09); integração contínua nos dois sistemas.
