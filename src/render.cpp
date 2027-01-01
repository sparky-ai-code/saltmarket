#include "render.h"

#include <cstdio>
#include <numeric>

#include "gfx.h"
#include "lite.h"

constexpr int SHADOW = 2048, TOP = 1024, THUMB = 192, THUMBS = 96, ATLAS = 1024, EM = 44, SPREAD = 6;
constexpr int INST_UNIT = 8;  // texture units 8 to 10 hold instances, bones and the visible list
using namespace gfx;
constexpr size_t TEXEL_CAP = 65536;  // the most texels of instance data one frame sends
constexpr uint32_t DYN_V = 60000, DYN_I = 120000;

vec3 linear(uint32_t c) {
    static const auto table = [] { std::array<float, 256> t{}; for (size_t k = 0; k < 256; k++) t[k] = std::pow(float(k) / 255.f, 2.2f); return t; }();
    return {table[c >> 16 & 255], table[c >> 8 & 255], table[c & 255]};
}
Inst makeInst(const mat4& m, uint32_t tint, float layer) {
    Inst i;
    for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) i.m[r * 4 + c] = m.m[c * 4 + r];
    vec3 t = linear(tint); i.tint[0] = t.x; i.tint[1] = t.y; i.tint[2] = t.z; i.layer = layer;
    return i;
}

void MeshData::quad(vec3 a, vec3 b, vec3 c, vec3 d, uint32_t color, int code, float rough) {
    vec3 n = normalize(cross(b - a, c - a)); uint32_t base = uint32_t(v.size()); vec3 p[4] = {a, b, c, d};
    for (int k = 0; k < 4; k++) { Vertex x{}; x.p[0] = p[k].x; x.p[1] = p[k].y; x.p[2] = p[k].z; x.n[0] = n.x; x.n[1] = n.y; x.n[2] = n.z; x.uv[0] = k == 1 || k == 2; x.uv[1] = k < 2;
        x.col[0] = uint8_t(color >> 16); x.col[1] = uint8_t(color >> 8); x.col[2] = uint8_t(color); x.col[3] = uint8_t(code); x.mat[0] = uint8_t(rough * 255); x.mat[3] = 255; v.push_back(x); }
    for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) i.push_back(base + k);
}
void MeshData::box(vec3 l, vec3 h, uint32_t color, int code, float rough, float metal, float emis, int faces) {
    size_t s = v.size();
    if (faces & 1) quad({h.x, l.y, h.z}, {h.x, l.y, l.z}, {h.x, h.y, l.z}, {h.x, h.y, h.z}, color, code, rough);
    if (faces & 2) quad({l.x, l.y, l.z}, {l.x, l.y, h.z}, {l.x, h.y, h.z}, {l.x, h.y, l.z}, color, code, rough);
    if (faces & 4) quad({l.x, h.y, h.z}, {h.x, h.y, h.z}, {h.x, h.y, l.z}, {l.x, h.y, l.z}, color, code, rough);
    if (faces & 8) quad({l.x, l.y, l.z}, {h.x, l.y, l.z}, {h.x, l.y, h.z}, {l.x, l.y, h.z}, color, code, rough);
    if (faces & 16) quad({l.x, l.y, h.z}, {h.x, l.y, h.z}, {h.x, h.y, h.z}, {l.x, h.y, h.z}, color, code, rough);
    if (faces & 32) quad({h.x, l.y, l.z}, {l.x, l.y, l.z}, {l.x, h.y, l.z}, {h.x, h.y, l.z}, color, code, rough);
    for (; s < v.size(); s++) { v[s].mat[1] = uint8_t(metal * 255); v[s].mat[2] = uint8_t(emis * 255); }
}

// ---------------------------------------------------------------- setup

// Desktop shaders are 3.3 core; phones are ES 3.0, which needs a version line and default precisions.
#ifdef SM_GLES
static const char* HEADER = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler2DArray;\nprecision highp sampler2DShadow;\nprecision highp sampler2DArrayShadow;\nprecision highp usampler2D;\n";
#else
static const char* HEADER = "#version 330 core\n";
#endif
static uint32_t compile(uint32_t type, const std::string& src, const std::string& name, bool must) {
    uint32_t s = glCreateShader(type); const char* p = src.c_str(); glShaderSource(s, 1, &p, nullptr); glCompileShader(s);
    int ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[4096] = {}; glGetShaderInfoLog(s, sizeof log, nullptr, log); if (must) platform::fatal("Shader " + name + "\n" + log); platform::log("shader refused: " + name + "\n" + log); glDeleteShader(s); return 0; }
    return s;
}
uint32_t gfx::build(const char* vert, const char* frag, const char* both, const char* second, const char* define, bool must) {
    // a missing file is fatal only for the full renderer; the phone one logs it and its shader fails to compile
    auto rd = [must](const std::string& n) { if (n.empty()) return n; std::string t = platform::readFile(platform::assetPath("shaders/" + n)); if (t.empty()) { if (must) platform::fatal("Missing shader: " + n); platform::log("missing shader: " + n); } return t; };
    std::string head = std::string(HEADER) + rd("common.glsl") + define + rd(both);
    uint32_t v = compile(GL_VERTEX_SHADER, head + rd(vert), vert, must); if (!v) return 0;
    uint32_t f = compile(GL_FRAGMENT_SHADER, head + rd(second) + rd(frag), frag, must); if (!f) { glDeleteShader(v); return 0; }
    uint32_t p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p); glDeleteShader(v); glDeleteShader(f);
    int ok; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { char log[4096] = {}; glGetProgramInfoLog(p, sizeof log, nullptr, log); if (must) platform::fatal(std::string("Link ") + frag + "\n" + log); platform::log(std::string("link refused: ") + frag + "\n" + log); return 0; }
    return p;
}
static uint32_t program(const char* vert, const char* frag, bool lighting, const char* define = "") {
    uint32_t p = build(vert, frag, "", lighting ? "lighting.glsl" : "", define, true);
    glUseProgram(p); glUniform1i(glGetUniformLocation(p, "uInsts"), INST_UNIT); glUniform1i(glGetUniformLocation(p, "uBones"), INST_UNIT + 1); glUniform1i(glGetUniformLocation(p, "uIds"), INST_UNIT + 2);
    return p;
}
static void u1i(uint32_t p, const char* n, int v) { glUniform1i(glGetUniformLocation(p, n), v); }
static void u1f(uint32_t p, const char* n, float v) { glUniform1f(glGetUniformLocation(p, n), v); }
static void u2f(uint32_t p, const char* n, float a, float b) { glUniform2f(glGetUniformLocation(p, n), a, b); }
static void u3f(uint32_t p, const char* n, vec3 v) { glUniform3f(glGetUniformLocation(p, n), v.x, v.y, v.z); }
static void u4f(uint32_t p, const char* n, vec4 v) { glUniform4f(glGetUniformLocation(p, n), v.x, v.y, v.z, v.w); }
static void um4(uint32_t p, const char* n, const mat4& m, int count = 1) { glUniformMatrix4fv(glGetUniformLocation(p, n), count, GL_FALSE, m.m); }
void gfx::bind(int unit, uint32_t target, uint32_t tex) { glActiveTexture(GL_TEXTURE0 + uint32_t(unit)); glBindTexture(target, tex); }
uint32_t gfx::texture2D(int w, int h, uint32_t fmt, uint32_t base, uint32_t type, uint32_t filter) {
    uint32_t t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, int(fmt), w, h, 0, base, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, int(filter)); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, int(filter)); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
