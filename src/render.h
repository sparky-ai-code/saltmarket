// Draws a list of model instances with sun, ceiling and street light, plus world text and the 2D layer.
#pragma once
#include <map>
#include <memory>
#include "core.h"
#include "platform.h"
#include "view.h"

struct Vertex { float p[3]; float n[3]; float uv[2]; uint8_t col[4]; uint8_t mat[4]; uint8_t bone[4]; uint8_t weight[4]; };
struct MeshData {
    std::vector<Vertex> v; std::vector<uint32_t> i;
    // Axis-aligned box with one surface code. `faces` picks sides: bit 0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z.
    void box(vec3 lo, vec3 hi, uint32_t color, int code = 255, float rough = .7f, float metal = 0, float emis = 0, int faces = 63);
    void quad(vec3 a, vec3 b, vec3 c, vec3 d, uint32_t color, int code, float rough);
};

struct Inst { float m[12]; float tint[4] = {1, 1, 1, 1}; float layer = -1, bone = -1, glow = 0, pad = 0; };  // pad: 1 for what always stands outdoors, 2 for the shop front's glass
struct DrawItem { int mesh; Inst inst; };
struct Blob { vec3 at; float w, d, yaw, dark; };  // a soft shadow on the ground, in place of shadow maps on a phone
struct DrawList {
    std::vector<DrawItem> opaque, small, glass, marked, ghost, water;  // small goods skip the sun shadow pass; marked items get the outline; only the phone renderer keeps water apart
    std::vector<vec4> bones;
    std::vector<Blob> blobs;
    void clear() { opaque.clear(); small.clear(); glass.clear(); marked.clear(); ghost.clear(); water.clear(); bones.clear(); blobs.clear(); }
};
Inst makeInst(const mat4& m, uint32_t tint = 0xFFFFFF, float layer = -1);
vec3 linear(uint32_t rgb);

struct Lighting { vec3 sunDir, sunCol, skyTop, skyLow, fog; float night = 0, shop = 1, exposure = 1, fade = 1, sat = 1; std::vector<vec4> lamps; vec4 beam, beamDir; vec3 shopSize; };

enum FontId { FONT_UI, FONT_BOLD, FONT_SIGN, FONT_N };
struct Glyph { float u0, v0, u1, v1, x0, y0, x1, y1, adv; };

struct UiVertex { float x, y, u, v; float col[4]; float box[4]; float clip[4]; float mode[4]; };

class Renderer {
  public:
    Renderer();
    ~Renderer();
    struct Quality { float scale = 1; int msaa = 4; bool ao = true; int lines = 0; } quality;  // lines: the phone renderer draws at most this many rows
    bool safe = false;  // the plainest path through the driver: no smoothing, shading extras or glow
    bool lite = false;  // the phone renderer, in lite.cpp; set before init(), which clears it again if the driver refuses
    // set when the phone renderer fails while starting or drawing; the caller then builds the game again with the full one
    bool phoneFailed = false;

    bool init();
    int mesh(const std::string& name) const;
    void resetDynamic();
    int addDynamic(const MeshData& d);
    vec3 meshLo(int m) const { return meshes[size_t(m)].lo; }
    vec3 meshHi(int m) const { return meshes[size_t(m)].hi; }

    void begin(int w, int h);
    void text3d(const std::string& s, const mat4& m, float size, uint32_t color, FontId f, float glow = 0, float maxWidth = 0, float alpha = 1);
    void frame(DrawList& list, const Camera& cam, const Lighting& light, const View& seen, float time);
    void renderThumb(int slot, const std::vector<DrawItem>& items, vec3 lo, vec3 hi, float yaw, float pitch, const std::vector<vec4>& bones = {});

    // 2D layer, in pixels
    float textWidth(const std::string& s, float size, FontId f) const;
    void uiRect(float x, float y, float w, float h, vec4 col, float radius = 0, float border = 0, float blur = 0);
    void uiText(const std::string& s, float x, float y, float size, vec4 col, FontId f);
    void uiThumb(int slot, float x, float y, float w, float h, vec4 col = {1, 1, 1, 1});
    void uiClip(float x0, float y0, float x1, float y1) { clip[0] = x0; clip[1] = y0; clip[2] = x1; clip[3] = y1; }
    void uiNoClip() { uiClip(-1e5f, -1e5f, 1e5f, 1e5f); }
    void flushUi();

    bool saveImage(const std::string& path);  // the current back buffer, as PPM
    mat4 viewProj() const { return vp; }
    uint32_t shadowTurn = 0; bool profile = false, prepass = true; double passMs[7] = {}; uint32_t stamps[8] = {}; double gpuMs = 0; int drawn = 0, calls = 0; size_t tris = 0;
    int pictureW() const { return rw; } int pictureH() const { return rh; }

  private:
    struct Mesh { uint32_t first = 0, count = 0, base = 0; vec3 lo, hi; };
    struct Lite; std::unique_ptr<Lite> phone;
    struct Command { uint32_t count, instances, first, firstId; };
    struct Batch { size_t from = 0, to = 0; };  // a run of draws that share one view
    std::vector<Command> cmds; std::vector<uint32_t> ids;
    std::vector<Mesh> meshes; std::map<std::string, int> names;
    size_t staticMeshes = 0; uint32_t staticV = 0, staticI = 0, dynV = 0, dynI = 0;
    uint32_t vao = 0, vbo = 0, ibo = 0, instTex = 0, boneTex = 0, idTex = 0;
    uint32_t textVao = 0, textVbo = 0, uiVao = 0, uiVbo = 0, emptyVao = 0;
    uint32_t labels = 0, fontTex = 0, thumbTex = 0, thumbFbo = 0, thumbDepth = 0;
    uint32_t sunTex = 0, topTex = 0, sunFbo[2] = {}, topFbo = 0, hdrFormat = 0x8C3A;  // R11F_G11F_B10F, then RGBA16F, then RGBA8
    int maxSamples = 1, reports = 0;
    uint32_t msFbo = 0, msCol = 0, msDepth = 0, hdrFbo = 0, hdrCol = 0, hdrDepth = 0, maskFbo = 0, maskTex = 0, aoFbo[2] = {}, aoTex[2] = {}, bloomFbo[6] = {}, bloomTex[6] = {};
    uint32_t pWorld = 0, pDepth = 0, pMask = 0, pSky = 0, pAo = 0, pBlur = 0, pBloom = 0, pPost = 0, pText = 0, pUi = 0, pThumb = 0;
    uint32_t query = 0; bool queryBusy = false, shadowFront = true, shadowIndoors = false; float viewEnd = 0;
    int winW = 0, winH = 0, rw = 0, rh = 0, builtMsaa = 0;
    mat4 vp;
    std::array<std::array<Glyph, 128>, FONT_N> glyphs{};
    struct TextVertex { float p[3]; float uv[2]; float col[4]; float glow; };
    std::vector<TextVertex> textV; std::vector<UiVertex> uiV;
    float clip[4] = {-1e5f, -1e5f, 1e5f, 1e5f};

    void buildFonts(); void buildTargets(int w, int h); void buildShadows(); void frameLite(DrawList& list, const Camera& cam, const Lighting& light, const View& seen, float time);
    Batch cull(const std::vector<Inst>& insts, const std::vector<int>& mesh, size_t from, size_t to, const mat4& view);
    void send(const std::vector<Inst>& insts, const std::vector<vec4>& bones); void run(uint32_t program, Batch b);
    void lightUniforms(uint32_t p, const Lighting& l, const Camera& c, float t);
    mat4 sunVP[2], topVP;
};
