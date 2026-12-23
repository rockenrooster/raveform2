#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 vPos;
layout(location = 1) in vec3 vLook;
layout(location = 2) in vec3 vWorld;
layout(location = 0) out vec4 oCol;
void main() {
    float b = sideB(vPos.xz);
    SideP A = uSide[0], B = uSide[1];
    float cell = fract(abs(vPos.y) * 3.2);
    float lit = smoothstep(0.08, 0.16, cell) * smoothstep(1.0, 0.92, cell);
    vec3 ca = mix(A.acc[0].rgb, A.acc[1].rgb, vLook.z) * lit * (0.12 + 3.6 * vLook.y * vLook.x * vLook.x + 0.5 * vLook.y);
    ca += A.acc[2].rgb * smoothstep(0.90, 1.0, vLook.x) * (0.4 + 2.5 * vLook.y);
    vec3 cb = mix(B.vinyl.rgb * 0.85, mix(B.acc[0].rgb, B.acc[1].rgb, vLook.z), lit * sat(0.25 + vLook.y * 1.3));
    cb *= 0.65 + 0.35 * vLook.x;
    vec3 c = mix(ca, cb, step(0.5, b));
    float fog = 1.0 - exp(-max(length(uEye.xyz - vWorld) - 18.0, 0.0) * mix(A.haze.w, B.haze.w, b));
    oCol = vec4(mix(c, mix(A.haze.rgb, B.haze.rgb, b), fog), 1.0);
}
