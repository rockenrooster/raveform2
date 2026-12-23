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
layout(set = 0, binding = 4) uniform sampler2D uRipple;
layout(location = 0) out vec2 vQ;
layout(location = 1) flat out vec4 vCol;
layout(location = 2) flat out vec4 vMisc;
layout(location = 3) out vec3 vPos;
layout(location = 4) out float vB;
layout(push_constant) uniform PC { float uMirror; };
void main() {
    Sprite S = spr[gl_InstanceIndex];
    vec2 q = corner(gl_VertexIndex) * 2.0 - 1.0;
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
        p.y += textureLod(uRipple, domainUv(p.xz), 0.0).r + border(p.xz, 0.55) * 0.75;  // it rides the record's waves (disc.vert)
        w = bend(p);
        // A wide one is a flat sheet on a round record, which would cover its middle: nearer to the eye along the line of sight, so that
        // it stays where it is on the screen.
        w += normalize(uEye.xyz - w) * min(S.pos.w * S.pos.w * 0.012, 3.0);
    } else {
        vPos = p;
        w = bend(p);
        vec3 f = normalize(uEye.xyz - w), r = normalize(cross(vec3(0.0, 1.0, 0.0), f)), u = cross(f, r);
        w += r * o.x + u * o.y + f * S.pos.w * 0.35;
    }
    vB = sideB(vPos.xz);
    gl_Position = project(w);
}
