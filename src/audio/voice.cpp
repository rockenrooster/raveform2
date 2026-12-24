#include "audio/voice.h"

namespace rv::snd {

namespace {

// Smooths the corners of saws and pulses so they do not fold back (a polynomial band-limited step), four copies at once.
inline f4 blep(f4 t, f4 dt) {
    const f4 a = t / dt, b = (t - 1) / dt;
    const f4 lo = a + a - a * a - 1, hi = b * b + b + b + 1;
    return pick(t < dt, lo, pick(t > 1 - dt, hi, f4{}));
}
inline f4 wrap(f4 x) { return x - pick(x >= set1(1), set1(1), f4{}); }

inline f4 osc(Wave w, f4 ph, f4 inc, float pw) {
    switch (w) {
        case Wave::Saw: return 2 * ph - 1 - blep(ph, inc);
        case Wave::Square: {
            const f4 q = wrap(ph + (1 - pw));
            return pick(ph < set1(pw), set1(1), set1(-1)) + blep(ph, inc) - blep(q, inc) - (2 * pw - 1);
        }
        case Wave::Tri: {
            const f4 t = 4 * ph - 2;
            const f4 a = pick(t < f4{}, -t, t) - 1;
            return a * 1.0f;
        }
        default: {
            f4 x = ph - 0.5f;
            const f4 ax = pick(x < f4{}, -x, x);
            x = x * (8 - 16 * ax);
            const f4 b = pick(x < f4{}, -x, x);
            return -(x * (0.775f + 0.225f * b));
        }
    }
}

struct BodyModes { int n; const float* r; const float* g; const float* d; };
const float kBellR[] = {0.5f, 1.0f, 1.19f, 1.5f, 2.0f, 2.51f, 2.66f, 3.01f, 4.1f, 5.43f, 6.79f, 8.21f}, kBellG[] = {0.5f, 0.9f, 0.6f, 0.35f, 0.8f, 0.25f, 0.3f, 0.25f, 0.2f, 0.14f, 0.09f, 0.06f},
            kBellD[] = {1.3f, 1, 0.8f, 0.65f, 0.55f, 0.4f, 0.36f, 0.3f, 0.22f, 0.16f, 0.12f, 0.09f};
const float kBarR[] = {1.0f, 3.99f, 9.6f, 17.2f, 2.0f, 6.1f}, kBarG[] = {1.0f, 0.36f, 0.14f, 0.05f, 0.08f, 0.06f}, kBarD[] = {1.0f, 0.32f, 0.12f, 0.06f, 0.5f, 0.2f};
const float kPlateR[] = {1.0f, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f, 3.16f, 3.50f, 3.60f, 3.65f, 4.06f, 4.15f, 4.6f, 5.1f, 5.6f, 6.3f},
            kPlateG[] = {0.9f, 0.7f, 0.6f, 0.5f, 0.45f, 0.4f, 0.36f, 0.33f, 0.3f, 0.28f, 0.25f, 0.22f, 0.2f, 0.18f, 0.15f, 0.12f},
            kPlateD[] = {1, 0.9f, 0.8f, 0.75f, 0.7f, 0.66f, 0.6f, 0.56f, 0.52f, 0.5f, 0.45f, 0.42f, 0.38f, 0.33f, 0.3f, 0.25f};
const float kGlassR[] = {1.0f, 2.32f, 4.25f, 6.63f, 9.38f, 12.2f, 1.003f, 2.327f}, kGlassG[] = {1.0f, 0.55f, 0.34f, 0.2f, 0.12f, 0.07f, 0.7f, 0.3f},
            kGlassD[] = {1.0f, 0.75f, 0.5f, 0.33f, 0.22f, 0.15f, 1.0f, 0.7f};
const float kPanR[] = {1.0f, 2.0f, 3.0f, 4.02f, 5.03f, 1.01f, 2.02f, 6.1f}, kPanG[] = {1.0f, 0.75f, 0.35f, 0.28f, 0.12f, 0.35f, 0.3f, 0.07f},
            kPanD[] = {1.0f, 0.8f, 0.45f, 0.35f, 0.25f, 0.9f, 0.6f, 0.2f};
// A piano's string: partials a little sharp of whole numbers, each doubled by a neighbour string that beats against it.
const float kKeyR[] = {1.0f, 2.001f, 3.004f, 4.009f, 5.018f, 6.03f, 7.05f, 8.075f, 9.1f, 10.14f, 11.2f, 12.3f, 1.0013f, 2.0035f, 3.007f, 4.013f, 5.024f, 6.04f, 14.5f, 16.8f},
            kKeyG[] = {1.0f, 0.72f, 0.60f, 0.42f, 0.36f, 0.22f, 0.06f, 0.16f, 0.13f, 0.10f, 0.08f, 0.06f, 0.75f, 0.5f, 0.42f, 0.28f, 0.22f, 0.14f, 0.05f, 0.03f},
            kKeyD[] = {1.0f, 0.85f, 0.70f, 0.56f, 0.46f, 0.37f, 0.3f, 0.25f, 0.2f, 0.17f, 0.14f, 0.12f, 1.1f, 0.9f, 0.72f, 0.56f, 0.46f, 0.36f, 0.08f, 0.06f};
const BodyModes kBodies[] = {{12, kBellR, kBellG, kBellD}, {6, kBarR, kBarG, kBarD}, {16, kPlateR, kPlateG, kPlateD}, {8, kGlassR, kGlassG, kGlassD}, {8, kPanR, kPanG, kPanD}, {20, kKeyR, kKeyG, kKeyD}};

// Vowels: five formants, their widths and strengths. 0 aa, 1 eh, 2 ee, 3 oh, 4 oo, 5 ah (soft).
const float kVowF[6][5] = {{800, 1150, 2900, 3900, 4950}, {530, 1840, 2480, 3500, 4950}, {310, 2250, 2900, 3700, 4950}, {450, 800, 2830, 3800, 4950}, {325, 700, 2700, 3800, 4950}, {680, 1220, 2600, 3500, 4700}};
const float kVowG[6][5] = {{1, 0.50f, 0.045f, 0.10f, 0.02f}, {1, 0.35f, 0.18f, 0.06f, 0.02f}, {1, 0.26f, 0.20f, 0.10f, 0.03f}, {1, 0.36f, 0.05f, 0.05f, 0.01f}, {1, 0.20f, 0.03f, 0.03f, 0.01f}, {1, 0.42f, 0.09f, 0.07f, 0.02f}};
const float kVowW[5] = {80, 95, 125, 150, 200};

}  // namespace

void Voice::start(const Patch& patch, float midi, float velocity, float pan, float lengthSec, float fromMidi, Line* str) {
    p = &patch;
    on = held = true, going = false;
    age = 0;
    note = midi, from = patch.glide > 0 && fromMidi > 0 ? fromMidi : midi;
    vel = velocity, level = 1;
    len = lengthSec > 0 ? lengthSec * kSr / float(kBlock) : 1e9f;
    const float an = (clampv(pan, -1.0f, 1.0f) + 1) * 0.25f * kPi;
    panL = std::cos(an) * 1.2f, panR = std::sin(an) * 1.2f;
    amp = Env{}, fil = Env{};
    amp.set(patch.a, patch.d, patch.s, patch.r);
    fil.set(patch.fa, patch.fd, patch.fs, patch.fr);
    amp.on(), fil.on();
    gNow = 0;
    pEnv = 1;
    lfo = 0;
    seed = seed * 69069u + u32(midi * 1000) + 12345u;
    f1.clear(), f2.clear();
    switch (patch.kind) {
        case Kind::Analog: {
            const int n = clampv(patch.uni, 1, 8);
            const float each = 1 / std::sqrt(float(n));
            for (int i = 0; i < 8; ++i) {
                const float x = n > 1 ? float(i % n) / float(n - 1) * 2 - 1 : 0;       // -1..1 across the copies
                const float pos = n > 1 ? ((i & 1) ? -std::fabs(x) : std::fabs(x)) * patch.spread : 0;
                const float a2 = (pos + 1) * 0.25f * kPi;
                const bool live = i < n;
                ph[i / 4][i % 4] = live ? (n > 1 ? 0.5f + 0.5f * noise(seed) : 0.0f) : 0;
                ph2[i / 4][i % 4] = live ? 0.5f + 0.5f * noise(seed) : 0;
                gl[i / 4][i % 4] = live ? std::cos(a2) * 1.414f * each : 0;
                gr[i / 4][i % 4] = live ? std::sin(a2) * 1.414f * each : 0;
            }
            subPh = 0;
            break;
        }
        case Kind::Fm:
            for (int i = 0; i < 4; ++i) op[i] = 0, opEnv[i] = 1, opDec[i] = std::exp(-float(kBlock) * kInvSr / maxv(patch.dec[i], 0.002f));
            fb = 0;
            break;
        case Kind::Modal: {
            const BodyModes& b = kBodies[clampv(patch.body, 0, 5)];
            const float hz = midiHz(midi);
            modes = 0;
            for (int i = 0; i < 24; ++i) {
                float r = 0, g = 0, dcy = 1;
                if (i < b.n) {
                    r = b.r[i] * hz, g = b.g[i], dcy = b.d[i];
                    if (i) g *= std::pow(patch.bright * 2, 0.35f * (b.r[i] - 1));
                    if (r > 19000) g = 0, r = 1000;
                    modes = i + 1;
                } else {
                    r = 1000;
                }
                const float t60 = patch.ring * dcy * std::pow(clampv(440.0f / hz, 0.25f, 3.0f), 0.45f);
                const float rad = std::exp(-6.9f / (maxv(t60, 0.01f) * kSr)), w = kTau * r * kInvSr;
                c1[i / 4][i % 4] = 2 * rad * std::cos(w), c2[i / 4][i % 4] = -rad * rad;
                const float side = (i % 3 == 0) ? 0.0f : ((i & 1) ? 0.35f : -0.35f);
                mg[i / 4][i % 4] = g * std::sin(w) * (1 - side), mr[i / 4][i % 4] = g * std::sin(w) * (1 + side);
                y1[i / 4][i % 4] = y2[i / 4][i % 4] = 0;
            }
            hit = int(kSr * (0.0006f + 0.004f * (1 - patch.strike)));
            hitLp = 0;
            break;
        }
        case Kind::String: {
            line = str;
            period = kSr / midiHz(midi);
            lp = 0;
            if (line) {
                line->clear();
                const int n = int(period);
                float z = 0;
                const float bright = minv(0.15f + 0.8f * patch.bright * (0.5f + 0.5f * velocity), 0.97f);
                for (int i = 0; i < n + 2; ++i) {
                    z += (noise(seed) - z) * bright;
                    line->put(z);
                }
                // Where the string is plucked: a comb.
                const int c = maxv(1, int(float(n) * patch.pick));
                for (int i = 0; i < n; ++i) line->d[(line->w - 1 - i) & line->mask] -= 0.8f * line->d[(line->w - 1 - i - c) & line->mask];
                float mean = 0;
                for (int i = 0; i < n; ++i) mean += line->d[(line->w - 1 - i) & line->mask] / float(n);
                for (int i = 0; i < n + 2; ++i) line->d[(line->w - 1 - i) & line->mask] -= mean;  // (no blocker in the loop: it would sharpen the note)
            }
            break;
        }
        case Kind::Vox:
            for (int i = 0; i < 3; ++i) vph[i] = 0.5f + 0.5f * noise(seed), vibPh[i] = 0.5f + 0.5f * noise(seed);
            vow = 0;
            for (int i = 0; i < 2; ++i) fa[i] = fb2[i] = f4{};
            break;
    }
}

void Voice::run(float* l, float* r, double beat, float cutMul, float bend) {
    if (!on) return;
    ++age;
    if (held && float(age) > len) stop();
    f4 out[kBlock];
    switch (p->kind) {
        case Kind::Analog: runAnalog(out, beat, cutMul, bend); break;
        case Kind::Fm: runFm(out, bend); break;
        case Kind::Modal: runModal(out); break;
        case Kind::String: runString(out, bend); break;
        case Kind::Vox: runVox(out, bend); break;
    }
    if (!(std::fabs(out[kBlock - 1][0]) + std::fabs(out[kBlock - 1][1]) < 60)) {  // it runs wild (or is no number any more): out with it, unheard
        on = false;
        return;
    }
    const float e = amp.next();
    float target = e * vel * level * p->gain;
    if (p->lfoAmp > 0) target *= 1 - p->lfoAmp * (0.5f + 0.5f * fastSin(p->lfoBeats > 0 ? float(fract(beat / double(p->lfoBeats))) : lfo));
    const float step = (target - gNow) * (1.0f / kBlock);
    float g = gNow;
    for (int i = 0; i < kBlock; ++i) {
        g += step;
        l[i] += out[i][0] * g * panL;
        r[i] += out[i][1] * g * panR;
    }
    gNow = target;
    if (amp.s == Env::Off) on = false;
}

void Voice::runAnalog(f4* out, double beat, float cutMul, float bend) {
    const Patch& P = *p;
    const float t = float(age * kBlock) * kInvSr;
    float n = note + bend;
    if (P.glide > 0) from = lerp(note, from, std::exp(-float(kBlock) * kInvSr / (P.glide * 0.4f))), n = from + bend;
    if (P.pitchAmt != 0) pEnv *= std::exp(-float(kBlock) * kInvSr / maxv(P.pitchTime * 0.35f, 1e-4f)), n += P.pitchAmt * pEnv;
    const float lfoIn = P.lfoDelay > 0 ? sat((t - P.lfoDelay) / 0.25f) : 1;
    float L = 0;
    if (P.lfoBeats > 0) L = fastSin(float(fract(beat / double(P.lfoBeats)))) * lfoIn;
    else if (P.lfoHz > 0) lfo += P.lfoHz * float(kBlock) * kInvSr, L = fastSin(lfo) * lfoIn;
    n += P.lfoPitch * L;
    const float hz = midiHz(n);
    const int cnt = clampv(P.uni, 1, 8);
    for (int i = 0; i < 8; ++i) {
        const float x = cnt > 1 ? float(i % cnt) / float(cnt - 1) * 2 - 1 : 0;
        const float det = std::exp2(x * (0.8f + 0.2f * std::fabs(x)) * P.detune * (0.5f / 12));
        inc[i / 4][i % 4] = minv(hz * det * kInvSr, 0.45f);
        inc2[i / 4][i % 4] = minv(hz * (2 - det) * std::exp2(float(P.semi2) / 12) * kInvSr, 0.45f);
    }
    subInc = hz * 0.5f * kInvSr;
    const float fe = fil.next();
    const float cut = P.cut * std::exp2((note - 60) / 12 * P.track + P.envAmt * fe * (0.55f + 0.45f * vel) + P.lfoCut * L) * cutMul;
    f1.set(cut, P.res);
    if (P.filt == Filt::Low24) f2.set(cut * 1.0f, P.res * 0.35f);
    const float dr = 1 + P.drive * 5, dg = 1 / (0.6f + 0.4f * dr);
    const int vecs = cnt > 4 ? 2 : 1;
    for (int s = 0; s < kBlock; ++s) {
        f4 L4{}, R4{};
        for (int v = 0; v < vecs; ++v) {
            ph[v] = wrap(ph[v] + inc[v]);
            f4 o = osc(P.wave, ph[v], inc[v], P.pw);
            if (P.mix2 > 0) {
                ph2[v] = wrap(ph2[v] + inc2[v]);
                o = o * (1 - P.mix2) + osc(P.wave2, ph2[v], inc2[v], P.pw) * P.mix2;
            }
            L4 += o * gl[v];
            R4 += o * gr[v];
        }
        float a = sum(L4), b = sum(R4);
        if (P.sub > 0) {
            subPh += subInc;
            if (subPh >= 1) subPh -= 1;
            const float q = fastSin(subPh) * P.sub * 1.4f;
            a += q, b += q;
        }
        if (P.noise > 0) a += noise(seed) * P.noise, b += noise(seed) * P.noise;
        f4 x{a, b, 0, 0};
        if (P.drive > 0) x = softClip(x * dr) * dg;
        switch (P.filt) {
            case Filt::Low12: x = f1.low(x); break;
            case Filt::Low24: x = f2.low(f1.low(x)); break;
            case Filt::Band: x = f1.band(x) * 1.6f; break;
            case Filt::High: x = f1.high(x); break;
        }
        out[s] = x * 0.5f;
    }
}

void Voice::runFm(f4* out, float bend) {
    const Patch& P = *p;
    float n = note + bend;
    if (P.pitchAmt != 0) pEnv *= std::exp(-float(kBlock) * kInvSr / maxv(P.pitchTime * 0.35f, 1e-4f)), n += P.pitchAmt * pEnv;
    if (P.lfoHz > 0) lfo += P.lfoHz * float(kBlock) * kInvSr, n += P.lfoPitch * fastSin(lfo);
    const float hz = midiHz(n) * kInvSr;
    float lv[4], lv1[4];
    for (int i = 0; i < 4; ++i) {
        opInc[i] = hz * P.ratio[i];
        lv[i] = P.level[i] * opEnv[i] * (i ? 0.45f + 0.55f * vel : 1.0f);
        if (i) opEnv[i] *= opDec[i];
        lv1[i] = P.level[i] * opEnv[i] * (i ? 0.45f + 0.55f * vel : 1.0f);
        lv1[i] = (lv1[i] - lv[i]) * (1.0f / kBlock);
    }
    for (int s = 0; s < kBlock; ++s) {
        for (int i = 0; i < 4; ++i) {
            op[i] += opInc[i];
            op[i] -= std::floor(op[i]);
            lv[i] += lv1[i];
        }
        const float d = fastSin(op[3] + fb * P.feedback);
        fb = d;
        const float c = fastSin(op[2] + d * lv[3]);
        float a, b;
        if (P.par) {
            a = fastSin(op[0] + c * lv[2]);
            b = fastSin(op[1] + d * lv[3] * 0.7f) * lv[1];
            out[s] = f4{(a + b * 0.8f) * 0.5f, (a * 0.8f + b) * 0.5f, 0, 0};
        } else {
            b = fastSin(op[1] + c * lv[2]);
            a = fastSin(op[0] + b * lv[1]);
            out[s] = f4{a * 0.55f, a * 0.55f, 0, 0};
        }
    }
}

void Voice::runModal(f4* out) {
    const int vecs = (modes + 3) / 4;
    const float hardness = minv(0.12f + 0.85f * p->bright * (0.4f + 0.6f * vel), 0.97f);  // (at 2 the hammer would swing itself up)
    for (int s = 0; s < kBlock; ++s) {
        float x = 0;
        if (hit > 0) {
            --hit;
            hitLp += (noise(seed) * 0.8f + 0.5f - hitLp) * hardness;
            x = hitLp * 0.55f;
        }
        const f4 in = set1(x);
        f4 L{}, R{};
        for (int v = 0; v < vecs; ++v) {
            const f4 y = c1[v] * y1[v] + c2[v] * y2[v] + in;
            y2[v] = y1[v];
            y1[v] = y;
            L += y * mg[v];
            R += y * mr[v];
        }
        out[s] = f4{sum(L) * 0.32f, sum(R) * 0.32f, 0, 0};
    }
}

void Voice::runString(f4* out, float bend) {
    if (!line) {
        for (int s = 0; s < kBlock; ++s) out[s] = f4{};
        return;
    }
    const float per = period * std::exp2(-bend / 12);
    const float k = 1 - 0.75f * p->damp * (0.6f + 0.4f * clampv(period / 200, 0.0f, 1.0f));
    const float loss = std::exp(-6.9f * per / (maxv(p->ring, 0.05f) * kSr));
    const float back = per - (1 - k) / k;  // the damping filter's own delay is part of the string's length
    for (int s = 0; s < kBlock; ++s) {
        const float x = line->at(back);
        lp += (x - lp) * k;
        const float y = lp * loss;
        line->put(y);
        // A little of the body: the string heard at two places.
        const float w = line->at(per * 0.37f);
        out[s] = f4{(y + 0.35f * w) * 1.1f, (y - 0.35f * w) * 1.1f, 0, 0};
    }
}

void Voice::runVox(f4* out, float bend) {
    const Patch& P = *p;
    const float t = float(age * kBlock) * kInvSr;
    vow = 1 - std::exp(-t / maxv(P.vowelTime, 0.005f));
    const float v = lerp(P.vowel0, P.vowel1, vow);
    const int v0 = clampv(int(v), 0, 5), v1 = minv(v0 + 1, 5);
    const float vf = v - float(v0);
    for (int i = 0; i < 5; ++i) {
        const float f = lerp(kVowF[v0][i], kVowF[v1][i], vf) * P.size;
        const float g = tanCut(f), q = 1.3f * kVowW[i] / f, a = 1 / (1 + g * (g + q));
        fg[i / 4][i % 4] = g, fk[i / 4][i % 4] = q, fw[i / 4][i % 4] = a;
        famp[i / 4][i % 4] = lerp(kVowG[v0][i], kVowG[v1][i], vf) * q * (i ? 1.6f : 1.0f) * ((i & 1) ? -1.0f : 1.0f);
    }
    for (int i = 5; i < 8; ++i) fg[1][i % 4] = 0, fk[1][i % 4] = 1, fw[1][i % 4] = 0, famp[1][i % 4] = 0;
    const float vin = sat((t - 0.12f) / 0.35f) * P.vib;
    float in[3];
    for (int i = 0; i < 3; ++i) {
        vibPh[i] += (5.1f + 0.4f * float(i)) * float(kBlock) * kInvSr;
        in[i] = midiHz(note + bend + vin * fastSin(vibPh[i]) + (float(i) - 1) * 0.10f - 0.6f * std::exp(-t * 30)) * kInvSr;
    }
    for (int s = 0; s < kBlock; ++s) {
        float src = 0, sd = 0;
        for (int i = 0; i < 3; ++i) {  // three singers; the folds open slowly and snap shut
            vph[i] += in[i];
            if (vph[i] >= 1) vph[i] -= 1;
            const float x = vph[i];
            const float o = x < 0.62f ? x * x * (0.62f - x) * 16.8f : 0;
            const float w = o - 0.155f - (x >= 0.60f && x < 0.66f ? 0.9f * (1 - std::fabs(x - 0.63f) * 33.3f) : 0.0f);
            src += w;
            sd += w * (float(i) - 1);
        }
        src = src * 0.8f + noise(seed) * P.breath;
        f4 sum4{};
        for (int k = 0; k < 2; ++k) {
            const f4 x = set1(src) - fb2[k];
            const f4 a = fw[k] * (fa[k] + fg[k] * x);
            const f4 b = fb2[k] + fg[k] * a;
            fa[k] = 2 * a - fa[k];
            fb2[k] = 2 * b - fb2[k];
            sum4 += a * famp[k];
        }
        const float y = sum(sum4) * 1.9f;
        out[s] = f4{y + sd * 0.02f, y - sd * 0.02f, 0, 0};
    }
}

}  // namespace rv::snd
