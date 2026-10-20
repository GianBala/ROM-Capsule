# Construção e empacotamento

## Pré-requisitos

No Ubuntu 24.04 (ou derivado):

```sh
sudo apt install build-essential pkg-config libsdl2-dev python3 python3-pil curl libfuse2t64
```

| Pacote | Para quê |
| --- | --- |
| `build-essential`, `pkg-config`, `libsdl2-dev` | compilar (`gcc` 13, `make`, SDL2 2.30) |
| `python3`, `python3-pil` | gerar ícones e a fonte (Pillow) |
| `curl` | baixar o `appimagetool` na primeira vez e as ROMs de teste |
| `libfuse2t64` | abrir AppImages (tipo 2) |
| `xserver-xephyr` e `python-xlib` | só para os testes de janela real (`make e2e-*`); o `python-xlib` entra num venv |
| `keystone-engine` (pip, num venv) | só para regerar `systems/nds/tests/engine_progs.h` (o arquivo gerado já está no projeto) |

O restante (`sha256sum`, `ldd`, `awk`, `sed`) já vem no sistema.

## Comandos

Todos a partir da raiz do projeto. `GAME` é o nome da pasta sem `Pokemon-` (Red, Gold, FireRed, Black2...).

| Comando | O que faz |
| --- | --- |
| `make GAME=Red` | compila `Pokemon-Red/build/pokered` |
| `make GAME=Red run` | compila e abre; `ROMFILE=outra.gb` troca a ROM, `ARGS="--scale 3"` passa opções |
| `./Pokemon-Red/jogar` | compila se faltar e abre; `ROM=outra.gb ./jogar --scale 3` |
| `make GAME=Red appimage` | monta `Pokemon-Red/dist/PokemonRed.AppImage` |
| `make appimages` | monta os 20 |
| `make GAME=Red icon` | regera `assets/<binário>.png` e `icon.h` a partir de `assets/<binário>-src.png` |
| `make GAME=Red icon-check` | confere o contraste do ícone (ver abaixo) |
| `make all-games` | compila os 20 |
| `make test` | testes de todos os sistemas; `SYS=nds` só de um |
| `make test-roms` | ROMs de teste de terceiros (baixa na primeira vez); `SYS=` para um só |
| `make fuzz-clock` | fuzz do relógio e do arquivo de configurações sob ASan/UBSan |
| `make capturas DEST=pasta [BASE=pasta]` | 60 capturas sem janela dos 20 jogos; com `BASE`, compara os hashes |
| `make GAME=Red e2e-perfil` / `e2e-link` | janelas reais sob Xephyr |
| `make GAME=Diamond e2e` | toque do mouse no DS, sob Xephyr |
| `common/scripts/mutation-check.py gb [filtro]` | verificação por mutação do sistema |

Nunca use `make clean` por reflexo: `build/` guarda o `appimagetool` e as ROMs de teste baixadas, que custam rede para refazer. Para forçar
uma recompilação, apague só o binário (`rm Pokemon-<Jogo>/build/<binário>`).

Opções de compilação: `cc -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter`, SDL2 por `pkg-config`, `-lm`. O projeto compila sem avisos; um
aviso novo é defeito a corrigir.

## O arquivo `game.conf`

Cada jogo tem um `Pokemon-<Jogo>/game.conf` em sintaxe de shell (`CHAVE=valor`). O Makefile e os scripts leem o mesmo arquivo.

```sh
NAME="Pokémon Red"            # título da janela, Name= do .desktop (pode ter acento)
ID=pokemon-red                # ID da janela (WM_CLASS / StartupWMClass), nome do .desktop e do ícone no tema
DIR=pokered-native            # pasta de dados do usuário: ~/.local/share/<DIR>/
BIN=pokered                   # nome do binário e dos arquivos internos do AppImage
SYSTEM=gb                     # gb, gbc, gba ou nds
ROM="Pokemon - Red Version.gb"  # arquivo dentro de rom/
APPIMAGE=PokemonRed.AppImage  # nome do arquivo em dist/
```

| Chave | Regra |
| --- | --- |
| `NAME` | o nome que o jogador vê; o Makefile converte o "é" para a sequência UTF-8 ao gerar `game.h` |
| `ID` | minúsculas, sem acento nem espaço; é o nome do `.desktop` e do ícone, então mudá-lo cria uma entrada nova no menu |
| `DIR` | termina em `-native`; é onde ficam save, perfis e configurações; mudá-lo "perde" os saves existentes |
| `BIN` | igual a `DIR` sem `-native`; nome do executável; também é o prefixo dos arquivos de ícone |
| `SYSTEM` | escolhe `systems/<sistema>/` |
| `ROM` | só o nome do arquivo, dentro de `Pokemon-<Jogo>/rom/` |
| `APPIMAGE` | `Pokemon<Jogo>.AppImage`; o `.desktop` do usuário aponta para `Pokemon-<Jogo>/dist/<APPIMAGE>`, então não mude sem refazer a entrada |

