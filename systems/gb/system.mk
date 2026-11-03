# Game Boy: Red, Blue, Yellow (motor DMG; o modo Color é o sistema gbc).
SYS_REF            := Yellow
SYS_GEN            := gb1          # geração: só jogos da mesma geração se conectam (link.h)
SYS_LINK_WINDOW    := 2048u        # janela W do sincronismo: ciclos de 4,19 MHz
SYS_INPUT_TEST    := common/tests/input_test_gb.c   # o mesmo teste de controles, menu e configurações para os dois
SYS_TESTS          := input_test frontend_test engine_test link_test
SYS_ROM_TESTS      := gb_roms
SYS_ROM_FETCH      := systems/gbc/scripts/fetch-gbc-tests.sh   # as mesmas ROMs de teste do Color
SYS_ROM_ARGS       :=
