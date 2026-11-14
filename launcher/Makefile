# Núcleo do launcher (C11, sem SDL): a ferramenta pkn-pack, os testes e a prova de equivalência com o windows.sh.
# Pela raiz do repositório: make launcher-test, make launcher-equiv (ou make -C launcher test).
CC     ?= gcc
CFLAGS ?= -O2 -std=gnu11 -Wall -Wextra
# MinGW: o pkn-pack lê os argumentos em UTF-16 (CommandLineToArgvW, da shell32) e os converte para UTF-8
IS_WIN := $(findstring mingw,$(shell $(CC) -dumpmachine))
# uma pasta de saída por plataforma: o contêiner do Linux enxerga a pasta do Windows, e um .o de um sistema nunca pode ser aproveitado pelo outro
B      := ../build/launcher/core-$(if $(IS_WIN),windows,linux)
EXE    := $(if $(IS_WIN),.exe,)
WINLIB := $(if $(IS_WIN),-lshell32 -lole32 -luuid,)
PYTHON ?= python3
# packfmt.c (leitor do trailer) e packrun.c (o que o motor do jogo faz com a ROM embutida) são de common/src: os motores usam os mesmos arquivos
CORE   := core/hash.c core/plat.c core/pack.c core/romid.c core/stubs.c core/paths.c core/saves.c core/state.c core/spawn.c core/shortcut_win.c core/shortcut_linux.c ../common/src/packfmt.c ../common/src/packrun.c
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

test: check-docs $(B)/core_test$(EXE) $(B)/pkn-pack$(EXE)
	@rm -rf ../build/tmp/launcher-core && mkdir -p ../build/tmp
	$(B)/core_test ../build/tmp/launcher-core
	$(PYTHON) tests/stubs_test.py $(B)/pkn-pack$(EXE)
test-san: check-docs $(B)/core_test_san $(B)/pkn-pack_san
	@rm -rf ../build/tmp/launcher-core-san && mkdir -p ../build/tmp
	sh tests/san-retry.sh $(B)/core_test_san ../build/tmp/launcher-core-san
	$(PYTHON) tests/stubs_test.py $(B)/pkn-pack_san
equiv: $(B)/pkn-pack$(EXE)
	sh tests/equiv.sh

# o bloco com os motores dos jogos, para o launcher levar dentro (precisa dos motores compilados: make -j6 stubs-windows / stubs-linux na raiz)
stubs-bin-windows:
	$(PYTHON) tools/pack-stubs.py ../build/launcher/stubs-windows.bin --platform windows --root ..
stubs-bin-linux:
	$(PYTHON) tools/pack-stubs.py ../build/launcher/stubs-linux.bin --platform linux --root ..
.PHONY: all test test-san equiv check-docs stubs-bin-windows stubs-bin-linux
