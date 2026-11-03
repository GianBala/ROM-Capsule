#!/usr/bin/env python3
"""Teste de ponta a ponta do toque: abre o jogo numa janela de verdade (Xephyr), injeta o mouse com XTest e confere o que o jogo registrou.

Uso: tests/e2e_touch.py BINARIO ROM.nds [TITULO_DA_JANELA]
Precisa de: Xephyr, xwininfo (x11-utils) e python-xlib (pip install python-xlib). Sem janela de verdade na sua sessão: o Xephyr abre uma só para o teste."""
import os, re, shutil, subprocess, sys, tempfile, time
from Xlib import X, display
from Xlib.ext import xtest

binary, rom = sys.argv[1], sys.argv[2]
title = sys.argv[3] if len(sys.argv) > 3 else "Pokémon Diamond"
for tool in ("Xephyr", "xwininfo"):
    if not shutil.which(tool):
        sys.exit(f"falta {tool} no PATH")

work = tempfile.mkdtemp(prefix="e2e_touch_")
num = next(n for n in range(60, 200) if not os.path.exists(f"/tmp/.X11-unix/X{n}"))
disp = f":{num}"
xserver = subprocess.Popen(["Xephyr", disp, "-screen", "1280x900", "-ac", "-noreset"], stderr=subprocess.DEVNULL)
procs = [xserver]
try:
    d = None
    for _ in range(40):
        try:
            d = display.Display(disp)
            break
        except Exception:
            time.sleep(0.25)
    if d is None:
        sys.exit("o Xephyr não subiu")
    log_path = os.path.join(work, "touch.log")
    with open(os.path.join(work, "e2e.cfg"), "w") as cfg:
        cfg.write("scale=integer\nfilter=sharp\n")  # o cálculo abaixo supõe escala inteira (o padrão do jogo agora é preencher, que dá o mesmo em 2x exato)
    with open(log_path, "w") as log:
        game = subprocess.Popen([binary, rom, "--save", os.path.join(work, "e2e.sav"), "--scale", "2", "--log-touch",
                                 "--config", os.path.join(work, "e2e.cfg")], stderr=log, env=dict(os.environ, DISPLAY=disp, SDL_VIDEODRIVER="x11"))
        procs.append(game)

        def win_geom():
            out = subprocess.run(["xwininfo", "-display", disp, "-name", title], capture_output=True, text=True).stdout
            if not out:
                return None
            g = {k: int(re.search(k + r":\s+(-?\d+)", out).group(1)) for k in ("Absolute upper-left X", "Absolute upper-left Y", "Width", "Height")}
            return g["Absolute upper-left X"], g["Absolute upper-left Y"], g["Width"], g["Height"]

        geom = None
        for _ in range(60):
            geom = win_geom()
            if geom:
                break
            time.sleep(0.25)
        if not geom:
            sys.exit(f"a janela '{title}' não apareceu")
        time.sleep(2.0)
        x0, y0, w, h = win_geom()
        print("janela:", (x0, y0, w, h))

        def move(x, y):
            xtest.fake_input(d, X.MotionNotify, x=x, y=y); d.sync(); time.sleep(0.15)

        def button(n, down):
            xtest.fake_input(d, X.ButtonPress if down else X.ButtonRelease, n); d.sync(); time.sleep(0.15)

        # a janela pode ter qualquer tamanho: calcula onde fica a tela de baixo como o jogo (escala inteira, centralizada)
        sc = min(w // 256, h // 384) or 1
        sw, sh = 256 * sc, 192 * sc
        ox, oy = (w - sw) // 2, (h - 2 * sh) // 2
        bx, by = x0 + ox, y0 + oy + sh                    # canto superior esquerdo da tela de toque
        print("tela de toque:", bx, by, sw, sh)
        move(x0 + ox + sw // 2, y0 + oy + sh // 2); button(1, True); button(1, False)   # clique na tela de cima: nada
        move(bx + sw // 2, by + sh // 2); button(1, True)                                 # meio da tela de baixo
        move(bx + sw * 3 // 4, by + sh * 3 // 4)                                          # arrasta
        move(x0 + w + 200, y0 + h + 200)                                                  # arrasta para fora da janela: fica preso na borda
        button(1, False)
        move(bx + sw // 2, by + sh // 2); button(3, True); button(3, False)               # botão direito: nada
        time.sleep(0.5)
        game.terminate(); game.wait()
    lines = [l.strip() for l in open(log_path) if l.startswith("touch")]
    print("\n".join(lines))
    downs = [l for l in lines if "down" in l]
    ok = (lines[:1] == ["touch down 128 96"]
          and any(re.fullmatch(r"touch down 19[12] 14[34]", l) for l in lines)
          and "touch down 255 191" in lines and lines[-1] == "touch up 255 191" and len(downs) == 3)
    print("OK" if ok else "FALHOU")
    sys.exit(0 if ok else 1)
finally:
    for p in procs[::-1]:
        if p.poll() is None:
            p.terminate()
    shutil.rmtree(work, ignore_errors=True)
