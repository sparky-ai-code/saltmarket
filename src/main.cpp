#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#include <vector>

#include "game.h"
#include "run.h"

int selfTest(Game& g);
int bench(Game& g);
int takeShots(Game& g, const std::string& dir, const std::string& only, int w, int h);

namespace {
// The graphics context was made again, so every GL object is gone: build the game again and reload the shop it was in.
void rebuild(std::unique_ptr<Game>& g, bool sound, bool lite) {
    Settings keep = g->set; bool playing = g->screen == Screen::Play && g->net.mode() != Net::Mode::Guest; int slot = g->savedSlot();
    auto fresh = std::make_unique<Game>(); fresh->set = keep; fresh->render.safe = g->render.safe; fresh->render.lite = lite; fresh->init(sound);
    if (playing) { fresh->startSlot(slot, false); fresh->panel = Panel::Pause; }
    g = std::move(fresh);
}

// The phone renderer's start-up marker. It is written before that renderer starts and removed once the title has drawn for two seconds,
// so a marker still on disk at the next launch means that start never got that far.
const char* APP_VERSION = "1.4";
// bump APP_VERSION with each release, so each version tries the phone renderer again
std::string startPath() { return platform::savePath("phone-start.txt"); }

// Says whether the phone renderer runs this launch, and writes the marker for the next one.
// Two failed starts in a row switch this version to the classic renderer for good.
bool phoneRendererThisLaunch() {
    char version[32] = {}, mode[16] = {}; int failed = 0;
    FILE* f = std::fopen(startPath().c_str(), "r");
    const bool found = f && std::fscanf(f, "%31s %15s %d", version, mode, &failed) == 3;
    if (f) std::fclose(f);
    const bool same = found && std::string(version) == APP_VERSION;
    if (same && std::string(mode) == "classic") return false;
    // a marker still there means the last start did not reach the title
    const int count = same && std::string(mode) == "trying" ? failed + 1 : 0;
    const bool phone = count < 2;
    f = std::fopen(startPath().c_str(), "w");
    if (f) { std::fprintf(f, "%s %s %d\n", APP_VERSION, phone ? "trying" : "classic", count); std::fclose(f); }
    if (!phone) platform::log("two phone starts failed in a row, using the full renderer for this version");
    return phone;
}

// Watches a phone's frames: keeps the resolution as high as the graphics chip can hold, and reports what it measured.
class Pace {
  public:
    void reset() { recent.clear(); window.clear(); cpuSum = 0; recentCpu = 0; raised = 1e9; calm = 0; }
    // `frame` is the time since the last frame and `cpu` the processor time it took, in seconds.
    void add(Game& g, double frame, double cpu) {
        if (frame <= 0 || frame > 1) { reset(); return; }  // back from the background
        recent.push_back(float(frame * 1000)); window.push_back(float(frame * 1000)); recentCpu += cpu; cpuSum += cpu; sinceJudged += frame; sinceTold += frame; raised += frame;
        if (sinceJudged >= .5) judge(g);
        if (sinceTold >= 2) tell(g);
    }

  private:
    std::vector<float> recent, window; double recentCpu = 0, cpuSum = 0, sinceJudged = 0, sinceTold = 0, raised = 1e9, calm = 0, patience = 4;
    static float at(std::vector<float>& v, float share) { size_t k = std::min(v.size() - 1, size_t(float(v.size()) * share)); std::nth_element(v.begin(), v.begin() + int64_t(k), v.end()); return v[k]; }

    // The average frame, leaving out the two longest, so a single hitch changes nothing.
    static float typical(std::vector<float>& v) { std::sort(v.begin(), v.end()); size_t n = v.size() > 6 ? v.size() - 2 : v.size(); float sum = 0; for (size_t k = 0; k < n; k++) sum += v[k]; return sum / float(n); }

