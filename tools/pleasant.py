#!/usr/bin/env python3
"""How a piece of music compares with the ten tracks of the first RAVEFORM, which its owner approved by ear.

    python -I -B tools/pleasant.py a.wav b.wav ...

One line a file: loudness (LUFS), peak and crest (dB), the share of the energy below 250 Hz, 250-2500, 2500-6000, 6000-16000 Hz and above
(dB of the whole), roughness (partials closer than a critical band beating against each other; the approved ones: see REF), and what lies
outside the approved range.
"""
import math, sys, wave
import numpy as np

SR = 48000
# The approved ten, measured with this script (lowest, highest): build/ears was made from the first game's previews.
REF = {'low': (-3.4, -1.4), 'mid': (-6.2, -3.0), 'himid': (-16.5, -11.5), 'high': (-21.5, -16.0), 'rough': (0.0, 0.30)}

def load(p):
    w = wave.open(p, 'rb'); n = w.getnframes(); c = w.getnchannels(); assert w.getsampwidth() == 2, p
    x = np.frombuffer(w.readframes(n), '<i2').astype(np.float64).reshape(-1, c) / 32768
    if c == 1: x = np.repeat(x, 2, axis=1)
    if w.getframerate() != SR:
        t = np.arange(int(len(x) * SR / w.getframerate())) * w.getframerate() / SR
        x = np.stack([np.interp(t, np.arange(len(x)), x[:, k]) for k in (0, 1)], axis=1)
    return x

def biquad(x, b, a):
    from numpy.fft import rfft, irfft  # (as a frequency response: fast, and long enough files make the edges harmless)
    n = len(x); f = np.exp(-2j * np.pi * np.arange(n // 2 + 1) / n)
    h = (b[0] + b[1] * f + b[2] * f * f) / (1 + a[0] * f + a[1] * f * f)
    return irfft(rfft(x, axis=0) * h[:, None], n, axis=0)

def lufs(x):
    y = biquad(x, (1.53512485958697, -2.69169618940638, 1.19839281085285), (-1.69065929318241, 0.73248077421585))
    y = biquad(y, (1.0, -2.0, 1.0), (-1.99004745483398, 0.99007225036621))
    w, h = int(0.4 * SR), int(0.1 * SR)
    p = np.array([(y[i:i + w] ** 2).mean(axis=0).sum() for i in range(0, len(y) - w, h)])
    l = -0.691 + 10 * np.log10(p + 1e-12)
    p = p[l > -70]; g = -0.691 + 10 * math.log10(p.mean() + 1e-12) - 10
    return -0.691 + 10 * math.log10(p[-0.691 + 10 * np.log10(p) > g].mean() + 1e-12)

def rough(x):
    """Vassilakis' roughness of the strongest partials, frame by frame, against the frame's own strength."""
    m = x.mean(axis=1); n = 8192; w = np.hanning(n); f = np.arange(n // 2 + 1) * SR / n; out = []
    for i in range(0, len(m) - n, n):
        s = np.abs(np.fft.rfft(m[i:i + n] * w)); s = s[: int(7000 * n / SR)]
        k = np.where((s[1:-1] > s[:-2]) & (s[1:-1] >= s[2:]) & (s[1:-1] > 0.02 * s.max()))[0] + 1
        k = k[f[k] > 180]  # (below it a kick's and a bass's own sweep would count)
        if len(k) < 2: continue
        k = k[np.argsort(s[k])[::-1][:40]]; a = s[k] / s[k].max(); q = f[k]
        A, B = np.meshgrid(a, a); F, G = np.meshgrid(q, q); lo, hi = np.minimum(F, G), np.maximum(F, G); mn, mx = np.minimum(A, B), np.maximum(A, B)
        z = 0.24 / (0.0207 * lo + 18.96) * (hi - lo)
        r = (mn * mx) ** 0.1 * 0.5 * (2 * mn / (mn + mx)) ** 3.11 * (np.exp(-3.5 * z) - np.exp(-5.75 * z))
        out.append(np.triu(r, 1).sum() / len(k))
    return float(np.mean(out)) if out else 0.0

def measure(p):
    x = load(p); e = np.abs(np.fft.rfft(x, axis=0)) ** 2; e = e.sum(axis=1); f = np.arange(len(e)) * SR / len(x); t = e.sum()
    b = lambda lo, hi: 10 * math.log10(e[(f >= lo) & (f < hi)].sum() / t + 1e-12)
    pk = np.abs(x).max(); rms = math.sqrt((x ** 2).mean())
    return dict(lufs=lufs(x), peak=20 * math.log10(pk + 1e-9), crest=20 * math.log10(pk / (rms + 1e-9)), low=b(20, 250), mid=b(250, 2500), himid=b(2500, 6000),
                high=b(6000, 16000), top=b(16000, 24000), rough=rough(x))

if __name__ == '__main__':
    print(f"{'':26s}   LUFS   peak  crest    low    mid  himid   high    top  rough")
    for p in sys.argv[1:]:
        m = measure(p); flags = ' '.join(('+' if m[k] > hi else '-') + k for k, (lo, hi) in REF.items() if not lo <= m[k] <= hi)
        name = p.replace('\\', '/').split('/')[-1].rsplit('.', 1)[0]
        print(f"{name:26s} " + ' '.join(f'{m[k]:6.1f}' for k in ('lufs', 'peak', 'crest', 'low', 'mid', 'himid', 'high', 'top')) + f" {m['rough']:6.3f}  {flags}")
