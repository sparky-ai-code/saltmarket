#include "game.h"

#include <cstdio>

// ---------------------------------------------------------------- settings

void Settings::load() {
    std::string s = platform::readFile(platform::savePath("settings.txt")); size_t at = 0; bool ownLook = false;
    while (at < s.size()) {
        size_t e = s.find('\n', at); if (e == std::string::npos) e = s.size(); std::string l = s.substr(at, e - at); at = e + 1; if (!l.empty() && l.back() == '\r') l.pop_back(); size_t q = l.find('='); if (q == std::string::npos) continue;
        std::string k = l.substr(0, q), v = l.substr(q + 1); float f = strtof(v.c_str(), nullptr); if (!std::isfinite(f)) f = 0;
        if (k == "name" && !v.empty()) name = v.substr(0, 16); else if (k == "master") master = clampv(f, 0.f, 1.f); else if (k == "music") music = clampv(f, 0.f, 1.f); else if (k == "effects") effects = clampv(f, 0.f, 1.f);
        else if (k == "sens") sens = clampv(f, .2f, 3.f); else if (k == "fov") fov = clampv(f, 55.f, 100.f); else if (k == "quality") quality = clampv(int(f), 0, 2); else if (k == "fullscreen") fullscreen = f > 0; else if (k == "vsync") vsync = f > 0; else if (k == "bob") bob = f > 0; else if (k == "look") look = uint8_t(f);
        else if (k == "sticksens") stickSens = clampv(f, .5f, 2.f); else if (k == "looksens") { lookSens = clampv(f, .2f, 3.f); ownLook = true; } else if (k == "view") view = clampv(f, VIEW_MIN, VIEW_FULL); else if (k == "showfps") showFps = f > 0;
    }
    if (!ownLook) lookSens = sens;  // settings from 1.3 and before had one speed for both
}
void Settings::save() const {
    if (FILE* f = fopen(platform::savePath("settings.txt").c_str(), "wb")) { fprintf(f, "name=%s\nmaster=%.2f\nmusic=%.2f\neffects=%.2f\nsens=%.2f\nfov=%.0f\nquality=%d\nfullscreen=%d\nvsync=%d\nbob=%d\nlook=%d\nsticksens=%.2f\nlooksens=%.2f\nview=%.0f\nshowfps=%d\n", name.c_str(), master, music, effects, sens, fov, quality, fullscreen, vsync, bob, look, stickSens, lookSens, view, showFps); fclose(f); }
}

// ---------------------------------------------------------------- set-up

void Game::init(bool snd) {
    sound = snd; touchControls = platform::touchScreen(); ui.touch = touchControls; ui.density = platform::uiDensity() > 0 ? platform::uiDensity() : 2.625f;
    // a phone renderer that failed here leaves the game for main to build again with the full one
    if (!render.init()) { if (!render.phoneFailed) platform::fatal("OpenGL could not be set up"); return; }
    town.init(render); people.init(render); Town::circles(posts);
    const char* sh[] = {"p_box", "p_bag", "p_can", "p_bottle", "p_carton", "p_jar", "p_tub", "p_eggs", "p_round", "p_leafy", "p_roll"}; for (int i = 0; i < 11; i++) shapeMesh[i] = render.mesh(sh[i]);
    const char* fu[] = {"shelf", "fridge", "produce", "freezer", "rack", "till", "selfco", "desk", "palm", "bin", "tank", "lantern"}; for (int i = 0; i < F_COUNT; i++) furnMesh[i] = render.mesh(fu[i]);
    mBoxC = render.mesh("box_closed"); mBoxO = render.mesh("box_open"); mTag = render.mesh("tag"); mSwitch = render.mesh("switch"); for (int i = 0; i < 3; i++) mLitter[i] = render.mesh("litter" + std::to_string(i));
    mBag = render.mesh("bag"); mBasket = render.mesh("basket"); mTruck = render.mesh("truck"); mTruckGlass = render.mesh("truck_glass"); mWheel = render.mesh("wheel"); mSteer = render.mesh("steering"); mCrab = render.mesh("crab"); mFridgeG = render.mesh("fridge_glass"); mFreezerG = render.mesh("freezer_glass"); mTankG = render.mesh("tank_glass"); mBroom = render.mesh("broom");
    mPickup = render.mesh("pickup_body"); mPickupGlass = render.mesh("pickup_glass"); mPickupHead = render.mesh("pickup_head"); mPickupTail = render.mesh("pickup_tail"); mPickupWheel = render.mesh("pickup_wheel"); mPickupSteer = render.mesh("pickup_steering"); mPickupGate = render.mesh("pickup_tailgate");
    thumbs(); demo(title); if (sound) audio::init();
}

