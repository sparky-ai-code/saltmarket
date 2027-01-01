#include "town.h"

struct Prop { const char* mesh; float x, z, yaw; float s = 1; };
static const Prop PROPS[] = {
    {"bench", -8, -12.6f, PI}, {"bench", 11, -12.6f, PI}, {"bench", 30, -12.6f, PI}, {"bench", -30, -12.6f, PI}, {"bench", 52, -12.6f, PI}, {"bench", -52, -12.6f, PI},
    {"crate", 17.2f, -.55f, 0}, {"crate", -13, -14.4f, .3f}, {"crate", -13.8f, -14.2f, -.2f}, {"barrel", -12, -14.6f, 0}, {"barrel", 22, -14.6f, 0}, {"barrel", 22.8f, -14.3f, 0},
    {"potstack", 24.2f, -14.4f, .2f}, {"potstack", -18, -14.4f, -.3f}, {"potstack", 60, -14.4f, .5f}, {"crate", 61.6f, -14.3f, 0}, {"crate", 85, -1, .1f}, {"crate", 84.1f, -.9f, -.1f}, {"barrel", 66.3f, -.8f, 0}, {"barrel", 65.6f, -.7f, 0},
    {"planter", 12.8f, -.55f, 0}, {"planter", 22, -.6f, 0}, {"planter", -7.2f, -.6f, 0}, {"planter", -20, -.6f, 0}, {"planter", 40, -.6f, 0}, {"planter", -44, -.6f, 0},
    {"tree", -4.2f, -13.4f, .5f}, {"tree", 17, -13.4f, 2.f, 1.1f}, {"tree", 36, -13.4f, 1.f}, {"tree", -24, -13.4f, 4.f, 1.05f}, {"tree", -40, -13.4f, 3.f}, {"tree", 57, -13.4f, 5.f}, {"tree", -62, -13.4f, 1.2f, 1.1f}, {"tree", 78, -13.4f, 2.3f},
    {"skip", SKIP_POS.x, SKIP_POS.z, PI},
};
static std::vector<Prop> lampPosts() { std::vector<Prop> v; for (int k = -6; k <= 6; k++) { v.push_back({"lamp", k * 14.f, -4.15f, PI}); v.push_back({"lamp", k * 14.f + 7, -11.9f, 0}); } return v; }

void Town::circles(std::vector<vec4>& out) {
    for (auto& p : lampPosts()) out.push_back({p.x, p.z, .16f, 0});
    for (auto& p : PROPS) { std::string n = p.mesh; if (n != "skip") out.push_back({p.x, p.z, n == "tree" ? .24f : n == "bench" || n == "planter" ? .55f : n == "potstack" ? .6f : .38f, 0}); }
}

