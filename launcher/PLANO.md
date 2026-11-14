# Plano do launcher do Pokemon-Native

Planejado em 13/11/2026 pelo Opus 5.5 (arquiteto) a partir do pedido do dono. Este arquivo é a referência das fases de construção; o protótipo visual da interface
(seção J) é avaliado antes de qualquer código do launcher. Os números marcados "(suposição)" não foram verificados.

## Pedido

Um launcher que dispensa MSYS2, `make` e a pasta `rom/`: `.exe` no Windows e `.AppImage` no Linux, cada um independente (nada instalado, nenhum arquivo externo além da ROM).
Lista dinâmica de todos os jogos do repositório, cada um com o seu ícone. Ao escolher um jogo, o navegador de arquivos escolhe a ROM; a ROM de outro jogo é bloqueada.
Caixas de atalho (área de trabalho e menu Iniciar), caminho dos arquivos do jogo (ROM extraída, configurações, saves) ou "Caminho padrão". Botão "Criar build" que, ao
terminar, vira "Jogar" e mostra a seleção de perfil (Perfil 1 padrão; o motor já aceita 1 a 4).

## Resumo executivo

1. **"Criar build" sem compilador:** o launcher leva dentro os motores já compilados, um por jogo (os mesmos `.exe` de hoje, sem ROM). Criar a build é copiar o motor, anexar a ROM
   e um trailer no mesmo formato `PKNPACK1` do `windows.sh`, mais uma variante `PKNPACK2` para quando o usuário escolhe outra pasta. Nada é compilado na máquina do usuário.
2. **Tamanho medido:** os 20 motores do Windows somam 42,7 MB; comprimidos juntos, 4,75 MB (xz) ou 4,92 MB (zstd). Com os 8 de 3DS, 6,85 MB.
3. **Linux:** o resultado não é um AppImage de verdade, e sim um ELF único com a SDL2 estática, a ROM no fim e um `linuxpack.c` irmão do `winpack.c`. O usuário não precisa de FUSE,
   `mksquashfs` nem `appimagetool`. O launcher em si é entregue como `.AppImage`.
4. **Pilha:** núcleo em C11 sem SDL (testável sem janela) e interface em **Dear ImGui + SDL3**, tudo estático num arquivo só. O SDL3 traz o diálogo de arquivos nativo (Windows:
   `IFileDialog`; Linux: portal XDG, com zenity como reserva).
5. **Catálogo:** gerado na compilação a partir dos `Pokemon-*/game.conf`, que ganham 3 chaves: `ORDEM`, `ROM_CODE`, `ROM_SHA1`. Os 8 jogos de 3DS aparecem desabilitados, com "Em breve".
6. **Validação da ROM:** lê o cabeçalho de verdade (código do jogo, checksum, tamanho) e o SHA-1. Três resultados: verificada, reconhecida (mesmo jogo, outra região ou revisão: aceita
   com aviso) e bloqueada (outro jogo, outro sistema, danificada, criptografada).
7. **Muda no código existente, em três pontos:** (a) o atalho do menu Iniciar precisa ir numa subpasta, porque o `winpack.c` apaga `<Nome>.lnk` da raiz a cada execução;
   (b) o `winpack.c` precisa aceitar a pasta de dados vinda do trailer; (c) a pasta escolhida é sempre `<escolhida>/<DIR>/`, porque o `winpack.c` apaga todo `rom-*` da pasta onde extrai.
8. **Fases:** F0 a F8. A F1 prova, sem ROM real, que o arquivo montado pelo launcher é idêntico byte a byte ao do `windows.sh`.
9. **Correção do pedido:** a maior ROM do DS tem 512 MiB (Black 2 e White 2), não 137 MiB (esse é o tamanho do AppImage comprimido). Com motor e cópia extraída ocupam cerca de 1,03 GiB.
10. **Decisões do dono:** seção K, cada uma com um padrão recomendado.

---

## Andamento (construção iniciada em 13/11/2026, depois da aprovação do protótipo)

| Fase | Estado | Como rodar a prova |
| --- | --- | --- |
| F0 viabilidade | **feita** | `launcher/scripts/build-f0.sh` (Windows e, no contêiner, Linux), `testa-dialogo-win.ps1`, `appimage-f0.sh` |
| F1 formato e montagem | **feita** | `make launcher-test`, `make launcher-test-san` (Linux), `make launcher-equiv` |
| F2 identificação | **feita** | `make launcher-test`; `launcher/tests/roms_reais.sh` (usa as ROMs em `Pokemon-*/rom/`, só leitura) |
| F3 motores (trailer v2, `linuxpack.c`, `build-linux`) | **feita** | `launcher/tests/motores.sh` (Windows e Linux), `make launcher-test`, `make test` |
| F4 bloco de motores (`pack-stubs.py`, `stubs.c`) | **feita** | `make launcher-test` (inclui `launcher/tests/stubs_test.py`), `make -j6 stubs-windows` / `stubs-linux` |
| F5 caminhos, estado, saves, processos, atalhos | **feita** | `make launcher-test` e `launcher-test-san` |
| F6 a F8 | a fazer | |

**F0, o que se mediu.** Windows: um `.exe` estático de 3,5 MB, que só importa DLLs do próprio sistema, abre com Direct3D 11 (primeiro quadro em ~0,3 s) e os dois diálogos nativos ("Abrir", "Procurar Pasta") abrem de verdade.
Linux: um ELF estático de 3,3 MB (compilado no Ubuntu 20.04) que só exige `libc`, `libm`, `libdl` e `libpthread` (glibc ≥ 2.29); X11, Wayland, D-Bus, EGL e udev são carregados por `dlopen`. Rodou no Ubuntu 24.04 (WSLg) com X11/OpenGL e com
Wayland. O AppImage de teste (2,4 MB) roda direto no Ubuntu 24.04 **sem `libfuse2`** (a suposição da seção B se confirmou); `--appimage-extract-and-run` funciona como reserva.
Descobertas que mudam o plano:
1. O pacote `SDL3-devel-*-mingw` só traz a DLL (4,5 MB) e a biblioteca de importação, sem `libSDL3.a`: a SDL3 estática é compilada do código-fonte (`launcher/scripts/sdl3-static.sh`, SHA-256 fixo, sem áudio, joystick, câmera, sensores e GPU).
2. **Sem portal e sem zenity, o diálogo de arquivos falha na hora** ("File dialog driver unsupported") e a chamada leva ~0,5 s para voltar (a SDL testa o portal e o `zenity --version` quatro vezes). Isso confirma que o navegador de arquivos próprio (reserva da seção B) é obrigatório
   e que o diálogo nativo deve ser chamado fora da thread da interface.
