# Relatório de revisão de commits — ROM Capsule (371eb58 a 3ead61b)

- **Status:** correções concluídas, menos CNF-001, que espera decisão ([relatorio-mudancas.md](relatorio-mudancas.md))
- **Data:** 2026-12-27
- **Escopo:** `371eb58` até `3ead61b` (21 commits, inclusive os dois)
- **Comparação:** antes = `371eb58^` · depois = `3ead61b` · branch: `main`
- **Fora da revisão:** nada (árvore limpa, sem merges no intervalo)
- **Skill:** revisao-commit. As correções foram feitas sem esperar aprovação do plano, por autorização já dada pelo usuário

## 1. Veredito

**Em `3ead61b`: reprovado.** O que não usa o quadro extra continua igual ou melhor. O quadro extra, porém, saiu com defeitos de imagem, com trancos e com a opção sem valor inicial.

**Depois das correções: aprovado com ressalvas.** Resta um defeito, CNF-001: o jogo fecha se o driver de vídeo for reiniciado ou atualizado com ele aberto.

| Pergunta | Resposta |
| --- | --- |
| Implementa **integralmente** o que foi pedido? | Sim, depois das correções. Antes, o contorno do controle sumia em alguns diálogos (FRT-001), e "Último tamanho usado" não lembrava a tela cheia de quem nunca usou janela (COR-005) |
| Implementa **corretamente**, sem bugs? | Não em `3ead61b`. Hoje, só CNF-001 é conhecido |
| **Sem regressão** em relação ao estado anterior? | Com o quadro extra **desligado**: nenhuma na imagem do aparelho, na memória e nos saves, em 21 combinações de jogo. No Windows, CNF-001 é uma regressão. Com ele **ligado**: a imagem do aparelho é a mesma. **Não verificável em parte:** G-Sync com a janela visível, controle físico e uso prolongado |

| Severidade | Encontrados | Abertos |
| --- | --- | --- |
| Crítica | 0 | 0 |
| Alta | 0 | 0 |
| Média | 8 | 1 |
| Baixa | 4 | 0 |

## 2. Commits revisados

| Commit | Mensagem | Observação |
| --- | --- | --- |
| `371eb58` | feat(frontend): abrir o menu do jogo com o R3 do controle | |
| `086c6e1` | build(launcher): recusar motores mais velhos que o código deles | ver a seção 6 |
| `0efc8b1` | feat(launcher): navegar pelo launcher com o controle | FRT-001 |
| `a5fe4e8` | fix(launcher): desenhar o contorno do foco como uma linha só | |
| `04dfb4a` | fix(launcher): abrir o jogo na frente dos outros programas | |
| `301fb5f` | feat(frontend): escolher o tamanho em que a janela abre | COR-005 |
| `6dae98c` | feat(launcher): escolher o tamanho da janela de cada jogo | |
| `37b750c` | fix(som): tirar o chiado de fundo do GB, GBC, GBA e DS | custo de processador na seção 5 |
| `8a14b45` | fix(frontend): mostrar um quadro por atualização do monitor | |
| `5675a23` | feat(frontend): acompanhar o jogo com G-Sync e FreeSync | CNF-001 |
| `8df54fd` | feat(frontend): usar o G-Sync também em janela | |
| `da523a2` | docs: anotar o G-Sync e o FreeSync no Linux como trabalho futuro | |
| `b3a9f5c` | fix(3ds): tirar os traços dos balões e botões em alta resolução | |
| `ff6266c` | fix(launcher): alcançar com o controle todas as seções do painel | |
| `37451ae` | feat(nds): protótipo do quadro extra entre duas cenas 3D | COR-003 |
| `5333e92` | feat(nds): concluir o quadro extra e tirar os trancos | PRF-001 |
| `d61427f` | feat(gb,gbc): levar o quadro extra ao Game Boy e ao Color | COR-001, COR-002 |
| `a8a1d50` | fix(launcher): explicar o nome em maiúsculas de quem veio da geração 4 | |
| `3820d50` | fix(frontend): tirar o chiado ao mexer no volume pelo menu | |
| `76e84d1` | feat(3ds): levar o quadro extra aos oito jogos do 3DS | COR-004, PRF-001 |
| `3ead61b` | fix(gb,gbc): não partir o personagem no quadro extra | |

