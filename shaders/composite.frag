#version 450
// The lens and the grade: shock waves that bend the picture, colours that split when it hits, bloom, a tone curve that keeps
// neon its colour, vignette, grain.
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uScene;
layout(set = 0, binding = 3) uniform sampler2D uBloom;
layout(push_constant) uniform PC {
    vec4 uRot;
    float uZ;
    float uBloomK;
    float uSplit;     // colour split, share of the width
    float uVignette;
    vec4 uTone;       // exposure, saturation, contrast, fade (to black 0..1; negative to white)
    vec4 uTint;       // rgb tint, w time
    vec4 uShock[3];   // centre uv, radius (heights), strength
};
vec2 shock(vec2 uv, vec4 s, float asp) {
    if (s.w == 0.0) return vec2(0.0);
    vec2 d = (uv - s.xy) * vec2(asp, 1.0);
    float r = length(d), x = (r - s.z) / (0.035 + 0.16 * s.z);
    return d / max(r, 1e-3) * (s.w * x * exp(-x * x * 2.0)) / vec2(asp, 1.0);
}
vec3 tone(vec3 c) {
    const float start = 0.72, d = 1.0 - start;
    float x = min(c.r, min(c.g, c.b));
    c -= x < 0.08 ? x - 6.25 * x * x : 0.04;
    float peak = max(c.r, max(c.g, c.b));
    if (peak < start) return c;
    float np = 1.0 - d * d / (peak + d - start);
    c *= np / peak;
    float g = 1.0 - 1.0 / (0.16 * (peak - np) + 1.0);
    return mix(c, vec3(np), g);
}
vec3 encode(vec3 x) {
    x = clamp(x, 0.0, 1.0);
    return mix(12.92 * x, 1.055 * pow(x, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, x));
}
void main() {
    vec2 uv = vUV;
    vec2 sz = vec2(textureSize(uScene, 0));
    float asp = sz.x / sz.y;
    uv -= shock(uv, uShock[0], asp) + shock(uv, uShock[1], asp) + shock(uv, uShock[2], asp);
    vec2 q = vUV - 0.5;
    vec3 c;
    if (uSplit > 0.0) {
        vec2 o = q * uSplit * (0.4 + 2.4 * dot(q, q));
        c = vec3(textureLod(uScene, uv + o, 0.0).r, textureLod(uScene, uv, 0.0).g, textureLod(uScene, uv - o, 0.0).b);
    } else {
        c = textureLod(uScene, uv, 0.0).rgb;
    }
    c += textureLod(uBloom, uv, 0.0).rgb * uBloomK;
    c *= uTone.x * uTint.rgb;
    float r2 = dot(q * vec2(1.0, 1.15), q * vec2(1.0, 1.15));
    c *= 1.0 - uVignette * smoothstep(0.10, 0.62, r2);
    c = tone(max(c, 0.0));
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = max(vec3(l) + (c - l) * uTone.y, 0.0);
    c = encode(c);
    c = clamp((c - 0.5) * uTone.z + 0.5, 0.0, 1.0);
    c = uTone.w >= 0.0 ? c * (1.0 - uTone.w) : mix(c, vec3(0.94, 0.93, 0.91), -uTone.w);
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy + 5.588238 * mod(uTint.w * 60.0, 64.0), vec2(0.06711056, 0.00583715))));
    oCol = vec4(c + (n - 0.5) * (2.2 / 255.0), 1.0);
}
