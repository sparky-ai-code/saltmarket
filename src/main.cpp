#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "game.h"
#include "run.h"

int selfTest(Game& g);
int bench(Game& g);
int takeShots(Game& g, const std::string& dir, const std::string& only, int w, int h);

namespace {
// The graphics context was made again, so every GL object is gone: build the game again and reload the shop it was in.
void rebuild(std::unique_ptr<Game>& g, bool sound) {
    Settings keep = g->set; bool playing = g->screen == Screen::Play && g->net.mode() != Net::Mode::Guest; int slot = g->savedSlot();
    auto fresh = std::make_unique<Game>(); fresh->set = keep; fresh->init(sound);
    if (playing) { fresh->startSlot(slot, false); fresh->panel = Panel::Pause; }
    g = std::move(fresh);
}
// Phones have no console, so the state of the shop goes to the log now and then for tests to read.
std::string stateLine(Game& g) {
    int stock = 0; for (auto& f : g.world.furn) for (auto& s : f.slots) stock += s.count;
    static const char* screens[] = {"title", "slots", "join", "settings", "play"};
    static const char* panels[] = {"none", "pause", "computer", "price", "summary", "settings"};
    return std::string("state screen=") + screens[int(g.screen)] + " panel=" + panels[int(g.panel)] + " shop=" + g.world.shopName +
           " day=" + std::to_string(g.world.day) + " money=" + std::to_string(g.world.money) + " open=" + std::to_string(int(g.world.open)) +
           " holding=" + std::to_string(g.me().box != 0) + " stock=" + std::to_string(stock) + " served=" + std::to_string(g.world.today.served) +
           " minute=" + std::to_string(int(g.world.minute)) + " x=" + std::to_string(int(g.feet.x * 100)) + " z=" + std::to_string(int(g.feet.z * 100)) +
           " yaw=" + std::to_string(int(g.yaw * 100)) + " target=" + std::to_string(int(g.target.kind));
}
}  // namespace

int runGame(int argc, char** argv) {
    std::string mode = argc > 1 ? argv[1] : "", a1 = argc > 2 ? argv[2] : "", a2 = argc > 3 ? argv[3] : ""; bool safe = mode == "--safe" || a1 == "--safe" || a2 == "--safe"; bool test = mode == "--selftest" || mode == "--shots" || mode == "--bench", hidden = mode == "--hidden" || (safe && a1 == "--hidden");  // --hidden plays normally with no window or sound, for automated tests
    auto g = std::make_unique<Game>();
    if (!platform::create(1600, 900, "Saltmarket", !test && !hidden)) platform::fatal("Saltmarket needs a graphics driver with OpenGL 3.3.\n\nUpdating the graphics driver from the PC maker, Intel, AMD or NVIDIA usually fixes this.");
    platform::vsync(true); if (!test) g->set.load();
    g->render.safe = safe; if (safe) platform::log("safe mode");
    bool sound = !test && !hidden; unsigned generation = platform::contextGeneration();
    g->init(sound);
    if (mode == "--selftest") return selfTest(*g);
    if (mode == "--bench") return bench(*g);
    if (mode == "--shots") { int w = argc > 4 ? atoi(argv[4]) : 0, h = argc > 5 ? atoi(argv[5]) : 0; return takeShots(*g, a1, a2, w > 0 ? w : 1600, h > 0 ? h : 900); }
    platform::vsync(g->set.vsync); if (g->set.fullscreen) platform::toggleFullscreen();
    double last = platform::now(), slow = 0, quick = 0, logged = 0; int quality = -1; bool told = false; bool phone = platform::touchScreen();
    while (!g->quit) {
        g->input.endFrame(); if (!platform::pump(g->input)) break;
        if (platform::takeSuspend()) { g->suspend(); continue; }
        if (platform::takeResume()) g->resume();
        if (platform::contextGeneration() != generation) { generation = platform::contextGeneration(); rebuild(g, sound); quality = -1; slow = quick = 0; last = platform::now(); }
        if (quality != g->set.quality) { quality = g->set.quality; g->render.quality = safe ? SAFE_QUALITY : QUALITY[quality]; }
        // phones time the frame on the CPU, since timer queries are not in GLES 3.0
        double frameStart = platform::now();
        // ease the resolution down when the graphics chip cannot hold 60 frames a second, and back up when it can
        if (g->render.gpuMs > 0) {
            float full = safe ? SAFE_QUALITY.scale : QUALITY[quality].scale, &s = g->render.quality.scale; double ms = g->render.gpuMs, step = platform::now() - last; slow = ms > (quality == 2 ? 30 : 15.2) ? slow + step : 0; quick = ms < 11 ? quick + step : 0;
            if (slow > 1.5 && s > full * .72f) { s -= .05f; slow = 0; }
            else if (slow > 4 && ms > 24 && quality > 0 && !safe) { g->set.quality--; slow = 0; g->toast("Graphics turned down to keep things smooth"); platform::log("graphics turned down, " + std::to_string(int(ms)) + " ms a frame"); } if (quick > 6 && s < full - .01f) { s = std::min(full, s + .05f); quick = 0; }
        }
        double t = platform::now(); float dt = float(t - last); last = t; g->update(dt); int w, h; platform::size(w, h); g->draw(w, h);
        if (phone) { g->render.gpuMs = (platform::now() - frameStart) * 1000; if ((logged += dt) > 2) { logged = 0; platform::log(stateLine(*g)); } }
        if (hidden && g->input.pressed[0x7B]) g->render.saveImage(platform::savePath("shot.ppm"));  // F12
        platform::swap();
        if (!told && platform::now() > 12) { told = true; platform::log("running, " + std::to_string(g->render.gpuMs) + " ms a frame at scale " + std::to_string(g->render.quality.scale)); }
    }
    if (g->screen == Screen::Play) g->saveNow(); g->set.save(); platform::captureMouse(false); audio::shutdown();
    return 0;
}

#ifndef __ANDROID__
int main(int argc, char** argv) { return runGame(argc, argv); }
#endif