static void noColour() { GLenum none = GL_NONE; glDrawBuffers(1, &none); glReadBuffer(GL_NONE); }
static uint32_t target(uint32_t color, uint32_t depth) {
    uint32_t f; glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, f);
    if (color) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0); else noColour();
    if (depth) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    return f;
}
bool gfx::whole() { return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE; }
static uint32_t baseOf(uint32_t fmt) { return fmt == GL_RGBA8 || fmt == GL_RGBA16F ? GL_RGBA : GL_RGB; }
static uint32_t typeOf(uint32_t fmt) { return fmt == GL_RGBA8 ? GL_UNSIGNED_BYTE : GL_FLOAT; }
uint32_t gfx::renderbuffer(uint32_t fmt, int w, int h, int samples) {
    uint32_t r; glGenRenderbuffers(1, &r); glBindRenderbuffer(GL_RENDERBUFFER, r);
    if (samples > 1) glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, fmt, w, h); else glRenderbufferStorage(GL_RENDERBUFFER, fmt, w, h);
    return r;
}

bool Renderer::init() {
    // the first GL error of the set-up, and the step that raised it, so a failure says where it came from
    GLenum bad = GL_NO_ERROR; const char* where = "";
    auto check = [&](const char* step) { if (bad == GL_NO_ERROR) if (GLenum e = glGetError()) { bad = e; where = step; } };
    if (lite) {
        phone = std::make_unique<Lite>();
        if (!phone->programs()) { phone.reset(); lite = false; platform::log("the phone renderer was refused, using the full one"); for (int e = 0; e < 16 && glGetError(); e++) {} }
        check("the phone shaders");
    }
    platform::log(lite ? "renderer: phone" : "renderer: full");
    int most = 0; glGetIntegerv(GL_MAX_SAMPLES, &most); maxSamples = most;
    platform::log("samples " + std::to_string(most));
    // models. Indices are stored already offset by each mesh's first vertex, so no draw needs a base vertex.
    std::string raw = platform::readFile(platform::assetPath("models.bin"));
    if (raw.size() < 12 || raw.compare(0, 4, "SMK1")) platform::fatal("assets/models.bin is missing or damaged");
    const char* p = raw.data() + 8; uint32_t n; memcpy(&n, p, 4); p += 4;
    std::vector<Vertex> v; std::vector<uint32_t> idx;
    static_assert(sizeof(Vertex) == 48 && sizeof(Inst) == 80);
    for (uint32_t k = 0; k < n; k++) {
        char name[33] = {}; uint32_t vc, ic; memcpy(name, p, 32); memcpy(&vc, p + 32, 4); memcpy(&ic, p + 36, 4); p += 40;
        if (p + size_t(vc) * 48 + size_t(ic) * 4 > raw.data() + raw.size()) platform::fatal("assets/models.bin is cut short");
        Mesh m; m.base = uint32_t(v.size()); m.first = uint32_t(idx.size()); m.count = ic; m.lo = {1e9f, 1e9f, 1e9f}; m.hi = {-1e9f, -1e9f, -1e9f};
        v.resize(v.size() + vc); memcpy(&v[m.base], p, size_t(vc) * 48); p += size_t(vc) * 48;
        idx.resize(idx.size() + ic); memcpy(&idx[m.first], p, size_t(ic) * 4); p += size_t(ic) * 4;
        for (uint32_t q = m.first; q < m.first + ic; q++) idx[q] += m.base;
        for (uint32_t q = m.base; q < v.size(); q++) { auto& a = v[q].p; m.lo = {std::min(m.lo.x, a[0]), std::min(m.lo.y, a[1]), std::min(m.lo.z, a[2])}; m.hi = {std::max(m.hi.x, a[0]), std::max(m.hi.y, a[1]), std::max(m.hi.z, a[2])}; }
        names[name] = int(meshes.size()); meshes.push_back(m);
    }
    if (lite) phone->buildLevels(meshes, v, idx);
    staticMeshes = meshes.size(); staticV = uint32_t(v.size()); staticI = uint32_t(idx.size());
    glGenVertexArrays(1, &vao); glBindVertexArray(vao);
    uint32_t b[2]; glGenBuffers(2, b); vbo = b[0]; ibo = b[1]; glGenTextures(1, &instTex); glGenTextures(1, &boneTex); glGenTextures(1, &idTex);
    glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, int64_t(staticV + DYN_V) * 48, nullptr, GL_STATIC_DRAW); glBufferSubData(GL_ARRAY_BUFFER, 0, int64_t(staticV) * 48, v.data());
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo); glBufferData(GL_ELEMENT_ARRAY_BUFFER, int64_t(staticI + DYN_I) * 4, nullptr, GL_STATIC_DRAW); glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, 0, int64_t(staticI) * 4, idx.data());
    auto at = [](uint32_t i, int c, uint32_t t, bool norm, size_t off) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, c, t, norm, 48, reinterpret_cast<void*>(off)); };
    at(0, 3, GL_FLOAT, false, 0); at(1, 3, GL_FLOAT, false, 12); at(2, 2, GL_FLOAT, false, 24); at(3, 4, GL_UNSIGNED_BYTE, true, 32); at(4, 4, GL_UNSIGNED_BYTE, true, 36); at(6, 4, GL_UNSIGNED_BYTE, true, 44);
    glEnableVertexAttribArray(5); glVertexAttribIPointer(5, 4, GL_UNSIGNED_BYTE, 48, reinterpret_cast<void*>(size_t(40)));

    // labels
    int w, h; std::vector<uint8_t> px;
    if (!platform::loadImage(platform::assetPath("labels.png"), w, h, px) || w != 4096 || h != 2560) platform::fatal("assets/labels.png is missing or damaged");
    buildFonts(); check("the fonts");
    if (lite) { labels = phone->buildArt(px, w); check("the phone art texture"); }
    else {
        glGenTextures(1, &labels); glBindTexture(GL_TEXTURE_2D_ARRAY, labels); glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, 512, 512, 40, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr); glPixelStorei(GL_UNPACK_ROW_LENGTH, w);
        for (int k = 0; k < 40; k++) glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, k, 512, 512, 1, GL_RGBA, GL_UNSIGNED_BYTE, &px[(size_t(k / 8) * 512 * size_t(w) + size_t(k % 8) * 512) * 4]);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0); glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
        glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
