// Plays the shop through the same commands a person uses and checks what an owner would notice.
#include <cstdio>
#include <cstdlib>
#include <map>

#include "../src/world.h"

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL %s:%d %s  ", __FILE__, __LINE__, #c); printf(__VA_ARGS__); puts(""); } } while (0)

static void run(World& w, float seconds) { for (float t = 0; t < seconds; t += 1 / 30.f) { w.tick(1 / 30.f); w.events.clear(); } }
static Cmd cmd(C t, int a = 0, int b = 0, int c = 0, int d = 0) { Cmd k; k.type = t; k.a = a; k.b = b; k.c = c; k.d = d; return k; }
static void walk(World& w, vec3 p) { Cmd k = cmd(C::Move); k.x = p.x; k.y = p.y; k.z = p.z; w.apply(0, k); }

// Everything the shop holds, so stock can be traced from delivery to sale.
static int units(const World& w) {
    int n = 0;
    for (auto& f : w.furn) for (auto& s : f.slots) n += s.count;
    for (auto& b : w.boxes) n += b.count;
    for (auto& c : w.customers) for (auto& i : c.basket) n += i.qty;
    return n;
}

static void stockEverything(World& w) {
    for (int guard = 0; guard < 400; guard++) {
        Box* pick = nullptr; Furn* to = nullptr; int slot = -1;
        for (auto& b : w.boxes) {
            if (b.count == 0 || b.at == BoxAt::Player) continue;
            for (auto& f : w.furn) { if (f.def().fix != PRODUCTS[b.prod].fix) continue;
                for (size_t i = 0; i < f.slots.size(); i++) if ((f.slots[i].prod == NONE || f.slots[i].prod == b.prod) && f.slots[i].count < slotCapacity(f.def().slots[i], PRODUCTS[b.prod])) { pick = &b; to = &f; slot = int(i); goto go; } }
        }
    go:
        if (!pick) return;
        int fid = to->id; bool racked = pick->at == BoxAt::Rack;
        walk(w, racked ? w.findFurn(pick->holder)->center() : pick->pos);
        w.apply(0, cmd(C::TakeBox, pick->id));
        CHECK(w.players[0].box, "box could not be lifted");
        if (!w.players[0].box) return;
        walk(w, w.findFurn(fid)->center());
        for (int k = 0; k < 40 && w.findBox(w.players[0].box)->count; k++) { int before = w.findBox(w.players[0].box)->count; w.apply(0, cmd(C::StockOne, fid, slot)); if (w.findBox(w.players[0].box)->count == before) break; }
        if (w.findBox(w.players[0].box)->count == 0) w.apply(0, cmd(C::TrashBox));
        else { Cmd d = cmd(C::DropBox); d.x = w.players[0].pos.x; d.y = 2.2f; d.z = w.players[0].pos.z; w.apply(0, d); }
    }
}

static void serveAtTill(World& w, float seconds) {
    int till = 0; for (auto& f : w.furn) if (f.kind == F_TILL) { till = f.id; break; }
    walk(w, w.findFurn(till)->center()); w.apply(0, cmd(C::ManTill, till));
    CHECK(w.players[0].till == till, "could not man the till");
    float click = 0;
    for (float t = 0; t < seconds; t += 1 / 30.f) {
        w.tick(1 / 30.f); w.events.clear();
        if ((click -= 1 / 30.f) > 0) continue;
        click = .35f;
        Till& tl = w.findFurn(till)->till;
        if (tl.phase == TillPhase::Scanning) for (size_t i = 0; i < tl.items.size(); i++) if (!tl.items[i].scanned) { w.apply(0, cmd(C::Scan, int(i))); break; }
        if (tl.phase == TillPhase::Pay) w.apply(0, cmd(C::TakePay, tl.card ? tl.total : tl.given - tl.total));
    }
    w.apply(0, cmd(C::LeaveTill));
}

