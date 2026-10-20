# Análise do melonDS: o que o nosso DS ainda não faz como ele

Pedido de 18/10/2026: estudar o melonDS para que o motor do DS dê ao jogador a mesma experiência que ele, e assim evitar bugs como o dos objetos que somem
([F5](revisao-fidelidade-2026-10-18.md#f5-lista-de-polígonos-do-ds-enche-com-o-que-está-fora-da-tela)). Esta análise **não altera o código**: ela cataloga as diferenças, mede quanto cada uma custa
e propõe a ordem de correção. A análise dos outros sistemas, com o mGBA, está em [analise-mgba-2026-10-18.md](analise-mgba-2026-10-18.md).

**Referência:** melonDS (repositório oficial, commit `906e9eb` de 24/08/2026), só o núcleo, BIOS livre, renderizador 3D por software, sem JIT. É um emulador de terceiros, não o aparelho: onde ele mesmo
anota "TODO" ou "checkme" (a regra de culling, a conversão de cores), igualar o melonDS não prova igualar o aparelho.

## Estado em 20/10/2026

**Quase tudo foi feito**: ver [conformidade-2026-10-20.md](conformidade-2026-10-20.md) (como foi medido e as divergências). O resto do documento descreve o motor **como estava em 18/10**; as colunas "O que o nosso faz" e os números abaixo são dessa data.

| Itens | Estado |
| --- | --- |
| DS-01 a DS-10, DS-12 a DS-22 (geometria, rasterizador, bordas, névoa, AA, sombras, limpeza) | **feitos** (3D refeito em aritmética inteira): 0 de diferença em 15 famílias do teste diferencial |
| DS-23 a DS-26 (6 bits, mistura com o alfa do 3D, mistura e brilho com arredondamento, janelas) | **feitos**: 0 de diferença em todas as famílias de 2D |
| DS-29 | **feito**: a causa era a tabela `GetVolumeTable` do BIOS (devolvia amplitude, deve devolver a mantissa do volume); Diamond de 0,38 para 1,03 do nível do melonDS |
| DS-30 | **feito** (captura de som, saída direta dos canais 1 e 3, SOUNDBIAS, silêncio pelo POWCNT2); o Diamond usa a captura. Sem teste diferencial próprio |
| DS-28 | equivale para os nove jogos (tipo 6 na tabela do melonDS = Flash de 512 KB = o padrão do nosso motor); não suporta outros jogos |
| DS-11 | não feito (só tempo) |
| DS-27 | não feito de propósito: deixaria o carregamento mais lento sem mudar o que se vê |

Achado novo na comparação com jogos (não estava aqui): a **captura de tela** no modo de exibição da VRAM usava uma linha de 2D nunca calculada, e o título de Black, White, Black 2 e White 2 saía com lixo na tela de baixo.

## Resumo

- O **2D** do nosso DS já é praticamente o do melonDS: texto, afim, estendido, bitmap, sprites (normais, afins, 256 cores, janela de OBJ), janelas, mosaico e brilho principal dão **imagem idêntica em 60 de 60
  estados aleatórios**. O que sobra é de **cor** (o nosso pipeline é de 5 bits por canal, o do melonDS de 6, e **99,8% dos pixels diferem de 1 a 4 níveis**) e da **aritmética de mistura** (13 de 60 estados com mistura diferem, até 42%).
- O **3D** é onde mora a distância: nenhum estado aleatório de 3D sai idêntico (0,6% a 3% dos pixels diferem, até 10%). A causa é de projeto: o nosso rasterizador usa ponto flutuante e polígonos recortados só nos planos próximo e distante;
  o do melonDS é um **pipeline inteiro** (coordenadas de tela inteiras, Z e W de 24 bits, regras de aresta, teste de profundidade com tolerância, listas de 2.048 polígonos e 6.144 vértices).
  Os bugs que o jogador já viu no DS (F2, F5) e a água menos azul vêm daí.
- O **sistema** (temporização do barramento, FIFO de geometria, DMA) é mais simples no nosso motor; isso aparece como carregamentos 12 a 28 quadros mais lentos, não como defeito visível.
- **Áudio:** conteúdo igual (espectro 0,92), nível 14 dB mais baixo (F3).

## Método

| Evidência | O que é |
| --- | --- |
| **L** | lido no código do melonDS (arquivo e linha) e comparado com o nosso (arquivo e linha) |
| **M** | medido: o mesmo estado de vídeo aplicado aos dois motores e as imagens comparadas ([ferramentas](analise-referencias-2026-10-18/README.md)); cenas de jogo com as mesmas entradas |
| **I** | inferido: coerente com o que foi visto, mas sem medida própria |

**Teste diferencial.** Uma ROM ociosa (o CPU só gira num laço) e um gerador que escreve, nos dois motores, a mesma sequência de registradores, VRAM, OAM e, no 3D, comandos de geometria. Cada
semente é um estado novo; as famílias ligam recursos de poucos em poucos, para isolar a causa. Resultados completos em
[analise-referencias-2026-10-18/resultados-fuzz.txt](analise-referencias-2026-10-18/resultados-fuzz.txt). Fração de pixels com diferença maior que 8/255 em algum canal, 60 sementes por linha:

| Família | Sementes iguais | Média | Pior |
| --- | --- | --- | --- |
| 2D: texto, afim, estendido e bitmap | 60 de 60 em cada | 0,00% | 0,00% |
| 2D: sprites (10 normais, afins, 256 cores, modo OBJ, 128 sprites) | 60 de 60 | 0,00% | 0,00% |
| 2D: mosaico, brilho principal | 60 de 60 | 0,00% | 0,00% |
| 2D: janelas | 57 de 60 | 0,03% | 1,19% |
| 2D: mistura (alfa e brilho) | 47 de 60 | 3,45% | 42,57% |
| 3D: 3 polígonos, só cor de vértice | 3 de 60 | 0,87% | 3,71% |
| 3D: 14 polígonos, só cor de vértice | 0 de 60 | 3,05% | 7,10% |
| 3D: + textura (7 formatos) | 17 de 60 | 0,57% | 2,74% |
| 3D: + translucidez | 9 de 60 | 0,61% | 1,95% |
| 3D: + iluminação | 7 de 60 | 2,02% | 9,84% |
| 3D: + névoa | 4 de 60 | 2,36% | 10,30% |
| 3D: + marcação de bordas, anti-serrilhado, tiras | 2 a 9 de 60 | 0,8% a 0,9% | 3,5% a 3,7% |

Ao ligar todos os recursos, as famílias 3D de textura e translucidez ficam **abaixo** do nível da família base (isso quer dizer que a textura, por si, não acrescenta diferença: o erro dominante é a rasterização).

**Cenas de jogo** (jogo novo e a partir de saves, mesmas entradas, ±6 quadros): Diamond 45 de 46 cenas iguais, Pearl 46, Platinum 42, SoulSilver 42, HeartGold 41; Black/White 10 de 46 e Black 2/White 2 11 e 12 de 46 antes da correção de F2, 20 a 23 depois.
Em Twinleaf Town a referência manda 316 polígonos por quadro; o nosso motor chega a 2.048.

## Catálogo

Prioridades: **P1** vira objeto sumido, imagem errada ou diferença visível em cenas comuns; **P2** diferença mensurável de imagem, cor, som ou tempo; **P3** borda, raro ou só exatidão.

### Geometria (`GPU3D.cpp` do melonDS; `gpu3d.c` do nosso)

| ID | P | O que o melonDS faz | O que o nosso faz | Efeito para o jogador | Evidência |
| --- | --- | --- | --- | --- | --- |
| DS-01 | P1 | `ClipPolygon` (`GPU3D.cpp:903`) recorta nos **seis planos**; o polígono só ocupa vaga na lista se sobrar depois; limites de 2.048 polígonos e 6.144 vértices, e o excesso liga o bit 13 de `DISP3DCNT` (`:1077`) | recorta só próximo e distante (`gpu3d.c:134`); todo o terreno fora da tela ocupa vaga e o que vem depois é descartado | jogador e NPCs somem; Lugia do título do SoulSilver quase ausente ([F5](revisao-fidelidade-2026-10-18.md#f5-lista-de-polígonos-do-ds-enche-com-o-que-está-fora-da-tela)) | L, M |
| DS-02 | P2 | polígonos de **área zero** (`dot == 0`, paredes vistas de lado) **não** são descartados (`:983`) | `if (area == 0) return;` (`gpu3d.c:191`) | 59 de 289 polígonos do quarto do Diamond (20%) faltam; mantê-los só tira 0,13 ponto percentual de diferença, mas muda a contagem da lista | L, M |
| DS-03 | P3 | culling no **espaço de recorte, antes de recortar**, com um vetor normal normalizado em passos de 4 bits (`:966-995`) | culling pela área em tela, depois do recorte próximo/distante | polígonos que cruzam o plano próximo podem sair com a face trocada em casos de borda | L |
| DS-04 | P1 | posição de tela **inteira**: W truncado a 24 bits, viewport com divisão de 32 bits e perda de precisão quando W > 0xFFFF, resultado `& 0x1FF` e `& 0xFF` (`:1090-1130`) | `float` (`gpu3d.c:176-186`), amostrando o centro do pixel | arestas de 1 pixel em todo polígono; **0,9% a 3% dos pixels** de qualquer cena 3D | L, M |
| DS-05 | P2 | Z de 24 bits `((Z*0x4000)/W + 0x3FFF)*0x200`; modo **W-buffer** com W normalizado (`:1295-1330`) | Z `float` de 0 a 1; o W-buffer é ignorado (`gpu3d.c:656`) | oclusão errada nos jogos e cenas que usam W-buffer (nenhum visto ainda) | L |
| DS-06 | P3 | regra do **zero-dot** com o limite de W do registrador `0x04000610` (`:1138`) | ausente | polígonos degenerados muito próximos | L |
| DS-07 | P3 | em tiras, reaproveita os vértices **já recortados** do polígono anterior (`:1002-1050`) | reconstrói cada polígono | diferença de borda em tiras recortadas | L |
| DS-08 | P2 | ordenação por chave `(Y inferior << 8) ou Y superior`; opacos antes dos translúcidos; só os translúcidos ficam em ordem de envio quando a ordenação é manual (`:1292`, `YSort :2413`, `VBlank :2425`) | opacos em ordem de envio; translúcidos por Y mínimo (`gpu3d.c:783-796`) | ordem de sobreposição de translúcidos e de opacos de mesma profundidade | L |
| DS-09 | P2 | iluminação **bit a bit**: truncamentos a 20 bits, especular por tabela de brilho, ambiente por deslocamento (`CalculateLighting :1438`) | aritmética inteira e `double` aproximada (`gpu3d.c:98-128`) | cor de vértice 1 a 2 níveis fora (água de Twinleaf menos azul); +1,1 ponto percentual no 3D com luz | L, M |
| DS-10 | P3 | geração de coordenadas de textura pelos modos 2 (normal) e 3 (vértice) (`:1357`, `:1440`) | só o modo 1 (`gpu3d.c`, `add_vertex`) | mapeamento de ambiente; já listado nas limitações | L |
| DS-11 | P3 | FIFO de comandos de 256 entradas e fila de 4, `GXSTAT`, IRQ e DMA modo 7 (`CmdFIFOWrite :1665`), geometria parada até o VBlank após `SWAP_BUFFERS` | executa na hora; `GXSTAT` constante; DMA modo 7 imediato (`sys.c:114`) | só tempo | L |
| DS-12 | P3 | bits 12 e 13 de `DISP3DCNT` são sinalizadores de reconhecimento | ficam gravados como o jogo escreveu (`mem.c:205`) | nenhum visto | L |

### Rasterizador (`GPU3D_Soft.cpp`)

| ID | P | O que o melonDS faz | O que o nosso faz | Efeito para o jogador | Evidência |
| --- | --- | --- | --- | --- | --- |
| DS-13 | P1 | inclinações e arestas **inteiras**, com regras de quais pixels da aresta esquerda e direita são preenchidos (`:760-830`) | interseções em `float` por linha de varredura (`gpu3d.c:695-760`) | linhas de 1 pixel de diferença nas bordas de todos os polígonos | L, M |
| DS-14 | P2 | interpola cor, textura e Z com W normalizado (`Interpolator`, `GPU3D_Soft.h:75`) | cor interpolada linearmente em tela, textura com 1/W | faixas de cor diferentes em gradientes grandes | L, M |
| DS-15 | P1 | teste de profundidade **estritamente menor**; igual só com tolerância de ±0x200 (Z) ou ±0xFF (W); "menor ou igual" para frente sobre fundo opaco (`:387-440`) | `pz > z` descarta, ou seja, **igual passa**; tolerância do "igual" de 0,004 (cerca de 67 mil unidades de 24 bits) (`gpu3d.c:657-658`) | decalques e camadas coplanares do mapa vencem na ordem errada; candidato a vários "objeto sobre o chão" | L |
| DS-16 | P2 | translúcido **não** mistura sobre pixel de translúcido com o mesmo ID de polígono; bit de névoa herdado (`PlotTranslucentPixel :569`) | mistura sempre (`gpu3d.c:660-668`) | translúcidos de mesmo ID (comum: todos usam ID 0) misturam duas vezes | L |
| DS-17 | P2 | anti-serrilhado: cobertura por aresta e **duas camadas** de cor, profundidade e atributo (`:1171-1215`, `:1574`) | ausente (já listado) | serrilhado visível | L |
| DS-18 | P2 | marcação de bordas só nos pixels de **aresta** (`attr & 0xF`), compara ID e Z com os quatro vizinhos (`<` estrito) e a borda da tela recebe o ID de limpeza (`:1463-1485`, `ClearBuffers :1627`) | todo pixel opaco, `<=`, e a borda da tela é ignorada (`gpu3d.c:819-840`) | contornos a mais ou a menos | L |
| DS-19 | P2 | névoa habilitada pelo **bit 7**, bit 6 só escolhe o modo; tabela de densidade e aplicação nos dois pixels de cima (`:1496-1560`) | liga pelo bit 6 e só uma camada (`gpu3d.c:798`) | névoa errada ou ausente ([F4](revisao-fidelidade-2026-10-18.md#f4-névoa-do-3d-liga-pelo-bit-errado-derivado-do-código)) | L, M |
| DS-20 | P3 | polígonos de sombra: máscara no buffer de estêncil e polígono de sombra (`RenderShadowMaskScanline :715`) | modo 3 tratado como modulação | sombras de personagens (se o jogo usar) | L |
| DS-21 | P3 | limpeza com **imagem** (bit 14 de `DISP3DCNT`, deslocamentos), alfa e ID de fundo (`ClearBuffers :1627`) | só cor sólida | fundos de cena por bitmap | L |
| DS-22 | P3 | regras especiais de Z igual em wireframe e no teste de alfa | contorno por linha de varredura aproximada (`gpu3d.c:695-720`) | detalhe | L |

Conforme (medido): **texturas**. Os sete formatos, o repetir, o espelhar e a compressão 4x4 entram no teste sem diferença acima do ruído do rasterizador.

### Cor e composição 2D e 3D (`GPU2D_Soft.cpp`, `GPU_Soft.cpp`, `GPU_ColorOp.h`)

| ID | P | O que o melonDS faz | O que o nosso faz | Efeito para o jogador | Evidência |
| --- | --- | --- | --- | --- | --- |
| DS-23 | P2 | pipeline de **6 bits** por canal (cor 5 bits viram `c*2 + (c ? 1 : 0)`) e expansão final `(c<<2) ou (c>>4)` (`GPU_Soft.cpp:428`) | 5 bits e `(c<<3) ou (c>>2)` (`ppu.c:252`) | todo pixel difere 1 a 4 níveis (2,4 em média); 99,8% dos pixels em 60 de 60 estados | L, M |
| DS-24 | P1 | camada 3D por cima, com a de baixo como segundo alvo: mistura com o **alfa do pixel 3D** (31 = opaco) (`ColorComposite :45-112`, `ColorBlend5`) | usa os coeficientes de `BLDALPHA` mesmo para pixel opaco, e mistura o alfa do 3D sem checar o segundo alvo (`ppu.c:403-413`) | silhuetas pretas na introdução de Black e White ([F2](revisao-fidelidade-2026-10-18.md#f2-o-3d-opaco-do-ds-é-pintado-de-preto-quando-bldalpha-vale-0)) | L, M |
| DS-25 | P2 | mistura e brilho em 6 bits com arredondamento (`+8 >> 4`, bias 7 e 8) (`GPU_ColorOp.h:27-80`) | inteiros de 5 bits sem o arredondamento (`ppu.c:371-432`) | fades e mistura 1 a 10 níveis fora; 13 de 60 estados diferem, até 42% | L, M |

### 2D, sistema e áudio

| ID | P | O que o melonDS faz | O que o nosso faz | Efeito para o jogador | Evidência |
| --- | --- | --- | --- | --- | --- |
| DS-26 | P3 | janelas: pequenas diferenças em 3 de 60 estados (até 1,19%) | iguais nos demais | borda de janelas, causa não investigada | M |
| DS-27 | P3 | cache, barramento e DMA com tempo (`DMA_Timings.cpp`, `ARM.cpp`) | instrução de 1 ciclo e DMA imediato (`sys.c:69-124`) | carregamentos 12 a 28 quadros mais lentos; já documentado | L, M |
| DS-28 | P3 | tipo e tamanho do save pela **tabela de jogos** (`ROMList`) e Flash com tempo de gravação | Flash de 512 KB por padrão e gravação instantânea (`cart.c:237-258`) | nenhum nos jogos de Pokémon; arriscado para outros jogos | L |
| DS-29 | P2 | saída de som com ganho maior (nível 5 vezes o nosso) | nível de 0,20 do melonDS | som 14 dB mais baixo ([F3](revisao-fidelidade-2026-10-18.md#f3-nível-do-som)) | M |
| DS-30 | P3 | captura de som e rotas dos canais 1 e 3 (`SPU.cpp:859-935`) | ausentes (`spu.c`) | nenhum visto | L |

## O que já está igual

Texto, afim, estendido, bitmap e BG grande (estados válidos); sprites (normais, afins, 256 cores, modo OBJ, 128 sprites); mosaico; brilho principal; **formatos de textura**; matrizes e pilhas (nenhuma diferença de forma de
polígono nos testes: a forma coincide, o que difere é a borda de 1 pixel).

## Como ficar igual

1. **Decidir a licença antes de portar código.** O melonDS é **GPL-3.0**; o nosso projeto não tem arquivo de licença. Copiar ou traduzir o código dele torna o resultado uma obra derivada (e distribuir o projeto passaria a exigir GPL-3.0).
   O caminho que recomendo, e que o conjunto de testes já viabiliza, é **reescrever a partir da especificação do hardware** (GBATEK e o comportamento medido) e usar o melonDS **só como oráculo** do teste diferencial. Eu li o código dele
   para esta análise; se a pureza dessa separação importar, a reescrita deveria ser feita por quem não o leu, ou o projeto adotar a GPL-3.0.
2. **Critério de aceitação:** a família de testes sair com **0 pixels de diferença** (limiar 0, não 8). Cada etapa abaixo termina com o `run_all.sh`, as 60 capturas de referência e os testes do motor.
3. **Ordem sugerida** (do que mais pesa para o jogador ao que só dá exatidão):
   1. patches prontos: DS-01 (F5), DS-24 (F2), DS-19 (F4 parcial);
   2. **cor e mistura em 6 bits** (DS-23 e DS-25): mudança pequena, fecha 99,8% dos pixels e a mistura 2D;
   3. **teste de profundidade e ordenação** (DS-15, DS-08, DS-05) e **polígonos de área zero** (DS-02): melhora oclusão e decalques sem reescrever o rasterizador;
   4. **pipeline inteiro de geometria e rasterizador** (DS-04, DS-13, DS-14, DS-03, DS-06, DS-07): é a obra grande; fecha as arestas e o gradiente, e é o que deixa o 3D idêntico;
   5. translucidez e bordas (DS-16, DS-18), anti-serrilhado (DS-17), névoa completa (DS-19), sombras e limpeza (DS-20, DS-21), iluminação exata (DS-09), texgen (DS-10);
   6. opcional: FIFO e temporização (DS-11, DS-27), áudio (DS-29), save por tabela (DS-28).
4. **Guardar o executor no repositório** como ferramenta de desenvolvimento (não de teste de aprovação) e rodá-lo depois de cada etapa.

## Fora do alcance

Núcleos ARM9 e ARM7, CP15, temporização de instrução, IPC, Wi-Fi, firmware, câmera, microfone e GBA-slot **não foram comparados** (só lidos de passagem). O `BOX_TEST`, o `POS_TEST` e o `VEC_TEST` existem nos dois, mas a igualdade
dos resultados não foi medida. Não foram tocados som ouvido por pessoa nem hardware real.
