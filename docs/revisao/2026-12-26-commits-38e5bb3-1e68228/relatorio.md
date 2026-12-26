# Relatório de revisão de commits — ROM Capsule (38e5bb3 a 1e68228)

- **Status:** Aprovado em 2026-12-26; correções concluídas (relatorio-mudancas.md)
- **Data:** 2026-12-26
- **Escopo:** `38e5bb3` até `1e68228` (121 commits, inclusive os dois)
- **Comparação:** antes = `38e5bb3^` · depois = `1e68228` · branch: `main`
- **Fora da revisão:** nada (árvore limpa, sem merges no intervalo)
- **Skill:** revisao-commit

## 1. Veredito

**Reprovado, por um defeito** — O que já funcionava nos jogos continua igual em tudo o que foi comparado, e o que foi pedido está implementado. Mas a transferência que **sai de um jogo de 3DS** deixa um ovo falso na vaga de onde o Pokémon saiu (COR-001, Alta). Além disso, um teste de memória do 3DS que terminava limpo agora para no meio, por erro do próprio teste (TST-001). O defeito tem causa provada e correção pequena; corrigidos COR-001 e os dois itens de teste, o veredito passa a "Aprovado com ressalvas".

| Pergunta | Resposta |
| --- | --- |
| Implementa **integralmente** o que foi pedido? | Parcialmente: R9 (a vaga de origem no 3DS não fica vazia para o jogo) |
| Implementa **corretamente**, sem bugs? | Não (COR-001; CNF-001 e DAD-001 são casos raros) |
| **Sem regressão** em relação ao estado anterior? | Nos jogos, nenhuma encontrada: executado sem e com a alta resolução, em 12 jogos com ela e 23 sem ela. Nas ferramentas, uma: TST-001. **Não verificável em parte:** som ouvido, janela arrastada com o mouse e uso prolongado, que dependem do roteiro manual |

| Severidade | Quantidade |
| --- | --- |
| Crítica | 0 |
| Alta | 1 |
| Média | 2 |
| Baixa | 4 |

**Principais pontos**

1. `COR-001` — Transferir a partir de um jogo de 3DS deixa um "Egg" falso na caixa de origem — aparece em toda transferência da geração 6 para a 7 e entre jogos de 3DS da mesma geração.
2. `TST-001` — A verificação de memória do 3DS para no primeiro caso da lista de amigos — o resto da suíte deixa de rodar nesse modo.
3. `TST-002` — O teste da transferência confere a vaga de origem com a mesma função que tem a suposição errada — por isso COR-001 passou.

## 2. Commits revisados

