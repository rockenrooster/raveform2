#pragma once
// Distance fields and the way from a field to a mesh: dual contouring (sharp edges stay sharp), then edge collapse by
// quadric error down to a phone's budget, then normals and surfaces read back from the field itself.
#include <functional>
#include <vector>

#include "core/math.h"
#include "gpu/mesh_vertex.h"

namespace rv::sdf {

struct Mat {
    float metal = 1, rough = 0.15f, glow = 0, tint = 0;
};
struct Hit {
    float d = 1e9f;
    Mat m;
};

inline float vmax(V3 v) { return maxv(v.x, maxv(v.y, v.z)); }
inline V3 vabs(V3 v) { return {std::fabs(v.x), std::fabs(v.y), std::fabs(v.z)}; }
inline V3 vmax0(V3 v) { return {maxv(v.x, 0.0f), maxv(v.y, 0.0f), maxv(v.z, 0.0f)}; }

inline float sphere(V3 p, float r) { return len(p) - r; }
inline float ellipsoid(V3 p, V3 r) {
    const V3 a{p.x / r.x, p.y / r.y, p.z / r.z}, b{p.x / (r.x * r.x), p.y / (r.y * r.y), p.z / (r.z * r.z)};
    const float k0 = len(a), k1 = len(b);
    return k1 > 1e-9f ? k0 * (k0 - 1) / k1 : -minv(r.x, minv(r.y, r.z));
}
inline float box(V3 p, V3 b, float r = 0) {
    const V3 q = vabs(p) - b + V3{r, r, r};
    return len(vmax0(q)) + minv(vmax(q), 0.0f) - r;
}
inline float cylY(V3 p, float r, float h, float rd = 0) {  // along y, half height h
    const V2 d{len(V2{p.x, p.z}) - r + rd, std::fabs(p.y) - h + rd};
    return minv(maxv(d.x, d.y), 0.0f) + len(V2{maxv(d.x, 0.0f), maxv(d.y, 0.0f)}) - rd;
}
inline float cylZ(V3 p, float r, float h, float rd = 0) { return cylY({p.x, p.z, p.y}, r, h, rd); }
inline float cylX(V3 p, float r, float h, float rd = 0) { return cylY({p.y, p.x, p.z}, r, h, rd); }
inline float torusY(V3 p, float R, float r) { return len(V2{len(V2{p.x, p.z}) - R, p.y}) - r; }
inline float torusZ(V3 p, float R, float r) { return torusY({p.x, p.z, p.y}, R, r); }
inline float capsule(V3 p, V3 a, V3 b, float ra, float rb) {
    const V3 pa = p - a, ba = b - a;
    const float h = sat(dot(pa, ba) / dot(ba, ba));
    return len(pa - ba * h) - lerp(ra, rb, h);
}
inline float coneY(V3 p, float r0, float r1, float h, float rd = 0) {  // radius r0 at y = 0, r1 at y = h
    const float q = len(V2{p.x, p.z}), t = clampv(p.y / h, 0.0f, 1.0f);
    const float slope = (r0 - r1) / h, k = 1 / std::sqrt(1 + slope * slope);
    const float side = (q - lerp(r0, r1, p.y / h)) * k;
    (void)t;
    const float cap = maxv(-p.y, p.y - h);
    const V2 d{side + rd, cap + rd};
    return minv(maxv(d.x, d.y), 0.0f) + len(V2{maxv(d.x, 0.0f), maxv(d.y, 0.0f)}) - rd;
}
// A flat shape (a function of x, z) thickened along y.
inline float plate(float d2, float y, float h, float rd = 0) {
    const V2 d{d2 + rd, std::fabs(y) - h + rd};
    return minv(maxv(d.x, d.y), 0.0f) + len(V2{maxv(d.x, 0.0f), maxv(d.y, 0.0f)}) - rd;
}
inline float poly2(V2 p, const V2* v, int n) {  // signed distance to a polygon
    float d = len2(p - v[0]), s = 1;
    for (int i = 0, j = n - 1; i < n; j = i, ++i) {
        const V2 e = v[j] - v[i], w = p - v[i];
        const V2 b = w - e * sat(dot(w, e) / dot(e, e));
        d = minv(d, len2(b));
        const bool c1 = p.y >= v[i].y, c2 = p.y < v[j].y, c3 = e.x * w.y > e.y * w.x;
        if ((c1 && c2 && c3) || (!c1 && !c2 && !c3)) s = -s;
    }
    return s * std::sqrt(d);
}
inline float star2(V2 p, int n, float r, float inner) {  // a star of n points
    const float an = kPi / float(n);
    float a = std::atan2(p.y, p.x);
    a = std::fabs(std::fmod(std::fabs(a), 2 * an) - an);
    const float l = len(p);
    const V2 q{l * std::cos(an - a), l * std::sin(an - a)};
    const V2 v0{r, 0}, v1{inner * std::cos(an), inner * std::sin(an)};
    const V2 e = v1 - v0, w = q - v0;
    const V2 b = w - e * sat(dot(w, e) / dot(e, e));
    return len(b) * (cross(e, w) > 0 ? -1.0f : 1.0f);
}

inline float smin(float a, float b, float k) {
    const float h = maxv(k - std::fabs(a - b), 0.0f) / k;
    return minv(a, b) - h * h * k * 0.25f;
}
inline float smax(float a, float b, float k) { return -smin(-a, -b, k); }
inline Hit join(Hit a, Hit b) { return a.d < b.d ? a : b; }
inline Hit blend(Hit a, Hit b, float k) {
    Hit r = a.d < b.d ? a : b;
    r.d = smin(a.d, b.d, k);
    return r;
}
inline Hit cut(Hit a, float d, float k = 0) {
    a.d = k > 0 ? smax(a.d, -d, k) : maxv(a.d, -d);
    return a;
}
// Where the tool cut, the wall takes the tool's surface (glowing seams).
inline Hit carve(Hit a, float d, Mat wall) {
    if (-d > a.d) a.m = wall;
    a.d = maxv(a.d, -d);
    return a;
}
inline V3 rx(V3 p, float a) { const float c = std::cos(a), s = std::sin(a); return {p.x, c * p.y - s * p.z, s * p.y + c * p.z}; }
inline V3 ry(V3 p, float a) { const float c = std::cos(a), s = std::sin(a); return {c * p.x + s * p.z, p.y, -s * p.x + c * p.z}; }
inline V3 rz(V3 p, float a) { const float c = std::cos(a), s = std::sin(a); return {c * p.x - s * p.y, s * p.x + c * p.y, p.z}; }
// Folds the plane round y into one of n equal slices, centred on +x.
inline V3 around(V3 p, int n, float turn = 0) {
    const float an = kTau / float(n);
    float a = std::atan2(p.z, p.x) + turn;
    a = std::fmod(a + an * 0.5f + kTau * 4, an) - an * 0.5f;
    const float r = len(V2{p.x, p.z});
    return {r * std::cos(a), p.y, r * std::sin(a)};
}

using Field = std::function<Hit(V3)>;

struct Mesh {
    std::vector<MeshVertex> v;
    std::vector<u16> i;
    float radius = 0;
};
Mesh sculpt(const Field& f, V3 lo, V3 hi, int res, int triangles, float crease = 0.72f);

}  // namespace rv::sdf
