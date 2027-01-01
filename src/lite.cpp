#include "lite.h"

#include <unordered_map>
#include <unordered_set>

#include "gfx.h"
#ifdef SM_GLES
#include <EGL/egl.h>
#include <GLES2/gl2ext.h>
#endif

using namespace gfx;

constexpr int ART = 512, LAYERS = 52, LABELS = 40, MIPS = 10;
constexpr uint32_t ART_UNIT = 0, BONE_UNIT = 1, FONT_UNIT = 2;

// The values every shader of a frame shares, laid out as in lite.glsl.
struct FrameBlock { mat4 vp, inv; vec4 eye, sunDir, sunCol, skyTop, skyLow, fog, shop, beam, beamDir, lamps[8]; };
static_assert(sizeof(FrameBlock) == 2 * 64 + 17 * 16);

Renderer::Renderer() = default;
Renderer::~Renderer() = default;

// ---------------------------------------------------------------- setting up

bool Renderer::Lite::programs() {
    auto make = [](const char* vert, const char* frag, const char* define, bool world = true) {
        uint32_t p = build(vert, frag, world ? "lite.glsl" : "", "", define, false); if (!p) return p;
        glUseProgram(p);
        uint32_t block = glGetUniformBlockIndex(p, "Frame"); if (block != GL_INVALID_INDEX) glUniformBlockBinding(p, block, 0);
        glUniform1i(glGetUniformLocation(p, "uArt"), int(ART_UNIT)); glUniform1i(glGetUniformLocation(p, "uBones"), int(BONE_UNIT)); glUniform1i(glGetUniformLocation(p, "uFont"), int(FONT_UNIT)); glUniform1i(glGetUniformLocation(p, "uPicture"), 0);
        return p;
    };
    const char* surface = "\n#define SURFACE\n";
    return (pWorld = make("lite.vert", "lite.frag", "")) && (pSkin = make("lite.vert", "lite.frag", "\n#define SKIN\n")) && (pSea = make("lite.vert", "lite_sea.frag", surface)) &&
           (pGlass = make("lite.vert", "lite_glass.frag", surface)) && (pMark = make("lite.vert", "lite_mark.frag", surface)) && (pShadow = make("lite.vert", "lite_shadow.frag", surface)) &&
           (pSky = make("lite_sky.vert", "lite_sky.frag", "")) && (pText = make("lite_text.vert", "lite_text.frag", "")) && (pShow = make("full.vert", "lite_show.frag", "", false));
}

void Renderer::Lite::add(const Mesh& m) {
    Model o; o.mid = (m.lo + m.hi) * .5f; o.half = (m.hi - m.lo) * .5f;
    for (auto& l : o.level) l = {m.first, m.count};
    models.push_back(o);
}

