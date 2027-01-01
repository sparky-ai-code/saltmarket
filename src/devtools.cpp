// Screenshots of set scenes, and a play-through driven by the same key and mouse state a person produces.
#include <algorithm>
#include <cstdio>
#include <filesystem>

#include "game.h"

int takeShots(Game& g, const std::string& dir, const std::string& only, int w, int h) {
    g.render.quality = g.render.safe ? SAFE_QUALITY : Renderer::Quality{1, 4, true}; auto shot = [&](const std::string& n, auto setup) {
        if (!only.empty() && only.find(n) == std::string::npos) return; g.world.newGame(); g.demo(g.world); g.world.players[0].active = true; g.screen = Screen::Play; g.panel = Panel::None; g.place = {}; g.freeze = true; g.hud = true; g.input = {}; g.input.focus = false; g.feet = {4, 0, 3}; g.time = 12; g.tab = Tab::Order; setup();
        for (int k = 0; k < 40; k++) { g.update(1 / 30.f); if (k > 33) g.draw(w, h); } g.render.saveImage(dir + "/" + n + ".ppm"); printf("%s gpu %.1f ms, %d instances, %zu triangles\n", n.c_str(), g.render.gpuMs, g.render.drawn, g.render.tris); fflush(stdout); };
    auto look = [&](vec3 from, vec3 at) { g.feet = from; g.lookAtPoint(at); };
    shot("title", [&] { g.screen = Screen::Title; }); shot("street", [&] { look({12, 0, -10.5f}, {6, 2.1f, 0}); }); shot("aisle", [&] { look({1.2f, 0, 6.1f}, {9, 1.0f, 6.1f}); }); shot("shop", [&] { look({4, 0, 1.6f}, {9, .9f, 8}); }); shot("shelf", [&] { look({3.2f, 0, 5.9f}, {3.0f, 1.1f, 5}); });
    shot("tills", [&] { look({7.5f, 0, 4.0f}, {8.2f, .9f, 0}); }); shot("harbour", [&] { look({-6, 0, -9}, {14, 1.5f, -20}); }); shot("night", [&] { g.world.minute = 20.6f * 60; look({13, 0, -10.8f}, {6, 2.0f, 0}); }); shot("nightshop", [&] { g.world.minute = 20.6f * 60; look({9, 0, 3.4f}, {4, .9f, 9}); }); shot("dusk", [&] { g.world.minute = 18.6f * 60; look({20, 0, -10}, {-10, 3, -7}); });
    shot("truck", [&] { g.world.truck.driver = 0; g.world.truck.pos = {30, 0, -8}; for (int k = 0; k < 6; k++) { Box b; b.id = g.world.nextId++; b.prod = uint8_t(k * 5); b.count = 5; b.at = BoxAt::Truck; b.slot = uint8_t(k); g.world.boxes.push_back(b); } }); shot("depot", [&] { look({66, 0, -9}, {74, 2, 0}); });
    shot("place", [&] { g.place.on = true; g.place.kind = F_SHELF; look({9.5f, 0, 3.4f}, {10.6f, 0, 5.4f}); }); shot("carry", [&] { Box b; b.id = g.world.nextId++; b.prod = 1; b.count = 7; b.open = true; b.at = BoxAt::Player; b.holder = 1; g.world.boxes.push_back(b); g.world.players[0].box = b.id; look({2.8f, 0, 6.1f}, {2.4f, 1.1f, 5}); });
    for (int k = 0; k < int(Tab::COUNT); k++) shot("tab" + std::to_string(k), [&] { g.panel = Panel::Computer; g.tab = Tab(k); g.cart[2] = 2; g.cart[9] = 1; for (int d = 1; d < 9; d++) { DayStats s; s.day = 14 + d; s.revenue = 40000 + d * 9000; s.stock = d == 4 ? 120000 : 30000; g.world.history.push_back(s); } });
    shot("price", [&] { g.panel = Panel::Price; g.priceProduct = 22; }); shot("summary", [&] { g.panel = Panel::Summary; g.world.dayOver = true; g.world.today = {23, 184250, 61200, 31000, 6500, 1420, 8000, 142, 6, 611, 0}; }); shot("pause", [&] { g.panel = Panel::Pause; });
    for (bool card : {false, true}) shot(card ? "card" : "cash", [&] { Furn& f = g.world.furn[0]; for (auto& s : g.world.staff) s.furn = 0; f.till = {}; f.till.phase = TillPhase::Pay; f.till.card = card; for (int p : {0, 1, 4, 8, 14, 22, 28}) f.till.items.push_back({uint8_t(p), true}); f.till.total = 2215; f.till.given = 3000; f.till.player = 0; g.world.players[0].till = f.id; g.typed = "221"; g.cash = 500; Customer c; c.id = 90001; c.seed = 11; c.state = CS::Checkout; c.till = f.id; c.pos = f.toWorld(TILL_CUSTOMER); c.yaw = f.yaw() + PI; g.world.customers.push_back(c); f.till.cust = c.id; });
    shot("scan", [&] { Furn& f = g.world.furn[0]; for (auto& s : g.world.staff) s.furn = 0; f.till = {}; f.till.phase = TillPhase::Scanning; int k = 0; for (int p : {0, 1, 4, 8, 14, 22, 28, 2, 6}) f.till.items.push_back({uint8_t(p), k++ < 3}); f.till.player = 0; g.world.players[0].till = f.id; Customer c; c.id = 90001; c.seed = 21; c.state = CS::Checkout; c.till = f.id; c.pos = f.toWorld(TILL_CUSTOMER); c.yaw = f.yaw() + PI; g.world.customers.push_back(c); f.till.cust = c.id; });
    return 0;
}

