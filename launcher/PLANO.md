# Plano do launcher do ROM-Capsule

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
| F2 identificação | **feita** | `make launcher-test`; `launcher/tests/roms_reais.sh` (usa as ROMs em `games/Pokemon-*/rom/`, só leitura) |
| F3 motores (trailer v2, `linuxpack.c`, `build-linux`) | **feita** | `launcher/tests/motores.sh` (Windows e Linux), `make launcher-test`, `make test` |
| F4 bloco de motores (`pack-stubs.py`, `stubs.c`) | **feita** | `make launcher-test` (inclui `launcher/tests/stubs_test.py`), `make -j6 stubs-windows` / `stubs-linux` |
| F5 caminhos, estado, saves, processos, atalhos | **feita** | `make launcher-test` e `launcher-test-san` |
| F6 interface (`launcher/ui/`) | **feita** (falta o roteiro manual com uma pessoa) | `make launcher-ui` (monta), `make launcher-ui-test` (autoteste sem janela), `make launcher-ui-shots` (capturas de cada estado) |
| F7 empacotamento e CI | **feita** (falta o teste em máquina limpa) | `make launcher-windows` (MSYS2 MINGW64), `make launcher-appimage` (contêiner), `CI_LAUNCHER_PACOTE=1 sh common/scripts/ci.sh` |
| F8 documentação | **feita** | `docs/launcher.md`, README em inglês e em português, `docs/construcao-e-empacotamento.md` e `make docs-check` (0 problemas) |

**Passo 4 (1/12/2026, D5 b do plano da conexão do DS).** Nos cinco jogos de DS de geração 4 o painel ganha o passo "Com outro jogo (opcional)": o seletor do cartucho de GBA do slot 2 (Pal Park) e o botão "Enviar pelo Poké Transfer" (chamava-se "Receber Poké Transfer" até 2/12/2026; o jogo de geração 4 é quem envia os Pokémon). **Jogar em grupo (2/12/2026, F7 do plano de até 4 janelas):** nos jogos de DS, até três janelas extras, cada uma com um jogo da mesma geração (**o mesmo jogo pode entrar de novo, em outro perfil**, desde 6/12/2026) e o perfil dele, e o botão que abre todas com `--link` (`App::supports_group`, `group_choices`, `group_profile`, `group_profile_taken`, `set_group_game`, `set_group_profile`, `group_count`, `group_conflict`, `group_note`, `play_group`; `launcher.ini`: `grupo_1` a `grupo_3` e `grupo_N_perfil`; autoteste `run_group`, 178 verificações; 189 depois de o cartucho em uso deixar de recusar o jogo de DS, que agora abre sem ele e avisa, em 2/12/2026; 208 depois da repaginada de 6/12/2026). A lógica está em `App` (`supports_gba_slot`, `gba_choices`, `cycle_slot2`, `slot2_note`, `play_args`, `play_receive`) e o `launcher.ini` guarda `cartucho_gba`; o Jogar passa `--slot2 <executável do jogo de GBA> --slot2-offset/--slot2-size (do trailer) --slot2-save <save do perfil escolhido do GBA>` e o botão abre `--perfil N --link --receber-download`. Prova: `make launcher-ui-test` (a lógica com ROMs sintéticas de GBA e de DS e a interface com o mouse); detalhes em [../docs/launcher.md](../docs/launcher.md).

