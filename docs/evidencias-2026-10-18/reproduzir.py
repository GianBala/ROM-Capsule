#!/usr/bin/env python3
"""Executores de diagnóstico da revisão; não constituem uma suíte de aprovação.
Compilam o código atual e mostram falhas/resultados, inclusive erros e timeouts
intencionais. Arquivos sintéticos, saves e binários ficam em pasta temporária.
Uso: python3 docs/evidencias-2026-10-18/reproduzir.py
"""
from pathlib import Path
import os
import struct
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
ENV = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")


def run(label, command, timeout=5):
    print(f"\n== {label}", flush=True)
    try:
        r = subprocess.run(command, cwd=ROOT, env=ENV, capture_output=True,
                           text=True, timeout=timeout)
        print(f"exit={r.returncode}\n{r.stdout}{r.stderr}", flush=True)
    except subprocess.TimeoutExpired:
        print(f"TIMEOUT ({timeout}s)", flush=True)


with tempfile.TemporaryDirectory(prefix="pokemon-code-review-") as directory:
    work = Path(directory)

    def build(name, system, source, full=True, asan=False, extra=()):
        files = [str(HERE / source)]
        if full:
            files += [str(p) for p in sorted((ROOT / 'systems' / system / 'src').glob('*.c'))
                      if p.name not in ('main.c', 'layout.c')]
            files += [str(ROOT / 'common/src/clock.c')]
            if system != 'nds':
                files += [str(ROOT / 'common/src/link.c')]
        out = work / name
        command = ['cc', '-O1', '-g', '-std=gnu11',
                   '-fsanitize=' + ('address,undefined' if asan else 'undefined'),
                   '-fno-sanitize-recover=all', '-ffunction-sections', '-fdata-sections',
                   '-Wl,--gc-sections', '-I' + str(ROOT),
                   '-I' + str(ROOT / 'common/src'),
                   '-I' + str(ROOT / 'systems' / system / 'src'),
                   *files, *extra, '-lm', '-o', str(out)]
        subprocess.run(command, cwd=ROOT, check=True)
        return str(out)

    gba = build('gba', 'gba', 'repro_gba.c')
    for case in ['branch', 'div', 'softreset', 'unpack', 'huffman', 'wave', 'soundreset']:
        run('GBA ' + case, [gba, case], timeout=2)
    for system in ['gb', 'gbc']:
        exe = build(system, system, 'repro_gb.c')
        run(system + ': STAT, EI e DIV', [exe])
    exe = build('rtc-gba', 'gba', 'repro_rtc_gba.c', full=False, asan=True)
    run('GBA ponteiro de RTC', [exe])
    exe = build('rtc-gbc', 'gbc', 'repro_rtc_gbc.c', full=False,
                extra=[str(ROOT / 'systems/gbc/src/rtc.c'), str(ROOT / 'common/src/clock.c')])
    run('GBC timestamp de RTC', [exe])
    exe = build('cpu-nds', 'nds', 'repro_nds_cpu.c', full=False)
    run('NDS SMLALxy', [exe])
    exe = build('alloc', 'gba', 'repro_alloc.c', extra=['-Wl,--wrap=calloc'])
    run('GBA falha de alocação injetada', [exe])

    nds = build('nds', 'nds', 'repro_nds.c')
    run('NDS escrita parcial nos timers', [nds, 'timers'])
    rom = bytearray(0x4000)
    for offset, value in {0x20: 0x200, 0x24: 0x02000000, 0x28: 0x02000000,
                          0x2c: 4, 0x30: 0x5000, 0x34: 0x03800000,
                          0x38: 0x03800000, 0x3c: 4}.items():
        struct.pack_into('<I', rom, offset, value)
    rom_path = work / 'arm7.nds'
    rom_path.write_bytes(rom)
    run('NDS ARM7 fora do arquivo', [nds, 'load', str(rom_path)])
    struct.pack_into('<I', rom, 0x3c, 0xffffffff)
    rom_path.write_bytes(rom)
    run('NDS tamanho ARM7 extremo', [nds, 'load', str(rom_path)], timeout=2)
    save = work / 'backup.sav'
    save.write_bytes(b'NEW INVALID SAVE')
    for i in range(100):
        Path(str(save) + '.invalido' + (str(i) if i else '')).write_bytes(b'OLD BACKUP')
    run('NDS todos os nomes de backup ocupados', [nds, 'backup', str(save)])
    print('backup .invalido99, antes=OLD BACKUP, depois=',
          Path(str(save) + '.invalido99').read_bytes(), flush=True)

    exe = build('save-gb', 'gb', 'repro_save_gb.c')
    rom = bytearray(32768)
    rom[0x147], rom[0x149] = 0x13, 2
    rom_path = work / 'save.gb'
    rom_path.write_bytes(rom)
    save = work / 'oversize.sav'
    save.write_bytes(b'X' * 9000)
    run('GB save incompatível sobrescrito', [exe, str(rom_path), str(save)])
    print('save: antes=9000 bytes, depois=', save.stat().st_size,
          'backups=', list(work.glob('oversize.sav.invalido*')), flush=True)
