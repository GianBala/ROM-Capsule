"""Velocidade do par White x White 2 conectado nos primeiros quadros (sem piloto de imagem): uso vel.py TAG  (DBG_EXE_DIR opcional escolhe o executável)"""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); import dspaths; S = dspaths.WORK; sys.path.insert(0, D)
import g5t_live
from lv import Live
tag = sys.argv[1]; pasta = f"{S}/live/vel_{tag}"; subprocess.run(["rm", "-rf", pasta]); os.makedirs(pasta, exist_ok=True)
g5t_live.sobe(pasta, "White", "White2")
L = Live(pasta); r = []
for i in range(6):
    t = time.time(); L.run(1000); r.append(round(1000 / 59.8261 / (time.time() - t), 2))
print("VEL", tag, os.environ.get("DBG_EXE_DIR", "producao"), r, flush=True)
try: L.quit()
except BaseException: pass
