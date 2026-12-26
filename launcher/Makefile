# Núcleo do launcher (C11, sem SDL): a ferramenta pkn-pack, os testes e a prova de equivalência com o windows.sh.
# Pela raiz do repositório: make launcher-test, make launcher-equiv (ou make -C launcher test).
CC     ?= gcc
CFLAGS ?= -O2 -std=gnu11 -Wall -Wextra
# MinGW: o pkn-pack lê os argumentos em UTF-16 (CommandLineToArgvW, da shell32) e os converte para UTF-8
IS_WIN := $(findstring mingw,$(shell $(CC) -dumpmachine))
# uma pasta de saída por plataforma: o contêiner do Linux enxerga a pasta do Windows, e um .o de um sistema nunca pode ser aproveitado pelo outro
B      := ../build/launcher/core-$(if $(IS_WIN),windows,linux)
EXE    := $(if $(IS_WIN),.exe,)
WINLIB := $(if $(IS_WIN),-lshell32 -lole32 -luuid,-lm)
PYTHON ?= python3
# packfmt.c (leitor do trailer) e packrun.c (o que o motor do jogo faz com a ROM embutida) são de common/src: os motores usam os mesmos arquivos
CORE   := core/hash.c core/plat.c core/pack.c core/romid.c core/stubs.c core/lang.c core/assets.c core/pathcheck.c core/paths.c core/saves.c core/state.c core/spawn.c core/shortcut_win.c core/shortcut_linux.c core/pkmrom.c core/pkmold.c core/pkmgb.c core/pkmsign.c core/pkmsave.c core/pkmconv.c core/pkmview.c core/pkmmodel.c core/pkmfront.c core/transfer.c ../common/src/packfmt.c ../common/src/packrun.c
HDR    := $(wildcard core/*.h) ../common/src/packfmt.h ../common/src/packrun.h
# o decodificador zstd é de terceiros: compilado à parte e sem os avisos do nosso -Wall
ZSTD   := $(B)/zstddeclib.o
$(ZSTD): third_party/zstd/zstddeclib.c
	@mkdir -p $(B)
	$(CC) -O2 -std=gnu11 -w -c $< -o $@
# o catálogo é gerado dos game.conf (launcher/tools/gen-catalog.py); nada de lista escrita à mão
CATALOG := ../build/launcher/catalog.c
$(CATALOG): tools/gen-catalog.py $(wildcard ../games/Pokemon-*/game.conf)
	@mkdir -p ../build/launcher
	$(PYTHON) tools/gen-catalog.py .. $@

all: $(B)/pkn-pack$(EXE)
$(B)/pkn-pack$(EXE): cli/pkn-pack.c $(CORE) $(CATALOG) $(ZSTD) $(HDR)
	@mkdir -p $(B)
	$(CC) $(CFLAGS) cli/pkn-pack.c $(CORE) $(CATALOG) $(ZSTD) -o $@ $(WINLIB)
$(B)/core_test$(EXE): tests/core_test.c $(CORE) $(CATALOG) $(ZSTD) $(HDR)
	@mkdir -p $(B)
	$(CC) $(CFLAGS) tests/core_test.c $(CORE) $(CATALOG) $(ZSTD) -o $@ $(WINLIB)

# a transferência de Pokémon, com ROMs e saves sintéticos
$(B)/pkm_test$(EXE): tests/pkm_test.c tests/pkm_key.h tests/pkm_old.h tests/pkm_gb.h $(CORE) $(CATALOG) $(ZSTD) $(HDR)
	@mkdir -p $(B)
	$(CC) $(CFLAGS) tests/pkm_test.c $(CORE) $(CATALOG) $(ZSTD) -o $@ $(WINLIB)
$(B)/pkm_test_san: tests/pkm_test.c tests/pkm_key.h tests/pkm_old.h tests/pkm_gb.h $(CORE) $(CATALOG) $(ZSTD) $(HDR)
	@mkdir -p $(B)
	$(CC) $(SAN) tests/pkm_test.c $(CORE) $(CATALOG) $(ZSTD) -o $@ $(WINLIB)

# o mesmo teste (e a ferramenta, para o teste do bloco de motores) sob ASan e UBSan (Linux; o gcc do MinGW não tem sanitizadores)
SAN := -O1 -g -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined
$(B)/core_test_san: tests/core_test.c $(CORE) $(CATALOG) $(ZSTD) $(HDR)
	@mkdir -p $(B)
	$(CC) $(SAN) tests/core_test.c $(CORE) $(CATALOG) $(ZSTD) -o $@ $(WINLIB)