int bench(Game& g) {
    platform::vsync(false); g.render.profile = true; const Renderer::Quality qs[] = {QUALITY[0], QUALITY[1], QUALITY[2]}; const char* names[] = {"fast", "good", "best"};
    for (int q = 0; q < 3; q++) for (int scene = 0; scene < 2; scene++) {
        g.world.newGame(); g.demo(g.world); g.world.players[0].active = true; g.screen = Screen::Play; g.panel = Panel::None; g.hud = true; g.input = {}; g.render.quality = qs[q]; g.feet = scene ? vec3{12, 0, -10.5f} : vec3{4, 0, 1.6f}; g.lookAtPoint(scene ? vec3{6, 2.1f, 0} : vec3{9, .9f, 8});
        for (int k = 0; k < 30; k++) { g.update(1 / 60.f); g.draw(1920, 1080); platform::swap(); } std::vector<double> t; for (int k = 0; k < 150; k++) { double a = platform::now(); g.update(1 / 60.f); g.draw(1920, 1080); platform::swap(); t.push_back((platform::now() - a) * 1000); }
        std::sort(t.begin(), t.end()); printf("%-5s %-6s median %.1f ms  slowest 5%% %.1f ms  gpu %.1f ms\n", names[q], scene ? "street" : "shop", t[75], t[142], g.render.gpuMs);
        const char* pn[] = {"shadows", "depth", "colour", "sky/glass", "ao", "bloom/post"}; const double* m = g.render.passMs; double v[] = {m[0], m[1], m[2], m[3], m[4], m[5]}; for (int k = 0; k < 6; k++) printf("   %s %.1f", pn[k], v[k]); printf("   (%d drawn, %zu tris)\n", g.render.drawn, g.render.tris); fflush(stdout); }
    return 0;
}