| Commit | Autor · data | Mensagem | Arquivos | +/− | Observação |
| --- | --- | --- | --- | --- | --- |
| `38e5bb3` | GianBala · 2026-12-23 | build(3ds): aceitar flags de compilador por console e vigiar os .inc | 2 | +7/−3 |  |
| `54e8936` | GianBala · 2026-12-23 | perf(3ds): executar o ARM11 por páginas já decodificadas | 5 | +529/−129 |  |
| `625e6b0` | GianBala · 2026-12-23 | fix(3ds): usar a memória linear que a versão do kernel do jogo pede | 2 | +19/−6 |  |
| `5f6548d` | GianBala · 2026-12-23 | feat(3ds): completar a GPU e rasterizar em faixas com SSE2 e AVX2 | 10 | +2110/−1058 |  |
| `46a25f8` | GianBala · 2026-12-23 | fix(3ds): respeitar a ordem de entrada e de saída no DisplayTransfer | 1 | +29/−8 |  |
| `bfcbf16` | GianBala · 2026-12-23 | feat(3ds): decodificar AAC e completar a mistura do DSP | 4 | +1007/−184 |  |
| `83f70af` | GianBala · 2026-12-23 | fix(3ds): corrigir as respostas do APT, da pasta de save e da fonte | 1 | +36/−26 |  |
| `7878aee` | GianBala · 2026-12-23 | fix(3ds): desfazer a ligação dos módulos CRO ao descarregar | 1 | +49/−6 |  |
| `07c684d` | GianBala · 2026-12-23 | feat(3ds): controlar o jogo sem janela passo a passo (PN_REMOTO) | 1 | +83/−1 |  |
| `848d41e` | GianBala · 2026-12-23 | test(3ds): ampliar os testes do motor, as mutações e as capturas | 7 | +2290/−539 |  |
| `6eb2e3f` | GianBala · 2026-12-23 | fix(frontend): ajustar o menu e a AppImage aos jogos sem conexão | 2 | +6/−2 |  |
| `cdac583` | GianBala · 2026-12-23 | feat(launcher): criar os executáveis dos 8 jogos de Nintendo 3DS | 17 | +139/−53 |  |
| `2b94452` | GianBala · 2026-12-23 | docs(3ds): registrar o estado dos 8 jogos e o que falta verificar | 11 | +1048/−774 |  |
| `5c6604b` | GianBala · 2026-12-23 | feat(frontend): manter o jogo rodando com a janela arrastada | 16 | +360/−15 |  |
| `cf55af8` | GianBala · 2026-12-23 | fix(frontend): evitar falhas de som ao redimensionar a janela | 9 | +83/−1 |  |
| `fb21c19` | GianBala · 2026-12-23 | fix(frontend): fazer a janela acompanhar o mouse ao arrastar | 14 | +212/−53 |  |
| `d449227` | GianBala · 2026-12-23 | feat(launcher): verificar o jogo no Windows logo após a criação | 6 | +230/−33 |  |
| `1547297` | GianBala · 2026-12-23 | fix(frontend): evitar som pipocado no turbo | 7 | +139/−24 |  |
| `7e401af` | GianBala · 2026-12-23 | fix(3ds): usar a hora local do computador no relógio do jogo | 6 | +129/−17 |  |
| `a05c47a` | GianBala · 2026-12-23 | feat(3ds): desenhar em alta resolução e completar o menu do jogo | 27 | +1516/−57 |  |
| `e853027` | GianBala · 2026-12-23 | fix(frontend): esquecer os controles ao fechá-los | 1 | +1/−1 |  |
| `5496a55` | GianBala · 2026-12-23 | feat(nds): desenhar o 3D em alta resolução | 25 | +1873/−24 |  |
| `f3de3c5` | GianBala · 2026-12-24 | fix(3ds): seguir o aparelho em recursos raros da GPU | 5 | +313/−69 |  |
| `b6f7264` | GianBala · 2026-12-24 | fix(nds): ajustar a resolução automática ao tempo do quadro | 8 | +133/−24 |  |
| `7c3e05d` | GianBala · 2026-12-24 | perf(3ds): compilar um programa de vídeo por configuração | 4 | +216/−76 |  |
| `08c4235` | GianBala · 2026-12-24 | docs: registrar a busca de defeitos e o desempenho da alta resolução | 6 | +42/−11 |  |
| `880172c` | GianBala · 2026-12-24 | fix(frontend): continuar o som quando um quadro atrasa | 12 | +515/−89 |  |
| `b89963a` | GianBala · 2026-12-24 | fix(3ds): manter o jogo andando enquanto a cena nova compila | 1 | +5/−4 |  |
| `c1b973f` | GianBala · 2026-12-24 | perf(3ds): encurtar os quadros de carregamento | 6 | +241/−16 |  |
| `c3b7ba7` | GianBala · 2026-12-24 | perf(nds): simplificar a leitura de E/S e a busca de eventos | 3 | +32/−14 |  |
| `1598d44` | GianBala · 2026-12-24 | docs: registrar o som sem estalos e as medidas de desempenho | 6 | +27/−8 |  |
| `be4fb47` | GianBala · 2026-12-24 | fix(3ds): mostrar no turbo a velocidade que o jogo tem | 2 | +3/−3 |  |
| `ece7263` | GianBala · 2026-12-24 | test(frontend): medir a reserva de som pela média de um segundo | 1 | +3/−1 |  |
| `a47a88f` | GianBala · 2026-12-24 | fix(3ds): trocar a resolução da janela sem parar o jogo | 7 | +71/−20 |  |
| `60751b0` | GianBala · 2026-12-24 | perf(3ds): manter 8 vértices juntos nos desvios do shader | 3 | +101/−37 |  |
| `7298eac` | GianBala · 2026-12-24 | perf(3ds): remover sobras de depuração do caminho do desenho | 2 | +0/−2 |  |
| `3e1b46f` | GianBala · 2026-12-24 | perf(3ds): dar tratadores próprios às instruções da VFP | 6 | +170/−57 |  |
| `1ef699e` | GianBala · 2026-12-24 | perf(nds): compor as camadas 2D com menos contas por pixel | 2 | +37/−31 |  |
| `182c31b` | GianBala · 2026-12-24 | perf(nds): compilar o interpretador para cada processador | 5 | +755/−473 |  |
| `06f2dd7` | GianBala · 2026-12-24 | docs: registrar a revisão de desempenho do DS e do 3DS | 3 | +19/−1 |  |
| `a9feccd` | GianBala · 2026-12-24 | fix(3ds): não parar o jogo quando a placa atrasa numa cena nova | 4 | +53/−8 |  |
| `1eb119d` | GianBala · 2026-12-24 | docs: registrar a correção da parada do 3DS em cena nova | 2 | +10/−2 |  |
| `0d967cc` | GianBala · 2026-12-24 | feat(launcher): converter e transferir Pokémon do DS para o 3DS | 19 | +2255/−3 |  |
| `13acf7e` | GianBala · 2026-12-24 | feat(launcher): criar a aba Transferir | 15 | +1469/−31 |  |
| `df38a14` | GianBala · 2026-12-24 | docs: registrar a transferência do DS para o 3DS e as suas provas | 2 | +343/−4 |  |
| `f139e92` | GianBala · 2026-12-24 | fix(3ds): informar o país do aparelho na ordem certa | 3 | +4/−3 |  |
| `75cfa84` | GianBala · 2026-12-24 | feat(launcher): transferir das gerações 3 para 4 e 4 para 5 | 20 | +1479/−271 |  |
| `7ed0386` | GianBala · 2026-12-24 | docs: registrar as transferências das gerações 3 e 4 e as suas provas | 2 | +44/−10 |  |
| `d497bc4` | GianBala · 2026-12-24 | feat(launcher): transferir entre as gerações 1 e 2 | 21 | +883/−84 |  |
| `a0079c8` | GianBala · 2026-12-24 | docs: registrar a transferência entre as gerações 1 e 2 e as suas provas | 2 | +33/−6 |  |
| `86f14f1` | GianBala · 2026-12-24 | feat(launcher): transferir das gerações 1 e 2 para a 7 | 10 | +209/−22 |  |
| `c65c7d1` | GianBala · 2026-12-24 | docs: registrar a transferência das gerações 1 e 2 para a 7 e as suas provas | 2 | +36/−3 | assunto com 76 caracteres (CMT-001) |
| `e07bd98` | GianBala · 2026-12-24 | fix(launcher): mostrar os desenhos do Silver depois do Gold | 1 | +1/−1 |  |
| `27c4e97` | GianBala · 2026-12-24 | feat(launcher): ler da ROM o desenho de frente de cada Pokémon | 8 | +1080/−13 |  |
| `4d3caf6` | GianBala · 2026-12-24 | feat(launcher): mostrar o desenho de frente na aba Transferir | 11 | +245/−37 |  |
| `0b97f67` | GianBala · 2026-12-24 | fix(launcher): não dividir a hora local entre threads | 1 | +11/−5 |  |
| `090a199` | GianBala · 2026-12-24 | feat(launcher): refazer do modelo os desenhos cortados da geração 7 | 5 | +294/−38 |  |
| `5e1085e` | GianBala · 2026-12-24 | docs: registrar de onde vem a imagem de frente de cada Pokémon | 2 | +36/−2 |  |
| `2b9178c` | GianBala · 2026-12-24 | fix(launcher): esconder as peças que o modelo só usa nos golpes | 1 | +34/−6 |  |
| `1de7f3f` | GianBala · 2026-12-24 | fix(launcher): iluminar e ordenar o modelo 3D como o jogo | 1 | +15/−17 |  |
| `360a5b2` | GianBala · 2026-12-24 | docs: registrar as peças escondidas, a ordem e a luz dos modelos | 1 | +4/−0 |  |
| `42a540f` | GianBala · 2026-12-24 | feat(launcher): mostrar stats e golpes no cartão da transferência | 14 | +211/−56 |  |
| `b995cc4` | GianBala · 2026-12-24 | docs: registrar a conta dos stats e a origem dos nomes dos golpes | 2 | +21/−1 |  |
| `6d0b344` | GianBala · 2026-12-25 | feat(launcher): ler tipos, IVs, EVs e ícones de item das ROMs | 13 | +265/−46 |  |
| `b1c0298` | GianBala · 2026-12-25 | fix(launcher): manter a lista de jogos dentro da janela | 1 | +12/−6 |  |
| `74cf362` | GianBala · 2026-12-25 | feat(launcher): detalhar o cartão e o quadro da transferência | 12 | +506/−103 |  |
| `abce81b` | GianBala · 2026-12-25 | docs: registrar tipos, ícones de item e o cartão novo | 2 | +23/−3 |  |
| `b7e2543` | GianBala · 2026-12-25 | fix(launcher): desenhar inteiro o símbolo do tipo elétrico | 1 | +5/−1 |  |
| `ac919d2` | GianBala · 2026-12-25 | feat(launcher): ler a Poké Ball e o lugar da captura | 8 | +221/−21 |  |
| `cb0f04e` | GianBala · 2026-12-25 | feat(launcher): mostrar a bola e o lugar da captura no cartão | 4 | +78/−23 |  |
| `fb25e57` | GianBala · 2026-12-25 | docs: registrar a Poké Ball e o lugar da captura | 2 | +18/−2 |  |
| `5ff099d` | GianBala · 2026-12-25 | feat(launcher): pôr o ícone da Poké Ball ao lado do nome | 2 | +8/−2 |  |
| `258e173` | GianBala · 2026-12-25 | feat(launcher): dizer de que Pokémon é cada ovo | 5 | +12/−5 |  |
| `8591098` | GianBala · 2026-12-25 | feat(launcher): mostrar a espécie do ovo com um ícone pequeno | 6 | +49/−11 |  |
| `99b731b` | GianBala · 2026-12-25 | feat(launcher): escolher um por clique e vários com Ctrl | 5 | +45/−14 |  |
| `b77711f` | GianBala · 2026-12-25 | feat(launcher): mostrar no cartão o que o ovo já guarda | 9 | +63/−25 |  |
| `50bb91f` | GianBala · 2026-12-25 | feat(launcher): transferir da geração 6 para a 7 e entre jogos da mesma | 16 | +426/−71 | introduz COR-001 |
| `31197ef` | GianBala · 2026-12-25 | docs(launcher): descrever a geração 6 para 7 e a mesma geração | 2 | +49/−3 |  |
| `fc524eb` | GianBala · 2026-12-25 | fix(launcher): gravar a transferência em cópias dos saves da tela | 4 | +30/−5 |  |
| `4bda6c4` | GianBala · 2026-12-25 | feat(3ds): conectar janelas pela rede local do console | 18 | +1635/−42 |  |
| `6c179fd` | GianBala · 2026-12-25 | feat(3ds): jogar em grupo pelo launcher e prender o toque | 13 | +136/−58 |  |
| `693bb1b` | GianBala · 2026-12-25 | fix(3ds): impedir que as janelas esperem umas às outras em círculo | 5 | +43/−34 |  |
| `4186860` | GianBala · 2026-12-25 | fix(3ds): abrir o aviso de erro do console quando a conexão cai | 10 | +309/−6 |  |
| `e27f5ad` | GianBala · 2026-12-25 | feat(3ds): conectar duas janelas pelo infravermelho | 7 | +477/−6 |  |
| `116e069` | GianBala · 2026-12-25 | feat(3ds): trocar mensagens do StreetPass entre janelas | 9 | +636/−6 |  |
| `7297587` | GianBala · 2026-12-25 | feat(3ds): dar uma imagem à câmera para ler QR Codes | 12 | +1042/−6 |  |
| `8b5ee54` | GianBala · 2026-12-25 | feat(3ds): enquadrar sozinho o QR Code mostrado à câmera | 4 | +200/−16 |  |
| `46b712f` | GianBala · 2026-12-25 | feat(3ds): criar a lista de amigos e exportar as fotos do jogo | 10 | +453/−23 | introduz TST-001 |
| `c5a0e0c` | GianBala · 2026-12-25 | fix(3ds): recontar a caixa de entrada do StreetPass | 2 | +28/−23 |  |
| `880bebb` | GianBala · 2026-12-25 | fix(3ds): recusar a ligação à internet em vez de travar o jogo | 5 | +73/−4 |  |
| `9cb2055` | GianBala · 2026-12-25 | feat(3ds): servir a internet dos jogos entre as janelas | 27 | +2995/−21 |  |
| `7b2241b` | GianBala · 2026-12-25 | feat(3ds): levar a praça da 7ª geração à internet local | 4 | +180/−35 |  |
| `b58d3a7` | GianBala · 2026-12-25 | feat(3ds): levar o GTS da 7ª geração ao servidor local | 3 | +78/−15 |  |
| `0875631` | GianBala · 2026-12-25 | feat(3ds): levar o Battle Spot da 7ª geração ao servidor local | 3 | +84/−37 |  |
| `85208ba` | GianBala · 2026-12-25 | fix(3ds): usar a regra do Battle Royal no Battle Spot da 7ª geração | 1 | +17/−13 |  |
| `df74d65` | GianBala · 2026-12-25 | feat(3ds): levar os convites da praça da 7ª geração à internet local | 2 | +61/−17 |  |
| `11bc166` | GianBala · 2026-12-25 | fix(3ds): avisar também a 6ª geração quando um amigo chega, muda ou sai | 2 | +10/−9 |  |
| `1c09d5c` | GianBala · 2026-12-25 | feat(3ds): juntar X e Y com Omega Ruby e Alpha Sapphire pela internet | 7 | +238/−2 |  |
| `b876be4` | GianBala · 2026-12-25 | fix(3ds): aceitar no GTS a troca de quem também tem um depósito | 2 | +11/−2 |  |
| `505e9a5` | GianBala · 2026-12-25 | fix(3ds): responder que não há presentes no Mystery Gift | 2 | +63/−7 |  |
| `856a383` | GianBala · 2026-12-25 | fix(3ds): religar o jogo quando ele pede para ser reaberto | 4 | +18/−5 |  |
| `1f4cced` | GianBala · 2026-12-25 | feat(3ds): entregar o "Nice!" e o O-Power dados pela internet | 2 | +90/−15 |  |
| `d386f30` | GianBala · 2026-12-25 | feat(3ds): publicar e buscar vídeos de batalha pelo Vs. Recorder | 10 | +737/−71 |  |
| `6e105d6` | GianBala · 2026-12-25 | fix(3ds): dar limite de tempo às batalhas livres do Battle Spot | 2 | +13/−7 |  |
| `f360210` | GianBala · 2026-12-25 | fix(3ds): fazer um toque valer uma letra nos teclados da geração 7 | 2 | +14/−5 |  |
| `81dfade` | GianBala · 2026-12-25 | fix(3ds): usar as regras certas na batalha livre do Battle Spot | 2 | +49/−21 |  |
| `5ae8248` | GianBala · 2026-12-25 | docs(3ds): documentar a conexão entre janelas e o roteiro manual | 10 | +151/−13 |  |
| `7d0f4dc` | GianBala · 2026-12-26 | fix(3ds): liberar as missões da Festival Plaza pela internet | 2 | +8/−6 |  |
| `e63b04a` | GianBala · 2026-12-26 | docs(3ds): registrar as mecânicas provadas e o fim do levantamento | 4 | +43/−7 |  |
| `a48947b` | GianBala · 2026-12-26 | fix(frontend): compilar de novo para Game Boy, Color e GBA | 2 | +4/−0 | corrige build quebrada no meio do intervalo (CMT-001) |
| `149cdcd` | GianBala · 2026-12-26 | test(3ds): cobrir as lacunas da conexão e plantar 72 defeitos | 4 | +208/−1 |  |
| `db7e99f` | GianBala · 2026-12-26 | docs(3ds): registrar os testes da conexão e quem cuida dela | 2 | +7/−2 |  |
| `b548001` | GianBala · 2026-12-26 | test(frontend): medir as esperas pelo mesmo relógio do ritmo | 1 | +3/−2 |  |
| `4e77cf5` | GianBala · 2026-12-26 | docs(3ds): registrar a Battle Agency jogada e o depósito retirado do GTS | 1 | +3/−3 |  |
| `fe818a1` | GianBala · 2026-12-26 | docs(3ds): atualizar o passo da Battle Agency no roteiro manual | 1 | +1/−1 |  |
| `3ed8096` | GianBala · 2026-12-26 | test(3ds): atualizar sete mutações do services.c | 1 | +7/−7 |  |
| `7462b5c` | GianBala · 2026-12-26 | docs(3ds): atualizar o resultado das mutações | 1 | +2/−2 |  |
| `84c8c4b` | GianBala · 2026-12-26 | feat(launcher): mostrar "Treinador original" no cartão da aba Transferir | 3 | +3/−3 |  |
| `4cda21c` | GianBala · 2026-12-26 | feat(launcher): transferir da geração 2 para a 3 e devolver o item na 2 → 7 | 18 | +279/−34 | assunto com 75 caracteres (CMT-001) |
| `9b11515` | GianBala · 2026-12-26 | feat(3ds): levar as notícias do BuzzNav de uma janela à outra pela internet | 4 | +88/−21 | assunto com 75 caracteres (CMT-001) |
| `1e68228` | GianBala · 2026-12-26 | docs(3ds): registrar as partidas que faltavam e a conexão no Linux | 4 | +9/−2 |  |

