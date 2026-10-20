# Revisão de fidelidade: o jogador perde algo em relação ao console ou a outro emulador?

Revisão pedida em 18/10/2026: procurar, principalmente, o que o jogador sente de cara se estiver mal feito (**imagem**, **save**, som e o
resto do essencial) e que venha de réplica errada do aparelho. Ela é **complementar** às duas revisões independentes e à
[validação delas](validacao-das-analises-2026-10-18.md), que miraram robustez do código; aqui a pergunta é "o jogo se parece com o jogo?".

> **Atualização de 20/10/2026:** F1 a F5 foram **corrigidos** (e muito além deles: os catálogos das duas análises de referência foram quase todos fechados). O que foi feito, as medidas e o que ficou de propósito diferente estão em [conformidade-2026-10-20.md](conformidade-2026-10-20.md). O texto abaixo é o da revisão de 18/10.

**Resultado:** quatro diferenças que o jogador notaria (mais um achado de código ainda não visto em cena), das quais **três** são defeitos de imagem com correção já testada (**em 18/10 nenhuma tinha sido aplicada ao
código**: a revisão não pediu correções; os patches estão em [revisao-fidelidade-2026-10-18/patches/](revisao-fidelidade-2026-10-18/patches/)).
Fora isso, a imagem dos 20 jogos coincide com a das referências nas cenas exercitadas, os saves vão e voltam entre o nosso motor e o
mGBA, e os 20 jogos rodaram sob sanitizadores sem erro novo.

| ID | Sistema | O que o jogador vê | Causa | Estado |
| --- | --- | --- | --- | --- |
| F1 | GBA | **FireRed e LeafGreen:** na conversa com o Oak (e nas imagens grandes da introdução) o personagem e o Pokémon **não aparecem** | as matrizes de BG2 e BG3 (`PA`, `PD`) começam em 0 em vez de 0x100 (identidade), e o fundo afim fica vazio | **corrigido em 20/10/2026** ([conformidade-2026-10-20.md](conformidade-2026-10-20.md)) |
| F2 | DS | **Black, White, Black 2 e White 2:** na introdução (Prof. Juniper, os protagonistas, o Pokémon) as figuras saem como **silhuetas pretas** | o compositor usa os coeficientes de mistura (`BLDALPHA` = 0) para um pixel 3D opaco; o aparelho usa o alfa do próprio pixel 3D | **corrigido em 20/10/2026** ([conformidade-2026-10-20.md](conformidade-2026-10-20.md)) |
| F5 | DS | **Diamond:** o jogador e os NPCs **somem** em partes de Twinleaf Town (relato do usuário: ao redor da casa inferior esquerda); no **SoulSilver** o Lugia do título quase não aparece | o terreno que está fora da tela enche a lista de 2.048 polígonos (2.048 contra 316 na referência) e os polígonos enviados depois, o jogador e os NPCs, são descartados | **corrigido em 20/10/2026** ([conformidade-2026-10-20.md](conformidade-2026-10-20.md)) |
| F3 | GB, GBC, GBA, DS | o som sai **10 a 14 dB mais baixo** que no mGBA e no melonDS (mesmo conteúdo, envelope e espectro iguais) | ganho final do mixer escolhido baixo (pico de −11,6 dBFS no Game Boy contra −1,1 dBFS no mGBA) | **corrigido em 20/10/2026** ([conformidade-2026-10-20.md](conformidade-2026-10-20.md)) |
| F4 | DS | (**derivado do código, sem cena que o mostre**) a névoa do 3D liga pelo bit errado de `DISP3DCNT` | `gpu3d.c:798` testa o bit 6 (modo da névoa) em vez do bit 7 (habilita) | **corrigido em 20/10/2026** ([conformidade-2026-10-20.md](conformidade-2026-10-20.md)) |

