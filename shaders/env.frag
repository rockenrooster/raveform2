#version 450
// The light probe: an octahedral picture of the world round the ship, drawn small every frame; its mips are the rougher
// mirrors. Chrome shows the real sky, the real lamps and the colour of the floor.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uNoise;
layout(set = 0, binding = 3) uniform sampler2D uDye;
layout(set = 0, binding = 4) uniform sampler2D uRad;
#include "sky.glsl"
layout(push_constant) uniform PC { vec4 uRot; float uZ; float uB; };
void main() {
    vec3 d = octDecode(vUV);
    vec3 up = skyColour(vec3(d.x, max(d.y, 0.0), d.z), uB, uEye.w);
    // Below: the floor a few metres off, its light and its ink.
    float h = max(-d.y, 0.04);
    vec2 p = uFocus.xz + d.xz / h * 1.6;
    vec2 uv = domainUv(p);
    vec3 rad = textureLod(uRad, uv, 0.0).rgb, dye = textureLod(uDye, uv, 0.0).rgb;
    vec3 downA = uSide[0].vinyl.rgb * uSide[0].amb.rgb + rad * 0.35 + dye * 0.9;
    float q = max3(dye);
    vec3 downB = uSide[1].vinyl.rgb * (uSide[1].amb.rgb + rad) * exp(-(vec3(q) - dye) * 2.0 - q * 0.2);
    vec3 down = mix(downA, downB, uB);
    vec3 c = mix(up, down, smoothstep(0.02, -0.12, d.y));
    // The lamps, as softboxes.
    for (int i = 0; i < 8; ++i) {
        vec3 l = normalize(uLamp[2 * i].xyz - vec3(uFocus.x, 1.0, uFocus.z));
        float a = sat(dot(l, d));
        c += uLamp[2 * i + 1].rgb * (pow(a, 260.0) * 14.0 + pow(a, 24.0) * 0.5) * mix(1.0, 0.45, uB);
    }
    // Two strips overhead: they draw the long clean highlights chrome is known by.
    float s1 = smoothstep(0.10, 0.02, abs(d.x + 0.25 * d.y)) * smoothstep(0.25, 0.55, d.y);
    float s2 = smoothstep(0.05, 0.01, abs(d.z - 0.55)) * smoothstep(0.2, 0.4, d.y);
    c += (s1 * uSide[0].acc[0].rgb * 2.2 + s2 * uSide[0].acc[1].rgb * 1.8) * (1.0 - uB) + (s1 * 1.6 + s2) * uB * vec3(1.0, 0.98, 0.95);
    oCol = vec4(min(c, vec3(24.0)), 1.0);
}