// Makes a coarser copy of a model: every vertex in a grid cell moves to the cell's average place, and the triangles that
// fall flat are dropped. Corners that share a place always move together, so no cracks open.
static uint32_t merge(std::vector<Vertex>& v, std::vector<uint32_t>& idx, uint32_t first, uint32_t count, vec3 lo, float cell) {
    struct Place { vec3 sum; float n = 0; uint32_t model = 0; };
    struct Corner { uint32_t place, model; vec3 nor; float u = 0, t = 0, n = 0; };
    std::vector<Place> places; std::vector<Corner> corners; std::vector<uint32_t> tri; tri.reserve(count);
    std::unordered_map<uint32_t, uint32_t> placeOf; std::unordered_map<uint64_t, uint32_t> cornerOf; std::unordered_map<uint32_t, uint32_t> done;
    for (uint32_t k = first; k < first + count; k++) {
        auto [known, fresh] = done.try_emplace(idx[k], 0);
        if (fresh) {
            const Vertex& a = v[idx[k]]; auto at = [&](float p, float l) { return uint32_t((p - l) / cell); };
            auto [p, newPlace] = placeOf.try_emplace(at(a.p[0], lo.x) | at(a.p[1], lo.y) << 8 | at(a.p[2], lo.z) << 16 | uint32_t(a.bone[0]) << 24, uint32_t(places.size()));
            if (newPlace) places.push_back({{}, 0, idx[k]});
            Place& q = places[p->second]; q.sum += vec3{a.p[0], a.p[1], a.p[2]}; q.n++;
            uint64_t h = p->second; auto mix = [&](uint64_t x) { h = (h ^ x) * 0x9E3779B97F4A7C15ull; h ^= h >> 29; };
            uint32_t col; memcpy(&col, a.col, 4); mix(col); for (float n : a.n) mix(uint64_t(int64_t(std::lround(n * 2)) + 8));
            if (a.col[3] == 10) for (float t : a.uv) mix(uint64_t(int64_t(std::lround(t * 8)) + 64));  // only labels care where on the picture they are
            auto [c, newCorner] = cornerOf.try_emplace(h, uint32_t(corners.size()));
            if (newCorner) corners.push_back({p->second, idx[k], {}});
            Corner& o = corners[c->second]; o.nor += vec3{a.n[0], a.n[1], a.n[2]}; o.u += a.uv[0]; o.t += a.uv[1]; o.n++;
            known->second = c->second;
        }
        tri.push_back(known->second);
    }
    const uint32_t base = uint32_t(v.size()), start = uint32_t(idx.size()); std::unordered_set<uint64_t> seen;
    for (size_t k = 0; k + 2 < tri.size(); k += 3) {
        uint64_t a = corners[tri[k]].place, b = corners[tri[k + 1]].place, c = corners[tri[k + 2]].place;
        if (a == b || b == c || a == c) continue;
        while (a > b || a > c) { uint64_t t = a; a = b; b = c; c = t; }
        if (!seen.insert(a | b << 20 | c << 40).second) continue;
        for (size_t j = 0; j < 3; j++) idx.push_back(base + tri[k + j]);
    }
    for (auto& c : corners) {
        const Place& q = places[c.place]; Vertex o = v[c.model]; vec3 p = q.sum * (1 / q.n), n = length(c.nor) > 1e-3f ? normalize(c.nor) : vec3{o.n[0], o.n[1], o.n[2]};
        o.p[0] = p.x; o.p[1] = p.y; o.p[2] = p.z; o.n[0] = n.x; o.n[1] = n.y; o.n[2] = n.z; o.uv[0] = c.u / c.n; o.uv[1] = c.t / c.n;
        memcpy(o.bone, v[q.model].bone, 4); memcpy(o.weight, v[q.model].weight, 4);
        v.push_back(o);
    }
    return uint32_t(idx.size()) - start;
}

void Renderer::Lite::buildLevels(const std::vector<Mesh>& meshes, std::vector<Vertex>& v, std::vector<uint32_t>& idx) {
    size_t v0 = v.size(); const float grid[] = {40, 16, 8, 5};
    for (auto& m : meshes) {
        add(m); Model& o = models.back(); float size = std::max({o.half.x, o.half.y, o.half.z}) * 2;
        for (size_t g = 1; g < 5; g++) {
            o.level[g] = o.level[g - 1]; o.use[g] = o.use[g - 1];
            size_t keepV = v.size(), keepI = idx.size();
            uint32_t n = size > 0 ? merge(v, idx, m.first, m.count, m.lo, size / grid[g - 1] * 1.0001f) : 0;
            if (n > 0 && float(n) < float(o.level[g].count) * .8f) { o.level[g] = {uint32_t(keepI), n}; o.use[g] = uint8_t(g); }
            else { v.resize(keepV); idx.resize(keepI); }
        }
    }
    // the square that soft shadows are drawn on
    MeshData q; q.quad({-.5f, 0, .5f}, {.5f, 0, .5f}, {.5f, 0, -.5f}, {-.5f, 0, -.5f}, 0, 255, 1);
    blob = {uint32_t(idx.size()), uint32_t(q.i.size())}; for (uint32_t k : q.i) idx.push_back(uint32_t(v.size()) + k);
    v.insert(v.end(), q.v.begin(), q.v.end());
    platform::log("levels of detail: " + std::to_string(v.size() - v0) + " more vertices");
}

