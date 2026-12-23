#version 450
// The crowd: one small figure, thousands of times, each dancing in its own way. aMat.r: which part (0 body, 85 left arm,
// 170 right arm, 255 the light in its hand).
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct Dancer { vec4 p; };  // x, z, height scale, seed
layout(set = 0, binding = 14, std430) readonly buffer Recs { Dancer dancer[]; };
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNrm;
layout(location = 2) in vec4 aMat;
layout(location = 0) out vec3 vPos;
layout(location = 1) out vec3 vWorld;
layout(location = 2) out vec3 vN;
layout(location = 3) out vec4 vLook;  // x light in hand, y seed, z height, w -
layout(push_constant) uniform PC { float uMirror; float uExcite; float uWaveArms; float uLow; };
void main() {
    Dancer D = dancer[gl_InstanceIndex];
    float s = D.p.w, h2 = fract(s * 17.31), h3 = fract(s * 71.7), h4 = fract(s * 7.13);
    float t = uBeat.z + (h2 - 0.5) * 0.16;
    float hop = abs(sin(t * PI));
    hop = 1.0 - pow(1.0 - hop, 1.6);
    float amp = mix(0.10, 0.62, uExcite) * (0.45 + 0.75 * h3);
    float jump = hop * amp;
    float sway = sin(t * PI * 0.5 + s * TAU) * 0.10 * (1.0 + uExcite);
    vec3 p = aPos;
    vec3 n = aNrm.xyz;
    float part = aMat.r * 255.0;
    float light = part > 212.0 ? 1.0 : 0.0;
    if (part > 42.0) {  // arms: from hanging to raised, pumping on the beat; the light rides the right hand
        bool right = part > 127.0;
        float up = smoothstep(0.62, 0.95, uExcite * 0.62 + h4 * 0.52 + (right ? 0.16 : -0.06));
        float a = mix(0.35, 2.55 + 0.35 * sin(t * PI * 2.0 + s * 9.0), up) + (1.0 - hop) * 0.35 * up;
        a = mix(a, 2.7 + 0.42 * sin(uBeat.z * PI * 0.5 + D.p.x * 0.12), uWaveArms);  // a break: arms sway together
        vec3 sh = vec3(right ? 0.27 : -0.27, 1.32, 0.0);
        vec3 q = p - sh;
        float dir = right ? 1.0 : -1.0;
        mat2 m = rot2(-a * dir);
        q.xy = m * q.xy;
        n.xy = m * n.xy;
        p = sh + q;
    }
    p.x += sway * p.y * 0.5;
    n.x += sway * 0.2;
    // Knees: the body dips between hops.
    p.y *= 1.0 - (1.0 - hop) * 0.07 * (0.5 + uExcite);
    p *= D.p.z;
    vec2 c = rot2(-uDisc.z) * D.p.xy;
    vec2 f = -normalize(c);  // facing the record
    vec3 fw = vec3(f.x, 0.0, f.y), rt = vec3(-f.y, 0.0, f.x);
    vec3 w = vec3(c.x, uLow, c.y) + rt * p.x + vec3(0.0, p.y + jump * D.p.z, 0.0) + fw * p.z;
    vN = normalize(rt * n.x + vec3(0.0, n.y, 0.0) + fw * n.z);
    if (uMirror > 0.5) w.y = -w.y, vN.y = -vN.y;
    vPos = w;
    vLook = vec4(light, s, aPos.y, h3);
    vec3 q = bend(w);
    vWorld = q;
    gl_Position = project(q);
}
