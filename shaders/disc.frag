#version 450
// The record. Black vinyl and its bow-tie highlights on side A, pearl and a compact disc's rainbow on side B; the light (or
// ink) that flows over it, the sound cut into its grooves, the needle's light under them, the label, the mirror of everything above.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 vFlat;
layout(location = 1) in vec3 vWorld;
layout(location = 2) in vec2 vRadial;
layout(location = 3) in float vWall;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uRefl;
layout(set = 0, binding = 3) uniform sampler2D uDye;
layout(set = 0, binding = 4) uniform sampler2D uRipple;
layout(set = 0, binding = 5) uniform sampler2D uRad;
layout(set = 0, binding = 6) uniform sampler2D uNoise;
layout(set = 0, binding = 7) uniform sampler2D uEnv;
layout(constant_id = 0) const int kLamps = 8;
layout(constant_id = 1) const int kTaps = 5;

vec3 envAt(vec3 d, float lod) { return textureLod(uEnv, octEncode(d), lod).rgb; }

// The label in the middle: ten designs, two colours each, drawn from the record's own numbers.
vec4 label(vec2 p, float r, float th, vec3 ca, vec3 cb, float b) {
    float R = uDisc.y, x = r / R;
    float a = th - uDisc.z * 0.0;
    int st = int(uLabel.x + 0.5);
    float m = 0.0;
    float aa = fwidth(x) * 1.2, at = fwidth(a) * 1.2;
    if (st == 0) m = smoothstep(-aa, aa, sin(x * 40.0) * 0.02 + 0.5 * sin(a * 6.0 + x * 5.0) * step(0.34, x) * step(x, 0.86) * 0.05);
    else if (st == 1) m = smoothstep(-0.1, 0.1, sin(a * 3.0 + sin(x * 14.0) * 1.6));
    else if (st == 2) m = smoothstep(-0.15, 0.15, sin(x * 26.0 + sin(a * 4.0) * 1.2));
    else if (st == 3) m = smoothstep(-0.05, 0.05, sin(a * 12.0) * (step(0.5, x) * 2.0 - 1.0));
    else if (st == 4) m = step(0.5, fract(floor(a / TAU * 24.0) * 0.5 + floor(x * 8.0) * 0.5));
    else if (st == 5) m = smoothstep(-0.1, 0.1, sin(p.x * 3.4 + sin(p.y * 2.2) * 1.4));
    else if (st == 6) m = step(0.5, fract((floor(p.x * 1.4) + floor(p.y * 1.4)) * 0.5));
    else if (st == 7) m = smoothstep(0.02, 0.0, abs(abs(fract(a / TAU * 12.0) - 0.5) * 2.0 - x) - 0.05);
    else if (st == 8) m = smoothstep(-0.08, 0.08, sin(a * 8.0) + x * 1.5 - 1.2);
    else m = smoothstep(0.55 - aa, 0.55 + aa, x);
    float ring = smoothstep(aa, 0.0, abs(x - 0.90) - 0.012) + smoothstep(aa, 0.0, abs(x - 0.30) - 0.010);
    vec3 c = mix(ca, cb, m);
    c = mix(c, cb, sat(ring));
    return vec4(c, 1.0);
}

