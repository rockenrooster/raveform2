#version 450
// The spectrum standing round the record's edge: a ring of columns, one box each, made here from the vertex number.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) out vec3 vPos;
layout(location = 1) out vec3 vLook;  // x height share, y level, z hue
layout(location = 2) out vec3 vWorld;
layout(push_constant) uniform PC { float uMirror; float uCount; float uRadius; float uTall; };
const vec3 kBox[18] = vec3[18](vec3(-1, 0, 1), vec3(1, 0, 1), vec3(1, 1, 1), vec3(-1, 0, 1), vec3(1, 1, 1), vec3(-1, 1, 1),
                               vec3(-1, 1, 1), vec3(1, 1, 1), vec3(1, 1, -1), vec3(-1, 1, 1), vec3(1, 1, -1), vec3(-1, 1, -1),
                               vec3(1, 0, 1), vec3(1, 0, -1), vec3(1, 1, -1), vec3(1, 0, 1), vec3(1, 1, -1), vec3(1, 1, 1));
void main() {
    float i = float(gl_InstanceIndex);
    float a = (i + 0.5) / uCount * TAU;
    float x = abs(fract(a / TAU * 3.0) - 0.5) * 2.0;  // the spectrum three times round, mirrored so it closes
    float lv = spec(0.02 + 0.9 * pow(x, 1.25));
    float h = 0.10 + uTall * pow(lv, 1.3);
    vec3 q = kBox[gl_VertexIndex];
    float wid = TAU * uRadius / uCount * 0.31;
    vec3 rd = vec3(cos(a), 0.0, sin(a)), td = vec3(-rd.z, 0.0, rd.x);
    vec3 p = rd * (uRadius - q.z * 0.16) + td * q.x * wid;
    p.y = -0.35 + q.y * (h + 0.35);
    if (uMirror > 0.5) p.y = -p.y;
    vPos = p;
    vLook = vec3(q.y, lv, x);
    vec3 w = bend(p);
    vWorld = w;
    gl_Position = project(w);
}
