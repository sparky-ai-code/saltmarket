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

void Town::place(const Renderer& r, std::vector<Part>& to, int mesh, const mat4& m, uint32_t tint) const {
    vec3 lo = r.meshLo(mesh), hi = r.meshHi(mesh), h = (hi - lo) * .5f; Part p{{mesh, makeInst(m, tint)}, xform(m, (lo + hi) * .5f), {}};
    const float* a = p.item.inst.m; p.half = {std::fabs(a[0]) * h.x + std::fabs(a[1]) * h.y + std::fabs(a[2]) * h.z, std::fabs(a[4]) * h.x + std::fabs(a[5]) * h.y + std::fabs(a[6]) * h.z, std::fabs(a[8]) * h.x + std::fabs(a[9]) * h.y + std::fabs(a[10]) * h.z};
    to.push_back(p);
}

void Town::init(Renderer& r) {
    auto put = [&](const char* n, vec3 p, float yaw, float s = 1, uint32_t tint = 0xFFFFFF) { place(r, fixed, r.mesh(n), mat4::translate(p) * mat4::rotY(yaw) * mat4::scale({s, s, s}), tint); };
    for (auto& p : PROPS) { put(p.mesh, {p.x, 0, p.z}, p.yaw, p.s); vec3 h = fixed.back().half; bool tree = std::string(p.mesh) == "tree"; shade.push_back({{p.x, .014f, p.z}, h.x * 2 * (tree ? 1.f : 1.2f), h.z * 2 * (tree ? 1.f : 1.25f), 0, tree ? .34f : .5f}); }
    for (auto& p : lampPosts()) { put(p.mesh, {p.x, 0, p.z}, p.yaw); vec3 l = vec3{p.x, 2.95f, p.z} + forward(p.yaw) * .58f; lampPos.push_back({l.x, l.y, l.z, 5.5f}); }
    // the row of houses along the street, skipping the shop and the depot. What lies behind them is the backdrop, in rebuild().
    static const char* kind[] = {"house_a", "house_b", "house_c", "house_d", "house_e", "house_f"}; static const float width[] = {7, 6, 8, 5.5f, 7.5f, 6.5f};
    static const uint32_t paint[] = {0xF3E2C4, 0xEDB9A0, 0xBFD9D2, 0xF2D58F, 0xD7C4DC, 0xE9E4DA, 0xE59C86, 0xA9C7DE};
    Rng g(11);
    auto row = [&](float x, float end, int dir, float z, float y) { int last = -1; while (dir > 0 ? x < end : x > end) { int k; do k = g.i(6); while (k == last); last = k; float w = width[k]; if (dir > 0 ? x + w > end + 2 : x - w < end - 2) break; put(kind[k], {x + dir * w / 2, y, z + g.range(0, .25f)}, PI, 1, paint[g.i(8)]); x += dir * (w + .06f); } };
    row(18.35f, 66, 1, 4.1f, 0); row(82.5f, 100, 1, 4.1f, 0); row(-.65f, -100, -1, 4.1f, 0);
    put("shop_upper", {0, 0, 0}, 0, 1, 0xF4E3C6);
    put("depot", {DEPOT_POS.x, 0, 4.1f}, PI, 1, 0xDCE3DF);
    boats[0] = r.mesh("boat_sail"); boats[1] = r.mesh("boat_fish"); boats[2] = r.mesh("boat_teal"); gull = r.mesh("gull"); wing = r.mesh("gull_wing"); pendant = r.mesh("pendant");
}

// A flat sheet cut into nu by nv pieces. The phone renderer lights corners, so big surfaces need corners to light.
static void sheet(MeshData& m, vec3 a, vec3 b, vec3 d, int nu, int nv, uint32_t color, int code, float rough) {
    vec3 u = (b - a) * (1.f / float(nu)), v = (d - a) * (1.f / float(nv));
    for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) { vec3 p = a + u * float(i) + v * float(j); m.quad(p, p + u, p + u + v, p + v, color, code, rough); }
}
static uint32_t stored(vec3 c) { auto f = [](float v) { return uint32_t(std::pow(clampv(v, 0.f, 1.f), 1 / 2.2f) * 255 + .5f); }; return f(c.x) << 16 | f(c.y) << 8 | f(c.z); }

