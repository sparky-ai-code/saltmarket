#include "game.h"

constexpr uint32_t INK = 0x22384F, PAPER = 0xFBF4E4, SAND = 0xEFE3CB, TEAL = 0x2F9C95, CORAL = 0xE8735A, GOLD = 0xE3A93B, MUTE = 0x6E7F8D, WHITE = 0xFFFFFF, GREEN = 0x3E8E5A;
constexpr int THUMB_FURN = 40, THUMB_ROLE = 54, THUMB_CREW = 60;

// ---------------------------------------------------------------- widgets

static vec4 rgba(uint32_t c, float a) { return {float(c >> 16 & 255) / 255, float(c >> 8 & 255) / 255, float(c & 255) / 255, a}; }
void Ui::begin(Renderer& rr, Input& i, int w, int h) {
    r = &rr; in = &i; s = touch ? density : std::min(float(h) / 900, float(w) / 1280); W = w / s; H = h / s; noClip(); hot.clear();
    contentH = maxY; maxY = 0; prevPans = pans; pans.clear(); sliding = false;
}
void Ui::rect(float x, float y, float w, float h, uint32_t c, float a, float rad, float border, float blur) { maxY = std::max(maxY, zY(y + h)); r->uiRect(zX(x) * s, (zY(y) - oy) * s, w * zk * s, h * zk * s, rgba(c, a), rad * zk * s, border * zk * s, blur * zk * s); }
void Ui::card(float x, float y, float w, float h, uint32_t c, float rad) { rect(x, y + 5, w, h, 0x0B1722, .30f, rad, 0, 14); rect(x, y, w, h, c, 1, rad); }
void Ui::text(const std::string& t, float x, float y, float size, uint32_t c, FontId f, float a) { maxY = std::max(maxY, zY(y + size)); r->uiText(t, zX(x) * s, (zY(y) - oy) * s, size * zk * s, rgba(c, a), f); }
void Ui::center(const std::string& t, float x, float y, float size, uint32_t c, FontId f, float a) { text(t, x - width(t, size, f) / 2, y, size, c, f, a); }
void Ui::right(const std::string& t, float x, float y, float size, uint32_t c, FontId f, float a) { text(t, x - width(t, size, f), y, size, c, f, a); }
float Ui::wrap(const std::string& t, float x, float y, float w, float size, uint32_t c, FontId f) { std::string line, word; auto flush = [&] { text(line, x, y, size, c, f); y += size * 1.28f; line.clear(); }; for (size_t i = 0; i <= t.size(); i++) { if (i < t.size() && t[i] != ' ') { word += t[i]; continue; } if (!line.empty() && width(line + " " + word, size, f) > w) flush(); line += (line.empty() ? "" : " ") + word; word.clear(); } if (!line.empty()) flush(); return y; }
void Ui::thumb(int slot, float x, float y, float w, float h, float a) { r->uiThumb(slot, zX(x) * s, (zY(y) - oy) * s, w * zk * s, h * zk * s, {1, 1, 1, a}); }
bool Ui::over(float x0, float y0, float w0, float h0) const { float x = zX(x0), y = zY(y0), w = w0 * zk, h = h0 * zk, a = mx(), b = my(); return active && a >= x && b >= y && a < x + w && b < y + h && a >= clip[0] && b >= clip[1] && a < clip[2] && b < clip[3]; }
void Ui::setClip(float x, float y, float w, float h) { clip[0] = x; clip[1] = y; clip[2] = x + w; clip[3] = y + h; r->uiClip(x * s, (y - oy) * s, (x + w) * s, (y + h - oy) * s); }
void Ui::noClip() { clip[0] = clip[1] = 0; clip[2] = clip[3] = 1e5f; if (r) r->uiNoClip(); }
static uint32_t shadeOf(uint32_t c, float k) { auto f = [&](uint32_t v) { return uint32_t(clampv(float(v & 255) * k, 0.f, 255.f)); }; return f(c >> 16) << 16 | f(c >> 8) << 8 | f(c); }
bool Ui::button(const std::string& t, float x, float y, float w, float h, uint32_t c, bool on, float size) {
    if (touch) { float m = 48 / zk; if (w < m) { x -= (m - w) / 2; w = m; } if (h < m) { y -= (m - h) / 2; h = m; } }  // 48 dp to touch, drawn and hit alike
    bool o = over(x, y, w, h); if (o) hot = t; bool light = ((c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255)) / 10 > 175; uint32_t ink = light ? INK : 0xFFF8E8; float rad = std::min(10.f, h / 2);
    if (!on) { rect(x, y, w, h, 0xCFC6B4, .8f, rad); center(t, x + w / 2, y + h / 2 - size * .60f, size, 0x8B8778, FONT_BOLD); return false; }
    bool dn = o && in->mdown[0]; rect(x, y + 3, w, h, shadeOf(c, .72f), 1, rad); rect(x, y + (dn ? 2.f : 0.f), w, h, o ? shadeOf(c, 1.08f) : c, 1, rad); center(t, x + w / 2, y + (dn ? 2.f : 0.f) + h / 2 - size * .60f, size, ink, FONT_BOLD);
    if (o && in->mpressed[0]) { clicked = true; return true; } return false;
}
bool Ui::slider(const std::string& id, float x, float y, float w, float& v, float lo, float hi) {
    bool o = touch ? over(x - 18, y - 26, w + 36, 52) : over(x - 10, y - 12, w + 20, 32); if (o && in->mpressed[0]) focus = id; if (o) hot = id; float t = (v - lo) / (hi - lo); rect(x, y, w, 8, 0xD8CCB2, 1, 4); rect(x, y, w * t, 8, TEAL, 1, 4); rect(x + w * t - 11, y - 7, 22, 22, INK, 1, 11); rect(x + w * t - 7, y - 3, 14, 14, PAPER, 1, 7);
    if (focus == id && in->mdown[0]) { sliding = true; v = clampv(lo + (hi - lo) * (mx() - x) / w, lo, hi); return true; } if (focus == id && !in->mdown[0]) focus.clear(); return false;
}
bool Ui::field(const std::string& id, float x, float y, float w, float h, std::string& v, size_t n) {
    if (touch && h < 48) { y -= (48 - h) / 2; h = 48; }
    bool o = over(x, y, w, h); if (o) hot = id; if (in->mpressed[0]) { if (o) focus = id; else if (focus == id) focus.clear(); } bool on = focus == id; rect(x, y, w, h, WHITE, 1, 8); rect(x, y, w, h, on ? TEAL : 0xCDBF9F, 1, 8, 2.5f); text(v + (on && std::fmod(platform::now(), 1.0) < .5 ? "|" : ""), x + 12, y + h / 2 - 12, 20, INK, FONT_BOLD);
    if (!on) return false; for (char c : in->text) if (v.size() < n) v += c; if (in->pressed[K_BACK] && !v.empty()) v.pop_back(); if (in->pressed[K_ENTER]) { focus.clear(); return true; } return false;
}

// ---------------------------------------------------------------- front end