// Phone-size pictures of the touch layout (2400 x 1080): the HUD cards, the two round buttons and the stick, with a box in
// hand, at a shelf, at the till and driving. Written as PNG files to dir.
int phoneShots(Game& g, const std::string& dir) {
    std::filesystem::create_directories(dir);
    const int w = 2400, h = 1080; bool touch = g.touchControls, uiTouch = g.ui.touch; float density = g.ui.density;
    g.touchControls = true; g.ui.touch = true; g.ui.density = 2.625f;
    auto shot = [&](const std::string& n, auto setup) {
        g.world.newGame(); g.demo(g.world); g.world.players[0].active = true; g.screen = Screen::Play; g.panel = Panel::None; g.place = {}; g.freeze = true; g.hud = true; g.input = {}; g.input.focus = false; g.feet = {4, 0, 3}; g.time = 12; g.tab = Tab::Order; setup();
        g.draw(w, h);  // sizes the canvas first, so the round buttons are laid out for this screen
        for (int k = 0; k < 30; k++) g.update(1 / 30.f);  // the buttons fade in, and aiming finds its target
        g.draw(w, h); g.render.saveImage(dir + "/" + n + ".png"); printf("%s\n", n.c_str()); fflush(stdout);
    };
    shot("walk", [&] { g.feet = {4, 0, 1.6f}; g.lookAtPoint({9, .9f, 8}); });
    shot("carry", [&] { Box b; b.id = g.world.nextId++; b.prod = 1; b.count = 7; b.open = true; b.at = BoxAt::Player; b.holder = 1; g.world.boxes.push_back(b); g.world.players[0].box = b.id; g.feet = {2.8f, 0, 6.1f}; g.lookAtPoint({2.4f, 1.1f, 5}); });
    shot("shelf", [&] {
        Box b; b.id = g.world.nextId++; b.prod = 1; b.count = 7; b.open = true; b.at = BoxAt::Player; b.holder = 1; g.world.boxes.push_back(b); g.world.players[0].box = b.id;
        Furn* shelf = nullptr; for (auto& f : g.world.furn) if (!shelf && f.kind == F_SHELF) shelf = &f;
        if (shelf) { g.feet = shelf->toWorld({-.3f, 0, 1.3f}); g.lookAtPoint(shelf->toWorld(shelf->def().slots[0].pos + vec3{0, .15f, 0})); } });
    shot("till", [&] { Furn& f = g.world.furn[0]; for (auto& s : g.world.staff) s.furn = 0; f.till = {}; f.till.phase = TillPhase::Scanning; int k = 0; for (int p : {0, 1, 4, 8, 14, 22, 28, 2, 6}) f.till.items.push_back({uint8_t(p), k++ < 3}); f.till.player = 0; g.world.players[0].till = f.id; Customer c; c.id = 90001; c.seed = 21; c.state = CS::Checkout; c.till = f.id; c.pos = f.toWorld(TILL_CUSTOMER); c.yaw = f.yaw() + PI; g.world.customers.push_back(c); f.till.cust = c.id; });
    shot("drive", [&] { g.world.truck.driver = 0; g.world.truck.pos = {30, 0, -8}; g.world.truck.speed = 6; });
    g.touchControls = touch; g.ui.touch = uiTouch; g.ui.density = density;
    return 0;
}

