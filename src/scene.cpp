#include "game.h"

constexpr int THUMB_FURN = 40, THUMB_ROLE = 54, THUMB_CREW = 60;

void Game::item(int prod, const mat4& m) { const Product& p = PRODUCTS[size_t(prod)]; list.small.push_back({shapeMesh[size_t(p.shape)], makeInst(m * mat4::scale(p.size), p.color, float(prod))}); }

void Game::drawBox(const Box& b, const mat4& m, bool marked) {
    const Product& p = PRODUCTS[b.prod]; vec3 s = p.boxSize(); DrawItem d{b.open ? mBoxO : mBoxC, makeInst(m * mat4::scale(s))}; list.opaque.push_back(d); if (marked) list.marked.push_back(d);
    if (!b.open) {  // a little picture of the contents on the shipping label
        mat4 l = m * mat4::translate({s.x * .28f, s.y * .30f, s.z * .5f + .006f}); if (distXZ(xform(m, {}), cam.pos) < 7) render.text3d(p.name, l * mat4::translate({0, s.y * .075f, 0}), .035f, 0x22384F, FONT_BOLD, 0, s.x * .24f);
        return;
    }
    for (int i = 0; i < b.count; i++) { int layer = i / (p.px * p.pz), q = i % (p.px * p.pz); item(b.prod, m * mat4::translate({(q % p.px - (p.px - 1) * .5f) * p.size.x, .025f + float(layer) * p.size.y, ((p.pz - 1) * .5f - float(q / p.px)) * p.size.z})); }
}

static mat4 tagAt(const Furn& f, const SlotDef& s) {
    vec3 p{s.pos.x, s.pos.y - .022f, .252f};
    if (f.kind == F_FRIDGE) p.z = .372f; else if (f.kind == F_PRODUCE) { p.z = s.pos.z + .232f; p.y = s.pos.y + .0f; } else if (f.kind == F_FREEZER) p = {s.pos.x, .80f, .437f};
    return mat4::translate(f.center()) * mat4::rotY(f.yaw()) * mat4::translate(p);
}

void Game::drawFurn(const World& w, const Furn& f, bool marked) {
    mat4 m = mat4::translate(f.center()) * mat4::rotY(f.yaw()); float dist = distXZ(f.center(), cam.pos); DrawItem body{furnMesh[f.kind], makeInst(m)}; list.opaque.push_back(body); if (marked) list.marked.push_back(body);
    if (f.kind == F_FRIDGE) list.glass.push_back({mFridgeG, makeInst(m)}); if (f.kind == F_FREEZER) list.glass.push_back({mFreezerG, makeInst(m)});
    if (f.kind == F_TANK) { list.glass.push_back({mTankG, makeInst(m)}); for (int k = 0; k < 3; k++) { float t = time * (.12f + .05f * k) + k * 2.1f; list.opaque.push_back({mCrab, makeInst(m * mat4::translate({std::sin(t) * .55f, .74f, -.02f + .11f * std::sin(t * 1.7f + k)}) * mat4::rotY(std::cos(t) > 0 ? .5f : -.5f) * mat4::rotZ(std::sin(time * 9 + k) * .04f))}); } }
    for (size_t i = 0; i < f.slots.size() && dist < 45; i++) {
        const Slot& s = f.slots[i]; if (s.prod == NONE) continue; const SlotDef& d = f.def().slots[i]; const Product& p = PRODUCTS[s.prod]; mat4 sm = m * mat4::translate(d.pos) * mat4::rotX(d.tilt);
        for (int k = 0; k < s.count; k++) { vec3 at = slotItemPos(d, p, k); mat4 q = sm * mat4::translate(at); if (p.shape == Shape::Round || p.shape == Shape::Leafy) q = q * mat4::rotY(float((k * 37 + int(i) * 11) % 63) * .1f); item(s.prod, q); }
        if (dist < 9) { mat4 t = tagAt(f, d); list.opaque.push_back({mTag, makeInst(t)}); render.text3d(money(w.price[s.prod]), t * mat4::translate({0, -.008f, .0045f}), .040f, 0x22384F, FONT_BOLD, 0, .12f); }
    }
    if (f.kind == F_TILL || f.kind == F_SELF) {
        auto& show = belts[f.id * (&w == &title ? -1 : 1)]; const Till& t = f.till; if (show.size() > t.items.size()) show.clear(); auto spots = beltSpots(t);
        for (size_t i = 0; i < t.items.size(); i++) {
            vec3 want = spots[i]; if (f.kind == F_SELF) want = t.items[i].scanned ? vec3{.20f + float(i % 2) * .15f, .925f + float(i / 4) * .14f, -.24f + float(i / 2 % 2) * .17f} : vec3{-.18f, .60f, .20f};
            if (show.size() <= i) show.push_back(f.kind == F_SELF ? vec3{-.18f, .9f, .5f} : vec3{-1.15f, 1.1f, .7f}); show[i] = mixf(show[i], want, 1 - std::exp(-frameDt * 9)); if (f.kind == F_SELF && !t.items[i].scanned) continue;
            vec3 z = PRODUCTS[t.items[i].prod].size; float k = std::min(1.f, .165f / std::max(z.x, z.z)); item(t.items[i].prod, m * mat4::translate(show[i]) * mat4::rotY(f.kind == F_TILL ? PI + float(i % 3) * .12f : .1f) * mat4::scale({k, k, k}));
        }
        bool staffed = w.tillStaffed(f); vec3 p = f.kind == F_TILL ? vec3{1.16f, 1.60f, .106f} : vec3{.40f, 1.52f, -.36f}; if (f.kind == F_TILL) render.text3d(staffed ? "OPEN" : "CLOSED", m * mat4::translate(p), .075f, staffed ? 0xFFF3D0 : 0xF3C0B0, FONT_BOLD, .6f, .17f);
        if (f.till.stuck) { float b = std::sin(time * 5) * .04f; vec3 at = f.toWorld({0, 1.95f + b, 0}); render.text3d("!", mat4::translate(at) * mat4::rotY(cam.yaw + PI), .42f, 0xE8735A, FONT_BOLD, 1.2f); }
    }
}