`ID`, `DIR` e `APPIMAGE` dos 20 jogos existem desde as primeiras versões; trocá-los quebra saves e atalhos.

## O arquivo `system.mk`

Dados do sistema, lidos pelo Makefile:

| Variável | Significado |
| --- | --- |
| `SYS_REF` | jogo de referência: os testes do sistema usam o `game.h` dele |
| `SYS_GEN` | geração do link (`gb1`, `gb2`, `gba3`); vazio no DS, que não tem link (também liga `link.c` e `main_single.c` na compilação) |
| `SYS_LINK_WINDOW` | janela W do sincronismo do link, em ciclos do aparelho |
| `SYS_TESTS` | executáveis de `make test` (`input_test`, `engine_test`, `link_test`) |
| `SYS_INPUT_TEST` | arquivo do teste de controles quando não é `systems/<sistema>/tests/input_test.c` (GB e GBC compartilham `common/tests/input_test_gb.c`) |
| `SYS_ROM_TESTS`, `SYS_ROM_FETCH`, `SYS_ROM_ARGS` | ROMs de terceiros: executável, script que baixa e argumentos |

## O que o Makefile gera

| Arquivo | Origem |
| --- | --- |
| `build/gen/<Jogo>/game.h` | `game.conf` + `system.mk`; `GAME_NAME`, `GAME_ID`, `GAME_DIR`, `GAME_BIN`, `GAME_GEN`, `GAME_LINK_WINDOW` |
| `Pokemon-<Jogo>/build/<binário>` | o jogo compilado |
| `build/<sistema>/` | binários dos testes do sistema |
| `build/gba-tests/`, `build/gbc-tests/`, `build/nds-tests/` | ROMs de teste baixadas (ignoradas pelo git) |
| `build/tools/appimagetool/` | o `appimagetool` baixado e conferido |

`Pokemon-<Jogo>/icon.h` e `assets/<binário>.png` são gerados por `make GAME=<Jogo> icon` e ficam na pasta do jogo (não em `build/`) porque
o ícone é parte do jogo.

## O AppImage

`make GAME=<Jogo> appimage` chama `common/scripts/appimage.sh <Jogo>`, que faz o caminho inteiro:

1. Baixa o `appimagetool` 1.9.1 do repositório oficial (`AppImage/appimagetool`) para `build/tools/appimagetool/` se faltar, e confere o
   SHA-256 `ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0`; se não bater, apaga o arquivo e falha.
2. Compila o jogo (`make GAME=<Jogo> build`).
3. Monta `Pokemon-<Jogo>/build/AppDir/` com o binário, a `libSDL2-2.0.so.0` (copiada com `ldd` do binário), a ROM como
   `usr/share/<binário>/rom.<extensão>`, o ícone `<binário>.png`, o `<binário>.desktop` e o `AppRun`.
4. Empacota com `appimagetool` (squashfs com zstd), gerando `Pokemon-<Jogo>/dist/<APPIMAGE>`.
5. Roda `<APPIMAGE> --integrate`, que integra o jogo com o desktop do usuário.

Outra ROM: `ROMFILE=/caminho/outra.gb make GAME=Red appimage`.

### O `AppRun`

O `AppRun` (escrito pelo script) faz, a cada execução:

- define `LD_LIBRARY_PATH` para a SDL2 embutida;
- **integra com o desktop** (idempotente, só se `$APPIMAGE` existir): copia o ícone para `~/.local/share/icons/hicolor/256x256/apps/<ID>.png`,
  escreve `~/.local/share/applications/<ID>.desktop` (`Exec="$APPIMAGE"`, `Icon=<ID>`, `StartupWMClass=<ID>`, `Categories=Game`, ação
  "Abrir perfil 2"), dá `touch` na pasta `hicolor` (um `icon-theme.cache` antigo só é ignorado se a pasta for mais nova) e grava
  `metadata::custom-icon` no próprio arquivo com `gio set`;
- cria `~/.local/share/<DIR>/`;
- executa `<binário> <rom embutida> --save ~/.local/share/<DIR>/<ID>.sav "$@"`, repassando os argumentos recebidos;
- com `--integrate` só integra e sai.

Como o `AppRun` reescreve o `.desktop` com o caminho real do arquivo, mover o AppImage e abri-lo uma vez já atualiza o atalho.

**Desfazer a integração:** apagar `~/.local/share/applications/<ID>.desktop` e `~/.local/share/icons/hicolor/256x256/apps/<ID>.png` e rodar
`gio set -t unset <arquivo> metadata::custom-icon`.

### Tamanhos

O AppImage carrega a ROM comprimida (squashfs/zstd); o jogo lê a ROM direto de lá, sem extrair. Tamanhos de 18/10/2026:

