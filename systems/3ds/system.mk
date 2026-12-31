# Nintendo 3DS: X, Y, Omega Ruby, Alpha Sapphire, Sun, Moon, Ultra Sun, Ultra Moon.
# Conexão entre janelas (docs/levantamento-conexao-3ds-2026-12-24.md, decisão D1): o 3DS tem a sua (common/src/air.c e systems/3ds/src/uds.c), não o common/src/link.c (SYS_OWN_LINK). A geração do ponto de
# encontro é 3ds6; os jogos da geração 7 trazem LINK_GEN=3ds7 no game.conf. O SYS_GEN fica SEM comentário na linha: o Make guarda os espaços antes do comentário e eles virariam parte do nome.
SYS_REF            := X
SYS_GEN            := 3ds6
SYS_OWN_LINK       := 1
SYS_LINK_WINDOW    := 0
SYS_TESTS          := engine_test net_test lan_test net_lan_test server_test server_lan_test cam_test input_test frontend_test
SYS_ROM_TESTS      :=
SYS_ROM_FETCH      :=
SYS_ROM_ARGS       :=
# As funções AVX2 do rasterizador (pica_rast_avx2.c) no MinGW: o GCC de lá não alinha a pilha em 32 bytes, e só o montador com -muse-unaligned-vector-move as deixa seguras. $(1) é o compilador; onde
# a opção não existe, e fora do MinGW (que não precisa dela), nada é acrescentado.
# -foptimize-sibling-calls com N3DS_CAUDA: os tratadores do interpretador (arm11_fast.inc) se encadeiam por chamadas de cauda também nos compiladores sem o atributo musttail (GCC até o 14).
SYS_CC_FLAGS = -foptimize-sibling-calls -DN3DS_CAUDA $(if $(findstring mingw,$(shell $(1) -dumpmachine 2>/dev/null)),$(shell mkdir -p build/3ds; echo 'int x;' > build/3ds/avx2.c; $(1) -Wa,-muse-unaligned-vector-move -c build/3ds/avx2.c -o build/3ds/avx2.o 2>/dev/null && echo -DPICA_AVX2_OK -Wa,-muse-unaligned-vector-move))