Resultado somado: 105 arquivos, +5.030/−492. Mensagens dentro do padrão; nenhuma asserção enfraquecida. O teste de saturação do som do DS teve o limite trocado de 2.000 para 8.000, e o motivo se sustenta: o filtro novo do som muda a amplitude medida.

## 3. O que foi pedido e se foi entregue

**Fonte do pedido:** a conversa e as mensagens dos commits.

| # | Requisito | Verificação | Status |
| --- | --- | --- | --- |
| R1 | R3 abre e fecha o menu do jogo | testes de entrada dos cinco motores | Atendido |
| R2 | Todo item clicável do launcher alcançável pelo controle, menos o explorador de arquivos e a busca | teste da interface, que percorre as telas | Atendido depois de FRT-001 |
| R3 | O jogo abre na frente dos outros programas | lido; não repetido nesta revisão | Atendido, falta a confirmação do usuário |
| R4 | Tamanho da janela por jogo, com "Último tamanho usado" | `frontend_test` | Atendido depois de COR-005 |
| R5 | Sem o chiado de fundo no GB, GBC, GBA e DS | medido em `371eb58^` e `3ead61b` | Atendido |
| R6 | Um quadro por atualização do monitor, também no turbo | `frontend_test` | Atendido |
| R7 | G-Sync e FreeSync em tela cheia e em janela | ritmo medido; o uso real foi provado em 26/12 | Atendido, com CNF-001 aberto |
| R8 | Sem os traços nos balões e botões do 3DS | comparação de imagens: só este commit muda a alta resolução | Atendido |
| R9 | Quadro extra opcional, desligado por padrão, só na imagem da janela | varredura da seção 5 | Atendido depois das correções |

## 4. Apontamentos

### COR-001 — Freada da câmera na geração 1 (Média, corrigido)
- **Origem:** introduzido em `d61427f`.
- **Impacto:** Red, Blue e Yellow andam 16 pixels e param um quadro. Com o quadro extra isso virava uma freada, cerca de 3,5 vezes por segundo.
- **Evidência:** Red, a 144 Hz: 33 paradas acima de 25 ms em 674 pixels andados. Depois, nenhuma em 674.
- **Correção:** `11687db`. A imagem do fim de cada passo pode sair até um quadro mais tarde.

### COR-002 — Imagens do meio erradas no GB e no GBC (Média, corrigido)
- **Origem:** introduzido em `d61427f`.
- **Impacto:** ícones do grupo espremidos na geração 2; trocas de pose do Ho-Oh rasgadas; estrelas da abertura da geração 1 saindo umas das outras. A tela apagada podia guardar uma imagem velha (visto só no teste, nunca em jogo).
- **Evidência:** jogadas aleatórias nos seis jogos, com e sem a opção. Os quatro testes novos falham no código antigo.
- **Correção:** `c1dca5b`.

### COR-003 — A opção não tinha valor inicial (Média, corrigido)
- **Origem:** introduzido em `37451ae`.
- **Impacto:** com um arquivo de configurações de antes da opção, o jogo podia abrir com o quadro extra ligado, conforme o que havia na memória. "Restaurar padrões" não o desligava.
- **Evidência:** `frontend_test` do GB: 2 falhas sem a correção, 0 com ela.
- **Correção:** `9aa8a5e`.

### COR-004 — Queda do quadro extra no 3DS em desenho sem índices (Média, corrigido)
- **Origem:** introduzido em `76e84d1`.
- **Impacto:** o programa fecharia num desenho feito sem lista de índices. Não foi visto em nenhum dos oito jogos.
- **Evidência:** `engine_test` com código de saída 139 antes e 0 depois.
- **Correção:** `988303c`.

