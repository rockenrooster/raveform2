"""The app's icon, computed: a record split by a wave into its two sides, the needle's light across it.
   python -I -B tools/make_icon.py [--install]      captures/icon/icon_512.png; --install writes the Android layers too."""
import os, sys
import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

def hexc(h): return np.array([(int(h[i:i+2], 16) / 255.0) ** 2.2 for i in (0, 2, 4)])
def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)
def mix(a, b, t): return a + (b - a) * t[..., None]

def seg(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    t = np.clip(((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(px - ax - dx * t, py - ay - dy * t)

def two(px, py):  # a broad, square-shouldered 2, one unit high
    pts = [(-0.30, -0.24)]
    for a in np.linspace(np.pi * 1.06, np.pi * 2.18, 26): pts.append((0.31 * np.cos(a), -0.24 + 0.27 * np.sin(a)))
    pts += [(-0.31, 0.50), (0.34, 0.50)]
    d = np.full_like(px, 9.0)
    for (ax, ay), (bx, by) in zip(pts[1:-1], pts[2:]): d = np.minimum(d, seg(px, py, ax, ay, bx, by))
    return d - 0.115

def draw(n, layer, scale=1.0, ss=3):
    """layer: 'all' (the store's square), 'fore', 'back', 'mono'. Coordinates: the visible circle has radius 1."""
    m = n * ss
    v = ((np.arange(m) + 0.5) / m * 2 - 1) * scale
    x, y = np.meshgrid(v, v)
    r, th = np.hypot(x, y), np.arctan2(y, x)
    px = 2 * scale / m
    # The border between the two sides: a wave, tilted a little.
    tilt = 0.30
    u, w = x * np.cos(tilt) + y * np.sin(tilt), -x * np.sin(tilt) + y * np.cos(tilt)
    env = np.exp(-(w / 0.95) ** 2)
    edge = u - (0.170 * np.sin(w * 4.3 + 0.4) + 0.050 * np.sin(w * 11.0 + 1.0)) * (0.35 + 0.65 * env)
    b = smooth(-px * 1.2, px * 1.2, edge)  # 0 side A, 1 side B
    # ---- what lies behind
    ga = mix(np.broadcast_to(hexc('2a0b6e'), x.shape + (3,)), hexc('07021c'), np.clip(r / 1.5, 0, 1))
    ga = ga + np.exp(-((x + 0.75) ** 2 + (y + 0.85) ** 2) * 1.6)[..., None] * hexc('c22bff') * 0.75 + np.exp(-((x + 0.9) ** 2 + (y - 0.9) ** 2) * 1.8)[..., None] * hexc('1f8dff') * 0.6
    gb = mix(np.broadcast_to(hexc('ffd9b0'), x.shape + (3,)), hexc('ff8a6a'), np.clip(r / 1.55, 0, 1))
    gb = gb + np.exp(-((x - 0.85) ** 2 + (y + 0.85) ** 2) * 2.2)[..., None] * hexc('fff2c8') * 0.5
    back = mix(ga, gb, b)
    glow = np.exp(-np.abs(edge) * 9)[..., None] * hexc('ff7af2') * 0.9 + np.exp(-np.abs(edge) * 42)[..., None] * 1.6
    # ---- the record
    R, L = 0.86, 0.345
    glow = glow * (1 - 0.88 * smooth(L + 0.02, L - 0.03, r))[..., None]  # the label stays clear
    groove = 0.5 + 0.5 * np.sin(r * 2 * np.pi / 0.030)
    band = smooth(L + 0.03, L + 0.07, r) * smooth(R - 0.015, R - 0.045, r) * (1 - 0.8 * np.exp(-((r - 0.60) / 0.010) ** 2))
    def wedge(a, k): return np.exp(-(np.sin(th - a) ** 2) * k)
    va = np.broadcast_to(hexc('0b0a14'), x.shape + (3,)).copy()
    va = va + (wedge(-2.2, 26) * band * (0.45 + 0.55 * groove))[..., None] * hexc('b44dff') * 1.15
    va = va + (wedge(-2.72, 60) * band * (0.45 + 0.55 * groove))[..., None] * hexc('22e0ff') * 1.25
    va = va + (wedge(-1.55, 90) * band * groove)[..., None] * hexc('ff2fb0') * 0.9
    vb = np.broadcast_to(hexc('f3eef0'), x.shape + (3,)) * (1 - 0.14 * (band * (1 - groove))[..., None])
    hue = (r * 5.5 + th * 0.2) % 1.0
    rain = np.stack([np.clip(np.abs((hue + k) % 1 * 6 - 3) - 1, 0, 1) for k in (0, 2 / 3, 1 / 3)], -1) ** 1.2
    vb = vb * (1 - 0.55 * (wedge(0.62, 9) * band)[..., None] * (1 - rain))
    rec = mix(va, vb, b)
    la = mix(np.broadcast_to(hexc('6a2cf0'), x.shape + (3,)), hexc('1290e8'), np.clip((y + L) / (2 * L), 0, 1))
    lb = mix(np.broadcast_to(hexc('ff4a3c'), x.shape + (3,)), hexc('d81f6a'), np.clip((y + L) / (2 * L), 0, 1))
    lab = mix(la, lb, b)
    rec = mix(rec, lab, smooth(L + px, L - px, r))
    rec = mix(rec, np.broadcast_to(hexc('ffffff'), x.shape + (3,)), smooth(px, -px, np.abs(r - L) - 0.012) * 0.9)
    k = 0.43
    d2 = two(x / k, y / k) * k
    rec = mix(rec, np.broadcast_to(hexc('ffffff'), x.shape + (3,)), smooth(px, -px, d2))
    disc = smooth(R + px, R - px, r)
    shadow = 0.55 * np.exp(-np.clip(np.hypot(x, y - 0.03) - R, 0, 9) * 14) * (1 - disc)
    if layer == 'back':
        col = back + glow
        a = np.ones_like(x)
    elif layer == 'mono':
        col = np.ones(x.shape + (3,))
        ring = np.maximum(smooth(px, -px, np.abs(r - R + 0.03) - 0.030), smooth(px, -px, np.abs(r - 0.60) - 0.016))
        side = disc * (1 - b) * smooth(L + 0.03, L + 0.05, r)
        a = np.clip(np.maximum(ring, side * 0.9) * (np.abs(edge) > 0.03) + smooth(px, -px, d2), 0, 1)
    else:
        if layer == 'all':
            col = mix((back + glow) * (1 - shadow[..., None]), rec + glow * 1.05, disc)
            a = np.ones_like(x)
        else:
            col = mix(np.zeros_like(rec), rec + glow * 1.05, smooth(0, 0.001, disc))
            a = np.clip(disc + shadow, 0, 1)
            col = col * (disc / np.maximum(a, 1e-4))[..., None]
    col = np.clip(col, 0, None)
    col = np.where(col > 0.8, 0.8 + 0.2 * (1 - np.exp(-(col - 0.8) / 0.2)), col)  # soft shoulder
    out = np.concatenate([np.clip(col, 0, 1) * a[..., None], a[..., None]], -1).reshape(n, ss, n, ss, 4).mean((1, 3))
    rgb = np.where(out[..., 3:] > 1e-4, out[..., :3] / np.maximum(out[..., 3:], 1e-4), 0) ** (1 / 2.2)
    return Image.fromarray((np.concatenate([np.clip(rgb, 0, 1), out[..., 3:]], -1) * 255 + 0.5).astype(np.uint8), 'RGBA')

if __name__ == '__main__':
    d = os.path.join(ROOT, 'captures', 'icon'); os.makedirs(d, exist_ok=True)
    big = draw(512, 'all', 1.10); big.save(os.path.join(d, 'icon_512.png'))
    # How launchers will show it: round, squircle, small.
    sheet = Image.new('RGB', (1120, 560), (32, 34, 44)); sheet.paste(big, (24, 24))
    f, bk = draw(324, 'fore', 1.5), draw(324, 'back', 1.5)
    comp = Image.alpha_composite(bk, f).crop((54, 54, 270, 270))
    for i, rad in enumerate((108, 60)):
        mk = Image.new('L', (864, 864), 0); ImageDraw.Draw(mk).rounded_rectangle((0, 0, 863, 863), rad * 4, fill=255)
        sheet.paste(comp, (560 + i * 240, 24), mk.resize((216, 216), Image.LANCZOS))
    for i, s in enumerate((96, 64, 48)):
        mk = Image.new('L', (s * 4, s * 4), 0); ImageDraw.Draw(mk).ellipse((0, 0, s * 4 - 1, s * 4 - 1), fill=255)
        sheet.paste(comp.resize((s, s), Image.LANCZOS), (560 + i * 130, 290), mk.resize((s, s), Image.LANCZOS))
    mono = draw(216, 'mono', 1.0); sheet.paste((210, 200, 255), (880, 290), mono.split()[3])
    sheet.save(os.path.join(d, 'sheet.png'))
    if '--install' in sys.argv:
        res = os.path.join(ROOT, 'android', 'app', 'src', 'main', 'res')
        for name, k in (('mdpi', 1), ('hdpi', 1.5), ('xhdpi', 2), ('xxhdpi', 3), ('xxxhdpi', 4)):
            p = os.path.join(res, 'mipmap-' + name); os.makedirs(p, exist_ok=True)
            n = int(108 * k)
            draw(n, 'fore', 1.5).save(os.path.join(p, 'ic_launcher_foreground.png'), optimize=True)
            draw(n, 'back', 1.5).convert('RGB').save(os.path.join(p, 'ic_launcher_background.png'), optimize=True)
            draw(n, 'mono', 1.5).save(os.path.join(p, 'ic_launcher_monochrome.png'), optimize=True)
            s = int(48 * k); q = draw(s, 'all', 1.10)
            mk = Image.new('L', (s * 4, s * 4), 0); ImageDraw.Draw(mk).rounded_rectangle((0, 0, s * 4 - 1, s * 4 - 1), s, fill=255)
            q.putalpha(mk.resize((s, s), Image.LANCZOS)); q.save(os.path.join(p, 'ic_launcher.png'), optimize=True)
        p = os.path.join(res, 'mipmap-anydpi-v26'); os.makedirs(p, exist_ok=True)
        open(os.path.join(p, 'ic_launcher.xml'), 'w', newline='\n').write(
            '<?xml version="1.0" encoding="utf-8"?>\n<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
            '    <background android:drawable="@mipmap/ic_launcher_background" />\n    <foreground android:drawable="@mipmap/ic_launcher_foreground" />\n'
            '    <monochrome android:drawable="@mipmap/ic_launcher_monochrome" />\n</adaptive-icon>\n')
        print('installed')