Prioridade sugerida: F1, F2 e F5 **P1** (aparecem na primeira meia hora de jogo; o conserto é de poucas linhas; dos 60 hashes de referência só muda um, o do título do SoulSilver, e muda porque a tela
de hoje está errada); F3 **P2** (ajuste de ganho que o jogador também consegue compensar no volume do sistema).

## Método

As referências são **emuladores de terceiros, não o aparelho**: concordar com elas é evidência forte, mas não prova de fidelidade ao hardware (onde
a referência é aproximada, o texto diz).

- **Game Boy, Color e GBA: mGBA** (código-fonte da versão de desenvolvimento, compilado como biblioteca e usado sem janela por um pequeno executor,
  [mref.c](revisao-fidelidade-2026-10-18/mref.c)).
- **DS: melonDS 1.1** (só o núcleo, BIOS livre incluída, renderizador 3D por software, executor
  [mref_ds.cpp](revisao-fidelidade-2026-10-18/mref_ds.cpp)).
- Os dois motores recebem **as mesmas entradas nos mesmos quadros** (`--press`, `--touch`), o jogo parte do mesmo save quando há save, e cada captura
  nossa é comparada com os quadros da referência numa janela de ±6 quadros (±40 quando o roteiro atravessa carregamentos): conta-se a fração de pixels
  com diferença de mais de 24/255 em algum canal, e guarda-se o melhor deslocamento. Imagem idêntica com deslocamento diferente de zero é **diferença
  de tempo** (os dois motores carregam e animam em ritmos um pouco diferentes), não de desenho.
- Cenas: título e introdução com roteiro de botões; **jogo novo** (A e Start repetidos, toque na tela de baixo no DS); **jogo a partir de um save**
  com passeio aleatório de semente fixa (os saves do usuário foram **copiados**; os originais não foram abertos para escrita).
- Os executores e os roteiros estão em [revisao-fidelidade-2026-10-18/](revisao-fidelidade-2026-10-18/README.md).

**A própria referência tem armadilhas** (todas encontradas e corrigidas no executor): o mGBA abre os jogos com a marca de Super Game Boy com borda de
256x224 e abre o Yellow em modo Color (é preciso forçar o modelo DMG); o volume do mGBA vem em 0 se não for configurado; o melonDS começa com o relógio
em 1/1/2000 à meia-noite (as cenas externas de Black/White saíam noturnas) e precisa receber a hora do PC. Antes de acusar o motor, confira a referência.

## Imagem

### Game Boy e Game Boy Color

| Jogos | Roteiro | Resultado |
| --- | --- | --- |
| Red, Blue, Yellow (mGBA em modo DMG) | título, introdução do Oak e batalha, 6.000 quadros, 60 pontos cada | **0 de 60** pontos com mais de 0,5% de diferença nos três |
| Red, Blue, Yellow | a partir dos **saves do usuário**, passeio aleatório, 5.000 quadros, 3 sementes | só os 2 a 3 primeiros pontos (antes do passeio) diferem, em 3 a 25%; dois deles **somem** com janela de ±30 quadros (deslocamento de 12 e 29), o outro fica em 3% (uma transição de tela); Yellow 0 |
| Gold, Silver, Crystal | mesmo roteiro, saves do usuário e saves regravados pelo mGBA | 1 a 2 pontos por jogo (animação do título e uma transição), todos com poucos quadros de defasagem |
| `dmg-acid2` e `cgb-acid2` (ROMs de teste de PPU) | rodados no motor do Color | **0,00%** contra a imagem oficial de cada teste e contra o mGBA |

Observações (não são defeitos):

- **Red, Blue e Yellow saem em tons de cinza** (o motor é o do Game Boy original). O mGBA em modo Color e um Game Boy Color de verdade
  colorizam esses jogos (o Yellow tem cores próprias para o Color). Em modo DMG a imagem é idêntica; a ausência das cores é decisão de projeto, que
  o usuário pode querer rever (o motor do Color já tem o caminho de cores, e o Yellow foi o único que mostrou a diferença mais clara).
