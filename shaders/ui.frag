#version 450
layout(location = 0) in vec2 vL;
layout(location = 1) in vec2 vUV;
layout(location = 2) flat in vec4 vA;
layout(location = 3) flat in vec4 vB;
layout(location = 4) flat in vec4 vP;
layout(location = 5) flat in vec4 vQ;
layout(location = 6) flat in vec4 vBox;
layout(location = 7) flat in vec4 vOwn;
layout(set = 0, binding = 2) uniform sampler2D uFont;
layout(push_constant) uniform PC { vec4 uRot; vec2 uSize; float uAlpha; float uTime; };
layout(location = 0) out vec4 oCol;
const float TAU = 6.2831853;
vec3 hue(float h) { return clamp(abs(fract(h + vec3(0.0, 0.667, 0.333)) * 6.0 - 3.0) - 1.0, 0.0, 1.0); }
void main() {
    int k = int(vP.x + 0.5);
    float d;                       // pixels, positive inside
    vec2 h = vBox.zw;
    if (k == 0) {                  // a glyph
        d = (textureLod(uFont, vUV, 0.0).r - 0.5) * vQ.z;
    } else if (k == 1) {           // a rounded box
        vec2 q = abs(vL) - (h - vP.y);
        d = -(length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - vP.y);
    } else if (k == 2) {           // an arc: own = from, to (turns, clockwise from the top), thickness px
        float r = length(vL);
        float a = fract(atan(vL.x, -vL.y) / TAU - vOwn.x);
        d = vOwn.z * 0.5 - abs(r - (h.x - vOwn.z * 0.5));
        float span = vOwn.y - vOwn.x;
        if (span < 0.9999) {
            float past = min(abs(a - span), abs(a - 1.0)) * TAU * r;
            d = a < span ? d : min(d, -past);
        }
    } else if (k == 3) {           // a record: grooves, a label, a shine that turns; own.x its turn, own.y label share
        float r = length(vL) / h.x;
        d = (1.0 - r) * h.x;
        float an = atan(vL.y, vL.x);
        float g = 0.5 + 0.5 * sin(r * h.x * 1.4);
        float shine = pow(abs(cos(an - 0.6)), 18.0) + pow(abs(cos(an - 2.3)), 30.0) * 0.6;
        vec3 c = vA.rgb * (0.72 + 0.28 * g) + shine * mix(vec3(0.30), hue(r * 1.7 + vOwn.z) * 0.5, vOwn.w) * step(vOwn.y, r);
        float lab = smoothstep(vOwn.y + 0.012, vOwn.y - 0.012, r);
        float mark = step(0.0, sin(an * 2.0 + vOwn.x * 2.0));
        c = mix(c, mix(vB.rgb, vB.rgb * 0.45, mark * step(vOwn.y * 0.42, r)), lab);
        c = mix(c, vec3(0.02), smoothstep(0.055, 0.045, r));
        float a = clamp(d + 0.5, 0.0, 1.0) * vA.a * uAlpha;
        oCol = vec4(c * a, a);
        return;
    } else if (k == 4) {           // two sides: a disc cut by a wave, side A's colour on one half and side B's on the other
        float r = length(vL);
        d = h.x - r;
        float s = vL.x * cos(vOwn.x) + vL.y * sin(vOwn.x);
        float t = -vL.x * sin(vOwn.x) + vL.y * cos(vOwn.x);
        float w = s + sin(t / h.x * 5.0 + vOwn.y) * h.x * 0.16 * vOwn.z;
        vec3 c = mix(vA.rgb, vB.rgb, clamp(w + 0.5, 0.0, 1.0));
        c = mix(c, vec3(1.0), exp(-abs(w) * 0.7) * vOwn.w);
        float a = clamp(d + 0.5, 0.0, 1.0) * vA.a * uAlpha;
        float ring = clamp(vP.z * 0.5 - abs(d - vP.z * 0.5) + 0.5, 0.0, 1.0);
        c = mix(c, vec3(1.0), ring * vB.a);
        oCol = vec4(c * a, a);
        return;
    } else {                       // a soft shadow or glow under things
        vec2 q = abs(vL) - (h - vP.y);
        d = -(length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - vP.y);
        float a = smoothstep(-vP.w, vP.w, d) * vA.a * uAlpha;
        oCol = vec4(vA.rgb * a, a);
        return;
    }
    vec4 fill = vA;
    if (vQ.y > 0.5) fill = mix(vA, vB, clamp((vQ.y < 1.5 ? vL.y / h.y : vL.x / h.x) * 0.5 + 0.5, 0.0, 1.0));
    float inside = clamp(d + 0.5, 0.0, 1.0);
    vec4 o = vec4(fill.rgb, 1.0) * (fill.a * inside);
    if (vP.z > 0.0 && vQ.y < 0.5) {  // an outline: outside the shape for text, inside its edge for boxes
        float e = k == 0 ? clamp(d + vP.z + 0.5, 0.0, 1.0) : inside * clamp(vP.z - d + 0.5, 0.0, 1.0);
        vec4 s = vec4(vB.rgb, 1.0) * (vB.a * e);
        o = k == 0 ? o + s * (1.0 - o.a) : s + o * (1.0 - s.a);
    }
    if (vP.w > 0.0) {                // a glow in its own colour
        float g = smoothstep(-vP.w, 0.0, d) * (1.0 - inside);
        o += vec4(fill.rgb, 0.35) * (g * g * 0.55 * fill.a);
    }
    if (o.a < 0.002) discard;
    oCol = o * uAlpha;
}
