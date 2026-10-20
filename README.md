# Pokemon-Native

Os jogos de Pokémon (Game Boy, Game Boy Color, Game Boy Advance e Nintendo DS) rodando como AppImages nativos para Linux, com um emulador por
sistema escrito aqui. As ROMs não vêm junto: cada jogo precisa da sua, em `Pokemon-<Jogo>/rom/` (uso pessoal, nunca versionar).

Cada AppImage é independente em execução: tem o seu save, as suas configurações (`~/.local/share/<pasta do jogo>/`), o seu perfil
(`--perfil 2` para abrir uma segunda cópia) e a sua entrada no menu. O que é compartilhado é só o código-fonte.

## Os jogos

| Sistema | Jogos (`GAME`) | Motor |
| --- | --- | --- |
| Game Boy | Red, Blue, Yellow | `systems/gb` |
| Game Boy Color | Gold, Silver, Crystal | `systems/gbc` |
| Game Boy Advance | FireRed, LeafGreen, Ruby, Sapphire, Emerald | `systems/gba` |
| Nintendo DS | Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black2, White2 | `systems/nds` |

Em todos: teclado e controle com remapeamento, menu (Esc), turbo e câmera lenta, volume, perfis, trava do save, relógio configurável (da segunda geração
em diante) e modo sem janela. Game Boy, Color e GBA também têm o cabo link entre duas janelas (troca de Pokémon); o DS tem duas telas e o mouse como caneta.

## Documentação

A pasta [docs/](docs/README.md) tem a documentação completa: [visão geral](docs/visao-geral.md), [arquitetura](docs/arquitetura.md),
[os 20 jogos](docs/jogos.md), [um documento por sistema](docs/sistemas/), [critérios de criação](docs/criterios-de-criacao.md),
[requisitos](docs/requisitos.md), [construção e empacotamento](docs/construcao-e-empacotamento.md),
[testes e verificação](docs/testes-e-verificacao.md), [decisões](docs/decisoes.md), [lições aprendidas](docs/licoes-aprendidas.md),
[limitações e trabalho futuro](docs/limitacoes-e-futuro.md), os [defeitos conhecidos](docs/defeitos-conhecidos.md) (backlog de robustez, de duas revisões
independentes) e o [guia de manutenção](docs/manutencao.md).

## Início rápido

```sh
sudo apt install build-essential pkg-config libsdl2-dev python3 python3-pil curl libfuse2t64   # Ubuntu 24.04
cp "Pokemon - Red Version.gb" Pokemon-Red/rom/        # a ROM é sua
make GAME=Red appimage                                # gera Pokemon-Red/dist/PokemonRed.AppImage
./Pokemon-Red/jogar                                   # ou abre direto, sem empacotar
```

## Estrutura

```
Makefile                 make GAME=<Jogo> ..., make test, make appimages
docs/                    a documentação completa; docs/referencia/SHA256SUMS = hashes das capturas de referência
common/                  tudo o que não depende do sistema
  src/                   clock, resample, font, settings, menu, link, frontend (controles, turbo, perfil...), main_single
  tests/                 fuzz do relógio e das configurações, teste da conexão entre janelas, e2e (Xephyr)
  scripts/               appimage.sh, capturas.sh, gen-icon.py, gen-font.py, mutation-check.py, jogar
  mutations.py           defeitos plantados nos arquivos comuns (verificação por mutação)
systems/<sistema>/       gb, gbc, gba, nds: um motor por sistema
  src/                   o emulador e machine.h (tabela de botões e recursos do aparelho), machine_hooks.h (gb, gbc, gba)
  tests/                 testes do motor, dos controles e das ROMs de terceiros
  scripts/               download das ROMs de teste, programas de teste e verificação do reset (DS)
  system.mk              geração do link, jogo de referência dos testes, testes que rodam
  mutations.py           defeitos plantados no motor
Pokemon-<Jogo>/          só o que é do jogo
  game.conf              nome, id da janela, pasta de dados, binário, sistema, arquivo da ROM, nome do AppImage
  assets/                <binário>-src.png (a imagem original) e <binário>.png (gerada)
  icon.h                 ícone da janela (gerado de assets/)
  jogar                  link para common/scripts/jogar
  rom/ build/ dist/      ROM, binário e AppImage (ignorados pelo git)
```

O `game.h` de cada jogo não é escrito à mão: o Makefile o gera em `build/gen/<Jogo>/` a partir do `game.conf` e do `system.mk`.

## Comandos

| Comando | O que faz |
| --- | --- |
| `make GAME=Red` | compila `Pokemon-Red/build/pokered` |
| `make GAME=Red run` | compila e abre (`ROMFILE=outra.gb`, `ARGS="--scale 3"`) |
| `./Pokemon-Red/jogar` | o mesmo, de dentro da pasta do jogo (`ROM=outra.gb ./jogar --scale 3`) |
| `make GAME=Red appimage` | monta `Pokemon-Red/dist/PokemonRed.AppImage` com a ROM embutida |
| `make appimages` | os AppImages de todos os jogos |
| `make GAME=Red icon` | refaz o ícone a partir de `assets/pokered-src.png` (`icon-check` confere o contraste) |
| `make all-games` | compila os 20 |
| `make test` | testes de todos os sistemas (`SYS=nds` para um só) |
| `make test-roms` | ROMs de teste de terceiros (baixa na primeira vez para `build/`) |
| `make fuzz-clock` | fuzz do relógio e do arquivo de configurações sob ASan/UBSan |
| `make capturas DEST=pasta [BASE=docs/referencia]` | 60 capturas sem janela dos 20 jogos; com `BASE`, compara os hashes (nada deve mudar numa refatoração) |
| `make docs-check` | confere os links, as âncoras e as tabelas da documentação |
| `common/scripts/mutation-check.py gb` | planta defeitos conhecidos e confere que os testes os pegam |
| `make GAME=Red e2e-perfil` / `e2e-link` | janelas de verdade sob Xephyr (`PYTHON=/caminho/do/venv/bin/python`, com python-xlib) |
| `make GAME=Diamond e2e` | toque do mouse na tela de baixo do DS, sob Xephyr |

