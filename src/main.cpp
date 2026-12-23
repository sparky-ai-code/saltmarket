#include <algorithm>
#include <cstdio>
#include <memory>

#include "game.h"

int selfTest(Game& g);
int bench(Game& g);
int takeShots(Game& g, const std::string& dir, const std::string& only, int w, int h);

int main(int argc, char** argv) {
    std::string mode = argc > 1 ? argv[1] : "", a1 = argc > 2 ? argv[2] : "", a2 = argc > 3 ? argv[3] : ""; bool test = mode == "--selftest" || mode == "--shots" || mode == "--bench", hidden = mode == "--hidden";  // --hidden plays normally with no window or sound, for automated tests
    auto g = std::make_unique<Game>();
    if (!platform::create(1600, 900, "Saltmarket", !test && !hidden)) platform::fatal("Saltmarket needs a graphics driver with OpenGL 4.3");
    platform::vsync(true); if (!test) g->set.load(); g->init(!test && !hidden);
    if (mode == "--selftest") return selfTest(*g);
    if (mode == "--bench") return bench(*g);
    if (mode == "--shots") return takeShots(*g, a1, a2, 1600, 900);
    platform::vsync(g->set.vsync); if (g->set.fullscreen) platform::toggleFullscreen();
    double last = platform::now(), slow = 0, quick = 0; int quality = -1;
    while (!g->quit) {
        g->input.endFrame(); if (!platform::pump(g->input)) break;
        if (quality != g->set.quality) { quality = g->set.quality; g->render.quality = QUALITY[quality]; }
        // ease the resolution down when the graphics chip cannot hold 60 frames a second, and back up when it can
        if (quality < 2 && g->render.gpuMs > 0) {
            float full = QUALITY[quality].scale, &s = g->render.quality.scale; double ms = g->render.gpuMs, step = platform::now() - last; slow = ms > 15.2 ? slow + step : 0; quick = ms < 11 ? quick + step : 0;
            if (slow > 1.5 && s > full * .72f) { s -= .05f; slow = 0; } if (quick > 6 && s < full - .01f) { s = std::min(full, s + .05f); quick = 0; }
        }
        double t = platform::now(); float dt = float(t - last); last = t; g->update(dt); int w, h; platform::size(w, h); g->draw(w, h);
        if (hidden && g->input.pressed[0x7B]) g->render.saveImage(platform::savePath("shot.ppm"));  // F12
        platform::swap();
    }
    if (g->screen == Screen::Play) g->saveNow(); g->set.save(); platform::captureMouse(false); audio::shutdown();
    return 0;
}