- O título do Silver e o do Gold têm ondas e um Lugia animados: qualquer defasagem de poucos quadros dá 2 a 7% de diferença neles.

### Game Boy Advance

| Jogos | Roteiro | Resultado atual | Com a correção de F1 |
| --- | --- | --- | --- |
| FireRed | título, introdução do Oak, nome, quarto; 6.200 quadros, 62 pontos | **34 de 62** pontos com 3,8% a 5,4% de diferença (a partir do quadro 1300) | 0 de 62 |
| LeafGreen | o mesmo | **34 de 62** (as mesmas) | 0 de 62 |
| Ruby, Sapphire | o mesmo (viagem de caminhão) | 0 de 62 | 0 de 62 |
| Emerald | o mesmo | 15 de 62 só por **defasagem** de um aperto de A (~47 quadros); com janela de ±120 todos dão 0,00% | igual |

A cena do Oak do FireRed e do LeafGreen é a que mostra o defeito F1 (o Oak e o Pokémon não são desenhados). Fora dela os cinco jogos concordam com o
mGBA pixel a pixel (título, nome, quarto, caminhão, menu Start e tela de salvar incluídos).

### Nintendo DS

| Jogos | Roteiro | Cenas iguais ao melonDS (menos de 3%) |
| --- | --- | --- |
| Diamond, Pearl | jogo novo, 12.000 quadros, 46 cenas | **45 e 46** de 46 |
| Platinum, SoulSilver, HeartGold | o mesmo | 42, 42 e 41 de 46 |
| Black, White | o mesmo | **10** de 46 hoje; **20** com a correção de F2 |
| Black 2, White 2 | o mesmo | **11** e **12** hoje; **23** e **20** com a correção |
| Diamond, Pearl, Black, Black 2 | a partir de saves de outras sessões, passeio aleatório | quarto e menu iguais (o melonDS abre e continua nos mesmos saves) |
| Diamond | do quarto, escada, sala, porta e Twinleaf Town, 12.400 quadros | **o jogador e um NPC somem** perto das casas (F5); a água do lago sai menos azul (ver abaixo) |
| SoulSilver | título (quadro 900) | o Lugia 3D quase não aparece: 34,7% de diferença; com a correção de F5, 7,5% |

O que ainda difere depois da correção de F2 tem três origens, nenhuma delas um defeito de imagem novo:

1. **Defasagem de roteiro:** os dois motores divergem nas escolhas de roteiros caóticos (no White 2 o nosso parou num teclado de nome que o jogo recusou
   por ter mais de quatro dígitos, enquanto no melonDS o nome saiu certo; é a resposta do jogo, igual nos dois). O nosso motor também **carrega mais
   devagar** (12 a 28 quadros a mais até o título do Diamond), efeito já documentado.
2. **3D sem anti-serrilhado e com arredondamento de aresta diferente:** em cenas com 3D (o quarto do Diamond, Black e White) uma fração constante de
   cerca de **2,9% (Diamond e Pearl) e 6% (Black e White)** dos pixels difere, sempre em linhas de 1 pixel nas arestas dos polígonos (o jogo liga o
   anti-serrilhado, `DISP3DCNT` bit 4, e o nosso motor não o implementa; a tabela de cor de aresta é igual e os mesmos identificadores de polígono aparecem).
   O número de polígonos por quadro também difere no quarto do Diamond (230 no nosso motor contra 289 no melonDS): os 59 que faltam são polígonos de **área zero** (paredes vistas de lado), que o melonDS mantém e o nosso descarta (DS-02 em [analise-melonds-2026-10-18.md](analise-melonds-2026-10-18.md)).
   A água do lago de Twinleaf sai um pouco menos azul (RGB 115, 123, 123 contra 109, 138, 142): a cor de iluminação do vértice sai 1 a 2 níveis abaixo em G e B; é pequena e fica registrada aqui, sem ID. Já constava como limitação ("3D aproximado").
