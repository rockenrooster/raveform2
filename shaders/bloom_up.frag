#version 450
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 oCol;
layout(set = 0, binding = 2) uniform sampler2D uCoarse;
layout(set = 0, binding = 3) uniform sampler2D uLevel;
layout(push_constant) uniform PC { vec4 uRot; float uZ; float uA; vec2 uTexel; float uB; };
void main() {
    vec2 t = uTexel;
    vec3 c = textureLod(uCoarse, vUV, 0.0).rgb * 4.0;
    c += (textureLod(uCoarse, vUV + vec2(t.x, 0.0), 0.0).rgb + textureLod(uCoarse, vUV - vec2(t.x, 0.0), 0.0).rgb +
          textureLod(uCoarse, vUV + vec2(0.0, t.y), 0.0).rgb + textureLod(uCoarse, vUV - vec2(0.0, t.y), 0.0).rgb) * 2.0;
    c += textureLod(uCoarse, vUV + t, 0.0).rgb + textureLod(uCoarse, vUV - t, 0.0).rgb + textureLod(uCoarse, vUV + vec2(t.x, -t.y), 0.0).rgb +
         textureLod(uCoarse, vUV + vec2(-t.x, t.y), 0.0).rgb;
    oCol = vec4(c / 16.0 * uA + textureLod(uLevel, vUV, 0.0).rgb * uB, 1.0);
}
