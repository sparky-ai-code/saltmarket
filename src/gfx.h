// The OpenGL helpers both renderers share. They live in render.cpp.
#pragma once
#include <string>
#include "gl.h"

namespace gfx {
constexpr int DATA_W = 1024;  // data textures are this many texels wide, as DATA_W in common.glsl
// Compiles and links two shader files. `both` is a file put before each of them and `second` one put before the
// fragment shader only; either may be empty. Returns 0 on failure, or stops the game when the program is a `must`.
uint32_t build(const char* vert, const char* frag, const char* both, const char* second, const char* define, bool must);
void bind(int unit, uint32_t target, uint32_t tex);
uint32_t texture2D(int w, int h, uint32_t fmt, uint32_t base, uint32_t type, uint32_t filter);
uint32_t renderbuffer(uint32_t fmt, int w, int h, int samples);
bool whole();  // the bound framebuffer can be drawn into
}
