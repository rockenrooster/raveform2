#include "game/palette.h"

namespace rv {

namespace {

V4 c4(u32 hex, float k, float w) { return v4(srgbHex(hex) * k, w); }
V3 dirOf(float az, float el) {  // degrees; azimuth 0 is straight ahead (-z)
    const float a = az * kPi / 180, e = el * kPi / 180;
    return {std::sin(a) * std::cos(e), std::sin(e), -std::cos(a) * std::cos(e)};
}

struct A {  // a dark side
    u32 top, mid, low, haze, sun, groove, a0, a1, a2, own, shell, heart, danger, amb;
    float midH, sunAz, sunEl, sunR, aurora;
    u32 vinyl = 0x07070b;
    float rainbow = 0.30f, stars = 1.0f, hazeD = 0.012f;
};
struct B {  // a bright side
    u32 top, mid, low, haze, sun, vinyl, a0, a1, a2, ink, shell, heart, danger, amb;
    float midH, sunAz, sunEl, sunR, filament;
    float rainbow = 0.55f, cloud = 0.9f, hazeD = 0.010f, bright = 0.80f;
};

SidePal dark(const A& d) {
    SidePal p;
    p.skyTop = c4(d.top, 0.7f, d.stars);
    p.skyMid = c4(d.mid, 0.75f, d.midH);
    p.skyLow = c4(d.low, 0.85f, d.aurora);
    p.haze = c4(d.haze, 0.45f, d.hazeD);
    p.sunDir = v4(dirOf(d.sunAz, d.sunEl), d.sunR);
    p.sunCol = c4(d.sun, 1.2f, 0.55f);
    p.vinyl = c4(d.vinyl, 1.0f, 0.085f);
    p.groove = c4(d.groove, 1.0f, d.rainbow);
    p.acc[0] = c4(d.a0, 1.0f, 1), p.acc[1] = c4(d.a1, 1.0f, 1), p.acc[2] = c4(d.a2, 1.0f, 1), p.acc[3] = c4(d.own, 1.0f, 1);
    p.body[0] = c4(d.shell, 1.0f, 1), p.body[1] = c4(d.heart, 1.0f, 1);
    p.danger = c4(d.danger, 1.5f, 1);
    p.amb = c4(d.amb, 0.9f, 1.0f);
    return p;
}
SidePal bright(const B& d) {
    SidePal p;
    const float k = d.bright;
    p.skyTop = c4(d.top, k, d.cloud);
    p.skyMid = c4(d.mid, k, d.midH);
    p.skyLow = c4(d.low, k, d.filament);
    p.haze = c4(d.haze, k * 0.95f, d.hazeD);
    p.sunDir = v4(dirOf(d.sunAz, d.sunEl), d.sunR);
    p.sunCol = c4(d.sun, 1.0f, 0.55f);
    p.vinyl = c4(d.vinyl, 0.90f, 0.045f);
    p.groove = {1, 1, 1, d.rainbow};
    p.acc[0] = c4(d.a0, 1.0f, 1), p.acc[1] = c4(d.a1, 1.0f, 1), p.acc[2] = c4(d.a2, 1.0f, 1), p.acc[3] = c4(d.ink, 1.0f, 1);
    p.body[0] = v4(lerp(srgbHex(d.ink), srgbHex(d.a0), 0.45f), 1), p.body[1] = c4(d.heart, 1.0f, 1);
    (void)d.shell;
    p.danger = c4(d.danger, 1.0f, 1);
    p.amb = c4(d.amb, 0.86f, 1.0f);
    return p;
}

RecordLook g_looks[kRecords];
bool g_ready = false;

void build() {
    // Who is who (docs/DESIGN.md 10): the colour that only the enemies of a side wear, and its partner. Every one of them keeps 0.16 or more away in OKLab
    // from the floor and its lights, from danger, from gold (what the game gives) and from white and ink (what is ours).
    static constexpr u32 kFoe[kRecords][2][2] = {
        {{0xff3fd2, 0xb07aff}, {0xc42be0, 0x7a48f0}}, {{0x12b2ff, 0x4fe6c8}, {0x4a62ff, 0x9a45e8}}, {{0xcb58ff, 0x8f7aff}, {0x9a3df0, 0xd63cc4}}, {{0x12b6ff, 0x6a90ff}, {0xd42cc4, 0x8a45ee}},
        {{0x0ee09a, 0x35c4ff}, {0x009a9e, 0x3a74f0}}, {{0xff55cf, 0xbe78ff}, {0x8048ff, 0xcc3ad6}}, {{0x3cf048, 0x18e0b4}, {0x12a566, 0x1498ba}}, {{0xff55d8, 0xbe78ff}, {0xd436bc, 0x8a55f4}},
        {{0x14dcc0, 0x55aaff}, {0x5262f6, 0x9c4ae6}}, {{0xff40d4, 0xb07aff}, {0x5a62ff, 0xb04aee}}};
    auto set = [](int i, const char* t, const A& a, const B& b, Mdl pa, int na, float ra, float sa, Mdl pb, int nb, float rb, float sb, int label) {
        RecordLook& r = g_looks[i];
        r.title = t;
        r.side[0] = dark(a), r.side[1] = bright(b);
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < 2; ++k) r.side[s].foe[k] = c4(kFoe[i][s][k], 1.0f, 1);
        r.prop[0] = pa, r.props[0] = na, r.propR[0] = ra, r.propScale[0] = sa;
        r.prop[1] = pb, r.props[1] = nb, r.propR[1] = rb, r.propScale[1] = sb;
        static constexpr int kUnderPearl[kRecords] = {0, 0, 0, 0, 2, 0, 1, 0, 0, 2};  // (it stands out from the pearl, and it is not the enemies' colour)
        r.label = label, r.needle[0] = 1, r.needle[1] = kUnderPearl[i];
    };
    // (Nothing but danger wears the danger colour: keep every accent 0.13 or more away from it in OKLab, as docs/DESIGN.md 10 says.)
    //            top       mid       low       haze      sun       groove    a0        a1        a2        own       shell     heart     danger    amb
    set(0, "FIRST PRESS",
        A{0x05030f, 0x1c0d46, 0x6a2aa8, 0x2c1260, 0xc58bff, 0xb8a8ff, 0x8a4dff, 0x1fd4ff, 0xff3fc0, 0x7df3ff, 0xa9adcf, 0xff4fc8, 0xff3448, 0x2a2350, 0.34f, 8, 13, 0.16f, 0.75f},
        B{0x5f9be6, 0xffd2ae, 0xff9f8a, 0xffdcc6, 0xfff0d2, 0xf4efe9, 0x2346e0, 0xff8a4a, 0xf4a81f, 0x141c58, 0xf6f1ea, 0xff8440, 0xd4143a, 0xc9d4f2, 0.42f, -14, 17, 0.13f, 0.55f},
        Mdl::PropSpeaker, 14, 50, 1.25f, Mdl::PropArch, 12, 52, 1.35f, 0);
    set(1, "WARPED",
        A{0x0a0205, 0x3a0a10, 0xc2331a, 0x4a1010, 0xffb14a, 0xffc9a0, 0xff7414, 0xffa51f, 0xff4fc0, 0xffe08a, 0xc9a49a, 0xffb02e, 0xff2f5a, 0x40201c, 0.30f, -20, 9, 0.24f, 0.45f},
        B{0x3fb4c4, 0xf7dca4, 0xf2b56b, 0xf8e3bd, 0xfff6dc, 0xf6ecd9, 0x0f8f98, 0xe87420, 0xa8489c, 0x47200f, 0xfaf2e2, 0xe87420, 0xc4123c, 0xdfe0d4, 0.40f, 24, 24, 0.10f, 0.35f},
        Mdl::PropDune, 16, 54, 1.3f, Mdl::PropObelisk, 14, 55, 1.4f, 2);
    set(2, "DEEP CUT",
        A{0x010a12, 0x04303a, 0x0c8a80, 0x05343c, 0x9dfff0, 0xa8ffe9, 0x10d8b0, 0x3dff86, 0x2a7bff, 0xb8ffe0, 0x93c4c4, 0x54ffb0, 0xff4a4a, 0x123a40, 0.36f, 0, 20, 0.12f, 1.0f},
        B{0x46c6d8, 0xbdf0e4, 0xffd6c2, 0xd6f4ea, 0xffffff, 0xeff6f2, 0x0a86a6, 0xff945a, 0xffb23f, 0x083b52, 0xf6fbf8, 0xff945a, 0xce1f45, 0xcfeaf0, 0.44f, 14, 26, 0.10f, 0.6f},
        Mdl::PropCoral, 18, 50, 1.15f, Mdl::PropPalm, 14, 50, 1.1f, 5);
    set(3, "LOCKED GROOVE",
        A{0x050506, 0x1a1a1e, 0x8f1016, 0x2a0a0d, 0xff4040, 0xffdada, 0xff2323, 0xf2f2f2, 0xff5a5a, 0xffffff, 0xc4c4ca, 0xff3030, 0xffb400, 0x2c2c32, 0.26f, 18, 11, 0.18f, 0.25f, 0x060607, 0.15f, 0.3f},
        B{0xb9d2e6, 0xe9f1f6, 0xd3e2ec, 0xe7eff4, 0xffffff, 0xf4f6f7, 0x0f6fe0, 0x13b0d8, 0xffa51f, 0x0c2a4a, 0xfafbfc, 0x1580f0, 0xe0301e, 0xd8e4ee, 0.46f, -20, 30, 0.08f, 0.8f, 0.25f, 0.5f},
        Mdl::PropGear, 14, 52, 1.3f, Mdl::PropObelisk, 18, 52, 1.1f, 3);
    set(4, "WHITE LABEL",
        A{0x0b0208, 0x3b0a34, 0xb21a78, 0x3d0b34, 0xffd777, 0xffd9a8, 0xff35c0, 0xffc23a, 0x9b4dff, 0xffe9a8, 0xd9b8a0, 0xffc93d, 0xff3355, 0x3c1c34, 0.32f, -6, 15, 0.15f, 0.5f},
        B{0xff9ec4, 0xffd9e4, 0xfff0a8, 0xffe6e2, 0xfffbe0, 0xfaf1f1, 0xef3aa4, 0xffb400, 0x7a4be0, 0x5a1038, 0xfff7f4, 0xf5468f, 0xc4122e, 0xf0dde8, 0.40f, 10, 22, 0.12f, 0.5f},
        Mdl::PropColumn, 18, 50, 1.2f, Mdl::PropColumn, 18, 50, 1.2f, 1);
    set(5, "DUBPLATE",
        A{0x030a04, 0x0b2a14, 0x3a8a1c, 0x0d2f17, 0xd6ff5a, 0xd8ffb0, 0x7dff2a, 0x9b3dff, 0x20e0a0, 0xe4ff9a, 0xa6bda0, 0xa6ff3a, 0xff3d3d, 0x1c3420, 0.34f, 22, 12, 0.20f, 0.7f},
        B{0x9fd8a8, 0xe4f3c8, 0xfff2b8, 0xe9f5d6, 0xfffff0, 0xf3f5ea, 0x2f9e44, 0xf0a500, 0x6741d9, 0x1b3a1e, 0xfbfcf4, 0x51b749, 0xd01c3c, 0xdcebd6, 0.42f, -10, 24, 0.12f, 0.45f},
        Mdl::PropTree, 16, 50, 1.25f, Mdl::PropTree, 16, 50, 1.2f, 7);
    set(6, "PICTURE DISC",
        A{0x04041a, 0x10106a, 0x2b3cff, 0x0f1058, 0xff5ce0, 0xc0c8ff, 0x2f4bff, 0xff2fb0, 0x20f0ff, 0xfff05a, 0xaab4ff, 0xfff03a, 0xff3a3a, 0x1c1f58, 0.36f, 0, 14, 0.17f, 0.4f},
        B{0xc7b4ff, 0xffd1ec, 0xb9f0ff, 0xf3e2fb, 0xffffff, 0xfbf3fa, 0xff66c0, 0x35b8ff, 0xffc93a, 0x4a2a80, 0xfffaff, 0xff6fb8, 0xdb1f4a, 0xece2fa, 0.42f, 12, 20, 0.14f, 0.7f, 0.9f},
        Mdl::PropCandy, 16, 50, 1.2f, Mdl::PropCandy, 18, 50, 1.25f, 6);
    set(7, "ACETATE",
        A{0x01050c, 0x082440, 0x1f7fb8, 0x0a2a48, 0xd8f6ff, 0xd0f0ff, 0x3ab4ff, 0x7dffe0, 0xa07dff, 0xe8fbff, 0xb8d0e0, 0x8af0ff, 0xff4a5c, 0x1a3048, 0.40f, -12, 18, 0.11f, 1.35f},
        B{0xa8cbe8, 0xe6f2fa, 0xfdf1dc, 0xeef5fa, 0xfffaea, 0xf6fafc, 0x3a7ec8, 0xd8a13a, 0x6ad0c8, 0x1c3a5c, 0xfdfeff, 0x4aa8e8, 0xd42440, 0xe2eef8, 0.44f, 16, 18, 0.11f, 0.4f, 0.75f},
        Mdl::PropIce, 18, 50, 1.25f, Mdl::PropIce, 18, 50, 1.25f, 8);
    set(8, "GOLDEN RECORD",
        A{0x020208, 0x0c0c24, 0x3a2a5a, 0x12102c, 0xffd070, 0xffe2a8, 0xffb52e, 0x5a7dff, 0xff6fd0, 0xfff0c0, 0xe0c080, 0xffd050, 0xff3b52, 0x24203c, 0.44f, 6, 22, 0.22f, 0.35f, 0x0b0803, 0.45f, 1.6f},
        B{0xffd98a, 0xfff1cc, 0xfffaf0, 0xfff3da, 0xffffff, 0xf8efd8, 0xc8860a, 0xee7a2a, 0x4a5ad8, 0x4a2c08, 0xfffaf0, 0xe89a10, 0xc8143a, 0xf6ead2, 0.46f, 0, 24, 0.20f, 0.35f},
        Mdl::PropRing, 9, 56, 1.35f, Mdl::PropColumn, 20, 50, 1.3f, 9);
    set(9, "RUN-OUT",
        A{0x000000, 0x06060a, 0x20202c, 0x08080c, 0xffffff, 0xffffff, 0xffffff, 0x9aa4ff, 0xff4fc8, 0xffffff, 0xb8b8c0, 0xffffff, 0xff2a3a, 0x202028, 0.50f, 0, 16, 0.26f, 0.15f, 0x030304, 0.10f, 0.6f},
        B{0xe9e9ec, 0xf6f6f7, 0xffffff, 0xf4f4f5, 0xffffff, 0xf7f7f8, 0x1a1a22, 0x5560e0, 0xff4fa8, 0x0a0a10, 0xffffff, 0x20202a, 0xd8102c, 0xececf0, 0.50f, 0, 20, 0.18f, 0.6f, 0.35f, 0.3f},
        Mdl::PropObelisk, 12, 54, 1.6f, Mdl::PropArch, 12, 54, 1.4f, 4);
    g_ready = true;
}

}  // namespace

int djAccent(const SidePal& p, int side, int dj) {
    const int first = side ? 1 : 3;
    if (!dj) return first;
    auto hue = [](const V4& c) {
        const float m = maxv(c.x, maxv(c.y, c.z)) + 1e-4f;
        return V3{std::sqrt(maxv(c.x, 0.0f) / m), std::sqrt(maxv(c.y, 0.0f) / m), std::sqrt(maxv(c.z, 0.0f) / m)};
    };
    auto apart = [&](const V4& a, const V4& b) { const V3 d = hue(a) - hue(b); return dot(d, d); };
    int best = 0;
    float far_ = -1;
    for (int k = 0; k < 3; ++k) {
        if (k == first) continue;
        const float d = minv(apart(p.acc[k], p.acc[first]), 2 * apart(p.acc[k], p.danger));  // (nor should it look like danger)
        if (d > far_) far_ = d, best = k;
    }
    return best;
}

const RecordLook& recordLook(int i) {
    if (!g_ready) build();
    return g_looks[clampv(i, 0, kRecords - 1)];
}

}  // namespace rv