// ---------------------------------------------------------------- the art texture

static float chance(int x, int y, int seed) {
    uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + uint32_t(seed) * 69069u; h = (h ^ (h >> 13)) * 1274126177u;
    return float((h ^ (h >> 16)) & 0xFFFFFF) / 16777216.f;
}
// Smooth noise over the unit square that repeats at its edges.
static float noise(float u, float v, int cellsX, int cellsY, int seed) {
    float x = u * float(cellsX), y = v * float(cellsY); int i = int(x), j = int(y); float fx = x - float(i), fy = y - float(j); fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    auto at = [&](int a, int b) { return chance((i + a) % cellsX, (j + b) % cellsY, seed); };
    return mixf(mixf(at(0, 0), at(1, 0), fx), mixf(at(0, 1), at(1, 1), fx), fy);
}

// One picture array holds everything a surface can show: the product labels, then the patterns the PC shaders work out per
// pixel. A pattern is a brightness, stored as the square root or so of two thirds of it, and repeats at its edges.
uint32_t Renderer::Lite::buildArt(const std::vector<uint8_t>& px, int width) {
    glGenTextures(1, &art); bind(0, GL_TEXTURE_2D_ARRAY, art);
#ifdef SM_GLES
    const int format = GL_RGB565;
#else
    const int format = GL_RGB8;
#endif
    for (int m = 0; m < MIPS; m++) glTexImage3D(GL_TEXTURE_2D_ARRAY, m, format, ART >> m, ART >> m, LAYERS, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);

    std::vector<uint8_t> pic(size_t(ART * ART * 3)); std::vector<uint16_t> out(size_t(ART * ART));
    // 16-bit colour shows steps, so the rest is spread over neighbouring pixels by a fixed 4x4 pattern
    static const int spread[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    auto send = [&](int layer, bool grey) {
        for (int m = 0, n = ART; m < MIPS; m++, n >>= 1) {
            for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
                const uint8_t* c = &pic[size_t((y * n + x) * 3)]; const int d = spread[(y & 3) * 4 + (x & 3)] * 16 + 8;  // 0 to 1 in 256ths
                int r = (c[0] * 31 * 256 / 255 + d) >> 8, g = (c[1] * 63 * 256 / 255 + d) >> 8, b = (c[2] * 31 * 256 / 255 + d) >> 8;
                if (grey) { b = r; g = r << 1 | r >> 4; }  // patterns stay free of colour
                out[size_t(y * n + x)] = uint16_t(r << 11 | g << 5 | b);
            }
            glTexSubImage3D(GL_TEXTURE_2D_ARRAY, m, 0, 0, layer, n, n, 1, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, out.data());
            const int h = n / 2;  // the next size down, in place
            for (int y = 0; y < h; y++) for (int x = 0; x < h; x++) for (int c = 0; c < 3; c++) {
                const size_t a = size_t((y * 2 * n + x * 2) * 3 + c), b = a + size_t(n * 3);
                pic[size_t((y * h + x) * 3 + c)] = uint8_t((pic[a] + pic[a + 3] + pic[b] + pic[b + 3] + 2) / 4);
            }
        }
    };
    for (int k = 0; k < LABELS; k++) {
        for (int y = 0; y < ART; y++) for (int x = 0; x < ART; x++) { const uint8_t* c = &px[size_t((k / 8 * ART + y) * width + k % 8 * ART + x) * 4]; uint8_t* o = &pic[size_t((y * ART + x) * 3)]; o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; }
        send(k, false);
    }

    // three sheets of clouds; the patterns below reuse the first one
    std::vector<uint8_t> clouds(pic.size());
    for (int y = 0; y < ART; y++) for (int x = 0; x < ART; x++) for (int c = 0; c < 3; c++) { float u = (float(x) + .5f) / ART, v = (float(y) + .5f) / ART, s = 0, a = .5f; for (int o = 0, n = 8; o < 4; o++, n *= 2, a *= .5f) s += a * noise(u, v, n, n, c * 10 + o); clouds[size_t((y * ART + x) * 3 + c)] = uint8_t(clampv(s, 0.f, 1.f) * 255); }
    auto cloud = [&](int x, int y, int k, int c = 0) { return float(clouds[size_t(((y * k & (ART - 1)) * ART + (x * k & (ART - 1))) * 3 + c)]) / 255; };
    // how much of a line of half width w runs through here; q counts cells and lines lie on whole numbers
    auto line = [](float q, float w, float cells) { float f = std::fabs(q - std::round(q)), a = cells / ART * 1.2f; return 1 - smooth(w - a, w + a, f); };
    auto pattern = [&](int layer, auto f) {
        for (int y = 0; y < ART; y++) for (int x = 0; x < ART; x++) { float b = clampv(f((float(x) + .5f) / ART, (float(y) + .5f) / ART, x, y) / 1.5f, 0.f, 1.f); uint8_t v = uint8_t(std::pow(b, 1 / 2.2f) * 255 + .5f); uint8_t* o = &pic[size_t((y * ART + x) * 3)]; o[0] = o[1] = o[2] = v; }
        send(layer, true);
    };
    auto cells = [](float q, int n) { int i = int(std::floor(q)) % n; return i < 0 ? i + n : i; };
    std::fill(pic.begin(), pic.end(), uint8_t(255)); send(40, true);
    pattern(41, [&](float, float, int x, int y) { return .88f + .16f * cloud(x, y, 1) + .07f * cloud(x, y, 5); });  // plaster
    pattern(42, [&](float u, float v, int, int) {  // roof tiles: each row's lower edge lies over the next
        float a = u * 16, b = v * 16, r = b - std::floor(b), c = a - std::floor(a) - .5f;
        return (.74f + .42f * chance(cells(a, 16), cells(b, 16), 42)) * (.62f + .38f * smooth(0, .22f, r)) * (1.05f - .9f * c * c);
    });
    pattern(43, [&](float u, float v, int x, int y) {  // coursed stone
        float b = v * 16, a = u * 8 + .5f * float(cells(b, 16) & 1); return (.82f + .3f * chance(cells(a, 8), cells(b, 16), 43)) * (1 - .42f * std::max(line(a, .025f, 8), line(b, .045f, 16))) * (.9f + .2f * cloud(x, y, 2));
    });
    pattern(44, [&](float u, float v, int, int) { return .84f + .32f * (noise(u, v, 46, 5, 7) * .5f + noise(u, v, 4, 46, 8) * .5f); });  // wood grain
    pattern(45, [&](float u, float v, int, int) {  // floorboards
        float a = u * 16; int col = cells(a, 16); float b = v * 2 + chance(col, 1, 45) * 2, h = chance(col, cells(b, 2), 46);
        return (.80f + .30f * h) * (.86f + .24f * noise(u, v, 128, 12, 9)) * (1 - .6f * std::max(line(a, .022f, 16), line(b, .004f, 2)));
    });
    pattern(46, [&](float u, float v, int, int) { float a = u * 4, b = v * 4; return (.95f + .07f * chance(cells(a, 4), cells(b, 4), 47)) * (1 - .35f * std::max(line(a, .012f, 4), line(b, .012f, 4))); });  // tile joints
    pattern(47, [&](float u, float v, int x, int y) { float b = v * 8, a = u * 8 + .5f * float(cells(b, 8) & 1); return (.82f + .32f * chance(cells(a, 8), cells(b, 8), 48)) * (.94f + .1f * cloud(x, y, 2)) * (1 - .25f * std::max(line(a, .03f, 8), line(b, .03f, 8))); });  // flagstones
    pattern(48, [&](float u, float v, int x, int y) {  // cobbles
        float b = v * 16, a = u * 16 + .5f * float(cells(b, 16) & 1), fx = std::max(std::fabs(a - std::floor(a) - .5f) - .26f, 0.f), fy = std::max(std::fabs(b - std::floor(b) - .5f) - .26f, 0.f), s = 1 - smooth(.10f, .20f, std::hypot(fx, fy));
        return (.62f + .50f * chance(cells(a, 16), cells(b, 16), 49)) * (.38f + .62f * s) * (.85f + .3f * cloud(x, y, 1)) * 1.1f;
    });
    pattern(49, [&](float u, float v, int x, int y) { float b = v * 4, a = u * 4 + .5f * float(cells(b, 4) & 1); return (.84f + .24f * chance(cells(a, 4), cells(b, 4), 50)) * (.84f + .3f * cloud(x, y, 1)) * (1 - .55f * std::max(line(a, .012f, 4), line(b, .016f, 4))); });  // paving slabs
    pattern(50, [&](float u, float, int, int) { return u < .5f ? 1.2f : .8f; });  // awning stripes
    pic = clouds; send(51, false);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    return art;
}

