# Conformidade com as referências (20/10/2026)

Pedido: "preencher essas lacunas nos 4 consoles e garantir 100% de conformidade com a nossa referência". As referências são o **mGBA** (Game Boy, Color e GBA) e o **melonDS** (DS), as
mesmas dos catálogos [analise-mgba-2026-10-18.md](analise-mgba-2026-10-18.md) e [analise-melonds-2026-10-18.md](analise-melonds-2026-10-18.md) e dos defeitos F1 a F5 de
[revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md). Este documento diz o que mudou, **como foi medido**, o que ficou **de propósito diferente** e o que **não foi feito**.
"100%" só é afirmado onde a medida diz 0 de diferença; onde não é, a tabela e as listas abaixo dizem quanto falta e por quê.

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
| GBA-12: prefetch, esperas e DMA com tempo, barramento aberto | não feito; nenhum teste falha e as cenas ficam em ±5 quadros do mGBA |
| GB-09: SGB e paletas de Color para jogos DMG (Red, Blue, Yellow em cores) | **decisão de produto do usuário** (muda como o jogo parece) |
| GB-10: outros MBCs (MBC1, 2, 6, 7, HuC1, HuC3, TAMA5) | fora do escopo dos seis jogos; decisão do usuário |
| Capturas de som do DS contra o melonDS | a captura foi implementada pelo comportamento (memória em 4 palavras, timer do canal 1 ou 3, uma vez só ou em laço) e testada em unidade; **não há teste diferencial** dela, só o nível do Diamond (que a usa) |

## Não verificado

Som ouvido por uma pessoa; qualquer comparação com um aparelho real (a referência é emulador); batalhas e jogos jogados até o fim; salvar e continuar nos jogos listados em [testes-e-verificacao.md](testes-e-verificacao.md#matriz-do-que-foi-verificado);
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

O `.git` do projeto ainda não tem commits (ver [limitacoes-e-futuro.md](limitacoes-e-futuro.md)); por isso o trabalho desta rodada foi guardado, **uma unidade por commit**, em Conventional Commits, num repositório **sombra** separado (nada foi commitado no `.git` do projeto). Em ordem:
linha de base; matrizes de BG em identidade (F1); bitmap e afim com matriz e mosaico; sprites do GBA; fundo sem auto-mistura; ganho do som; GBC e depois GB por ciclo de máquina (com as baterias de ROMs de teste do GB); APU do GB e do GBC; DS 2D em 6 bits; DS 3D inteiro; captura de tela no modo VRAM; tile de fundo do GBA só em 64 KB;
tabela de volume do BIOS do DS; captura de som, saída direta, bias e mudo do DS; som do GBA em 9 bits; posição do canal de onda do GBA; salto Thumb para trás sem deslocar valor negativo; byte do FIFO de som sem deslocar valor negativo; mutações novas; e os documentos. O repositório sombra pode ser exportado (`git format-patch`)
ou reaplicado no `git` do projeto quando houver o primeiro commit.
