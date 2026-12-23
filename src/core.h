// Maths, random numbers and the one serializer shared by saves and co-op.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

constexpr float PI = 3.14159265358979f;

struct vec2 { float x = 0, y = 0; };
inline vec2 operator+(vec2 a, vec2 b) { return {a.x + b.x, a.y + b.y}; }
inline vec2 operator-(vec2 a, vec2 b) { return {a.x - b.x, a.y - b.y}; }
inline vec2 operator*(vec2 a, float s) { return {a.x * s, a.y * s}; }
inline float length(vec2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }

struct vec3 { float x = 0, y = 0, z = 0; };
inline vec3 operator+(vec3 a, vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline vec3 operator-(vec3 a, vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline vec3 operator*(vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline vec3 operator*(vec3 a, vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline vec3& operator+=(vec3& a, vec3 b) { a = a + b; return a; }
inline float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline vec3 cross(vec3 a, vec3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float length(vec3 a) { return std::sqrt(dot(a, a)); }
inline vec3 normalize(vec3 a) { float l = length(a); return l > 1e-8f ? a * (1 / l) : vec3{0, 1, 0}; }
inline float distXZ(vec3 a, vec3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

struct vec4 { float x = 0, y = 0, z = 0, w = 0; };

template <class T> T clampv(T v, T a, T b) { return v < a ? a : v > b ? b : v; }
inline float mixf(float a, float b, float t) { return a + (b - a) * t; }
inline vec3 mixf(vec3 a, vec3 b, float t) { return a + (b - a) * t; }
inline float smooth(float a, float b, float x) { float t = clampv((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
inline float wrapAngle(float a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
inline float turnToward(float a, float b, float step) { float d = wrapAngle(b - a); return wrapAngle(a + clampv(d, -step, step)); }
// Yaw 0 looks along +z, and every model faces +z.
inline vec3 forward(float yaw) { return {std::sin(yaw), 0, std::cos(yaw)}; }
inline vec3 lookDir(float yaw, float pitch) { float c = std::cos(pitch); return {std::sin(yaw) * c, std::sin(pitch), std::cos(yaw) * c}; }

struct mat4 {
    float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};  // column-major
    static mat4 translate(vec3 t) { mat4 r; r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r; }
    static mat4 scale(vec3 s) { mat4 r; r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; return r; }
    static mat4 rotY(float a) { mat4 r; float c = std::cos(a), s = std::sin(a); r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c; return r; }
    static mat4 rotX(float a) { mat4 r; float c = std::cos(a), s = std::sin(a); r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c; return r; }
    static mat4 rotZ(float a) { mat4 r; float c = std::cos(a), s = std::sin(a); r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c; return r; }
};
inline mat4 operator*(const mat4& a, const mat4& b) {
    mat4 r;
    for (int c = 0; c < 4; c++)
        for (int i = 0; i < 4; i++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a.m[k * 4 + i] * b.m[c * 4 + k];
            r.m[c * 4 + i] = s;
        }
    return r;
}
inline vec4 operator*(const mat4& a, vec4 v) {
    return {a.m[0] * v.x + a.m[4] * v.y + a.m[8] * v.z + a.m[12] * v.w, a.m[1] * v.x + a.m[5] * v.y + a.m[9] * v.z + a.m[13] * v.w,
            a.m[2] * v.x + a.m[6] * v.y + a.m[10] * v.z + a.m[14] * v.w, a.m[3] * v.x + a.m[7] * v.y + a.m[11] * v.z + a.m[15] * v.w};
}
inline vec3 xform(const mat4& a, vec3 p) { vec4 r = a * vec4{p.x, p.y, p.z, 1}; return {r.x, r.y, r.z}; }
inline vec3 xformDir(const mat4& a, vec3 p) { vec4 r = a * vec4{p.x, p.y, p.z, 0}; return {r.x, r.y, r.z}; }
inline mat4 perspective(float fovy, float aspect, float n, float f) {
    mat4 r; float t = 1 / std::tan(fovy / 2);
    r.m[0] = t / aspect; r.m[5] = t; r.m[10] = (f + n) / (n - f); r.m[11] = -1; r.m[14] = 2 * f * n / (n - f); r.m[15] = 0;
    return r;
}
inline mat4 ortho(float l, float r_, float b, float t, float n, float f) {
    mat4 r; r.m[0] = 2 / (r_ - l); r.m[5] = 2 / (t - b); r.m[10] = -2 / (f - n);
    r.m[12] = -(r_ + l) / (r_ - l); r.m[13] = -(t + b) / (t - b); r.m[14] = -(f + n) / (f - n);
    return r;
}
inline mat4 lookAt(vec3 eye, vec3 dir, vec3 up) {
    vec3 f = normalize(dir), s = normalize(cross(f, up)), u = cross(s, f);
    mat4 r;
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z; r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -dot(s, eye); r.m[13] = -dot(u, eye); r.m[14] = dot(f, eye);
    return r;
}
inline mat4 inverse(const mat4& a) {
    float t[4][8];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) { t[i][j] = a.m[j * 4 + i]; t[i][j + 4] = i == j; }
    for (int c = 0; c < 4; c++) {
        int p = c;
        for (int i = c + 1; i < 4; i++) if (std::fabs(t[i][c]) > std::fabs(t[p][c])) p = i;
        std::swap(t[c], t[p]);
        float d = t[c][c] ? 1 / t[c][c] : 0;
        for (int j = 0; j < 8; j++) t[c][j] *= d;
        for (int i = 0; i < 4; i++) if (i != c) { float k = t[i][c]; for (int j = 0; j < 8; j++) t[i][j] -= k * t[c][j]; }
    }
    mat4 r;
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) r.m[j * 4 + i] = t[i][j + 4];
    return r;
}

struct AABB {
    vec3 lo, hi;
    bool overlaps(const AABB& o) const {
        return lo.x < o.hi.x && hi.x > o.lo.x && lo.y < o.hi.y && hi.y > o.lo.y && lo.z < o.hi.z && hi.z > o.lo.z;
    }
};
// Distance along the ray to the box, or -1.
inline float rayBox(vec3 o, vec3 d, const AABB& b) {
    float t0 = 0, t1 = 1e9f;
    const float* O = &o.x; const float* D = &d.x; const float* L = &b.lo.x; const float* H = &b.hi.x;
    for (int i = 0; i < 3; i++) {
        if (std::fabs(D[i]) < 1e-7f) { if (O[i] < L[i] || O[i] > H[i]) return -1; continue; }
        float a = (L[i] - O[i]) / D[i], c = (H[i] - O[i]) / D[i];
        if (a > c) std::swap(a, c);
        t0 = std::max(t0, a); t1 = std::min(t1, c);
        if (t0 > t1) return -1;
    }
    return t0;
}

struct Rng {
    uint32_t s = 0x9E3779B9u;
    explicit Rng(uint32_t seed = 1) : s(seed * 2654435761u + 0x9E3779B9u) { next(); next(); }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; if (!s) s = 1; return s; }
    float f() { return (next() >> 8) / 16777216.f; }
    float range(float a, float b) { return a + (b - a) * f(); }
    int i(int n) { return n > 0 ? int(next() % uint32_t(n)) : 0; }
    bool chance(float p) { return f() < p; }
};

// One `io` function per struct describes both reading and writing.
struct Archive {
    std::vector<uint8_t> buf;
    size_t pos = 0;
    bool reading = false;
    bool bad = false;

    void raw(void* p, size_t n) {
        if (reading) {
            if (bad || buf.size() - pos < n) { bad = true; std::memset(p, 0, n); return; }
            std::memcpy(p, buf.data() + pos, n); pos += n;
        } else { auto b = static_cast<uint8_t*>(p); buf.insert(buf.end(), b, b + n); }
    }
    template <class T> void io(T& v) {
        if constexpr (std::is_arithmetic_v<T> || std::is_enum_v<T>) raw(&v, sizeof v);
        else v.io(*this);
    }
    void io(vec3& v) { io(v.x); io(v.y); io(v.z); }
    void io(std::string& s) {
        uint16_t n = uint16_t(s.size()); io(n);
        if (reading) { if (bad || buf.size() - pos < n) { bad = true; s.clear(); return; } s.assign(n, 0); }
        if (n) raw(s.data(), n);
    }
    template <class T> void io(std::vector<T>& v) {
        uint32_t n = uint32_t(v.size()); io(n);
        // Every element takes at least one byte, so a bigger count is a corrupt or hostile stream.
        if (reading) { if (bad || n > buf.size() - pos) { bad = true; v.clear(); return; } v.assign(n, T{}); }
        for (auto& e : v) { io(e); if (bad) return; }
    }
    template <class T, size_t N> void io(std::array<T, N>& v) { for (auto& e : v) io(e); }
    template <class... T> void all(T&... v) { (io(v), ...); }
};
