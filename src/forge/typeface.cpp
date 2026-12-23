// Skeletons on a grid: baseline 0, capitals 10 high. M move, L line, Q curve (control, end), D a dot.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/math.h"
#include "forge/font.h"

namespace rv {

namespace {

struct Skel {
    u32 code;
    float w;
    const char* path;
};
const Skel kSkel[] = {
    {'A', 7.6f, "M0,0 L0,6.9 Q0,10 3.1,10 L4.5,10 Q7.6,10 7.6,6.9 L7.6,0 M0,4.1 L7.6,4.1"},
    {'B', 7.5f, "M0,0 L0,10 L4.5,10 Q7,10 7,7.65 Q7,5.3 4.5,5.3 L0,5.3 M4.5,5.3 Q7.5,5.3 7.5,2.65 Q7.5,0 4.5,0 L0,0"},
    {'C', 7.2f, "M7.2,10 L3.1,10 Q0,10 0,6.9 L0,3.1 Q0,0 3.1,0 L7.2,0"},
    {'D', 7.6f, "M0,0 L0,10 L4.4,10 Q7.6,10 7.6,6.8 L7.6,3.2 Q7.6,0 4.4,0 L0,0"},
    {'E', 6.9f, "M6.9,10 L0,10 L0,0 L6.9,0 M0,5.1 L6.1,5.1"},
    {'F', 6.7f, "M6.7,10 L0,10 L0,0 M0,4.9 L5.9,4.9"},
    {'G', 7.5f, "M7.2,10 L3.1,10 Q0,10 0,6.9 L0,3.1 Q0,0 3.1,0 L7.5,0 L7.5,4.7 L4.4,4.7"},
    {'H', 7.6f, "M0,0 L0,10 M7.6,0 L7.6,10 M0,5.1 L7.6,5.1"},
    {'I', 0.0f, "M0,0 L0,10"},
    {'J', 5.8f, "M5.8,10 L5.8,3 Q5.8,0 2.9,0 Q0,0 0,2.7"},
    {'K', 7.2f, "M0,0 L0,10 M6.9,10 L0.3,4.3 M2.7,6.3 L7.2,0"},
    {'L', 6.3f, "M0,10 L0,0 L6.3,0"},
    {'M', 9.2f, "M0,0 L0,10 L4.6,3.4 L9.2,10 L9.2,0"},
    {'N', 7.7f, "M0,0 L0,10 L7.7,0 L7.7,10"},
    {'O', 7.9f, "M3.2,0 Q0,0 0,3.2 L0,6.8 Q0,10 3.2,10 L4.7,10 Q7.9,10 7.9,6.8 L7.9,3.2 Q7.9,0 4.7,0 L3.2,0"},
    {'P', 7.3f, "M0,0 L0,10 L4.4,10 Q7.3,10 7.3,7.1 Q7.3,4.2 4.4,4.2 L0,4.2"},
    {'Q', 7.9f, "M3.2,0 Q0,0 0,3.2 L0,6.8 Q0,10 3.2,10 L4.7,10 Q7.9,10 7.9,6.8 L7.9,3.2 Q7.9,0 4.7,0 L3.2,0 M5.0,2.9 L8.3,-0.7"},
    {'R', 7.4f, "M0,0 L0,10 L4.4,10 Q7.2,10 7.2,7.2 Q7.2,4.4 4.4,4.4 L0,4.4 M3.9,4.4 L7.4,0"},
    {'S', 7.2f, "M6.8,10 L2.6,10 Q0,10 0,7.6 Q0,5.15 2.7,5.15 L4.5,5.15 Q7.2,5.15 7.2,2.6 Q7.2,0 4.5,0 L0.2,0"},
    {'T', 8.0f, "M0,10 L8,10 M4,10 L4,0"},
    {'U', 7.6f, "M0,10 L0,3.1 Q0,0 3.1,0 L4.5,0 Q7.6,0 7.6,3.1 L7.6,10"},
    {'V', 8.2f, "M0,10 L4.1,0 L8.2,10"},
    {'W', 11.4f, "M0,10 L2.8,0 L5.7,7.6 L8.6,0 L11.4,10"},
    {'X', 7.6f, "M0,10 L7.6,0 M7.6,10 L0,0"},
    {'Y', 8.0f, "M0,10 L4,4.6 L8,10 M4,4.6 L4,0"},
    {'Z', 7.2f, "M0,10 L7.2,10 L0,0 L7.2,0"},
    {'0', 7.3f, "M3.1,0 Q0,0 0,3.1 L0,6.9 Q0,10 3.1,10 L4.2,10 Q7.3,10 7.3,6.9 L7.3,3.1 Q7.3,0 4.2,0 L3.1,0"},
    {'1', 3.0f, "M0,7.7 L3,10 L3,0"},
    {'2', 7.0f, "M0.2,10 L4.2,10 Q7,10 7,7.5 Q7,5.7 5.3,4.5 L0,0 L7,0"},
    {'3', 7.1f, "M0.2,10 L4.3,10 Q6.8,10 6.8,7.65 Q6.8,5.3 4.3,5.3 L1.9,5.3 M4.3,5.3 Q7.1,5.3 7.1,2.65 Q7.1,0 4.3,0 L0,0"},
    {'4', 7.6f, "M5.7,0 L5.7,10 L0,2.9 L7.6,2.9"},
    {'5', 7.1f, "M6.7,10 L0.5,10 L0.5,5.8 L4.2,5.8 Q7.1,5.8 7.1,2.9 Q7.1,0 4.2,0 L0,0"},
    {'6', 7.2f, "M6.5,10 L3.1,10 Q0,10 0,6.9 L0,2.9 Q0,0 2.9,0 L4.3,0 Q7.2,0 7.2,2.9 Q7.2,5.8 4.3,5.8 L0,5.8"},
    {'7', 7.0f, "M0,10 L7,10 L2.5,0"},
    {'8', 7.2f, "M2.7,5.3 Q0.3,5.3 0.3,7.65 Q0.3,10 2.8,10 L4.4,10 Q6.9,10 6.9,7.65 Q6.9,5.3 4.5,5.3 L2.7,5.3 Q0,5.3 0,2.65 Q0,0 2.8,0 L4.4,0 Q7.2,0 7.2,2.65 Q7.2,5.3 4.5,5.3"},
    {'9', 7.2f, "M0.7,0 L4.1,0 Q7.2,0 7.2,3.1 L7.2,7.1 Q7.2,10 4.3,10 L2.9,10 Q0,10 0,7.1 Q0,4.2 2.9,4.2 L7.2,4.2"},
    {'.', 0.0f, "D0,0.1"},
    {',', 0.4f, "M0.4,0.2 L-0.2,-1.7"},
    {':', 0.0f, "D0,1.6 D0,6.6"},
    {'!', 0.0f, "M0,10 L0,3.4 D0,0.1"},
    {'?', 6.0f, "M0,10 L3.5,10 Q6,10 6,7.8 Q6,6.1 4.4,5.3 Q3,4.6 3,3.3 D3,0.1"},
    {'\'', 0.0f, "M0,10 L0,7.4"},
    {'"', 2.4f, "M0,10 L0,7.4 M2.4,10 L2.4,7.4"},
    {'-', 4.0f, "M0,4.9 L4,4.9"},
    {'+', 5.8f, "M0,4.9 L5.8,4.9 M2.9,2 L2.9,7.8"},
    {'/', 4.6f, "M0,-0.8 L4.6,10.8"},
    {'%', 8.4f, "M1.2,0 L7.2,10 M1.5,10 Q0,10 0,8.4 Q0,6.8 1.5,6.8 Q3,6.8 3,8.4 Q3,10 1.5,10 M6.9,3.2 Q5.4,3.2 5.4,1.6 Q5.4,0 6.9,0 Q8.4,0 8.4,1.6 Q8.4,3.2 6.9,3.2"},
    {'(', 2.3f, "M2.3,11.3 Q0,9 0,5 Q0,1 2.3,-1.3"},
    {')', 2.3f, "M0,11.3 Q2.3,9 2.3,5 Q2.3,1 0,-1.3"},
    {'=', 5.4f, "M0,3.2 L5.4,3.2 M0,6.7 L5.4,6.7"},
    {'&', 7.8f, "M7.8,0 L1.6,6.6 Q0.6,7.7 1.3,8.9 Q2.0,10 3.3,10 Q5.4,10 5.4,8 Q5.4,6.5 3.3,5.5 Q0,4.4 0,2.4 Q0,0 2.9,0 Q6.6,0 7.4,4.2"},
    {'>', 4.6f, "M0,9.2 L4.6,5 L0,0.8"},
    {'<', 4.6f, "M4.6,9.2 L0,5 L4.6,0.8"},
    {'*', 5.0f, "M2.5,9.8 L2.5,4.8 M0.3,8.5 L4.7,6.1 M4.7,8.5 L0.3,6.1"},
    {0xD7, 5.6f, "M0,2.1 L5.6,7.7 M5.6,2.1 L0,7.7"},        // x (times)
    {0x2022, 0.0f, "D0,4.9"},                               // bullet
    {0x2192, 7.6f, "M0,5 L7.4,5 M4.2,8.2 L7.4,5 L4.2,1.8"},  // arrow
    {0x266A, 5.6f, "M2.6,1.4 L2.6,10 L6.4,8.6 L6.4,6.4 D1.6,1.2 D2.0,1.5"},  // note
};

struct Seg { V2 a, b; bool dot; };

void trace(const char* s, float sx, std::vector<Seg>& out) {
    V2 at{};
    auto num = [&]() {
        char* e = nullptr;
        const float v = std::strtof(s, &e);
        s = e;
        if (*s == ',') ++s;
        return v;
    };
    while (*s) {
        const char c = *s++;
        if (c == ' ') continue;
        if (c == 'M') {
            at.x = num() * sx, at.y = num();
        } else if (c == 'L') {
            V2 p;
            p.x = num() * sx, p.y = num();
            out.push_back({at, p, false});
            at = p;
        } else if (c == 'D') {
            V2 p;
            p.x = num() * sx, p.y = num();
            out.push_back({p, p, true});
        } else if (c == 'Q') {
            V2 k, p;
            k.x = num() * sx, k.y = num();
            while (*s == ' ') ++s;
            p.x = num() * sx, p.y = num();
            V2 prev = at;
            for (int i = 1; i <= 12; ++i) {
                const float t = float(i) / 12, u = 1 - t;
                // Rounder than a plain quadratic: the control weighs more (a conic, near a circle's quarter).
                const float w = 1.414f, d = u * u + w * u * t + t * t;
                const V2 q = (at * (u * u) + k * (w * u * t) + p * (t * t)) * (1 / d);
                out.push_back({prev, q, false});
                prev = q;
            }
            at = p;
        }
    }
}

float round_(V2 p, const Seg& s, float r) {
    const V2 e = s.b - s.a, w = p - s.a;
    const float l = dot(e, e);
    return len(w - e * (l > 0 ? sat(dot(w, e) / l) : 0.0f)) - (s.dot ? r * 1.28f : r);
}

// The square pen: a box swept along the segment (its Minkowski sum), corners a little soft.
float square(V2 p, const Seg& s, float hx, float hy) {
    const float rd = 0.22f;
    V2 v[8];
    const V2 c[4] = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}};
    // Hull of the two boxes: the support in each direction.
    const V2 d = s.b - s.a;
    int n = 0;
    for (int i = 0; i < 4; ++i) {  // walk the box's corners; along an edge's normal the farther end wins
        const V2 e0 = c[i] - c[(i + 3) & 3], e1 = c[(i + 1) & 3] - c[i];
        const V2 n0{e0.y, -e0.x}, n1{e1.y, -e1.x};
        const float a = dot(d, n0), b = dot(d, n1);
        const V2 A = s.a + c[i], B = s.b + c[i];
        if (a >= 0 && b >= 0) v[n++] = B;
        else if (a <= 0 && b <= 0) v[n++] = A;
        else if (a > 0) v[n++] = B, v[n++] = A;
        else v[n++] = A, v[n++] = B;
    }
    float dist = 1e9f;
    bool in = true;
    for (int i = 0; i < n; ++i) {
        const V2 a = v[i], b = v[(i + 1) % n], e = b - a, w = p - a;
        const float l = dot(e, e);
        if (l < 1e-9f) continue;
        dist = minv(dist, len(w - e * sat(dot(w, e) / l)));
        if (cross(e, w) < 0) in = false;
    }
    (void)rd;
    return in ? -dist : dist;
}

}  // namespace