mat4 Game::drawTruck(const World& w) {
    const Truck& t = w.truck; static float spin = 0; spin += t.speed * frameDt / (w.bigTruck ? .34f : .28f); float sway = std::sin(time * 23) * (t.driver >= 0 ? .0022f : 0); vec3 p = t.pos + vec3{0, sway, 0}; float yaw = t.yaw; if (!driving()) p = glide(-50, p, yaw, &yaw);
    mat4 m = mat4::translate(p) * mat4::rotY(yaw) * mat4::rotZ(clampv(t.steer * t.speed * .010f, -.05f, .05f));
    if (w.bigTruck) {  // the long Hermit: its tailgate, lettering and lamps are parts of the model
        DrawItem d{mPickup, makeInst(m)}; list.opaque.push_back(d); if (target.kind == Target::Truck && me().box) list.marked.push_back(d); list.glass.push_back({mPickupGlass, makeInst(m)});
        list.opaque.push_back({mPickupHead, makeInst(m)}); list.opaque.push_back({mPickupTail, makeInst(m)}); list.opaque.push_back({mPickupGate, makeInst(m * mat4::translate({0, .80f, -2.405f}))});
        for (float x : {.84f, -.84f}) for (float z : {1.5f, -1.5f}) list.opaque.push_back({mPickupWheel, makeInst(m * mat4::translate({x, .34f, z}) * mat4::rotY(z > 0 ? t.steer : 0) * mat4::rotX(spin))});
        list.opaque.push_back({mPickupSteer, makeInst(m * mat4::translate({0, 1.32f, .62f}) * mat4::rotX(-.55f + PI) * mat4::rotZ(t.steer * 2.5f))});
    } else {
        DrawItem d{mTruck, makeInst(m)}; list.opaque.push_back(d); if (target.kind == Target::Truck && me().box) list.marked.push_back(d); list.glass.push_back({mTruckGlass, makeInst(m)});
        for (vec3 q : {vec3{0, .28f, 1.12f}, vec3{-.60f, .28f, -1.0f}, vec3{.60f, .28f, -1.0f}}) list.opaque.push_back({mWheel, makeInst(m * mat4::translate(q) * mat4::rotY(q.z > 0 ? t.steer : 0) * mat4::rotX(spin))});
        list.opaque.push_back({mSteer, makeInst(m * mat4::translate({0, 1.16f, 1.02f}) * mat4::rotX(-.55f + PI) * mat4::rotZ(t.steer * 2.5f))}); render.text3d("HERMIT", m * mat4::translate({0, .64f, -1.664f}) * mat4::rotY(PI), .085f, 0x22384F, FONT_BOLD);
    }
    for (auto& b : w.boxes) if (b.at == BoxAt::Truck) drawBox(b, m * mat4::translate(w.truckSlot(b.slot)), target.kind == Target::Box && target.id == b.id);
    return m;
}

