#version 450
// The record for smaller GPUs: what changes slowly over it (the lamps in the grooves, the mirrored sky, the spectrum's levels,
// the haze) is worked out here, at some nineteen thousand points, and only what is fine is left to the pixels.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 aPos;   // x radius, y height, z angle
layout(location = 2) in vec4 aMat;   // r: 1 on the outer edge's wall
layout(location = 0) out vec2 vP;
layout(location = 1) out mediump vec4 vWedge;  // rgb the lamps' wedges, w the wall
layout(location = 2) out mediump vec4 vRain;   // rgb the lamps split into colours, w the spectrum's level (bass inside, treble outside)
layout(location = 3) out mediump vec4 vSky;    // rgb the sky in the vinyl, w haze
layout(location = 4) out mediump vec3 vAux;    // x the edge lights' level, y how flat the look is (for the mirror), zw -
layout(location = 5) out vec2 vRadial;
layout(location = 6) out vec2 vPolar;          // radius, angle
layout(location = 7) flat out vec4 vNeedles;   // where the needle points: on our side, on the other
layout(set = 0, binding = 4) uniform sampler2D uRipple;
layout(set = 0, binding = 7) uniform sampler2D uEnv;
layout(constant_id = 0) const int kLamps = 8;
void main() {
    float r = aPos.x, a = aPos.z;
    vec3 R3 = vec3(cos(a), 0.0, sin(a)), T3 = vec3(-R3.z, 0.0, R3.x);
    vec3 p = vec3(R3.x * r, aPos.y, R3.z * r);
    vec2 uv = domainUv(p.xz);
    float n = float(textureSize(uRipple, 0).x);
    vec2 px = vec2(1.0 / n, 0.0);
    float h = textureLod(uRipple, uv, 0.0).r;
    float hx = textureLod(uRipple, uv + px.xy, 0.0).r - textureLod(uRipple, uv - px.xy, 0.0).r;
    float hz = textureLod(uRipple, uv + px.yx, 0.0).r - textureLod(uRipple, uv - px.yx, 0.0).r;
    vec3 N = normalize(vec3(-hx, 2.0 / (uDisc.w * n), -hz));
    float edge = smoothstep(uDisc.x + 0.5, uDisc.x - 2.0, r);
    vP = p.xz;
    vPolar = vec2(r, a);
    vNeedles = vec4(cos(uNeedle.x), sin(uNeedle.x), cos(uLabel.z), sin(uLabel.z));
    p.y += h * edge + border(p.xz, 0.55) * 0.75 * edge;
    vec3 q = bend(p);
    gl_Position = project(q);
    vec4 c2 = project(bend(p + R3 * 0.5));
    vRadial = (c2.xy / max(c2.w, 0.1) - gl_Position.xy / max(gl_Position.w, 0.1));
    vec3 toEye = uEye.xyz - q;
    float dist = length(toEye);
    vec3 V = toEye / dist;
    float NV = sat(dot(N, V));
    vec3 wedge = vec3(0.0), rain = vec3(0.0);
    for (int i = 0; i < kLamps; ++i) {
        vec3 l = uLamp[2 * i].xyz - p;
        float d2 = dot(l, l);
        l *= inversesqrt(d2);
        vec3 hv = normalize(l + V);
        float hn = max(dot(hv, N), 0.05), ht = dot(hv, T3) / hn, hr = dot(hv, R3) / hn;
        vec3 c = uLamp[2 * i + 1].rgb / (1.0 + d2 * uLamp[2 * i].w * uLamp[2 * i].w);
        wedge += c * ((exp(-ht * ht * 150.0) + 0.22 * exp(-ht * ht * 22.0)) * exp(-hr * hr * 1.7));
        float s = abs(dot(l + V, R3));
        rain += (rainbow((s - 0.40) / 0.30) + 0.8 * rainbow((s * 0.5 - 0.40) / 0.30)) * exp(-ht * ht * 26.0) * (0.25 * lum(c) + 0.30 * c);
    }
    float bandX = sat((r - uDisc.y - 2.0) / (uDisc.x - uDisc.y - 3.2)), th = a / TAU;
    vWedge = vec4(min(wedge, vec3(12.0)), aMat.r);
    vRain = vec4(min(rain, vec3(12.0)), spec(bandX));
    float b = sideB(p.xz);
    float haze = 1.0 - exp(-max(dist - 18.0, 0.0) * mix(uSide[0].haze.w, uSide[1].haze.w, b));
    vSky = vec4(min(textureLod(uEnv, octEncode(reflect(-V, N)), 3.0).rgb, vec3(12.0)), haze);
    vAux = vec3(spec(abs(fract(th * 4.0) - 0.5) * 2.0), sq(sq(1.0 - NV)), 0.0);
}