static void logo(Ui& u, float x, float y, float s) {
    u.rect(x - 6 * s, y + 104 * s, 470 * s, 8 * s, CORAL, 1, 4 * s); u.text("Saltmarket", x + 4 * s, y + 5 * s, 96 * s, 0x0F2233, FONT_SIGN, .55f); u.text("Saltmarket", x, y, 96 * s, 0xFFF3DC, FONT_SIGN); u.text("A little grocery on the quay", x + 2 * s, y + 122 * s, 26 * s, 0xFFF3DC, FONT_UI);
}
void Game::titleUi() {
    ui.active = screen == Screen::Title;
    // a dark wash behind the menu. Each sheet covers most of the screen, so a phone gets a few wide ones in place of fourteen.
    if (ui.touch) for (int k = 0; k < 3; k++) ui.rect(-300, -300, 880 - k * 130.f, ui.H + 600, 0x0F2233, .34f, 0, 0, 170); else for (int k = 0; k < 14; k++) ui.rect(-200, -200, 880 - k * 34.f, ui.H + 400, 0x0F2233, .085f, 0, 0, 60);
    logo(ui, 80, 110, 1); float y = 340; auto item = [&](const char* t, uint32_t c) { bool b = ui.button(t, 80, y, 300, 56, c, true, 24); y += 72; return b; };
    if (item("Play", CORAL)) screen = Screen::Slots; if (item("Join a friend", TEAL)) { screen = Screen::Join; status.clear(); } if (item("Settings", TEAL)) screen = Screen::Settings; if (item("Quit", 0x53677A)) quit = true;
    if (!status.empty()) ui.text(status, 80, y + 10, 20, 0xFFD9A8, FONT_BOLD); ui.active = true;
}
void Game::slotsUi() {
    float w = 760, x = (ui.W - w) / 2, y = 170; ui.card(x, y, w, 560); ui.text("Choose a shop", x + 40, y + 32, 38, INK, FONT_SIGN);
    static int confirm = -1; static double checked = -10; static struct { bool ok; std::string name; int day, money, level; } info[3]; if (platform::now() - checked > 2) { checked = platform::now(); for (int k = 0; k < 3; k++) { World t; info[k].ok = t.load(platform::savePath("shop" + std::to_string(k + 1) + ".sav")); info[k].name = t.shopName; info[k].day = t.day; info[k].money = t.money; info[k].level = t.level; } }
    for (int k = 0; k < 3; k++) { float r = y + 100 + k * 118.f; ui.rect(x + 40, r, w - 80, 102, SAND, 1, 12); if (info[k].ok) { ui.text(info[k].name, x + 64, r + 18, 30, INK, FONT_BOLD); ui.text("Day " + std::to_string(info[k].day) + "    Level " + std::to_string(info[k].level) + "    " + money(info[k].money), x + 64, r + 60, 20, MUTE); if (ui.button("Continue", x + w - 330, r + 26, 140, 48, TEAL)) { checked = -10; startSlot(k, false); return; } if (ui.button(confirm == k ? "Erase it?" : "New", x + w - 176, r + 26, 112, 48, confirm == k ? CORAL : 0x53677A)) { if (confirm == k) { confirm = -1; checked = -10; startSlot(k, true); return; } confirm = k; } } else { ui.text("Empty lot", x + 64, r + 34, 28, MUTE); if (ui.button("Open a shop", x + w - 260, r + 26, 196, 48, CORAL)) { checked = -10; startSlot(k, true); return; } } }
    if (ui.button("Back", x + 40, y + 480, 130, 46, 0x53677A)) { screen = Screen::Title; confirm = -1; } if (!status.empty()) ui.text(status, x + 200, y + 492, 20, CORAL, FONT_BOLD);
}
void Game::joinRoom(const Room& r) {
    if (!net.join(r, set.name, set.look, status)) return;
    world.newGame(); for (auto& p : world.players) p = {}; arrived = false; screen = Screen::Play; panel = Panel::None; done = {true, true, true, true, true}; builtRev = ~0u; feet = {4, 0, -4.2f}; yaw = 0; smoothed.clear(); belts.clear(); status.clear();
}
void Game::joinUi() {
    float w = 760, x = (ui.W - w) / 2, y = 170; ui.card(x, y, w, 560); ui.text("Shops near you", x + 40, y + 32, 38, INK, FONT_SIGN); auto& rooms = finder.rooms();
    const int SHOWN = 3; std::string dots(size_t(std::fmod(platform::now() * 2, 4.0)), '.'); std::string note = rooms.empty() ? "Looking" + dots : std::to_string(rooms.size()) + (rooms.size() == 1 ? " shop found" : " shops found"); ui.text(note, x + w - 180, y + 48, 19, MUTE);
    float top = y + 100, view = SHOWN * 118.f - 16; bool more = rooms.size() > SHOWN; float off = more ? scrollArea(7, x + 40, top, w - 80, view, rooms.size() * 118.f - 16) : 0;
    for (size_t k = 0; k < rooms.size(); k++) {
        Room r = rooms[k]; float ry = top + k * 118.f - off; if (ry > top + view || ry + 102 < top) continue; float right = x + w - 40 - (more ? 14 : 0); ui.rect(x + 40, ry, right - x - 40, 102, SAND, 1, 12);
        ui.text(r.shop, x + 64, ry + 18, 30, INK, FONT_BOLD); ui.text((r.host.empty() ? "A friend" : r.host) + "    Day " + std::to_string(r.day) + "    " + std::to_string(r.players) + " of " + std::to_string(MAX_PLAYERS) + " players", x + 64, ry + 60, 20, MUTE);
        if (!r.compatible) ui.right("Different version", right - 24, ry + 40, 19, CORAL, FONT_BOLD); else if (ui.button(r.full() ? "Full" : "Join", right - 164, ry + 26, 140, 48, CORAL, !r.full(), 22)) { if (more) ui.noClip(); set.save(); joinRoom(r); return; }
    }
    if (more) ui.noClip();
    if (rooms.empty()) {
        ui.rect(x + 40, top, w - 80, view, SAND, 1, 12); float cy = top + 70; for (int k = 0; k < 3; k++) { float p = float(std::fmod(platform::now() * .5 + k / 3.0, 1.0)), d = 24 + p * 96; ui.rect(ui.W / 2 - d / 2, cy - d / 2, d, d, TEAL, (1 - p) * .8f, d / 2, 3); } ui.rect(ui.W / 2 - 9, cy - 9, 18, 18, TEAL, 1, 9);
        ui.center("Your friend's shop will appear here", ui.W / 2, top + 146, 24, INK, FONT_BOLD); ui.center(touchControls ? "On their phone or PC: open the shop, tap Pause and pick Invite friends." : "On their PC: open the shop, press Esc and pick Invite friends.", ui.W / 2, top + 186, 19, MUTE); ui.center("Both PCs need to be on the same network.", ui.W / 2, top + 212, 19, MUTE);
        if (finder.searching() > 8) { ui.center("Nothing yet? Their pause menu says if Windows is blocking friends.", ui.W / 2, top + 262, 19, CORAL, FONT_BOLD); ui.center("Both PCs need the same version of the game.", ui.W / 2, top + 288, 19, MUTE); }
    }
    if (ui.button("Back", x + 40, y + 480, 130, 46, 0x53677A)) { screen = Screen::Title; status.clear(); } if (!status.empty()) ui.text(status, x + 194, y + 492, 19, CORAL, FONT_BOLD);
}
// A PC lists the settings in one column. A phone uses two where they fit, and otherwise one that scrolls with the page.
void Game::settingsUi() {
    const bool phone = touchControls; const int columns = phone && ui.W >= 740 ? 2 : 1, rows = phone ? columns == 2 ? 6 : 11 : 12;
    const float label = phone ? 138 : 194, wide = phone ? 188 : 250, pad = phone ? 24 : 36, step = phone ? 50 : 46, head = phone ? 78 : 92;
    const float w = pad + (label + wide + pad) * float(columns), h = head + step * float(rows) + (columns == 2 ? 4.f : 56.f), x = (ui.W - w) / 2, y = phone ? std::max(8.f, (ui.H - h) / 2 - 4) : 100;
    ui.card(x, y, w, h); ui.text("Settings", x + pad, y + (phone ? 16 : 26), phone ? 30 : 36, INK, FONT_SIGN);
    int n = 0; float cx = 0, cy = 0;  // where the current row's control goes
    auto row = [&](const char* name, const std::string& value = "") {
        float left = x + pad + (label + wide + pad) * float(n / rows); cy = y + head + step * float(n % rows); cx = left + label; n++;
        ui.text(name, left, cy - (value.empty() ? 2.f : 9.f), phone ? 17 : 19, INK, FONT_BOLD); if (!value.empty()) ui.text(value, left, cy + (phone ? 10.f : 12.f), 14, MUTE, FONT_BOLD);
    };
    auto slide = [&](const char* name, const char* id, float& v, float lo, float hi, const std::string& value = "") { row(name, value); ui.slider(id, cx, cy + 4, wide, v, lo, hi); };
    auto toggle = [&](const char* name, bool on) { row(name); return ui.button(on ? "On" : "Off", cx, cy - 8, 78, 34, on ? TEAL : 0xD8CCB2, true, 17); };
    auto times = [](float v) { char t[16]; snprintf(t, sizeof t, "%.1fx", v); return std::string(t); };
    row("Your name"); ui.field("name", cx, cy - 8, wide, 38, set.name, 16);
    if (phone) {
        slide("Joystick", "v6", set.stickSens, .5f, 2, times(set.stickSens));
        slide("Look around", "v7", set.lookSens, .2f, 3, times(set.lookSens));
    } else slide("Mouse speed", "v4", set.sens, .2f, 3);
    slide("Render distance", "v8", set.view, VIEW_MIN, VIEW_FULL, set.view >= VIEW_FULL - .5f ? "Everything" : std::to_string(int(set.view + .5f)) + " m");
    row("Graphics"); const char* g[] = {"Fast", "Good", "Best"}; const float part = (wide + 7) / 3; for (int k = 0; k < 3; k++) if (ui.button(g[k], cx + float(k) * part, cy - 8, part - 7, 34, set.quality == k ? CORAL : 0xD8CCB2, true, phone ? 15 : 17)) set.quality = k;
    slide("Field of view", "v5", set.fov, 55, 100);
    slide("Volume", "v1", set.master, 0, 1); slide("Music", "v2", set.music, 0, 1); slide("Effects", "v3", set.effects, 0, 1);
    if (!phone) { if (toggle("Full screen", set.fullscreen)) { set.fullscreen = !set.fullscreen; platform::toggleFullscreen(); } if (toggle("Smooth frames", set.vsync)) { set.vsync = !set.vsync; platform::vsync(set.vsync); } }
    if (toggle("Walking bob", set.bob)) set.bob = !set.bob;
    if (toggle("Show FPS", set.showFps)) set.showFps = !set.showFps;
    if (ui.button("Done", x + w - pad - 134, columns == 2 ? y + 16 : y + h - 58, 134, 44, TEAL)) { set.save(); ui.focus.clear(); if (screen == Screen::Settings) screen = Screen::Title; else panel = Panel::Pause; }
}
void Game::pauseUi() {
    ui.rect(0, 0, ui.W, ui.H, 0x0F2233, .45f); if (panel == Panel::Settings) { settingsUi(); return; }
    float x = ui.W / 2 - 190, y = 190; bool guest = net.mode() == Net::Mode::Guest, hosting = net.mode() == Net::Mode::Host, shut = hosting && net.blocked(); if (shut) y -= 70; ui.card(x, y, 380, hosting ? shut ? 640 : 530 : 460); ui.center(world.shopName, ui.W / 2, y + 30, 32, INK, FONT_SIGN); y += 96; auto item = [&](const char* t, uint32_t c) { bool b = ui.button(t, x + 40, y, 300, 52, c, true, 21); y += 66; return b; };
    if (item("Back to work", CORAL)) closePanel(); if (item("Settings", TEAL)) panel = Panel::Settings;
    if (!guest) { if (!hosting) { if (item("Invite friends", TEAL)) { std::string err; if (!net.host(err)) toast(err, true); else toast("Your shop is open to friends on this network"); } } else { 
            ui.center("Open to friends", ui.W / 2, y, 24, INK, FONT_BOLD); int n = net.guests(); ui.center(n ? std::to_string(n) + (n == 1 ? " friend is here" : " friends are here") : "They pick Join a friend on their PC", ui.W / 2, y + 34, 18, MUTE); y += 88;
            if (shut) { ui.center("Windows is blocking friends", ui.W / 2, y - 16, 19, CORAL, FONT_BOLD); y += 14; if (item("Let friends in", GOLD) && !Net::unblock()) toast("Windows still needs your OK to let friends in", true); y += 30; }
            if (item("Stop hosting", 0x53677A)) net.stop(); } if (item("Save", TEAL) && saveNow()) toast("Saved"); }
    if (item(guest ? "Leave" : "Save and quit to title", 0x53677A)) { if (!guest) saveNow(); net.stop(); screen = Screen::Title; panel = Panel::None; status.clear(); builtRev = ~0u; }
}