// Everything out of reach that still shows over the roofs and out at sea, as one small model: a second row of plain
// houses, the hills, two islands and the lighthouse.
static void farScene(MeshData& q) {
    sheet(q, {-260, -.03f, 140}, {260, -.03f, 140}, {-260, -.03f, 0}, 13, 4, 0x8FA868, 31, 1);
    q.box({-150, -.05f, 16.2f}, {150, 3.3f, 30}, 0xB9AE9B, 22, .95f, 0, 0, 36);
    static const uint32_t paint[] = {0xE3D3B6, 0xD9AA93, 0xB1C8C2, 0xDDC382, 0xC6B4CB}; Rng g(11);
    for (float x = -100; x < 98;) {
        float w = g.range(5.5f, 8), h = 3.3f + g.range(6.5f, 9), top = h + g.range(2, 3), z0 = 17, z1 = 25, mid = 21, x1 = x + w;
        q.box({x, 3.3f, z0}, {x1, h, z1}, paint[g.i(5)], 255, .95f, 0, 0, 35); const uint32_t roof = 0xA8573F;
        q.quad({x1, h, z0}, {x, h, z0}, {x, top, mid}, {x1, top, mid}, roof, 255, .9f); q.quad({x1, h, z1}, {x1, h, z0}, {x1, top, mid}, {x1, top, mid}, roof, 255, .9f); q.quad({x, h, z0}, {x, h, z1}, {x, top, mid}, {x, top, mid}, roof, 255, .9f);
        x = x1 + .1f;
    }
    auto ridge = [&](float x0, float x1, float y, float z, float tall, int n, uint32_t color, bool seaward, float lean) {  // a skyline that leans back a little
        auto top = [&](int k) { float t = float(k) / float(n), a = x0 + (x1 - x0) * t; return vec3{a, y + tall * std::pow(std::max(0.f, std::sin(t * PI)), .6f) * (.72f + .18f * std::sin(a * .047f) + .10f * std::sin(a * .13f + 1)), z + lean}; };
        for (int k = 0; k < n; k++) { vec3 a = top(k), b = top(k + 1); if (seaward) q.quad({b.x, y, z}, {a.x, y, z}, a, b, color, 255, 1); else q.quad({a.x, y, z}, {b.x, y, z}, b, a, color, 255, 1); }
    };
    ridge(-250, 230, -2, 62, 40, 36, 0x7F9A5E, true, 26);
    ridge(-165, -15, -3, -260, 17, 14, 0x6E8C66, false, -10); ridge(50, 250, -3, -330, 21, 14, 0x6E8C66, false, -10);
    const float X = 58, Z = -78; q.box({X - 6, -3, Z - 5}, {X + 6, .6f, Z + 5}, 0x8A8377, 255, 1); float r = 2.1f, y = .6f;
    for (int k = 0; k < 5; k++) { q.box({X - r, y, Z - r}, {X + r, y + 3.2f, Z + r}, k & 1 ? 0xC0503C : 0xF1E9DA, 255, .8f); r -= .18f; y += 3.2f; }
    q.box({X - .9f, y, Z - .9f}, {X + .9f, y + 1.7f, Z + .9f}, 0xFFE2A0, 12, .4f); q.box({X - 1.3f, y + 1.7f, Z - 1.3f}, {X + 1.3f, y + 2.3f, Z + 1.3f}, 0xC0503C, 255, .8f);
}