void Game::demo(World& w) const {
    w.newGame(); w.money = 1284050; w.level = 14; w.licences = 0x7F; w.expansion = 2; w.wall = 0; w.reputation = 88; w.day = 23; w.today.day = 23; w.players[0].active = false; w.furn.clear(); w.boxes.clear();
    int id = 1; auto put = [&](int k, int gx, int gz, int rot) { Furn f; f.id = id++; f.kind = uint8_t(k); f.gx = gx; f.gz = gz; f.rot = uint8_t(rot); f.slots.resize(FURN[size_t(k)].slots.size()); w.furn.push_back(f); };
    put(F_TILL, 12, 1, 2); put(F_TILL, 18, 1, 2); put(F_SELF, 24, 1, 0); put(F_SELF, 26, 1, 0);
    for (int x : {4, 7, 10, 13}) { put(F_SHELF, x, 9, 0); put(F_SHELF, x, 8, 2); } for (int x : {4, 7, 10}) { put(F_SHELF, x, 14, 0); put(F_SHELF, x, 13, 2); }
    for (int x : {3, 6, 9}) put(F_FRIDGE, x, 18, 2); put(F_PRODUCE, 26, 6, 3); put(F_PRODUCE, 26, 9, 3); put(F_PRODUCE, 26, 12, 3); put(F_FREEZER, 18, 8, 0); put(F_FREEZER, 18, 13, 0); put(F_RACK, 20, 19, 2); put(F_RACK, 16, 19, 2); put(F_DESK, 0, 14, 1); put(F_BIN, 0, 18, 1); put(F_PLANT, 11, 3, 0); put(F_PLANT, 0, 0, 0); put(F_TANK, 0, 4, 1); put(F_LAMP, 0, 8, 0); w.nextId = id;
    std::array<int, 4> next{}; for (auto& f : w.furn) for (size_t i = 0; i < f.slots.size(); i++) { size_t x = size_t(f.def().fix); for (size_t t = 0; t < PRODUCTS.size(); t++) { size_t p = size_t(next[x]++) % PRODUCTS.size(); if (PRODUCTS[p].fix == f.def().fix) { f.slots[i].prod = uint8_t(p); int cap = slotCapacity(f.def().slots[i], PRODUCTS[p]); f.slots[i].count = int16_t(std::max(1, cap - int((p * 7 + i * 3) % 5) * cap / 9)); break; } } }
    for (auto& f : w.furn) if (f.kind == F_RACK) for (int i = 0; i < 9; i++) if (i != 5) { Box b; b.id = w.nextId++; b.prod = uint8_t((i * 5 + f.id * 3) % 39); b.count = int16_t(PRODUCTS[b.prod].perBox()); b.at = BoxAt::Rack; b.holder = f.id; b.slot = uint8_t(i); w.boxes.push_back(b); }
    for (int r : {R_CASHIER, R_CASHIER, R_STOCKER, R_PORTER, R_HOST}) { Cmd c; c.type = C::Hire; c.a = r; w.apply(0, c); }
    w.minute = 10.5f * 60; w.open = true; w.layoutRev++; for (int i = 0; i < 95 * 30; i++) { w.tick(1 / 30.f); w.events.clear(); }
}

void Game::startSlot(int s, bool fresh) {
    slot = s; std::string p = platform::savePath("shop" + std::to_string(s + 1) + ".sav"); done = {};
    if (fresh) world.newGame(); else if (!world.load(p)) { status = "That save could not be read"; return; } else { int on = 0; for (size_t k = 0; k < PRODUCTS.size(); k++) on += world.stockOnShelves(int(k)); bool sold = world.today.served > 0; done = {on > 0 || sold, on > 0 || sold, world.open || sold, sold, world.today.stock > 0}; }
    for (auto& pl : world.players) pl = {}; me().active = true; me().name = set.name; me().look = set.look; feet = {4, 0, -4.2f}; yaw = 0; pitch = 0; screen = Screen::Play; panel = world.dayOver ? Panel::Summary : Panel::None; place = {}; cart = {}; builtRev = ~0u; toasts.clear(); fade = 0; belts.clear(); smoothed.clear();
    if (fresh) { toast("Welcome to the quay. This shop is yours now."); saveNow(); }
    if (touchControls) { std::string spot = platform::launchExtra("saltmarket.spot"); if (!spot.empty()) placeForTest(spot); }
}
bool Game::saveNow() { if (net.mode() == Net::Mode::Guest) return false; bool ok = world.save(platform::savePath("shop" + std::to_string(slot + 1) + ".sav")); if (!ok) toast("Could not write the save file", true); return ok; }
void Game::send(const Cmd& c) { if (net.mode() == Net::Mode::Guest) net.send(c); else world.apply(myIndex(), c); }
void Game::send(C t, int a, int b, int c, int d) { Cmd k; k.type = t; k.a = a; k.b = b; k.c = c; k.d = d; send(k); }
void Game::toast(const std::string& t, bool bad) { if (!toasts.empty() && toasts.back().t == t && toasts.back().age < 2) { toasts.back().age = 0; return; } toasts.push_back({t, 0, bad}); if (toasts.size() > 5) toasts.erase(toasts.begin()); }
void Game::lookAtPoint(vec3 p) { vec3 d = p - eye(); yaw = std::atan2(d.x, d.z); pitch = std::atan2(d.y, std::hypot(d.x, d.z)); }

// ---------------------------------------------------------------- simulation and events

