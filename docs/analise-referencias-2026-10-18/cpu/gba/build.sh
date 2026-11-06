#!/bin/bash
cd $(dirname $0); SCR=${SCR:?defina SCR com a pasta que tem ref/ (mGBA) e melon_ref/ (melonDS)}; R=${PN:-$HOME/Documents/Code/Pokemon-Native}; MG=$SCR/ref; D=${MGBA_DEFS:-"-DENABLE_VFS -DENABLE_VFS_FD -DENABLE_DIRECTORIES -DENABLE_DEBUGGERS -DM_CORE_GB -DM_CORE_GBA -DUSE_PTHREADS -D_GNU_SOURCE"}
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include cpu_gba_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o cpu_gba_mgba -I. 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gba/src -I$R/common/src -I$R/build/gen/FireRed -I. cpu_gba_ours.c $R/systems/gba/src/{apu,bios,bus,cpu,ppu,save,serial,rtc}.c $R/common/src/{clock,link,compat}.c -o cpu_gba_ours -lm $OURS_LIBS 2>&1 | grep error
cc -O1 $XC -I. cgprog.c -o cgprog
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include io_gba_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o io_gba_mgba -I. 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gba/src -I$R/common/src -I$R/build/gen/FireRed -I. io_gba_ours.c $R/systems/gba/src/{apu,bios,bus,cpu,ppu,save,serial,rtc}.c $R/common/src/{clock,link,compat}.c -o io_gba_ours -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include iomask_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o iomask_mgba -I. 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gba/src -I$R/common/src -I$R/build/gen/FireRed -I. iomask_ours.c $R/systems/gba/src/{apu,bios,bus,cpu,ppu,save,serial,rtc}.c $R/common/src/{clock,link,compat}.c -o iomask_ours -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include swi_gba_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o swi_gba_mgba -I. 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gba/src -I$R/common/src -I$R/build/gen/FireRed -I. swi_gba_ours.c $R/systems/gba/src/{apu,bios,bus,cpu,ppu,save,serial,rtc}.c $R/common/src/{clock,link,compat}.c -o swi_gba_ours -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include rst_gba_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o rst_gba_mgba -I. 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gba/src -I$R/common/src -I$R/build/gen/FireRed -I. rst_gba_ours.c $R/systems/gba/src/{apu,bios,bus,cpu,ppu,save,serial,rtc}.c $R/common/src/{clock,link,compat}.c -o rst_gba_ours -lm $OURS_LIBS 2>&1 | grep error
