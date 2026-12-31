import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); import dspaths; S = dspaths.WORK; sys.path.insert(0, D)
import g4trade
from lv import Live
import ds_paths
import dspaths; R = dspaths.REPO

def comparar(orig, depois):
    out = subprocess.run([sys.executable, f"{R}/docs/analise-referencias-2026-10-18/cenas/save45.py", "compare", orig, depois], capture_output=True, text=True, errors="replace").stdout
    return [l.strip() for l in out.splitlines() if "SAIU" in l or "ENTROU" in l]

def rodar(ga, gb, tag):
    pasta = f"{S}/live/t4_{tag}"
    subprocess.run(["rm", "-rf", pasta])   # sem sobras (out.txt antigo enganava a espera)
    srv = subprocess.Popen([sys.executable, f"{D}/live.py", "serve", pasta, ga, gb], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    t0 = time.time()
    while not (os.path.exists(f"{pasta}/ra/out.txt") and os.path.exists(f"{pasta}/rb/out.txt")):
        time.sleep(0.5)
        if time.time() - t0 > 60: srv.kill(); return None
    os.makedirs(f"{S}/res", exist_ok=True)
    try: g4trade.par(pasta, ga, gb, f"{S}/res/t4_{tag}")
    except BaseException as e: print("ERRO", repr(e)[:300])
    try: Live(pasta).quit()
    except BaseException: pass
    time.sleep(3)
    return pasta

if __name__ == "__main__":
    for par in sys.argv[1:]:
        ga, gb = par.split("-"); tag = f"{ga}_{gb}"; t0 = time.time()
        pasta = rodar(ga, gb, tag)
        if pasta is None: print(f"TROCA4 {ga} x {gb}: sessão não subiu", flush=True); continue
        sa = comparar(os.environ.get("SAV_A") or ds_paths.orig_sav(ga), f"{pasta}/a.sav"); sb = comparar(os.environ.get("SAV_B") or ds_paths.orig_sav(gb), f"{pasta}/b-perfil2.sav")
        print(f"TROCA4 {ga} (inicia) x {gb} (responde): A={sa} B={sb} ({time.time()-t0:.0f}s)", flush=True)
