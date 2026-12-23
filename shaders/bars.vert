#version 450
// The spectrum standing round the record's edge: a ring of columns, one box each. Their heights come with the records (worked
// out on the CPU: a phone's tile renderer runs this twice, and both runs have to agree to the last bit).
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct Bar { vec4 a; vec4 b; };  // cos, sin of its place, height, half width; level, hue
layout(set = 0, binding = 1, std430) readonly buffer Recs { Bar bar[]; };
layout(location = 0) out vec3 vPos;
layout(location = 1) out vec3 vLook;  // x height share, y level, z hue
layout(location = 2) out vec3 vWorld;
layout(push_constant) uniform PC { float uMirror; float uCount; float uRadius; float uTall; };
void main() {
    Bar B = bar[gl_InstanceIndex];
    int face = gl_VertexIndex / 6;
    vec2 c = corner(gl_VertexIndex);
    // The front, the top, the right flank.
    vec3 q = face == 0 ? vec3(c.x * 2.0 - 1.0, c.y, 1.0) : (face == 1 ? vec3(c.x * 2.0 - 1.0, 1.0, 1.0 - 2.0 * c.y) : vec3(1.0, c.y, 1.0 - 2.0 * c.x));
    vec3 rd = vec3(B.a.x, 0.0, B.a.y), td = vec3(-rd.z, 0.0, rd.x);
    vec3 p = rd * (uRadius - q.z * 0.16) + td * q.x * B.a.w;
    p.y = -0.35 + q.y * (B.a.z + 0.35);
    if (uMirror > 0.5) p.y = -p.y;
    vPos = p;
    vLook = vec3(q.y, B.b.x, B.b.y);
    vec3 w = bend(p);
    vWorld = w;
    gl_Position = project(w);
}
