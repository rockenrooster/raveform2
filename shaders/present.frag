#version 450
// Smaller GPUs: the picture was graded at the scene's own size; here it only fills the screen, with a little grain against bands.
precision highp float;
precision highp int;
layout(location = 0) in vec2 vUV;
layout(location = 0) out mediump vec4 oCol;
layout(set = 0, binding = 2) uniform mediump sampler2D uPic;
layout(push_constant) uniform PC { vec4 uRot; float uZ; float uTime; vec2 uK; };
void main() {
    mediump vec3 c = textureLod(uPic, vUV * uK, 0.0).rgb;
    mediump float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy + uTime, vec2(0.06711056, 0.00583715))));
    oCol = vec4(c + (n - 0.5) * 0.0086, 1.0);
}
