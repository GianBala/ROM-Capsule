# Os 20 jogos

Cada jogo é uma pasta `Pokemon-<Jogo>/` com a identidade (`game.conf`), o ícone, a ROM (fora do git) e o AppImage gerado. O código é do
sistema ([sistemas/](sistemas/)). Esta página reúne a identidade, o que o cartucho exige e o que foi e não foi verificado em cada jogo.

## Identidade

| Jogo | `GAME` | Sistema | ID da janela | Pasta de dados | Binário | AppImage |
| --- | --- | --- | --- | --- | --- | --- |
| Pokémon Red | Red | gb | `pokemon-red` | `pokered-native` | `pokered` | `PokemonRed.AppImage` |
| Pokémon Blue | Blue | gb | `pokemon-blue` | `pokeblue-native` | `pokeblue` | `PokemonBlue.AppImage` |
| Pokémon Yellow | Yellow | gbc | `pokemon-yellow` | `pokeyellow-native` | `pokeyellow` | `PokemonYellow.AppImage` |
| Pokémon Gold | Gold | gbc | `pokemon-gold` | `pokegold-native` | `pokegold` | `PokemonGold.AppImage` |
| Pokémon Silver | Silver | gbc | `pokemon-silver` | `pokesilver-native` | `pokesilver` | `PokemonSilver.AppImage` |
| Pokémon Crystal | Crystal | gbc | `pokemon-crystal` | `pokecrystal-native` | `pokecrystal` | `PokemonCrystal.AppImage` |
| Pokémon FireRed | FireRed | gba | `pokemon-firered` | `pokefirered-native` | `pokefirered` | `PokemonFireRed.AppImage` |
| Pokémon LeafGreen | LeafGreen | gba | `pokemon-leafgreen` | `pokeleafgreen-native` | `pokeleafgreen` | `PokemonLeafGreen.AppImage` |
| Pokémon Ruby | Ruby | gba | `pokemon-ruby` | `pokeruby-native` | `pokeruby` | `PokemonRuby.AppImage` |
| Pokémon Sapphire | Sapphire | gba | `pokemon-sapphire` | `pokesapphire-native` | `pokesapphire` | `PokemonSapphire.AppImage` |
| Pokémon Emerald | Emerald | gba | `pokemon-emerald` | `pokeemerald-native` | `pokeemerald` | `PokemonEmerald.AppImage` |
| Pokémon Diamond | Diamond | nds | `pokemon-diamond` | `pokediamond-native` | `pokediamond` | `PokemonDiamond.AppImage` |
| Pokémon Pearl | Pearl | nds | `pokemon-pearl` | `pokepearl-native` | `pokepearl` | `PokemonPearl.AppImage` |
| Pokémon Platinum | Platinum | nds | `pokemon-platinum` | `pokeplatinum-native` | `pokeplatinum` | `PokemonPlatinum.AppImage` |
| Pokémon HeartGold | HeartGold | nds | `pokemon-heartgold` | `pokeheartgold-native` | `pokeheartgold` | `PokemonHeartGold.AppImage` |
| Pokémon SoulSilver | SoulSilver | nds | `pokemon-soulsilver` | `pokesoulsilver-native` | `pokesoulsilver` | `PokemonSoulSilver.AppImage` |
| Pokémon Black | Black | nds | `pokemon-black` | `pokeblack-native` | `pokeblack` | `PokemonBlack.AppImage` |
| Pokémon White | White | nds | `pokemon-white` | `pokewhite-native` | `pokewhite` | `PokemonWhite.AppImage` |
| Pokémon Black 2 | Black2 | nds | `pokemon-black2` | `pokeblack2-native` | `pokeblack2` | `PokemonBlack2.AppImage` |
| Pokémon White 2 | White2 | nds | `pokemon-white2` | `pokewhite2-native` | `pokewhite2` | `PokemonWhite2.AppImage` |