Resultado somado (`BASE → FIM`): 205 arquivos, +33.884/−3.744.

- **Lido com atenção total:** `Makefile`; mudanças de `common/src`; `launcher/core/{pkmsave,transfer,pkmconv,pkmgb,pkmold,pkmsign}.c`; `launcher/ui/{transfer,view_transfer}.cpp`; os serviços de rede do 3DS (`uds`, `air`, `soc`, `nex`, `nexgame`, `gts`, `nexp2p`, `ir`, `frd`, `cecd`, `http`, `boss`, `ac`, `applet`, `cam`); as diferenças de `services.c`, `ro.c`, `mem.c`, `fs_save.c`, `kernel.c`, `sys.c` e o `main.c` do 3DS; `mem.c`, `sys.c`, `ppu.c` e `main.c` do DS.
- **Lido por amostragem:** `dsp.c`, `picture.c`, `hires.c` e `cpu_core.inc` do DS.
- **Não relido nesta revisão, só exercitado por testes, capturas e comparação de imagens:** no 3DS, `gpu.c`, `pica*`, `hires_gl.c`, `aac.c`, `arm11*`, `vfp*`, `digest.c`, `video.c`; no DS, `hires_rast*`, `gpu3d.c`; no launcher, `fronts.cpp`, `types.cpp`, as mudanças de `app.cpp`/`view.cpp`, `pkmrom.c`, `pkmview.c`, `pkmfront.c`, `pkmmodel.c`, `appimage.sh`.