3. O caminho do zenity foi verificado com um zenity falso: o `--file-selection` e o `--directory` saem com os filtros certos e um caminho com acento (`Pokémon`) volta íntegro, em UTF-8. **O caminho do portal XDG não foi verificado** (nenhuma máquina daqui tem GNOME ou KDE).
4. O ambiente de build Linux é o contêiner `launcher/docker/Dockerfile.linux` (Ubuntu 20.04); o Docker Desktop do Windows serve para isso.
**Não verificado na F0:** Windows 11 limpo (esta máquina não é limpa; só se conferiu que as DLLs importadas são do sistema), Fedora, GNOME/KDE reais, e uma pessoa escolhendo um arquivo numa pasta com acento no diálogo do Windows.

**F1.** `common/src/packfmt.h` (formato), `launcher/core/{hash,plat,pack}.[ch]` e a ferramenta `pkn-pack` (`build`, `info`, `hash`). Prova: o executável montado é **idêntico, byte a byte**, ao do bloco Python do `windows.sh` (extraído na hora, sem
compilar jogo nenhum nem tocar nos `dist/`) em 8 casos (um por sistema, tamanhos tortos, 3DS com e sem preenchimento, motor real do Red) e ao `Pokemon-Red/dist/PokemonRed.exe` real; 80 verificações sob ASan/UBSan no Linux, com caminhos em UTF-8.

**F2.** Os 28 `game.conf` ganharam `ORDEM`, `ROM_CODE`, `ROM_SHA1` (e `LAUNCHER=em-breve` nos de 3DS); `launcher/tools/gen-catalog.py` gera `build/launcher/catalog.c` e **falha com mensagem** se faltar algo, se um código for prefixo de outro ou se um SHA-1 não estiver na tabela de
`docs/jogos.md` (`make -C launcher check-docs`). `core/romid.c` identifica pelo conteúdo. Prova: 1528 verificações (um cabeçalho sintético por jogo, todos os 380 cruzamentos, ROM danificada, compactada, código desconhecido, cancelamento) e as **20 ROMs reais** dão
VERIFIED com o próprio jogo e OTHER_GAME apontando o jogo certo com outro escolhido, no Windows e no Linux. Correções ao plano: o título do Crystal tem um NUL no meio (`PM_CRYSTAL\0BYTE`), então o código é comparado sobre os bytes brutos; no GBA a prova usa o início do
logotipo (`24 FF AE 51`), o `0x96` e o checksum, não o logotipo inteiro; os de 3DS só são reconhecidos pelo formato (a identificação deles espera o motor abrir os jogos).

**F3.** O leitor do trailer (v1 e v2) é um só, `common/src/packfmt.c`, usado pelo launcher e pelos motores. `common/src/packrun.c` faz o que o motor faz com a ROM embutida (pastas padrão, escolhida ou portátil com `.`; extração com arquivo temporário e troca atômica; limpeza das `rom-*` antigas;
`--save` e `--config` injetados; 3DS com `--rom-offset`/`--rom-size`) e `winpack.c` ficou só com o que é do Windows (console e atalhos, agora respeitando as flags do trailer). `linuxpack.c` é novo, e os três motores o chamam (3 linhas cada). O Makefile ganhou `build-linux`
(SDL2 estática de `common/scripts/sdl2-linux.sh`): ELFs de 2,2 a 2,4 MB que só exigem `libc`, `libm`, `libdl` e `libpthread` (glibc ≥ 2.29), sem avisos de compilação. Prova: o trailer v1 continua idêntico ao do `windows.sh` (F1); a suíte do `pack_run` (1557 verificações, ASan/UBSan e LeakSanitizer limpos no Linux);
`launcher/tests/motores.sh` roda o motor de verdade do Red numa ROM de Game Boy sintética, num ambiente de areia (APPDATA, LOCALAPPDATA e HOME apontam para `build/tmp`), e confere que a ROM e o save (a trava `.sav.lock`, que o motor cria no caminho exato) vão **só** onde o trailer manda (padrão, pasta escolhida com acento, portátil), que as flags
controlam o atalho e que o `--integrate` e o motor sem ROM seguem como antes: 21 de 21 no Windows e 18 de 18 no Linux. `make test` dos cinco sistemas passa nas duas plataformas, e um jogo de cada sistema (Gold, FireRed, HeartGold, X) compila para Windows e para Linux.
Achados no caminho: (1) o arquivo que o `fopen` cria no Linux tem permissão 644 e o jogo nunca abriria, então `pkn_build` agora faz `chmod 755`, com teste; (2) o motor só grava o `.sav` quando o jogo escreve na RAM, então a prova do caminho é a trava; (3) o novo argv é um bloco único de memória (liberável com um `free`), em vez de strings soltas.
**F4.** `make -j6 stubs-windows` e `stubs-linux` compilam os 20 motores em paralelo (sem nenhum aviso). `launcher/tools/pack-stubs.py` os reúne num bloco que o `stubs.c` lê, confere e descomprime (decodificador zstd de arquivo único vendorizado em `launcher/third_party/zstd`, v1.5.7 com SHA-256 do tarball conferido). **Desvio do plano:** um bloco só, em vez de um por
sistema. Medido: os 20 motores do Windows (44,3 MB) viram **4,57 MB** num bloco contra 6,33 MB em blocos por sistema (os motores dividem muito código), e os 20 do Linux (46,5 MB) viram **2,05 MB**; descomprimir leva ~0,1 s, bem menos que copiar a ROM. O formato continua aceitando vários blocos. Prova (`stubs_test.py`): motores sintéticos voltam byte a byte; a política recusa executável com ROM embutida, motor de mais de
8 MiB, chave repetida e sistema desconhecido; **150 corrupções aleatórias do bloco** (bytes trocados, zerados, truncado, índice adulterado) nunca travam o leitor, e tudo o que ele aceita sai idêntico; e os 20 motores reais voltam com o SHA-256 certo (406 verificações no Windows, 413 no Linux).

