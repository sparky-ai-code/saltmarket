// The whole shop simulation. No graphics, no sound, no input.
// Players change it only through `apply(player, Cmd)`, so solo play, tests and co-op all take the same path.
#pragma once
#include "catalog.h"

// ---- Fixed layout of the harbour, in metres. The shop front is z = 0, the sea is towards -z. ----
constexpr float SHOP_W = 18, SHOP_D = 14, SHOP_H = 3.4f;
constexpr float DOOR_X0 = 3, DOOR_X1 = 5;
constexpr float KERB_Z = -4.5f, ROAD_Z = -11.5f, QUAY_Z = -15.5f;
constexpr float TOWN_X = 95;
constexpr vec3 SKIP_POS = {-2.2f, 0, -.75f};     // the big outdoor bin
constexpr vec3 DEPOT_POS = {74, 0, -2.4f};       // where pickup orders wait
constexpr vec3 SIGN_POS = {2.35f, 1.6f, -.02f};  // open/closed sign in the window
constexpr vec3 SWITCH_POS = {5.45f, 1.25f, .17f};
constexpr float DAY_START = 8 * 60, DAY_END = 21 * 60;
constexpr float MINUTES_PER_SECOND = 1.25f;
// The long Hermit: a fitting bought at the office once per shop. It is the mid-game goal, after the
// knock-through at level 8 and before the second one at level 12.
constexpr int TRUCK_UPGRADE_PRICE = 500000, TRUCK_UPGRADE_LEVEL = 10;

enum class BoxAt : uint8_t { Ground, Player, Staff, Rack, Truck };
struct Box {
    int id = 0; uint8_t prod = 0; int16_t count = 0;
    BoxAt at = BoxAt::Ground; int holder = 0; uint8_t slot = 0;
    vec3 pos, vel; float yaw = 0; bool open = false, rest = false;
    void io(Archive& a) { a.all(id, prod, count, at, holder, slot, pos, vel, yaw, open, rest); }
};

struct Slot { uint8_t prod = NONE; int16_t count = 0; void io(Archive& a) { a.all(prod, count); } };

enum class TillPhase : uint8_t { Idle, Placing, Scanning, Pay, Done };
struct BeltItem { uint8_t prod = 0; bool scanned = false; void io(Archive& a) { a.all(prod, scanned); } };
struct Till {
    TillPhase phase = TillPhase::Idle;
    int cust = 0;
    std::vector<BeltItem> items;
    bool card = false, stuck = false;
    int total = 0, given = 0;
    float timer = 0;
    int8_t player = -1;
    void io(Archive& a) { a.all(phase, cust, items, card, stuck, total, given, timer, player); }
};

struct Furn {
    int id = 0; uint8_t kind = 0; int gx = 0, gz = 0; uint8_t rot = 0;
    std::vector<Slot> slots;
    Till till;
    void io(Archive& a) { a.all(id, kind, gx, gz, rot, slots, till); if (kind >= F_COUNT) { a.bad = true; kind = 0; } }
    const FurnDef& def() const { return FURN[kind]; }
    float yaw() const { return rot * PI / 2; }
    int cw() const { return rot & 1 ? def().d : def().w; }
    int cd() const { return rot & 1 ? def().w : def().d; }
    vec3 center() const { return {(gx + cw() * .5f) * CELL, 0, (gz + cd() * .5f) * CELL}; }
    vec3 toWorld(vec3 l) const { float c = std::cos(yaw()), s = std::sin(yaw()); return center() + vec3{l.x * c + l.z * s, l.y, -l.x * s + l.z * c}; }
    AABB solid() const;
};

struct Agent {
    vec3 pos; float yaw = 0; float phase = 0; bool moving = false;
    std::vector<vec2> path; size_t next = 0;  // host only
};