    // Judges the last half second. The picture is made smaller only when the
    // graphics chip is what is slow, and larger again after a calm spell. When a larger picture turns out too slow, the
    // next try waits twice as long, so the picture settles and does not keep changing.
    void judge(Game& g) {
        float ms = typical(recent); double cpu = recentCpu * 1000 / double(recent.size()), span = sinceJudged; g.fps = float(double(recent.size()) / sinceJudged);
        recent.clear(); recentCpu = 0; sinceJudged = 0;
        float& scale = g.render.quality.scale;
        if (!g.render.lite) return;
        if (ms > 18.3f && cpu < 15) {
            calm = 0; if (scale <= .6f) return;
            if (raised < 4) patience = std::min(patience * 2, 240.0);
            scale = std::max(.6f, scale * clampv(std::sqrt(16.5f / ms), .80f, .95f)); raised = 1e9;
        } else if (ms < 17.4f) { if ((calm += span) > patience && scale < 1) { scale = std::min(1.f, scale + .05f); calm = 0; raised = 0; } }
        else calm = 0;
    }
    void tell(Game& g) {
        const size_t n = window.size(); double avg = sinceTold * 1000 / double(n); float p95 = at(window, .95f), p99 = at(window, .99f); const Renderer& r = g.render; char line[320];
        snprintf(line, sizeof line, "perf fps=%.1f avg_ms=%.1f p95_ms=%.1f p99_ms=%.1f cpu_ms=%.1f draws=%d tris=%zu items=%d scale=%.2f res=%dx%d view=%d quality=%d hz=%.0f path=%s",
                 1000 / avg, avg, double(p95), double(p99), cpuSum * 1000 / double(n), r.calls, r.tris, r.drawn, double(r.quality.scale), r.pictureW(), r.pictureH(), int(g.set.view + .5f), g.set.quality, double(platform::refreshRate()), r.lite ? "phone" : "full");
        window.clear(); cpuSum = 0; sinceTold = 0;
        if (g.screen == Screen::Play) platform::trace(line);
        platform::trace(g.stateLine()); platform::trace(g.buttonsLine());
    }
};
}  // namespace

