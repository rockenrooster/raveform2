# Can you tell the enemies from the floor, from your own bullets, from what lies about? Measured on pictures of a bot's real play, as a phone
# draws them: the game says where everything stands (RV_WHO), this looks at the colours there. Distances are in OKLab: 0.02 can just be seen,
# 0.10 is clear, 0.20 cannot be missed.      scripts\who-is-who.ps1 [-Records 1,5] [-Pictures]
#   python -I -B tools/who_is_who.py raveform2.exe folder [1,2,..] [more arguments for the game]
import concurrent.futures as cf
import os
import subprocess
import sys

import numpy as np
from PIL import Image

exe, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
records = [int(x) for x in sys.argv[3].split(',')] if len(sys.argv) > 3 and sys.argv[3] else list(range(1, 11))
extra = sys.argv[4:]
W, H, SHOTS, STEP, FRAMES = 1200, 540, 5, 31, 150
os.makedirs(out, exist_ok=True)

M1 = np.array([[0.4122214708, 0.2119034982, 0.0883024619], [0.5363325363, 0.6806995451, 0.2817188376], [0.0514459929, 0.1073969566, 0.6299787005]], np.float32)
M2 = np.array([[0.2104542553, 1.9779984951, 0.0259040371], [0.7936177850, -2.4285922050, 0.7827717662], [-0.0040720468, 0.4505937099, -0.8086757660]], np.float32)


def oklab(path):
    c = np.asarray(Image.open(path).convert('RGB'), np.float32) / 255
    light = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
    return np.cbrt(np.maximum(light @ M1, 0)) @ M2


def run(rec, side):
    name = os.path.join(out, '%d%s.png' % (rec, side))
    args = [exe, '--offscreen', '--silent', '--fixed', '--fresh', '--taught', '--no-hud', '--scene', 'play', '--record', str(rec), '--side', side, '--phase', 'part2', '--at', '12', '--bot', 'steady',
            '--seed', '5', '--tier', '0', '--cuts', 'sequencer:1,harmony:1,wide_brush:1', '--shot', name, '--frames', str(FRAMES), '--strip', str(SHOTS), '--strip-step', str(STEP), '--res', '%dx%d' % (W, H)] + extra
    log = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=dict(os.environ, RV_WHO='1'), cwd=os.path.join(os.path.dirname(exe), '..', '..')).stdout.decode('utf-8', 'replace')
    frames = []
    for line in log.splitlines():
        if line.startswith('WHO frame'):
            frames.append([])
        elif line.startswith('WHO ') and frames:
            p = line.split()
            frames[-1].append((p[1], int(p[2]), float(p[3]) * W, float(p[4]) * H, float(p[5]) * H))
    res = []
    for k in range(SHOTS):
        at = FRAMES - 1 - STEP * (SHOTS - 1 - k)
        file = name if k == SHOTS - 1 else name.replace('.png', '_%d.png' % k)
        if at < len(frames) and os.path.exists(file):
            res.append((oklab(file), frames[at]))
    return res


def look(pic, who):
    """What each thing looks like, and how far it stands out from what is round it."""
    yy, xx = np.mgrid[0:H, 0:W]
    got = {'F': [], 'S': [], 'N': [], 'D': [], 'P': []}
    foes = [w for w in who if w[0] == 'F']
    taken = np.zeros((H, W), bool)
    for _, _, x, y, r in foes:
        x0, x1, y0, y1 = int(x - r - 1), int(x + r + 2), int(y - r - 1), int(y + r + 2)
        taken[max(y0, 0):max(y1, 0), max(x0, 0):max(x1, 0)] = True
    for kind, _, x, y, r in who:
        big = kind == 'F'
        r = max(r, 1.5 if big else 1.0)
        R = r * 2.6 + 3
        if x < R or y < R + 40 or x > W - R or y > H - R:
            continue
        sl = np.s_[int(y - R):int(y + R) + 1, int(x - R):int(x + R) + 1]
        d = np.hypot(xx[sl] - x, yy[sl] - y)
        if not big and any((x - fx) ** 2 + (y - fy) ** 2 < (fr * 1.3 + r + 3) ** 2 for _, _, fx, fy, fr in foes):
            continue  # (it touches an enemy: that is no colour of its own)
        body = pic[sl][d <= max(r * 0.8, 1.2)]
        near = pic[sl][(d > r * 1.5 + 1) & ~taken[sl]] if big else pic[sl][d > r * 1.5 + 1]
        if len(body) < 2 or len(near) < 6:
            continue
        # Small and slender things do not fill their circle: the half of it that differs most from what is round it is the thing.
        ground = np.median(near, 0)
        body = body[np.argsort(-np.linalg.norm(body - ground, axis=1))[:max(2, len(body) // 2)]]
        got[kind].append((body.mean(0), np.linalg.norm(body.mean(0) - ground)))
    return got


jobs = [(r, s) for s in 'AB' for r in records]
with cf.ThreadPoolExecutor(3) as ex:
    all_ = list(ex.map(lambda j: run(*j), jobs))
print('               ENEMIES against what is round them        ... against YOUR BULLETS               against notes, danger')
print('record side    seen  typical   the faintest tenth       typical   as close as 0.12            typical  typical')
total = []
for (rec, side), shots in zip(jobs, all_):
    g = {k: [] for k in 'FSNDP'}
    for pic, who in shots:
        for k, v in look(pic, who).items():
            g[k] += v
    if not g['F']:
        print('%4d    %s     none' % (rec, side))
        continue
    F = np.array([c for c, _ in g['F']])
    out_ = np.array([d for _, d in g['F']])

    def to(kind):  # from every enemy to the nearest of those
        if not g[kind]:
            return None
        O = np.array([c for c, _ in g[kind]])
        return np.sort(np.linalg.norm(F[:, None] - O[None], axis=2), axis=1)[:, len(O) // 4]  # (a quarter of them are as near or nearer)

    s, n, dg = to('S'), to('N'), to('D')
    f = lambda v: '   -  ' if v is None else '%.3f ' % np.median(v)
    close = float('nan') if s is None else 100 * np.mean(s < 0.12)
    total.append((np.median(out_), np.percentile(out_, 10), np.nan if s is None else np.median(s), close))
    print('%4d    %s   %5d    %.3f     %.3f                     %s    %5.0f %%                      %s   %s' % (rec, side, len(F), total[-1][0], total[-1][1], f(s), close, f(n), f(dg)))
t = np.array(total)
print('all together       %.3f     %.3f                     %.3f     %5.0f %%' % tuple(np.nanmean(t, 0)))
