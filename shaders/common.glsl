// Shared by every shader: the frame's values, the two worlds and the border between them, the curved horizon.
// src/game/frame.h mirrors FrameU field for field.
#ifndef COMMON_GLSL
#define COMMON_GLSL
precision highp float;  // places, times and angles; colours say mediump where a phone gains by it
precision highp int;

const float PI = 3.14159265359;
const float TAU = 6.28318530718;

struct SideP {          // one world's colours, linear light
    vec4 skyTop;        // rgb, w stars (A) / clouds (B)
    vec4 skyMid;        // rgb, w height of the middle band
    vec4 skyLow;        // rgb at the horizon, w aurora / filament strength
    vec4 haze;          // rgb, w density per metre
    vec4 sunDir;        // toward the sky body, w its angular radius
    vec4 sunCol;        // rgb, w halo strength
    vec4 vinyl;         // rgb of the record, w reflectance
    vec4 groove;        // rgb of the light the grooves throw, w rainbow (diffraction) strength
    vec4 acc[4];        // accents: primary, secondary, third, the ship's own
    vec4 body[2];       // metal and porcelain: shell, heart
    vec4 danger;        // rgb of whatever hurts, w its heart's brightness
    vec4 amb;           // rgb from above, w exposure
    vec4 foe[2];        // the enemies' own colour, which nothing else wears, and its partner
};

layout(set = 0, binding = 0, std140) uniform FrameU {
    mat4 uVP;
    mat4 uInvVP;
    vec4 uEye;          // xyz the camera, w seconds (wrapped)
    vec4 uFocus;        // xyz the point the world curves away from, w how much
    vec4 uBeat;         // x phase in the beat, y in the bar, z beats since the start (wrapped to 4096), w seconds a beat
    vec4 uPulse;        // x kick, y snare, z hat, w bass: envelopes 0..1
    vec4 uPulse2;       // x lead, y chord, z loudness, w hype 0..1
    vec4 uScreen;       // the target's size and its inverse
    vec4 uFlip;         // xy centre, z radius of the wave, w softness of its edge
    vec4 uSides;        // x the side inside the wave (0 A, 1 B), y outside, z 1 while the waveform splits the world, w the border's glow
    vec4 uSplit;        // xy normal of the split, z its offset, w the waveform's height in metres
    vec4 uNeedle;       // x angle, y direction (+1 / -1), z brightness, w length of its trail (1 / radians)
    vec4 uDisc;         // x radius, y label radius, z the backdrop's turn, w 1 / (2 x domain half)
    vec4 uTier;         // x 0..3, y reflections, z reduce flashing, w the share of the scene's size drawn
    vec4 uLabel;        // x the label's design, y how much lower the sky hangs, z the other side's needle, w the accent of side B's
    SideP uSide[2];
    vec4 uLamp[16];     // eight lamps: xyz, w reach (1 / metres); rgb, w cone's aim is implied by the light map
    vec4 uSpec[16];     // 64 bands of the spectrum
    vec4 uWave[64];     // 256 samples of the sound
};

// Which worlds this version of a shader knows: 0 only side A, 1 only side B, 2 both (a flip is rolling, a drop splits them).
layout(constant_id = 3) const int kWorld = 2;

