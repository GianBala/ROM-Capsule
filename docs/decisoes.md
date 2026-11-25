# Registro de decisões

Cada decisão importante, com a alternativa descartada e o motivo. A mais recente prevalece: o usuário reabre decisões quando quer, e a de
18/10/2026 (unificar o código) substituiu a anterior (cópia por jogo).

## Produto

| Decisão | Alternativa descartada | Motivo |
| --- | --- | --- |
| Escrever os emuladores em C com SDL2 | usar um emulador pronto (mGBA, SameBoy) | controle total do código, binário pequeno (cerca de 90 KB no começo) e uma base própria testável |
| Um AppImage por jogo, com a ROM embutida | pedir o caminho da ROM ou abrir um seletor na primeira execução | clique e jogue, sem configuração; o custo é não poder distribuir o arquivo |
| Embutir só a `libSDL2` | embutir também X11, áudio e libc | AppImage pequeno; o SDL carrega os drivers do sistema |
| O AppImage se integra sozinho ao desktop a cada execução | exigir um instalador ou o AppImageLauncher | ícone certo na barra e na pasta sem passo extra; o custo é escrever em `~/.local/share` (reversível: PKG-09) |
| Configurações e saves em `~/.local/share/<DIR>/` | `~/.config` | uma pasta só para saves e configurações, a que o `SDL_GetPrefPath` já entrega |
| Só o Esc abre o menu | abrir também com o Select do controle | o Select é botão do jogo (pedido do usuário) |
| Som acompanha a velocidade (o tom muda) | esticar o tempo preservando o tom | simples, exato e previsível; esticar sem mudar o tom exigiria um algoritmo bem mais complexo |
| Turbo padrão 4x e "Máx" sem som | Máx como padrão | Máx não tem velocidade definida, então não há tom que faça sentido |
| Volume com curva quadrática, em passos de 10 | curva linear | 50% soa como "metade" e não como "quase tudo" |
| Fonte bitmap embutida, gerada de uma TTF livre | `SDL_ttf` | sem dependência nova e sem arquivo de fonte para empacotar |
| O mouse é a caneta do DS | exigir tela sensível ao toque | pedido do usuário; funciona em qualquer monitor |

## Motores

| Decisão | Alternativa descartada | Motivo |
| --- | --- | --- |
| Tempo por instrução com PPU por linha (Game Boy e Color) | precisão de ciclo | os jogos de Pokémon funcionam; o custo de ciclo seria trabalho sem ganho aqui |
| BIOS simulada (HLE) no GBA e no DS; estado pós-boot no Game Boy | exigir arquivos de BIOS | nada a fornecer nem a distribuir |
| Reaproveitar o motor do Game Boy no Color | motor separado do zero | a CPU é a mesma; o trabalho novo ficou no modo Color, no relógio e na prova |
| Motores GBA e DS novos | adaptar o motor SM83 | outras CPUs, outros barramentos, outros periféricos |
| Relógio do jogo alinhado achando o código dele na ROM (padrões de bytes) | tabela de endereços por jogo | vale para Gold, Silver e Crystal, e para Ruby, Sapphire e Emerald, sem tabela para manter |
| Wi-Fi do DS fictício, sem rede | simular rede | não é verificável aqui; só o que a biblioteca do jogo confere |
| Sem conexão entre janelas no DS (**revertida em 17/11/2026**: ver a linha seguinte) | tentar Wi-Fi local | a decisão original dizia que o Wi-Fi não era verificável aqui; o pedido de 17/11/2026 pediu a conexão de qualquer forma, e a medida contra o melonDS e os testes reais a tornaram verificável |
| **Conexão entre janelas no DS (17 a 18/11/2026):** chip de Wi-Fi emulado como o aparelho (a partir da especificação do GBATEK e de medidas, com o melonDS **só como oráculo de teste**, sem copiar código), link próprio `dslink.c` (o `link.c` fica intacto), lockstep só com fatias inteiras, `nds4` e `nds5` separados, MAC por perfil, até 4 janelas (um par agora) | estender o `link.c`; pegar o código do Wi-Fi do melonDS | isolar o risco dos outros motores por construção, manter a regra de independência (cada exceção seria declarada aqui e no `THIRD-PARTY-NOTICES.md`; **nenhuma até agora**) e ter execuções reproduzíveis; detalhes e decisões D1 a D10 em [plano-conexao-ds-2026-11-17.md](plano-conexao-ds-2026-11-17.md) |
| 3D do DS por software (começou aproximado em `float`; refeito em aritmética inteira em 20/10/2026) | GPU | portável e testável sem janela; hoje dá 0 pixels de diferença contra o melonDS nos testes |
| Não usar o REA para a engenharia reversa das ROMs | analisar as ROMs com o REA | o REA não cobre a CPU SM83 nem ROMs `.gb` (rejeitou o arquivo como formato não suportado) |