void Game::scene(const World& w, bool first) {
    town.draw(list, w, first ? door : 1.f, time, cam.pos); int mark = first && panel == Panel::None && !place.on ? target.id : 0; bool holding = first && me().box;
    for (auto& f : w.furn) { if (first && place.on && place.moveId == f.id) continue; bool on = target.kind == Target::Furniture && mark == f.id; drawFurn(w, f, on && !holding); if (first && (target.kind == Target::Slot || target.kind == Target::RackSlot) && target.id == f.id && panel == Panel::None && !place.on) {
            // mark the one bay you are pointing at
            bool rack = target.kind == Target::RackSlot; vec3 at = rack ? f.def().boxSlots[size_t(target.slot)] : f.def().slots[size_t(target.slot)].pos, s = rack ? vec3{.60f, .4f, .44f} : f.def().slots[size_t(target.slot)].size; float tilt = rack ? 0 : f.def().slots[size_t(target.slot)].tilt;
            mat4 m = mat4::translate(f.center()) * mat4::rotY(f.yaw()) * mat4::translate(at) * mat4::rotX(tilt); int cnt = rack ? 0 : f.slots[size_t(target.slot)].count; if (rack || !cnt) list.marked.push_back({town.cube, makeInst(m * mat4::scale({s.x, .012f, s.z}))});
            else for (int k = 0; k < cnt; k++) { const Product& p = PRODUCTS[f.slots[size_t(target.slot)].prod]; list.marked.push_back({shapeMesh[size_t(p.shape)], makeInst(m * mat4::translate(slotItemPos(f.def().slots[size_t(target.slot)], p, k)) * mat4::scale(p.size))}); } } }
    for (auto& b : w.boxes) {
        bool on = target.kind == Target::Box && mark == b.id;
        if (b.at == BoxAt::Ground) drawBox(b, mat4::translate(b.pos) * mat4::rotY(b.yaw), on);
        else if (b.at == BoxAt::Rack) { if (const Furn* f = w.findFurn(b.holder)) drawBox(b, mat4::translate(f->toWorld(f->def().boxSlots[b.slot])) * mat4::rotY(f->yaw()), on); }
    }
    auto bubble = [&](vec3 p, const std::string& t, uint32_t c) { vec3 at = p + vec3{0, 1.98f, 0}; if (distXZ(at, cam.pos) > 14) return; mat4 m = mat4::translate(at) * mat4::rotY(cam.yaw + PI); render.text3d(t, m * mat4::translate({.006f, -.006f, -.004f}), .125f, 0x101820, FONT_BOLD); render.text3d(t, m, .125f, c, FONT_BOLD, .55f); };
    for (auto& c : w.customers) {
        Look l = lookFor(c.seed); float y; vec3 p = glide(c.id * (first ? 1 : -1000), c.pos, c.yaw, &y); if (first && distXZ(p, cam.pos) < .62f) continue; Pose q; q.phase = c.phase; q.moving = c.moving; q.t = time + float(c.id % 17); q.reach = c.state == CS::Picking ? .85f : 0; bool shopping = c.state != CS::Passing && c.state != CS::Arriving && !c.bag;
        mat4 hand = people.add(list, l, p, y, q); if (shopping || c.bag) { vec3 h = xform(hand, {}); mat4 b = mat4::translate(h) * mat4::rotY(y + PI / 2) * mat4::rotX(q.moving ? std::sin(q.phase * 5) * .08f : 0); list.opaque.push_back({c.bag ? mBag : mBasket, makeInst(b)});
            if (shopping) { int n = 0; for (auto& it : c.basket) for (int k = 0; k < it.qty && n < 6; k++, n++) { vec3 s = PRODUCTS[it.prod].size; float z = std::min(1.f, .13f / std::max(s.x, s.z)); if (c.state != CS::Checkout) item(it.prod, b * mat4::translate({-.09f + (n % 3) * .09f, -.28f, -.045f + (n / 3) * .09f}) * mat4::scale({z, z, z})); } } }
        if (c.bubble != Bubble::None) bubble(p, bubbleText(c.bubble), c.bubble == Bubble::Happy ? 0xBFF0D8 : 0xFFD9A8);
    }
    for (auto& s : w.staff) {
        Look l = lookFor(s.seed); l.apron = true; l.accent = ROLES[s.role].color; l.shirt = 0xF1E6D0; l.skirt = false; float y; vec3 p = glide(s.id * (first ? 1 : -1000), s.pos, s.yaw, &y); if (first && distXZ(p, cam.pos) < .62f) continue; Pose q; q.phase = s.phase; q.moving = s.moving; q.t = time + float(s.id); q.carry = s.box != 0; q.work = s.busy && !s.box;
        mat4 hand = people.add(list, l, p, y, q); if (const Box* b = w.findBox(s.box)) drawBox(*b, mat4::translate(p + forward(y) * .43f + vec3{0, .90f, 0}) * mat4::rotY(y), false); if (s.job == Job::Sweep && s.busy) { (void)hand; list.opaque.push_back({mBroom, makeInst(mat4::translate(p + forward(y) * .4f + vec3{std::sin(time * 6) * .08f, 0, 0}) * mat4::rotY(y) * mat4::rotX(-.25f))}); }
        if (distXZ(p, cam.pos) < 4.5f && first) { mat4 m = mat4::translate(p + vec3{0, 1.88f, 0}) * mat4::rotY(cam.yaw + PI); render.text3d(s.name, m, .075f, 0xFFF3D0, FONT_BOLD, .5f, 0, .85f); }
    }
    for (int i = 0; i < MAX_PLAYERS; i++) { const Player& p = w.players[size_t(i)]; if (!p.active || (first && i == myIndex()) || w.seatOf(i) >= 0) continue; Look l = lookFor(uint32_t(p.look) * 77 + 5); l.apron = true; l.accent = 0xE8735A; float y; vec3 at = glide(-1 - i, p.pos, p.yaw, &y); if (first && distXZ(at, cam.pos) < .5f) continue; Pose q; q.phase = p.phase; q.t = time; q.headPitch = p.pitch * .6f; static float last[MAX_PLAYERS]; static float still[MAX_PLAYERS]; if (std::fabs(p.phase - last[i]) > .001f) still[i] = 0; else still[i] += frameDt; last[i] = p.phase; q.moving = still[i] < .15f; q.carry = p.box; people.add(list, l, at, y, q); if (const Box* b = w.findBox(p.box)) drawBox(*b, mat4::translate(at + forward(y) * .43f + vec3{0, .90f, 0}) * mat4::rotY(y), false); bubble(at, p.name, 0xFFF3D0); }
    for (auto& l : w.litter) { DrawItem d{mLitter[l.look % 3], makeInst(mat4::translate(l.pos) * mat4::rotY(float(l.id)))}; list.opaque.push_back(d); if (target.kind == Target::Litter && mark == l.id) list.marked.push_back(d); }
    mat4 tm = drawTruck(w);
    // the driver and the two passengers sit in the cab, moving with the Hermit; your own body is hidden from your own cab view
    for (int s = 0; s < 3; s++) {
        int i = s == 0 ? w.truck.driver : w.truck.pass[s - 1];
        if (i < 0 || (first && i == myIndex() && (riding() || (driving() && cabView)))) continue;
        const Player& p = w.players[size_t(i)]; Look l = lookFor(uint32_t(p.look) * 77 + 5); l.apron = true; l.accent = 0xE8735A;
        Pose q; q.sit = true; q.t = time;
        if (s) { q.headPitch = clampv(p.pitch * .5f, -.6f, .6f); q.headYaw = clampv(wrapAngle(p.yaw - w.truck.yaw), -1.2f, 1.2f); }  // a passenger looks about; the driver watches the road
        vec3 at = xform(tm, w.seatLocal(s)); people.add(list, l, at, w.truck.yaw, q); bubble(at + vec3{0, -.45f, 0}, p.name, 0xFFF3D0);
    }
    // signs
    mat4 out = mat4::rotY(PI); std::string name = w.shopName; float shine = .25f + 1.5f * smooth(18.5f * 60, 20 * 60, w.minute) * float(w.lights);
    render.text3d(name, mat4::translate({SHOP_W / 2, 2.99f, -.155f}) * out, .66f, 0xFFF1D6, FONT_SIGN, shine, SHOP_W - 1.5f); render.text3d("ORDERS   &   DELIVERIES", mat4::translate({DEPOT_POS.x, 4.31f, -.03f}) * out, .5f, 0xFFF1D6, FONT_SIGN, shine);
    for (int side = 0; side < 2; side++) { mat4 m = mat4::translate(SIGN_POS + vec3{0, 0, side ? .045f : -.045f}) * mat4::rotY(side ? 0 : PI); if (!side) { DrawItem d{town.cube, makeInst(mat4::translate(SIGN_POS - vec3{0, .15f, 0}) * mat4::scale({.74f, .30f, .035f}), w.open ? 0x1F6E68 : 0x8E3B2E)}; list.opaque.push_back(d); if (target.kind == Target::Sign && panel == Panel::None && first) list.marked.push_back(d); } render.text3d(w.open ? "COME IN" : "CLOSED", m, .17f, 0xFFF1D6, FONT_BOLD, .9f, .66f); }
    { DrawItem d{mSwitch, makeInst(mat4::translate(SWITCH_POS))}; list.opaque.push_back(d); if (target.kind == Target::Switch && panel == Panel::None && first) list.marked.push_back(d); }
    for (auto& f : floaters) { mat4 m = mat4::translate(f.p + vec3{0, f.age * .45f, 0}) * mat4::rotY(cam.yaw + PI); render.text3d(f.t, m, .16f, 0xBFF0D8, FONT_BOLD, 1.f, 0, clampv(1.6f - f.age, 0.f, 1.f)); }
    if (!first) return;
    if (const Box* b = w.findBox(me().box); b && !me().till) { vec3 s = PRODUCTS[b->prod].boxSize(); float sway = std::sin(me().phase * 2 * PI / .82f) * .008f; mat4 v = mat4::translate(cam.pos) * mat4::rotY(cam.yaw) * mat4::rotX(-cam.pitch * .72f); float k = .78f; drawBox(*b, v * mat4::translate({0, -.36f - s.y * k * .62f + sway, .56f + s.z * k * .30f}) * mat4::rotX(.16f) * mat4::rotY(PI) * mat4::scale({k, k, k}), false); }
    if (place.on) {
        Furn g; g.kind = uint8_t(place.kind); g.gx = place.gx; g.gz = place.gz; g.rot = uint8_t(place.rot); mat4 m = mat4::translate(g.center()) * mat4::rotY(g.yaw()); uint32_t c = place.ok ? 0x5CE0C8 : 0xFF7A5C; Inst i = makeInst(m, c); i.tint[3] = -1; list.ghost.push_back({furnMesh[place.kind], i});
        auto mark2 = [&](vec3 p, vec3 s, uint32_t col, float glow) { Inst q = makeInst(mat4::translate(p) * mat4::scale(s), col); q.glow = glow; list.opaque.push_back({town.cube, q}); };
        for (int x = std::max(0, g.gx - 5); x <= std::min(w.area().w, g.gx + g.cw() + 5); x++) for (int z = std::max(0, g.gz - 5); z <= std::min(w.area().d, g.gz + g.cd() + 5); z++) { bool in = x >= g.gx && x <= g.gx + g.cw() && z >= g.gz && z <= g.gz + g.cd(); mark2({x * CELL, .001f, z * CELL}, {in ? .09f : .05f, .004f, in ? .09f : .05f}, in ? c : 0xF1E6D0, in ? .9f : .35f); }
        vec3 fw = forward(g.yaw()), e = g.center() + fw * (g.def().d * CELL * .5f + .18f); for (int k = 0; k < 3; k++) mark2(e + fw * (k * .07f), {.24f - k * .07f, .006f, .24f - k * .07f}, c, .9f);  // which way it faces
    }
}

