"""pair_ds.py NOME ROM SAVE|- QUADROS PASSO INI [--ours EXE] [--mdump EXE] [--work PASTA] [--mash] [--roteiro ARQ | --raw ARQ] [--win W] [--clock AAAA-MM-DDTHH:MM]

Roda o NOSSO motor (sem janela; capturas a cada PASSO quadros a partir de INI) e depois o melonDS (ds/mdump_mel.cpp) com as mesmas entradas e o mesmo relógio.
Para cada captura nossa o melonDS compara com TODOS os quadros dele numa janela de +-W (padrão 150): imprime a melhor diferença (pixels com algum canal acima de 24)
e grava o melhor quadro dele em WORK/NOME/m/best_<quadro>_<melon>.ppm. Diferença alta mesmo no melhor alinhamento = a imagem é diferente de verdade, não é só a fase da animação.
Sempre passe --clock (o melonDS começa à meia-noite de 2000; os jogos da geração 5 mudam a cor e a estação pela hora e pelo mês) e use cópia do save.

--roteiro ARQ: uma entrada por linha, `QUADRO botão [duração]` ou `QUADRO touch X Y [duração]`; --raw ARQ: argumentos `--press F:b:d --touch F:x:y:d` já prontos (os de cenas/roteiros/);
--mash: Start e A em ritmo fixo mais um toque no centro da tela de baixo (o roteiro de jogo novo de mash_ds.py).
Variáveis: OURS (executável do jogo), MDUMP (executor do melonDS), WORK (pasta de trabalho), PATH_EXTRA (pastas com as DLLs: SDL2 e MinGW).
No máximo 120 capturas por execução."""
import sys, os, subprocess, re, shutil

a = sys.argv[1:]
if len(a) < 6: sys.exit(__doc__)
name, rom, sav, frames, step, ini = a[0], a[1], a[2], int(a[3]), int(a[4]), int(a[5])
ours = os.environ.get("OURS", ""); mdump = os.environ.get("MDUMP", ""); work = os.environ.get("WORK", "build/pair_ds")
presses = []; win = 150; clock = None
i = 6
while i < len(a):
    if a[i] == "--ours": ours = a[i + 1]; i += 2
    elif a[i] == "--mdump": mdump = a[i + 1]; i += 2
    elif a[i] == "--work": work = a[i + 1]; i += 2
    elif a[i] == "--win": win = int(a[i + 1]); i += 2
    elif a[i] == "--clock": clock = a[i + 1]; i += 2
    elif a[i] == "--mash":
        for f in range(200, frames - 100, 45): presses += ["--press", f"{f}:{'start' if (f // 45) % 3 == 0 else 'a'}:4"]
        for f in range(230, frames - 100, 110): presses += ["--touch", f"{f}:130:153:6"]
        i += 1
    elif a[i] == "--raw": presses += open(a[i + 1]).read().split(); i += 2
    elif a[i] == "--roteiro":
        for l in open(a[i + 1]):
            t = l.split()
            if not t or t[0].startswith("#"): continue
            if t[1] == "touch": presses += ["--touch", ":".join([t[0]] + t[2:])]
            else: presses += ["--press", ":".join(t)]
        i += 2
    else: sys.exit("argumento desconhecido: " + a[i])
if not ours or not mdump: sys.exit("informe OURS e MDUMP (ou --ours e --mdump)")
work = os.path.abspath(work).replace("\\", "/")
out = f"{work}/{name}"
for d in ("o", "m"):
    shutil.rmtree(f"{out}/{d}", ignore_errors=True); os.makedirs(f"{out}/{d}")
if sav != "-":
    shutil.copy(sav, f"{out}/o/run.sav"); shutil.copy(sav, f"{out}/m/run.sav")
shots = list(range(ini, frames - win, step))
if len(shots) > 120: sys.exit("capturas demais (%d): aumente PASSO" % len(shots))
env = dict(os.environ); env["SDL_VIDEODRIVER"] = "dummy"
if os.environ.get("PATH_EXTRA"): env["PATH"] = os.environ["PATH_EXTRA"] + os.pathsep + env["PATH"]
co = [ours, rom, "--headless", "--frames", str(frames), "--config", f"{out}/o/run.cfg", "--save", f"{out}/o/run.sav"] + presses
if clock: co += ["--clock", clock]
for f in shots: co += ["--shot", f"{f}:{out}/o/c.{f}.ppm"]
cm = [mdump, rom] + (["--clock", clock] if clock else []) + ["--save", f"{out}/m/run.sav", "--frames", str(frames), "--win", str(win), "--dump", f"{out}/m"] + presses
for f in shots: cm += ["--cmp", f"{f}:{out}/o/c.{f}.ppm"]
po = subprocess.Popen(co, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=f"{out}/o")
oo = po.communicate()[0].decode(errors="replace")
print("nosso:", oo.strip().splitlines()[-1] if oo.strip() else "?")
pm = subprocess.Popen(cm, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, cwd=f"{out}/m")
mm = pm.communicate()[0].decode(errors="replace")
open(f"{out}/table.txt", "w").write(mm)
rows = re.findall(r"quadro\s+(\d+): melhor melon@\s*(\d+)\s+([\d.]+)%\s+mesmo-quadro\s+([\d.]+)%", mm)
bad = [r for r in rows if float(r[2]) > 0.5]
print("capturas %d, com melhor diferença > 0,5%%: %d" % (len(rows), len(bad)))
for r in bad: print("  quadro %s  melon@%s  melhor %s%%" % (r[0], r[1], r[2]))