enum class CS : uint8_t { Passing, Arriving, Browsing, Walking, Picking, ToQueue, Queue, Checkout, Leaving };
enum class Bubble : uint8_t { None, Happy, Pricey, Missing, Waiting, Dark, Angry, Dirty };
struct Want { uint8_t prod = 0; int8_t qty = 0; void io(Archive& a) { a.all(prod, qty); } };
struct Customer : Agent {
    int id = 0; uint32_t seed = 0; CS state = CS::Passing;
    std::vector<Want> wants, basket;
    Bubble bubble = Bubble::None; float bubbleT = 0;
    int furn = 0, slot = 0, till = 0, queuePos = 0; float timer = 0, patience = 0, lane = -2.5f, exitX = 0; bool found = false, bag = false;
    void io(Archive& a) { a.all(id, seed, state, pos, yaw, phase, moving, basket, bubble, bubbleT, bag); }
};

enum class Job : uint8_t { Idle, FetchBox, StockSlot, RackBox, BinBox, ManTill, Sweep, FixSelf, Wander };
struct Staff : Agent {
    int id = 0; Role role = R_CASHIER; std::string name; uint32_t seed = 0; int level = 1, xp = 0;
    Job job = Job::Idle; int box = 0; bool busy = false; bool active = true;
    int furn = 0, slot = 0, target = 0; float timer = 0;
    void io(Archive& a) {
        a.all(id, role, name, seed, level, xp, pos, yaw, phase, moving, job, box, busy, active);
        if (role >= R_COUNT) { a.bad = true; role = R_CASHIER; }
    }
    float speed() const { return 1 + .12f * (level - 1); }
    int wage() const { return ROLES[role].wage * (100 + 8 * (level - 1)) / 100; }
    int need() const { return 80 * level * level; }
};

struct Order {
    std::vector<Want> lines; float eta = 0; bool pickup = false;
    void io(Archive& a) { a.all(lines, eta, pickup); }
};
struct Litter { int id = 0; vec3 pos; uint8_t look = 0; void io(Archive& a) { a.all(id, pos, look); } };

struct Truck {
    vec3 pos{-6, 0, -6.1f}; float yaw = PI / 2, speed = 0, steer = 0; int8_t driver = -1; bool lamps = false;
    int8_t pass[2] = {-1, -1};  // two passengers, beside the driver. Saved from version 5 on, with the long bed's flags.
    void io(Archive& a) { a.all(pos, yaw, speed, steer, driver, lamps); }
};

struct Player {
    bool active = false; std::string name; vec3 pos{4, 0, -2.6f}; float yaw = 0, pitch = 0, phase = 0; int box = 0; int till = 0; uint8_t look = 0;
    void io(Archive& a) { a.all(active, name, pos, yaw, pitch, phase, box, till, look); }
};

struct DayStats {
    int day = 0, revenue = 0, stock = 0, wages = 0, rent = 0, power = 0, other = 0, served = 0, lost = 0, items = 0, closing = 0;
    void io(Archive& a) { a.all(day, revenue, stock, wages, rent, power, other, served, lost, items, closing); }
    int profit() const { return revenue - stock - wages - rent - power - other; }
};

enum class Ev : uint8_t { Beep, Coins, CardOk, Bell, PickUp, Drop, Place, TakeItem, OpenBox, Trash, LevelUp, Toast, Error, Horn, Sweep, Sign, Switch, Build, Paid, Unstick, DayEnd, Shelf };
struct Event { Ev type = Ev::Toast; vec3 pos; int a = 0; std::string text; int8_t to = -1; void io(Archive& ar) { ar.all(type, pos, a, text, to); } };

enum class C : uint8_t {
    Move, TakeBox, DropBox, OpenBox, RackBox, StockOne, UnstockOne, TrashBox, ClearLabel,
    PlaceNew, MoveFurn, SellFurn, SetPrice, Order, BuyLicence, Expand, Paint, Floor, Hire, Fire, StaffActive, RenameStaff, RenameShop,
    Loan, Repay, ToggleOpen, ToggleLights, EndDay, NextDay, ManTill, LeaveTill, Scan, TakePay, Unstick, Sweep,
    EnterTruck, LeaveTruck, DriveTruck, LoadTruck, Horn, BuyTruck
};
struct Cmd {
    C type = C::Move; int a = 0, b = 0, c = 0, d = 0; float x = 0, y = 0, z = 0, yaw = 0, pitch = 0; std::string s; std::vector<Want> list;
    void io(Archive& ar) { ar.all(type, a, b, c, d, x, y, z, yaw, pitch, s, list); }
};