void Town::init(Renderer& r) {
    auto put = [&](const char* n, vec3 p, float yaw, float s = 1, uint32_t tint = 0xFFFFFF) { fixed.push_back({r.mesh(n), makeInst(mat4::translate(p) * mat4::rotY(yaw) * mat4::scale({s, s, s}), tint)}); };
    for (auto& p : PROPS) put(p.mesh, {p.x, 0, p.z}, p.yaw, p.s);
    for (auto& p : lampPosts()) { put(p.mesh, {p.x, 0, p.z}, p.yaw); vec3 l = vec3{p.x, 2.95f, p.z} + forward(p.yaw) * .58f; lampPos.push_back({l.x, l.y, l.z, 5.5f}); }
    // two rows of houses stepping up the hill, skipping the shop and the depot
    static const char* kind[] = {"house_a", "house_b", "house_c", "house_d", "house_e", "house_f"}; static const float width[] = {7, 6, 8, 5.5f, 7.5f, 6.5f};
    static const uint32_t paint[] = {0xF3E2C4, 0xEDB9A0, 0xBFD9D2, 0xF2D58F, 0xD7C4DC, 0xE9E4DA, 0xE59C86, 0xA9C7DE};
    Rng g(11);
    auto row = [&](float x, float end, int dir, float z, float y) { int last = -1; while (dir > 0 ? x < end : x > end) { int k; do k = g.i(6); while (k == last); last = k; float w = width[k]; if (dir > 0 ? x + w > end + 2 : x - w < end - 2) break; put(kind[k], {x + dir * w / 2, y, z + g.range(0, .25f)}, PI, 1, paint[g.i(8)]); x += dir * (w + .06f); } };
    row(18.35f, 66, 1, 4.1f, 0); row(82.5f, 100, 1, 4.1f, 0); row(-.65f, -100, -1, 4.1f, 0);
    row(-100, 104, 1, 21, 3.4f); row(-92, 98, 1, 36, 7.2f);
    for (int k = 0; k < 26; k++) put(k % 3 ? "cypress" : "tree", {g.range(-100, 100), k % 2 ? 3.2f : 7.f, k % 2 ? g.range(14.5f, 16) : g.range(28, 31)}, g.range(0, 6), g.range(.8f, 1.3f));
    put("shop_upper", {0, 0, 0}, 0, 1, 0xF4E3C6);
    put("depot", {DEPOT_POS.x, 0, 4.1f}, PI, 1, 0xDCE3DF);
    put("hills", {-10, -1, 92}, 0, 1.35f, 0xFFFFFF); put("hills", {120, -2, 70}, .5f, 1.0f); put("hills", {-140, -2, 66}, -.4f, 1.1f);
    put("island", {-90, -2.5f, -260}, PI, 1.3f); put("island", {150, -2.5f, -330}, PI, 1.7f); put("lighthouse", {58, -1.6f, -78}, 0, 1);
    boats[0] = r.mesh("boat_sail"); boats[1] = r.mesh("boat_fish"); boats[2] = r.mesh("boat_teal"); buoy = r.mesh("buoy"); gull = r.mesh("gull"); wing = r.mesh("gull_wing"); pendant = r.mesh("pendant");
}