// ---------------------------------------------------------------- HUD

void Game::prompt(const std::vector<std::pair<std::string, std::string>>& keys) {
    if (touchControls) return;  // on a phone the touch buttons carry the same words
    float w = 0; for (auto& [k, t] : keys) w += std::max(34.f, ui.width(k, 18, FONT_BOLD) + 18) + 10 + ui.width(t, 20) + 26; float x = (ui.W - w + 26) / 2, y = ui.H - 92; if (keys.empty()) return; ui.rect(x - 18, y - 10, w + 10, 54, 0x0F2233, .66f, 14);
    for (auto& [k, t] : keys) { float kw = std::max(34.f, ui.width(k, 18, FONT_BOLD) + 18); ui.rect(x, y + 2, kw, 32, 0xBFAF8E, 1, 7); ui.rect(x, y, kw, 31, PAPER, 1, 7); ui.center(k, x + kw / 2, y + 5, 18, INK, FONT_BOLD); x += kw + 10; ui.text(t, x, y + 4, 20, 0xFFF6E3); x += ui.width(t, 20) + 26; }
}
std::vector<std::pair<std::string, std::string>> Game::hints() {
    std::vector<std::pair<std::string, std::string>> h; const Box* held = world.findBox(me().box); const Furn* f = target.kind == Target::Furniture || target.kind == Target::Slot || target.kind == Target::RackSlot ? world.findFurn(target.id) : nullptr;
    if (place.on) { h = {{"Click", place.moveId ? "Set down" : "Place " + money(FURN[size_t(place.kind)].price)}, {"R", "Turn"}, {"Right click", "Cancel"}}; if (place.moveId) h.push_back({"X", "Sell for " + money(FURN[size_t(place.kind)].price / 2)}); return h; }
    if (driving()) return {{"WASD", "Drive"}, {"Space", "Brake"}, {"L", "Lamps"}, {"H", "Horn"}, {"V", "View"}, {"E", "Get out"}};
    if (riding()) return {{"E", "Get out"}};
    if (held) { if (target.kind == Target::Slot) h = {{"Click", "Put on shelf"}, {"Right click", "Take back"}}; else if (target.kind == Target::RackSlot) h = {{"Click", "Store box"}}; else if (target.kind == Target::Truck) h = {{"Click", "Load the truck"}}; else if (target.kind == Target::Skip || (f && f->kind == F_BIN)) { if (!held->count) h = {{"Click", "Throw away"}}; } h.push_back({"G", "Set down"}); h.push_back({"F", "Toss"}); return h; }
    switch (target.kind) {
        case Target::Box: { const Box* b = world.findBox(target.id); if (b) h = {{"Click", "Lift " + std::string(PRODUCTS[b->prod].name) + "  x" + std::to_string(b->count)}}; break; }
        case Target::Slot: { if (!f) break; const Slot& s = f->slots[size_t(target.slot)]; if (s.prod != NONE) { h = {{"E", "Set price"}}; if (!s.count) h.push_back({"X", "Clear label"}); } h.push_back({"M", "Move"}); break; }
        case Target::Furniture: case Target::RackSlot: if (!f) break; if (f->kind == F_DESK) h = {{"E", "Use computer"}}; if (f->kind == F_TILL) h = {{"E", "Work the till"}}; if (f->kind == F_SELF && f->till.stuck) h = {{"E", "Unstick it"}}; h.push_back({"M", "Move"}); break;
        case Target::Sign: h = {{"E", world.minute >= DAY_END && !world.open ? "End the day" : world.open ? "Close the shop" : "Open the shop"}}; break; case Target::Switch: h = {{"E", world.lights ? "Lights off" : "Lights on"}}; break; case Target::Litter: h = {{"Hold E", "Sweep up"}}; break; case Target::Truck: h = {{"E", world.truck.driver < 0 ? "Drive the Hermit" : "Ride along"}}; break; default: break;
    }
    return h;
}
void Game::hudUi() {
    // money, level and reputation. On a phone the cards are drawn at 65% in the corners, and the first day is one line.
    const float hk = touchControls ? .65f : 1;
    ui.zoom(hk, 0, 0);
    ui.card(24, 22, 252, 92, PAPER, 14); ui.text(money(world.money), 42, 32, 34, world.money < 0 ? CORAL : INK, FONT_BOLD); ui.text("Level " + std::to_string(world.level), 42, 78, 17, MUTE, FONT_BOLD); ui.rect(112, 84, 146, 9, 0xD8CCB2, 1, 4.5f); ui.rect(112, 84, 146 * clampv(float(world.xp) / world.xpNeed(), .03f, 1.f), 9, GOLD, 1, 4.5f);
    int hh = int(world.minute) / 60, mm = int(world.minute) % 60 / 5 * 5; char clock[16]; snprintf(clock, sizeof clock, "%02d:%02d", hh, mm); ui.zoom(hk, ui.W, 0); ui.card(ui.W - 256, 22, 232, 92, PAPER, 14); ui.text("Day " + std::to_string(world.day), ui.W - 238, 33, 20, MUTE, FONT_BOLD); ui.right(clock, ui.W - 42, 28, 34, INK, FONT_BOLD);
    ui.rect(ui.W - 240, 78, 78, 24, world.open ? TEAL : 0xB9553F, 1, 12); ui.center(world.open ? "OPEN" : "CLOSED", ui.W - 201, 81, 15, 0xFFF8E8, FONT_BOLD); ui.right("Good name " + std::to_string(int(world.reputation)), ui.W - 42, 81, 17, MUTE, FONT_BOLD);
    if (!world.orders.empty()) { ui.rect(ui.W - 256, 124, 232, 34, 0x0F2233, .66f, 10); float e = 1e9f; for (auto& o : world.orders) e = std::min(e, o.eta); ui.text("Delivery in " + std::to_string(int(e) + 1) + " s", ui.W - 240, 130, 18, 0xFFF6E3); }
    // first-day checklist. On a phone it is one line with only the next step, under the money card.
    ui.zoom(1);
    const std::pair<bool, const char*> s[] = {{done.lifted, "Lift a delivery box"}, {done.stocked, "Fill a shelf with it"}, {done.opened, "Turn the window sign to open"}, {done.served, "Serve someone at the checkout"}, {done.ordered, "Order more at the office desk"}};
    if (world.day == 1 && !(done.lifted && done.stocked && done.opened && done.served && done.ordered)) {
        if (touchControls) {
            const char* next = ""; for (auto& step : s) if (!step.first && !*next) next = step.second;
            if (!driving()) { std::string t = std::string("Next: ") + next; float w = ui.width(t, 17, FONT_BOLD) + 24; ui.rect(24, 88, w, 28, 0x0F2233, .62f, 14); ui.text(t, 36, 93, 17, 0xFFF3DC, FONT_BOLD); }
        } else {
            ui.rect(24, 130, 330, 196, 0x0F2233, .62f, 14); ui.text("First day", 42, 140, 22, 0xFFF3DC, FONT_BOLD);
            for (int k = 0; k < 5; k++) { float y = 174 + k * 29.f; ui.rect(44, y + 2, 18, 18, s[k].first ? TEAL : 0x8FA0AE, 1, 5, s[k].first ? 0 : 2); ui.text(s[k].second, 74, y - 1, 18, s[k].first ? 0x9FB4C2 : 0xFFF6E3); }
        }
    }
    for (size_t k = 0; k < toasts.size(); k++) { auto& t = toasts[k]; float a = std::min({1.f, t.age * 6, (4.6f - t.age) * 2}), w = ui.width(t.t, 20, FONT_BOLD) + 44, y = 34 + float(k) * 50; ui.rect(ui.W / 2 - w / 2, y, w, 40, t.bad ? 0xB9553F : 0x1E4F5C, .92f * a, 20); ui.center(t.t, ui.W / 2, y + 8, 20, 0xFFF8E8, FONT_BOLD, a); }
    if (panel != Panel::None || me().till) return;
    if (!driving()) { bool on = target.kind != Target::None; ui.rect(ui.W / 2 - (on ? 6 : 3), ui.H / 2 - (on ? 6 : 3), on ? 12 : 6, on ? 12 : 6, WHITE, .9f, 6, on ? 2.5f : 0); }
    if (const Box* b = world.findBox(me().box)) {  // on a phone it sits under the first-day line, clear of the round buttons
        float bx = touchControls ? 24 : ui.W - 256, by = touchControls ? 176 : ui.H - 214; ui.zoom(hk, 0, 0);
        ui.card(bx, by, 232, 100, PAPER, 14); ui.thumb(b->prod, bx + 6, by + 8, 84, 84); ui.wrap(PRODUCTS[b->prod].name, bx + 96, by + 14, 128, 18, INK, FONT_BOLD); ui.text(std::to_string(b->count) + " / " + std::to_string(PRODUCTS[b->prod].perBox()), bx + 96, by + 64, 24, TEAL, FONT_BOLD);
        ui.zoom(1);
    }
    if (driving()) {  // on a phone the speed card sits at the top left, clear of the stick
        float sy = touchControls ? 120 : ui.H - 116, dy = touchControls ? 146 : ui.H - 146;
        ui.zoom(hk, 0, 0); ui.card(24, sy, 190, 86, PAPER, 14); ui.text(std::to_string(int(std::fabs(world.truck.speed) * 3.6f)), 44, sy + 8, 44, INK, FONT_BOLD); ui.text("km/h", 110, sy + 32, 18, MUTE); ui.text("Bed " + std::to_string(world.truckLoad()) + "/" + std::to_string(world.truckCap()), 44, sy + 56, 17, MUTE, FONT_BOLD); ui.zoom(1);
        float d = world.truck.pos.x - DEPOT_POS.x; if (std::fabs(d) > 9) ui.text("Depot " + std::to_string(int(std::fabs(d))) + " m, shop " + std::to_string(int(std::fabs(world.truck.pos.x - SHOP_W / 2))) + " m", 24, dy, 18, 0xFFF6E3, FONT_BOLD);
    }
    if (target.kind == Target::Slot && !place.on) if (const Furn* f = world.findFurn(target.id)) { const Slot& s = f->slots[size_t(target.slot)]; if (s.prod != NONE) { const Product& p = PRODUCTS[s.prod]; std::string t = std::string(p.brand) + " " + p.name, c = std::to_string(s.count) + " of " + std::to_string(slotCapacity(f->def().slots[size_t(target.slot)], p)) + "    " + money(world.price[s.prod]); float w = std::max(ui.width(t, 20, FONT_BOLD), ui.width(c, 18)) + 40; if (touchControls) { std::string line = t + "    " + c; float lw = ui.width(line, 18, FONT_BOLD) + 40; ui.rect(ui.W / 2 - lw / 2, 96, lw, 34, 0x0F2233, .66f, 12); ui.center(line, ui.W / 2, 103, 18, 0xFFF6E3, FONT_BOLD); }
        else { ui.rect(ui.W / 2 - w / 2, ui.H / 2 + 34, w, 62, 0x0F2233, .66f, 12); ui.center(t, ui.W / 2, ui.H / 2 + 40, 20, 0xFFF6E3, FONT_BOLD); ui.center(c, ui.W / 2, ui.H / 2 + 66, 18, 0xBFE3DD); } } }
    if (place.on) { ui.center(place.ok ? FURN[size_t(place.kind)].name : place.why, ui.W / 2, touchControls ? 100.f : ui.H / 2 + 40, 22, place.ok ? 0xBFF0D8 : 0xFFC0A8, FONT_BOLD); }
    prompt(hints());
}

