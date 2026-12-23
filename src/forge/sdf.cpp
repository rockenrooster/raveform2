#include "forge/sdf.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <queue>
#include <set>
#include <unordered_map>

namespace rv::sdf {

namespace {

V3 gradient(const Field& f, V3 p, float e) {
    return norm(V3{f({p.x + e, p.y, p.z}).d - f({p.x - e, p.y, p.z}).d, f({p.x, p.y + e, p.z}).d - f({p.x, p.y - e, p.z}).d,
                   f({p.x, p.y, p.z + e}).d - f({p.x, p.y, p.z - e}).d});
}

struct Quadric {
    double a[10] = {};
    void plane(double x, double y, double z, double d, double w) {
        a[0] += w * x * x, a[1] += w * x * y, a[2] += w * x * z, a[3] += w * x * d, a[4] += w * y * y, a[5] += w * y * z, a[6] += w * y * d,
            a[7] += w * z * z, a[8] += w * z * d, a[9] += w * d * d;
    }
    void add(const Quadric& q) {
        for (int i = 0; i < 10; ++i) a[i] += q.a[i];
    }
    double at(V3 p) const {
        const double x = p.x, y = p.y, z = p.z;
        return a[0] * x * x + 2 * a[1] * x * y + 2 * a[2] * x * z + 2 * a[3] * x + a[4] * y * y + 2 * a[5] * y * z + 2 * a[6] * y + a[7] * z * z +
               2 * a[8] * z + a[9];
    }
    bool best(V3& p) const {
        const double d = a[0] * (a[4] * a[7] - a[5] * a[5]) - a[1] * (a[1] * a[7] - a[5] * a[2]) + a[2] * (a[1] * a[5] - a[4] * a[2]);
        if (std::fabs(d) < 1e-9) return false;
        const double bx = -a[3], by = -a[6], bz = -a[8];
        p.x = float((bx * (a[4] * a[7] - a[5] * a[5]) - a[1] * (by * a[7] - a[5] * bz) + a[2] * (by * a[5] - a[4] * bz)) / d);
        p.y = float((a[0] * (by * a[7] - bz * a[5]) - bx * (a[1] * a[7] - a[5] * a[2]) + a[2] * (a[1] * bz - by * a[2])) / d);
        p.z = float((a[0] * (a[4] * bz - a[5] * by) - a[1] * (a[1] * bz - by * a[2]) + bx * (a[1] * a[5] - a[4] * a[2])) / d);
        return true;
    }
};

struct Tri {
    int v[3];
};

void collapse(std::vector<V3>& pos, std::vector<Tri>& tris, int target, float size) {
    const int n = int(pos.size());
    std::vector<Quadric> q(size_t(n), Quadric{});
    std::vector<std::vector<int>> of(static_cast<size_t>(n));
    std::vector<char> dead(tris.size(), 0);
    auto face = [&](const Tri& t, V3& nn) {
        const V3 c = cross(pos[size_t(t.v[1])] - pos[size_t(t.v[0])], pos[size_t(t.v[2])] - pos[size_t(t.v[0])]);
        const float l = len(c);
        nn = l > 1e-12f ? c * (1 / l) : V3{0, 0, 0};
        return l * 0.5f;
    };
    for (size_t i = 0; i < tris.size(); ++i) {
        V3 nn;
        const float area = face(tris[i], nn);
        const float d = -dot(nn, pos[size_t(tris[i].v[0])]);
        for (int k : tris[i].v) {
            q[size_t(k)].plane(nn.x, nn.y, nn.z, d, area + 1e-7);
            of[size_t(k)].push_back(int(i));
        }
    }
    struct Edge {
        double cost;
        int a, b, stamp;
        V3 p;
        bool operator<(const Edge& o) const { return cost > o.cost; }
    };
    std::vector<int> stamp(size_t(n), 0);
    std::vector<int> into(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) into[size_t(i)] = i;
    std::priority_queue<Edge> heap;
    auto push = [&](int a, int b) {
        Quadric s = q[size_t(a)];
        s.add(q[size_t(b)]);
        const V3 pa = pos[size_t(a)], pb = pos[size_t(b)], mid = (pa + pb) * 0.5f;
        V3 p = mid;
        if (!s.best(p) || len(p - mid) > len(pa - pb) * 1.5f) {
            p = mid;
            if (s.at(pa) < s.at(p)) p = pa;
            if (s.at(pb) < s.at(p)) p = pb;
        }
        const double l = len(pa - pb) / size;
        heap.push({s.at(p) + 1e-9 * l * l, a, b, stamp[size_t(a)] + stamp[size_t(b)], p});
    };
    std::set<std::pair<int, int>> seen;
    for (const Tri& t : tris)
        for (int k = 0; k < 3; ++k) {
            const int a = minv(t.v[k], t.v[(k + 1) % 3]), b = maxv(t.v[k], t.v[(k + 1) % 3]);
            if (seen.insert({a, b}).second) push(a, b);
        }
    int alive = int(tris.size());
    while (alive > target && !heap.empty()) {
        const Edge e = heap.top();
        heap.pop();
        if (into[size_t(e.a)] != e.a || into[size_t(e.b)] != e.b || stamp[size_t(e.a)] + stamp[size_t(e.b)] != e.stamp) continue;
        // No triangle may turn over.
        bool bad = false;
        for (int side = 0; side < 2 && !bad; ++side) {
            const int v = side ? e.b : e.a, o = side ? e.a : e.b;
            for (int ti : of[size_t(v)]) {
                if (dead[size_t(ti)]) continue;
                Tri t = tris[size_t(ti)];
                if (t.v[0] == o || t.v[1] == o || t.v[2] == o) continue;
                V3 n0, n1;
                face(t, n0);
                const V3 keep = pos[size_t(v)];
                pos[size_t(v)] = e.p;
                const float area = face(t, n1);
                pos[size_t(v)] = keep;
                if (area < 1e-9f || dot(n0, n1) < 0.25f) {
                    bad = true;
                    break;
                }
            }
        }
        if (bad) continue;
        pos[size_t(e.a)] = e.p;
        q[size_t(e.a)].add(q[size_t(e.b)]);
        into[size_t(e.b)] = e.a;
        ++stamp[size_t(e.a)];
        for (int ti : of[size_t(e.b)]) {
            if (dead[size_t(ti)]) continue;
            Tri& t = tris[size_t(ti)];
            bool gone = false;
            for (int& k : t.v) {
                if (k == e.a) gone = true;
            }
            if (gone) {
                dead[size_t(ti)] = 1;
                --alive;
                continue;
            }
            for (int& k : t.v)
                if (k == e.b) k = e.a;
            of[size_t(e.a)].push_back(ti);
        }
        std::set<int> near;
        std::vector<int> keep;
        for (int ti : of[size_t(e.a)]) {
            if (dead[size_t(ti)]) continue;
            keep.push_back(ti);
            for (int k : tris[size_t(ti)].v)
                if (k != e.a) near.insert(k);
        }
        of[size_t(e.a)].swap(keep);
        for (int k : near) push(minv(e.a, k), maxv(e.a, k));
    }
    std::vector<Tri> out;
    for (size_t i = 0; i < tris.size(); ++i)
        if (!dead[i]) out.push_back(tris[i]);
    tris.swap(out);
}

}  // namespace

Mesh sculpt(const Field& f, V3 lo, V3 hi, int res, int triangles, float crease) {
    const V3 ext = hi - lo;
    const float size = maxv(ext.x, maxv(ext.y, ext.z)), h = size / float(res);
    const int nx = int(ext.x / h) + 2, ny = int(ext.y / h) + 2, nz = int(ext.z / h) + 2;
    lo = lo - V3{h * 0.51f, h * 0.53f, h * 0.49f};
    std::vector<float> g(size_t((nx + 1) * (ny + 1) * (nz + 1)));
    auto gi = [&](int x, int y, int z) { return size_t((z * (ny + 1) + y) * (nx + 1) + x); };
    auto at = [&](int x, int y, int z) { return V3{lo.x + float(x) * h, lo.y + float(y) * h, lo.z + float(z) * h}; };
    for (int z = 0; z <= nz; ++z)
        for (int y = 0; y <= ny; ++y)
            for (int x = 0; x <= nx; ++x) g[gi(x, y, z)] = f(at(x, y, z)).d;
    std::vector<int> cell(size_t(nx * ny * nz), -1);
    auto ci = [&](int x, int y, int z) { return size_t((z * ny + y) * nx + x); };
    std::vector<V3> pos;
    static const int kEdge[12][2] = {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}};
    for (int z = 0; z < nz; ++z)
        for (int y = 0; y < ny; ++y)
            for (int x = 0; x < nx; ++x) {
                float v[8];
                V3 c[8];
                int in = 0;
                for (int k = 0; k < 8; ++k) {
                    const int a = x + (k & 1), b = y + (k >> 1 & 1), d = z + (k >> 2 & 1);
                    v[k] = g[gi(a, b, d)];
                    c[k] = at(a, b, d);
                    in += v[k] < 0;
                }
                if (in == 0 || in == 8) continue;
                Quadric q;
                V3 mean{};
                int m = 0;
                for (const auto& e : kEdge) {
                    if ((v[e[0]] < 0) == (v[e[1]] < 0)) continue;
                    V3 a = c[e[0]], b = c[e[1]];
                    float fa = v[e[0]], fb = v[e[1]];
                    for (int it = 0; it < 5; ++it) {
                        const V3 mid = lerp(a, b, clampv(fa / (fa - fb), 0.05f, 0.95f));
                        const float fm = f(mid).d;
                        if ((fm < 0) == (fa < 0)) a = mid, fa = fm;
                        else b = mid, fb = fm;
                    }
                    const V3 p = lerp(a, b, fa / (fa - fb + 1e-20f)), n = gradient(f, p, h * 0.02f);
                    q.plane(n.x, n.y, n.z, -dot(n, p), 1);
                    mean += p;
                    ++m;
                }
                mean = mean * (1.0f / float(m));
                Quadric r = q;
                const double w = 0.06;
                r.a[0] += w, r.a[4] += w, r.a[7] += w, r.a[3] -= w * double(mean.x), r.a[6] -= w * double(mean.y), r.a[8] -= w * double(mean.z);
                V3 p = mean;
                r.best(p);
                const V3 c0 = c[0], c1 = c[7];
                p = {clampv(p.x, c0.x, c1.x), clampv(p.y, c0.y, c1.y), clampv(p.z, c0.z, c1.z)};
                cell[ci(x, y, z)] = int(pos.size());
                pos.push_back(p);
            }
    std::vector<Tri> tris;
    auto quad = [&](int a, int b, int c, int d, bool flip) {
        if (a < 0 || b < 0 || c < 0 || d < 0) return;
        if (flip) std::swap(b, d);
        if (len(pos[size_t(a)] - pos[size_t(c)]) < len(pos[size_t(b)] - pos[size_t(d)])) {
            tris.push_back({{a, b, c}});
            tris.push_back({{a, c, d}});
        } else {
            tris.push_back({{a, b, d}});
            tris.push_back({{b, c, d}});
        }
    };
    for (int z = 1; z < nz; ++z)
        for (int y = 1; y < ny; ++y)
            for (int x = 1; x < nx; ++x) {
                const bool s = g[gi(x, y, z)] < 0;
                if (x < nx && s != (g[gi(x + 1, y, z)] < 0))
                    quad(cell[ci(x, y - 1, z - 1)], cell[ci(x, y, z - 1)], cell[ci(x, y, z)], cell[ci(x, y - 1, z)], !s);
                if (y < ny && s != (g[gi(x, y + 1, z)] < 0))
                    quad(cell[ci(x - 1, y, z - 1)], cell[ci(x - 1, y, z)], cell[ci(x, y, z)], cell[ci(x, y, z - 1)], !s);
                if (z < nz && s != (g[gi(x, y, z + 1)] < 0))
                    quad(cell[ci(x - 1, y - 1, z)], cell[ci(x, y - 1, z)], cell[ci(x, y, z)], cell[ci(x - 1, y, z)], !s);
            }
    if (triangles > 0 && int(tris.size()) > triangles) collapse(pos, tris, triangles, size);