void Town::rebuild(Renderer& r, const World& w) {
    r.resetDynamic(); built.clear(); const bool lite = r.lite;
    const float W = w.area().w * CELL, Dp = w.area().d * CELL, H = SHOP_H, t = .15f;
    const uint32_t CREAM = 0xF1E6D0, NAVY = 0x22384F, TEAL = 0x2F9C95, WOOD = 0x8A5F3D, STONE = 0xB9AE9B;
    uint32_t wall = WALLS[w.wall].color, fl = FLOORS[w.floor].color; int fs = FLOORS[w.floor].style;
    // the phone keeps the inside, the front and the outer walls apart, since it seldom needs all three
    MeshData front, indoors, outer; MeshData& m = front; MeshData& in = lite ? indoors : front; MeshData& out = lite ? outer : front;
    // inside
    if (!lite) {
        in.quad({0, 0, Dp}, {W, 0, Dp}, {W, 0, 0}, {0, 0, 0}, fl, fs, .4f);
        in.quad({0, H, 0}, {W, H, 0}, {W, H, Dp}, {0, H, Dp}, 0xF3EDE0, 255, .9f);
        in.quad({0, 0, 0}, {0, H, 0}, {0, H, Dp}, {0, 0, Dp}, wall, 33, .85f); in.quad({W, 0, Dp}, {W, H, Dp}, {W, H, 0}, {W, 0, 0}, wall, 33, .85f); in.quad({0, 0, Dp}, {0, H, Dp}, {W, H, Dp}, {W, 0, Dp}, wall, 33, .85f);
    } else {
        const int nx = w.area().w, nz = w.area().d;
        if (fs == 25) {  // a tiled floor: each tile is its own colour
            vec3 a = linear(fl), b = mixf(a, a.x >= .6f ? vec3{.86f, .83f, .76f} : vec3{.80f, .76f, .67f}, .85f); const uint32_t tile[2] = {fl, stored(b)};
            for (int z = 0; z < nz; z++) for (int x = 0; x < nx; x++) { float x0 = float(x) * CELL, z1 = float(z + 1) * CELL; in.quad({x0, 0, z1}, {x0 + CELL, 0, z1}, {x0 + CELL, 0, z1 - CELL}, {x0, 0, z1 - CELL}, tile[(x + z) & 1], 25, .22f); }
        } else sheet(in, {0, 0, Dp}, {W, 0, Dp}, {0, 0, 0}, nx, nz, fl, fs, .4f);
        sheet(in, {0, H, 0}, {W, H, 0}, {0, H, Dp}, nx / 2, nz / 2, 0xF3EDE0, 255, .9f);
        // the lower metre of the walls is panelled a shade darker
        uint32_t low = stored(linear(wall) * .8f); const float P = 1;
        for (bool up : {false, true}) { float y0 = up ? P : 0, y1 = up ? H : P; int ny = up ? 3 : 2; uint32_t c = up ? wall : low;
            sheet(in, {0, y0, 0}, {0, y1, 0}, {0, y0, Dp}, ny, nz / 2, c, 33, .85f); sheet(in, {W, y0, Dp}, {W, y1, Dp}, {W, y0, 0}, ny, nz / 2, c, 33, .85f); sheet(in, {0, y0, Dp}, {0, y1, Dp}, {W, y0, Dp}, ny, nx / 2, c, 33, .85f); }
    }
    for (int k = 1; k < int(Dp / 2.8f) + 1; k++) if (k * 2.8f < Dp - .2f) in.box({0, H - .16f, k * 2.8f - .07f}, {W, H, k * 2.8f + .07f}, WOOD, 23, .7f, 0, 0, 56);
    in.box({0, 0, Dp - .025f}, {W, .10f, Dp}, CREAM, 255, .5f, 0, 0, 36); in.box({0, 0, 0}, {.025f, .10f, Dp}, CREAM, 255, .5f, 0, 0, 5); in.box({W - .025f, 0, 0}, {W, .10f, Dp}, CREAM, 255, .5f, 0, 0, 6);
    // solid outer walls and slab, which also keep the sun out
    out.box({-.3f, 0, 0}, {-.02f, H + .1f, SHOP_D}, 0xEFE3CC, 20, .95f, 0, 0, 2); out.box({SHOP_W + .02f, 0, 0}, {SHOP_W + .3f, H + .1f, SHOP_D}, 0xEFE3CC, 20, .95f, 0, 0, 1);
    out.box({-.3f, 0, SHOP_D + .02f}, {SHOP_W + .3f, H + .1f, SHOP_D + .3f}, 0xEFE3CC, 20, .95f); out.box({-.3f, H + .01f, -.02f}, {SHOP_W + .3f, H + .1f, SHOP_D + .3f}, CREAM, 255, .9f);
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
    place(r, built, r.addDynamic(front), {}); if (lite) { place(r, built, r.addDynamic(indoors), {}); place(r, built, r.addDynamic(outer), {}); }
    glass = r.addDynamic(g);

    MeshData d, p;  // one sliding door leaf, 1 m wide, origin at its left foot
    for (float x : {.02f, .93f}) d.box({x, .02f, -.025f}, {x + .05f, 2.3f, .025f}, TEAL, 255, .4f); d.box({.02f, .02f, -.025f}, {.98f, .30f, .025f}, TEAL, 23, .4f); d.box({.02f, 2.22f, -.025f}, {.98f, 2.3f, .025f}, TEAL, 255, .4f); d.box({.86f, .9f, -.05f}, {.89f, 1.4f, .05f}, 0xC9A14A, 255, .3f, .9f);
    p.box({.06f, .3f, -.005f}, {.94f, 2.22f, .005f}, 0xCFE6E8, 255, .05f, 0, 0, 48);
    panel = r.addDynamic(d); pane = r.addDynamic(p);

    // the street and the quay, in one piece on a PC and in short lengths on a phone, so only the near ones are drawn
    const float X = 147; const int lengths = lite ? 14 : 1;
    for (int k = 0; k < lengths; k++) {
        MeshData q; const float x0 = -X + 2 * X / float(lengths) * float(k), x1 = -X + 2 * X / float(lengths) * float(k + 1); const int nx = lite ? 12 : 1;
        auto strip = [&](float z0, float z1, uint32_t c, int code, int nz, float y = 0) { sheet(q, {x0, y, z1}, {x1, y, z1}, {x0, y, z0}, nx, lite ? nz : 1, c, code, .85f); };
        strip(KERB_Z + .22f, 0, 0xC4B8A2, 28, 3); strip(KERB_Z - .02f, KERB_Z + .22f, 0xDAD2C2, 22, 1, .004f); strip(ROAD_Z, KERB_Z - .02f, 0x9A938A, 27, 4); strip(ROAD_Z - .24f, ROAD_Z, 0xDAD2C2, 22, 1, .004f); strip(QUAY_Z - .1f, ROAD_Z - .24f, 0xCBBFA9, 28, 3);
        q.box({x0, -4, QUAY_Z - .45f}, {x1, .06f, QUAY_Z - .1f}, STONE, 22, .9f, 0, 0, 52);
        for (float x = -94; x < 95; x += 2.35f) if (x >= x0 && x < x1) q.box({x - .03f, 0, QUAY_Z - .03f}, {x + .03f, .98f, QUAY_Z + .03f}, NAVY, 255, .45f, .4f, 0, lite ? 51 : 63);
        const float r0 = std::max(x0, -95.f), r1 = std::min(x1, 95.f);
        if (r0 < r1) for (float y : {.42f, .70f, .95f}) q.box({r0, y, QUAY_Z - .018f}, {r1, y + .04f, QUAY_Z + .018f}, y > .9f ? 0xA8743F : NAVY, y > .9f ? 23 : 255, .45f);
        for (float x : {-95.4f, 95.4f}) if (x >= x0 && x < x1) q.box({x - .25f, 0, QUAY_Z}, {x + .25f, .8f, 0}, STONE, 22, .9f);
        place(r, built, r.addDynamic(q), {});
    }
    MeshData far_; farScene(far_); backdrop = r.addDynamic(far_);
    MeshData s; for (int k = 0; k < 24; k++) for (int j = 0; j < 12; j++) { float x0 = -700 + k * 58.4f, z1 = QUAY_Z - .4f - j * 50.f; s.quad({x0, -1.6f, z1}, {x0 + 58.4f, -1.6f, z1}, {x0 + 58.4f, -1.6f, z1 - 50}, {x0, -1.6f, z1 - 50}, 0x2A7F8C, 30, .1f); }
    sea = r.addDynamic(s);
    MeshData u; u.box({-.5f, 0, -.5f}, {.5f, 1, .5f}, 0xFFFFFF, 5, .6f); cube = r.addDynamic(u);
}

