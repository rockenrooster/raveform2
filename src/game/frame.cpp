#include "game/frame.h"

namespace rv {

void DrawList::init() {
    mesh.init(), beams.init(), floor.init(), sprites.init(), light.init(), dye.init(), push.init(), ripple.init(), bursts.init(), ui.init();
}
void DrawList::clear() {
    mesh.n = beams.n = floor.n = sprites.n = light.n = dye.n = push.n = ripple.n = bursts.n = ui.n = 0;
}

Tier Tier::of(int level) {
    Tier t;
    t.level = clampv(level, 0, 3);
    switch (t.level) {
        case 0: t.scale = 0.50f, t.msaa = 1, t.reflect = 0, t.flow = 96, t.dye = 256, t.press = 8, t.particles = 8192, t.crowd = 420, t.lamps = 5, t.taps = 1, t.half = false, t.lite = true, t.smooth = false, t.rip = 128, t.rad = 256, t.skyDiv = 3; break;
        case 1: t.scale = 0.66f, t.msaa = 2, t.reflect = 0.40f, t.flow = 128, t.dye = 384, t.press = 10, t.particles = 24576, t.crowd = 900, t.lamps = 8, t.taps = 3, t.half = false, t.lite = true, t.rip = 192, t.rad = 320, t.skyDiv = 2; break;
        case 2: t.scale = 0.85f, t.msaa = 4, t.reflect = 0.5f, t.flow = 192, t.dye = 512, t.press = 14, t.particles = 65536, t.crowd = 1800; break;
        default: t.scale = 1.0f, t.msaa = 4, t.reflect = 0.6f, t.flow = 256, t.dye = 1024, t.press = 24, t.particles = 131072, t.crowd = 3200, t.taps = 7; break;
    }
    return t;
}

V4 quatAxis(V3 axis, float a) {
    const V3 n = norm(axis);
    const float s = std::sin(a * 0.5f);
    return {n.x * s, n.y * s, n.z * s, std::cos(a * 0.5f)};
}
V4 quatYaw(float a) { return {0, -std::sin(a * 0.5f), 0, std::cos(a * 0.5f)}; }
V4 quatMul(V4 a, V4 b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}
V4 quatBetween(V3 f, V3 t) {
    f = norm(f), t = norm(t);
    const float d = dot(f, t);
    if (d < -0.9999f) return quatAxis(std::fabs(f.x) < 0.9f ? cross(f, {1, 0, 0}) : cross(f, {0, 1, 0}), kPi);
    const V3 c = cross(f, t);
    const float w = 1 + d, l = 1 / std::sqrt(dot(c, c) + w * w);
    return {c.x * l, c.y * l, c.z * l, w * l};
}
V3 quatRot(V4 q, V3 v) {
    const V3 u{q.x, q.y, q.z};
    return v + cross(u, cross(u, v) + v * q.w) * 2.0f;
}
M4 viewProj(V3 eye, V3 at, float fovY, float aspect, float shiftY) { return perspective(fovY, aspect, 0.3f, 420.0f, shiftY) * lookAt(eye, at, {0, 1, 0}); }

}  // namespace rv