    // Corners: normal and surface read from the field a little toward the triangle's middle, so a crease keeps two normals
    // and a seam keeps two surfaces.
    Mesh out;
    std::map<std::array<int, 9>, int> known;
    for (const Tri& t : tris) {
        const V3 p[3] = {pos[size_t(t.v[0])], pos[size_t(t.v[1])], pos[size_t(t.v[2])]};
        const V3 mid = (p[0] + p[1] + p[2]) * (1.0f / 3.0f);
        V3 fn = cross(p[1] - p[0], p[2] - p[0]);
        if (len(fn) < 1e-12f) continue;
        fn = norm(fn);
        const Mat fm = f(lerp(mid, mid - fn * (h * 0.02f), 0.5f)).m;
        u16 id[3];
        for (int k = 0; k < 3; ++k) {
            V3 n = gradient(f, p[k], h * 0.12f);
            if (dot(n, fn) < crease) n = gradient(f, lerp(p[k], mid, 0.30f), h * 0.05f);
            if (dot(n, fn) < 0.35f) n = fn;
            auto q = [](float x) { return i8(clampv(int(std::lround(x * 127.0f)), -127, 127)); };
            auto u = [](float x) { return u8(std::lround(sat(x) * 255.0f)); };
            MeshVertex v{};
            v.p[0] = p[k].x, v.p[1] = p[k].y, v.p[2] = p[k].z;
            v.n[0] = q(n.x), v.n[1] = q(n.y), v.n[2] = q(n.z);
            v.mat[0] = u(fm.metal), v.mat[1] = u(fm.rough), v.mat[2] = u(fm.glow), v.mat[3] = u(fm.tint);
            const std::array<int, 9> key{t.v[k], v.n[0] / 6, v.n[1] / 6, v.n[2] / 6, v.mat[0], v.mat[1], v.mat[2], v.mat[3], 0};
            auto it = known.find(key);
            if (it == known.end()) {
                it = known.emplace(key, int(out.v.size())).first;
                out.v.push_back(v);
                out.radius = maxv(out.radius, len(p[k]));
            }
            id[k] = u16(it->second);
        }
        if (id[0] != id[1] && id[1] != id[2] && id[0] != id[2]) out.i.insert(out.i.end(), id, id + 3);
    }
    if (out.v.size() > 65000) RV_ERR("sculpt: %zu vertices in one model", out.v.size());
    return out;
}

}  // namespace rv::sdf
