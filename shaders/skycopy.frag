#version 450
// The sky for smaller GPUs: drawn small beforehand, stretched here. In the mirrored pass, from the light probe.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 vUV;
layout(location = 0) out mediump vec4 oCol;
layout(set = 0, binding = 2) uniform mediump sampler2D uSky;
layout(push_constant) uniform PC { vec4 uRot; float uZ; float uMirror; vec2 uK; };
void main() {
    if (uMirror > 0.5) {
        vec4 q = uInvVP * vec4(vUV * 2.0 - 1.0, 0.0, 1.0);
        vec3 d = normalize(q.xyz / q.w - uEye.xyz);
        oCol = vec4(textureLod(uSky, octEncode(vec3(d.x, abs(d.y), d.z)), 0.0).rgb, 1.0);
        return;
    }
    oCol = vec4(textureLod(uSky, vUV * uK, 0.0).rgb, 1.0);
}
