#pragma once
// Vectors, matrices, easing and random numbers. World: x right, y up, z toward the viewer; the record lies in y = 0.
// Clip space is Vulkan's (y down), depth reversed (1 near, 0 far). Matrices are column-major.

#include <cmath>

#include "core/base.h"

namespace rv {

constexpr float kPi = 3.14159265358979f;
constexpr float kTau = 6.28318530717959f;

struct V2 {
    float x = 0, y = 0;
};
RV_INLINE V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.y + b.y}; }
RV_INLINE V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.y - b.y}; }
RV_INLINE V2 operator*(V2 a, float s) { return {a.x * s, a.y * s}; }
RV_INLINE V2& operator+=(V2& a, V2 b) { a.x += b.x, a.y += b.y; return a; }
RV_INLINE V2& operator-=(V2& a, V2 b) { a.x -= b.x, a.y -= b.y; return a; }
RV_INLINE float dot(V2 a, V2 b) { return a.x * b.x + a.y * b.y; }
RV_INLINE float cross(V2 a, V2 b) { return a.x * b.y - a.y * b.x; }
RV_INLINE float len2(V2 a) { return dot(a, a); }
RV_INLINE float len(V2 a) { return std::sqrt(dot(a, a)); }
RV_INLINE V2 norm(V2 a, V2 fallback = {1, 0}) {
    const float l = len(a);
    return l > 1e-6f ? a * (1.0f / l) : fallback;
}
RV_INLINE V2 perp(V2 a) { return {-a.y, a.x}; }

struct V3 {
    float x = 0, y = 0, z = 0;
};
RV_INLINE V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
RV_INLINE V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
RV_INLINE V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
RV_INLINE V3 operator*(V3 a, V3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
RV_INLINE V3& operator+=(V3& a, V3 b) { a = a + b; return a; }
RV_INLINE float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
RV_INLINE V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
RV_INLINE float len(V3 a) { return std::sqrt(dot(a, a)); }
RV_INLINE V3 norm(V3 a) {
    const float l = len(a);
    return l > 1e-9f ? a * (1.0f / l) : V3{0, 1, 0};
}
RV_INLINE V3 lerp(V3 a, V3 b, float t) { return a + (b - a) * t; }
RV_INLINE V3 ground(V2 p, float y = 0) { return {p.x, y, p.y}; }  // a point on the record

struct V4 {
    float x = 0, y = 0, z = 0, w = 0;
};
RV_INLINE V4 v4(V3 v, float w) { return {v.x, v.y, v.z, w}; }

struct M4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float& at(int r, int c) { return m[c * 4 + r]; }
    float at(int r, int c) const { return m[c * 4 + r]; }
};
M4 operator*(const M4& a, const M4& b);
V4 mul(const M4& a, V4 v);
M4 inverse(const M4& a);
M4 lookAt(V3 eye, V3 at, V3 up);
// Vulkan clip space, reversed depth; `shiftY` moves the picture (a view camera's rising front), in half-heights.
M4 perspective(float fovY, float aspect, float zn, float zf, float shiftY = 0);

RV_INLINE float lerp(float a, float b, float t) { return a + (b - a) * t; }
RV_INLINE V2 lerp(V2 a, V2 b, float t) { return a + (b - a) * t; }
RV_INLINE float sat(float x) { return clampv(x, 0.0f, 1.0f); }
RV_INLINE float sq(float x) { return x * x; }
RV_INLINE float smooth(float a, float b, float x) {
    const float t = sat((x - a) / (b - a));
    return t * t * (3 - 2 * t);
}
RV_INLINE float fract(float x) { return x - std::floor(x); }
RV_INLINE double fract(double x) { return x - std::floor(x); }
// Moves toward a target at a rate per second, independent of the frame time.
RV_INLINE float damp(float a, float b, float rate, float dt) { return lerp(b, a, std::exp(-rate * dt)); }
RV_INLINE V2 damp(V2 a, V2 b, float rate, float dt) { return lerp(b, a, std::exp(-rate * dt)); }
RV_INLINE V3 damp(V3 a, V3 b, float rate, float dt) { return lerp(b, a, std::exp(-rate * dt)); }
RV_INLINE float wrapPi(float a) {
    a = a - kTau * std::floor((a + kPi) / kTau);
    return a;
}
RV_INLINE float easeOutBack(float t, float s = 1.70158f) {
    t -= 1;
    return t * t * ((s + 1) * t + s) + 1;
}
RV_INLINE float easeOutCubic(float t) { t = 1 - t; return 1 - t * t * t; }
RV_INLINE float easeInCubic(float t) { return t * t * t; }

// Colour in linear light. hsv: h 0..1. oklch-like mixing is not needed at run time.
V3 hsv(float h, float s, float v);
V3 srgbHex(u32 rgb);  // 0xRRGGBB, decoded to linear
u32 packRgba8(V3 linear, float a = 1);  // stored as linear / 8-bit with a gamma of 2 (unpacked by the shaders)

// PCG32: the same sequence on every platform.
struct Rng {
    u64 state = 0x853c49e6748fea9bULL, inc = 0xda3e39cb94b95bdbULL;
    Rng() = default;
    explicit Rng(u64 seed, u64 stream = 54) { reseed(seed, stream); }
    void reseed(u64 seed, u64 stream = 54) {
        state = 0;
        inc = (stream << 1u) | 1u;
        next();
        state += seed;
        next();
    }
    u32 next() {
        const u64 old = state;
        state = old * 6364136223846793005ULL + inc;
        const u32 x = u32(((old >> 18u) ^ old) >> 27u), r = u32(old >> 59u);
        return (x >> r) | (x << ((32u - r) & 31u));
    }
    RV_INLINE float f() { return float(next() >> 8) * (1.0f / 16777216.0f); }  // [0, 1)
    RV_INLINE float f(float lo, float hi) { return lo + (hi - lo) * f(); }
    RV_INLINE float s() { return f() * 2 - 1; }                                // [-1, 1)
    int i(int n) { return n > 0 ? int(next() % u32(n)) : 0; }        // [0, n)
    RV_INLINE bool chance(float p) { return f() < p; }
};
RV_INLINE u32 hash32(u32 x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
RV_INLINE float hashf(u32 x) { return float(hash32(x) >> 8) * (1.0f / 16777216.0f); }

// Sine and cosine that give the same bits on every machine (the simulation's: no libm there). x in radians.
void dsincos(float x, float& s, float& c);
RV_INLINE float dsin(float x) { float s, c; dsincos(x, s, c); return s; }
RV_INLINE float dcos(float x) { float s, c; dsincos(x, s, c); return c; }
RV_INLINE V2 ddir(float a) { V2 v; dsincos(a, v.y, v.x); return v; }
float datan2(float y, float x);
RV_INLINE float angleOf(V2 v) { return datan2(v.y, v.x); }
RV_INLINE V2 rot(V2 v, float a) { const V2 d = ddir(a); return {v.x * d.x - v.y * d.y, v.x * d.y + v.y * d.x}; }

}  // namespace rv