## 3. O que foi pedido e se foi entregue

**Fonte do pedido:** a conversa e as mensagens dos commits. "Hoje" é o que foi executado nesta revisão; "26/12" é o que foi executado mais cedo no mesmo dia, durante o desenvolvimento, e não foi repetido.

| # | Requisito | Onde foi implementado | Teste que cobre | Verificação | Status |
| --- | --- | --- | --- | --- | --- |
| R1 | Os 8 jogos de 3DS abrem, rodam e salvam | `systems/3ds/src/` | `engine_test`, 24 capturas | Hoje: capturas iguais às de referência; saves trocados entre as duas versões | Atendido |
| R2 | A janela arrastada não para o jogo | `common/src/winpump.c` | `frontend_test` | Hoje: teste automático; o arrasto com o mouse não foi refeito | Atendido, falta o olho do usuário |
| R3 | O jogo é verificado pelo Windows logo após a criação | `launcher/core`, `launcher/ui` | `core_test` | Hoje: suíte | Atendido |
| R4 | Som sem estalos e no turbo | `common/src/sound.c`, `dsp.c` | `frontend_test`, `engine_test` | Hoje: suíte; não ouvido | Atendido, falta o ouvido do usuário |
| R5 | Alta resolução no 3DS e no DS sem mudar o jogo | `hires_gl.c`, `hires*.c` | suítes e comparação de imagens | Hoje: ligada × desligada em 12 jogos: imagem nativa e `.sav` idênticos | Atendido |
| R6 | DS e 3DS mais rápidos, com o mesmo resultado | `cpu*`, `ppu.c`, `pica*`, `vfp*` | suítes | Hoje: DS idêntico e 20 a 25% mais rápido; 3DS com a mesma cena | Atendido |
| R7 | Aba "Transferir": 1↔2, 1/2→7, 2→3, 3→4, 4→5, 5→6/7 | `transfer.c`, `pkmconv.c`, `pkmgb.c`, `pkmold.c` | `pkm_test` | Hoje: suíte; bytes da origem conferidos nas gerações 1 a 5 | Atendido |
| R8 | Cartão com imagem, stats, golpes, tipos, IVs/EVs, item, bola, lugar, ovo | `pkmview.c`, `pkmfront.c`, `pkmmodel.c`, `ui/` | `pkm_test`, `launcher-ui-test` | Hoje: `pkm_test`; 26/12: teste da interface | Atendido |
| R9 | Transferir 6→7 e entre jogos da mesma geração | `50bb91f` | `pkm_test.c:837` | Hoje: executado no Moon e no Alpha Sapphire | **Parcial — a vaga de origem vira um ovo falso no 3DS (COR-001)** |
| R10 | Item devolvido à mochila na 2→7 | `4cda21c` | `pkm_test` | Hoje: suíte; 26/12: visto no jogo | Atendido |
| R11 | Conexão local entre janelas do 3DS (troca, batalha, infravermelho, StreetPass, QR) | `uds.c`, `air.c`, `ir.c`, `cecd.c`, `cam.c` | `net_test`, `cam_test` | 26/12: suítes e mecânicas jogadas sem janela | Atendido |
| R12 | Internet entre janelas (GTS, Wonder Trade, Battle Spot, praça, vídeos, notícias) | `nex*.c`, `gts.c`, `boss.c`, `http.c` | `server_test`, `net_test` | 26/12: suítes e mecânicas jogadas sem janela, também no Linux | Atendido |
| R13 | Jogar em grupo pelo launcher | `6c179fd`, `693bb1b` | `launcher-test` | Hoje: suíte | Atendido |
| R14 | Documentação e roteiro manual | `docs/` | `docs-check` | 26/12: 40 arquivos, 0 problemas | Atendido, com DOC-001 |

