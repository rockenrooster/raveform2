// How things that are not the floor take the light. Side A: metal and glowing hearts in the dark. Side B: glazed porcelain,
// coloured glass, an inked outline. Needs uEnv, uDye, uRad.
vec3 envLod(vec3 d, float lod) { return textureLod(uEnv, octEncode(d), lod).rgb; }

// What a mirror direction meets: the sky's probe upward, the real floor under the thing downward.
vec3 mirrorAt(vec3 p, vec3 R, float rough, float b) {
    vec3 c = envLod(R, rough * 5.0);
    if (kLite == 0 && R.y < -0.02) {
        vec2 q = p.xz + R.xz * (abs(p.y) + 0.15) / max(-R.y, 0.12);
        vec2 uv = domainUv(q);
        vec3 d = textureLod(uDye, uv, 0.0).rgb, l = textureLod(uRad, uv, 0.0).rgb;
        float m = max3(d);
        vec3 fa = d * (0.5 + 1.2 * m) + l * 0.5 + uSide[0].vinyl.rgb;
        vec3 fb = uSide[1].vinyl.rgb * (uSide[1].amb.rgb * 0.8 + l * 0.6) * exp(-(vec3(m) - d) * 2.4 - m * 0.3);
        c = mix(c, mix(fa, fb, b), smoothstep(-0.02, -0.35, R.y) * step(length(q), uDisc.x));
    }
    return c;
}

vec3 surfaceA(vec3 p, vec3 N, vec3 V, vec3 shell, vec3 heart, vec4 mat, float glow) {
    SideP S = uSide[0];
    float metal = mat.r, rough = mat.g, NV = sat(dot(N, V));
    vec3 alb = mix(shell, heart, mat.a);
    vec3 F0 = mix(vec3(0.05), alb * 0.85 + 0.10, metal);
    vec3 F = F0 + (1.0 - F0) * pow(1.0 - NV, 5.0) * (1.0 - rough * 0.6);
    vec3 c = mirrorAt(p, reflect(-V, N), rough, 0.0) * F * 1.25;
    vec3 l = textureLod(uRad, domainUv(p.xz + N.xz * 0.7), 0.0).rgb;
    c += alb * (1.0 - metal * 0.85) * (S.amb.rgb * (0.5 + 0.5 * N.y) + l * (0.65 - 0.35 * N.y));
    c += alb * l * metal * 0.35 * sat(0.6 - N.y);
    float rim = pow(1.0 - NV, 2.6);
    c += mix(S.acc[0].rgb, S.acc[1].rgb, sat(N.x * 0.5 + 0.5)) * rim * 0.55;  // the stage behind it
    c += (heart * 0.8 + 0.05) * rim * (0.55 + 0.45 * uPulse.x);               // and its own light round its edge
    c += heart * mat.b * glow * (2.2 + 1.6 * uPulse.x);
    return c;
}

// An enemy. It has to be told at a glance from the floor, the effects and our own shots, so it mirrors nothing (chrome among coloured lights is
// camouflage) and no coloured light reaches it: a solid thing in the one colour nobody else wears, lit from above, with a dark line round it that
// parts it from whatever glows behind.
vec3 surfaceFoe(vec3 N, vec3 V, vec3 body, vec3 heart, vec4 mat, float glow, float b) {
    float NV = sat(dot(N, V)), top = 0.5 + 0.5 * N.y;
    vec3 c = mix(body, heart, sat(mat.a + mat.b));
    c *= mix(0.38 + 0.62 * top * top, 0.84 + 0.36 * top, b);                              // (never so bright that its colour goes white: white is ours)
    c += heart * (mat.b * min(glow, 2.0) * (0.7 + 0.3 * uPulse.x) * mix(0.36, 0.10, b));
    float shine = pow(sat(dot(N, normalize(V + vec3(0.25, 1.0, 0.15)))), 40.0) * (1.0 - 0.6 * mat.g);
    c += mix(heart * 0.4 + 0.15, vec3(0.45), b) * shine;
    return mix(c, mix(vec3(0.004), uSide[1].acc[3].rgb * 0.10, b), smoothstep(mix(0.38, 0.32, b), 0.10, NV) * 0.92);
}

vec3 surfaceB(vec3 p, vec3 N, vec3 V, vec3 shell, vec3 heart, vec4 mat, float glow) {
    SideP S = uSide[1];
    float metal = mat.r, rough = mat.g, NV = sat(dot(N, V));
    vec3 alb = mix(shell, heart, max(mat.a, mat.b * 0.9));
    float nl = dot(N, S.sunDir.xyz);
    float wrap = sat(nl * 0.6 + 0.4);
    vec3 l = textureLod(uRad, domainUv(p.xz + N.xz * 0.7), 0.0).rgb;
    vec3 c = alb * (S.amb.rgb * (0.72 + 0.28 * N.y) + S.sunCol.rgb * wrap * 0.55 + l * 0.5);
    vec3 F0 = mix(vec3(0.05), alb, metal * 0.6);
    vec3 F = F0 + (1.0 - F0) * pow(1.0 - NV, 5.0);
    c = mix(c, mirrorAt(p, reflect(-V, N), rough * 0.7, 1.0), F * (1.0 - rough * 0.5));
    vec3 H = normalize(V + S.sunDir.xyz);
    c += S.sunCol.rgb * pow(sat(dot(N, H)), 120.0) * 0.9 * (1.0 - rough);
    c = mix(c, S.acc[3].rgb * 0.10, smoothstep(0.42, 0.10, NV) * 0.82);  // the inked outline
    c += heart * mat.b * glow * 0.35 * (0.6 + 0.8 * uPulse.x);
    return c;
}