float sat(float x) { return clamp(x, 0.0, 1.0); }
vec3 sat(vec3 x) { return clamp(x, 0.0, 1.0); }
float max3(vec3 c) { return max(c.r, max(c.g, c.b)); }
float lum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }
float sq(float x) { return x * x; }
float hash1(float n) { return fract(sin(n) * 43758.5453123); }
float hash2(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
mat2 rot2(float a) { float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }
vec3 unpackCol(uint c) { vec3 v = vec3(c & 255u, (c >> 8) & 255u, (c >> 16) & 255u) / 255.0; return v * v; }

// The corners of a square made of two triangles, 0..1. (Never a constant array indexed by the vertex: the Adreno 619's tile
// renderer gets those wrong in its first pass and drops geometry from whole tiles.)
vec2 corner(int i) {
    i = i % 6;
    return vec2(i == 1 || i == 2 || i == 4 ? 1.0 : 0.0, i == 2 || i == 4 || i == 5 ? 1.0 : 0.0);
}
float pick(vec4 v, int i) { return i == 0 ? v.x : (i == 1 ? v.y : (i == 2 ? v.z : v.w)); }

float spec(float x) {   // the spectrum at 0..1 (bass to treble)
    float f = clamp(x, 0.0, 0.999) * 63.0;
    int i = int(f);
    int j = min(i + 1, 63);
    return mix(pick(uSpec[i >> 2], i & 3), pick(uSpec[j >> 2], j & 3), fract(f));
}
float wavef(float x) {  // the sound itself, x wraps at 1
    float f = fract(x) * 256.0;
    int i = int(f) & 255, j = (i + 1) & 255;
    return mix(pick(uWave[i >> 2], i & 3), pick(uWave[j >> 2], j & 3), fract(f));
}

// ---- The border between the worlds ----------------------------------------------------------------------------------
// Signed metres to the split (the waveform drawn across the record).
float splitField(vec2 p) {
    vec2 n = uSplit.xy, t = vec2(-n.y, n.x);
    float far = dot(p, n) - uSplit.z;
    if (abs(far) > uSplit.w * 1.1 + 3.0) return far;  // nowhere near: no need to look at the wave
    float along = dot(p, t);
    return far + uSplit.w * wavef(along * 0.02 + 0.5) * smoothstep(60.0, 20.0, abs(along));
}
// How much of side B a point of the ground belongs to.
float sideB(vec2 p) {
    if (kWorld < 2) return float(kWorld);
    float inside = smoothstep(-uFlip.w, uFlip.w, uFlip.z - length(p - uFlip.xy));
    float b = mix(uSides.y, uSides.x, inside);
    if (uSides.z > 0.0) b = mix(b, 1.0 - b, smoothstep(-0.05, 0.05, splitField(p)));
    return b;
}
// The border itself: 1 on it, falling away over `w` metres, nothing at all beyond four of them (src/game/render.cpp draws what
// lies farther away with the shaders that know one world only).
float border(vec2 p, float w) {
    if (kWorld < 2) return 0.0;
    float g = 0.0;
    if (uSides.w > 0.0 && uSides.x != uSides.y) g = exp(-abs(uFlip.z - length(p - uFlip.xy)) / w) * uSides.w;
    if (uSides.z > 0.0) g = max(g, exp(-abs(splitField(p)) / w));
    return max(g * 1.019 - 0.019, 0.0);
}
// The sky has no ground under it: a direction stands for a far point, farther the higher it looks, so the wave climbs it.
vec2 skyPoint(vec3 d) {
    vec2 h = d.xz / max(length(d.xz), 1e-4);
    return uFocus.xz + h * (42.0 + 130.0 * max(d.y, 0.0));
}

// ---- The curved horizon: the record falls away with distance, so the sky stands above it -----------------------------
vec3 bend(vec3 p) {
    float d = max(length(p.xz - uFocus.xz) - 5.0, 0.0);
    p.y -= uFocus.w * d * d;
    return p;
}
vec4 project(vec3 p) { return uVP * vec4(p, 1.0); }

vec2 domainUv(vec2 p) { return p * uDisc.w + 0.5; }  // the ground's textures: light, ink, waves

// ---- The needle's light is under the record --------------------------------------------------------------------------
// How far aside (xy, metres) the eye sees what lies under the point p of the surface: the vinyl bends the look downwards, so even a flat one goes
// no more than 0.9 times as far sideways as down. At the rim the light comes up to the diamond that runs there. z: how sharp it looks from here
// (softer far away, or it would be lost there).
vec3 under(vec2 p, float r) {
    vec2 d = p - uEye.xz;
    float l = length(d);
    return vec3(d * (0.9 * 0.67 * smoothstep(uDisc.x, uDisc.x - 5.0, r) / (uEye.y + 0.74 * l)), 3.4 / (1.0 + 0.03 * l));
}
// The line's brightness at a point under the record: the way up through the vinyl has softened it. It comes out from under the label.
float needleGlow(vec2 p, vec2 way, float sharp) {
    float off = dot(p, vec2(-way.y, way.x)) * sharp;
    return (0.88 / (1.0 + off * off) + 0.20 / (1.0 + 0.1 * off * off)) * smoothstep(uDisc.y * 0.6, uDisc.y * 1.25, dot(p, way));
}
// Its colour through pearl: of the side's accents the one that stands out best, and never a pale one.
vec3 needleInk() {
    vec3 c = uLabel.w < 0.5 ? uSide[1].acc[0].rgb : (uLabel.w < 1.5 ? uSide[1].acc[1].rgb : uSide[1].acc[2].rgb);
    return c * min(0.9, 0.22 / max(lum(c), 0.01));
}

// ---- Octahedral directions -------------------------------------------------------------------------------------------
vec2 octEncode(vec3 n) {
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    vec2 e = n.y >= 0.0 ? n.xz : (1.0 - abs(n.zx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.z >= 0.0 ? 1.0 : -1.0);
    return e * 0.5 + 0.5;
}
vec3 octDecode(vec2 e) {
    e = e * 2.0 - 1.0;
    vec3 n = vec3(e.x, 1.0 - abs(e.x) - abs(e.y), e.y);
    if (n.y < 0.0) n.xz = (1.0 - abs(n.zx)) * vec2(n.x >= 0.0 ? 1.0 : -1.0, n.z >= 0.0 ? 1.0 : -1.0);
    return normalize(n);
}

// A colour of light on side A, of pigment on side B, both as premultiplied "over" blending: light adds, ink covers.
vec4 lightOrInk(vec3 c, float a, float b) { return vec4(c * a, a * b); }

vec3 rainbow(float x) {  // the visible spectrum, x 0 (violet) .. 1 (red); zero outside
    vec3 y = vec3(3.54, 2.86, 2.29) * (x - vec3(0.695, 0.492, 0.277));
    vec3 c = sat(1.0 - y * y);
    vec3 z = vec3(3.90, 3.21, 3.96) * (x - vec3(0.117, 0.867, 0.660));
    return c * 0.85 + sat(1.0 - z * z) * vec3(0.12, 0.05, 0.02);
}
#endif