// ---------------------------------------------------------------- checkout

void Game::tillUi() {
    const Furn* f = world.findFurn(me().till); if (!f) return; const Till& t = f->till; float w = 330, x = ui.W - w - 24, y = touchControls ? 22.f : 134.f;
    float hk = touchControls ? std::min(.65f, (ui.H - 160) / 330) : 1; ui.zoom(hk, ui.W, 0);  // on a phone the receipt shrinks to clear the round buttons
    ui.card(x, y, w, 330, 0xFFFDF6, 10); ui.center(world.shopName, x + w / 2, y + 14, 22, INK, FONT_SIGN); ui.rect(x + 20, y + 46, w - 40, 2, 0xD8CCB2); std::array<int, 40> n{}; for (auto& i : t.items) if (i.scanned) n[i.prod]++; float r = y + 56; int lines = 0; for (size_t p = 0; p < PRODUCTS.size(); p++) if (n[p]) { if (++lines > 8) { ui.text("...", x + 20, r, 17, MUTE); break; } ui.text(std::to_string(n[p]) + "x " + PRODUCTS[p].name, x + 20, r, 17, INK); ui.right(money(world.price[p] * n[p]), x + w - 20, r, 17, INK, FONT_BOLD); r += 25; } ui.rect(x + 20, y + 276, w - 40, 2, 0xD8CCB2); ui.text("Total", x + 20, y + 286, 26, INK, FONT_BOLD); ui.right(money(t.total), x + w - 20, y + 284, 28, TEAL, FONT_BOLD);
    ui.zoom(1);
    if (t.phase == TillPhase::Idle) prompt({{"E", "Step away"}}); else if (t.phase == TillPhase::Placing) prompt({{"...", "They're unpacking their basket"}}); else if (t.phase == TillPhase::Scanning) prompt({{"Click", "Scan each item"}, {"Space", "Scan next"}, {"E", "Step away"}});
    if (t.phase != TillPhase::Pay) return;
    // on a phone the payment panel is pinned to the top left, shrunk to fit the height
    float pk = touchControls ? std::min(1.f, (ui.H - 24) / (t.card ? 470.f : 420.f)) : 1, base = 12 / pk; ui.zoom(pk, 0, 0);
    if (t.card) {
        float cw = 300, cx = touchControls ? base : ui.W / 2 - cw / 2 - 60, cy = touchControls ? base : 250; ui.card(cx, cy, cw, 470, 0x2B343D, 26); ui.rect(cx + 24, cy + 24, cw - 48, 96, 0xBFE8CF, 1, 10); ui.text("Charge the card", cx + 38, cy + 32, 18, 0x2B4A3A); int v = atoi(typed.c_str()); ui.right(money(v), cx + cw - 38, cy + 60, 40, v == t.total ? 0x1D6B46 : 0x23382E, FONT_BOLD);
        const char* keys[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "Del", "0", "OK"}; for (int k = 0; k < 12; k++) if (ui.button(keys[k], cx + 26 + (k % 3) * 85.f, cy + 140 + (k / 3) * 78.f, 78, 64, k == 11 ? GREEN : k == 9 ? CORAL : 0xEFE3CB, true, 24)) { if (k == 9) { if (!typed.empty()) typed.pop_back(); } else if (k == 11) { send(C::TakePay, v); typed.clear(); } else if (typed.size() < 7) typed += keys[k]; } prompt({{"Type", "The total, without the dot"}, {"Enter", "Charge"}});
    } else {
        int due = t.given - t.total; float cw = 640, cx = touchControls ? base : ui.W / 2 - cw / 2 - 120, cy = touchControls ? base : 330; ui.card(cx, cy, cw, 420, 0x3B2C22, 16); ui.text("They paid", cx + 26, cy + 18, 18, 0xE8D3B0); ui.text(money(t.given), cx + 26, cy + 38, 30, 0xFFF6E3, FONT_BOLD); ui.text("Change due", cx + 220, cy + 18, 18, 0xE8D3B0); ui.text(money(due), cx + 220, cy + 38, 30, GOLD, FONT_BOLD); ui.text("In your hand", cx + 420, cy + 18, 18, 0xE8D3B0); ui.text(money(cash), cx + 420, cy + 38, 30, cash == due ? 0x9BE3B9 : cash > due ? 0xFFB59C : 0xFFF6E3, FONT_BOLD);
        const int notes[] = {5000, 2000, 1000, 500, 100}, coins[] = {50, 25, 10, 5, 1}; const uint32_t nc[] = {0xD98A6A, 0x7FB48C, 0x8EA8CF, 0xC9A1C4, 0xBFB98A};
        for (int k = 0; k < 5; k++) { float bx = cx + 24 + k * 120.f; ui.rect(bx - 4, cy + 92, 114, 122, 0x2A1E16, 1, 8); if (ui.button("$" + std::to_string(notes[k] / 100), bx + 6, cy + 100, 94, 104, nc[k], true, 28)) { cash += notes[k]; if (sound) audio::play(Snd::Take, .6f); } ui.rect(bx - 4, cy + 222, 114, 98, 0x2A1E16, 1, 8); float d = 62 - float(k) * 4; bool o = ui.over(bx + 53 - d / 2, cy + 271 - d / 2, d, d); ui.rect(bx + 53 - d / 2, cy + 274 - d / 2, d, d, 0x7D6338, 1, d / 2); ui.rect(bx + 53 - d / 2, cy + 271 - d / 2, d, d, o ? 0xFFE6A6 : k < 3 ? 0xD9DDE0 : 0xE0A46A, 1, d / 2); ui.center(std::to_string(coins[k]) + "c", bx + 53, cy + 260, 19, INK, FONT_BOLD); if (o && input.mpressed[0]) { ui.clicked = true; cash += coins[k]; if (sound) audio::play(Snd::Take, .5f, 0, 1.4f); } }
        if (ui.button("Start over", cx + 24, cy + 348, 150, 48, 0x7A6656)) cash = 0; if (ui.button("Exact", cx + 190, cy + 348, 130, 48, 0x7A6656)) cash = due; if (ui.button("Hand over change", cx + cw - 264, cy + 348, 240, 48, cash >= due ? GREEN : 0x7A6656, cash >= due)) send(C::TakePay, cash);
    }
    ui.zoom(1);
}

