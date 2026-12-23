// The two skies. Used by the sky pass and by the light probe that chrome mirrors, so what you see in a reflection is there.
// Needs uNoise (tiling: r clouds, g ridges, b white, a slow clouds).

float bodyMask(vec3 d, vec3 s, float r, out float edge) {  // the sky body: a disc of angular radius r
    float c = dot(d, s), a = acos(clamp(c, -1.0, 1.0));
    edge = a / r;
    return smoothstep(r * 1.012, r * 0.988, a);
}

// Searchlights fanned out from points behind the horizon: a light show with no geometry.
vec3 searchlights(float az, float el, float t, vec3 c0, vec3 c1) {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 6; ++i) {
        float fi = float(i);
        float at = (fi - 2.5) * 0.42 + 0.08 * sin(t * 0.13 + fi);
        float swing = sin(uBeat.z * PI * 0.125 + fi * 1.9) * 0.55 + (fi - 2.5) * 0.10;
        vec2 q = vec2(az - at, el + 0.10);
        float ang = atan(q.x, max(q.y, 1e-3)) - swing;
        float w = 0.030 + 0.05 * q.y;
        float beam = exp(-sq(ang / w)) * exp(-q.y * 1.7) * smoothstep(0.0, 0.06, q.y);
        float gate = 0.35 + 0.65 * smoothstep(0.55, 1.0, sin(uBeat.z * PI * 0.5 + fi * 2.1) * 0.5 + 0.5);
        sum += mix(c0, c1, fract(fi * 0.5)) * beam * gate;
    }
    return sum;
}

vec3 skyA(vec3 d, vec3 wd, float t) {   // d turns with the backdrop, wd is the plain direction

    SideP S = uSide[0];
    float el = d.y;
    vec3 c = mix(S.skyLow.rgb, S.skyMid.rgb, smoothstep(-0.05, S.skyMid.w, el));
    c = mix(c, S.skyTop.rgb, smoothstep(S.skyMid.w * 0.6, 0.85, el));
    float az = atan(d.x, -d.z);
    vec2 q = vec2(az / TAU, el);  // everything round the horizon in whole turns, so no seam shows
    // Nebula: two warped layers of cloud lit from inside.
    vec4 n0 = textureLod(uNoise, q * vec2(1.0, 1.035) + vec2(t * 0.0021, 0.0), 0.0);
    vec4 n1 = textureLod(uNoise, q * vec2(3.0, 2.415) + (n0.ar - 0.5) * 0.35 + vec2(-t * 0.004, t * 0.0015), 0.0);
    float cloud = smoothstep(0.42, 0.95, n0.r * 0.65 + n1.r * 0.5);
    c += S.acc[0].rgb * cloud * 0.16 * smoothstep(-0.02, 0.25, el) + S.acc[1].rgb * sq(cloud) * n1.g * 0.22;
    // Aurora: curtains whose folds follow the slow clouds and whose rays are the ridges.
    float fold = az * (3.0 / 2.1) + (n0.a - 0.5) * 2.2 + t * 0.012;
    float hem = 0.09 + 0.07 * sin(fold * 2.1) + 0.05 * (n1.a - 0.5);
    float ray = textureLod(uNoise, vec2(fold * (2.1 / 3.0 * 17.0 / TAU), 0.11 + t * 0.004), 0.0).g;
    float up = (el - hem) / 0.42;
    float cur = smoothstep(0.0, 0.03, el - hem) * exp(-max(up, 0.0) * 4.2) * (0.35 + 0.9 * sq(ray)) * (0.8 + 0.5 * uPulse.w);
    c += mix(S.acc[1].rgb, S.acc[2].rgb, sat(up * 1.6)) * cur * S.skyLow.w;
    // Stars.
    vec2 g = vec2(az * (214.0 / TAU), el * 60.0), id = floor(g);
    float h = hash2(id);
    float star = smoothstep(0.965, 1.0, h) * exp(-dot(fract(g) - 0.5, fract(g) - 0.5) * 42.0) * (0.6 + 0.4 * sin(t * 2.0 + h * 90.0));
    c += vec3(0.8, 0.9, 1.0) * star * S.skyTop.w * smoothstep(0.02, 0.2, el) * (1.0 - cloud);
    // The sky body: an eclipse, black inside a burning ring, with a record's grooves in the dark of it.
    float e;
    float m = bodyMask(wd, S.sunDir.xyz, S.sunDir.w, e);
    float halo = exp(-max(e - 1.0, 0.0) * 3.2) * (1.0 - m);
    float rim = exp(-abs(e - 1.0) * 26.0);
    c = mix(c, c * 0.12 + S.sunCol.rgb * 0.012 * (0.6 + 0.4 * sin(e * 90.0)), m);
    c += S.sunCol.rgb * (halo * S.sunCol.w * (0.7 + 0.5 * uPulse.x) + rim * 2.4);
    c += searchlights(az, el, t, S.acc[0].rgb, S.acc[1].rgb) * (0.35 + 0.8 * uPulse2.z);
    // Haze on the horizon.
    c = mix(c, S.haze.rgb, exp(-max(el + 0.02, 0.0) * 11.0) * 0.75);
    return c;
}