**F5.** `core/paths` (pastas padrão, escolhida, área de trabalho e menu, com variáveis de ambiente para os testes), `core/state` (INI com leitura tolerante e gravação atômica), `core/saves` (caminho e data de cada perfil, a sonda da **mesma trava que o motor usa**, e a migração que copia e nunca sobrescreve sem guardar `.bak-AAAAMMDD`), `core/spawn` (abre o jogo desligado do launcher, com sessão própria no Linux) e `core/shortcut_win.c` / `shortcut_linux.c` (`.lnk` por COM; `.desktop` com o ícone no hicolor, as ações dos 4 perfis, o
`gio set metadata::trusted` e o escape do `Exec`). Prova em `core_test` (1630 verificações no Windows, 1639 no Linux, as duas com os mesmos casos de comportamento): a sonda enxerga a trava segurada por outro handle; o `spawn` devolve os argumentos **idênticos** pela linha de comando do Windows e do Linux, mesmo com espaço, aspas, acento, barra invertida no fim e argumento vazio; o atalho lido de volta tem o alvo e os argumentos gravados; o caminho do `Exec` com `"`, `$`, `` ` ``, `%` e `\` volta idêntico.
Achados no caminho: (1) o `IPersistFile` do Windows exige caminho **absoluto**, e o módulo agora o completa; (2) Windows e Linux gravavam em `build/launcher/core/` (o contêiner enxerga a pasta do Windows) e um objeto de uma compilação era reaproveitado pela outra, o que produziu falhas enganosas ("tamanho inesperado" no zstd e um SEGV): cada plataforma tem agora a sua pasta (`core-windows`, `core-linux`); (3) o ASan do GCC 9 cai às vezes na partida com o kernel novo do WSL2, e as provas sanitizadas tentam de novo com limite de tempo (não é defeito do código); (4) a suíte agora começa sempre de uma pasta temporária limpa.

**Não verificado na F3:** os motores de GBA e DS com ROM embutida (só o Red foi rodado; o caminho de código é o mesmo e o 3DS está coberto pela suíte do argv), o `settings.cfg` sendo de fato gravado em `<pasta>/settings.cfg` (o motor só o grava quando algo muda; o argumento `--config` está provado), e o ELF em outras distros além do Ubuntu 24.04/20.04.

---

## A. Como "Criar build" funciona sem compilador

### Medições (feitas no repositório)

| O que | Tamanho |
| --- | --- |
| Motor do Windows por jogo (`Pokemon-*/build/win/<bin>.exe`) | 2,06 a 2,34 MB (Red 2.071.552 B; HeartGold 2.336.768 B; 3DS 2,28 a 2,31 MB) |
| `dist/*.exe` (motor + ROM + trailer de 40 B) | Red 3.120.168 B = 2.071.552 + 1.048.576 + 40 |
| 20 motores juntos, sem compressão | 42.671.616 B |
| 20 motores juntos, xz -9e (sólido) | 4.749.844 B |
| 20 motores juntos, zstd -19 --long=27 | 4.916.709 B |
| 28 motores (com 3DS), zstd | 6.854.547 B |

Motores do Linux não foram medidos: estimativa de 2,3 a 2,8 MB cada com a SDL2 estática (suposição).

### Opções e decisão

| Opção | Tamanho embutido | Mudança no motor | Risco | Veredito |
| --- | --- | --- | --- | --- |
| **(1a) Um motor por jogo, comprimidos em blocos por sistema** | ~5 MB (20), ~7 MB (28) | nenhuma na identidade; só o `PKNPACK2` | baixo: o motor é o do `windows.sh` | **recomendada** |
| (1b) Um motor por sistema + identidade em tempo de execução | ~2,5 MB | trocar `GAME_NAME/ID/DIR/BIN`, `GAME_DMG_PAL`, `GAME_GEN/LINK_WINDOW`, `ICON_RGBA` de `#define` para variáveis | alto: o ícone do `.exe` é recurso PE (`winres.sh`) e mexe em jogos já verificados | rejeitada |
| (2) AppImage de verdade gerado pelo launcher | runtime type2 (~1 MB) + gravador de squashfs | nenhuma | precisa de gravador de squashfs em C; o usuário precisa de FUSE | rejeitada para os jogos |

**Decisão: (1a).** Cada jogo tem o motor pronto (Windows: `Pokemon-<J>/build/win/<bin>.exe`; Linux: alvo novo `build-linux` com SDL2 estática). `launcher/tools/pack-stubs.py` comprime
os motores com zstd, um bloco por sistema (gb 2, gbc 4, gba 5, nds 9, 3ds 8); tirar um motor é descomprimir até 20 MB. Cada motor tem entrada de índice com bloco, deslocamento,
tamanho e SHA-256. Decodificador: `zstddeclib.c` (BSD, ~100 KB). **Criar build:** (1) tirar o motor do bloco e conferir o SHA-256; (2) copiar a ROM calculando o SHA-256; (3) gravar
o trailer; (4) gravar num `.tmp` e renomear por cima. Num SSD, o Black 2 (512 MiB) leva de 2 a 5 s (estimativa).

### Linux sem `appimagetool`, sem FUSE e sem squashfs

Um ELF único com o mesmo esquema de trailer. Arquivo novo `common/src/linuxpack.c`: lê o trailer em `/proc/self/exe`, extrai a ROM, acrescenta `--save` e `--config`; no 3DS passa
`--rom-offset/--rom-size` apontando para o próprio arquivo (`systems/3ds/src/main.c:578` já aceita isso). Fatorar o comum em `common/src/packfmt.h` (structs dos trailers) e
`common/src/pack.c` (leitura do trailer, extração com `.tmp` + rename, montagem do `argv`); o `winpack.c` fica só com os caminhos do Windows, o atalho e o console.
SDL2 2.30.11 estática para Linux, compilada do código-fonte (tarball com SHA-256 fixo, como o `windows.sh`): `--enable-static --disable-shared`, X11/Wayland/PulseAudio/PipeWire/ALSA
por `dlopen`; compilar num contêiner Ubuntu 20.04 (glibc 2.31). Distros com musl (Alpine) ficam de fora (suposição aceitável).

### O que muda no código existente

| Mudança | Arquivo | Risco ou custo |
| --- | --- | --- |
| Trailer v2 `PKNPACK2`; a leitura aceita v1 e v2 | `common/src/packfmt.h` (novo), `winpack.c`, `linuxpack.c` (novo) | baixo; o v1 continua idêntico byte a byte |
| Pasta de dados vinda do trailer: ROM em `<d>/rom-<id>.<ext>`, `--save <d>/<ID>.sav`, `--config <d>/settings.cfg` | `pack.c` | baixo; `--config` já existe nos 3 `main` e o último argumento repetido vence |
| Flag `NO_SIDE_LNK`: não criar `<Nome>.lnk` ao lado do `.exe` | `winpack.c`, `integrate_shortcut` | baixo |
| `data_dir="."` = pasta do próprio executável (modo portátil) | `pack.c` | baixo |
| Alvo `build-linux` (SDL2 estática) e gerador dos blocos | `Makefile`, `common/scripts/sdl2-linux.sh` (novo) | médio: CI em contêiner |
| **Nada muda** em `game.h`, nos motores nem na identidade | n/a | n/a |

**Layout do trailer** (o v1 é o de hoje, 40 B, `struct.pack("<8sQ8s16s")`; o `id` são os 15 primeiros dígitos hexadecimais do SHA-256 seguidos de NUL; no 3DS o SHA-256 cobre o
cabeçalho de 16 KiB mais o tamanho em u64):

```
v1: [motor][ROM][ "PKNPACK1" | u64 rom_size | ext[8] | id[16] ]                                              (40 B)
v2: [motor][ROM][conf: linhas UTF-8 "chave=valor\n"][ "PKNPACK2" | u64 rom_size | ext[8] | id[16] | u32 conf_len | u32 flags ]  (48 B)
    rom_off = fim - 48 - conf_len - rom_size
    conf: data_dir=<absoluto ou ".">   (chaves extensíveis; desconhecidas são ignoradas)
    flags: bit0 NO_SIDE_LNK, bit1 NO_DESKTOP_INTEGRATION
```

O launcher grava sempre v2; o núcleo também tem o modo v1, que é o comparado byte a byte com o `windows.sh`. A extensão gravada é a canônica do `game.conf` (por exemplo `gb`
para o Yellow), não a do arquivo escolhido.

---

## B. Pilha tecnológica do launcher

| Critério (peso) | **SDL3 + Dear ImGui** | SDL2 + UI própria | Tauri/Electron | Qt | Go+Fyne/Wails |
| --- | --- | --- | --- | --- | --- |
| Arquivo único sem dependência (5) | sim, ~4 MB + dados | sim | Electron >100 MB; Tauri exige webkit2gtk no Linux (**viola o requisito**) | estático com LGPL é problemático; ≥20 MB | Fyne sim; Wails exige webkit |
| Diálogo de arquivos nativo (4) | **nativo no SDL3** | biblioteca extra | sim | sim | fraco no Linux |
| Aparência (3) | boa com tema | pobre | ótima | ótima | média |
| Mesma toolchain do projeto (4) | C/C++ + MinGW | C puro, muito widget | outra pilha | outra pilha | outra pilha |
| Facilidade para o Sonnet (3) | alta | média | alta | média | média |
| Acessibilidade (2) | teclado sim; leitor de tela não | idem | sim | sim | parcial |

**Recomendação: SDL3 (3.2.x, estática) + Dear ImGui (tag fixa, vendorizada), backends `imgui_impl_sdl3` + `imgui_impl_sdlrenderer3`.** Interface em C++17 isolada em `launcher/ui/`;
núcleo em C11 em `launcher/core/`, sem SDL nem C++. O SDL3 dá `SDL_ShowOpenFileDialog`/`SDL_ShowOpenFolderDialog`, `SDL_GetUserFolder(SDL_FOLDER_DESKTOP)`, `SDL_OpenURL` e
`SDL_CreateProcess` (quatro coisas que o SDL2 obrigaria a escrever à mão). Os jogos continuam no SDL2. Que o diálogo do Linux cai no zenity sem portal é **suposição a confirmar na F0**.

Reserva final do Linux (sem portal nem zenity): arrastar o arquivo para a janela (`SDL_EVENT_DROP_FILE`), campo "Colar caminho da ROM" e um navegador mínimo em ImGui. Nunca exigir GTK.
**Plano B**, se a F0 reprovar o SDL3: SDL2 2.30.11 + `tinyfiledialogs` (zlib).

Demais peças: `stb_image.h`; fonte TTF embutida (DejaVu Sans, subconjunto Latin, ~300 KB); SHA-1 e SHA-256 em C de domínio público, testados contra vetores conhecidos.
Tamanho estimado do launcher (suposição): SDL3 + ImGui ~3,5 MB; fonte 0,3 MB; ícones 256 px de 28 jogos ~2,5 MB; motores 5 a 7 MB; total de **11 a 13 MB** por plataforma.
FUSE no Linux: o `appimagetool` 1.9.1 usa o runtime estático, que (suposição a verificar na F0) não precisa de `libfuse2`; se precisar, documentar `--appimage-extract-and-run`.

---

## C. Catálogo dinâmico

Fonte: `Pokemon-*/game.conf` (a mesma regra do `GAMES` no `Makefile`). **3 chaves novas em cada `game.conf`** (o `docs-check` passa a conferir se `docs/jogos.md` bate com elas):

| Chave | Exemplo | Uso |
| --- | --- | --- |
| `ORDEM` | `101` (Red), `103` (Yellow), `201` (Gold), `305` (Emerald), `401`, `501`, `601` (X), `701` (Sun) | geração = ORDEM/100; ordem dentro da geração |
| `ROM_CODE` | gb: `"POKEMON RED"`; gbc: `"POKEMON_GLDAAU"`; gba: `BPR`; nds: `ADA`; 3ds: `0004000000055E00` | identificação pelo cabeçalho (D) |
| `ROM_SHA1` | lista separada por espaço | cópias verificadas (hoje, uma por jogo, de `docs/jogos.md`) |

Opcional: `LAUNCHER=em-breve` nos 8 de 3DS, em vez de deduzir de `SYSTEM=3ds` (quando o 3DS abrir, basta tirar a marca).

Gerador `launcher/tools/gen-catalog.py` (Python só na compilação) produz: `build/launcher/catalog.c` (array `const GameEntry[]`: nome, pasta, id, dir, bin, sistema, `link_system`,
ordem, extensão canônica, nome de saída, códigos, SHA-1, faixa de tamanho, status, índice do ícone e do motor); `build/launcher/icons.bin` (os `assets/<bin>.png`, ligados por
`.incbin`); `build/launcher/stubs-<plat>.bin` (do `pack-stubs.py`, também por `.incbin`).

**3DS:** aparecem agrupados por geração com selo "Em breve", cartão acinzentado e painel só leitura; os motores de 3DS **não** entram no launcher, a não ser com `LAUNCHER_3DS=1`
(experimental). Se faltar `ROM_CODE` ou `ORDEM`, o gerador **falha com mensagem clara**: não há lista escrita à mão.

---

## D. Validação da ROM

O nome e a extensão do arquivo são ignorados. (1) Se começar com `PK\3\4`, `7z\xBC\xAF` ou `Rar!`: "Arquivo compactado: extraia a ROM antes". (2) Detectar o sistema pelo conteúdo:

| Sistema | Assinatura | Código do jogo | Checksum | Tamanho |
| --- | --- | --- | --- | --- |
| GB/GBC (Yellow é `gbc` com `LINK_SYSTEM=gb`) | logotipo Nintendo em 0x104–0x133 | 0x134–0x142 sem NUL: `POKEMON RED`, `POKEMON BLUE`, `POKEMON YELLOW`, `POKEMON_GLDAAUE`, `POKEMON_SLVAAXE`, `PM_CRYSTALBYTE` (**lidos das ROMs**); 0x143 = 00/80/C0; 0x14A destino | 0x14D: `x = x - b - 1` sobre 0x134..0x14C | `32 KiB << rom[0x148]` == tamanho do arquivo |
| GBA | 0xB2 == 0x96 e logotipo em 0x04 | 0xAC, 4 caracteres: `BPRE BPGE AXVE AXPE BPEE` (**lidos**); comparar os 3 primeiros, o 4º é a região; 0xBC é a revisão | 0xBD = `(-(Σ0xA0..0xBC) - 0x19) & 0xFF` | 1 a 32 MiB |
| NDS | CRC16 do cabeçalho válido | 0x0C, 4 caracteres: `ADAE APAE CPUE IPKE IPGE IRBO IRAO IREO IRDO` (**lidos**); 0x1E é a versão | CRC16 (0xA001, início 0xFFFF) de 0x000..0x15D == u16 em 0x15E | ≥ fim do ARM9/ARM7 e ≤ `128 KiB << rom[0x14]`; ROM aparada é aceita (`nds/src/sys.c:556-564`) |
| 3DS | `NCSD` em 0x100; `NCCH` na partição 0 | ID do título em 0x108 (Y = `0004000000055E00`, **lido**); código do produto em NCCH+0x150; os IDs dos outros 7 são suposição a preencher com as ROMs | NoCrypto: NCCH+0x18F bit 0x04; criptografada é bloqueada | fim da última partição ≤ arquivo |

(3) Identificar o jogo contra o **catálogo inteiro**, não só o selecionado. (4) Calcular SHA-1 e SHA-256 numa só leitura, numa thread, com progresso acima de 64 MiB; o SHA-256 é
reaproveitado na montagem.

| Resultado | Condição | Mensagem (exemplo) | Pode criar build? |
| --- | --- | --- | --- |
| Verificada | SHA-1 está em `ROM_SHA1` | "ROM verificada: Pokémon Red (EUA), idêntica à usada nos testes." | sim |
| Reconhecida | código bate e checksum está certo, SHA-1 desconhecido | "Pokémon Ruby, revisão 1.0 (código AXVE). Esta versão não foi testada no projeto; pode haver diferenças." | sim (padrão; K.3) |
| Outro jogo | código de outro jogo do catálogo | "Esta ROM é de Pokémon FireRed (BPRE), não de Pokémon Ruby." + botão "Ir para FireRed" | não |
| Outro sistema ou desconhecida | cabeçalho válido, código fora do catálogo | "ROM de Game Boy Advance não reconhecida (código XXXX)." | não |
| Danificada | checksum errado, tamanho diferente do cabeçalho, truncada | "O cabeçalho diz 1 MiB, o arquivo tem 786 KiB: ROM incompleta." | não |
| Criptografada (3DS) | sem NoCrypto | "Imagem de 3DS criptografada: o motor só abre imagens descriptografadas." | não |

Onde o motor diverge ou limita: o motor **não valida a identidade** (detecta save do GBA por assinatura, `gba/src/bus.c:574`; relógio por `SIIRTC_V001`, `gba/src/rtc.c:40`), então
outras regiões provavelmente rodam, mas nenhuma foi verificada; o motor **não recusa ROM truncada** em GB/GBC (`docs/criterios-de-criacao.md`, princípio 5), então o launcher é a
primeira barreira; conferir 0x147 contra o motor de destino evita a recusa só depois de abrir o jogo; o Red japonês tem o mesmo título e destino 0x00 (tratado como "reconhecida
(Japão)", suposição: roda); save de outra região com ROM de outra pode não funcionar (suposição): avisar ao trocar a região.

---

## E. Atalhos

**Ponto de atenção principal.** O `integrate_shortcut` do `common/src/winpack.c:161-169` **apaga, a cada execução**, `<Nome>.lnk`, `<Nome> (perfil 2).lnk` e `<Nome> (troca).lnk` em
`%APPDATA%\Microsoft\Windows\Start Menu\Programs\`. Isso foi decisão do dono (commit `fdfc9a3`). Um atalho criado nessa raiz sumiria na primeira execução. Solução: o launcher cria
o atalho em **`Programs\Pokémon Native\<Nome>.lnk`** (subpasta que o `winpack.c` não toca) e grava os exes com `NO_SIDE_LNK`. Isso reintroduz no menu Iniciar algo que o dono
removeu, agora como opção desmarcável: precisa da confirmação dele (K.5).

| | Windows | Linux |
| --- | --- | --- |
| Área de Trabalho | `SHGetKnownFolderPath(FOLDERID_Desktop)` (respeita o redirecionamento do OneDrive), `IShellLinkW`; a função `shortcut()` do `winpack.c` pode ir para o núcleo | `SDL_GetUserFolder(SDL_FOLDER_DESKTOP)/<ID>.desktop`, `chmod 755`, `gio set <arq> metadata::trusted true` se existir `gio` (o GNOME exige) |
| Menu Iniciar / de aplicativos | `FOLDERID_Programs\Pokémon Native\<Nome>.lnk` | `${XDG_DATA_HOME:-~/.local/share}/applications/<ID>.desktop` |
| Ícone | `SetIconLocation(exe, 0)` (recurso PE do motor) | PNG do catálogo em `.../icons/hicolor/256x256/apps/<ID>.png` + `touch hicolor`; `Icon=<ID>` |
| Identidade da janela | n/a | `StartupWMClass=<ID>` (o motor já define `SDL_VIDEO_X11_WMCLASS`/`WAYLAND_WMCLASS` = `GAME_ID`) |
| Argumentos | `--perfil auto` (decisão atual do dono) | `Exec="<caminho>" --perfil auto`; `Actions=perfil1;...;perfil4;` com `--perfil N` |
| Remover | apagar os `.lnk` registrados no estado | apagar os `.desktop` e o PNG; `gio set -t unset` |

Conflito no Linux: um AppImage antigo do mesmo jogo reescreve `<ID>.desktop` a cada execução (`appimage.sh`, função `integrate`). Documentar; o launcher detecta um `Exec` que aponta
para um AppImage e oferece "assumir o atalho".

---

## F. Caminho dos dados

| | Caminho padrão | Caminho escolhido (`<E>`) |
| --- | --- | --- |
| Saves e `settings.cfg` | Windows: `%APPDATA%\<DIR>\`; Linux: `~/.local/share/<DIR>/` | `<E>/<DIR>/` |
| ROM extraída | Windows: `%LOCALAPPDATA%\<DIR>\rom-<id>.<ext>`; Linux: `~/.local/share/<DIR>/rom-<id>.<ext>` | `<E>/<DIR>/rom-<id>.<ext>` |
| Executável montado | (K.2) Windows: `%LOCALAPPDATA%\Pokemon-Native\jogos\PokemonRed.exe`; Linux: `~/.local/share/pokemon-native/jogos/PokemonRed` | `<E>/<DIR>/PokemonRed(.exe)` com `data_dir="."` → **pasta portátil** |
| Trava do save | `<sav>.lock` ao lado do save (já é assim) | idem |

O subdiretório `<DIR>` é obrigatório: o `ensure_rom` (`winpack.c:112-122`) apaga todo `rom-*` da pasta, então duas pastas de jogo iguais apagariam a ROM uma da outra. O `pack.c`
acrescenta `--save <d>/<ID>.sav --config <d>/settings.cfg` (sem `--config`, o `default_config_path` de `common/src/frontend.c:254` usaria `SDL_GetPrefPath`, a pasta padrão); os
perfis seguem `profile_path` (`<ID>-perfilN.sav`).

**Validação ao escolher a pasta:** escrita (criar e apagar `<d>/.pkn-teste`); espaço livre ≥ ROM + motor + ROM no exe + 16 MiB (Black 2/White 2 ≈ 1,03 GiB; 3DS só o exe, de 1,7 a
3,5 GiB); caminho de até 200 caracteres (`shortcut()` usa `MAX_PATH`, buffers do `winpack.c` têm 1100); avisar em pastas do OneDrive/Dropbox e em `Program Files`.

**Trocar de pasta (migração):** (1) conferir se o jogo está aberto, tentando a trava sem bloquear (`LockFileEx`/`flock LOCK_NB`) em cada `<sav>.lock`; (2) **copiar**, não mover,
`<ID>.sav`, `<ID>-perfil[2-4].sav` e `settings.cfg`; (3) se o destino já tiver saves, perguntar (manter ou substituir, guardando `.bak-AAAAMMDD`); (4) recriar a build e os atalhos;
(5) os arquivos antigos ficam, com um link "Ver pasta antiga" (abre o explorador nela); a ROM extraída antiga é apagada.

**Estado do launcher:** Windows `%APPDATA%\pokemon-native-launcher\launcher.ini`; Linux `${XDG_CONFIG_HOME:-~/.config}/pokemon-native-launcher/launcher.ini`. Uma seção por jogo:
`rom_origem`, `rom_sha1`, `rom_sha256`, `rom_veredito`, `modo_dados`, `pasta`, `atalho_desktop`, `atalho_menu`, `lnk_criados[]`, `exe`, `motor_sha256`, `construido_em`, `ultimo_perfil`.
Gravação atômica; **nunca** guarda a ROM. **Escolher outra ROM com a build pronta:** o estado vira "ROM nova: build desatualizada"; "Criar build" sobrescreve o exe (falha se o
jogo estiver aberto); o `id` novo faz o motor extrair `rom-<idnovo>` e apagar a antiga; os saves não mudam.

---

## G. Máquina de estados da tela de cada jogo

```
INDISPONIVEL (3DS) ── fim
SEM_ROM ──escolher/arrastar──▶ VALIDANDO ──▶ ROM_INVALIDA ──escolher──▶ VALIDANDO
                                         └─▶ ROM_OK{verificada|reconhecida}