// ---------------------------------------------------------------- buffers and the picture

void Renderer::Lite::buffers(uint32_t vbo, uint32_t ibo) {
    glGenVertexArrays(1, &vao); glBindVertexArray(vao); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo); glBindBuffer(GL_ARRAY_BUFFER, vbo);
    auto at = [](uint32_t i, int c, uint32_t t, bool norm, size_t off) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, c, t, norm, sizeof(Vertex), reinterpret_cast<void*>(off)); };
    at(0, 3, GL_FLOAT, false, 0); at(1, 3, GL_FLOAT, false, 12); at(2, 2, GL_FLOAT, false, 24); at(3, 4, GL_UNSIGNED_BYTE, true, 32); at(4, 4, GL_UNSIGNED_BYTE, true, 36); at(6, 4, GL_UNSIGNED_BYTE, true, 44);
    glEnableVertexAttribArray(5); glVertexAttribIPointer(5, 4, GL_UNSIGNED_BYTE, sizeof(Vertex), reinterpret_cast<void*>(size_t(40)));
    for (uint32_t k = 7; k < 12; k++) { glEnableVertexAttribArray(k); glVertexAttribDivisor(k, 1); }
    glGenBuffers(RING, instBuf); glGenBuffers(RING, uniforms); glGenTextures(RING, boneTex);
    for (int k = 0; k < RING; k++) {
        glBindBuffer(GL_UNIFORM_BUFFER, uniforms[k]); glBufferData(GL_UNIFORM_BUFFER, sizeof(FrameBlock), nullptr, GL_DYNAMIC_DRAW);
        bind(int(BONE_UNIT), GL_TEXTURE_2D, boneTex[k]);
        for (uint32_t f : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, f, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glActiveTexture(GL_TEXTURE0); glBindVertexArray(0);
}

bool Renderer::Lite::buildPicture(int w, int h, int smoothing) {
    if (w == width && h == height && smoothing == samples) return true;
    if (fbo) glDeleteFramebuffers(1, &fbo);
    if (picture) glDeleteTextures(1, &picture);
    if (depth) glDeleteRenderbuffers(1, &depth);
    width = w; height = h; samples = smoothing; bool smoothed = false;
    picture = texture2D(w, h, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_LINEAR);
    glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
#ifdef SM_GLES
    // edges are smoothed inside the chip's tile memory or not at all: a separate smoothed picture would have to be copied
    if (smoothing > 1) {
        const char* have = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
        auto storage = reinterpret_cast<PFNGLRENDERBUFFERSTORAGEMULTISAMPLEEXTPROC>(eglGetProcAddress("glRenderbufferStorageMultisampleEXT"));
        auto attach = reinterpret_cast<PFNGLFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC>(eglGetProcAddress("glFramebufferTexture2DMultisampleEXT"));
        if (have && strstr(have, "GL_EXT_multisampled_render_to_texture") && storage && attach) {
            int most = 1; glGetIntegerv(GL_MAX_SAMPLES_EXT, &most); int n = std::min(smoothing, most);
            for (int e = 0; e < 16 && glGetError(); e++) {}
            glGenRenderbuffers(1, &depth); glBindRenderbuffer(GL_RENDERBUFFER, depth); storage(GL_RENDERBUFFER, n, GL_DEPTH_COMPONENT24, w, h);
            attach(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture, 0, n); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
            smoothed = whole() && !glGetError();
            if (!smoothed) { glDeleteFramebuffers(1, &fbo); glDeleteRenderbuffers(1, &depth); glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo); }
        }
    }
#endif
    if (!smoothed) {
        depth = renderbuffer(GL_DEPTH_COMPONENT24, w, h, 1);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, picture, 0); glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
        if (!whole()) { platform::log("The graphics driver rejected the picture to draw into"); return false; }
    }
    platform::log("drawing at up to " + std::to_string(w) + "x" + std::to_string(h) + (smoothed ? ", smoothed" : ""));
    return true;
}