3. **Hora do dia:** com o relógio igual ao do PC as cenas externas do Black e do White mudam de tom com a hora; só são comparáveis com a referência no
   mesmo horário.

**HeartGold, "o menu Start não abre no quarto":** esclarecido. No melonDS, com os mesmos botões e a mesma fase do jogo, o menu também **não** abre
(os dois motores mostram o mesmo quarto durante 6.000 quadros). É comportamento do jogo naquele ponto, não defeito do motor.

## F1: matrizes de fundo afim do GBA começam em zero

- **Sintoma:** em FireRed e LeafGreen, a partir da fala do Oak, personagens e Pokémon grandes não são desenhados.
- **Observado:** VRAM, paleta e OAM idênticas às do mGBA no quadro da cena; só o desenho difere. Os registradores `BG2PA..PD` e `BG3PA..PD` (somente escrita
  no aparelho) estão em 0 no nosso `g->io`, e o jogo **não escreve** neles nessa cena. O mGBA os inicia em 0x100 (identidade) no reinício; no aparelho o BIOS
  deixa a identidade, e jogos como esses dependem disso para fundos afins com a matriz "padrão".
- **Onde:** `systems/gba/src/bus.c:435` (valores de entrada em `gba_load`) e `systems/gba/src/bios.c:208` (`RegisterRamReset` com o bit de vídeo).
  É o ponto de vídeo de C08 em [defeitos-conhecidos.md](defeitos-conhecidos.md); a prioridade de C08 sobe por causa da consequência visível.
- **Correção testada** ([gba-matriz-bg.diff](revisao-fidelidade-2026-10-18/patches/gba-matriz-bg.diff)): `io[0x21] = io[0x27] = io[0x31] = io[0x37] = 0x01` nos dois
  pontos. **Efeito:** FireRed e LeafGreen de 34 de 62 pontos com diferença para 0 de 62 (0,00% em todos); Ruby, Sapphire e Emerald sem mudança.
- **Falta:** um teste de regressão ("depois do `gba_load` e depois de `RegisterRamReset(0x80)`, `BG2PA`, `BG2PD`, `BG3PA` e `BG3PD` valem 0x100").

## F2: o 3D opaco do DS é pintado de preto quando `BLDALPHA` vale 0

- **Sintoma:** nos quatro jogos de Black/White, as figuras da introdução saem como silhuetas pretas; o mundo depois da introdução está certo.
- **Observado:** nessa cena `DISPCNT` do motor A = `0x00011B18` (BG0 é a camada 3D), `BLDCNT` = `0x0941` (BG0 primeiro alvo, mistura alfa, BG0 e BG3 segundos
  alvos), `BLDALPHA` = `0x0000`. Em `ppu.c`, um pixel 3D com alfa 31 (opaco) não entra no ramo "alfa do 3D" (que exige alfa menor que 31) e cai no
  efeito genérico, que mistura com EVA = EVB = 0: preto.
- **Referência:** no melonDS (`ColorComposite`), um pixel 3D por cima, cuja camada de baixo é segundo alvo em `BLDCNT`, é misturado com o **alfa do pixel
  3D** (31 deixa a cor como está) e **nunca** com EVA/EVB; se a camada de baixo não é segundo alvo, só valem os efeitos de brilho de BG0.
- **Onde:** `systems/nds/src/ppu.c:403` e `:411`.
- **Correção testada** ([nds-mistura-3d.diff](revisao-fidelidade-2026-10-18/patches/nds-mistura-3d.diff)): sempre procurar a camada de baixo para um pixel 3D por cima e, com a camada de
  baixo como segundo alvo, usar o alfa do pixel (31 = a própria cor). **Efeito:** quadro 1750 do Black de 5,9% para 1,3% de diferença, 3250 de 21% para 1,1%,
  5000 de 4,2% para 0,5%; Diamond, Pearl, Platinum, HeartGold e SoulSilver **sem mudança**.
