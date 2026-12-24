#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct Inst {
    vec4 pos;    // xyz, w scale
    vec4 rot;    // quaternion
    vec4 colA;   // shell rgb, w how much its glow shows
    vec4 colB;   // heart rgb, w white flash
    vec4 misc;   // x side (0, 1, 2 both), y presence 0..1 (spawn, dissolve), z squash (below zero: an enemy; ten lower: a headliner), w ghost strength
};
layout(set = 0, binding = 1, std430) readonly buffer Recs { Inst inst[]; };
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNrm;
layout(location = 2) in vec4 aMat;
layout(location = 0) out vec3 vPos;    // flat world
layout(location = 1) out vec3 vWorld;  // bent
layout(location = 2) out vec3 vN;
layout(location = 3) out vec4 vMat;
layout(location = 4) out vec4 vColA;
layout(location = 5) out vec4 vColB;
layout(location = 6) out vec4 vMisc;
layout(location = 7) out vec3 vLocal;
layout(push_constant) uniform PC { float uMirror; };
vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
void main() {
    Inst I = inst[gl_InstanceIndex];
    float sy = abs(I.misc.z);
    if (I.misc.z < -5.0) sy -= 10.0;
    float sx = inversesqrt(max(sy, 0.05));
    vec3 l = aPos * vec3(sx, sy, sx);
    vec3 n = normalize(aNrm.xyz * vec3(1.0 / sx, 1.0 / max(sy, 0.05), 1.0 / sx));
    vec3 p = qrot(I.rot, l) * I.pos.w + I.pos.xyz;
    n = qrot(I.rot, n);
    if (uMirror > 0.5) p.y = -p.y, n.y = -n.y;
    vLocal = aPos;
    vPos = p;
    vN = n;
    vMat = aMat;
    vColA = I.colA;
    vColB = I.colB;
    vMisc = I.misc;
    vec3 w = bend(p);
    vWorld = w;
    gl_Position = project(w);
}
