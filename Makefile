# ROM-Capsule: um motor por sistema (systems/), código comum (common/) e uma pasta por jogo (games/Pokemon-<Jogo>/: game.conf, assets, ROM).
#   make GAME=Red             compila games/Pokemon-Red/build/pokered
#   make GAME=Red run         compila e abre (ROM=arquivo e ARGS="--scale 3" são opcionais)
#   make GAME=Red appimage    monta games/Pokemon-Red/dist/PokemonRed.AppImage (com a ROM embutida; uso pessoal, não distribua)
#   make GAME=Red icon        refaz o ícone a partir de assets/<bin>-src.png
#   make appimages            os AppImages de todos os jogos (menos os de 3DS)
#   make appimages-3ds        os AppImages dos 8 jogos de 3DS (alguns GB cada: a ROM comprimida em squashfs/zstd)
#   make GAME=Red windows     monta games/Pokemon-Red/dist/PokemonRed.exe (Windows; com a ROM embutida, uso pessoal, não distribua); precisa do MinGW-w64
#   make windows-exes         os .exe de todos os jogos (menos os de 3DS)
#   make windows-exes-3ds     os .exe dos 8 jogos de 3DS (de 1,7 a 3,5 GiB cada; o .exe lê a ROM de dentro de si, sem extrair)
#   make test                 testes de todos os sistemas (sem ROM de jogo); make test SYS=nds só de um
#   make test-roms            ROMs de teste de terceiros (baixa na primeira vez); SYS=<sistema> para um só
#   make fuzz-clock SYS=gb    fuzz do relógio e do arquivo de configurações sob ASan/UBSan
#   make capturas DEST=pasta [BASE=pasta]   60 capturas sem janela dos 20 jogos (com BASE, compara os hashes)
#   make capturas-3ds         as 24 capturas dos 8 jogos de 3DS, comparadas com docs/referencia/SHA256SUMS-3ds (DEST=pasta, BASE=outra base; só vale na mesma plataforma e compilador)
#   make docs-check           confere os links e as tabelas da documentação
#   make GAME=Red build-linux monta games/Pokemon-Red/build/linux/pokered (ELF estático; precisa de common/scripts/sdl2-linux.sh, que o contêiner de launcher/docker roda)
#   make -j6 stubs-windows    os motores dos 28 jogos para o Windows (stubs-linux: para o Linux); o launcher os leva dentro, sem ROM
#   make launcher-test        testes do núcleo do launcher (launcher-test-san: sob ASan/UBSan; launcher-equiv: o executável montado == o do windows.sh)
#   make launcher-ui          o launcher com janela (SDL3 + Dear ImGui, um arquivo só); launcher-ui-test: o autoteste sem janela; launcher-ui-shots: as capturas de cada estado
#   make launcher-windows     o que se entrega: build/launcher/RomCapsuleLauncher.exe (no MSYS2 MINGW64); launcher-appimage: RomCapsuleLauncher-x86_64.AppImage (no contêiner Linux); ambos com o .sha256
#   make GAME=Red e2e-perfil  janelas de verdade sob Xephyr (precisa do python-xlib: PYTHON=/venv/bin/python)
CC      ?= gcc
CFLAGS  ?= -O2 -std=gnu11 -Wall -Wextra -Wno-unused-parameter
# a versão (o arquivo VERSION) e a compilação (git describe; BUILD_ID=... na linha de comando a fixa) vão para o menu do jogo e o log da sessão (common/src/app_version.h)
RC_VER  := $(or $(shell tr -d ' \r\n' < VERSION 2>/dev/null),dev)
ifndef BUILD_ID
BUILD_ID := $(shell git describe --always --dirty --abbrev=7 2>/dev/null || echo dev)
endif
CFLAGS  += -DRC_VERSION='"$(RC_VER)"' -DRC_BUILD='"$(BUILD_ID)"'
SDL     := $(shell pkg-config --cflags --libs sdl2)
TARGET_TRIPLE := $(shell $(CC) -dumpmachine)
WINLIBS := $(if $(or $(findstring mingw,$(TARGET_TRIPLE)),$(findstring windows,$(TARGET_TRIPLE))),-lws2_32)   # link.c usa Winsock no Windows (MinGW-w64: x86_64-w64-mingw32; clang: x86_64-w64-windows-gnu)
PYTHON  ?= python3
SYSTEMS := gb gbc gba nds 3ds
GAMES   := $(sort $(patsubst games/Pokemon-%/game.conf,%,$(wildcard games/Pokemon-*/game.conf)))
# os jogos de 3DS ficam fora dos alvos agregados: cada .exe tem de 1,7 a 3,5 GiB (a ROM cortada na última partição) e cada AppImage alguns GB; `make windows-exes-3ds` e `make appimages-3ds` montam os oito
GAMES_3DS := $(sort $(patsubst games/Pokemon-%/game.conf,%,$(shell grep -l '^SYSTEM=3ds' games/Pokemon-*/game.conf)))
GAMES_PKG := $(filter-out $(GAMES_3DS),$(GAMES))

