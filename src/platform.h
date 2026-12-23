// Window, input, files, images and sound output on Windows.
#pragma once
#include <functional>
#include "core.h"

enum Key { K_ESC = 27, K_ENTER = 13, K_TAB = 9, K_SPACE = 32, K_BACK = 8, K_DEL = 46, K_SHIFT = 16, K_CTRL = 17, K_LEFT = 37, K_UP, K_RIGHT, K_DOWN, K_F11 = 122, K_F12 = 123 };

struct Input {
    bool down[256] = {}, pressed[256] = {}, released[256] = {};
    bool mdown[3] = {}, mpressed[3] = {}, mreleased[3] = {};
    float mx = 0, my = 0, dx = 0, dy = 0, wheel = 0;
    std::string text;
    bool focus = true;
    void endFrame() { std::fill(pressed, pressed + 256, false); std::fill(released, released + 256, false); for (int i = 0; i < 3; i++) mpressed[i] = mreleased[i] = false; dx = dy = wheel = 0; text.clear(); }
};

namespace platform {
bool create(int w, int h, const char* title, bool visible);
bool pump(Input& in);  // false once the window has been closed
void swap();
void size(int& w, int& h);
void captureMouse(bool on);
void toggleFullscreen();
void vsync(bool on);
double now();
void fatal(const std::string& msg);
void log(const std::string& line);  // Documents\Saltmarket\log.txt, started afresh each run
std::string assetPath(const std::string& rel);  // assets folder next to the program
std::string savePath(const std::string& file);
std::string readFile(const std::string& path);
bool loadImage(const std::string& path, int& w, int& h, std::vector<uint8_t>& rgba);

struct GlyphBitmap { int w = 0, h = 0, ox = 0, oy = 0; float advance = 0; std::vector<uint8_t> on; };
// Rasterises one character with an installed Windows font at `px` pixels per em.
struct FontFace { void* dc = nullptr; void* font = nullptr; float ascent = 0, height = 0; };
FontFace openFont(const wchar_t* name, int weight, int px);
GlyphBitmap glyph(const FontFace& f, uint32_t ch);
void closeFont(FontFace& f);

bool startAudio(std::function<void(float* stereo, int frames)> fill);  // called on the audio thread, 44.1 kHz
void stopAudio();
}
