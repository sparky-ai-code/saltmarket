#include "audio.h"

#include <atomic>
#include <mutex>
#include <thread>

#include "platform.h"

namespace audio {
constexpr float SR = 44100;
using Buf = std::vector<float>;
struct Voice { const Buf* b = nullptr; float pos = 0, vol = 0, pan = 0, pitch = 1; };
static std::array<Buf, size_t(Snd::COUNT)> bank; static std::vector<Voice> pending; static std::mutex lock;  // new sounds wait here for the audio thread
static Buf music; static std::atomic<bool> musicReady{false}; static std::thread composer;
static std::atomic<float> gMaster{.8f}, gMusic{.45f}, gFx{.9f}, gOut{1}, gEngine{0};

static Buf make(float sec, auto fn) { Buf b(size_t(sec * SR)); for (size_t i = 0; i < b.size(); i++) { float t = float(i) / SR; b[i] = fn(t) * std::min(1.f, (sec - t) * 80) * std::min(1.f, t * 900); } return b; }
static float sine(float f, float t) { return std::sin(2 * PI * f * t); }
static float decay(float t, float k) { return std::exp(-t * k); }

static void synth() {
    Rng r(5); float lp = 0, lp2 = 0; auto noise = [&](float c) { lp += (r.range(-1, 1) - lp) * c; return lp; };
    auto at = [&](Snd s) -> Buf& { return bank[size_t(s)]; };
    at(Snd::Beep) = make(.11f, [&](float t) { return (sine(1240, t) + .3f * sine(2480, t)) * .28f; });
    at(Snd::Coins) = make(.75f, [&](float t) { float s = 0; for (int k = 0; k < 6; k++) { float u = t - k * .055f; if (u > 0) s += (sine(2300 + k * 310, u) + .6f * sine(3710 + k * 170, u)) * decay(u, 13); } return s * .15f + (t < .12f ? noise(.5f) * .25f * decay(t, 25) : 0); });
    at(Snd::Card) = make(.42f, [&](float t) { return t < .13f ? sine(880, t) * .25f : t > .17f ? sine(1318, t) * .25f * decay(t - .17f, 6) : 0.f; });
    at(Snd::Bell) = make(1.4f, [&](float t) { float s = (sine(1568, t) + .5f * sine(3150, t) + .25f * sine(4720, t)) * decay(t, 5); if (t > .16f) s += (sine(1318, t) + .5f * sine(2650, t)) * decay(t - .16f, 5); return s * .13f; });
    at(Snd::PickUp) = make(.16f, [&](float t) { return noise(.12f) * 1.6f * decay(t, 18) + sine(150 + t * 300, t) * .16f * decay(t, 16); });
    at(Snd::Drop) = make(.26f, [&](float t) { return sine(95 - t * 120, t) * .6f * decay(t, 15) + noise(.18f) * 1.3f * decay(t, 26); });
    at(Snd::Place) = make(.09f, [&](float t) { return sine(420, t) * .22f * decay(t, 55) + noise(.35f) * .55f * decay(t, 60); });
    at(Snd::Take) = make(.10f, [&](float t) { return sine(520 + t * 900, t) * .16f * decay(t, 35) + noise(.3f) * .4f * decay(t, 45); });
    at(Snd::Tear) = make(.34f, [&](float t) { float g = .5f + .5f * std::sin(t * 190 + 20 * t * t * 40); return (r.range(-1, 1) - noise(.3f)) * .22f * g * std::sin(PI * t / .34f); });
    at(Snd::Trash) = make(.4f, [&](float t) { return noise(.10f) * 2.4f * decay(t, 11) + sine(70, t) * .35f * decay(t, 14); });
    at(Snd::LevelUp) = make(1.5f, [&](float t) { static const float n[] = {523, 659, 784, 1047, 1319}; float s = 0; for (int k = 0; k < 5; k++) { float u = t - k * .10f; if (u > 0) s += (sine(n[k], u) + .35f * sine(n[k] * 2, u)) * decay(u, 3.2f); } return s * .14f; });
    at(Snd::Click) = make(.05f, [&](float t) { return sine(900, t) * .22f * decay(t, 90); });
    at(Snd::Error) = make(.26f, [&](float t) { return (sine(196, t) + .4f * sine(392, t)) * .24f * (t < .1f || t > .14f ? 1.f : 0.f); });
    at(Snd::Horn) = make(.55f, [&](float t) { float s = 0; for (int k = 1; k < 7; k++) s += (sine(311 * k, t) + sine(392 * k, t)) / k; return s * .10f * std::min(1.f, t * 30); });
    at(Snd::Sweep) = make(.5f, [&](float t) { return noise(.22f) * 1.1f * std::pow(std::sin(PI * std::fmod(t * 4, 1.f)), 2.f); });
    at(Snd::Switch) = make(.06f, [&](float t) { return (sine(1700, t) * .3f + noise(.6f) * .5f) * decay(t, 110); });
    at(Snd::Build) = make(.5f, [&](float t) { float s = 0; for (float o : {0.f, .15f, .30f}) if (t > o) s += (sine(210, t - o) * .5f + sine(640, t - o) * .2f + noise(.4f) * .4f) * decay(t - o, 32); return s; });
    at(Snd::Step) = make(.10f, [&](float t) { return noise(.10f) * 1.1f * decay(t, 45) + sine(120, t) * .10f * decay(t, 50); });
    at(Snd::StepOut) = make(.10f, [&](float t) { return noise(.22f) * .75f * decay(t, 48); });
    at(Snd::Gull) = make(1.5f, [&](float t) { float s = 0; for (float o : {0.f, .42f, .78f}) { float u = t - o; if (u > 0 && u < .36f) { float f = 1050 + 520 * std::sin(PI * std::min(1.f, u * 3.6f)) - u * 420; s += std::sin(2 * PI * f * u + 2.2f * std::sin(2 * PI * 38 * u)) * std::sin(PI * u / .36f); } } return s * .10f; });
    at(Snd::Notify) = make(.5f, [&](float t) { return (sine(784, t) * decay(t, 9) + (t > .11f ? sine(1047, t) * decay(t - .11f, 8) : 0)) * .16f; });
    (void)lp2;
}

// An original tune: a lilting 6/8 harbour waltz for soft keys, plucked strings and a round bass. About 70 seconds, then it loops.
static void compose() {
    constexpr float BEAT = .29f; constexpr int BARS = 40; Buf b(size_t(BARS * 6 * BEAT * SR), 0.f); Rng r(77);
    auto hz = [](int n) { return 440 * std::pow(2.f, (n - 69) / 12.f); };
    auto note = [&](float beat, int n, float len, float vol, int kind) {
        size_t s = size_t(beat * BEAT * SR), c = size_t(len * SR); float f = hz(n), ph = 0, last = 0; Buf line(size_t(SR / f) + 2); if (kind == 1) for (auto& x : line) x = last = last * .5f + r.range(-1, 1) * .5f;
        for (size_t i = 0; i < c; i++) { float t = float(i) / SR, v;
            if (kind == 1) { size_t k = i % line.size(), q = (k + 1) % line.size(); v = line[k]; line[k] = (line[k] + line[q]) * .4975f; }
            else if (kind == 2) v = (std::sin(ph) + .25f * std::sin(ph * 2)) * decay(t, 2.4f); else v = (std::sin(ph + .9f * decay(t, 6) * std::sin(ph * 2)) + .12f * std::sin(ph * 4) * decay(t, 9)) * decay(t, 1.7f);
            ph += 2 * PI * f / SR; b[(s + i) % b.size()] += v * vol * std::min(1.f, t * 200) * std::min(1.f, float(c - i) / 1500); }
    };
    struct Ch { int root; int third; int fifth; int col; }; const Ch A[] = {{50, 54, 57, 61}, {47, 50, 54, 57}, {43, 47, 50, 54}, {45, 49, 52, 55}, {42, 45, 49, 52}, {47, 50, 54, 57}, {40, 43, 47, 50}, {45, 49, 52, 55}}, B[] = {{43, 47, 50, 54}, {45, 49, 52, 55}, {42, 45, 49, 52}, {47, 50, 54, 57}, {40, 43, 47, 50}, {43, 47, 50, 52}, {45, 50, 52, 57}, {45, 49, 52, 55}};
    static const int scale[] = {62, 64, 66, 69, 71, 74, 76, 78, 81}; int at = 4;
    for (int bar = 0; bar < BARS; bar++) {
        bool bPart = bar / 8 % 5 == 2 || bar / 8 % 5 == 3; const Ch& c = (bPart ? B : A)[bar % 8]; float s = float(bar * 6);
        note(s, c.root - 12, 1.5f, .20f, 2); if (bar % 2) note(s + 3, c.fifth - 12, .9f, .13f, 2);
        const int arp[] = {c.root, c.fifth, c.third + 12, c.col + 12, c.third + 12, c.fifth}; for (int k = 0; k < 6; k++) note(s + k + r.range(0, .04f), arp[k], 1.4f, k ? .085f : .11f, 1);
        if (bar >= 4 && bar % 8 != 7) for (int k = 0; k < 6; k++) if (k == 0 ? r.chance(.85f) : k == 3 ? r.chance(.7f) : r.chance(.28f)) {
            at = clampv(at + r.i(5) - 2, 0, 8); int n = scale[at];
            if (k == 0) { int best = n, bd = 99; for (int q : scale) for (int h : {c.root, c.third, c.fifth}) if ((q - h) % 12 == 0 && std::abs(q - n) < bd) { bd = std::abs(q - n); best = q; } n = best; }
            note(s + k + r.range(0, .05f), n, 1.6f, .10f, 0);
        }
    }
    float peak = .01f; for (float x : b) peak = std::max(peak, std::fabs(x)); for (float& x : b) x *= .55f / peak;
    music = std::move(b); musicReady = true;
}

static void fill(float* out, int n) {
    static size_t mp = 0; static float wl = 0, wr = 0, t = 0, eng = 0, ph = 0; static Rng r(3);
    float master = gMaster, mv = gMusic * master, fx = gFx * master, sea = gOut * fx, eT = gEngine;
    static std::array<Voice, 24> v;
    { std::lock_guard<std::mutex> g(lock); for (auto& q : pending) { Voice* best = &v[0]; for (auto& x : v) { if (!x.b) { best = &x; break; } if (x.pos > best->pos) best = &x; } *best = q; } pending.clear(); }
    for (int i = 0; i < n; i++) {
        float L = 0, R = 0;
        if (musicReady) { float m = music[mp]; size_t d = (mp + music.size() - 900) % music.size(); L += (m + music[d] * .25f) * mv; R += (m * .92f + music[(d + music.size() - 500) % music.size()] * .28f) * mv; if (++mp >= music.size()) mp = 0; }
        t += 1 / SR; if (t > 600) t -= 600;
        float swell = .55f + .45f * std::sin(t * 2 * PI / 7.5f) * std::sin(t * 2 * PI / 12.f + 1); wl += (r.range(-1, 1) - wl) * .055f; wr += (r.range(-1, 1) - wr) * .055f; L += wl * swell * .30f * (.12f + .88f * sea) * fx; R += wr * swell * .30f * (.12f + .88f * sea) * fx;
        eng += (eT - eng) * .0004f; if (eng > .002f) { ph += (38 + eng * 95) / SR; ph -= std::floor(ph); float e = (std::pow(1 - ph, 3.f) - .25f) + .4f * (std::fmod(ph * 2, 1.f) - .5f); e *= .16f * std::min(1.f, eng * 6) * fx; L += e; R += e; }
        for (auto& x : v) if (x.b) { size_t k = size_t(x.pos); if (k + 1 >= x.b->size()) { x.b = nullptr; continue; } float f = x.pos - float(k), s = ((*x.b)[k] * (1 - f) + (*x.b)[k + 1] * f) * x.vol * fx; L += s * std::min(1.f, 1 - x.pan); R += s * std::min(1.f, 1 + x.pan); x.pos += x.pitch; }
        out[i * 2] = std::tanh(L); out[i * 2 + 1] = std::tanh(R);
    }
}

void init() {
    static bool built = false;  // a game rebuilt after the graphics context was lost keeps the same sounds
    if (built) return;
    built = true; synth(); composer = std::thread(compose); platform::startAudio(fill);
}
void suspend() { platform::stopAudio(); }
void resume() { platform::startAudio(fill); }
void shutdown() { platform::stopAudio(); if (composer.joinable()) composer.join(); }
void play(Snd s, float vol, float pan, float pitch) {
    if (vol < .01f) return;
    std::lock_guard<std::mutex> g(lock); if (pending.size() < 32) pending.push_back({&bank[size_t(s)], 0, vol, clampv(pan, -.8f, .8f), pitch});
}
void setMix(float a, float b, float c) { gMaster = a; gMusic = b; gFx = c; }
void ambience(float o, float e) { gOut = o; gEngine = e; }
}