# SYS=<sistema> escolhe o jogo de referência do sistema (testes); GAME=<Jogo> escolhe o sistema pelo game.conf.
ifdef GAME
.DEFAULT_GOAL := build   # `make GAME=Red` compila o jogo
include games/Pokemon-$(GAME)/game.conf
SYS := $(SYSTEM)
else ifdef SYS
GAME := $(shell sed -n 's/^SYS_REF *:= *//p' systems/$(SYS)/system.mk)
include games/Pokemon-$(GAME)/game.conf
endif

ifdef SYS
# LINK_SYSTEM (game.conf, opcional): o jogo roda no motor de $(SYS), mas conecta na geração e na janela do link de outro sistema. O Yellow é do motor gbc (cores por tile)
# e troca com Red e Blue, da geração gb1. O valor é copiado do system.mk desse sistema, não escrito de novo: os dois lados têm de ter exatamente a mesma geração (ela vira o
# nome do socket) e o do gb1 leva os espaços que o Make guarda antes do comentário em "SYS_GEN := gb1    # ...".
ifdef LINK_SYSTEM
include systems/$(LINK_SYSTEM)/system.mk
LINK_GEN    := $(SYS_GEN)
LINK_WINDOW := $(SYS_LINK_WINDOW)
endif
include systems/$(SYS)/system.mk
# LINK_GEN no game.conf (sem LINK_SYSTEM) vale mais que o SYS_GEN do sistema: os jogos de geração 5 do DS conectam em nds5, e o padrão do sistema (nds4) é o da geração 4
GAME_GEN_VAL    := $(if $(or $(LINK_SYSTEM),$(LINK_GEN)),$(LINK_GEN),$(SYS_GEN))
GAME_WINDOW_VAL := $(if $(LINK_SYSTEM),$(LINK_WINDOW),$(SYS_LINK_WINDOW))
NAME    := $(subst ",,$(NAME))
ROM     := $(subst ",,$(ROM))
GDIR    := games/Pokemon-$(GAME)
ROMPATH := $(or $(ROMFILE),$(GDIR)/rom/$(ROM))
GENDIR  := build/gen/$(GAME)
T       := build/$(SYS)
INC     := -Icommon/src -Icommon/tests -Isystems/$(SYS)/src -I$(GENDIR) -I$(GDIR) $(call SYS_CC_FLAGS,$(CC))
SYS_SRC := $(wildcard systems/$(SYS)/src/*.c)
COMMON_SRC := common/src/compat.c common/src/winpack.c common/src/linuxpack.c common/src/packfmt.c common/src/packrun.c common/src/clock.c common/src/bandlimit.c common/src/resample.c common/src/settings.c common/src/menu.c common/src/frontend.c \
              common/src/layout.c common/src/view.c common/src/pace.c common/src/sound.c common/src/sessionlog.c common/src/winpump.c \
              $(if $(SYS_OWN_LINK),,$(if $(SYS_GEN),common/src/link.c common/src/main_single.c)) \
              $(if $(filter nds 3ds,$(SYS)),common/src/air.c)
SRC     := $(SYS_SRC) $(COMMON_SRC)
HDR     := $(wildcard systems/$(SYS)/src/*.h systems/$(SYS)/src/*.inc common/src/*.h common/src/*.inc) $(GENDIR)/game.h $(GDIR)/icon.h
# o motor não depende do SDL: testes e ROMs de teste rodam sem janela
INPUT_TEST := $(or $(SYS_INPUT_TEST),systems/$(SYS)/tests/input_test.c)
ENGINE  := $(filter-out %/main.c %/hires_gl.c %/main_single.c %/frontend.c %/menu.c %/settings.c %/resample.c %/layout.c %/view.c %/pace.c %/sound.c %/sessionlog.c %/winpump.c %/winpack.c %/linuxpack.c %/packfmt.c %/packrun.c,$(SRC))

# game.h: a identidade do jogo (e a geração do link, nos sistemas que têm) vem do game.conf e do system.mk
$(GENDIR)/game.h: $(GDIR)/game.conf systems/$(SYS)/system.mk $(if $(LINK_SYSTEM),systems/$(LINK_SYSTEM)/system.mk)
	@mkdir -p $(GENDIR)
	@{ echo '#pragma once'; \
	   echo '/* Gerado pelo Makefile a partir de $(GDIR)/game.conf e systems/$(SYS)/system.mk. Não editar. */'; \
	   printf '#define GAME_NAME "%s"       /* título da janela */\n' "$$(printf '%s' '$(NAME)' | sed 's/é/\\xc3\\xa9/g')"; \
	   echo '#define GAME_ID "$(ID)"                 /* ID da janela (WM_CLASS) e do .desktop */'; \
	   echo '#define GAME_DIR "$(DIR)"             /* pasta de dados: ~/.local/share/<GAME_DIR> */'; \
	   echo '#define GAME_BIN "$(BIN)"             /* nome do executável (build/<GAME_BIN>) */'; \
	   $(if $(DMG_PAL),echo '#define GAME_DMG_PAL "$(subst ",,$(DMG_PAL))"   /* cores do jogo de Game Boy original: fundo; sprites 0; sprites 1; RGB555 hexadecimal dos tons 0 a 3 */';) \
	   $(if $(SYS_GEN),echo '#define GAME_GEN "$(GAME_GEN_VAL)"                 /* geração do jogo: só jogos da mesma geração se conectam (link.h) */'; \
	   echo '#define GAME_LINK_WINDOW $(GAME_WINDOW_VAL)            /* janela W do sincronismo */';) \
	 } > $@

# ---- o jogo ----
$(GDIR)/build/$(BIN): $(SRC) $(HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) $(SRC) -o $@ $(SDL) -lm $(WINLIBS)
build: $(GDIR)/build/$(BIN)

# ---- Windows: MinGW-w64 (cross-compila no Linux ou compila no MSYS2) com a SDL2 estática, num .exe só; windows.sh baixa a SDL2 e embute a ROM ----
WIN_CC     ?= x86_64-w64-mingw32-gcc
WIN_SDL    ?= build/tools/sdl2-mingw/SDL2-2.30.11/x86_64-w64-mingw32
WIN_SUBSYS ?= -mwindows   # -mconsole para ver a saída de --headless e dos testes
WINDIR      = $(GDIR)/build/win
$(WINDIR)/res.o: $(GDIR)/game.conf $(GDIR)/assets/$(BIN).png common/scripts/winres.sh VERSION
	common/scripts/winres.sh $(GAME)
$(WINDIR)/$(BIN).exe: $(SRC) $(HDR) $(WINDIR)/res.o
	$(WIN_CC) $(CFLAGS) -D__USE_MINGW_ANSI_STDIO=1 $(INC) $(call SYS_CC_FLAGS,$(WIN_CC)) $(shell $(WIN_SDL)/bin/sdl2-config --cflags) $(SRC) $(WINDIR)/res.o -o $@ -static -static-libgcc -s $(shell $(WIN_SDL)/bin/sdl2-config --static-libs) -lws2_32 $(WIN_SUBSYS)
build-win: $(WINDIR)/$(BIN).exe

# ---- Linux: a SDL2 estática (common/scripts/sdl2-linux.sh) num ELF só, que só exige a glibc; o launcher anexa a ROM no fim dele (linuxpack.c a lê) ----
LINUX_SDL ?= build/tools/sdl2-static/linux
LINUXDIR   = $(GDIR)/build/linux
$(LINUXDIR)/$(BIN): $(SRC) $(HDR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) $(shell $(LINUX_SDL)/bin/sdl2-config --cflags) $(SRC) -o $@ -s $(shell $(LINUX_SDL)/bin/sdl2-config --static-libs) -lm
build-linux: $(LINUXDIR)/$(BIN)
run: build
	$(GDIR)/build/$(BIN) "$(ROMPATH)" $(ARGS)
appimage:
	common/scripts/appimage.sh $(GAME)
windows:
	common/scripts/windows.sh $(GAME)
icon:
	cd $(GDIR) && $(PYTHON) ../../common/scripts/gen-icon.py
icon-check:
	cd $(GDIR) && $(PYTHON) ../../common/scripts/gen-icon.py --check

# ---- testes (um conjunto por sistema; o jogo de referência só fornece o game.h) ----
# controles, remapeamento, menu, turbo e configurações (controle virtual do SDL + eventos simulados; sem janela)
$(T)/input_test: $(INPUT_TEST) $(SRC) $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) -Wno-unused-function $(INC) $(INPUT_TEST) $(filter-out %/main.c %/main_single.c,$(SRC)) -o $@ $(SDL) -lm $(WINLIBS)
# frontend comum: layout e toque, filtros de ampliação, ritmo do jogo, som no turbo, configurações de imagem e geometria do menu (sem janela de verdade)
FRONTEND_SRC := common/src/frontend.c common/src/layout.c common/src/view.c common/src/pace.c common/src/sound.c common/src/resample.c common/src/settings.c common/src/clock.c common/src/compat.c common/src/menu.c common/src/sessionlog.c common/src/winpump.c
$(T)/frontend_test: common/tests/frontend_test.c $(FRONTEND_SRC) $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) common/tests/frontend_test.c $(FRONTEND_SRC) -o $@ $(SDL) -lm
# motor com cartuchos/programas sintéticos: sem janela e sem ROM de jogo
$(T)/engine_test: systems/$(SYS)/tests/engine_test.c $(wildcard systems/$(SYS)/tests/*.h) $(ENGINE) $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) systems/$(SYS)/tests/engine_test.c $(ENGINE) -o $@ -lm $(WINLIBS)
# conexão entre janelas (link.c): sockets de verdade, lockstep, pausa, tempo limite, mensagens inválidas e lixo aleatório
$(T)/link_test: common/tests/link_test.c common/src/link.c $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) common/tests/link_test.c common/src/link.c -o $@ $(WINLIBS)
# conexão entre janelas do DS (systems/nds/src/dslink.c, link próprio do DS: o link.c não é usado): os cenários do link_test mais os da carga (F2.1 do plano da conexão do DS)
$(T)/dslink_test: systems/nds/tests/dslink_test.c systems/nds/src/dslink.c $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) systems/nds/tests/dslink_test.c systems/nds/src/dslink.c -o $@ $(WINLIBS)
# o grupo de até 4 janelas do DS (systems/nds/src/dsgroup.c, sobre o dslink.c: plano de até 4 janelas, F2)
$(T)/dsgroup_test: systems/nds/tests/dsgroup_test.c systems/nds/src/dsgroup.c systems/nds/src/dslink.c $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) systems/nds/tests/dsgroup_test.c systems/nds/src/dsgroup.c systems/nds/src/dslink.c -o $@ $(WINLIBS)
# a conexão do DS pela rede local (ds_net.c e wifi_lan.c): o ciclo multijogador e o tempo entre dois computadores, por TCP em 127.0.0.1
$(T)/dslan_test: systems/nds/tests/dslan_test.c systems/nds/src/ds_net.c systems/nds/src/wifi_lan.c common/src/air.c common/src/air_lan.inc $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) systems/nds/tests/dslan_test.c systems/nds/src/wifi_lan.c common/src/air.c common/src/compat.c -o $@ -lm $(WINLIBS)
# conexão entre janelas do 3DS (common/src/air.c e uds.c): várias máquinas no mesmo processo, chamando a rede local como um jogo
$(T)/net_test: systems/3ds/tests/net_test.c $(ENGINE) $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) systems/3ds/tests/net_test.c $(ENGINE) -o $@ -lm $(WINLIBS)
# a conexão do 3DS pela rede local (air_lan.inc, incluído por air.c): os aparelhos falam por TCP em 127.0.0.1
$(T)/lan_test: systems/3ds/tests/lan_test.c common/src/air.c common/src/air_lan.inc $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) -Wno-unused-function systems/3ds/tests/lan_test.c common/src/compat.c -o $@ -lm $(WINLIBS)
# a "internet" do 3DS, que mora dentro do programa (soc.c, nex.c, nexgame.c, nexp2p.c, http.c, gts.c, video.c, boss.c): um jogo de mentira entra no servidor e chama os métodos
$(T)/server_test: systems/3ds/tests/server_test.c $(ENGINE) $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) systems/3ds/tests/server_test.c $(ENGINE) -o $@ -lm $(WINLIBS)
# os mesmos cenários dos dois testes acima, com cada console em um "computador" (air_lan.inc e depot.c)
$(T)/net_lan_test $(T)/server_lan_test: $(T)/%_lan_test: systems/3ds/tests/%_test.c $(ENGINE) $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) -DENSAIO_REDE $< $(ENGINE) -o $@ -lm $(WINLIBS)
# a câmera do 3DS (systems/3ds/src/cam.c) e a leitura de imagens (picture.c)
$(T)/cam_test: systems/3ds/tests/cam_test.c systems/3ds/tests/cam_data.h $(ENGINE) $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) $(INC) systems/3ds/tests/cam_test.c $(ENGINE) -o $@ -lm $(WINLIBS)
# ROMs de teste de terceiros
$(T)/%_roms: systems/$(SYS)/tests/%_roms.c $(ENGINE) $(HDR)
	@mkdir -p $(T)
	$(CC) $(CFLAGS) -Wno-missing-field-initializers $(INC) $< $(ENGINE) -o $@ -lm $(WINLIBS)
# fuzz do relógio e do arquivo de configurações sob ASan/UBSan (invariantes das datas e do arquivo)
$(T)/fuzz_clock: common/tests/fuzz_clock.c common/src/clock.c common/src/settings.c $(HDR)
	@mkdir -p $(T)
	$(CC) -O1 -g -std=gnu11 -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined $(INC) common/tests/fuzz_clock.c common/src/clock.c common/src/settings.c -o $@ $(SDL) -lm

test-sys: $(addprefix $(T)/,$(SYS_TESTS))
	@mkdir -p build/tmp
	@set -e; for t in $(SYS_TESTS); do echo "== $(SYS): $$t"; ./$(T)/$$t; done
test-roms-sys: $(addprefix $(T)/,$(SYS_ROM_TESTS))
	@mkdir -p build/tmp
	@set -e; $(if $(SYS_ROM_FETCH),$(SYS_ROM_FETCH);) for t in $(SYS_ROM_TESTS); do echo "== $(SYS): $$t"; ./$(T)/$$t $(SYS_ROM_ARGS); done
fuzz-clock-sys: $(T)/fuzz_clock
	@mkdir -p build/tmp
	ASAN_OPTIONS=detect_leaks=0 ./$(T)/fuzz_clock 1 50000

# ---- janelas de verdade (Xephyr + python-xlib) ----
e2e-perfil: build
	$(PYTHON) common/tests/e2e_perfil.py $(GDIR)/build/$(BIN) "$(ROMPATH)"
e2e-link: build
	$(PYTHON) common/tests/e2e_link.py $(GDIR)/build/$(BIN) "$(ROMPATH)"
e2e-link-grupo: build  # só no DS: o grupo de até 4 janelas (JANELAS=3 ou 4; sob um servidor X: xvfb-run -a make ...)
	$(PYTHON) systems/nds/tests/e2e_link_n.py $(GDIR)/build/$(BIN) "$(ROMPATH)" $(or $(JANELAS),4)
e2e: build
	$(PYTHON) systems/$(SYS)/tests/e2e_touch.py $(GDIR)/build/$(BIN) "$(ROMPATH)" "$(NAME)"
endif

# ---- todos os sistemas / todos os jogos ----
test:
	@if [ -n "$(SYS)" ]; then $(MAKE) --no-print-directory SYS=$(SYS) test-sys; else for s in $(SYSTEMS); do $(MAKE) --no-print-directory SYS=$$s test-sys || exit 1; done; fi
test-roms:
	@if [ -n "$(SYS)" ]; then $(MAKE) --no-print-directory SYS=$(SYS) test-roms-sys; else for s in $(SYSTEMS); do $(MAKE) --no-print-directory SYS=$$s test-roms-sys || exit 1; done; fi
fuzz-clock:
	@if [ -n "$(SYS)" ]; then $(MAKE) --no-print-directory SYS=$(SYS) fuzz-clock-sys; else for s in $(SYSTEMS); do $(MAKE) --no-print-directory SYS=$$s fuzz-clock-sys || exit 1; done; fi
capturas:
	common/scripts/capturas.sh "$(or $(DEST),build/capturas)" $(BASE)
capturas-3ds:
	$(MAKE) --no-print-directory GAME=X build
	sh systems/3ds/scripts/capturas.sh games/Pokemon-X/build/pokex "$(or $(DEST),build/capturas-3ds)" "$(or $(BASE),docs/referencia/SHA256SUMS-3ds)"
docs-check:
	common/scripts/verifica-docs.py
all-games:
	@for g in $(GAMES); do $(MAKE) --no-print-directory GAME=$$g build || exit 1; done
appimages:
	@for g in $(GAMES_PKG); do common/scripts/appimage.sh $$g || exit 1; done
appimages-3ds:
	@for g in $(GAMES_3DS); do common/scripts/appimage.sh $$g || exit 1; done
windows-exes:
	@for g in $(GAMES_PKG); do common/scripts/windows.sh $$g || exit 1; done
windows-exes-3ds:
	@for g in $(GAMES_3DS); do common/scripts/windows.sh $$g || exit 1; done
# os motores que o launcher leva dentro (um por jogo, sem ROM): stubs-windows e stubs-linux compilam os 28 jogos em paralelo (make -j6); refazem sempre o executável
# do Windows (o subsistema, janela ou console, não entra nas dependências do make)
stub-win-%:
	@rm -f games/Pokemon-$*/build/win/*.exe
	@$(MAKE) --no-print-directory GAME=$* build-win
stub-linux-%:
	@$(MAKE) --no-print-directory GAME=$* build-linux
stubs-windows: $(addprefix stub-win-,$(GAMES))
stubs-linux: $(addprefix stub-linux-,$(GAMES))
# o launcher (launcher/PLANO.md): o núcleo e as provas dele; o Makefile de launcher/ faz o trabalho
launcher-test launcher-test-san launcher-equiv launcher-ui launcher-ui-test launcher-ui-shots launcher-pacote launcher-windows launcher-appimage:
	$(MAKE) --no-print-directory -C launcher $(patsubst launcher-%,%,$@)
.PHONY: stubs-windows stubs-linux launcher-test launcher-test-san launcher-equiv launcher-ui launcher-ui-test launcher-ui-shots launcher-pacote launcher-windows launcher-appimage windows windows-exes windows-exes-3ds build-win build-linux test test-roms fuzz-clock capturas capturas-3ds docs-check all-games appimages appimages-3ds build run appimage icon icon-check test-sys test-roms-sys fuzz-clock-sys e2e-perfil e2e-link e2e