// ---------------------------------------------------------------- a frame

// Keeps what is in view, and picks a level of detail by how big each thing looks.
void Renderer::Lite::collect(const std::vector<DrawItem>& items, const View& seen, bool people) {
    for (auto& d : items) {
        if ((d.inst.bone >= 0) != people) continue;
        const Model& m = models[size_t(d.mesh)]; const float* r = d.inst.m; const vec3 c = m.mid, h = m.half;
        vec3 at{r[0] * c.x + r[1] * c.y + r[2] * c.z + r[3], r[4] * c.x + r[5] * c.y + r[6] * c.z + r[7], r[8] * c.x + r[9] * c.y + r[10] * c.z + r[11]};
        float sx = (r[0] * r[0] + r[4] * r[4] + r[8] * r[8]) * h.x * h.x, sy = (r[1] * r[1] + r[5] * r[5] + r[9] * r[9]) * h.y * h.y, sz = (r[2] * r[2] + r[6] * r[6] + r[10] * r[10]) * h.z * h.z;
        float radius = std::sqrt(sx + sy + sz);
        if (!seen.sees(at, people ? radius + .6f : radius)) continue;  // an arm can reach past the resting pose
        float dist = length(at - seen.eye), size = radius / std::max(dist, .01f);
        if (size < .0035f) continue;
        size_t g = size > .18f ? 0 : size > .07f ? 1 : size > .035f ? 2 : size > .02f ? 3 : 4;
        // walls, ground and houses go last, since most of them is hidden by then
        entries.push_back({uint32_t(d.mesh) * 8 + m.use[g], radius > 5 ? dist + 1000 : dist, &d.inst});
    }
}

