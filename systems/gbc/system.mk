# Game Boy Color: Gold, Silver, Crystal.
SYS_REF            := Gold
SYS_GEN            := gb2
SYS_LINK_WINDOW    := 2048u        # ciclos de 4,19 MHz
SYS_INPUT_TEST    := common/tests/input_test_gb.c   # o mesmo teste de controles, menu e configurações para os dois
SYS_TESTS          := input_test frontend_test engine_test link_test
SYS_ROM_TESTS      := gbc_roms
SYS_ROM_FETCH      := systems/gbc/scripts/fetch-gbc-tests.sh
SYS_ROM_ARGS       :=