int runGame(int argc, char** argv) {
    std::string mode = argc > 1 ? argv[1] : "", a1 = argc > 2 ? argv[2] : "", a2 = argc > 3 ? argv[3] : ""; bool safe = mode == "--safe" || a1 == "--safe" || a2 == "--safe"; bool test = mode == "--selftest" || mode == "--shots" || mode == "--bench", hidden = mode == "--hidden" || (safe && a1 == "--hidden");  // --hidden plays normally with no window or sound, for automated tests
    auto g = std::make_unique<Game>();
    if (!platform::create(1600, 900, "Saltmarket", !test && !hidden)) {
        if (platform::touchScreen()) { platform::notice("Saltmarket needs OpenGL ES 3.0, which this phone's graphics driver does not offer."); return 2; }
        platform::fatal("Saltmarket needs a graphics driver with OpenGL 3.3.\n\nUpdating the graphics driver from the PC maker, Intel, AMD or NVIDIA usually fixes this.");
    }
    platform::vsync(true); if (!test) g->set.load();
    // --lite tries the phone graphics on a PC, --classic the PC graphics on a phone
    const bool phone = platform::touchScreen();
    bool lite = (phone || mode == "--lite") && mode != "--classic" && !safe;
    // only a phone launch keeps the marker; it stays on disk until the title has drawn (see the loop)
    bool marked = lite && phone && !test;
    if (marked) { lite = phoneRendererThisLaunch(); marked = lite; }
    g->render.lite = lite; g->render.safe = safe; if (safe) platform::log("safe mode");
    bool sound = !test && !hidden; unsigned generation = platform::contextGeneration();
    g->init(sound);
    if (mode == "--selftest") return selfTest(*g);
    if (mode == "--bench") return bench(*g);
    if (mode == "--shots") { int w = argc > 4 ? atoi(argv[4]) : 0, h = argc > 5 ? atoi(argv[5]) : 0; return takeShots(*g, a1, a2, w > 0 ? w : 1600, h > 0 ? h : 900); }
    platform::vsync(g->set.vsync); if (g->set.fullscreen) platform::toggleFullscreen();
    double last = platform::now(), slow = 0, quick = 0, cpu = platform::cpuTime(), titleAt = last; int quality = -1; bool told = false; Pace pace;
    while (!g->quit) {
        g->input.endFrame(); if (!platform::pump(g->input)) break;
        if (platform::takeSuspend()) { g->suspend(); continue; }
        if (platform::takeResume()) g->resume();
        if (platform::takeLowMemory()) { if (g->screen == Screen::Play) g->saveNow(); g->set.save(); platform::log("low memory: saved"); }
        // the phone renderer failed while starting or drawing: build the game again with the full one, in this same launch
        const bool fallback = g->render.phoneFailed; if (fallback) { lite = false; platform::log("phone renderer failed, using the full one"); }
        if (fallback || platform::contextGeneration() != generation) { generation = platform::contextGeneration(); rebuild(g, sound, lite); quality = -1; slow = quick = 0; last = platform::now(); cpu = platform::cpuTime(); pace.reset(); }
        if (quality != g->set.quality) { quality = g->set.quality; g->render.quality = safe ? SAFE_QUALITY : g->render.lite ? PHONE_QUALITY[quality] : QUALITY[quality]; pace.reset(); }
        // a screen much faster than 60 Hz that would not slow down is served every second refresh, which is steadier than now and then
        if (phone) if (float hz = platform::refreshRate(); hz >= 110) { double due = last + 2.0 / hz - .003, left = due - platform::now(); if (left > 0 && left < .02) std::this_thread::sleep_for(std::chrono::duration<double>(left)); }
        // ease the resolution down when the graphics chip cannot hold 60 frames a second, and back up when it can
        if (g->render.gpuMs > 0) {
            float full = safe ? SAFE_QUALITY.scale : QUALITY[quality].scale, &s = g->render.quality.scale; double ms = g->render.gpuMs, step = platform::now() - last; slow = ms > (quality == 2 ? 30 : 15.2) ? slow + step : 0; quick = ms < 11 ? quick + step : 0;
            if (slow > 1.5 && s > full * .72f) { s -= .05f; slow = 0; }
            else if (slow > 4 && ms > 24 && quality > 0 && !safe) { g->set.quality--; slow = 0; g->toast("Graphics turned down to keep things smooth"); platform::log("graphics turned down, " + std::to_string(int(ms)) + " ms a frame"); } if (quick > 6 && s < full - .01f) { s = std::min(full, s + .05f); quick = 0; }
        }
        double t = platform::now(); float dt = float(t - last); last = t;
        if (phone) { double c = platform::cpuTime(); pace.add(*g, double(dt), c - cpu); cpu = c; } else g->fps = g->fps > 0 && dt > 0 ? g->fps * .95f + .05f / dt : 60.f;
        g->update(dt); int w, h; platform::size(w, h); g->draw(w, h);
        if (hidden && g->input.pressed[0x7B]) g->render.saveImage(platform::savePath("shot.ppm"));  // F12
        platform::swap();
        // the title has drawn for two seconds, so this start got far enough: the next launch may try the phone renderer again
        if (marked && platform::now() - titleAt > 2) { std::remove(startPath().c_str()); marked = false; platform::log("phone renderer drew the title"); }
        if (!told && platform::now() > 12) { told = true; platform::log("running, " + std::to_string(g->render.gpuMs) + " ms a frame at scale " + std::to_string(g->render.quality.scale)); }
    }
    if (g->screen == Screen::Play) g->saveNow(); g->set.save(); platform::captureMouse(false); audio::shutdown();
    return 0;
}

#ifndef __ANDROID__
int main(int argc, char** argv) { return runGame(argc, argv); }
#endif
