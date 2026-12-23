#version 450
// Interface: every glyph, panel and dial is one record. Pixels, top left origin.
struct Rec {
    vec4 box;    // centre x, y; half width, half height (pixels)
    vec4 uv;     // atlas rectangle (glyphs) or its own numbers
    vec4 a;      // colour, straight alpha
    vec4 b;      // second colour (gradient's end, outline)
    vec4 p;      // kind, radius px, outline px, soft px
    vec4 q;      // turn, gradient direction (0 none, 1 down, 2 across), sdf px per texel, its own number
};
layout(set = 0, binding = 1, std430) readonly buffer Recs { Rec rec[]; };
layout(push_constant) uniform PC { vec4 uRot; vec2 uSize; float uAlpha; };
layout(location = 0) out vec2 vL;     // pixels from the centre
layout(location = 1) out vec2 vUV;
layout(location = 2) flat out vec4 vA;
layout(location = 3) flat out vec4 vB;
layout(location = 4) flat out vec4 vP;
layout(location = 5) flat out vec4 vQ;
layout(location = 6) flat out vec4 vBox;
layout(location = 7) flat out vec4 vOwn;
void main() {
    Rec R = rec[gl_InstanceIndex];
    int i = gl_VertexIndex;  // two triangles
    vec2 k = vec2(i == 1 || i == 2 || i == 4 ? 1.0 : -1.0, i == 2 || i == 4 || i == 5 ? 1.0 : -1.0);
    float grow = R.p.x < 0.5 ? 0.0 : R.p.z + R.p.w + 1.5;
    vec2 l = k * (R.box.zw + grow);
    vL = l;
    vUV = mix(R.uv.xy, R.uv.zw, k * 0.5 + 0.5);
    vA = R.a;
    vB = R.b;
    vP = R.p;
    vQ = R.q;
    vBox = R.box;
    vOwn = R.uv;
    float c = cos(R.q.x), s = sin(R.q.x);
    vec2 p = R.box.xy + vec2(l.x * c - l.y * s, l.x * s + l.y * c);
    vec2 n = p / uSize * 2.0 - 1.0;
    gl_Position = vec4(uRot.x * n.x + uRot.y * n.y, uRot.z * n.x + uRot.w * n.y, 0.0, 1.0);
}
