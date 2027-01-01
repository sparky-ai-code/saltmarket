// Phone controls. A floating stick walks or drives, dragging the right half looks, and buttons press the keys and clicks
// the keyboard and mouse would. Only the buttons that make sense now are shown. In menus, touches act as the mouse.
#include "game.h"

namespace {
enum Role : int { ROLE_NONE, ROLE_BUTTON, ROLE_STICK, ROLE_LOOK, ROLE_POINTER };
constexpr float BTN = 76, GAP = 6, EDGE = 10;  // dp: each button is well over 48 dp
constexpr float STICK_R = 60, LOOK_GAIN = 2.2f;  // look turns about one radian per 400 px of drag
constexpr uint32_t INK = 0x22384F, PAPER = 0xFBF4E4, CORAL = 0xE8735A, SLATE = 0x35506B, TEAL = 0x2F9C95;

bool inside(const Game::TouchButton& b, float x, float y) { return x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h; }

// The keyboard key or mouse button a prompt names, or -1.
int keyOf(const std::string& k) {
    if (k == "E" || k == "Hold E") return 'E';
    if (k == "G" || k == "F" || k == "Q" || k == "M" || k == "R" || k == "X" || k == "L" || k == "H" || k == "V" || k == "B") return k[0];
    if (k == "Space") return K_SPACE;
    if (k == "Enter") return K_ENTER;
    return -1;
}
// The word printed on a button, in the same words the keys were named by.
std::string nameOf(const std::string& k, bool driving) {
    if (k == "E" || k == "Hold E") return "Use";
    if (k == "Click") return "Tap";
    if (k == "Right click") return "Alt tap";
    if (k == "G") return "Set down";
    if (k == "F") return "Toss";
    if (k == "Q") return "Open";
    if (k == "M") return "Move";
    if (k == "R") return "Turn";
    if (k == "X") return "Clear";
    if (k == "L") return "Lamps";
    if (k == "H") return "Horn";
    if (k == "V") return "View";
    if (k == "B") return "Office";
    if (k == "Space") return driving ? "Brake" : "Scan";
    return k;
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

std::vector<Game::TouchButton> Game::touchLayout() {
    std::vector<TouchButton> out;
    if (screen != Screen::Play) return out;
    float W = ui.W, H = ui.H; bool till = me().till != 0, dr = driving();
    std::vector<TouchButton> items;
    auto add = [&](const std::string& label, const std::string& name, int key, int mouse, bool primary = false) {
        TouchButton b; b.label = label; b.name = name; b.key = key; b.mouse = mouse; b.primary = primary; items.push_back(b);
    };
    if (till) {  // at the till the keys step away and scan; the card keypad is tapped on screen
        Furn* f = world.findFurn(me().till);
        if (f && f->till.phase == TillPhase::Pay) add("Step away", "Leave", K_ESC, -1, true);
        else if (f && f->till.phase == TillPhase::Scanning) { add("Step away", "Use", 'E', -1, true); add("Scan next", "Scan", K_SPACE, -1); }
        else if (f) add("Step away", "Use", 'E', -1, true);
    } else if (panel == Panel::None) {
        for (auto& [k, text] : hints()) {
            int key = keyOf(k), mouse = k == "Click" ? 0 : k == "Right click" ? 1 : -1;
            if (key < 0 && mouse < 0) continue;
            add(text, nameOf(k, dr), key, mouse, items.empty() && (key == 'E' || mouse == 0));
        }
        if (!dr && !place.on) add("Office", "Office", 'B', -1);
    }
    // the grid fills from the bottom right, so the main action is always in the same corner
    for (size_t i = 0; i < items.size() && i < 9; i++) {
        TouchButton b = items[i];
        b.x = W - EDGE - BTN - float(i % 3) * (BTN + GAP); b.y = H - EDGE - BTN - float(i / 3) * (BTN + GAP); b.w = b.h = BTN;
        out.push_back(b);
    }
    if (panel == Panel::None && !till) {
        TouchButton pause; pause.label = "Pause"; pause.name = "Pause"; pause.key = K_ESC; pause.x = EDGE; pause.y = H - EDGE - BTN; pause.w = pause.h = BTN; out.push_back(pause);
        if (!dr && !place.on) { TouchButton run; run.label = "Run"; run.name = "Run"; run.key = K_SHIFT; run.x = EDGE + BTN + GAP; run.y = pause.y; run.w = run.h = BTN; out.push_back(run); }
    }
    return out;
}

void Game::touchFrame() {
    float s = ui.s > 0 ? ui.s : 1;
    bool pointer = screen != Screen::Play || panel != Panel::None || me().till != 0;
    bool wantWifi = screen == Screen::Join;  // friends' shops are found by broadcast, which Wi-Fi drops without this lock
    if (wantWifi != wifiUp) { wifiUp = wantWifi; platform::wifiLock(wantWifi); }
    touchBtns = touchLayout(); touchHeld.assign(touchBtns.size(), false);
    if (stickSlot >= 0 && (pointer || !input.touch[stickSlot].down)) stickSlot = -1;
    for (int i = 0; i < 10; i++) {
        Touch& t = input.touch[i];
        if (t.id < 0) { touchRole[i] = ROLE_NONE; continue; }
        if (t.began) {  // a finger's job is decided where it first lands
            float cx = t.x / s, cy = t.y / s; int hit = -1;
            for (size_t b = 0; b < touchBtns.size() && hit < 0; b++) if (inside(touchBtns[b], cx, cy)) hit = int(b);
            touchIndex[i] = hit;
            if (hit >= 0) touchRole[i] = ROLE_BUTTON;
            else if (pointer) touchRole[i] = ROLE_POINTER;
            else if (cx < ui.W * .5f) {
                if (stickSlot < 0) { stickSlot = i; stickX = cx; stickY = cy; touchRole[i] = ROLE_STICK; } else touchRole[i] = ROLE_NONE;
            } else touchRole[i] = ROLE_LOOK;
        }
        if (touchRole[i] == ROLE_BUTTON && t.down && touchIndex[i] >= 0) touchHeld[size_t(touchIndex[i])] = true;
        if (touchRole[i] == ROLE_LOOK && t.down) { input.dx += t.dx * LOOK_GAIN; input.dy += t.dy * LOOK_GAIN; }
    }
    // the stick: its distance from where it was put down says which way to walk or drive
    bool walk = !pointer && stickSlot >= 0;
    float ox = 0, oy = 0; if (walk) { Touch& t = input.touch[stickSlot]; ox = t.x / s - stickX; oy = t.y / s - stickY; }
    float dead = STICK_R * .35f;
    setKey('W', walk && oy < -dead); setKey('S', walk && oy > dead); setKey('A', walk && ox < -dead); setKey('D', walk && ox > dead);
    // buttons press their key or click while a finger is on them
    for (size_t b = 0; b < touchBtns.size(); b++) {
        bool tapped = false;
        for (int i = 0; i < 10; i++) if (touchRole[i] == ROLE_BUTTON && touchIndex[i] == int(b) && input.touch[i].began) tapped = true;
        bool on = touchHeld[b] || tapped;
        if (touchBtns[b].key >= 0) setKey(touchBtns[b].key, on);
        if (touchBtns[b].mouse >= 0) setMouse(touchBtns[b].mouse, on);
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
                if (inList) input.wheel += -t.dy / (90 * s); else pageOy -= t.dy / s;
            }
        }
        if (first >= 0) { input.mx = input.touch[first].x; input.my = input.touch[first].y; }
        setMouse(0, down);
    } else setMouse(0, false);
}