## Estrutura do código

| Decisão | Alternativa descartada | Motivo |
| --- | --- | --- |
| **Unificar o código (18/10/2026):** um motor por sistema, código comum, uma pasta enxuta por jogo | manter 20 cópias do motor replicadas por `replicate.py` | a duplicação só custava trabalho repetido (531 arquivos e 138.673 linhas viraram 69 e 18.179) sem benefício para o jogador; a independência que importava era a de **execução** (save, configuração, perfil, ícone, atalho) e foi mantida |
| **Revista em 14/11/2026:** as pastas dos jogos foram para `games/Pokemon-<Jogo>/`, com os caminhos adaptados (a raiz ficou só com o projeto) | manter as 20 pastas na raiz (a decisão anterior, que protegia as 37 entradas `.desktop` do usuário) | o projeto vai ser aberto ao público e a raiz com 20 pastas de jogos escondia o resto; o launcher passou a criar os atalhos de cada jogo |
| `game.conf` (sintaxe de shell) lido pelo Makefile e pelos scripts | `game.h` escrito à mão por jogo e `replicate.py` com regex | uma fonte da verdade; `game.h` é gerado, nunca editado |
| `machine.h` com a tabela de botões (`BUTTONS`) e flags `HAS_LINK`/`HAS_SCREENS` | `#if` espalhado pelo código comum; arquivos de configurações e menu por sistema | `settings.c` e `menu.c` ficaram iguais nos quatro sistemas; o que difere está num lugar só |
| `main_single.c` compartilhado por Game Boy, Color e GBA, com `machine_hooks.h` | um `main.c` por sistema | as diferenças eram só tipos, o jeito de rodar um quadro, salvar e ler o relógio |
| O DS mantém o `main.c` e reaproveita `frontend.c` | forçar o DS no `main_single.c` | o DS tem duas telas, toque e reinício da máquina; o laço é outro, mas os auxiliares (controles, turbo, perfil) são comuns |
| Deixar os núcleos do Game Boy e do Color separados | fundi-los num motor só | o Color é um superconjunto, mas fundir mexe em três jogos já verificados e muda os tipos de cartucho aceitos; fica como trabalho futuro |
| Um conjunto de testes por sistema, não por jogo | rodar a suíte em cada um dos 20 jogos | o motor é o mesmo; o jogo de referência do sistema só fornece o `game.h` |
| `input_test` compartilhado entre Game Boy e Color; os de GBA e DS próprios | um teste único para todos | os de GBA e DS testam botões que o Game Boy não tem; fundir seria reescrever |
| Downloads de ROMs de teste e do `appimagetool` em `build/` na raiz, compartilhados | um por jogo | evita 20 cópias e 20 downloads |

## Processo

