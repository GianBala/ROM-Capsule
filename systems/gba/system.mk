# Game Boy Advance: Ruby, Sapphire, Emerald, FireRed, LeafGreen.
SYS_REF            := Ruby
SYS_GEN            := gba3
SYS_LINK_WINDOW    := 1024u        # ciclos de 16,78 MHz
SYS_TESTS          := input_test frontend_test engine_test link_test
SYS_ROM_TESTS      := gba_roms
SYS_ROM_FETCH      := systems/gba/scripts/fetch-gba-tests.sh
SYS_ROM_ARGS       := build/gba-tests/*.gba
