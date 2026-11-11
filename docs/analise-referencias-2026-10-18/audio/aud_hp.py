import sys, glob, os, re, numpy as np
# aud_hp.py: razão de RMS e correlação do espectro com o MESMO passa-altas de 28 Hz nos dois lados, por banda (graves/médios/agudos)
def load(p): return np.fromfile(p, dtype="<i2").astype(float).reshape(-1, 2).mean(axis=1)
def hp(x, fs, fc=28.0):  # passa-altas de 1ª ordem (28 Hz) no domínio da frequência
    F = np.fft.rfft(x); fr = np.fft.rfftfreq(len(x), 1 / fs); H = (1j * fr / fc) / (1 + 1j * fr / fc)
    return np.fft.irfft(F * H, n=len(x))
def bandrms(x, fs, lo, hi):
    f = np.fft.rfft(x * np.hanning(len(x))); fr = np.fft.rfftfreq(len(x), 1 / fs); m = (fr >= lo) & (fr < hi)
    return np.sqrt((np.abs(f[m]) ** 2).sum()) / len(x)
rates = {"Red":131072,"Blue":131072,"Yellow":131072,"Gold":131072,"Silver":131072,"Crystal":131072,"Ruby":65536,"Sapphire":65536,"Emerald":65536,"FireRed":65536,"LeafGreen":65536}  # taxa de saída do mGBA (Game Boy e GBA); o melonDS, 48000 Hz
d = sys.argv[1]
for g in sys.argv[2:]:
    rate = rates.get(g, 48000)
    try: o = load(f"{d}/o_{g}.raw"); r = load(f"{d}/r_{g}.raw")
    except Exception as e: print(g, "sem dados", e); continue
    try:
        e = open(f"{d}/r_{g}.err", errors="replace").read(); m = re.search(r"AUDIO_RATE=(\d+)", e); rate = int(m.group(1)) if m else rate
    except Exception: pass
    n = int(min(len(o) / 44100, len(r) / rate) * 1) ; 
    o = hp(o, 44100); r = hp(r, rate)
    t = min(len(o) / 44100, len(r) / rate); o = o[:int(t * 44100)]; r = r[:int(t * rate)]
    ro = np.sqrt((o ** 2).mean()); rr = np.sqrt((r ** 2).mean())
    bands = [(28, 250), (250, 2000), (2000, 8000), (8000, 20000)]
    br = [bandrms(o, 44100, lo, hi) / max(bandrms(r, rate, lo, hi), 1e-9) for lo, hi in bands]
    print(f"{g:10} razão de RMS (com HP 28 Hz nos dois): {ro/rr:5.3f}   por banda 28-250 / 250-2k / 2k-8k / 8k-20k: " + " / ".join(f"{b:5.2f}" for b in br))
