#include "audio/fx.h"

namespace rv::snd {

void Reverb::init(float size, float seconds, float dampHz, float lowHz, float preMs) {
    static const float kLen[8] = {1423, 1637, 1811, 1997, 2239, 2459, 2731, 2999};
    static const int kAp[4] = {241, 379, 571, 797};
    for (int i = 0; i < 8; ++i) {
        len_[i] = kLen[i] * size;
        d_[i].init(int(len_[i]) + 64);
        fb_[i] = std::exp(-6.9f * len_[i] / (seconds * kSr));
        wob_[i] = float(i) * 0.137f;
    }
    for (int i = 0; i < 4; ++i) ap_[i].init(int(float(kAp[i]) * minv(size, 1.6f)) + 8);
    preLen_ = preMs * 0.001f * kSr;
    pre_[0].init(int(preLen_) + 8), pre_[1].init(int(preLen_) + 8);
    cl_ = 1 - std::exp(-kTau * dampHz * kInvSr);
    ch_ = 1 - std::exp(-kTau * lowHz * kInvSr);
}

void Reverb::clear() {
    for (Line& l : d_) l.clear();
    for (Line& l : ap_) l.clear();
    for (Line& l : pre_) l.clear();
    lp_[0] = lp_[1] = hp_[0] = hp_[1] = f4{};
}

void Reverb::run(const St& in, St& out) {
    float rd[8];
    for (int i = 0; i < 8; ++i) {
        wob_[i] += (0.11f + 0.037f * float(i)) * float(kBlock) * kInvSr;
        rd[i] = len_[i] + 9.0f * fastSin(wob_[i]);
    }
    const f4 fa{fb_[0], fb_[1], fb_[2], fb_[3]}, fb{fb_[4], fb_[5], fb_[6], fb_[7]};
    static const int kApL[4] = {241, 379, 571, 797};
    for (int s = 0; s < kBlock; ++s) {
        pre_[0].put(in.l[s]), pre_[1].put(in.r[s]);
        float x = pre_[0].at(int(preLen_)), y = pre_[1].at(int(preLen_));
        for (int i = 0; i < 4; ++i) {  // two allpasses a channel, crossing over
            float& v = (i & 1) ? y : x;
            const float z = ap_[i].at(minv(kApL[i], ap_[i].mask - 2));
            const float w = v + z * 0.62f;
            ap_[i].put(w);
            v = z - w * 0.62f;
        }
        f4 a{d_[0].at(rd[0]), d_[1].at(rd[1]), d_[2].at(rd[2]), d_[3].at(rd[3])}, b{d_[4].at(rd[4]), d_[5].at(rd[5]), d_[6].at(rd[6]), d_[7].at(rd[7])};
        out.l[s] += (a[0] - a[2] + b[1] - b[3] + 0.6f * (a[1] + b[0])) * 0.36f;
        out.r[s] += (a[1] - a[3] + b[0] - b[2] + 0.6f * (a[0] + b[1])) * 0.36f;
        lp_[0] += (a - lp_[0]) * cl_, lp_[1] += (b - lp_[1]) * cl_;
        hp_[0] += (lp_[0] - hp_[0]) * ch_, hp_[1] += (lp_[1] - hp_[1]) * ch_;
        a = (lp_[0] - hp_[0]) * fa, b = (lp_[1] - hp_[1]) * fb;
        // Hadamard, by sums and differences.
        const f4 p = a + b, q = a - b;
        const f4 p1{p[0] + p[2], p[1] + p[3], p[0] - p[2], p[1] - p[3]}, q1{q[0] + q[2], q[1] + q[3], q[0] - q[2], q[1] - q[3]};
        const f4 m{p1[0] + p1[1], p1[0] - p1[1], p1[2] + p1[3], p1[2] - p1[3]}, n{q1[0] + q1[1], q1[0] - q1[1], q1[2] + q1[3], q1[2] - q1[3]};
        for (int i = 0; i < 4; ++i) {
            d_[i].put(m[i] * 0.353553f + ((i & 1) ? y : x) * 0.5f);
            d_[i + 4].put(n[i] * 0.353553f + ((i & 1) ? -x : y) * 0.5f);
        }
    }
}

void Echo::run(const St& in, St& out) {
    lp_.hz(5200), hp_.hz(260);
    for (int s = 0; s < kBlock; ++s) {
        nl_ += (tl_ - nl_) * 0.0004f, nr_ += (tr_ - nr_) * 0.0004f;
        const float a = a_.at(nl_), b = b_.at(nr_);
        const f4 y = hp_.high(lp_.low(f4{a, b, 0, 0}));
        a_.put(softClip((in.l[s] + in.r[s]) * 0.5f + y[1] * feedback));  // it crosses over each time
        b_.put(softClip(y[0] * 0.92f));
        out.l[s] += y[0];
        out.r[s] += y[1];
    }
}

void Chorus::run(St& x, float depth) {
    if (depth <= 0.001f) return;
    ph_ += 0.31f * float(kBlock) * kInvSr;
    const float d1 = 520 + 190 * fastSin(ph_), d2 = 610 + 190 * fastSin(ph_ + 0.27f), d3 = 390 + 140 * fastSin(ph_ * 1.37f + 0.5f);
    for (int s = 0; s < kBlock; ++s) {
        a_.put(x.l[s]), b_.put(x.r[s]);
        const float a = a_.at(d1), b = b_.at(d2), c = a_.at(d3) + b_.at(d3);
        x.l[s] = x.l[s] * (1 - 0.3f * depth) + (a + 0.45f * c) * 0.6f * depth;
        x.r[s] = x.r[s] * (1 - 0.3f * depth) + (b - 0.45f * c) * 0.6f * depth;
    }
}

Isolator::Isolator() {
    for (int i = 0; i < 2; ++i) {
        l_[i].set(180, 0.30f), h_[i].set(180, 0.30f);  // two Butterworths make the steep, flat-summing edge
        m_[i].set(2600, 0.30f), t_[i].set(2600, 0.30f);
    }
}

void Isolator::run(St& x, const float to[3], float ms) {
    if (std::fabs(g_[0] - 1) + std::fabs(g_[1] - 1) + std::fabs(g_[2] - 1) < 1e-4f && to[0] == 1 && to[1] == 1 && to[2] == 1) return;
    const float c = 1 - std::exp(-1 / (maxv(ms, 0.5f) * 0.3f * 0.001f * kSr));
    for (int s = 0; s < kBlock; ++s) {
        for (int i = 0; i < 3; ++i) g_[i] += (to[i] - g_[i]) * c;
        const f4 v{x.l[s], x.r[s], 0, 0};
        const f4 lo = l_[1].low(l_[0].low(v)), rest = h_[1].high(h_[0].high(v));
        const f4 mid = m_[1].low(m_[0].low(rest)), hi = t_[1].high(t_[0].high(rest));
        const f4 y = lo * g_[0] + mid * g_[1] + hi * g_[2];
        x.l[s] = y[0], x.r[s] = y[1];
    }
}

void Glue::run(St& x, float th, float ratio, float atk, float rel, float make) {
    key_.hz(110);
    float pk = 0;
    for (int s = 0; s < kBlock; ++s) {
        const f4 k = key_.high(f4{x.l[s], x.r[s], 0, 0});
        pk = maxv(pk, maxv(std::fabs(k[0]) , std::fabs(k[1])));
    }
    const float db = 6.0206f * std::log2(maxv(pk, 1e-5f)), over = maxv(db - th, 0.0f) * (1 - 1 / ratio);
    const float c = 1 - std::exp(-float(kBlock) * kInvSr / ((over > env_ ? atk : rel) * 0.001f));
    const float g0 = dbGain(make - env_);
    env_ += (over - env_) * c;
    const float g1 = dbGain(make - env_), st = (g1 - g0) / float(kBlock);
    float g = g0;
    for (int s = 0; s < kBlock; ++s) g += st, x.l[s] *= g, x.r[s] *= g;
}

void Limiter::run(St& x, float ceil) {
    for (int s = 0; s < kBlock; ++s) {
        const float pk = maxv(std::fabs(x.l[s]), std::fabs(x.r[s]));
        hold_[at_] = pk > ceil ? ceil / pk : 1;
        at_ = (at_ + 1) % kLook;
        float want = 1;
        for (float h : hold_) want = minv(want, h);
        g_ += (want - g_) * (want < g_ ? 0.055f : 0.00035f);
        if (g_ > want) g_ = minv(g_, want + (g_ - want) * 0.9f);
        a_.put(x.l[s]), b_.put(x.r[s]);
        const float l = a_.at(kLook) * g_, r = b_.at(kLook) * g_;
        x.l[s] = clampv(l, -ceil, ceil), x.r[s] = clampv(r, -ceil, ceil);
        least = minv(least, g_);
    }
}

}  // namespace rv::snd