void main() {
    vec2 p = vFlat.xz;
    float r = max(length(p), 1e-3);
    vec2 rd = p / r;
    vec3 R3 = vec3(rd.x, 0.0, rd.y), T3 = vec3(-rd.y, 0.0, rd.x);
    float th = atan(p.y, p.x);
    vec2 uv = domainUv(p);
    float b = sideB(p);
    float bd = border(p, 0.42);
    vec3 toEye = uEye.xyz - vWorld;
    float dist = length(toEye);
    vec3 V = toEye / dist;

    // The surface: ripples from the wave simulation, grooves cut round it.
    float rn = float(textureSize(uRipple, 0).x);
    vec2 px = vec2(1.0 / rn, 0.0);
    float hx = textureLod(uRipple, uv + px.xy, 0.0).r - textureLod(uRipple, uv - px.xy, 0.0).r;
    float hz = textureLod(uRipple, uv + px.yx, 0.0).r - textureLod(uRipple, uv - px.yx, 0.0).r;
    vec3 N = normalize(vec3(-hx, 2.0 / (uDisc.w * rn), -hz));
    float grooves = smoothstep(uDisc.y + 1.5, uDisc.y + 2.0, r) * smoothstep(uDisc.x - 0.9, uDisc.x - 1.2, r);
    float lane = r * 8.0, fw = fwidth(lane), vis = 1.0 - smoothstep(0.22, 0.75, fw);
    float li = floor(lane), lf = lane - li;
    // Sound: each lane a stretch of the recording, louder and softer along the way.
    float cut = textureLod(uNoise, vec2(th / TAU * (18.0 + 0.35 * r) + li * 0.137, li * 0.0713), 0.0).g;
    float band = textureLod(uNoise, vec2(0.37, r * 0.021), 0.0).a;           // loud and quiet stretches of the whole side
    float gap = smoothstep(0.10, 0.03, abs(fract(r / 6.1 + 0.18) - 0.5) * 1.0 + 0.0) ;  // the smooth bands between tracks
    float cutAmp = grooves * (1.0 - gap * 0.85) * (0.45 + 0.75 * band);
    float slope = cos(lf * TAU) * vis * cutAmp;
    vec3 Ng = normalize(N + R3 * slope * 0.16 + T3 * (cut - 0.5) * vis * cutAmp * 0.10);
    float NV = sat(dot(N, V));

    // Highlights: every groove is a tiny mirror ring, so a lamp's highlight smears along the radius into a wedge; the
    // same grooves split it into colours when they are fine enough.
    vec3 wedge = vec3(0.0), rain = vec3(0.0);
    for (int i = 0; i < kLamps; ++i) {
        vec3 l = uLamp[2 * i].xyz - vFlat;
        float d2 = dot(l, l);
        l *= inversesqrt(d2);
        vec3 h = normalize(l + V);
        float hn = max(dot(h, Ng), 0.05), ht = dot(h, T3) / hn, hr = dot(h, R3) / hn;
        float att = 1.0 / (1.0 + d2 * uLamp[2 * i].w * uLamp[2 * i].w);
        vec3 c = uLamp[2 * i + 1].rgb * att;
        float hot = exp(-ht * ht * 190.0) + 0.22 * exp(-ht * ht * 22.0);
        wedge += c * hot * exp(-hr * hr * 1.7);
        float s = abs(dot(l + V, R3));
        float wide = exp(-ht * ht * 26.0);
        rain += (rainbow((s - 0.40) / 0.30) + 0.8 * rainbow((s * 0.5 - 0.40) / 0.30) + 0.5 * rainbow((s * 0.333 - 0.40) / 0.30)) * wide *
                (0.25 * lum(c) + 0.30 * c);
    }

    // The mirror: a few taps along the radius, the way grooves smear a reflection, pushed about by the ripples.
    vec2 suv = gl_FragCoord.xy * uScreen.zw * uTier.w;  // the mirror is drawn into the same share of its image
    vec2 off = N.xz * vec2(0.10, -0.10);
    vec3 refl = vec3(0.0);
    if (uTier.y > 0.5) {
        float jit = hash2(gl_FragCoord.xy) - 0.5;
        float wsum = 0.0;
        for (int i = 0; i < kTaps; ++i) {
            float k = (float(i) + 0.5 + jit) / float(kTaps) * 2.0 - 1.0;
            float w = 1.0 - 0.6 * k * k;
            refl += textureLod(uRefl, min(suv + (off + vRadial * k * (0.35 + 0.5 * grooves)) * uTier.w, vec2(uTier.w - 0.002)), 0.0).rgb * w;
            wsum += w;
        }
        refl /= wsum;
    } else {
        refl = envAt(reflect(-V, N), 3.0) * 0.6;
    }

    vec4 rad = textureLod(uRad, uv, 0.0);
    vec4 dye = textureLod(uDye, uv, 0.0);
    float q = max3(dye.rgb);
    vec2 ex = vec2(1.6 / 512.0, 0.0);
    float qx = max3(textureLod(uDye, uv + ex.xy, 0.0).rgb) - max3(textureLod(uDye, uv - ex.xy, 0.0).rgb);
    float qz = max3(textureLod(uDye, uv + ex.yx, 0.0).rgb) - max3(textureLod(uDye, uv - ex.yx, 0.0).rgb);
    float thick = smoothstep(0.03, 0.5, q);
    vec3 Nl = normalize(vec3(-qx * 1.6, 0.55, -qz * 1.6));                 // the liquid's own surface
    // Contours: lines of equal depth, like the rings in agate.
    float iso = q * 7.0 - uEye.w * 0.35;
    float isoW = fwidth(iso) + 0.02;
    float line = smoothstep(isoW * 1.6, 0.0, abs(fract(iso) - 0.5) - 0.03) * smoothstep(0.9, 0.3, isoW) * smoothstep(0.02, 0.12, q);

    // The spectrum, cut into the record: bass by the label, treble at the edge.
    float bandX = sat((r - uDisc.y - 2.0) / (uDisc.x - uDisc.y - 3.2));
    float level = spec(bandX);
    float ringLine = smoothstep(0.5, 0.0, abs(lf - 0.5) / max(0.55, fw * 1.6)) * grooves;
    float play = sq(level) * (0.45 + 1.1 * smoothstep(0.35, 0.75, cut));

    // The needle: a line of light under the record, from the middle to the edge, and what still glows behind it. It comes up through the grooves, as
    // much as is cut into them lets through, and what lies on the record covers it.
    bool own = abs(step(0.5, b) - uSides.x) < 0.5;       // the side the ship is on; the other has a needle of its own
    float nA = own ? uNeedle.x : uLabel.z, nDir = own ? uNeedle.y : -uNeedle.y;
    vec3 low = under(p, r);
    float da = mod((nA - th - (p.x * low.y - p.y * low.x) / max(r * r, 4.0)) * nDir, TAU);
    float through = (0.40 + 0.78 * mix(0.55, cut, vis)) * (0.72 + 0.65 * ringLine * vis) * grooves / (1.0 + 2.0 * q) * step(r, uDisc.x) * uNeedle.z;
    float trail = exp(-da * uNeedle.w) * through;
    float blade = needleGlow(p + low.xy, vec2(cos(nA), sin(nA)), low.z) * through;

    vec3 colA = vec3(0.0), colB = vec3(0.0);
    bool lab = r < uDisc.y;
    float rimLed = smoothstep(uDisc.x - 0.42, uDisc.x - 0.34, r) * smoothstep(uDisc.x - 0.06, uDisc.x - 0.14, r);
    float seg = th / TAU * 128.0;
    float bar = spec(abs(fract(th / TAU * 4.0) - 0.5) * 2.0);

    if (b < 0.999) {
        SideP S = uSide[0];
        float F = mix(S.vinyl.w, 1.0, pow(1.0 - NV, 3.6));
        vec3 base = S.vinyl.rgb;
        vec3 print = vec3(0.0);
        if (lab) {  // printed in neon: it breathes with the bass
            print = label(p, r, th, S.acc[0].rgb, S.acc[1].rgb * 0.10, 0.0).rgb;
            base = print * 0.22;
            print *= (0.10 + 0.30 * uPulse.x + 0.25 * spec(0.05)) * smoothstep(uDisc.y, uDisc.y - 0.12, r);
        }
        vec3 c = print + base * (S.amb.rgb + rad.rgb * 1.4) * exp(-rad.a * 1.2);
        c += refl * F * mix(1.0, 0.8, grooves) * exp(-rad.a * 0.5);
        c += wedge * S.groove.rgb * (grooves * (0.16 + 0.62 * cut * mix(1.0, 1.4, vis)) + (1.0 - grooves) * 0.22) * exp(-rad.a * 1.4);
        c += rain * S.groove.w * grooves * (0.4 + 0.8 * cut);
        c += rad.rgb * (0.05 + 0.10 * cut * grooves);
        // Liquid light.
        vec3 g = dye.rgb * (0.30 + 1.25 * q);
        g += dye.rgb / max(q, 1e-3) * line * (0.25 + q) * 0.9;
        g += envAt(reflect(-V, Nl), 1.5) * thick * (0.05 + 0.5 * pow(1.0 - sat(dot(Nl, V)), 3.0));
        c += g * (0.60 / (1.0 + 1.6 * rad.a + 0.35 * max3(g)));  // it is the ground of a fight: calm, and clear round whatever stands on it
        vec3 sc = mix(S.acc[0].rgb, S.acc[1].rgb, bandX);
        c += sc * play * (0.12 + ringLine * vis * 1.3) * 0.42 * grooves * exp(-rad.a * 1.2);
        c += S.acc[1].rgb * (blade * 1.05 + trail * 0.20);
        c += mix(S.acc[0].rgb, S.acc[1].rgb, 0.5 + 0.5 * sin(th * 2.0 + uBeat.z * 0.4)) * rimLed * smoothstep(0.42, 0.30, abs(fract(seg) - 0.5)) * (0.5 + 4.0 * bar + 1.5 * uPulse.x);
        colA = c;
    }
    if (b > 0.001) {
        SideP S = uSide[1];
        float F = mix(S.vinyl.w, 0.85, pow(1.0 - NV, 4.2));
        vec3 base = S.vinyl.rgb;
        if (lab) base = label(p, r, th, S.acc[0].rgb * 0.8, vec3(0.93, 0.90, 0.86), 1.0).rgb;
        float shade = exp(-rad.a * 1.5);
        float sun = sat(dot(Ng, S.sunDir.xyz)) * 0.45;
        vec3 light = S.amb.rgb * (0.72 + 0.28 * shade) * 1.12 + S.sunCol.rgb * sun * shade * 1.25 + rad.rgb * 0.5;
        vec3 c = base * light;
        c *= 1.0 - grooves * vis * 0.30 * smoothstep(0.55, 0.0, abs(lf - 0.5)) * (0.35 + cut) - (cut - 0.4) * cutAmp * 0.12;
        // Pigment in water: it takes away the colours that are not its own.
        float calm = 0.58 / (1.0 + 2.2 * rad.a);
        vec3 take = ((vec3(q) - dye.rgb) * 4.6 + q * 0.42) * calm;
        take /= 1.0 + 1.8 * max3(take);  // (pale, however much is poured)
        c *= exp(-take * (0.7 + thick));
        c = mix(c, c * (dye.rgb / max(q, 1e-3) * 0.55), line * calm);
        c += envAt(reflect(-V, Nl), 1.0) * thick * 0.16;
        c = mix(c, refl, F);
        c += rain * S.groove.w * grooves * (0.35 + 0.8 * cut) * shade;
        c += wedge * S.groove.rgb * 0.12 * grooves * shade;
        vec3 ink = mix(S.acc[0].rgb, S.acc[1].rgb, bandX);
        c = mix(c, ink, sat(play * ringLine * mix(0.5, 1.0, vis) * 0.85));
        c = mix(c, needleInk(), sat(blade * 1.00 + trail * 0.20));
        c = mix(c, S.acc[0].rgb, rimLed * smoothstep(0.42, 0.30, abs(fract(seg) - 0.5)) * sat(0.25 + 1.6 * bar));
        colB = c;
    }
    vec3 c = mix(colA, colB, b);
    if (vWall > 0.5) c = mix(uSide[0].acc[0].rgb * (0.05 + 0.5 * uPulse.x) + 0.01, uSide[1].vinyl.rgb * 0.45, b);

    // The border: a ridge of liquid chrome.
    if (bd > 0.004) {
        vec2 away = normalize(p - uFlip.xy + 1e-4);
        if (uSides.z > 0.5) away = uSplit.xy;
        float s = uSides.z > 0.5 ? splitField(p) : length(p - uFlip.xy) - uFlip.z;
        vec3 Nb = normalize(vec3(away.x * s * 1.9, 0.6, away.y * s * 1.9) + N * 0.3);
        vec3 chrome = envAt(reflect(-V, Nb), 0.5) * 1.15 + 0.03;
        c = mix(c, chrome, smoothstep(0.12, 0.45, bd));
        c += exp(-abs(s) * 7.0) * mix(uSide[0].acc[1].rgb, vec3(1.0), 0.5) * 2.2 * max(uSides.w, uSides.z);
    }
    float fog = 1.0 - exp(-max(dist - 18.0, 0.0) * mix(uSide[0].haze.w, uSide[1].haze.w, b));
    c = mix(c, mix(uSide[0].haze.rgb, uSide[1].haze.rgb, b), fog);
    oCol = vec4(c, 1.0);
}
