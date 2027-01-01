// The harbour around the shop, the shop building itself, and the light through the day.
#pragma once
#include "render.h"
#include "world.h"

class Town {
  public:
    void init(Renderer& r);
    void rebuild(Renderer& r, const World& w);  // after walls, paint or floor change
    void draw(DrawList& out, const World& w, float doorOpen, float time, const View& seen, bool lite) const;
    Lighting light(const World& w, float minute, float time) const;
    static void circles(std::vector<vec4>& out);  // x, z, radius of posts and trees, for collision
    int cube = -1;  // plain unit cube, base at y 0
  private:
    struct Part { DrawItem item; vec3 mid, half; };  // something that never moves, and the box around it
    std::vector<Part> fixed, built; std::vector<Blob> shade; std::vector<vec4> lampPos;
    void place(const Renderer& r, std::vector<Part>& to, int mesh, const mat4& m, uint32_t tint = 0xFFFFFF) const;
    int glass = -1, panel = -1, pane = -1, sea = -1, backdrop = -1, pendant = -1, boats[3], gull, wing;
};