void Game::thumbs() {
    for (size_t p = 0; p < PRODUCTS.size(); p++) { vec3 s = PRODUCTS[p].size; std::vector<DrawItem> v; DrawItem d{shapeMesh[size_t(PRODUCTS[p].shape)], makeInst(mat4::scale(s), PRODUCTS[p].color, float(p))}; bool loose = PRODUCTS[p].shape == Shape::Round; if (!loose) v.push_back(d); else for (int k = 0; k < 4; k++) { vec3 at = k < 3 ? vec3{(k - 1) * s.x * .98f, 0, k == 1 ? s.z * .25f : 0} : vec3{0, s.y * .78f, -s.z * .05f}; v.push_back({d.mesh, makeInst(mat4::translate(at) * mat4::rotY(k * 1.3f) * mat4::scale(s), PRODUCTS[p].color, float(p))}); }
        float wx = loose ? 1.5f : .5f; render.renderThumb(int(p), v, {-s.x * wx, 0, -s.z * .5f}, {s.x * wx, s.y * (loose ? 1.78f : 1), s.z * .5f}, PI - .42f, -.22f); }
    for (int k = 0; k < F_COUNT; k++) { std::vector<DrawItem> v{{furnMesh[k], makeInst({})}}; Furn f; f.kind = uint8_t(k); f.slots.resize(FURN[size_t(k)].slots.size()); int n = 0;
        for (auto& s : FURN[size_t(k)].slots) { std::vector<int> can; for (size_t p = 0; p < PRODUCTS.size(); p++) if (PRODUCTS[p].fix == FURN[size_t(k)].fix) can.push_back(int(p)); int p = can[size_t(n++ * 3) % can.size()]; const Product& q = PRODUCTS[size_t(p)]; for (int i = 0; i < slotCapacity(s, q); i++) v.push_back({shapeMesh[size_t(q.shape)], makeInst(mat4::translate(s.pos) * mat4::rotX(s.tilt) * mat4::translate(slotItemPos(s, q, i)) * mat4::scale(q.size), q.color, float(p))}); }
        if (k == F_RACK) for (int i = 0; i < 9; i += 2) v.push_back({mBoxC, makeInst(mat4::translate(FURN[F_RACK].boxSlots[size_t(i)]) * mat4::scale({.52f, .36f, .4f}))}); if (k == F_TANK) for (float x : {-.35f, .3f}) v.push_back({mCrab, makeInst(mat4::translate({x, .74f, .05f}) * mat4::scale({1.6f, 1.6f, 1.6f}))});
        render.renderThumb(THUMB_FURN + k, v, render.meshLo(furnMesh[k]), render.meshHi(furnMesh[k]), PI - .55f, -.28f); }
    for (int r = 0; r < R_COUNT; r++) { DrawList d; Look l = lookFor(uint32_t(r) * 991 + 17); l.apron = true; l.accent = ROLES[size_t(r)].color; l.shirt = 0xF1E6D0; l.skirt = false; Pose q; people.add(d, l, {}, 0, q); render.renderThumb(THUMB_ROLE + r, d.opaque, {-.24f, 1.18f, -.2f}, {.24f, 1.80f, .2f}, PI - .25f, -.05f, d.bones); }
}

void Game::portraits() {
    std::vector<int> ids; for (auto& s : world.staff) ids.push_back(s.id); if (ids == portraitIds) return; portraitIds = ids; int k = 0;
    for (auto& s : world.staff) { if (k >= 12) break; DrawList d; Look l = lookFor(s.seed); l.apron = true; l.accent = ROLES[s.role].color; l.shirt = 0xF1E6D0; l.skirt = false; float h = l.height; Pose q; people.add(d, l, {}, 0, q); render.renderThumb(THUMB_CREW + k++, d.opaque, vec3{-.24f, 1.18f, -.2f} * h, vec3{.24f, 1.80f, .2f} * h, PI - .25f, -.05f, d.bones); }
}