void Game::handle(const Event& e) {
    if (e.to >= 0 && e.to != myIndex()) return;
    vec3 d = e.pos - feet; float l = std::hypot(d.x, d.z), v = e.pos.x == 0 && e.pos.z == 0 ? 1.f : 1 / (1 + l * l * .03f), pan = l > .5f ? clampv((d.z * std::sin(yaw) - d.x * std::cos(yaw)) / l, -1.f, 1.f) * .6f : 0; static Rng r(9); float p = r.range(.94f, 1.06f);
    auto play = [&](Snd s, float k = 1, float pi = 1) { if (sound && screen == Screen::Play) audio::play(s, v * k, pan, p * pi); };
    switch (e.type) {
        case Ev::Beep: play(Snd::Beep, .8f, 1 / p); break; case Ev::Coins: play(Snd::Coins); break; case Ev::CardOk: play(Snd::Card, 1, 1 / p); break; case Ev::Bell: play(Snd::Bell, .8f); break; case Ev::PickUp: play(Snd::PickUp); break; case Ev::Drop: play(Snd::Drop); break;
        case Ev::Place: play(Snd::Place); if (l < 4) done.stocked = true; break; case Ev::TakeItem: play(Snd::Take, .7f); break; case Ev::Shelf: play(Snd::Place, .6f); break; case Ev::OpenBox: play(Snd::Tear); break; case Ev::Trash: play(Snd::Trash); break; case Ev::Sign: play(Snd::Switch); play(Snd::Bell, .5f); if (world.open) done.opened = true; break;
        case Ev::Switch: play(Snd::Switch); break; case Ev::Build: play(Snd::Build); break; case Ev::Sweep: play(Snd::Sweep); break; case Ev::Unstick: play(Snd::Card, .8f); break; case Ev::Horn: play(e.a ? Snd::Horn : Snd::Notify); break; case Ev::Paid: floaters.push_back({"+" + money(e.a), e.pos}); done.served = true; break;
        case Ev::LevelUp: play(Snd::LevelUp); toast(e.text + ". Check the office for new options."); break; case Ev::DayEnd: play(Snd::LevelUp, .6f); if (screen == Screen::Play) { place.on = false; panel = Panel::Summary; } break;
        case Ev::Toast: play(Snd::Notify, .35f); toast(e.text); break; case Ev::Error: play(Snd::Error, .8f); if (!e.text.empty()) toast(e.text, true); break;
    }
}

void Game::simulate(float dt) {
    if (net.mode() == Net::Mode::Guest) {
        std::vector<Event> ev; if (!net.guestPoll(world, ev)) { net.stop(); screen = Screen::Join; panel = Panel::None; builtRev = ~0u; status = net.ending().empty() ? "The host closed the shop" : net.ending(); return; }
        for (auto& e : ev) handle(e); return;
    }
    net.hostPoll(world); bool paused = panel == Panel::Pause || panel == Panel::Settings; if (net.mode() == Net::Mode::Host) paused = false;
    acc = std::min(acc + dt, .25f);
    while (acc >= 1 / 30.f) { acc -= 1 / 30.f; if (!paused && !freeze) world.tick(1 / 30.f); }
    auto ev = std::move(world.events); world.events.clear(); for (auto& e : ev) handle(e);
    if (net.mode() == Net::Mode::Host) { netEvents.insert(netEvents.end(), ev.begin(), ev.end()); if ((netT += dt) > 1 / 14.f) { netT = 0; net.hostSend(world, netEvents); netEvents.clear(); } }
    if ((saveT += dt) > 90 && !freeze) { saveT = 0; saveNow(); }
}

// ---------------------------------------------------------------- moving about

void Game::collide(vec3& p, float r) const {
    auto walls = world.solids(); for (auto& b : world.boxes) if (b.at == BoxAt::Ground && b.rest) { AABB a = world.boxBounds(b); if (a.hi.y > .2f && a.lo.y < 1.4f) walls.push_back(a); }
    if (!driving()) { float c = std::fabs(std::cos(world.truck.yaw)), s = std::fabs(std::sin(world.truck.yaw)); vec3 t = world.truck.pos; float hw = world.truckHalfW(), hl = world.truckHalfL(), hx = hw * c + hl * s, hz = hw * s + hl * c; walls.push_back({{t.x - hx, 0, t.z - hz}, {t.x + hx, 1.8f, t.z + hz}}); }
    for (int pass = 0; pass < 3; pass++) {
        for (auto& a : walls) {
            if (a.lo.y > 1.7f || a.hi.y < .15f) continue;
            float cx = clampv(p.x, a.lo.x, a.hi.x), cz = clampv(p.z, a.lo.z, a.hi.z), dx = p.x - cx, dz = p.z - cz, d = std::hypot(dx, dz);
            if (d >= r) continue;
            if (d > 1e-5f) { p.x = cx + dx / d * r; p.z = cz + dz / d * r; }
            else { float l = p.x - a.lo.x, q = a.hi.x - p.x, n = p.z - a.lo.z, f = a.hi.z - p.z, m = std::min({l, q, n, f}); if (m == l) p.x = a.lo.x - r; else if (m == q) p.x = a.hi.x + r; else if (m == n) p.z = a.lo.z - r; else p.z = a.hi.z + r; }
        }
        for (auto& c : posts) { float dx = p.x - c.x, dz = p.z - c.y, d = std::hypot(dx, dz), m = r + c.z; if (d < m && d > 1e-5f) { p.x = c.x + dx / d * m; p.z = c.y + dz / d * m; } }
    }
}

void Game::walk(float dt) {
    vec3 f = forward(yaw), s{-f.z, 0, f.x}, d; if (input.down['W']) d += f; if (input.down['S']) d += f * -1; if (input.down['D']) d += s; if (input.down['A']) d += s * -1;
    static vec3 vel; bool any = length(d) > .1f; vec3 want = any ? normalize(d) * (input.down[K_SHIFT] ? 5.0f : 3.1f) : vec3{}; vel = mixf(vel, want, 1 - std::exp(-dt * 13)); if (length(vel) < .02f) vel = {};
    vec3 before = feet; feet += vel * dt; collide(feet, .23f); float moved = distXZ(before, feet); stepT += moved; me().phase += moved;
    if (stepT > (input.down[K_SHIFT] ? 1.15f : .82f)) { stepT = 0; static Rng r(2); if (sound) audio::play(feet.z > 0 ? Snd::Step : Snd::StepOut, .30f, r.range(-.15f, .15f), r.range(.85f, 1.15f)); }
}