$(B)/pkn-pack_san: cli/pkn-pack.c $(CORE) $(CATALOG) $(ZSTD) $(HDR)
	@mkdir -p $(B)
	$(CC) $(SAN) cli/pkn-pack.c $(CORE) $(CATALOG) $(ZSTD) -o $@

# o catálogo tem de bater com o docs/jogos.md (cada SHA-1 na linha do jogo certo)
check-docs:
	@mkdir -p ../build/launcher
	$(PYTHON) tools/gen-catalog.py .. $(CATALOG) --check-docs

test: check-docs $(B)/core_test$(EXE) $(B)/pkm_test$(EXE) $(B)/pkn-pack$(EXE)
	@rm -rf ../build/tmp/launcher-core && mkdir -p ../build/tmp
	$(B)/core_test ../build/tmp/launcher-core
	@rm -rf ../build/tmp/launcher-pkm
	$(B)/pkm_test ../build/tmp/launcher-pkm
	$(PYTHON) tests/stubs_test.py $(B)/pkn-pack$(EXE)
test-san: check-docs $(B)/core_test_san $(B)/pkm_test_san $(B)/pkn-pack_san
	@rm -rf ../build/tmp/launcher-core-san && mkdir -p ../build/tmp
	sh tests/san-retry.sh $(B)/core_test_san ../build/tmp/launcher-core-san
	@rm -rf ../build/tmp/launcher-pkm-san
	sh tests/san-retry.sh $(B)/pkm_test_san ../build/tmp/launcher-pkm-san
	$(PYTHON) tests/stubs_test.py $(B)/pkn-pack_san
equiv: $(B)/pkn-pack$(EXE)
	sh tests/equiv.sh

# o bloco com os motores dos jogos, para o launcher levar dentro (precisa dos motores compilados: make -j6 stubs-windows / stubs-linux na raiz)
stubs-bin-windows:
	$(PYTHON) tools/pack-stubs.py ../build/launcher/stubs-windows.bin --platform windows --root ..
stubs-bin-linux:
	$(PYTHON) tools/pack-stubs.py ../build/launcher/stubs-linux.bin --platform linux --root ..
.PHONY: all test test-san equiv check-docs stubs-bin-windows stubs-bin-linux

# ---------------------------------------------------------------------------------------------------------------------------------------------------------------
# A interface (C++17, SDL3 estática, Dear ImGui): um arquivo só, com os motores e os ícones DENTRO (a fonte é a do sistema) (ui/embed.c, por .incbin).
# make -C launcher ui            monta build/launcher/ui-<plataforma>/rom-capsule-launcher[.exe]; faz sozinho o que falta: a SDL3 estática (scripts/sdl3-static.sh) e o bloco de
#                                motores (tools/pack-stubs.py), que precisa dos motores compilados (make -j6 stubs-windows | stubs-linux na raiz)
# make -C launcher ui-test       o autoteste sem janela (ROMs sintéticas, tudo numa pasta de testes)
# make -C launcher ui-shots      as capturas de tela de cada estado, em build/tmp/launcher-ui-shots/capturas
# make -C launcher pacote        o que se entrega: RomCapsuleLauncher.exe (Windows, no MSYS2 MINGW64) ou RomCapsuleLauncher-x86_64.AppImage (Linux, no contêiner), com o .sha256
PLAT    := $(if $(IS_WIN),windows,linux)
SDL3    := ../build/tools/sdl3-static/$(PLAT)
SDL3HDR := $(SDL3)/include/SDL3/SDL.h
UIB     := ../build/launcher/ui-$(PLAT)
PKG     := ../build/launcher
IM      := third_party/imgui
# a versão é a da release (o arquivo VERSION da raiz, o mesmo dos jogos; a etiqueta do git é "v" + ela); o BUILD_ID (de onde saiu, com -dirty se há alterações) aparece só na janela "Sobre"
VERSION ?= $(or $(shell tr -d ' \r\n' < ../VERSION 2>/dev/null),dev)
BUILD_ID ?= $(shell git describe --always --dirty --abbrev=7 2>/dev/null || echo dev)
RCVER   := $(shell echo '$(VERSION)' | sed -E 's/^([0-9]+)\.([0-9]+).*/\1,\2,0,0/')
CXX     ?= g++
CXXFLAGS ?= -O2
UICXX   := -std=c++17 $(CXXFLAGS) -Wall -Wextra -I$(IM) -I$(SDL3)/include -I../common/src -I$(UIB)
STUBSBIN := ../build/launcher/stubs-$(PLAT).bin
IMNAMES := imgui imgui_draw imgui_tables imgui_widgets
IMOBJ   := $(addprefix $(UIB)/im-,$(addsuffix .o,$(IMNAMES))) $(UIB)/im-sdl3.o $(UIB)/im-sdlrenderer3.o
UISRC   := main app view transfer view_transfer types widgets pad theme browser textures fronts fonts lang nativedlg openfolder selftest
UIOBJ   := $(addprefix $(UIB)/,$(addsuffix .o,$(UISRC)))
COREOBJ := $(addprefix $(UIB)/c-,$(notdir $(CORE:.c=.o)))

