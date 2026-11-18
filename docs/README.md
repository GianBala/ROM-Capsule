# Documentação do ROM Capsule

Esta pasta reúne a documentação completa do projeto: o que ele é, como está organizado, como cada emulador e cada jogo foi feito, os
critérios usados em cada decisão, como compilar, empacotar e testar, e o que ainda não foi verificado. Tudo está em português por enquanto (o README da raiz também existe em inglês, que é o principal). Os relatórios datados de revisões antigas foram apagados: o histórico está no git.

## Por onde começar

| Se você quer... | Leia |
| --- | --- |
| entender o que é o projeto e o que ele cobre | [visao-geral.md](visao-geral.md) |
| compilar, abrir um jogo ou gerar o AppImage | [construcao-e-empacotamento.md](construcao-e-empacotamento.md) |
| usar o launcher (transforma a sua ROM num executável independente por jogo) e saber o que ele grava no disco | [launcher.md](launcher.md) |
| saber como o código está dividido e por quê | [arquitetura.md](arquitetura.md) |
| ver os 20 jogos, com ROM, save, relógio e o que foi verificado em cada um | [jogos.md](jogos.md) |
| saber os critérios usados para criar cada motor, cada jogo e cada recurso | [criterios-de-criacao.md](criterios-de-criacao.md) |
| ver o catálogo de requisitos com identificadores | [requisitos.md](requisitos.md) |
| mexer num emulador | [sistemas/](sistemas/) e [manutencao.md](manutencao.md) |
| entender menu, controles, turbo, perfis, configurações e linha de comando | [frontend-e-configuracoes.md](frontend-e-configuracoes.md) |
| entender o relógio dos jogos | [data-e-hora.md](data-e-hora.md) |
| entender a troca de Pokémon entre duas janelas | [conexao-entre-janelas.md](conexao-entre-janelas.md) |
| rodar ou ampliar os testes | [testes-e-verificacao.md](testes-e-verificacao.md) |
| saber por que as coisas são como são | [decisoes.md](decisoes.md) |
| evitar os erros que já custaram tempo | [licoes-aprendidas.md](licoes-aprendidas.md) |
| saber o que falta | [limitacoes-e-futuro.md](limitacoes-e-futuro.md) |
| ver o que mudou no frontend (toque, tela cheia, vsync, som no turbo, menus) e as medidas | [ajustes-do-frontend.md](ajustes-do-frontend.md) |
| saber por que o turbo não passava de 2x no DS, o que se fez e se salvar com o jogo acelerado é seguro (13/11/2026) | [turbo-2026-11-13.md](turbo-2026-11-13.md) |
| saber por que o DeSmuME do RetroArch rende mais que o nosso DS, o que se mudou no motor e como se provou que a saída é a mesma (13/11/2026) | [desempenho-do-ds-2026-11-13.md](desempenho-do-ds-2026-11-13.md) |
| ver os defeitos reproduzidos nas revisões independentes (backlog de robustez) | [defeitos-conhecidos.md](defeitos-conhecidos.md) |
| retomar o trabalho de conformidade com as referências (metodologia, ambiente, parâmetros, decisões e roteiro para uma quinta revisão) | [guia-revisao-de-conformidade.md](guia-revisao-de-conformidade.md) |
| ligar a temporização do barramento do DS (`POKE_DS_TIMING=1`) e saber o que ela mede | [temporizacao-do-ds.md](temporizacao-do-ds.md) |
| saber o resultado da quinta revisão, no Windows: linha de base refeita, suíte e mutação no Windows, sanitizadores, fuzz de ROM e o que não foi verificado (11/11/2026) | [conformidade-2026-11-11.md](conformidade-2026-11-11.md) |
| ver o estado do motor do Nintendo 3DS (em construção: CPU, kernel e leitor da ROM prontos; sem GPU, som nem janela) | [sistemas/nintendo-3ds.md](sistemas/nintendo-3ds.md) |

## Índice dos documentos

**Visão e estrutura**
- [visao-geral.md](visao-geral.md): propósito, escopo, premissas, aviso legal, linha do tempo e requisitos de ambiente.
- [arquitetura.md](arquitetura.md): camadas, pastas, arquivos, fluxo de um quadro e como o código comum se adapta a cada aparelho.
- [decisoes.md](decisoes.md): registro das decisões, com a alternativa descartada e o motivo.

**Jogos e emuladores**
- [jogos.md](jogos.md): tabela dos 20 jogos e a ficha de cada um (identidade, cartucho, save, relógio, conexão, verificação, lacunas).
- [sistemas/game-boy.md](sistemas/game-boy.md): Red e Blue.
- [sistemas/game-boy-color.md](sistemas/game-boy-color.md): Gold, Silver, Crystal e Yellow.
- [sistemas/game-boy-advance.md](sistemas/game-boy-advance.md): FireRed, LeafGreen, Ruby, Sapphire e Emerald.
- [sistemas/nintendo-ds.md](sistemas/nintendo-ds.md): os nove jogos de DS.
- [temporizacao-do-ds.md](temporizacao-do-ds.md): a opção `POKE_DS_TIMING=1` (tempo do barramento, das caches, do DMA, do SPI, do cartucho e do BIOS do DS): o que modela, o que foi medido contra o melonDS e o que não foi.