void Town::rebuild(Renderer& r, const World& w) {
    r.resetDynamic();
    const float W = w.area().w * CELL, Dp = w.area().d * CELL, H = SHOP_H, t = .15f;
    const uint32_t CREAM = 0xF1E6D0, NAVY = 0x22384F, TEAL = 0x2F9C95, WOOD = 0x8A5F3D, STONE = 0xB9AE9B;
    uint32_t wall = WALLS[w.wall].color, fl = FLOORS[w.floor].color; int fs = FLOORS[w.floor].style;
    MeshData m;
    // inside
    m.quad({0, 0, Dp}, {W, 0, Dp}, {W, 0, 0}, {0, 0, 0}, fl, fs, .4f);
    m.quad({0, H, 0}, {W, H, 0}, {W, H, Dp}, {0, H, Dp}, 0xF3EDE0, 255, .9f);
    m.quad({0, 0, 0}, {0, H, 0}, {0, H, Dp}, {0, 0, Dp}, wall, 33, .85f); m.quad({W, 0, Dp}, {W, H, Dp}, {W, H, 0}, {W, 0, 0}, wall, 33, .85f); m.quad({0, 0, Dp}, {0, H, Dp}, {W, H, Dp}, {W, 0, Dp}, wall, 33, .85f);
    for (int k = 1; k < int(Dp / 2.8f) + 1; k++) if (k * 2.8f < Dp - .2f) m.box({0, H - .16f, k * 2.8f - .07f}, {W, H, k * 2.8f + .07f}, WOOD, 23, .7f, 0, 0, 56);
    m.box({0, 0, Dp - .025f}, {W, .10f, Dp}, CREAM, 255, .5f, 0, 0, 36); m.box({0, 0, 0}, {.025f, .10f, Dp}, CREAM, 255, .5f, 0, 0, 5); m.box({W - .025f, 0, 0}, {W, .10f, Dp}, CREAM, 255, .5f, 0, 0, 6);
    // solid outer walls and slab, which also keep the sun out
    m.box({-.3f, 0, 0}, {-.02f, H + .1f, SHOP_D}, 0xEFE3CC, 20, .95f, 0, 0, 2); m.box({SHOP_W + .02f, 0, 0}, {SHOP_W + .3f, H + .1f, SHOP_D}, 0xEFE3CC, 20, .95f, 0, 0, 1);
    m.box({-.3f, 0, SHOP_D + .02f}, {SHOP_W + .3f, H + .1f, SHOP_D + .3f}, 0xEFE3CC, 20, .95f); m.box({-.3f, H + .01f, -.02f}, {SHOP_W + .3f, H + .1f, SHOP_D + .3f}, CREAM, 255, .9f);
    // front: wooden shopfront with a stall riser, big panes and a fascia
    MeshData g;
    auto post = [&](float x, float hw = .05f) { m.box({x - hw, .55f, -.12f}, {x + hw, 2.62f, .10f}, CREAM, 255, .45f); };
    auto bay = [&](float a, float b) {
        m.box({a, 0, -t}, {b, .55f, t}, TEAL, 23, .5f); m.box({a, .55f, -.2f}, {b, .61f, .18f}, CREAM, 255, .45f); m.box({a, 2.56f, -.12f}, {b, 2.66f, .1f}, CREAM, 255, .45f); m.box({a, 2.06f, -.06f}, {b, 2.11f, .05f}, CREAM, 255, .45f);
        int n = std::max(1, int(std::round((b - a) / 1.55f))); for (int k = 0; k <= n; k++) post(a + (b - a) * k / n);
        for (int k = 0; k < n; k++) { float x = a + (b - a) * (k + .5f) / n, q = (b - a) / n / 2 - .09f; m.box({x - q, .14f, -t - .02f}, {x + q, .46f, -t}, 0x277F79, 23, .5f); }
        g.box({a, .6f, -.01f}, {b, 2.6f, .01f}, 0xCFE6E8, 255, .05f, 0, 0, 48);
    };
    bay(.0f, DOOR_X0 - .08f); bay(DOOR_X1 + .08f, W);
    for (float x : {DOOR_X0, DOOR_X1}) m.box({x - .09f, 0, -.17f}, {x + .09f, 2.66f, .17f}, CREAM, 255, .45f);
    m.box({DOOR_X0, 2.3f, -.12f}, {DOOR_X1, 2.42f, .12f}, CREAM, 255, .45f); g.box({DOOR_X0, 2.42f, -.01f}, {DOOR_X1, 2.6f, .01f}, 0xCFE6E8, 255, .05f, 0, 0, 48); m.box({DOOR_X0, 2.58f, -.12f}, {DOOR_X1, 2.66f, .12f}, CREAM, 255, .45f);
    m.box({DOOR_X0 + .1f, .0f, .35f}, {DOOR_X1 - .1f, .012f, 1.25f}, NAVY, 255, .95f, 0, 0, 4);
    if (W < SHOP_W) { m.box({W, 0, -t}, {SHOP_W, 2.66f, t}, 0x6F7F7C, 23, .8f); for (float x = W + .5f; x < SHOP_W; x += .62f) m.box({x - .015f, .1f, -t - .015f}, {x + .015f, 2.5f, -t}, 0x4F5D5B, 255, .8f); for (float y : {.5f, 2.0f}) m.box({W, y, -t - .03f}, {SHOP_W, y + .12f, -t}, 0x59686A, 23, .8f); }
    m.box({-.3f, 2.66f, -.14f}, {SHOP_W + .3f, H + .02f, .14f}, NAVY, 255, .5f); m.box({-.3f, 2.64f, -.2f}, {SHOP_W + .3f, 2.72f, .16f}, 0xC9A14A, 255, .35f, .7f); m.box({-.3f, H - .02f, -.26f}, {SHOP_W + .3f, H + .08f, .16f}, CREAM, 255, .5f);
    for (float x : {-.18f, SHOP_W + .18f}) m.box({x - .16f, 0, -.22f}, {x + .16f, 2.7f, .16f}, CREAM, 22, .9f);
    shell = r.addDynamic(m); glass = r.addDynamic(g);

    MeshData d, p;  // one sliding door leaf, 1 m wide, origin at its left foot
    for (float x : {.02f, .93f}) d.box({x, .02f, -.025f}, {x + .05f, 2.3f, .025f}, TEAL, 255, .4f); d.box({.02f, .02f, -.025f}, {.98f, .30f, .025f}, TEAL, 23, .4f); d.box({.02f, 2.22f, -.025f}, {.98f, 2.3f, .025f}, TEAL, 255, .4f); d.box({.86f, .9f, -.05f}, {.89f, 1.4f, .05f}, 0xC9A14A, 255, .3f, .9f);
    p.box({.06f, .3f, -.005f}, {.94f, 2.22f, .005f}, 0xCFE6E8, 255, .05f, 0, 0, 48);
    panel = r.addDynamic(d); pane = r.addDynamic(p);

    MeshData q;
    const float X = 150;
    auto strip = [&](float z0, float z1, uint32_t c, int code, float y = 0) { q.quad({-X, y, z1}, {X, y, z1}, {X, y, z0}, {-X, y, z0}, c, code, .85f); };
    strip(KERB_Z + .22f, 0, 0xC4B8A2, 28); strip(KERB_Z - .02f, KERB_Z + .22f, 0xDAD2C2, 22, .004f); strip(ROAD_Z, KERB_Z - .02f, 0x9A938A, 27); strip(ROAD_Z - .24f, ROAD_Z, 0xDAD2C2, 22, .004f); strip(QUAY_Z - .1f, ROAD_Z - .24f, 0xCBBFA9, 28);
    q.box({-X, -4, QUAY_Z - .45f}, {X, .06f, QUAY_Z - .1f}, STONE, 22, .9f, 0, 0, 52);
    for (float x = -94; x < 95; x += 2.35f) { q.box({x - .03f, 0, QUAY_Z - .03f}, {x + .03f, .98f, QUAY_Z + .03f}, NAVY, 255, .45f, .4f); }
    for (float y : {.42f, .70f, .95f}) q.box({-95, y, QUAY_Z - .018f}, {95, y + .04f, QUAY_Z + .018f}, y > .9f ? 0xA8743F : NAVY, y > .9f ? 23 : 255, .45f);
    q.quad({-260, -.03f, 140}, {260, -.03f, 140}, {260, -.03f, 0}, {-260, -.03f, 0}, 0x8FA868, 31, 1);
    q.box({-150, -.05f, 16.2f}, {150, 3.3f, 40}, STONE, 22, .95f, 0, 0, 36); q.box({-150, 3.3f, 31.4f}, {150, 7.1f, 60}, STONE, 22, .95f, 0, 0, 36);
    for (float x : {-95.4f, 95.4f}) q.box({x - .25f, 0, QUAY_Z}, {x + .25f, .8f, 0}, STONE, 22, .9f);
    ground = r.addDynamic(q);
    MeshData s; for (int k = 0; k < 24; k++) for (int j = 0; j < 12; j++) { float x0 = -700 + k * 58.4f, z1 = QUAY_Z - .4f - j * 50.f; s.quad({x0, -1.6f, z1}, {x0 + 58.4f, -1.6f, z1}, {x0 + 58.4f, -1.6f, z1 - 50}, {x0, -1.6f, z1 - 50}, 0x2A7F8C, 30, .1f); }
    sea = r.addDynamic(s);
    MeshData u; u.box({-.5f, 0, -.5f}, {.5f, 1, .5f}, 0xFFFFFF, 5, .6f); cube = r.addDynamic(u);
}