ROM_OK ──Criar build──▶ CONSTRUINDO(etapa, %, Cancelar) ──ok──▶ PRONTO
                                     ├─cancelar──▶ ROM_OK (apaga .tmp)
                                     └─erro──▶ ERRO_BUILD(motivo) ──tentar de novo──▶ CONSTRUINDO
PRONTO ──Jogar(perfil N)──▶ PRONTO (processo filho registrado)
PRONTO ──troca de ROM / pasta / motor do launcher mais novo──▶ DESATUALIZADO ──Atualizar build──▶ CONSTRUINDO
PRONTO|DESATUALIZADO ──Remover…──▶ ROM_OK (ou SEM_ROM se a ROM de origem sumiu)
Ao abrir o launcher: exe existe? trailer lido bate com rom_sha256? motor_sha256 == o embutido? → PRONTO | DESATUALIZADO | ROM_OK
```

Etapas de CONSTRUINDO (numa thread, cancelamento entre blocos de 1 MiB): "Preparando o motor", "Copiando a ROM N%", "Conferindo" (relê o trailer), "Criando atalhos".
**Jogar:** inicia `exe --perfil N` desligado do launcher (`SDL_CreateProcess`; no Linux, `setsid`); se sair em menos de 3 s com código diferente de 0, mostra "O jogo fechou com erro
(código X)"; opção "Minimizar o launcher ao jogar", ligada por padrão. **Perfis 1 a 4:** cada um mostra "save de dd/mm hh:mm" ou "vazio" e "aberto agora" (consulta à trava); perfil
aberto fica desabilitado; a trava do motor (`busy_message`) continua sendo a garantia. **Remover:** apaga exe, atalhos e ROM extraída; "Também apagar os saves" é segunda caixa,
desmarcada, com confirmação digitada. **Explorar arquivos** (botão no passo 2, ao lado de "Procurar…"; habilitado quando há build, desabilitado antes): abre o explorador do sistema, numa nova janela, na pasta de dados do
jogo (`%APPDATA%\<DIR>` ou `~/.local/share/<DIR>` no caminho padrão; `<E>/<DIR>` no escolhido), onde ficam os saves por perfil e o `settings.cfg`. No caminho escolhido a pasta também tem
o executável e a ROM extraída; no padrão do Windows a ROM extraída fica em `%LOCALAPPDATA%\<DIR>` e o executável em `%LOCALAPPDATA%\Pokemon-Native\jogos\`, fora dessa pasta (K.11).
Se a pasta ainda não existir, o launcher a cria antes de abrir. Windows: `ShellExecuteW(L"explore", pasta)`; Linux: `SDL_OpenURL("file:///…")` (`xdg-open`), com `gio open` como reserva.

---

## H. Layout, Makefile, CI e políticas

```
launcher/
  core/        C11, sem SDL: catalog.h, romid.[ch], hash.[ch], pack.[ch] (v1/v2), stubs.[ch] (índice + zstd), paths.[ch], state.[ch] (ini),
               shortcut_win.c, shortcut_linux.c, lockprobe.[ch], spawn.[ch]
  cli/         pkn-pack.c  (CLI do núcleo: identify, build, list; usado nos testes e na CI)
  ui/          C++17: main.cpp, grid.cpp, panel.cpp, theme.cpp
  third_party/ imgui/ (tag fixa), zstd/zstddeclib.c, stb/stb_image.h, fonts/DejaVuSans-latin.ttf
  tools/       gen-catalog.py, pack-stubs.py
  tests/       core_test.c (sem janela), equiv.sh (byte a byte com windows.sh), fixtures sintéticas
  assets/      launcher.png
