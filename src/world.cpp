#include "world.h"

#include <cstdio>
#include <cstdlib>

const char* bubbleText(Bubble b) {
    switch (b) {
        case Bubble::Happy: return "Lovely shop!";
        case Bubble::Pricey: return "Too dear for me";
        case Bubble::Missing: return "None left?";
        case Bubble::Waiting: return "Is anyone serving?";
        case Bubble::Dark: return "It's dark in here";
        case Bubble::Angry: return "I'm off!";
        case Bubble::Dirty: return "Bit grubby...";
        default: return "";
    }
}

std::string randomStaffName(uint32_t seed) {
    static const char* first[] = {"Isla", "Tomas", "Wren", "Osk", "Marnie", "Bram", "Nessa", "Pilar", "Eskil", "Juno", "Corin", "Dunya", "Fen", "Hollis", "Ines", "Rafe"};
    static const char* last[] = {"Tarrow", "Quill", "Marsh", "Penhale", "Dory", "Vane", "Skerry", "Holm", "Ferris", "Lunt", "Brine", "Coble"};
    Rng r(seed);
    std::string a = first[r.i(16)];
    return a + " " + last[r.i(12)];
}

AABB Furn::solid() const {
    float hw = def().w * CELL * .5f;
    vec3 a = toWorld({-hw, 0, def().solidZ0}), b = toWorld({hw, 0, def().solidZ1});
    return {{std::min(a.x, b.x), 0, std::min(a.z, b.z)}, {std::max(a.x, b.x), def().height, std::max(a.z, b.z)}};
}

// ---------------------------------------------------------------- setup, saving

World::World() { newGame(); }

int World::addFurn(int kind, int gx, int gz, int rot) {
    Furn f;
    f.id = nextId++; f.kind = uint8_t(kind); f.gx = gx; f.gz = gz; f.rot = uint8_t(rot);
    f.slots.resize(FURN[size_t(kind)].slots.size());
    furn.push_back(f);
    changed();
    return f.id;
}

Box& World::addBox(int prod, vec3 pos) {
    Box b;
    b.id = nextId++; b.prod = uint8_t(prod); b.count = int16_t(PRODUCTS[size_t(prod)].perBox()); b.pos = pos;
    boxes.push_back(b);
    return boxes.back();
}

void World::newGame() {
    auto keep = players;
    shopName = "SALTMARKET"; money = 80000; loan = xp = 0; level = day = 1; minute = DAY_START; reputation = 45;
    open = dayOver = false; lights = true; licences = 1; expansion = wall = floor = 0; nextId = 1;
    price.clear();
    for (auto& p : PRODUCTS) price.push_back(p.market);
    furn.clear(); boxes.clear(); customers.clear(); staff.clear(); orders.clear(); litter.clear(); history.clear(); events.clear();
    players = keep;
    for (auto& p : players) { p.box = p.till = 0; }
    truck = {}; bigTruck = bigPending = false; today = {}; today.day = 1;
    addFurn(F_TILL, 12, 1, 2);      // cashier with their back to the window
    addFurn(F_SHELF, 4, 13, 2);
    addFurn(F_SHELF, 7, 13, 2);
    addFurn(F_DESK, 0, 8, 1);
    addFurn(F_BIN, 0, 12, 1);
    addFurn(F_RACK, 14, 13, 2);
    furn[1].slots[0].prod = furn[1].slots[1].prod = 0;
    const int first[] = {0, 2, 4, 6, 7};
    for (int i = 0; i < 5; i++) addBox(first[i], {1.2f + (i % 3) * .8f, .02f + (i / 3) * .5f, 2.2f});
    changed();
}

// Version 3 saves hold four players; everyone after that, the full room of ten. Empty slots read back as empty.
void World::ioPlayers(Archive& a) {
    size_t held = fileVersion == 3 ? 4 : MAX_PLAYERS;
    for (size_t i = 0; i < MAX_PLAYERS; i++) {
        if (i < held) a.io(players[i]);
        else if (a.reading) players[i] = Player{};
    }
}

void World::io(Archive& a) {
    a.all(shopName, money, loan, xp, level, day, minute, reputation, open, lights, dayOver, licences, expansion, wall, floor, price, furn, boxes,
          customers, staff, orders, litter);
    ioPlayers(a);
    a.all(truck, today, history, nextId, layoutRev);
    if (fileVersion >= 5) a.all(bigTruck, bigPending, truck.pass[0], truck.pass[1]);
    if (!a.reading) return;
    // Anything used as an index is checked here, once, so the rest of the code can trust it.
    if (price.size() != PRODUCTS.size() || expansion >= EXPANSIONS.size() || wall >= WALLS.size() || floor >= FLOORS.size()) a.bad = true;
    for (int8_t s : {truck.driver, truck.pass[0], truck.pass[1]}) if (s < -1 || s >= MAX_PLAYERS) a.bad = true;
    for (auto& f : furn) {
        if (f.slots.size() != f.def().slots.size()) a.bad = true;
        for (auto& s : f.slots) if (s.prod != NONE && s.prod >= PRODUCTS.size()) a.bad = true;
        for (auto& i : f.till.items) if (i.prod >= PRODUCTS.size()) a.bad = true;
        f.rot &= 3;
    }
    for (auto& b : boxes) {
        if (b.prod >= PRODUCTS.size() || (b.at == BoxAt::Truck && b.slot >= truckCap())) a.bad = true;
        if (b.at == BoxAt::Rack) { auto* f = findFurn(b.holder); if (!f || b.slot >= f->def().boxSlots.size()) a.bad = true; }
    }
    for (auto& c : customers) for (auto& w : c.basket) if (w.prod >= PRODUCTS.size()) a.bad = true;
    for (auto& o : orders) for (auto& w : o.lines) if (w.prod >= PRODUCTS.size()) a.bad = true;
}

bool World::save(const std::string& path) {
    Archive a;
    uint32_t magic = 0x544C4153, v = SAVE_VERSION;
    a.all(magic, v); io(a);
    std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(a.buf.data(), 1, a.buf.size(), f) == a.buf.size();
    ok = fclose(f) == 0 && ok;
    if (!ok) return false;
    remove(path.c_str());
    return rename(tmp.c_str(), path.c_str()) == 0;
}

bool World::load(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    Archive a; a.reading = true;
    uint8_t tmp[4096];
    for (size_t n; (n = fread(tmp, 1, sizeof tmp, f)) > 0;) a.buf.insert(a.buf.end(), tmp, tmp + n);
    fclose(f);
    uint32_t magic = 0, v = 0;
    a.all(magic, v);
    if (magic != 0x544C4153 || v < 3 || v > SAVE_VERSION) return false;
    World w; w.fileVersion = v; w.io(a);
    if (a.bad) return false;
    auto keep = players;
    *this = w; fileVersion = SAVE_VERSION;
    players = keep;
    for (auto& p : players) p.box = p.till = 0;
    // Shoppers are not worth restoring; whatever they held goes back into the ledger as unsold stock.
    for (auto& c : customers) for (auto& it : c.basket) {
        for (auto& fu : furn) for (size_t i = 0; i < fu.slots.size() && it.qty > 0; i++) {
            Slot& s = fu.slots[i];
            int room = s.prod == it.prod ? slotCapacity(fu.def().slots[i], PRODUCTS[it.prod]) - s.count : 0;
            int n = std::min<int>(room, it.qty);
            if (n > 0) { s.count = int16_t(s.count + n); it.qty = int8_t(it.qty - n); }
        }
    }
    customers.clear();
    for (auto& fu : furn) fu.till = {};
    for (auto& b : boxes) if (b.at == BoxAt::Player || b.at == BoxAt::Staff) { b.at = BoxAt::Ground; b.holder = 0; b.rest = false; }
    for (auto& s : staff) { s.job = Job::Idle; s.box = 0; s.busy = false; s.path.clear(); }
    truck.driver = -1; truck.pass[0] = truck.pass[1] = -1; truck.speed = 0;
    changed();
    return true;
}

