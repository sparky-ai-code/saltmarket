// Phone controls. A joystick walks or drives and pushing it to the edge runs; dragging the right half looks. Two round
// buttons do what the player is looking at: A is the main action and B the other one, with words that change. In menus
// and at the till, touches act as the mouse.
#include "game.h"

namespace {
enum Role : int { ROLE_NONE, ROLE_BUTTON, ROLE_STICK, ROLE_LOOK, ROLE_POINTER };
constexpr float EDGE = 18, BIG = 104, SMALL = 76;  // dp: the round buttons, and the margin that keeps them off the screen edge
constexpr float STICK_R = 60, LOOK_GAIN = 2.2f;  // look turns about one radian per 400 px of drag
constexpr float HUD_K = .65f;  // the HUD cards on a phone are drawn at this size
constexpr uint32_t INK = 0x22384F, PAPER = 0xFBF4E4, CORAL = 0xE8735A, TEAL = 0x2F9C95, CREAM = 0xFFF8E8;

bool inside(const Game::TouchButton& b, float x, float y) { return x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h; }

// Greedy word wrap, for a button's label.
std::vector<std::string> wrapWords(const Ui& ui, const std::string& text, float size, float width, FontId f) {
    std::vector<std::string> lines; std::string line; size_t i = 0;
    while (i <= text.size()) {
        size_t j = text.find(' ', i); if (j == std::string::npos) j = text.size();
        std::string word = text.substr(i, j - i); i = j + 1;
        std::string trial = line.empty() ? word : line + " " + word;
        if (!line.empty() && ui.width(trial, size, f) > width) { lines.push_back(line); line = word; } else line = trial;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}
}  // namespace

void Game::suspend() {
    if (screen == Screen::Play) {
        saveNow();
        if (net.mode() == Net::Mode::Guest) { screen = Screen::Title; panel = Panel::None; status = "The app left the shop"; }  // a connection cannot outlive the app
        else if (panel == Panel::None) panel = Panel::Pause;
    }
    net.stop(); finder.stop(); set.save();
    if (sound) audio::suspend();
}
void Game::resume() { if (sound) audio::resume(); }

void Game::setKey(int k, bool on) {
    if (touchKeys[k] == on) return;
    touchKeys[k] = on; input.down[k] = on; if (on) input.pressed[k] = true;
}
void Game::setMouse(int b, bool on) {
    if (touchMice[b] == on) return;
    touchMice[b] = on; input.mdown[b] = on; if (on) input.mpressed[b] = true; else input.mreleased[b] = true;
}

// What the two round buttons do now. A is the main action and B the other one; an empty label means nothing to do.
void Game::touchActions(TouchButton& a, TouchButton& b) {
    auto put = [](TouchButton& t, const std::string& label, int key, int mouse) { t.label = t.name = label; t.key = key; t.mouse = mouse; t.on = !label.empty(); };
    put(a, "", -1, -1); put(b, "", -1, -1);
    if (me().till != 0) {  // at the till: scan the next item, or step away, which always works
        Furn* f = world.findFurn(me().till);
        if (f && f->till.phase == TillPhase::Scanning) put(a, "Scan", K_SPACE, -1);
        put(b, "Step away", K_ESC, -1);
        return;
    }
    if (place.on) { put(a, place.moveId ? "Set down" : "Place", -1, 0); put(b, "Turn", 'R', -1); return; }
    if (driving()) { put(a, "Brake", K_SPACE, -1); put(b, "Get out", 'E', -1); return; }
    if (riding()) { put(a, "Get out", 'E', -1); return; }
    const Box* held = world.findBox(me().box);
    Furn* f = target.kind == Target::Furniture || target.kind == Target::Slot || target.kind == Target::RackSlot ? world.findFurn(target.id) : nullptr;
    if (held) {
        if (target.kind == Target::Slot && f) {  // a full shelf takes back instead of stocking
            const Slot& s = f->slots[size_t(target.slot)];
            bool full = s.prod == held->prod && s.count >= slotCapacity(f->def().slots[size_t(target.slot)], PRODUCTS[held->prod]);
            put(a, full ? "Take back" : "Stock", -1, full ? 1 : 0);
        } else if (target.kind == Target::RackSlot) put(a, "Store", -1, 0);
        else if (target.kind == Target::Truck) put(a, "Load", -1, 0);
        else if ((target.kind == Target::Skip || (f && f->kind == F_BIN)) && !held->count) put(a, "Throw away", -1, 0);
        if (a.on) put(b, "Set down", 'G', -1); else put(a, "Set down", 'G', -1);
        return;
    }
    switch (target.kind) {
        case Target::Box: put(a, "Lift", -1, 0); break;
        case Target::Slot: if (f) { if (f->slots[size_t(target.slot)].prod != NONE) put(a, "Set price", 'E', -1); put(b, "Move", 'M', -1); } break;
        case Target::Furniture: case Target::RackSlot:
            if (f) {
                if (f->kind == F_DESK) put(a, "Computer", 'E', -1); else if (f->kind == F_TILL) put(a, "Serve", 'E', -1); else if (f->kind == F_SELF && f->till.stuck) put(a, "Unstick", 'E', -1);
                put(b, "Move", 'M', -1);
            }
            break;
        case Target::Sign: put(a, world.minute >= DAY_END && !world.open ? "End day" : world.open ? "Close" : "Open", 'E', -1); break;
        case Target::Switch: put(a, "Lights", 'E', -1); break;
        case Target::Litter: put(a, "Sweep", 'E', -1); break;
        case Target::Truck: put(a, world.truck.driver < 0 ? "Drive" : "Ride along", 'E', -1); break;
        default: break;
    }
}

std::vector<Game::TouchButton> Game::touchLayout() {
    std::vector<TouchButton> out;
    if (screen != Screen::Play || panel != Panel::None) return out;
    float W = ui.W, H = ui.H; bool till = me().till != 0;
    TouchButton a, b; touchActions(a, b);
    // a button with nothing to do keeps its last words while it fades out
    for (size_t i = 0; i < 2; i++) { TouchButton& t = i ? b : a; if (t.label.empty()) t.label = t.name = touchLast[i]; else touchLast[i] = t.label; }
    a.x = W - EDGE - BIG; a.y = H - EDGE - BIG; a.w = a.h = BIG; a.primary = true;
    b.x = a.x - 82; b.y = a.y - 26; b.w = b.h = SMALL;  // B sits up and to the left of A, in thumb reach
    out = {a, b};
    if (!till) {  // the HUD cards are tap targets with no drawn button: the money card opens the office, the clock card pauses
        auto card = [](const char* name, int key, float x, float y, float w, float h) { TouchButton t; t.name = name; t.key = key; t.on = t.quiet = true; t.x = x; t.y = y; t.w = w; t.h = h; return t; };
        out.push_back(card("Office", 'B', 24 * HUD_K, 22 * HUD_K, 252 * HUD_K, 92 * HUD_K));
        out.push_back(card("Pause", K_ESC, W - 256 * HUD_K, 22 * HUD_K, 232 * HUD_K, 92 * HUD_K));
    }
    return out;
}

void Game::touchFrame() {
    float s = ui.s > 0 ? ui.s : 1;
    bool pointer = screen != Screen::Play || panel != Panel::None || me().till != 0;
    bool wantWifi = screen == Screen::Join;  // friends' shops are found by broadcast, which Wi-Fi drops without this lock
    if (wantWifi != wifiUp) { wifiUp = wantWifi; platform::wifiLock(wantWifi); }
    touchBtns = touchLayout(); touchHeld.assign(touchBtns.size(), false);
    for (size_t i = 0; i < 2; i++) {  // a round button fades out when it has nothing to do
        float goal = i < touchBtns.size() && touchBtns[i].on ? 1.f : 0.f;
        touchAlpha[i] += (goal - touchAlpha[i]) * std::min(1.f, frameDt * 8);
    }
    // the stick lives as long as its finger's record does: a finger that lifts this frame still walks this frame
    if (stickSlot >= 0 && (pointer || input.touch[stickSlot].id != stickId)) stickSlot = -1;
    for (int i = 0; i < 10; i++) {
        Touch& t = input.touch[i];
        if (t.id < 0) { touchRole[i] = ROLE_NONE; continue; }
        if (t.began) {  // a finger's job is decided where it first lands, even if it also lifts within this frame
            float cx = t.x / s, cy = t.y / s; int hit = -1;
            for (size_t b = 0; b < touchBtns.size() && hit < 0; b++) if (touchBtns[b].on && inside(touchBtns[b], cx, cy)) hit = int(b);
            touchIndex[i] = hit;
            if (hit >= 0) { touchRole[i] = ROLE_BUTTON; buttonHits++; }
            else if (pointer) touchRole[i] = ROLE_POINTER;
            else if (cx < ui.W * .5f) {
                if (stickSlot < 0) { stickSlot = i; stickId = t.id; stickX = cx; stickY = cy; touchRole[i] = ROLE_STICK; } else touchRole[i] = ROLE_NONE;
            } else touchRole[i] = ROLE_LOOK;
        }
        if (touchRole[i] == ROLE_BUTTON && t.down && touchIndex[i] >= 0) touchHeld[size_t(touchIndex[i])] = true;
        if (touchRole[i] == ROLE_LOOK && t.down) { input.dx += t.dx * LOOK_GAIN; input.dy += t.dy * LOOK_GAIN; }
    }
    // the stick: its distance from where it was put down says which way to walk or drive, and how far it is pushed
    bool walk = !pointer && stickSlot >= 0;
    if (walk) { Touch& t = input.touch[stickSlot]; stickDirX = t.x / s - stickX; stickDirY = t.y / s - stickY; stickHold = .25f; }
    else stickHold -= frameDt;
    // the last push holds for a quarter second after the finger lifts, so a quick flick still walks on a slow phone
    bool go = !pointer && stickHold > 0;
    const float reach = STICK_R / set.stickSens, dead = reach * .35f;  // a quicker stick needs a shorter push
    setKey('W', go && stickDirY < -dead); setKey('S', go && stickDirY > dead); setKey('A', go && stickDirX < -dead); setKey('D', go && stickDirX > dead);
    setKey(K_SHIFT, walk && std::hypot(stickDirX, stickDirY) > reach * .8f);  // pushed to the edge runs
    // buttons press their key or click while a finger is on them
    // the left mouse button is set once per frame, from both the buttons and the pointer, so a held Tap stays held
    bool mouse0 = false;
    for (size_t b = 0; b < touchBtns.size(); b++) {
        bool tapped = false;
        for (int i = 0; i < 10; i++) if (touchRole[i] == ROLE_BUTTON && touchIndex[i] == int(b) && input.touch[i].began) tapped = true;
        bool on = touchHeld[b] || tapped;
        if (touchBtns[b].key >= 0) setKey(touchBtns[b].key, on);
        if (touchBtns[b].mouse == 0) mouse0 = mouse0 || on;
        else if (touchBtns[b].mouse > 0) setMouse(touchBtns[b].mouse, on);
    }
    // menus and the till: the first finger on the screen is the mouse, and dragging scrolls
    if (pointer) {
        int first = -1; bool down = false;
        for (int i = 0; i < 10; i++) {
            if (touchRole[i] != ROLE_POINTER) continue;
            Touch& t = input.touch[i];
            if (first < 0) first = i;
            if (t.down || t.began) down = true;
            if (t.down && t.dy != 0) {  // a drag scrolls the list under the thumb, or else pans the page
                float px = t.x / s, py = t.y / s + pageOy; bool inList = false;
                for (auto& p : ui.prevPans) inList |= px >= p[0] && px < p[0] + p[2] && py >= p[1] && py < p[1] + p[3];
                if (inList) input.wheel += -t.dy / (90 * s); else if (!ui.sliding) pageOy -= t.dy / s;  // a finger on a slider only moves the slider
            }
        }
        if (first >= 0) { input.mx = input.touch[first].x; input.my = input.touch[first].y; }
        mouse0 = mouse0 || down;
    }
    setMouse(0, mouse0);
}

void Game::touchDraw() {
    ui.noClip();
    float s = ui.s > 0 ? ui.s : 1;
    if (stickSlot >= 0) {  // the stick: a ring where it was put down and a knob under the finger
        Touch& t = input.touch[stickSlot];
        float ox = t.x / s - stickX, oy = t.y / s - stickY, d = std::hypot(ox, oy), k = d > STICK_R ? STICK_R / d : 1;
        ui.rect(stickX - STICK_R, stickY - STICK_R, STICK_R * 2, STICK_R * 2, 0xFFFFFF, .14f, STICK_R, 2.5f);
        ui.rect(stickX + ox * k - 38, stickY + oy * k - 38, 76, 76, PAPER, .8f, 38);
    } else if (screen == Screen::Play && panel == Panel::None && me().till == 0) {  // where the stick waits: faint, so people know it is there
        float cx = EDGE + STICK_R, cy = ui.H - EDGE - STICK_R;
        ui.rect(cx - STICK_R, cy - STICK_R, STICK_R * 2, STICK_R * 2, 0xFFFFFF, .16f, STICK_R, 2.5f);
        ui.rect(cx - 30, cy - 30, 60, 60, PAPER, .22f, 30);
    }
    for (size_t b = 0; b < touchBtns.size(); b++) {
        const TouchButton& t = touchBtns[b];
        if (t.quiet) continue;  // the HUD cards have no drawn button
        float al = b < 2 ? touchAlpha[b] : 1; if (al <= .01f) continue;
        bool held = touchHeld[b], main = t.primary;
        uint32_t fill = held ? TEAL : main ? CORAL : PAPER, ink = main || held ? CREAM : INK;
        float R = t.w * .5f;
        ui.rect(t.x, t.y + 5, t.w, t.h, 0x0B1722, .3f * al, R, 0, 8);
        ui.rect(t.x, t.y, t.w, t.h, fill, .92f * al, R);
        // the label: one set of words, wrapped to two lines and smaller until it fits the round face
        float size = main ? 21 : 17; std::vector<std::string> lines;
        for (;; size -= 1) {
            lines = wrapWords(ui, t.label, size, t.w * .74f, FONT_BOLD);
            if (size <= 11 || (lines.size() <= 2 && lines.size() * size * 1.15f <= t.h * .6f)) break;
        }
        float lh = size * 1.15f, top = t.y + t.h * .5f - lines.size() * lh * .5f;
        for (size_t k = 0; k < lines.size(); k++) ui.center(lines[k], t.x + R, top + k * lh, size, ink, FONT_BOLD, al);
    }
}

// ---------------------------------------------------------------- what the log says, for tests

namespace {
std::string hundredths(float v) { return std::to_string(int(v * 100 + (v >= 0 ? .5f : -.5f))); }
std::string underscored(std::string s) { std::replace(s.begin(), s.end(), ' ', '_'); return s; }
}  // namespace

std::string Game::stateLine() {
    int stock = 0; for (auto& f : world.furn) for (auto& s : f.slots) stock += s.count;
    static const char* screens[] = {"title", "slots", "join", "settings", "play"};
    static const char* panels[] = {"none", "pause", "computer", "price", "summary", "settings"};
    Furn* till = world.findFurn(me().till); int phase = till ? int(till->till.phase) : -1, total = till ? till->till.total : 0;
    const Box* ground = nullptr; for (auto& b : world.boxes) if (!ground && b.at == BoxAt::Ground) ground = &b;
    Furn* shelf = nullptr; Furn* counter = nullptr;
    for (auto& f : world.furn) { if (!shelf && f.kind == F_SHELF) shelf = &f; if (!counter && f.kind == F_TILL) counter = &f; }
    std::string out = std::string("state screen=") + screens[int(screen)] + " panel=" + panels[int(panel)] + " shop=" + underscored(world.shopName) +
                      " day=" + std::to_string(world.day) + " money=" + std::to_string(world.money) + " open=" + std::to_string(int(world.open)) +
                      " holding=" + std::to_string(me().box != 0) + " stock=" + std::to_string(stock) + " served=" + std::to_string(world.today.served) +
                      " minute=" + std::to_string(int(world.minute)) + " x=" + hundredths(feet.x) + " z=" + hundredths(feet.z) + " yaw=" + hundredths(yaw) +
                      " pitch=" + hundredths(pitch) + " target=" + std::to_string(int(target.kind)) + " W=" + std::to_string(int(ui.W)) + " H=" + std::to_string(int(ui.H)) +
                      " scale=" + std::to_string(ui.s) + " oy=" + std::to_string(int(pageOy)) + " kb=" + std::to_string(int(keyboardUp)) +
                      " till=" + std::to_string(phase) + " total=" + std::to_string(total) + " card=" + std::to_string(int(till && till->till.card)) +" drv=" + std::to_string(int(world.truck.driver)) +
                      " tx=" + hundredths(world.truck.pos.x) + " tz=" + hundredths(world.truck.pos.z) + " mem=" + std::to_string(int(platform::residentMb())) +
                      " draws=" + std::to_string(render.drawn) + " tris=" + std::to_string(render.tris) + " level=" + std::to_string(set.quality) +
                      " stick=" + std::to_string(int(stickSlot >= 0)) + " walkkey=" + std::to_string(int(input.down['W'])) + " hits=" + std::to_string(buttonHits) + " mouse=" + std::to_string(int(touchMice[0]));
    if (ground) out += " bx=" + hundredths(ground->pos.x) + " by=" + hundredths(ground->pos.y) + " bz=" + hundredths(ground->pos.z);
    if (shelf) {
        vec3 front = shelf->toWorld({-.3f, 0, 1.3f}), aim = shelf->toWorld(shelf->def().slots[0].pos);
        out += " sx=" + hundredths(front.x) + " sz=" + hundredths(front.z) + " ax=" + hundredths(aim.x) + " ay=" + hundredths(aim.y) + " az=" + hundredths(aim.z);
    }
    if (counter) {
        vec3 stand = counter->toWorld({0, 0, -1.4f}), look = counter->toWorld({0, .6f, .3f});
        out += " csx=" + hundredths(stand.x) + " csz=" + hundredths(stand.z) + " cax=" + hundredths(look.x) + " cay=" + hundredths(look.y) + " caz=" + hundredths(look.z);
    }
    return out;
}

std::string Game::buttonsLine() {
    std::string out = "buttons";
    for (auto& b : touchBtns) out += " " + underscored(b.name) + "@" + std::to_string(int(b.x)) + "," + std::to_string(int(b.y)) + "," + std::to_string(int(b.w)) + "," + std::to_string(int(b.h));
    return out;
}

// Debug only, for the emulator test: puts the player where a first-day step starts, so the test need not walk there.
// "lift" stands about a metre from the first delivery box, on a spot the stick can walk from; "stock" holds that box in
// front of a shelf; "sign" stands by the window; "busy" is a full, open shop, "street" looks into it from the pavement, "night" is busy at 22:00.
void Game::placeForTest(const std::string& spot) {
    Furn* shelf = nullptr; for (auto& f : world.furn) if (!shelf && f.kind == F_SHELF) shelf = &f;
    Box* box = nullptr; for (auto& b : world.boxes) if (!box && b.at == BoxAt::Ground) box = &b;
    if (spot == "lift" && box) {
        feet = {box->pos.x, 0, box->pos.z - 1.2f};  // the fallback: straight behind the box, which may sit on the kerb
        for (int k = 0; k < 16; k++) {  // otherwise the first ring spot that is clear of walls, the kerb and the truck, and has room ahead
            float a = k * PI / 8;
            vec3 p{box->pos.x + std::sin(a) * 1.1f, 0, box->pos.z + std::cos(a) * 1.1f}, ahead = p + (vec3{box->pos.x, 0, box->pos.z} - p) * .3f;
            vec3 q = p, r = ahead; collide(q, .23f); collide(r, .23f);
            if (distXZ(p, q) < .01f && distXZ(ahead, r) < .01f) { feet = p; break; }
        }
        lookAtPoint(box->pos + vec3{0, .2f, 0});
    } else if (spot == "stock" && box && shelf) {
        box->at = BoxAt::Player; box->holder = 1; me().box = box->id;
        feet = shelf->toWorld({-.3f, 0, 1.3f});
        lookAtPoint(shelf->toWorld(shelf->def().slots[0].pos + vec3{0, .15f, 0}));
    } else if (spot == "sign") {
        feet = {SIGN_POS.x, 0, 1.2f};
        lookAtPoint(SIGN_POS);
    } else if (spot == "busy" || spot == "street" || spot == "night") {  // the bench's shop: full shelves, staff hired, open at half past ten
        demo(world); me().active = true; world.players[0].active = true;
        if (spot == "night") world.minute = 22 * 60;
        feet = spot == "street" ? vec3{12, 0, -10.5f} : vec3{4, 0, 1.6f};
        lookAtPoint(spot == "street" ? vec3{6, 2.1f, 0} : vec3{9, .9f, 8});
    }
}