## Verificação (18/10/2026)

| O quê | Resultado |
| --- | --- |
| `make test` | Game Boy 318, Color 417, GBA 428 e DS 670 checagens, nenhuma falha |
| `make test-roms` | Color 23 de 23, GBA todas, DS 23 de 23 |
| mutação | 177 defeitos plantados (33 + 42 + 37 + 65), todos pegos |
| capturas | 60 imagens dos 20 jogos com hash idêntico à referência |
| janelas reais | perfil nos 4 sistemas, link em Red, Gold e Ruby, toque no Diamond |
| AppImages | os 20 gerados, com a ROM embutida conferida por SHA-256 |
| diferencial | estados de vídeo aleatórios aplicados ao nosso motor e ao mGBA ou ao melonDS: Game Boy e Color e 2D do GBA e do DS idênticos; 3D do DS, sprites e bitmap do GBA e a temporização do Game Boy com lacunas medidas (ver [docs/analise-melonds-2026-10-18.md](docs/analise-melonds-2026-10-18.md) e [docs/analise-mgba-2026-10-18.md](docs/analise-mgba-2026-10-18.md)) |
| fidelidade | imagem e save comparados com mGBA e melonDS (18/10): coincidem nas cenas testadas, **exceto** F1 (GBA: Oak e Pokémon sumidos em FireRed e LeafGreen), F2 (DS: silhuetas pretas em Black/White) e F5 (DS: jogador e NPCs somem em Twinleaf Town); som 10 a 14 dB mais baixo; ver [docs/revisao-fidelidade-2026-10-18.md](docs/revisao-fidelidade-2026-10-18.md) |

O que **não** foi verificado (som ouvido, controle físico, jogos terminados, vários jogos sem "salvar e continuar") está em
[docs/limitacoes-e-futuro.md](docs/limitacoes-e-futuro.md). **Ressalva importante:** duas revisões independentes reproduziram defeitos de robustez que seguem
abertos (ROM truncada aceita no Game Boy e no Color, trava do save que pode falhar em silêncio, erros de gravação sem aviso, comportamento indefinido na CPU do GBA,
entre outros), catalogados em [docs/defeitos-conhecidos.md](docs/defeitos-conhecidos.md); a evidência sustenta compatibilidade parcial, não que os 20 jogos possam ser
jogados por inteiro com segurança para os saves.

## Adicionar um jogo

1. `mkdir -p Pokemon-<Jogo>/rom Pokemon-<Jogo>/assets` e copie a ROM e a imagem original (`assets/<binário>-src.png`).
2. Crie `Pokemon-<Jogo>/game.conf` (copie o de um jogo do mesmo sistema e troque os valores).
3. `ln -s ../common/scripts/jogar Pokemon-<Jogo>/jogar`.
4. `make GAME=<Jogo> icon` e depois `make GAME=<Jogo> appimage`.

Se o motor do sistema ainda não roda o jogo, o trabalho é no motor (`systems/<sistema>/src`), que vale para todos os jogos do sistema. O roteiro
completo e os critérios estão em [docs/criterios-de-criacao.md](docs/criterios-de-criacao.md#criar-um-jogo).

## Como o código é dividido

- Um defeito do motor se corrige uma vez em `systems/<sistema>/src` e vale para todos os jogos do sistema; um defeito do menu, das
  configurações, do relógio ou da conexão entre janelas se corrige uma vez em `common/src` e vale para os quatro sistemas.
- `machine.h` de cada sistema diz o que o código comum precisa saber do aparelho: a tabela de botões (`BUTTONS`: chave no arquivo de
  configurações, nome no menu, tecla e botão de controle padrão, máscara no aparelho), `HAS_LINK` (conexão entre janelas) e `HAS_SCREENS`
  (duas telas: disposição, filtro e troca). `settings.c` e `menu.c` são os mesmos nos quatro sistemas e usam esses recursos.
- Game Boy, Game Boy Color e Game Boy Advance usam o mesmo `main_single.c` (janela, áudio, menu, conexão); o que muda está em
  `machine_hooks.h` (como rodar um quadro, salvar, ler o relógio, texto do `--help`). O DS tem o seu `main.c` (duas telas e toque) e reaproveita
  `frontend.c`.
- Os núcleos do Game Boy (`systems/gb`) e do Game Boy Color (`systems/gbc`) continuam separados: o do Color é um superconjunto do outro, mas
  fundi-los mexeria em três jogos já verificados, então ficou como trabalho futuro.

## Regras

- Nunca versionar ROMs, AppImages, binários nem saves (o `.gitignore` da raiz já cobre `rom/`, `dist/`, `build/` e `*.sav`).
- Os testes não usam ROM de jogo; os que usam ROMs de terceiros as baixam com o SHA-256 conferido.
- O que o código faz com o relógio, o save e os periféricos é validado com o que os jogos realmente mandam, não só com testes escritos junto
  com o código (ver [docs/licoes-aprendidas.md](docs/licoes-aprendidas.md)).
