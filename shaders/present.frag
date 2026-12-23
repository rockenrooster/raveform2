#version 450
// Where the picture was graded at the scene's own size, this fills the screen with it: smoothing the edges on the way where no
// multisampling did (after Timothy Lottes' FXAA, the console version), with a little grain against bands.
precision highp float;
precision highp int;
layout(location = 0) in vec2 vUV;
layout(location = 0) out mediump vec4 oCol;
layout(set = 0, binding = 2) uniform mediump sampler2D uPic;
layout(push_constant) uniform PC { vec4 uRot; float uZ; float uTime; vec2 uK; };
layout(constant_id = 1) const int kSmooth = 0;
mediump vec3 at(vec2 p) { return textureLod(uPic, min(p, uK), 0.0).rgb; }
mediump float luma(mediump vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    vec2 p = vUV * uK;
    mediump vec3 c = at(p);
    if (kSmooth == 1) {
        vec2 px = 1.0 / vec2(textureSize(uPic, 0));
        mediump float m = luma(c), a = luma(at(p - px * 0.5)), b = luma(at(p + vec2(0.5, -0.5) * px)), d = luma(at(p + vec2(-0.5, 0.5) * px)), e = luma(at(p + px * 0.5));
        mediump float lo = min(m, min(min(a, b), min(d, e))), hi = max(m, max(max(a, b), max(d, e)));
        if (hi - lo > max(0.045, hi * 0.11)) {
            vec2 dir = vec2(-((a + b) - (d + e)), (a + d) - (b + e));
            float k = 1.0 / (min(abs(dir.x), abs(dir.y)) + max((a + b + d + e) * 0.03125, 0.0078125));
            dir = clamp(dir * k, -7.0, 7.0) * px;
            mediump vec3 near = 0.5 * (at(p - dir * 0.16667) + at(p + dir * 0.16667));
            mediump vec3 wide = near * 0.5 + 0.25 * (at(p - dir * 0.5) + at(p + dir * 0.5));
            mediump float l = luma(wide);
            c = l < lo || l > hi ? near : wide;
        }
    }
    mediump float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy + uTime, vec2(0.06711056, 0.00583715))));
    oCol = vec4(c + (n - 0.5) * 0.0086, 1.0);
}