#ifndef SM_GLES
        { for (int e = 0; e < 16 && glGetError(); e++) {} float most = 1; glGetFloatv(0x84FF, &most); if (!glGetError() && most > 1) glTexParameterf(GL_TEXTURE_2D_ARRAY, 0x84FE, std::min(8.f, most)); }
#endif
    }

    pUi = program("ui.vert", "ui.frag", false); pThumb = program("world.vert", "thumb.frag", false); check("the interface shaders");
    if (!lite) {
        pWorld = program("world.vert", "world.frag", true); pDepth = program("world.vert", "depth.frag", false, "\n#define DEPTH_ONLY\n"); pMask = program("world.vert", "mask.frag", false, "\n#define DEPTH_ONLY\n");
        pSky = program("full.vert", "sky.frag", true); pAo = program("full.vert", "ssao.frag", false); pBlur = program("full.vert", "blur.frag", false); pBloom = program("full.vert", "bloom.frag", false); pPost = program("full.vert", "post.frag", false);
        pText = program("text3d.vert", "text3d.frag", true); buildShadows();
    }

    glGenTextures(1, &thumbTex); glBindTexture(GL_TEXTURE_2D_ARRAY, thumbTex); glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, THUMB, THUMB, THUMBS, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &thumbFbo);

    glGenVertexArrays(1, &emptyVao); glGenVertexArrays(1, &textVao); glBindVertexArray(textVao); glGenBuffers(1, &textVbo); glBindBuffer(GL_ARRAY_BUFFER, textVbo);
    auto fa = [](uint32_t i, int c, int stride, size_t off) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, c, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(off)); };
    fa(0, 3, sizeof(TextVertex), 0); fa(1, 2, sizeof(TextVertex), 12); fa(2, 4, sizeof(TextVertex), 20); fa(3, 1, sizeof(TextVertex), 36);
    glGenVertexArrays(1, &uiVao); glBindVertexArray(uiVao); glGenBuffers(1, &uiVbo); glBindBuffer(GL_ARRAY_BUFFER, uiVbo);
    fa(0, 2, sizeof(UiVertex), 0); fa(1, 2, sizeof(UiVertex), 8); for (uint32_t k = 0; k < 4; k++) fa(2 + k, 4, sizeof(UiVertex), 16 + k * 16);
    if (lite) { check("the phone buffers"); phone->buffers(vbo, ibo); } else { glGenQueries(1, &query); glGenQueries(8, stamps); }
    check("the last buffers");
    if (bad != GL_NO_ERROR) platform::log("OpenGL error " + std::to_string(bad) + " during set-up, at " + where);
    if (bad == GL_NO_ERROR) return true;
    // after an error in the phone renderer the game is built again with the full one, not quit
    phoneFailed = lite;
    return false;
}