// ---------------------------------------------------------------- lookups

template <class V> static auto* findId(V& v, int id) {
    for (auto& e : v) if (e.id == id) return &e;
    return static_cast<decltype(&v[0])>(nullptr);
}
Furn* World::findFurn(int id) { return findId(furn, id); }
const Furn* World::findFurn(int id) const { return findId(furn, id); }
Box* World::findBox(int id) { return id ? findId(boxes, id) : nullptr; }
const Box* World::findBox(int id) const { return id ? findId(boxes, id) : nullptr; }
Customer* World::findCustomer(int id) { return id ? findId(customers, id) : nullptr; }
const Customer* World::findCustomer(int id) const { return id ? findId(customers, id) : nullptr; }

Box* World::rackBox(int f, int slot) {
    for (auto& b : boxes) if (b.at == BoxAt::Rack && b.holder == f && b.slot == slot) return &b;
    return nullptr;
}
int World::truckLoad() const { int n = 0; for (auto& b : boxes) n += b.at == BoxAt::Truck; return n; }
// The Hermit's bed: two across, three rows, two high. The long bed: three across, four rows, two high.
// Floors are at y .57 (Hermit) and .79 (long bed); a box's origin is the middle of its bottom.
vec3 World::truckSlot(int i) const {
    if (!bigTruck) return {i % 2 ? .32f : -.32f, .66f + (i / 6) * .47f, -.22f - (i % 6 / 2) * .52f};
    int j = i % 12;
    return {(j % 3 - 1) * .52f, .88f + (i / 12) * .47f, -.62f - (j / 3) * .50f};
}
vec3 World::seatLocal(int seat) const {
    if (bigTruck) return seat == 0 ? vec3{0, .56f, .36f} : vec3{seat == 1 ? -.45f : .45f, .56f, .36f};
    return seat == 0 ? vec3{0, .40f, .46f} : vec3{seat == 1 ? -.44f : .44f, .40f, .46f};
}
void World::upgradeTruck() {
    bigTruck = true; bigPending = false; changed();
    emit(Ev::Build, truck.pos); toast("The Hermit has its long bed now. It carries 24 boxes.");
}
vec3 World::truckToWorld(vec3 l) const { return truck.pos + xform(mat4::rotY(truck.yaw), l); }

int World::stockOnShelves(int p) const { int n = 0; for (auto& f : furn) for (auto& s : f.slots) if (s.prod == p) n += s.count; return n; }
int World::stockInBoxes(int p) const { int n = 0; for (auto& b : boxes) if (b.prod == p) n += b.count; return n; }
int World::charm() const { int n = 0; for (auto& f : furn) n += f.def().charm; return n; }
int World::dailyPower() const { int n = lights ? 300 : 0; for (auto& f : furn) n += f.def().powerPerDay; return n; }
int World::dailyWages() const { int n = 0; for (auto& s : staff) n += s.wage(); return n; }
int World::queueLength(int till) const {
    int n = 0;
    for (auto& c : customers) n += c.till == till && (c.state == CS::Queue || c.state == CS::ToQueue || c.state == CS::Checkout);
    return n;
}
bool World::tillStaffed(const Furn& f) const {
    if (f.kind == F_SELF || f.till.player >= 0) return true;
    for (auto& s : staff) if (s.role == R_CASHIER && s.furn == f.id && s.job == Job::ManTill && s.busy) return true;
    return false;
}
int World::orderCost(const std::vector<Want>& lines, bool pickup) const {
    int sum = 0, n = 0;
    for (auto& l : lines) if (l.prod < PRODUCTS.size() && l.qty > 0) { sum += PRODUCTS[l.prod].cost * PRODUCTS[l.prod].perBox() * l.qty; n += l.qty; }
    return pickup ? sum * 92 / 100 : sum + (n ? 400 + 100 * n : 0);
}

AABB World::boxBounds(const Box& b) const {
    vec3 s = PRODUCTS[b.prod].boxSize();
    float c = std::fabs(std::cos(b.yaw)), n = std::fabs(std::sin(b.yaw));
    float hx = (s.x * c + s.z * n) * .5f, hz = (s.x * n + s.z * c) * .5f;
    return {{b.pos.x - hx, b.pos.y, b.pos.z - hz}, {b.pos.x + hx, b.pos.y + s.y, b.pos.z + hz}};
}

std::vector<AABB> World::walls() const {
    float w = area().w * CELL, d = area().d * CELL, t = .15f, H = SHOP_H;
    return {
        {{-TOWN_X - 5, 0, -t}, {DOOR_X0, H, t}}, {{DOOR_X1, 0, -t}, {TOWN_X + 5, H, t}}, {{DOOR_X0, 2.35f, -t}, {DOOR_X1, H, t}},
        {{-t * 2, 0, 0}, {0, H, SHOP_D}}, {{w, 0, 0}, {w + t, H, d}}, {{0, 0, d}, {w + t, H, d + t}},
        {{SKIP_POS.x - .8f, 0, SKIP_POS.z - .5f}, {SKIP_POS.x + .8f, 1.15f, SKIP_POS.z + .5f}},
        {{-TOWN_X - 5, 0, QUAY_Z - 1}, {TOWN_X + 5, 1.f, QUAY_Z + .2f}},
        {{-TOWN_X - 5, 0, -30}, {-TOWN_X, 4, 1}}, {{TOWN_X, 0, -30}, {TOWN_X + 5, 4, 1}},
    };
}
std::vector<AABB> World::solids() const {
    std::vector<AABB> v = walls();
    v.reserve(v.size() + furn.size());
    for (auto& f : furn) v.push_back(f.solid());
    return v;
}

bool World::canPlace(int kind, int gx, int gz, int rot, int ignore, const char** why) const {
    auto no = [&](const char* m) { if (why) *why = m; return false; };
    Furn n; n.kind = uint8_t(kind); n.gx = gx; n.gz = gz; n.rot = uint8_t(rot & 3);
    int w = n.cw(), d = n.cd();
    if (gx < 0 || gz < 0 || gx + w > area().w || gz + d > area().d) return no("Outside the shop floor");
    if (gx < 11 && gx + w > 5 && gz < 3) return no("Keep the doorway clear");
    for (auto& f : furn)
        if (f.id != ignore && gx < f.gx + f.cw() && gx + w > f.gx && gz < f.gz + f.cd() && gz + d > f.gz) return no("Something is already here");
    AABB b = n.solid();
    for (auto& o : boxes) if (o.at == BoxAt::Ground && b.overlaps(boxBounds(o))) return no("A box is in the way");
    for (auto& p : players) if (p.active && p.pos.x > b.lo.x - .2f && p.pos.x < b.hi.x + .2f && p.pos.z > b.lo.z - .2f && p.pos.z < b.hi.z + .2f) return no("Someone is standing here");
    return true;
}

void World::rebuildNav() {
    navDirty = false;
    nav.clear();
    float w = area().w * CELL, d = area().d * CELL;
    // Only the solid parts block, so aisles stay as wide as they look.
    nav.block({{-20, 0, -.12f}, {DOOR_X0, 1, .12f}}, .16f);
    nav.block({{DOOR_X1, 0, -.12f}, {40, 1, .12f}}, .16f);
    nav.block({{-20, 0, .12f}, {.05f, 1, 40}}, .12f);
    nav.block({{w - .05f, 0, .12f}, {40, 1, 40}}, .12f);
    nav.block({{-20, 0, d - .05f}, {40, 1, 40}}, .12f);
    nav.block({{SKIP_POS.x - .8f, 0, SKIP_POS.z - .5f}, {SKIP_POS.x + .8f, 1, SKIP_POS.z + .5f}}, .15f);
    for (auto& f : furn) nav.block(f.solid(), .16f);
}

// ---------------------------------------------------------------- money and progress

