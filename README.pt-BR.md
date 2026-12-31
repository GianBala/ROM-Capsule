<div align="center">

# ROM Capsule

**Os jogos de Pokémon encapsulados: um executável independente por jogo, com a sua ROM dentro.**

[English](README.md) · **Português (Brasil)**

</div>

O ROM Capsule roda os jogos de Pokémon de Game Boy, Game Boy Color, Game Boy Advance, Nintendo DS e Nintendo 3DS no Windows e no Linux. Um
launcher pequeno transforma **a sua própria ROM** num executável independente para cada jogo: é só abrir e jogar, com saves próprios,
quatro perfis independentes e nenhum emulador para instalar ou configurar.

> **Nenhuma ROM vem junto, e nenhuma é baixada.** Você precisa de uma cópia obtida legalmente de cada jogo que quiser jogar. É um
> projeto independente, feito por hobby: não tem relação com a Nintendo, a Game Freak, a Creatures nem a The Pokémon Company, e
> *Pokémon* é marca registrada dos seus donos.

## O que torna o projeto diferente

### Troque Pokémon entre os seus jogos, quase sem configurar

Abra um jogo duas vezes, ou dois jogos da mesma geração, e as duas janelas se comportam como dois consoles ligados por um cabo link. Não há
um segundo emulador para parear, rede para configurar nem porta para abrir: as janelas conversam por um soquete local, no seu próprio computador.

1. **Abra o jogo e abra de novo.** O atalho adaptativo dá à segunda janela o próximo perfil livre sozinho, então ela começa como o perfil 2,
   com o save dela (ou escolha o perfil 2 no launcher).
2. **Ligue o cabo.** Em cada janela, aperte `Esc` (o menu abre em inglês: o item **Language** passa para português) e ligue **Cabo link**. O título da janela mostra se ela está aguardando ou já conectada ao
   outro jogo.
3. **Entre no Cable Club** (ou na sala de troca) nas duas janelas e troque exatamente como nos consoles de verdade.

| Geração | Jogos que trocam entre si |
| --- | --- |
| Game Boy | Red, Blue, Yellow |
| Game Boy Color | Gold, Silver, Crystal |
| Game Boy Advance | Ruby, Sapphire, Emerald, FireRed, LeafGreen |
| Nintendo DS, quarta geração | Diamond, Pearl, Platinum, HeartGold, SoulSilver |
| Nintendo DS, quinta geração | Black, White, Black 2, White 2 |
| Nintendo 3DS, sexta geração | X, Y, Omega Ruby, Alpha Sapphire |
| Nintendo 3DS, sétima geração | Sun, Moon, Ultra Sun, Ultra Moon |

Qualquer par dentro de uma geração funciona, inclusive o mesmo jogo duas vezes (Red ↔ Blue, Yellow ↔ Yellow, Ruby ↔ FireRed...), e a Time
Capsule entre a primeira e a segunda geração também. No launcher, **Jogar em grupo** e
**Time Capsule** abrem os dois jogos com o cabo já ligado. Cada par até o DS foi testado trocando na tela, com ROMs de
verdade, e cada par de Game Boy, Color e Game Boy Advance também batalhando pelo cabo: veja
[a verificação](docs/conexao-entre-janelas.md).

### Jogue junto no DS, com até quatro janelas

O DS não tem cabo: as janelas conversam por um chip de Wi-Fi local emulado. Ligue **Sem fio local** no menu de cada janela, ou use
**Jogar em grupo** no launcher, que abre de 2 a 4 janelas da mesma geração já conectadas e lado a lado na tela (jogos diferentes podem
estar todos no perfil 1; o mesmo jogo duas vezes pede perfis diferentes). Conferido na tela, com ROMs de verdade:

- **Union Room** nas duas gerações, com 2, 3 e 4 janelas: troca e batalha em todos os pares de jogos, o Spin Trade e, na quarta
  geração, o bate-papo.
