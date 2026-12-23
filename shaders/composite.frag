#version 450
precision highp float;
precision highp int;
// The lens and the grade: shock waves that bend the picture, colours that split when it hits, bloom, a tone curve that keeps
// neon its colour, vignette, grain.
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform mediump sampler2D uScene;
layout(set = 0, binding = 3) uniform mediump sampler2D uBloom;
layout(push_constant) uniform PC {
    vec4 uRot;
    float uZ;
    float uBloomK;
    float uSplit;     // colour split, share of the width
    float uVignette;
    vec4 uTone;       // exposure, saturation, contrast, fade (to black 0..1; negative to white)
    vec4 uTint;       // rgb tint, w time
    vec4 uShock[3];   // centre uv, radius (heights), strength
    vec4 uK;          // the share of the scene that is drawn, of the bloom
};
vec3 scene(vec2 uv) { return textureLod(uScene, min(clamp(uv, 0.0, 1.0) * uK.xy, uK.xy - 0.5 / vec2(textureSize(uScene, 0))), 0.0).rgb; }
layout(constant_id = 1) const int kLite = 0;
vec2 shock(vec2 uv, vec4 s, float asp) {
    if (s.w == 0.0) return vec2(0.0);
    vec2 d = (uv - s.xy) * vec2(asp, 1.0);
    float r = length(d), x = (r - s.z) / (0.035 + 0.16 * s.z);
    return d / max(r, 1e-3) * (s.w * x * exp(-x * x * 2.0)) / vec2(asp, 1.0);
}
mediump vec3 tone(mediump vec3 c) {
    const mediump float start = 0.72, d = 1.0 - start;
    mediump float x = min(c.r, min(c.g, c.b));
    c -= x < 0.08 ? x - 6.25 * x * x : 0.04;
    mediump float peak = max(c.r, max(c.g, c.b));
    if (peak < start) return c;
    mediump float np = 1.0 - d * d / (peak + d - start);
    c *= np / peak;
    mediump float g = 1.0 - 1.0 / (0.16 * (peak - np) + 1.0);
    return mix(c, vec3(np), g);
}
mediump vec3 encode(mediump vec3 x) {
    x = clamp(x, 0.0, 1.0);
    return mix(12.92 * x, 1.055 * pow(x, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, x));
}
void main() {
    vec2 uv = vUV;
    vec2 sz = vec2(textureSize(uScene, 0));
    float asp = sz.x / sz.y;
    if (uShock[0].w + uShock[1].w + uShock[2].w > 0.0) uv -= shock(uv, uShock[0], asp) + shock(uv, uShock[1], asp) + shock(uv, uShock[2], asp);
    vec2 q = vUV - 0.5;
    mediump vec3 c;
    float sp = kLite == 1 ? max(uSplit - 0.005, 0.0) : uSplit;  // smaller GPUs: only when it is worth two more reads
    if (sp > 0.0) {
        vec2 o = q * sp * (0.4 + 2.4 * dot(q, q));
        c = vec3(scene(uv + o).r, scene(uv).g, scene(uv - o).b);
    } else {
        c = scene(uv);
    }
    c += textureLod(uBloom, min(clamp(uv, 0.0, 1.0) * uK.zw, uK.zw - 0.5 / vec2(textureSize(uBloom, 0))), 0.0).rgb * uBloomK;
    c *= uTone.x * uTint.rgb;
    float r2 = dot(q * vec2(1.0, 1.15), q * vec2(1.0, 1.15));
    c *= 1.0 - uVignette * smoothstep(0.10, 0.62, r2);
    c = tone(max(c, 0.0));
    mediump float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = max(vec3(l) + (c - l) * uTone.y, 0.0);
    c = encode(c);
    c = clamp((c - 0.5) * uTone.z + 0.5, 0.0, 1.0);
    c = uTone.w >= 0.0 ? c * (1.0 - uTone.w) : mix(c, vec3(0.94, 0.93, 0.91), -uTone.w);
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy + 5.588238 * mod(uTint.w * 60.0, 64.0), vec2(0.06711056, 0.00583715))));
    oCol = vec4(c + (n - 0.5) * (2.2 / 255.0), 1.0);
}