bool World::spend(int cents, int player) {
    if (cents > money) { toast("Not enough money", player, true); return false; }
    money -= cents;
    return true;
}
void World::gainXp(int n) {
    xp += n;
    while (xp >= xpNeed()) { xp -= xpNeed(); level++; emit(Ev::LevelUp, {}, level, "Shop level " + std::to_string(level)); }
}
void World::finishDay() {
    if (dayOver) return;
    dayOver = true; open = false;
    today.rent = dailyRent(); today.power = dailyPower(); today.wages = dailyWages();
    int interest = loan / 50;
    today.other += interest;
    money -= today.rent + today.power + today.wages + interest;
    today.closing = money;
    for (auto& c : customers) if (c.state != CS::Passing) leave(c, Bubble::None);
    emit(Ev::DayEnd, {});
}

void World::deliver(const Order& o) {
    vec3 at = o.pickup ? DEPOT_POS : vec3{7.6f, 0, -3.3f};
    for (auto& l : o.lines)
        for (int k = 0; k < l.qty; k++) {
            // Look for a clear spot so a new delivery never lands inside an old one.
            for (int t = 0; t < 400; t++) {
                int col = t % 6, row = t / 6 % 2, tier = t / 12;
                Box b; b.prod = l.prod; b.pos = at + vec3{col * .75f, tier * .5f + .02f, row * .65f};
                AABB bb = boxBounds(b);
                bool hit = false;
                for (auto& e : boxes) if (e.at == BoxAt::Ground && boxBounds(e).overlaps(bb)) { hit = true; break; }
                if (hit) continue;
                addBox(l.prod, b.pos);
                break;
            }
        }
    emit(Ev::Horn, at, 0);
    toast(o.pickup ? "Order ready at the depot" : "Delivery at the kerb");
}

// ---------------------------------------------------------------- boxes

void World::releaseBox(Box& b, vec3 pos, vec3 vel) { b.at = BoxAt::Ground; b.holder = 0; b.pos = pos; b.vel = vel; b.rest = false; }
void World::removeBox(int id) {
    std::erase_if(boxes, [&](const Box& b) { return b.id == id; });
    for (auto& b : boxes) b.rest = false;
}

void World::tickBoxes(float dt) {
    bool any = false;
    for (auto& b : boxes) any |= b.at == BoxAt::Ground && !b.rest;
    if (!any) return;
    auto walls = solids();
    for (auto& b : boxes) {
        if (b.at != BoxAt::Ground || b.rest) continue;
        b.vel.y -= 14 * dt;
        auto hits = [&](AABB& out) {
            AABB me = boxBounds(b);
            for (auto& w : walls) if (me.overlaps(w)) { out = w; return true; }
            for (auto& o : boxes) if (&o != &b && o.at == BoxAt::Ground) { AABB x = boxBounds(o); if (me.overlaps(x)) { out = x; return true; } }
            return false;
        };
        AABB h;
        bool stuck = hits(h);  // released inside something: let it rise out rather than jitter
        if (stuck) { b.pos.y = h.hi.y + .002f; b.vel = {}; }
        float* P = &b.pos.x; float* V = &b.vel.x;
        for (int ax : {0, 2, 1}) {
            float old = P[ax];
            P[ax] += V[ax] * dt;
            if (hits(h)) { P[ax] = old; if (ax == 1 && V[1] < 0) { b.pos.y = h.hi.y + .002f; b.vel.x *= .6f; b.vel.z *= .6f; } V[ax] *= ax == 1 ? 0 : -.2f; }
        }
        bool ground = b.pos.y <= 0;
        if (ground) { b.pos.y = 0; b.vel.y = 0; b.vel.x *= .7f; b.vel.z *= .7f; }
        if (std::fabs(b.vel.x) + std::fabs(b.vel.z) < .03f && std::fabs(b.vel.y) < .01f) { b.vel = {}; b.rest = true; }
    }
}

// ---------------------------------------------------------------- walking

bool World::follow(Agent& a, float speed, float dt) {
    a.moving = false;
    if (a.next >= a.path.size()) return true;
    vec2 t = a.path[a.next];
    vec3 d{t.x - a.pos.x, 0, t.y - a.pos.z};
    float l = length(d), step = speed * dt;
    a.moving = true; a.phase += step * 1.0f;
    if (l > 1e-3f) a.yaw = turnToward(a.yaw, std::atan2(d.x, d.z), 9 * dt);
    if (l <= step) { a.pos.x = t.x; a.pos.z = t.y; return ++a.next >= a.path.size(); }
    a.pos += d * (step / l);
    return false;
}

// People keep a little distance, and never get pushed into walls or shelves.
void World::separate(float dt) {
    std::vector<Agent*> v;
    for (auto& c : customers) if (c.state != CS::Checkout && c.state != CS::Picking) v.push_back(&c);
    for (auto& s : staff) if (s.job != Job::ManTill) v.push_back(&s);
    for (size_t i = 0; i < v.size(); i++)
        for (size_t j = i + 1; j < v.size(); j++) {
            vec3 d = v[i]->pos - v[j]->pos; float l = std::hypot(d.x, d.z);
            if (l > .5f || l < 1e-4f) continue;
            vec3 side{d.z / l, 0, -d.x / l};
            vec3 push = (d * (1 / l) + side * .35f) * ((.5f - l) * 2.2f * dt);
            for (int k = 0; k < 2; k++) {
                Agent& a = *v[k ? j : i]; vec3 p = a.pos + push * (k ? -1.f : 1.f);
                if (a.pos.x > NavGrid::X0 && a.pos.x < 20 && !nav.free(p.x, p.z)) continue;
                a.pos = p;
            }
        }
}

// ---------------------------------------------------------------- shoppers

void World::tickSpawns(float dt) {
    if ((passTimer -= dt) < 0 && customers.size() < 46) {
        passTimer = rng.range(5, 11) * (minute > 20 * 60 ? 2.f : 1.f);
        Customer c;
        bool left = rng.chance(.5f);
        c.id = nextId++; c.seed = rng.next(); c.lane = rng.range(-3.7f, -1.7f);
        c.pos = {left ? -34.f : 46.f, 0, c.lane}; c.exitX = left ? 46.f : -34.f; c.yaw = left ? PI / 2 : -PI / 2;
        customers.push_back(c);
    }
    if (!open || dayOver || minute >= DAY_END || (spawnTimer -= dt) > 0) return;
    int variety = 0;
    for (size_t i = 0; i < PRODUCTS.size(); i++) variety += stockOnShelves(int(i)) > 0;
    if (!variety) { spawnTimer = 3; return; }
    float h = minute / 60;
    float rush = .75f + .5f * std::exp(-(h - 12.5f) * (h - 12.5f) / 3) + .7f * std::exp(-(h - 17.5f) * (h - 17.5f) / 4);
    float rate = (.056f + .0024f * variety + .0011f * std::min(charm(), 30)) * (.5f + reputation / 100) * rush * (1 + .05f * std::min(level - 1, 20));
    if (!lights && (h > 18 || h < 9)) rate *= .35f;
    spawnTimer = std::min(60.f, -std::log(1 - rng.f() * .98f) / rate);
    if (customers.size() >= 42) return;
    Customer c;
    bool left = rng.chance(.5f);
    c.id = nextId++; c.seed = rng.next(); c.state = CS::Arriving; c.lane = rng.range(-3.2f, -1.7f);
    c.pos = {left ? -26.f : 34.f, 0, c.lane}; c.exitX = rng.chance(.5f) ? 46.f : -34.f;
    c.path = {{rng.range(DOOR_X0 + .5f, DOOR_X1 - .5f), c.lane}}; c.next = 0;
    c.patience = rng.range(55, 95) + 1.2f * std::min(charm(), 30);
    std::vector<int> can, stocked;
    for (size_t i = 0; i < PRODUCTS.size(); i++) if (hasLicence(PRODUCTS[i].licence)) { can.push_back(int(i)); if (stockOnShelves(int(i))) stocked.push_back(int(i)); }
    int kinds = 1 + rng.i(2 + std::min(4, int(stocked.size()) / 3 + 1));
    for (int k = 0; k < kinds; k++) {
        // Mostly they want what you sell; now and then something you have run out of.
        auto& pool = rng.chance(.9f) && !stocked.empty() ? stocked : can;
        int p = pool[size_t(rng.i(int(pool.size())))];
        bool dup = false;
        for (auto& w : c.wants) dup |= w.prod == p;
        if (!dup) c.wants.push_back({uint8_t(p), int8_t(1 + rng.i(PRODUCTS[size_t(p)].fix == Fix::Produce ? 5 : 4))});
    }
    customers.push_back(c);
}

