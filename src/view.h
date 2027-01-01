// What the camera can see. Everything that cannot show is left out before it is built, sent or drawn.
#pragma once
#include "core.h"

struct Camera { vec3 pos; float yaw = 0, pitch = 0, fov = 1.2f; };

// The solid back of a shelf or a run of shelves: it hides what stands behind it. Two ends on the floor and a height.
struct ShelfBack { vec2 a, b; float top = 0; };

constexpr float VIEW_MIN = 30, VIEW_FULL = 200;  // metres; at VIEW_FULL the whole street shows and no extra fog is drawn

class View {
  public:
    // Call once a frame, after the camera has moved. `room` is the shop's width, height and depth.
    // `phone` picks the strict rules of the phone renderer, which draws no shadow maps and so needs nothing outside the view.
    void begin(const Camera& cam, float aspect, float distance, vec3 room, bool phone);
    void setShelfBacks(std::vector<ShelfBack> s) { backs = std::move(s); }

    // False when nothing of this box (its middle and half size) has to be drawn.
    bool wants(vec3 mid, vec3 half) const;
    // The quick test for one small thing: whether a ball reaches into the view.
    bool sees(vec3 mid, float r) const { for (auto& p : frustum) if (dot(p.n, mid) + p.d < -r) return false; return true; }

    vec3 eye;
    float reach = 1e9f;      // objects farther than this are left out
    float fogEnd = 0;        // where the fog has closed; 0 means the view is not limited
    float paneSolid = 0;     // 1 when the shop is so far off that its windows are drawn as solid glass and the inside is skipped
    bool indoors = false;
    bool front = true;       // the shop front, the only opening between inside and outside, is in view

  private:
    struct Plane { vec3 n; float d = 0; };
    struct Cover { Plane p[4]; };
    enum class Side : uint8_t { In, Out, Both };
    Side side(vec3 mid, vec3 half) const;
    static bool outside(const Plane& p, vec3 mid, vec3 half) { return dot(p.n, mid) + p.d + std::fabs(p.n.x) * half.x + std::fabs(p.n.y) * half.y + std::fabs(p.n.z) * half.z < 0; }
    static bool within(const Plane& p, vec3 mid, vec3 half) { return dot(p.n, mid) + p.d - std::fabs(p.n.x) * half.x - std::fabs(p.n.y) * half.y - std::fabs(p.n.z) * half.z >= 0; }
    std::array<Plane, 5> frustum; std::array<Plane, 4> opening;
    std::vector<ShelfBack> backs; std::vector<Cover> covers;
    vec3 shop; bool strict = false, atDoor = false;
};
