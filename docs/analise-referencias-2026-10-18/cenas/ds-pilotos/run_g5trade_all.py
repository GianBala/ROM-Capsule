"""Troca da Union Room da geração 5 em pares: roda, confere os saves (save45.py compare) e imprime uma linha por par. Uso: run_g5trade_all.py A-B [A-B ...]"""
import sys, os, time, subprocess
D = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, D); import dspaths; S = dspaths.WORK; sys.path.insert(0, D)
import g5, g5t_live, ds_paths
from lv import Live
import run_g5trade2
from run_g5trade2 import troca, comparar
from PIL import Image
for par in sys.argv[1:]:
    ga, gb = par.split("-"); tag = f"{ga}_{gb}{os.environ.get('SUF', '')}"; pasta = f"{S}/live/t5_{tag}"; t0 = time.time()
    subprocess.run(["rm", "-rf", pasta]); os.makedirs(pasta, exist_ok=True)
    g5t_live.sobe(pasta, ga, gb); ok = False; L = None
    try:
        ok, L = g5.par_troca(pasta, ga, gb)
        run_g5trade2.POS_LADO.update({"a": run_g5trade2.POS_JOGO[ga], "b": run_g5trade2.POS_JOGO[gb]})
        run_g5trade2.MESMO_JOGO = (ga == gb)
        if ok: troca(L)
        L.shot(); Image.open(f"{pasta}/view.png").save(f"{S}/res/t5_{tag}.png"); L.save()
    except BaseException as e:
        print("ERRO", repr(e)[:200], flush=True)
    try: Live(pasta).quit()
    except BaseException: pass
    time.sleep(3)
    sa = comparar(os.environ.get("SAV_A") or ds_paths.orig_sav(ga), f"{pasta}/a.sav"); sb = comparar(os.environ.get("SAV_B") or ds_paths.orig_sav(gb), f"{pasta}/b-perfil2.sav")
    print(f"TROCA5 {ga} (A) x {gb} (B): oferta={ok} A={sa} B={sb} ({time.time()-t0:.0f}s)", flush=True)
