#version 450
layout(location = 0) in vec2 vQ;
layout(location = 1) flat in vec4 vCol;
layout(location = 2) flat in vec2 vHow;
layout(location = 0) out vec4 oCol;
void main() {
    float r = dot(vQ, vQ), a;
    if (vHow.x > 1.5 && vHow.x < 2.5) a = 1.0;
    else if (vHow.x < 0.5) a = clamp(1.0 - vQ.x * vQ.x, 0.0, 1.0) * clamp(1.0 - vQ.y * vQ.y, 0.0, 1.0);
    else a = clamp(1.0 - r, 0.0, 1.0);
    a *= a;
    if (vHow.x > 1.5 && vHow.x < 2.5) a = 1.0;
    a *= vHow.y;
    vec3 c = vCol.rgb;
    float hot = vHow.x < 1.5 ? a * a * 0.5 : 0.0;
    float m = max(c.r, max(c.g, c.b));
    vec4 A = vec4(mix(c, vec3(m), hot) * a, vHow.x > 1.5 && vHow.x < 2.5 ? a : 0.0);
    vec3 ink = c / max(m, 1.0);
    vec4 B = vec4(ink * a, a);
    oCol = mix(A, B, vCol.a);
}