Os campos `ID`, `DIR` e `APPIMAGE` existem desde as primeiras versões e **não podem mudar** sem quebrar saves e atalhos (regras em
[construcao-e-empacotamento.md](construcao-e-empacotamento.md#o-arquivo-gameconf)).

## Os jogos de 3DS (em construção)

Os 8 jogos de 3DS (X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun e Ultra Moon) têm a pasta, o `game.conf`, o ícone e a ROM conferida (`SYSTEM=3ds`) e,
desde 29/10/2026, **abrem no motor, passam da seleção de idioma, gravam o save e chegam à primeira cena, mas nenhum passa dela** (e a música sai muda: falta o
decodificador de AAC). **Ainda não há AppImage deles; o `.exe` do Windows existe (`make windows-exes-3ds`, a ROM é lida de dentro do arquivo) e foi testado com o X e o Sun.** As fichas estão na seção "Nintendo 3DS" abaixo; a lista do que falta está em
[sistemas/nintendo-3ds-pendencias.md](sistemas/nintendo-3ds-pendencias.md), e identidade, tamanhos e o resto em [sistemas/nintendo-3ds.md](sistemas/nintendo-3ds.md#os-jogos).
As seções de identidade, de ROMs e de critérios valem para os 20 jogos dos outros sistemas; os de 3DS têm a ficha própria abaixo.

## As ROMs usadas

As ROMs são do usuário e não fazem parte do projeto. As somas SHA-1 abaixo identificam as cópias que foram usadas na construção e nos testes
(os testes não dependem delas, mas as capturas de referência em [referencia/SHA256SUMS](referencia/SHA256SUMS) só batem com estas).

| Jogo | Arquivo da ROM (`rom/`) | Tamanho | SHA-1 |
| --- | --- | --- | --- |
| Pokémon Red | `Pokemon - Red Version.gb` | 1 MiB | `ea9bcae617fdf159b045185467ae58b2e4a48b9a` |
| Pokémon Blue | `Pokemon - Blue Version.gb` | 1 MiB | `d7037c83e1ae5b39bde3c30787637ba1d4c48ce2` |
| Pokémon Yellow | `Pokemon - Yellow Version.gb` | 1 MiB | `cc7d03262ebfaf2f06772c1a480c7d9d5f4a38e1` |
| Pokémon Gold | `Pokemon - Gold Version.gbc` | 2 MiB | `d8b8a3600a465308c9953dfa04f0081c05bdcb94` |
| Pokémon Silver | `Pokemon - Silver Version.gbc` | 2 MiB | `49b163f7e57702bc939d642a18f591de55d92dae` |
| Pokémon Crystal | `Pokemon - Crystal Version.gbc` | 2 MiB | `f2f52230b536214ef7c9924f483392993e226cfb` |
| Pokémon FireRed | `Pokemon - FireRed Version.gba` | 16 MiB | `41cb23d8dccc8ebd7c649cd8fbb58eeace6e2fdc` |
| Pokémon LeafGreen | `Pokemon - LeafGreen Version.gba` | 16 MiB | `574fa542ffebb14be69902d1d36f1ec0a4afd71e` |
| Pokémon Ruby | `Pokemon - Ruby Version.gba` | 16 MiB | `5b64eacf892920518db4ec664e62a086dd5f5bc8` |
| Pokémon Sapphire | `Pokemon - Sapphire Version.gba` | 16 MiB | `89b45fb172e6b55d51fc0e61989775187f6fe63c` |
| Pokémon Emerald | `Pokemon - Emerald Version.gba` | 16 MiB | `f3ae088181bf583e55daf962a92bb46f4f1d07b7` |
| Pokémon Diamond | `Pokemon - Diamond Version.nds` | 64 MiB | `a46233d8b79a69ea87aa295a0efad5237d02841e` |
| Pokémon Pearl | `Pokemon - Pearl Version.nds` | 64 MiB | `99083bf15ec7c6b81b4ba241ee10abd9e80999ac` |
| Pokémon Platinum | `Pokemon - Platinum Version.nds` | 128 MiB | `ce81046eda7d232513069519cb2085349896dec7` |
| Pokémon HeartGold | `Pokemon - HeartGold Version.nds` | 128 MiB | `4fcded0e2713dc03929845de631d0932ea2b5a37` |
| Pokémon SoulSilver | `Pokemon - SoulSilver Version.nds` | 128 MiB | `f8dc38ea20c17541a43b58c5e6d18c1732c7e582` |
| Pokémon Black | `Pokemon - Black Version.nds` | 256 MiB | `26ad0b9967aa279c4a266ee69f52b9b2332399a5` |
| Pokémon White | `Pokemon - White Version.nds` | 256 MiB | `bc696a0dfb448c7b3a8a206f0f8214411a039208` |
| Pokémon Black 2 | `Pokemon - Black Version 2.nds` | 512 MiB | `e51e6dfb8678a3d19dcd2a10691b96a569ca0abb` |
| Pokémon White 2 | `Pokemon - White Version 2.nds` | 512 MiB | `b5d7490be7b415b8f1e672a53e978a9cc667e56a` |

## O que cada jogo tem

| Jogo | Cartucho / cartão | Save | Relógio | Conexão entre janelas | Janela inicial |
| --- | --- | --- | --- | --- | --- |
| Red, Blue | MBC3 sem relógio (0x13), ROM 1 MiB | RAM 32 KiB (bateria) | não | sim (`gb1`) | 640x576 |
| Yellow | MBC5 com RAM e bateria (0x1B), ROM 1 MiB; cabeçalho 0x80 (roda no motor do Color) | RAM 32 KiB | não | sim (`gb1`, a do Red e do Blue, mesmo no motor do Color) | 640x576 |
| Gold, Silver | MBC3 + timer + bateria (0x10), 2 MiB; cabeçalho 0x80 | RAM 32 KiB + 48 bytes do relógio | sim (alinhado ao console) | sim (`gb2`) | 640x576 |
| Crystal | idem; cabeçalho 0xC0 (só Color) | idem | sim | sim (`gb2`) | 640x576 |
| FireRed, LeafGreen | cartucho GBA de 16 MiB | Flash 128 KiB | não | sim (`gba3`) | 960x640 |
| Ruby, Sapphire, Emerald | cartucho GBA de 16 MiB | Flash 128 KiB | sim (S-3511A) | sim (`gba3`) | 960x640 |
| os nove do DS | cartão de 64 a 512 MiB | Flash 512 KB | sim (RTC) | não | duas telas, escala automática |

## Fichas

Cada ficha diz o que é próprio do jogo, o que foi verificado e o que não foi. Os números de teste e as lacunas do sistema estão nos documentos
de [sistemas/](sistemas/).

### Game Boy

**Pokémon Red.** A primeira ROM do projeto. Cartucho MBC3 sem relógio. A receita de empacotamento (ver [decisoes.md](decisoes.md)) nasceu aqui.
- Verificado: boot sem opcode ilegal; tela de copyright, luta de abertura, título e diálogo do Prof. Oak; 59,0 quadros por segundo em janela
  real (AppImage: 58,6 a 59,0); ROM embutida idêntica; janela com classe `pokemon-red` e ícone 64x64; troca real Red↔Red (jogado até o Centro
  Pokémon); janelas reais (perfil e link) sob Xephyr.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem idêntica à do mGBA (modo DMG) no título, na introdução, na batalha e a partir do save do usuário, que também continua igual nos dois.
- Cores (22/10/2026): sai com a paleta que o Color aplica ao Red pelo título (`DMG_PAL` no `game.conf`); `POKE_DMG_GRAY=1` volta ao cinza, que é o que as comparações com o mGBA em modo DMG usam.
- Não verificado: som ouvido; controle físico; ícone na barra e na pasta.

**Pokémon Blue.** Mesma receita do Red (copiar a pasta e trocar a identidade). Mesmo cartucho.
- Verificado: boot sem opcode ilegal; abertura com o Jigglypuff, título e diálogo do Oak; AppImage com ROM e ícone idênticos aos de origem; janela
  `pokemon-blue`; atalho, ícone no tema e atributo do arquivo conferidos.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem idêntica à do mGBA e save do usuário continuando igual nos dois.
- Cores (22/10/2026): sai com a paleta que o Color aplica ao Blue pelo título (`DMG_PAL` no `game.conf`); `POKE_DMG_GRAY=1` volta ao cinza, que é o que as comparações com o mGBA em modo DMG usam.

**Pokémon Yellow.** MBC5 (cartucho 0x1B: MBC5 com RAM e bateria; o motor também aceita os tipos com vibração, 0x1C–0x1E, que nenhum destes jogos usa). Antes do MBC5, o motor recusava a ROM com `unsupported cartridge type 0x1B`.
O byte 0x143 é 0x80 (compatível com Color) e o jogo é nativo do Color: desde 12/11/2026 roda no **motor do Color** (`SYSTEM=gbc`), com as cores por tile que o próprio jogo escolhe, e conecta na geração `gb1` (`LINK_SYSTEM=gb`) para continuar trocando com o Red e o Blue. De 22/10 a 11/11/2026 rodava no motor do Game Boy original com uma paleta única (amarelo, vermelho e preto); antes, em cinza.
- Verificado: depois do MBC5, boot sem opcode ilegal, abertura, Pikachu, título e diálogo do Oak; primeiro som aos 5,4 s, nível parecido com o
  do Red e sem estouro; três defeitos plantados de propósito no MBC5 derrubaram 4 verificações; uma ROM sintética de 8 MiB prova o bit 8 do banco.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem idêntica à do mGBA em modo DMG e save do usuário continuando igual nos dois. Em Color o mGBA mostra o Yellow colorido, com cores por tile, e é isso que o nosso motor do Color passou a mostrar em 12/11/2026 (nas capturas, o título tem letras amarelas com contorno e sombra azuis e a sala do jogador tem piso lilás; antes era tudo amarelo, vermelho e preto). A comparação quadro a quadro com o mGBA em modo Color **ainda não foi feita**.

Os três coexistem: atalhos, ícones, classes de janela, pastas de dados e saves são separados.

### Game Boy Color

**Pokémon Gold.** O jogo em que o motor Color foi desenvolvido. Cabeçalho 0x80 (roda em Color com o modo ligado); MBC3 com relógio.
- Verificado: introdução, novo jogo com o acerto do relógio, quarto, salvar, CONTINUE, New Bark Town, laboratório do Elm, escolha do Cyndaquil,
  Rota 29 e uma batalha com um Pidgey selvagem; troca real Gold↔Gold; relógio alinhado ao PC (hora e dia da semana iguais a `date`);
  60000 quadros de botões ao acaso sem opcode ilegal.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem igual à do mGBA nas cenas testadas (só a defasagem de animação do título); save do usuário e save regravado pelo mGBA continuam igual nos dois.
- Não verificado: terminar o jogo. A Time Capsule foi feita na tela em 13/11/2026 (com cópias de dois Pokémon compatíveis; ver [conexao-entre-janelas.md](conexao-entre-janelas.md#verificação)).

**Pokémon Silver.** Cópia do Gold, só muda a identidade e o ícone.
- Verificado: introdução, novo jogo, quarto, salvar e CONTINUE ("SUNDAY DAY 10:00"); 60000 quadros sem opcode ilegal.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem igual à do mGBA e save do usuário continuando igual nos dois.
- Não verificado: batalha; a hora alinhada ao PC (mesmo código do Gold e do Crystal, mas não conferido nele; em 27/10/2026 a cópia do save real não mostrou a opção CONTINUE na tela de título, então não deu para chegar à hora).

**Pokémon Crystal.** Cabeçalho 0xC0 (só roda em Color); endereços do relógio diferentes (`wStart*` em D4B6–D4B9).
- Verificado: introdução (com o Suicune), novo jogo, quarto, salvar e CONTINUE; relógio alinhado ao PC; 60000 quadros sem opcode ilegal.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem igual à do mGBA e save do usuário continuando igual nos dois.
- Não verificado: batalha.

### Game Boy Advance

**Pokémon FireRed.** O jogo mais jogado do GBA: sem relógio.
- Verificado: boot, logo, batalha de abertura, título, controles, Oak, quarto, cozinha, Pallet Town, laboratório, escolha do Bulbasaur, apelido
  e batalha contra o rival; save Flash de 131072 bytes e CONTINUE ao reabrir; 59,75 quadros por segundo em janela real.
- **Defeito F1 ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)), corrigido em 20/10/2026:** na fala do Oak o personagem e o Pokémon não eram desenhados (as matrizes de BG2/BG3 começavam em 0); as cenas de jogo agora diferem no máximo 0,08% do mGBA. Salvar dentro do jogo e continuar foi repetido, nos dois sentidos, com o mGBA.
- Não verificado: troca real (o socket é o mesmo do Ruby).

**Pokémon LeafGreen.** Cópia do FireRed.
- Verificado: título, Oak e batalha de abertura; 59,81 quadros por segundo; jogo novo, salvar dentro do jogo e continuar, nos dois sentidos com o mGBA (revisão de fidelidade).
- **Defeito F1 ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)), corrigido em 20/10/2026:** o mesmo do FireRed (Oak e Pokémon não desenhados); a ficha anterior dava o Oak como verificado, mas o desenho nunca tinha sido comparado com uma referência.
- Não verificado: nada além da abertura e do começo do jogo.

**Pokémon Ruby.** Primeiro dos jogos com relógio (S-3511A): sem o RTC o jogo avisava que eventos com relógio não ocorreriam. Versão 1.2.
- Verificado: introdução do Birch e nome com o RTC; 59,83 quadros por segundo; relógio alinhado ao PC (save com deslocamento de 9787 dias e
  13:26:28); troca real Ruby↔Ruby (jogado até o Centro Pokémon de Oldale).
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem igual à do mGBA; salvar dentro do jogo e continuar, nos dois sentidos com o mGBA.
- Não verificado: batalha além da abertura.

**Pokémon Sapphire.** Cópia do Ruby (versão 1.2).
- Verificado: chega à introdução do Birch e à tela de nome; 59,84 quadros por segundo; endereço do deslocamento do relógio achado pela varredura da ROM.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem igual à do mGBA; salvar dentro do jogo e continuar, nos dois sentidos com o mGBA.
- Não verificado: o relógio até o jogo mostrar a hora.

**Pokémon Emerald.** Cópia do Ruby, mas o deslocamento do relógio fica atrás de um ponteiro (`gSaveBlock2Ptr + 0x98`).
- Verificado: introdução do Birch e tela de nome; 59,99 quadros por segundo; padrão do relógio achado e testado em memória sintética.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem igual à do mGBA; salvar dentro do jogo e continuar, nos dois sentidos com o mGBA.
- Não verificado: o relógio até o jogo mostrar a hora.

### Nintendo DS

Os nove usam o mesmo motor. O que varia é o tamanho da ROM (64 a 512 MiB), o que cada jogo usa do aparelho (os de quinta geração, por exemplo, usam o 3D
e o som de outra forma) e o que foi visto em jogo.

**Pokémon Diamond.** O jogo de referência do DS: é com ele que o motor foi desenvolvido e o mais verificado.
- Verificado: introdução e controle do personagem; toque (botão YES, bola de Poké); 3D no quarto; salvar no quarto e CONTINUE; um jogo novo mostra
  no Cartão de Treinador a data do PC ("ADVENTURE STARTED Oct. 18, 2026"); reinício por L+R+Start+Select; janelas reais (perfil e toque) sob Xephyr.
- Observação: saves criados antes de 18/10/2026 mostram a data de início "Jan. 01, 2000" (defeito do RTC já corrigido).
- **Defeito F5 ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)), corrigido em 20/10/2026:** em Twinleaf Town o jogador e os NPCs sumiam em partes do mapa (a lista de polígonos do 3D enchia com terreno fora da tela); a cena da porta é idêntica à do melonDS.

