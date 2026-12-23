#version 450
// A picture in tiles: only the ones that can be seen, each with the shader for the world it shows.
layout(set = 0, binding = 1, std430) readonly buffer Recs { vec4 tile[]; };  // left, top, right, bottom: shares of the picture
layout(location = 0) out vec2 vUV;
void main() {
    int i = gl_VertexIndex;
    vec2 k = vec2(i == 1 || i == 2 || i == 4 ? 1.0 : 0.0, i == 2 || i == 4 || i == 5 ? 1.0 : 0.0);
    vec4 t = tile[gl_InstanceIndex];
    vUV = mix(t.xy, t.zw, k);
    gl_Position = vec4(vUV * 2.0 - 1.0, 0.0, 1.0);
}