Renderer::Lite::Run Renderer::Lite::group() {
    Run r{groups.size(), groups.size()};
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.key != b.key ? a.key < b.key : a.dist < b.dist; });
    for (size_t k = 0; k < entries.size(); k++) {
        if (!k || entries[k].key != entries[k - 1].key) { const Level& l = models[entries[k].key >> 3].level[entries[k].key & 7]; groups.push_back({l.first, l.count, 0, 0, entries[k].dist, k}); }
        groups.back().instances++;
    }
    std::sort(groups.begin() + int64_t(r.from), groups.end(), [](const Group& a, const Group& b) { return a.dist < b.dist; });
    for (size_t g = r.from; g < groups.size(); g++) { groups[g].offset = insts.size() * sizeof(Inst); for (uint32_t k = 0; k < groups[g].instances; k++) insts.push_back(*entries[groups[g].from + k].inst); }
    entries.clear(); r.to = groups.size();
    return r;
}

void Renderer::Lite::send(const std::vector<vec4>& source) {
    const size_t t = size_t(turn), bytes = insts.size() * sizeof(Inst);
    glBindBuffer(GL_ARRAY_BUFFER, instBuf[t]);
    if (bytes > instCap[t]) { instCap[t] = bytes + bytes / 2 + 65536; glBufferData(GL_ARRAY_BUFFER, int64_t(instCap[t]), nullptr, GL_DYNAMIC_DRAW); }
    if (bytes) glBufferSubData(GL_ARRAY_BUFFER, 0, int64_t(bytes), insts.data());
    bind(int(BONE_UNIT), GL_TEXTURE_2D, boneTex[t]);
    const int rows = std::max(1, int((source.size() + DATA_W - 1) / DATA_W));
    if (rows > boneRows[t]) { boneRows[t] = rows + 2; glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, DATA_W, boneRows[t], 0, GL_RGBA, GL_FLOAT, nullptr); }
    if (!source.empty()) { bones.assign(source.begin(), source.end()); bones.resize(size_t(rows) * DATA_W); glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, DATA_W, rows, GL_RGBA, GL_FLOAT, bones.data()); }
}