**Repaginada do painel do jogo (6/12/2026).** O painel tinha virado uma coluna longa de cinco passos sempre abertos, com parágrafos de ajuda no meio e o Remover ao lado do Jogar. Ficou assim, com os mesmos componentes, cores e tipografia (círculos, linhas finas, cartões de perfil, vermelho só na ação principal): (1) **o painel segue o estado do jogo**: sem build, os passos numerados 1 a 3 (ROM, onde guardar, atalhos), porque a ordem importa; com a build pronta, o que se confere de relance fica à vista (a ROM e a pasta dos saves, uma linha cada) e o resto vira **seções que abrem e fecham**, cada uma com o resumo do que tem dentro no próprio título (divulgação progressiva: Jogar em grupo, Pal Park e Poké Transfer, Configuração do jogo), todas fechadas no começo, e a que se abre rola sozinha até a tela; (2) **a ação principal fica sozinha no rodapé**: as quatro abas de perfil (numa linha só cada, quando a janela é estreita), o resumo do save e o Jogar, com o botão **Em grupo · N janelas** ao lado quando há um grupo montado; o Recriar build e o **Remover…** (destrutivo) saíram de perto do Jogar e foram para a Configuração do jogo; (3) **o grupo se monta direto, sem rodízio de botões**: uma lista de jogos por janela, com o ícone, e as abas de perfil 1 a 4, com a aba apagada e uma dica quando o perfil já está no grupo ou aberto agora, e o ponto verde nos perfis com save (reconhecer em vez de lembrar); (4) o texto longo do Poké Transfer virou três passos curtos atrás de "Como funciona"; (5) o que só vale depois da build (grupo e conexões) não aparece antes dela: uma linha avisa que virá. Os testes passaram a clicar pelas seções e pelas listas (`sec:grupo`, `grupo:janela2`, `grupo:janela2:perfil3`, `cartucho`) e as capturas ganharam `22-pronto-ds-secoes`, `23-pal-park-poke-transfer`, `09d-pronto-configuracao` e `21b-jogar-em-grupo-900x600`. Logo depois os textos foram enxugados (a Configuração só mostra o que precisa de atenção, o aviso da ROM virou a etiqueta "Com aviso" com o texto inteiro ao passar o mouse, as notas do grupo e do Pal Park ficaram de uma linha), o Remover… passou a ser um botão pequeno no tom de perigo, do mesmo formato do Recriar build, e o autoteste passou a recusar itens com o mesmo nome na tela (a ImGui acusa ID repetido: foi o "Explorar arquivos" que aparecia duas vezes). O cartucho de GBA do Pal Park também ganhou as abas de perfil 1 a 4 (`App::set_slot2_profile`, `slot2_profile_of`; `launcher.ini`: `cartucho_gba_perfil`, 0 = seguir o perfil escolhido no jogo de GBA; só se escolhe um perfil com save, porque sem save o cartucho não tem Pokémon para migrar; autoteste de 236 verificações).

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

