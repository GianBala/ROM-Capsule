import sys, os, subprocess, time
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); import dspaths; S = dspaths.WORK; sys.path.insert(0, D)
from lv import Live
import rot
ENT = "w500 start a w150 a w150 a " + " ".join(["w250 a"] * 22)
A = ENT + " @8000 up:16x3 right:16x2 w100 a @8700 down:6 w14 down:6 w40 a @9100 down:6 w14 down:6 w40 a"
B = ENT + " @9000 a @9150 a @9300 a @9450 a"
def sobe(pasta, ga, gb):
    srv = subprocess.Popen([sys.executable, f"{D}/live.py", "serve", pasta, ga, gb], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    while not (os.path.exists(f"{pasta}/ra/out.txt") and os.path.exists(f"{pasta}/rb/out.txt")):
        time.sleep(0.5)
        if time.time() - t0 > 60: srv.kill(); raise SystemExit("não subiu")
    return srv
if __name__ == "__main__":
    ga, gb, tag = sys.argv[1:4]; ate = int(sys.argv[4]) if len(sys.argv) > 4 else 10000
    pasta = f"{S}/live/{tag}"
    sobe(pasta, ga, gb)
    L = Live(pasta); rot.executa(L, A, B, ate); L.shot(); print("pronto em", ate, flush=True)