# a SDL3 estática e o bloco de motores se fazem sozinhos (a SDL3 na primeira vez e quando as opções dela mudam; o bloco quando um motor muda)
$(SDL3HDR): scripts/sdl3-static.sh
	sh scripts/sdl3-static.sh
$(STUBSBIN): tools/pack-stubs.py $(wildcard ../games/Pokemon-*/build/$(if $(IS_WIN),win,linux)/*)
	@mkdir -p ../build/launcher
	$(PYTHON) tools/pack-stubs.py $@ --platform $(PLAT) --root ..

# versão e identificação da compilação: só se reescreve quando muda (senão tudo recompilaria a cada make)
$(UIB)/version.h: FORCE
	@mkdir -p $(UIB)
	@printf '#define PKN_LAUNCHER_VERSION "%s"\n#define PKN_LAUNCHER_BUILD "%s"\n#define PKN_VER_COMMA %s\n#define PKN_VER_STR "%s"\n' '$(VERSION)' '$(BUILD_ID)' '$(RCVER)' '$(VERSION)' > $@.new
	@if cmp -s $@.new $@; then rm -f $@.new; else mv -f $@.new $@; fi
FORCE:

$(UIB)/im-%.o: $(IM)/%.cpp | $(SDL3HDR)
	@mkdir -p $(UIB)
	$(CXX) $(UICXX) -w -c $< -o $@
$(UIB)/im-sdl3.o: $(IM)/backends/imgui_impl_sdl3.cpp | $(SDL3HDR)
	@mkdir -p $(UIB)
	$(CXX) $(UICXX) -w -c $< -o $@
$(UIB)/im-sdlrenderer3.o: $(IM)/backends/imgui_impl_sdlrenderer3.cpp | $(SDL3HDR)
	@mkdir -p $(UIB)
	$(CXX) $(UICXX) -w -c $< -o $@

vpath %.c core ../common/src
$(UIB)/c-%.o: %.c $(HDR)
	@mkdir -p $(UIB)
	$(CC) $(CFLAGS) -I../common/src -c $< -o $@
$(UIB)/catalog.o: $(CATALOG)
	@mkdir -p $(UIB)
	$(CC) $(CFLAGS) -c $< -o $@

$(UIB)/%.o: ui/%.cpp $(wildcard ui/*.hpp) $(HDR) | $(SDL3HDR)
	@mkdir -p $(UIB)
	$(CXX) $(UICXX) -c $< -o $@
$(UIB)/view.o: $(UIB)/version.h

$(UIB)/assets.bin: tools/pack-assets.py assets/launcher.png $(wildcard ../games/Pokemon-*/assets/*.png)
	@mkdir -p $(UIB)
	$(PYTHON) tools/pack-assets.py $@ --root ..
# o texto que o "Sobre" mostra: a licença do projeto e os avisos dos componentes de terceiros (as licenças deles pedem que os avisos acompanhem o programa)
$(UIB)/licenses.txt: ../LICENSE ../THIRD-PARTY-NOTICES.md
	@mkdir -p $(UIB)
	cat ../LICENSE > $@
	printf '\n----------------------------------------------------------------------\n\n' >> $@
	cat ../THIRD-PARTY-NOTICES.md >> $@
$(UIB)/embed_paths.h: Makefile
	@mkdir -p $(UIB)
	printf '#define PKN_EMBED_STUBS "%s"\n#define PKN_EMBED_ASSETS "%s"\n#define PKN_EMBED_LICENSES "%s"\n' '$(STUBSBIN)' '$(UIB)/assets.bin' '$(UIB)/licenses.txt' > $@
$(UIB)/embed.o: ui/embed.c ui/embed.h $(UIB)/embed_paths.h $(STUBSBIN) $(UIB)/assets.bin $(UIB)/licenses.txt
	$(CC) -O2 -std=gnu11 -Wall -Wextra -I$(UIB) -c ui/embed.c -o $@

ifeq ($(IS_WIN),)
UILIBS := $(shell PKG_CONFIG_PATH="$(CURDIR)/$(dir $(firstword $(shell find $(SDL3) -name sdl3.pc 2>/dev/null)))" pkg-config --static --libs sdl3 2>/dev/null)
UILINK := -static-libgcc -static-libstdc++ -s
RESOBJ :=
else
UILIBS := -L$(SDL3)/lib -lSDL3 -mwindows -lm -lkernel32 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lversion -luuid -ladvapi32 -lsetupapi -lshell32 -ldinput8
UILINK := -static -s
# o ícone, o manifesto (UTF-8, DPI por monitor, sem pedir administrador) e as informações da versão: o que o Explorador e o SmartScreen mostram
WINDRES ?= windres
RESOBJ := $(UIB)/launcher-res.o
$(RESOBJ): assets/launcher.rc assets/launcher.manifest assets/launcher.ico $(UIB)/version.h
	$(WINDRES) -I$(UIB) -I. assets/launcher.rc -O coff -o $@
endif
UIEXE := $(UIB)/rom-capsule-launcher$(EXE)
$(UIEXE): $(UIOBJ) $(IMOBJ) $(COREOBJ) $(UIB)/catalog.o $(ZSTD) $(UIB)/embed.o $(RESOBJ) $(SDL3HDR)
	$(CXX) -o $@ $(filter-out %.h,$^) $(UILINK) $(UILIBS)
ui: $(UIEXE)
	@ls -l $(UIEXE)

# os jogos e saves sintéticos da aba Transferir (o pkm_test os monta)
TRSYNTH := ../build/tmp/launcher-transf
ui-test ui-shots: export PKN_TRANSF_SYNTH := $(TRSYNTH)
ui-test: $(UIEXE) $(B)/pkm_test$(EXE)
	@rm -rf ../build/tmp/launcher-ui $(TRSYNTH) && mkdir -p ../build/tmp
	$(B)/pkm_test --montar $(TRSYNTH)
	$(UIEXE) --selftest ../build/tmp/launcher-ui > ../build/tmp/launcher-ui.log 2>&1; r=$$?; cat ../build/tmp/launcher-ui.log; exit $$r
ui-shots: $(UIEXE) $(B)/pkm_test$(EXE)
	@rm -rf ../build/tmp/launcher-ui-shots $(TRSYNTH) && mkdir -p ../build/tmp
	$(B)/pkm_test --montar $(TRSYNTH)
	$(UIEXE) --screenshots ../build/tmp/launcher-ui-shots > ../build/tmp/launcher-ui-shots.log 2>&1; r=$$?; cat ../build/tmp/launcher-ui-shots.log; exit $$r

# o que se entrega: no Windows o .exe (a mesma coisa que ui, com outro nome); no Linux o AppImage (appimagetool, scripts/appimage.sh)
ifeq ($(IS_WIN),)
PACOTE := $(PKG)/RomCapsuleLauncher-x86_64.AppImage
$(PACOTE): $(UIEXE) scripts/appimage.sh assets/AppRun assets/rom-capsule-launcher.desktop assets/launcher.png
	sh scripts/appimage.sh $(abspath $(UIEXE)) $(abspath $@)
else
PACOTE := $(PKG)/RomCapsuleLauncher.exe
$(PACOTE): $(UIEXE)
	@mkdir -p $(PKG)
	cp -f $(UIEXE) $@
endif
# antes de tudo: um motor mais velho que o código dele iria no pacote sem as mudanças
motores-em-dia:
	@$(PYTHON) tools/pack-stubs.py --confere --platform $(PLAT) --root ..
$(PACOTE): | motores-em-dia
pacote: $(PACOTE)
	cd $(PKG) && sha256sum $(notdir $(PACOTE)) > $(notdir $(PACOTE)).sha256
	@cat $(PACOTE).sha256
# os nomes do plano: cada um só vale na sua plataforma (o resto das etapas é o mesmo make)
ifeq ($(IS_WIN),)
appimage: pacote
windows:
	@echo "O .exe do launcher se monta no Windows (shell MSYS2 MINGW64): make launcher-windows"; exit 1
else
windows: pacote
appimage:
	@echo "O AppImage do launcher se monta no Linux (contêiner de launcher/docker): make launcher-appimage"; exit 1
endif
.PHONY: motores-em-dia ui ui-test ui-shots pacote windows appimage FORCE
