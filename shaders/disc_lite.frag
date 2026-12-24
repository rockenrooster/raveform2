#version 450
// The record for smaller GPUs: four or five texture reads a pixel. The same picture, less exactly: see disc.frag for what
// everything is.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vP;
layout(location = 1) in mediump vec4 vWedge;
layout(location = 2) in mediump vec4 vRain;
layout(location = 3) in mediump vec4 vSky;
layout(location = 4) in mediump vec3 vAux;
layout(location = 5) in vec2 vRadial;
layout(location = 6) in vec2 vPolar;
layout(location = 7) flat in vec4 vNeedles;
layout(location = 0) out mediump vec4 oCol;
layout(set = 0, binding = 2) uniform mediump sampler2D uRefl;
layout(set = 0, binding = 3) uniform mediump sampler2D uDye;
layout(set = 0, binding = 5) uniform mediump sampler2D uRad;
layout(set = 0, binding = 6) uniform mediump sampler2D uNoise;
layout(set = 0, binding = 8) uniform mediump sampler2D uLabels;
layout(set = 0, binding = 7) uniform mediump sampler2D uEnv;
layout(constant_id = 1) const int kMirror = 0;
layout(constant_id = 2) const int kGloss = 0;  // the liquid and the border mirror the sky (three more reads where they are)

mediump vec3 envAt(vec3 d, float lod) { return min(textureLod(uEnv, octEncode(d), lod).rgb, vec3(12.0)); }

