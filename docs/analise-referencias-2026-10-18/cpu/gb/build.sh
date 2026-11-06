#!/bin/bash
cd $(dirname $0); SCR=${SCR:?defina SCR com a pasta que tem ref/ (mGBA) e melon_ref/ (melonDS)}; R=${PN:-$HOME/Documents/Code/Pokemon-Native}; MG=$SCR/ref; D=${MGBA_DEFS:-"-DENABLE_VFS -DENABLE_VFS_FD -DENABLE_DIRECTORIES -DENABLE_DEBUGGERS -DM_CORE_GB -DM_CORE_GBA -DUSE_PTHREADS -D_GNU_SOURCE"}
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include cpu_gb_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o cpu_gb_mgba -I. 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gb/src -I$R/common/src -I$R/build/gen/Red -I. cpu_gb_ours.c $R/systems/gb/src/*.c $R/common/src/{clock,link,compat}.c -o cpu_gb_ours_dmg -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gbc/src -I$R/common/src -I$R/build/gen/Gold -I. cpu_gb_ours.c $R/systems/gbc/src/*.c $R/common/src/{clock,link,compat}.c -o cpu_gb_ours_cgb -lm $OURS_LIBS 2>&1 | grep error
cc -O1 $XC -I. progprint.c -o progprint
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include hd_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o hd_mgba -I. 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gbc/src -I$R/common/src -I$R/build/gen/Gold -I. hd_ours.c $R/systems/gbc/src/*.c $R/common/src/{clock,link,compat}.c -o hd_ours -lm $OURS_LIBS 2>&1 | grep error
cc -O1 $XC -I. hdprint.c -o hdprint
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include io_gb_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o io_gb_mgba 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gb/src -I$R/common/src -I$R/build/gen/Red -I. io_gb_ours.c $R/systems/gb/src/*.c $R/common/src/{clock,link,compat}.c -o io_gb_ours_dmg -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gbc/src -I$R/common/src -I$R/build/gen/Gold -I. io_gb_ours.c $R/systems/gbc/src/*.c $R/common/src/{clock,link,compat}.c -o io_gb_ours_cgb -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include shot_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o shot_mgba 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gb/src -I$R/common/src -I$R/build/gen/Red -I. shot_ours.c $R/systems/gb/src/*.c $R/common/src/{clock,link,compat}.c -o shot_ours_dmg -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gbc/src -I$R/common/src -I$R/build/gen/Gold -I. shot_ours.c $R/systems/gbc/src/*.c $R/common/src/{clock,link,compat}.c -o shot_ours_cgb -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include trace_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o trace_mgba 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gb/src -I$R/common/src -I$R/build/gen/Red -I. trace_ours.c $R/systems/gb/src/*.c $R/common/src/{clock,link,compat}.c -o trace_ours_dmg -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gbc/src -I$R/common/src -I$R/build/gen/Gold -I. trace_ours.c $R/systems/gbc/src/*.c $R/common/src/{clock,link,compat}.c -o trace_ours_cgb -lm $OURS_LIBS 2>&1 | grep error
# instantes das interrupções (vb_*), instrução por instrução (it_*) e HDMA por linha (hdl_*, hdt_*); o vb_ours precisa de -Wl,--wrap=gb_cpu_write e do relógio fixo (-Wl,--wrap=time)
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include vb_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o vb_mgba 2>&1 | grep error
cc -O2 $XC -w -Wl,--wrap=gb_cpu_write -Wl,--wrap=time -I$R/systems/gbc/src -I$R/common/src -I$R/build/gen/Crystal -I. vb_ours.c $R/systems/gbc/src/*.c $R/common/src/{clock,link,compat}.c -o vb_ours_cgb -lm $OURS_LIBS 2>&1 | grep error
cc -O2 $XC -w $D -I$MG/mgba/include -I$MG/build/include it_mgba.c $MG/build/libmgba.a -lm ${MGBA_LIBS--lpthread} -o it_mgba 2>&1 | grep error
cc -O2 $XC -w -I$R/systems/gbc/src -I$R/common/src -I$R/build/gen/Crystal -I. it_ours.c $R/systems/gbc/src/*.c $R/common/src/{clock,link,compat}.c -o it_ours_cgb -lm $OURS_LIBS 2>&1 | grep error
