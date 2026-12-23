# Nintendo 3DS: histórico de medições e investigações

Anotações de outubro e novembro de 2026, tiradas de [nintendo-3ds.md](nintendo-3ds.md) em 23/12/2026. Descrevem o motor **de quando foram escritas**: quase todos os defeitos e limites citados aqui já
foram corrigidos (a cena preta, a música muda, os 25 quadros/s). Servem para saber como cada causa foi achada. O estado atual está em [nintendo-3ds.md](nintendo-3ds.md).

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

### Levantamento de uso da GPU

**Levantamento de uso da GPU (3/11/2026).** Antes de implementar os recursos que faltam, contei o que os jogos pedem: os 8 jogos rodaram 3.000 quadros (A a cada 200, `--clock` fixo, `--trace`) e se
contaram os valores distintos dos registradores do rastro de cada desenho (46.664 desenhos no X, 46.488 no Y, 39.265 no Omega Ruby, 39.763 no Alpha Sapphire, 29.077 no Sun e no Moon, 33.164 no Ultra Sun
e no Ultra Moon). **O modo de névoa (bits 0 a 2 do registrador `0xE0`) é 0 em todos eles**: névoa e gás não são usados nas introduções. **A iluminação por fragmento só aparece no X e no Y** (13.380
desenhos, 29%; o mesmo número de desenhos tem `cull=2`). Os desenhos de sombra, mapa de normais e cubemap **não foram contados** (o rastro não imprime esses registradores) e **só as introduções foram vistas**: o mundo, as
batalhas e os menus podem pedir outros recursos, então isto serve para ordenar o trabalho, não para descartar nada. Também chama a atenção a parcela de desenhos **sem nenhum fragmento**: 28% no X e no Y, 14% no Omega Ruby, 13% no Alpha Sapphire, 20% no Sun e no Moon e 14% no Ultra Sun e no Ultra Moon. No X e no Y o total (13.027 e 13.018) é próximo ao de desenhos com iluminação (13.380); no desenho 8 do quadro 1500 do X os vértices têm osso 0 e a matriz do osso 0 só tem translação (a peça está escondida), então **zero fragmentos ali é o esperado** e não prova que falte um modelo (veja a pendência do X e do Y); no Omega Ruby e no Sun os grupos mais frequentes são quadros pequenos de interface (6 vértices, texturas de 64x64 a 128x128), que podem ser legítimos (alfa zero, fora do recorte); não os conferi um a um.

### Chamadas sem implementação

**Chamadas sem implementação (3/11/2026).** Para a auditoria de serviços o motor anota **cada comando de serviço (ou `svc`) que o jogo chama e ele só responde com sucesso**, com a contagem (antes só
guardava o último), e imprime a lista no fim do `--headless` (`svc_miss` e `svc_miss_report`). Nos 3.000 primeiros quadros dos 8 jogos (A a cada 200) a lista tem de 26 a 29 linhas e é quase a mesma em todos:
**nenhum serviço que não existe foi pedido e nenhum `svc` sem implementação foi chamado.** Em volume, quase tudo são chamadas por quadro: o `gsp::Gpu` `0x0008` (1.500 a 2.100 vezes) e o `dsp::DSP` `0x0013` e
`0x0014` (2.200 e 4.200 vezes no X e no Y; só o `0x0013`, 360 a 420 vezes, nos outros), que **provavelmente** são operações de cache (a memória do motor é coerente, então não há o que fazer; é a numeração que conheço do 3dbrew, **não conferida no Azahar**). O resto são
chamadas únicas de inicialização: `ndm:u` (`0006`, `0007`, `0014`), `boss:U` (`0001`, `0003`, `002F`, `0030`), `frd:u` (`0008`, `0011`, `0017`, `0032`), `APT` (`0043`, `004B`, e `0055` no Omega Ruby, no
Alpha Sapphire e nos de Alola), `fs:USER` (`0861`, `0862`, `080D`), `fs:file` (`0808`, `080A`), `ldr:ro` `0002` e `dsp::DSP` `0007` e `0017`. Só no X e no Y aparece o `y2r:u` (`000D` 81 a 82 vezes,
`002B` e `002C`) e só no Sun, no Moon, no Ultra Sun e no Ultra Moon o `gsp::Gpu` `001F` (178 a 218 vezes). **Falta decidir cada uma** (implementar ou documentar o porquê de o stub bastar), o que
pede o nome e o efeito do comando no Azahar; isto cobre só as introduções, e o mundo e as batalhas devem chamar outros.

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

## Trechos retirados de nintendo-3ds.md em 23/12/2026

Textos do tempo da construção, substituídos no documento atual. Os números são os da data de cada um.

### Desempenho da CPU até 23/12/2026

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

### Cobertura de 4/11/2026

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

### Primeira medição do roteiro (3/11/2026)

**Primeira medição (3/11/2026, X, `--clock 2026-01-15T12:00`):** o roteiro `3ds/roteiros/X/abertura.txt` (cinco passos: três falas conferidas por recorte da caixa, a caixa que fecha e a que abre) chega a
**4 de 5 passos** (909, 320, 970 e 8 quadros) e **falha no quinto, a caixa que deveria abrir depois de "We live together…"**, com a tela de falha igual à do travamento descrito acima; duas execuções com
o mesmo relógio deram os mesmos quadros por passo e a mesma tela de falha (0 bytes de diferença). É o travamento do X virado em teste que roda sozinho, sem olhar capturas.

### Empacotamento em 5/11/2026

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

### Linux, sanitizadores e mutações até 5/11/2026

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

## Lista de pendências de 31/10 a 6/11/2026

A lista de trabalho daquele período, com as medições de cada item. O que continua aberto está em [nintendo-3ds-pendencias.md](nintendo-3ds-pendencias.md).

### 0. Método e infraestrutura de verificação (fazer primeiro, destrava o resto)

Sem isso, os outros itens não têm como ser dados como prontos.

- ☐ **P0 – Captura atômica do Azahar.** Hoje fila GX, memória e alvo de renderização são lidos em instantes diferentes, e a comparação
  (`golden`) sai inválida (o alvo pode ser de outro quadro). Criar um procedimento único: ler a fila GX, as listas de comandos, a FCRAM/VRAM e o alvo no
  mesmo quadro (travar pelo contador de VBlank da memória compartilhada do GSP e repetir até duas leituras consecutivas baterem). Salvar o resultado como
  arquivo de "ouro" por cena (fora do repositório, como as ROMs).
- ☐ **P0 – Harness `golden` oficial** no `systems/3ds/tests` (ou `scripts/`): carrega uma captura, reexecuta fills + listas no nosso motor e compara
  com o alvo do Azahar pixel a pixel, imprimindo o primeiro pixel diferente, o desenho responsável e o estado do PICA nele. Hoje é só um rascunho no
  scratchpad.
- ☐ **P0 – Atalho do Azahar documentado e reproduzível.** Script versionado (`systems/3ds/scripts/azahar-*.py`) que ajusta o `qt-config.ini` com o
  Azahar fechado (`enable_rpc_server` e `graphics_api=0`, incluindo as linhas `\default`), abre o jogo, espera ~5 s, lê a memória e **restaura a
  configuração original** do usuário (cópia em `%TEMP%`). O Azahar reescreve o arquivo ao abrir e ao fechar.
- ☐ **P0 – Quadro parado dos dois lados.** Mecanismo para levar nosso motor e o Azahar ao mesmo ponto lógico (mesma tela, mesma fase da animação):
  por exemplo, comparar pelo contador de quadros da cena do jogo, ou injetar o mesmo estado (`POKE`) e fixar o relógio (`--clock`/`FIXTIME`). Sem isso
  o "37.365 pixels diferentes" da tela de idioma continua sendo só um teto.
- ☐ **P1 – Referência de som.** Gravar o áudio do Azahar (loopback ou saída do DSP) em pontos fixos e comparar com `--wav` do nosso motor: RMS, pico,
  ausência de clipping e espectro por faixa (mesmo critério do DS).
- ◐ **P1 – Painel de status em `docs/`** (5/11/2026): a tabela por jogo × cena está em [../jogos.md](../jogos.md#painel-de-status-do-3ds-23122026) (abre, abertura e título, nome do jogador, mundo, batalha,
  menu, salvar e continuar), com "visto / parcial / defeito conhecido / não alcançado". **Falta:** preenchê-la de verdade, o que depende de passar da primeira cena em cada jogo (itens 1 e seguintes).

### 1. Cenas que hoje saem erradas (corrigir com o método do item 0)

Para cada uma: capturar do Azahar (item 0), reexecutar no nosso motor, achar o primeiro desenho/registro/serviço que diverge, corrigir, **acrescentar
teste e mutação**.