### PRF-001 — Trancos do quadro extra em cenas pesadas (Média, corrigido)
- **Origem:** introduzido em `5333e92` (DS) e `76e84d1` (3DS).
- **Impacto:** o quadro que demorava saía atrasado e o rápido não. No 3DS, a imagem pronta esperava a fatia seguinte.
- **Evidência:** com durações forçadas, os intervalos iam de 14,7 a 18,8 ms no DS e de 15,0 a 18,4 ms no 3DS. Depois: 16,6 a 16,9 ms e 16,4 a 17,1 ms.
- **Correção:** `5f32142` e `b539aa4`.

### FRT-001 — O contorno do controle sumia em alguns diálogos (Média, corrigido)
- **Origem:** introduzido em `0efc8b1`.
- **Impacto:** depois de "Transferir agora" e no Sobre, não se via o que estava selecionado.
- **Correção:** `3091472`.

### CNF-001 — O jogo fecha se o driver de vídeo reiniciar (Média, aberto)
- **Origem:** introduzido em `5675a23`, que passou a usar o Direct3D 11.
- **Impacto:** atualizar o driver, ou uma falha da placa que o reinicie, fecha o jogo. O que não foi salvo no jogo se perde.
- **Evidência:** reproduzido com um programa à parte. Há dois erros: a SDL 2.30.11 libera a mesma memória duas vezes (`SDL_render_d3d11.c:267`, código C0000374), e os nossos três laços não tratam `SDL_RENDER_DEVICE_RESET` (C0000005).
- **Mitigação:** compilar a nossa própria SDL com o erro corrigido e recriar as texturas. Hoje a SDL do Windows vem pronta.
- **Esforço:** M. **Espera decisão do usuário.**

### COR-005 — "Último tamanho usado" esquecia a tela cheia (Baixa, corrigido)
- **Origem:** introduzido em `301fb5f`.
- **Impacto:** quem sempre jogou em tela cheia, sem nunca usar janela, abria em janela.
- **Correção:** `6f105db`.

### COR-006 — `--extra` aceito onde não fazia nada (Baixa, corrigido)
- **Origem:** introduzido com o quadro extra.
- **Impacto:** só de quem testa pela linha de comando: a medição parecia valer e não valia.
- **Correção:** `af8e0d9`.

### TST-001 — O quadro extra não tinha defeitos plantados (Média, corrigido)
- **Origem:** introduzido entre `37451ae` e `3ead61b`.
- **Impacto:** cerca de 50 dos defeitos plantados agora passavam pelos testes que havia. Nove mutações antigas eram recusadas porque o texto do código mudou.
- **Correção:** `d1a43d0`: 163 mutações novas, todas pegas, e as nove voltaram a valer.

### TST-002 — Um teste do som lia além do próprio buffer (Baixa, corrigido)
- **Origem:** introduzido em `8a14b45`.
- **Impacto:** só do teste. O AddressSanitizer parava ali, e o resto do `frontend_test` deixava de rodar nesse modo em GB, GBC, GBA e DS.
- **Correção:** `3ae3596`.

### DOC-001 — Requisitos e números desatualizados (Baixa, corrigido)
- **Origem:** introduzido ao longo do intervalo.
- **Correção:** `ad6742c` e `74d3e11`.

## 5. Antes × depois

| Medida | `371eb58^` | `3ead61b` |
| --- | --- | --- |
| Imagem do aparelho, memória e save, quadro extra desligado, 21 combinações | referência | idênticos |
| Alta resolução do 3DS | referência | muda só por `b3a9f5c`, como pedido |
| Ruído de fundo, Crystal | −12,5 dB | −66,4 dB |
| Ruído de fundo, Silver | −8,4 dB | −66,1 dB |
| Ruído de fundo, FireRed | −24,4 dB | −64,7 dB |
| Ruído de fundo, Emerald | −21,5 dB | −66,0 dB |
| Processador por quadro, GBC | referência | cerca de 35% a mais (0,6 ms) |
| Processador por quadro, Red e FireRed | referência | cerca de 10% e 5% a mais |
| Processador por quadro, DS e 3DS | referência | igual |