- **Falta:** um teste de regressão de compositor ("pixel 3D opaco, BG0 primeiro alvo, `BLDALPHA` = 0: a cor sai intacta") e uma checagem de que a regra de
  alfa para 0 < alfa < 31 só vale quando a camada de baixo é segundo alvo (hoje o nosso motor mistura sempre).
- O defeito G4 (transparência do 3D perdida com a mistura interna desligada) é outro e segue por confirmar.

## F5: lista de polígonos do DS enche com o que está fora da tela

- **Sintoma (relato do usuário, reproduzido):** no Diamond, ao andar por Twinleaf Town perto da casa inferior esquerda, o **jogador e os NPCs ficam invisíveis**. No SoulSilver, o Lugia
  3D da tela de título quase não aparece (só uma faixa).
- **Observado:** na cena de Twinleaf a referência manda **316 polígonos** para o renderizador (ids 0: 155, 2: 9, 8: 133, 32: 17, 40: 2); o nosso motor chega a **1.781 e depois a 2.048** (o
  limite de `MAX_POLYS`, ids 0: 1.903). Com a lista cheia, `emit_poly` descarta tudo o que chega depois (`if (g->npoly[0] >= MAX_POLYS ...) return;`), e o jogador e os NPCs são enviados **depois**
  do terreno. Por isso o sumiço depende de onde o jogador está: perto das casas há mais terreno e árvores fora da tela.
- **Causa:** `emit_poly` (`gpu3d.c:134`) recorta só contra os planos **próximo e distante**. O aparelho e o melonDS recortam nos seis planos, e um polígono inteiro fora dos lados da tela nem chega à
  lista. O nosso motor deixa todos esses polígonos ocuparem vaga.
- **Correção testada** ([nds-poligonos-fora-da-tela.diff](revisao-fidelidade-2026-10-18/patches/nds-poligonos-fora-da-tela.diff)): depois do recorte próximo/distante, descartar o polígono se todos os vértices
  estão fora do mesmo plano lateral (x ou y). **Efeito:** a lista da cena de Twinleaf cai de 2.048 para ~330 (ids com contagens próximas das da referência), o **jogador e o NPC voltam a aparecer** nos
  quadros 9800, 10200, 10600 e 11200, e o título do SoulSilver passa de 34,7% para 7,5% de diferença. A suíte do DS continua passando e as cenas de jogo novo dos nove jogos não pioram.
- **Efeito nos hashes:** dos 27 hashes de referência dos jogos de DS, **um muda: SoulSilver, quadro 900** (o título). A referência de hoje guarda a imagem errada; ao aplicar o patch, regerar esse hash
  (`make capturas`) e conferir que só ele mudou.
- **Falta:** um teste de regressão ("polígono inteiro fora da tela não ocupa vaga na lista; com a lista quase cheia de polígonos fora da tela, o polígono seguinte ainda entra") e uma checagem nos outros
  jogos de DS em cidades e rotas (só Diamond e a tela de título do SoulSilver foram vistos). O limite de 6.144 vértices do aparelho não é modelado.

## F3: nível do som

Mediu-se a saída de áudio dos dois motores com a mesma cena de título (envelope por 50 ms e espectro em 24 bandas por janelas de 0,5 s):

| Jogo | Correlação do envelope | Correlação do espectro | RMS nosso / referência | Pico nosso / referência |
| --- | --- | --- | --- | --- |
| Red (mGBA) | 0,977 | 0,954 | 0,31 | 8.587 / 28.951 |
| Yellow (mGBA) | 0,975 | 0,930 | 0,31 | não medido |
| FireRed (mGBA) | 0,986 | 0,983 | 0,30 | 5.216 / 17.184 |
| Diamond (melonDS) | 0,866 | 0,923 | 0,20 | 11.069 / 21.089 |