- ◐ **P0 – X e Y: modelos 3D e fundo verde-água da tela de título.** **Feito em 3/11/2026:** o sentido do culling de faces estava ao contrário (quase todo modelo 3D do
  X e do Y usa `cull=2`), então a cena inteira sumia; com a correção aparecem o chão em grade e a cúpula da abertura (teste de regressão e duas mutações no `engine_test`).
  **Falta (a confirmar):** possivelmente o Professor Sycamore e os outros modelos com iluminação (`light=1`), que geram zero fragmentos em muitos desenhos: o shader de vértices deles foi
  desassemblado (chamadas, bones indexados por `a0`, `LOOP`, `IFU/IFC`) e o interpretador o executa de forma coerente, então a causa provável é a falta da iluminação por
  fragmento e/ou o dado dos vértices; o fundo verde-água do título e o desenho extra de 512x256 da lista do Azahar seguem sem causa. Dump de shader e uniformes: o rastro
  de GPU (`GPUFROM`/`GPUTO`) imprime `[sh]`, `[shcode]`, `[desc]` e `[unif]` por desenho, e `scratchpad/shdis.py` o desassembla. **Medido em 3/11/2026** (X, quadros 1500 e 1501, com um despejo local dos vértices, não versionado): dos 12 desenhos com iluminação, 8 geram 0 fragmentos. Em um deles (o 8º, 90 vértices) o shader é o de modelos com ossos, mas **todos os vértices têm índice de osso 0 e peso 0, e a matriz do osso 0 (`c25..c27`) só tem translação (rotação e escala zero)**, que é o jeito comum de **esconder** uma peça; ao menos esse desenho pode estar certo. Em 5 dos 6 que listei o primeiro vértice sai com w negativo (atrás da câmera, recortado). **Não há evidência de que falte algum modelo**: o "Sycamore ausente" era uma suposição minha, e não sei se ele aparece nesse trecho da abertura. Para decidir é preciso ver a mesma cena no Azahar (a pergunta mais barata, para quem vê o jogo: o que aparece na tela de cima durante "I am Augustine Sycamore…"?).
- ☑ **P0 – Omega Ruby e Alpha Sapphire: cena 3D/2D de abertura (Birch no palco).** **Resolvido em 5/11/2026:** a causa era o endereço de textura na VRAM física lido do FCRAM (veja "Terceira causa" em nintendo-3ds.md); o Professor Birch aparece no palco sob o holofote ("My name is BIRCH.", quadro 1.499) e a apresentação segue em 3D até o quadro 4.599 (floresta, Tropius, céu com um pássaro). **Também em 5/11/2026:** o erro fatal (`err:f`) do Omega Ruby depois do nome vinha do `svcCreateMemoryBlock` com a ordem dos registradores errada (e de `ControlMemory` PROTECT que perdia o ponteiro da página); corrigidos, o jogo passa do nome e chega ao AreaNav dentro do caminhão (quadro 9.500), onde só o A não o move; com os direcionais a porta abre, o jogador desce e a Mãe fala em Littleroot ("A! You're here at last!", quadros 10.200 a 12.390). Depois o jogo leva o jogador para dentro da casa (Mãe, Machoke da mudança) e, no quadro 14.000, ele ganha o controle com o AreaNav "Littleroot Town" na tela de baixo (a tela de baixo preta nas cenas é do jogo); o Alpha Sapphire dá as mesmas capturas. Falta andar fora, a escolha do inicial e comparar com o Azahar. Texto original:  A caixa de diálogo aparece, o fundo fica preto. Verificar se o jogo
  emite desenhos (lista de GX) e se o nosso rasterizador os apaga; se não emite, achar o serviço/estado que falta. Comportamento depende dos segundos
  do relógio (`FIXTIME` para reproduzir).
  **Medido em 5/11/2026 (`--headless --threads`, quadro 2.500):** nenhuma thread gira nem fica sem CPU: todas estão em esperas comuns (árbitros, notificações do `srv:` e do `APT:A`, a interrupção 2 do DSP) e só a do VBlank
  está pronta; **não é o problema de agendamento do X/Y**, então a cena preta vem do desenho ou do estado, não de thread faminta.
- ☑ **P0 – Sun, Moon, Ultra Sun e Ultra Moon: janela da conversa cinza.** **Resolvido em 5/11/2026:** o Professor Kukui aparece animado na janela. Duas causas de endereçamento: o endereço do buffer do salto de comandos é virtual linear nesses jogos e o alvo de renderização do modelo (VRAM física) era lido como virtual (veja "Terceira causa" em nintendo-3ds.md). Depois da pergunta da foto do Passaporte (que **não** bloqueia: com direcionais e A o jogo segue; a câmera não é pedida) vêm a escolha do avatar (grade de 8 retratos), "You OK with the one you chose, yeah?", o nome pelo toque e as cenas 3D de Alola (a Lillie correndo na estufa de vidro, até o quadro 12.390); falta passar dessa abertura. Texto original: **Medido em 5/11/2026 (Sun, quadros 2.000 a 2.003, com o salto de buffer):** o jogo desenha só interface na tela de cima (fundo, ícones, barra de título e texto), **nenhum modelo 3D** nem outro alvo de renderização; o cinza é a cor da limpeza do alvo; **nenhuma chamada a `cam:u`** nos 2.000 primeiros quadros (só na pergunta da foto, ~4.600, a janela vira o visor da câmera, que não é emulada). O jogo não emite desenhos 3D para ele. Comparar a sequência
  de serviços/IPC e de comandos GX com a do Azahar; suspeitos: carregamento assíncrono de recursos (threads de leitura de arquivo, `fs` com
  `ReadFile` paralelo), `gsp` (ordem das interrupções PSC/PPF/P3D), páginas compartilhadas, `hid`, SD/`ExtSaveData`.
  **Medido em 5/11/2026 (`--headless --threads`, quadro 3.000, Sun e Ultra Sun):** todas as threads esperam em árbitros ou em notificações e só a do VBlank está pronta; **nenhuma gira nem fica sem CPU**, então não é
  thread faminta (o descarte vale para o agendamento: o carregamento assíncrono continua suspeito por outras razões). Os comandos do `gsp::Gpu` sem implementação nessa cena (identificados pela tabela pública, não conferidos no Azahar) são `FlushDataCache` (1.498
  vezes), `StoreDataCache` (178), `AcquireRight` e `SetLcdForceBlack` (1 cada): cache e posse da GPU, que não mudam o que se desenha num motor que não tem cache.
- ◐ **P0 – Passar da primeira cena em todos os 8 jogos.** **Estado em 6/11/2026 (só por capturas, sem comparação com o Azahar):** o X e o Y passam do nome, andam pelo quarto, descem a escada e chegam à sala com a Mãe falando do espelho; o Omega Ruby e o Alpha Sapphire passam do nome, do caminhão de mudança e da saída (a Mãe em Littleroot) e entram na casa, onde o jogador ganha o controle no quadro 14.000 e **anda até a mesa de jantar**; o Sun passa do nome, das cenas 3D de Alola (a Lillie na estufa), do **logotipo do jogo** e da vista aérea de Melemele e da **Mãe com um Meowth**, e chega à **casa de Alola à noite** e ao **quarto do jogador** (quadro 19.990, com listras verdes verticais que podem ser efeito do jogo ou defeito de renderização); o Moon, o Ultra Sun e o Ultra Moon chegam ao nome do jogador. **Nenhum chegou ainda** ao mundo aberto fora das cenas iniciais, a uma batalha ou a salvar pelo menu do jogo. Antes (3/11/2026): os 8 chegavam à primeira cena e paravam ali (teclado de nome, texto do Birch, título).
  Meta por jogo: criar personagem, entrar no mundo, andar, abrir o menu, iniciar uma batalha, salvar, fechar e continuar do save. Cada passo falho vira
  uma pendência numerada nesta lista. **Medição (3/11/2026):** o executor de roteiro (`--headless --roteiro`, em [nintendo-3ds.md](nintendo-3ds.md), parágrafo "Roteiro de jogo") está feito e o roteiro do X (`3ds/roteiros/X/abertura.txt`, fora do repositório) chega a **4 de 5 passos**, falhando na caixa que deveria abrir depois de "We live together…". **Falta:** os roteiros dos outros 7 jogos, condições de memória (endereços achados comparando com o Azahar) e ir além da primeira cena.
- ☐ **P1 – Diferença de pixels na tela de idioma do X** (37.365 de 96.000) e em todas as telas estáveis: reduzir a 0 onde o PICA for determinístico, ou
  documentar a causa residual (ver itens 2 e 3).
- ◐ **P1 – Determinismo entre execuções** (5/11/2026): no motor, `time(NULL)` só é lido ao fixar o relógio do console; depois o tempo do jogo é a soma de ticks emulados. Com `--headless --clock` eram duas
  leituras (uma para calcular o deslocamento e outra dentro de `n3ds_set_clock`): se o segundo virasse entre as duas, o jogo começava 1 s depois. Hoje é um instante só (`n3ds_set_clock_at`, testado com
  valor exato; 2 verificações e 3 mutações `relogio-*`). O resto do motor não lê o relógio do PC (busca por `time(`, `SDL_GetTicks` e `rand`: só o `main.c` usa para o ritmo e as estatísticas). **Evidência:** as 24
  capturas saem idênticas à base em execuções de dias diferentes e depois de cada mudança que não devia alterar o desenho (3/11 a 5/11/2026), com a rasterização em 8 threads. **Falta:** provar que o resultado
  não depende do número de threads do pool (não há como fixá-lo sem mexer no código) nem de endereços do host, e o Omega Ruby **sem** `--clock`, que começa na hora do PC e por definição não se repete.

### 2. GPU PICA200 (fidelidade visual)

Recursos ainda **não implementados** em `pica.c`/`gpu.c` (cada um precisa de teste sintético, comparação com o Azahar e mutação):