// ---------------------------------------------------------------- panels

void Game::priceUi() {
    ui.rect(0, 0, ui.W, ui.H, 0x0F2233, .35f); const Product& p = PRODUCTS[size_t(priceProduct)]; int& pr = world.price[size_t(priceProduct)]; float w = 640, x = ui.W / 2 - w / 2, y = 230; ui.card(x, y, w, 420); ui.rect(x + 28, y + 28, 130, 130, SAND, 1, 12); ui.thumb(priceProduct, x + 33, y + 33, 120, 120); ui.text(p.brand, x + 180, y + 30, 20, MUTE); ui.wrap(p.name, x + 180, y + 54, w - 200, 30, INK, FONT_BOLD); ui.text("Costs you " + money(p.cost) + "   Going rate " + money(p.market), x + 180, y + 126, 18, MUTE);
    int v = pr; float bx = x + 28; for (int d : {-25, -5, -1}) { if (ui.button(std::to_string(d), bx, y + 190, 64, 54, 0xD8CCB2)) v += d; bx += 72; } ui.center(money(pr), x + w / 2, y + 196, 38, TEAL, FONT_BOLD); bx = x + w - 28 - 208; for (int d : {1, 5, 25}) { if (ui.button("+" + std::to_string(d), bx, y + 190, 64, 54, 0xD8CCB2)) v += d; bx += 72; }
    float r = float(pr) / p.market; const char* say = r > 1.35f ? "Most people will walk away" : r > 1.12f ? "Some will think twice" : r > 1.02f ? "A touch over the going rate" : r > .9f ? "Fair price" : "A bargain. People may take extra."; ui.center(say, x + w / 2, y + 266, 20, r > 1.35f ? CORAL : INK, FONT_BOLD); ui.center("You make " + money(pr - p.cost) + " each", x + w / 2, y + 294, 18, MUTE); if (ui.button("Going rate", x + 28, y + 344, 180, 48, GOLD)) v = p.market; if (ui.button("Done", x + w - 168, y + 344, 140, 48, TEAL)) closePanel();
    // on a phone the clear-label button is a menu button here, since the X key is not on the screen
    if (touchControls && target.kind == Target::Slot) if (const Furn* f = world.findFurn(target.id)) if (f->slots[size_t(target.slot)].count == 0 && ui.button("Clear label", x + w / 2 - 90, y + 344, 180, 48, 0x7A6656)) { send(C::ClearLabel, target.id, target.slot); closePanel(); }
    if (v != pr) { send(C::SetPrice, priceProduct, std::max(1, v)); }
}
void Game::summaryUi() {
    ui.rect(0, 0, ui.W, ui.H, 0x0F2233, .55f); const DayStats& d = world.today; float w = 620, x = ui.W / 2 - w / 2, y = 110; ui.card(x, y, w, 660); ui.center("Day " + std::to_string(world.day) + " is done", ui.W / 2, y + 30, 42, INK, FONT_SIGN);
    float r = y + 112; auto row = [&](const char* n, int v, bool minus) { ui.text(n, x + 60, r, 22, INK); ui.right((minus && v ? "- " : "") + money(v), x + w - 60, r, 22, minus ? 0xB9553F : GREEN, FONT_BOLD); r += 38; }; row("Sales", d.revenue, false); row("Stock ordered", d.stock, true); row("Wages", d.wages, true); row("Rent", d.rent, true); row("Power", d.power, true); row("Everything else", d.other, true); ui.rect(x + 60, r + 2, w - 120, 2, 0xD8CCB2); r += 16; ui.text("Day's result", x + 60, r, 28, INK, FONT_BOLD); ui.right(money(d.profit()), x + w - 60, r, 30, d.profit() < 0 ? CORAL : TEAL, FONT_BOLD); r += 66;
    const std::pair<std::string, std::string> s[] = {{std::to_string(d.served), "served"}, {std::to_string(d.lost), "left unhappy"}, {std::to_string(d.items), "items sold"}, {std::to_string(int(world.reputation)), "good name"}}; for (int k = 0; k < 4; k++) { float q = x + 60 + k * 128.f; ui.rect(q, r, 118, 84, SAND, 1, 12); ui.center(s[k].first, q + 59, r + 10, 32, INK, FONT_BOLD); ui.center(s[k].second, q + 59, r + 54, 16, MUTE); }
    if (net.mode() == Net::Mode::Guest) { ui.center("Waiting for the host to start the next day", ui.W / 2, y + 598, 20, MUTE); if (!world.dayOver) closePanel(); } else if (ui.button("Start day " + std::to_string(world.day + 1), ui.W / 2 - 140, y + 584, 280, 54, CORAL, true, 24)) { send(C::NextDay); closePanel(); fade = 0; saveNow(); }
}

