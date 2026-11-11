import sys, numpy as np, wave
# audio_metrics.py NOSSO.raw WAV_SAIDA: pico, corte, DC, maior salto entre amostras (estalo), RMS e fração de silêncio; grava o WAV (s16 estéreo, 44100 Hz)
x = np.fromfile(sys.argv[1], dtype="<i2").reshape(-1, 2).astype(np.int32)
w = wave.open(sys.argv[2], "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes(x.astype("<i2").tobytes()); w.close()
n = len(x); L = x[:, 0]; R = x[:, 1]
peak = int(np.abs(x).max()); clip = int((np.abs(x) >= 32767).sum()); dc = x.mean(axis=0)
jump = int(max(np.abs(np.diff(L)).max(), np.abs(np.diff(R)).max()))
win = 2205; k = n // win; rms = np.sqrt((x[:k * win].astype(float) ** 2).reshape(k, win, 2).mean(axis=(1, 2)))
sil = float((rms < 1).mean()); allrms = float(np.sqrt((x.astype(float) ** 2).mean()))
print(f"{n/44100:5.1f}s pico {peak:5d} corte {clip} DC L{dc[0]:+6.1f} R{dc[1]:+6.1f} maior-salto {jump:5d} RMS {allrms:6.0f} silêncio {100*sil:4.0f}%")
