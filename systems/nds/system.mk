# Nintendo DS: Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2, White 2 (sem conexão entre janelas).
SYS_REF            := Diamond
SYS_TESTS          := input_test frontend_test engine_test
SYS_ROM_TESTS      := nds_roms
SYS_ROM_FETCH      := systems/nds/scripts/fetch-nds-tests.sh
SYS_ROM_ARGS       :=
# -O3 só no DS: dá cerca de 7% a mais que -O2 no mesmo código, com a saída idêntica quadro a quadro (hash de tela, som e registradores em 9 jogos). Um CFLAGS dado na linha de comando
# (sanitizadores, por exemplo) vale no lugar deste ajuste, e um CFLAGS sem -O2 não muda.
CFLAGS := $(subst -O2,-O3,$(CFLAGS))