| Decisão | Alternativa descartada | Motivo |
| --- | --- | --- |
| Verificação por mutação, com a base obrigada a passar e `RECUSADA` contando como falha | confiar nos testes que passam | testes que passam de primeira escondem lacunas; mutações com texto desatualizado passavam em silêncio |
| Capturas determinísticas com hash como impressão digital do comportamento | comparar imagens a olho | prova que uma refatoração não mudou o que os jogos desenham |
| Validar periféricos com o que o jogo manda (logar) | validar só com testes escritos pelo autor | o RTC do DS foi implementado duas vezes errado por isso |
| Contar como verificado só o que foi executado | contar o que "deve funcionar" | cada documento separa verificado, derivado do código e não verificado |
| **Nome do projeto: ROM Capsule (17/11/2026):** sem a marca Pokémon nem siglas dela no nome; os jogos aparecem só de forma descritiva (os nomes dos jogos e o aviso de que não há afiliação) | manter um nome com Pokémon, ou usar uma abreviação como PKM | a marca no nome do projeto é o uso mais exposto a um pedido de remoção, e uma sigla óbvia continua apontando para ela; não muda os ícones nem os nomes dos jogos, que o launcher mostra para identificar a ROM |
| **Licença (17/11/2026): GPL-3.0 ou posterior** para o código e a documentação; os avisos de terceiros em `THIRD-PARTY-NOTICES.md`, embutidos no launcher e nos AppImages; os avisos do melonDS no cabeçalho do `gpu3d.c` | MIT (adotada de manhã e trocada no mesmo dia), Apache-2.0; reescrever o `gpu3d.c` sem ler o melonDS (considerado e adiado) | o `gpu3d.c` do DS foi escrito lendo o melonDS e contém trechos traduzidos dele (3,9% do arquivo em trechos longos; os outros motores não), e código derivado de um programa GPL só pode ser distribuído sob GPL; as outras dependências (MIT, BSD, zlib, Vera) cabem nela; a GPL não cobre ícones, marcas nem ROMs |
| **Exceção conhecida ao "só oráculo" (17/11/2026):** o `gpu3d.c` é derivado do melonDS, declarado no cabeçalho do arquivo e em `THIRD-PARTY-NOTICES.md` | tratar a regra de 20/10/2026 como vigente sem exceção | uma medição de semelhança (`similaridade.py`, janelas de tokens) e a comparação direta de `slope_setup` com `Slope::Setup` mostraram a derivação; o histórico de como o arquivo nasceu está em `docs/analise-melonds-2026-10-18.md` |
| **ROM lida de dentro do executável (17/11/2026):** o motor recebe o próprio executável com `--rom-offset` e `--rom-size`, em todos os sistemas; nada se extrai | extrair a ROM na primeira abertura (o que se fazia); apontar para o arquivo original do usuário | a extração deixava uma segunda cópia da ROM no disco (até 512 MiB) e exigia o marcador `.rom-id`, a conferência por tamanho e a limpeza das `rom-*`; apontar para o original quebra a promessa da cápsula (mover ou apagar o arquivo, ou levar o executável a outro computador) |
| ROMs de teste de terceiros baixadas para `build/` com SHA-256 fixo | versioná-las | licenças variadas e o rockwrestler sem licença declarada |
| Um `.gitignore` na raiz bloqueando ROM, AppImage, `build/`, `dist/`, saves | um por pasta | uma regra só; conferido num espelho com `git init` |
| Conventional Commits, um commit por unidade de trabalho | commits grandes | histórico legível (aplica-se quando houver repositório) |
| **Conformidade (20/10/2026):** reimplementar o comportamento medido, usando o mGBA e o melonDS só como oráculo do teste diferencial | portar o código deles | licenças copyleft (MPL-2.0 e GPL-3.0) e o projeto ainda não tem LICENSE; o oráculo viabiliza a reescrita sem copiar |
| Onde a referência erra, ficar com o aparelho e **registrar a divergência** (janela com tile cortado, sprite atrás do fundo, sprites escurecidos com a janela de OBJ, início do ruído) | copiar o defeito | o objetivo é o jogo se parecer com o jogo; cada divergência foi medida e está em conformidade-2026-10-20.md |
| Barramento e caches do DS (DS-27): **opção desligada por padrão** (decisão de 22/10/2026; antes, em 20/10 e 21/10, a resposta era "não modelar") | modelar sempre, ou nunca | ligado, deixaria o carregamento mais lento sem mudar o que se vê; como opção, o usuário pode ter a temporização do melonDS (RNG de batalha, contadores) sem custo para quem só quer jogar. **Feita** (`POKE_DS_TIMING=1`, medida por caixa-preta contra o melonDS, sem copiar tabelas): [temporizacao-do-ds.md](temporizacao-do-ds.md) |
| **Segunda revisão (20/10/2026):** onde o aparelho é indefinido ou desconhecido (erro de pilha do 3D que ainda lê e grava, `VEC_TEST` fora de −1,0 a 1,0, ponteiros de pilha), **ficar com o comportamento da referência** e dizer que é o dela | adivinhar o aparelho | sem aparelho para medir, a referência é o melhor palpite e o diferencial fica em 0; a divergência só se justifica onde a referência é sabidamente errada (ver conformidade) |
| Desenhar a linha do DS no HBlank (ciclo 1584) e os objetos uma linha antes, como o melonDS | desenhar no começo da linha | o que um jogo escreve logo depois do início da linha tem de valer para a linha atual; foi medido com programas do ARM9 que escrevem em instantes escolhidos |
| **Decisões de 21/10/2026, implementadas em 22/10/2026:** igualar ao melonDS o bit "ocupado" da divisão e da raiz do DS e a captura/exibição pela FIFO da memória principal; jogos de Game Boy coloridos (Red, Blue, Yellow) pintando a saída do motor original com a paleta do Color pelo título (mantém o link); **não** acrescentar outros MBCs; licença **depois**; mantidas as divergências de propósito (tons do DMG, mistura em 5 bits, reamostragem, RAM de onda, ruído do canal 4, defeitos das referências) | deixar como estava | pedido do usuário; detalhes e o que ainda espera resposta (licença, AppImages, `alvo/`) em [guia-revisao-de-conformidade.md](guia-revisao-de-conformidade.md#9-decisões-do-usuário-registradas) e conformidade-2026-10-22.md |
| **Yellow no motor do Color (12/11/2026, pedido do usuário):** o Yellow passa a `SYSTEM=gbc` (cores por tile do próprio jogo) e conecta na geração `gb1` por `LINK_SYSTEM=gb` no `game.conf`, copiada do `systems/gb/system.mk`; a referência dos testes do motor gb passa de Yellow a Red | manter a paleta única no motor gb (a aproximação aceita em 21/10) ou fundir os dois núcleos num só | o jogo é nativo do Color e só no motor do Color escolhe as cores por tile; copiar a geração (com os espaços que o Make guarda em `SYS_GEN := gb1    # ...`) mantém o link com Red e Blue, medido por troca de bytes entre executáveis reais e por conexão (ver [conexao-entre-janelas.md](conexao-entre-janelas.md#o-yellow-roda-no-motor-do-color-e-conecta-como-game-boy)); fundir os núcleos é maior e mexe em Red e Blue. Só 3 hashes mudaram (os do Yellow) e as outras 15 imagens de GB e Color seguem iguais |
| Medir o som com o mesmo passa-altas dos dois lados | comparar o sinal bruto | a referência entrega o nível médio do conversor; sem o filtro um sinal com envelope parece 20% mais baixo |
| **3DS reaberto (28/10/2026):** motor próprio em `systems/3ds`, com o sistema operacional em alto nível (HLE), só para ROMs descriptografadas, interpretador de CPU em C portátil, e a primeira rodada (leitor da ROM, CPU, kernel e serviços mínimos) sem GPU | manter o 3DS "fora do escopo" (como estava, sem registro); portar o Citra; JIT desde o início | o pedido é ter os 8 jogos de 3DS no mesmo padrão dos outros; o Citra é GPL-2.0 e o projeto segue reimplementando por medição; as ROMs descriptografadas dispensam chaves; um JIT só entra se o desempenho medido (G1) não chegar. O G1 **não atingiu** a meta de ~400 MIPS: 190 a 210 na rodada 1 e 320 a 340 na rodada 2, depois do despacho por tabela (1,2 a 1,3x um núcleo, acima do piso de tempo real); mais otimização vem antes da GPU ([sistemas/nintendo-3ds.md](sistemas/nintendo-3ds.md)) |
| Rodar os motores novos sob ASan e UBSan com os jogos, além das suítes | só as suítes | achou dois comportamentos indefinidos (um deles em código novo) que os testes não pegavam |