void World::leave(Customer& c, Bubble b) {
    if (b != Bubble::None) say(c, b);
    // Goods left in the basket go back to a shelf that already holds them.
    if (!c.bag) {
        for (auto& it : c.basket)
            for (auto& f : furn) for (size_t i = 0; i < f.slots.size() && it.qty > 0; i++) {
                Slot& s = f.slots[i];
                if (s.prod != it.prod) continue;
                int n = std::min<int>(it.qty, slotCapacity(f.def().slots[i], PRODUCTS[it.prod]) - s.count);
                if (n > 0) { s.count = int16_t(s.count + n); it.qty = int8_t(it.qty - n); }
            }
        c.basket.clear();
    }
    if (Furn* f = findFurn(c.till); f && f->till.cust == c.id) { int8_t p = f->till.player; f->till = {}; f->till.player = p; }
    c.till = 0; c.state = CS::Leaving; c.timer = 0;
    if (!go(c, {rng.range(DOOR_X0 + .5f, DOOR_X1 - .5f), 0, c.lane})) c.path = {{4, -1.f}, {4, c.lane}};
}

vec3 World::queuePoint(const Furn& f, int i) const {
    bool self = f.kind == F_SELF;
    vec3 p = f.toWorld(self ? SELF_CUSTOMER : TILL_CUSTOMER);
    float base = f.yaw() + (self ? 0 : -PI / 2);  // checkouts queue along the belt, self-checkouts queue straight out
    for (int k = 0; k < i; k++) {
        bool ok = false;
        for (float turn : {0.f, PI / 2, -PI / 2, PI / 4, -PI / 4}) {
            vec3 q = p + forward(base + turn) * .72f;
            if (nav.free(q.x, q.z)) { p = q; base += turn; ok = true; break; }
        }
        if (!ok) break;
    }
    return p;
}

bool World::chooseTill(Customer& c) {
    int best = 0; float bs = 1e9f;
    int items = 0; for (auto& w : c.basket) items += w.qty;
    for (auto& f : furn) {
        if (f.kind != F_TILL && f.kind != F_SELF) continue;
        float s = queueLength(f.id) * (f.kind == F_SELF ? 1.4f : 1.f) + (tillStaffed(f) ? 0 : 6) + distXZ(f.center(), c.pos) * .08f;
        if (f.kind == F_SELF && items > 8) s += 3;
        if (s < bs) { bs = s; best = f.id; }
    }
    if (!best) return false;
    c.till = best; c.queuePos = queueLength(best) - (c.state == CS::Queue || c.state == CS::ToQueue);
    c.state = CS::ToQueue;
    return go(c, queuePoint(*findFurn(best), c.queuePos));
}

void World::tickCustomer(Customer& c, float dt) {
    if (c.bubbleT > 0 && (c.bubbleT -= dt) <= 0) c.bubble = Bubble::None;
    Rng vr(c.seed);
    float walk = vr.range(1.15f, 1.55f);
    auto lose = [&](Bubble b, float rep) { reputation = clampv(reputation - rep, 0.f, 100.f); today.lost++; leave(c, b); };
    switch (c.state) {
        case CS::Passing: {
            float dir = c.exitX > c.pos.x ? 1.f : -1.f;
            c.pos.x += dir * walk * dt; c.phase += walk * dt; c.moving = true; c.yaw = turnToward(c.yaw, dir * PI / 2, 6 * dt);
            break;
        }
        case CS::Arriving:
            if (follow(c, walk, dt)) {
                if (!open && !dayOver && minute < DAY_END) { c.state = CS::Passing; break; }
                if (c.pos.z < -1) {  // on the pavement: head in
                    if (!go(c, {rng.range(3.4f, 4.6f), 0, 1.3f})) { c.state = CS::Passing; break; }
                } else {
                    emit(Ev::Bell, c.pos);
                    if (!lights && minute > 18 * 60) { lose(Bubble::Dark, 1.f); break; }
                    if (litter.size() > 6) { say(c, Bubble::Dirty); reputation = std::max(0.f, reputation - .4f); }
                    c.state = CS::Browsing;
                }
            }
            break;
        case CS::Browsing: {
            if (c.wants.empty()) {
                if (c.basket.empty()) { lose(c.bubble == Bubble::None ? Bubble::Missing : c.bubble, .5f); break; }
                if (!chooseTill(c)) { lose(Bubble::Waiting, 2); break; }
                break;
            }
            Want w = c.wants.back();
            // Nearest slot that has the product; furniture that nobody can reach is tried last by failing its path.
            std::vector<std::pair<float, std::pair<int, int>>> found;
            for (auto& f : furn) for (size_t i = 0; i < f.slots.size(); i++)
                if (f.slots[i].prod == w.prod && f.slots[i].count > 0) found.push_back({distXZ(f.center(), c.pos) + rng.range(0, 1.5f), {f.id, int(i)}});
            std::sort(found.begin(), found.end());
            c.state = CS::Walking; c.found = false;
            for (auto& [d, at] : found) {
                Furn* f = findFurn(at.first);
                if (go(c, accessPoint(*f, f->def().slots[size_t(at.second)].pos))) { c.furn = at.first; c.slot = at.second; c.found = true; break; }
            }
            if (!c.found) { c.wants.pop_back(); c.state = CS::Browsing; say(c, Bubble::Missing); reputation = std::max(0.f, reputation - .25f); }
            break;
        }
        case CS::Walking:
            if (follow(c, walk, dt)) { c.state = CS::Picking; c.timer = rng.range(.9f, 1.8f); }
            break;
        case CS::Picking: {
            Furn* f = findFurn(c.furn);
            if (!f) { c.state = CS::Browsing; break; }
            c.yaw = turnToward(c.yaw, f->yaw() + PI, 7 * dt);
            if ((c.timer -= dt) > 0) break;
            Want w = c.wants.back(); c.wants.pop_back();
            Slot& s = f->slots[size_t(c.slot)];
            c.state = CS::Browsing;
            if (s.prod != w.prod || s.count <= 0) { c.wants.push_back(w); if (!stockOnShelves(w.prod)) { c.wants.pop_back(); say(c, Bubble::Missing); } break; }
            float r = float(price[w.prod]) / PRODUCTS[w.prod].market;
            float buy = r <= 1.02f ? 1.f : clampv(1 - (r - 1.02f) * 2.3f, 0.f, 1.f);
            if (!rng.chance(buy)) { say(c, Bubble::Pricey); reputation = std::max(0.f, reputation - .3f); break; }
            int n = std::min<int>(s.count, w.qty + (r < .9f && rng.chance(.5f)));
            s.count = int16_t(s.count - n);
            c.basket.push_back({w.prod, int8_t(n)});
            emit(Ev::TakeItem, c.pos, w.prod);
            if (rng.chance(.035f) && litter.size() < 20) litter.push_back({nextId++, c.pos + vec3{rng.range(-.2f, .2f), 0, rng.range(-.2f, .2f)}, uint8_t(rng.i(3))});
            break;
        }
        case CS::ToQueue:
        case CS::Queue: {
            Furn* f = findFurn(c.till);
            if (!f) { if (!chooseTill(c)) lose(Bubble::Waiting, 2); break; }
            // Everyone behind shuffles up when the person ahead moves on.
            int ahead = 0;
            for (auto& o : customers) ahead += &o != &c && o.till == c.till && (o.state == CS::Checkout || ((o.state == CS::Queue || o.state == CS::ToQueue) && o.queuePos < c.queuePos));
            if (ahead < c.queuePos) { c.queuePos = ahead; c.state = CS::ToQueue; go(c, queuePoint(*f, ahead)); }
            bool there = follow(c, walk, dt);
            if (there) {
                c.state = CS::Queue;
                vec3 look = c.queuePos ? queuePoint(*f, c.queuePos - 1) : f->center();
                c.yaw = turnToward(c.yaw, std::atan2(look.x - c.pos.x, look.z - c.pos.z), 6 * dt);
                if (c.queuePos == 0 && f->till.phase == TillPhase::Idle && !f->till.cust) {
                    c.state = CS::Checkout;
                    int8_t p = f->till.player; f->till = {}; f->till.player = p;
                    f->till.cust = c.id; f->till.phase = TillPhase::Placing; f->till.card = f->kind == F_SELF || rng.chance(.5f);
                    break;
                }
            }
            bool host = false;
            for (auto& s : staff) host |= s.role == R_HOST && s.active;
            c.patience -= dt * (host ? .6f : 1.f) * (tillStaffed(*f) ? .7f : 1.3f);
            if (c.patience < 18 && c.bubble == Bubble::None && !tillStaffed(*f)) say(c, Bubble::Waiting);
            if (c.patience <= 0) lose(Bubble::Angry, 2.5f);
            break;
        }
        case CS::Checkout: {
            Furn* f = findFurn(c.till);
            if (!f || f->till.cust != c.id) { c.state = CS::Browsing; break; }
            c.moving = false;
            c.yaw = turnToward(c.yaw, f->yaw() + PI, 6 * dt);
            if (!tillStaffed(*f) && (c.patience -= dt) < 0) lose(Bubble::Angry, 2.5f);
            if (f->till.stuck && (c.patience -= dt) < 0) lose(Bubble::Angry, 1.5f);
            break;
        }
        case CS::Leaving:
            if (follow(c, walk, dt)) c.state = CS::Passing;
            break;
    }
}

