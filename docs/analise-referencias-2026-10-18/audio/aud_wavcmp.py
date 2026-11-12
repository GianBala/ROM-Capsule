import sys, wave, os
import numpy as np
# aud_wavcmp.py PASTA_WAV [Jogo ...]: compara o WAV nosso (PASTA/Jogo.wav) com o da referência (PASTA/referencia/Jogo_referencia.wav), os dois s16 estéreo a 44.100 Hz
# (o que o audio_metrics.py grava). Imprime, por jogo: razão de RMS, correlação do envelope (RMS por 50 ms, melhor deslocamento de -2 a +2 s)
# e correlação do espectro em 24 bandas de 80 Hz a 8 kHz, em janelas de 0,5 s (média e mínima). Só mede: não substitui ouvir.
def ler(p):
    with wave.open(p, "rb") as w:
        assert w.getsampwidth() == 2 and w.getnchannels() == 2, p
        return np.frombuffer(w.readframes(w.getnframes()), dtype="<i2").astype(float).reshape(-1, 2).mean(axis=1), w.getframerate()
def env(x, r, w=0.05):
    n = int(r * w); k = len(x) // n
    return np.sqrt((x[:k * n].reshape(k, n) ** 2).mean(axis=1))
def spec(x, r, i):
    seg = x[int(i * 0.5 * r):int((i + 1) * 0.5 * r)]
    if len(seg) < 0.5 * r - 1: return None
    f = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))); fr = np.fft.rfftfreq(len(seg), 1 / r)
    bands = np.logspace(np.log10(80), np.log10(8000), 25)
    return np.log10(np.array([f[(fr >= lo) & (fr < hi)].sum() for lo, hi in zip(bands[:-1], bands[1:])]) + 1)
d = sys.argv[1]; jogos = sys.argv[2:] or sorted(f[:-4] for f in os.listdir(d) if f.endswith(".wav"))
print("jogo | razão RMS | envelope (desl.) | espectro média / mínima")
for j in jogos:
    pa, pb = f"{d}/{j}.wav", f"{d}/referencia/{j}_referencia.wav"
    if not (os.path.exists(pa) and os.path.exists(pb)): print(j, "| sem par"); continue
    a, ra = ler(pa); b, rb = ler(pb); ea, eb = env(a, ra), env(b, rb); n = min(len(ea), len(eb)); ea, eb = ea[:n], eb[:n]
    best = (-2.0, 0)
    for sh in range(-40, 41):
        x = ea[max(0, sh):n + min(0, sh)]; y = eb[max(0, -sh):n + min(0, -sh)]
        if len(x) > 20 and x.std() > 0 and y.std() > 0: best = max(best, (np.corrcoef(x, y)[0, 1], sh))
    cs = []
    for i in range(int(min(len(a) / ra, len(b) / rb) / 0.5) - 2):
        sa, sb = spec(a, ra, i), spec(b, rb, i)
        if sa is None or sb is None or sa.std() == 0 or sb.std() == 0: continue
        cs.append(np.corrcoef(sa, sb)[0, 1])
    print(f"{j} | {ea.mean() / max(eb.mean(), 1e-9):.2f} | {best[0]:.3f} ({best[1] * 50:+d} ms) | {np.mean(cs):.3f} / {np.min(cs):.3f}" if cs else f"{j} | {ea.mean() / max(eb.mean(), 1e-9):.2f} | {best[0]:.3f} | sem janelas")