void Game::touchDraw() {
    ui.noClip();
    if (stickSlot >= 0) {  // the stick: a ring where it was put down and a knob under the finger
        float s = ui.s > 0 ? ui.s : 1; Touch& t = input.touch[stickSlot];
        float ox = t.x / s - stickX, oy = t.y / s - stickY, d = std::hypot(ox, oy), k = d > STICK_R ? STICK_R / d : 1;
        ui.rect(stickX - STICK_R, stickY - STICK_R, STICK_R * 2, STICK_R * 2, 0xFFFFFF, .14f, STICK_R, 2.5f);
        ui.rect(stickX + ox * k - 38, stickY + oy * k - 38, 76, 76, PAPER, .8f, 38);
    }
    for (size_t b = 0; b < touchBtns.size(); b++) {
        const TouchButton& t = touchBtns[b]; bool held = touchHeld[b], light = t.primary || t.key == K_ESC || t.key == K_SHIFT;
        uint32_t fill = t.primary ? CORAL : t.key == K_ESC || t.key == K_SHIFT ? SLATE : PAPER, ink = light ? 0xFFF8E8 : INK;
        ui.rect(t.x, t.y + 4, t.w, t.h, 0x0B1722, .3f, 16, 0, 8);
        ui.rect(t.x, t.y, t.w, t.h, held ? TEAL : fill, held ? 1.f : .9f, 16);
        ui.center(t.name, t.x + t.w / 2, t.y + 6, 13, ink, FONT_BOLD, .8f);
        ui.wrap(t.label, t.x + 6, t.y + 22, t.w - 12, 15, ink, FONT_BOLD);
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
                      " draws=" + std::to_string(render.drawn) + " tris=" + std::to_string(render.tris) + " level=" + std::to_string(set.quality);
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
// "lift" stands two metres behind the first delivery box; "stock" holds that box in front of a shelf; "sign" stands by the window.
void Game::placeForTest(const std::string& spot) {
    Furn* shelf = nullptr; for (auto& f : world.furn) if (!shelf && f.kind == F_SHELF) shelf = &f;
    Box* box = nullptr; for (auto& b : world.boxes) if (!box && b.at == BoxAt::Ground) box = &b;
    if (spot == "lift" && box) {
        feet = {box->pos.x, 0, box->pos.z - 1.2f};
        lookAtPoint(box->pos + vec3{0, .2f, 0});
    } else if (spot == "stock" && box && shelf) {
        box->at = BoxAt::Player; box->holder = 1; me().box = box->id;
        feet = shelf->toWorld({-.3f, 0, 1.3f});
        lookAtPoint(shelf->toWorld(shelf->def().slots[0].pos + vec3{0, .15f, 0}));
    } else if (spot == "sign") {
        feet = {SIGN_POS.x, 0, 1.2f};
        lookAtPoint(SIGN_POS);
    }
}
