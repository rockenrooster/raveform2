"""Do the bullets sing? What scripts/who-sings.ps1 recorded, every kind of sound by itself, against the first game measured the same way.

    python -I -B tools/who_sings.py play.stems ...            (channels: tune, band, bass, drums, fx; and play.stems.txt: every note begun)
    python -I -B tools/who_sings.py --first [--from a,b] folder ...   (the first game: raveform_headless --render mock|staged --stems folder --events folder/ev.csv)

One line a file. For every bullet, the 120 ms after it, 350 to 4000 Hz (where a melody lives): its own note against everything else together.
  notes/s   how many bullets a second are a note of the tune
  front     the middle one of all bullets: how many decibels its note stands over everything else; low: the weakest tenth; over0: how many are the loudest thing
  phone     the same as front for 700 to 5000 Hz: what the small speaker of a phone plays
  strike    the loudness of the middle one in that moment against all the rest of the song (both weighted as the ear does)
  even      how much weaker the weak bullets' notes are than the strong ones' (the tenth against the nine tenths, the tune alone)
  (and in our own play: the shots seen that have their own note at their moment, the notes heard that have a shot)
  others/s  moments a second at which something else with a pitch above middle C begins
The first game (its own mock-up of play; tracks 1, 4 and 8): notes/s 8.5 to 11.8 under a thumb, front 0.4, 2.0, 0.3, -3.4, low -3.3 to -7.6, strike -4.5 to -9.0, even 3.2 to 4.0.
RAVEFORM 2 up to build 52: a third to a half of the bullets were notes, even 12 to 17: the owner: "the bullets still don't play the main tone notes".
"""
import sys, os, csv
import numpy as np
from scipy import signal
SR = 48000

def kw(x):
    x = signal.lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, 0.73248077421585], x, axis=0)
    return signal.lfilter([1, -2, 1], [1, -1.99004745483398, 0.99007225036621], x, axis=0)
band = signal.butter(4, [350, 4000], 'bandpass', fs=SR, output='sos'); small = signal.butter(4, [700, 5000], 'bandpass', fs=SR, output='sos')
db = lambda e: 10 * np.log10(e + 1e-12)
def moments(a, gap=0.02):
    keep = []
    for v in sorted(a):
        if not keep or v - keep[-1] > SR * gap: keep.append(v)
    return keep