void main() {
    float r = vPolar.x, th = vPolar.y;
    vec2 uv = domainUv(vP);
    mediump float b, bd = 0.0;
    float s = 0.0;  // metres to the border
    if (kWorld < 2) {
        b = float(kWorld);
    } else if (uSides.z > 0.0) {
        s = splitField(vP);
        b = mix(uSides.x, 1.0 - uSides.x, smoothstep(-0.05, 0.05, s));
        bd = exp(-abs(s) * 2.4);
    } else {
        s = uFlip.z - length(vP - uFlip.xy);
        b = mix(uSides.y, uSides.x, smoothstep(-uFlip.w, uFlip.w, s));
        bd = exp(-abs(s) * 2.4) * uSides.w;
    }
    mediump vec4 dye = textureLod(uDye, uv, 0.0), rad = textureLod(uRad, uv, 0.0);
    mediump float q = max3(dye.rgb);
    bool lab = r < uDisc.y;

    // The grooves and what is cut into them.
    mediump float grooves = smoothstep(uDisc.y + 1.5, uDisc.y + 2.0, r) * smoothstep(uDisc.x - 0.9, uDisc.x - 1.2, r);
    float lane = r * 8.0, li = floor(lane);
    mediump float lf = lane - li, fw = fwidth(lane), vis = 1.0 - smoothstep(0.22, 0.75, fw);
    mediump float cut = textureLod(uNoise, vec2(th / TAU * (18.0 + 0.35 * r) + li * 0.137, li * 0.0713), 0.0).g;
    mediump float ringLine = smoothstep(0.5, 0.0, abs(lf - 0.5) / max(0.55, fw * 1.6)) * grooves;
    mediump float level = vRain.a, play = level * level * (0.45 + 1.1 * smoothstep(0.35, 0.75, cut));
    mediump float bandX = clamp((r - uDisc.y - 2.0) / (uDisc.x - uDisc.y - 3.2), 0.0, 1.0);

    // Lines of equal depth in the liquid.
    float iso = q * 7.0 - uEye.w * 0.35;
    mediump float isoW = fwidth(q * 7.0) + 0.02;
    mediump float line = smoothstep(isoW * 1.6, 0.0, abs(fract(iso) - 0.5) - 0.03) * smoothstep(0.9, 0.3, isoW) * smoothstep(0.02, 0.12, q);

    // The liquid's own surface, and the sky in it.
    vec3 V = vec3(0.0);
    mediump vec3 gloss = vec3(0.0);
    mediump float thick = smoothstep(0.03, 0.5, q), rim = 0.0;
    if (kGloss == 1) V = normalize(uEye.xyz - vec3(vP.x, 0.0, vP.y));
    if (kGloss == 1 && q > 0.03) {
        const vec2 e = vec2(2.4 / 512.0, 0.0);
        vec3 Nl = normalize(vec3((q - max3(textureLod(uDye, uv + e.xy, 0.0).rgb)) * 2.1, 0.55, (q - max3(textureLod(uDye, uv + e.yx, 0.0).rgb)) * 2.1));
        gloss = envAt(reflect(-V, Nl), 1.25) * thick;
        rim = 1.0 - sat(dot(Nl, V));
        rim *= rim * rim;
    }

    // The needle's light, under the record.
    bool own = abs(step(0.5, b) - uSides.x) < 0.5;
    float nA = own ? uNeedle.x : uLabel.z, nDir = own ? uNeedle.y : -uNeedle.y;
    vec3 low = under(vP, r);
    float da = mod((nA - th - (vP.x * low.y - vP.y * low.x) / max(r * r, 4.0)) * nDir, TAU);
    mediump float through = (0.40 + 0.78 * mix(0.55, cut, vis)) * (0.72 + 0.65 * ringLine * vis) * grooves / (1.0 + 2.0 * q) * uNeedle.z;
    mediump float trail = exp(-da * uNeedle.w) * through;
    mediump float blade = needleGlow(vP + low.xy, own ? vNeedles.xy : vNeedles.zw, low.z) * through;

    // The edge's lights.
    mediump float led = 0.0;
    if (r > uDisc.x - 0.5) led = smoothstep(uDisc.x - 0.42, uDisc.x - 0.34, r) * smoothstep(uDisc.x - 0.06, uDisc.x - 0.14, r) * smoothstep(0.42, 0.30, abs(fract(th / TAU * 128.0) - 0.5));
    mediump float mark = 0.0;
    if (lab) mark = textureLod(uLabels, (vec2(mod(uLabel.x, 5.0), floor(uLabel.x / 5.0)) + vP / uDisc.y * 0.5 + 0.5) * vec2(0.2, 0.5), 0.0).r;
    mediump float shade = 1.0 / (1.0 + rad.a * (1.2 + 0.7 * rad.a));
    mediump vec3 refl = vSky.rgb;
    if (kMirror == 1) refl = textureLod(uRefl, min(gl_FragCoord.xy * uScreen.zw * uTier.w + vRadial * (hash2(gl_FragCoord.xy) - 0.5) * 0.4 * uTier.w, vec2(uTier.w - 0.002)), 0.0).rgb;

    mediump vec3 c = vec3(0.0), a = vec3(0.0);
    if (kWorld == 0 || (kWorld == 2 && b < 0.99)) {
        #define S uSide[0]
        mediump vec3 base = S.vinyl.rgb;
        if (lab) {
            mediump vec3 ink = mix(S.acc[0].rgb, S.acc[1].rgb * 0.10, mark);
            a = ink * ((0.10 + 0.42 * uPulse.x) * smoothstep(uDisc.y, uDisc.y - 0.12, r));
            base = ink * 0.22;
        }
        a += base * (S.amb.rgb + rad.rgb * 1.4) * shade;
        a += refl * mix(S.vinyl.w, 1.0, vAux.y) * (0.6 + 0.4 * shade);
        a += vWedge.rgb * S.groove.rgb * ((grooves * (0.12 + 0.80 * cut) + (1.0 - grooves) * 0.20) * shade);
        a += vRain.rgb * (S.groove.w * grooves * (0.4 + 0.8 * cut));
        a += rad.rgb * (0.05 + 0.10 * cut * grooves);
        mediump vec3 g = dye.rgb * (0.30 + 1.25 * q + line * (0.25 + q) * 0.9 / max(q, 0.01));
        a += g * (0.60 / (1.0 + 1.6 * rad.a + 0.35 * max3(g)));
        if (kGloss == 1) a += gloss * (0.05 + 0.5 * rim);
        a += mix(S.acc[0].rgb, S.acc[1].rgb, bandX) * (play * (0.12 + ringLine * vis * 1.3) * 0.42 * grooves * shade);
        a += S.acc[1].rgb * (blade * 1.05 + trail * 0.20);
        a += mix(S.acc[0].rgb, S.acc[1].rgb, 0.5 + 0.5 * sin(th * 2.0 + uBeat.z * 0.4)) * (led * (0.5 + 4.0 * vAux.x + 1.5 * uPulse.x));
        #undef S
    }
    if (kWorld == 1 || (kWorld == 2 && b > 0.01)) {
        #define S uSide[1]
        mediump vec3 base = S.vinyl.rgb;
        if (lab) base = mix(S.acc[0].rgb * 0.8, vec3(0.93, 0.90, 0.86), mark);
        c = base * (S.amb.rgb * (0.80 + 0.31 * shade) + S.sunCol.rgb * (0.50 * shade) + rad.rgb * 0.5);
        c *= 1.0 - grooves * vis * 0.30 * smoothstep(0.55, 0.0, abs(lf - 0.5)) * (0.35 + cut) - (cut - 0.4) * grooves * 0.10;
        mediump vec3 own2 = dye.rgb / max(q, 0.01);
        mediump float calm = 0.58 / (1.0 + 2.2 * rad.a);
        mediump vec3 take = ((vec3(q) - dye.rgb) * 4.6 + q * 0.42) * calm;
        c *= exp(-take * ((0.7 + thick) / (1.0 + 1.8 * max3(take))));
        c = mix(c, c * own2 * 0.55, line * calm);
        c += kGloss == 1 ? gloss * 0.16 : refl * (thick * 0.10);
        c = mix(c, refl, mix(S.vinyl.w, 0.85, vAux.y));
        c += vRain.rgb * (S.groove.w * grooves * (0.35 + 0.8 * cut) * shade) + vWedge.rgb * S.groove.rgb * (0.12 * grooves * shade);
        c = mix(c, mix(S.acc[0].rgb, S.acc[1].rgb, bandX), sat(play * ringLine * mix(0.5, 1.0, vis) * 0.85));
        c = mix(c, needleInk(), sat(blade * 1.00 + trail * 0.20));
        c = mix(c, S.acc[0].rgb, led * sat(0.25 + 1.6 * vAux.x));
        #undef S
    }
    c = mix(a, c, b);
    if (vWedge.a > 0.5) c = mix(uSide[0].acc[0].rgb * (0.05 + 0.5 * uPulse.x) + 0.01, uSide[1].vinyl.rgb * 0.45, b);
    if (kWorld == 2 && bd > 0.02) {  // the border: a bright ridge
        mediump vec3 chrome = refl * 1.15 + 0.10;
        if (kGloss == 1) {
            vec2 away = uSides.z > 0.0 ? uSplit.xy : -normalize(vP - uFlip.xy + 1e-4);
            chrome = envAt(reflect(-V, normalize(vec3(away.x * s * 1.9, 0.6, away.y * s * 1.9))), 0.5) * 1.15 + 0.03;
        }
        c = mix(c, chrome, smoothstep(0.12, 0.45, bd));
        c += mix(uSide[0].acc[1].rgb, vec3(1.0), 0.5) * (2.2 * bd * bd * bd);
    }
    oCol = vec4(mix(c, mix(uSide[0].haze.rgb, uSide[1].haze.rgb, b), vSky.a), 1.0);
}
