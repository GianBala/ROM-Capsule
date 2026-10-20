"""Mutações do motor gb (arquivo -> texto exato antes/depois; src/<arq> vale para systems/gb/src ou common/src). Rodar: common/scripts/mutation-check.py gb"""
M = [
 ('save-trava', 'src/bus.c', 'if (flock(fd, LOCK_EX | LOCK_NB) != 0) {', 'if (0) {'),
 ('save-ocupado', 'src/bus.c', '      g->lock_busy = true;\n', ''),
 ('save-pendente', 'src/bus.c', '{ fail("cannot write save", g->sav_path); remove(tmp); return; }\n  g->sram_dirty = false;', '{ fail("cannot write save", g->sav_path); remove(tmp); }\n  g->sram_dirty = false;'),
 ('mbc3-banco0', 'src/bus.c', '(g->rom_bank & 0x100) | v : (v & 0x7F) ? (v & 0x7F) : 1;', '(g->rom_bank & 0x100) | v : (v & 0x7F);'),
 ('mbc5-vibracao', 'src/bus.c', '(g->mbc_rumble ? 0x07 : 0x0F)', '(g->mbc_rumble ? 0x0F : 0x0F)'),
 ('serial-sem-escravo', 'src/serial.c', 'complete(g, p.armed ? p.sb : 0xFF, lt);', 'complete(g, p.sb, lt);'),
 ('serial-armado', 'src/serial.c', 'static bool is_armed(const GB *g) { return (g->io[2] & 0x81) == 0x80; }', 'static bool is_armed(const GB *g) { return (g->io[2] & 0x80) != 0; }'),
 ('serial-byte-do-mestre', 'src/serial.c', 'complete(g, g->ser_slave_in, lt);', 'complete(g, 0, lt);'),
 ('serial-poll-parado', 'src/serial.c', ' || link_blocked(l, g->dots)) { g->ser_polled = lt;', ') { g->ser_polled = lt;'),
 ('serial-interrupcao', 'src/serial.c', '  g->io[0x0F] |= 8; /* interrupção serial */\n', ''),
 ('serial-bit7', 'src/serial.c', '  g->io[2] &= 0x7F;\n  g->io[0x0F] |= 8;', '  g->io[0x0F] |= 8;'),
]