**F6.** A interface do protótipo aprovado, em C++17 com SDL3 estática e Dear ImGui, em `launcher/ui/`: `app.cpp` (o estado de cada jogo, as tarefas em threads para conferir a ROM e criar a build, o `launcher.ini`, os atalhos, Jogar, Remover e a migração
dos saves, sem nada de janela), `view.cpp`, `widgets.cpp` e `theme.cpp` (lista por geração, painel de três passos, ação fixa no rodapé, tema claro e escuro, escala do monitor), `browser.cpp` (o navegador de arquivos próprio, o plano B do diálogo nativo),
`textures.cpp` (os ícones de 256 px reduzidos por média de área para o tamanho pedido), `embed.c` (os motores e os ícones ficam **dentro** do executável, por `.incbin`; a fonte é a do sistema, ver a atualização de 17/11/2026) e `selftest.cpp`. No núcleo entraram `assets.c` (o pacote de ícones,
`tools/pack-assets.py`), `pathcheck.c` (a validação da pasta escolhida: administrador, gravação, 200 caracteres, espaço livre, nuvem; o URL de `file://` e a formatação de tamanhos) e `pkn_is_dir`. Executável: **12,7 MB no Windows** (inclui os 4,57 MB de motores) e
**9,9 MB no Linux**, que só exige `libc`, `libm`, `libdl` e `libpthread` (glibc ≥ 2.29). Prova: `core_test` (6984 verificações no Windows, 6991 no Linux) e o autoteste do próprio executável, **sem janela** (driver `dummy`, renderizador por software, tudo numa pasta de
testes com APPDATA, LOCALAPPDATA, HOME e as pastas de atalhos apontadas para lá): 102 verificações no Windows e 103 no Linux. Ele percorre a máquina de estados com ROMs sintéticas (as seis respostas da identificação, criar a build com trailer v2 e `NO_SIDE_LNK`, os dois atalhos lidos
de volta, o que se grava e volta ao reabrir, ROM nova que deixa a build desatualizada e voltar à antiga que tira o aviso, pasta que não serve, pasta com acento e espaço com a build portátil, migração dos saves com conflito mantendo ou substituindo com `.bak-AAAAMMDD`,
cancelar sem deixar arquivo temporário, remover com e sem os saves, `launcher.ini` sem a ROM) e **a interação com mouse e teclado injetados na ImGui**: escolher jogo e buscar, Ctrl+O, digitar o caminho no navegador de arquivos, clicar na ROM, Esc, Ctrl+B, teclas 1 a 4, setas e Enter na grade,
caixa "Caminho padrão", arrastar e soltar (e o 3DS que recusa), Jogar (o launcher minimiza, o jogo que sai com erro mostra a mensagem, o launcher volta), Remover e Esc, tema e menu; no Linux, também o plano B quando o diálogo nativo falha. `launcher-ui-shots` grava 21 capturas
(1120x720 e 900x600, claro e escuro, `PKN_SCALE=1.5` para 150%) para comparar com o protótipo.
Achados no caminho: (1) o `InvisibleButton` da ImGui vem com `NoNav`: sem `ImGuiButtonFlags_EnableNav` nenhum botão, caixa, cartão ou aba dos widgets próprios recebia foco do teclado (o teste de setas pegou); (2) o `.incbin` precisa de `_end` logo depois do último byte
(o tamanho é `fim - início`, sem "menos um", que cortava o último ícone); (3) linhas finas desenhadas em coordenada fracionária saem borradas ou grossas pela metade: `hline` e `vline` alinham ao pixel; (4) a barra de ação passa a ser mais estreita que o painel pela largura da barra de
rolagem do conteúdo, para as bordas coincidirem; (5) o escurecimento do fundo dos diálogos só aparece com tempo entre quadros (as capturas fixam `DeltaTime`); (6) o `launcher.ini` só tem seção dos jogos que têm algo a lembrar.
Diferenças do plano: a fonte começou como a DejaVu Sans embutida e hoje é a do sistema (abaixo); a migração só pergunta quando os dois lados têm um save com o mesmo nome (senão copia e avisa onde ficaram os arquivos antigos; ainda não há o link "Ver pasta antiga"); "Explorar arquivos" abre o
`file://` com `SDL_OpenURL` nos dois sistemas (sem `ShellExecute` nem `gio` de reserva).
**Não verificado na F6:** uma pessoa usando a janela de verdade com o mouse (o roteiro da seção J; as injeções acima ficam dentro do processo), Windows com escala acima de 100% e vários monitores, o foco e o teclado com um leitor de tela (a ImGui não tem; fica documentado), Wayland, o portal XDG e o
zenity de verdade (só o plano B quando falham), e o Jogar com um motor de verdade abrindo a janela do jogo.

