#!/bin/bash
cd $(dirname $0); R=${PN:-$HOME/Documents/Code/Pokemon-Native}
cc -O2 -w -I$R/systems/gba/src -I$R/common/src -I$R/build/gen/FireRed -I. tmr_ours.c $R/systems/gba/src/{apu,bios,bus,cpu,ppu,save,serial,rtc}.c $R/common/src/{clock,link}.c -o tmr_ours -lm 2>&1 | grep error
rm -rf o_tm; mkdir o_tm; ./tmr_mgba idle.gba $1 $2 o_tm; ./tmr_ours idle.gba $1 $2 o_tm; python3 tmrcmp.py o_tm $1 $2
