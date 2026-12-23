// Who a person looks like, how they move, and drawing them.
#pragma once
#include "render.h"

struct Look { uint32_t shirt, trousers, skin, hair, accent; int hairMesh; bool wide, beard, glasses, skirt, scarf, apron; float height; };
Look lookFor(uint32_t seed);
struct Pose { float phase = 0; bool moving = false; bool carry = false, sit = false, work = false; float reach = 0; float t = 0; float headYaw = 0, headPitch = 0; };

class People {
  public:
    void init(const Renderer& r);
    // Adds the person and returns the world matrix of their right hand.
    mat4 add(DrawList& out, const Look& look, vec3 pos, float yaw, const Pose& pose) const;
  private:
    int body[2], head, hair[6], beard, glasses, skirt, scarf, apron;
};