**F7.** O que se entrega: `build/launcher/RomCapsuleLauncher.exe` (Windows) e `build/launcher/RomCapsuleLauncher-x86_64.AppImage` (Linux), cada um com o `.sha256` ao lado. **Windows:** `launcher/assets/launcher.rc`, `launcher.manifest` e `launcher.ico` viram um `.o` pelo `windres`
(no MSYS2) e entram no link: o ícone, as informações da versão (`1.0.0.0`, português do Brasil, o que o Explorador e o SmartScreen mostram) e o manifesto (`asInvoker`, UTF-8, DPI por monitor v2, caminhos longos). Conferido no próprio Windows (`VersionInfo`, ícone, bytes do
manifesto no arquivo) e o `.exe` copiado sozinho para uma pasta vazia abre, desenha e sai com 0, sem deixar nada ao lado além do `launcher.ini` no `%APPDATA%`; importa só DLLs do sistema (ADVAPI32, GDI32, IMM32, KERNEL32, msvcrt, ole32, SETUPAPI, SHELL32, USER32, VERSION, WINMM), 12,7 MB.
**Linux:** `launcher/scripts/appimage.sh` (appimagetool 1.9.1, o mesmo SHA-256 do `common/scripts/appimage.sh`), 7,8 MB, e **a mesma montagem duas vezes dá o mesmo SHA-256**. Rodou no Ubuntu 24.04 do WSL (glibc 2.39, **sem `libfuse2`**) direto, com `--appimage-extract-and-run`, e o autoteste de
dentro do AppImage deu 108 verificações, 0 falhas (outra distro e outra glibc que a do contêiner de build, Ubuntu 20.04). O `.desktop` leva `StartupWMClass=rom-capsule-launcher`, que o launcher declara (`SDL_HINT_APP_ID`) como classe da janela no X11 e app_id no Wayland. O `launcher/Makefile` agora faz
sozinho o que faltava à mão (a SDL3 estática, na primeira vez, e o bloco de motores, quando um motor muda), gera `version.h` (a versão da release, `1.0`, e a identificação da compilação, que só aparece na janela "Sobre") e tem `pacote`, `windows` e `appimage`; a raiz delega `launcher-pacote`, `launcher-windows` e `launcher-appimage`
(cada um só vale na sua plataforma e o outro diz isso). **CI:** o `common/scripts/ci.sh` ganhou a etapa `launcher` (`launcher-nucleo`, `launcher-motores`, `launcher-interface` e, com `CI_LAUNCHER_PACOTE=1`, `launcher-pacote`; `CI_SEM_LAUNCHER=1` pula): **TUDO OK no contêiner Linux e no MSYS2**.
Diferença do plano: a cross-compilação para Windows no contêiner **não foi feita** (o contêiner não tem MinGW e o `windows.sh` nunca foi verificado fora do Windows); o `.exe` sai do MSYS2, e o AppImage do contêiner. Sem assinatura de código (decisão K.6) e sem UPX nem ofuscação; o texto sobre SmartScreen e antivírus fica na F8.
**Não verificado na F7:** uma máquina Windows limpa (SmartScreen e Defender nunca viram este `.exe`), Fedora e os desktops GNOME e KDE reais com o AppImage, a cross-compilação, e o teste completo da lista da fase (ROM real, criar build, Jogar nos perfis 1 e 2, atalhos e remover, por uma pessoa).

