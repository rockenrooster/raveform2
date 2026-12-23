#!/usr/bin/env python3
"""The one-shots one by one: how loud, how bright, how rough, how sudden.
    raveform2_headless shots each build/ears/shots ; python -I -B tools/shots.py build/ears/shots src/audio/shots.h
Columns: loudest 50 ms (dB), centroid (Hz), share of the energy at 2.5-6 kHz and above 6 kHz (dB), roughness of its partials, length to -30 dB (ms)."""
import os, re, sys
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from pleasant import load, SR

def rough(m):
    n = 4096; w = np.hanning(n); f = np.arange(n // 2 + 1) * SR / n
    i = int(np.argmax(np.convolve(m ** 2, np.ones(1024), 'same'))); a = m[max(0, i - 1024): max(0, i - 1024) + n]
    s = np.abs(np.fft.rfft(np.pad(a, (0, n - len(a))) * w)); k = np.where((s[1:-1] > s[:-2]) & (s[1:-1] >= s[2:]) & (s[1:-1] > 0.03 * s.max()))[0] + 1
    k = k[(f[k] > 180) & (f[k] < 7000)]
    if len(k) < 2: return 0.0
    k = k[np.argsort(s[k])[::-1][:30]]; a = s[k] / s[k].max(); q = f[k]
    A, B = np.meshgrid(a, a); F, G = np.meshgrid(q, q); lo, hi = np.minimum(F, G), np.maximum(F, G); mn, mx = np.minimum(A, B), np.maximum(A, B)
    z = 0.24 / (0.0207 * lo + 18.96) * (hi - lo)
    r = (mn * mx) ** 0.1 * 0.5 * (2 * mn / (mn + mx)) ** 3.11 * (np.exp(-3.5 * z) - np.exp(-5.75 * z))
    return float(np.triu(r, 1).sum() / len(k))

src = open(sys.argv[2], encoding='utf-8').read()
body = re.search(r'enum\s+(?:Shot\s*)?[^{;]*\{([^}]*Impact[^}]*)\}', src).group(1)
names = [re.split(r'\s*=', x.strip())[0] for x in re.sub(r'//[^\n]*', '', body).split(',') if x.strip()]
print('                      dB   bright  2.5-6k   >6k   rough   ms')
for i, name in enumerate(names):
    p = os.path.join(sys.argv[1], f'shot{i:02d}.wav')
    if not os.path.exists(p): continue
    x = load(p); m = x.mean(axis=1); e = np.convolve((x ** 2).mean(axis=1), np.ones(2400) / 2400, 'valid'); pk = 10 * np.log10(e.max() + 1e-12)
    s = (np.abs(np.fft.rfft(x, axis=0)) ** 2).sum(axis=1); f = np.arange(len(s)) * SR / len(x); t = s.sum() + 1e-12
    b = lambda lo, hi: 10 * np.log10(s[(f >= lo) & (f < hi)].sum() / t + 1e-6)
    long = np.where(10 * np.log10(np.convolve((x ** 2).mean(axis=1), np.ones(480) / 480, 'same') + 1e-12) > pk - 30)[0]
    print(f'{i:2d} {name:14s} {pk:6.1f} {float((s * f).sum() / t):7.0f} {b(2500, 6000):7.1f} {b(6000, 24000):6.1f} {rough(m):7.3f} {1000 * (long[-1] if len(long) else 0) / SR:6.0f}')
