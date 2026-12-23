#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct P { vec4 a; vec4 b; uint col; float size; float kind; float seed; };
layout(set = 0, binding = 14, std430) readonly buffer Parts { P part[]; };
layout(location = 0) out vec2 vQ;
layout(location = 1) flat out vec4 vCol;   // rgb, w cover (0 light, 1 ink)
layout(location = 2) flat out vec2 vHow;   // x kind, y strength
layout(push_constant) uniform PC { float uMirror; };
const vec2 kQ[6] = vec2[6](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1));
void main() {
    P p = part[gl_VertexIndex / 6];
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    vQ = vec2(0.0);
    vCol = vec4(0.0);
    vHow = vec2(0.0);
    if (p.a.w <= 0.0) return;
    float side = floor(p.kind / 8.0), k = p.kind - 8.0 * side;
    vec3 x = p.a.xyz;
    float b = step(0.5, sideB(x.xz));
    if (side < 1.5 && abs(side - b) > 0.5) return;  // it belongs to the other world
    if (uMirror > 0.5) x.y = -x.y;
    vec3 w = bend(x);
    vec3 e = uEye.xyz - w;
    float dist = length(e);
    vec3 f = e / dist;
    vec3 r = normalize(cross(vec3(0.0, 1.0, 0.0), f)), u = cross(f, r);
    vec2 q = kQ[gl_VertexIndex % 6];
    float life = p.a.w / p.b.w;
    float s = p.size, a = smoothstep(0.0, 0.25, life);
    if (k < 0.5) {               // a streak along its way
        vec3 v = p.b.xyz;
        if (uMirror > 0.5) v.y = -v.y;
        vec3 ax = v - f * dot(v, f);
        float l = length(ax);
        ax = l > 1e-3 ? ax / l : u;
        vec3 sd = cross(f, ax);
        float len_ = s + min(l * 0.022, 0.85);
        w += ax * q.y * len_ + sd * q.x * s;
    } else if (k > 1.5 && k < 2.5) {  // confetti: a paper square turning in the air
        float t = uEye.w * (3.0 + 5.0 * p.seed) + p.seed * 40.0;
        vec3 n1 = normalize(vec3(cos(t), sin(t * 1.3), sin(t))), n2 = normalize(cross(n1, vec3(0.3, 1.0, 0.2)));
        w += (n1 * q.x + n2 * q.y * 0.55) * s;
        a = smoothstep(0.0, 0.1, life) * (0.55 + 0.45 * abs(dot(normalize(cross(n1, n2)), normalize(vec3(0.3, 0.8, 0.4)))));
    } else if (k > 2.5 && k < 3.5 && x.y * (uMirror > 0.5 ? -1.0 : 1.0) < 0.046) {  // a landed drop
        w = bend(x + vec3(q.x, 0.0, q.y) * s * 1.7);
    } else {
        float tw = k < 1.5 ? 0.45 + 0.55 * sin(uEye.w * (4.0 + 7.0 * p.seed) + p.seed * 60.0) : 1.0;
        a *= k < 1.5 ? smoothstep(0.0, 0.3, 1.0 - life) * (0.35 + 0.65 * tw) : 1.0;
        s *= 1.0 + (k > 3.5 ? (1.0 - life) * 1.5 : 0.0);
        w += (r * q.x + u * q.y) * s;
    }
    float px = dist * uScreen.w * 0.75;   // a particle smaller than a pixel dims instead of flickering
    float dim = min(1.0, s / px);
    a *= dim * dim;
    vQ = q;
    vCol = vec4(unpackCol(p.col) * (float((p.col >> 24) & 255u) / 255.0 * 8.0), b);
    vHow = vec2(k, a);
    gl_Position = project(w);
}