**Pokémon Pearl, Platinum.** Mesmo motor.
- Verificado: chegam à introdução ou ao controle do personagem com as duas telas; precisaram de toques manuais na verificação.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): imagem igual à do melonDS nas cenas de jogo novo (Pearl 46 de 46, Platinum 42 de 46); um save de outra sessão do Pearl continua no quarto nos dois motores.
- Não verificado: criar um save e continuar (Platinum).

**Pokémon HeartGold, SoulSilver.**
- Verificado: chegam à introdução ou ao controle do personagem.
- **Defeito F5 ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)), corrigido em 20/10/2026:** no SoulSilver o Lugia 3D do título quase não aparecia (34,7% de diferença contra o melonDS); o mesmo defeito fazia sumir jogador e NPCs no Diamond. O hash de referência do título foi regerado depois de conferir a imagem.
- Revisão de fidelidade ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)): o jogo novo chega ao quarto, nos dois motores, e as cenas coincidem com as do melonDS (41 e 42 de 46). **O menu Start não abrir no quarto também acontece no melonDS: é comportamento do jogo, não defeito do motor.**
- Não verificado: salvar e continuar.

**Pokémon Black, White.** Quinta geração, com mais 3D e a ROM de 256 MiB.
- Verificado (Black): introdução, teclado de nomes por toque, 3D na introdução e em Nuvema, salvar e CONTINUE. White: introdução.
- **Defeito F2 ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)), corrigido em 20/10/2026:** na introdução as figuras (Juniper, o Pokémon, os protagonistas) saíam como silhuetas pretas. Também foi achada e corrigida a tela de baixo do título (o Pokémon lendário) saindo com lixo, por causa da captura de tela no modo de exibição da VRAM. O mundo depois da introdução coincide com o melonDS.
- Não verificado (White): salvar e continuar.
- Artefato conhecido no Black: uma faixa de ruído passageira na tela de baixo nos fades do título (sem cache nem temporização do barramento).

