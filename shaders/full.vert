#version 450
layout(location = 0) out vec2 vUV;
layout(push_constant) uniform PC { vec4 uRot; float uZ; };  // uRot: the display's turn (identity for our own images)
layout(constant_id = 0) const int kTurn = 0;
void main() {
    vec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    vUV = p;
    vec2 c = p * 2.0 - 1.0;
    if (kTurn == 1) c = vec2(uRot.x * c.x + uRot.y * c.y, uRot.z * c.x + uRot.w * c.y);
    gl_Position = vec4(c, 0.0, 1.0);
}