def measure(tune, rest, parts, shots, others):
    n = min(len(tune), len(rest)); T = signal.sosfilt(band, tune[:n]); R = signal.sosfilt(band, rest[:n]); w = int(0.12 * SR)
    at = np.array([a for a in moments(shots) if SR // 2 < a < n - w], dtype=np.int64)
    if len(at) < 4: return None
    cT = np.concatenate([[0], np.cumsum(T ** 2)]); cR = np.concatenate([[0], np.cumsum(R ** 2)])
    eT = (cT[at + w] - cT[at]) / w; eR = (cR[at + w] - cR[at]) / w; f = db(eT) - db(eR)
    pT = np.concatenate([[0], np.cumsum(signal.sosfilt(small, tune[:n]) ** 2)]); pR = np.concatenate([[0], np.cumsum(signal.sosfilt(small, rest[:n]) ** 2)]); h = db(pT[at + w] - pT[at]) - db(pR[at + w] - pR[at])
    k = kw(tune[:n]) ** 2; cK = np.concatenate([[0], np.cumsum(k)]); eK = db((cK[at + w] - cK[at]) / w * 2)
    K = lambda x: db(np.mean(kw(x[:n]) ** 2) * 2); whole = K(tune + rest); q = lambda x, p: float(np.percentile(x, p))
    return dict(rate=len(at) / max((at[-1] - at[0]) / SR, 0.1), front=q(f, 50), low=q(f, 10), over=float((f > 0).mean()) * 100, phone=q(h, 50), strike=q(eK, 50) - K(rest), even=q(eK, 90) - q(eK, 10), others=len(moments(others)) / (n / SR),
                level=K(tune) - whole, parts=[(k, K(v) - whole) for k, v in parts])

def play(p):
    x = np.fromfile(p, np.float32).reshape(-1, 5).astype(np.float64); s = [x[:, k] for k in range(5)]; shots = []; other = []
    for l in open(p + '.txt'):
        q = l.split(); at = int(q[1])
        if q[0] != 'N': continue
        name = ' '.join(q[3:-3])
        if name.startswith('gun'):
            if float(q[-2]) > 0.45: shots.append(at)
        elif float(q[-3]) >= 60 and 'pad' not in name and 'strings' not in name: other.append(at)
    return measure(s[0], sum(s[1:]), [('band', s[1]), ('bass', s[2]), ('drums', s[3]), ('fx', s[4])], shots, other)

def match(p):
    """Of the shots seen, how many have their own note at their own moment; of the tune's notes heard, how many have a shot. (Percent; two shots a note above eight a beat.)"""
    if not os.path.exists(p + '.shots'): return None
    shots = [(float(q[0]), int(q[1]), int(q[2])) for q in map(str.split, open(p + '.shots'))]
    notes = [(float(q[2]), int(float(q[-3])), float(q[-2])) for q in map(str.split, open(p + '.txt')) if q[0] == 'N' and q[3] == 'gun']
    if not shots or not notes: return None
    end = min(shots[-1][0], max(n[0] for n in notes)) - 0.3; begin = max(shots[0][0], notes[0][0]) + 0.3
    near = lambda b, l, k=0.07: [x for x in l if abs(x[0] - b) < k]
    S = [s for s in shots if begin < s[0] < end and (s[2] <= 8 or round(s[0] * s[2]) % 2 == 0)]
    own = sum(any((n[1] - s[1]) % 12 == 0 for n in near(s[0], notes)) for s in S)
    N = [n for n in notes if begin < n[0] < end and n[2] > 0.55]; kept = sum(bool(near(n[0], shots)) for n in N)
    return 100 * own / max(len(S), 1), 100 * kept / max(len(N), 1)

def first(d, a=0, b=1e9):
    st = {k: np.fromfile(os.path.join(d, k + '.f32'), np.float32).reshape(-1, 2).mean(axis=1).astype(np.float64) for k in ('bass', 'clap', 'drums', 'fx', 'hats_break', 'lead', 'pad', 'pulse', 'sfx', 'snare', 'stab')}
    ev = list(csv.DictReader(open(os.path.join(d, 'ev.csv')))); a, b = int(a * SR), int(min(b * SR, min(len(v) for v in st.values()))); c = {k: v[a:b] for k, v in st.items()}
    when = lambda kind: [int(r['frame']) - a for r in ev if r['kind'] == kind and a <= int(r['frame']) < b]
    return measure(c['lead'], sum(v for k, v in c.items() if k != 'lead'), [('band', c['stab'] + c['pad']), ('bass', c['bass']), ('drums', c['drums'] + c['clap'] + c['snare'] + c['pulse'] + c['hats_break']), ('fx', c['sfx'] + c['fx'])],
                   when('lead'), when('stab'))

if __name__ == '__main__':
    a = sys.argv[1:]; one = a and a[0] == '--first'; span = (0, 1e9)
    if one: a.pop(0)
    if one and a[0] == '--from': a.pop(0); span = tuple(float(v) for v in a.pop(0).split(','))
    print(f"{'':22s} notes/s  front    low  over0  phone strike   even others/s  shots with their note, notes with their shot    against the whole (K-weighted dB)")
    for p in a:
        m = first(p, *span) if one else play(p); name = os.path.basename(p.rstrip('/\\')).replace('.stems', '')
        if not m: print(f'{name:22s} no shots'); continue
        t = None if one else match(p); t = f'{t[0]:5.1f}% {t[1]:5.1f}%' if t else ' ' * 13
        print(f"{name:22s} {m['rate']:7.1f} {m['front']:6.1f} {m['low']:6.1f} {m['over']:5.0f}% {m['phone']:6.1f} {m['strike']:6.1f} {m['even']:6.1f} {m['others']:8.1f}  {t}    tune {m['level']:5.1f}  " + '  '.join(f'{k} {v:5.1f}' for k, v in m['parts'] if v > -90))
