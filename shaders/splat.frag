#version 450
layout(location = 0) in vec2 vQ;
layout(location = 1) flat in vec4 vHow;
layout(location = 2) flat in vec4 vWhat;
layout(location = 0) out vec4 oVal;
void main() {
    float r2 = dot(vQ, vQ);
    if (r2 > 1.0 && vHow.z < 5.5) discard;
    int k = int(vHow.z + 0.5);
    float g = exp(-r2 * 4.5) - 0.0111;
    if (k == 0) oVal = vWhat * g;                                   // a soft blob of the value
    else if (k == 1) {                                              // a push outward from the middle
        vec2 d = vQ * inversesqrt(max(r2, 1e-4));
        vec2 w = vec2(d.x * vHow.x - d.y * vHow.y, d.x * vHow.y + d.y * vHow.x);
        oVal = vec4(w * vWhat.x * g * sqrt(r2) * 2.6, 0.0, 0.0);
    } else if (k == 2) {                                            // a swirl
        vec2 d = vec2(-vQ.y, vQ.x);
        vec2 w = vec2(d.x * vHow.x - d.y * vHow.y, d.x * vHow.y + d.y * vHow.x);
        oVal = vec4(w * vWhat.x * g * 2.0, 0.0, 0.0);
    } else if (k == 3) {                                            // light: bright in the middle, a long tail
        float f = 1.0 / (1.0 + 14.0 * r2) - 0.0667;
        oVal = vec4(vWhat.rgb * max(f, 0.0) * 1.07, vWhat.a * g);
    } else if (k == 4) {                                            // a ring (its number: where, 0..1)
        float r = sqrt(r2), t = (r - vHow.w) / 0.12;
        oVal = vWhat * exp(-t * t) * (1.0 - smoothstep(0.85, 1.0, r));
    } else if (k == 5) {                                            // a pool under a lamp: flat with a soft edge
        float r = sqrt(r2);
        oVal = vec4(vWhat.rgb * (smoothstep(1.0, 0.72, r) * 0.55 + 0.45 * smoothstep(1.0, 0.0, r)), 0.0);
    } else {                                                        // a line of light: soft across, even along
        float e = smoothstep(1.0, 0.8, abs(vQ.x));
        float y = vQ.y * vQ.y;
        oVal = vec4(vWhat.rgb * e * max(1.0 / (1.0 + 18.0 * y) - 0.0526, 0.0), vWhat.a * e * exp(-y * 4.0));
    }
}