void World::completeSale(Furn& f) {
    Till& t = f.till;
    Customer* c = findCustomer(t.cust);
    money += t.total; today.revenue += t.total; today.served++; today.items += int(t.items.size());
    gainXp(int(t.items.size()) + 2);
    emit(t.card ? Ev::CardOk : Ev::Coins, f.center(), t.total);
    emit(Ev::Paid, f.toWorld({0, 1.3f, .3f}), t.total);
    reputation = std::min(100.f, reputation + .35f);
    int8_t p = t.player;
    if (c) {
        c->bag = true;
        c->basket.clear();
        c->till = 0;
        t.cust = 0;
        leave(*c, rng.chance(.18f) ? Bubble::Happy : Bubble::None);
    }
    f.till = {}; f.till.player = p;
}

void World::tickTill(Furn& f, float dt) {
    Till& t = f.till;
    if (t.phase == TillPhase::Idle) return;
    Customer* c = findCustomer(t.cust);
    if (!c) { int8_t p = t.player; t = {}; t.player = p; return; }
    bool self = f.kind == F_SELF;
    float pace = 0;  // work rate when nobody has to click
    if (self) pace = .75f;
    Staff* clerk = nullptr;
    if (!self) for (auto& s : staff) if (s.role == R_CASHIER && s.furn == f.id && s.job == Job::ManTill && s.busy) clerk = &s;
    if (clerk && t.player < 0) pace = clerk->speed();
    switch (t.phase) {
        case TillPhase::Placing:
            if ((t.timer -= dt) > 0) break;
            t.timer = .22f;
            {
                // Lay one unit at a time on the belt.
                size_t laid = t.items.size(), seen = 0; bool put = false;
                for (auto& w : c->basket) for (int k = 0; k < w.qty; k++) if (seen++ == laid && !put) { t.items.push_back({w.prod, false}); put = true; }
                if (put) emit(Ev::Shelf, f.toWorld({-.7f, 1, .35f}));
                else { t.phase = TillPhase::Scanning; t.timer = .6f; }
            }
            break;
        case TillPhase::Scanning: {
            size_t i = 0;
            while (i < t.items.size() && t.items[i].scanned) i++;
            if (i == t.items.size()) { t.phase = TillPhase::Pay; t.timer = self ? 2.5f : 1.8f;
                if (!t.card) {
                    static const int notes[] = {100, 500, 1000, 2000, 5000, 10000};
                    t.given = t.total;
                    if (rng.chance(.85f)) {
                        int n = notes[rng.i(6)];
                        while (t.total > n * 4 && n < 10000) n = n == 100 ? 500 : n == 500 ? 1000 : n == 1000 ? 2000 : n == 2000 ? 5000 : 10000;
                        t.given = (t.total + n - 1) / n * n;
                    }
                }
                break; }
            if (t.stuck || pace <= 0) break;
            if ((t.timer -= dt * pace) > 0) break;
            t.timer = 1.05f;
            if (self && rng.chance(.03f)) { t.stuck = true; emit(Ev::Error, f.center(), f.id, "A self-checkout needs a hand"); break; }
            t.items[i].scanned = true; t.total += price[t.items[i].prod];
            emit(Ev::Beep, f.center());
            break;
        }
        case TillPhase::Pay:
            if (pace > 0 && (t.timer -= dt * pace) <= 0) {
                if (clerk && ++clerk->xp >= clerk->need()) { clerk->xp = 0; clerk->level++; toast(clerk->name + " reached level " + std::to_string(clerk->level)); }
                completeSale(f);
            }
            break;
        default: break;
    }
}

// ---------------------------------------------------------------- staff

bool World::targeted(int boxId, int except) const {
    for (auto& s : staff) if (s.id != except && (s.box == boxId || (s.job == Job::FetchBox && s.target == boxId))) return true;
    return false;
}
bool World::slotTargeted(int f, int slot, int except) const {
    for (auto& s : staff) if (s.id != except && s.furn == f && s.slot == slot && (s.job == Job::StockSlot || s.job == Job::RackBox || (s.job == Job::FetchBox && s.role == R_STOCKER))) return true;
    return false;
}

bool World::startFetch(Staff& s, int boxId) {
    Box* b = findBox(boxId);
    if (!b) return false;
    vec3 at = b->pos;
    if (b->at == BoxAt::Rack) { Furn* r = findFurn(b->holder); if (!r) return false; at = accessPoint(*r, r->def().boxSlots[b->slot]); }
    if (!go(s, at)) return false;
    s.job = Job::FetchBox; s.target = boxId;
    return true;
}

bool World::startRack(Staff& s) {
    for (auto& f : furn) for (size_t i = 0; i < f.def().boxSlots.size(); i++)
        if (!rackBox(f.id, int(i)) && !slotTargeted(f.id, int(i), s.id) && go(s, accessPoint(f, f.def().boxSlots[i]))) {
            s.job = Job::RackBox; s.furn = f.id; s.slot = int(i); return true;
        }
    return false;
}

void World::disposeOrStore(Staff& s) {
    Box* b = findBox(s.box);
    if (!b) { s.box = 0; s.job = Job::Idle; return; }
    if (b->count > 0) { if (startRack(s)) return; }
    else {
        for (auto& f : furn) if (f.kind == F_BIN && go(s, accessPoint(f, {}))) { s.job = Job::BinBox; return; }
        if (go(s, SKIP_POS + vec3{0, 0, -.9f})) { s.job = Job::BinBox; return; }
    }
    releaseBox(*b, s.pos + forward(s.yaw) * .4f, {}); s.box = 0; s.job = Job::Idle; s.timer = 2;
}