class NavGrid {
  public:
    static constexpr float X0 = -8, Z0 = -6, S = .25f;
    static constexpr int W = 112, H = 84;
    void clear() { blocked.fill(0); regions.clear(); }
    void block(const AABB& b, float inflate);
    bool free(float x, float z) const { int i = cell(x, z); return i >= 0 && !blocked[size_t(i)]; }
    bool path(vec3 from, vec3 to, std::vector<vec2>& out) const;  // false when unreachable
  private:
    std::array<uint8_t, W * H> blocked{};
    static int cell(float x, float z) {
        int i = int(std::floor((x - X0) / S)), j = int(std::floor((z - Z0) / S));
        return i < 0 || j < 0 || i >= W || j >= H ? -1 : j * W + i;
    }
    int nearestFree(float x, float z, int reach) const;
    // Which connected stretch of free floor each cell belongs to, worked out on the first search after a change. Two cells
    // in different stretches have no way between them, so that answer needs no search over the whole grid.
    mutable std::vector<int16_t> regions;
    void findRegions() const;
    // kept between searches so that a search allocates nothing
    mutable std::vector<float> cost; mutable std::vector<int> prev; mutable std::vector<std::pair<float, int>> open;
    bool sight(vec2 a, vec2 b) const;
};

constexpr int MAX_PLAYERS = 10;  // the host and up to nine friends in one room
// Also the network protocol. 3 holds four players, 4 holds ten, 5 adds the long bed and the passengers' seats.
constexpr uint32_t SAVE_VERSION = 5;

class World {
  public:
    // ---- persistent and networked state ----
    std::string shopName = "SALTMARKET";
    int money = 80000, loan = 0, xp = 0, level = 1, day = 1;
    float minute = DAY_START, reputation = 45;
    bool open = false, lights = true, dayOver = false;
    uint32_t licences = 1; uint8_t expansion = 0, wall = 0, floor = 0;
    std::vector<int> price;
    std::vector<Furn> furn;
    std::vector<Box> boxes;
    std::vector<Customer> customers;
    std::vector<Staff> staff;
    std::vector<Order> orders;
    std::vector<Litter> litter;
    std::array<Player, MAX_PLAYERS> players;
    Truck truck;
    bool bigTruck = false, bigPending = false;  // the long Hermit is fitted; its fitting waits for an empty cab
    DayStats today;
    std::vector<DayStats> history;
    int nextId = 1;
    uint32_t layoutRev = 0;  // bumps when walls, paint or furniture change

    std::vector<Event> events;  // drained by the caller after each tick

    World();
    void newGame();
    void io(Archive& a); void ioPlayers(Archive& a);
    uint32_t fileVersion = SAVE_VERSION;  // the version a save was read from: version 3 holds four players
    bool save(const std::string& path);
    bool load(const std::string& path);

    void apply(int player, const Cmd& c);
    void tick(float dt);

