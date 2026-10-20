#!/usr/bin/env python3
"""Gera as ROMs ociosas dos testes diferenciais (o CPU só gira num laço; quem escreve nos registradores é o executor): idle.gba, idle_dmg.gb, idle_cgb.gb, idle.nds."""
import struct, sys
out = sys.argv[1] if len(sys.argv) > 1 else "."
rom = bytearray(0x4000)
rom[0:4] = struct.pack("<I", 0xEA00002E); rom[0xC0:0xC4] = struct.pack("<I", 0xEAFFFFFE)   # b 0xC0 ; b .
rom[0xA0:0xAC] = b"FUZZIDLE\0\0\0\0"; rom[0xAC:0xB0] = b"AAAA"
open(f"{out}/idle.gba", "wb").write(rom)
logo = bytes.fromhex("CEED6666CC0D000B03730083000C000D0008111F8889000EDCCC6EE6DDDDD999BBBB67636E0EECCCDDDC999FBBB9333E")
def gb(path, cgbflag):
    r = bytearray(0x8000)
    r[0x100:0x104] = bytes([0x00, 0xC3, 0x50, 0x01]); r[0x104:0x104 + len(logo)] = logo; r[0x150:0x152] = bytes([0x18, 0xFE])   # jr -2
    r[0x134:0x13A] = b"FUZZGB"; r[0x143] = cgbflag; r[0x147] = 0x13; r[0x148] = 0; r[0x149] = 3
    c = 0
    for i in range(0x134, 0x14D): c = (c - r[i] - 1) & 0xFF
    r[0x14D] = c
    open(path, "wb").write(r)
gb(f"{out}/idle_dmg.gb", 0x00); gb(f"{out}/idle_cgb.gb", 0x80)
n = bytearray(0x8000)
n[0:12] = b"FUZZIDLE\0\0\0\0"; n[0x0C:0x10] = b"AFZE"
struct.pack_into("<IIII", n, 0x20, 0x4000, 0x02000000, 0x02000000, 0x200)
struct.pack_into("<IIII", n, 0x30, 0x4400, 0x02380000, 0x02380000, 0x200)
struct.pack_into("<I", n, 0x80, 0x8000)
n[0x4000:0x4004] = struct.pack("<I", 0xEAFFFFFE); n[0x4400:0x4404] = struct.pack("<I", 0xEAFFFFFE)
open(f"{out}/idle.nds", "wb").write(n)