void Game::drive(float dt) {
    Truck& t = world.truck; float gas = float(input.down['W']) - float(input.down['S']), turn = float(input.down['A']) - float(input.down['D']);
    // the long Hermit is heavier and longer: it gets going more slowly (much more with a full bed), tops out lower and turns wider
    const bool big = world.bigTruck; const float top = big ? 11.f : 13.f, pull = big ? .6f / (1 + .025f * float(world.truckLoad())) : 1.f;
    if (gas > 0) t.speed += (t.speed < 0 ? 12.f : 5.5f * pull * (1 - t.speed / top)) * dt; else if (gas < 0) t.speed -= (t.speed > 0 ? 11.f : 4.f) * dt; else t.speed *= std::exp(-dt * .9f);
    if (input.down[K_SPACE]) t.speed *= std::exp(-dt * 5); t.speed = clampv(t.speed, -4.f, top); if (!gas && std::fabs(t.speed) < .08f) t.speed = 0;
    const float lock = big ? .48f : .58f;
    t.steer += (turn * (lock / (1 + std::fabs(t.speed) * .16f)) - t.steer) * (1 - std::exp(-dt * 7));
    float ny = wrapAngle(t.yaw + t.speed / (big ? 3.f : 2.05f) * std::tan(t.steer) * dt); vec3 np = t.pos + forward(ny) * (t.speed * dt), f = forward(ny), push; 
    const float front = big ? 1.6f : .85f, back = big ? -1.6f : -.95f, girth = big ? .9f : .66f;
    for (float o : {front, back}) { vec3 c = np + f * o, q = c; collide(q, girth); if (q.z > KERB_Z + 3.4f) q.z = KERB_Z + 3.4f; push += q - c; }
    if (length(push) > .002f) { float hit = std::fabs(t.speed); np += push; t.speed *= std::exp(-dt * 9); if (hit > 3 && sound && holdT <= 0) { audio::play(Snd::Drop, std::min(1.f, hit * .1f)); holdT = .5f; } } holdT -= dt;
    // people on the road make you brake
    for (auto& c : world.customers) { vec3 d = c.pos - np; float ah = dot(d, f), si = std::fabs(d.x * f.z - d.z * f.x); if (si < (big ? 1.3f : 1.1f) && ah * (t.speed >= 0 ? 1 : -1) > 0 && std::fabs(ah) < (big ? 3.2f : 2.6f)) { t.speed = 0; np = t.pos; } }
    t.pos = {np.x, 0, np.z}; t.yaw = ny; if (touchControls) t.lamps = world.minute < 6 * 60 || world.minute > 18.5f * 60; else if (input.pressed['L']) t.lamps = !t.lamps;  // a phone's lamps come on by themselves in the dark
    if (input.pressed['H']) send(C::Horn); if (input.pressed['V']) cabView = !cabView;
    feet = t.pos + vec3{f.z, 0, -f.x} * 1.35f;
    Cmd c; c.type = C::DriveTruck; c.x = t.pos.x; c.z = t.pos.z; c.y = t.speed; c.yaw = t.yaw; c.pitch = t.steer; c.a = t.lamps; send(c);
    if (input.pressed['E'] && std::fabs(t.speed) < 2) { send(C::LeaveTruck); collide(feet, .25f); yaw = t.yaw; pitch = 0; }
}

// A passenger sits where their seat is, moving with the Hermit. The mouse looks about; E gets out on the seat's side.
void Game::ride(float) {
    target = {};
    int seat = world.seatOf(myIndex());
    if (seat <= 0) return;
    float ty = 0; vec3 tp = glide(-50, world.truck.pos, world.truck.yaw, &ty);
    if (input.pressed['E']) {
        vec3 side = xform(mat4::rotY(ty), {seat == 1 ? -1.35f : 1.35f, 0, world.seatLocal(seat).z});
        send(C::LeaveTruck); feet = tp + side; collide(feet, .25f); pitch = 0;
        return;
    }
    feet = tp + xform(mat4::rotY(ty), world.seatLocal(seat));
}

// ---------------------------------------------------------------- aiming and doing