void Renderer::buildShadows() {
    // Outside the map the shaders answer "lit", so phones need no border colour.
    auto shadowTex = [](uint32_t tgt, int s) { uint32_t t; glGenTextures(1, &t); glBindTexture(tgt, t); if (tgt == GL_TEXTURE_2D_ARRAY) glTexImage3D(tgt, 0, GL_DEPTH_COMPONENT24, s, s, 2, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr); else glTexImage2D(tgt, 0, GL_DEPTH_COMPONENT24, s, s, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        for (uint32_t f : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(tgt, f, GL_LINEAR);
#ifndef SM_GLES
        const float one[] = {1, 1, 1, 1}; glTexParameterfv(tgt, GL_TEXTURE_BORDER_COLOR, one); glTexParameteri(tgt, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER); glTexParameteri(tgt, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
#else
        glTexParameteri(tgt, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(tgt, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
#endif
        glTexParameteri(tgt, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE); return t; };
    sunTex = shadowTex(GL_TEXTURE_2D_ARRAY, SHADOW); topTex = shadowTex(GL_TEXTURE_2D, TOP);
    for (int k = 0; k < 2; k++) { glGenFramebuffers(1, &sunFbo[k]); glBindFramebuffer(GL_FRAMEBUFFER, sunFbo[k]); glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, sunTex, 0, k); noColour(); if (!whole()) platform::fatal("The graphics driver rejected the shadow maps"); }
    topFbo = target(0, topTex); if (!whole()) platform::fatal("The graphics driver rejected the ceiling shadow map");
}

int Renderer::mesh(const std::string& n) const { auto it = names.find(n); if (it == names.end()) platform::fatal("Unknown model: " + n); return it->second; }
void Renderer::resetDynamic() { meshes.resize(staticMeshes); dynV = dynI = 0; if (lite) phone->models.resize(staticMeshes); }
int Renderer::addDynamic(const MeshData& d) {
    if (dynV + d.v.size() > DYN_V || dynI + d.i.size() > DYN_I) platform::fatal("Too much shop geometry");
    Mesh m; m.base = staticV + dynV; m.first = staticI + dynI; m.count = uint32_t(d.i.size()); m.lo = {1e9f, 1e9f, 1e9f}; m.hi = {-1e9f, -1e9f, -1e9f};
    for (auto& v : d.v) { m.lo = {std::min(m.lo.x, v.p[0]), std::min(m.lo.y, v.p[1]), std::min(m.lo.z, v.p[2])}; m.hi = {std::max(m.hi.x, v.p[0]), std::max(m.hi.y, v.p[1]), std::max(m.hi.z, v.p[2])}; }
    std::vector<uint32_t> idx(d.i); for (auto& k : idx) k += m.base;
    glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferSubData(GL_ARRAY_BUFFER, int64_t(m.base) * 48, int64_t(d.v.size()) * 48, d.v.data());
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo); glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, int64_t(m.first) * 4, int64_t(idx.size()) * 4, idx.data());
    dynV += uint32_t(d.v.size()); dynI += uint32_t(d.i.size()); meshes.push_back(m); if (lite) phone->add(m);
    return int(meshes.size()) - 1;
}

// Exact squared distance along one line (Felzenszwalb and Huttenlocher).
static void edt(float* f, int n, int stride) {
    std::vector<float> d(size_t(n), 0.f), z(size_t(n) + 1); std::vector<int> v(size_t(n), 0); int k = 0; z[0] = -1e20f; z[1] = 1e20f;
    auto F = [&](int i) { return f[i * stride]; };
    for (int q = 1; q < n; q++) { float s; do { int r = v[size_t(k)]; s = (F(q) + q * q - F(r) - r * r) / (2.f * q - 2 * r); } while (s <= z[size_t(k)] && --k >= 0); k++; v[size_t(k)] = q; z[size_t(k)] = s; z[size_t(k) + 1] = 1e20f; }
    k = 0; for (int q = 0; q < n; q++) { while (z[size_t(k) + 1] < q) k++; int r = v[size_t(k)]; d[size_t(q)] = float((q - r) * (q - r)) + F(r); }
    for (int q = 0; q < n; q++) f[q * stride] = d[size_t(q)];
}

void Renderer::buildFonts() {
    constexpr int UP = 4; std::vector<uint8_t> atlas(ATLAS * ATLAS, 0); int cx = 1, cy = 1, rowH = 0;
    const wchar_t* faces[] = {L"Bahnschrift", L"Bahnschrift", L"Georgia"}; const int weights[] = {400, 700, 700};
    for (int f = 0; f < FONT_N; f++) {
        auto face = platform::openFont(faces[f], weights[f], EM * UP); float s = 1.f / (EM * UP);
        for (uint32_t c = 32; c < 127; c++) {
            auto g = platform::glyph(face, c); Glyph& out = glyphs[size_t(f)][c]; out = {}; out.adv = g.advance * s;
            if (!g.w) continue;
            int w = (g.w + UP - 1) / UP + SPREAD * 2, h = (g.h + UP - 1) / UP + SPREAD * 2, W = w * UP, H = h * UP;
            std::vector<float> in(size_t(W * H), 1e12f), ex(size_t(W * H), 0.f);
            for (int y = 0; y < g.h; y++) for (int x = 0; x < g.w; x++) if (g.on[size_t(y * g.w + x)]) { size_t k = size_t((y + SPREAD * UP) * W + x + SPREAD * UP); in[k] = 0; ex[k] = 1e12f; }
            for (auto* a : {&in, &ex}) { for (int x = 0; x < W; x++) edt(a->data() + x, H, W); for (int y = 0; y < H; y++) edt(a->data() + y * W, W, 1); }
            if (cx + w >= ATLAS) { cx = 1; cy += rowH + 1; rowH = 0; }
            if (cy + h >= ATLAS) platform::fatal("Font atlas is full");
            for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { size_t k = size_t((y * UP + UP / 2) * W + x * UP + UP / 2); float d = (std::sqrt(ex[k]) - std::sqrt(in[k])) / UP; atlas[size_t((cy + y) * ATLAS + cx + x)] = uint8_t(clampv(.5f + d / (2 * SPREAD), 0.f, 1.f) * 255); }
            float x0 = float(g.ox - SPREAD * UP) * s, y0 = (face.ascent - float(g.oy) - SPREAD * UP) * s;
            out.u0 = float(cx) / ATLAS; out.v0 = float(cy) / ATLAS; out.u1 = float(cx + w) / ATLAS; out.v1 = float(cy + h) / ATLAS; out.x0 = x0; out.y0 = y0; out.x1 = x0 + W * s; out.y1 = y0 + H * s;
            cx += w + 1; rowH = std::max(rowH, h);
        }
        platform::closeFont(face);
    }
    glGenTextures(1, &fontTex); glBindTexture(GL_TEXTURE_2D, fontTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // the atlas is made with its pixels in one call, not an empty allocation first (that call failed on the phone renderer's set-up)
    glGenTextures(1, &fontTex); glBindTexture(GL_TEXTURE_2D, fontTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ATLAS, ATLAS, 0, GL_RED, GL_UNSIGNED_BYTE, atlas.data()); glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glGenerateMipmap(GL_TEXTURE_2D); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
}

void Renderer::buildTargets(int w, int h) {
    int W = std::max(64, int(w * quality.scale)), H = std::max(64, int(h * quality.scale));
    if (W == rw && H == rh && quality.msaa == builtMsaa) return;
    auto kill = [](uint32_t& t) { if (t) glDeleteTextures(1, &t); t = 0; }; auto killF = [](uint32_t& f) { if (f) glDeleteFramebuffers(1, &f); f = 0; };
    auto killR = [](uint32_t& r) { if (r) glDeleteRenderbuffers(1, &r); r = 0; };
    for (auto* t : {&hdrCol, &hdrDepth, &maskTex, &aoTex[0], &aoTex[1]}) kill(*t);
    killR(msCol); killR(msDepth);
    for (auto& t : bloomTex) kill(t);
    for (auto* f : {&msFbo, &hdrFbo, &maskFbo, &aoFbo[0], &aoFbo[1]}) killF(*f);
    for (auto& f : bloomFbo) killF(f);
    rw = W; rh = H; builtMsaa = quality.msaa;
    // the first colour format the driver can draw into: R11F, then RGBA16F, then plain RGBA8
    for (;;) {
        hdrCol = texture2D(W, H, hdrFormat, baseOf(hdrFormat), typeOf(hdrFormat), GL_LINEAR); hdrDepth = texture2D(W, H, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST); hdrFbo = target(hdrCol, hdrDepth);
        if (whole()) break;
        if (hdrFormat == GL_RGBA8) platform::fatal("The graphics driver rejected the render targets");
        kill(hdrCol); kill(hdrDepth); killF(hdrFbo); hdrFormat = hdrFormat == 0x8C3A ? GL_RGBA16F : GL_RGBA8; platform::log("colour format refused, trying format " + std::to_string(hdrFormat));
    }
    if (int n = std::min(builtMsaa, maxSamples); n > 1) {
        for (int e = 0; e < 16 && glGetError(); e++) {}
        msCol = renderbuffer(hdrFormat, W, H, n); msDepth = renderbuffer(GL_DEPTH_COMPONENT24, W, H, n);
        glGenFramebuffers(1, &msFbo); glBindFramebuffer(GL_FRAMEBUFFER, msFbo); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msCol); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, msDepth);
        bool good = whole() && !glGetError();
        if (good) { glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, hdrFbo); glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST); good = !glGetError(); }
        if (!good) { killF(msFbo); killR(msCol); killR(msDepth); maxSamples = 1; platform::log("edge smoothing refused, drawing without it"); }
    }
    maskTex = texture2D(W, H, GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR); maskFbo = target(maskTex, hdrDepth);
    for (int k = 0; k < 2; k++) { aoTex[k] = texture2D(W / 2, H / 2, GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_LINEAR); aoFbo[k] = target(aoTex[k], 0); }
    for (int k = 0; k < 6; k++) { bloomTex[k] = texture2D(std::max(1, W >> (k + 1)), std::max(1, H >> (k + 1)), hdrFormat, baseOf(hdrFormat), typeOf(hdrFormat), GL_LINEAR); bloomFbo[k] = target(bloomTex[k], 0); }
    platform::log("drawing at " + std::to_string(W) + "x" + std::to_string(H) + (msFbo ? ", smoothed" : ""));
}