void World::tickStaff(Staff& s, float dt) {
    float walk = 1.45f * (.9f + .1f * s.level);
    auto learn = [&](int n) { s.xp += n; if (s.xp >= s.need()) { s.xp = 0; s.level++; toast(s.name + " reached level " + std::to_string(s.level)); } };
    auto idle = [&](float t) { s.job = Job::Idle; s.timer = t; s.busy = false; s.target = 0; };
    switch (s.job) {
        case Job::Idle:
            s.moving = false;
            if ((s.timer -= dt) > 0) return;
            s.timer = .8f;
            if (!s.active) return;
            if (s.role == R_CASHIER) {
                for (auto& f : furn) {
                    if (f.kind != F_TILL || f.till.player >= 0) continue;
                    bool taken = false;
                    for (auto& o : staff) taken |= o.id != s.id && o.role == R_CASHIER && o.furn == f.id && o.job == Job::ManTill;
                    if (!taken && go(s, f.toWorld(TILL_CASHIER))) { s.job = Job::ManTill; s.furn = f.id; s.busy = false; return; }
                }
            } else if (s.role == R_STOCKER) {
                float worst = .7f; int bf = 0, bs = 0, bb = 0;
                for (auto& f : furn) for (size_t i = 0; i < f.slots.size(); i++) {
                    Slot& sl = f.slots[i];
                    if (sl.prod == NONE || slotTargeted(f.id, int(i), s.id)) continue;
                    float fill = float(sl.count) / slotCapacity(f.def().slots[i], PRODUCTS[sl.prod]);
                    if (fill >= worst) continue;
                    for (auto& b : boxes) if (b.prod == sl.prod && b.count > 0 && (b.at == BoxAt::Rack || (b.at == BoxAt::Ground && b.rest && b.pos.x < 20 && b.pos.x > -7)) && !targeted(b.id, s.id)) {
                        worst = fill; bf = f.id; bs = int(i); bb = b.id; break;
                    }
                }
                if (bb && startFetch(s, bb)) { s.furn = bf; s.slot = bs; return; }
            } else if (s.role == R_PORTER) {
                bool room = false;
                for (auto& f : furn) for (size_t i = 0; i < f.def().boxSlots.size(); i++) room |= !rackBox(f.id, int(i)) && !slotTargeted(f.id, int(i), s.id);
                for (auto& b : boxes) {
                    if (b.at != BoxAt::Ground || !b.rest || b.pos.x > 20 || b.pos.x < -7 || (b.count > 0 && !room) || targeted(b.id, s.id)) continue;
                    // Take from the top of a stack so nothing is pulled out from under another box.
                    bool under = false;
                    for (auto& o : boxes) under |= o.at == BoxAt::Ground && o.id != b.id && o.pos.y > b.pos.y + .05f && distXZ(o.pos, b.pos) < .35f;
                    if (!under && startFetch(s, b.id)) return;
                }
            } else {
                for (auto& f : furn) if (f.kind == F_SELF && f.till.stuck && go(s, accessPoint(f, {.5f, 0, 0}))) { s.job = Job::FixSelf; s.furn = f.id; return; }
                for (auto& l : litter) if (go(s, l.pos)) { s.job = Job::Sweep; s.target = l.id; return; }
            }
            if (rng.chance(.25f)) {
                vec3 p{rng.range(.6f, area().w * CELL - .6f), 0, rng.range(1.5f, area().d * CELL - .6f)};
                if (nav.free(p.x, p.z) && go(s, p)) s.job = Job::Wander;
            }
            return;
        case Job::Wander: if (follow(s, walk * .7f, dt)) idle(1.5f); return;
        case Job::ManTill: {
            Furn* f = findFurn(s.furn);
            if (!f || !s.active) { idle(.2f); s.furn = 0; return; }
            if (follow(s, walk, dt)) { s.busy = true; s.yaw = turnToward(s.yaw, f->yaw(), 6 * dt); }
            return;
        }
        case Job::FetchBox: {
            Box* b = findBox(s.target);
            if (!b || (b->at != BoxAt::Ground && b->at != BoxAt::Rack)) { idle(.5f); return; }
            if (!follow(s, walk, dt)) return;
            if (distXZ(s.pos, b->pos) > 1.6f && b->at == BoxAt::Ground) { idle(1); return; }
            b->at = BoxAt::Staff; b->holder = s.id; b->open = s.role == R_STOCKER; b->rest = false; s.box = b->id; s.target = 0;
            for (auto& o : boxes) o.rest = false;
            emit(Ev::PickUp, s.pos);
            if (s.role == R_STOCKER) {
                Furn* f = findFurn(s.furn);
                if (f && size_t(s.slot) < f->slots.size() && go(s, accessPoint(*f, f->def().slots[size_t(s.slot)].pos))) { s.job = Job::StockSlot; s.timer = .4f; return; }
            }
            disposeOrStore(s);
            return;
        }
        case Job::StockSlot: {
            Furn* f = findFurn(s.furn); Box* b = findBox(s.box);
            if (!f || !b) { s.box = 0; idle(.5f); return; }
            if (!follow(s, walk, dt)) { s.busy = false; return; }
            s.busy = true; s.yaw = turnToward(s.yaw, f->yaw() + PI, 7 * dt);
            if ((s.timer -= dt * s.speed()) > 0) return;
            s.timer = .3f;
            Slot& sl = f->slots[size_t(s.slot)];
            if (sl.prod == b->prod && b->count > 0 && sl.count < slotCapacity(f->def().slots[size_t(s.slot)], PRODUCTS[sl.prod])) {
                sl.count++; b->count--; emit(Ev::Place, s.pos, sl.prod); learn(1); return;
            }
            s.busy = false;
            if (b->count > 0)
                for (auto& g : furn) for (size_t i = 0; i < g.slots.size(); i++)
                    if (g.slots[i].prod == b->prod && g.slots[i].count < slotCapacity(g.def().slots[i], PRODUCTS[b->prod]) && !slotTargeted(g.id, int(i), s.id) &&
                        go(s, accessPoint(g, g.def().slots[i].pos))) { s.furn = g.id; s.slot = int(i); return; }
            disposeOrStore(s);
            return;
        }
        case Job::RackBox: {
            Furn* f = findFurn(s.furn); Box* b = findBox(s.box);
            if (!f || !b) { s.box = 0; idle(.5f); return; }
            if (!follow(s, walk, dt)) return;
            if (rackBox(f->id, s.slot)) { disposeOrStore(s); return; }
            b->at = BoxAt::Rack; b->holder = f->id; b->slot = uint8_t(s.slot); b->open = false; s.box = 0;
            emit(Ev::Drop, s.pos); learn(3); idle(.4f);
            return;
        }
        case Job::BinBox:
            if (!follow(s, walk, dt)) return;
            removeBox(s.box); s.box = 0; emit(Ev::Trash, s.pos); idle(.3f);
            return;
        case Job::Sweep:
            if (!follow(s, walk, dt)) return;
            s.busy = true; s.timer += dt;
            if (s.timer > 2.2f / s.speed()) { std::erase_if(litter, [&](const Litter& l) { return l.id == s.target; }); emit(Ev::Sweep, s.pos); learn(6); idle(.5f); }
            return;
        case Job::FixSelf: {
            if (!follow(s, walk, dt)) return;
            if (Furn* f = findFurn(s.furn); f && f->till.stuck) { f->till.stuck = false; emit(Ev::Unstick, s.pos); learn(6); }
            idle(.5f);
            return;
        }
    }
}

// ---------------------------------------------------------------- tick

void World::tick(float dt) {
    if (navDirty) rebuildNav();
    if (bigPending && truckEmpty()) upgradeTruck();
    if (!dayOver) {
        float before = minute;
        minute = std::min(minute + dt * MINUTES_PER_SECOND, DAY_END + 90);
        if (before < DAY_END && minute >= DAY_END) { if (open) emit(Ev::Sign, SIGN_POS); open = false; toast("Closing time. Finish up, then end the day at the door sign."); }
    }
    for (size_t i = 0; i < orders.size();) {
        if ((orders[i].eta -= dt) <= 0) { Order o = orders[i]; orders.erase(orders.begin() + long(i)); deliver(o); }
        else i++;
    }
    tickBoxes(dt);
    tickSpawns(dt);
    for (auto& c : customers) tickCustomer(c, dt);
    std::erase_if(customers, [](const Customer& c) { return c.state == CS::Passing && std::fabs(c.pos.x - c.exitX) < .5f; });
    for (auto& f : furn) if (f.kind == F_TILL || f.kind == F_SELF) tickTill(f, dt);
    for (auto& s : staff) tickStaff(s, dt);
    separate(dt);
    if (navDirty) rebuildNav();
}

