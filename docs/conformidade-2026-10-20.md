# Conformidade com as referências (20/10/2026)

Pedido: "preencher essas lacunas nos 4 consoles e garantir 100% de conformidade com a nossa referência". As referências são o **mGBA** (Game Boy, Color e GBA) e o **melonDS** (DS), as
mesmas dos catálogos [analise-mgba-2026-10-18.md](analise-mgba-2026-10-18.md) e [analise-melonds-2026-10-18.md](analise-melonds-2026-10-18.md) e dos defeitos F1 a F5 de
[revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md). Este documento diz o que mudou, **como foi medido**, o que ficou **de propósito diferente** e o que **não foi feito**.
"100%" só é afirmado onde a medida diz 0 de diferença; onde não é, a tabela e as listas abaixo dizem quanto falta e por quê.

> **Atualização de 21/10/2026:** a terceira revisão está em [conformidade-2026-10-21.md](conformidade-2026-10-21.md) (efeito raster do GBA, janela vertical, fundo ligado no meio do quadro, `DIV` do Color, motor B do DS, salvar e continuar nos jogos de DS). As contagens da seção "Verificações finais" abaixo valem para 20/10/2026; as atuais são GB 379, GBC 482, GBA 588 e DS 717.

## Resumo

| Sistema | Antes (18/10) | Depois (20/10) |
| --- | --- | --- |
| **GBA** vídeo | modo 3 com matriz: 29 de 60 estados iguais; sprites com 5 a 52 de 60; F1 (Oak sumido) | **0 pixels de diferença** em todas as famílias, salvo defeitos do próprio mGBA com janela (até 0,64% em 3 de 60 estados; 1 de 60 com a janela de OBJ e mistura) ([lista](#divergências-de-propósito)) |
| **GBA** som | PSG a 0,57 do nível do mGBA, PCM a 1,07 | **0,995 a 1,000** em PSG e PCM, com as mesmas fórmulas de 9 bits do mGBA |
| **GB** e **GBC** vídeo | pixel-exato, salvo tons do DMG e um defeito do mGBA com sprites | igual: **0 pixels** de diferença em fundo, rolagem e janela; até 0,07% nos sprites (o defeito do mGBA com sprite atrás do fundo: com `G_NOPRIO`, 0) |
| **GB** e **GBC** temporização | Mooneye 25 de 75; 32 (DMG) e 30 (CGB) testes que o mGBA passa e o nosso não | **60 de 75** nos dois (o mGBA: 57 e 55); **0** lacunas |
| **GB** e **GBC** som | 10 dB baixo; 17 das 26 ROMs de som de Blargg com tela diferente do mGBA | **1,003 a 1,018** do nível do mGBA; Blargg: 0 de 58 telas diferentes no DMG, 7 de 58 no Color (seis `dmg_sound` rodando como Color e o `interrupt_time`, em que o nosso passa e o mGBA falha) |
| **DS** 2D | cor em 5 bits, mistura 13 de 60 estados diferentes, janelas 3 de 60 | **0 pixels** de diferença em todas as famílias |
| **DS** 3D | 0,6% a 3% dos pixels (rasterizador em `float`) | **0 pixels** de diferença em 15 famílias (inclui bordas, névoa, anti-serrilhado, sombras, recorte nos seis planos) |
| **DS** som | 0,38 do nível do melonDS no Diamond, e sem a captura de som que o driver do jogo liga | **1,03** no Diamond e **0,97** no Black 2; formatos PCM8, PCM16, ADPCM, PSG e ruído a 1,01 a 1,07 (a diferença é o reamostrador) |
| **Jogos** (cenas contra a referência, com busca de deslocamento de tempo) | Black: 10 de 46 cenas iguais ao melonDS (18/10); título de Black, White, Black 2 e White 2 com a tela de baixo em lixo | **276 de 297 quadros de DS com ≤ 0,3%** (os 21 restantes são fase de animação), **GBA ≤ 0,08%**, Red, Blue e Yellow < 0,3% (ver [cenas de jogo](#cenas-de-jogo)) |

Depois desta tabela houve uma **segunda revisão** (CPU, ciclos, memória, DMA, temporizadores, E/S, BIOS, 3D, captura de tela e de som, e o instante em que cada linha é desenhada): [veja aqui](#segunda-revisão-20102026).

Os commits desta rodada (um por unidade de trabalho) estão no [fim](#commits). Testes: `make test` (os quatro sistemas), `make test-roms` (DS 23 de 23, GB 72 de 72, GBC 95 de 95, GBA todas) e
`make capturas BASE=docs/referencia` passam; os saves reais do usuário não foram tocados (conferidos por hash).

## Método

- **Implementação independente.** Nenhum código do mGBA (MPL-2.0) nem do melonDS (GPL-3.0) foi copiado: o código deles foi **lido** para entender o comportamento (como já consta nas análises) e as implementações foram escritas aqui. Eles foram usados como **oráculo**: o mesmo estado é aplicado ao nosso motor e à referência e as saídas são comparadas. O projeto ainda não tem
  arquivo de licença (decisão pendente do usuário; ver [analise-melonds-2026-10-18.md](analise-melonds-2026-10-18.md#como-ficar-igual)); a escolha de reimplementar a partir do comportamento medido evita a pendência.
- **Vídeo:** gerador de estados aleatórios (registradores, VRAM, OAM; no DS 3D, comandos de geometria) rodando uma ROM ociosa nos dois lados; limiar 0 = pixel a pixel idêntico. 60 sementes por família.
- **Som:** o mesmo estado de registradores de som e dados em memória, nos dois lados; razão de RMS e correlação do espectro. **A referência passa pelo mesmo filtro passa-altas de 28 Hz do nosso motor**: o mGBA entrega o nível médio
  bruto do conversor, e sem o filtro um sinal com envelope tem esse nível contado como energia (uma primeira medida, sem o filtro, apontava 0,82 no Emerald onde o certo é 1,01).
- **ROMs de teste de terceiros** (Mooneye, Blargg, dmg-acid2, cgb-acid2, jsmolka, rockwrestler), rodadas também no mGBA para separar lacuna real de teste de outro modelo de aparelho.
- **Cenas de jogo**: as mesmas entradas nos dois lados, com **busca do melhor deslocamento de quadros** (±150 no DS e GBA, ±120 no GB): os dois emuladores não têm a mesma temporização, e sem a busca uma tela de fade ou uma animação
  parece diferente só por estar num quadro vizinho.
- As ferramentas e os resultados estão em [analise-referencias-2026-10-18/](analise-referencias-2026-10-18/README.md) (`build.sh`, `run_all.sh`, `resultados-fuzz.txt`, `resultados-mooneye.txt`, `resultados-blargg.txt`; os `*-antes.txt` guardam a medida de 18/10).

## O que mudou

IDs dos catálogos entre parênteses.

### Game Boy Advance

- Matrizes de BG2 e BG3 em identidade depois da inicialização (**F1**, GBA-01). Fundos de bitmap e de blocos afins passam pela matriz, pelo ponto de referência e pelo mosaico (GBA-02, G3).
- **Sprites reescritos** com as regras do aparelho: tile ≥ 512 nos modos bitmap (GBA-03, G1), a coluna do tile dá a volta nos 32 do mapeamento 2D (GBA-04), o bit 0 do tile é ignorado em 256 cores no mapeamento 2D (GBA-05),
  o orçamento de ciclos por linha (GBA-06), mosaico de sprites e janela de OBJ.
- O pano de fundo não se mistura consigo mesmo no alpha (GBA-07).
- **O dado de tile dos fundos só vem dos 64 KB de baixo da VRAM** (o resto lê zero) e o mapa lê a VRAM inteira (GBA-09): 0 de diferença com o mapa cruzando os 64 KB.
- **Som:** o mixer passou para a aritmética de 9 bits do mGBA, que modela o aparelho (canal de onda × 8 × volume do lado ÷ divisor do PSG; FIFO × 4 ou × 2; soma presa em 9 bits em torno do SOUNDBIAS; 48 por unidade): PSG e PCM a 0,995 a 1,000 do mGBA (**F3**, GBA-11).
  O APU passou a ser dono do SOUNDBIAS (começa em 0x200; antes o valor ficava num lugar que o som nunca lia) e do `RegisterRamReset` do som (parte de C08). A posição do canal de onda deixou de crescer sem limite (C13).

### Game Boy e Game Boy Color

- **CPU, timer, DMA de OAM, STAT e bloqueio da VRAM e da OAM por ciclo de máquina** (GB-01 a GB-06; C09, C10, C11): temporização de cada acesso, borda do DIV, recarga do TIMA com a janela de um ciclo, `EI; EI`, `IE` na pilha, DMA de OAM com o barramento
  tomado, modo 3 com 172 pontos mais sprites e `SCX & 7`, estado do vídeo depois do BIOS, registradores de E/S desconhecidos lendo 0xFF. **Mooneye: 25 → 60 de 75 nos dois motores**; o mGBA passa 57 (DMG) e 55 (CGB); nenhum teste que o mGBA passa falta ao nosso.
- **APU reescrita** (GB-07, GB-08): sequenciador de quadros no DIV, disparo, varredura, contadores de comprimento, leitura e escrita da onda com o canal ligado, registradores depois de desligar. As 58 ROMs de Blargg (inclusive `dmg_sound` e `cgb_sound`) dão a mesma tela do mGBA no motor do DMG.
- **Ganho do mixer** (GB-11, F3): 1,003 a 1,018 do nível do mGBA.
- Custo: o desempenho caiu cerca de 20% (Red 2.580 quadros/s, Gold 1.590 quadros/s sem janela; o jogo precisa de 60).

### Nintendo DS

- **2D em 6 bits por canal** com as marcas de camada, a mistura com o alfa do pixel 3D (**F2**, DS-23 a DS-25), as janelas com estado por linha (DS-26) e a saída 3D em 6 bits. Motor B desligado = branco; tela desligada = branco sem brilho mestre.
- **3D refeito em aritmética inteira** (DS-01 a DS-10 e DS-12 a DS-22): recorte nos seis planos (**F5**), limites de 2.048 polígonos e 6.144 vértices com o bit 13 do `DISP3DCNT`, culling no espaço de recorte, viewport inteira, regra do zero-dot, iluminação bit a bit, geração de textura
  nos modos 1 a 3, interpolação com W normalizado, teste de profundidade `<` com tolerância, W-buffer, translucidez com regra de ID, sombras por estêncil, bordas, **névoa pelo bit 7 (F4)**, anti-serrilhado, limpeza com imagem de fundo, ordenação por chave.
  Em Diamond, a cena da porta de Twinleaf é idêntica à do melonDS.
- **Captura de tela no modo de exibição da VRAM** (achado novo, não estava nos catálogos): com o motor A mostrando a VRAM (modo 2) e a captura ligada, a fonte A da captura usava uma linha de 2D **nunca calculada** (lixo da pilha). É o que Black, White, Black 2 e White 2 fazem no título
  (o Pokémon lendário aparece na tela de baixo através de uma captura com mistura): saía uma faixa de linhas coloridas e um bloco branco. Agora a captura usa a saída do 2D qualquer que seja o modo de exibição, lê a VRAM de exibição antes de gravar a linha e só grava em banco mapeado como LCDC
  (como o melonDS). Provavelmente era a "faixa de ruído nos fades do título de Black e White 2", atribuída antes ao tempo do barramento: depois da correção os fades batem com o melonDS (109 quadros de cada, ≤ 0,2%).
- **Tabela de volume do BIOS do ARM7** (F3 no DS, DS-29): o `GetVolumeTable` devolvia a amplitude; o BIOS livre do melonDS devolve a **mantissa** do volume, e o driver de som do jogo escolhe o divisor do canal pela faixa do índice (1 de 663 em diante, 2 de 603, 4 de 483, 16 abaixo; 0,1 dB por passo). Com a tabela errada o som saía dividido duas vezes. A fórmula
  `round(128 × 10^((i−723)/200) × divisor)` (com três valores 126 no topo das faixas) reproduz os 724 valores do BIOS livre do melonDS sem cópia de dados; a de seno passou a `round(32767·sen)`. O nível do Diamond foi de 0,38 para 1,03.
- **Captura de som, saída direta dos canais 1 e 3, SOUNDBIAS e silêncio pelo POWCNT2** (DS-30): o Diamond liga as duas unidades de captura (eco do driver de som), e a captura **não existia**.

## Medidas

Vídeo (tabela completa em [resultados-fuzz.txt](analise-referencias-2026-10-18/resultados-fuzz.txt)): em todas as famílias do GBA (texto, afim, bitmap, mosaico, sprites normais, afins, 256 cores, 128 sprites), do GBC e do DS 2D e 3D o resultado é
**60 de 60 sementes com 0 de diferença**, salvo as exceções de [divergências](#divergências-de-propósito).

| Verificação | Resultado |
| --- | --- |
| Mooneye (75 ROMs) | nosso GB 60, nosso GBC 60; mGBA 57 (DMG) e 55 (CGB); lacunas: 0 ([resultados-mooneye.txt](analise-referencias-2026-10-18/resultados-mooneye.txt)) |
| Blargg, tela final contra o mGBA | motor GB: 0 de 58 diferentes; motor GBC: 7 de 58 (6 `dmg_sound` rodando como Color e `interrupt_time`, em que o nosso passa e o mGBA falha) |
| dmg-acid2 e cgb-acid2 | 0% |
| ROMs de terceiros | DS 23 de 23; GB 72 de 72; GBC 95 de 95; GBA todas; jsmolka inclusive |
| Som: GBA | quadrada de 440 Hz 0,996; onda 1,000; FIFO A e B 0,999; tudo junto 0,997 (mediana) |
| Som: GB e GBC | quadrada 1,009; onda 1,003; ruído 1,018 |
| Som: DS (SPU) | seno de 512 Hz 1,000 (RMS 7068,2 contra 7067,6); PCM8, PCM16, ADPCM, PSG, ruído 1,01 a 1,07 (ruído branco de dados aleatórios: a diferença é o reamostrador); espectro 0,99 a 1,00 |
| Som em jogo (40 s, mesmas entradas) | razão de RMS: Diamond 1,03; Black 2 0,97; FireRed 1,00; Emerald 1,01; correlação dos envelopes: 0,98, 0,89, 0,95 e 0,97 |
| Desempenho (sem janela, com os mutantes rodando ao lado: limite inferior) | DS 218 a 228 quadros/s; GBA 241; Red 2.584; Gold 1.589. Não medidos: pico de memória e tempo de CPU |

### Cenas de jogo

Mesmas entradas nos dois lados e, para cada quadro nosso, o melhor quadro da referência numa janela de ±150 (DS e GBA) ou ±120 (Game Boy):

- **DS, rota de A apertado ao longo de 3.300 quadros** (33 quadros por jogo): Diamond, Pearl e Platinum, todos ≤ 0,3% de pixels diferentes; HeartGold e SoulSilver, só o quadro 700 acima (3,75% e 2,92%); Black, White, Black 2 e White 2, 8, 3, 4 e 4 quadros acima. Ao todo **276 de 297 quadros ≤ 0,3%**.
  Os 21 restantes são, nos que olhei (Black e Black 2), **fase de animação** e não de renderização: o quadro 700 é a estrela do logo com ±25 quadros de fase, e os outros são o Minccino ou o texto sendo digitado em quadros diferentes. Não olhei os 21 um a um.
- **DS, fades do título** (Black 2 e White 2, quadros de 10 em 10 até 1.100, 109 por jogo): todos ≤ 0,2%.
- **GBA** (FireRed, LeafGreen, Ruby, Sapphire, Emerald, 35 quadros cada): máximo 0,08%.
- **Game Boy** (modo DMG do mGBA): Red, Blue e Yellow, todos < 0,3%. Gold e Silver: até 0,9% e 4,4% no quadro do título em que o roteiro aperta A (cai em meio a uma troca de cena); Crystal 0%.

## Segunda revisão (20/10/2026)

Pedido: "tirando as divergências de propósito, mais uma revisão para garantir que os códigos estão parelhos com as referências, para garantir 100% de fidelidade à experiência de quem vai jogar com emuladores". A primeira rodada
comparou **vídeo e som**; esta compara o resto do que o jogador sente: **CPU e memória (resultado e ciclos por instrução), DMA, temporizadores, registradores de E/S, BIOS, os testes de caixa/posição/vetor e as pilhas de matriz do 3D, a captura de tela
e de som do DS e o instante em que cada linha é desenhada**. Os 46 commits estão [no fim](#commits); as ferramentas, em [analise-referencias-2026-10-18/cpu/](analise-referencias-2026-10-18/cpu/README.md) e nas pastas `gba/`, `gb/` e `ds/`.

### Método

- **Programas aleatórios nos dois lados**: ARM, Thumb, SM83 e ARMv5 gerados por semente, com as instruções em que a referência é sabidamente errada filtradas (listadas em [achados sobre as referências](#achados-sobre-as-próprias-referências)); a cada passo comparam-se
  registradores, memória e **ciclos**. Os de DMA, temporizadores, BIOS e E/S aplicam o mesmo estado e comparam o resultado.
- **Programas que rodam dentro do emulador** (`mk_timing.py`, `mk_raster.py`): um laço do ARM9, copiado para a ITCM, mede o período da linha e o instante do HBlank com o temporizador 0, ou escreve um registrador (BG0HOFS, OAM) **X ciclos
  depois de cada mudança de VCOUNT**. É a única forma de ver *quando* cada emulador desenha a linha; os testes de estado estático não enxergam isso.
- **Fase do quadro**: o `RunFrame` do melonDS termina no fim da linha 262; o nosso, no começo do VBlank. Os executores que dependem da fase (captura, temporizadores, latch do DISPCNT) avançam o nosso motor até depois do HBlank da linha 262.

### Resumo

| Área | Verificação | Resultado |
| --- | --- | --- |
| **GBA** ciclos por instrução (ARM e Thumb, código na IWRAM, EWRAM e ROM, dados em 02, 03, 04, 06 e 07) | totais iguais aos do mGBA com `WAITCNT` 0000, 4317, 4014, 45B7, 5FFF e as bases 08, 0A e 0C | **iguais**, com a pré-busca portada pelo comportamento (restam os pontos do mGBA em [achados](#achados-sobre-as-próprias-referências)) |
| **GBA** DMA | configurações sorteadas (resultado na memória, ciclos, IF) | ~95% das configurações plausíveis iguais; o resto são DMAs de contagem 0 que correm além da memória |
| **GBA** temporizadores | 6.500 programas | **6.500 de 6.500** iguais |
| **GBA** estol da CPU na VRAM durante o desenho | 6.000 programas | **6.000 de 6.000** iguais |
| **GBA** BIOS | custo e resultado de cada chamada; descompressão | iguais (inclusive `Div`, `Sqrt`, `ArcTan`, `ArcTan2`, `CpuSet`, `CpuFastSet`; o LZ77 com a pré-busca ligada a até ~7 ciclos); restam os registradores sujos depois de `CpuSet` e `MidiKey2Freq` em overflow |
| **GBA** HBlank, VCOUNT, DISPSTAT, IF | 2 quadros | linha do tempo idêntica (o HBlank começa no ciclo 1008) |
| **GB** e **GBC** CPU | programas SM83 aleatórios, DMG e CGB, várias regiões | iguais em registradores, memória e ciclos; restam os pontos de [achados](#achados-sobre-as-próprias-referências) |
| **GB** e **GBC** E/S | leitura depois de escrever padrões | DMG igual (menos a onda); CGB: só onde o mGBA simplifica |
| **DS** CPU | 6.000 programas por modo | **ARM9 ARM+ARMv5 6.000/6.000; ARM9 Thumb 6.000/6.000; ARM7 Thumb 6.000/6.000; ARM7 ARM 5.903/6.000** (o resto são cinco defeitos do melonDS) |
| **DS** vídeo 2D e 3D | 60 sementes por família, agora 3 famílias a mais de 2D (mosaico de OBJ, janela de OBJ, paleta estendida) e 3 de 3D (matriz de textura, pilha e matrizes de posição e vetor, variantes de comando de vértice) | **0 pixels de diferença** em todas |
| **DS** BOX_TEST, POS_TEST, VEC_TEST e matrizes de resultado | 2.300 sementes | **2.300 de 2.300** iguais |
| **DS** captura de tela (DISPCAPCNT) | fonte A 2D, 3D e mistura; tamanhos; deslocamentos; destino | **100 de 100** com 2D e **60 de 60** com 3D |
| **DS** captura de som | 6 famílias, 8 canais, taxas e formatos sorteados | **60 de 60 em cada**, bit a bit |
| **DS** tempo da linha | programa medidor no ARM9 | período 2130 ciclos do barramento nos dois; HBlank em **1584** nos dois (antes: 1536 no nosso) |
| **DS** efeito raster | BG0HOFS e OAM escritos em X ciclos da linha | **iguais** com X = 0, 1500 e 1700; a fronteira cai no mesmo ponto (±10 ciclos de latência da escrita) |
| **DS** DMA | 1.500 sementes por processador | ARM7 **1.500 de 1.500**; ARM9 **1.498 de 1.500** |
| **DS** temporizadores | 200 sementes por processador, duas fases | IF e controle **idênticos** (0 diferenças); contadores exatos em 66% (ARM9) e 75% (ARM7) e, no resto, a poucas contagens (períodos curtos dão a volta) |
| **DS** registradores de E/S | ARM9 0x000–0xFFF, ARM7 0x000–0x5FF | máscaras de leitura iguais; resíduos em [diferenças que restam](#diferenças-que-restam) |
| **Jogos** (cenas contra a referência) | FireRed e Emerald, 6.000 quadros de jogo novo, 20 pontos cada; LeafGreen, Ruby, Sapphire e Emerald, 1.400 quadros; Diamond, Platinum, Black, White 2 e HeartGold, 3.000 quadros | **GBA 0,00% em todos os pontos**; DS 0,00% em 45 de 55 pontos e ≤ 1,01% nos outros (nos que olhei, fase de animação do Minccino e do Kyurem) |

### Game Boy Advance

- **Custo de cada instrução** como o do aparelho: `1 + S` da busca mais os extras de cada formato (desvio que recarrega o pipeline, acesso a dados com N − S, multiplicação, bloco), tabelas de esperas N e S de 16 e 32 bits por região atualizadas por `WAITCNT`
  (a SRAM com barramento de 8 bits, as três janelas de espera da ROM), **buffer de pré-busca** modelado pelo comportamento (as esperas de dados fora da ROM são em parte absorvidas pela busca adiantada) e a entrada de interrupção em 2 ciclos.
- **BIOS**: o custo de entrada e saída de cada chamada (45 + as esperas da região do chamador) e o de cada laço (`Div` 4 + 13 por iteração + 7, `Sqrt`, `ArcTan` pela série, `ArcTan2` pelo algoritmo da BIOS, `CpuSet`, `CpuFastSet`, LZ77 com o estol da pré-busca); as quatro descompressões gravam **em fluxo** como a BIOS
  (o RL completa até múltiplo de 4 com zeros; as variantes de VRAM); o `MSR` só altera os flags e os bits de controle do PSR.
- **DMA**: a leitura devolve o último dado transferido e o barramento tem esse valor durante e na instrução seguinte (barramento aberto do DMA); a fonte na ROM sempre avança; endereços e contagens mascarados e alinhados; +2 ciclos no fim só se a fonte
  ou o destino estiver abaixo de 0x08; E/S além dos registradores lê 0 (menos 0x04xx0800).
- **Temporizadores**: o prescaler tem a fase do relógio da máquina (e não a do momento em que foi ligado) e a leitura do contador atrasa 2 ciclos; **6.500 de 6.500** iguais.
- **SRAM**: o acesso de 32 bits custa um acesso só, como o de 8 e 16 bits (antes `2N + 1`); só a verificação por mutação apontou, com um teste novo medido no mGBA.
- **Vídeo e barramento**: o HBlank começa no ciclo 1008; a CPU **espera um encaixe livre da busca de vídeo** ao acessar a VRAM durante o desenho (estol de 16 ciclos com a tabela do aparelho, acessos de 8, 16 e 32 bits, a parte dos objetos, o vão dos modos de bitmap);
  leituras sem nada (barramento aberto), registradores de E/S com os bits que existem, VRAM nos modos de bitmap e o estado dos registradores depois do BIOS.

### Game Boy e Game Boy Color

- **Opcode ilegal** (os 11 buracos da tabela) **trava o aparelho** no mesmo endereço, sem interrupções, como o hardware (antes executava como um NOP).
- **HDMA e GDMA do Color**: os bytes passam durante a transferência (2 bytes por ciclo de máquina), a CPU fica parada 8 ciclos de máquina por bloco, e os bytes se perdem com o LCD ligado durante o desenho.
- **`EI` seguido de `HALT` com interrupção pendente**: o `HALT` não repete mais o byte seguinte (o `EI` ainda não tinha efeito).
- Programas SM83 aleatórios no DMG e no CGB, várias regiões de memória: **iguais ao mGBA** em registradores, memória e ciclos, salvo o que está em [achados](#achados-sobre-as-próprias-referências).
- **Bateria Gambatte** (3.524 ROMs, 15 quadros, contra o dígito esperado no nome do arquivo): CGB mGBA 1.360 de 2.125 e nosso 1.332; DMG mGBA 738 de 1.150 e nosso 726. Só o mGBA passa 52 (CGB) e 25 (DMG); só o nosso, 24 e 13. Os testes só do mGBA são de borda do modo 3 com
  `SCX` 2, 3 e 5, saída do `HALT` e leitura logo depois (o caminho do `HALT` que não para custa 3 T no mGBA, uma fração de ciclo de máquina) e dá para ver que o nosso passa outros de borda que o mGBA falha. **Mealybug Tearoom**: os dois falham a maioria
  (renderizadores por linha), sem diferença entre eles.

### Nintendo DS

CPU e memória:

- **Registradores de E/S só leem os bits que existem** (vídeo, DMA, VRAMCNT, canais de som): registradores só de escrita leem 0 (endereços de DMA do ARM9 e do ARM7, ROMCMD, cores de borda, tabela toon), `BLDCNT` 3FFF, `BLDALPHA` 1F1F, `MASTER_BRIGHT` C01F,
  `DISPCAPCNT`, `VRAMCNT` por banco, `SOUNDBIAS` 03FF, os canais de som.
- **Área de boot da memória principal** como o boot direto do melonDS: o ID do chip passou a vir do **tamanho arredondado para potência de 2** (1 a 128 MB: MB − 1; 256 MB: 0xFF; 512 MB: 0xFE; antes dava 0xFF para os dois; abaixo de 1 MB, 0x100), o endereço das configurações do usuário no
  firmware (0x027FF868) e os CRC16 do firmware (0x027FF874 e 0x027FF876). RCNT 0x8000, BIOSPROT 0x1204 e RDLINES_COUNT 46 como valores de repouso.

3D:

- **Pilhas de matriz com o ponteiro do aparelho**: 6 bits na de posição e vetor (32 entradas, com acesso pelos 5 de baixo), 1 bit na de projeção e na de textura; empilhar e desempilhar além do limite ligam o erro (bit 15 do `GXSTAT`) **mas ainda leem e gravam**, e o ponteiro dá a volta;
  reconhecer o erro zera os ponteiros de projeção e textura; o bit 13 do `GXSTAT` mostra o nível da projeção. (Antes o comando era ignorado no erro.)
- **BOX_TEST** recorta as seis faces da caixa pelo mesmo algoritmo do desenho (com o plano distante decidido pelo atributo corrente) sobre os cantos em 32 bits e soma a largura em 16 bits; uma caixa que envolve o volume inteiro sem que nenhuma face o toque dá falso. **VEC_TEST**: o resultado estende o sinal quando o bit 12 está ligado.
  (Antes: "todos os cantos fora do mesmo plano", que dava verdadeiro para caixas que o melonDS e o aparelho descartam; **o BOX_TEST é o que os jogos usam para não desenhar o que está fora da tela**.)
- Famílias novas do gerador 3D: matriz de textura com os quatro modos de transformação de coordenada, operações aleatórias de pilha e das matrizes de posição e vetor (push, pop, store, restore, load e mult 4×4, 4×3 e 3×3, scale, trans), as seis variantes do comando de vértice (`VTX_16`, `VTX_10`, `VTX_XY`, `VTX_XZ`, `VTX_YZ`, `VTX_DIFF`)
  e texturas de **todos os oito tamanhos** e deslocamentos: **todas com 0 de diferença**.

Vídeo e tempo:

- **A linha é desenhada no começo do HBlank**, que começa **48 ciclos do barramento depois** (1584 em vez de 1536, como o melonDS), e não no começo da linha: o que o jogo escrever antes disso vale para ela. Um programa que espera uma mudança de VCOUNT e escreve logo depois afeta a linha atual, como no aparelho (antes, a seguinte).
- **Ligar fundos e OBJ no `DISPCNT` só vale duas linhas depois**, desligá-los vale na hora; desligar o bloqueio de tela leva duas linhas, ligá-lo vale na hora. O OBJ também precisa da linha anterior.
- **Os objetos de uma linha são desenhados no HBlank da anterior** (a linha 0, na última linha do quadro): o que o jogo escrever na OAM depois disso só vale para a linha seguinte. **Mosaico de OBJ** (vertical pela linha do começo do bloco, horizontal com as regras de trava por prioridade) que **não existia**;
  a janela de OBJ só existe com o OBJ ligado; objeto bitmap com o mapeamento reservado não desenha.
- **Modos de fundo 6 e 7**: o bitmap grande tem os quatro tamanhos (512×1024, 1024×512, 512×256, 512×512; antes só dois); no modo 6 o BG0 só existe como 3D e no modo 7 só os fundos de texto 0 e 1.
- **Captura de tela** idêntica ao melonDS (fonte A 2D ou 3D, fonte B da VRAM com deslocamento, mistura, 4 tamanhos, 4 deslocamentos de escrita, destino) depois do latch do `DISPCNT`; a primeira linha da captura mostrava o fundo de uma camada que ainda não valia.

Som:

- **Captura de som** idêntica bit a bit (6 famílias, 8 canais de formatos, taxas, volumes, repetição, formato e tamanho sorteados), o que exigiu quatro correções no mixer: **a conta com a precisão do melonDS** (volume pelo divisor como deslocamento à esquerda, pan com `>> 10`, redução `>> 8` só no fim; antes truncava em cada
  etapa e errava até 3 de 16 bits), **a saída direta do canal 1 ou 3 pesa o mesmo que na mistura** (antes pesava um oitavo), **os canais PCM começam com 2 passos mudos e os ADPCM com 10** (o cabeçalho conta como 8 amostras) e o canal só **começa (e lê a memória) no passo do mixer seguinte à escrita do enable**,
  a fase do PSG (o trecho alto no fim do período), o limite negativo do ADPCM (−0x7FFF) e o canal com menos de 16 bytes de dado ficar mudo. Correlação do espectro na saída final: 1,000 em quase todas as famílias (antes 0,994 a 0,999).

### Verificações finais

`make test`: 379 (GB), 480 (GBC), 529 (GBA) e 715 (DS) verificações, sem aviso de compilação; `make test-roms`: GB 72 de 72, GBC 95 de 95, DS 23 de 23, GBA todas; `make capturas BASE=docs/referencia`: **IGUAIS** (com as impressões digitais de FireRed e White 2 regeneradas depois de conferir as imagens contra o mGBA e o melonDS);
**ASan e UBSan**: os testes dos quatro sistemas, os 20 jogos (1.400 quadros) e 9 jogos com 5.000 quadros de apertos aleatórios, sem nenhum erro (o UBSan achou um deslocamento de valor negativo no mixer novo do DS, corrigido); **mutação**: 235 defeitos (GB 41, GBC 52, GBA 53, DS 89), todos pegos; `make docs-check`: 0 problemas;
desempenho do DS sem janela: 187 a 295 quadros por segundo (o jogo precisa de 60); saves reais do usuário intactos (conferidos por hash; a única diferença é o `settings.cfg` do Diamond, anterior a esta rodada).

### Achados sobre as próprias referências

O melonDS e o mGBA têm pontos em que o resultado **não é o do aparelho** ou que são simplificações; o nosso motor **não** os copia:

| Referência | Ponto |
| --- | --- |
| melonDS (ARM7 e ARM9) | `LDRH` desalinhado e `SWP` não giram o valor; `STM` com a base na lista com `DB` grava o valor errado; operando `Rn = PC` com deslocamento por registrador lê PC + 8; `EORS` com `LSR` de quantidade ímpar mapeado para `ROR` na tabela; a flag C de `MUL` e `MULL` é indefinida |
| melonDS | só captura de som dos mixers (as fontes de canal e o modo "somar" são ignorados); só leitura de 32 bits de alguns registradores (o de 16 devolve 0); o BIOS livre difere do real em `Div`, `Sqrt`, `CpuFastSet`, CRC16 e descompressão de tamanho ímpar (por isso as chamadas de BIOS do DS **não** foram usadas como oráculo) |
| melonDS 3D | o resultado do `VEC_TEST` fora de −1,0 a 1,0 estende o sinal só com o bit 12 ligado (igual aqui; o aparelho pode ser diferente) |
| mGBA (GBA) | dobra +1 ciclo nos acessos de 8 e 16 bits à SRAM e à paleta e no `SWP`; `LDM` e `STM` para a SRAM; não cobra espera nas gravações de 8 e 16 bits na ROM |
| mGBA (GB) | o padrão de energização da RAM de onda; o barramento da SRAM do cartucho desligada devolve valores antigos; a duração do `STOP`; leitura dos registradores HDMA1 a 4, RP e FF72 a 75 do Color |

### Diferenças que restam

| Onde | Diferença | Por quê |
| --- | --- | --- |
| DS, DMA de HBlank longo | 1 de 1.500 sementes: 186 palavras por linha em memória principal | o melonDS cobra ~18 ciclos de barramento por unidade, e a transferência passa de uma linha e perde disparos de HBlank; o nosso cobra 2 ciclos por unidade (DS-27) |
| DS, DMA com fonte em decremento que sai do começo da paleta | 1 de 1.500 sementes, 4 bytes | leitura de uma região de E/S espelhada onde o melonDS devolve um valor e o nosso 0 |
| DS, `DIVCNT`/`SQRTCNT` | o bit "ocupado" fica ligado logo depois de escrever no melonDS e nunca no nosso | a conta é instantânea; os jogos esperam o bit cair |
| DS, `TMxCNT_H`, `WRAMCNT`, `RTC` | o melonDS devolve o valor escrito, o nosso só os bits que existem (como o aparelho) | de propósito |
| DS, `AUXSPICNT`, `ROMCTRL` iniciais, matriz de recorte inicial | 0x8000, 0x20000000 e matriz zerada no melonDS; 0, 0 e identidade no nosso | o melonDS marca estes valores como "a conferir"; nenhum jogo lê antes de escrever |
| DS, memória principal em 0x027FF880/884 | 7 e 6 no nosso, 0 no melonDS | estado que o firmware real deixa (o do melonDS não tem firmware) |
| DS, temporizadores | contadores a até 4 contagens | o instante exato da escrita e da leitura externa; IF e controle iguais |
| DS, fonte B da captura e modo de exibição 3 | pela memória principal | não implementados (ver acima) |
| DS, animação do título do Black 2 e White 2 (quadro 1.100) | 12,6% (14,0% com o motor da primeira rodada) | a pose do Kyurem não bate com a do melonDS em nenhum quadro da janela de ±150 |
| GBA | os registradores r0 a r3 depois de `CpuSet`; `MidiKey2Freq` em overflow; DMA de contagem 0 | sujeira do BIOS e DMA que corre além da memória |
| GB (DMG) | o padrão da RAM de onda é o do aparelho, não o do mGBA | de propósito (mGBA simplifica) |
| GB e GBC | `STOP` e a saída do `HALT` com meio ciclo de máquina de diferença; HDMA com 8 ciclos de máquina por bloco (o mGBA ~7,5) | borda de sub-ciclo de máquina; o documento do aparelho fala em 8 |

## Divergências de propósito

Estes pontos **não** são lacunas esquecidas; são casos em que copiar a referência seria reproduzir um defeito dela ou piorar a experiência. Cada um foi medido.

| Onde | Referência | Nosso | Por que ficou assim |
| --- | --- | --- | --- |
| GBA, janelas | um tile parcialmente coberto pela borda de uma janela (espelhado ou com rolagem de pixel) sai diferente do mesmo tile sem janela | o tile é o mesmo, com ou sem janela | o mGBA com janela difere do próprio mGBA sem janela; no aparelho o fundo não depende da janela. 3 de 60 estados, até 0,64% |
| GBA, janela de OBJ + mistura | sprites que não são alvo da mistura saem escurecidos quando a janela de OBJ está ligada | não são alterados | defeito do mGBA; com os sprites sempre como primeiro alvo (`F_OBJT1`) a diferença some (60 de 60) |
| GB, GBC, sprite atrás do fundo | um sprite com prioridade de fundo aparece onde não devia | correto | defeito do mGBA: a família sem sprite atrás do fundo (`G_NOPRIO`) dá 0 de diferença |
| GB (DMG) | tons 0/82/173/255 | 0/85/170/255 | iguais ao resultado do `dmg-acid2`; a diferença é de 3 níveis |
| GBA, mistura | aritmética de 8 bits | 5 bits, como o aparelho | ≤ 1 nível de 5 bits |
| GBA, ruído (canal 4) | o registrador de deslocamento começa em 0, com o bit de saída adiantado 15 passos | começa em tudo 1 (0x7FFF), como o aparelho | só aparece no começo de um ruído muito lento (≥ 15 passos de silêncio, até 0,6 s); o ruído em frequências normais é igual |
| Som, reamostragem | 32768 Hz (GBA), 131072 Hz (GB), 48000 Hz (DS) | 44100 Hz com interpolação linear | muda o espectro acima de alguns kHz e o RMS de ruído branco em 3 a 5%; tons e música saem iguais |
| Som, filtro | o mGBA do GBA entrega o nível médio bruto | passa-altas de 28 Hz | o aparelho tem um capacitor de acoplamento; o nível médio é inaudível |
| DS, tempo | cartucho e CPU com cache e esperas | instrução de 1 ciclo | o nosso é mais rápido: carrega o jogo ~25 quadros antes (sem relevância visual, e melhor para o jogador) |

## O que não foi feito (e por quê)

| Item | Estado |
| --- | --- |
| DS-11: FIFO de comandos de 256 entradas, `GXSTAT` com tempo, IRQ e DMA modo 7 | não feito: só tempo; nenhum jogo observado depende. O executor do melonDS roda quadros entre os comandos para esvaziar a FIFO, o nosso executa na hora |
| DS-27: cache, barramento e DMA com tempo (ARM9 e ARM7) | não feito. É o que tornaria o carregamento tão lento quanto o do melonDS; **piora** a experiência (mais espera) sem mudar o que se vê. Decisão do usuário |
| DS-28: tipo de save pela tabela de jogos | os nove jogos têm tipo 6 na tabela do melonDS (Flash de 512 KB), o mesmo padrão do nosso motor; outros jogos não são suportados |
| DS: modo de exibição 3 (FIFO da memória principal) e fonte B da captura pela memória principal | não implementados (preto / VRAM); nenhum jogo de Pokémon usa |
| GBA-10: `SoundDriverGetJumpList` (0x2A) | **impossível sem as rotinas do BIOS** (a chamada devolve endereços delas); `SoundBias` (0x19) já é um no-op como no mGBA |
| GBA-12: prefetch, esperas e DMA com tempo, barramento aberto | **feito na [segunda revisão](#segunda-revisão-20102026)** (esperas por região, pré-busca, DMA, temporizadores, estol da VRAM, barramento aberto); as cenas agora batem com o mGBA em 0,00% |
| GB-09: SGB e paletas de Color para jogos DMG (Red, Blue, Yellow em cores) | **decisão de produto do usuário** (muda como o jogo parece) |
| GB-10: outros MBCs (MBC1, 2, 6, 7, HuC1, HuC3, TAMA5) | fora do escopo dos seis jogos; decisão do usuário |
| Capturas de som do DS contra o melonDS | **feito na [segunda revisão](#segunda-revisão-20102026)**: a memória capturada é idêntica bit a bit (60 de 60 sementes em cada uma de 6 famílias) |

## Não verificado

Som ouvido por uma pessoa; qualquer comparação com um aparelho real (a referência é emulador); batalhas e jogos jogados até o fim; salvar e continuar nos jogos que a [matriz](testes-e-verificacao.md#matriz-do-que-foi-verificado) marcava com "—" (**feito em 21/10/2026**, [conformidade-2026-10-21.md](conformidade-2026-10-21.md#salvar-no-jogo-e-continuar-nos-jogos-de-ds));
efeitos de áudio que o roteiro de entradas não exercita (as quatro formas de saída direta do DS, só pelos testes de unidade); o BIOS real do ARM7 do DS (a tabela de volume foi conferida contra o BIOS livre do melonDS, não contra um dump).

## Como reproduzir

```sh
MGBA=<pasta com mgba/ e build/> MELON=<pasta com src/ e build/> docs/analise-referencias-2026-10-18/build.sh   # executores em ./bin
docs/analise-referencias-2026-10-18/run_all.sh 60                                                                 # vídeo e som; compare com resultados-fuzz.txt
make test && make test-roms && make all-games && make capturas DEST=/tmp/cap BASE=docs/referencia
common/scripts/mutation-check.py gb|gbc|gba|nds                                                                   # verificação por mutação
```

Cenas de jogo: `fid/cmp_ds.sh JOGO N PASSO "--press F:BOTÃO..." --win 150 --frames M` (rascunho; o princípio é rodar os dois lados com as mesmas entradas e escolher, para cada quadro nosso, o melhor quadro da referência numa janela de ±W).

## Commits

O `.git` do projeto não tinha commits. Durante as duas revisões o trabalho foi guardado, **uma unidade por commit**, em Conventional Commits, num repositório **sombra** separado e, em 21/10/2026, o histórico foi criado no `.git` do projeto: **15 commits que dividem a base** (raiz, código comum, cada emulador, os jogos e a documentação) e, por cima, os **67 commits das duas revisões** (21 da primeira e 46 da segunda), com as mesmas mensagens, autor e datas. A série também foi exportada como patches para `~/Documents/Code/Pokemon-Native-commits/`. Os da primeira rodada, em ordem:
linha de base; matrizes de BG em identidade (F1); bitmap e afim com matriz e mosaico; sprites do GBA; fundo sem auto-mistura; ganho do som; GBC e depois GB por ciclo de máquina (com as baterias de ROMs de teste do GB); APU do GB e do GBC; DS 2D em 6 bits; DS 3D inteiro; captura de tela no modo VRAM; tile de fundo do GBA só em 64 KB;
tabela de volume do BIOS do DS; captura de som, saída direta, bias e mudo do DS; som do GBA em 9 bits; posição do canal de onda do GBA; salto Thumb para trás sem deslocar valor negativo; byte do FIFO de som sem deslocar valor negativo; mutações novas; e os documentos. `git log` do projeto mostra todos.

**Segunda revisão** (46 commits, do `MSR` com flags e controle ao guia da revisão):
GBA: `MSR` só com flags e controle; leituras sem nada, registradores de E/S, VRAM dos modos de bitmap e estado inicial; descompressão da BIOS em fluxo; custo das instruções, pré-busca e interrupção; DMA; temporizadores; HBlank no ciclo 1008; custo das chamadas da BIOS; estol da VRAM.
GB e GBC: opcode ilegal trava; HDMA e GDMA no tempo da transferência; `EI` e `HALT`. DS: máscaras de leitura da E/S; ID do chip e área de boot; pilhas de matriz; `BOX_TEST` e `VEC_TEST`; latch do `DISPCNT`; linha desenhada no HBlank; som (mixer, partida dos canais, PSG); objetos pré-desenhados e mosaico de OBJ; RCNT,
BIOSPROT e RDLINES_COUNT; bitmap grande e modos 6 e 7; e os testes diferenciais correspondentes (matriz de textura, pilha, variantes de vértice, captura de tela e de som, tempo da linha e efeito raster, temporizadores, paletas estendidas, as impressões digitais das capturas).