void Renderer::Lite::draw(Run r) {
    for (size_t k = r.from; k < r.to; k++) {
        const Group& g = groups[k];
        for (uint32_t a = 0; a < 5; a++) glVertexAttribPointer(7 + a, 4, GL_FLOAT, GL_FALSE, sizeof(Inst), reinterpret_cast<void*>(g.offset + a * 16));
        glDrawElementsInstanced(GL_TRIANGLES, int(g.count), GL_UNSIGNED_INT, reinterpret_cast<void*>(size_t(g.first) * 4), int(g.instances));
    }
}

void Renderer::frameLite(DrawList& L, const Camera& cam, const Lighting& light, const View& seen, float time) {
    Lite& P = *phone; P.turn = (P.turn + 1) % Lite::RING;
    // the picture is as big as the quality allows; easing the resolution only uses less of it, so nothing is made again
    const float cap = quality.lines > 0 ? std::min(1.f, float(quality.lines) / float(std::min(winW, winH))) : 1.f;
    if (!P.buildPicture(std::max(64, int(float(winW) * cap)), std::max(64, int(float(winH) * cap)), quality.msaa)) { phoneFailed = true; return; }
    rw = clampv(int(float(P.width) * quality.scale), 64, P.width); rh = clampv(int(float(P.height) * quality.scale), 64, P.height);
    mat4 proj = perspective(cam.fov, float(winW) / float(winH), .06f, seen.fogEnd > 0 ? seen.fogEnd + 30 : 600), view = lookAt(cam.pos, lookDir(cam.yaw, cam.pitch), {0, 1, 0}); vp = proj * view;

    // what to draw
    P.insts.clear(); P.groups.clear(); P.entries.clear();
    auto batch = [&](const std::vector<DrawItem>& items) { P.collect(items, seen, false); return P.group(); };
    P.collect(L.opaque, seen, false); P.collect(L.small, seen, false); const Lite::Run solid = P.group();
    P.collect(L.opaque, seen, true); const Lite::Run people = P.group();
    const Lite::Run water = batch(L.water), glass = batch(L.glass), ghost = batch(L.ghost), marked = batch(L.marked);
    Lite::Run shade{P.groups.size(), P.groups.size()};
    const size_t firstShadow = P.insts.size();
    for (auto& b : L.blobs) if (seen.sees(b.at, std::max(b.w, b.d))) { Inst i = makeInst(mat4::translate(b.at) * mat4::rotY(b.yaw) * mat4::scale({b.w, 1, b.d})); i.tint[3] = b.dark; P.insts.push_back(i); }
    if (size_t n = P.insts.size() - firstShadow) { P.groups.push_back({P.blob.first, P.blob.count, uint32_t(n), firstShadow * sizeof(Inst), 0, 0}); shade.to++; }
    for (auto& g : P.groups) tris += size_t(g.count / 3) * g.instances;
    drawn = int(P.insts.size()); calls = int(P.groups.size());

    // the values the shaders share
    FrameBlock f{}; f.vp = vp; f.inv = inverse(vp); f.eye = {cam.pos.x, cam.pos.y, cam.pos.z, time};
    auto with = [](vec3 v, float w) { return vec4{v.x, v.y, v.z, w}; };
    f.sunDir = with(light.sunDir, light.night); f.sunCol = with(light.sunCol, light.shop); f.skyTop = with(light.skyTop, light.exposure); f.skyLow = with(light.skyLow, seen.fogEnd > 0 ? seen.fogEnd : 1e6f);
    f.shop = {light.shopSize.x, light.shopSize.z, light.shopSize.y, seen.paneSolid}; f.beam = light.beam; f.beamDir = light.beamDir;
    size_t lamps = 0;
    if (light.night > .01f) {
        static std::vector<vec4> close; close = light.lamps; lamps = std::min<size_t>(8, close.size());
        auto away = [&](const vec4& a) { float x = a.x - cam.pos.x, z = a.z - cam.pos.z; return x * x + z * z; };
        std::partial_sort(close.begin(), close.begin() + int64_t(lamps), close.end(), [&](const vec4& a, const vec4& b) { return away(a) < away(b); });
        std::copy(close.begin(), close.begin() + int64_t(lamps), f.lamps);
    }
    f.fog = with(light.fog, float(lamps));
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, P.uniforms[P.turn]); glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof f, &f);
    P.send(L.bones);
    if (!textV.empty()) { glBindBuffer(GL_ARRAY_BUFFER, textVbo); glBufferData(GL_ARRAY_BUFFER, int64_t(textV.size() * sizeof(TextVertex)), textV.data(), GL_STREAM_DRAW); }

    // the one pass
    glBindFramebuffer(GL_FRAMEBUFFER, P.fbo); glViewport(0, 0, rw, rh); glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    bind(int(FONT_UNIT), GL_TEXTURE_2D, fontTex); bind(int(ART_UNIT), GL_TEXTURE_2D_ARRAY, P.art);
    auto models = [&] { glBindVertexArray(P.vao); glBindBuffer(GL_ARRAY_BUFFER, P.instBuf[P.turn]); };
    models();
    glUseProgram(P.pWorld); P.draw(solid);
    if (people.to > people.from) { glUseProgram(P.pSkin); P.draw(people); }
    if (water.to > water.from) { glUseProgram(P.pSea); P.draw(water); }
    glDepthMask(GL_FALSE);
    if (!seen.indoors || seen.front) { glUseProgram(P.pSky); glBindVertexArray(emptyVao); glDrawArrays(GL_TRIANGLES, 0, 3); models(); calls++; }
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.f, -2.f);
    if (shade.to > shade.from) { glUseProgram(P.pShadow); P.draw(shade); }
    glDisable(GL_CULL_FACE);
    if (!textV.empty()) { glUseProgram(P.pText); glBindVertexArray(textVao); glDrawArrays(GL_TRIANGLES, 0, int(textV.size())); models(); calls++; tris += textV.size() / 3; }
    glDisable(GL_POLYGON_OFFSET_FILL);
    if (glass.to > glass.from || ghost.to > ghost.from) { glUseProgram(P.pGlass); P.draw(glass); glDepthMask(GL_TRUE); P.draw(ghost); glDepthMask(GL_FALSE); }
    if (marked.to > marked.from) { glEnable(GL_CULL_FACE); glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1.f, -4.f); glUseProgram(P.pMark); P.draw(marked); glDisable(GL_POLYGON_OFFSET_FILL); glDisable(GL_CULL_FACE); }
    glDisable(GL_BLEND); glDisable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
#ifdef SM_GLES
    { const GLenum gone = GL_DEPTH_ATTACHMENT; glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &gone); }  // the depth is never read again, so it need not leave the chip
#endif

    // onto the screen, where the interface is then drawn at full size
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, winW, winH); glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(P.pShow); bind(0, GL_TEXTURE_2D, P.picture); const float W = float(P.width), H = float(P.height);
    glUniform4f(glGetUniformLocation(P.pShow, "uPart"), float(rw) / W, float(rh) / H, (float(rw) - .5f) / W, (float(rh) - .5f) / H); glUniform2f(glGetUniformLocation(P.pShow, "uLook"), light.fade, light.sat);
    glBindVertexArray(emptyVao); glDrawArrays(GL_TRIANGLES, 0, 3); calls++;
    if (P.frames < 120) { P.frames++; for (uint32_t e; reports < 8 && (e = glGetError()); reports++) platform::log("OpenGL error " + std::to_string(e) + " while drawing"); }
}
