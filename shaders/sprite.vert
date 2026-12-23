#version 450
// Small flat things: glows, flashes, rings, bullets, marks on the floor. Facing the eye, or lying on the record.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct Sprite {
    vec4 pos;   // xyz, w half size
    vec4 col;   // rgb, w how much it covers on side B
    vec4 misc;  // x kind, y turn, z its own number, w side (0, 1, 2 both)
};
layout(set = 0, binding = 1, std430) readonly buffer Recs { Sprite spr[]; };
layout(location = 0) out vec2 vQ;
layout(location = 1) flat out vec4 vCol;
layout(location = 2) flat out vec4 vMisc;
layout(location = 3) out vec3 vPos;
layout(push_constant) uniform PC { float uMirror; };
const vec2 kQ[6] = vec2[6](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1));
void main() {
    Sprite S = spr[gl_InstanceIndex];
    vec2 q = kQ[gl_VertexIndex];
    vQ = q;
    vCol = S.col;
    vMisc = S.misc;
    vec2 o = rot2(S.misc.y) * q * S.pos.w;
    vec3 p = S.pos.xyz;
    if (uMirror > 0.5) p.y = -p.y;
    vec3 w;
    if (S.misc.x >= 10.0) {       // kinds from 10 lie on the floor
        p += vec3(o.x, 0.0, o.y);
        vPos = p;
        w = bend(p);
    } else {
        vPos = p;
        w = bend(p);
        vec3 f = normalize(uEye.xyz - w), r = normalize(cross(vec3(0.0, 1.0, 0.0), f)), u = cross(f, r);
        w += r * o.x + u * o.y + f * S.pos.w * 0.35;
    }
    gl_Position = project(w);
}
