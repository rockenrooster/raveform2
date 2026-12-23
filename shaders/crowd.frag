#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 vPos;
layout(location = 1) in vec3 vWorld;
layout(location = 2) in vec3 vN;
layout(location = 3) in vec4 vLook;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uEnv;
void main() {
    float b = sideB(vPos.xz);
    vec3 N = normalize(vN);
    vec3 V = normalize(uEye.xyz - vWorld);
    float NV = sat(dot(N, V));
    vec3 toMid = normalize(vec3(-vPos.x, 3.0, -vPos.z));
    float face = sat(dot(N, toMid));
    float back = sat(-dot(N, toMid)) ;
    float dist = length(uEye.xyz - vWorld);
    vec3 c;
    float s = vLook.y;
    if (b < 0.5) {
        SideP S = uSide[0];
        // Silhouettes: lit by the record from the front, edged by the lights behind them.
        vec3 stage = mix(S.acc[0].rgb, S.acc[1].rgb, fract(s * 3.7));
        c = S.haze.rgb * 0.25 + stage * face * (0.05 + 0.20 * uPulse2.z + 0.45 * uPulse.x);
        c += mix(S.acc[1].rgb, S.acc[2].rgb, fract(s * 9.1)) * pow(1.0 - NV, 2.0) * (0.20 + 0.65 * uPulse.y) * (0.3 + back);
        vec3 stick = mix(S.acc[1].rgb, mix(S.acc[2].rgb, S.acc[0].rgb, step(0.7, fract(s * 5.3))), step(0.45, fract(s * 13.7)));
        c = mix(c, stick * (2.4 + 2.5 * uPulse.x), vLook.x);
    } else {
        SideP S = uSide[1];
        vec3 cloth = mix(S.vinyl.rgb, mix(S.acc[0].rgb, S.acc[1].rgb, step(0.5, fract(s * 9.7))), step(0.55, fract(s * 3.3)) * 0.75);
        c = cloth * (S.amb.rgb * (0.65 + 0.35 * N.y) + S.sunCol.rgb * sat(dot(N, S.sunDir.xyz) * 0.6 + 0.3) * 0.5);
        c *= 0.55 + 0.45 * smoothstep(0.0, 1.2, vLook.z);
        c = mix(c, S.acc[3].rgb * 0.12, smoothstep(0.35, 0.05, NV) * 0.5);
        c = mix(c, S.acc[2].rgb * 1.1, vLook.x);
    }
    float fog = 1.0 - exp(-max(dist - 24.0, 0.0) * mix(uSide[0].haze.w, uSide[1].haze.w, b) * 1.2);
    c = mix(c, mix(uSide[0].haze.rgb, uSide[1].haze.rgb, b), fog);
    oCol = vec4(c, 1.0);
}
