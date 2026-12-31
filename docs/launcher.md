# O launcher

O launcher é o programa com janela que transforma a sua ROM num executável independente de cada jogo. Ele vem num arquivo só
(`RomCapsuleLauncher.exe` no Windows, `RomCapsuleLauncher-x86_64.AppImage` no Linux), leva dentro os motores de todos os jogos e os
ícones, e só precisa do que o sistema já tem. O plano de construção, com as decisões e as medições de cada fase, está em
[launcher/PLANO.md](../launcher/PLANO.md).

## Como usar

1. Escolha o jogo na lista (agrupada por geração; um ponto colorido mostra o estado: cinza ainda sem build, verde pronto, âmbar
   desatualizado, vermelho com erro).
2. **Passo 1, a ROM:** escolha o arquivo ou arraste-o para a janela. O launcher lê o cabeçalho e confere o jogo, o tamanho e o SHA-1: uma cópia
   verificada é aceita, outra região ou revisão é aceita com aviso, e uma ROM de outro jogo, danificada ou compactada (`.zip`, `.7z`, `.rar`) é recusada.
   Uma ROM "aparada" (sem o espaço vazio do fim do cartucho) é aceita em todos os sistemas; no Game Boy e no Color, a soma do cartucho prova que só falta esse espaço, e a montagem o devolve.
3. **Passo 2, onde guardar:** o caminho padrão ou uma pasta sua (a pasta é conferida: permissão, espaço livre, caminho curto, aviso para
   pastas na nuvem). "Explorar arquivos" abre a pasta dos saves e das configurações. No caminho padrão o executável fica em outra pasta, e então aparece também "Abrir a pasta do executável"; na pasta escolhida é tudo uma pasta só, e o primeiro botão já a abre.
4. **Passo 3, atalhos:** área de trabalho e menu, se quiser.
5. **Criar build**, depois **Jogar** no perfil escolhido (1 a 4; as teclas 1 a 4 também valem). Um perfil aberto numa janela fica desabilitado.
   No Windows, a criação tem a etapa **Verificação do Windows**: o antivírus verifica o `.exe` inteiro na primeira vez que ele é aberto, e num jogo de 3DS isso leva de 10 a 16 s (medido em 23/12/2026; menos
   de 1 s nos outros). O launcher abre a build nova uma vez, com `--integrate` (o motor só refaz o atalho ao lado e sai, sem janela e sem tocar em saves), e o primeiro Jogar já abre em 0,2 s. **Pular** deixa a
   espera para o primeiro Jogar. O **Jogar** abre o jogo fora da thread da interface: se o Windows demorar, o painel mostra "Abrindo…" e o launcher não trava. Não medimos se o antivírus repete a verificação
   depois de reiniciar o computador ou de se atualizar.
