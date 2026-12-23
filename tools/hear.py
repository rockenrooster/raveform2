"""Hearing with numbers: loudness, balance by band, width, and a spectrogram picture of a WAV.
   python -I -B tools/hear.py a.wav [b.wav ...] [--png out.png] [--from s] [--to s]"""
import sys, wave, struct, zlib
import numpy as np
from scipy import signal

def load(p):
    w = wave.open(p, 'rb'); n = w.getnframes(); x = np.frombuffer(w.readframes(n), np.int16).reshape(-1, 2) / 32768.0
    return x, w.getframerate()

def kweight(x):
    x = signal.lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], x, axis=0)
    return signal.lfilter([1, -2, 1], [1, -1.99004745483398, 0.99007225036621], x, axis=0)

def lufs(x, sr):
    k = kweight(x); w = int(.4 * sr); h = w // 4
    e = np.array([np.mean(k[i:i + w] ** 2, axis=0).sum() for i in range(0, len(k) - w, h)]) + 1e-12
    l = -0.691 + 10 * np.log10(e); g = l[l > -70]; m = -0.691 + 10 * np.log10(np.mean(10 ** ((g + .691) / 10)))
    g = g[g > m - 10]; return -0.691 + 10 * np.log10(np.mean(10 ** ((g + .691) / 10)))

BANDS = [(25, 60, 'sub'), (60, 120, 'bass'), (120, 250, 'warm'), (250, 500, 'lowmid'), (500, 1000, 'mid'), (1000, 2000, 'uppermid'), (2000, 4000, 'presence'), (4000, 8000, 'bright'), (8000, 16000, 'air')]
# A modern club master, roughly (decibels against the loudest band).
REF = [-4, 0, -5, -8, -10, -12, -14, -16, -20]

def report(p, a=0, b=None):
    x, sr = load(p); x = x[int(a * sr):int(b * sr) if b else None]
    mono = x.mean(axis=1); side = (x[:, 0] - x[:, 1]) / 2
    f, P = signal.welch(mono, sr, nperseg=8192); f2, S = signal.welch(side, sr, nperseg=8192)
    band = [10 * np.log10(P[(f >= l) & (f < h)].sum() + 1e-15) for l, h, _ in BANDS]
    wid = [10 * np.log10((S[(f >= l) & (f < h)].sum() + 1e-15) / (P[(f >= l) & (f < h)].sum() + 1e-15)) for l, h, _ in BANDS]
    top = max(band); pk = 20 * np.log10(np.abs(x).max() + 1e-9); rms = 20 * np.log10(np.sqrt(np.mean(x ** 2)) + 1e-9)
    print(f'{p}: {len(x)/sr:.1f} s, {lufs(x, sr):.1f} LUFS, peak {pk:.1f} dB, crest {pk - rms:.1f} dB')
    print('   band   ' + ' '.join(f'{n:>8}' for _, _, n in BANDS))
    print('   level  ' + ' '.join(f'{b_ - top:8.1f}' for b_ in band))
    print('   want   ' + ' '.join(f'{r:8.1f}' for r in REF))
    print('   side/mid' + ' '.join(f'{w:7.1f} ' for w in wid))
    return x, sr

def png(path, img):
    h, w, _ = img.shape; raw = b''.join(b'\0' + img[y].tobytes() for y in range(h))
    ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw, 6)) + ch(b'IEND', b''))

def picture(x, sr, path, width=1500, height=520):
    mono = x.mean(axis=1); hop = max(1, len(mono) // width)
    f, t, Z = signal.stft(mono, sr, nperseg=4096, noverlap=4096 - min(hop, 4096))
    m = 20 * np.log10(np.abs(Z) + 1e-7)
    ys = np.geomspace(30, 18000, height); idx = np.clip(np.searchsorted(f, ys), 0, len(f) - 1)
    xs = np.clip((np.arange(width) * m.shape[1] / width).astype(int), 0, m.shape[1] - 1)
    v = np.clip((m[idx][:, xs] + 92) / 72, 0, 1)[::-1]
    v += np.clip(np.linspace(0, .12, height)[::-1], 0, 1)[:, None] * (v > .05)
    v = np.clip(v, 0, 1)
    img = np.stack([np.clip(1.6 * v - .35, 0, 1), np.clip(1.5 * v ** 1.8, 0, 1), np.clip(1.4 * v ** .7 * (1 - .45 * v), 0, 1)], -1)
    for hz in (100, 1000, 10000):
        y = height - 1 - int(np.searchsorted(ys, hz)); img[y, ::6] = .5
    png(path, (img * 255).astype(np.uint8))

if __name__ == '__main__':
    a = sys.argv[1:]; out = None; fr = 0; to = None; files = []
    while a:
        k = a.pop(0)
        if k == '--png': out = a.pop(0)
        elif k == '--from': fr = float(a.pop(0))
        elif k == '--to': to = float(a.pop(0))
        else: files.append(k)
    for p in files:
        x, sr = report(p, fr, to)
        if out: picture(x, sr, out)
