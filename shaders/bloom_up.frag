#version 450
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uCoarse;
layout(set = 0, binding = 3) uniform sampler2D uLevel;
layout(push_constant) uniform PC { vec4 uRot; float uZ; float uA; vec2 uTexel; float uB; float uPad0; float uPad1; float uPad2; vec4 uK; };  // the shares drawn: of the coarse one, of the level
vec3 coarse(vec2 o) { return textureLod(uCoarse, min(vUV * uK.xy + o, uK.xy - 0.5 * uTexel), 0.0).rgb; }
void main() {
    vec2 t = uTexel;
    vec3 c = coarse(vec2(0.0)) * 4.0;
    c += (coarse(vec2(t.x, 0.0)) + coarse(vec2(-t.x, 0.0)) + coarse(vec2(0.0, t.y)) + coarse(vec2(0.0, -t.y))) * 2.0;
    c += coarse(t) + coarse(-t) + coarse(vec2(t.x, -t.y)) + coarse(vec2(-t.x, t.y));
    oCol = vec4(c / 16.0 * uA + textureLod(uLevel, vUV * uK.zw, 0.0).rgb * uB, 1.0);
}