vec3 skyB(vec3 d, vec3 wd, float t) {

    SideP S = uSide[1];
    float el = d.y;
    vec3 c = mix(S.skyLow.rgb, S.skyMid.rgb, smoothstep(-0.04, S.skyMid.w, el));
    c = mix(c, S.skyTop.rgb, smoothstep(S.skyMid.w * 0.7, 0.8, el));
    float az = atan(d.x, -d.z);
    float e;
    float m = bodyMask(wd, S.sunDir.xyz, S.sunDir.w, e);
    float toward = pow(sat(dot(wd, S.sunDir.xyz) * 0.5 + 0.5), 5.0);
    c += S.sunCol.rgb * toward * S.sunCol.w * 0.25;
    // Marbled cloud: ink dropped into milk, lit on the sun's side.
    vec2 q = vec2(az * (2.0 / TAU) + t * 0.0016, el * 1.25);
    vec4 n0 = textureLod(uNoise, q, 0.0);
    vec2 wq = q * vec2(1.5, 1.7) + (n0.ra - 0.5) * 0.55;
    vec4 n1 = textureLod(uNoise, wq + vec2(t * 0.0021, 0.0), 0.0);
    vec4 n2 = textureLod(uNoise, wq + vec2(t * 0.0021 + 0.013, 0.012), 0.0);
    float cl = smoothstep(0.46, 0.80, n1.r * 0.7 + n0.r * 0.42) * S.skyTop.w * smoothstep(-0.05, 0.10, el);
    float lit = sat(0.55 + (n1.r - n2.r) * 5.0);
    c = mix(c, mix(S.acc[1].rgb * 0.55 + S.skyLow.rgb * 0.35, vec3(1.0, 0.97, 0.93) * 1.05, lit), cl * 0.85);
    // Filaments of pigment.
    float f = abs(n1.g - 0.5 + (n0.a - 0.5) * 0.4);
    c = mix(c, S.acc[0].rgb, exp(-f * 34.0) * S.skyLow.w * smoothstep(0.02, 0.3, el) * (0.4 + 0.6 * uPulse2.y));
    // The sun: a pearl disc with grooves.
    c = mix(c, S.sunCol.rgb * (1.0 + 0.04 * sin(e * 120.0)), m);
    c += S.sunCol.rgb * exp(-max(e - 1.0, 0.0) * 2.4) * (1.0 - m) * S.sunCol.w * (0.7 + 0.3 * uPulse.x);
    c = mix(c, S.haze.rgb, exp(-max(el + 0.02, 0.0) * 9.0) * 0.7);
    return c;
}

vec3 skyColour(vec3 wd, float b, float t) {
    vec3 d = wd;
    d.xz = rot2(uDisc.z) * wd.xz;  // we ride the record: everything round it turns slowly
    if (b <= 0.001) return skyA(d, wd, t);
    if (b >= 0.999) return skyB(d, wd, t);
    return mix(skyA(d, wd, t), skyB(d, wd, t), b);
}
