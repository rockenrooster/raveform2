#pragma once
// STYLUS, the sound engine's workbench: four-wide floats, filters, envelopes, delay lines, saturation. 48 kHz stereo.

#include <cmath>
#include <cstring>

#include "core/math.h"

namespace rv::snd {

constexpr float kSr = 48000.0f, kInvSr = 1.0f / 48000.0f;
constexpr int kBlock = 32;  // control changes and events land on this grid (0.67 ms)

typedef float f4 __attribute__((vector_size(16)));
typedef int i4 __attribute__((vector_size(16)));

inline f4 set1(float x) { return f4{x, x, x, x}; }
inline f4 pick(i4 m, f4 a, f4 b) { return (f4)(((i4)a & m) | ((i4)b & ~m)); }
inline float sum(f4 v) { return v[0] + v[1] + v[2] + v[3]; }
inline f4 vmin(f4 a, f4 b) { return pick(a < b, a, b); }
inline f4 vmax(f4 a, f4 b) { return pick(a > b, a, b); }

// Fast functions good to about 1e-4: enough for sound, cheap enough for every sample.
inline float fastSin(float turns) {  // sine of a phase in turns, any value
    float x = turns - std::floor(turns + 0.5f);
    x = x * (8.0f - 16.0f * (x < 0 ? -x : x));
    return x * (0.775f + 0.225f * (x < 0 ? -x : x));
}
inline float pow2(float x) { return std::exp2(x); }
inline float midiHz(float n) { return 440.0f * std::exp2((n - 69.0f) * (1.0f / 12)); }
inline float dbGain(float db) { return std::exp2(db * 0.1660964f); }
inline float softClip(float x) {  // smooth to +-1
    x = clampv(x, -3.0f, 3.0f);
    return x * (27 + x * x) / (27 + 9 * x * x);
}
inline f4 softClip(f4 x) {
    x = vmin(vmax(x, set1(-3)), set1(3));
    const f4 q = x * x;
    return x * (27 + q) / (27 + 9 * q);
}
inline float tanCut(float hz) {  // the state variable filter's coefficient
    const float w = clampv(hz, 12.0f, 21500.0f) * (kPi * kInvSr);
    const float w2 = w * w;
    return w * (1 + w2 * (0.3333314f + w2 * (0.1333924f + w2 * (0.0533741f + w2 * (0.0245651f + w2 * (0.0029f + w2 * 0.0095f))))));
}

// A zero-delay state variable filter, two channels in two lanes.
struct Svf {
    f4 a{}, b{};
    float g = 0.1f, k = 1, a1 = 1, a2 = 0, a3 = 0;
    void set(float hz, float res) {  // res 0..1
        g = tanCut(hz);
        k = 2 - 1.96f * clampv(res, 0.0f, 1.0f);
        a1 = 1 / (1 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void tick(f4 x, f4& lp, f4& bp) {
        const f4 v3 = x - b, v1 = a1 * a + a2 * v3, v2 = b + a2 * a + a3 * v3;
        a = 2 * v1 - a;
        b = 2 * v2 - b;
        lp = v2;
        bp = v1;
    }
    f4 low(f4 x) { f4 l, m; tick(x, l, m); return l; }
    f4 high(f4 x) { f4 l, m; tick(x, l, m); return x - k * m - l; }
    f4 band(f4 x) { f4 l, m; tick(x, l, m); return m * k; }
    void clear() { a = b = f4{}; }
};

struct Pole {  // one pole, two channels
    f4 z{};
    float c = 0.1f;
    void hz(float f) { c = 1 - std::exp(-kTau * f * kInvSr); }
    f4 low(f4 x) { z += (x - z) * c; return z; }
    f4 high(f4 x) { return x - low(x); }
};

struct Shelf {  // a gentle tilt of the lows or highs
    Pole p;
    float g = 0;
    void set(float hz, float db) { p.hz(hz), g = dbGain(db) - 1; }
    f4 lows(f4 x) { return x + p.low(x) * g; }
    f4 highs(f4 x) { return x + (x - p.low(x)) * g; }
};

// Attack, decay, sustain, release with natural curves; one value a control block.
struct Env {
    enum S : u8 { Off, Attack, Decay, Release } s = Off;
    float v = 0, a = 1, d = 0.01f, sus = 1, r = 0.01f;
    static float rate(float seconds) { return 1 - std::exp(-float(kBlock) * kInvSr / maxv(seconds * 0.28f, 1e-4f)); }
    void set(float A, float D, float S_, float R) { a = float(kBlock) * kInvSr / maxv(A, 0.0007f), d = rate(D), sus = S_, r = rate(R); }
    void on() { s = Attack; }
    void off() { if (s != Off) s = Release; }
    float next() {
        switch (s) {
            case Attack: v += a; if (v >= 1) v = 1, s = Decay; break;
            case Decay: v += (sus - v) * d; if (v < 1e-4f && sus < 1e-4f) v = 0, s = Off; break;
            case Release: v += (0 - v) * r; if (v < 1e-4f) v = 0, s = Off; break;
            default: break;
        }
        return v;
    }
};

struct Line {  // a delay line, one channel
    float* d = nullptr;
    int mask = 0, w = 0;
    void init(int atLeast) {
        int n = 1;
        while (n < atLeast + 4) n <<= 1;
        d = new float[size_t(n)]();
        mask = n - 1;
    }
    void put(float x) { d[w & mask] = x, ++w; }
    float at(int back) const { return d[(w - back) & mask]; }
    float at(float back) const {
        const int i = int(back);
        const float f = back - float(i);
        return at(i) * (1 - f) + at(i + 1) * f;
    }
    void clear() { std::memset(d, 0, size_t(mask + 1) * 4); }
};

inline float noise(u32& s) {
    s = s * 1664525u + 1013904223u;
    return float(i32(s)) * (1.0f / 2147483648.0f);
}

}  // namespace rv::snd