// ---------------------------------------------------------------- drawing

void Renderer::begin(int w, int h) { winW = w; winH = h; textV.clear(); uiV.clear(); uiNoClip(); if (!lite) buildTargets(w, h); }

// Lists what a view can see. Every view is listed before anything is drawn, so the lists reach the card in one upload.
Renderer::Batch Renderer::cull(const std::vector<Inst>& insts, const std::vector<int>& mesh, size_t from, size_t to, const mat4& c) {
    static std::vector<std::pair<int, uint32_t>> vis; vis.clear(); Batch b{cmds.size(), cmds.size()};
    for (size_t k = from; k < to; k++) {
        const Mesh& m = meshes[size_t(mesh[k])]; const float* r = insts[k].m; vec3 mid = (m.lo + m.hi) * .5f, ext = (m.hi - m.lo) * .5f;
        vec3 p{r[0] * mid.x + r[1] * mid.y + r[2] * mid.z + r[3], r[4] * mid.x + r[5] * mid.y + r[6] * mid.z + r[7], r[8] * mid.x + r[9] * mid.y + r[10] * mid.z + r[11]};
        vec3 e{std::fabs(r[0]) * ext.x + std::fabs(r[1]) * ext.y + std::fabs(r[2]) * ext.z, std::fabs(r[4]) * ext.x + std::fabs(r[5]) * ext.y + std::fabs(r[6]) * ext.z, std::fabs(r[8]) * ext.x + std::fabs(r[9]) * ext.y + std::fabs(r[10]) * ext.z};
        if (insts[k].bone >= 0) e = e + vec3{.6f, .4f, .6f};
        bool out = false;
        for (int a = 0; a < 3 && !out; a++) for (float s : {1.f, -1.f}) {
            if (a == 2 && s < 0) continue;  // keep casters in front of a shadow camera
            float A = c.m[3] + s * c.m[a], B = c.m[7] + s * c.m[4 + a], C = c.m[11] + s * c.m[8 + a], D = c.m[15] + s * c.m[12 + a];
            if (A * p.x + B * p.y + C * p.z + D + std::fabs(A) * e.x + std::fabs(B) * e.y + std::fabs(C) * e.z < 0) { out = true; break; }
        }
        if (!out) vis.push_back({mesh[k], uint32_t(k)});
    }
    std::sort(vis.begin(), vis.end()); int last = -1;
    for (auto& [m, k] : vis) {
        const Mesh& q = meshes[size_t(m)];
        if (m != last) { cmds.push_back({q.count, 0, q.first, uint32_t(ids.size())}); last = m; }
        cmds.back().instances++; ids.push_back(k); tris += q.count / 3;
    }
    drawn += int(vis.size()); b.to = cmds.size(); calls += int(b.to - b.from);
    return b;
}

// Instances, bones and the visible list are read with texelFetch from plain 2D textures, which every GLES 3.0 driver has.
static void dataTexture(uint32_t tex, int unit, uint32_t internal, uint32_t base, uint32_t type, const void* src, size_t bytes, size_t texel) {
    static std::vector<uint8_t> scratch;
    size_t rows = std::max<size_t>(1, (bytes / texel + DATA_W - 1) / DATA_W);
    scratch.assign(rows * DATA_W * texel, 0); if (bytes) memcpy(scratch.data(), src, bytes);
    glActiveTexture(GL_TEXTURE0 + uint32_t(unit)); glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, int(internal), DATA_W, int(rows), 0, base, type, scratch.data());
}
void Renderer::send(const std::vector<Inst>& insts, const std::vector<vec4>& bones) {
    dataTexture(instTex, INST_UNIT, GL_RGBA32F, GL_RGBA, GL_FLOAT, insts.data(), insts.size() * sizeof(Inst), 16);
    dataTexture(boneTex, INST_UNIT + 1, GL_RGBA32F, GL_RGBA, GL_FLOAT, bones.data(), bones.size() * sizeof(vec4), 16);
    dataTexture(idTex, INST_UNIT + 2, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, ids.data(), ids.size() * 4, 4);
    glActiveTexture(GL_TEXTURE0);
}
void Renderer::run(uint32_t p, Batch b) {
    glBindVertexArray(vao); int at = glGetUniformLocation(p, "uFirst");
    for (size_t k = b.from; k < b.to; k++) { const Command& c = cmds[k]; glUniform1i(at, int(c.firstId)); glDrawElementsInstanced(GL_TRIANGLES, int(c.count), GL_UNSIGNED_INT, reinterpret_cast<void*>(size_t(c.first) * 4), int(c.instances)); }
}

void Renderer::lightUniforms(uint32_t p, const Lighting& l, const Camera& c, float t) {
    glUseProgram(p); um4(p, "uVP", vp); u3f(p, "uEye", c.pos); u3f(p, "uSunDir", l.sunDir); u3f(p, "uSunCol", l.sunCol); u3f(p, "uSkyTop", l.skyTop); u3f(p, "uSkyLow", l.skyLow); u3f(p, "uFog", l.fog);
    u1f(p, "uView", viewEnd); u1f(p, "uTime", t); u1f(p, "uNight", l.night); u1f(p, "uShopLight", l.shop); u4f(p, "uShop", {l.shopSize.x, l.shopSize.z, l.shopSize.y, 0});
    glUniformMatrix4fv(glGetUniformLocation(p, "uSunVP"), 2, GL_FALSE, sunVP[0].m); um4(p, "uTopVP", topVP); u4f(p, "uBeam", l.beam); u4f(p, "uBeamDir", l.beamDir);
    vec4 lamps[12]; auto closest = l.lamps; std::sort(closest.begin(), closest.end(), [&](vec4 a, vec4 b) { return std::hypot(a.x - c.pos.x, a.z - c.pos.z) < std::hypot(b.x - c.pos.x, b.z - c.pos.z); });
    for (size_t k = 0; k < 12 && k < closest.size(); k++) lamps[k] = closest[k];
    glUniform4fv(glGetUniformLocation(p, "uLamps"), 12, &lamps[0].x);
    u1i(p, "uLabels", 0); u1i(p, "uSunMap", 1); u1i(p, "uTopMap", 2); u1i(p, "uFont", 3); u1f(p, "uAlpha", 1);
    bind(0, GL_TEXTURE_2D_ARRAY, labels); bind(1, GL_TEXTURE_2D_ARRAY, sunTex); bind(2, GL_TEXTURE_2D, topTex); bind(3, GL_TEXTURE_2D, fontTex);
}

