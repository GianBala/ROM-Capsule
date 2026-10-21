#!/bin/bash
# dmaone.sh S0 N: cada semente em processo novo (sem herdar o barramento do DMA anterior)
cd $(dirname $0); rm -rf o_one; mkdir o_one; : > o_one/m.bin; : > o_one/o.bin
for ((s=$1; s<$1+$2; s++)); do rm -rf o_t; mkdir o_t; ./dma_mgba idle.gba $s 1 o_t; ./dma_ours idle.gba $s 1 o_t; cat o_t/m.bin >> o_one/m.bin; cat o_t/o.bin >> o_one/o.bin; done
python3 dmacmp.py o_one $1 $2