**Pokémon Black 2, White 2.** ROM de 512 MiB, os maiores AppImages (137 MiB).
- Verificado (Black 2): salvar e CONTINUE. White 2: introdução.
- **Defeito F2 ([revisao-fidelidade-2026-10-18.md](revisao-fidelidade-2026-10-18.md)), corrigido em 20/10/2026:** o mesmo de Black e White (silhuetas pretas na introdução e lixo na tela de baixo do título).
- Não verificado (White 2): salvar e continuar. O tamanho do save dos dois foi presumido como Flash de 512 KB (funcionou).
- Artefato conhecido no White 2: a mesma faixa de ruído passageira nos fades do título.

### Nintendo 3DS

Os oito usam o mesmo motor (HLE do Horizon, ARM11 em interpretador, PICA200 em software e DSP em alto nível; veja [sistemas/nintendo-3ds.md](sistemas/nintendo-3ds.md)). A referência
para comparar é o Azahar 2126.2, **que ainda não foi usada para comparar imagem nem som**: tudo abaixo é o que se viu no próprio motor, em modo sem janela, com capturas conferidas a olho.
Vale para os oito: abrem a ROM descriptografada, passam da seleção de idioma, gravam o save e entram na primeira cena; `--lang` muda o idioma do console (conferido no X: com `fr` as falas saem
em francês; no Sun, com `fr`, `ja`, `ko`, `zh` e `tw` a conversa com o Professor Kukui sai em francês, japonês, coreano e chinês simplificado e tradicional; em japonês também no Moon, no Ultra Sun e no Ultra Moon); **sem música** (o AAC devolve silêncio); **não verificado**: criar personagem, entrar no mundo, andar, batalhar, salvar e continuar de verdade.