static void testFirstDay() {
    World w; w.players[0].active = true;
    int start = w.money;
    stockEverything(w);
    int stocked = units(w);
    w.apply(0, cmd(C::ToggleOpen));
    serveAtTill(w, 624);
    CHECK(w.minute >= DAY_END, "minute %.0f", w.minute);
    CHECK(!w.open, "shop should close itself at nine");
    CHECK(w.today.served >= 10, "served %d", w.today.served);
    CHECK(w.today.lost <= w.today.served / 2, "lost %d of %d", w.today.lost, w.today.served);
    run(w, 30);
    CHECK(w.money == start + w.today.revenue, "money %d start %d revenue %d", w.money, start, w.today.revenue);
    CHECK(units(w) == stocked - w.today.items, "units %d, stocked %d, sold %d", units(w), stocked, w.today.items);
    printf("first day: served %d, lost %d, items %d, revenue %s, level %d, rep %.0f\n", w.today.served, w.today.lost, w.today.items, money(w.today.revenue).c_str(), w.level, w.reputation);
    w.apply(0, cmd(C::EndDay)); CHECK(w.dayOver, "day did not end");
    int m = w.money; CHECK(m == start + w.today.profit(), "books do not balance: %d vs %d", m, start + w.today.profit());
    w.apply(0, cmd(C::NextDay)); CHECK(w.day == 2 && w.minute == DAY_START, "next day");
}

static void testStaffRunTheShop() {
    World w; w.players[0].active = true; w.money = 5000000; w.level = 20;
    for (int i = 1; i < 7; i++) w.apply(0, cmd(C::BuyLicence, i));
    while (w.expansion < 4) w.apply(0, cmd(C::Expand));
    int kinds[] = {F_SHELF, F_SHELF, F_SHELF, F_SHELF, F_SHELF, F_FRIDGE, F_FRIDGE, F_PRODUCE, F_PRODUCE, F_FREEZER, F_FREEZER, F_RACK, F_RACK, F_RACK, F_RACK, F_SELF, F_SELF, F_TILL};
    walk(w, {4, 0, -3});
    for (int k : kinds) {
        size_t before = w.furn.size();
        for (int gz = 5; gz < 27 && w.furn.size() == before; gz += 5) for (int gx = 3; gx < 34 && w.furn.size() == before; gx += 1) if (w.canPlace(k, gx, gz, 0, 0)) w.apply(0, cmd(C::PlaceNew, k, gx, gz, 0));
        CHECK(w.furn.size() == before + 1, "no room for %s", FURN[size_t(k)].name);
    }
    // One labelled space per product. Staff must fill them from boxes on the kerb.
    for (size_t p = 0; p < PRODUCTS.size(); p++) {
        bool ok = false;
        for (auto& f : w.furn) { if (f.def().fix != PRODUCTS[p].fix || ok) continue; for (auto& s : f.slots) if (s.prod == NONE && !ok) { s.prod = uint8_t(p); ok = true; } }
        CHECK(ok, "no space for %s", PRODUCTS[p].name);
    }
    for (int r : {R_CASHIER, R_CASHIER, R_STOCKER, R_STOCKER, R_STOCKER, R_PORTER, R_PORTER, R_HOST}) w.apply(0, cmd(C::Hire, r));
    Cmd o = cmd(C::Order, 0);
    for (size_t p = 0; p < PRODUCTS.size(); p++) { o.list.push_back({uint8_t(p), 1}); if (o.list.size() == 20) { w.apply(0, o); o.list.clear(); } }
    w.apply(0, o);
    int filled = 0;
    for (int t = 0; t < 420; t += 60) { run(w, 60); int n = 0; for (size_t p = 0; p < PRODUCTS.size(); p++) n += w.stockOnShelves(int(p)) > 0; printf("  after %ds: %d products out\n", t + 60, n); }
    w.minute = DAY_START;
    for (size_t p = 0; p < PRODUCTS.size(); p++) filled += w.stockOnShelves(int(p)) > 0;
    CHECK(filled >= int(PRODUCTS.size()) - 1, "staff only filled %d of %zu products", filled, PRODUCTS.size());
    int stocked = units(w), sold0 = w.today.items;
    w.apply(0, cmd(C::ToggleOpen));
    size_t peak = 0;
    for (int i = 0; i < 420 * 30; i++) { w.tick(1 / 30.f); w.events.clear(); peak = std::max(peak, w.customers.size()); }
    CHECK(w.today.served >= 40, "staffed shop served %d", w.today.served);
    CHECK(units(w) == stocked - (w.today.items - sold0), "units %d, expected %d", units(w), stocked - w.today.items + sold0);
    printf("staffed shop: served %d, lost %d, revenue %s, peak crowd %zu, products on shelves %d\n", w.today.served, w.today.lost, money(w.today.revenue).c_str(), peak, filled);
    for (auto& s : w.staff) CHECK(s.pos.x > -9 && s.pos.x < 21, "%s wandered off to %.1f", s.name.c_str(), s.pos.x);
}