void Town::draw(DrawList& out, const World& w, float door, float time, vec3 eye) const {
    Inst id = makeInst({});
    for (int m : {shell, ground, sea}) out.opaque.push_back({m, id});
    out.glass.push_back({glass, id});
    // from inside the shop only the street and sea can be seen, through the front windows
    bool indoors = eye.z > .3f; for (auto& d : fixed) if (!indoors || d.inst.m[11] < .5f) out.opaque.push_back(d);
    for (int k = 0; k < 2; k++) {
        mat4 m = k ? mat4::translate({DOOR_X1 + door * .92f, 0, .06f}) * mat4::scale({-1, 1, 1}) : mat4::translate({DOOR_X0 - door * .92f, 0, .06f});
        if (k) m = mat4::translate({DOOR_X1 + door * .92f, 0, .06f}) * mat4::rotY(PI);
        out.opaque.push_back({panel, makeInst(m)}); out.glass.push_back({pane, makeInst(m)});
    }
    for (float x = 1.25f; x < w.area().w * CELL; x += 2.5f) for (float z = 1.4f; z < w.area().d * CELL; z += 2.8f) out.opaque.push_back({pendant, makeInst(mat4::translate({x, SHOP_H - .55f, z}))});
    struct Boat { float x, z, yaw; int k; }; static const Boat moored[] = {{-9, -18.2f, PI / 2, 1}, {3, -18.4f, PI / 2 + .1f, 0}, {15, -18.1f, -PI / 2, 2}, {27, -18.3f, PI / 2, 1}, {-24, -18.3f, -PI / 2, 0}, {-42, -18.2f, PI / 2, 2}, {48, -18.3f, PI / 2, 0}, {70, -18.2f, -PI / 2, 1}, {-20, -60, .8f, 0}, {40, -110, 2.f, 2}, {-60, -95, 1.4f, 0}};
    static const uint32_t none = 0xFFFFFF; int n = 0;
    for (auto& b : moored) { float t = time * .8f + n++ * 1.7f; out.opaque.push_back({boats[b.k], makeInst(mat4::translate({b.x, -1.52f + std::sin(t) * .06f, b.z}) * mat4::rotY(b.yaw + std::sin(t * .4f) * .03f) * mat4::rotZ(std::sin(t * .9f) * .045f) * mat4::rotX(std::sin(t * .7f + 1) * .02f), none)}); }
    for (int k = 0; k < 4; k++) out.opaque.push_back({buoy, makeInst(mat4::translate({-50.f + k * 34, -1.55f + std::sin(time * 1.1f + k) * .1f, -40.f - k * 6}) * mat4::rotZ(std::sin(time + k * 2) * .12f))});
    if (w.minute < 19.5f * 60) for (int k = 0; k < 6; k++) {  // gulls: some circling, some perched on the rail
        if (k < 4) { float a = time * (.16f + .02f * k) + k * 1.6f, R = 12.f + k * 5; mat4 m = mat4::translate({4 + std::cos(a) * R, 9.f + k * 1.7f + std::sin(time * .5f + k) * .8f, -26 + std::sin(a) * R * .8f}) * mat4::rotY(-a) * mat4::rotZ(.25f) * mat4::scale({1.6f, 1.6f, 1.6f}); out.opaque.push_back({gull, makeInst(m)}); float f = std::sin(time * 5 + k) * (.5f + .5f * std::sin(time * .6f + k * 2)) * .5f; for (int s = 0; s < 2; s++) out.opaque.push_back({wing, makeInst(m * mat4::translate({s ? -.04f : .04f, .2f, 0}) * mat4::rotY(s ? PI : 0) * mat4::rotZ(f + .08f))}); }
        else out.opaque.push_back({gull, makeInst(mat4::translate({k == 4 ? 1.2f : 9.4f, .99f, QUAY_Z}) * mat4::rotY(k + std::floor(time * .3f + k) * .8f))});
    }
}