- ◐ **P1 – Iluminação por fragmento** (3/11/2026): feita em `pica_light.c` (luzes, tabelas, oito configurações, geometria, dois lados, quatérnion; 17 verificações e 11 mutações `luz-*`) e ligada ao combinador; a abertura do X mostra agora a pintura com os Pokémon. **Falta:** sombras (`enable_shadow`), mapa de normais (`bump_mode`) e comparar pixels com o Azahar.
- ☐ **P1 – Névoa** (tabela de névoa, modo de profundidade, cor) e **gás** (modo de densidade e de cor).
- ☐ **P1 – Sombras** (textura de sombra, projeção) e **cubemaps** / texturas de projeção (unidade de textura 3 com cubo e projeção).
- ◐ **P0 – Abertura do X e do Y para** depois de "We live together…" (histórico em [nintendo-3ds.md](#travamento-da-abertura-do-x-e-do-y)): **causa achada e corrigida em 5/11/2026**: o motor
  fazia rodízio entre threads de mesma prioridade e o Azahar não; com o agendamento cooperativo a abertura segue e o **X chega à tela de nome** (`DllStrInput`). 4 verificações e 3 mutações `kernel-agenda-*`. **Depois:** o X digita o nome, vê a fala da
  porta e, no quadro 7.527, o motor parava por um defeito do `DisplayTransfer` com escala (a saída era o dobro do que o jogo reservava e zerava objetos vizinhos), **corrigido** (veja "Travamento" em nintendo-3ds.md);
  depois disso a tela ficava preta com o jogo num laço de erro, e a causa era o **`LoadCRO` do `DllField`** (quadro 8.742) sem páginas livres no FCRAM da aplicação: **corrigido** (a imagem do módulo fica na memória do anfitrião; veja nintendo-3ds.md). O X agora carrega o mundo, a GPU volta a trabalhar e a tela de baixo mostra o menu do PSS. A **tela de cima** continuava preta porque o motor ignorava o **salto de buffer de comandos da GPU** (`CMDBUF_JUMP`, registradores `0x238` a `0x23D`): o X põe os desenhos em buffers separados; **corrigido** (veja nintendo-3ds.md): o X mostra o Professor Sycamore, o quarto do jogador e o personagem no mundo. **Falta:** chegar ao espelho da sala (a troca de roupa), sair de casa e andar fora (verificados: andar no quarto, descer a escada e a fala da Mãe sobre o espelho), criar personagem/mundo, a lentidão (de ~14 para ~24 quadros/s no mundo, meta 30) e comparar com o Azahar. **O Y já foi conferido à parte** (5/11/2026): as mesmas seis capturas do X até o quadro 10.000.
- ◐ **P1 – Shader de geometria** (3/11/2026): a unidade própria, `SETEMIT`/`EMIT` (posição do vértice, flag de primitiva, inversão do sentido), os uniformes booleanos, inteiros e de ponto
  flutuante, a permutação de entrada e o modo ponto estão feitos (9 verificações e 12 mutações `gs-*`); com ele o Omega Ruby passa a desenhar o logo da abertura e a bola de Poké (o X e o Y também usam o modo ponto). **Falta:**
  os modos de primitiva variável e fixa (o hardware entrega os vértices em registradores de uniforme, como o `libctru` descreve; a aproximação atual provavelmente está errada e nenhum jogo os usou ainda),
  a estratégia de recorte da geometria emitida e comparar pixels com o Azahar.
- ◐ **P1 – LOD, mipmaps e filtros** (nível de detalhe, bias, filtro mipmap, borda/wrap/espelho em todas as unidades). **Feito em 5/11/2026:** os 4 modos de borda (prender, cor de borda, repetir, espelhar)
  nos dois eixos, 16 combinações, 64 pixels cada, com a amostragem do vizinho mais próximo na unidade 0, contra a conta feita no teste (6 mutações). **Falta:** o nível de detalhe, o `bias`, os mipmaps e
  o filtro entre níveis (o motor não os tem: sempre amostra o nível 0), o filtro linear nas bordas com cada modo, e as unidades 1 e 2.
- ☐ **P1 – Texturas procedurais** (unidade 3) e **modo de textura com coordenadas de outra unidade**.
- ◐ **P1 – Todos os modos do combinador** (5/11/2026): **testados contra um modelo com números reais escrito no `engine_test`**: as 8 funções (substituir, modular, somar, somar com sinal, interpolar,
  subtrair, multiplicar e somar, somar e multiplicar) de A, B e C (a cor primária, a constante do estágio e o buffer) com as escalas 1, 2 e 4, em RGB e em alfa; os **10 operandos de cor** e os **8 de alfa**
  ("um menos", alfa, vermelho, verde e azul); o **produto escalar** (DOT3_RGB e DOT3_RGBA); 11 mutações. **Desde 23/12/2026 a comparação é exata**: cada estágio arredonda para 8 bits e só depois multiplica pela escala, como nos renderizadores de hardware do Azahar (antes o motor truncava); a única
  folga é a "soma com sinal", que cai sempre no meio de dois valores. **Falta:** medir o arredondamento num console, a escala aplicada ao DOT3 (o motor não a aplica; a documentação consultada não diz), o corte entre a soma e a multiplicação em "somar e multiplicar" (o motor corta a soma em
  1,0 antes de multiplicar), as seis fontes com todas as combinações de operandos, e os atualizadores do buffer (`0xE0` a `0xFD`) em sequência de vários estágios.
- ◐ **P1 – Teste de alfa, estêncil, profundidade e escrita por canal / mistura / operações lógicas** (5/11/2026): **testados contra um modelo escrito no `engine_test`** (a partir da documentação pública do
  PICA200, não de outro emulador): a **mistura inteira** (5 equações x 15 fatores de origem x 15 de destino, em RGB e em alfa, com a cor constante; exata desde 23/12/2026, com o resultado arredondado
  ao valor mais próximo), as **16 operações lógicas** por nome, as **8 funções do teste de alfa** contra a referência -1, igual e +1, as **16 máscaras de cor**, as **8 funções do teste de profundidade** contra menor, igual e
  maior (e a escrita da profundidade desligada pelos dois bits que a controlam), as **8 funções do estêncil**, as **8 operações do estêncil nos 3 pontos** (falha do estêncil, falha da profundidade, passou) com
  0, 5 e 255 (saturação e volta) e a **máscara de escrita do buffer de estêncil**; 26 mutações. **Achado e corrigido:** o motor ignorava a máscara de escrita do estêncil (bits 8 a 15 do registrador do teste) e
  gravava sempre o byte inteiro; as 24 capturas dos 8 jogos continuam com os mesmos hashes. **Falta:** a máscara de entrada do estêncil (bits 24 a 31) com valores que não sejam 0xFF, a profundidade em D16 e
  D24 (os testes usam D24S8), a mistura nos alvos RGB565, RGB5A1 e RGBA4 (a conta fica em 8 bits e o arredondamento na gravação não foi conferido) e os modos reservados das equações (5 a 7 viram soma).
- ◐ **P1 – Formatos de alvo de renderização** (RGBA8, RGB8, RGB565, RGB5A1, RGBA4 e profundidade 16/24/24+8) e **texturas HILO8, A4, L4, LA4 etc.** (5/11/2026): **ETC1 e ETC1A4 testados** contra um
  decodificador de referência escrito a partir da especificação do formato (64 tiles aleatórios de cada um, modos individual e diferencial, as duas orientações, as oito tabelas; 12 mutações): a textura
  desenhada dá os mesmos 64 pixels da mesma imagem em RGBA8; blocos do modo diferencial fora da faixa (base mais delta fora de 0 a 31) são proibidos pela especificação e o motor os trunca em 5 bits, sem
  teste. Os demais formatos de textura (RGBA8 a A4) têm o teste de um pixel por formato (8x8, filtro mais próximo). **Alvos de renderização** (5/11/2026): os cinco formatos de cor (RGBA8, RGB8, RGB5A1, RGB565, RGBA4) têm o
  teste de onde cada campo cai nos bytes da memória, o RGB8 também o da leitura do destino, e a profundidade D16, D24 e D24S8 o da função "menor" com a gravação; **achados e corrigidos:** o RGB8 não era
  tratado (era lido e gravado como 16 bits) e em D16 a profundidade lida replicava os bits e a do fragmento não (um empate virava "menor"); as 24 capturas dos 8 jogos não mudaram. **Falta:** os formatos de
  textura em larguras e alturas que não são múltiplas de 8 (e em todos os alinhamentos de bloco), a conferência de todos os texels dos formatos que não são ETC1, a ordem de bytes do ETC1A4 (o alfa em nibbles,
  coluna por coluna, é a que o motor assume e nenhum documento consultado confirma), o arredondamento da conversão para 5, 6 e 4 bits (o motor trunca) e o alvo em tamanhos que não são 8x8.
- ◐ **P1 – Regras de rasterização do hardware** (5/11/2026): **testados contra a conta feita no teste:** o mesmo quadrado como lista, tira, leque e com índices de 8 e de 16 bits (inclusive índices acima
  de 255) cobre cada um dos 64 pixels exatamente uma vez (com mistura aditiva, uma lacuna dá 0 e uma cobertura dupla dá 128), com o culling ligado (a tira troca a ordem dos triângulos pares); o par de
  triângulos que divide uma aresta horizontal; e os três modos do recorte (desligado, só dentro e só fora). **Achados e corrigidos:** o pixel cujo centro cai sobre uma aresta compartilhada era contado nos
  dois triângulos (a diagonal de um quadrado era misturada duas vezes: agora vale a regra do triângulo que "possui" a aresta) e o modo 1 do recorte (só fora) era ignorado. A regra mudou 10 a 27 pixels por
  imagem em 8 das 24 capturas dos jogos, que foram refeitas (`docs/referencia/SHA256SUMS-3ds`). 9 mutações. **Falta:** qual dos dois triângulos o hardware escolhe numa aresta compartilhada (a regra aqui é
  consistente, não medida: só afeta atributos de pixels de aresta), a cobertura em subpixel (o motor decide no centro do pixel, em ponto flutuante), o `viewport` com deslocamento e escala fora do padrão, o
  deslocamento de profundidade e o `Draw*` com a ordem de atributos permutada, e medir tudo isso contra o Azahar.
- ◐ **P1 – Interpretador de shader** (3/11/2026): um teste por instrução e por modo de endereçamento no `engine_test` (67 verificações, com `pica_run_vs` exposta só para teste):
  `ADD`, `MUL` (com `0*inf=0`), `DP3`, `DP4`, `DPH`, `DST`, `EX2`, `LG2`, `RCP`, `RSQ`, `SGE`, `SLT`, `FLR`, `MAX`, `MIN`, `MOV`, `MOVA` (`a0.x` e `a0.y`), as variantes invertidas
  (`DPHI`, `DSTI`, `SGEI`, `SLTI`), `MAD` e `MADI`, negação e swizzle por operando, máscara de destino, `CMP` (seis comparações) com `IFC` (as quatro combinações de condição),
  `IFU`, `CALL`/`CALLC`/`CALLU`, `LOOP` com `aL` (início e passo), `BREAK`, `BREAKC`, `JMPC`, `JMPU` (e o bit de inversão), `NOP` e `END`; 28 mutações `sh-*`.
  **Falta:** `LITP` (a implementação atual não foi conferida contra o console), a precisão float24 (hoje o interpretador usa `float` de 32 bits), NaN e infinito além do `0*inf`, `MOVA` com valores
  negativos e fora de faixa, o limite de profundidade das chamadas, a ordem das saídas (`outmap`) e a comparação com o Azahar.
- ◐ **P1 – Transferência de exibição** (5/11/2026; **a dimensão de saída com escala é a de antes da redução, achada pelo X: a saída real é a metade em cada eixo reduzido**): **testada contra um modelo escrito à parte** (Morton escrito por entrelaçamento de bits, média por canal da caixa de pixels, canais curtos expandidos
  repetindo os bits altos): 300 casos de dados aleatórios de semente fixa (5 formatos de entrada × 5 de saída × escala 1:1, 2:1 na horizontal e 2:1 nas duas direções × inversão × saída linear e em blocos),
  comparados byte a byte, inclusive o que fica depois do fim da saída; a **cópia crua** (bit 3) também. O **`TextureCopy`** passou a tratar a cópia como um fluxo contínuo de `size` bytes (larguras e intervalos
  diferentes na entrada e na saída; antes pulava o resto da linha mais larga) e tem o modelo de fluxo no teste (8 casos). 15 mutações `gpu-*` novas, todas pegas. **Falta:** conferir contra o Azahar o
  arredondamento da média na redução (o modelo e o motor truncam), o tamanho copiado na cópia crua com dimensões diferentes, o valor 3 do campo de escala (tratado como 2:1 nas duas direções) e o `TextureCopy`
  com tamanho que não fecha uma linha: o modelo vem da leitura da especificação pública, não de uma medição.
- ☐ **P1 – 3D estereoscópico** (opcional, controle em 0 por decisão): garantir que `GSP` entrega o segundo framebuffer e que, com o controle 3D em 0, o
  jogo desenha uma só vez; não quebrar jogos que checam o `cfg`.
- ◐ **P2 – Desempenho do rasterizador** (3/11/2026): **medido e melhorado em 14 a 18%** (conforme o estado da máquina), ainda longe do tempo real. Na abertura do X, uma thread, 70% do tempo é o pipeline de fragmentos e só 9% é a CPU do
  jogo; quatro mudanças sem alteração de resultado levaram 1.500 quadros de 159,0 s a 131,1 s, ou de 180,4 s a 155,4 s noutra medição (capturas idênticas byte a byte nos 8 jogos), e o ganho de 2,7× das threads bate com a lei de Amdahl para 30% de
  trabalho serial. Detalhes em [nintendo-3ds.md](nintendo-3ds.md), parágrafo "Desempenho da GPU". **Falta:** medir outras cenas (batalha, mundo aberto, que o motor ainda não alcança) e a **rasterização
  assíncrona**, que é o próximo ganho grande. Original: medir quadros/s por cena (batalha, mundo aberto) em PC comum; meta de 60 quadros/s sustentados com o rastreio
  desligado (ponto de decisão G2 do plano). Se não bater, caches por estado, rasterização em blocos, SIMD portátil, e só depois pensar em JIT.
- ☐ **P2 – Resolução interna maior** (opcional): 2× e 3× da resolução nativa, como no Azahar; **não** é requisito de fidelidade.

### 3. Som (DSP)

- ◐ **P1 – Efeitos** (6/11/2026): **feitos os filtros por fonte** (simples e biquad; os jogos de 7ª geração os ligam, medido; testados contra a recorrência e duas propriedades, mutações escritas e ainda não rodadas); **medido** que nenhuma fonte ativa dos 8 jogos tem ganho nos barramentos auxiliares nas introduções (6.000 quadros cada), então reverb e atraso não têm entrada ali e seguem **não feitos** junto com o compressor/limite. Original: reverb, atraso (`delay`), compressor/limite e o filtro de um e dois polos por fonte (biquad); ganhos por barramento; a mistura de
  saída (3 barramentos intermediários) fiel ao DSP real.
- ◐ **P1 – AAC** (3/11/2026): o **protocolo** do pipe binário (canal 3) está feito, com resposta de sucesso e silêncio (4 verificações novas e 12 mutações `dsp-*`), o que destravou a música do X/Y no que tocava ao jogo esperar a resposta; **falta o decodificador de verdade** (AAC-LC em C portátil, sem biblioteca). Original: decodificador do DSP (usado pelas músicas de vários dos 8 jogos). Verificar com o traço de serviços quais jogos o pedem (`dsp::DSP`
  `DecodeAAC`/`Sleep`/`Wakeup`); implementar sem biblioteca externa (política do projeto), em C portátil, com teste sintético de quadros AAC-LC.
- ☐ **P1 – Música real nos 8 jogos**: hoje o som só foi testado com programas sintéticos. Gravar, nos mesmos pontos de cena, a saída do Azahar e a
  nossa e comparar espectro e duração; checar loops, cortes na troca de faixa, volume relativo música × efeitos.
- ☐ **P1 – Latência e sincronia**: som estável sem estalos com o `--turbo`, com o jogo pesado (quadros perdidos) e ao pausar/despausar; fila de
  amostras com tamanho fixo e nenhuma alocação no caminho da saída.
- ☐ **P2 – Volume, mudo e `--wav`** idênticos em todos os modos; teste de integração com a janela (`input_test`).

### 4. Serviços do sistema, kernel e CPU

- ◐ **P0 – Auditoria de serviços contra o Azahar.** **Ferramenta e primeiro levantamento feitos (3/11/2026):** o motor anota cada comando que o jogo chama e ele não implementa e o `--headless` lista no fim; nos 3.000 primeiros quadros dos 8 jogos são 26 a 29 comandos, nenhum serviço inexistente e nenhum `svc` faltando (a lista e a leitura estão em [nintendo-3ds.md](nintendo-3ds.md), parágrafo "Chamadas sem implementação"). **Falta** o resto abaixo: decidir cada comando contra o Azahar, e olhar além das introduções. Para cada jogo, comparar a lista (e a ordem) de portas/serviços abertos e comandos IPC chamados
  (`--trace`) com o log do Azahar (`Service.*` em `*:Trace`, ou o rastro do kernel). Todo serviço que o Azahar atende e nós só respondemos "sucesso"
  precisa de decisão: implementar de verdade, ou documentar por que o stub é suficiente. Lista mínima: `srv:`, `apt:U/S/A`, `fs:USER`, `cfg:u/s/i`,
  `hid:USER`, `gsp::Gpu`, `dsp::DSP`, `y2r:u`, `ldr:ro`, `ptm:u/sysm`, `ac:u`, `am:*`, `boss:U`, `cecd:u`, `frd:u`, `ndm:u`, `nwm`, `mic:u`, `ir:u`,
  `cam:u`, `news:u`, `nim:aoc`, `err:f`, `act:u`, `gpio`, `i2c`, `mcu`, `pdn`, `ns:s`, `pm:app`, `ps:ps`.
- ☐ **P0 – `apt`**: máquina de estados completa (suspensão, `HOME`, desligar, trocar de aplicação, `JumpToHomeMenu`, `Applet` de teclado de software,
  `LibraryApplet`, parâmetros iniciais, `Wrap/Unwrap`, notificações). O teclado de nome (que os jogos usam) é um applet no console real; hoje o jogo
  chega nele — conferir que a entrada e a saída (nome escolhido) batem com o Azahar.
- ☐ **P0 – `fs:USER` completo**: `OpenFile`/`OpenDirectory`/`CreateFile`/`DeleteFile`/`RenameFile`, `FormatSaveData`, `ReadFile` com `offset` e
  tamanhos de 64 bits, arquivos de arquivo (`OpenArchive`) de todos os tipos que os jogos pedem (RomFS, SaveData, ExtSaveData, SystemSaveData,
  `SDMC`, `NAND`, `NAND RO`, `GameCardSaveData`), `GetFormatInfo`, `GetFreeBytes`, `CheckPermission`, `SetSaveDataSecureValue` e o `Dummy`s que o
  Azahar responde de forma específica. Saves: o formato em disco tem de ser **intercambiável com o do Azahar** (`sdmc/`, `data/` por `title id`), ou
  a diferença deve ser documentada e a conversão oferecida.
- ◐ **P1 – `cfg`** (3/11/2026): **o idioma já é selecionável por `--lang`** (12 códigos, só na sessão; 6 verificações e 7 mutações `lang-*`; conferido no X: com `fr` as falas saem em francês, "Bienvenue dans le monde des Pokémon !"). **Falta** `--region` separado do idioma (a região hoje segue o `--lang`, 5/11/2026), os demais blocos, a escrita persistente por perfil e guardar o idioma por perfil. Original: todos os blocos que o Azahar entrega (idioma, país, região, data de nascimento, nome do usuário, ajuste do console, tela
  estereoscópica, `CountryInfo`, `ParentalControl`, `EULA`), escrita em `cfg:i`/`cfg:s` persistente por perfil; idioma e região selecionáveis
  (`--lang`, `--region`) em vez de fixos.
- ☐ **P1 – `hid`**: circle pad com zona morta e tabela de escala do console, toque com pressão/`Touch` (X, Y, validade e filtro), acelerômetro e
  giroscópio (entrada simulada por mouse/teclas/analógico direito; valor neutro por padrão), `Home/Power/Wifi`, `ir:u` (para o `Circle Pad Pro`: fora
  do escopo), e a **frequência de amostragem** do HID (a memória compartilhada tem um anel de 8 entradas; conferir `index`, `prev`, contadores e
  `tick`).
- ◐ **P1 – `ptm`/`mcu`/`gpio`**: o `ptm:u` responde com valores fixos (tampa aberta, bateria cheia, sem carregador, sem passos; o histórico de 24 horas vem zerado em vez de lixo da pilha,
  4 verificações e 5 mutações `ptm-*`). **Falta:** fechar a tampa = suspender, brilho, `mcu`/`gpio`, e conferir os valores com o Azahar.
- ◐ **P1 – `y2r:u`** (4/11/2026): **testados** os quatro conjuntos de coeficientes (BT.601 e BT.709, faixa total e limitada), a entrada em planos de 8 bits (4:2:0) e a entrada YUYV empacotada, a saída
  RGB32, RGB24, RGB555 com alfa e RGB565, linear e em blocos 8x8, a leitura e a escrita em pedaços com intervalo, o alfa, o evento de fim e o pacote de parâmetros numa mensagem só (100% das linhas e 90% dos ramos
  do módulo). **Falta:** a **rotação** (`SetRotation` é aceito e guardado, mas a conversão não gira a imagem), as entradas de 16 bits e as 4:2:2 em planos (sem teste), `SetBlockAlpha`, e a tabela de coeficientes igual
  à do console (hoje há 4 conjuntos, de fórmulas públicas, sem comparação com o Azahar).
- ☐ **P1 – Câmera (`cam:u`), microfone (`mic:u`), `nwm`/`ac`, StreetPass (`cecd:u`), SpotPass (`boss:U`) e `frd:u`**: respostas corretas "sem
  câmera"/"sem rede"/"sem amigos" que o jogo trata sem travar (Pokémon Refresh/Poké Pelago/Festival Plaza chamam alguns); sem rede real.
- ◐ **P1 – `ldr:ro` (CRO)** (4/11/2026): **testado com módulos sintéticos** (um CRS e um CRO que se importam): as relocações ABS32, REL32, desvio ARM, PREL31 e BL do Thumb, a importação por nome, por índice e
  anônima, a exportação por nome e por índice, o rebase, `UnloadCRO`, `LinkCRO` (e `LoadCRO` sem ligar sozinho) e as recusas (assinatura, tabela fora da imagem, deslocamento dos dados fora da imagem); fuzz
  com 23 mil módulos; 88% das linhas e 12 mutações novas. **Nos primeiros 1.500 quadros de X, Y, Omega Ruby e Alpha Sapphire o traço não mostra nenhum "ro: sem resolver"** (só o módulo estático e o
  `DllLangSelect` carregam nesse trecho; os módulos seguintes, como o `DllTitle`, não foram alcançados). **Falta:** os tipos de relocação que nenhum teste usa, a entrega de símbolos anônimos ao módulo
  estático (`H_STATA`: o rebase da leva usa o endereço do módulo novo e não o do estático, e nenhum teste verifica qual é o certo), `Fixup`, `LoadCRR` com a verificação de assinatura (hoje sempre
  sucesso) e a conferência dos módulos que o X e o Y carregam depois da abertura.
- ◐ **P1 – Kernel** (4/11/2026): **testados com programas escritos à mão** (a cobertura de linhas do `kernel.c` foi de 83% para 96%): `QueryMemory`, `ControlMemory` (COMMIT, FREE, MAP, UNMAP, PROTECT,
  operação inválida e endereço desalinhado), os blocos de memória (criar mapeado ou não, desmapear, mapear de novo), `SetTimer`, `CancelTimer` e `ClearTimer`, prioridade e núcleo de thread, `GetProcessId`,
  `GetSystemInfo` e `GetProcessInfo` (que devolvem sempre zero), os limites de recurso (limite e valor atual), `Break`, `OutputDebugString` e `ExitProcess`, com 19 mutações. **Nenhum dos 8 jogos chamou um
  `svc` sem implementação** nos primeiros 1.500 quadros. **Falta:** os `svc` que o motor não tem (afinidade e processador ideal do processo e da thread, `GetHandleInfo`, `GetThreadInfo`, `SignalAndWait`,
  `OpenProcess`, `OpenThread`, `GetProcessIdOfThread`, `GetThreadContext`, `ControlProcessMemory` e `MapProcessMemory`; os jogos não os chamaram), `WaitSynchronizationN` com `wait_all` sem teste próprio,
  tempo de espera exato, prioridades em 2
  núcleos (o 3DS antigo tem o núcleo 1 só para o sistema; New 3DS fora do escopo), `TLS`, `fastmem`, **justiça do agendador** igual ao do Horizon
  (as interrupções do GSP e as threads do jogo dependem dessa ordem — já houve travamento no Omega Ruby por causa disso).
- ◐ **P1 – CPU** (4/11/2026): **cerca de 1.960 programas aleatórios** de semente fixa (`gen-test-progs.py`, com o resultado vindo de um modelo em Python escrito à parte do motor: processamento de dados, multiplicações de 64 bits, VFP de precisão simples e dupla, carga e gravação, SIMD, saturação e Thumb; o detalhamento está no item "Testes de CPU em escala") **passam todos**, e sete programas escritos à mão cobrem `MRS`, `MSR`, o CP15 (ID principal e MPIDR), `SETEND`, `BXJ` e a espera de interrupção. **Lacuna achada, não corrigida:** `SETEND BE` liga a flag E do cpsr mas **o motor não a consulta**, então as leituras e escritas de dados seguem little-endian (na arquitetura o `LDR` depois dela devolveria os bytes trocados); nenhum jogo de 3DS deveria usar dados em big-endian, e implementar custa um teste da flag a cada acesso à memória. Original: conferir ARMv6K e VFPv2 contra o Azahar em milhões de entradas aleatórias (instrução a instrução, estados dos registradores e
  flags); cobrir os casos de **FPSCR** (modo flush-to-zero, arredondamento, exceções), vetores com sobreposição, `LDM/STM` com a base na lista,
  `LDRD/STRD`, `SWP`, `UMAAL`, `PLD`, `CLREX`, `MRC/MCR` de CP15 (barreiras, TLS, contadores) e Thumb-1 completo.
- ☐ **P2 – Desempenho da CPU**: hoje 1,2 a 1,3× um núcleo do 3DS (meta 1,5×, G1 não atingida). Plano: tabela de despacho do Thumb, detecção de
  laços de espera (`wfi`/`mcr` de espera de interrupção e laços curtos de teste de flag), `cpsr` em registrador local, cache de traduções de
  endereço; **só depois** avaliar JIT. Medir com o código real dos jogos (hoje o `bench_loop` é sintético).
- ◐ **P2 – Medição de CPU por cena** (5/11/2026): `--headless --tempos` imprime a divisão do tempo entre CPU e serviços, GPU (comandos GX) e DSP, e a média por faixa de 500 quadros. Nos 8 jogos, nos 1.500
  primeiros quadros: **GPU de 95% a 98%, CPU e serviços de 2% a 4%, DSP 0%** (tabela em [nintendo-3ds.md](#tempo-por-quadro-e-para-onde-ele-vai---tempos-5112026)). **Falta:** medir por cena
  (a unidade hoje é uma faixa de quadros, não uma cena), separar a rasterização dos vértices e do combinador dentro da GPU e medir depois da primeira cena, que nenhum jogo passa.

### 5. Frontend, entrada e experiência

- ◐ **P1 – Layouts** (conferido em 3/11/2026 contra o `input_test` e o `frontend_test`, que passam): **feito e testado**: vertical, lado a lado e "tela de cima grande + baixo pequeno", troca das telas (o
  toque vai junto), escala inteira, preenchimento e mista, filtros nítido e suave, janela mínima que cobre as telas e o menu, e o mouse como caneta (coordenadas nos cantos, arrasto preso à borda, só o botão
  esquerdo). **Falta:** o fundo atrás das telas, o toque por tela sensível do dispositivo (SDL touch) e conferir o cursor numa janela real (o teste não o cobre).
- ◐ **P1 – Controles** (conferido em 3/11/2026 contra o `input_test`): **feito e testado**: o mapeamento de teclado e de controle (A/B/X/Y, L/R, Start, Select, direcional, vários botões juntos),
  remapeamento com troca quando a tecla já está em uso, teclas reservadas (Esc e F11), círculo analógico com zona morta e inclinação proporcional (e as teclas de inclinação somando por cima), turbo no
  gatilho, `--speed` (câmera lenta e máximo) e `--vsync`/`--no-vsync`, e o controle desconectado sem deixar botão preso. **Fora do escopo:** `ZL`/`ZR` e o stick direito (são do New 3DS, que o projeto não
  emula; o teste confirma "o 3DS antigo não tem ZL"). **Falta:** o toque com o botão do meio do mouse e a pausa (nenhum teste os cobre).
- ◐ **P1 – Menu e configurações** iguais ao dos outros motores (volume, layout, turbo, perfis, `--perfil`, `--config`, `--scale`, `--clock`,
  `--save`, `--shot`, `--press`, `--touch`, `--headless`, `--frames`, `--wav`), com os rótulos e os valores salvos no mesmo formato. **Feito** (3/11/2026): todas essas opções existem no `main.c` (conferidas
  no `usage` e no código), mais `--roteiro`, `--falha`, `--speed`, `--vsync` e `--no-vsync`, e o menu e as configurações são os comuns (`menu.c`, `settings.c`), que o `frontend_test` cobre na geometria.
  **Falta:** conferir a olho, numa janela real, que os rótulos e os valores salvos são os mesmos dos outros motores (nenhum teste olha isso).
- ◐ **P1 – Perfis e saves** (5/11/2026): **feito e testado:** a gravação por arquivo temporário e troca atômica (agora com `fsync` antes da troca), a **trava** contra duas janelas no mesmo save
  (`<save>.lock` com `flock`, como no Game Boy, no GBA e no DS: a segunda janela recusa com "outra janela deste jogo já está usando este save"), a **cópia de segurança** (`<save>.orig`) de um arquivo que não é
  um save deste motor ou está truncado (o original não é mais regravado por cima em silêncio; arquivo vazio não gera cópia) e o `.tmp` abandonado por uma queda de energia (ignorado na carga e consumido
  pela gravação seguinte): 16 verificações no `engine_test` e 4 mutações novas (`save-sem-trava`, `save-trava-ocupada-passa`, `save-sem-copia-do-danificado` e `save-copia-do-vazio`). **Queda de energia de
  verdade:** `systems/3ds/scripts/queda-de-energia.sh APP ROM [VEZES]` roda o jogo com `--save-lento MS[:DEPOIS]` (uma pausa de teste entre o `.tmp` pronto e a troca, a partir da gravação `DEPOIS`+1), espera
  o jogo ficar parado numa gravação, mata o processo à força e confere que o save que estava no disco tem o mesmo hash e carrega sem aviso de dano: **três quedas no X, depois de 5, 8 e 2 gravações
  (saves intermediários de 415.365, 415.402 e 415.284 bytes), deixaram o save intacto.** **Falta:** o `fsync` em si não tem teste (só a execução real o exercita, e o disco pode mentir), a queda com a
  gravação em andamento fora da pausa de teste (o intervalo real entre o `.tmp` e a troca é de milissegundos), o `--perfil` com dois processos reais e importar e exportar o save no formato do Azahar.
- ◐ **P1 – Data e hora** (5/11/2026): **o que existe:** o item "Data e hora" do menu comum está ligado ao motor (`MR_CLOCK` chama `n3ds_set_clock`; sincronizar com o PC ou um horário específico que
  continua andando), `--clock AAAA-MM-DDTHH:MM` vale só na sessão, e o relógio entra na página compartilhada (hora do PC em milissegundos desde 1900 mais o deslocamento; o `engine_test` confere com +1 dia).
  Todas as medições e capturas deste documento usam `--clock` fixo para dar os mesmos quadros. **Não verificado:** o menu em janela de verdade, o horário que o jogo mostra e os eventos que dependem de data
  (marés, bayas, eventos diários): nenhum dos 8 jogos passa da primeira cena, então não há onde ver o relógio do jogo.
- ☐ **P2 – Gravação de vídeo/captura** (`--shot` determinístico em quadros-chave de cada jogo, como `make capturas` nos outros sistemas).
- ☐ **P2 – Acessibilidade e idiomas da interface** conforme o resto do projeto.
- ◐ **P2 – Idiomas do jogo** (5/11/2026): **achado e corrigido:** no Sun, `--lang ja`, `ko` e `zh` davam as mesmas imagens que o inglês, porque o motor devolvia sempre a região das Américas (`cfg:u`
  comandos 2 e 4; mudar os dois juntos resolveu, não separei qual dos dois o jogo lê) e o jogo só usa esses idiomas na região deles. A região agora acompanha o idioma (`ja` Japão, `ko` Coreia, `zh` China, `tw` Taiwan, `de it nl ru` Europa, o resto as Américas) e o comando 4
  (`GetRegionCanadaUSA`) só vale nas Américas; 3 verificações e 8 mutações `regiao-*`. **Verificado no Sun** (quadro 3.000, o A a cada 200 quadros): francês, japonês (「ポケモンは ほんとうに ふしぎな いきもの でね」),
  coreano, chinês simplificado e chinês tradicional saem em cada idioma, com a fonte do próprio jogo (a fonte compartilhada do sistema continua a mínima sintética; nada da Nintendo no repositório). O Moon, o Ultra Sun e o Ultra Moon foram conferidos em
  japonês (o Moon dá a mesma imagem do Sun; os dois Ultra, a mesma entre si, com a cena de fundo deles). **Falta:** conferir o coreano e os chineses no Moon e nos Ultra e os jogos do X, Y, Omega Ruby e Alpha Sapphire
  nos idiomas que a ROM traz, o alemão, o italiano e o espanhol, comparar com o Azahar e a cena que usa a fonte compartilhada do sistema.

### 5b. Ajustes de frontend comuns a vários motores

Os quatro ajustes pedidos em 31/10/2026 (toque que segue a posição das telas, tela cheia sem faixas pretas, vsync com turbo e som, menus mais folgados) **não são
do 3DS**: valem para vários motores e **foram feitos em 3/11/2026**; o que mudou, como foi verificado e o que ficou de fora está em
[../ajustes-do-frontend.md](../ajustes-do-frontend.md). No 3DS o que muda é só o tamanho das telas (400×240 em cima e 320×240 embaixo) e o custo do turbo, porque a GPU
roda em software (por isso o turbo só pula a apresentação, nunca a rasterização). O "Trocar as telas" do 3DS, que antes não fazia nada, agora funciona.

### 6. Qualidade, testes e verificação (paridade com os outros motores)

- ◐ **P0 – Rodada de mutação completa** (5/11/2026): a de 4/11 (429 mutações) achou 4 recusadas por texto desatualizado e 1 escape, todos corrigidos. **A de 5/11, com as 597 mutações do catálogo de então
  (534 do motor e 63 comuns; cerca de 6 horas), deu 596 pegas, nenhum escape e uma recusada** (`ro-copia-dados`, texto reescrito por uma correção; já refeita e pega). O catálogo tem hoje **637** (574 do
  motor e 63 comuns): as 9 mutações `raster-`, as 15 novas `gpu-`, as 8 `regiao-`, as 3 `relogio-` e as 5 `*-referencia-do-motor` vieram depois da cópia e foram pegas por filtro. **Falta:** repetir a rodada completa a cada mudança de código e criar mutações para `main.c` e `layout.c` do 3DS.
- ◐ **P0 – `make test SYS=3ds` e `make test` (todos os sistemas) verdes** e `python common/scripts/verifica-docs.py` limpo antes de cada commit; os
  **60 hashes de `docs/referencia/SHA256SUMS`** dos outros motores continuam iguais (nada em `common/` pode mudar o comportamento dos outros sistemas).
  **Verificado em 5/11/2026:** `make test SYS=3ds` passa (o `engine_test` e o `input_test`, este com o SDL2 do MinGW-w64 e um `pkg-config` de mentira) e o `verifica-docs.py` está limpo.
  `make test` dos outros sistemas **não compila neste Windows** (o `input_test_gb.c` usa `setenv` e `unsetenv`, que o MinGW-w64 não tem; defeito anterior a este trabalho, em arquivo que não foi
  tocado), então **não foi rodado**. O que se sabe: desde o começo desta etapa nada mudou fora de `systems/3ds` e `docs/` além de **um comentário** em `common/scripts/capturas.sh`, o que
  não pode alterar o comportamento nem os 60 hashes dos outros sistemas. **Falta:** rodar `make test` e `make capturas BASE=docs/referencia` no Linux.
- ☐ **P1 – Testes diferenciais contra o Azahar** (nas cenas do item 1): 0 pixels de diferença onde o PICA é determinístico; tolerância documentada
  e justificada onde não for (arredondamento de interpolação).
- ◐ **P1 – Testes de CPU em escala** (4/11/2026): **feito com modelo independente em Python** (`gen-test-progs.py`, semente fixa, resultado calculado à parte do motor com o deslocador, as flags, frações exatas
  e os quatro modos de arredondamento): **cerca de 1.960 dos 2.332 programas são aleatórios.** Processamento de dados com deslocamento e flags, multiplicações de 64 bits, **VFP de precisão simples e dupla**
  (+ - * /, VMLA e família, VNMUL, comparações, NaN quieto e sinalizador com e sem DN, operações inválidas, conversões, VLDM e VSTM), **carga e gravação** (LDR/STR de byte, meia palavra e palavra, com sinal,
  imediato e registrador deslocado, três modos de índice, LDM/STM nos quatro modos, e o equivalente em Thumb), SIMD paralelo, saturação (QADD a QDSUB, SSAT/USAT com deslocamento e `asr #32`, 16 bits, Q pegajoso) e
  **Thumb** (ALU, deslocamentos por registrador, soma e subtração, registradores altos). **Todos passam: o modelo e o motor concordam, nenhum defeito do motor apareceu.** Cada lote tem mutações (hoje 637 no
  catálogo, 101 delas dos lotes). **Falta:** instruções de coprocessador e de sistema em escala, o restante do VFP (vetores com `LEN` e `STRIDE`, flush-to-zero com subnormais, `VCVT` com ponto fixo) e a comparação com o
  Azahar (por RPC: escrever o código na memória, executar, ler os registradores).
- ☐ **P1 – Programas de teste de terceiros** (3DSX/CXI de domínio público, versões fixadas por SHA-256, baixados por `scripts/fetch-3ds-tests.sh`, nunca
  versionados): um por área (CPU, VFP, GPU, DSP, hid).
- ◐ **P1 – Sanitizadores** (3/11/2026): **UBSan feito**. O `engine_test` roda limpo (`systems/3ds/scripts/ubsan.sh`) e o **app completo roda limpo nas 8 ROMs** (2.000 a 2.500 quadros cada, com o pool de
  threads), com `undefined`, `float-cast-overflow` (NaN e infinito para inteiro), `bounds-strict` e `float-divide-by-zero`. Achou três deslocamentos à esquerda de valor negativo (ADPCM, PCM8 e o desvio
  condicional Thumb), indefinidos em C11 e já corrigidos; nenhum estouro, desalinhamento ou acesso fora do vetor. O GCC do MinGW-w64 não traz o `libubsan`, então aqui ele roda em **modo armadilha**
  (a execução para no erro e o `addr2line` traduz o endereço). **ASan, LeakSanitizer e TSan feitos em 5/11/2026 no Linux do WSL** (o `engine_test` achou e corrigiu um uso depois de liberar em `n3ds_free` e dois vazamentos; o aplicativo, nos 8 jogos, rodou 1.500 quadros sob ASan e UBSan e 400 sob TSan sem nenhum erro; detalhes em [nintendo-3ds.md](nintendo-3ds.md#testes-e-como-rodar)). **Falta:** o LeakSanitizer no aplicativo, o TSan por mais quadros, o UBSan no `input_test`, e mais quadros por jogo (o mundo e as batalhas
  ainda não são alcançados).
- ◐ **P1 – Fuzz** de entrada não confiável (3/11/2026): **a GPU e o leitor de contêiner estão feitos.** O `engine_test` roda 300 listas de comandos determinísticas (um prólogo válido de desenho com mutações: NaN, infinito,
  valores de canto, registradores e código de shader aleatórios) e `FUZZ_N`/`FUZZ_SEED` rodam campanhas maiores; com o UBSan (`systems/3ds/scripts/ubsan.sh`) foram **30 mil listas em 15
  sementes** no código final (e outras sementes antes das correções, que foi como os defeitos apareceram). Achou e corrigiu: (1) três famílias de conversão de `float` para inteiro com NaN, infinito ou valor enorme (`raster_triangle`, `depth_to_int`, a amostragem de textura e o `clampf`
  da iluminação, indefinidas em C); (2) **laços aninhados do shader sem limite global** (cada `LOOP` e `IF` recomeçava o limite de 20.000 instruções: agora há um orçamento de 100.000 por execução);
  (3) **recursão sem limite** (um `IFU` falso com destino anterior a ele chamava a si mesmo até **estourar a pilha**: agora a profundidade máxima é 32). O fuzz do **contêiner** (`FUZZ_CN`: 150 imagens
  por padrão, mutações nos cabeçalhos NCSD, NCCH, ExHeader, ExeFS e RomFS, truncamento, e depois consulta ao RomFS, carga do processo e execução do código) rodou **16.500 imagens em 11 sementes** sob o
  UBSan e achou (4) o **deslocamento da unidade de mídia** (`0x200 << flags[6]`, com o byte vindo da imagem até 255; deslocar por 32 ou mais é indefinido): agora acima de 12 a imagem é recusada com
  mensagem. Seis mutações novas e quatro testes.
  O fuzz de **IPC** (`FUZZ_IN`: 800 comandos por padrão, com identificador, contagens, endereços válidos e inválidos e descritores de buffer aleatórios, para 12 serviços) rodou **120 mil comandos em
  6 sementes** sob o UBSan **sem nenhum achado** (a cobertura é rasa: ele não monta sessões de arquivo nem as sequências que um jogo faz).
  O fuzz do **carregador de módulos** (`FUZZ_RO`: 300 pares CRS e CRO sintéticos por padrão, com palavras trocadas nos cabeçalhos, nas tabelas e nas relocações; `FUZZ_TIMES=1` grava o par da iteração em
  `build/3ds/fuzz_ro_*.bin`) e o da **fila de comandos GX** (`FUZZ_GX`: 400 filas por padrão, com identificador, endereços e tamanhos aleatórios, válidos, inválidos e enormes) rodaram **23 mil módulos e 23 mil filas
  em 5 sementes** sob o UBSan e acharam (5) a **contagem de tabela sem validar** (uma contagem de milhões de módulos importados prendia o `LoadCRO`; agora cada tabela, e as de cada módulo importado, tem de caber na
  imagem), (6) o **deslocamento dos dados em 0xFFFFFFFF** (a soma com o tamanho dava a volta em 32 bits e a cópia lia fora do buffer) e (7) o **`DisplayTransfer` com largura ou altura que não é múltipla de 8**
  em imagem em blocos 8x8 (o índice passava do fim do buffer; agora o comando é ignorado). Cada um tem teste de regressão e mutação.
  **Falta:** 3DSX (o motor não tem carregador de 3DSX; o item "Programas de teste de terceiros" continua aberto) e o ASan no aplicativo (feito em 5/11/2026 em Linux nos 8 jogos, 1.500 quadros cada, sem nenhum erro).
- ◐ **P1 – Cobertura de linhas e de ramos** (4/11/2026): **medida** por `systems/3ds/scripts/cobertura.sh` (93% das linhas no conjunto; a tabela por módulo está em [nintendo-3ds.md](nintendo-3ds.md), parágrafo "Cobertura de testes"). **Meta proposta: 90% das linhas por módulo; 15 dos 16 a cumprem.** Abaixo dela só o `ro`, com 87,8% (mensagens do `--trace` e a entrega de símbolos anônimos ao módulo estático). **Falta:** subir o `ro`, cobrir o `main.c` (depende do SDL) e medir com as ROMs reais.
- ◐ **P1 – Teste de regressão por cena** (4/11/2026): feito por `systems/3ds/scripts/capturas.sh APP DESTINO [BASE]` (`APP` é qualquer binário de jogo de 3DS; as ROMs vêm de `games/Pokemon-<Jogo>/rom/`
  ou de `3ds/`): 1.500 quadros por jogo, sem janela, com `--clock 2026-01-15T12:00` e o A apertado em quadros fixos, três imagens por jogo (quadros 500, 1000 e 1499) e o SHA-256 das 24 imagens. A base
  versionada é [`docs/referencia/SHA256SUMS-3ds`](../referencia/SHA256SUMS-3ds); com `BASE` o script compara e sai com erro se algum hash mudou. **Duas execuções seguidas deram os 24 hashes idênticos** (cada
  uma leva cerca de 6 minutos). **Limites:** só vale na plataforma e no compilador em que foi verificado (Windows, GCC do MinGW-w64; em outra plataforma uma diferença não prova regressão, e a base
  deve ser refeita lá); cobre só o começo de cada jogo (nenhum passa da primeira cena); **quatro das 24 imagens são pretas por inteiro** (X e Y no quadro 500, Omega Ruby e Alpha Sapphire no 1000), que ainda
  detectam mudança mas não dizem nada sobre o conteúdo; os gêmeos (X e Y, Sun e Moon, Ultra Sun e Ultra Moon) geram várias imagens idênticas. Depois de uma mudança que deva alterar o que o jogo desenha, a
  base é refeita de propósito e o motivo vai para a mensagem do commit.
- ◐ **P2 – Teste de longa duração** (5/11/2026): feitas duas rodadas de **12.000 quadros** (3 min 20 s de jogo) do Sun e do X com `--tempos`, o botão A a cada 400 quadros: o tempo por quadro não tem tendência de
  alta, e ao fim o X tem 44 handles (39 aos 1.500 quadros), 9 threads vivas, 55 mortas na tabela e a mesma FCRAM; o Sun, 41 handles (40), 11 threads e a mesma FCRAM. Nada cresce sem parar. A busca achou que o relatório
  contava thread morta como viva (64 = `MAX_THREADS`): as vagas mortas só são recicladas quando falta, então não é vazamento. **Falta:** horas de jogo simulado (não 3 min), os outros seis jogos, levar os contadores de
  32 bits (tick, relógio) perto do estouro e conferir a cena do Sun a partir do quadro 8.500 (o X, depois do quadro 4.000, está no travamento da abertura: o ~50% de CPU é a thread do pool girando).
- ◐ **P2 – Teste de estresse de desempenho** (5/11/2026): feito o tempo por quadro (média, mediana, p95, p99 e máximo) dos 8 jogos em 1.500 quadros, com 8 threads de rasterização, num PC só (Ryzen 7 5800X3D):
  de **22,3 quadros/s (X) a 44,4 (Sun)** de média e p99 de 40 a 65 ms, ou seja, **abaixo do tempo real (16,7 ms) em todas as cenas 3D**. **Falta:** medir em outra máquina (a de referência), com janela e vsync, e depois
  da primeira cena.

### 7. Portabilidade, empacotamento e entrega

- ◐ **P0 – Linux** (5/11/2026): **o aplicativo compila e roda em Linux** (GCC 13.3, Ubuntu 24.04 no WSL2) em modo `--headless`: sem avisos, `make test SYS=3ds` completo passa (14.153 verificações sem ROM, 14.164 com a ROM do
  X, mais o `input_test`), abre as 8 ROMs reais e **as 24 capturas saem idênticas à base do Windows**. O SDL2 vem compilado do código-fonte oficial, só com drivers `dummy` e sem root (`sdl2-linux-local.sh`). O motor lê a ROM por
  `fopen`/`fseeko` de 64 bits, sem `mmap`. **Falta:** janela e som de verdade em Linux (precisam do `libsdl2-dev` e de um servidor gráfico), os controles, o AppImage, e resolver o `pkg-config` ausente (o `Makefile` aceita
  `SDL="..."` na linha de comando como contorno). A ordem de bytes continua implícita (o motor assume little-endian).
- ◐ **P1 – AppImage dos 8 jogos** (`make appimages-3ds`; 5/11/2026): **só o do X foi montado e testado.** No WSL (Ubuntu 24.04, sem `sudo` e sem FUSE: o `appimagetool` rodou com `APPIMAGE_EXTRACT_AND_RUN=1`, o SDL2
  compartilhado foi compilado do código-fonte oficial no diretório do usuário e um `pkg-config` de mentira devolveu as flags) o `common/scripts/appimage.sh X` levou **59 s** e gerou **1,37 GB** para a imagem inteira de
  2 GiB (squashfs/zstd, a imagem inteira, sem cortar o preenchimento do fim). O AppImage, aberto com `--appimage-extract-and-run` e `--headless`, **deu a mesma captura do quadro 299 que o Windows** (SHA-256
  `d561b6b4…`), achou a ROM em `usr/share/pokex/rom.3ds` e criou o save e os arquivos de integração no `HOME` pedido. O alvo `make appimages-3ds` (os 8) existe, e só a simulação com `make -n` foi conferida.
  **Falta:** montar e abrir os outros sete (a tentativa de montar os oito de uma vez foi interrompida quando o sistema ficou com pouca memória e não foi repetida), abrir com FUSE de verdade (a ROM lida direto do squashfs
  montado: o tempo de abertura e a leitura aleatória de 2 a 4 GiB não foram medidos), e o AppImage numa máquina Linux de verdade, com janela e som.
- ◐ **P1 – `.exe` do Windows dos 8 jogos** (`make windows-exes-3ds`; 5/11/2026): **o essencial está feito.** O `.exe` leva a ROM cortada na última partição do NCSD
  (de 1,71 a 3,49 GiB, conforme o jogo) e o motor lê direto de dentro dele (`--rom-offset` e `--rom-size`; o `winpack.c` não extrai nada). Testado com o X e com o Sun
  (3,04 GiB, posições acima de 2^31): a captura do último quadro tem o **mesmo SHA-256** da execução direta da ROM, e o save do X também. Em 5/11/2026 foram empacotados e abertos também o Y (1,72 GiB), o Omega Ruby e o Alpha Sapphire (1,80 GiB), o Moon (3,03 GiB), o Ultra Sun (3,48 GiB) e o Ultra Moon (3,50 GiB, o maior, abaixo de 4 GiB): a captura do quadro 299 do `.exe` é **igual** à da execução direta da ROM nos seis. Foram empacotados com o mesmo bloco do `windows.sh`, fora de `dist/` (para não sobrescrever o `PokemonY.exe` antigo de 3/11, que já existia em `Pokemon-Y/dist/`), e abertos com `APPDATA` e `LOCALAPPDATA` de rascunho: nada foi criado no Menu Iniciar nem no `AppData` reais. **Falta:** abrir com janela de verdade
  (duplo clique), conferir SmartScreen e antivírus com um PE desse tamanho, e o `jogar` equivalente ao dos outros jogos. **Atenção:** o `.exe` antigo do Y e a ROM de 2 GiB que ele extraiu em
  `%LOCALAPPDATA%\pokey-native` (de 3/11) ocupam disco à toa; o `.exe` novo não extrai nada. Eu não mexi neles.
- ◐ **P1 – Capturas determinísticas** (4/11/2026): o 3DS tem o próprio script (`systems/3ds/scripts/capturas.sh`) e a própria base (`docs/referencia/SHA256SUMS-3ds`), **separados** de `make capturas`
  para não mexer nos 60 hashes dos outros sistemas, que continuam valendo. **Feito em 5/11/2026:** `make capturas-3ds` compila o X e confere as 24 imagens (testado: IGUAIS). **Rodado em Linux em 5/11/2026: IGUAIS à base do Windows** (veja o item "Linux"). **Falta:** conferir com outro compilador.
- ◐ **P2 – Compilação sem avisos** em GCC, Clang e MSVC (se aplicável) com `-Wall -Wextra`; sem `-w`. **GCC feito** (3/11/2026): os 16 arquivos do motor (menos o `main.c`, que depende do SDL) compilam sem nenhum aviso com `-std=c11 -Wall -Wextra -Wpedantic -Wshadow`; os 27 avisos de `-Wpedantic` eram enumeradores fora do intervalo de `int` (códigos de resultado e bits do cpsr), hoje macros, e dois locais sombreavam outros. **Falta:** Clang e MSVC (não instalados aqui), o `main.c` e os testes (o `input_test` avisa `main redefined` por causa do `SDL_main.h`).
- ◐ **P2 – Reprodutibilidade do build** (5/11/2026): compilar o `engine_test` duas vezes com as mesmas flags, na mesma máquina e no mesmo caminho, dá binários que **diferem só no carimbo de hora do
  cabeçalho PE**; com `-Wl,--no-insert-timestamp` os dois saem **idênticos bit a bit**. O `Makefile` ainda não usa essa flag, e a reprodução entre máquinas, caminhos e versões do compilador não foi
  verificada.
- ◐ **P2 – Ícones e `icon-check`** (4/11/2026): o `icon-check` (contorno visível em 4 fundos e 4 tamanhos, ≥ 12 L* em 95% do contorno) **passa nos 8 jogos** (`make GAME=<Jogo> icon-check`; no Windows com
  `PYTHON=python`, porque o venv do projeto não tem o PIL). **Falta:** conferi-los de novo lado a lado com os dos outros sistemas, a olho.

### 8. Documentação e conformidade

- ◐ **P1 – Fichas por jogo em `docs/jogos.md`** (3/11/2026): as fichas dos 8 jogos existem na seção "Nintendo 3DS" (verificado, defeito conhecido e não verificado), e a seção "Os jogos de 3DS" deixou de dizer que nenhum abre. **Falta:** a versão do Azahar e a data da comparação (não há comparação ainda) e atualizar a cada passo da lista abaixo. Original: (X, Y, OR, AS, S, M, US, UM): o que funciona, o que não, verificado / derivado / não verificado, versão
  do Azahar usada e data.
- ☐ **P1 – `docs/sistemas/nintendo-3ds.md`** atualizado a cada fase (estado, mapa de memória, serviços, números medidos) e este arquivo reduzido a
  medida que os itens forem concluídos (marcar ☑ com a data e o commit).
- ☐ **P1 – Revisão de conformidade e de fidelidade** do 3DS no mesmo formato dos relatórios de `docs/` (`conformidade-*.md`,
  `revisao-fidelidade-*.md`), com evidências guardadas.
- ☑ **P1 – `docs/defeitos-conhecidos.md` e `docs/limitacoes-e-futuro.md`** (3/11/2026: a seção "Nintendo 3DS" de defeitos conhecidos e a linha do 3DS na tabela de limitações; atualizar a cada mudança). Original: com o que ainda for limitação do 3DS.
- ◐ **P2 – Política de licença** (5/11/2026): levantamento por busca de texto feito: 8 menções ao Citra/Azahar em 4 arquivos do motor, todas descrevendo comportamento medido; nenhum comentário diz "medido no
  aparelho" (detalhes em [nintendo-3ds.md](nintendo-3ds.md#licença-e-conteúdo-proibido-levantamento-de-5112026)). **Falta:** uma pessoa precisa revisar a origem de cada trecho (o projeto tem licença GPL-3.0 ou posterior desde 17/11/2026).
- ◐ **P2 – Legal** (5/11/2026): **conferido por busca de texto:** nenhuma ROM, chave, firmware, fonte da Nintendo, captura ou áudio no que o git versiona; o motor recusa imagem criptografada; a pasta `3ds/`
  continua no `.gitignore` (e `git check-ignore` confirma). **Falta:** revisão jurídica, que não é coisa de código.

---

### Ordem sugerida de execução

1. **Item 0** (captura atômica, harness `golden`, script do Azahar, quadro parado dos dois lados).
2. **Item 1** (as 3 cenas erradas), na ordem X/Y, OR/AS, Sun/Moon/US/UM; em seguida levar cada jogo até salvar e continuar.
3. **Item 4** (auditoria de serviços e `apt`/`fs`/`cfg`), em paralelo ao 1, porque as cenas erradas são provavelmente de estado/serviço.
4. **Item 2** (recursos do PICA), começando pelos que as cenas reais usarem (iluminação e névoa primeiro).
5. **Item 3** (efeitos do DSP e AAC), com a música real dos jogos como critério.
6. **Itens 5 e 6** (frontend, mutações, sanitizadores, fuzz, regressão por cena).
7. **Item 7** (Linux, AppImage, `.exe`, capturas) e o **item 8** (documentação e fichas), fechando com a revisão de conformidade.

### Critério de "100% fiel"

O motor só é declarado completo quando, para **cada um dos 8 jogos**: (a) a introdução, o mundo, uma batalha, o menu e salvar/continuar funcionam
do início ao fim; (b) quadros-chave batem com o Azahar com tolerância documentada e a diferença residual tem causa conhecida; (c) o som bate nos
pontos de comparação; (d) todos os testes, mutações, sanitizadores e fuzz passam; (e) AppImage e `.exe` abrem o jogo a partir de um arquivo só; (f)
a documentação diz, jogo a jogo, o que é verificado e o que não é.