**Mudanças fora do pedido:** nenhuma relevante. O modo sem janela controlado por arquivos (`PN_REMOTO`) é ferramenta de teste e não muda o jogo comum.

## 4. Regressão: antes × depois

| Verificação | Comando | Antes (`BASE`) | Depois (`FIM`) | Conclusão |
| --- | --- | --- | --- | --- |
| Build | `make` de Red, Crystal, Emerald, Black e X | ok · 1 aviso (X) | ok · 0 avisos | melhor |
| Testes dos consoles, Windows | `make test` por console | gb 779, gbc 917, gba 993, nds 1874, 3ds 388; 0 falhas | gb 900, gbc 1038, gba 1114, nds 2103, 3ds 553; 0 falhas | 0 falhas novas |
| Testes, Linux | as mesmas suítes no WSL | — | gb 895, gbc 1033, gba 1107, nds 2094; 0 falhas, 0 avisos | ok |
| Testes do launcher | `make launcher-test` | 7.017 verificações, 0 falhas | 7.835 + 21.562, 0 falhas | 0 falhas novas |
| Memória do 3DS | `sanitizadores-linux.sh asan` | rc 0, 14.190 verificações, 0 falhas | **rc 1, para em `frd_request`** | **TST-001** |
| Threads do 3DS | `sanitizadores-linux.sh tsan` | — | rc 0, 14.897 verificações, 0 falhas | ok |
| GB, GBC e GBA | 11 jogos, com e sem save, 3.000 quadros | referência | imagens e saves iguais | igual (só muda a hora gravada pelo relógio) |
| DS | 9 jogos, com e sem save, relógio emulado | referência | imagens, saves e os 4 MB de RAM iguais | igual, 20 a 25% mais rápido |
| 3DS | OR, UM e X com o mesmo save, 1.700 quadros | referência | mesma cena; o Ultra Moon perde defeitos de grama da versão antiga | melhor |
| Saves do 3DS | gravar numa versão, abrir na outra | referência | abre nos dois sentidos; no X, arquivos idênticos | igual |
| Configurações | trocar o `settings.cfg` entre as versões | referência | lê nos dois sentidos | igual |