void Renderer::text3d(const std::string& s, const mat4& m, float size, uint32_t color, FontId f, float glow, float maxW, float alpha) {
    float w = textWidth(s, size, f); if (maxW > 0 && w > maxW) { size *= maxW / w; w = maxW; }
    float x = -w / 2; vec4 c{float(color >> 16 & 255) / 255, float(color >> 8 & 255) / 255, float(color & 255) / 255, alpha};
    for (char ch : s) {
        const Glyph& g = glyphs[f][size_t(ch & 127)];
        if (g.u1 > 0) {
            TextVertex q[4]; const float X[4] = {g.x0, g.x1, g.x1, g.x0}, Y[4] = {g.y0, g.y0, g.y1, g.y1}, U[4] = {g.u0, g.u1, g.u1, g.u0}, V[4] = {g.v0, g.v0, g.v1, g.v1};
            for (int k = 0; k < 4; k++) { vec3 p = xform(m, {x + X[k] * size, (.62f - Y[k]) * size, 0}); q[k] = {{p.x, p.y, p.z}, {U[k], V[k]}, {c.x, c.y, c.z, c.w}, glow}; }
            for (int k : {0, 1, 2, 0, 2, 3}) textV.push_back(q[k]);
        }
        x += g.adv * size;
    }
}

