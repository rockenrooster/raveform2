#include "audio/shots.h"

#include "audio/voice.h"

namespace rv::snd {

namespace {

using Buf = std::vector<float>;
float ex(float t, float tau) { return t < 0 ? 0 : std::exp(-t / tau); }
float up(float t, float a) { return t < a ? t / a : 1; }
float dist(float x) { return std::tanh(x); }

struct Filter2 {  // a plain two-pole, one channel
    Svf f;
    float low(float x, float hz, float res = 0.3f) { f.set(hz, res); return f.low(set1(x))[0]; }
    float high(float x, float hz, float res = 0.3f) { f.set(hz, res); return f.high(set1(x))[0]; }
    float band(float x, float hz, float res = 0.5f) { f.set(hz, res); return f.band(set1(x))[0]; }
};

void peakTo(Sample& s, float v) {
    float p = 1e-6f;
    for (float x : s.l) p = maxv(p, std::fabs(x));
    for (float x : s.r) p = maxv(p, std::fabs(x));
    for (float& x : s.l) x *= v / p;
    for (float& x : s.r) x *= v / p;
    const int n = int(s.l.size()), f = minv(n / 4, 480);
    for (int i = 0; i < f; ++i) {
        const float g = float(i) / float(f);
        s.l[size_t(n - 1 - i)] *= g;
        if (!s.r.empty()) s.r[size_t(n - 1 - i)] *= g;
    }
}

struct KickP { float f0, f1, t1, f2, t2, hold, dec, drive, click, clickHz, len, tone; };
void kick(Sample& s, const KickP& k) {
    const int n = int(k.len * kSr);
    s.l.resize(size_t(n));
    float ph = 0;
    u32 sd = 77;
    Filter2 lp, hp;
    for (int i = 0; i < n; ++i) {
        float y = 0;
        for (int o = 0; o < 2; ++o) {  // twice as fine, for the saturation
            const float t = (float(i) + 0.5f * float(o)) * kInvSr;
            const float f = k.f0 + k.f1 * ex(t, k.t1) + k.f2 * ex(t, k.t2);
            ph += f * 0.5f * kInvSr;
            const float e = up(t, 0.0006f) * (t < k.hold ? 1 : ex(t - k.hold, k.dec));
            y += dist(fastSin(ph) * e * k.drive) * 0.5f;
        }
        const float t = float(i) * kInvSr;
        y /= dist(k.drive);
        const float c = hp.high(noise(sd), k.clickHz) * ex(t, 0.0022f) + fastSin(t * k.clickHz * 0.55f) * ex(t, 0.0030f) * 0.8f;
        y = lp.low(y, k.tone, 0.2f) + c * k.click;
        s.l[size_t(i)] = y;
    }
    peakTo(s, 0.95f);
}

void rumbleKick(Sample& s) {  // hard groove: the kick, then its own distorted room underneath
    kick(s, {47, 190, 0.020f, 1300, 0.0022f, 0.045f, 0.090f, 3.4f, 0.45f, 3600, 0.46f, 7800});
    const int n = int(s.l.size());
    Filter2 a, b;
    u32 sd = 5;
    float z = 0;
    Buf d = s.l;
    for (int i = 0; i < n; ++i) {
        const float t = float(i) * kInvSr;
        const float in = i > 2400 ? d[size_t(i - 2400)] : 0;
        z = z * 0.9994f + in * 0.05f;
        const float r = dist(a.low(z * 3 + noise(sd) * 0.05f * std::fabs(z), 120, 0.4f) * 2.4f) * sat((t - 0.075f) * 14) * ex(t - 0.12f, 0.28f);
        s.l[size_t(i)] = s.l[size_t(i)] * 0.95f + b.high(r, 34) * 0.52f;
    }
    peakTo(s, 0.95f);
}

void snare(Sample& s, float f, float body, float bodyT, float nz, float nzT, float hz, float len, float crack) {
    const int n = int(len * kSr);
    s.l.resize(size_t(n)), s.r.resize(size_t(n));
    u32 a = 11, b = 977;
    float p1 = 0, p2 = 0;
    Filter2 hl, hr, bl, br;
    for (int i = 0; i < n; ++i) {
        const float t = float(i) * kInvSr;
        p1 += f * (1 + 0.9f * ex(t, 0.008f)) * kInvSr, p2 += f * 1.78f * (1 + 0.5f * ex(t, 0.006f)) * kInvSr;
        const float m = dist((fastSin(p1) + 0.55f * fastSin(p2)) * ex(t, bodyT) * body * 1.6f) * 0.7f;
        const float e = nz * (ex(t, nzT) + 0.35f * ex(t, nzT * 3)) * up(t, 0.0008f);
        const float nl = noise(a), nr = noise(b), c = crack * ex(t, 0.0035f);
        const float x = hl.high(nl, hz) * (e + c) + bl.band(nl, 4200, 0.5f) * e * 0.5f, y = hr.high(nr, hz) * (e + c) + br.band(nr, 4600, 0.5f) * e * 0.5f;
        s.l[size_t(i)] = dist(m + x * 0.85f + y * 0.15f), s.r[size_t(i)] = dist(m + y * 0.85f + x * 0.15f);
    }
    peakTo(s, 0.9f);
}

void clap(Sample& s, int hands, float gap, float tail, float hz, float len) {
    const int n = int(len * kSr);
    s.l.resize(size_t(n)), s.r.resize(size_t(n));
    for (int ch = 0; ch < 2; ++ch) {
        Rng g(ch ? 91 : 17);
        u32 sd = ch ? 4441 : 333;
        Filter2 a, b, h;
        float at[8], w[8];
        for (int k = 0; k < hands; ++k) at[k] = float(k) * gap * g.f(0.75f, 1.25f), w[k] = g.f(0.6f, 1);
        for (int i = 0; i < n; ++i) {
            const float t = float(i) * kInvSr;
            float e = 0;
            for (int k = 0; k < hands; ++k) e = maxv(e, w[k] * up(t - at[k], 0.0004f) * ex(t - at[k], k == hands - 1 ? tail * 0.28f : 0.0055f));
            e += 0.16f * ex(t - at[hands - 1], tail) * (t > at[hands - 1] ? 1.0f : 0.0f);
            const float x = noise(sd);
            (ch ? s.r : s.l)[size_t(i)] = dist((a.band(x, hz, 0.62f) * 1.7f + b.band(x, hz * 2.1f, 0.45f) * 0.8f + h.high(x, 5200) * 0.35f) * e * 1.6f);
        }
    }
    peakTo(s, 0.85f);
}

// Metal: six squares that share no harmony, and noise.
void hat(Sample& s, float tau, float tau2, float len, float tune, float hz, float nz) {
    const int n = int(len * kSr);
    s.l.resize(size_t(n)), s.r.resize(size_t(n));
    static const float kF[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
    float ph[6] = {0.1f, 0.4f, 0.8f, 0.3f, 0.6f, 0.9f};
    u32 a = 5, b = 55;
    Filter2 hl, hr, tl, tr;
    for (int i = 0; i < n; ++i) {
        const float t = float(i) * kInvSr;
        float m = 0, q = 0;
        for (int k = 0; k < 6; ++k) {
            ph[k] += kF[k] * tune * kInvSr;
            ph[k] -= std::floor(ph[k]);
            const float v = ph[k] < 0.5f ? 1.0f : -1.0f;
            m += v, q += (k & 1) ? v : -v;
        }
        const float e = (0.75f * ex(t, tau) + 0.25f * ex(t, tau2)) * up(t, 0.0005f);
        const float x = m * 0.16f + noise(a) * nz, y = q * 0.16f + noise(b) * nz;
        s.l[size_t(i)] = tl.high(hl.high(x, hz), hz * 0.8f) * e, s.r[size_t(i)] = tr.high(hr.high(y, hz), hz * 0.8f) * e;
    }
    peakTo(s, 0.7f);
}

void cymbal(Sample& s, int parts, float lo, float hi, float tau, float len, float attack, u32 seed) {
    const int n = int(len * kSr);
    s.l.assign(size_t(n), 0), s.r.assign(size_t(n), 0);
    Rng g(seed);
    for (int k = 0; k < parts; ++k) {
        const float u = g.f(), f = lo * std::pow(hi / lo, u), tt = tau * (1.35f - u) * g.f(0.5f, 1.3f), w = 1 / std::sqrt(1 + 3 * u) * g.f(0.4f, 1), pan = g.f();
        float ph = g.f();
        const float inc = f * kInvSr, dk = std::exp(-kInvSr / tt);
        float e = w;
        for (int i = 0; i < n && e > 1e-4f; ++i) {
            ph += inc;
            const float v = fastSin(ph) * e;
            e *= dk;
            s.l[size_t(i)] += v * (1 - pan), s.r[size_t(i)] += v * pan;
        }
    }
    u32 a = seed * 3, b = seed * 7;
    Filter2 hl, hr;
    for (int i = 0; i < n; ++i) {
        const float t = float(i) * kInvSr, e = up(t, attack);
        const float nn = 1.6f * std::sqrt(float(parts)) * (0.5f * ex(t, tau * 0.35f) + 0.12f * ex(t, tau));
        s.l[size_t(i)] = (s.l[size_t(i)] + hl.high(noise(a), 5200) * nn) * e, s.r[size_t(i)] = (s.r[size_t(i)] + hr.high(noise(b), 5200) * nn) * e;
    }
    peakTo(s, 0.75f);
}

void tone(Sample& s, float f, float sweep, float st, float tau, float len, float nz, float nzHz, float drive, float second = 0) {
    const int n = int(len * kSr);
    s.l.resize(size_t(n));
    float p = 0, q = 0;
    u32 sd = u32(f * 13) | 1u;
    Filter2 b;
    for (int i = 0; i < n; ++i) {
        const float t = float(i) * kInvSr, h = f * (1 + sweep * ex(t, st));
        p += h * kInvSr, q += h * 1.504f * kInvSr;
        s.l[size_t(i)] = dist((fastSin(p) + second * fastSin(q)) * ex(t, tau) * up(t, 0.0006f) * drive) + b.band(noise(sd), nzHz, 0.5f) * nz * ex(t, 0.012f);
    }
    peakTo(s, 0.8f);
}

template <class F>
void draw(Sample& s, float len, float peak, F f) {  // f(t, l, r)
    const int n = int(len * kSr);
    s.l.resize(size_t(n)), s.r.resize(size_t(n));
    for (int i = 0; i < n; ++i) f(float(i) * kInvSr, s.l[size_t(i)], s.r[size_t(i)]);
    peakTo(s, peak);
}

// A stab to scratch with: a saw chord through a vowel, with a breath in front. Read at the speed of a hand.
void stab(Buf& b) {
    const int n = int(0.55f * kSr);
    b.resize(size_t(n));
    u32 sd = 3;
    Filter2 f1, f2, f3, h;
    float p[4] = {};
    for (int i = 0; i < n; ++i) {
        const float t = float(i) * kInvSr;
        float x = 0;
        static const float kN[4] = {220, 261.6f, 329.6f, 440};
        for (int k = 0; k < 4; ++k) p[k] += kN[k] * kInvSr, p[k] -= std::floor(p[k]), x += p[k] * 2 - 1;
        const float v = sat(t * 7);
        const float y = f1.band(x, lerp(400, 820, v), 0.8f) + 0.8f * f2.band(x, lerp(2100, 1200, v), 0.8f) + 0.3f * f3.band(x, 2700, 0.8f);
        b[size_t(i)] = dist(y * 0.8f * up(t, 0.02f) * ex(t - 0.2f, 0.25f) + h.high(noise(sd), 3000) * 0.5f * ex(t, 0.03f));
    }
}
void scratch(Sample& s, const Buf& src, float len, float peak, float (*pos)(float), float (*cut)(float)) {
    const int n = int(len * kSr);
    s.l.resize(size_t(n));
    float last = pos(0) * kSr;
    u32 sd = 9;
    Filter2 h, soft;
    for (int i = 0; i < n; ++i) {
        const float t = float(i) / float(n), at = clampv(pos(t) * kSr, 0.0f, float(src.size() - 2));
        const int k = int(at);
        const float v = src[size_t(k)] + (src[size_t(k + 1)] - src[size_t(k)]) * (at - float(k));
        const float sp = minv(std::fabs(at - last), 6.0f);
        last = at;
        s.l[size_t(i)] = soft.low((v * minv(sp * 1.6f, 1.0f) + h.high(noise(sd), 1800) * 0.03f * sp) * cut(t), 3600);
    }
    peakTo(s, peak);
}

// One person in the crowd: a throat, a mouth, a will of their own.
struct Fan { float start, len, f0, f1, f2, v0, v1, gain, pan, rough; };
void shout(Sample& s, const Fan& a, u32 seed) {
    const int n = int(s.l.size());
    const int i0 = int(a.start * kSr), i1 = minv(n, i0 + int(a.len * kSr));
    u32 sd = seed | 1u;
    float ph = 0, wob = 0;
    static const float F1[6] = {800, 530, 310, 450, 325, 680}, F2[6] = {1250, 1840, 2300, 850, 720, 1300};
    float a1 = 0, a2 = 0, b1 = 0, b2 = 0, c1 = 0, c2 = 0;
    const float gl = a.gain * (1 - a.pan), gr = a.gain * a.pan;
    float g1 = 0, k1 = 0, w1 = 0, g2 = 0, k2 = 0, w2 = 0, g3 = tanCut(2900), k3 = 0.12f, w3 = 1 / (1 + g3 * (g3 + k3)), inc = 0, e = 0, hold = 0;
    for (int i = maxv(i0, 0); i < i1; ++i) {
        const float u = float(i - i0) / float(maxv(i1 - i0, 1));
        if (((i - i0) & 63) == 0) {
            const float f = u < 0.3f ? lerp(a.f0, a.f1, u / 0.3f) : lerp(a.f1, a.f2, (u - 0.3f) / 0.7f);
            wob += noise(sd) * 0.006f, wob *= 0.96f;
            inc = f * (1 + wob) * kInvSr;
            const float v = lerp(a.v0, a.v1, sat(u * 2.2f));
            const int v0 = clampv(int(v), 0, 4);
            const float vf = v - float(v0);
            const float h1 = lerp(F1[v0], F1[v0 + 1], vf) * 1.12f, h2 = lerp(F2[v0], F2[v0 + 1], vf) * 1.12f;
            g1 = tanCut(h1), k1 = 110 / h1, w1 = 1 / (1 + g1 * (g1 + k1));
            g2 = tanCut(h2), k2 = 130 / h2, w2 = 1 / (1 + g2 * (g2 + k2));
            e = minv(u * 9, 1.0f) * minv((1 - u) * 3.2f, 1.0f);
            hold = 1 - a.rough * (0.5f + 0.5f * noise(sd));
        }
        ph += inc;
        if (ph >= 1) ph -= 1;
        const float src = (ph < 0.55f ? ph * ph * (0.55f - ph) * 24 - 0.33f : -0.33f) * hold + noise(sd) * (0.05f + 0.22f * a.rough);
        auto bp = [&](float x, float& z1, float& z2, float g, float w, float k) {
            const float v3 = x - z2, p = w * (z1 + g * v3), q = z2 + g * p;
            z1 = 2 * p - z1, z2 = 2 * q - z2;
            return p * k;
        };
        const float y = (bp(src, a1, a2, g1, w1, k1) + 0.7f * bp(src, b1, b2, g2, w2, k2) + 0.35f * bp(src, c1, c2, g3, w3, k3)) * e;
        s.l[size_t(i)] += y * gl, s.r[size_t(i)] += y * gr;
    }
}
void crowd(Sample& s, float len, int people, float peak, int kind, u32 seed) {  // 0 cheer, 1 roar, 2 "hey"
    const int n = int(len * kSr);
    s.l.assign(size_t(n), 0), s.r.assign(size_t(n), 0);
    Rng g(seed);
    for (int i = 0; i < people; ++i) {
        const bool high = g.chance(0.55f);
        const float base = high ? g.f(330, 560) : g.f(170, 300);
        Fan f;
        f.pan = g.f(0.08f, 0.92f);
        f.gain = std::pow(g.f(0.25f, 1), 2.0f);
        f.rough = g.f(0, 0.7f);
        if (kind == 2) {
            f.start = g.f(0, 0.045f), f.len = g.f(0.20f, 0.34f);
            f.f0 = base * 1.05f, f.f1 = base * 1.18f, f.f2 = base * 0.92f, f.v0 = 1.0f, f.v1 = 1.9f;
        } else {
            const float late = kind == 1 ? g.f() * g.f() * 0.5f : g.f() * 0.45f;
            f.start = late * len * 0.8f, f.len = minv(g.f(0.5f, kind == 1 ? 2.6f : 1.5f), len - f.start - 0.02f);
            const bool woo = g.chance(0.45f);
            f.f0 = base * g.f(0.8f, 1.0f), f.f1 = base * g.f(1.15f, 1.5f), f.f2 = base * g.f(0.8f, 1.2f);
            f.v0 = woo ? 4.0f : g.f(0, 0.6f), f.v1 = woo ? 4.0f : g.f(0, 0.8f);
        }
        shout(s, f, g.next());
    }
    // The hall they stand in, crude and dense: it only has to blur them.
    static const int kD[6] = {1733, 2411, 3109, 3907, 4801, 5711};
    Buf l = s.l, r = s.r;
    for (int k = 0; k < 6; ++k) {
        const float w = 0.34f * std::pow(0.80f, float(k));
        for (int i = kD[k]; i < n; ++i) s.l[size_t(i)] += ((k & 1) ? r : l)[size_t(i - kD[k])] * w, s.r[size_t(i)] += ((k & 1) ? l : r)[size_t(i - kD[k])] * w;
    }
    Filter2 hl, hr;
    for (int i = 0; i < n; ++i) s.l[size_t(i)] = hl.high(s.l[size_t(i)], 180), s.r[size_t(i)] = hr.high(s.r[size_t(i)], 180);
    peakTo(s, peak);
}

}  // namespace

// The note a one-shot was drawn on, as a pitch class (0 = C), or -1: noise and drums. The engine moves it into the song's key.
int shotNote(int id) {
    switch (id) {
        case Zap: case Pop: case Glass: case Charge: return 9;
        case Shield: case Pickup: return 4;
        default: return -1;
    }
}

void Bank::build(int part, int parts) {
    static Buf st;
    if (part == 0 && st.empty()) stab(st);
    for (int id = 0; id < kShots; ++id) {
        const bool heavy = id >= CheerS;
        const int job = heavy ? (id - CheerS) % maxv(parts - 1, 1) + (parts > 1 ? 1 : 0) : 0;
        if (job != part) continue;
        Sample& s = s_[id];
        u32 n1 = u32(id) * 7919u + 1u, n2 = n1 * 31u;
        Filter2 a, b, c, d;
        float p = 0, q = 0;
        switch (Shot(id)) {
            case KickDeep: kick(s, {46, 150, 0.022f, 1100, 0.0024f, 0.060f, 0.130f, 1.7f, 0.22f, 3000, 0.50f, 7000}); break;
            case KickHouse: kick(s, {52, 120, 0.026f, 700, 0.0030f, 0.045f, 0.095f, 1.35f, 0.16f, 2400, 0.36f, 6000}); break;
            case KickHard: rumbleKick(s); break;
            case KickSub: kick(s, {40, 95, 0.030f, 500, 0.0030f, 0.120f, 0.280f, 1.5f, 0.16f, 2600, 0.95f, 5200}); break;
            case KickDnb: kick(s, {54, 210, 0.014f, 1500, 0.0018f, 0.030f, 0.060f, 2.0f, 0.36f, 3800, 0.24f, 9000}); break;
            case KickElectro: kick(s, {48, 230, 0.034f, 600, 0.0028f, 0.055f, 0.110f, 2.2f, 0.28f, 3300, 0.42f, 8200}); break;
            case SnareTight: snare(s, 196, 0.8f, 0.055f, 0.55f, 0.060f, 2100, 0.30f, 0.8f); break;
            case SnareFat: snare(s, 172, 1.1f, 0.090f, 0.75f, 0.095f, 1500, 0.50f, 0.7f); break;
            case SnareDnb: snare(s, 214, 1.0f, 0.070f, 0.80f, 0.060f, 2400, 0.34f, 1.3f); break;
            case Clap: clap(s, 4, 0.0095f, 0.110f, 1150, 0.34f); break;
            case ClapBig: clap(s, 6, 0.0085f, 0.230f, 1020, 0.62f); break;
            case Rim: tone(s, 1720, 0.4f, 0.002f, 0.012f, 0.07f, 0.7f, 3200, 2.0f, 0.7f); break;
            case HatC: hat(s, 0.018f, 0.045f, 0.12f, 1.0f, 7600, 0.42f); break;
            case HatD: hat(s, 0.034f, 0.070f, 0.18f, 1.16f, 6900, 0.62f); break;
            case HatO: hat(s, 0.150f, 0.260f, 0.60f, 1.0f, 6800, 0.50f); break;
            case Ride: cymbal(s, 46, 420, 11500, 0.75f, 1.6f, 0.0005f, 21); break;
            case Crash: cymbal(s, 90, 320, 13500, 1.15f, 2.8f, 0.0015f, 44); break;
            case Shaker: draw(s, 0.14f, 0.55f, [&](float t, float& l, float& r) {
                const float e = std::sin(minv(t / 0.075f, 1.0f) * kPi) * (t < 0.075f ? 1.0f : 0.0f) + 0.5f * ex(t - 0.07f, 0.014f) * (t > 0.07f ? 1.0f : 0.0f);
                l = a.high(noise(n1), 6200) * e, r = b.high(noise(n2), 6200) * e;
            }); break;
            case Tamb: draw(s, 0.26f, 0.55f, [&](float t, float& l, float& r) {
                const float e = ex(t, 0.045f) + 0.6f * ex(t - 0.022f, 0.05f) * (t > 0.022f ? 1.0f : 0.0f);
                const float m = fastSin(t * 5230) * fastSin(t * 7411) + fastSin(t * 8900) * 0.5f;
                l = (a.high(noise(n1), 7000) * 0.7f + m * 0.4f) * e, r = (b.high(noise(n2), 7000) * 0.7f - m * 0.4f) * e;
            }); break;
            case TomL: tone(s, 82, 0.75f, 0.030f, 0.170f, 0.60f, 0.20f, 1800, 1.5f, 0.25f); break;
            case TomM: tone(s, 118, 0.70f, 0.026f, 0.140f, 0.50f, 0.20f, 2200, 1.5f, 0.25f); break;
            case TomH: tone(s, 168, 0.65f, 0.022f, 0.110f, 0.40f, 0.20f, 2600, 1.5f, 0.25f); break;
            case Conga: tone(s, 246, 0.18f, 0.014f, 0.095f, 0.36f, 0.32f, 1500, 1.2f, 0.18f); break;
            case Bongo: tone(s, 392, 0.22f, 0.010f, 0.055f, 0.22f, 0.34f, 2600, 1.2f, 0.20f); break;
            case Clave: tone(s, 2480, 0.0f, 0.01f, 0.026f, 0.12f, 0.10f, 5000, 1.2f, 0); break;
            case Wood: tone(s, 830, 0.10f, 0.006f, 0.030f, 0.13f, 0.25f, 2400, 1.8f, 0.6f); break;
            case Cowbell: draw(s, 0.32f, 0.6f, [&](float t, float& l, float& r) {
                p += 555 * kInvSr, q += 829 * kInvSr;
                const float x = (fract(p) < 0.5f ? 1.0f : -1.0f) + (fract(q) < 0.5f ? 1.0f : -1.0f);
                l = r = a.band(x, 1700, 0.45f) * (0.7f * ex(t, 0.022f) + 0.3f * ex(t, 0.11f));
            }); break;
            case Blip: tone(s, 1320, -0.35f, 0.02f, 0.045f, 0.16f, 0.06f, 5000, 1.1f, 0.3f); break;

            case Impact: draw(s, 2.6f, 0.95f, [&](float t, float& l, float& r) {
                p += (38 + 130 * ex(t, 0.05f)) * kInvSr;
                const float boom = dist(fastSin(p) * ex(t, 0.55f) * 2.2f);
                const float e = ex(t, 0.10f) * 0.9f + ex(t, 0.75f) * 0.28f, hz = 300 + 9000 * ex(t, 0.35f);
                l = boom * 0.8f + a.low(noise(n1), hz) * e, r = boom * 0.8f + b.low(noise(n2), hz) * e;
            }); break;
            case SubDrop: draw(s, 1.8f, 0.9f, [&](float t, float& l, float& r) {
                p += (32 + 70 * ex(t, 0.42f)) * kInvSr;
                l = r = dist(fastSin(p) * 1.5f * up(t, 0.01f) * ex(t - 0.5f, 0.45f));
            }); break;
            case RevCym: draw(s, 1.6f, 0.6f, [&](float t, float& l, float& r) {
                const float u = t / 1.6f, e = u * u * u;
                const float hz = 2500 + 5000 * u;
                l = a.high(noise(n1), hz) * e, r = b.high(noise(n2), hz) * e;
            }); break;
            case Whoosh: draw(s, 0.75f, 0.8f, [&](float t, float& l, float& r) {  // the flip's wave going out: air, no hiss
                const float u = t / 0.75f, e = std::sin(std::pow(u, 0.42f) * kPi) * (1 - 0.3f * u), hz = 240 + 2000 * std::sin(std::pow(u, 0.55f) * kPi);
                l = c.low(a.band(noise(n1), hz, 0.60f), 3400) * e * (1.25f - 0.6f * u), r = d.low(b.band(noise(n2), hz * 1.12f, 0.60f), 3400) * e * (0.65f + 0.6f * u);
            }); break;
            case Scratch1: scratch(s, st, 0.30f, 0.75f, [](float t) { return 0.05f + 0.19f * std::sin(t * kPi * 2.0f) * std::sin(t * kPi); }, [](float t) { return t < 0.94f ? 1.0f : 0.0f; }); break;
            case Scratch2: scratch(s, st, 0.42f, 0.75f, [](float t) { return 0.04f + 0.24f * std::fabs(std::sin(t * kPi * 1.5f)); },
                                   [](float t) { const float x = fract(t * 6); return x < 0.62f ? 1.0f : 0.05f; }); break;
            case Spinback: scratch(s, st, 1.25f, 0.8f, [](float t) { const float u = t * t; return 0.25f + 0.22f * std::sin(-u * 58.0f) * (1 - 0.35f * t); }, [](float t) { return 1 - t * t * t; }); break;
            case NeedleDrop: draw(s, 1.1f, 0.8f, [&](float t, float& l, float& r) {
                p += (70 + 60 * ex(t, 0.02f)) * kInvSr;
                const float th = fastSin(p) * ex(t, 0.055f) + 0.5f * fastSin(p * 1.7f) * ex(t - 0.09f, 0.04f) * (t > 0.09f ? 1.0f : 0.0f);
                const float z = noise(n1), cr = noise(n2) > 0.9994f ? 1.0f : 0.0f;
                const float x = th * 1.4f + a.band(z, 1800, 0.3f) * ex(t, 0.012f) + b.low(cr * 3, 6000) * 1.4f + c.high(z, 3000) * 0.015f;
                l = x, r = x;
            }); break;
            case NeedleLift: draw(s, 0.5f, 0.7f, [&](float t, float& l, float& r) {
                const float u = t / 0.5f, x = a.band(noise(n1), 900 + 3800 * u * u, 0.7f) * ex(t, 0.16f) + 0.7f * fastSin(t * (240 - 160 * u)) * ex(t, 0.05f);
                l = r = x;
            }); break;
            case Crackle: {
                draw(s, 4.0f, 0.17f, [&](float t, float& l, float& r) {  // dust, not needles: round, low pops over a breath
                    (void)t;
                    const float x = noise(n1), y = noise(n2);
                    l = a.low(x > 0.99965f ? 6.0f * y : 0, 2400) + b.high(y, 2600) * 0.012f, r = c.low(x < -0.99965f ? 6.0f * y : 0, 2400) + d.high(x, 2600) * 0.012f;
                });
                s.loop = 0;
                break;
            }
            case Zap: draw(s, 0.24f, 0.6f, [&](float t, float& l, float& r) {  // a beam: a drop of light that lands on a note
                p += (440 + 1400 * ex(t, 0.016f)) * kInvSr;
                l = r = (fastSin(p) + 0.28f * fastSin(p * 2) * ex(t, 0.030f) + 0.10f * fastSin(p * 3) * ex(t, 0.015f)) * up(t, 0.0015f) * ex(t, 0.055f);
            }); break;
            case Pop: draw(s, 0.28f, 0.8f, [&](float t, float& l, float& r) {  // the smallest thing breaking: a bubble that bursts on a note
                p += 440 * (1 + 1.1f * ex(t, 0.007f)) * kInvSr, q += (120 + 170 * ex(t, 0.010f)) * kInvSr;
                const float x = (fastSin(p) + 0.22f * fastSin(p * 2) * ex(t, 0.02f)) * up(t, 0.001f) * ex(t, 0.055f) + 0.55f * fastSin(q) * ex(t, 0.030f);
                l = x + a.band(noise(n1), 1900, 0.5f) * ex(t, 0.010f) * 0.5f, r = x + b.band(noise(n2), 2100, 0.5f) * ex(t, 0.010f) * 0.5f;
            }); break;
            case PopBig: draw(s, 0.7f, 0.95f, [&](float t, float& l, float& r) {
                p += (52 + 240 * ex(t, 0.028f)) * kInvSr;
                const float b0 = dist(fastSin(p) * 2.6f) * ex(t, 0.13f), hz = 500 + 7500 * ex(t, 0.07f);
                l = b0 + a.low(noise(n1), hz) * ex(t, 0.11f) * 0.9f, r = b0 + b.low(noise(n2), hz) * ex(t, 0.11f) * 0.9f;
            }); break;
            case Thud: tone(s, 74, 1.4f, 0.018f, 0.070f, 0.28f, 0.5f, 700, 2.0f, 0.2f); break;
            case Glass: draw(s, 0.9f, 0.55f, [&](float t, float& l, float& r) {  // a handful of little bells: octaves and fifths
                static const float kF[5] = {880, 1318.5f, 1760, 2637, 3520};
                float x = 0, y = 0;
                for (int k = 0; k < 5; ++k) {
                    const float at = t - 0.024f * float((k * 4) % 5);
                    if (at > 0) ((k & 1) ? x : y) += (fastSin(at * kF[k]) + 0.16f * fastSin(at * kF[k] * 2.76f) * ex(at, 0.018f)) * up(at, 0.0015f) * ex(at, 0.23f - 0.03f * float(k)) * (1 - 0.13f * float(k));
                }
                l = x + 0.35f * y, r = y + 0.35f * x;
            }); break;
            case Spark: draw(s, 0.10f, 0.4f, [&](float t, float& l, float& r) { l = a.band(noise(n1), 3100, 0.6f) * ex(t, 0.011f), r = b.band(noise(n2), 3500, 0.6f) * ex(t, 0.011f); }); break;
            case Hurt: draw(s, 0.9f, 0.95f, [&](float t, float& l, float& r) {  // the needle jumps
                p += (60 + 400 * ex(t, 0.05f)) * kInvSr, q += (97 + 150 * ex(t, 0.11f)) * kInvSr;
                const float x = dist((fastSin(p) + 0.5f * (fract(q) * 2 - 1)) * 2.0f) * ex(t, 0.16f);
                const float hz = 700 + 3000 * ex(t, 0.05f);
                l = x + a.band(noise(n1), hz, 0.4f) * ex(t, 0.10f) * 1.0f, r = x + b.band(noise(n2), hz * 1.1f, 0.4f) * ex(t, 0.10f) * 1.0f;
            }); break;
            case Shield: draw(s, 0.5f, 0.6f, [&](float t, float& l, float& r) {
                p += 660 * (1 + 0.5f * sat(t * 9)) * kInvSr;
                const float x = (fastSin(p) + 0.5f * fastSin(p * 2.003f) + 0.3f * fastSin(p * 3.01f)) * ex(t, 0.13f) * up(t, 0.004f);
                l = x, r = x * 0.9f + 0.2f * fastSin(p * 1.5f) * ex(t, 0.1f);
            }); break;
            case Charge: draw(s, 1.2f, 0.7f, [&](float t, float& l, float& r) {  // hype is full: a rising chord
                float x = 0, y = 0;
                static const float kN[4] = {440, 659.3f, 880, 1318.5f};
                for (int k = 0; k < 4; ++k) {
                    const float t0 = 0.075f * float(k);
                    if (t > t0) {
                        const float v = (fastSin((t - t0) * kN[k]) + 0.4f * fastSin((t - t0) * kN[k] * 2.004f)) * ex(t - t0, 0.28f) * up(t - t0, 0.003f);
                        x += v * ((k & 1) ? 0.9f : 0.5f), y += v * ((k & 1) ? 0.5f : 0.9f);
                    }
                }
                l = x, r = y;
            }); break;
            case Boom: draw(s, 1.7f, 1.0f, [&](float t, float& l, float& r) {
                p += (34 + 190 * ex(t, 0.045f)) * kInvSr;
                const float b0 = dist(fastSin(p) * 3.4f) * ex(t, 0.34f), hz = 180 + 6800 * ex(t, 0.13f);
                l = b0 + a.low(noise(n1), hz) * ex(t, 0.30f) * 1.1f, r = b0 + b.low(noise(n2), hz) * ex(t, 0.30f) * 1.1f;
            }); break;
            case Tick2: tone(s, 3100, 0, 0.01f, 0.006f, 0.03f, 0.3f, 6000, 1, 0); break;
            case Toss: draw(s, 0.28f, 0.6f, [&](float t, float& l, float& r) {
                p += (180 + 900 * sat(t / 0.2f)) * kInvSr;
                const float x = fastSin(p) * std::sin(sat(t / 0.28f) * kPi) + a.band(noise(n1), 1200 + 4000 * t, 0.5f) * ex(t, 0.08f);
                l = r = x;
            }); break;
            case Pickup: draw(s, 0.5f, 0.6f, [&](float t, float& l, float& r) {
                const float f = t < 0.07f ? 987.8f : 1318.5f, t0 = t < 0.07f ? t : t - 0.07f;
                p += f * kInvSr;
                const float x = (fastSin(p) + 0.16f * fastSin(p * 3)) * ex(t0, 0.13f) * up(t0, 0.002f);
                l = x, r = x;
            }); break;
            case Deny: tone(s, 150, -0.2f, 0.04f, 0.06f, 0.2f, 0.1f, 500, 2.2f, 0.6f); break;

            case CheerS: crowd(s, 1.7f, 46, 0.7f, 0, 101); break;
            case CheerL: crowd(s, 2.9f, 90, 0.8f, 0, 202); break;
            case Roar: crowd(s, 3.8f, 130, 0.9f, 1, 303); break;
            case Hey: crowd(s, 0.55f, 60, 0.8f, 2, 404); break;
            case Clapping: {
                const int n = int(2.6f * kSr);
                s.l.assign(size_t(n), 0), s.r.assign(size_t(n), 0);
                Rng g(9);
                for (int k = 0; k < 520; ++k) {
                    const int at = int(g.f() * float(n - 1200));
                    const float hz = g.f(800, 2600), w = g.f(0.1f, 1) * g.f(), pan = g.f();
                    Filter2 z;
                    u32 sd = g.next();
                    for (int i = 0; i < 900; ++i) {
                        const float v = z.band(noise(sd), hz, 0.6f) * ex(float(i) * kInvSr, 0.0035f) * w;
                        s.l[size_t(at + i)] += v * (1 - pan), s.r[size_t(at + i)] += v * pan;
                    }
                }
                peakTo(s, 0.6f);
                break;
            }
            case Whistle: draw(s, 0.8f, 0.35f, [&](float t, float& l, float& r) {
                const float u = t / 0.8f, f = 1900 + 1500 * std::sin(minv(u * 2.2f, 1.0f) * kPi * 0.5f) - 900 * maxv(u - 0.6f, 0.0f);
                p += f * kInvSr;
                const float x = (fastSin(p) + a.band(noise(n1), f, 0.9f) * 0.5f) * std::sin(minv(u * 1.02f, 1.0f) * kPi);
                l = x * 0.4f, r = x;
            }); break;
            default: break;
        }
        done_[id].store(!s.l.empty(), std::memory_order_release);  // only now may the sound thread touch it
    }
}

}  // namespace rv::snd