### Painel de status do 3DS (5/11/2026)

Cada célula diz o que se **viu em captura do próprio motor** (sem janela, conferida a olho; não há comparação com o Azahar). ✔ visto; ◐ visto só em parte; ✖ defeito conhecido; — não alcançado,
portanto **não verificado**. Os hashes de 3 capturas por jogo estão em `docs/referencia/SHA256SUMS-3ds` (`systems/3ds/scripts/capturas.sh` confere).

| Jogo | Abre e chega ao idioma | Abertura e título | Nome do jogador | Andar pelo mundo | Batalha | Menu do jogo | Salvar e continuar de verdade |
| --- | --- | --- | --- | --- | --- | --- | --- |
| X | ✔ | ◐ para depois de "We live together…"; fundo do título preto | — | — | — | — | — |
| Y | ✔ | ◐ como o X (não conferido à parte) | — | — | — | — | — |
| Omega Ruby | ✔ | ◐ caixa de diálogo e logo; cena 3D preta | — | — | — | — | — |
| Alpha Sapphire | ✔ | ◐ como o Omega Ruby | — | — | — | — | — |
| Sun | ✔ | ✔ cena do Professor Kukui | ✔ teclado na tela de baixo | — | — | — | — |
| Moon | ✔ | ✔ como o Sun | ✔ como o Sun | — | — | — | — |
| Ultra Sun | ✔ | ✔ como o Sun | ✔ como o Sun | — | — | — | — |
| Ultra Moon | ✔ | ✔ como o Sun | ✔ como o Sun | — | — | — | — |

