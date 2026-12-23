#version 450
// Half the size each time; the first level keeps what is bright (softly) and tames single hot pixels.
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uSrc;
layout(push_constant) uniform PC { vec4 uRot; float uZ; float uFirst; vec2 uTexel; float uKnee; float uPad; vec2 uK; };  // uK: the share of the source that is drawn
vec3 tap(vec2 o) {
    vec3 c = textureLod(uSrc, min(vUV * uK + o * uTexel, uK - 0.5 * uTexel), 0.0).rgb;
    if (uFirst > 0.5) {
        c = min(c, vec3(30.0));
        float m = max(c.r, max(c.g, c.b));
        c *= m / (m + uKnee);                 // dark things give almost nothing
        c /= 1.0 + 0.06 * m;                  // fireflies
    }
    return c;
}
void main() {
    vec3 s = tap(vec2(0.0)) * 4.0;
    s += tap(vec2(-1.0, -1.0)) + tap(vec2(1.0, -1.0)) + tap(vec2(-1.0, 1.0)) + tap(vec2(1.0, 1.0));
    oCol = vec4(s * 0.125, 1.0);
}