void Renderer::frame(DrawList& L, const Camera& cam, const Lighting& light, const View& seen, float time) {
    drawn = calls = 0; tris = 0; viewEnd = seen.fogEnd;
    if (lite) { frameLite(L, cam, light, seen, time); return; }
#ifndef SM_GLES
    if (queryBusy) { uint64_t done = 0, ns = 0; glGetQueryObjectui64v(query, GL_QUERY_RESULT_AVAILABLE, &done); if (done) { glGetQueryObjectui64v(query, GL_QUERY_RESULT, &ns); gpuMs = gpuMs ? gpuMs * .9 + double(ns) * 1e-7 : double(ns) * 1e-6; queryBusy = false; } }
    bool timing = !queryBusy; if (timing) glBeginQuery(GL_TIME_ELAPSED, query);
#else
    bool timing = false;  // phones time the frame on the CPU instead, in the game loop
#endif

    std::vector<Inst> insts; std::vector<int> mesh; size_t cast = L.opaque.size(), cut[5] = {}; int part = 0;
    size_t others = cast + L.glass.size() + L.marked.size() + L.ghost.size(), room = TEXEL_CAP / 5;  // the oldest drivers cap the list; far-off goods would go first
    if (others + L.small.size() > room) { std::sort(L.small.begin(), L.small.end(), [&](const DrawItem& a, const DrawItem& b) { auto d = [&](const DrawItem& i) { return std::hypot(i.inst.m[3] - cam.pos.x, i.inst.m[11] - cam.pos.z); }; return d(a) < d(b); }); L.small.resize(room > others ? room - others : 0); }
    L.opaque.insert(L.opaque.end(), L.small.begin(), L.small.end());
    for (auto* v : {&L.opaque, &L.glass, &L.marked, &L.ghost}) { for (auto& d : *v) { insts.push_back(d.inst); mesh.push_back(d.mesh); } cut[++part] = insts.size(); }
    vec3 dir = lookDir(cam.yaw, cam.pitch); float asp = float(winW) / winH;
    mat4 proj = perspective(cam.fov, asp, .06f, 600), view = lookAt(cam.pos, dir, {0, 1, 0}); vp = proj * view;

    // decide what each view sees
    if (seen.front != shadowFront || seen.indoors != shadowIndoors) { shadowTurn = 0; shadowFront = seen.front; shadowIndoors = seen.indoors; }  // what casts shadows changed, so every map is drawn again
    shadowTurn++;  // near shadows every frame; the far map and the ceiling map take turns
    bool sun = light.sunCol.x + light.sunCol.y > .01f, nearShop = cam.pos.z > -16 && cam.pos.x > -25 && cam.pos.x < 45, doSun[2] = {true, shadowTurn <= 2 || shadowTurn % 2 == 0}, doTop = shadowTurn <= 2 || shadowTurn % 2 == 1;
    cmds.clear(); ids.clear(); Batch bSun[2], bTop;
    for (int k = 0; k < 2; k++) if (doSun[k]) {
        float R = k ? 58.f : 13.f; vec3 mid = cam.pos + vec3{dir.x, 0, dir.z} * (R * .62f); mid.y = k ? 4.f : 1.f;
        mat4 v = lookAt({}, light.sunDir * -1, {0, 1, 0}); vec3 q = xform(v, mid); float tx = 2 * R / SHADOW; q.x = std::floor(q.x / tx) * tx; q.y = std::floor(q.y / tx) * tx;  // snapped so edges do not crawl
        sunVP[k] = ortho(q.x - R, q.x + R, q.y - R, q.y + R, -q.z - 60, -q.z + 50) * v; if (sun) bSun[k] = cull(insts, mesh, 0, cast, sunVP[k]);
    }
    if (doTop) {  // looking straight down from just under the shop ceiling
        mat4 v = lookAt({light.shopSize.x / 2, light.shopSize.y - .82f, light.shopSize.z / 2}, {0, -1, 0}, {0, 0, 1}); float R = std::max(light.shopSize.x, light.shopSize.z) / 2 + .3f; topVP = ortho(-R, R, -R, R, .0f, light.shopSize.y + .2f) * v;
        if (nearShop) bTop = cull(insts, mesh, 0, cast, topVP);
    }
    Batch bBig = cull(insts, mesh, 0, cast, vp), bSolid = cull(insts, mesh, 0, cut[1], vp), bGlass = cull(insts, mesh, cut[1], cut[2], vp), bMark = cull(insts, mesh, cut[2], cut[3], vp), bGhost = cull(insts, mesh, cut[3], cut[4], vp);
    send(insts, L.bones);

    int stamp = 0; auto mark = [&] {
#ifndef SM_GLES
        if (profile) glQueryCounter(stamps[stamp++], GL_TIMESTAMP);
#endif
    }; mark();
    // shadows
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.6f, 3.f); glDisable(GL_CULL_FACE); glUseProgram(pDepth);
    for (int k = 0; k < 2; k++) if (doSun[k]) { glBindFramebuffer(GL_FRAMEBUFFER, sunFbo[k]); glViewport(0, 0, SHADOW, SHADOW); glClear(GL_DEPTH_BUFFER_BIT); um4(pDepth, "uVP", sunVP[k]); run(pDepth, bSun[k]); }
    if (doTop) { glBindFramebuffer(GL_FRAMEBUFFER, topFbo); glViewport(0, 0, TOP, TOP); glClear(GL_DEPTH_BUFFER_BIT); um4(pDepth, "uVP", topVP); run(pDepth, bTop); }
    glDisable(GL_POLYGON_OFFSET_FILL); mark();

    // colour
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo ? msFbo : hdrFbo); glViewport(0, 0, rw, rh); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);

    // the big things go in depth-only first, so nothing hidden behind them is ever lit; set back a hair, since drivers may round the two passes differently
    if (prepass && !safe) { glColorMask(0, 0, 0, 0); glUseProgram(pDepth); um4(pDepth, "uVP", vp); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.f, 2.f); run(pDepth, bBig); glDisable(GL_POLYGON_OFFSET_FILL); glColorMask(1, 1, 1, 1); glDepthFunc(GL_LEQUAL); } mark();
    lightUniforms(pWorld, light, cam, time); run(pWorld, bSolid); mark();
    glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); lightUniforms(pSky, light, cam, time); um4(pSky, "uInvVP", inverse(vp)); glBindVertexArray(emptyVao); glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDisable(GL_CULL_FACE);
    if (!textV.empty()) { lightUniforms(pText, light, cam, time); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.f, -2.f); glBindVertexArray(textVao); glBindBuffer(GL_ARRAY_BUFFER, textVbo); glBufferData(GL_ARRAY_BUFFER, int64_t(textV.size() * sizeof(TextVertex)), textV.data(), GL_STREAM_DRAW); glDrawArrays(GL_TRIANGLES, 0, int(textV.size())); glDisable(GL_POLYGON_OFFSET_FILL); }
    lightUniforms(pWorld, light, cam, time); u1f(pWorld, "uAlpha", .10f); run(pWorld, bGlass); glDepthMask(GL_TRUE); run(pWorld, bGhost); glDisable(GL_BLEND);
    if (msFbo) { glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, hdrFbo); glBlitFramebuffer(0, 0, rw, rh, 0, 0, rw, rh, GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST); }

    mark();
    // outline mask for whatever the player is aiming at
    glBindFramebuffer(GL_FRAMEBUFFER, maskFbo); glDepthMask(GL_FALSE); glClear(GL_COLOR_BUFFER_BIT);
    if (cut[3] > cut[2]) { glUseProgram(pMask); um4(pMask, "uVP", vp); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-2.f, -8.f); run(pMask, bMark); glDisable(GL_POLYGON_OFFSET_FILL); }

    glDisable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glBindVertexArray(emptyVao);
    auto pass = [&](uint32_t fbo, int w, int h) { glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, w, h); glDrawArrays(GL_TRIANGLES, 0, 3); };
    if (quality.ao) {
        glUseProgram(pAo); u1i(pAo, "uDepth", 0); um4(pAo, "uProj", proj); um4(pAo, "uInvProj", inverse(proj)); bind(0, GL_TEXTURE_2D, hdrDepth); pass(aoFbo[0], rw / 2, rh / 2);
        glUseProgram(pBlur); u1i(pBlur, "uTex", 0); u1i(pBlur, "uDepth", 1); u2f(pBlur, "uNF", .06f, 600); bind(1, GL_TEXTURE_2D, hdrDepth);
        u2f(pBlur, "uDir", 2.f / rw, 0); bind(0, GL_TEXTURE_2D, aoTex[0]); pass(aoFbo[1], rw / 2, rh / 2); u2f(pBlur, "uDir", 0, 2.f / rh); bind(0, GL_TEXTURE_2D, aoTex[1]); pass(aoFbo[0], rw / 2, rh / 2);
    } else { glBindFramebuffer(GL_FRAMEBUFFER, aoFbo[0]); glClearColor(1, 1, 1, 1); glClear(GL_COLOR_BUFFER_BIT); }
    mark();
    glUseProgram(pBloom); u1i(pBloom, "uTex", 0); if (safe) { glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo[0]); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); } else {
    for (int k = 0; k < 6; k++) { int w = std::max(1, rw >> (k + 1)), h = std::max(1, rh >> (k + 1)); u1f(pBloom, "uMode", k ? 1.f : 0.f); u2f(pBloom, "uPx", .5f / w, .5f / h); bind(0, GL_TEXTURE_2D, k ? bloomTex[k - 1] : hdrCol); pass(bloomFbo[k], w, h); }
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE); u1f(pBloom, "uMode", 2);
    for (int k = 4; k >= 0; k--) { int w = std::max(1, rw >> (k + 1)), h = std::max(1, rh >> (k + 1)); u2f(pBloom, "uPx", 1.f / std::max(1, rw >> (k + 2)), 1.f / std::max(1, rh >> (k + 2))); bind(0, GL_TEXTURE_2D, bloomTex[k + 1]); pass(bloomFbo[k], w, h); } }
    glDisable(GL_BLEND);
    glUseProgram(pPost); u1i(pPost, "uTex", 0); u1i(pPost, "uAo", 1); u1i(pPost, "uBloom", 2); u1i(pPost, "uMask", 3); u1f(pPost, "uExposure", light.exposure); u1f(pPost, "uFade", light.fade); u1f(pPost, "uSat", light.sat); u2f(pPost, "uPx", 1.f / winW, 1.f / winH);
    bind(0, GL_TEXTURE_2D, hdrCol); bind(1, GL_TEXTURE_2D, aoTex[0]); bind(2, GL_TEXTURE_2D, bloomTex[0]); bind(3, GL_TEXTURE_2D, maskTex); pass(0, winW, winH); mark();
#ifndef SM_GLES
    if (profile) { for (int k = 0; k < stamp - 1; k++) { uint64_t t[2]; glGetQueryObjectui64v(stamps[k], GL_QUERY_RESULT, &t[0]); glGetQueryObjectui64v(stamps[k + 1], GL_QUERY_RESULT, &t[1]); passMs[k] = passMs[k] * .9 + double(t[1] - t[0]) * 1e-7; } }
    if (timing) { glEndQuery(GL_TIME_ELAPSED); queryBusy = true; }