- **Atividades em grupo** com até quatro janelas: Multi Battle (quarta geração) e Battles for four (quinta), o Link Pokéathlon
  (HeartGold e SoulSilver), Poffin e Super Contests (Diamond, Pearl e Platinum), a entrada numa Funfest Mission e o **Xtransceiver**,
  com chamadas e minijogos (Black 2 e White 2; registre os amigos pelo Friend Code e salve o jogo pelo menu antes de chamar).
- **Infravermelho da quinta geração** (C-Gear > IR): troca, batalha, Friend Code e Feeling Check.
- **Pal Park e Poké Transfer**: um jogo de quarta geração pode usar um jogo de Game Boy Advance como cartucho e migrar Pokémon do save
  de verdade dele (com cópia de segurança antes da primeira gravação), e um jogo de quinta geração pode receber Pokémon pelo Poké
  Transfer. O launcher prepara os dois.

Quase tudo isso foi conferido por roteiros de teste automáticos, mais uma rodada manual com o launcher; a Funfest Mission foi iniciada,
mas não jogada até o fim. Não são simulados: rede de verdade, o Pokéwalker e a Wi-Fi Connection. Detalhes e o que foi verificado:
[a conexão do DS](docs/conexao-entre-janelas.md#nintendo-ds).

### Jogue junto no 3DS também, até nos modos online

Ligue **Sem fio local** em cada janela (ou use **Jogar em grupo**, de 2 a 4 janelas). Os jogos da mesma geração se veem pelo sem fio local, pelo
infravermelho (sexta geração), pelo StreetPass e pelo modo **internet** dos próprios jogos, que o programa mesmo atende para as janelas abertas
no seu computador; nada sai dele. Trocas, batalhas, Wonder Trade, GTS, Battle Spot, vídeos de batalha e missões da Festival Plaza foram jogados com os
jogos de verdade e saves de teste: veja [a conexão do 3DS](docs/conexao-entre-janelas.md#nintendo-3ds-x-a-ultra-moon).

### Leve Pokémon de um jogo para outro no launcher

A aba **Transferir** leva Pokémon entre as caixas de duas builds suas, arrastando, sem minijogo nem segunda janela: dentro da mesma geração e do
Game Boy até o 3DS (1 ↔ 2, 1 e 2 → 7, 2 → 3, 3 → 4, 4 → 5, 5 → 6 e 7, 6 → 7). Cada Pokémon aparece com os stats, os golpes, os IVs e os EVs. Para uma
geração mais nova é só de ida, como era nos consoles, e os dois saves são copiados antes da primeira gravação.

### Quatro perfis por jogo, e saves que não se corrompem

Cada jogo tem quatro perfis independentes, cada um com o seu save e sem uma segunda cópia do jogo. Abrir um save que já está aberto em outra
janela é recusado com uma mensagem que explica como usar outro perfil, e os saves são gravados de forma atômica (arquivo temporário,
`fsync`, renomeação), então uma queda ou um disco cheio nunca deixa um save pela metade.

### E também

- **Medido contra as referências, não presumido.** Cada motor foi comparado pixel a pixel com a sua referência (mGBA para Game Boy, Color e
  Game Boy Advance; melonDS para o DS): nas cenas medidas dos 20 jogos em novembro de 2026, 0,00% dos pixels diferem. O
  [relatório](docs/conformidade-2026-11-11.md) separa o que foi medido do que não foi verificado.
- **Turbo e câmera lenta com som que acompanha.** De 0,1x a 16x (2x por padrão), mais um modo de velocidade máxima; por padrão o som é
  esticado no tempo mantendo o tom (entre 0,25x e 4x), ou pode acompanhar a velocidade (mais agudo ou mais grave) ou ficar mudo.
- **Controles sem complicação.** Até quatro ao mesmo tempo, ligados ou desligados com o jogo rodando, com remapeamento completo de teclado e
  controle.
- **3D em alta resolução.** Os jogos de DS e de 3DS são desenhados acima da resolução do console (ligada por padrão; dá para desligar no menu).
- **Movimento mais suave, se você quiser.** O **Quadro extra**, opcional (desligado por padrão), transforma em 60 as 30 imagens por segundo dos jogos de
  Game Boy, Color, DS e 3DS, e os monitores G-Sync e FreeSync são acompanhados no Windows.
- **A imagem do seu jeito.** Ampliação inteira ou fracionária, um filtro "nítido suave" que mantém os pixels firmes sem tamanhos desiguais e
  tela cheia no `F11`. No DS: três disposições de tela (empilhadas, lado a lado, tela grande), troca das telas e o mouse como caneta onde a
  tela de toque estiver desenhada.
- **Um relógio de jogo que você controla.** Os jogos que têm relógio (Gold, Silver, Crystal, Ruby, Sapphire, Emerald e todos os de DS)
  podem seguir o computador ou manter um horário fixo que continua andando.
- **Software livre.** GPL-3.0 ou posterior, com o código-fonte de cada release na etiqueta correspondente.

## Os jogos

| Console | Jogos | Motor | Estado |
| --- | --- | --- | --- |
| Game Boy | Red, Blue, Yellow | `systems/gb` | jogável |
| Game Boy Color | Gold, Silver, Crystal | `systems/gbc` | jogável |
| Game Boy Advance | FireRed, LeafGreen, Ruby, Sapphire, Emerald | `systems/gba` | jogável |
| Nintendo DS | Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2, White 2 | `systems/nds` | jogável |
| Nintendo 3DS | X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun, Ultra Moon | `systems/3ds` | jogável, e o motor mais novo: cada jogo foi levado da abertura ao mundo, salvo e continuado, mas nenhuma história foi jogada até o fim ([o que foi conferido, jogo a jogo](docs/jogos.md#painel-de-status-do-3ds-23122026)) |

Todos os jogos jogáveis têm: teclado e controle com remapeamento, menu no jogo (Esc, ou R3 no controle), turbo e câmera lenta, volume, quatro perfis por
jogo com trava do save, relógio configurável (nos jogos que têm relógio) e modo sem janela para testes. Game Boy, Game Boy Color e
Game Boy Advance também têm cabo link entre duas janelas (trocas e batalhas); o DS e o 3DS têm as duas telas, o mouse como caneta e a
conexão sem fio descrita acima.

## Início rápido: o launcher

1. Baixe o launcher do seu sistema na [página de releases](https://github.com/GianBala/ROM-Capsule/releases) (`RomCapsuleLauncher.exe` no Windows, `RomCapsuleLauncher-x86_64.AppImage` no Linux). É um
   arquivo só e não precisa de nada instalado.
2. Escolha um jogo à esquerda e **selecione a sua ROM**. O launcher confere o arquivo pelo conteúdo e recusa uma ROM de outro jogo.
3. Aperte **Criar build**. Poucos segundos depois aparece o **Jogar**, com uma aba para cada um dos quatro perfis.

O que o launcher faz por você:

- **Valida a ROM** (cópia verificada, outra região ou revisão com aviso, jogo errado, danificada, compactada) antes de montar.
- **Monta um executável por jogo** e o mantém organizado na própria pasta: o executável, um atalho adaptativo que abre o primeiro
  perfil livre (abra duas vezes para jogar com duas janelas) e, se você escolher a sua pasta, `saves/` e `settings.cfg` ao lado,
  para o jogo inteiro poder ser movido como uma pasta só. A ROM é lida de dentro do executável: nunca é extraída, então não existe uma
  segunda cópia dela no seu disco.
- **Adota a build que já existe**: apontar um jogo para uma pasta que já tem o executável dele usa esse executável em vez de montar de novo.
- **Abre os jogos já conectados** (Jogar em grupo): mais um jogo da mesma geração no Game Boy, no Color e no Game Boy Advance, ou até
  três no DS e no 3DS, lado a lado, cada um com o seu perfil.
- **Abre a Time Capsule**: um jogo da primeira geração e um da segunda, ligados pelo cabo, prontos para trocar.
- **Prepara o Pal Park e o Poké Transfer** nos jogos de DS de quarta geração: escolhe o cartucho de Game Boy Advance (e qual perfil dele)
  ou abre o jogo que envia Pokémon para um de quinta geração.
- **Cria atalhos** na área de trabalho e no menu, se você quiser.
- **Protege os seus saves**: trocar de pasta copia os saves em vez de movê-los, e remover uma build nunca apaga os saves sem você pedir.
- **Fala inglês e português do Brasil** (menu → Idioma; o padrão é o inglês) e tem temas claro e escuro.

Onde ficam as coisas no caminho padrão: o executável e o atalho em `%LOCALAPPDATA%\ROM-Capsule\games\<Jogo>\` (Linux:
`~/.local/share/rom-capsule/games/<Jogo>/`); os saves, as configurações e o log da sessão na pasta de dados de cada jogo que o motor
sempre usou, dentro de `%APPDATA%` no Windows e de `~/.local/share` no Linux. O **Explorar arquivos** abre essa pasta.

## Compilar a partir do código

Você precisa de `make`, um compilador C, Python 3 e SDL2. O launcher precisa também de um compilador C++, CMake, Ninja e curl: a primeira
compilação dele baixa a SDL 3 (com o SHA-256 conferido) e a compila estática. No Windows use o shell MSYS2 MINGW64; no Linux, a imagem
Docker de `launcher/docker` compila tudo com uma glibc antiga, para o resultado rodar nas distribuições atuais.

```sh
# um jogo a partir do código, para desenvolver (a ROM fica em games/Pokemon-Red/rom/, nunca versionada)
cp "Pokemon - Red Version.gb" games/Pokemon-Red/rom/
make GAME=Red run

# o executável independente de um jogo
make GAME=Red windows        # games/Pokemon-Red/dist/PokemonRed.exe
make GAME=Red appimage       # games/Pokemon-Red/dist/PokemonRed.AppImage

# o launcher (leva dentro os motores de todos os jogos)
make -j6 stubs-windows       # os motores (stubs-linux no Linux)
make launcher-windows        # build/launcher/RomCapsuleLauncher.exe
make launcher-appimage       # build/launcher/RomCapsuleLauncher-x86_64.AppImage (dentro da imagem Docker)
```

Testes (nenhum usa ROM comercial):

| Comando | O que confere |
| --- | --- |
| `make test` | os testes de unidade e de comportamento dos motores (`SYS=nds` para um só) |
| `make test-roms` | ROMs de teste de terceiros (Mooneye, Blargg, acid2…), baixadas com o SHA-256 conferido |
| `make launcher-test` | o núcleo do launcher: identificação de ROM, montagem do executável, saves, atalhos |
| `make launcher-ui-test` | a interface do launcher, comandada sem janela por entrada sintética |
| `make docs-check` | os links, as âncoras e as tabelas da documentação |
| `common/scripts/ci.sh` | tudo isso num comando, para integração contínua |

## Estrutura do repositório

```
games/Pokemon-<Jogo>/   só o que é do jogo: game.conf e os seus recursos (rom/, build/ e dist/ ficam fora do git)
systems/<console>/      um motor de emulação por console: gb, gbc, gba, nds, 3ds
common/                 tudo o que não depende do console: janela, entrada, menu, configurações, relógio, link, empacotamento
launcher/               o launcher: núcleo em C, interface Dear ImGui, testes, empacotamento
docs/                   a documentação (em português por enquanto)
```

Um defeito do motor se corrige uma vez em `systems/<console>/src` e vale para todos os jogos do console; um defeito do menu, das
configurações, do relógio ou do link se corrige uma vez em `common/src` e vale para todos.

## Documentação

A documentação completa está em [`docs/`](docs/README.md), por enquanto em português: a [visão geral](docs/visao-geral.md), a
[arquitetura](docs/arquitetura.md), uma [página por jogo](docs/jogos.md) e [por console](docs/sistemas/), a abordagem de
[testes e verificação](docs/testes-e-verificacao.md), as [decisões](docs/decisoes.md) do projeto e as
[limitações conhecidas](docs/limitacoes-e-futuro.md). Traduzi-la é uma ótima primeira contribuição.

## Como testar e relatar defeitos

Achou algo errado? [Abra uma issue](https://github.com/GianBala/ROM-Capsule/issues/new/choose), em português ou inglês. O formulário
pede:

- **A versão**: aperte `Esc` no jogo; a linha abaixo dos itens do menu a mostra (por exemplo `ROM Capsule 3.0`). É a versão
  do launcher que montou aquele jogo; a do próprio launcher fica em **Sobre**.
- **O log da sessão**: um jogo aberto pelo launcher ou pelo atalho grava `<jogo>.log` ao lado do save (`pokemon-red.log`, e
  `pokemon-red-perfil2.log` no perfil 2). No launcher, selecione o jogo e clique em **Explorar arquivos**. Copie-o antes de abrir o jogo de
  novo: cada sessão começa um log novo.
- **Capturas de tela ou um vídeo curto**, e o save (`.sav`, num `.zip`) quando o problema depende de onde você está no jogo.

**Nunca anexe uma ROM nem um executável montado pelo launcher**: eles contêm o jogo. Problemas de segurança vão pelo
[SECURITY.md](SECURITY.md), não por issues públicas.

### Limitações conhecidas

- Windows 10 (1803 ou mais novo) e 11, e Linux, em x86-64. Sem macOS.
- Jogar com outras pessoas (cabo link, sem fio e infravermelho do DS e do 3DS) funciona entre janelas do mesmo computador ou entre aparelhos da mesma rede local (**Jogar em rede**, no launcher): 2 aparelhos no Game Boy, Color e Advance, até 4 no DS e no 3DS. Pela internet, não. O Pal Park só funciona num computador só.
- Sem serviços online: a Wi-Fi Connection (GTS, batalhas online, Global Link), o Pokéwalker e redes sem fio de verdade não são simulados.
- 3DS: a ROM precisa ser uma imagem `.3ds`/`.cci` descriptografada; sem 3D estereoscópico e sem conversa por voz. O sem fio local, o infravermelho, o StreetPass e os modos online só funcionam entre janelas do mesmo computador ou aparelhos da mesma rede local. É o
  motor mais pesado: pede um processador com vários núcleos rápidos (as medidas estão na [página do 3DS](docs/sistemas/nintendo-3ds.md#tempo-por-quadro)).
- Os executáveis não são assinados, então o SmartScreen do Windows pode avisar na primeira vez (**Mais informações** → **Executar
  assim mesmo**). No Linux, torne o AppImage executável; se ele não abrir (algumas distribuições não têm o FUSE), rode-o com
  `--appimage-extract-and-run`.

## Contribuir

Correções, ROMs de teste novas e traduções também são bem-vindas. Leia antes as [regras de manutenção](docs/manutencao.md): ROMs,
executáveis e saves nunca são versionados, e uma mudança num motor deve manter `make test` e `make test-roms` passando. Ao contribuir,
você concorda que o seu trabalho seja distribuído sob a licença abaixo.

## Aviso legal

O código e a documentação deste projeto usam a [GNU General Public License, versão 3 ou (a seu critério) qualquer versão
posterior](LICENSE). Parte do motor 3D do Nintendo DS (`systems/nds/src/gpu3d.c`) deriva do [melonDS](https://github.com/melonDS-emu/melonDS)
(GPL-3.0 ou posterior) e traz os avisos dele. Os programas que o projeto produz também levam software de terceiros, cujos avisos estão em
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) (em inglês) e dentro do launcher (Sobre → Ver os textos das licenças). O código-fonte de cada
versão é a etiqueta (tag) correspondente deste repositório.

A licença cobre só o código do projeto. *Pokémon*, os nomes dos jogos e a arte dos jogos pertencem aos seus donos e não estão cobertos
por ela (seção 9 dos avisos).

**A sua ROM continua sendo sua, e o executável que a guarda também.** Todo executável que o launcher monta leva a sua ROM dentro, então
é para uso seu. Não o envie nem o compartilhe: compartilhe o launcher e deixe cada pessoa montar o seu a partir da própria cópia.