6. **Com a build pronta o painel muda.** Os passos numerados 1 a 3 valem enquanto o jogo ainda não tem build (a ordem importa). Depois dela, a ROM e a pasta dos saves ficam à vista, uma linha cada ("Trocar ROM…" e "Explorar arquivos"), e o resto vira **seções que abrem e fecham**, cada uma com o resumo do que tem dentro no próprio título: **Jogar em grupo** (todos os jogos; a seção só aparece com a build pronta), **Jogar em rede** (todos os jogos), **Time Capsule** (jogos das gerações 1 e 2), **Pal Park e Poké Transfer** (jogos de DS de geração 4) e **Configuração do jogo** (o **tamanho da janela ao abrir**, com os tamanhos descritos em [frontend-e-configuracoes.md](frontend-e-configuracoes.md#janela), onde guardar, atalhos, **Recriar build** e **Remover…**). Começam fechadas, e a que você abre rola sozinha até a tela. No rodapé ficam só as abas de perfil, o resumo do save e o **Jogar**; com um grupo montado aparece ao lado o botão **Em grupo · N janelas**.
7. **Pal Park e Poké Transfer** (seção só nos cinco jogos de DS de geração 4: Diamond, Pearl, Platinum, HeartGold e SoulSilver; ver [conexao-entre-janelas.md](conexao-entre-janelas.md)):
   - **Cartucho de GBA (Pal Park):** a lista oferece "Nenhum" e os jogos de GBA que já têm build pronta (Ruby, Sapphire, Emerald, FireRed e LeafGreen); sem nenhum, o campo fica apagado. Com um escolhido, **Jogar** abre o DS com
     `--slot2 <executável do jogo de GBA> --slot2-offset N --slot2-size M --slot2-save <save>`: a ROM do GBA é lida de dentro do executável dele (o trailer diz onde ela está) e o save do cartucho é o
     **save de verdade do jogo de GBA**, o do perfil das abas 1 a 4 ao lado da lista (por padrão, o que está escolhido no próprio jogo de GBA; clicar numa aba o fixa; ficam apagadas as abas de um perfil sem save, que não tem Pokémon para migrar, ou aberto em outra janela), com a mesma trava que o impede de abrir junto com o DS. Se a build dele sumiu, o launcher recusa e diz o motivo. Se o save dele **já está aberto em outra janela** (um save de GBA só abre numa janela: por exemplo o FireRed já é o cartucho do Platinum, ou você está jogando o FireRed), o jogo de DS **abre mesmo assim, sem o cartucho**, e um aviso diz qual cartucho está em uso e que o Pal Park não aparece nessa janela; no "Jogar em grupo", se dois jogos escolheram o mesmo cartucho, só o primeiro o leva. Sem save no perfil
     escolhido do GBA, avisa para abrir o jogo de GBA e salvar antes. O Pal Park grava nesse save: os 6 migrados saem dele. A escolha fica no `launcher.ini` (`cartucho_gba` e `cartucho_gba_perfil`); o cartucho do launcher vale mais que o `slot2` do menu do jogo.
   - **Enviar pelo Poké Transfer:** primeiro, no jogo de geração 5 (Black, White, Black 2 ou White 2), abra o menu (Esc), ligue o "Sem fio local" e fale com o cientista no Laboratório do Poké Transfer até a tela do Download Play. Depois clique no botão: o launcher abre o jogo de geração 4 com `--perfil N --link --receber-download` (o perfil escolhido, o sem fio local ligado); em vez de rodar o jogo, ele baixa o programa que o jogo de geração 5 distribui (no Download Play é ele quem *recebe* o programa, daí o nome do argumento) e o roda com o seu save: você escolhe os Pokémon e **os capturados saem do save do jogo de geração 4**. Os dois jogos podem estar no perfil 1 (o receptor procura o ponto de encontro da geração 5 sozinho e tem endereço próprio).
   - **Jogar em grupo (2 a 4 janelas):** nos jogos de DS (gerações 4 e 5) e de 3DS (gerações 6 e 7) a seção **Jogar em grupo** monta as janelas: a **janela 1** é o jogo da página, no perfil escolhido nas abas de baixo, e cada uma das **janelas 2 a 4** é um jogo da mesma geração com build pronta **e o perfil dele** (uma lista de jogos e as abas 1 a 4). **O mesmo jogo pode entrar de novo, em outro perfil** (por exemplo, Platinum no perfil 1 e Platinum no perfil 2): a aba de um perfil que já está no grupo, ou aberto agora em outra janela, fica apagada (com uma dica), e o ponto verde marca o perfil que tem save. As janelas abrem **lado a lado na tela, em simetria** (o launcher passa `--grupo I/N` a cada uma: grade que deixa as janelas maiores, tamanho intermediário com folga em volta, proporção exata do jogo e sem faixa preta). O botão **Jogar em grupo** (e, ao lado do Jogar, **Em grupo · N janelas**) abre as janelas com o sem fio local ligado (`--link`); elas se acham sozinhas, em qualquer ordem (o grupo de até 4 janelas está em [conexao-entre-janelas.md](conexao-entre-janelas.md#até-4-janelas-nintendo-ds)). Antes de abrir qualquer janela o launcher confere se todos têm build pronta, se nenhum perfil já está aberto e se duas janelas não abririam o mesmo perfil do mesmo jogo; a nota diz quantas janelas vão abrir e **avisa quando o PC tem menos núcleos que o dobro das janelas** (o grupo anda na velocidade da mais lenta). Abrir o grupo não muda o perfil escolhido de cada jogo. A escolha fica no `launcher.ini` (`grupo_1` a `grupo_3` e `grupo_N_perfil`). Cuidado com treinadores iguais: dois perfis de um mesmo jogo que são cópias do mesmo save funcionam na Union Room, nos concursos, no Poffin e nas trocas, mas a Funfest Mission (Black 2 e White 2) conta cópias do mesmo treinador como um participante só.
   - **Jogar em grupo pelo cabo (2 janelas):** nos jogos de Game Boy, Game Boy Color e Game Boy Advance a mesma seção tem só a **janela 2**, porque o cabo liga dois jogos. A lista traz os jogos da mesma geração com build pronta (o Yellow, que roda no motor do Color, é da geração 1) e o próprio jogo em outro perfil. As duas janelas abrem com o cabo já ligado (`--link`) e **lado a lado**, cada uma no centro da sua metade da tela (`--grupo I/N`), **no tamanho escolhido em cada jogo** ("Tamanho da janela ao abrir"): só encolhe a que não cabe na metade, para sempre sobrar um espaço entre as duas, e "Maximizada" e "Tela cheia", que esconderiam a outra, abrem no maior tamanho que cabe. Uma build criada antes disso abre no centro da tela, e a seção diz qual atualizar. Depois é só ir ao local de troca ou de batalha dentro dos jogos.
   - **Jogar em rede:** cada pessoa abre o próprio jogo, no próprio aparelho, e os jogos se acham na rede local: 2 aparelhos no Game Boy, no Color e no Advance, até 4 no DS e no 3DS. O botão abre **só este jogo**, no perfil das abas de baixo, com `--lan`; o grupo de janelas escolhido na outra seção não entra. Nas gerações 1 e 2 há também **Time Capsule em rede** (`--time-capsule`, nos dois aparelhos) e, nos jogos de DS da geração 4, **Poké Transfer em rede** (`--lan --link --receber-download`; o jogo da geração 5 abre pelo **Jogar em rede**). Uma build anterior à 3.0 não conhece `--lan`: os botões ficam apagados e a seção pede para recriar a build. Ver [conexao-entre-janelas.md](conexao-entre-janelas.md#pela-rede-local).
   - **Time Capsule:** em Red, Blue, Yellow, Gold, Silver e Crystal, a seção **Time Capsule** abre este jogo e um da outra geração já ligados pelo cabo. Escolha o jogo e o perfil da janela 2 e clique em **Abrir Time Capsule**. As janelas abrem lado a lado, como no grupo. No jogo da geração 1, fale com a atendente do cabo e escolha TRADE CENTER; no da geração 2, fale com a atendente da Time Capsule, no andar de cima do Centro Pokémon. As regras são as do jogo: a história da geração 2 precisa já ter liberado a Time Capsule, e o grupo dela não pode ter Pokémon ou golpe da geração 2, nem carta. O launcher passa às duas janelas o mesmo `--link-sock` (`link-capsula.sock`, na pasta dos pontos de encontro), então a Time Capsule não se mistura com um grupo comum aberto ao mesmo tempo; abra só uma Time Capsule por vez no mesmo computador. A escolha fica no `launcher.ini` (`capsula` e `capsula_perfil`). **Levar pela aba Transferir** faz a mesma passagem sem abrir os jogos.

### A aba Transferir

Leva Pokémon de um jogo para outro, sem passar pelo minijogo nem pelo cabo. As duas builds precisam existir, e os dois jogos precisam estar fechados. Os caminhos:

| De | Para | No aparelho era | O item que ele segura | O destino precisa ter | Não vão |
| --- | --- | --- | --- | --- | --- |
| Red, Blue, Yellow | Gold, Silver, Crystal | Time Capsule | nasce do byte de captura, como no original | a Pokédex | quem tem gravado um tipo que não é o da espécie (o jogo o recusa como estranho) |
| Gold, Silver, Crystal | Red, Blue, Yellow | Time Capsule | vai escondido e reaparece se ele voltar | a Pokédex | ovos, quem segura carta, espécies depois do Mew e golpes que a geração 1 não conhece |
| Red, Blue, Yellow, Gold, Silver, Crystal | Sun, Moon, Ultra Sun, Ultra Moon | Poké Transporter (Virtual Console) | volta para a mochila (no aparelho ele impedia a ida) | a Pokédex | ovos, quem segura carta, o Mew que não é o de distribuição, o Celebi abaixo do nível 30 e quem sabe o golpe do Odd Egg |
| Gold, Silver, Crystal | Ruby, Sapphire, Emerald, FireRed, LeafGreen | não existia: as regras são nossas | vai junto; o que a geração 3 não tem, e todo TM, volta para a mochila | a Pokédex | ovos e quem segura carta |
| Ruby, Sapphire, Emerald, FireRed, LeafGreen | Diamond, Pearl, Platinum, HeartGold, SoulSilver | Pal Park | vai junto | a Pokédex Nacional | ovos, quem sabe golpe de HM, quem segura um item que a geração 4 não tem ou recusa |
| Diamond, Pearl, Platinum, HeartGold, SoulSilver | Black, White, Black 2, White 2 | Poké Transfer | volta para a mochila | a Pokédex Nacional | ovos, quem sabe golpe de HM (a lista é a do jogo de origem), o Pichu de orelha espetada |
| Black, White, Black 2, White 2 | os oito de 3DS | Poké Transporter e Pokémon Bank | volta para a mochila | a Pokédex | ovos e o Kyurem fundido (golpe de HM pode ir) |
| X, Y, Omega Ruby, Alpha Sapphire | Sun, Moon, Ultra Sun, Ultra Moon | Pokémon Bank | volta para a mochila | a Pokédex | ovos, o Kyurem fundido e a Pikachu fantasiada |
| qualquer jogo | outro da mesma geração, ou o mesmo jogo em outro perfil | troca pelo cabo ou sem fio | vai junto | a Pokédex | quem tem espécie, forma, golpe ou item que o outro jogo não conhece; fundidos; quem segura carta (até a geração 4); a Pikachu fantasiada |

A Time Capsule, o Pal Park e o Poké Transfer de dentro dos jogos continuam funcionando; a aba é outro jeito de fazer o mesmo.

1. Escolha o jogo e o perfil de cada lado: quem manda à esquerda, quem recebe à direita (só aparecem os destinos que o jogo da esquerda alcança). Cada Pokémon aparece de frente, como em batalha ou na ficha, com as cores do brilhante quando é um; a imagem é lida da sua ROM na hora. O X e o Y não guardam esse desenho: ali o launcher desenha o modelo 3D do próprio jogo. No Game Boy a caixa tem 20 vagas em lista (ao gravar, os de baixo sobem).
2. Arraste de uma caixa para a outra. Um clique escolhe só aquele Pokémon e larga o anterior; com **Ctrl + clique** (ou Ctrl + Enter) dá para somar vários, ou tirar um deles, para irem juntos; "Escolher a caixa toda" escolhe quem pode ir; o botão do meio leva os escolhidos para as vagas livres. Segurar o arrasto sobre a seta vira a caixa.
   Quem está separado aparece como "Indo" de um lado e "Novo" do outro, e **nada é gravado ainda**: dá para rearrumar, arrastar de volta ou usar "Devolver tudo". Pelo teclado: setas, Enter para escolher, Delete para devolver.
3. **Transferir…** mostra quem vai e o que acontece com os itens, e pede a confirmação. Para uma geração mais nova **é só de ida**, como era no aparelho; dentro da mesma geração, e entre as gerações 1 e 2, dá para voltar.

O cartão do meio mostra o ícone da Poké Ball da captura ao lado do nome (com o mouse nele, o nome da bola), os tipos, a natureza, a habilidade, o item (com o ícone da sua ROM à direita do nome), o treinador, onde, em que nível e em que dia ele foi capturado (ou onde nasceu, se veio de um ovo), uma tabela com os stats, os IVs e os EVs (no Game Boy, os DVs e o esforço; em verde, o máximo, e uma seta no que a natureza aumenta e no que ela diminui) e os golpes, cada um com o símbolo e a cor do tipo. "O que muda" lista tudo o que a transferência altera naquele Pokémon e, no fim, o que continua igual. Ao lado do nome "Ovo" fica o ícone pequeno da espécie que está nele, e com o mouse nesse ícone aparece o nome dela; o cartão mostra o que o save já guarda nele: gênero, brilho, tipos, natureza, habilidade, IVs, golpes, bola, de onde ele veio e uns quantos passos faltam para chocar (pelo contador do ovo, sem descontar habilidades como a Flame Body). No cartão, a ampliação da imagem é a mesma para todos os Pokémon do jogo. Com o mouse parado num Pokémon da caixa, um quadro mostra o resumo dele. Quem veio de outra região mostra a região, porque a ROM só tem o nome dos lugares do próprio jogo; e as gerações 1 e 2 não guardam a bola, e delas só o Crystal guarda o lugar; nos outros jogos aparece "Sem registro". As regras são as do original, menos o minijogo, o limite de seis por vez e a espera:

- quem não pode ir aparece com o fundo vermelho e o símbolo de bloqueio, e o cartão e o quadro do mouse dizem o motivo;
- quando o item volta para a mochila e ela está cheia, o Pokémon não vai (o item nunca é apagado); no Gold, Silver e Crystal, antes disso, o item vai para o PC do jogador;
- quem veio da geração 4 para a 5 continua com o nome em maiúsculas (METAPOD), como no jogo de verdade; ao ir para o 3DS, sem apelido, ele passa a ser Metapod, e o cartão explica isso, porque ele só mostra o nome da espécie;
- entre as gerações 1 e 2, quem evolui por troca (Kadabra, Machoke, Graveler e Haunter) **chega evoluído**, como na troca de verdade; a Everstone segura a evolução só na chegada à geração 2;
- das gerações 1 e 2 para a 7, ele ganha natureza e habilidade, o potencial é refeito e a experiência volta ao começo do nível; o cartão mostra antes o que ele vai ganhar;
- da geração 2 para a 3, ele também ganha natureza e habilidade, mas o nível e a experiência ficam como estão; cada IV é o dobro do DV mais 1, os EVs começam do zero e o lugar de captura aparece como o de uma troca;
- entre jogos da mesma geração o Pokémon **só muda de lugar**: até a geração 5 nada muda nele, o ovo pode ir, e quem evolui por troca não evolui. No 3DS, que guarda quem está com o Pokémon, passa a constar o novo treinador e a amizade com ele começa do zero; se ele volta para o dono original, vale a que tinha com o dono. O cristal Z fica na mochila de onde o Pokémon saiu;
- o Ruby e o Sapphire ligam a Pokédex Nacional quando chega o primeiro Pokémon de fora de Hoenn; o FireRed, o LeafGreen e o Emerald só recebem esses depois que a história a libera;
- do GBA para o DS e da geração 4 para a 5, a amizade recomeça em 70 e o lugar de encontro passa a ser o Pal Park ou o Poké Transfer, com a data de hoje, como nos jogos.

**O que protege os saves.** Os dois ficam travados durante a gravação, e antes de tudo cada um é copiado ao lado, com a data no nome e o final `.bak` (as cópias ficam; apague-as quando quiser). O de quem recebe é gravado e relido primeiro, e só depois
o de quem manda muda. Se o computador cair no meio, o pior caso é o Pokémon ficar nos dois jogos, nunca em nenhum. Se um dos saves mudar por fora enquanto a aba está aberta, ela o relê e desfaz a lista.

Os jogos e perfis escolhidos ficam no `launcher.ini` (`transferir_de`, `transferir_para` e os `_perfil`). Como a conversão foi provada está em
[levantamento-conexao-3ds-2026-12-24.md](levantamento-conexao-3ds-2026-12-24.md#34-conversão-provada-fase-1-24122026) (DS para 3DS) e nas seções 3.6 (GBA para DS e geração 4 para 5), 3.7 (gerações 1 e 2), 3.8 (gerações 1 e 2 para a 7), 3.11 (geração 6 para 7 e mesma geração) e 3.12 (geração 2 para 3) do mesmo documento.

**Com o controle.** O launcher inteiro se usa com um controle (Xbox, PlayStation ou outro que a SDL reconheça), menos digitar (a busca e a confirmação de apagar saves) e escolher arquivos e pastas, que ficam com o teclado e o mouse:

| Controle | No launcher |
| --- | --- |
| Direcional ou analógico esquerdo | anda entre os itens; segurado, continua andando |
| Botão de baixo (A / Cruz) | escolhe; num jogo da lista, abre o jogo e leva ao botão principal dele (Jogar, Criar build...) |
| Botão da direita (B / Círculo) | volta: fecha o diálogo ou o menu, desfaz a escolha de Pokémon ou volta ao jogo na lista |
| Botão da esquerda (X / Quadrado) | na aba Transferir, leva os Pokémon escolhidos (ou o do contorno) e devolve um já separado |
| LB e RB (L1 e R1) | trocam entre Jogos e Transferir |
| LT e RT (L2 e R2) | trocam o perfil; na aba Transferir, a caixa do lado do contorno |
| Start (Options) | joga o jogo do contorno ou, fora da lista, o escolhido |
| Analógico direito | rola a lista, o painel, o cartão do Pokémon ou os textos do Sobre |

O item da vez tem um contorno, que some quando o mouse volta a ser usado; o primeiro toque no controle só o mostra. O controle só vale com a janela do launcher em uso: ao abrir um jogo, o launcher o solta, e um botão que já vinha apertado de outra janela não conta.
Na aba Jogos, para cima e para baixo vão de linha em linha, sem pular nenhuma: o alto do painel, cada seção (fechada ou aberta) e o que há dentro dela, os perfis, os botões e o rodapé. Para os lados, vai-se ao vizinho da mesma linha; da lista para a direita entra-se no painel, e do painel para a esquerda volta-se ao jogo.
Num título de seção, o botão de baixo a abre ou fecha sem mexer nas outras. O que só aparecia com o mouse parado em cima de um botão ou da etiqueta "Com aviso" aparece também com o contorno nele.
A leitura está em `launcher/ui/pad.cpp`, e o que cada botão faz, em `View::pad_frame`, `View::pad_step` (o direcional na aba Jogos; na Transferir, nos menus e nos diálogos quem anda é a ImGui) e `View::handle_pad`.

Atalhos do teclado: Ctrl+1 e Ctrl+2 trocam de aba; na aba Jogos, Ctrl+O escolhe a ROM, Ctrl+B cria a build, Ctrl+F busca, Tab e setas navegam, Esc fecha. O menu (canto superior direito)
tem o idioma (inglês ou português do Brasil), a opção de minimizar o launcher enquanto o jogo roda (no Windows ele só se minimiza quando a janela do jogo já apareceu, para o jogo não abrir atrás de outro programa) e o acesso ao `launcher.ini`. **Sobre** (rodapé)
mostra a versão e, em "Ver os textos das licenças", a licença do projeto (GPL-3.0 ou posterior) e os avisos dos componentes de terceiros que o programa leva dentro
(o mesmo texto de [THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md), embutido no executável para o arquivo único continuar completo). O Sobre traz também o aviso legal: o projeto é independente, *Pokémon* e os nomes dos jogos são marcas dos seus donos, e o executável que o launcher monta leva a sua ROM dentro, então é para uso seu e não se compartilha.

## O que fica no disco

| | Caminho padrão | Pasta escolhida |
| --- | --- | --- |
| Executável e atalho `<Nome>.lnk` (abre o primeiro perfil livre, `--perfil auto`) | `%LOCALAPPDATA%\ROM-Capsule\games\<Nome>\` (Linux: `~/.local/share/rom-capsule/games/<Nome>/`) | `<Pasta>/<Nome>/` |
| Saves (`<id>.sav`, `<id>-perfilN.sav` e as travas `.lock`) | onde o motor sempre os pôs: `%APPDATA%\<jogo>-native` (Linux: `~/.local/share/<jogo>-native`) | `<Pasta>/<Nome>/saves/` |
| Configurações (`settings.cfg`) | junto dos saves | `<Pasta>/<Nome>/` |
| ROM extraída (`<Nome>.<ext>` e o `.rom-id` escondido) | `%LOCALAPPDATA%\<jogo>-native` | `<Pasta>/<Nome>/rom/` |
| Estado do launcher | `%APPDATA%\rom-capsule-launcher\launcher.ini` (Linux: `~/.config/rom-capsule-launcher/`) | |

Ao escolher uma pasta (Procurar, ou confirmar o campo), o launcher **adota a build que já estiver lá**: se o executável do jogo (`<pasta>/<Nome>/<Jogo>.exe`) tem a mesma ROM, o estado fica pronto, sem recriar; se o motor dele não é o deste launcher, ou os dados dele ficam em outro lugar (uma build do caminho padrão, por exemplo), fica "desatualizada", e Atualizar build resolve. Se a pasta escolhida é a do próprio jogo (o nome é exatamente o do jogo, como `Pokémon Blue`, mesmo vazia), vale a pasta de cima; o nome tem de bater inclusive no acento, porque faz parte do caminho (o Windows ignora só maiúsculas). A build anterior não é apagada nem copiada: continua no disco, mas deixa de ser a do jogo. A conferência da ROM de dentro compara o tamanho e os primeiros 64 KiB com a ROM escolhida (não o SHA-1 inteiro).
Na pasta escolhida o jogo é portátil: dá para mover a pasta `<Nome>` inteira. O atalho é refeito pelo próprio jogo a cada abertura, então
continua valendo depois de mover. Trocar de pasta **copia** os saves (nunca move, nunca sobrescreve sem perguntar; se os dois lados têm um save
com o mesmo nome, o launcher pergunta e, ao substituir, guarda um `.bak-AAAAMMDD`). Remover uma build apaga o executável e os atalhos (a ROM está dentro do
executável, e sobras de builds antigas também saem); os saves só saem se você marcar a caixa e digitar o nome do jogo. A sua ROM original nunca é tocada.

## Como funciona por dentro

Um executável de jogo é `[motor][ROM][configuração][trailer]`: o trailer (formato em [`common/src/packfmt.h`](../common/src/packfmt.h)) diz o
tamanho da ROM, o id dela e onde guardar os dados. Ao abrir, o motor passa a si mesmo como ROM, com `--rom-offset` e `--rom-size`, e `--save` e `--config`
ao jogo: a ROM é lida de dentro do executável, sem extrair nada nem deixar uma segunda cópia no disco. "Criar build" é então copiar o motor, copiar a ROM (calculando o SHA-256) e gravar o
trailer: não precisa de compilador na máquina. O núcleo em C (`launcher/core`, sem janela) tem tudo isso; a interface (`launcher/ui`) só o
chama. A ferramenta `pkn-pack` (`make -C launcher all`) faz o mesmo na linha de comando.

## Compilar e testar

```sh
make -j6 stubs-windows        # (ou stubs-linux) os motores dos 28 jogos
make launcher-windows         # build/launcher/RomCapsuleLauncher.exe (para com erro se algum motor for mais velho que o código dele: rode antes o stubs-windows)
make launcher-appimage        # no contêiner de launcher/docker
make launcher-test            # o núcleo, com a transferência em ROMs e saves sintéticos (queda em cada passo da gravação, saves danificados)
make launcher-ui-test         # a interface sem janela, com ROMs sintéticas (inclusive de DS) e entrada sintética: 1.061 verificações no Windows, em 8 partes ao mesmo tempo (`launcher/tests/ui-partes.sh`; `PKN_SELFTEST_PARTES` escolhe uma), entre elas o passo 4, o grupo pelo cabo, a Time Capsule, a aba Transferir e o controle (um controle virtual da SDL, que passa por cada item clicável das duas abas, dos menus e dos diálogos, em 129 telas em português e 67 em inglês; a lista de itens vem da própria tela) (os jogos dela são montados por `pkm_test --montar`)
make launcher-ui-shots        # as capturas de cada estado (PKN_SHOTS_LANG=en para inglês; PKN_TRANSF_REAL=<pasta com lista.txt> fotografa a aba Transferir com cópias de verdade)
```

A versão vem do arquivo `VERSION` da raiz, que o launcher (janela "Sobre" e recursos do `.exe`) e os motores (menu do jogo e log da sessão)
leem. Numa release, passe a etiqueta como `BUILD_ID` aos dois passos, para que a compilação mostrada seja ela e não o `git describe`:
`make -j6 stubs-windows BUILD_ID=v2.3` e `make launcher-windows BUILD_ID=v2.3` (e o mesmo com `stubs-linux` e `launcher-appimage`).

O `common/scripts/ci.sh` tem a etapa `launcher` (e `CI_LAUNCHER_PACOTE=1` monta os pacotes). A interface não conversa com leitores de tela
(limitação da Dear ImGui). Os executáveis não são assinados: o SmartScreen do Windows pode avisar na primeira vez ("Mais informações", "Executar
assim mesmo"); nunca se usa UPX nem ofuscação, e os recursos do `.exe` (ícone, versão, manifesto) ficam em `launcher/assets`.
