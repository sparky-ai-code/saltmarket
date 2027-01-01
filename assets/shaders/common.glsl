#define PALETTE 39
#define DATA_W 1024  // data texture width, as in render.cpp
// Defined for every input: old drivers return garbage where the language leaves the result open
// (equal or reversed edges, a power of a slightly negative number).
float ramp(float a, float b, float x) { float d = b - a; if (abs(d) < 1e-6) d = d < 0. ? -1e-6 : 1e-6; float t = clamp((x - a) / d, 0., 1.); return t * t * (3. - 2. * t); }
vec3 ramp(vec3 a, vec3 b, vec3 x) { return vec3(ramp(a.x, b.x, x.x), ramp(a.y, b.y, x.y), ramp(a.z, b.z, x.z)); }
float raise(float x, float y) { return pow(max(x, 1e-6), y); }
vec3 raise(vec3 x, vec3 y) { return pow(max(x, vec3(1e-6)), y); }
vec3 unit(vec3 v) { return v / max(length(v), 1e-6); }
// The last stop before a colour is stored. One bad pixel here would be smeared over the whole screen by the glow.
vec3 tame(vec3 c) { c = min(max(c, vec3(0.)), vec3(64.)); return any(isnan(c)) || any(isinf(c)) ? vec3(0.) : c; }
