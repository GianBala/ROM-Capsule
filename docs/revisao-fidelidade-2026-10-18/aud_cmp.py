import sys, numpy as np
# aud_cmp.py NOSSO.raw(44100) REF.raw(taxa) TAXA_REF FPS : compara envelope (RMS por 50 ms) e espectro (janelas de 0,5 s)
a = np.fromfile(sys.argv[1], dtype="<i2").astype(float).reshape(-1, 2).mean(axis=1); b = np.fromfile(sys.argv[2], dtype="<i2").astype(float).reshape(-1, 2).mean(axis=1)
ra, rb = 44100, int(sys.argv[3])
def env(x, r, w=0.05):
    n = int(r * w); k = len(x) // n; return np.sqrt((x[:k*n].reshape(k, n) ** 2).mean(axis=1))
ea, eb = env(a, ra), env(b, rb); n = min(len(ea), len(eb)); ea, eb = ea[:n], eb[:n]
print(f"duração: nosso {len(a)/ra:.1f}s, ref {len(b)/rb:.1f}s; RMS médio: nosso {ea.mean():.0f}, ref {eb.mean():.0f} (razão {ea.mean()/max(eb.mean(),1):.2f})")
best = (-2, 0)
for sh in range(-40, 41):
    x = ea[max(0, sh):n + min(0, sh)]; y = eb[max(0, -sh):n + min(0, -sh)]
    if len(x) > 20 and x.std() > 0 and y.std() > 0: best = max(best, (np.corrcoef(x, y)[0, 1], sh))
print(f"correlação dos envelopes: {best[0]:.3f} (deslocamento {best[1]*50} ms)")
sh = best[1]; ra_s = int(ra * 0.5); rb_s = int(rb * 0.5)
def spec(x, r, i):
    seg = x[int(i * 0.5 * r):int((i + 1) * 0.5 * r)]
    if len(seg) < 0.5 * r - 1: return None
    f = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))); fr = np.fft.rfftfreq(len(seg), 1 / r)
    bands = np.logspace(np.log10(80), np.log10(8000), 25); out = []
    for lo, hi in zip(bands[:-1], bands[1:]): out.append(f[(fr >= lo) & (fr < hi)].sum())
    return np.log10(np.array(out) + 1)
cs = []
for i in range(int(min(len(a) / ra, len(b) / rb) / 0.5) - 2):
    sa = spec(a, ra, i); sb = spec(b, rb, i + sh * 0)
    if sa is None or sb is None or sa.std() == 0 or sb.std() == 0: continue
    cs.append(np.corrcoef(sa, sb)[0, 1])
print(f"correlação do espectro em bandas (janelas de 0,5 s): média {np.mean(cs):.3f}, mínima {np.min(cs):.3f} ({len(cs)} janelas)")
