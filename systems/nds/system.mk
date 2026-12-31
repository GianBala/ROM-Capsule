# Nintendo DS: Diamond, Pearl, Platinum, HeartGold, SoulSilver, Black, White, Black 2, White 2.
# Conexão entre janelas (docs/plano-conexao-ds-2026-11-17.md, decisões D1 e D10): o DS usa o seu próprio link (systems/nds/src/dslink.c), não o common/src/link.c (SYS_OWN_LINK).
# A geração do ponto de encontro é nds4 (geração 4); os jogos de geração 5 trazem LINK_GEN=nds5 no game.conf. O SYS_GEN fica SEM comentário na linha: o Make guarda os espaços antes
# do comentário e eles viram parte do nome do socket (a armadilha do gb1, docs/conexao-entre-janelas.md). HAS_LINK vale 1 em machine.h: o menu mostra "Sem fio local".
SYS_REF            := Diamond
SYS_GEN            := nds4
SYS_OWN_LINK       := 1
SYS_LINK_WINDOW    := 2048u
SYS_TESTS          := input_test frontend_test engine_test dslink_test dsgroup_test dslan_test
SYS_ROM_TESTS      := nds_roms
SYS_ROM_FETCH      := systems/nds/scripts/fetch-nds-tests.sh
SYS_ROM_ARGS       :=
# -O3 só no DS: dá cerca de 7% a mais que -O2 no mesmo código, com a saída idêntica quadro a quadro (hash de tela, som e registradores em 9 jogos). Um CFLAGS dado na linha de comando
# (sanitizadores, por exemplo) vale no lugar deste ajuste, e um CFLAGS sem -O2 não muda.
CFLAGS := $(subst -O2,-O3,$(CFLAGS))
# As funções AVX2 da alta resolução (hires_rast_avx2.c) no MinGW: o GCC de lá não alinha a pilha em 32 bytes, e só o montador com -muse-unaligned-vector-move as deixa seguras. $(1) é o compilador;
# onde a opção não existe, e fora do MinGW (que não precisa dela), nada é acrescentado.
SYS_CC_FLAGS = $(if $(findstring mingw,$(shell $(1) -dumpmachine 2>/dev/null)),$(shell mkdir -p build/nds; echo 'int x;' > build/nds/avx2.c; $(1) -Wa,-muse-unaligned-vector-move -c build/nds/avx2.c -o build/nds/avx2.o 2>/dev/null && echo -DHIRES_AVX2_OK -Wa,-muse-unaligned-vector-move))