- **Falhas preexistentes (iguais nas duas versões):** nenhuma.
- **Testes instáveis:** nenhum identificado.
- **Testes removidos, ignorados ou afrouxados no intervalo:** nenhum sem substituto. O que saiu foi trocado: "só o botão esquerdo é a caneta" pelos testes do botão direito que prende o toque (`6c179fd`); "tom mantido" pela nova meta de som no turbo; testes do DSP e da GPU do 3DS reescritos com o motor novo.
- **Mudanças de comportamento esperadas:** desenho do 3DS (R1, R5), duas opções novas em `settings.cfg`, `resolution` e `smooth_edges` (R5), jogos de 3DS no launcher (R1).
- **Defeitos plantados:** as 2.666 mutações do repositório ainda se aplicam ao código atual. A rodada completa **não** foi repetida nesta revisão.
- **Entradas aleatórias:** leitor de imagens (mais de 500 mil) e conversões (cerca de 2,4 milhões), com detectores de memória: 0 erros.
- **O que cada instrumento enxerga:** as comparações de GB, GBC, GBA e DS contêm o elemento novo só na parte da alta resolução; a conexão do 3DS não aparece nelas. As capturas do 3DS têm a conexão desligada. O `pkm_test` contém a transferência, mas não o jogo abrindo o save (TST-002).
- **Elemento novo × antigos (roteiro de uso real):**

| Situação | `BASE` | `FIM` sem o novo | `FIM` com o novo |
| --- | --- | --- | --- |
| Jogar com alta resolução (9 de DS, 3 de 3DS) | não existia | referência | imagem nativa e save idênticos |
| Abrir a caixa depois de tirar um Pokémon (Moon) | não existia | a vaga fica vazia | **ovo falso na vaga** |
| O mesmo no Alpha Sapphire | não existia | a vaga fica vazia | **ovo falso na vaga** |
| Equipe de batalha com um membro transferido (Moon) | não existia | membro presente | **o ovo falso entra na equipe**; com a vaga corrigida, o lugar fica vazio |

- **Protocolo de validação do repositório:** suítes, capturas e detectores executados. O teste da interface não roda nas cópias da revisão (precisa dos 28 jogos compilados); vale a execução de 26/12, 381 verificações e 0 falhas.
- **Não verificável localmente:** aparelhos reais, som ouvido, uso prolongado e o roteiro manual (item U10).

## 5. Apontamentos

### Visão geral

| ID | Severidade | Dimensão | Origem | Commit | Título | Esforço | Confiança | Status |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| COR-001 | Alta | Corretude | Introduzido | `50bb91f` | Transferir a partir de um jogo de 3DS deixa um ovo falso | P | Alta | Corrigido |
| TST-001 | Média | Testes | Introduzido | `46b712f` | A verificação de memória do 3DS para no meio | P | Alta | Corrigido |
| TST-002 | Média | Testes | Introduzido | `50bb91f` | O teste da origem repete a suposição do código | P | Alta | Corrigido |
| DAD-001 | Baixa | Dados | Introduzido | `50bb91f` | A equipe de batalha continua apontando para a vaga | M | Média | Corrigido |
| CNF-001 | Baixa | Confiabilidade | Introduzido | `0d967cc` | "Nada foi alterado" mesmo se o desfazer falhar | P | Média | Corrigido |
| DOC-001 | Baixa | Documentação | Introduzido | `df38a14` | A documentação diz que a vaga em zeros vale como vazia | P | Alta | Corrigido |
| CMT-001 | Baixa | Higiene dos commits | Introduzido | vários | Compilação quebrada no meio e três assuntos longos | — | Alta | Aceito como risco |

### Detalhamento

#### COR-001 — Transferir a partir de um jogo de 3DS deixa um ovo falso na caixa