Vale para todas as linhas: o motor grava o arquivo de save (a gravação atômica e a trava foram testadas), mas **gravar dentro do jogo e escolher "Continuar" não foi alcançado em nenhum**;
a música sai muda (o AAC devolve silêncio); a janela do modelo 3D do Sun, Moon, Ultra Sun e Ultra Moon sai cinza; e o X anda a ~25 quadros/s (com o pool de threads), abaixo do tempo real.
O Sun foi conferido até a pergunta da foto do Passaporte de Treinador; o Moon, o Ultra Sun e o Ultra Moon, até o nome do jogador.

**Pokémon X.** O jogo de referência do 3DS no projeto (o motor foi desenvolvido com ele).
- Verificado: a abertura com a bola de Poké, o chão em grade e as falas "Welcome to the world of Pokémon!", "I am Augustine Sycamore…", a pintura emoldurada e "We live together with these
  Pokémon…" (o roteiro `3ds/roteiros/X/abertura.txt` chega a 4 de 5 passos, com os mesmos quadros por passo em duas execuções); a tela de título com o vídeo na tela de baixo.
- **Defeito conhecido:** a abertura **para** depois de "We live together…" e não mostra mais caixa de texto (testado até 7.200 quadros); a causa não foi achada (o som foi descartado). O fundo
  verde-água do título sai preto.