O conteúdo (quais canais soam e quando) concorda; o **nível** não: nosso som sai de 10 a 14 dB abaixo. No GBA a conta é visível no código: o mGBA
multiplica cada amostra de 8 bits por 48 (`(amostra × volume 0x100 × 3) >> 4`, o que leva um canal cheio a 74% do fundo de escala), e o nosso mixer
`apu.c:208–236` leva o mesmo canal a 24%. Como o aparelho não tem nível digital definido, isto não é "erro", mas é uma diferença que o jogador
sente (precisa subir o volume do sistema) e que o volume do jogo (100% por padrão) não compensa. **Ninguém ouviu** o resultado nem em nosso motor nem
nas referências; os números são de análise, não de audição.

Sugestão (não aplicada): subir o ganho do mixer de cada sistema em 6 a 10 dB com limitação suave, e medir de novo (as referências ficam em 28.951 de 32.767
no Game Boy sem estourar).

## F4: névoa do 3D liga pelo bit errado (derivado do código)

- **Código:** `systems/nds/src/gpu3d.c:798` aplica a névoa quando `DISP3DCNT & 0x40`. No aparelho e no melonDS (`ScanlineFinalPass`) o bit 7 habilita a névoa e o bit
  6 só escolhe o modo (0 = cor e alfa, 1 = só alfa). Um jogo que ligue a névoa (bit 7) sem o bit 6 fica sem névoa no nosso motor; com o bit 6 sem o 7 haveria névoa
  que o jogo não pediu.
- **Não observado:** nas cenas desta revisão (introdução e jogo novo de Diamond, Platinum, HeartGold, Black e White 2) nenhum jogo usou os bits 6 ou 7. Sem uma
  cena que ligue a névoa não há como confirmar o efeito na imagem; a correção (habilitar pelo bit 7 e tratar o bit 6 como "só alfa") **não foi testada**.
- Os bits 12 e 13 de `DISP3DCNT` (sinalizadores que o jogo reconhece escrevendo 1) ficam gravados na leitura (`mem.c:205`); sem efeito observado.

## Save

| Teste | Resultado |
| --- | --- |
| Saves **reais do usuário** de Red, Blue, Yellow, Gold, Silver e Crystal (cópias), abertos no nosso motor e no mGBA | os dois continuam do mesmo ponto; os quadros coincidem |
| Os saves do Color regravados pelo mGBA (rodapé de relógio de 48 bytes, mesmo formato) abertos no nosso motor | continuam do mesmo ponto; resultado igual ao dos saves nossos |
| FireRed, LeafGreen, Ruby, Sapphire, Emerald: jogo novo por roteiro, **salvar dentro do jogo** ("saved the game") no nosso motor e no mGBA | os cinco geram save de 131.072 bytes; o do mGBA acrescenta 16 bytes de relógio em Ruby, Sapphire e Emerald; cada save abre e **continua** nos dois motores (diferença só no título que pisca do Emerald) |
| Os saves de FireRed gerados pelos dois motores diferem em | 671 de 131.072 bytes (contador de jogo, semente e relógio) |
| Diamond, Pearl, Black e Black 2: saves de sessões anteriores no melonDS | o melonDS abre os saves de 512 KB do nosso motor e continua no quarto (nas mesmas cenas) |

**Como e quando o arquivo é gravado** (derivado do código): Game Boy e Color gravam quando o jogo desliga a RAM do cartucho (o que os jogos fazem logo depois de
salvar), com arquivo temporário, `fsync` e `rename`; GBA e DS gravam 60 quadros depois da última escrita do jogo, ao abrir o menu e ao fechar a janela, também com
`fsync` e `rename`. Fechar a janela e `SIGTERM`/`SIGINT` (o SDL os converte em fechamento) gravam; `SIGKILL`, queda de energia ou travamento no meio do segundo depois de salvar
no GBA e no DS perdem esse último salvamento (o aparelho real também perde se for desligado durante "Saving...").