Lighting Town::light(const World& w, float minute, float) const {
    Lighting l; float h = minute / 60, a = (h - 5.6f) / 14.4f * PI;
    l.sunDir = normalize({std::cos(a) * .95f, std::max(.04f, std::sin(a) * .92f), -.52f});
    float up = std::sin(a), low = 1 - smooth(.05f, .55f, up); l.night = smooth(18.9f, 20.3f, h);
    vec3 noon{2.05f, 1.88f, 1.62f}, gold{2.35f, 1.18f, .52f}; l.sunCol = mixf(noon, gold, low) * (1 - smooth(19.0f, 20.0f, h));
    vec3 topD{.16f, .40f, .78f}, lowD{.58f, .76f, .88f}, topG{.24f, .30f, .55f}, lowG{1.0f, .62f, .42f}, topN{.010f, .018f, .048f}, lowN{.040f, .058f, .115f};
    l.skyTop = mixf(mixf(topD, topG, low), topN, l.night); l.skyLow = mixf(mixf(lowD, lowG, low * .85f), lowN, l.night); l.fog = mixf(l.skyLow, vec3{.6f, .7f, .78f} * (1 - l.night), .25f * (1 - l.night));
    l.lamps = lampPos; l.shop = w.lights ? 1.f : 0.f; l.shopSize = {w.area().w * CELL, SHOP_H, w.area().d * CELL}; l.exposure = mixf(1.02f, 1.28f, l.night);
    if (w.truck.lamps) { vec3 f = forward(w.truck.yaw); vec3 p = w.truck.pos + f * (w.bigTruck ? 2.4f : 1.6f) + vec3{0, w.bigTruck ? .90f : .72f, 0}; l.beam = {p.x, p.y, p.z, 2.6f * (.35f + .65f * l.night)}; vec3 d = normalize(f + vec3{0, -.13f, 0}); l.beamDir = {d.x, d.y, d.z, 0}; }
    return l;
}
