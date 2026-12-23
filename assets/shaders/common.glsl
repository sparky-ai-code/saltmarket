#version 430 core
struct Inst { vec4 r0, r1, r2; vec4 tint; vec4 misc; };  // misc: label layer, bone base, glow, unused
layout(std430, binding = 0) readonly buffer Insts { Inst insts[]; };
layout(std430, binding = 1) readonly buffer Bones { vec4 bones[]; };  // per person: 13 bones x 3 rows, then shirt, trousers, skin, hair
#define PALETTE 39