static float raySlot(const Furn& f, vec3 o, vec3 d, vec3 at, vec3 size, float pad) {
    mat4 inv = mat4::rotY(-f.yaw()); vec3 lo = xform(inv, o - f.center()), ld = xform(inv, d); return rayBox(lo, ld, {{at.x - size.x / 2, at.y - .05f, at.z - size.z / 2 - pad}, {at.x + size.x / 2, at.y + size.y, at.z + size.z / 2 + pad}});
}
void Game::aim() {
    target = {}; vec3 o = eye(), d = lookDir(yaw, pitch); const float REACH = 3.0f; bool holding = me().box != 0; float block = REACH;
    auto offer = [&](Target::Kind k, int id, int s, float t) { if (t >= 0 && t < REACH && t < target.dist) target = {k, id, s, t}; };
    for (auto& w : world.walls()) { float t = rayBox(o, d, w); if (t >= 0) block = std::min(block, t); }
    for (auto& f : world.furn) {
        AABB a = f.solid(); a.lo.y = 0; float t = rayBox(o, d, a); if (t < 0 || t > REACH) continue;
        bool walled = f.kind == F_SHELF || f.kind == F_FRIDGE;  // solid back and ends, so only the front gives access
        if (walled && xform(mat4::rotY(-f.yaw()), d).z > -.25f) { offer(Target::Furniture, f.id, -1, t); continue; }
        float best = 1e9f; int bi = -1; for (size_t i = 0; i < f.slots.size(); i++) { float q = raySlot(f, o, d, f.def().slots[i].pos, f.def().slots[i].size, .06f); if (q >= 0 && q < best) { best = q; bi = int(i); } }
        if (bi >= 0) { offer(Target::Slot, f.id, bi, t); continue; }
        for (size_t i = 0; i < f.def().boxSlots.size(); i++) { float q = raySlot(f, o, d, f.def().boxSlots[i], {.64f, .5f, .5f}, .05f); if (q >= 0 && q < best) { best = q; bi = int(i); } }
        if (bi >= 0) { if (Box* b = world.rackBox(f.id, bi); b && !holding) offer(Target::Box, b->id, bi, t); else offer(Target::RackSlot, f.id, bi, t); continue; }
        offer(Target::Furniture, f.id, -1, t);
    }
    if (!holding) for (auto& b : world.boxes) { if (b.at == BoxAt::Ground) offer(Target::Box, b.id, -1, rayBox(o, d, world.boxBounds(b)) - .02f); else if (b.at == BoxAt::Truck) { vec3 p = world.truckToWorld(world.truckSlot(b.slot)), s = PRODUCTS[b.prod].boxSize(); offer(Target::Box, b.id, -1, rayBox(o, d, {p - vec3{.3f, 0, .3f}, p + vec3{.3f, s.y, .3f}}) - .25f); } }
    for (auto& l : world.litter) offer(Target::Litter, l.id, -1, rayBox(o, d, {l.pos - vec3{.16f, .01f, .16f}, l.pos + vec3{.16f, .10f, .16f}}));
    offer(Target::Sign, 0, -1, rayBox(o, d, {SIGN_POS - vec3{.42f, .2f, .12f}, SIGN_POS + vec3{.42f, .2f, .12f}}));
    offer(Target::Switch, 0, -1, rayBox(o, d, {SWITCH_POS - vec3{.09f, .10f, .05f}, SWITCH_POS + vec3{.09f, .10f, .05f}}));
    offer(Target::Skip, 0, -1, rayBox(o, d, {SKIP_POS - vec3{.8f, 0, .5f}, SKIP_POS + vec3{.8f, 1.15f, .5f}}));
    // the bed takes boxes at any time; the cab can be entered only while a seat is free
    if (world.freeSeat() >= 0 || holding) {
        mat4 inv = mat4::rotY(-world.truck.yaw); vec3 lo = xform(inv, o - world.truck.pos), ld = xform(inv, d); const bool big = world.bigTruck;
        offer(Target::Truck, 0, -1, rayBox(lo, ld, big ? AABB{{-.95f, .2f, -2.55f}, {.95f, 1.6f, -.3f}} : AABB{{-.7f, .2f, -1.66f}, {.7f, holding ? 1.6f : 1.05f, .15f}}));
        if (world.freeSeat() >= 0) offer(Target::Truck, 1, -1, rayBox(lo, ld, big ? AABB{{-.95f, .1f, -.3f}, {.95f, 1.95f, 2.55f}} : AABB{{-.65f, .1f, .15f}, {.65f, 1.85f, 1.5f}}));
    }
    if (target.dist > block + .12f) target = {};
}

void Game::updatePlacement() {
    if (input.pressed[K_ESC] || input.mpressed[1]) { place.on = false; input.pressed[K_ESC] = false; return; }
    if (input.pressed['R'] || input.wheel != 0) place.rot = (place.rot + (input.wheel < 0 ? 3 : 1)) & 3;
    vec3 o = eye(), d = lookDir(yaw, pitch); float t = d.y < -.05f ? std::min(4.5f, -o.y / d.y) : 4.5f; vec3 p = o + d * t; Furn g; g.kind = uint8_t(place.kind); g.rot = uint8_t(place.rot);
    place.gx = int(std::floor(p.x / CELL - g.cw() * .5f + .5f)); place.gz = int(std::floor(p.z / CELL - g.cd() * .5f + .5f)); place.why = ""; place.ok = world.canPlace(place.kind, place.gx, place.gz, place.rot, place.moveId, &place.why);
    if (place.ok && !place.moveId && world.money < FURN[size_t(place.kind)].price) { place.ok = false; place.why = "Not enough money"; }
    if (place.moveId && input.pressed['X']) { send(C::SellFurn, place.moveId); place.on = false; return; }
    if (input.mpressed[0]) { if (!place.ok) { toast(place.why, true); if (sound) audio::play(Snd::Error, .8f); return; } send(place.moveId ? C::MoveFurn : C::PlaceNew, place.moveId ? place.moveId : place.kind, place.gx, place.gz, place.rot); if (place.moveId || !input.down[K_SHIFT]) place.on = false; }
}

