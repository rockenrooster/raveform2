// Every model of the game, as distance fields. Forward is +x, up +y, metres. Surfaces: chrome shells, glowing hearts.
#include <cstdio>
#include <cstring>

#include "forge/models.h"
#include "forge/sdf.h"

namespace rv {

using namespace sdf;

namespace {

const Mat Chrome{1.0f, 0.08f, 0, 0};
const Mat Satin{1.0f, 0.34f, 0, 0};
const Mat Rubber{0.15f, 0.75f, 0, 0};
const Mat Heart{0.0f, 0.35f, 1.0f, 1.0f};
const Mat Trim{1.0f, 0.12f, 0.0f, 0.85f};
const Mat Enamel{0.1f, 0.18f, 0.0f, 1.0f};

inline Hit H(float d, const Mat& m) { return {d, m}; }

// ---- The ship: the first game's dart (swept, notched behind, a diamond for a heart, its edges burning), built as a starfighter. The nose is split
// like a tuning fork, for every shot is a note; two claws in front, two blades behind that float beside the hull and move with the music, three
// engines. Nothing on it is a wing with a tail: the owner wants no airplane.
struct Face {
    V3 n;
    float d;
};
Face face(V3 a, V3 b, V3 c, V3 inside) {
    V3 n = norm(cross(b - a, c - a));
    float d = dot(n, a);
    if (dot(n, inside) > d) n = n * -1.0f, d = -d;
    return {n, d};
}
// A cut stone: its faces, and its edges, which are flat and burn (`w`: half as wide as they are). Two faces that hardly turn share no edge.
Hit stone(V3 p, const Face* f, int n, float w) {
    int i = 0, j = 0;
    float a = -1e9f, b = -1e9f;
    for (int k = 0; k < n; ++k) {
        const float d = dot(p, f[k].n) - f[k].d;
        if (d > a) b = a, j = i, a = d, i = k;
        else if (d > b) b = d, j = k;
    }
    const float c = clampv(dot(f[i].n, f[j].n), -0.98f, 1.0f), turn = std::sqrt((1 - c) * 0.5f), flat = std::sqrt((1 + c) * 0.5f);
    const float edge = turn > 0.24f ? (a + b) / (2 * flat) + w * turn : -9.0f;
    return edge > a ? H(edge, Heart) : H(a, Mat{0.95f, 0.10f, 0.0f, 0.0f});
}
// A flat stone with three corners and a ridge: out, in, back, and how high and deep the ridge stands at its middle.
struct Blade {
    Face f[6];
    Blade(V3 a, V3 b, V3 c, V3 m, float up, float down) {
        const V3 u{m.x, m.y + up, m.z}, l{m.x, m.y - down, m.z}, in{m.x, m.y + (up - down) * 0.3f, m.z};
        f[0] = face(a, b, u, in), f[1] = face(b, c, u, in), f[2] = face(c, a, u, in), f[3] = face(a, b, l, in), f[4] = face(b, c, l, in), f[5] = face(c, a, l, in);
    }
};
Hit bell(V3 q, float r, float l) {  // an engine along x: a bell that opens backwards, fire in it
    const float rr = len(V2{q.y, q.z}), out = r * (1 + 0.22f * clampv(-q.x / l, -1.0f, 1.0f));
    Hit h = H(maxv(rr - out, std::fabs(q.x) - l), Chrome);
    h = carve(h, maxv(maxv(std::fabs(q.x - 0.25f * l) - 0.05f * l, 0.88f * out - rr), -1.0f), Rubber);  // a dark ring round it
    return carve(h, maxv(rr - out * 0.72f, q.x + l * 0.35f), Heart);
}

Hit ship(V3 p) {
    const V3 q{p.x, p.y, std::fabs(p.z)};
    static const V3 N{1.36f, 0.02f, 0.055f}, S{-0.10f, 0.31f, 0}, C{-0.22f, 0.03f, 0.39f}, T{-0.80f, 0.20f, 0}, U{-0.80f, 0.04f, 0.27f}, K{-0.05f, -0.18f, 0}, B{-0.80f, -0.12f, 0}, in{-0.2f, 0.02f, 0};
    static const Face f[8] = {face(N, C, S, in), face(S, C, U, in), face(S, U, T, in), face(N, K, C, in), face(K, U, C, in), face(K, B, U, in), {{-1, 0, 0}, 0.80f}, {{1, 0, 0}, 1.36f}};
    Hit h = stone(q, f, 8, 0.028f);
    h = carve(h, maxv(q.z - 0.042f, 0.40f - q.x), Heart);                                                // the fork, light between its prongs
    h = carve(h, maxv(std::fabs(std::fmod(q.x + 3.0f, 0.13f) - 0.065f) - 0.018f, maxv(maxv(0.16f - q.y, std::fabs(q.x + 0.50f) - 0.20f), q.z - 0.15f)), Heart);  // vents on its back
    h = join(h, bell({q.x + 0.72f, q.y - 0.02f, q.z - 0.30f}, 0.145f, 0.23f));
    return join(h, bell({q.x + 0.82f, q.y - 0.08f, q.z}, 0.105f, 0.16f));
}
Hit shipCore(V3 p) {  // the diamond: cockpit and heart
    return H((std::fabs(p.x) / 0.38f + std::fabs(p.y) / 0.17f + std::fabs(p.z) / 0.15f - 1) * 0.105f, Heart);
}
// The blades and the claws turn round the place where they would be fixed: that is their own middle (game/view.cpp knows where it is).
template <int Side>
Hit shipBlade(V3 p) {
    static const V3 o{-0.45f, 0.05f, 0.46f};
    static const Blade b(V3{0.12f, 0.03f, 0.43f} - o, V3{-1.38f, 0.34f, 1.08f} - o, V3{-0.80f, 0.05f, 0.47f} - o, V3{-0.50f, 0.09f, 0.59f} - o, 0.11f, 0.11f);
    return stone({p.x, p.y, p.z * float(Side)}, b.f, 6, 0.028f);
}
template <int Side>
Hit shipClaw(V3 p) {
    static const V3 o{0.00f, -0.10f, 0.52f};
    static const Blade b(V3{1.14f, -0.05f, 0.35f} - o, V3{0.04f, -0.10f, 0.80f} - o, V3{-0.30f, -0.10f, 0.51f} - o, V3{0.25f, -0.08f, 0.54f} - o, 0.085f, 0.075f);
    return stone({p.x, p.y, p.z * float(Side)}, b.f, 6, 0.028f);
}

Hit tick(V3 p) {  // a chrome limpet with a slit of light: the smallest sound there is
    float d = ellipsoid(p, {0.46f, 0.36f, 0.40f});
    d = smax(d, -(p.y + 0.10f), 0.05f);
    Hit h = H(d, Chrome);
    h = carve(h, box({p.x, p.y - 0.2f, p.z}, {0.60f, 0.5f, 0.035f}), Heart);
    const V3 q = around(p, 3, 0.0f);
    h = join(h, H(capsule(q, {0.30f, 0.02f, 0}, {0.60f, -0.14f, 0}, 0.055f, 0.022f), Satin));
    h = join(h, H(ellipsoid({p.x, p.y, p.z}, {0.34f, 0.25f, 0.30f}), Heart));
    return h;
}

Hit note(V3 p) {  // the written note itself, cast in chrome: head, stem, flag
    const V3 q = rz(rx({p.x + 0.10f, p.y - 0.22f, p.z}, 0.25f), 0.42f);
    Hit h = H(ellipsoid(q, {0.44f, 0.29f, 0.33f}), Chrome);
    h = carve(h, torusY(q, 0.385f, 0.032f), Heart);
    h = carve(h, ellipsoid({q.x, q.y - 0.30f, q.z}, {0.20f, 0.12f, 0.14f}), Heart);
    h = blend(h, H(capsule(p, {0.26f, 0.28f, 0}, {0.26f, 1.32f, 0}, 0.050f, 0.040f), Chrome), 0.06f);
    const float t = sat((1.32f - p.y) / 0.62f);
    const V3 f{p.x - 0.26f - 0.42f * std::sin(t * 1.9f), p.y, p.z};
    const float flag = maxv(maxv(std::fabs(f.x) - 0.05f - 0.09f * (1 - t), std::fabs(p.z) - 0.035f), maxv(p.y - 1.34f, 0.70f - p.y));
    h = join(h, H(flag * 0.7f, Trim));
    return h;
}

Hit kick(V3 p) {  // a bass drum that charges: hoops, a glowing skin, a ram's brow
    Hit h = H(cylX({p.x, p.y - 0.62f, p.z}, 0.60f, 0.42f, 0.05f), Satin);
    const float hoopF = cylX({p.x - 0.40f, p.y - 0.62f, p.z}, 0.68f, 0.075f, 0.03f), hoopB = cylX({p.x + 0.40f, p.y - 0.62f, p.z}, 0.68f, 0.06f, 0.03f);
    h = join(h, H(minv(hoopF, hoopB), Chrome));
    h = carve(h, cylX({p.x - 0.52f, p.y - 0.62f, p.z}, 0.56f, 0.12f), Heart);
    h = join(h, H(ellipsoid({p.x - 0.36f, p.y - 0.62f, p.z}, {0.14f, 0.50f, 0.50f}), Heart));
    V3 lug = {p.x, p.y - 0.62f, p.z};
    lug = around({lug.y, lug.x, lug.z}, 8, 0.39f);
    h = join(h, H(box({lug.x - 0.62f, lug.y, lug.z}, {0.05f, 0.24f, 0.045f}, 0.02f), Chrome));
    const float az = std::fabs(p.z);
    h = join(h, H(capsule({p.x, p.y, az}, {0.20f, 1.18f, 0.34f}, {0.82f, 1.30f, 0.52f}, 0.105f, 0.02f), Chrome));
    h = join(h, H(capsule({p.x, p.y, az}, {-0.18f, 0.16f, 0.36f}, {-0.30f, 0.03f, 0.62f}, 0.09f, 0.06f), Chrome));
    h = join(h, H(capsule({p.x, p.y, az}, {0.26f, 0.16f, 0.36f}, {0.36f, 0.03f, 0.62f}, 0.09f, 0.06f), Chrome));
    return h;
}

Hit hat(V3 p) {  // two cymbals with light between
    const float r = len(V2{p.x, p.z});
    const float bell = 0.13f * std::exp(-r * r * 22.0f), bow = 0.11f - 0.13f * r * r;
    const float top = maxv(std::fabs(p.y - 0.10f - bow - bell) - 0.022f, r - 0.62f);
    const float bot = maxv(std::fabs(p.y + 0.10f + bow + bell) - 0.022f, r - 0.62f);
    Hit h = H(minv(top, bot) * 0.75f, Chrome);
    h = join(h, H(cylY(p, 0.34f, 0.035f, 0.03f), Heart));
    h = join(h, H(cylY(p, 0.045f, 0.40f, 0.03f), Satin));
    return h;
}

Hit snare(V3 p) {
    Hit h = H(cylY({p.x, p.y - 0.62f, p.z}, 0.50f, 0.20f, 0.03f), Trim);
    h = join(h, H(torusY({p.x, p.y - 0.82f, p.z}, 0.51f, 0.045f), Chrome));
    h = join(h, H(torusY({p.x, p.y - 0.42f, p.z}, 0.51f, 0.045f), Chrome));
    h = join(h, H(cylY({p.x, p.y - 0.815f, p.z}, 0.47f, 0.02f), Heart));
    const V3 q = around(p, 3);
    h = join(h, H(capsule(q, {0.30f, 0.42f, 0}, {0.74f, 0.05f, 0}, 0.045f, 0.035f), Chrome));
    h = join(h, H(sphere({q.x - 0.74f, q.y - 0.06f, q.z}, 0.075f), Heart));
    const V3 l = around({p.x, p.y - 0.62f, p.z}, 8);
    h = join(h, H(box({l.x - 0.52f, l.y, l.z}, {0.03f, 0.13f, 0.03f}, 0.012f), Chrome));
    return h;
}

Hit wobble(V3 p) {
    float d = sphere({p.x, p.y - 0.42f, p.z}, 0.46f);
    d = smin(d, sphere({p.x - 0.36f, p.y - 0.30f, p.z - 0.22f}, 0.30f), 0.22f);
    d = smin(d, sphere({p.x + 0.34f, p.y - 0.28f, p.z - 0.26f}, 0.28f), 0.22f);
    d = smin(d, sphere({p.x + 0.04f, p.y - 0.26f, p.z + 0.42f}, 0.31f), 0.22f);
    d = smin(d, sphere({p.x, p.y - 0.92f, p.z}, 0.20f), 0.24f);
    Hit h = H(d, Mat{0.55f, 0.03f, 0.10f, 0.35f});
    const V3 q{p.x - 0.30f, p.y - 0.62f, std::fabs(p.z) - 0.17f};
    h = carve(h, sphere(q, 0.115f), Heart);
    h = join(h, H(sphere({q.x + 0.05f, q.y, q.z}, 0.095f), Heart));
    return h;
}

Hit echo(V3 p) {  // chevrons, each the shadow of the one before
    Hit h;
    for (int i = 0; i < 3; ++i) {
        const float s = 1.0f - 0.24f * float(i), x = p.x + 0.40f * float(i), az = std::fabs(p.z);
        const V2 v[] = {{0.62f * s, 0.0f}, {-0.16f * s, 0.62f * s}, {-0.36f * s, 0.62f * s}, {0.16f * s, 0.0f}};
        const float d = plate(poly2({x, az}, v, 4), p.y - 0.42f, 0.13f * s, 0.035f);
        h = join(h, H(d, i == 0 ? Chrome : Satin));
        h = carve(h, maxv(std::fabs(poly2({x, az}, v, 4) + 0.085f * s) - 0.016f, -(p.y - 0.42f)), Heart);
    }
    return h;
}

Hit chord(V3 p) {
    const V3 q{p.x, p.y - 0.62f, p.z};
    const V3 a = vabs(q);
    float oct = (a.x + a.y * 0.74f + a.z - 0.46f) * 0.62f;
    Hit h = H(oct - 0.02f, Chrome);
    h = carve(h, maxv(std::fabs(q.y) - 0.022f, -oct - 0.10f), Heart);
    h = join(h, H(torusY(rx(rz(q, 0.5f), 0.35f), 0.60f, 0.045f), Trim));
    h = join(h, H(sphere(q, 0.20f), Heart));
    return h;
}

Hit loop(V3 p) {  // a jaw: one arc of a closing ring, teeth inward (+x)
    const float R = 1.5f;
    const V3 c{p.x - R, p.y - 0.42f, p.z};
    const float r = len(V2{c.x, c.z}), an = std::atan2(c.z, -c.x);
    float d = len(V2{r - R, c.y}) - 0.17f;
    d = smax(d, (std::fabs(an) - 0.40f) * R, 0.06f);
    Hit h = H(d, Chrome);
    h = carve(h, maxv(len(V2{r - R + 0.0f, c.y - 0.17f}) - 0.045f, (std::fabs(an) - 0.36f) * R), Heart);
    const float step = 0.20f;
    const float ai = clampv(std::round(an / step), -1.0f, 1.0f) * step;
    const V3 dir{-std::cos(ai), 0, std::sin(ai)};
    const V3 t0 = dir * (R - 0.06f), t1 = dir * (R - 0.62f);
    h = join(h, H(capsule(c, t0, t1, 0.105f, 0.012f), Trim));
    return h;
}

Hit siren(V3 p) {
    Hit h = H(coneY(p, 0.62f, 0.44f, 0.26f, 0.04f), Satin);
    h = join(h, H(cylY({p.x, p.y - 0.36f, p.z}, 0.30f, 0.16f, 0.03f), Chrome));
    const V3 q = around(p, 6);
    h = join(h, H(box({q.x - 0.54f, q.y - 0.10f, q.z}, {0.09f, 0.09f, 0.05f}, 0.02f), Chrome));
    h = join(h, H(torusY({p.x, p.y - 0.27f, p.z}, 0.44f, 0.03f), Heart));
    return h;
}
Hit sirenHead(V3 p) {
    Hit h = H(cylY(p, 0.34f, 0.24f, 0.08f), Chrome);
    h = carve(h, box({p.x - 0.3f, p.y, p.z}, {0.40f, 0.085f, 0.40f}), Heart);
    h = join(h, H(cylY(p, 0.26f, 0.10f), Heart));
    h = join(h, H(sphere({p.x, p.y - 0.24f, p.z}, 0.16f), Trim));
    return h;
}

Hit clap(V3 p) {  // one of a pair of plates; the inside (+x) glows
    const V3 q{p.x, p.y - 0.75f, p.z};
    const float bulge = 0.22f * (q.y * q.y + q.z * q.z);
    float d = maxv(std::fabs(q.x + 0.05f - bulge * 0.8f) - 0.10f, box({0, q.y, q.z}, {1, 0.72f, 0.92f}, 0.30f));
    Hit h = H(d * 0.85f, Chrome);
    h = carve(h, box({q.x - 0.10f - bulge * 0.8f, q.y, q.z}, {0.06f, 0.54f, 0.72f}, 0.05f), Heart);
    const float rib = std::fabs(std::fmod(std::fabs(q.z) + 0.12f, 0.24f) - 0.12f) - 0.035f;
    h = join(h, H(maxv(maxv(rib, std::fabs(q.x - 0.05f - bulge * 0.8f) - 0.05f), box({0, q.y, q.z}, {1, 0.52f, 0.70f}, 0.05f)), Satin));
    h = join(h, H(cylZ({q.x + 0.20f, q.y, q.z}, 0.13f, 0.40f, 0.03f), Satin));
    return h;
}

Hit sub(V3 p) {  // a walking bass bin
    const V3 b{p.x, p.y - 1.25f, p.z};
    float body = ellipsoid(b, {1.35f, 1.02f, 1.35f});
    body = smax(body, -(p.y - 0.55f), 0.12f);
    Hit h = H(body, Satin);
    // The cone: tilted up and forward.
    const V3 c = rz({b.x - 0.52f, b.y - 0.38f, b.z}, 0.70f);
    h = join(h, H(cylX(c, 0.98f, 0.20f, 0.07f), Chrome));
    h = carve(h, cylX({c.x - 0.30f, c.y, c.z}, 0.84f, 0.30f), Rubber);
    const float r = len(V2{c.y, c.z});
    h = join(h, H(maxv(std::fabs(c.x - 0.02f - 0.30f * r) - 0.03f, r - 0.80f) * 0.85f, Mat{0.2f, 0.45f, 0.25f, 0.9f}));
    h = join(h, H(sphere({c.x + 0.02f, c.y, c.z}, 0.27f), Heart));
    h = join(h, H(torusY({c.y, c.x - 0.22f, c.z}, 0.83f, 0.045f), Heart));
    const V3 q = around({p.x, p.y, p.z}, 6, 0.52f);
    h = join(h, H(capsule(q, {0.95f, 0.85f, 0}, {1.62f, 0.62f, 0}, 0.17f, 0.12f), Chrome));
    h = join(h, H(capsule(q, {1.62f, 0.62f, 0}, {1.80f, 0.08f, 0}, 0.12f, 0.07f), Chrome));
    return h;
}

Hit glitch(V3 p) {  // blocks that do not line up
    static const float k[7][6] = {{0, 0.45f, 0, 0.30f, 0.30f, 0.30f}, {0.30f, 0.66f, 0.12f, 0.20f, 0.12f, 0.24f}, {-0.26f, 0.30f, 0.24f, 0.22f, 0.16f, 0.14f},
                                  {0.06f, 0.90f, -0.14f, 0.16f, 0.10f, 0.20f}, {0.22f, 0.22f, -0.28f, 0.16f, 0.12f, 0.12f},
                                  {-0.36f, 0.60f, -0.18f, 0.12f, 0.12f, 0.16f}, {-0.10f, 0.12f, 0.02f, 0.24f, 0.05f, 0.24f}};
    Hit h;
    for (int i = 0; i < 7; ++i) {
        const float d = box({p.x - k[i][0], p.y - k[i][1], p.z - k[i][2]}, {k[i][3], k[i][4], k[i][5]}, 0.012f);
        h = join(h, H(d, i % 3 == 1 ? Trim : (i % 3 == 2 ? Satin : Chrome)));
    }
    h = carve(h, box({p.x, p.y - 0.50f, p.z}, {0.8f, 0.018f, 0.8f}), Heart);
    h = carve(h, box({p.x - 0.09f, p.y - 0.5f, p.z}, {0.018f, 0.8f, 0.8f}), Heart);
    return h;
}

Hit arpHead(V3 p) {
    const float az = std::fabs(p.z);
    float d = ellipsoid({p.x, p.y - 0.42f, p.z}, {0.78f, 0.32f, 0.44f});
    d = smax(d, (p.y - 0.42f) + 0.55f * (p.x - 0.30f) - 0.20f, 0.10f);
    Hit h = H(d, Chrome);
    h = carve(h, box(rz({p.x - 0.42f, p.y - 0.36f, p.z}, 0.10f), {0.60f, 0.026f, 0.5f}), Heart);
    h = carve(h, sphere({p.x - 0.30f, p.y - 0.56f, az - 0.24f}, 0.10f), Heart);
    h = join(h, H(sphere({p.x - 0.28f, p.y - 0.54f, az - 0.22f}, 0.085f), Heart));
    h = join(h, H(capsule({p.x, p.y, az}, {-0.10f, 0.62f, 0.22f}, {-0.78f, 0.98f, 0.46f}, 0.07f, 0.015f), Trim));
    return h;
}
Hit arpBody(V3 p) {
    const V3 q{p.x, p.y - 0.40f, p.z};
    Hit h = H(cylX(q, 0.36f, 0.15f, 0.09f), Chrome);
    h = join(h, H(cylX(q, 0.27f, 0.25f, 0.05f), Heart));
    const V2 fin[] = {{0.10f, 0.30f}, {-0.30f, 0.66f}, {-0.16f, 0.30f}};
    h = join(h, H(plate(poly2({q.x, q.y}, fin, 3), q.z, 0.03f, 0.012f), Trim));
    return h;
}

Hit peak(V3 p) {
    const V3 q{p.x, p.y - 0.60f, p.z};
    Hit h = H(sphere(q, 0.36f), Chrome);
    h = carve(h, maxv(minv(std::fabs(q.y), minv(std::fabs(q.x), std::fabs(q.z))) - 0.022f, 0.30f - len(q)), Heart);
    static const V3 dirs[] = {{0, 1, 0}, {1, 0, 0}, {0, 0, 1}, {1, 1, 1}};
    for (const V3& a : dirs) {
        V3 t = vabs(q);
        const V3 n = norm(a);
        h = blend(h, H(capsule(t, n * 0.28f, n * 0.74f, 0.10f, 0.008f), Chrome), 0.06f);
    }
    const V3 m = vabs(q);
    h = join(h, H(sphere(m - norm(V3{1, 1, 1}) * 0.70f, 0.045f), Heart));
    return h;
}

Hit drone(V3 p) {
    const V3 q{p.x, p.y, p.z};
    float d = ellipsoid(q, {0.72f, 0.20f, 0.72f});
    Hit h = H(d, Chrome);
    const V3 a = around(q, 3);
    h = join(h, H(torusY({a.x - 0.74f, a.y, a.z}, 0.30f, 0.05f), Satin));
    h = join(h, H(cylY({a.x - 0.74f, a.y, a.z}, 0.24f, 0.012f), Heart));
    h = join(h, H(ellipsoid({q.x, q.y + 0.22f, q.z}, {0.26f, 0.22f, 0.26f}), Heart));
    h = carve(h, torusY({q.x, q.y - 0.08f, q.z}, 0.46f, 0.03f), Heart);
    return h;
}

Hit phaser(V3 p) {  // a ring with a twist in it: two sides, like the record
    const V3 q = rx({p.x, p.y - 0.62f, p.z}, 0.9f);
    const float a = std::atan2(q.z, q.x), r = len(V2{q.x, q.z}) - 0.50f;
    const float t = a * 1.0f, c = std::cos(t), s = std::sin(t);
    const V2 u{r * c + q.y * s, -r * s + q.y * c};
    const float d = (len(V2{maxv(std::fabs(u.x) - 0.17f, 0.0f), maxv(std::fabs(u.y) - 0.035f, 0.0f)}) - 0.030f) * 0.72f;
    Hit h = H(d, u.y > 0 ? Chrome : Enamel);
    h = join(h, H(sphere(q, 0.17f), Heart));
    return h;
}

Hit stereo(V3 p) {
    const float az = std::fabs(p.z);
    const V3 q{p.x, p.y - 0.55f, az - 0.56f};
    Hit h = H(sphere(q, 0.42f), p.z > 0 ? Chrome : Enamel);
    h = carve(h, cylX({q.x - 0.34f, q.y, q.z}, 0.24f, 0.14f), Heart);
    h = join(h, H(sphere({q.x - 0.14f, q.y, q.z}, 0.22f), Heart));
    h = join(h, H(cylZ({p.x, p.y - 0.55f, p.z}, 0.12f, 0.5f), Satin));
    h = join(h, H(torusZ({q.x, q.y, q.z}, 0.44f, 0.04f), Satin));
    h = join(h, H(torusZ({p.x, p.y - 0.62f, p.z}, 0.17f, 0.05f), Trim));
    return h;
}

Hit mute(V3 p) {
    const V3 q{p.x, p.y - 0.62f, p.z};
    Hit h = H(sphere(q, 0.52f), Rubber);
    const V3 t = rx(q, 0.785f);
    h = carve(h, maxv(minv(std::fabs(t.y), std::fabs(t.z)) - 0.055f, 0.44f - len(q)), Heart);
    h = join(h, H(torusY(q, 0.60f, 0.055f), Satin));
    return h;
}

// ---- Small things ----------------------------------------------------------------------------------------------------
Hit spindle(V3 p) {
    Hit h = H(cylY({p.x, p.y - 0.10f, p.z}, 0.95f, 0.12f, 0.06f), Chrome);
    h = join(h, H(cylY({p.x, p.y - 0.75f, p.z}, 0.40f, 0.75f, 0.12f), Chrome));
    h = join(h, H(sphere({p.x, p.y - 1.55f, p.z}, 0.42f), Chrome));
    h = join(h, H(torusY({p.x, p.y - 0.26f, p.z}, 0.62f, 0.05f), Heart));
    h = join(h, H(torusY({p.x, p.y - 1.05f, p.z}, 0.42f, 0.04f), Heart));
    return h;
}
Hit cellM(V3 p) {
    Hit h = H(sphere(p, 0.20f), Heart);
    h = join(h, H(torusY(rx(p, 0.6f), 0.34f, 0.045f), Chrome));
    h = join(h, H(torusY(rz(p, 1.0f), 0.42f, 0.030f), Chrome));
    return h;
}
Hit shard(V3 p) {
    const V3 a = vabs(p);
    return H((a.x * 1.5f + a.y * 0.62f + a.z * 1.5f - 0.26f) * 0.5f, Mat{0.3f, 0.05f, 0.7f, 1.0f});
}
Hit bomb(V3 p) {
    Hit h = H(ellipsoid(p, {0.34f, 0.40f, 0.34f}), Chrome);
    h = carve(h, torusY(p, 0.34f, 0.05f), Heart);
    const V3 q = around({p.x, p.y - 0.40f, p.z}, 4);
    h = join(h, H(box({q.x - 0.14f, q.y, q.z}, {0.12f, 0.13f, 0.018f}, 0.01f), Satin));
    return h;
}
Hit quill(V3 p) {
    Hit h = H(capsule(p, {-0.45f, 0, 0}, {0.62f, 0, 0}, 0.055f, 0.008f), Enamel);
    const float az = std::fabs(p.z);
    const V2 v[] = {{0.05f, 0.02f}, {-0.30f, 0.19f}, {-0.62f, 0.17f}, {-0.48f, 0.02f}};
    h = join(h, H(plate(poly2({p.x, az}, v, 4), p.y, 0.014f, 0.006f), Enamel));
    return h;
}

// ---- What stands round the record -------------------------------------------------------------------------------------
Hit propSpeaker(V3 p) {  // a tower of speakers, 9 m
    Hit h = H(box({p.x, p.y - 4.5f, p.z}, {1.1f, 4.5f, 1.35f}, 0.10f), Satin);
    for (int i = 0; i < 4; ++i) {
        const float y = 1.15f + 2.2f * float(i);
        const V3 q{p.x - 1.05f, p.y - y, p.z};
        h = carve(h, cylX(q, 0.92f, 0.28f), Rubber);
        const float r = len(V2{q.y, q.z});
        h = join(h, H(maxv(std::fabs(q.x + 0.18f - 0.22f * r) - 0.04f, r - 0.86f) * 0.8f, Mat{0.3f, 0.5f, 0.0f, 0.4f}));
        h = join(h, H(torusY({q.y, q.x, q.z}, 0.95f, 0.055f), Heart));
        h = join(h, H(sphere({q.x + 0.20f, q.y, q.z}, 0.26f), Chrome));
    }
    return h;
}
Hit propArch(V3 p) {
    const V3 q{p.x, p.y - 5.2f, p.z};
    const float r = len(V2{q.y > 0 ? q.y : 0.0f, q.z}), leg = q.y > 0 ? std::fabs(r - 3.4f) : std::fabs(std::fabs(q.z) - 3.4f);
    Hit h = H(maxv(maxv(leg - 0.55f, std::fabs(q.x) - 0.7f), -p.y) , Satin);
    h = carve(h, maxv(std::fabs(leg - 0.0f) - 0.10f, 0.52f - std::fabs(q.x)), Heart);
    return h;
}
Hit propPalm(V3 p) {
    const float bend = 0.045f * p.y * p.y * 0.5f;
    const V3 t{p.x - bend, p.y, p.z};
    Hit h = H(maxv(len(V2{t.x, t.z}) - (0.30f - 0.018f * p.y) - 0.03f * std::fabs(std::sin(p.y * 4.0f)), maxv(p.y - 8.0f, -p.y)) * 0.8f, Rubber);
    const V3 c{p.x - 0.045f * 32.0f, p.y - 8.0f, p.z};
    const V3 q = around(c, 9);
    const float s = sat(q.x / 3.4f), y = q.y - 0.95f * std::sin(s * 2.2f) + 1.5f * s * s;
    const float w = 0.42f * std::sin(minv(s * 3.4f + 0.12f, 3.1f)) + 0.02f;
    h = join(h, H(maxv(maxv(std::fabs(y) - 0.035f, std::fabs(q.z) - w), q.x - 3.4f) * 0.55f, Enamel));
    h = join(h, H(sphere(c, 0.34f), Heart));
    return h;
}
Hit propDune(V3 p) {  // a pointed rock, wind-cut
    const float r = len(V2{p.x * (1 + 0.25f * std::sin(p.y * 0.8f)), p.z}) * (1 + 0.10f * std::sin(std::atan2(p.z, p.x) * 5));
    const float w = 2.6f * (1 - p.y / 8.5f) + 0.35f * std::sin(p.y * 1.7f);
    Hit h = H(maxv(maxv(r - maxv(w, 0.05f), p.y - 8.3f), -p.y) * 0.6f, Rubber);
    h = carve(h, std::fabs(std::fmod(p.y + 0.6f, 1.9f) - 0.95f) - 0.05f, Heart);
    return h;
}
Hit propCoral(V3 p) {
    float d = capsule(p, {0, 0, 0}, {0.2f, 2.2f, 0}, 0.42f, 0.34f);
    static const float b[7][6] = {{0.2f, 2.0f, 0, 1.5f, 4.4f, 0.5f}, {0.2f, 2.0f, 0, -1.3f, 4.2f, -0.4f}, {0.1f, 1.6f, 0, 0.3f, 5.6f, -1.1f},
                                  {1.5f, 4.4f, 0.5f, 2.4f, 6.3f, 1.2f}, {-1.3f, 4.2f, -0.4f, -1.5f, 6.6f, -1.5f}, {0.3f, 5.6f, -1.1f, 0.9f, 7.6f, -1.0f},
                                  {1.5f, 4.4f, 0.5f, 1.2f, 6.4f, 1.9f}};
    for (const auto& k : b) d = smin(d, capsule(p, {k[0], k[1], k[2]}, {k[3], k[4], k[5]}, 0.34f, 0.17f), 0.35f);
    Hit h = H(maxv(d, -p.y), Enamel);
    for (int i = 1; i < 7; ++i) h = join(h, H(sphere(p - V3{b[i][3], b[i][4], b[i][5]}, 0.27f), Heart));
    return h;
}
Hit propGear(V3 p) {
    const V3 q{p.y - 4.2f, p.x, p.z};
    const float r = len(V2{q.x, q.z}), a = std::atan2(q.z, q.x);
    const float tooth = 3.6f + 0.34f * clampv(std::sin(a * 16.0f) * 3.0f, -1.0f, 1.0f);
    Hit h = H(maxv(maxv(r - tooth, std::fabs(q.y) - 0.45f), -maxv(r - 2.8f, 1.1f - r)) * 0.8f, Satin);
    const V3 s = around(q, 6);
    h = join(h, H(box({s.x - 1.9f, s.y, s.z}, {1.1f, 0.28f, 0.22f}, 0.05f), Satin));
    h = join(h, H(torusY(q, 2.95f, 0.10f), Heart));
    h = join(h, H(cylY(q, 0.6f, 0.62f, 0.1f), Heart));
    return h;
}
Hit propColumn(V3 p) {
    const float a = std::atan2(p.z, p.x), r = len(V2{p.x, p.z});
    Hit h = H(maxv(maxv(r - 0.80f + 0.07f * std::fabs(std::sin(a * 8)), p.y - 7.6f), -p.y) * 0.85f, Enamel);
    h = join(h, H(box({p.x, p.y - 7.9f, p.z}, {1.25f, 0.32f, 1.25f}, 0.08f), Satin));
    h = join(h, H(box({p.x, p.y - 0.3f, p.z}, {1.2f, 0.3f, 1.2f}, 0.08f), Satin));
    h = join(h, H(sphere({p.x, p.y - 9.1f, p.z}, 0.95f), Chrome));
    h = join(h, H(torusY({p.x, p.y - 7.5f, p.z}, 0.95f, 0.09f), Heart));
    return h;
}
Hit propTree(V3 p) {
    const float tw = p.y * 0.35f;
    const V3 q = ry(p, tw);
    float d = maxv(len(V2{q.x, q.z}) - 0.55f - 0.18f * std::fabs(std::sin(std::atan2(q.z, q.x) * 2.5f)) - 0.9f * std::exp(-p.y * 0.9f), maxv(p.y - 6.5f, -p.y));
    Hit h = H(d * 0.7f, Rubber);
    float c = ellipsoid({p.x, p.y - 7.3f, p.z}, {3.3f, 1.15f, 3.3f});
    c = smin(c, ellipsoid({p.x - 1.4f, p.y - 8.6f, p.z + 0.8f}, {2.2f, 0.95f, 2.2f}), 0.5f);
    c = smin(c, ellipsoid({p.x + 1.3f, p.y - 8.3f, p.z - 1.2f}, {1.9f, 0.8f, 1.9f}), 0.5f);
    c = smax(c, -(p.y - 6.9f), 0.3f);
    h = join(h, H(c, Enamel));
    const V3 g = around({p.x, p.y - 6.75f, p.z}, 7);
    h = join(h, H(sphere({g.x - 1.9f, g.y, g.z}, 0.20f), Heart));
    return h;
}
Hit propCandy(V3 p) {
    Hit h = H(maxv(len(V2{p.x, p.z}) - 0.28f, maxv(p.y - 5.6f, -p.y)), Satin);
    const V3 q{p.x, p.y - 7.2f, p.z};
    const float r = len(V2{q.y, q.z}), a = std::atan2(q.z, q.y);
    const float sw = std::sin(r * 4.4f - a * 2.0f);
    Hit c = H(maxv(r - 2.1f, std::fabs(q.x) - 0.36f + 0.05f * sat(sw * 4)) * 0.9f, sw > 0 ? Enamel : Chrome);
    h = join(h, c);
    h = join(h, H(torusY({q.y, q.x, q.z}, 2.12f, 0.13f), Heart));
    return h;
}
Hit propIce(V3 p) {
    static const float k[6][7] = {{0, 0, 0, 0.08f, 0.05f, 8.5f, 1.25f}, {1.0f, 0, 0.5f, 0.32f, 0.12f, 5.6f, 0.80f}, {-0.9f, 0, 0.6f, -0.30f, 0.22f, 6.2f, 0.75f},
                                  {0.3f, 0, -1.0f, 0.10f, -0.36f, 5.0f, 0.70f}, {-1.0f, 0, -0.7f, -0.42f, -0.30f, 3.6f, 0.60f}, {1.3f, 0, -0.6f, 0.52f, -0.2f, 3.4f, 0.5f}};
    Hit h;
    for (const auto& c : k) {
        V3 q = rx(rz({p.x - c[0], p.y, p.z - c[2]}, c[3]), -c[4]);
        const V3 a = around(q, 5);
        const float w = c[6] * (1 - maxv(q.y - c[5] * 0.62f, 0.0f) / (c[5] * 0.38f));
        h = join(h, H(maxv(maxv(a.x - w, q.y - c[5]), -q.y - 0.6f) * 0.8f, Mat{0.45f, 0.03f, 0.06f, 0.35f}));
    }
    h.d = maxv(h.d, -p.y);
    h = carve(h, std::fabs(p.y - 0.35f) - 0.08f, Heart);
    return h;
}
Hit propRing(V3 p) {
    const V3 q{p.x, p.y - 6.0f, p.z};
    Hit h = H(sphere(q, 2.0f), Satin);
    const V3 r = rx(rz(q, 0.42f), 0.25f);
    const float l = len(V2{r.x, r.z});
    h = join(h, H(maxv(std::fabs(r.y) - 0.05f, std::fabs(l - 3.3f) - 0.55f), Chrome));
    h = join(h, H(torusY(r, 4.15f, 0.08f), Heart));
    h = carve(h, std::fabs(q.y - 0.4f) - 0.06f, Heart);
    return h;
}
Hit propObelisk(V3 p) {
    const float w = 1.05f - 0.055f * p.y;
    float d = maxv(maxv(std::fabs(p.x), std::fabs(p.z)) - w, p.y - 9.0f + maxv(std::fabs(p.x), std::fabs(p.z)) * 1.6f);
    Hit h = H(maxv(d, -p.y) * 0.8f, Chrome);
    h = carve(h, maxv(minv(std::fabs(p.x), std::fabs(p.z)) - 0.05f, p.y - 7.6f), Heart);
    return h;
}

// ---- The headliners' parts ---------------------------------------------------------------------------------------------
Hit handPalm(V3 p) {  // palm down, fingers toward +x, thumb +z
    float d = box({p.x, p.y, p.z}, {1.30f, 0.42f, 1.25f}, 0.36f);
    d = smin(d, box({p.x + 1.1f, p.y + 0.02f, p.z}, {0.7f, 0.36f, 0.85f}, 0.30f), 0.5f);
    Hit h = H(d, Chrome);
    h = join(h, H(cylX({p.x + 2.1f, p.y, p.z}, 0.80f, 0.55f, 0.14f), Satin));
    h = carve(h, cylX({p.x + 1.72f, p.y, p.z}, 0.95f, 0.06f), Heart);
    // On the back of the hand: a small record.
    const V3 q{p.x - 0.05f, p.y - 0.42f, p.z};
    h = carve(h, cylY(q, 0.78f, 0.07f), Satin);
    h = join(h, H(cylY({q.x, q.y + 0.03f, q.z}, 0.30f, 0.07f, 0.02f), Heart));
    h = carve(h, maxv(std::fabs(len(V2{q.x, q.z}) - 0.56f) - 0.025f, std::fabs(q.y + 0.07f) - 0.06f), Heart);
    for (int i = 0; i < 4; ++i) {
        const float z = -0.90f + 0.60f * float(i);
        h = join(h, H(sphere({p.x - 1.28f, p.y - 0.10f, p.z - z}, 0.34f), Satin));
    }
    return h;
}
Hit handFinger(V3 p) {  // one bone: from the knuckle at the origin 1.15 m along +x
    float d = capsule(p, {0, 0, 0}, {1.10f, 0, 0}, 0.30f, 0.25f);
    d = smax(d, std::fabs(p.y) - 0.23f, 0.06f);
    Hit h = H(d, Chrome);
    h = carve(h, maxv(std::fabs(p.x - 0.42f) - 0.03f, 0.2f - len(V2{p.y, p.z})), Heart);
    h = join(h, H(sphere({p.x - 1.12f, p.y, p.z}, 0.25f), Satin));
    return h;
}
Hit mask(V3 p) {  // a face three metres high, looking along +x, headphones on
    const float az = std::fabs(p.z);
    float d = ellipsoid(p, {1.05f, 1.75f, 1.30f});
    d = smax(d, -(p.x + 0.35f), 0.10f);
    d = smin(d, ellipsoid({p.x - 0.72f, p.y + 1.10f, p.z}, {0.55f, 0.45f, 0.55f}), 0.45f);
    Hit h = H(d, Chrome);
    h = blend(h, H(capsule(p, {1.02f, 0.55f, 0}, {1.22f, -0.25f, 0}, 0.10f, 0.17f), Chrome), 0.22f);
    // Eyes: slits of light, drawn down at the inside.
    const V3 e = rx({p.x - 0.95f, p.y - 0.36f, az - 0.52f}, -0.30f);
    h = carve(h, box(e, {0.42f, 0.085f, 0.33f}, 0.05f), Heart);
    // The mouth: a level meter of five bars.
    for (int i = -2; i <= 2; ++i)
        h = carve(h, box({p.x - 1.05f, p.y + 0.86f, p.z - 0.18f * float(i)}, {0.40f, 0.17f - 0.035f * float(i * i), 0.045f}, 0.02f), Heart);
    // Headphones.
    h = join(h, H(cylZ({p.x + 0.10f, p.y - 0.10f, az - 1.36f}, 0.72f, 0.24f, 0.10f), Satin));
    h = join(h, H(torusZ({p.x + 0.10f, p.y - 0.10f, az - 1.60f}, 0.46f, 0.07f), Heart));
    const float r = len(V2{p.y - 0.10f, p.z});
    h = join(h, H(maxv(maxv(std::fabs(r - 1.86f) - 0.11f, std::fabs(p.x + 0.10f) - 0.26f), -(p.y - 0.5f)), Chrome));
    return h;
}
Hit coneM(V3 p) {  // one great speaker facing +x, radius 1.6
    Hit h = H(cylX(p, 1.75f, 0.35f, 0.10f), Satin);
    h = carve(h, cylX({p.x - 0.35f, p.y, p.z}, 1.48f, 0.32f), Rubber);
    const float r = len(V2{p.y, p.z});
    h = join(h, H(torusY({p.y, p.x - 0.22f, p.z}, 1.40f, 0.13f), Rubber));
    h = join(h, H(maxv(std::fabs(p.x + 0.12f - 0.24f * r) - 0.05f, r - 1.32f) * 0.9f, Mat{0.25f, 0.4f, 0.15f, 0.9f}));
    h = join(h, H(ellipsoid({p.x - 0.02f, p.y, p.z}, {0.30f, 0.46f, 0.46f}), Heart));
    const V3 q = around({p.y, p.x, p.z}, 8);
    h = join(h, H(cylY({q.x - 1.60f, q.y - 0.32f, q.z}, 0.075f, 0.06f), Chrome));
    return h;
}
Hit whaleHead(V3 p) {
    const float az = std::fabs(p.z);
    float d = ellipsoid({p.x, p.y, p.z}, {3.4f, 1.35f, 1.75f});
    d = smin(d, ellipsoid({p.x - 1.4f, p.y + 0.35f, p.z}, {2.6f, 0.85f, 1.45f}), 0.5f);
    Hit h = H(d, Chrome);
    h = carve(h, box(rz({p.x - 2.0f, p.y + 0.25f, p.z}, -0.10f), {2.4f, 0.045f, 3.0f}), Heart);
    h = carve(h, sphere({p.x - 1.35f, p.y - 0.22f, az - 1.50f}, 0.26f), Heart);
    h = join(h, H(sphere({p.x - 1.35f, p.y - 0.22f, az - 1.42f}, 0.22f), Heart));
    const float g = std::fabs(std::fmod(az + 0.11f, 0.22f) - 0.11f) - 0.02f;
    h = carve(h, maxv(maxv(g, p.y + 0.55f), -(d + 0.07f)), Satin);
    return h;
}
Hit whaleBody(V3 p) {
    const V3 q{p.x, p.y, p.z};
    float d = maxv(len(V2{q.y / 1.15f, q.z / 1.5f}) - 1.0f, std::fabs(q.x) - 0.52f);
    Hit h = H(d * 0.9f, Chrome);
    h = join(h, H(maxv(len(V2{q.y / 1.0f, q.z / 1.32f}) - 0.98f, std::fabs(q.x) - 0.72f) * 0.9f, Heart));
    const V2 fin[] = {{0.45f, 1.05f}, {-0.55f, 1.75f}, {-0.42f, 1.0f}};
    h = join(h, H(plate(poly2({q.x, q.y}, fin, 3), q.z, 0.06f, 0.02f), Trim));
    return h;
}
Hit whaleTail(V3 p) {
    const float az = std::fabs(p.z);
    Hit h = H(capsule(p, {0.8f, 0, 0}, {-0.8f, 0, 0}, 0.55f, 0.22f), Chrome);
    const V2 fl[] = {{-0.4f, 0.0f}, {-1.1f, 1.2f}, {-2.3f, 2.5f}, {-2.0f, 1.1f}, {-1.45f, 0.0f}};
    h = join(h, H(plate(poly2({p.x, az}, fl, 5), p.y, 0.10f, 0.05f), Chrome));
    h = carve(h, maxv(std::fabs(poly2({p.x, az}, fl, 5) + 0.16f) - 0.035f, -std::fabs(p.y) + 0.05f), Heart);
    return h;
}
Hit pendArm(V3 p) {  // hangs from the origin 11 m down
    Hit h = H(box({p.x, p.y + 5.5f, p.z}, {0.22f, 5.6f, 0.30f}, 0.06f), Chrome);
    h = carve(h, box({p.x, p.y + 5.5f, p.z}, {0.40f, 5.0f, 0.06f}), Heart);
    h = join(h, H(cylX(p, 0.85f, 0.45f, 0.12f), Satin));
    h = join(h, H(cylX(p, 0.40f, 0.58f, 0.06f), Heart));
    return h;
}
Hit pendBob(V3 p) {
    Hit h = H(cylX(p, 2.0f, 0.42f, 0.20f), Chrome);
    h = carve(h, maxv(std::fabs(len(V2{p.y, p.z}) - 1.45f) - 0.07f, 0.30f - std::fabs(p.x)), Heart);
    const float r = len(V2{p.y, p.z});
    h = join(h, H(maxv(std::fabs(p.x) - 0.50f, r - 0.72f), Heart));
    const float blade = maxv(std::fabs(p.x) - 0.10f - 0.12f * (2.75f - r), maxv(r - 2.75f, p.y + 0.4f));
    h = join(h, H(blade * 0.8f, Satin));
    return h;
}
Hit mirrorBall(V3 p) {  // facets come from the field: a sphere cut flat, row by row
    const float el = std::asin(clampv(p.y / maxv(len(p), 1e-4f), -1.0f, 1.0f));
    const float rows = 11, ei = (std::floor(el / kPi * rows * 1.0f) + 0.5f) / rows * kPi;
    const int n = maxv(5, int(26 * std::cos(ei)));
    const float a = std::atan2(p.z, p.x), ai = (std::floor(a / kTau * float(n)) + 0.5f) / float(n) * kTau;
    const V3 d{std::cos(ei) * std::cos(ai), std::sin(ei), std::cos(ei) * std::sin(ai)};
    return H((dot(p, d) - 2.35f) * 0.8f, Chrome);
}
Hit speakerFace(V3 p) {  // King Sound's chest: a wall two high, three wide, facing +x
    Hit h = H(box(p, {0.9f, 2.6f, 3.6f}, 0.22f), Satin);
    for (int y = 0; y < 2; ++y)
        for (int z = -1; z <= 1; ++z) {
            const float R = y == 0 ? 1.02f : 0.72f;
            const V3 q{p.x - 0.88f, p.y + 1.15f - 2.35f * float(y), p.z - 2.25f * float(z)};
            const float r = len(V2{q.y, q.z});
            h = carve(h, cylX(q, R, 0.40f), Rubber);
            h = join(h, H(maxv(std::fabs(q.x + 0.28f - 0.26f * r) - 0.05f, r - R * 0.94f) * 0.85f, Mat{0.25f, 0.4f, 0.12f, 0.9f}));
            h = join(h, H(torusY({q.y, q.x, q.z}, R + 0.03f, 0.065f), Heart));
            h = join(h, H(sphere({q.x + 0.28f, q.y, q.z}, R * 0.30f), Heart));
        }
    h = join(h, H(box({p.x, p.y - 2.95f, p.z}, {0.55f, 0.45f, 1.1f}, 0.15f), Chrome));
    h = carve(h, box({p.x - 0.52f, p.y - 2.98f, std::fabs(p.z) - 0.45f}, {0.14f, 0.10f, 0.24f}, 0.03f), Heart);
    return h;
}
Hit speakerLeg(V3 p) {  // hip at the origin, foot 3 m below
    Hit h = H(capsule(p, {0, 0, 0}, {0.25f, -1.4f, 0}, 0.42f, 0.32f), Chrome);
    h = join(h, H(capsule(p, {0.25f, -1.4f, 0}, {0, -2.6f, 0}, 0.30f, 0.26f), Satin));
    h = join(h, H(box({p.x - 0.25f, p.y + 2.82f, p.z}, {0.85f, 0.20f, 0.55f}, 0.12f), Chrome));
    h = join(h, H(cylZ({p.x - 0.25f, p.y + 1.4f, p.z}, 0.36f, 0.40f, 0.06f), Heart));
    return h;
}
Hit machine(V3 p) {  // Jackpot's cabinet, facing +x, 5 m
    Hit h = H(box({p.x, p.y - 2.6f, p.z}, {1.3f, 2.6f, 1.9f}, 0.25f), Enamel);
    h = cut(h, box(rz({p.x - 1.35f, p.y - 3.2f, p.z}, 0.35f), {0.60f, 1.0f, 1.45f}, 0.08f));
    h = join(h, H(box({p.x - 0.55f, p.y - 3.1f, p.z}, {0.10f, 0.95f, 1.40f}, 0.04f), Mat{0.1f, 0.1f, 0.30f, 0.25f}));
    h = join(h, H(box(rz({p.x - 1.45f, p.y - 1.75f, p.z}, -0.25f), {0.50f, 0.12f, 1.55f}, 0.05f), Chrome));
    h = join(h, H(sphere({p.x - 1.55f, p.y - 2.10f, p.z - 0.80f}, 0.24f), Heart));
    h = join(h, H(capsule(p, {1.50f, 1.8f, 0.80f}, {1.55f, 2.05f, 0.80f}, 0.05f, 0.05f), Chrome));
    for (int i = 0; i < 3; ++i) h = join(h, H(cylY({p.x - 1.55f, p.y - 1.95f, p.z + 0.25f + 0.42f * float(i)}, 0.14f, 0.09f, 0.04f), Heart));
    h = join(h, H(cylZ({p.x - 0.3f, p.y - 5.35f, p.z}, 0.55f, 1.7f, 0.1f), Heart));
    h = join(h, H(cylZ({p.x - 0.3f, p.y - 5.35f, p.z}, 0.62f, 1.4f, 0.1f), Chrome));
    return h;
}
Hit reel(V3 p) {
    Hit h = H(cylZ(p, 0.80f, 0.34f, 0.06f), Enamel);
    const float a = std::atan2(p.y, p.x);
    h = carve(h, maxv(std::fabs(std::fmod(a + kTau, kTau / 8) - kTau / 16) * 0.8f - 0.05f, 0.76f - len(V2{p.x, p.y})), Heart);
    return h;
}
Hit harpFrame(V3 p) {  // stands in the y z plane, 7 m high
    float d = 1e9f;
    static const V3 k[] = {{0, 0.3f, -3.0f}, {0, 1.2f, -3.4f}, {0, 4.0f, -3.3f}, {0, 6.4f, -2.4f}, {0, 7.2f, -1.0f}, {0, 6.7f, 0.6f}, {0, 5.9f, 1.9f}, {0, 6.3f, 3.1f}, {0, 7.4f, 3.5f}};
    for (int i = 0; i + 1 < countOf(k); ++i) d = smin(d, capsule(p, k[i], k[i + 1], 0.34f, 0.34f), 0.12f);
    d = smin(d, capsule(p, {0, 0.3f, -3.0f}, {0, 0.5f, 2.6f}, 0.42f, 0.30f), 0.2f);
    d = smin(d, capsule(p, {0, 0.5f, 2.6f}, {0, 6.2f, 2.9f}, 0.24f, 0.24f), 0.2f);
    Hit h = H(d, Trim);
    h = join(h, H(sphere(p - V3{0, 7.4f, 3.6f}, 0.55f), Heart));
    h = join(h, H(sphere(p - V3{0, 0.3f, -3.2f}, 0.62f), Chrome));
    return h;
}
Hit stylus(V3 p) {  // the needle and its cartridge: the diamond's tip at the origin, the arm behind it (-x)
    const float az = std::fabs(p.z);
    Hit h = H(coneY({p.x, p.y, p.z}, 0.03f, 0.24f, 0.52f, 0.02f), Heart);                       // the diamond
    h = join(h, H(capsule(p, {-0.02f, 0.58f, 0}, {-1.7f, 1.30f, 0}, 0.11f, 0.17f), Chrome));     // the cantilever
    // The body: a wedge, cut away in front so the diamond can be seen.
    float body = box({p.x + 3.15f, p.y - 1.86f, p.z}, {1.75f, 0.78f, 0.92f}, 0.16f);
    body = smax(body, dot(p - V3{-1.55f, 1.20f, 0}, norm(V3{0.62f, -0.78f, 0})), 0.08f);
    body = smax(body, az * 0.94f + (1.2f - p.y) * 0.34f - 0.92f, 0.08f);
    h = join(h, H(body, Trim));
    h = carve(h, box({p.x + 3.1f, p.y - 1.78f, az - 0.92f}, {1.35f, 0.07f, 0.10f}, 0.03f), Heart);  // light lines down its flanks
    h = carve(h, box({p.x + 3.1f, p.y - 1.48f, az - 0.90f}, {0.85f, 0.05f, 0.10f}, 0.02f), Heart);
    h = carve(h, box({p.x + 1.45f, p.y - 2.05f, p.z}, {0.14f, 0.30f, 0.52f}, 0.04f), Heart);        // a lamp on its brow
    // The headshell: a plate with slots, screws, and a finger lift.
    float shell = box({p.x + 3.35f, p.y - 2.84f, p.z}, {2.35f, 0.13f, 1.10f}, 0.10f);
    shell = maxv(shell, -box({p.x + 2.9f, p.y - 2.84f, az - 0.52f}, {1.15f, 0.40f, 0.13f}, 0.10f));
    h = join(h, H(shell, Chrome));
    h = join(h, H(cylY({p.x + 2.2f, p.y - 3.02f, az - 0.52f}, 0.20f, 0.10f, 0.03f), Satin));
    h = join(h, H(cylY({p.x + 3.7f, p.y - 3.02f, az - 0.52f}, 0.20f, 0.10f, 0.03f), Satin));
    h = join(h, H(capsule(p, {-1.7f, 2.86f, 1.0f}, {-0.5f, 3.30f, 2.1f}, 0.12f, 0.07f), Chrome));
    // The collar that takes the arm.
    h = join(h, H(cylX({p.x + 6.0f, p.y - 2.88f, p.z}, 0.52f, 0.55f, 0.08f), Satin));
    h = join(h, H(torusY({p.y - 2.88f, p.x + 5.55f, p.z}, 0.53f, 0.09f), Heart));
    return h;
}
Hit toneArm(V3 p) {  // from the collar out over the crowd to its bearing and the counterweight
    static const V3 k[] = {{-6.0f, 2.88f, 0}, {-9.0f, 3.10f, -0.55f}, {-13.0f, 3.60f, -1.55f}, {-17.5f, 4.30f, -1.50f}, {-22.0f, 5.05f, -0.35f}, {-26.0f, 5.60f, 0.30f}};
    float d = 1e9f;
    for (int i = 0; i + 1 < countOf(k); ++i) d = smin(d, capsule(p, k[i], k[i + 1], 0.33f, 0.33f), 0.10f);
    Hit h = H(d, Chrome);
    for (int i = 1; i < 5; ++i) h = join(h, H(sphere(p - k[i], 0.47f), i & 1 ? Heart : Satin));
    const V3 q = p - V3{-27.6f, 5.75f, 0.4f};
    h = join(h, H(box(q, {1.5f, 1.05f, 1.2f}, 0.25f), Satin));
    h = carve(h, box({q.x, q.y, std::fabs(q.z) - 1.2f}, {1.0f, 0.10f, 0.10f}, 0.03f), Heart);
    h = join(h, H(cylX({q.x + 3.2f, q.y - 0.10f, q.z}, 1.55f, 1.15f, 0.12f), Chrome));
    h = join(h, H(torusY({q.y - 0.10f, q.x + 2.0f, q.z}, 1.30f, 0.12f), Heart));
    return h;
}
Hit choirHead(V3 p) {  // a singing pipe: a bell with an open mouth, facing +x, 4 m
    Hit h = H(coneY(p, 0.95f, 0.48f, 3.0f, 0.08f), Trim);
    h = join(h, H(ellipsoid({p.x, p.y - 3.35f, p.z}, {0.72f, 0.86f, 0.66f}), Chrome));
    h = carve(h, ellipsoid({p.x - 0.62f, p.y - 3.10f, p.z}, {0.36f, 0.30f, 0.22f}), Heart);
    h = carve(h, box({p.x - 0.62f, p.y - 3.62f, std::fabs(p.z) - 0.26f}, {0.22f, 0.035f, 0.15f}), Heart);
    h = join(h, H(torusY({p.x, p.y - 4.35f, p.z}, 0.55f, 0.055f), Heart));
    h = carve(h, box({p.x - 0.8f, p.y - 1.2f, p.z}, {0.4f, 0.7f, 0.05f}), Heart);
    return h;
}
Hit voidM(V3 p) {  // Silence: a shell of broken plates round nothing
    const float r = len(p);
    const float n = std::sin(p.x * 2.1f + 1) * std::sin(p.y * 2.3f) * std::sin(p.z * 1.9f + 2) + 0.5f * std::sin(p.x * 4.1f) * std::sin(p.z * 3.7f + p.y * 2);
    Hit h = H(maxv(std::fabs(r - 2.5f) - 0.13f, 0.10f - std::fabs(n) * 0.5f) * 0.55f, Rubber);
    h = join(h, H(sphere(p, 1.15f), Heart));
    return h;
}

struct Job {
    Mdl id;
    const char* name;
    Hit (*f)(V3);
    V3 lo, hi;
    int res, tris;
};
const Job kJobs[] = {
    {Mdl::Ship, "ship", ship, {-1.04f, -0.26f, -0.52f}, {1.42f, 0.38f, 0.52f}, 170, 1500},
    {Mdl::ShipCore, "shipcore", shipCore, {-0.42f, -0.20f, -0.18f}, {0.42f, 0.20f, 0.18f}, 60, 60},
    {Mdl::ShipBladeR, "shipblader", shipBlade<1>, {-1.02f, -0.18f, -0.14f}, {0.66f, 0.38f, 0.70f}, 120, 200},
    {Mdl::ShipBladeL, "shipbladel", shipBlade<-1>, {-1.02f, -0.18f, -0.70f}, {0.66f, 0.38f, 0.14f}, 120, 200},
    {Mdl::ShipClawR, "shipclawr", shipClaw<1>, {-0.38f, -0.14f, -0.26f}, {1.22f, 0.16f, 0.36f}, 120, 200},
    {Mdl::ShipClawL, "shipclawl", shipClaw<-1>, {-0.38f, -0.14f, -0.36f}, {1.22f, 0.16f, 0.26f}, 120, 200},
    {Mdl::Tick, "tick", tick, {-0.7f, -0.25f, -0.7f}, {0.7f, 0.45f, 0.7f}, 44, 420},
    {Mdl::Note, "note", note, {-0.7f, -0.2f, -0.5f}, {0.95f, 1.45f, 0.5f}, 56, 640},
    {Mdl::Kick, "kick", kick, {-0.8f, -0.1f, -0.9f}, {1.0f, 1.5f, 0.9f}, 60, 1100},
    {Mdl::Hat, "hat", hat, {-0.7f, -0.5f, -0.7f}, {0.7f, 0.5f, 0.7f}, 60, 560},
    {Mdl::Snare, "snare", snare, {-0.9f, -0.1f, -0.9f}, {0.9f, 0.95f, 0.9f}, 60, 900},
    {Mdl::Wobble, "wobble", wobble, {-0.8f, -0.1f, -0.9f}, {0.8f, 1.2f, 0.8f}, 44, 760},
    {Mdl::Echo, "echo", echo, {-1.2f, 0.1f, -0.7f}, {0.75f, 0.75f, 0.7f}, 64, 620},
    {Mdl::Chord, "chord", chord, {-0.75f, -0.1f, -0.75f}, {0.75f, 1.4f, 0.75f}, 56, 640},
    {Mdl::Loop, "loop", loop, {-0.35f, 0.1f, -0.9f}, {1.0f, 0.75f, 0.9f}, 60, 620},
    {Mdl::Siren, "siren", siren, {-0.75f, -0.05f, -0.75f}, {0.75f, 0.6f, 0.75f}, 52, 560},
    {Mdl::SirenHead, "sirenhead", sirenHead, {-0.45f, -0.35f, -0.45f}, {0.45f, 0.5f, 0.45f}, 48, 460},
    {Mdl::Clap, "clap", clap, {-0.6f, -0.05f, -1.1f}, {0.6f, 1.6f, 1.1f}, 60, 620},
    {Mdl::Sub, "sub", sub, {-2.0f, -0.05f, -2.0f}, {2.0f, 2.6f, 2.0f}, 80, 1900},
    {Mdl::Glitch, "glitch", glitch, {-0.6f, 0.0f, -0.6f}, {0.6f, 1.1f, 0.6f}, 52, 620},
    {Mdl::ArpHead, "arphead", arpHead, {-0.95f, 0.0f, -0.65f}, {0.9f, 1.15f, 0.65f}, 60, 800},
    {Mdl::ArpBody, "arpbody", arpBody, {-0.4f, -0.05f, -0.45f}, {0.4f, 1.15f, 0.45f}, 44, 380},
    {Mdl::Peak, "peak", peak, {-0.85f, -0.25f, -0.85f}, {0.85f, 1.45f, 0.85f}, 56, 760},
    {Mdl::Drone, "drone", drone, {-1.15f, -0.5f, -1.15f}, {1.15f, 0.3f, 1.15f}, 64, 820},
    {Mdl::Phaser, "phaser", phaser, {-0.8f, -0.2f, -0.85f}, {0.8f, 1.45f, 0.85f}, 60, 820},
    {Mdl::Stereo, "stereo", stereo, {-0.55f, 0.0f, -1.1f}, {0.55f, 1.1f, 1.1f}, 64, 900},
    {Mdl::Mute, "mute", mute, {-0.7f, -0.05f, -0.7f}, {0.7f, 1.3f, 0.7f}, 52, 620},
    {Mdl::Spindle, "spindle", spindle, {-1.05f, -0.1f, -1.05f}, {1.05f, 2.1f, 1.05f}, 60, 900},
    {Mdl::Cell, "cell", cellM, {-0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}, 52, 700},
    {Mdl::Shard, "shard", shard, {-0.25f, -0.5f, -0.25f}, {0.25f, 0.5f, 0.25f}, 24, 24},
    {Mdl::Bomb, "bomb", bomb, {-0.45f, -0.5f, -0.45f}, {0.45f, 0.65f, 0.45f}, 44, 420},
    {Mdl::Quill, "quill", quill, {-0.75f, -0.1f, -0.25f}, {0.75f, 0.1f, 0.25f}, 60, 200},
    {Mdl::PropSpeaker, "p_speaker", propSpeaker, {-1.3f, -0.1f, -1.5f}, {1.5f, 9.2f, 1.5f}, 96, 1500},
    {Mdl::PropArch, "p_arch", propArch, {-0.9f, -0.1f, -4.2f}, {0.9f, 9.4f, 4.2f}, 72, 520},
    {Mdl::PropPalm, "p_palm", propPalm, {-2.6f, -0.1f, -3.8f}, {5.4f, 9.4f, 3.8f}, 100, 900},
    {Mdl::PropDune, "p_dune", propDune, {-3.6f, -0.1f, -3.4f}, {3.6f, 8.6f, 3.4f}, 60, 700},
    {Mdl::PropCoral, "p_coral", propCoral, {-2.2f, -0.1f, -2.2f}, {3.0f, 8.0f, 2.4f}, 72, 900},
    {Mdl::PropGear, "p_gear", propGear, {-0.8f, 0.0f, -4.2f}, {0.8f, 8.5f, 4.2f}, 80, 1100},
    {Mdl::PropColumn, "p_column", propColumn, {-1.4f, -0.1f, -1.4f}, {1.4f, 10.2f, 1.4f}, 90, 900},
    {Mdl::PropTree, "p_tree", propTree, {-3.6f, -0.1f, -3.6f}, {4.0f, 9.8f, 3.6f}, 72, 1000},
    {Mdl::PropCandy, "p_candy", propCandy, {-0.6f, -0.1f, -2.4f}, {0.6f, 9.6f, 2.4f}, 80, 800},
    {Mdl::PropIce, "p_ice", propIce, {-4.2f, -0.1f, -3.2f}, {4.4f, 8.8f, 4.0f}, 64, 420},
    {Mdl::PropRing, "p_ring", propRing, {-4.4f, 3.4f, -4.4f}, {4.4f, 8.6f, 4.4f}, 90, 1100},
    {Mdl::PropObelisk, "p_obelisk", propObelisk, {-1.2f, -0.1f, -1.2f}, {1.2f, 9.1f, 1.2f}, 72, 240},
    {Mdl::HandPalm, "palm", handPalm, {-2.8f, -0.95f, -1.4f}, {1.8f, 0.95f, 1.4f}, 80, 1600},
    {Mdl::HandFinger, "finger", handFinger, {-0.4f, -0.35f, -0.4f}, {1.45f, 0.35f, 0.4f}, 52, 420},
    {Mdl::Mask, "mask", mask, {-0.75f, -2.0f, -2.0f}, {1.5f, 2.2f, 2.0f}, 100, 3200},
    {Mdl::Cone, "cone", coneM, {-0.5f, -1.9f, -1.9f}, {0.6f, 1.9f, 1.9f}, 80, 1300},
    {Mdl::WhaleHead, "whalehead", whaleHead, {-3.5f, -1.5f, -2.0f}, {4.2f, 1.5f, 2.0f}, 96, 1900},
    {Mdl::WhaleBody, "whalebody", whaleBody, {-0.85f, -1.3f, -1.7f}, {0.85f, 1.9f, 1.7f}, 56, 520},
    {Mdl::WhaleTail, "whaletail", whaleTail, {-2.5f, -0.65f, -2.7f}, {1.5f, 0.65f, 2.7f}, 72, 760},
    {Mdl::PendArm, "pendarm", pendArm, {-0.7f, -11.3f, -1.0f}, {0.7f, 1.0f, 1.0f}, 100, 700},
    {Mdl::PendBob, "pendbob", pendBob, {-0.6f, -2.9f, -2.9f}, {0.6f, 2.2f, 2.9f}, 84, 1300},
    {Mdl::MirrorBall, "mirrorball", mirrorBall, {-2.6f, -2.6f, -2.6f}, {2.6f, 2.6f, 2.6f}, 84, 2400},
    {Mdl::SpeakerFace, "kingface", speakerFace, {-1.1f, -2.8f, -3.8f}, {1.4f, 3.6f, 3.8f}, 110, 3600},
    {Mdl::SpeakerLeg, "kingleg", speakerLeg, {-0.75f, -3.1f, -0.65f}, {1.2f, 0.5f, 0.65f}, 64, 700},
    {Mdl::Machine, "machine", machine, {-1.5f, -0.1f, -2.0f}, {2.2f, 6.1f, 2.0f}, 96, 2600},
    {Mdl::Reel, "reel", reel, {-0.9f, -0.9f, -0.4f}, {0.9f, 0.9f, 0.4f}, 56, 420},
    {Mdl::HarpFrame, "harp", harpFrame, {-0.8f, -0.5f, -4.0f}, {0.8f, 8.1f, 4.3f}, 96, 1500},
    {Mdl::ChoirHead, "choir", choirHead, {-1.1f, -0.1f, -1.1f}, {1.1f, 4.6f, 1.1f}, 80, 1200},
    {Mdl::Stylus, "stylus", stylus, {-6.8f, -0.1f, -1.3f}, {0.5f, 3.6f, 2.4f}, 120, 2400},
    {Mdl::ToneArm, "tonearm", toneArm, {-32.3f, 2.2f, -2.4f}, {-5.4f, 7.6f, 2.4f}, 130, 1300},
    {Mdl::Void, "void", voidM, {-2.8f, -2.8f, -2.8f}, {2.8f, 2.8f, 2.8f}, 84, 3000},
};

// The dancer is built by hand: about eighty triangles, thousands of copies.
void dancer(Mesh& m) {
    auto ring = [&](float y, float rx_, float rz_, int n, u8 part, float ny) {
        const int base = int(m.v.size());
        for (int i = 0; i < n; ++i) {
            const float a = kTau * (float(i) + 0.5f) / float(n);
            MeshVertex v{};
            v.p[0] = rx_ * std::cos(a), v.p[1] = y, v.p[2] = rz_ * std::sin(a);
            const V3 nn = norm({std::cos(a), ny, std::sin(a)});
            v.n[0] = i8(nn.x * 127), v.n[1] = i8(nn.y * 127), v.n[2] = i8(nn.z * 127);
            v.mat[0] = part;
            m.v.push_back(v);
        }
        return base;
    };
    auto tube = [&](int a, int b, int n) {
        for (int i = 0; i < n; ++i) {
            const int j = (i + 1) % n;
            const int q[6] = {a + i, b + i, b + j, a + i, b + j, a + j};
            for (int k : q) m.i.push_back(u16(k));
        }
    };
    const int n = 6;
    int r[6] = {ring(0.0f, 0.19f, 0.14f, n, 0, 0), ring(0.80f, 0.20f, 0.15f, n, 0, 0), ring(1.34f, 0.30f, 0.17f, n, 0, 0.2f), ring(1.46f, 0.09f, 0.09f, n, 0, 0.8f)};
    tube(r[0], r[1], n), tube(r[1], r[2], n), tube(r[2], r[3], n);
    const int h0 = ring(1.48f, 0.12f, 0.12f, n, 0, -0.6f), h1 = ring(1.66f, 0.19f, 0.19f, n, 0, 0.1f), h2 = ring(1.84f, 0.11f, 0.11f, n, 0, 0.9f);
    tube(h0, h1, n), tube(h1, h2, n);
    for (int i = 1; i + 1 < n; ++i) m.i.push_back(u16(h2)), m.i.push_back(u16(h2 + i + 1)), m.i.push_back(u16(h2 + i));
    for (int s = 0; s < 2; ++s) {  // arms hang from the shoulder; the vertex shader lifts them
        const float x = s ? 0.33f : -0.33f;
        const u8 part = s ? 170 : 85;
        const int at = int(m.v.size());
        const int a = ring(0.70f, 0.045f, 0.045f, 3, part, -0.5f), b = ring(1.34f, 0.07f, 0.07f, 3, part, 0.3f);
        for (int i = at; i < int(m.v.size()); ++i) m.v[size_t(i)].p[0] += x;
        tube(a, b, 3);
    }
    const int at = int(m.v.size());
    const int a = ring(0.40f, 0.040f, 0.040f, 3, 255, -0.5f), b = ring(0.70f, 0.040f, 0.040f, 3, 255, 0.5f);
    for (int i = at; i < int(m.v.size()); ++i) m.v[size_t(i)].p[0] += 0.33f;
    tube(a, b, 3);
    m.radius = 1.9f;
}

// One of the swarm, by hand as well, for there are hundreds: twelve facets, chrome in front, a burning tail.
void crackle(Mesh& m) {
    const int n = 6;
    const V3 nose{0.66f, 0, 0}, tail{-0.44f, 0, 0};
    auto facet = [&](V3 a, V3 b, V3 c, u8 metal, u8 rough, u8 glow, u8 tint) {
        const V3 nn = norm(cross(b - a, c - a));
        for (const V3& q : {a, b, c}) {
            MeshVertex v{};
            v.p[0] = q.x, v.p[1] = q.y, v.p[2] = q.z;
            v.n[0] = i8(nn.x * 127), v.n[1] = i8(nn.y * 127), v.n[2] = i8(nn.z * 127);
            v.mat[0] = metal, v.mat[1] = rough, v.mat[2] = glow, v.mat[3] = tint;
            m.i.push_back(u16(m.v.size())), m.v.push_back(v);
        }
    };
    for (int i = 0; i < n; ++i) {
        const float a0 = kTau * float(i) / float(n), a1 = kTau * float(i + 1) / float(n);
        const V3 p0{0.02f, 0.26f * std::cos(a0), 0.26f * std::sin(a0)}, p1{0.02f, 0.26f * std::cos(a1), 0.26f * std::sin(a1)};
        facet(nose, p0, p1, 215, 60, 45, 120);
        facet(tail, p1, p0, 0, 120, 255, 255);
    }
    m.radius = 0.7f;
}

}  // namespace

void sculptAll(ModelPack& out, const char* only, const ModelPack* old) {
    out = ModelPack{};
    auto put = [&](Mdl id, const Mesh& m) {
        ModelInfo& f = out.info[int(id)];
        f.baseVertex = i32(out.verts.size());
        f.vertices = u32(m.v.size());
        f.firstIndex = u32(out.idx.size());
        f.indices = u32(m.i.size());
        f.radius = m.radius;
        out.verts.insert(out.verts.end(), m.v.begin(), m.v.end());
        out.idx.insert(out.idx.end(), m.i.begin(), m.i.end());
    };
    for (const Job& j : kJobs) {
        const bool rough = only && *only && !std::strstr(only, j.name);
        if (rough && old) {
            const ModelInfo& f = old->info[int(j.id)];
            Mesh same;
            same.v.assign(old->verts.begin() + f.baseVertex, old->verts.begin() + f.baseVertex + f.vertices), same.i.assign(old->idx.begin() + f.firstIndex, old->idx.begin() + f.firstIndex + f.indices);
            same.radius = f.radius;
            put(j.id, same);
            continue;
        }
        const Mesh m = sculpt(j.f, j.lo, j.hi, rough ? minv(j.res, 24) : j.res, j.tris);
        put(j.id, m);
        std::printf("%-12s %5zu vertices %5zu triangles\n", j.name, m.v.size(), m.i.size() / 3);
        std::fflush(stdout);
    }
    Mesh d;
    dancer(d);
    put(Mdl::Dancer, d);
    Mesh c;
    crackle(c);
    put(Mdl::Crackle, c);
    std::printf("dancer %zu triangles; all: %zu vertices, %zu triangles, %zu KB\n", d.i.size() / 3, out.verts.size(), out.idx.size() / 3,
                (out.verts.size() * sizeof(MeshVertex) + out.idx.size() * 2) >> 10);
}

}  // namespace rv
