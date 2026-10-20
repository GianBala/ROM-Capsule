#!/bin/bash
# Reproduções independentes dos achados das revisões de 18/10/2026 (docs/analise-*.md), escritas para validá-los sem usar os executores da revisão.
# Compila cada caso sob ASan/UBSan numa pasta temporária e imprime o resultado. São DIAGNÓSTICOS: erros de sanitizador, tempos esgotados e
# "FALHOU" são o resultado esperado no código atual, não testes de aprovação. Uso (da raiz do projeto): bash docs/validacao-2026-10-18/reproduzir.sh
# Os testes Mooneye precisam das ROMs de teste baixadas (make test-roms SYS=gbc).
cd "$(dirname "$0")/../.." || exit 1
R=$PWD; V=$R/docs/validacao-2026-10-18; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
export ASAN_OPTIONS=detect_leaks=0
SAN="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined"
for s in Yellow Gold Ruby Diamond; do make --no-print-directory -s GAME=$s build >/dev/null 2>&1; done   # garante build/gen/<Jogo>/game.h
GBSRC="apu bus cpu ppu serial"; GBCSRC="apu bus cpu ppu serial rtc"
srcs() { local s=$1; shift; for f in "$@"; do echo "$R/systems/$s/src/$f.c"; done; }
gb()  { local out=$1 src=$2; cc $SAN -I$R/systems/gb/src -I$R/common/src -I$R/build/gen/Yellow $V/$src $(srcs gb $GBSRC) $R/common/src/{clock,link}.c -o $W/$out -lm 2>&1 | grep -E " error" ; }
gbc() { local out=$1 src=$2; cc $SAN -I$R/systems/gbc/src -I$R/common/src -I$R/build/gen/Gold $V/$src $(srcs gbc $GBCSRC) $R/common/src/{clock,link}.c -o $W/$out -lm 2>&1 | grep -E " error" ; }
titulo() { printf '\n== %s\n' "$*"; }
gb gb_r1 gb_r1.c; gbc gbc_r1 gb_r1.c; gb gb_r2 gb_r2.c; gb gb_ei gb_ei.c; gbc gbc_ei gb_ei.c; gbc gbc_stat gb_stat.c
cc $SAN -I$R/common/src $V/rs.c $R/common/src/resample.c -o $W/rs -lm
cc $SAN -I$R/systems/gba/src -I$R/common/src -I$R/build/gen/Ruby $V/gba_v.c $(srcs gba apu bios bus cpu ppu save serial) $R/common/src/{clock,link}.c -o $W/gba_v -lm 2>&1 | grep " error"
cc $SAN -I$R/systems/gba/src -I$R/common/src -I$R/build/gen/Ruby $V/gba_v2.c $(srcs gba apu bios bus cpu ppu save serial rtc) $R/common/src/{clock,link}.c -o $W/gba_v2 -lm 2>&1 | grep " error"
cc $SAN -I$R/systems/nds/src -I$R/common/src -I$R/build/gen/Diamond $V/nds_t.c $(srcs nds bios cart cpu gpu3d mem ppu spu sys wifi) $R/common/src/clock.c -o $W/nds_t -lm 2>&1 | grep " error"
cc -O1 -I$R/systems/nds/src -I$R/common/src -I$R/build/gen/Diamond $V/lay.c $R/systems/nds/src/layout.c -o $W/lay $(sdl2-config --cflags --libs) 2>&1 | grep " error"
cc -O1 -g -I$R/systems/gbc/src -I$R/common/src -I$R/build/gen/Gold $V/moon.c $(srcs gbc $GBCSRC) $R/common/src/{clock,link}.c -o $W/moon -lm 2>&1 | grep " error"
mut() { for f in "$@"; do [ -f "$R/build/gbc-tests/mooneye-test-suite/acceptance/$f" ] && echo "$R/build/gbc-tests/mooneye-test-suite/acceptance/$f"; done; }
roda() { timeout 20 "$@" 2>&1 | grep -E "load=|v=|ERROR|SUMMARY|primeira=|interrupção|passo|game_offset|Div:|runtime error|TRAVOU|terminou|SoftReset|antes|depois|wave_pos|em 5 quadros|janela|ARM9|PASSOU|FALHOU|TEMPO|não carregou" | head -8; }
titulo "R1 (GB) ROM de 0x150 bytes";            roda $W/gb_r1 rom336
titulo "R1 (GBC) ROM de 0x150 bytes";           roda $W/gbc_r1 rom336
titulo "R2 trava normal";                        rm -rf /tmp/vr_a.sav*; roda $W/gb_r2 /tmp/vr_a.sav
titulo "R2 .lock é um diretório";                mkdir -p /tmp/vr_b.sav.lock; roda $W/gb_r2 /tmp/vr_b.sav; rm -rf /tmp/vr_b.sav.lock
titulo "R6 reamostrador (0,1x a 0,75x)";         roda $W/rs
titulo "C01 ponteiro do relógio (GBA)";          roda $W/gba_v c01; roda $W/gba_v c01ok
titulo "C14 Div com INT32_MIN (GBA)";            roda $W/gba_v c14
titulo "C03 BitUnPack/Huffman (GBA)";            roda $W/gba_v c03a; roda $W/gba_v c03b
titulo "C07 SoftReset (GBA)";                    roda $W/gba_v c07
titulo "C08 RegisterRamReset (GBA)";             roda $W/gba_v2 c08; roda $W/gba_v2 c08b
titulo "C13 contador de onda (GBA)";             roda $W/gba_v2 c13
titulo "C10 EI;EI (GB)";                         roda $W/gb_ei
titulo "C10 EI;EI (GBC)";                        roda $W/gbc_ei
titulo "C09 STAT=0x28 (GBC): interrupções em 5 quadros"; roda $W/gbc_stat
titulo "C12 escrita de um byte nos timers (DS)"; roda $W/nds_t
titulo "G5 janela mínima do DS";                 roda $W/lay
titulo "Mooneye (C10, C11, C09): ei_sequence, timer, stat"
$W/moon $(mut ei_sequence.gb timer/div_write.gb timer/tim00_div_trigger.gb timer/rapid_toggle.gb timer/tima_reload.gb timer/tima_write_reloading.gb timer/tma_write_reloading.gb ppu/stat_irq_blocking.gb) 2>&1