- Não verificado: o que vem depois da abertura; se o Professor Sycamore deveria aparecer na abertura (as peças com iluminação sem fragmentos parecem escondidas pelo próprio jogo).

**Pokémon Y.** Mesmo comportamento do X (mesmo motor de jogo): chega à mesma abertura e para no mesmo ponto. Não verificado separadamente além disso.

**Pokémon Omega Ruby, Alpha Sapphire.** Mesmo comportamento entre si.
- Verificado: a caixa de diálogo da apresentação ("And this... is what we call a POKéMON"); depois do shader de geometria o logo da abertura e a bola de Poké são desenhados.
- **Defeito conhecido:** a cena 3D de cima (Birch no palco) fica preta. O comportamento depende dos segundos do relógio (sem `--clock` cada execução pode seguir um caminho diferente).

**Pokémon Sun, Moon, Ultra Sun, Ultra Moon.** Os quatro se comportam do mesmo jeito.
- Verificado: a cena do Professor Kukui até o nome do jogador (teclado na tela de baixo); no Sun também a pergunta da foto do Passaporte de Treinador (nos outros três não foi conferida).
- **Defeito conhecido:** a janela do modelo 3D (o visor de modelo do jogo) fica **cinza**: o jogo não chega a desenhar nada fora do alvo principal. Causa não achada; não é o rasterizador.

## Critérios aplicados a todo jogo

Os critérios gerais para criar um jogo (identidade, ícone, ROM, save, verificação em níveis) estão em
[criterios-de-criacao.md](criterios-de-criacao.md#criar-um-jogo). Em resumo, cada um dos 20 jogos foi aceito quando:

1. compila sem avisos e o AppImage abre com duplo clique, com a ROM embutida conferida por SHA-256;
2. roda sem janela sem opcode ilegal nem instrução indefinida e as capturas mostram o jogo (introdução, título ou controle do personagem);
3. grava e relê o save (CONTINUE) onde isso foi possível e o save fica na pasta de dados do jogo;
4. a janela tem o título, o ID e o ícone certos, e o ícone passa na checagem de contraste;
5. os testes do sistema e as capturas de referência passam.