void Town::draw(DrawList& out, const World& w, float door, float time, const View& seen, bool lite) const {
    Inst id = makeInst({});
    // on a phone the second part is the bare room, which shows through the open door even when its furniture is too far off to draw
    for (size_t k = 0; k < built.size(); k++) if (seen.wants(built[k].mid, built[k].half) || (lite && k == 1 && seen.front)) out.opaque.push_back(built[k].item);
    for (auto& p : fixed) if ((lite || seen.eye.z <= .3f || p.item.inst.m[11] < .5f) && seen.wants(p.mid, p.half)) out.opaque.push_back(p.item);
    if (lite) for (auto& b : shade) if (distXZ(b.at, seen.eye) < 30) out.blobs.push_back(b);
    const bool street = !seen.indoors || seen.front;
    if (street) (lite ? out.water : out.opaque).push_back({sea, id});
    if (street && (!seen.fogEnd || seen.fogEnd > 150)) out.opaque.push_back({backdrop, id});
    if (street) { Inst i = id; i.pad = 2; out.glass.push_back({glass, i}); }
    for (int k = 0; k < 2; k++) {
        mat4 m = k ? mat4::translate({DOOR_X1 + door * .92f, 0, .06f}) * mat4::scale({-1, 1, 1}) : mat4::translate({DOOR_X0 - door * .92f, 0, .06f});
        if (k) m = mat4::translate({DOOR_X1 + door * .92f, 0, .06f}) * mat4::rotY(PI);
        out.opaque.push_back({panel, makeInst(m)}); Inst p = makeInst(m); p.pad = 2; out.glass.push_back({pane, p});
    }
    for (float x = 1.25f; x < w.area().w * CELL; x += 2.5f) for (float z = 1.4f; z < w.area().d * CELL; z += 2.8f) if (seen.wants({x, SHOP_H - .28f, z}, {.2f, .28f, .2f})) out.opaque.push_back({pendant, makeInst(mat4::translate({x, SHOP_H - .55f, z}))});
    struct Boat { float x, z, yaw; int k; }; static const Boat moored[] = {{-9, -18.2f, PI / 2, 1}, {3, -18.4f, PI / 2 + .1f, 0}, {15, -18.1f, -PI / 2, 2}, {27, -18.3f, PI / 2, 1}, {-24, -18.3f, -PI / 2, 0}, {-42, -18.2f, PI / 2, 2}, {48, -18.3f, PI / 2, 0}, {70, -18.2f, -PI / 2, 1}};
    static const uint32_t none = 0xFFFFFF; int n = 0;
    for (auto& b : moored) { float t = time * .8f + n++ * 1.7f; if (seen.wants({b.x, 1, b.z}, {3, 4.5f, 3})) out.opaque.push_back({boats[b.k], makeInst(mat4::translate({b.x, -1.52f + std::sin(t) * .06f, b.z}) * mat4::rotY(b.yaw + std::sin(t * .4f) * .03f) * mat4::rotZ(std::sin(t * .9f) * .045f) * mat4::rotX(std::sin(t * .7f + 1) * .02f), none)}); }
    if (street && w.minute < 19.5f * 60) for (int k = 0; k < 6; k++) {  // gulls: some circling, some perched on the rail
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