void Game::act(float dt) {
    actT -= dt; Box* held = world.findBox(me().box); bool lmb = input.mpressed[0], use = input.pressed['E']; Furn* f = target.kind == Target::Furniture || target.kind == Target::Slot || target.kind == Target::RackSlot ? world.findFurn(target.id) : nullptr;
    if (held) {
        if (target.kind == Target::Slot && actT <= 0 && (input.mdown[0] || input.mdown[1])) { bool put = input.mdown[0]; if (!(put && held->count == 0 && !lmb)) { send(put ? C::StockOne : C::UnstockOne, target.id, target.slot); actT = lmb || input.mpressed[1] ? .26f : .085f; } }
        else if (target.kind == Target::RackSlot && (lmb || use)) send(C::RackBox, target.id, target.slot);
        else if (target.kind == Target::Truck && (lmb || use)) send(C::LoadTruck);
        else if ((target.kind == Target::Skip || (f && f->kind == F_BIN)) && (lmb || use)) send(C::TrashBox);
        if (input.pressed['Q']) send(C::OpenBox);
        if (input.pressed['G'] || input.pressed['F']) { bool toss = input.pressed['F']; vec3 fw = forward(yaw), s = PRODUCTS[held->prod].boxSize(); Cmd c; c.type = C::DropBox; vec3 p = feet + fw * .72f; vec3 q = p; collide(q, .24f); if (distXZ(p, q) > .05f) p = feet + fw * .3f; c.x = p.x; c.y = toss ? 1.1f : std::max(.02f, .95f - s.y); c.z = p.z; c.yaw = std::round(yaw / (PI / 2)) * PI / 2; if (toss) { c.yaw = yaw; c.pitch = 4.2f; } send(c); }
        return;
    }
    switch (target.kind) {
        case Target::Box: if (lmb || use) { send(C::TakeBox, target.id); done.lifted = true; } break;
        case Target::Slot: { if (!f) break; Slot& s = f->slots[size_t(target.slot)]; if (use && s.prod != NONE) { priceProduct = s.prod; panel = Panel::Price; } if (input.pressed['X'] && s.count == 0) send(C::ClearLabel, target.id, target.slot); break; }
        case Target::Furniture: if (f && (use || lmb)) { if (f->kind == F_DESK) { panel = Panel::Computer; if (sound) audio::play(Snd::Click); } else if (f->kind == F_TILL) send(C::ManTill, f->id); else if (f->kind == F_SELF && f->till.stuck) send(C::Unstick, f->id); } break;
        case Target::Sign: if (use || lmb) { if (world.minute >= DAY_END && !world.open) send(C::EndDay); else send(C::ToggleOpen); } break;
        case Target::Switch: if (use || lmb) send(C::ToggleLights); break;
        case Target::Litter: if (input.down['E'] || input.mdown[0]) { static float sweep = 0; static int which = 0; if (which != target.id) { which = target.id; sweep = 0; } if (sweep == 0 && sound) audio::play(Snd::Sweep, .7f); if ((sweep += dt) > .7f) { send(C::Sweep, target.id); sweep = 0; } } break;
        case Target::Truck: if (use) { send(C::EnterTruck); camYaw = 0; } break;
        default: break;
    }
    if (f && input.pressed['M']) { place = {}; place.on = true; place.kind = f->kind; place.moveId = f->id; place.rot = f->rot; }
}

// Where goods sit on the checkout, in the till's own space.
std::vector<vec3> Game::beltSpots(const Till& t) const {
    std::vector<vec3> v; int wait = 0, bag = 0;
    for (auto& i : t.items) if (i.scanned) { v.push_back({.52f + (bag % 4) * .165f, .925f + float(bag / 12) * .16f, .20f + (bag / 4 % 3) * .16f}); bag++; } else { int k = std::min(wait, 11); v.push_back({-.03f - (k / 2) * .19f, wait > 11 ? 1.1f : .92f, .24f + (k % 2) * .20f}); wait++; }
    return v;
}

void Game::tillInput() {
    Furn* f = world.findFurn(me().till); if (!f) return;
    if (input.pressed[K_ESC] || (input.pressed['E'] && f->till.phase != TillPhase::Pay)) { send(C::LeaveTill); input.pressed[K_ESC] = false; feet = f->toWorld(TILL_CASHIER); collide(feet, .23f); return; }
    Till& t = f->till;
    if (t.phase == TillPhase::Scanning && (input.mpressed[0] || input.pressed[K_SPACE])) {
        int best = -1; float bd = 1e9f; auto spots = beltSpots(t);
        if (input.mpressed[0]) {
            mat4 inv = inverse(render.viewProj()); int w, h; platform::size(w, h); float nx = input.mx / float(w) * 2 - 1, ny = 1 - input.my / float(h) * 2; vec4 a = inv * vec4{nx, ny, 0, 1}; vec3 dir = normalize(vec3{a.x / a.w, a.y / a.w, a.z / a.w} - cam.pos);
            for (size_t i = 0; i < t.items.size(); i++) if (!t.items[i].scanned) { vec3 p = f->toWorld(spots[i]), s = PRODUCTS[t.items[i].prod].size; float r = std::max(s.x, s.z) * .5f + .02f, q = rayBox(cam.pos, dir, {p - vec3{r, 0, r}, p + vec3{r, s.y + .02f, r}}); if (q >= 0 && q < bd) { bd = q; best = int(i); } }
        } else for (size_t i = 0; i < t.items.size() && best < 0; i++) if (!t.items[i].scanned) best = int(i);
        if (best >= 0) send(C::Scan, best);
    }
    if (t.phase == TillPhase::Pay) {
        if (t.card) { for (char c : input.text) if ((c >= '0' && c <= '9') && typed.size() < 7) { typed += c; if (sound) audio::play(Snd::Click, .6f); } if (input.pressed[K_BACK] && !typed.empty()) typed.pop_back(); if (input.pressed[K_ENTER]) { send(C::TakePay, atoi(typed.c_str())); typed.clear(); } }
        else if (input.pressed[K_ENTER]) { send(C::TakePay, cash); }
    } else { typed.clear(); cash = 0; }
}

void Game::closePanel() { panel = Panel::None; ui.focus.clear(); }

// ---------------------------------------------------------------- frame