// ---------------------------------------------------------------- the office computer

float Game::scrollArea(int id, float x, float y, float w, float h, float content) { float& s = scroll[id]; ui.pans.push_back({x, y, w, h}); if (ui.over(x, y, w, h)) s -= input.wheel * 90; s = clampv(s, 0.f, std::max(0.f, content - h)); if (content > h) { float bh = h * h / content; ui.rect(x + w - 8, y + (h - bh) * s / (content - h), 6, bh, 0xB9AB8C, 1, 3); } ui.setClip(x, y, w, h); return s; }

void Game::computerUi() {
    ui.rect(0, 0, ui.W, ui.H, 0x0F2233, .45f); float w = std::min(1240.f, ui.W - 60), h = 760, x = (ui.W - w) / 2, y = 80; ui.card(x, y, w, h, PAPER, 18); ui.rect(x, y, 206, h, INK, 1, 18); ui.rect(x + 180, y, 26, h, INK); ui.text("Office", x + 28, y + 24, 36, 0xFFF3DC, FONT_SIGN); const char* n[] = {"Order stock", "Prices", "Fittings", "Licences", "Crew", "The shop", "Money"};
    for (int k = 0; k < int(Tab::COUNT); k++) { float ty = y + 92 + k * 54.f; bool on = int(tab) == k, o = ui.over(x + 12, ty, 182, 46); if (on || o) ui.rect(x + 12, ty, 182, 46, on ? CORAL : 0x35506B, 1, 10); ui.text(n[k], x + 30, ty + 11, 20, 0xFFF6E3, FONT_BOLD); if (o) { ui.hot = n[k]; if (input.mpressed[0]) { tab = Tab(k); ui.clicked = true; ui.focus.clear(); } } }
    ui.text("In the bank", x + 28, y + h - 128, 16, 0x9FB4C2); ui.text(money(world.money), x + 28, y + h - 106, 24, world.money < 0 ? 0xFFB59C : 0xFFF6E3, FONT_BOLD); if (ui.button("Close", x + 24, y + h - 62, 158, 42, 0x53677A)) closePanel(); float cx = x + 236, cw = w - 266, cy = y + 28, ch = h - 56;
    switch (tab) { case Tab::Order: orderTab(cx, cy, cw, ch); break; case Tab::Prices: pricesTab(cx, cy, cw, ch); break; case Tab::Fittings: fittingsTab(cx, cy, cw, ch); break; case Tab::Licences: licenceTab(cx, cy, cw, ch); break; case Tab::Crew: crewTab(cx, cy, cw, ch); break; case Tab::Shop: shopTab(cx, cy, cw, ch); break; case Tab::Money: moneyTab(cx, cy, cw, ch); break; default: break; }
    ui.noClip();
    for (size_t k = 0; k < toasts.size(); k++) { auto& t = toasts[k]; float tw = ui.width(t.t, 20, FONT_BOLD) + 44, ty = 20 + float(k) * 46; ui.rect(ui.W / 2 - tw / 2, ty, tw, 38, t.bad ? 0xB9553F : 0x1E4F5C, 1, 19); ui.center(t.t, ui.W / 2, ty + 7, 20, 0xFFF8E8, FONT_BOLD); }
}
void Game::orderTab(float x, float y, float w, float h) {
    ui.text("Order stock", x, y, 32, INK, FONT_SIGN); float side = 270, gw = w - side - 24; int cols = std::max(2, int(gw / 205)); float cw = (gw - 12) / cols; std::vector<int> v; for (size_t p = 0; p < PRODUCTS.size(); p++) if (world.hasLicence(PRODUCTS[p].licence)) v.push_back(int(p)); float ch = 174, top = y + 54; int rows = (int(v.size()) + cols - 1) / cols; float s = scrollArea(0, x, top, gw, h - 54, rows * ch);
    for (size_t k = 0; k < v.size(); k++) { int p = v[k]; const Product& q = PRODUCTS[size_t(p)]; float bx = x + float(int(k) % cols) * cw, by = top + float(int(k) / cols) * ch - s; if (by > top + h || by + ch < top) continue; ui.rect(bx, by, cw - 10, ch - 10, SAND, 1, 12); ui.thumb(p, bx + 6, by + 8, 76, 76); ui.wrap(q.name, bx + 86, by + 12, cw - 104, 17, INK, FONT_BOLD); int sh = world.stockOnShelves(p), bo = world.stockInBoxes(p); ui.text("Shelf " + std::to_string(sh), bx + 86, by + 58, 15, sh ? MUTE : 0xB9553F); ui.text("Boxed " + std::to_string(bo), bx + 86, by + 76, 15, MUTE); ui.text(money(q.cost * q.perBox()), bx + 14, by + 98, 19, INK, FONT_BOLD); ui.text("box of " + std::to_string(q.perBox()), bx + 14, by + 124, 15, MUTE);
        int& c = cart[size_t(p)]; if (ui.button("-", bx + cw - 122, by + 112, 32, 34, 0xD8CCB2, c > 0)) c--; ui.center(std::to_string(c), bx + cw - 74, by + 116, 22, INK, FONT_BOLD); if (ui.button("+", bx + cw - 56, by + 112, 32, 34, TEAL)) c++; }
    ui.noClip(); float sx = x + w - side; ui.rect(sx, y + 54, side, h - 54, SAND, 1, 14); ui.text("Your order", sx + 20, y + 68, 24, INK, FONT_BOLD); std::vector<Want> lines; float r = y + 106; int n = 0; for (size_t p = 0; p < PRODUCTS.size(); p++) if (cart[p]) { lines.push_back({uint8_t(p), int8_t(cart[p])}); n += cart[p]; if (lines.size() <= 13) { ui.text(std::to_string(cart[p]) + "x " + PRODUCTS[p].name, sx + 20, r, 17, INK); r += 25; } } if (lines.size() > 13) ui.text("and more", sx + 20, r, 17, MUTE); if (lines.empty()) ui.wrap("Pick boxes on the left. Anything you order arrives at the kerb outside.", sx + 20, r, side - 40, 17, MUTE);
    float b = y + h - 210; if (ui.button("Deliver to the kerb", sx + 20, b, side - 40, 40, pickup ? 0xD8CCB2 : INK, true, 17)) pickup = false; if (ui.button("I'll drive to the depot", sx + 20, b + 48, side - 40, 40, pickup ? INK : 0xD8CCB2, true, 17)) pickup = true; ui.text(pickup ? "8% off, no delivery fee" : "Includes delivery fee", sx + 20, b + 96, 15, MUTE); int cost = world.orderCost(lines, pickup); ui.text("Total", sx + 20, b + 122, 20, INK, FONT_BOLD); ui.right(money(cost), sx + side - 20, b + 118, 26, cost > world.money ? CORAL : TEAL, FONT_BOLD); if (ui.button("Place order", sx + 20, b + 156, side - 40, 44, CORAL, n > 0)) { Cmd c; c.type = C::Order; c.a = pickup; c.list = lines; bool ok = cost <= world.money && n <= 40; send(c); if (ok) { cart = {}; done.ordered = true; } }
}
void Game::pricesTab(float x, float y, float w, float h) {
    ui.text("Prices", x, y, 32, INK, FONT_SIGN); if (ui.button("Set all to going rate", x + w - 440, y, 210, 38, GOLD, true, 17)) for (size_t p = 0; p < PRODUCTS.size(); p++) send(C::SetPrice, int(p), PRODUCTS[p].market); if (ui.button("Set all 8% over", x + w - 218, y, 206, 38, 0xD8CCB2, true, 17)) for (size_t p = 0; p < PRODUCTS.size(); p++) send(C::SetPrice, int(p), PRODUCTS[p].market * 108 / 100);
    float top = y + 84; const float col[] = {70, 330, 440, 560, 780}; const char* hd[] = {"Product", "Cost", "Going rate", "Your price", "Margin"}; for (int k = 0; k < 5; k++) ui.text(hd[k], x + col[k], y + 56, 16, MUTE, FONT_BOLD); std::vector<int> v; for (size_t p = 0; p < PRODUCTS.size(); p++) if (world.hasLicence(PRODUCTS[p].licence)) v.push_back(int(p)); float s = scrollArea(1, x, top, w, h - 84, float(v.size()) * 58);
    for (size_t k = 0; k < v.size(); k++) { int p = v[k]; const Product& q = PRODUCTS[size_t(p)]; float r = top + float(k) * 58 - s; if (r > top + h || r < top - 60) continue; if (k % 2 == 0) ui.rect(x, r, w - 14, 56, SAND, 1, 8); ui.thumb(p, x + 8, r + 3, 50, 50); ui.text(q.name, x + col[0], r + 16, 19, INK, FONT_BOLD); ui.text(money(q.cost), x + col[1], r + 17, 18, MUTE); ui.text(money(q.market), x + col[2], r + 17, 18, MUTE); int pr = world.price[size_t(p)], nv = pr; if (ui.button("-5", x + col[3], r + 11, 40, 34, 0xD8CCB2, true, 16)) nv -= 5; if (ui.button("+5", x + col[3] + 150, r + 11, 40, 34, 0xD8CCB2, true, 16)) nv += 5; float rr = float(pr) / q.market; ui.center(money(pr), x + col[3] + 95, r + 14, 22, rr > 1.3f ? CORAL : TEAL, FONT_BOLD); ui.text(money(pr - q.cost) + "  each", x + col[4], r + 17, 18, pr < q.cost ? CORAL : GREEN, FONT_BOLD); if (nv != pr) send(C::SetPrice, p, std::max(1, nv)); }
}
void Game::fittingsTab(float x, float y, float w, float h) {
    ui.text("Fittings", x, y, 32, INK, FONT_SIGN); ui.text("Buy one, then point at the floor to place it. Press M on anything to move or sell it.", x + 170, y + 12, 17, MUTE); int cols = 3; float cw = w / cols, ch = 196, top = y + 54; float s = scrollArea(2, x, top, w, h - 54, 4 * ch); int n = 0;
    for (int k = 0; k < F_COUNT; k++) { if (k == F_DESK) continue; auto& f = FURN[size_t(k)]; float bx = x + float(n % cols) * cw, by = top + float(n / cols) * ch - s; n++; ui.rect(bx, by, cw - 14, ch - 12, SAND, 1, 12); ui.thumb(THUMB_FURN + k, bx + 8, by + 8, 116, 116); ui.text(f.name, bx + 132, by + 14, 20, INK, FONT_BOLD); ui.wrap(f.blurb, bx + 132, by + 42, cw - 160, 15, MUTE); ui.text(money(f.price), bx + 18, by + 138, 22, INK, FONT_BOLD); bool ok = world.level >= f.level; if (ui.button(ok ? "Place" : "Level " + std::to_string(f.level), bx + cw - 144, by + 132, 114, 40, TEAL, ok && world.money >= f.price, 18)) { place = {}; place.on = true; place.kind = k; closePanel(); } }
    // the long Hermit: one purchase per shop, fitted as soon as nobody is in the cab
    float bx = x + float(n % cols) * cw, by = top + float(n / cols) * ch - s; ui.rect(bx, by, cw - 14, ch - 12, SAND, 1, 12);
    ui.text("Long Hermit", bx + 20, by + 14, 20, INK, FONT_BOLD); ui.wrap("A four-wheel pickup with a long bed: 24 boxes, and two seats beside the driver.", bx + 20, by + 42, cw - 40, 15, MUTE);
    ui.text(money(TRUCK_UPGRADE_PRICE), bx + 18, by + 138, 22, INK, FONT_BOLD);
    if (world.bigTruck) { ui.rect(bx + cw - 144, by + 132, 114, 40, 0xCFE6DC, 1, 10); ui.center("Yours", bx + cw - 87, by + 141, 18, GREEN, FONT_BOLD); }
    else if (world.bigPending) ui.center("Fitted when empty", bx + cw - 87, by + 141, 16, MUTE, FONT_BOLD);
    else { bool ok = world.level >= TRUCK_UPGRADE_LEVEL; if (ui.button(ok ? "Buy" : "Level " + std::to_string(TRUCK_UPGRADE_LEVEL), bx + cw - 144, by + 132, 114, 40, TEAL, ok && world.money >= TRUCK_UPGRADE_PRICE, 18)) send(C::BuyTruck); }
}
void Game::licenceTab(float x, float y, float w, float h) {
    ui.text("Licences", x, y, 32, INK, FONT_SIGN); float top = y + 54, ch = 112; float s = scrollArea(3, x, top, w, h - 54, float(LICENCES.size()) * ch);
    for (size_t k = 0; k < LICENCES.size(); k++) { auto& l = LICENCES[k]; float r = top + float(k) * ch - s; ui.rect(x, r, w - 14, ch - 12, SAND, 1, 12); ui.text(l.name, x + 20, r + 14, 23, INK, FONT_BOLD); ui.wrap(l.blurb, x + 20, r + 48, w - 590, 16, MUTE); float ix = x + w - 540; int c = 0; for (size_t p = 0; p < PRODUCTS.size() && c < 6; p++) if (PRODUCTS[p].licence == k) { ui.thumb(int(p), ix + c * 52.f, r + 24, 50, 50, world.hasLicence(int(k)) ? 1 : .55f); c++; } if (world.hasLicence(int(k))) { ui.rect(x + w - 196, r + 30, 160, 42, 0xCFE6DC, 1, 10); ui.center("Yours", x + w - 116, r + 39, 20, GREEN, FONT_BOLD); } else if (world.level < l.level) ui.button("Level " + std::to_string(l.level), x + w - 196, r + 28, 160, 42, TEAL, false); else if (ui.button(money(l.price), x + w - 196, r + 28, 160, 42, CORAL, world.money >= l.price)) send(C::BuyLicence, int(k)); }
}
void Game::crewTab(float x, float y, float w, float h) {
    portraits(); ui.text("Crew", x, y, 32, INK, FONT_SIGN); ui.text("Wages today " + money(world.dailyWages()), x + 110, y + 12, 17, MUTE); float cw = w / 4; for (int r = 0; r < R_COUNT; r++) { auto& d = ROLES[size_t(r)]; float bx = x + r * cw, by = y + 54; ui.rect(bx, by, cw - 12, 210, SAND, 1, 12); ui.thumb(THUMB_ROLE + r, bx + 8, by + 8, 84, 84); ui.text(d.name, bx + 98, by + 16, 21, INK, FONT_BOLD); ui.text(money(d.wage), bx + 98, by + 46, 16, MUTE); ui.text("a day", bx + 98, by + 64, 15, MUTE); ui.wrap(d.blurb, bx + 14, by + 98, cw - 42, 15, MUTE); bool ok = world.level >= d.level; if (ui.button(ok ? "Hire " + money(d.hire) : "Level " + std::to_string(d.level), bx + 14, by + 160, cw - 42, 38, CORAL, ok && world.money >= d.hire && world.staff.size() < 12, 17)) send(C::Hire, r); }
    float top = y + 280, ch = 96; float s = scrollArea(4, x, top, w, h - 280, float(world.staff.size()) * ch); if (world.staff.empty()) ui.text("Nobody works here yet. It's just you and the gulls.", x + 8, top + 20, 20, MUTE); static int confirm = 0; int k = 0; int fire = 0;
    for (auto& e : world.staff) { float r = top + float(k) * ch - s; ui.rect(x, r, w - 14, ch - 10, SAND, 1, 12); ui.thumb(THUMB_CREW + k, x + 10, r + 3, 80, 80); ui.text(e.name, x + 104, r + 12, 22, INK, FONT_BOLD); ui.text(std::string(ROLES[e.role].name) + ", level " + std::to_string(e.level), x + 104, r + 42, 17, MUTE); ui.rect(x + 104, r + 68, 180, 7, 0xD8CCB2, 1, 3.5f); ui.rect(x + 104, r + 68, 180 * clampv(float(e.xp) / e.need(), .02f, 1.f), 7, GOLD, 1, 3.5f); ui.text(money(e.wage()) + " a day", x + 330, r + 20, 18, INK); char sp[24]; snprintf(sp, sizeof sp, "Speed x%.2f", e.speed()); ui.text(sp, x + 330, r + 46, 18, MUTE); if (ui.button(e.active ? "Working" : "On a break", x + w - 330, r + 22, 140, 42, e.active ? TEAL : GOLD, true, 18)) send(C::StaffActive, e.id, !e.active); if (ui.button(confirm == e.id ? "Sure?" : "Let go", x + w - 178, r + 22, 140, 42, confirm == e.id ? CORAL : 0x53677A, true, 18)) { if (confirm == e.id) fire = e.id; else confirm = e.id; } k++; }
    if (fire) { send(C::Fire, fire); confirm = 0; }
}
void Game::shopTab(float x, float y, float w, float) {
    ui.text("The shop", x, y, 32, INK, FONT_SIGN); static std::string name; static bool editing = false; if (!editing) name = world.shopName; ui.text("Name over the door", x, y + 60, 18, INK, FONT_BOLD); bool enter = ui.field("shop", x, y + 86, 380, 48, name, 18); editing = ui.focus == "shop" || name != world.shopName; if (ui.button("Repaint sign", x + 394, y + 87, 160, 46, TEAL, name != world.shopName && !name.empty()) || (enter && !name.empty())) { Cmd c; c.type = C::RenameShop; c.s = name; send(c); editing = false; if (net.mode() == Net::Mode::Guest) ui.focus.clear(); }
    ui.text("Walls", x, y + 160, 20, INK, FONT_BOLD); float cw = w / 7; for (size_t k = 0; k < WALLS.size(); k++) { auto& f = WALLS[k]; float bx = x + float(k) * cw; bool on = world.wall == k; ui.rect(bx, y + 190, cw - 12, 62, f.color, 1, 10); if (on) ui.rect(bx, y + 190, cw - 12, 62, INK, 1, 10, 4); ui.text(f.name, bx + 2, y + 258, 16, INK, FONT_BOLD); if (on) ui.text("On the walls", bx + 2, y + 280, 15, MUTE); else if (ui.button(f.price ? money(f.price) : "Free", bx, y + 280, cw - 12, 32, 0xD8CCB2, world.money >= f.price, 16)) send(C::Paint, int(k)); }
    ui.text("Floor", x, y + 336, 20, INK, FONT_BOLD); cw = w / 5; for (size_t k = 0; k < FLOORS.size(); k++) { auto& f = FLOORS[k]; float bx = x + float(k) * cw; bool on = world.floor == k; ui.rect(bx, y + 366, cw - 12, 62, f.color, 1, 10); if (f.style == 25) for (int i = 0; i < 8; i++) ui.rect(bx + 6 + i * (cw - 24) / 8, y + 372 + (i % 2) * 25.f, (cw - 24) / 8, 25, 0xFFFFFF, .45f); if (f.style == 24) for (int i = 1; i < 4; i++) ui.rect(bx, y + 366 + i * 15.f, cw - 12, 2, 0x000000, .16f); if (on) ui.rect(bx, y + 366, cw - 12, 62, INK, 1, 10, 4); ui.text(f.name, bx + 2, y + 434, 16, INK, FONT_BOLD); if (on) ui.text("Laid down", bx + 2, y + 456, 15, MUTE); else if (ui.button(f.price ? money(f.price) : "Free", bx, y + 456, cw - 12, 32, 0xD8CCB2, world.money >= f.price, 16)) send(C::Floor, int(k)); }
    ui.rect(x, y + 516, w - 12, 150, SAND, 1, 12); ui.text("Room to grow", x + 22, y + 530, 24, INK, FONT_BOLD); auto dims = [](const Expansion& e) { return std::to_string(e.w / 2) + " x " + std::to_string(e.d / 2) + " m"; }; ui.text("Now " + dims(world.area()) + ", rent " + money(world.area().rent) + " a day", x + 22, y + 566, 18, MUTE); if (size_t(world.expansion) + 1 < EXPANSIONS.size()) { auto& e = EXPANSIONS[size_t(world.expansion) + 1]; ui.text("Next " + dims(e) + ", rent " + money(e.rent) + " a day", x + 22, y + 594, 18, INK); bool ok = world.level >= e.level; if (ui.button(ok ? "Knock through " + money(e.price) : "Level " + std::to_string(e.level), x + w - 310, y + 562, 270, 54, CORAL, ok && world.money >= e.price)) send(C::Expand); } else ui.text("You have the whole building.", x + 22, y + 594, 18, INK);
}
void Game::moneyTab(float x, float y, float w, float) {
    ui.text("Money", x, y, 32, INK, FONT_SIGN); const std::pair<const char*, std::string> c[] = {{"In the bank", money(world.money)}, {"Sold today", money(world.today.revenue)}, {"Bills tonight", money(world.dailyRent() + world.dailyPower() + world.dailyWages())}, {"Owed to the bank", money(world.loan)}}; float cw = w / 4; for (int k = 0; k < 4; k++) { ui.rect(x + k * cw, y + 54, cw - 12, 92, SAND, 1, 12); ui.text(c[k].first, x + k * cw + 18, y + 66, 17, MUTE); ui.text(c[k].second, x + k * cw + 18, y + 94, 28, INK, FONT_BOLD); }
    ui.text("Daily result", x, y + 172, 20, INK, FONT_BOLD); float gx = x, gy = y + 204, gw = w - 12, gh = 220; ui.rect(gx, gy, gw, gh, SAND, 1, 12); size_t n = std::min<size_t>(14, world.history.size()); if (!n) ui.center("Your first result shows up after tonight.", gx + gw / 2, gy + 96, 20, MUTE); else { int hi = 100, lo = 0; for (size_t k = world.history.size() - n; k < world.history.size(); k++) { hi = std::max(hi, world.history[k].profit()); lo = std::min(lo, world.history[k].profit()); } float sc = (gh - 70) / float(hi - lo), zero = gy + 28 + float(hi) * sc, bw = (gw - 40) / 14; ui.rect(gx + 20, zero, gw - 40, 2, 0xB9AB8C); for (size_t k = 0; k < n; k++) { auto& d = world.history[world.history.size() - n + k]; float v = float(d.profit()) * sc, bx = gx + 20 + float(k) * bw; ui.rect(bx + 5, v > 0 ? zero - v : zero, bw - 10, std::max(2.f, std::fabs(v)), v > 0 ? TEAL : CORAL, 1, 4); ui.center(std::to_string(d.day), bx + bw / 2, gy + gh - 26, 15, MUTE); if (ui.over(bx, gy, bw, gh)) ui.center(money(d.profit()), bx + bw / 2, gy + 6, 17, INK, FONT_BOLD); } }
    ui.text("Loans", x, y + 452, 20, INK, FONT_BOLD); ui.text("One at a time. Interest is 2% a day.", x + 76, y + 454, 17, MUTE); if (!world.loan) { int k = 0; for (int a : {50000, 200000, 500000}) if (ui.button("Borrow " + money(a), x + float(k++) * 236, y + 488, 222, 50, 0xD8CCB2)) send(C::Loan, a); } else { if (ui.button("Pay back " + money(std::min(world.loan, 10000)), x, y + 488, 222, 50, 0xD8CCB2, world.money > 0)) send(C::Repay, 10000); if (ui.button("Clear the loan", x + 236, y + 488, 222, 50, TEAL, world.money >= world.loan)) send(C::Repay, world.loan); }
    ui.text("Tonight's bills", x, y + 566, 20, INK, FONT_BOLD); ui.text("Rent " + money(world.dailyRent()) + "      Power " + money(world.dailyPower()) + "      Wages " + money(world.dailyWages()) + (world.loan ? "      Interest " + money(world.loan / 50) : ""), x, y + 598, 19, MUTE);
}
