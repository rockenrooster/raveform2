# How far the tune the shots play stands out from the band: loudness of the band alone (nobody fires) and with the ship firing, by itself and under
# a thumb. The first game's lead (its previews, measured the same way): 4.5 to 8 dB under the whole.   python -I -B tools/shotmix.py folder [tune.inc]
# With tune.inc: corrects it so that the thumb's shots stand 5 dB under the whole, in a drop 6.
import sys, wave, glob, os
import numpy as np
def load(f):
    w = wave.open(f); n = w.getnchannels(); x = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, n) / 32768.0
    return x[int(0.5 * w.getframerate()):]
def kweight(x):
    N = len(x); w = np.exp(-2j * np.pi * np.arange(N // 2 + 1) / N); X = np.fft.rfft(x, axis=0)
    for b, a in (([1.53512485958697, -2.69169618940638, 1.19839281085285], [-1.69065929318241, 0.73248077421585]), ([1.0, -2.0, 1.0], [-1.99004745483398, 0.99007225036621])):
        X = X * ((b[0] + b[1] * w + b[2] * w * w) / (1 + a[0] * w + a[1] * w * w))[:, None]
    return np.fft.irfft(X, N, axis=0)
def lufs(x): return -0.691 + 10 * np.log10(np.mean(np.sum(kweight(x) ** 2, axis=1)) + 1e-12)
import re
d = sys.argv[1]; rows = {}; at = {}
for f in sorted(glob.glob(os.path.join(d, '*.wav'))):
    name, gear = os.path.basename(f)[:-4].rsplit('_', 1)
    rows.setdefault(name, {})[int(gear)] = lufs(load(f))
print('%-10s %8s   %s' % ('', 'band', 'with shots (a beat), and those alone against the whole'))
for name, g in rows.items():
    bed = g.get(0, -99); out = ''
    for k in sorted(g):
        if k: at[(name, k)] = 10 * np.log10(max(10 ** (g[k] / 10) - 10 ** (bed / 10), 1e-9)) - g[k]
        if k: out += '   %2d: %6.1f  %+5.1f' % (k, g[k], 10 * np.log10(max(10 ** (g[k] / 10) - 10 ** (bed / 10), 1e-9)) - g[k])
    print('%-10s %8.1f%s' % (name, bed, out))
if len(sys.argv) > 2:
    t = open(sys.argv[2], encoding='utf-8').read(); head = t[:t.index('{\n') + 2]
    old = [[float(x) for x in r.split(',')] for r in re.findall(r'\{([-\d., ]+)\}', t)]
    for n in range(1, 11):
        for i, (s, gear, want) in enumerate((('A', 4, -5.0), ('B', 2, -5.0), ('drop', 4, -6.0))):
            m = at.get(('s%02d_%s' % (n, s), gear))
            if m is not None:  # from a share of the whole to a level against the band, so that a step lands where it should
                r = lambda db: 10 * np.log10(10 ** (db / 10) / (1 - 10 ** (db / 10)))
                old[n][i] = float(np.clip(old[n][i] + r(want) - r(min(m, -0.2)), -9, 12))
    old[0] = old[1]
    open(sys.argv[2], 'w', encoding='utf-8', newline='\n').write(head + ''.join('    {%.1f, %.1f, %.1f},\n' % tuple(r) for r in old) + '};\n')
    print('written; now rebuild')