**Recursos**
- [frontend-e-configuracoes.md](frontend-e-configuracoes.md): janela, entrada, menu, turbo, volume, perfis, trava do save, arquivo de configurações e linha de comando.
- [data-e-hora.md](data-e-hora.md): relógio virtual e como cada sistema o entrega ao jogo.
- [conexao-entre-janelas.md](conexao-entre-janelas.md): o protocolo, o que cada geração exige e o que foi trocado de verdade.

**Processo**
- [construcao-e-empacotamento.md](construcao-e-empacotamento.md): Makefile, `game.conf`, AppImage, ícones e como adicionar um jogo.
- [testes-e-verificacao.md](testes-e-verificacao.md): níveis de verificação, suítes, mutação, capturas, janelas reais e a matriz do que foi verificado.
- [criterios-de-criacao.md](criterios-de-criacao.md): os critérios para criar um motor, um jogo e um recurso, e para aceitar o resultado.
- [requisitos.md](requisitos.md): catálogo de requisitos (EMU, GBA, NDS, UI, PER, PKG, CLK, LNK, NF) com o valor ou critério de cada um.
- [manutencao.md](manutencao.md): fluxos de trabalho, listas de conferência e convenções.
- [licoes-aprendidas.md](licoes-aprendidas.md): defeitos encontrados, causa, conserto e a lição de cada um.
- [limitacoes-e-futuro.md](limitacoes-e-futuro.md): lacunas assumidas e trabalhos futuros.
- [ajustes-do-frontend.md](ajustes-do-frontend.md): ajustes do frontend comum feitos em 3/11/2026 (toque, tela cheia, vsync, som no turbo, menus), com medidas e limites.
- [turbo-2026-11-13.md](turbo-2026-11-13.md): por que o turbo de 4x não passava do de 2x (teto do motor, indicador e som que mentiam), a medida do que o motor rende, o desenho pulado nos quadros que ninguém vê (GBA e DS) e o salvamento com o jogo acelerado.
- [desempenho-do-ds-2026-11-13.md](desempenho-do-ds-2026-11-13.md): o DeSmuME do RetroArch contra o nosso DS (7,2x contra 4,9x no HeartGold), o que o código dele faz diferente, as mudanças feitas no nosso motor (+24% no HeartGold, +13% no Platinum, +9% no White) e a prova de que a saída não mudou (hash de tela, som e CPU quadro a quadro, provas direcionadas, suítes e mutação).
- [defeitos-conhecidos.md](defeitos-conhecidos.md): os defeitos reproduzidos nas revisões independentes de 18/10/2026, com prioridade e estado.

**Análises independentes (18/10/2026)**
  reproduções próprias em validacao-2026-10-18/.

**Análises das referências (18/10/2026)**
- [analise-melonds-2026-10-18.md](analise-melonds-2026-10-18.md): o teste diferencial contra o melonDS (GPL-3.0 ou posterior) e o aviso de licença que a análise já fazia: copiar ou traduzir o código dele torna o resultado uma obra derivada. É o documento que explica por que o `gpu3d.c` é declarado derivado.
- [analise-mgba-2026-10-18.md](analise-mgba-2026-10-18.md): o mesmo contra o mGBA (MPL-2.0).

**Conformidade com as referências (20/10/2026)**
- [guia-revisao-de-conformidade.md](guia-revisao-de-conformidade.md): o guia das quatro revisões de conformidade: método, ambiente e versões das referências, regras de trabalho do usuário, armadilhas, mapa do que foi coberto, decisões registradas e roteiro para uma quinta revisão.
  (defeitos das próprias referências) e o que **não** foi feito.

**Revisão de fidelidade (18/10/2026)**
- [analise-referencias-2026-10-18/](analise-referencias-2026-10-18/README.md): o teste diferencial (estados aleatórios de vídeo e de som nos dois motores), os executores e os resultados (antes e depois).

Os relatórios descrevem o código como estava no momento da revisão; o que mudou depois está em [defeitos-conhecidos.md](defeitos-conhecidos.md) e em conformidade-2026-10-20.md.

**Dados de referência**
- [referencia/SHA256SUMS](referencia/SHA256SUMS): os 60 hashes das capturas dos 20 jogos (ver [testes-e-verificacao.md](testes-e-verificacao.md#nível-3-capturas-determinísticas)).

## Convenções desta documentação

- **Observado, derivado, não verificado.** Cada afirmação sobre o comportamento dos jogos é de um destes tipos: *verificado* (teste
  automático, ROM de terceiros ou jogo real executado), *derivado do código* (lido, mas não executado) ou *não verificado*. Onde o tipo
  importa, o texto diz qual é. O que nunca foi feito aparece em [limitacoes-e-futuro.md](limitacoes-e-futuro.md).
- **Nomes de jogo.** `<Jogo>` é o nome da pasta sem o prefixo `Pokemon-` (Red, Gold, FireRed, SoulSilver, Black2...). `<sistema>` é `gb`, `gbc`,
  `gba` ou `nds`.
- **Caminhos.** Relativos à raiz do projeto (`~/Documents/Code/ROM-Capsule/`), salvo quando começam com `~/`.
- **Verificação desta documentação.** `make docs-check` confere os links, as âncoras e as colunas das tabelas.
- **Números.** Contagens de testes, linhas e tamanhos foram medidas em 18/10/2026; mudam quando o código muda (os comandos para refazer a
  medida estão em cada documento).
