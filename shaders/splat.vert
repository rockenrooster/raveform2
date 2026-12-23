#version 450
// Writes into the ground's own pictures (light, liquid, its motion, the ripples): soft shapes, added together.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct Splat {
    vec4 at;    // x, z centre; half sizes along and across
    vec4 how;   // cos, sin of its turn; kind; its own number
    vec4 what;  // the value added
};
layout(set = 0, binding = 1, std430) readonly buffer Recs { Splat sp[]; };
layout(location = 0) out vec2 vQ;
layout(location = 1) flat out vec4 vHow;
layout(location = 2) flat out vec4 vWhat;
const vec2 kQ[6] = vec2[6](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1));
void main() {
    Splat S = sp[gl_InstanceIndex];
    vec2 q = kQ[gl_VertexIndex];
    vQ = q;
    vHow = S.how;
    vWhat = S.what;
    vec2 o = q * S.at.zw;
    vec2 p = S.at.xy + vec2(o.x * S.how.x - o.y * S.how.y, o.x * S.how.y + o.y * S.how.x);
    gl_Position = vec4(domainUv(p) * 2.0 - 1.0, 0.0, 1.0);
}
