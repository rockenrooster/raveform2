#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 vPos;
layout(location = 1) in vec3 vWorld;
layout(location = 2) in vec3 vN;
layout(location = 3) in vec4 vMat;
layout(location = 4) in vec4 vColA;
layout(location = 5) in vec4 vColB;
layout(location = 6) in vec4 vMisc;
layout(location = 7) in vec3 vLocal;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uEnv;
layout(set = 0, binding = 3) uniform sampler2D uDye;
layout(set = 0, binding = 4) uniform sampler2D uRad;
layout(set = 0, binding = 5) uniform sampler2D uNoise;
layout(push_constant) uniform PC { float uMirror; };
layout(constant_id = 0) const int kMode = 0;  // 0 solid, 1 solid but cut by the border or by dissolving, 2 the ghost of it
layout(constant_id = 1) const int kLite = 0;  // smaller GPUs: chrome mirrors the probe only
#include "surface.glsl"
void main() {
    float b = sideB(vPos.xz);
    float here = vMisc.x > 1.5 ? 1.0 : (vMisc.x > 0.5 ? b : 1.0 - b);  // how much it exists in the world shown at this pixel
    vec3 V = normalize(uEye.xyz - vWorld);
    vec3 N = normalize(vN);
    float NV = sat(dot(N, V));
    float edge = 0.0;
    if (kMode != 0) {
        float n = textureLod(uNoise, vLocal.xz * 0.35 + vLocal.y * 0.27, 0.0).r;
        float gone = 1.0 - vMisc.y;
        float k = n * 0.75 + 0.2 - gone * 1.05;
        if (kMode == 1) {
            if (here < 0.5 || k < 0.0) discard;
            edge = smoothstep(0.10, 0.0, k) * step(0.001, gone) + exp(-abs(here - 0.5) * 9.0) * 0.5;
        }
    }
    if (kMode == 2) {  // the other side's: a hologram on A, a pencil sketch on B
        float ghost = (1.0 - here) * vMisc.w * vMisc.y;
        if (ghost < 0.01) discard;
        float fr = pow(1.0 - NV, 2.0);
        float scan = 0.55 + 0.45 * sin(vPos.y * 38.0 - uEye.w * 5.0);
        vec3 ca = mix(vColA.rgb, vColB.rgb, vMat.b) * (0.05 + 0.75 * fr * scan + vMat.b * 0.25);
        vec4 A = vec4(ca * ghost, 0.0);
        float ab = (0.05 + 0.65 * smoothstep(0.35, 0.95, fr * (0.7 + 0.5 * scan)) + vMat.b * 0.12) * ghost;
        vec4 B = vec4(mix(uSide[1].acc[3].rgb * 0.35, vColB.rgb, vMat.b) * ab, ab);
        oCol = mix(A, B, b);
        return;
    }
    vec3 c;
    bool foe = vMisc.z < 0.0, head = vMisc.z < -5.0;
    vec3 solid = vec3(0.0);
    if (foe) solid = surfaceFoe(N, V, vColA.rgb, vColB.rgb, vMat, vColA.a, step(0.5, b));
    if (foe && !head) c = solid;
    else if (b < 0.5) c = surfaceA(vPos, N, V, vColA.rgb, vColB.rgb, vMat, vColA.a);
    else c = surfaceB(vPos, N, V, vColA.rgb, vColB.rgb, vMat, vColA.a);
    if (head) c = mix(c, solid, 0.55);  // a headliner is big enough to mirror the show, and keeps its colour
    c = mix(c, mix(foe ? vColB.rgb * 1.8 + 0.5 : vec3(3.2), vColB.rgb * 1.35 + 0.22, b), sat(vColB.a) * mix(1.0, 1.25, b));  // a hit: light in the dark (an enemy's own: white is ours), its own colour on white
    c += edge * mix(vColB.rgb * 4.0 + 0.4, vColB.rgb * 0.8, b);
    float dist = length(uEye.xyz - vWorld);
    float fog = 1.0 - exp(-max(dist - 18.0, 0.0) * mix(uSide[0].haze.w, uSide[1].haze.w, b) * (foe ? 0.5 : 1.0));  // (an enemy stays clear of it)
    c = mix(c, mix(uSide[0].haze.rgb, uSide[1].haze.rgb, b), fog);
    oCol = vec4(c, 1.0);
}