#endif
    (void)timing;
    if (reports < 8) for (uint32_t e; reports < 8 && (e = glGetError()); reports++) platform::log("OpenGL error " + std::to_string(e) + " while drawing");
}

void Renderer::renderThumb(int slot, const std::vector<DrawItem>& items, vec3 lo, vec3 hi, float yaw, float pitch, const std::vector<vec4>& bones) {
    if (slot < 0 || slot >= THUMBS) return;
    constexpr int S = THUMB * 3; uint32_t col = texture2D(S, S, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR), dep = texture2D(S, S, GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_NEAREST), fbo = target(col, dep);
    std::vector<Inst> in; std::vector<int> me; for (auto& d : items) { in.push_back(d.inst); me.push_back(d.mesh); }
    vec3 mid = (lo + hi) * .5f, d = lookDir(yaw, pitch); mat4 v = lookAt(mid - d * 20, d, {0, 1, 0}); float ex = 0, ey = 0;
    for (int k = 0; k < 8; k++) { vec3 q = xform(v, {k & 1 ? lo.x : hi.x, k & 2 ? lo.y : hi.y, k & 4 ? lo.z : hi.z}); ex = std::max(ex, std::fabs(q.x)); ey = std::max(ey, std::fabs(q.y)); }
    float R = std::max(ex, ey) * 1.08f; mat4 m = ortho(-R, R, -R, R, .1f, 60) * v; cmds.clear(); ids.clear(); Batch seen = cull(in, me, 0, in.size(), m); send(in, bones);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, S, S); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LESS); glDepthMask(GL_TRUE); glDisable(GL_BLEND); glEnable(GL_CULL_FACE); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(pThumb); um4(pThumb, "uVP", m); u3f(pThumb, "uEye", mid - d * 20); u1i(pThumb, "uLabels", 0); bind(0, GL_TEXTURE_2D_ARRAY, labels); run(pThumb, seen);
    // shrink on the CPU so edges come out smooth with straight alpha
    std::vector<uint8_t> big(S * S * 4), out(THUMB * THUMB * 4); glReadPixels(0, 0, S, S, GL_RGBA, GL_UNSIGNED_BYTE, big.data());
    for (int y = 0; y < THUMB; y++) for (int x = 0; x < THUMB; x++) { int s[4] = {}; for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) { const uint8_t* q = &big[size_t(((THUMB - 1 - y) * 3 + j) * S + x * 3 + i) * 4]; if (q[3]) { for (int c = 0; c < 3; c++) s[c] += q[c]; s[3]++; } } uint8_t* o = &out[size_t(y * THUMB + x) * 4]; for (int c = 0; c < 3; c++) o[c] = uint8_t(s[3] ? s[c] / s[3] : 0); o[3] = uint8_t(s[3] * 255 / 9); }
    glBindTexture(GL_TEXTURE_2D_ARRAY, thumbTex); glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, slot, THUMB, THUMB, 1, GL_RGBA, GL_UNSIGNED_BYTE, out.data());
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &fbo); glDeleteTextures(1, &col); glDeleteTextures(1, &dep);
}

// ---------------------------------------------------------------- 2D

float Renderer::textWidth(const std::string& s, float size, FontId f) const { float w = 0; for (char c : s) w += glyphs[f][size_t(c & 127)].adv; return w * size; }
static void push(std::vector<UiVertex>& v, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, vec4 c, const float (&box)[4], const float (&clip)[4], const float (&mode)[4]) {
    UiVertex q[4]; const float X[4] = {x0, x1, x1, x0}, Y[4] = {y0, y0, y1, y1}, U[4] = {u0, u1, u1, u0}, V[4] = {v0, v0, v1, v1};
    for (int k = 0; k < 4; k++) { q[k] = {X[k], Y[k], U[k], V[k], {c.x, c.y, c.z, c.w}, {}, {}, {}}; memcpy(q[k].box, box, 16); memcpy(q[k].clip, clip, 16); memcpy(q[k].mode, mode, 16); }
    for (int k : {0, 1, 2, 0, 2, 3}) v.push_back(q[k]);
}
void Renderer::uiRect(float x, float y, float w, float h, vec4 c, float r, float border, float blur) { float p = blur + 1; push(uiV, x - p, y - p, x + w + p, y + h + p, 0, 0, 0, 0, c, {x + w / 2, y + h / 2, w / 2, h / 2}, clip, {0, std::min(r, std::min(w, h) / 2), blur, border}); }
void Renderer::uiText(const std::string& s, float x, float y, float size, vec4 c, FontId f) {
    for (char ch : s) { const Glyph& g = glyphs[f][size_t(ch & 127)]; if (g.u1 > 0) push(uiV, x + g.x0 * size, y + g.y0 * size, x + g.x1 * size, y + g.y1 * size, g.u0, g.v0, g.u1, g.v1, c, {}, clip, {1, 0, 0, 0}); x += g.adv * size; }
}
void Renderer::uiThumb(int slot, float x, float y, float w, float h, vec4 c) { push(uiV, x, y, x + w, y + h, 0, 0, 1, 1, c, {}, clip, {2, float(slot), 0, 0}); }
void Renderer::flushUi() {
    if (uiV.empty()) return;
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, winW, winH); glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(pUi); u2f(pUi, "uSize", float(winW), float(winH)); u1i(pUi, "uFont", 0); u1i(pUi, "uThumbs", 1); bind(0, GL_TEXTURE_2D, fontTex); bind(1, GL_TEXTURE_2D_ARRAY, thumbTex);
    glBindVertexArray(uiVao); glBindBuffer(GL_ARRAY_BUFFER, uiVbo); glBufferData(GL_ARRAY_BUFFER, int64_t(uiV.size() * sizeof(UiVertex)), uiV.data(), GL_STREAM_DRAW); glDrawArrays(GL_TRIANGLES, 0, int(uiV.size())); glDisable(GL_BLEND); uiV.clear();
}

bool Renderer::saveImage(const std::string& path) {
    std::vector<uint8_t> px(size_t(winW) * size_t(winH) * 3); glBindFramebuffer(GL_FRAMEBUFFER, 0); glReadBuffer(GL_BACK); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, winW, winH, GL_RGB, GL_UNSIGNED_BYTE, px.data());
    FILE* f = fopen(path.c_str(), "wb"); if (!f) return false; fprintf(f, "P6\n%d %d\n255\n", winW, winH);
    for (int y = winH - 1; y >= 0; y--) fwrite(&px[size_t(y) * size_t(winW) * 3], 1, size_t(winW) * 3, f);
    return fclose(f) == 0;
}
