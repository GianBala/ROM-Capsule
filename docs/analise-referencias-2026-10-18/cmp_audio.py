#!/usr/bin/env python3
"""cmp_audio.py PASTA SEMENTE0 N TAXA_NOSSA TAXA_REF: compara o som (s16 estéreo) de o_<s>.raw (nosso) com m_<s>.raw (referência).
Imprime a razão de RMS (nosso / referência; 1,000 = mesmo nível) e a correlação do espectro em 19 bandas de 100 Hz a 10 kHz.
A referência passa pelo mesmo passa-altas de 28 Hz do nosso motor: o mGBA entrega o nível médio bruto do conversor, e sem isso a razão sai errada
(um sinal com envelope teria o nível médio contado como energia). O quinto inicial de cada gravação é descartado."""
import sys
import numpy as np

def hp(x, rate, fc=28.0):
    c = 1 - 2 * np.pi * fc / rate
    y = np.empty_like(x); py = np.zeros(x.shape[1]); px = np.zeros(x.shape[1])
    for i in range(len(x)):
        py = x[i] - px + c * py; px = x[i]; y[i] = py
    return y

def spec(x, rate):
    m = x.mean(axis=1); f = np.abs(np.fft.rfft(m * np.hanning(len(m)))); fr = np.fft.rfftfreq(len(m), 1 / rate)
    bands = np.logspace(2, 4, 20)
    return np.log10(np.array([f[(fr >= lo) & (fr < hi)].sum() for lo, hi in zip(bands[:-1], bands[1:])]) + 1)

def load(path):
    return np.fromfile(path, dtype="<i2").astype(float).reshape(-1, 2)

def pair(ours, ref, ro, rr):
    a, b = load(ours), load(ref)
    a = a[len(a) // 5:]; b = b[len(b) // 5:]
    a = a - a.mean(axis=0); b = hp(b, rr)
    ra, rb = np.sqrt((a ** 2).mean(axis=0)).sum(), np.sqrt((b ** 2).mean(axis=0)).sum()
    sa, sb = spec(a, ro), spec(b, rr)
    cor = np.corrcoef(sa, sb)[0, 1] if sa.std() > 0 and sb.std() > 0 else 1.0
    return (ra + 1e-9) / (rb + 1e-9), cor, fdom(a, ro), fdom(b, rr)

def fdom(x, rate):  # frequência dominante do lado esquerdo (vale para um tom único; num sinal com vários tons o espectro em bandas é o que importa)
    m = x[:, 0] - x[:, 0].mean()
    return np.fft.rfftfreq(len(m), 1 / rate)[np.abs(np.fft.rfft(m * np.hanning(len(m)))).argmax()]

if __name__ == "__main__":
    d, s0, n, ro, rr = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
    r = [pair(f"{d}/o_{s}.raw", f"{d}/m_{s}.raw", ro, rr) for s in range(s0, s0 + n)]
    rat = np.array([x[0] for x in r]); cor = np.array([x[1] for x in r])
    print(f"razão RMS nosso/ref: mediana {np.median(rat):.3f}, mín {rat.min():.3f}, máx {rat.max():.3f}; espectro: média {cor.mean():.3f}, mín {cor.min():.3f}; freq. dominante da 1ª semente: nosso {r[0][2]:.0f} Hz, ref {r[0][3]:.0f} Hz")
