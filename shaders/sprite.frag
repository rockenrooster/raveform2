#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vQ;
layout(location = 1) flat in vec4 vCol;
layout(location = 2) flat in vec4 vMisc;
layout(location = 3) in vec3 vPos;
layout(location = 4) in float vB;
layout(location = 0) out vec4 oCol;
float slab(vec2 p, vec2 h) { vec2 d = abs(p) - h; return max(d.x, d.y); }
// A quaver, or two under one bar: how far outside its shape.
float quaver(vec2 q, float two) {
    vec2 a = q - vec2(mix(-0.12, -0.46, two), -0.50);
    float d = (length(vec2(a.x * 0.94 + a.y * 0.34, a.y * 0.94 - a.x * 0.34) * vec2(3.0, 4.2)) - 1.0) * 0.25;
    float sx = mix(0.15, -0.19, two);
    d = min(d, slab(q - vec2(sx, 0.10), vec2(0.060, 0.60)));
    vec2 f = q - vec2(sx, 0.70);
    float flag = slab(vec2(f.x - 0.18, f.y + 0.95 * f.x + 0.10), vec2(0.20, 0.13)), bar = slab(vec2(f.x - 0.36, f.y - 0.10 * f.x + 0.10), vec2(0.42, 0.12));
    vec2 g = a - vec2(0.72, 0.07);
    float second = min((length(vec2(g.x * 0.94 + g.y * 0.34, g.y * 0.94 - g.x * 0.34) * vec2(3.0, 4.2)) - 1.0) * 0.25, slab(q - vec2(0.53, 0.17), vec2(0.060, 0.60)));
    return min(d, mix(flag, min(bar, second), two));
}
void main() {
    float b = vMisc.x < 9.5 ? vB : sideB(vPos.xz);  // only what lies on the floor can straddle the border
    float here = vMisc.w > 1.5 ? 1.0 : (vMisc.w > 0.5 ? b : 1.0 - b);
    float r = length(vQ), z = vMisc.z;
    int k = int(vMisc.x + 0.5);
    float a = 0.0, hot = 0.0, dark = 0.0;
    if (k == 0) {                 // a soft glow
        a = sq(sat(1.0 - r)) ;
        hot = sq(a) * z;
    } else if (k == 1) {          // a ring, z its thickness
        a = smoothstep(z, 0.0, abs(r - (1.0 - z)));
        hot = a * 0.4;
    } else if (k == 2) {          // a flare: four long rays
        vec2 q = abs(vQ);
        a = sat(exp(-q.x * 18.0) * sq(1.0 - q.y) + exp(-q.y * 18.0) * sq(1.0 - q.x)) * sat(1.0 - r) + exp(-r * 9.0);
        hot = a;
    } else if (k == 3) {          // a bullet: white heart, coloured ring, dark rim
        float beat = 0.06 * sin(uEye.w * 18.0 + z * 40.0);
        a = smoothstep(0.80, 0.70, r);
        hot = smoothstep(0.46 + beat, 0.34 + beat, r);
        dark = smoothstep(1.0, 0.86, r) * (1.0 - a);
        a += exp(-r * 3.0) * 0.25;
    } else if (k == 4) {          // a diamond (a pickup's spark)
        float d = abs(vQ.x) + abs(vQ.y);
        a = smoothstep(0.62, 0.52, d) + exp(-d * 4.0) * 0.35;
        hot = smoothstep(0.34, 0.20, d);
    } else if (k == 5) {          // a note to gather; z: 1 for two under a bar
        float d = quaver(vQ * 1.12, step(0.5, z));
        a = smoothstep(0.03, -0.03, d) + exp(-max(d, 0.0) * 7.0) * 0.30 * sat(1.0 - r);
        hot = smoothstep(-0.01, -0.09, d) * mix(0.7, 0.25, b);
        dark = smoothstep(0.13, 0.05, d) * (1.0 - smoothstep(0.03, -0.03, d)) * 0.8;
    } else if (k == 10) {         // on the floor: a ring that spreads, z its thickness
        a = smoothstep(z, 0.0, abs(r - (1.0 - z))) + smoothstep(1.0 - z, 0.2, r) * 0.0;
        a += smoothstep(1.0, 0.0, abs(r - (1.0 - z)) * 4.0) * 0.18 * step(r, 1.0);
    } else if (k == 11) {         // a warning: a disc that fills to z
        float edge = smoothstep(0.05, 0.02, abs(r - 0.95));
        float fill = smoothstep(z + 0.01, z - 0.02, r);
        float hatch = smoothstep(0.35, 0.45, abs(fract((vQ.x + vQ.y) * 5.0 - uEye.w * 1.5) - 0.5)) ;
        a = edge + fill * (0.20 + 0.28 * hatch);
        a *= step(r, 1.0);
        hot = edge * 0.5;
    } else if (k == 12) {         // a solid soft disc
        a = smoothstep(1.0, 0.6, r);
    } else if (k == 13) {         // the ship's cells: an arc, z = from + to packed (from in whole 1/64 turns, to in the fraction)
        float f = floor(z) / 64.0, t = fract(z);
        float an = fract(atan(vQ.y, vQ.x) / TAU);
        float in_ = step(f, an) * step(an, t);
        a = smoothstep(0.052, 0.022, abs(r - 0.86)) * in_;
        hot = a * 0.35;
    }
    a *= here;
    dark *= here;
    if (a + dark < 0.003) discard;
    vec3 c = vCol.rgb;
    vec4 A = vec4(mix(c, vec3(max3(c)) * 1.2, sat(hot)) * a, sat(dark * 0.75 + (k == 3 ? sat(a) : 0.0)));
    float ab = sat(a * vCol.a);
    vec4 B = vec4(mix(c, vec3(1.0), sat(hot) * 0.85) * ab, sat(ab + dark * 0.55 * vCol.a));
    oCol = mix(A, B, b);
}
