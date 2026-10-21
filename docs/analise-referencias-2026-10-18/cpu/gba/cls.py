import sys, struct, collections
def cls_arm(w):
    c = w >> 28
    if (w & 0x0FFFFFF0) == 0x012FFF10: return "BX"
    if (w & 0x0E000000) == 0x0A000000: return "B"
    if (w & 0x0FC000F0) == 0x00000090: return "MUL" if not (w & 0x200000) else "MLA"
    if (w & 0x0F8000F0) == 0x00800090: return "MULL"
    if (w & 0x0FB00FF0) == 0x01000090: return "SWP"
    if (w & 0x0E000090) == 0x00000090 and (w & 0x60): return "LDRH/SB/SH" if w & 0x100000 else "STRH"
    if (w & 0x0C000000) == 0x04000000: return ("LDR" if w & 0x100000 else "STR") + ("B" if w & 0x400000 else "")
    if (w & 0x0E000000) == 0x08000000: return "LDM" if w & 0x100000 else "STM"
    if (w & 0x0FBF0FFF) == 0x010F0000: return "MRS"
    if (w & 0x0DB0F000) == 0x0120F000: return "MSR"
    return "DP%X%s" % ((w >> 21) & 15, "s" if w & 0x100000 else "")
def cls_th(h):
    t = h >> 11
    if (h >> 13) == 0 and (h >> 11) != 3: return "F1shift"
    if (h >> 11) == 3: return "F2addsub"
    if (h >> 13) == 1: return "F3imm"
    if (h >> 10) == 0x10: return "F4alu%d" % ((h >> 6) & 15)
    if (h >> 10) == 0x11: return "F5hi"
    if (h >> 11) == 9: return "F6ldrpc"
    if (h >> 12) == 5: return "F7/8"
    if (h >> 13) == 3: return "F9"
    if (h >> 12) == 8: return "F10"
    if (h >> 12) == 9: return "F11"
    if (h >> 12) == 10: return "F12"
    if (h >> 8) == 0xB0: return "F13"
    if (h >> 12) == 11: return "F14"
    if (h >> 12) == 12: return "F15"
    if (h >> 12) == 13: return "F16"
    return "F18"
