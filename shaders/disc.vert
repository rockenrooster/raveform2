#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec3 aPos;   // x radius, y height, z angle
layout(location = 1) in vec4 aNrm;
layout(location = 2) in vec4 aMat;   // r: 1 on the outer edge's wall
layout(location = 0) out vec3 vFlat;
layout(location = 1) out vec3 vWorld;
layout(location = 2) out vec2 vRadial;
layout(location = 3) out float vWall;
layout(set = 0, binding = 4) uniform sampler2D uRipple;
void main() {
    float r = aPos.x, a = aPos.z;
    vec2 rd = vec2(cos(a), sin(a));
    vec3 p = vec3(rd.x * r, aPos.y, rd.y * r);
    vFlat = p;
    vWall = aMat.r;
    float h = textureLod(uRipple, domainUv(p.xz), 0.0).r;
    float edge = smoothstep(uDisc.x + 0.5, uDisc.x - 2.0, r);
    p.y += h * edge;
    p.y += uDisc.w * 0.0 + border(p.xz, 0.55) * 0.75 * edge;      // the border is a standing wave of chrome
    vec3 q = bend(p);
    vWorld = q;
    gl_Position = project(q);
    vec3 q2 = bend(p + vec3(rd.x, 0.0, rd.y) * 0.5);
    vec4 c2 = project(q2);
    vRadial = (c2.xy / max(c2.w, 0.1) - gl_Position.xy / max(gl_Position.w, 0.1));  // uv for a metre: half of 2 x half a metre
}
