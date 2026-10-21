# Reprodução da revisão de fidelidade (18/10/2026)

Esta pasta guarda os executores e os roteiros usados em [../revisao-fidelidade-2026-10-18.md](../revisao-fidelidade-2026-10-18.md), mais os patches testados.
**Nada daqui faz parte do produto**: são ferramentas de diagnóstico, com caminhos de trabalho que você deve ajustar. Elas não rodam no `make test` nem no `make check`.

## Layout esperado

Escolha uma pasta de trabalho (`W`, fora do repositório) e monte:

```
W/ref/            mgba/ (clone do mGBA), build/ (cmake), mref.c, mref   <- referência GB/GBC/GBA
W/melon_ref/      src/ (clone do melonDS), build/, mref_ds.cpp, mref_ds <- referência DS
W/fid/            os scripts desta pasta (copiados), out/ (resultados)
```

Os scripts usam `~/Documents/Code/Pokemon-Native` como `R` e procuram os executores em `../ref/mref` e `../melon_ref/mref_ds` a partir da própria pasta `fid/`.

## Compilar as referências

```sh
# mGBA (só a biblioteca, sem Qt/SDL), em W/ref
git clone --depth 1 https://github.com/mgba-emu/mgba.git mgba
cmake -S mgba -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_QT=OFF -DBUILD_SDL=OFF -DBUILD_LIBRETRO=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DBUILD_TEST=OFF \
      -DBUILD_SUITE=OFF -DBUILD_EXAMPLE=OFF -DUSE_EPOXY=OFF -DUSE_FFMPEG=OFF -DUSE_PNG=OFF -DUSE_ZLIB=OFF -DUSE_LIBZIP=OFF -DUSE_SQLITE3=OFF -DUSE_LUA=OFF \
      -DUSE_EDITLINE=OFF -DUSE_DISCORD_RPC=OFF -DENABLE_SCRIPTING=OFF -DM_CORE_GB=ON -DM_CORE_GBA=ON \
      -DM_CORE_DS=OFF -DBUILD_GL=OFF -DBUILD_GLES2=OFF -DBUILD_GLES3=OFF -DUSE_ELF=OFF -DUSE_MINIZIP=OFF -DBUILD_UPDATER=OFF   # opções que também faltavam no mGBA de 21/10/2026
ninja -C build
D="-DENABLE_VFS -DENABLE_VFS_FD -DENABLE_DIRECTORIES -DENABLE_DEBUGGERS -DM_CORE_GB -DM_CORE_GBA -DUSE_PTHREADS -D_GNU_SOURCE"
cc -O2 $D -I mgba/include -I build/include mref.c build/libmgba.a -o mref -lm -lpthread

# melonDS (só o núcleo), em W/melon_ref
git clone --depth 1 https://github.com/melonDS-emu/melonDS.git src
cmake -S src -B build -G Ninja -DBUILD_QT_SDL=OFF -DENABLE_OGLRENDERER=OFF -DENABLE_JIT=OFF -DENABLE_GDBSTUB=OFF -DENABLE_LTO_RELEASE=OFF -DUSE_CCACHE=OFF -DCMAKE_BUILD_TYPE=Release
ninja -C build core teakra
g++ -O2 -std=c++17 -DARCHITECTURE_x86_64=1 -Isrc/src -Isrc/src/teakra/include -Ibuild/src mref_ds.cpp build/src/libcore.a build/src/teakra/src/libteakra.a -o mref_ds -lpthread -lm
```

O que o `cmake` aceita muda entre versões do mGBA; se uma opção não existir, remova-a. Os dois executores foram escritos contra os repositórios de 18/10/2026.

## Executores

| Arquivo | O que faz |
| --- | --- |
| `mref.c` | roda uma ROM de GB, Color ou GBA no mGBA sem janela, com `--press`, `--cmp` (compara com a captura nossa numa janela de quadros), `--dump`, `--audio`; `--dmg` força o modelo DMG |
| `mref_ds.cpp` | o mesmo para o DS no melonDS (`--touch`, `--shot`, `--audio`); define o relógio como o horário local do PC |
| `cmp_game.sh JOGO gb\|gbc\|gba FRAMES PASSO "ENTRADAS" [flags]` | roda o nosso binário e o `mref` com as mesmas entradas e imprime a diferença por quadro (`SAVE=arquivo` usa uma **cópia** do save nos dois) |
| `cmp_ds.sh JOGO FRAMES PASSO "ENTRADAS"` | o mesmo para o DS |
| `walk.py`, `walkds.py`, `mash_ds.py` | geram as entradas: passeio aleatório de semente fixa (GB/GBA e DS) e o roteiro de "jogo novo" do DS |
| `newgame_ds.sh JOGO FRAMES` | roteiro de jogo novo do DS nos dois motores, capturas a cada 250 quadros |
| `savetest2.sh JOGO` | GBA: jogo novo, salvar dentro do jogo no nosso motor e no mGBA, e abrir cada save nos dois |
| `aud_ours.c`, `aud_nds.c`, `aud_cmp.py` | gravam o áudio do nosso motor e comparam envelope e espectro com a gravação da referência (`--audio`) |
| `sbs.py JOGO QUADRO` | imagem lado a lado (nosso, referência, diferença) |
| `chaos.py`, `soak.sh` | entradas aleatórias para rodar um jogo sob sanitizadores (compile o motor do sistema com `-fsanitize=address,undefined` em `san_<sistema>`) |

Limites do nosso executor sem janela: 256 `--press` e 64 `--shot` (GB, Color e GBA; o DS aceita 4096 e 128); ao passar disso ele imprime a mensagem de uso e sai com 2.
**Confira o código de saída** antes de ler "0 diferenças".

## Patches testados (não aplicados ao código)

- [patches/gba-matriz-bg.diff](patches/gba-matriz-bg.diff): F1, matrizes de BG2 e BG3 em identidade (`bus.c` e `bios.c`).
- [patches/nds-mistura-3d.diff](patches/nds-mistura-3d.diff): F2, mistura do pixel 3D pelo alfa do pixel (`ppu.c`).
- [patches/nds-poligonos-fora-da-tela.diff](patches/nds-poligonos-fora-da-tela.diff): F5, descarte dos polígonos inteiramente fora dos lados da tela (`gpu3d.c`).

Para conferir que aplicam e que as suítes seguem passando, sem tocar no repositório: copie o projeto (sem `build/`, `rom/`, `dist/`), `git apply` os dois arquivos na cópia e
rode `make test SYS=gba` e `make test SYS=nds`. Se for aplicá-los de verdade, acrescente os testes de regressão citados em cada seção do relatório e rode `make capturas
BASE=docs/referencia`: com os três patches só deve mudar o hash do SoulSilver no quadro 900 (a tela de hoje está errada); regere-o e confira que mais nenhum mudou.