- **Severidade:** Alta · **Esforço:** P · **Confiança:** Alta · **Origem:** Introduzido em `50bb91f`
- **Dimensão e referência:** Corretude funcional › formato gravado (requisito R9)
- **Onde:** `launcher/core/pkmconv.c:90-93` (`pkn_mon_empty`), chamado em `launcher/core/transfer.c:266`
- **Evidência:**

  ```c
  if (n == 4 || n == 5) pkn_mon5_empty(enc); else memset(enc, 0, n < 3 ? PKN_MONGB : n == 3 ? PKN_MON3 : PKN_MON67);
  ```

  No DS a vaga é cifrada; no 3DS ela é preenchida com zeros **sem cifra**. O jogo decifra esses zeros, a soma não bate, e ele mostra o ovo dos dados estragados. Nos saves gravados pelos jogos, nenhuma vaga vazia é assim: todas trazem `00000000 00001403 00007ee9…`.

  | Vaga de onde o Pokémon saiu | Moon | Alpha Sapphire |
  | --- | --- | --- |
  | Como o launcher grava hoje (zeros) | "Egg", de "Mystery Zone", "0/0/2000" | ovo na vaga 1 |
  | Cópia de uma vaga vazia do próprio jogo | vazia | vazia |
  | Zeros cifrados | vazia | vazia |

- **Impacto prático:** cada Pokémon tirado de X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun ou Ultra Moon deixa um ovo falso ocupando a vaga. **Nenhum Pokémon se perde**: ele chega certo ao destino, e há cópia `.bak` dos dois saves. Não testei chocar nem soltar o ovo. Quem sai das gerações 1 a 5 não é afetado: ali a vaga fica igual à do jogo. **O save do Alpha Sapphire em uso não tem nenhuma vaga assim**, e os do X e do Sun ainda não têm jogo salvo.
- **Sugestão de mitigação:** gravar a vaga como o próprio jogo a grava, para as gerações 6 e 7. Ao abrir um save para transferir, trocar também as vagas em zeros que uma versão anterior tenha deixado; elas são reconhecíveis sem ambiguidade.
- **Como verificar a correção:** teste que compara os bytes da vaga com os de uma vaga vazia do jogo (falha hoje), e as caixas do Moon e do Alpha Sapphire abertas no jogo depois da transferência.
- **Status:** Corrigido

#### TST-001 — A verificação de memória do 3DS para no meio

- **Severidade:** Média · **Esforço:** P · **Confiança:** Alta · **Origem:** Introduzido em `46b712f`
- **Dimensão e referência:** Testes › suíte que deixa de rodar
- **Onde:** `systems/3ds/tests/engine_test.c:1620` e os outros comandos de 64 palavras do arquivo; leitura em `systems/3ds/src/frd.c:202`
- **Evidência:** o motor usa comandos de 80 palavras (`systems/3ds/src/kernel.c:613`), e o serviço de amigos lê a palavra 65. O teste passa 64.

  ```text
  BASE: rc 0, 14190 verificações, 0 falha(s)
  FIM:  rc 1, AddressSanitizer: stack-buffer-overflow READ of size 4 … frd_request frd.c:202 … engine_test.c:1620
  FIM com os comandos do teste em 80 palavras (cópia): rc 0, 14898 verificações, 0 falha(s)
  ```

- **Impacto prático:** nenhum no jogo. Mas o modo `asan` para antes do resto da suíte e deixa de avisar sobre defeitos de memória futuros.
- **Sugestão de mitigação:** usar no teste o mesmo tamanho do motor, por uma constante única.
- **Como verificar a correção:** `sh systems/3ds/scripts/sanitizadores-linux.sh asan` termina com rc 0 e 14.898 verificações ou mais.
- **Status:** Corrigido

#### TST-002 — O teste da origem repete a suposição do código

- **Severidade:** Média · **Esforço:** P · **Confiança:** Alta · **Origem:** Introduzido em `50bb91f`
- **Dimensão e referência:** Testes › teste que não pode falhar pelo motivo certo
- **Onde:** `launcher/tests/pkm_test.c:837`; `launcher/core/pkmconv.c:30`
- **Evidência:** o teste pergunta a `pkn_mon67_open` se a vaga está vazia, e essa função aceita tudo em zero como vazio. No jogo, a conferência olhava o save de destino e a mochila da origem, nunca a caixa de origem.
- **Impacto prático:** foi por aqui que COR-001 passou.
- **Sugestão de mitigação:** comparar os bytes com os de uma vaga vazia do jogo, incluir um defeito plantado para isso e pôr "abrir a caixa de origem" no roteiro manual.
- **Como verificar a correção:** o teste novo falha com o código de hoje e passa com a correção.
- **Status:** Corrigido

#### DAD-001 — A equipe de batalha continua apontando para a vaga

- **Severidade:** Baixa · **Esforço:** M · **Confiança:** Média · **Origem:** Introduzido em `50bb91f`
- **Dimensão e referência:** Dados › referências dentro do save
- **Onde:** `launcher/core/transfer.c:255-270`; nada no launcher trata as equipes da geração 7
- **Evidência:** a "Team 1" do Moon foi montada no jogo com as vagas 1 e 2. Depois de tirar o Pokémon da vaga 1, a lista continua `0000 0100 ffff…`. Um Bulbasaur vindo do X para essa vaga apareceu na equipe sem ter sido posto nela. Com a vaga corretamente vazia, o lugar aparece vazio e o jogo segue.
- **Impacto prático:** o próximo Pokémon a ocupar a vaga por uma transferência entra na equipe sozinho. Só afeta quem usa equipes de batalha na geração 7, e o jogador conserta no PC.
- **Sugestão de mitigação:** ao tirar um Pokémon, apagar das equipes a referência à vaga. Falta conferir equipes trancadas e se a geração 6 tem algo parecido. Alternativa: aceitar como limite conhecido e documentar.
- **Como verificar a correção:** repetir o roteiro acima e ver o lugar vazio mesmo depois de a vaga ser ocupada.
- **Status:** Corrigido

#### CNF-001 — "Nada foi alterado" mesmo se o desfazer falhar

