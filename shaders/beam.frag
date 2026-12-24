#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 vUV;
layout(location = 1) flat in vec4 vCol;
layout(location = 2) flat in vec4 vMisc;
layout(location = 3) in vec3 vPos;
layout(location = 4) in float vB;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uNoise;
void main() {
    float b = vMisc.y > 1.5 ? vB : sideB(vPos.xz);  // what belongs to one side is cut exactly at the border
    float here = vMisc.y > 1.5 ? 1.0 : (vMisc.y > 0.5 ? b : 1.0 - b);
    float y = abs(vUV.y), u = vUV.x;
    float a, core = 0.0;
    if (vMisc.x < 0.5) {         // a cone of light through haze
        a = sq(1.0 - y * y) * mix(1.0, sq(1.0 - u), vMisc.w) * smoothstep(0.0, 0.03, u);
        a *= mix(1.0, smoothstep(1.0, 0.72, u), sat(vMisc.w * 4.0));  // no edge where it meets the record: its pool goes on there
        float n = textureLod(uNoise, vPos.xz * 0.035 + vec2(vPos.y * 0.05 - uEye.w * 0.02, uEye.w * 0.013), 0.0).r;
        a *= mix(1.0, smoothstep(0.25, 0.8, n) * 1.5, vMisc.z);
    } else if (vMisc.x < 1.5) {  // a laser
        core = exp(-y * y * 26.0);
        a = (core * 1.6 + exp(-y * 4.2) * 0.30) * mix(1.0, 1.0 - u, vMisc.w);
        float n = textureLod(uNoise, vec2(u * 5.0 + uEye.w * 0.31, vPos.x * 0.02), 0.0).b;
        a *= 0.8 + 0.4 * n * vMisc.z;
    } else if (vMisc.x < 2.5) {  // it hurts: a white heart in the danger colour, dark-edged on side B
        core = smoothstep(0.42, 0.30, y);
        a = smoothstep(1.0, 0.72, y) + exp(-y * 3.0) * 0.2;
    } else if (vMisc.x > 3.5) {  // a string, brightest where the bolt pulls it
        core = exp(-y * y * 8.0);
        a = core * mix(0.30, 1.0, u * u) * smoothstep(0.0, 0.08, u);
    } else {                     // a bolt: round-ended, hot
        vec2 q = vec2(max(abs(u - 0.5) * 2.0 - 0.72, 0.0) / 0.28, y);
        float d = length(q);
        core = smoothstep(0.62, 0.25, d);
        a = smoothstep(1.0, 0.45, d) * 0.8 + core * 0.6;
    }
    a *= here * vUV.z;
    if (a < 0.003) discard;
    vec3 c = vCol.rgb;
    vec4 A = vec4(mix(c, vec3(max3(c)) * 1.15, core * 0.75) * a, 0.0);
    vec4 B = vec4(mix(c, c * 0.25 + (vMisc.x > 1.5 && vMisc.x < 2.5 ? vec3(0.75) : vec3(0.0)), core * 0.6) * sat(a * vCol.a), sat(a * vCol.a));
    oCol = mix(A, B, b);
}