O custo a mais vem do som sem chiado. Em velocidade normal não se nota; só baixa a velocidade máxima do turbo.

**Varredura do quadro extra, já com as correções de imagem:**

| Console | O que foi exercitado | Resultado |
| --- | --- | --- |
| GB e GBC | seis jogos, várias jogadas aleatórias cada | quatro defeitos, corrigidos (COR-002) |
| DS | nove jogos andando, em menus e na abertura; batalha no White 2 | nenhum defeito; imagem do aparelho idêntica com e sem a opção |
| 3DS | oito jogos andando e em menus; entrada de batalha no Ultra Sun | nenhum defeito visto |

**Intervalo entre imagens com a opção ligada, depois das correções** (144 Hz, área de trabalho oculta):

| Jogo | Menor e maior intervalo |
| --- | --- |
| Red | 16,6 a 17,9 ms |
| Crystal | 16,6 a 16,9 ms |
| HeartGold | 16,6 a 16,9 ms |
| Black 2 | 16,5 a 16,9 ms |
| X | 16,5 a 17,0 ms |
| Ultra Sun | 16,5 a 16,9 ms |

## 6. Observações fora do escopo

- **Corrigidas, embora anteriores ao intervalo:** o launcher maximizado voltava ao tamanho normal quando o jogo fechava (`9874fa9`), e quatro textos só saíam em português (`6ee5712`).
- **Não corrigidas:**
  - `pack-stubs.py --confere` não tem teste e só olha as pastas `src`. Mudar `VERSION`, `Makefile` ou `game.conf` não acusa motores velhos.
  - A mensagem de launcher corrompido só existe em português.
  - GBA: dois timers que estouram no mesmo passo podem sair da ordem (deduzido da leitura, não visto em jogo).

## 7. Verificação final

Executado em 27/12/2026, sobre o código já corrigido (`d1a43d0`; `3ae3596` só muda um teste):

| Verificação | Resultado |
| --- | --- |
| Suíte dos cinco motores no Windows e no Linux | 0 falhas |
| AddressSanitizer e UBSan, motor do 3DS | 15.026 verificações, 0 falhas |
| ThreadSanitizer, motor do 3DS | 15.025 verificações, 0 falhas |
| AddressSanitizer e UBSan, `engine_test` de GB, GBC, GBA e DS | nenhum relatório |
| AddressSanitizer e UBSan, `frontend_test` e `input_test` dos cinco | nenhum relatório, depois de TST-002 |
| Mutações novas e consertadas | todas pegas; 3.268 aceitas no total |
| Launcher: núcleo, Pokémon e motores embutidos | 7.840, 21.863 e 414 verificações, 0 falhas |
| Launcher: interface | 857 verificações, 0 falhas |

- **Verificações que dependem do tempo:** com a máquina cheia e o sanitizador ligado, duas falharam uma vez cada. No GBA, 120 quadros levaram 1,84 s, com limite de 1,85 s, e a repetição passou. No GB, foi a espera de 20 ms; sozinha, passou em 4 de 4.
- **Vazamentos de memória:** procurados no `engine_test` dos cinco motores, nenhum. Não foram procurados no `frontend_test` nem no `input_test`.

## 8. O que não foi verificado

- G-Sync com a janela visível e o quadro extra ligado: o ritmo foi medido em área de trabalho oculta.
- Monitor fixo em 60 Hz: pela conta, a freada da geração 1 continua, porque há 16 imagens para 17 atualizações.
- Três engasgos de 92 a 179 ms, uma única vez, no Crystal. Não se repetiram e a causa não foi achada; havia outras medições rodando.
- Bicicleta na geração 1.
- Controle físico, som ouvido por uma pessoa e uso prolongado.
- `hires_gl.c` e o laço da janela do 3DS não são alcançados pelos testes nem pelas mutações.
- As mutações antigas que continuam aceitas não foram rodadas de novo.
- AppImage: não regenerada.
