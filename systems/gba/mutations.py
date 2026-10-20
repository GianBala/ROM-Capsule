"""Mutações do motor gba (arquivo -> texto exato antes/depois; src/<arq> vale para systems/gba/src ou common/src). Rodar: common/scripts/mutation-check.py gba"""
M = [
 ('save-trava', 'src/bus.c', 'if (flock(fd, LOCK_EX | LOCK_NB) != 0) {', 'if (0) {'),
 ('save-ocupado', 'src/bus.c', '      g->lock_busy = true;\n', ''),
 ('save-pendente', 'src/bus.c', '{ fprintf(stderr, "error: cannot write save: %s\\n", g->sav_path); remove(tmp); return; }', '{ fprintf(stderr, "error: cannot write save: %s\\n", g->sav_path); remove(tmp); }'),
 ('gba-relogio-do-console', 'src/rtc.c', 'int64_t naive = clock_naive(&g->clock, g->clock_now ? g->clock_now : (int64_t)time(NULL));', 'int64_t naive = (g->clock_now ? g->clock_now : (int64_t)time(NULL));'),
 ('alinha-sinal-horas', 'src/rtc.c', '(int8_t)p[2] * 3600LL', '(uint8_t)p[2] * 3600LL'),
 ('alinha-ponteiro', 'src/rtc.c', '    a += 0x98;\n', '    a += 0x9A;\n'),
 ('alinha-faixa', 'src/rtc.c', 'if (!clock_in_range(shown)) shown = naive;', 'if (0) shown = naive;'),
 ('alinha-padrao-emerald', 'src/rtc.c', 'rom16(g, o + 16) == 0x3298', 'rom16(g, o + 16) == 0x3299'),
 ('alinha-sem-deslocamento', 'src/rtc.c', 'int64_t shown = naive + game_offset(g);', 'int64_t shown = naive;'),
 ('sio-sd', 'src/serial.c', '    if (peer_multi(g)) v |= 8;\n', ''),
 ('sio-si', 'src/serial.c', '    if (child) v |= 4;\n', ''),
 ('sio-filho-leitura', 'src/serial.c', '    } else g->io[SIOCNT] &= 0x7F; /* filho: o bit 7 é só de leitura */', '    }'),
 ('sio-sem-filho', 'src/serial.c', 'finish_multi(g, g->sio_parent_send, p.multi ? p.send : 0xFFFF);', 'finish_multi(g, g->sio_parent_send, p.send);'),
 ('sio-interrupcao', 'src/serial.c', '  if (rd16(g, SIOCNT) & 0x4000) gba_raise_irq(g, IRQ_SERIAL);\n}', '}'),
 ('sio-relogio-externo', 'src/serial.c', '  if (multi_mode(g) || (cnt & 1)) {', '  if (1) {'),
]