// ---------------------------------------------------------------- commands

void World::apply(int pi, const Cmd& c) {
    if (pi < 0 || pi >= MAX_PLAYERS) return;
    Player& p = players[size_t(pi)];
    Box* held = findBox(p.box);
    auto slotOf = [&](Furn*& f) -> Slot* { f = findFurn(c.a); return f && c.b >= 0 && size_t(c.b) < f->slots.size() ? &f->slots[size_t(c.b)] : nullptr; };
    // Co-op guests send their own positions, so every reach-limited action is checked against it here.
    auto near = [&](vec3 q, float r) { return distXZ(p.pos, q) < r; };
    switch (c.type) {
        case C::Move:
            if (!std::isfinite(c.x + c.y + c.z + c.yaw + c.pitch)) return;
            p.phase += std::min(1.f, distXZ(p.pos, {c.x, c.y, c.z}));
            p.pos = {clampv(c.x, -TOWN_X, TOWN_X), clampv(c.y, 0.f, 3.f), clampv(c.z, QUAY_Z, SHOP_D)}; p.yaw = c.yaw; p.pitch = c.pitch;
            break;
        case C::TakeBox: {
            Box* b = findBox(c.a);
            if (!b || held || p.till || seatOf(pi) >= 0 || b->at == BoxAt::Player || b->at == BoxAt::Staff || targeted(b->id, 0)) return;
            vec3 at = b->pos;
            if (b->at == BoxAt::Rack) { if (auto* f = findFurn(b->holder)) at = f->center(); }
            if (b->at == BoxAt::Truck) at = truckToWorld(truckSlot(b->slot));
            if (!near(at, 4.5f)) return;
            b->at = BoxAt::Player; b->holder = pi + 1; p.box = b->id;
            for (auto& o : boxes) o.rest = false;
            emit(Ev::PickUp, p.pos);
            break;
        }
        case C::DropBox: {
            if (!held) return;
            vec3 at{c.x, c.y, c.z};
            if (!std::isfinite(c.x + c.y + c.z + c.yaw + c.pitch) || !near(at, 3)) return;
            held->yaw = c.yaw; releaseBox(*held, at, forward(c.yaw) * clampv(c.pitch, 0.f, 6.f) + vec3{0, clampv(c.pitch, 0.f, 6.f) * .3f, 0});
            p.box = 0; emit(Ev::Drop, at);
            break;
        }
        case C::OpenBox: if (held) { held->open = !held->open; emit(Ev::OpenBox, p.pos); } break;
        case C::RackBox: {
            Furn* f = findFurn(c.a);
            if (!held || !f || c.b < 0 || size_t(c.b) >= f->def().boxSlots.size() || rackBox(f->id, c.b) || !near(f->center(), 4.5f)) return;
            held->at = BoxAt::Rack; held->holder = f->id; held->slot = uint8_t(c.b); held->open = false; p.box = 0; emit(Ev::Drop, f->center());
            break;
        }
        case C::LoadTruck: {
            if (!held || !near(truck.pos, 4.5f)) return;
            bool used[24] = {};
            for (auto& b : boxes) if (b.at == BoxAt::Truck && b.slot < truckCap()) used[b.slot] = true;
            for (int i = 0; i < truckCap(); i++) if (!used[i]) { held->at = BoxAt::Truck; held->slot = uint8_t(i); held->holder = 0; held->open = false; p.box = 0; emit(Ev::Drop, truck.pos); return; }
            toast("The truck bed is full", pi, true);
            break;
        }
        case C::StockOne: {
            Furn* f; Slot* s = slotOf(f);
            if (!s || !held || held->count <= 0 || !near(f->center(), 4.5f)) return;
            const Product& pr = PRODUCTS[held->prod];
            if (pr.fix != f->def().fix) { toast(pr.fix == Fix::Fridge ? "That needs a Tall Fridge" : pr.fix == Fix::Produce ? "That needs a Produce Stand" : pr.fix == Fix::Freezer ? "That needs a Chest Freezer" : "That belongs on a Pine Shelf", pi, true); return; }
            if (s->prod != NONE && s->prod != held->prod) { if (s->count) { toast("That space holds something else", pi, true); return; } s->prod = NONE; }
            if (s->prod == held->prod && s->count >= slotCapacity(f->def().slots[size_t(c.b)], pr)) { toast("That space is full", pi, true); return; }
            held->open = true; s->prod = held->prod; s->count++; held->count--;
            emit(Ev::Place, f->center(), held->prod);
            break;
        }
        case C::UnstockOne: {
            Furn* f; Slot* s = slotOf(f);
            if (!s || !held || s->count <= 0 || !near(f->center(), 4.5f)) return;
            if (held->count == 0) held->prod = s->prod;
            if (held->prod != s->prod || held->count >= PRODUCTS[s->prod].perBox()) { toast("It won't fit in this box", pi, true); return; }
            s->count--; held->count++; held->open = true; emit(Ev::TakeItem, f->center(), s->prod);
            break;
        }
        case C::ClearLabel: { Furn* f; if (Slot* s = slotOf(f); s && s->count == 0) s->prod = NONE; break; }
        case C::TrashBox: {
            if (!held) return;
            if (held->count > 0) { toast("Still has stock in it", pi, true); return; }
            removeBox(held->id); p.box = 0; emit(Ev::Trash, p.pos);
            break;
        }
        case C::PlaceNew:
        case C::MoveFurn: {
            const char* why = "";
            bool fresh = c.type == C::PlaceNew;
            Furn* f = fresh ? nullptr : findFurn(c.a);
            int kind = fresh ? c.a : f ? f->kind : -1;
            if (kind < 0 || kind >= F_COUNT) return;
            if (f && f->till.cust) { toast("A shopper is using it", pi, true); return; }
            if (!canPlace(kind, c.b, c.c, c.d, f ? f->id : 0, &why)) { toast(why, pi, true); return; }
            if (fresh) {
                auto& d = FURN[size_t(kind)];
                if (kind == F_DESK || level < d.level || !spend(d.price, pi)) return;
                today.other += d.price; addFurn(kind, c.b, c.c, c.d & 3); f = &furn.back();
            } else { f->gx = c.b; f->gz = c.c; f->rot = uint8_t(c.d & 3); changed(); }
            emit(Ev::Build, f->center());
            break;
        }
        case C::SellFurn: {
            Furn* f = findFurn(c.a);
            if (!f || f->kind == F_DESK) return;
            bool full = f->till.cust || f->till.player >= 0;
            for (auto& s : f->slots) full |= s.count > 0;
            for (size_t i = 0; i < f->def().boxSlots.size(); i++) full |= rackBox(f->id, int(i)) != nullptr;
            if (full) { toast("Empty it first", pi, true); return; }
            money += f->def().price / 2; today.other -= f->def().price / 2;
            emit(Ev::Coins, f->center());
            furn.erase(furn.begin() + (f - furn.data())); changed();
            break;
        }
        case C::SetPrice: if (c.a >= 0 && size_t(c.a) < price.size()) price[size_t(c.a)] = clampv(c.b, 1, 99999); break;
        case C::Order: {
            Order o; o.pickup = c.a; int n = 0;
            for (auto& l : c.list) if (l.prod < PRODUCTS.size() && l.qty > 0 && hasLicence(PRODUCTS[l.prod].licence)) { o.lines.push_back(l); n += l.qty; }
            if (!n) return;
            if (n > 40) { toast("At most 40 boxes per order", pi, true); return; }
            int cost = orderCost(o.lines, o.pickup);
            if (!spend(cost, pi)) return;
            today.stock += cost; o.eta = o.pickup ? 6.f : 18.f + n * .8f;
            orders.push_back(o); emit(Ev::Coins, {}, 0, {}, pi);
            break;
        }
        case C::BuyLicence:
            if (c.a <= 0 || size_t(c.a) >= LICENCES.size() || hasLicence(c.a)) return;
            if (level < LICENCES[size_t(c.a)].level) { toast("Reach a higher shop level first", pi, true); return; }
            if (!spend(LICENCES[size_t(c.a)].price, pi)) return;
            today.other += LICENCES[size_t(c.a)].price; licences |= 1u << c.a; toast(std::string(LICENCES[size_t(c.a)].name) + " licence bought"); emit(Ev::Coins, {});
            break;
        case C::Expand: {
            if (size_t(expansion) + 1 >= EXPANSIONS.size()) return;
            auto& e = EXPANSIONS[size_t(expansion) + 1];
            if (level < e.level) { toast("Reach a higher shop level first", pi, true); return; }
            if (!spend(e.price, pi)) return;
            today.other += e.price; expansion++; changed(); emit(Ev::Build, {4, 0, 3}); toast("The wall is down. Enjoy the space!");
            break;
        }
        case C::Paint: if (c.a >= 0 && size_t(c.a) < WALLS.size() && c.a != wall && spend(WALLS[size_t(c.a)].price, pi)) { today.other += WALLS[size_t(c.a)].price; wall = uint8_t(c.a); layoutRev++; emit(Ev::Build, {}); } break;
        case C::Floor: if (c.a >= 0 && size_t(c.a) < FLOORS.size() && c.a != floor && spend(FLOORS[size_t(c.a)].price, pi)) { today.other += FLOORS[size_t(c.a)].price; floor = uint8_t(c.a); layoutRev++; emit(Ev::Build, {}); } break;
        case C::Hire: {
            if (c.a < 0 || c.a >= R_COUNT) return;
            auto& r = ROLES[size_t(c.a)];
            if (level < r.level) { toast("Reach a higher shop level first", pi, true); return; }
            if (staff.size() >= 12) { toast("The staff room is full", pi, true); return; }
            if (!spend(r.hire, pi)) return;
            today.other += r.hire;
            Staff s; s.id = nextId++; s.role = Role(c.a); s.seed = rng.next(); s.name = randomStaffName(s.seed); s.pos = {4, 0, -1.5f}; s.timer = .5f;
            staff.push_back(s); toast(s.name + " joined the crew");
            break;
        }
        case C::Fire:
            for (auto& s : staff) if (s.id == c.a) {
                if (Box* b = findBox(s.box)) releaseBox(*b, s.pos, {});
                toast(s.name + " has left"); std::erase_if(staff, [&](const Staff& x) { return x.id == c.a; });
                return;
            }
            break;
        case C::StaffActive: for (auto& s : staff) if (s.id == c.a) s.active = c.b; break;
        case C::RenameStaff: for (auto& s : staff) if (s.id == c.a && !c.s.empty()) s.name = c.s.substr(0, 24); break;
        case C::RenameShop: if (!c.s.empty()) { shopName = c.s.substr(0, 18); layoutRev++; } break;
        case C::Loan: if (loan == 0 && (c.a == 50000 || c.a == 200000 || c.a == 500000)) { loan = c.a; money += c.a; emit(Ev::Coins, {}); toast("Loan paid out. Interest is 2% a day."); } break;
        case C::Repay: { int n = std::min({loan, std::max(0, c.a), std::max(0, money)}); loan -= n; money -= n; if (n) emit(Ev::Coins, {}); break; }
        case C::ToggleOpen:
            if (dayOver) return;
            if (!open && minute >= DAY_END) { toast("The day is done. Hold E on the sign to end it.", pi); return; }
            open = !open; spawnTimer = std::min(spawnTimer, 2.f); emit(Ev::Sign, SIGN_POS);
            toast(open ? "Open for business" : "Closed. No new shoppers will come in.");
            break;
        case C::ToggleLights: lights = !lights; emit(Ev::Switch, SWITCH_POS); break;
        case C::EndDay:
            if (minute < 17 * 60) { toast("Too early to call it a day", pi, true); return; }
            finishDay();
            break;
        case C::NextDay:
            if (!dayOver) return;
            history.push_back(today); if (history.size() > 60) history.erase(history.begin());
            customers.clear(); for (auto& f : furn) { int8_t q = f.till.player; f.till = {}; f.till.player = q; }
            day++; minute = DAY_START; dayOver = false; open = false; today = {}; today.day = day;
            break;
        case C::ManTill: {
            Furn* f = findFurn(c.a);
            if (!f || f->kind != F_TILL || f->till.player >= 0 || held || p.till || !near(f->center(), 4)) return;
            f->till.player = int8_t(pi); p.till = f->id;
            for (auto& s : staff) if (s.job == Job::ManTill && s.furn == f->id) { s.job = Job::Idle; s.furn = 0; s.busy = false; s.timer = 1; }
            break;
        }
        case C::LeaveTill: if (Furn* f = findFurn(p.till)) f->till.player = -1; p.till = 0; break;
        case C::Scan: {
            Furn* f = findFurn(p.till);
            if (!f || f->till.phase != TillPhase::Scanning || c.a < 0 || size_t(c.a) >= f->till.items.size()) return;
            BeltItem& i = f->till.items[size_t(c.a)];
            if (i.scanned) return;
            i.scanned = true; f->till.total += price[i.prod]; emit(Ev::Beep, f->center());
            break;
        }
        case C::TakePay: {
            Furn* f = findFurn(p.till);
            if (!f || f->till.phase != TillPhase::Pay) return;
            Till& t = f->till;
            if (t.card) { if (c.a != t.total) { toast("The amount doesn't match", pi, true); return; } }
            else {
                int due = t.given - t.total;
                if (c.a < due) { toast("That's short on change", pi, true); return; }
                money -= c.a - due; today.other += c.a - due;  // a generous till costs you
            }
            completeSale(*f);
            break;
        }
        case C::Unstick: if (Furn* f = findFurn(c.a); f && f->till.stuck && near(f->center(), 4)) { f->till.stuck = false; emit(Ev::Unstick, f->center()); } break;
        case C::Sweep: for (auto& l : litter) if (l.id == c.a && near(l.pos, 3)) { emit(Ev::Sweep, l.pos); gainXp(1); std::erase_if(litter, [&](const Litter& x) { return x.id == c.a; }); break; } break;
        case C::EnterTruck: {  // the wheel if it is free, otherwise a passenger's place
            int seat = freeSeat();
            if (held || p.till || seatOf(pi) >= 0 || !near(truck.pos, 4)) return;
            if (seat < 0) { toast("Every seat in the Hermit is taken", pi, true); return; }
            if (seat == 0) truck.driver = int8_t(pi); else truck.pass[seat - 1] = int8_t(pi);
            break;
        }
        case C::LeaveTruck: {  // a passenger getting out frees their place; the driver leaving parks the truck, and the passengers stay
            int seat = seatOf(pi);
            if (seat == 0) { truck.driver = -1; truck.speed = 0; }
            else if (seat > 0) truck.pass[seat - 1] = -1;
            break;
        }
        case C::BuyTruck:
            if (bigTruck || bigPending) return;
            if (level < TRUCK_UPGRADE_LEVEL) { toast("Reach a higher shop level first", pi, true); return; }
            if (!spend(TRUCK_UPGRADE_PRICE, pi)) return;
            today.other += TRUCK_UPGRADE_PRICE; emit(Ev::Coins, {});
            if (truckEmpty()) upgradeTruck(); else { bigPending = true; toast("Paid. The long bed goes on once the Hermit is empty."); }
            break;
        case C::DriveTruck:
            if (truck.driver != pi || !std::isfinite(c.x + c.z + c.yaw + c.y + c.pitch)) return;
            truck.pos = {clampv(c.x, -TOWN_X, TOWN_X), 0, clampv(c.z, QUAY_Z, 0.f)}; truck.yaw = c.yaw; truck.speed = clampv(c.y, -4.f, 13.f); truck.steer = clampv(c.pitch, -.7f, .7f); truck.lamps = c.a != 0;
            break;
        case C::Horn: emit(Ev::Horn, p.pos, 1); break;
    }
}
