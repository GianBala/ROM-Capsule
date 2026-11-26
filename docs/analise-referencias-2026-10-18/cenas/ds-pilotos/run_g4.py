import sys, os, time, subprocess, shutil
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); import dspaths; S = dspaths.WORK
sys.path.insert(0, D)
import g4
from lv import Live

def rodar(ga, gb, tag):
    pasta = f"{S}/live/m_{tag}"
    subprocess.run(["rm", "-rf", pasta])   # sem sobras (out.txt antigo enganava a espera)
    srv = subprocess.Popen([sys.executable, f"{D}/live.py", "serve", pasta, ga, gb], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    while not os.path.exists(f"{pasta}/ra/out.txt") or not os.path.exists(f"{pasta}/rb/out.txt"):
        time.sleep(0.5)
        if time.time() - t0 > 60: srv.kill(); return None
    os.makedirs(f"{S}/res", exist_ok=True)
    try:
        oka, okb, t = g4.par(pasta, ga, gb, f"{S}/res/{tag}")
        L = Live(pasta); info = L.info(); L.save(); L.quit()
    except BaseException as e:
        print("ERRO", repr(e)[:200]); oka = okb = None; t = -1; info = None
        try: Live(pasta).quit()
        except BaseException: pass
    time.sleep(3); srv.wait(timeout=30)
    links = []
    for x in "ab":
        try: links += [l.strip() for l in open(f"{pasta}/{x}.err", errors="replace") if l.startswith("link:")]
        except FileNotFoundError: pass
    return oka, okb, t, links

if __name__ == "__main__":
    ga, gb = sys.argv[1], sys.argv[2]; tag = sys.argv[3] if len(sys.argv) > 3 else f"{ga}_{gb}"
    r = rodar(ga, gb, tag)
    if r is None: print(ga, gb, "sessão não subiu")
    else:
        oka, okb, t, links = r; u = sorted(set(links))
        print(f"{ga} (entra) x {gb} (líder): luta A={oka} B={okb} quadros={t} link={u[:4]}")
