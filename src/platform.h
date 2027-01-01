// Window, input, files, images, sound and phone services. Windows and Android each have an implementation.
#pragma once
#include <algorithm>
#include <functional>
#include <string>
#include "core.h"

enum Key { K_ESC = 27, K_ENTER = 13, K_TAB = 9, K_SPACE = 32, K_BACK = 8, K_DEL = 46, K_SHIFT = 16, K_CTRL = 17, K_LEFT = 37, K_UP, K_RIGHT, K_DOWN, K_F11 = 122, K_F12 = 123 };

// One finger on a touch screen, in window pixels. A finger keeps its slot until it lifts and the frame ends.
struct Touch { int id = -1; float x = 0, y = 0, dx = 0, dy = 0; bool down = false, began = false, ended = false; };

struct Input {
    bool down[256] = {}, pressed[256] = {}, released[256] = {};
    bool mdown[3] = {}, mpressed[3] = {}, mreleased[3] = {};
    float mx = 0, my = 0, dx = 0, dy = 0, wheel = 0;
    std::string text;
    bool focus = true;
    Touch touch[10];
    void endFrame() {
        std::fill(pressed, pressed + 256, false); std::fill(released, released + 256, false); for (int i = 0; i < 3; i++) mpressed[i] = mreleased[i] = false; dx = dy = wheel = 0; text.clear();
        for (auto& t : touch) { t.began = false; t.dx = t.dy = 0; if (t.ended) t = Touch{}; }
    }
};

namespace platform {
bool create(int w, int h, const char* title, bool visible);
bool pump(Input& in);  // false once the window has been closed or the app is finishing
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
// Rasterises one character with an installed font at `px` pixels per em.
struct FontFace { void* dc = nullptr; void* font = nullptr; float ascent = 0, height = 0; };
FontFace openFont(const wchar_t* name, int weight, int px);
GlyphBitmap glyph(const FontFace& f, uint32_t ch);
void closeFont(FontFace& f);

bool startAudio(std::function<void(float* stereo, int frames)> fill);  // called on the audio thread, 44.1 kHz
void stopAudio();

// Phone services. On Windows these do nothing.
bool touchScreen();             // true on a phone: touch controls replace the keyboard and mouse
void notice(const std::string& message);  // a plain message to the player that does not end the app
float residentMb();             // memory this process holds, in MB; 0 where unknown
float totalRamMb();             // the phone or PC memory, in MB; 0 where unknown
bool takeLowMemory();           // the system is short of memory: save now
float refreshRate();            // the phone screen's refreshes a second, asked again now and then; 0 on a PC
double cpuTime();               // seconds of processor time this thread has used; only differences mean anything
void trace(const std::string& line);  // a line for whoever watches the log live: logcat on a phone, and nowhere else
float uiDensity();              // pixels per dp on a phone, so one interface unit is one dp; 0 on desktop
void showKeyboard(bool on);     // the phone's text keyboard, for typing a name
void wifiLock(bool on);         // keeps Wi-Fi passing the broadcasts that friends' shops are found by
bool takeSuspend();             // the app went to the background: save now
bool takeResume();              // the app came back
unsigned contextGeneration();   // changes when the graphics context was made again, so every GL object must be rebuilt
std::string launchMode();       // a start-up argument such as --selftest, given as an intent extra on Android
std::string launchExtra(const std::string& key);  // another intent extra, used by the emulator test only
}
