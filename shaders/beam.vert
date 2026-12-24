#version 450
// Light in the air: soft cones from the moving heads, thin lasers, and the beams that hurt. A ribbon facing the eye, cut in
// pieces so it follows the curved world.
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
struct Beam {
    vec4 a;     // start, w radius there
    vec4 b;     // end, w radius there
    vec4 col;   // rgb, w how much it covers on side B
    vec4 misc;  // x kind (0 cone, 1 laser, 2 lethal, 3 bolt, 4 a string), y side (0, 1, 2 both), z noise, w fade toward the end; a string: z its waves, w how far it swings
};
layout(set = 0, binding = 1, std430) readonly buffer Recs { Beam beam[]; };
layout(location = 0) out vec3 vUV;     // x along 0..1, y across -1..1, z how much of its light is left when it had to be widened
layout(location = 1) flat out vec4 vCol;
layout(location = 2) flat out vec4 vMisc;
layout(location = 3) out vec3 vPos;
layout(location = 4) out float vB;  // how much of side B is under it
layout(push_constant) uniform PC { float uMirror; };
const int kSeg = 12;
void main() {
    Beam B = beam[gl_InstanceIndex];
    vec2 q = corner(gl_VertexIndex);
    q.y = q.y * 2.0 - 1.0;
    float u = (float(gl_VertexIndex / 6) + q.x) / float(kSeg);
    vec3 pa = B.a.xyz, pb = B.b.xyz;
    if (uMirror > 0.5) pa.y = -pa.y, pb.y = -pb.y;
    vec3 p = mix(pa, pb, u);
    vPos = p;
    vB = sideB(p.xz);
    bool air = max(abs(pa.y), abs(pb.y)) > 3.0;            // light high in the air runs straight; what lies on the record curves with it
    vec3 w = air ? mix(bend(pa), bend(pb), u) : bend(p);
    vec3 ax = normalize(pb - pa + 1e-5);
    vec3 s = cross(ax, uEye.xyz - w);
    s *= inversesqrt(max(dot(s, s), 1e-6));
    float rad = mix(B.a.w, B.b.w, u);
    float px = length(uEye.xyz - w) * uScreen.w * 0.9;      // never thinner than about a pixel; a laser's core is a sixth of it
    if (B.misc.x > 0.5 && B.misc.x < 1.5) px *= 3.2;
    float r2 = max(rad, px);
    w += s * q.y * r2;
    if (B.misc.x > 3.5) w += normalize(vec3(-ax.z, 0.0, ax.x) + 1e-5) * (B.misc.w * sin(3.14159 * B.misc.z * u));  // plucked: it swings between its ends
    else if (B.misc.x > 2.5) w += ax * (u < 0.5 ? -r2 : r2) * (u == 0.0 || u == 1.0 ? 1.0 : 0.0);
    vUV = vec3(u, q.y, min(rad / r2, 1.0));
    vCol = B.col;
    vMisc = B.misc;
    gl_Position = project(w);
}