**Atualização de 17/11/2026 (depois dos primeiros testes do dono).** (1) **Fonte do sistema, nada embutido:** Arial no Windows, Liberation Sans no Linux (depois DejaVu, Noto, Ubuntu e a `sans-serif` do fontconfig), lida do disco ao abrir (`ui/fonts.cpp`); sem nenhuma delas a ImGui usa a sua própria (MIT); os testes usam sempre a da ImGui. Textos 20% maiores (`kText` em `ui/theme.hpp`), tamanhos de fonte inteiros e glifos encorpados (`RasterizerMultiply`); cores secundárias mais escuras. (2) **Janela inicial de 1320x780** (mínimo 1080x660) e coluna da lista de 548 a 600 px: as cinco ou quatro cartas de cada geração cabem numa linha; "Game Boy e Color" virou "Game Boy". (3) **Idioma** (`ui/lang.*`, `core/lang.*`): inglês por padrão e português do Brasil no menu; cada texto aparece como `T("pt", "en")` (interface) ou `PKN_T("pt", "en")` (núcleo, que continua em português por padrão para os testes); a chave `idioma` do `launcher.ini` guarda a escolha; o veredito da ROM se refaz no idioma de agora (`pkn_rom_detail`). (4) **Pasta organizada:** `<Pasta>/<Nome do jogo>/` com o executável, o atalho `<Nome>.lnk` (`--perfil auto`, o motor o mantém a cada abertura), `settings.cfg`, `saves/` e `rom/` (flag `PKN_FLAG_SUBFOLDERS` do trailer v2, tratada em `common/src/packrun.c`); no caminho padrão `%LOCALAPPDATA%\ROM-Capsule\games\<Nome>\` guarda o executável e o atalho, e os saves e a ROM seguem onde o motor sempre os pôs (os saves de quem já joga continuam valendo); a migração entre layouts usa `pkn_migrate_layout` e remover limpa as pastas que ficaram vazias (`pkn_rmdir`). (5) **A ROM extraída leva o nome do jogo** (`Pokémon Red.gb`), com o id dela num `.rom-id` escondido ao lado (uma ROM de outra versão com o mesmo tamanho é extraída de novo; as `rom-<id>` antigas saem sozinhas). (6) **Seletor moderno do Windows:** o Common Item Dialog (`IFileOpenDialog`, `ui/nativedlg.cpp`) para ROM e pasta, em vez do diálogo do SDL3 (estilo antigo para pastas); provado abrindo e fechando por `WM_CLOSE` da própria janela (`PKN_SELFTEST_DIALOGO=1`, só no Windows). (7) O produto passa a se chamar **ROM Capsule** (nomes `rom-capsule-launcher` e `RomCapsuleLauncher`, pastas `ROM-Capsule`): não são portes nativos, os jogos ficam *encapsulados* num executável. Provas: núcleo 7019 verificações (Windows) e 7026 (Linux), autoteste da interface 116 a 117, `launcher/tests/motores.sh` com o motor de verdade (caso G novo: pasta organizada), 0 falhas.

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
| 3DS | `NCSD` em 0x100; `NCCH` na partição 0 | ID do título em 0x108 (Y = `0004000000055E00`, **lido**); código do produto em NCCH+0x150; os IDs dos outros 7 são suposição a preencher com as ROMs | NoCrypto: NCCH+0x18F bit 0x04 ou, sem ele, o conteúdo legível (`pkn_ncch_plain`); criptografada é bloqueada | fim da última partição ≤ arquivo |

(3) Identificar o jogo contra o **catálogo inteiro**, não só o selecionado. (4) Calcular SHA-1 e SHA-256 numa só leitura, numa thread, com progresso acima de 64 MiB; o SHA-256 é
reaproveitado na montagem.

| Resultado | Condição | Mensagem (exemplo) | Pode criar build? |
| --- | --- | --- | --- |
| Verificada | SHA-1 está em `ROM_SHA1` | "ROM verificada: Pokémon Red (EUA), idêntica à usada nos testes." | sim |
| Reconhecida | código bate e checksum está certo, SHA-1 desconhecido | "Pokémon Ruby, revisão 1.0 (código AXVE). Esta versão não foi testada no projeto; pode haver diferenças." | sim (padrão; K.3) |
| Outro jogo | código de outro jogo do catálogo | "Esta ROM é de Pokémon FireRed (BPRE), não de Pokémon Ruby." + botão "Ir para FireRed" | não |
| Outro sistema ou desconhecida | cabeçalho válido, código fora do catálogo | "ROM de Game Boy Advance não reconhecida (código XXXX)." | não |
| Danificada | checksum errado, tamanho diferente do cabeçalho (menos a aparada de Game Boy, que `pkn_gb_trimmed` reconhece pela soma do cartucho), truncada | "O cabeçalho diz 1 MiB, o arquivo tem 786 KiB: ROM incompleta." | não |
| Criptografada (3DS) | sem NoCrypto e com o conteúdo ilegível | "Imagem de 3DS criptografada: o motor só abre imagens descriptografadas." | não |

Onde o motor diverge ou limita: o motor **não valida a identidade** (detecta save do GBA por assinatura, `gba/src/bus.c:574`; relógio por `SIIRTC_V001`, `gba/src/rtc.c:40`), então
outras regiões provavelmente rodam, mas nenhuma foi verificada; o motor **não recusa ROM truncada** em GB/GBC (`docs/criterios-de-criacao.md`, princípio 5), então o launcher é a
primeira barreira; conferir 0x147 contra o motor de destino evita a recusa só depois de abrir o jogo; o Red japonês tem o mesmo título e destino 0x00 (tratado como "reconhecida
(Japão)", suposição: roda); save de outra região com ROM de outra pode não funcionar (suposição): avisar ao trocar a região.

---

## E. Atalhos

**Ponto de atenção principal.** O `integrate_shortcut` do `common/src/winpack.c:161-169` **apaga, a cada execução**, `<Nome>.lnk`, `<Nome> (perfil 2).lnk` e `<Nome> (troca).lnk` em
`%APPDATA%\Microsoft\Windows\Start Menu\Programs\`. Isso foi decisão do dono (commit `276008b`). Um atalho criado nessa raiz sumiria na primeira execução. Solução: o launcher cria
o atalho em **`Programs\ROM Capsule\<Nome>.lnk`** (subpasta que o `winpack.c` não toca) e grava os exes com `NO_SIDE_LNK`. Isso reintroduz no menu Iniciar algo que o dono
removeu, agora como opção desmarcável: precisa da confirmação dele (K.5).

| | Windows | Linux |
| --- | --- | --- |
| Área de Trabalho | `SHGetKnownFolderPath(FOLDERID_Desktop)` (respeita o redirecionamento do OneDrive), `IShellLinkW`; a função `shortcut()` do `winpack.c` pode ir para o núcleo | `SDL_GetUserFolder(SDL_FOLDER_DESKTOP)/<ID>.desktop`, `chmod 755`, `gio set <arq> metadata::trusted true` se existir `gio` (o GNOME exige) |
| Menu Iniciar / de aplicativos | `FOLDERID_Programs\ROM Capsule\<Nome>.lnk` | `${XDG_DATA_HOME:-~/.local/share}/applications/<ID>.desktop` |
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
| Executável montado | (K.2) Windows: `%LOCALAPPDATA%\ROM-Capsule\games\PokemonRed.exe`; Linux: `~/.local/share/rom-capsule/games/PokemonRed` | `<E>/<DIR>/PokemonRed(.exe)` com `data_dir="."` → **pasta portátil** |
| Trava do save | `<sav>.lock` ao lado do save (já é assim) | idem |

O subdiretório `<DIR>` é obrigatório: o `ensure_rom` (`winpack.c:112-122`) apaga todo `rom-*` da pasta, então duas pastas de jogo iguais apagariam a ROM uma da outra. O `pack.c`
acrescenta `--save <d>/<ID>.sav --config <d>/settings.cfg` (sem `--config`, o `default_config_path` de `common/src/frontend.c:254` usaria `SDL_GetPrefPath`, a pasta padrão); os
perfis seguem `profile_path` (`<ID>-perfilN.sav`).

**Validação ao escolher a pasta:** escrita (criar e apagar `<d>/.pkn-teste`); espaço livre ≥ ROM + motor + ROM no exe + 16 MiB (Black 2/White 2 ≈ 1,03 GiB; 3DS só o exe, de 1,7 a
3,5 GiB); caminho de até 200 caracteres (`shortcut()` usa `MAX_PATH`, buffers do `winpack.c` têm 1100); avisar em pastas do OneDrive/Dropbox e em `Program Files`.

**Trocar de pasta (migração):** (1) conferir se o jogo está aberto, tentando a trava sem bloquear (`LockFileEx`/`flock LOCK_NB`) em cada `<sav>.lock`; (2) **copiar**, não mover,
`<ID>.sav`, `<ID>-perfil[2-4].sav` e `settings.cfg`; (3) se o destino já tiver saves, perguntar (manter ou substituir, guardando `.bak-AAAAMMDD`); (4) recriar a build e os atalhos;
(5) os arquivos antigos ficam, com um link "Ver pasta antiga" (abre o explorador nela); a ROM extraída antiga é apagada.

**Estado do launcher:** Windows `%APPDATA%\rom-capsule-launcher\launcher.ini`; Linux `${XDG_CONFIG_HOME:-~/.config}/rom-capsule-launcher/launcher.ini`. Uma seção por jogo:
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
o executável e a ROM extraída; no padrão do Windows a ROM extraída fica em `%LOCALAPPDATA%\<DIR>` e o executável em `%LOCALAPPDATA%\ROM-Capsule\games\`, fora dessa pasta (K.11).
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
| `launcher-windows` | `build/launcher/RomCapsuleLauncher.exe` |
| `launcher-appimage` | `build/launcher/RomCapsuleLauncher-x86_64.AppImage` |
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
| 2 | Onde fica o executável montado no modo padrão | `%LOCALAPPDATA%\ROM-Capsule\games\` e `~/.local/share/rom-capsule/games/`; no modo escolhido, dentro de `<E>/<DIR>/` (portátil) |
| 3 | ROM de outra região ou revisão | **Permitir com aviso**; bloquear só outro jogo, outro sistema, danificada ou criptografada |
| 4 | Jogos de 3DS | **Visíveis, desabilitados, "Em breve"**; motores fora do launcher (`LAUNCHER_3DS=1` só para desenvolvimento) |
| 5 | Atalho no menu Iniciar (o dono tinha removido) | Oferecer, **desmarcado por padrão**, na subpasta `ROM Capsule`; exes com `NO_SIDE_LNK` |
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

**Atualização de 17/11/2026 (licença e acabamento).** (1) **Texto sem tamanho pequeno:** nenhum texto fica abaixo de 14 nominais (`kMinText` em `ui/theme.hpp`); as abas dos perfis se organizam pelo texto (quatro lado a lado, duas linhas de duas ou empilhadas), as caixas de seleção quebram rótulos longos, os nomes dos cartões encolhem só o necessário e o aviso de build pronta sai do canto inferior esquerdo, sem cobrir o **Jogar**. (2) **"Abrir a pasta do executável"** só aparece no caminho padrão, onde o executável e os dados ficam em pastas diferentes (`App::game_folder_separate`); na pasta escolhida é uma pasta só e "Explorar arquivos" já a abre. (3) **Licença** (a MIT daquela manhã, trocada pela GPL-3.0 ou posterior no fim do dia, ver o último parágrafo) e **avisos de terceiros** (`THIRD-PARTY-NOTICES.md`: Dear ImGui, Proggy, stb, zstd, SDL2, SDL3, DejaVu/Bitstream Vera, o runtime do AppImage com libfuse LGPL-2.1 e os runtimes do compilador); o launcher embute os dois textos (`ui/embed.c`, `licenses.txt`) e os mostra em Sobre → Ver os textos das licenças; os AppImages os levam em `usr/share/doc/rom-capsule/`. (4) **F8:** documentação revista para a estrutura `games/`, o trailer v2 com `SUBFOLDERS`, a ROM com o nome do jogo e o launcher (`docs/launcher.md`); as menções ao nome antigo do repositório saíram. Provas: autoteste da interface 121 verificações no Windows, 0 falhas.

**Atualização de 23/12/2026 (os jogos de 3DS entram).** O motor do 3DS passou a rodar os 8 jogos, então a marca `LAUNCHER=em-breve` saiu dos `game.conf` deles e o catálogo tem 28 jogos disponíveis; onde este plano diz "Em breve", desabilitado, ou motores de 3DS fora do bloco, vale isto. `ROM_CODE` do 3DS é o código do produto (`EKJ`, `BND`...), lido na primeira NCCH; a imagem criptografada é recusada com mensagem, e o espaço livre pedido passa a 2 GiB (geração 6) ou 4 GiB (geração 7). O bloco dos 28 motores tem 6,62 MB.

**Atualização de 17/11/2026 (ROM sem extração).** O motor passou a ler a ROM de dentro do próprio executável, em todos os sistemas, e o `packrun.c` não extrai mais nada: troca a linha de comando por `<o executável> --rom-offset N --rom-size M --save ...` (o 3DS já fazia assim). Novo `common/src/romsrc.h` (a faixa, `rom_open_at` com seek de 64 bits); `gb_load_at`, `gba_load_at` e o `gb_load_at` do GBC leem a faixa para a memória; `nds_load_profile_at` mapeia o arquivo a partir do alinhamento de 64 KiB abaixo do deslocamento (`rom` aponta para o primeiro byte; no Windows o `pn_mmap` aceita o deslocamento). O que versões anteriores extraíram (`rom-<id>.<ext>`, ou `<Nome>.<ext>` com o marcador `.rom-id`, e a pasta `rom/` do modo organizado) é apagado na primeira abertura (`cleanup_extracted`): só os `rom-*` e o `<Nome>.<ext>` com marcador ao lado, e a pasta `rom/` só se ficar vazia. No launcher: a pasta `rom/` não nasce mais, o espaço necessário caiu de `2 x ROM + motor` para `ROM + motor`, e os textos do passo 2 e do "Remover" deixaram de falar de ROM extraída (o "Remover" ainda limpa as sobras de builds antigas). Provas: um teste `*_load_at` em cada `engine_test` (faixa certa byte a byte, faixa fora do arquivo, deslocamento fora do alinhamento no DS), `launcher/tests/motores.sh` com os motores de verdade do Red e do Diamond (o caso H abre uma ROM de DS sintética do meio do executável, com mapeamento) nos dois sistemas, e `core_test` com a limpeza das sobras.

**Atualização de 17/11/2026 (nome).** O produto passou a se chamar **ROM Capsule**, sem a marca Pokémon no nome (a decisão está em `docs/decisoes.md`): `RomCapsuleLauncher.exe` e `RomCapsuleLauncher-x86_64.AppImage`, `rom-capsule-launcher` nos binários e no `.desktop`, pastas `ROM-Capsule\games` (Windows) e `~/.local/share/rom-capsule/games` (Linux) e estado em `%APPDATA%\rom-capsule-launcher` (Linux: `~/.config/rom-capsule-launcher`). As pastas de estado têm nome novo: uma instalação de teste anterior começa sem estado, e as builds antigas precisam ser refeitas; os saves dos jogos não mudam de lugar. Os nomes dos jogos continuam aparecendo só para identificar a ROM.

**Atualização de 17/11/2026 (licença GPL-3.0 ou posterior).** Um relatório de outro PC, com o histórico das conversas do começo do projeto, mostrou que o `systems/nds/src/gpu3d.c` foi escrito lendo o melonDS e contém trechos traduzidos dele (a medição de semelhança, refeita aqui, deu 3,9% do arquivo em dez trechos longos, e a função `slope_setup` é uma tradução linha a linha de `Slope::Setup`; os outros motores não mostraram cópia). Código derivado de um programa GPL só pode ser distribuído sob GPL, então o projeto passou à **GPL-3.0 ou posterior** (o melonDS permite "ou posterior"): `LICENSE` com o texto oficial, cabeçalho de derivação no `gpu3d.c` (copyright do melonDS e modificação), seção 11 do `THIRD-PARTY-NOTICES.md`, avisos legais do Sobre do launcher (copyright, ausência de garantia e como redistribuir) e correção dos documentos que diziam "só oráculo". A reescrita do `gpu3d.c` sem ler o melonDS foi considerada e adiada. A reescrita do histórico do git, antes de publicar, continua em aberto, porque as versões antigas do arquivo não tinham o aviso.