int selfTest(Game& g) {
    int bad = 0; auto check = [&](bool ok, const std::string& what) { printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str()); fflush(stdout); bad += !ok; }; World& w = g.world; g.set.bob = false;
    auto step = [&](float sec, auto each) { for (float t = 0; t < sec; t += 1 / 60.f) { each(); g.update(1 / 60.f); g.input.endFrame(); } }; auto wait = [&](float s) { step(s, [] {}); }; auto press = [&](int k) { g.input.pressed[k] = g.input.down[k] = true; g.update(1 / 60.f); g.input.endFrame(); g.input.down[k] = false; g.input.focus = true; }; auto click = [&](int b = 0) { g.input.mpressed[b] = g.input.mdown[b] = true; g.update(1 / 60.f); g.input.endFrame(); g.input.mdown[b] = false; }; auto stand = [&](vec3 p, vec3 at) { g.feet = p; g.lookAtPoint(at); wait(.1f); };
    // work on a scratch world; nothing here touches the player's saves
    w.newGame(); g.screen = Screen::Play; g.me().active = true; g.freeze = false; g.input.focus = true; wait(1.5f);
    Box* first = nullptr; for (auto& b : w.boxes) if (b.pos.y > .3f) first = &b; int id = first->id, prod = first->prod; stand({first->pos.x, 0, first->pos.z + 1.2f}, first->pos + vec3{0, .2f, 0}); check(g.target.kind == Target::Box && g.target.id == id, "aiming at a box finds it"); click(); check(g.me().box == id, "click lifts the box");
    Furn* shelf = &w.furn[2]; vec3 slot = shelf->toWorld(shelf->def().slots[4].pos + vec3{0, .15f, 0}); stand(shelf->toWorld({-.3f, 0, 1.3f}), slot); check(g.target.kind == Target::Slot && g.target.id == shelf->id, "aiming at a shelf bay finds it"); int before = w.findBox(id)->count; step(2.6f, [&] { g.input.mdown[0] = true; }); g.input.mdown[0] = false; int now = w.findBox(id)->count, on = w.stockOnShelves(prod); check(on > 5 && before - now == on, "holding the button stocks the shelf (" + std::to_string(on) + " units)");
    int c0 = w.findBox(id)->count; click(1); wait(.3f); check(w.findBox(id)->count == c0 + 1, "right click takes one back"); press('G'); wait(1); check(!g.me().box && w.findBox(id)->at == BoxAt::Ground && w.findBox(id)->rest, "G sets the box down and it comes to rest"); stand(shelf->toWorld({-.3f, 0, 1.3f}), slot); press('E'); check(g.panel == Panel::Price && g.priceProduct == prod, "E on a bay opens its price"); press(K_ESC); check(g.panel == Panel::None, "Escape closes the panel");
    stand({3.4f, 0, 1.3f}, SIGN_POS); check(g.target.kind == Target::Sign, "the window sign can be aimed at"); press('E'); check(w.open, "E opens the shop"); stand({5.45f, 0, 1.2f}, SWITCH_POS); press('E'); check(!w.lights, "light switch works"); press('E'); check(w.lights, "and back on");
    Furn* till = nullptr; for (auto& f : w.furn) if (f.kind == F_TILL) till = &f; stand(till->toWorld({0, 0, -1.4f}), till->toWorld({0, .6f, .3f})); if (g.target.id != till->id) stand(till->toWorld({0, 0, 1.6f}), till->toWorld({0, .6f, .3f})); press('E'); check(g.me().till == till->id, "E takes over the checkout"); int m0 = w.money, clicks = 0; std::string err;
    for (int k = 0; k < 60 * 240 && w.today.served < 3; k++) { Till& t = w.findFurn(g.me().till)->till; if (k % 12 == 0) { if (t.phase == TillPhase::Scanning) { size_t i = 0; while (i < t.items.size() && t.items[i].scanned) i++; if (i < t.items.size()) { g.draw(1600, 900); vec3 p = w.findFurn(g.me().till)->toWorld(g.beltSpots(t)[i]) + vec3{0, .04f, 0}; vec4 q = g.render.viewProj() * vec4{p.x, p.y, p.z, 1}; g.input.mx = (q.x / q.w * .5f + .5f) * 1600; g.input.my = (.5f - q.y / q.w * .5f) * 900; int wide, high; platform::size(wide, high); g.input.mx *= float(wide) / 1600; g.input.my *= float(high) / 900; g.input.mpressed[0] = true; clicks++; } } else if (t.phase == TillPhase::Pay) { if (t.card) { g.typed = std::to_string(t.total); } else g.cash = t.given - t.total; g.input.pressed[K_ENTER] = true; } } g.update(1 / 60.f); g.input.endFrame(); }
    check(w.today.served >= 3 && w.money == m0 + w.today.revenue, "served " + std::to_string(w.today.served) + " shoppers by clicking " + std::to_string(clicks) + " items"); press(K_ESC); check(!g.me().till, "Escape steps away from the till");
    Furn* desk = nullptr; for (auto& f : w.furn) if (f.kind == F_DESK) desk = &f; stand(desk->toWorld({0, 0, 1.4f}), desk->toWorld({0, .8f, 0})); press('E'); check(g.panel == Panel::Computer, "the desk opens the office"); g.closePanelForTest();
    size_t n = w.furn.size(); g.place.on = true; g.place.kind = F_PLANT; g.place.moveId = 0; stand({7, 0, 3}, {7.6f, 0, 4.6f}); click(); check(w.furn.size() == n + 1, "placing furniture works"); stand({3, 0, 3}, {3, 0, 1}); g.place.on = true; stand({4, 0, 3}, {4, 0, .9f}); click(); check(w.furn.size() == n + 1, "the doorway refuses furniture"); g.place.on = false;
    // the pickup run: order, drive, load, come back
    Cmd o; o.type = C::Order; o.a = 1; o.list = {{2, 2}}; g.send(o); wait(8); int ready = 0; for (auto& b : w.boxes) ready += b.pos.x > 60 && b.at == BoxAt::Ground; check(ready == 2, "a pickup order waits at the depot"); stand(w.truck.pos + vec3{0, 0, 1.9f}, w.truck.pos + vec3{.6f, .8f, 0}); press('E'); check(g.driving(), "E gets in the Hermit"); float x0 = w.truck.pos.x; step(9, [&] { g.input.down['W'] = w.truck.pos.x < 66; g.input.down[K_SPACE] = !g.input.down['W']; }); g.input.down['W'] = g.input.down[K_SPACE] = false; check(w.truck.pos.x > x0 + 45, "it drives (" + std::to_string(int(w.truck.pos.x - x0)) + " m)"); wait(1); press('E'); check(!g.driving(), "E gets out again");
    for (auto& b : w.boxes) if (b.pos.x > 60 && b.at == BoxAt::Ground) { stand({b.pos.x, 0, b.pos.z - 1.1f}, b.pos + vec3{0, .15f, 0}); click(); break; } check(g.me().box, "lifted a box at the depot"); vec3 bed = w.truckToWorld({0, .9f, -1.2f}); stand(bed + vec3{0, 0, 1.6f}, bed); click(); check(w.truckLoad() == 1, "the box goes in the truck bed");
    // walking into things
    stand({6, 0, 3}, {6, 1.6f, 14}); step(6, [&] { g.input.down['W'] = true; }); g.input.down['W'] = false; check(g.feet.z < w.area().d * CELL && g.feet.z > 3.2f, "walls stop you at z " + std::to_string(g.feet.z)); w.minute = DAY_END + 1; w.open = false; stand({3.4f, 0, 1.3f}, SIGN_POS); press('E'); wait(.1f); check(w.dayOver && g.panel == Panel::Summary, "E on the sign ends the day");
    // two copies of the game talking over a real socket
    { Net host, guest; std::string e; check(host.host(e), "co-op host starts " + e); World hw, gw; hw.players[0].active = true; RoomFinder look; double by = platform::now() + 3; hw.shopName = "GULL & CO"; hw.players[0].name = "Skipper"; while (look.rooms().empty() && platform::now() < by) { host.hostPoll(hw); look.poll(); } check(look.rooms().size() == 1 && look.rooms()[0].shop == "GULL & CO" && look.rooms()[0].host == "Skipper" && look.rooms()[0].players == 1 && look.rooms()[0].compatible, "the shop is found without an address"); if (look.rooms().empty()) return 1; check(guest.join(look.rooms()[0], "Tester", 3, e), "guest connects " + e); std::vector<Event> ev; bool alive = true; for (int k = 0; k < 80 && alive; k++) { host.hostPoll(hw); hw.tick(1 / 30.f); host.hostSend(hw, hw.events); hw.events.clear(); alive = guest.guestPoll(gw, ev); if (k == 40) { Cmd c; c.type = C::ToggleOpen; guest.send(c); } if (k == 50) { Cmd c; c.type = C::Move; c.x = 5; c.z = -2; guest.send(c); } platform::now(); double t = platform::now() + .004; while (platform::now() < t) {} } check(alive && guest.me() == 1 && hw.players[1].name == "Tester", "guest is let in"); check(hw.open && gw.open, "a guest's command reaches the host and comes back"); check(std::fabs(gw.players[1].pos.x - 5) < .01f && gw.furn.size() == hw.furn.size(), "both see the same shop"); guest.stop(); for (int k = 0; k < 20; k++) { host.hostPoll(hw); double t = platform::now() + .002; while (platform::now() < t) {} } check(!hw.players[1].active, "leaving frees the place"); }
    phoneShots(g, "phone-shots");  // the touch layout at phone size, uploaded by the Windows job
    printf(bad ? "%d checks FAILED\n" : "all checks passed\n", bad); return bad ? 1 : 0;
}
