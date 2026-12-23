// The harbour around the shop, the shop building itself, and the light through the day.
#pragma once
#include "render.h"
#include "world.h"

class Town {
  public:
    void init(Renderer& r);
    void rebuild(Renderer& r, const World& w);  // after walls, paint or floor change
    void draw(DrawList& out, const World& w, float doorOpen, float time, vec3 eye) const;
    Lighting light(const World& w, float minute, float time) const;
    static void circles(std::vector<vec4>& out);  // x, z, radius of posts and trees, for collision
    int cube = -1;  // plain unit cube, base at y 0
  private:
    std::vector<DrawItem> fixed; std::vector<vec4> lampPos;
    int shell = -1, glass = -1, panel = -1, pane = -1, ground = -1, sea = -1, pendant = -1, boats[3], buoy, gull, wing;
};