void drawFont(FontPack& f) {
    f.px.assign(size_t(FontPack::kSize) * FontPack::kSize, 0);
    int x = 2, y = 2, row = 0;
    for (int face = 0; face < 2; ++face) {
        const float px = face ? 6.1f : 4.3f;       // atlas pixels a grid unit
        const float sx = face ? 1.36f : 1.0f;      // the title face is wide
        const float hx = 1.72f, hy = 1.36f, r = 0.74f;
        const float ex = face ? hx : r, ey = face ? hy : r;
        const float side = face ? 0.62f : 0.95f;   // bearing on each side of the ink
        f.pxPerEm[face] = px / 0.07f;
        for (const Skel& k : kSkel) {
            std::vector<Seg> seg;
            trace(k.path, sx, seg);
            V2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f};
            for (const Seg& s : seg)
                for (const V2& p : {s.a, s.b}) lo = {minv(lo.x, p.x), minv(lo.y, p.y)}, hi = {maxv(hi.x, p.x), maxv(hi.y, p.y)};
            const float m = f.spread / px;
            lo = lo - V2{ex + m, ey + m}, hi = hi + V2{ex + m, ey + m};
            const int w = int(std::ceil((hi.x - lo.x) * px)), h = int(std::ceil((hi.y - lo.y) * px));
            if (x + w + 2 > FontPack::kSize) x = 2, y += row + 2, row = 0;
            if (y + h + 2 > FontPack::kSize) {
                std::fprintf(stderr, "font: the atlas is full\n");
                return;
            }
            for (int j = 0; j < h; ++j)
                for (int i = 0; i < w; ++i) {
                    const V2 p{lo.x + (float(i) + 0.5f) / px, hi.y - (float(j) + 0.5f) / px};
                    float d = 1e9f;
                    for (const Seg& s : seg) d = minv(d, face ? square(p, s, hx, hy) : round_(p, s, r));
                    const float v = 0.5f - d * px / (2 * f.spread);
                    f.px[size_t((y + j) * FontPack::kSize + x + i)] = u8(sat(v) * 255 + 0.5f);
                }
            Glyph g;
            g.code = k.code;
            g.x = u16(x), g.y = u16(y), g.w = u16(w), g.h = u16(h);
            g.ox = (lo.x + ex + side) * 0.07f, g.oy = -hi.y * 0.07f;
            g.adv = (k.w * sx + 2 * ex + 2 * side) * 0.07f;
            f.face[face].push_back(g);
            x += w + 2;
            row = maxv(row, h);
        }
        Glyph sp;
        sp.code = ' ';
        sp.adv = face ? 0.42f : 0.36f;
        f.face[face].push_back(sp);
    }
    std::printf("font: %zu + %zu glyphs, the atlas used to row %d\n", f.face[0].size(), f.face[1].size(), y + row);
}

}  // namespace rv