static void testSaveRoundTrip() {
    World w; w.players[0].active = true; stockEverything(w); w.apply(0, cmd(C::ToggleOpen)); run(w, 120);
    Cmd n = cmd(C::RenameShop); n.s = "THE OLD PIER"; w.apply(0, n);
    int u = units(w);
    CHECK(w.save("test.sav"), "save");
    World r; CHECK(r.load("test.sav"), "load");
    CHECK(r.shopName == "THE OLD PIER" && r.money == w.money && r.furn.size() == w.furn.size(), "state lost");
    CHECK(units(r) == u, "stock changed across a save: %d vs %d", units(r), u);
    CHECK(r.customers.empty(), "shoppers should not be restored"); run(r, 5);
    // A damaged file must be refused, not crash.
    FILE* f = fopen("test.sav", "rb"); std::vector<uint8_t> raw(1 << 20); raw.resize(fread(raw.data(), 1, raw.size(), f)); fclose(f);
    Rng g(7);
    for (int i = 0; i < 300; i++) {
        auto bad = raw; for (int k = 0; k < 6; k++) bad[size_t(8 + g.i(int(bad.size()) - 8))] = uint8_t(g.next()); if (i % 3 == 0) bad.resize(size_t(g.i(int(bad.size()))));
        f = fopen("bad.sav", "wb"); fwrite(bad.data(), 1, bad.size(), f); fclose(f);
        World x; x.load("bad.sav");
    }
    remove("test.sav"); remove("bad.sav");
}

static void testRules() {
    World w; w.players[0].active = true;
    CHECK(!w.canPlace(F_SHELF, 6, 0, 0, 0), "doorway should stay clear");
    CHECK(!w.canPlace(F_SHELF, 4, 13, 2, 0), "overlap allowed");
    int m = w.money; w.apply(0, cmd(C::PlaceNew, F_TILL, 12, 6, 0)); CHECK(w.money == m - FURN[F_TILL].price, "till not charged");
    m = w.money; w.apply(0, cmd(C::PlaceNew, F_TILL, 6, 6, 0)); CHECK(w.money == m, "bought a till without the money");
    w.apply(0, cmd(C::BuyLicence, 1)); CHECK(!w.hasLicence(1), "licence without the level");
    // The wrong fixture refuses the wrong product.
    w.level = 5; w.money = 100000; w.licences |= 2; Cmd o = cmd(C::Order, 0); o.list = {{8, 1}}; w.apply(0, o); run(w, 25);
    Box* milk = nullptr; for (auto& b : w.boxes) if (b.prod == 8) milk = &b;
    CHECK(milk, "milk not delivered");
    if (milk) { walk(w, milk->pos); w.apply(0, cmd(C::TakeBox, milk->id)); auto& sh = w.furn[2]; walk(w, sh.center()); w.apply(0, cmd(C::StockOne, sh.id, 0)); CHECK(sh.slots[0].count == 0, "milk on a dry shelf"); }
    // Overpricing loses sales.
    for (int dear = 0, base = 0; dear < 2; dear++) {
        World s; s.players[0].active = true; stockEverything(s); if (dear) for (auto& p : s.price) p = p * 16 / 10; s.apply(0, cmd(C::ToggleOpen)); serveAtTill(s, 300);
        if (dear) CHECK(s.today.items < base / 2, "60%% markup sold %d vs %d", s.today.items, base); else base = s.today.items;
    }
}

int main(int argc, char** argv) {
    std::string which = argc > 1 ? argv[1] : "all";
    if (which == "all" || which == "day") testFirstDay();
    if (which == "all" || which == "staff") testStaffRunTheShop();
    if (which == "all" || which == "save") testSaveRoundTrip();
    if (which == "all" || which == "rules") testRules();
    puts(failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
}