- **Severidade:** Baixa · **Esforço:** P · **Confiança:** Média · **Origem:** Introduzido em `0d967cc`
- **Dimensão e referência:** Confiabilidade › mensagem de erro fiel
- **Onde:** `launcher/core/transfer.c:393-396`; texto em `launcher/core/transfer.c:319`
- **Evidência:** se o save de destino relido não confere, o anterior é regravado, mas o resultado dessa regravação é ignorado. Lido, não reproduzido.
- **Impacto prático:** só com o disco falhando duas vezes seguidas. O save de destino poderia ficar alterado enquanto a tela diz que nada mudou. A origem continua inteira e a cópia `.bak` existe.
- **Sugestão de mitigação:** conferir o desfazer e, se ele falhar, dizer onde está a cópia de segurança.
- **Como verificar a correção:** teste que faz falhar a conferência e o desfazer.
- **Status:** Corrigido

#### DOC-001 — A documentação diz que a vaga em zeros vale como vazia

- **Severidade:** Baixa · **Esforço:** P · **Confiança:** Alta · **Origem:** Introduzido em `df38a14`
- **Dimensão e referência:** Documentação › afirmação falsa
- **Onde:** `docs/levantamento-conexao-3ds-2026-12-24.md:206`
- **Evidência:** a linha diz "As duas valem como vazia"; o jogo mostra um ovo (COR-001).
- **Impacto prático:** leva o próximo desenvolvedor ao mesmo erro.
- **Sugestão de mitigação:** corrigir a linha junto com COR-001.
- **Como verificar a correção:** leitura e `make docs-check`.
- **Status:** Corrigido

#### CMT-001 — Compilação quebrada no meio do intervalo e três assuntos longos

- **Severidade:** Baixa · **Esforço:** — · **Confiança:** Alta · **Origem:** Introduzido
- **Dimensão e referência:** Higiene dos commits
- **Onde:** commits da conexão do 3DS anteriores a `a48947b`; `9b11515` e `4cda21c` (75 caracteres), `c65c7d1` (76)
- **Evidência:** `a48947b` conserta a compilação de Game Boy, Color e GBA; a regra do usuário é de no máximo 72 caracteres.
- **Impacto prático:** nenhum no resultado final. Atrapalha só quem procurar um defeito voltando commit a commit nesse trecho.
- **Sugestão de mitigação:** aceitar. O histórico revisado não é reescrito.
- **Como verificar a correção:** não se aplica.
- **Status:** Aceito como risco

## 6. Esclarecimentos e perguntas em aberto

### Esclarecimentos da Fase 1.5

Nenhuma premissa precisou ser confirmada.

### Perguntas em aberto

1. **DAD-001:** corrigir as equipes de batalha ou só documentar? Respondida: corrigidas em `7586d0e`.
2. **Internet entre janelas:** uma janela pode segurar a área compartilhada por até 0,5 s ao gravar no GTS, e as outras esperam só 0,25 s. Em teoria, outra janela poderia receber um erro nesse instante. É dedução pela leitura e nunca apareceu nos testes; falta um teste que force a demora (`systems/3ds/src/nexgame.c`, `gts.c`).

## 7. Pontos positivos

- A transferência grava em cópias, confere o que foi para o disco e guarda `.bak` dos dois saves. Por isso COR-001 não perde Pokémon.
- A alta resolução não altera nenhum byte do jogo, nas duas gerações de console.
- Os saves do 3DS abrem na versão antiga e na nova.
- Todas as suítes têm mais verificações do que antes.

## 8. Observações fora do escopo

Nenhum item.

## 9. Matriz de cobertura

| Dimensão | Acionada por | Como foi verificada | Não verificável | Apontamentos |
| --- | --- | --- | --- | --- |
| Aderência ao pedido | sempre | 14 requisitos | som e arrasto ao vivo | R9 parcial |
| Regressão | sempre | 11 comparações | uso prolongado | TST-001 |
| Corretude | sempre | leitura, suítes, jogo | — | COR-001 |
| Qualidade do código | sempre | leitura | arquivos não relidos | — |
| Testes | sempre | suítes, mutações aplicáveis, entradas aleatórias | rodada completa de mutações | TST-001, TST-002 |
| Linguagem (C, C++) | todo o diff | detectores de memória, limites e threads | — | TST-001 |
| Dados e formatos | saves, `settings.cfg`, GTS | troca entre versões, bytes | — | DAD-001 |
| Confiabilidade | transferência, rede | leitura, falhas simuladas pelos testes | falha real de disco | CNF-001 |
| Concorrência | rede entre janelas, GPU | detector de threads, leitura | demora forçada no GTS | pergunta 2 |
| Segurança | leitor de imagens, ROMs, rede local | entradas aleatórias, leitura; nenhum segredo de terceiros no repositório | — | — |
| Performance | CPU, GPU, som | tempo do DS nas duas versões | tempo do 3DS não comparado nesta revisão | — |
| Frontend | aba Transferir | teste da interface em 26/12 | leitor de tela | — |
| Empacotamento | launcher, AppImage | compilação e suíte | AppImage não regerada | — |
| Documentação e commits | `docs/`, mensagens | leitura, `docs-check` | — | DOC-001, CMT-001 |

Não tocadas: IA e LLM, mensageria, multi-tenancy, custo de nuvem, operação de servidores.

## 10. Descartados

| ID | Motivo informado |
| --- | --- |

## 11. Histórico de revisões do relatório

| Revisão | Data | Mudanças |
| --- | --- | --- |
| 1 | 2026-12-26 | Versão inicial |
| 2 | 2026-12-26 | Aprovado; status dos apontamentos depois das correções. O veredito é o do intervalo revisado e não muda |

## 12. Próximo passo

Correções concluídas em novos commits, `882ebef` a `73655c4`. Falta o roteiro manual (U10).