**Não verificado:** salvar e continuar em Platinum, HeartGold, SoulSilver, White e White 2 (o jogo novo chegou ao quarto em HeartGold, SoulSilver, Black, White e Black 2,
nos dois motores, mas o save não foi criado); salvar um jogo e abri-lo em outro emulador de DS além do melonDS; qualquer save com jogo avançado em GBA (só o do começo).

## Robustez, desempenho e ROMs de PPU

- **Sanitizadores:** os 20 jogos rodaram com ASan, UBSan e LeakSanitizer (motor compilado com `-fsanitize=address,undefined`) com entradas aleatórias (Game
  Boy e Color 9.000 quadros, GBA 6.000, DS 4.000): **nenhum erro do ASan, nenhum vazamento** e um único aviso de UBSan, o de C02 (`cpu.c:608`) nos cinco jogos de GBA.
- **Desempenho** (sem janela e sem áudio, i7-13650HX, 20 núcleos, um deles em uso): Red 2.636 quadros/s, Gold 1.939, FireRed 261, Emerald 263, Diamond 282, Black 190, Black 2 194
  (tempo real = 60). O DS tem 3 vezes de folga em cenas de quarto; **batalhas 3D não foram medidas**, e uma máquina 3 vezes mais lenta ficaria no limite no Black e no White.
- **ROMs de PPU de terceiros:** `dmg-acid2` e `cgb-acid2` batem com a imagem oficial.

## O que esta revisão não cobre

- **Batalhas** (nenhum dos jogos de GBA ou DS foi levado a uma batalha nesta revisão, por falta de Pokémon no roteiro), **menu de Pokémon, mochila, Pokédex, comércio e vídeo de batalha 3D do DS**.
- **Som ouvido** por uma pessoa; **controle físico**; hardware real (a referência é outro emulador).
- Saves de jogos avançados do GBA e do DS; os cinco saves de DS pendentes citados acima.
- Anti-serrilhado e precisão de arestas do 3D (limitação já documentada), a névoa (F4), G1, G3, G4 e G5 de [defeitos-conhecidos.md](defeitos-conhecidos.md).
- Os roteiros caóticos de DS (A, Start e toques) alcançam poucas cenas por jogo; uma verificação melhor é jogar pelo menos até a primeira batalha em cada jogo.

## Lições deste trabalho

- **O portão de hashes das capturas não pegava estes defeitos, e um deles estava dentro do próprio hash:** as três capturas de cada jogo (quadros 400, 900 e 1399) nunca passam pela conversa do Oak
  nem pela introdução de Black/White; e o hash do título do SoulSilver (quadro 900) registrava o Lugia quase ausente como se estivesse certo. Um hash garante que a imagem não mudou, não que está certa. Uma comparação com uma referência **em cenas variadas** acha o que a cena
  fixa não acha.
- **Antes de acusar o motor, valide a referência** (modelo DMG, relógio, volume, tamanho de vídeo): quatro vezes a referência estava errada.
- **Roteiros de teste têm limites próprios:** o executor sem janela aceita 256 apertos e 64 capturas (GB, Color e GBA) e sai com a mensagem de uso se passarem; leia o código de
  saída antes de ler "0 diferenças".

## Como reproduzir

[revisao-fidelidade-2026-10-18/README.md](revisao-fidelidade-2026-10-18/README.md) explica como compilar o mGBA e o melonDS fora do repositório, os executores e os roteiros usados.
Todos os resultados acima foram obtidos com os binários do repositório **sem modificação**; só os números "com a correção" usam uma cópia com os patches da pasta `patches/`.
Com os patches aplicados numa cópia do projeto, as suítes de GBA e de DS continuam passando e dos 60 hashes de referência só muda um (SoulSilver, quadro 900, por causa de F5).