    // ---- queries shared by game, UI and tests ----
    Furn* findFurn(int id); const Furn* findFurn(int id) const;
    Box* findBox(int id); const Box* findBox(int id) const;
    Customer* findCustomer(int id); const Customer* findCustomer(int id) const;
    Box* rackBox(int furnId, int slot);
    int truckLoad() const;
    bool hasLicence(int l) const { return licences >> l & 1; }
    const Expansion& area() const { return EXPANSIONS[expansion]; }
    int xpNeed() const { return int(60 * std::pow(float(level), 1.3f)); }
    bool canPlace(int kind, int gx, int gz, int rot, int ignoreId, const char** why = nullptr) const;
    std::vector<AABB> walls() const;        // the fixed walls alone
    std::vector<AABB> solids() const;       // walls and furniture, for players and boxes
    AABB boxBounds(const Box& b) const;
    vec3 truckSlot(int i) const;          // where box i of the bed sits, in the truck's own space
    vec3 truckToWorld(vec3 l) const;
    int truckCap() const { return bigTruck ? 24 : 12; }
    float truckHalfW() const { return bigTruck ? .9f : .62f; }
    float truckHalfL() const { return bigTruck ? 2.5f : 1.5f; }
    bool truckEmpty() const { return truck.driver < 0 && truck.pass[0] < 0 && truck.pass[1] < 0; }
    // Seats: 0 is the driver, 1 and 2 are the passengers. -1 means nobody, or not in the truck at all.
    int seatOf(int pi) const { return pi < 0 ? -1 : truck.driver == pi ? 0 : truck.pass[0] == pi ? 1 : truck.pass[1] == pi ? 2 : -1; }
    int freeSeat() const { return truck.driver < 0 ? 0 : truck.pass[0] < 0 ? 1 : truck.pass[1] < 0 ? 2 : -1; }
    vec3 seatLocal(int seat) const;       // the cushion under the seat, in the truck's own space
    vec3 seatWorld(int seat) const { return truckToWorld(seatLocal(seat)); }
    int stockOnShelves(int prod) const;
    int stockInBoxes(int prod) const;
    int charm() const;
    int dailyRent() const { return area().rent; }
    int dailyPower() const;
    int dailyWages() const;
    int orderCost(const std::vector<Want>& lines, bool pickup) const;
    int queueLength(int tillId) const;
    bool tillStaffed(const Furn& f) const;
    void rebuildNav();

  private:
    NavGrid nav;
    Rng rng{20261};
    float spawnTimer = 3, passTimer = 1;
    bool navDirty = true;

    void emit(Ev t, vec3 pos, int a = 0, std::string text = {}, int to = -1) { events.push_back({t, pos, a, std::move(text), int8_t(to)}); }
    void toast(std::string text, int to = -1, bool error = false) { emit(error ? Ev::Error : Ev::Toast, {}, 0, std::move(text), to); }
    bool spend(int cents, int player);
    void gainXp(int n);
    void changed() { navDirty = true; layoutRev++; }
    int addFurn(int kind, int gx, int gz, int rot);
    Box& addBox(int prod, vec3 pos);
    void releaseBox(Box& b, vec3 pos, vec3 vel);
    void removeBox(int id);
    void finishDay();
    void deliver(const Order& o);
    void upgradeTruck();  // fits the long bed; the boxes already in the bed keep their places

    bool follow(Agent& a, float speed, float dt);  // true on arrival
    bool go(Agent& a, vec3 to) { a.next = 0; return nav.path(a.pos, to, a.path); }
    void tickBoxes(float dt);
    void tickSpawns(float dt);
    void tickCustomer(Customer& c, float dt);
    void tickTill(Furn& f, float dt);
    void tickStaff(Staff& s, float dt);
    void separate(float dt);
    bool chooseTill(Customer& c);
    vec3 queuePoint(const Furn& f, int i) const;
    void leave(Customer& c, Bubble b);
    void completeSale(Furn& f);
    void say(Customer& c, Bubble b) { c.bubble = b; c.bubbleT = 3.5f; }

    bool startFetch(Staff& s, int boxId);
    bool startRack(Staff& s);
    void disposeOrStore(Staff& s);
    vec3 accessPoint(const Furn& f, vec3 local) const { return f.toWorld({local.x, 0, f.def().solidZ1 + .42f}); }
    bool targeted(int boxId, int except) const;
    bool slotTargeted(int furn, int slot, int except) const;
};

constexpr vec3 TILL_CUSTOMER = {.15f, 0, 1.08f}, TILL_CASHIER = {.35f, 0, -.42f};
constexpr vec3 SELF_CUSTOMER = {0, 0, .62f};
const char* bubbleText(Bubble b);
std::string randomStaffName(uint32_t seed);