common/src/    packfmt.h (novo), pack.c (novo), winpack.c (reduzido), linuxpack.c (novo)
```

| Alvo do Makefile | Gera |
| --- | --- |
| `stubs-windows` / `stubs-linux` | `build-win` / `build-linux` dos `GAMES_PKG` |
| `launcher-catalog` | catálogo e ícones |
| `launcher-windows` | `build/launcher/PokemonNativeLauncher.exe` |
| `launcher-appimage` | `build/launcher/PokemonNativeLauncher-x86_64.AppImage` |
| `launcher-test` / `launcher-equiv` | testes do núcleo / comparação byte a byte com o `windows.sh` |

Ordem de build: motores → `pack-stubs` → catálogo → launcher (quem ganha um `game.conf` novo é o próprio laço `$(GAMES)`). CI: contêiner Ubuntu 20.04 faz a cross-compilação para
Windows (MinGW + SDL baixadas com SHA-256) e o build nativo estático; MSYS2 como reserva (a cross-compilação do `windows.sh` no Linux está **não verificada** em
`docs/construcao-e-empacotamento.md`; F0/F3 resolvem); o `ci.sh` ganha a etapa `launcher`. Versão do launcher de `git describe`, no catálogo; cada build guarda `motor_sha256` e um
launcher novo com motor diferente marca DESATUALIZADO e oferece "Atualizar build" (saves preservados).

**Antivírus e SmartScreen:** o launcher baixado não é assinado, então o SmartScreen avisa uma vez; os exes montados localmente não têm a marca de origem da web. Risco restante: a
heurística do Defender para "programa que grava executáveis e anexa dados". Mitigações: nunca usar UPX nem ofuscação; VERSIONINFO e manifesto; motores idênticos aos do `windows.sh`;
enviar falsos positivos à Microsoft; assinatura é decisão do dono (K.6).

**Políticas:** o launcher **nunca** contém ROM (`pack-stubs.py` recusa entrada com trailer `PKNPACK*` ou maior que 8 MB); os testes usam só ROMs sintéticas; o `.gitignore` já cobre
`*.exe`, `*.AppImage`, `build/`, `rom/` e `dist/`.

---

## I. Fases

| Fase | Entrega | Critério de aceitação e como testar | Esforço |
| --- | --- | --- | --- |
| **F0 Viabilidade** | janela SDL3 + ImGui com "Abrir ROM" e "Escolher pasta", cross-compilada (MinGW) e nativa estática; AppImage do launcher | abre num Windows 11 limpo e em Ubuntu 22.04/24.04 e Fedora ao vivo, sem instalar nada; diálogo no GNOME (portal), no KDE e sem portal (zenity ou reserva); medir o tamanho. Se reprovar: plano B | M |
| **F1 Formato + montagem** | `packfmt.h`, `core/pack.c`, `core/hash.c`, `cli/pkn-pack build --v1` | `launcher/tests/equiv.sh`: ROM sintética de 1 MiB e "3DS" sintética com NCSD → `windows.sh <Jogo> <rom>` vs `pkn-pack build --v1` → **`cmp` idêntico**; com ROM real, contra `dist/PokemonRed.exe`; SHA-1/SHA-256 contra vetores NIST | S |
| **F2 Identificação** | chaves novas nos 28 `game.conf`, `gen-catalog.py`, `core/romid.c`, `pkn-pack identify` | `core_test` com cabeçalhos sintéticos de checksum válido para os códigos: cada um identifica o jogo certo; troca cruzada → "outro jogo" com o nome certo; checksum, tamanho e criptografia → bloqueio; `docs-check` confere `jogos.md` contra `game.conf` | M |
| **F3 Motores** | `pack.c` comum, `PKNPACK2`, `linuxpack.c`, `build-linux` com SDL2 estática | exe v2 com ROM sintética do GB + `--headless --frames 30`: save, `settings.cfg` e `rom-*` só na pasta indicada; v1 idêntico (F1); `make test` nos dois sistemas; `ldd` do motor Linux mostra só a glibc | M-L |
| **F4 Bloco de motores** | `pack-stubs.py`, `core/stubs.c` | `pkn-pack list/extract`: cada motor extraído tem o SHA-256 do original; bloco ≤ 6 MB (20 jogos) | S |
| **F5 Caminhos, estado, atalhos, processos** | `paths`, `state`, `shortcut_*`, `lockprobe`, `spawn` | testes com `APPDATA`/`HOME`/`XDG_*` em `build/tmp`; `.lnk` relido pelo `IShellLink`; `.desktop` validado; `lockprobe` vê trava aberta por outro processo; migração não sobrescreve save existente | M |
| **F6 Interface** | a interface do protótipo aprovado ligada ao núcleo | roteiro manual (J) + `--selftest` sem janela (`SDL_VIDEO_DRIVER=dummy`) que percorre a máquina de estados com ROM sintética | L |
| **F7 Empacotamento + CI** | `launcher-windows`, `launcher-appimage`, etapa no `ci.sh` | artefatos gerados na CI do Linux; teste completo em VM limpa: ROM real, criar build, Jogar perfil 1 e 2, atalhos, remover | M |
| **F8 Documentação** | `docs/launcher.md`, README "Como jogar", `construcao-e-empacotamento.md` | `make docs-check` passa | S |

(S pequeno, M médio, L grande; a F6 é a mais longa.)

---

## J. Interface (o protótipo visual segue esta seção)

Janela de 1120x720 por padrão, mínimo 900x600, redimensionável, com ajuste de DPI. Tema escuro e claro (destaque vermelho `#D42E08` na ação principal). Estados: verde = pronta ou
verificada, âmbar = reconhecida ou desatualizada, vermelho = bloqueada. Esquerda: jogos agrupados por geração, cartão com ícone de 72 px, nome e ponto de estado (cinza = ainda sem build, verde = pronto, âmbar = desatualizado, vermelho = erro; 3DS sem ponto, acinzentado com selo
"Em breve"). Direita: cabeçalho do jogo; 1 ROM (escolher, arrastar, resultado da validação); 2 onde guardar (Caminho padrão + campo + Procurar + Explorar arquivos); 3 atalhos; ação fixa no rodapé
(Criar build → progresso com Cancelar → abas Perfil 1 a 4 + Jogar, com Recriar build e Remover…). Estados do painel: nenhum jogo, sem ROM, validando, verificada,
reconhecida, outro jogo, danificada, construindo, pronto + perfis, desatualizado, erro de build, 3DS em breve, pasta inválida, confirmação de remover. Teclado: Tab/Shift+Tab, setas na
grade, Enter, Ctrl+O (ROM), Ctrl+B (build), 1 a 4 (perfil), Ctrl+F (buscar), Esc. O ImGui não tem leitor de tela: limitação a documentar.

