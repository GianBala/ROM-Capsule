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
| `make GAME=Red` | compila `games/Pokemon-Red/build/pokered` |
| `make GAME=Red run` | compila e abre; `ROMFILE=outra.gb` troca a ROM, `ARGS="--scale 3"` passa opções |
| `./Pokemon-Red/jogar` | compila se faltar e abre; `ROM=outra.gb ./jogar --scale 3` |
| `make GAME=Red appimage` | monta `games/Pokemon-Red/dist/PokemonRed.AppImage` |
| `make appimages` | monta os 20 |
| `make GAME=Red windows` | monta `games/Pokemon-Red/dist/PokemonRed.exe` (Windows; veja [O executável do Windows](#o-executável-do-windows)) |
| `make windows-exes` | monta os 20 `.exe` (os de 3DS ficam de fora) |
| `make windows-exes-3ds` | monta os 8 `.exe` de 3DS, de 1,7 a 3,5 GiB cada (veja [O executável dos jogos de 3DS](#o-executável-dos-jogos-de-3ds)) |
| `make -j6 stubs-windows` / `stubs-linux` | os motores dos 20 jogos, sem ROM, que o launcher leva dentro |
| `make launcher-windows` / `launcher-appimage` | o launcher que se entrega: `build/launcher/RomCapsuleLauncher.exe` e `RomCapsuleLauncher-x86_64.AppImage` (ver [launcher.md](launcher.md)) |
| `make launcher-test` / `launcher-ui-test` | o núcleo do launcher e a interface dele, sem janela |
| `make docs-check` | links, âncoras e tabelas da documentação |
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
uma recompilação, apague só o binário (`rm games/Pokemon-<Jogo>/build/<binário>`).

Opções de compilação: `cc -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter`, SDL2 por `pkg-config`, `-lm`. O projeto compila sem avisos; um
aviso novo é defeito a corrigir.

## O arquivo `game.conf`

Cada jogo tem um `games/Pokemon-<Jogo>/game.conf` em sintaxe de shell (`CHAVE=valor`). O Makefile e os scripts leem o mesmo arquivo.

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
| `ROM` | só o nome do arquivo, dentro de `games/Pokemon-<Jogo>/rom/` |
| `APPIMAGE` | `Pokemon<Jogo>.AppImage`; o `.desktop` do usuário aponta para `games/Pokemon-<Jogo>/dist/<APPIMAGE>`, então não mude sem refazer a entrada |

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
| `games/Pokemon-<Jogo>/build/<binário>` | o jogo compilado |
| `build/<sistema>/` | binários dos testes do sistema |
| `build/gba-tests/`, `build/gbc-tests/`, `build/nds-tests/` | ROMs de teste baixadas (ignoradas pelo git) |
| `build/tools/appimagetool/` | o `appimagetool` baixado e conferido |
| `build/tools/sdl2-mingw/` | a SDL2 para MinGW baixada e conferida (só no empacotamento do Windows) |
| `games/Pokemon-<Jogo>/build/win/` | o `.exe` de desenvolvimento (`<binário>.exe`) e os recursos (`res.o`, `icon.ico`, manifesto) |

`games/Pokemon-<Jogo>/icon.h` e `assets/<binário>.png` são gerados por `make GAME=<Jogo> icon` e ficam na pasta do jogo (não em `build/`) porque
o ícone é parte do jogo.

## O AppImage

`make GAME=<Jogo> appimage` chama `common/scripts/appimage.sh <Jogo>`, que faz o caminho inteiro:

1. Baixa o `appimagetool` 1.9.1 do repositório oficial (`AppImage/appimagetool`) para `build/tools/appimagetool/` se faltar, e confere o
   SHA-256 `ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0`; se não bater, apaga o arquivo e falha.
2. Compila o jogo (`make GAME=<Jogo> build`).
3. Monta `games/Pokemon-<Jogo>/build/AppDir/` com o binário, a `libSDL2-2.0.so.0` (copiada com `ldd` do binário), a ROM como
   `usr/share/<binário>/rom.<extensão>`, o ícone `<binário>.png`, o `<binário>.desktop` e o `AppRun`.
4. Empacota com `appimagetool` (squashfs com zstd), gerando `games/Pokemon-<Jogo>/dist/<APPIMAGE>`.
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
| Game Boy | Red 2,0 MiB, Blue 2,1 MiB |
| Game Boy Color | Gold 2,4 MiB, Silver 2,4 MiB, Crystal 2,7 MiB, Yellow 2,2 MiB (medido em 18/10/2026, quando o Yellow ainda era do motor do Game Boy; o AppImage dele não foi regerado no motor do Color) |
| Game Boy Advance | FireRed 6,6, LeafGreen 6,6, Ruby 6,3, Sapphire 6,3, Emerald 8,2 MiB |
| Nintendo DS | Diamond e Pearl 25,7; Platinum 46,4; HeartGold e SoulSilver 55,3; Black e White 100,3; Black 2 e White 2 137 MiB |

### Se algo falhar

| Sintoma | Causa e saída |
| --- | --- |
| `Text file busy` ao gerar | o `.AppImage` está aberto ou montado (`--appimage-mount` esquecido): fechar o jogo ou encerrar o processo e repetir |
| SHA-256 do `appimagetool` não bate | download corrompido: o script apaga e falha; repetir com rede |
| `ROM não encontrado` | a ROM não está em `games/Pokemon-<Jogo>/rom/<ROM do game.conf>` |
| o AppImage não abre | falta `libfuse2` (`libfuse2t64` no Ubuntu 24.04) |
| `ModuleNotFoundError: PIL` | `sudo apt install python3-pil` |

## O executável do Windows

`make GAME=<Jogo> windows` chama `common/scripts/windows.sh <Jogo>` e gera `games/Pokemon-<Jogo>/dist/<Jogo>.exe` (o nome vem de `APPIMAGE` sem
`.AppImage`; `PokemonRed.exe`). É a mesma experiência do AppImage: **um arquivo só**, com a SDL2 ligada dentro e a ROM embutida; abrir com duplo
clique já joga. Uso pessoal, como o AppImage: o `.exe` contém a ROM, então não o distribua.

### Pré-requisitos

| Onde você compila | O que instalar |
| --- | --- |
| Linux (cross-compilação) | `sudo apt install gcc-mingw-w64-x86-64 binutils-mingw-w64-x86-64 make python3 python3-pil curl` |
| Windows (MSYS2, shell **MINGW64**) | `pacman -S make mingw-w64-x86_64-gcc mingw-w64-x86_64-binutils mingw-w64-x86_64-python-pillow curl tar` |

No MSYS2 abra o shell "MSYS2 MINGW64" (não o "MSYS" nem o Git Bash: o `gcc` do MinGW falha sem mensagem se o `PATH` tiver outras DLLs do
MinGW na frente). Para rodar o `.exe` basta o Windows 10 x64: a conexão entre janelas precisa dos sockets Unix da versão 1803, e caminhos com acento (como a pasta do usuário) precisam do UTF-8 como página de código, da 1903.

### O que o script faz

1. Baixa a SDL2 2.30.11 de desenvolvimento para MinGW (`libsdl-org/SDL`) para `build/tools/sdl2-mingw/` se faltar, e confere o SHA-256
   `0590db0a47b564aab92499ed03eaa75db9aee17c371080caa3b05df9d49d9ff9`.
2. Compila o jogo com `make GAME=<Jogo> build-win` (`x86_64-w64-mingw32-gcc`, `-static`, SDL2 estática, sem DLLs ao lado). Antes,
   `common/scripts/winres.sh` gera `games/Pokemon-<Jogo>/build/win/res.o` com o ícone do arquivo (`.ico` feito de `assets/<binário>.png`), as informações
   de versão e o manifesto.
3. Acrescenta ao fim do `.exe` a ROM e um trailer de 40 bytes (`PKNPACK1`, tamanho, extensão, início do SHA-256 da ROM), em `dist/`.
4. No Windows, roda `<Jogo>.exe --integrate`, que cria o atalho `<Nome>.lnk` ao lado do `.exe`, na `dist\`.

Outra ROM: `ROMFILE=/caminho/outra.gb make GAME=Red windows`. Executável de desenvolvimento, sem ROM embutida e com console:
`make GAME=Red build-win WIN_SUBSYS=-mconsole` (gera `games/Pokemon-Red/build/win/pokered.exe`, que recebe a ROM na linha de comando como no Linux).

### O que o `.exe` faz ao abrir (o papel do `AppRun`)

`common/src/winpack.c` (com `packrun.c`, que é comum ao Linux; ver [o ELF do Linux e os executáveis do launcher](#o-elf-do-linux-e-os-executáveis-do-launcher-trailer-v2)), chamado no começo do `main`:

- se não houver ROM embutida, não faz nada (executável de desenvolvimento);
- **não extrai a ROM**: o motor a lê de dentro do próprio `.exe` (ver [Sem extração](#sem-extração-a-rom-é-lida-de-dentro-do-executável)). A ROM que versões antigas do `.exe`
  extraíram para `%LOCALAPPDATA%\<DIR>\` (`rom-<id>.<extensão>`, ou `<Nome>.<ext>` com o marcador `.rom-id`) é apagada na primeira abertura, porque seria uma cópia a mais no disco;
- **cria o atalho**, a cada execução e sem repetir trabalho: um só, `<Nome>.lnk`, **na mesma pasta do `.exe`** (a `dist\` de quem usa o que o `windows.sh` gera), com `--perfil auto`
  (abre no primeiro perfil livre: o primeiro clique cai no perfil 1 e o segundo, com o primeiro jogo aberto, no perfil 2). Se o `.exe` for renomeado ou o argumento mudar, a próxima
  execução corrige o alvo; se o `.exe` for para outra pasta, o atalho nasce lá (o que ficou na pasta antiga aponta para o caminho velho). Sem poder escrever na pasta do `.exe`
  não há atalho e o jogo abre do mesmo jeito. **Nada é criado no menu Iniciar:** `<Nome>.lnk`, `<Nome> (perfil 2).lnk` e `<Nome> (troca).lnk` que versões anteriores deixaram em
  `%APPDATA%\Microsoft\Windows\Start Menu\Programs\` são apagados na mesma hora. O ícone do arquivo e da barra de tarefas vem do recurso embutido;
- cria `%APPDATA%\<DIR>\` (a mesma pasta de `SDL_GetPrefPath`, onde ficam `settings.cfg` e os perfis) e executa o jogo com
  `<o próprio .exe> --rom-offset <onde a ROM começa> --rom-size <tamanho> --save %APPDATA%\<DIR>\<ID>.sav <argumentos recebidos>`;
- `--integrate` só cria o atalho e sai; `--unintegrate` apaga o atalho ao lado do `.exe` (e os de versões anteriores, no menu Iniciar) e sai (no Linux é apagar o `.desktop` à mão).

Aberto de um terminal, o `.exe` (que é um programa de janela) tenta ligar a saída ao terminal; com a saída redirecionada, respeita o redirecionamento.
Erros ao criar as pastas dos dados ou ao ler a ROM aparecem numa caixa de mensagem.

### O executável dos jogos de 3DS

As imagens de 3DS têm de 2 a 4 GiB, e foram as primeiras a **não ser extraídas** (hoje nenhum sistema extrai): o `windows.sh` embute só a imagem até o fim da última partição da tabela do NCSD (de 1,7 a 3,5 GiB
no total) e a identificação do trailer é o SHA-256 do cabeçalho de 16 KiB mais o tamanho, sem ler os gigabytes. Ao abrir, o `winpack.c` roda o motor com
`<o próprio .exe> --rom-offset <onde a ROM começa> --rom-size <tamanho> --save %APPDATA%\<DIR>\<ID>.sav <argumentos recebidos>`, e o motor lê direto de dentro do `.exe`; nada
vai para `%LOCALAPPDATA%`. O atalho ao lado do `.exe` e o `--integrate` funcionam como nos outros. O que foi verificado e o que não foi está em
[Nintendo 3DS](sistemas/nintendo-3ds.md#empacotamento).

### O ELF do Linux e os executáveis do launcher (trailer v2)

O launcher (`launcher/`, plano em [launcher/PLANO.md](../launcher/PLANO.md)) monta o executável de um jogo sem compilador: copia o motor já compilado, anexa a ROM e um trailer. O formato está em
`common/src/packfmt.h` e vale também para o `windows.sh` (v1) e para o que o motor lê no começo do `main`:

```
v1: [executável][ROM][ "PKNPACK1" | u64 rom_size | ext[8] | id[16] ]                                              40 bytes
v2: [executável][ROM][conf][ "PKNPACK2" | u64 rom_size | ext[8] | id[16] | u32 conf_len | u32 flags ]            48 bytes
```

A `conf` são linhas `chave=valor`; hoje só existe `data_dir` (a pasta dos saves, das configurações e da ROM extraída; `.` = a pasta do próprio executável, o modo portátil). As flags são
`NO_SIDE_LNK` (não criar o `<Nome>.lnk` ao lado do `.exe`), `NO_DESKTOP_INTEGRATION` (não mexer em atalhos nem ícones) e `SUBFOLDERS` (com `data_dir`: os saves em `<pasta>/saves`, a ROM em `<pasta>/rom` e o `settings.cfg` em `<pasta>`, a pasta organizada do launcher). Sem `data_dir`
valem as pastas padrão de sempre. Com ele, a ROM extraída, o save e o `settings.cfg` ficam na pasta indicada (o motor recebe também `--config`), e o argumento do usuário na linha de comando continua valendo mais que o injetado.
Nada se extrai: versões anteriores gravavam a ROM como `<Nome>.<ext>` (com o marcador oculto `.rom-id`) ou `rom-<id>.<ext>`, e o motor novo apaga essas cópias na primeira abertura (só os `rom-*` e o `<Nome>.<ext>` que tem o marcador ao lado).
O motor refaz o atalho `<Nome>.lnk` (o adaptativo, `--perfil auto`) ao lado do executável a cada abertura, salvo com `NO_SIDE_LNK`.

O que o motor faz com o trailer é de `common/src/packrun.c` (comum ao Windows e ao Linux: pastas, limpeza da ROM que versões anteriores extraíam, reescrita da
linha de comando) e `common/src/packfmt.c` (a leitura); `winpack.c` e `linuxpack.c` só dizem onde ficam as pastas padrão e cuidam do que é de cada sistema (console e atalhos no Windows).
No Linux, `make GAME=<Jogo> build-linux` gera `games/Pokemon-<Jogo>/build/linux/<binário>`, um **ELF estático que só exige a glibc** (2,2 a 2,4 MB; a SDL2 vem de `common/scripts/sdl2-linux.sh`, e as
bibliotecas de janela, som e controle são carregadas em tempo de execução). Quando traz ROM embutida, o `linuxpack.c` passa o próprio ELF ao motor (a ROM é lida de dentro dele) e o save vai para
`~/.local/share/<DIR>/<ID>.sav`, a mesma pasta e o mesmo arquivo do AppImage (um save feito por um serve para o outro). Sem ROM embutida, ou dentro de um AppImage (que recebe a ROM do `AppRun`), não faz nada.
A prova é `launcher/tests/motores.sh` (um motor de verdade com uma ROM sintética, num ambiente de areia) e `make launcher-test`.

### Sem extração: a ROM é lida de dentro do executável

Desde 17/11/2026 nenhum sistema extrai a ROM do executável. O `packrun.c` troca a linha de comando por `<o próprio executável> --rom-offset N --rom-size M --save ...`, e cada motor lê a
ROM dessa faixa do arquivo (`common/src/romsrc.h`): GB, GBC e GBA a carregam inteira na memória a partir do deslocamento (`gb_load_at` e `gba_load_at`); o DS mapeia o arquivo
(`nds_load_profile_at`, com o mapeamento começando no alinhamento de 64 KiB abaixo do deslocamento e `rom` apontando para o primeiro byte da ROM; no Windows, o `pn_mmap` de
`compat.c` aceita esse deslocamento); o 3DS já fazia assim. Sem as duas opções a ROM é o arquivo inteiro, como sempre foi (`./jogar`, o AppImage e os testes).

O ganho é não haver uma segunda cópia da ROM no disco (de 1 MiB a 512 MiB por jogo), nem a espera da primeira abertura, nem a pasta `rom/` do modo organizado; saíram do código a conferência por
tamanho, o marcador `.rom-id` e as armadilhas dos nomes 8.3 e do arquivo oculto. O executável continua sendo uma cápsula: copiado para outro computador, funciona sem nada do original. A prova é o
`launcher/tests/motores.sh` (os motores de verdade do Red e do Diamond abrindo a ROM do meio do executável) e os testes `*_load_at` de cada `engine_test`.

### Diferenças em relação ao AppImage

| | AppImage | `.exe` |
| --- | --- | --- |
| compressão da ROM | squashfs/zstd (DS: 25 a 137 MiB) | nenhuma: o `.exe` tem o tamanho da ROM mais ~2 MiB (o DS de 128 MiB dá ~130 MiB) |
| ROM em uso | lida direto do squashfs | lida direto de dentro do `.exe` (`--rom-offset` e `--rom-size`): não há segunda cópia no disco |
| saves e configurações | `~/.local/share/<DIR>/` | `%APPDATA%\<DIR>\` |
| trava de save (duas janelas, mesmo save) | `flock` | `LockFileEx` (`common/src/compat.c`) |
| conexão entre janelas | socket Unix `SOCK_SEQPACKET` em `$XDG_RUNTIME_DIR`, só o mesmo usuário (`SO_PEERCRED`) | socket Unix `SOCK_STREAM` do Winsock em `%LOCALAPPDATA%\pokemon-native\`, com as mensagens remontadas (tamanho fixo); só o mesmo usuário pela permissão da pasta do perfil |
| segunda cópia do jogo | ação "Abrir perfil 2" do `.desktop` (`--perfil 2`) | o próprio atalho `<Nome>.lnk` ao lado do `.exe`, que abre com `--perfil auto` (primeiro perfil livre) |

A camada `common/src/compat.h`/`compat.c` dá ao Windows os nomes POSIX que o motor usa (`flock`, `mmap`, `fsync`, `rename` que troca o
destino, `gmtime_r`), de modo que as linhas que gravam o save e abrem a ROM são as mesmas nos dois sistemas. O manifesto do `.exe` liga o UTF-8 como
página de código (caminhos com acento funcionam em `fopen`) e o DPI por monitor (a janela fica nítida com ampliação de tela).

### O que foi verificado e o que não foi

Verificado em 27/10/2026, num Windows 11 x64, compilando com o MSYS2 (gcc 15.1):

| Verificação | Resultado |
| --- | --- |
| compilação dos 20 jogos (`make GAME=<Jogo> build-win`) | sem avisos |
| capturas sem janela dos 20 jogos com as ROMs reais (o roteiro de `capturas.sh`: 1400 quadros, 3 imagens por jogo) comparadas com `docs/referencia/SHA256SUMS`, gerado no Linux | **60 de 60 hashes idênticos**: o Windows desenha exatamente o que o Linux desenha |
| ROMs de teste de terceiros (harnesses compilados com o `gcc` do MinGW) | Game Boy 72/72, Color 95/95, GBA todas, DS 23/23 |
| `.exe` empacotados com ROM real (Red, Gold, FireRed, Diamond, Black), abertos com janela por 600 quadros | saem com código 0 em 10,5 s (tempo real); título da janela certo; ROM extraída idêntica à original (SHA-256); segunda abertura do Black (256 MiB) em 1,3 s, sem reextrair |
| `.exe` com ROM sintética | save e trava na pasta certa, atalhos com acento (na época no menu Iniciar; hoje o atalho fica ao lado do `.exe`), segunda janela com o mesmo save recusada |
| áudio | SDL com WASAPI abre 44100 Hz estéreo (parâmetros do jogo) e consome a fila de amostras |
| controles | o subsistema de controles inicia e aceita um joystick virtual (a lógica de mapeamento é o código comum, coberta pelos testes do Linux) |
| conexão entre janelas, `link.c` real, dois processos | 4.000.000 de mensagens em ordem, sem perda nem corrupção; um terceiro jogo é recusado com "Conexão ocupada" sem afetar o par |
| conexão com jogos reais: Red e Blue (GB), FireRed e LeafGreen (GBA) | "Conectado com ...", rodam 3000/1500 quadros, a despedida chega ao outro lado |

**Não verificado:** o `windows.sh` num Linux (a cross-compilação), a troca de Pokémon completa entre duas janelas (o handshake e o fluxo de dados foram testados, mas não uma troca jogada na tela de janelas reais; sem janela, Red↔Blue foi jogada em 12/11/2026, ver [conexao-entre-janelas.md](conexao-entre-janelas.md#verificação)), um controle físico e o som aos ouvidos, o `e2e` (Xephyr, só do Linux), os outros 15 jogos empacotados (as capturas cobrem os 20 sem janela) e o Windows anterior ao 10 1803. **A suíte do repositório (`make test`, `make test-roms` e a verificação por mutação) passou a rodar no Windows em 6/11/2026**: ver [conformidade-2026-11-11.md](conformidade-2026-11-11.md) e a seção "Como repetir no Windows" de lá (`common/tests/testcompat.h` dá aos testes os nomes POSIX no MinGW). Depois de mexer em `link.c`, `compat.*` ou `winpack.c`, rode a suíte nos dois sistemas.
dados foram testados, mas não uma troca jogada na tela de janelas reais; sem janela, Red↔Blue foi jogada em 12/11/2026, ver [conexao-entre-janelas.md](conexao-entre-janelas.md#verificação)), um controle físico e o som aos ouvidos, a suíte do repositório (`make test`, mutações,
`e2e`) no Windows (os testes usam `socketpair`, `mkdtemp` e Xephyr, só do Linux; os harnesses de ROM foram compilados com um cabeçalho de
compatibilidade fora do repositório, e o `/tmp` virou `E:	mp`), os outros 15 jogos empacotados (as capturas cobrem os 20 sem janela) e o Windows
anterior ao 10 1803. Depois de mexer em `link.c`, `compat.*` ou `winpack.c`, rode `make test` no Linux: o caminho POSIX dessas linhas foi
preservado, mas não foi compilado nesta máquina.

### Se algo falhar

| Sintoma | Causa e saída |
| --- | --- |
| `gcc` sai com código 1 sem mensagem (MSYS2) | DLLs de outro MinGW na frente no `PATH`: use o shell "MSYS2 MINGW64" ou ponha `/c/msys64/mingw64/bin` primeiro |
| `windres: preprocessing failed` | o mesmo problema, ou falta `binutils` do MinGW |
| `compilador MinGW-w64 não encontrado` | instale o pacote da tabela de pré-requisitos ou aponte `WIN_CC=` |
| `python3 com Pillow não encontrado` | `pip install pillow` (no Windows, `python3` pode ser só o atalho da Microsoft Store: o script tenta `python` e `py`) |
| o `.exe` não gera ("Permission denied") | o `.exe` antigo está aberto: feche o jogo |
| "Não foi possível criar a pasta dos dados" | a pasta dos saves e das configurações (`%APPDATA%\<DIR>` ou a escolhida no launcher) não aceita gravação |
| "Conexão indisponível" no título | Windows sem sockets Unix (anterior ao 10 1803) ou pasta `%LOCALAPPDATA%\pokemon-native` sem permissão |
| SmartScreen avisa ao abrir | o `.exe` não é assinado; "Mais informações" e "Executar assim mesmo" |

## Ícones

`assets/<binário>-src.png` é a imagem original (PNG quadrado, de preferência 256x256 com transparência). `make GAME=<Jogo> icon` gera:

- `assets/<binário>.png`: 256x256, cantos arredondados (raio de 22% do lado, máscara com supersampling 8x) e um contorno duplo (um anel
  branco translúcido por fora e um preto translúcido por dentro, cada um com 1,2% do lado e no mínimo 1,5 px), para o arredondamento aparecer
  sobre fundo claro e escuro;
- `icon.h`: o mesmo ícone em 64x64 RGBA, embutido no executável para o ícone da janela.

**Critério de aceitação do ícone** (`make GAME=<Jogo> icon-check`): o contorno precisa ter diferença de luminosidade de pelo menos 12 L* em
relação ao fundo em 95% dos pontos, sobre quatro fundos (branco, cinza-claro, cinza-escuro, preto) e quatro tamanhos (256, 128, 64 e
32 px); o script grava uma folha de contato em `games/Pokemon-<Jogo>/build/icon-check.png`. Os 20 ícones passam.

## A fonte do menu

`common/src/font.h` é uma fonte 8x16 de 1 bit (Latin-1, U+0020–U+00FF) rasterizada de DejaVu Sans Mono Bold por `common/scripts/gen-font.py`.
Só precisa ser refeita se a fonte do menu mudar (`python3 common/scripts/gen-font.py`, da raiz). A licença da fonte (Bitstream Vera) pede que o aviso acompanhe o programa: está no [THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md).

## Adicionar um jogo de um sistema que já existe

1. Crie `games/Pokemon-<Jogo>/rom/` e `games/Pokemon-<Jogo>/assets/` e ponha a ROM e a imagem original (`assets/<binário>-src.png`).
2. Crie `games/Pokemon-<Jogo>/game.conf` copiando o de um jogo do mesmo sistema; troque os valores. `ID`, `DIR`, `BIN` e `APPIMAGE` precisam ser
   únicos e seguir as regras da tabela acima.
3. `ln -s ../../common/scripts/jogar games/Pokemon-<Jogo>/jogar`.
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