void Game::update(float dt) {
    dt = std::min(dt, .1f); frameDt = dt; time += dt; frameNo++; fade = std::min(1.f, fade + dt * 1.6f);
    if (touchControls) touchFrame();
    if (input.pressed[K_F11]) { platform::toggleFullscreen(); set.fullscreen = !set.fullscreen; }
    for (auto& t : toasts) t.age += dt; std::erase_if(toasts, [](const Toast& t) { return t.age > 4.6f; }); for (auto& f : floaters) f.age += dt; std::erase_if(floaters, [](const Floater& f) { return f.age > 1.6f; });
    if (screen != Screen::Play) {
        if (screen == Screen::Join) finder.poll(); else finder.stop();
        titleT += dt; for (float k = 0; k < dt; k += 1 / 30.f) title.tick(1 / 30.f); title.events.clear(); title.open = true; if (title.minute > 20 * 60) { title.minute = DAY_START; } title.minute += dt * 1.5f;
        platform::captureMouse(false); if (sound) { audio::setMix(set.master, set.music, set.effects); audio::ambience(.8f, 0); } if (input.pressed[K_ESC] && screen != Screen::Title) screen = Screen::Title; return;
    }
    finder.stop(); simulate(dt); if (screen != Screen::Play) return;
    if (net.mode() == Net::Mode::Guest) { if (net.me() < 1) return; if (!arrived) { arrived = true; feet = {4 + net.me() * 1.2f, 0, -4.2f}; } }  // side by side, not inside each other
    bool till = me().till != 0, dr = driving(), rd = riding(), looking = panel == Panel::None && !till;
    if (looking && input.focus) { float k = .0021f * (touchControls ? set.lookSens : set.sens); if (dr && !cabView) { camYaw -= input.dx * k; camPitch = clampv(camPitch - input.dy * k, -.9f, .1f); } else { yaw = wrapAngle(yaw - input.dx * k); pitch = clampv(pitch - input.dy * k, -1.5f, 1.5f); } }
    if (panel == Panel::None) {
        if (till) tillInput();
        else if (dr) drive(dt);
        else if (rd) ride(dt);
        else { walk(dt); if (place.on) { updatePlacement(); target = {}; } else { aim(); act(dt); if (input.pressed['B']) { tab = Tab::Fittings; panel = Panel::Computer; } if (input.pressed[K_TAB]) panel = Panel::Computer; } }
        if (input.pressed[K_ESC]) { panel = Panel::Pause; if (net.mode() != Net::Mode::Guest) saveNow(); }
    } else if (input.pressed[K_ESC] || (input.pressed[K_TAB] && panel == Panel::Computer && ui.focus.empty())) { if (panel == Panel::Settings) { panel = Panel::Pause; set.save(); } else if (panel != Panel::Summary) closePanel(); }
    if ((moveT += dt) > .05f) { moveT = 0; Cmd c; c.type = C::Move; c.x = feet.x; c.z = feet.z; c.yaw = yaw; c.pitch = pitch; send(c); }
    platform::captureMouse(panel == Panel::None && me().till == 0 && input.focus);
    // camera
    Furn* tf = world.findFurn(me().till); cam.fov = set.fov * PI / 180;
    if (tf) { vec3 p = tf->toWorld({.02f, 1.66f, -.62f}); float ty = tf->yaw(); cam.pos = mixf(cam.pos, p, 1 - std::exp(-dt * 12)); cam.yaw = turnToward(cam.yaw, ty, dt * 8); cam.pitch += (-.50f - cam.pitch) * (1 - std::exp(-dt * 12)); yaw = ty; }
    else if (driving()) { Truck& t = world.truck; if (cabView) { cam.pos = t.pos + xform(mat4::rotY(t.yaw), world.seatLocal(0) + vec3{0, 1.08f, .16f}); cam.yaw = wrapAngle(t.yaw + camYaw); cam.pitch = pitch * .5f - .08f; camYaw = 0; } else { camYaw *= std::exp(-dt * (std::fabs(t.speed) > 2 ? .9f : 0.f)); float y = t.yaw + camYaw; vec3 want = t.pos + vec3{0, 1.35f, 0} - lookDir(y, camPitch) * (world.bigTruck ? 7.6f : 5.6f); want.y = std::max(want.y, .5f); want.z = std::min(want.z, -.5f); cam.pos = mixf(cam.pos, want, 1 - std::exp(-dt * 10)); cam.yaw = wrapAngle(y); cam.pitch = camPitch; } }
    else if (rd) { float ty = 0; vec3 tp = glide(-50, world.truck.pos, world.truck.yaw, &ty); cam.pos = tp + xform(mat4::rotY(ty), world.seatLocal(world.seatOf(myIndex())) + vec3{0, 1.08f, .16f}); cam.yaw = yaw; cam.pitch = pitch; }
    else { float b = set.bob ? std::sin(me().phase * 2 * PI / .82f) * .018f : 0; cam.pos = eye() + vec3{0, b, 0}; cam.yaw = yaw; cam.pitch = pitch; }
    if (sound) { audio::setMix(set.master, set.music, set.effects); audio::ambience(clampv(1 - smooth(-1.5f, 3, cam.pos.z), .15f, 1.f), world.truck.driver >= 0 ? (.12f + std::fabs(world.truck.speed) / 13) / (1 + distXZ(world.truck.pos, cam.pos) * .08f) : 0); if ((gullT -= dt) < 0) { static Rng r(4); gullT = r.range(9, 26); if (world.minute < 19 * 60) audio::play(Snd::Gull, cam.pos.z < 0 ? .4f : .10f, r.range(-.7f, .7f), r.range(.85f, 1.15f)); } }
    bool someone = false; auto closeTo = [&](vec3 p) { someone |= p.x > DOOR_X0 - .8f && p.x < DOOR_X1 + .8f && std::fabs(p.z) < 1.5f; }; for (auto& c : world.customers) if (c.state != CS::Passing) closeTo(c.pos); for (auto& s : world.staff) closeTo(s.pos); for (auto& p : world.players) if (p.active) closeTo(p.pos); closeTo(feet); door += ((someone ? 1.f : 0.f) - door) * (1 - std::exp(-dt * 6));
    for (int k = 0; k < 40; k++) if (cart[size_t(k)] < 0) cart[size_t(k)] = 0;
}