| Sistema | AppImages |
| --- | --- |
| Game Boy | Red 2,0 MiB, Blue 2,1 MiB, Yellow 2,2 MiB |
| Game Boy Color | Gold 2,4 MiB, Silver 2,4 MiB, Crystal 2,7 MiB |
| Game Boy Advance | FireRed 6,6, LeafGreen 6,6, Ruby 6,3, Sapphire 6,3, Emerald 8,2 MiB |
| Nintendo DS | Diamond e Pearl 25,7; Platinum 46,4; HeartGold e SoulSilver 55,3; Black e White 100,3; Black 2 e White 2 137 MiB |

### Se algo falhar

| Sintoma | Causa e saída |
| --- | --- |
| `Text file busy` ao gerar | o `.AppImage` está aberto ou montado (`--appimage-mount` esquecido): fechar o jogo ou encerrar o processo e repetir |
| SHA-256 do `appimagetool` não bate | download corrompido: o script apaga e falha; repetir com rede |
| `ROM não encontrado` | a ROM não está em `Pokemon-<Jogo>/rom/<ROM do game.conf>` |
| o AppImage não abre | falta `libfuse2` (`libfuse2t64` no Ubuntu 24.04) |
| `ModuleNotFoundError: PIL` | `sudo apt install python3-pil` |

## Ícones

`assets/<binário>-src.png` é a imagem original (PNG quadrado, de preferência 256x256 com transparência). `make GAME=<Jogo> icon` gera:

- `assets/<binário>.png`: 256x256, cantos arredondados (raio de 22% do lado, máscara com supersampling 8x) e um contorno duplo (um anel
  branco translúcido por fora e um preto translúcido por dentro, cada um com 1,2% do lado e no mínimo 1,5 px), para o arredondamento aparecer
  sobre fundo claro e escuro;
- `icon.h`: o mesmo ícone em 64x64 RGBA, embutido no executável para o ícone da janela.

**Critério de aceitação do ícone** (`make GAME=<Jogo> icon-check`): o contorno precisa ter diferença de luminosidade de pelo menos 12 L* em
relação ao fundo em 95% dos pontos, sobre quatro fundos (branco, cinza-claro, cinza-escuro, preto) e quatro tamanhos (256, 128, 64 e
32 px); o script grava uma folha de contato em `Pokemon-<Jogo>/build/icon-check.png`. Os 20 ícones passam.

## A fonte do menu

`common/src/font.h` é uma fonte 8x16 de 1 bit (Latin-1, U+0020–U+00FF) rasterizada de DejaVu Sans Mono Bold por `common/scripts/gen-font.py`.
Só precisa ser refeita se a fonte do menu mudar (`python3 common/scripts/gen-font.py`, da raiz).

## Adicionar um jogo de um sistema que já existe

1. Crie `Pokemon-<Jogo>/rom/` e `Pokemon-<Jogo>/assets/` e ponha a ROM e a imagem original (`assets/<binário>-src.png`).
2. Crie `Pokemon-<Jogo>/game.conf` copiando o de um jogo do mesmo sistema; troque os valores. `ID`, `DIR`, `BIN` e `APPIMAGE` precisam ser
   únicos e seguir as regras da tabela acima.
3. `ln -s ../common/scripts/jogar Pokemon-<Jogo>/jogar`.
4. `make GAME=<Jogo> icon icon-check`, depois `make GAME=<Jogo> appimage`.
5. Rode o jogo sem janela (`./Pokemon-<Jogo>/jogar --headless --frames 600 --shot 599:/tmp/a.ppm --save /tmp/a.sav`) e olhe a imagem, e depois
   com janela. Veja o roteiro completo em [criterios-de-criacao.md](criterios-de-criacao.md#criar-um-jogo).
6. Se o jogo usar um recurso que o motor não tem (tipo de cartucho, tipo de save), o trabalho é no motor: em `systems/<sistema>/src`.

Para conferir o cabeçalho de uma ROM de Game Boy antes de começar:

```sh
python3 - <<'EOF'
d = open("rom/JOGO.gb", "rb").read()
print("título", d[0x134:0x144], "CGB", hex(d[0x143]), "SGB", hex(d[0x146]),
      "tipo", hex(d[0x147]), "ROM", hex(d[0x148]), "RAM", hex(d[0x149]), "versão", d[0x14C])
EOF
```

O motor do Game Boy aceita os tipos 0x11–0x13 (MBC3 sem relógio) e 0x19–0x1E (MBC5); o do Color, 0x00 (sem MBC), 0x01–0x03 (MBC1),
0x0F–0x13 (MBC3, com relógio em 0x0F e 0x10) e 0x19–0x1E (MBC5). Outros tipos são recusados com uma mensagem clara e código de saída 1.

## Adicionar um sistema novo

Em linhas gerais: criar `systems/<novo>/` com `src/` (o motor, `machine.h`, `machine_hooks.h` ou um `main.c` próprio), `tests/` (um
`engine_test.c` sem ROM de jogo, um `input_test.c`), `system.mk` e `mutations.py`; acrescentar `<novo>` à lista `SYSTEMS` do `Makefile`
e a `common/scripts/mutation-check.py`. Os critérios para o motor em si estão em
[criterios-de-criacao.md](criterios-de-criacao.md#criar-um-motor).
