// The phone renderer. One pass into one picture: light is worked out per vertex, a pixel reads one texture and is toned
// on the spot, and a second cheap draw stretches the picture to the screen. No shadow maps, no glow, no screen effects.
#pragma once
#include "render.h"

struct Renderer::Lite {
    // Each model is kept at up to five levels of detail, made by merging the vertices that share a cell of a grid.
    struct Level { uint32_t first = 0, count = 0; };
    struct Model { std::array<Level, 5> level; std::array<uint8_t, 5> use{}; vec3 mid, half; };  // use: the coarsest level that really differs
    struct Entry { uint32_t key; float dist; const Inst* inst; };
    struct Group { uint32_t first, count, instances; size_t offset; float dist; size_t from; };  // one draw call: a level of a model and its instances
    struct Run { size_t from = 0, to = 0; };
    static constexpr int RING = 3;  // frames in flight, so nothing the graphics chip still reads is written over

    uint32_t pWorld = 0, pSkin = 0, pSea = 0, pSky = 0, pGlass = 0, pMark = 0, pShadow = 0, pText = 0, pShow = 0;
    uint32_t vao = 0, instBuf[RING] = {}, uniforms[RING] = {}, boneTex[RING] = {}; size_t instCap[RING] = {}; int boneRows[RING] = {}, turn = 0;
    uint32_t art = 0, picture = 0, depth = 0, fbo = 0; int width = 0, height = 0, samples = -1, frames = 0;
    Level blob;  // the flat square soft shadows are drawn on
    std::vector<Model> models;
    std::vector<Inst> insts; std::vector<Entry> entries; std::vector<Group> groups; std::vector<vec4> bones;

    bool programs();  // false when the driver refuses one of them
    void add(const Mesh& m);
    void buildLevels(const std::vector<Mesh>& meshes, std::vector<Vertex>& v, std::vector<uint32_t>& idx);
    uint32_t buildArt(const std::vector<uint8_t>& labels, int width);
    void buffers(uint32_t vbo, uint32_t ibo);
    bool buildPicture(int w, int h, int smooth);
    void collect(const std::vector<DrawItem>& items, const View& seen, bool people);
    Run group();  // turns the collected entries into draw calls, nearest first
    void send(const std::vector<vec4>& bones);
    void draw(Run r);
};