vec3 Game::glide(int id, vec3 p, float y, float* oy) {
    auto [it, fresh] = smoothed.try_emplace(id); Smooth& s = it->second; if (fresh || distXZ(s.p, p) > 1.6f) { s.p = p; s.yaw = y; }
    float k = 1 - std::exp(-frameDt * 16); s.p = mixf(s.p, p, k); s.yaw = wrapAngle(s.yaw + wrapAngle(y - s.yaw) * k); s.seen = frameNo; *oy = s.yaw; return s.p;
}

// The solid backs of shelves and fridges. Neighbours that stand in line are joined, so a whole aisle hides what is behind it.
static std::vector<ShelfBack> shelfBacks(const World& w) {
    std::vector<ShelfBack> out;
    for (auto& f : w.furn) {
        if (f.kind != F_SHELF && f.kind != F_FRIDGE) continue;
        const bool fridge = f.kind == F_FRIDGE; const float z = fridge ? -.47f : -.235f; vec3 a = f.toWorld({-.75f, 0, z}), b = f.toWorld({.75f, 0, z});
        ShelfBack n{{a.x, a.z}, {b.x, b.z}, fridge ? 2.1f : 1.92f}; if (n.a.x + n.a.y > n.b.x + n.b.y) std::swap(n.a, n.b);
        for (bool joined = true; joined;) {
            joined = false;
            for (size_t k = 0; k < out.size() && !joined; k++) {
                const ShelfBack o = out[k]; vec2 d = n.b - n.a, e = o.b - o.a; if (o.top != n.top || std::fabs(d.x * e.y - d.y * e.x) > .01f) continue;
                if (length(o.b - n.a) < .05f) n.a = o.a; else if (length(n.b - o.a) < .05f) n.b = o.b; else continue;
                out.erase(out.begin() + int64_t(k)); joined = true;
            }
        }
        out.push_back(n);
    }
    return out;
}

void Game::draw(int w, int h) {
    render.begin(w, h); ui.begin(render, input, w, h); bool play = screen == Screen::Play; const World& v = play ? world : title;
    if (v.layoutRev != builtRev || v.expansion != builtArea) { town.rebuild(render, v); builtRev = v.layoutRev; builtArea = v.expansion; goods.clear(); view.setShelfBacks(shelfBacks(v)); }
    if (!play) { float a = titleT * .035f; cam.pos = {8.5f + std::sin(a) * 6.5f, 2.3f + std::sin(a * 1.7f) * .3f, -10.6f + std::cos(a * 1.3f) * 1.1f}; vec3 d = vec3{6.6f, 1.95f, 1.5f} - cam.pos; cam.yaw = std::atan2(d.x, d.z); cam.pitch = std::atan2(d.y, std::hypot(d.x, d.z)); cam.fov = 1.02f; }
    view.begin(cam, float(w) / float(h), set.view, {v.area().w * CELL, SHOP_H, v.area().d * CELL}, render.lite); list.clear(); scene(v, play); Lighting l = town.light(v, v.minute, time); l.fade = play ? fade : 1; if (play && panel != Panel::None) l.sat = .82f; render.frame(list, cam, l, view, time);
    if (smoothed.size() > 200) std::erase_if(smoothed, [&](auto& s) { return s.second.seen + 60 < frameNo; });
    ui.clicked = false;
    // a new screen or panel starts at the top; the page can be panned only as far as its last frame reached
    unsigned key = unsigned(screen) * 16 + unsigned(panel) + (me().till ? 100u : 0u);
    if (key != pageKey) { pageKey = key; pageOy = 0; }
    pageOy = clampv(pageOy, 0.f, std::max(0.f, ui.contentH - ui.H + 12));
    ui.oy = play ? 0.f : pageOy;
    switch (screen) {
        case Screen::Title: titleUi(); break; case Screen::Slots: slotsUi(); break; case Screen::Join: joinUi(); break; case Screen::Settings: titleUi(); break;
        case Screen::Play:
            if (net.mode() == Net::Mode::Guest && net.me() < 1) { ui.card(ui.W / 2 - 220, 400, 440, 90); ui.center("Joining the shop...", ui.W / 2, 430, 26, 0x22384F, FONT_BOLD); break; }
            if (hud) hudUi(); ui.oy = pageOy; if (panel == Panel::None && me().till) tillUi();
            if (panel == Panel::Pause || panel == Panel::Settings) pauseUi(); else if (panel == Panel::Computer) computerUi(); else if (panel == Panel::Price) priceUi(); else if (panel == Panel::Summary) summaryUi();
            break;
    }
    if (screen == Screen::Settings) settingsUi();
    if (ui.clicked && sound) audio::play(Snd::Click, .7f);
    if (input.mpressed[0] && !ui.clicked && ui.hot.empty()) ui.focus.clear();
    ui.oy = 0;  // the buttons and stick stay where the thumbs are
    if (touchControls) {
        touchDraw();
        bool typing = ui.focus == "name" || ui.focus == "shop";  // the phone's keyboard comes up for a name, and only then
        if (typing != keyboardUp) { keyboardUp = typing; platform::showKeyboard(typing); }
    }
    if (set.showFps && play) { std::string t = std::to_string(int(fps + .5f)) + " fps"; float half = ui.width(t, 15, FONT_BOLD) / 2 + 9; ui.rect(ui.W / 2 - half, 4, half * 2, 24, 0x0F2233, .6f, 8); ui.center(t, ui.W / 2, 7, 15, 0xFFF6E3, FONT_BOLD); }
    render.flushUi();
}
