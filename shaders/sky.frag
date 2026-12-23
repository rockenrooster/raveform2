#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uNoise;
#include "sky.glsl"
layout(push_constant) uniform PC { vec4 uRot; float uZ; float uMirror; };
void main() {
    vec4 q = uInvVP * vec4(vUV * 2.0 - 1.0, 0.0, 1.0);
    vec3 d = normalize(q.xyz / q.w - uEye.xyz);
    if (uMirror > 0.5) d.y = -d.y;
    float el = asin(clamp(d.y, -1.0, 1.0)) + uLabel.y;    // hung lower than the true horizon
    d = vec3(d.xz / max(length(d.xz), 1e-4) * cos(el), sin(el)).xzy;
    vec2 sp = skyPoint(d);
    float b = sideB(sp);
    vec3 c = skyColour(d, b, uEye.w);
    float e = border(sp, 5.0);
    c += e * mix(uSide[0].acc[0].rgb, vec3(1.0), 0.6) * 2.0;
    oCol = vec4(c, 1.0);
}