---

## K. Decisões do dono e riscos

| # | Decisão ou risco | Recomendação (padrão) |
| --- | --- | --- |
| 1 | Formato da saída no Linux: ELF único (sem FUSE) vs AppImage de verdade | **ELF único `PokemonRed`, sem extensão**; o launcher continua `.AppImage` |
| 2 | Onde fica o executável montado no modo padrão | `%LOCALAPPDATA%\Pokemon-Native\jogos\` e `~/.local/share/pokemon-native/jogos/`; no modo escolhido, dentro de `<E>/<DIR>/` (portátil) |
| 3 | ROM de outra região ou revisão | **Permitir com aviso**; bloquear só outro jogo, outro sistema, danificada ou criptografada |
| 4 | Jogos de 3DS | **Visíveis, desabilitados, "Em breve"**; motores fora do launcher (`LAUNCHER_3DS=1` só para desenvolvimento) |
| 5 | Atalho no menu Iniciar (o dono tinha removido) | Oferecer, **desmarcado por padrão**, na subpasta `Pokémon Native`; exes com `NO_SIDE_LNK` |
| 6 | Assinatura de código (SmartScreen e Defender) | Começar sem assinatura e documentar "Mais informações → Executar assim mesmo"; reavaliar se houver falso positivo |
| 7 | SDL3 só no launcher (duas versões de SDL no repositório) | Aceitar; plano B (SDL2 + tinyfiledialogs) se a F0 reprovar |
| 8 | ROM duplicada em disco (dentro do exe e extraída; ~1 GiB no Black 2) | Aceitar agora; otimização futura: ler de dentro do exe com a ROM alinhada a 64 KiB, como o 3DS já faz |
| 9 | Migração ao trocar de pasta | **Copiar**, nunca mover nem sobrescrever sem perguntar |
| 10 | Python e contêiner na CI (só para compilar) | Aceitar; o usuário final não precisa de nada |
| 11 | Pasta que "Explorar arquivos" abre no caminho padrão do Windows: a ROM extraída fica em `%LOCALAPPDATA%` e os saves em `%APPDATA%` (comportamento atual do `winpack.c`, para os 512 MiB não irem para a pasta Roaming) | Abrir a pasta dos saves e das configurações. Alternativa: guardar tudo em `%APPDATA%\<DIR>` usando o `data_dir` do trailer v2 (uma pasta só, ao custo de ROMs grandes no Roaming) |

Riscos técnicos principais: a cross-compilação do `windows.sh` no Linux nunca foi verificada (F0/F3); SDL2 estática no Linux com Wayland e PipeWire por `dlopen` (F3, testar em 3
distros); falso positivo de antivírus (F7).

## Arquivos críticos

- `common/src/winpack.c`: trailer, extração, `argv` e atalhos; passa a ler `PKNPACK2` e é a origem do conflito com o menu Iniciar.
- `common/scripts/windows.sh`: referência byte a byte do `PKNPACK1`.
- `Makefile`: `build-win`, `GAMES`/`GAMES_PKG` e os novos `build-linux`, `stubs-*`, `launcher-*`.
- `Pokemon-*/game.conf`: fonte do catálogo; recebem `ORDEM`, `ROM_CODE` e `ROM_SHA1`.
- `common/scripts/appimage.sh`: o comportamento de integração no Linux que o launcher e o `linuxpack.c` reproduzem.
