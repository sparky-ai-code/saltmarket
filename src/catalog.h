// Everything the shop can sell, own or hire. Plain data, looked up by index.
#pragma once
#include "core.h"

constexpr float CELL = 0.5f;
constexpr uint8_t NONE = 255;

enum class Fix : uint8_t { Shelf, Fridge, Produce, Freezer };  // which fixture a product may be displayed in
enum class Shape : uint8_t { Box, Bag, Can, Bottle, Carton, Jar, Tub, Eggs, Round, Leafy, Roll };

struct Product {
    const char* name;
    const char* brand;
    uint8_t licence;
    Fix fix;
    Shape shape;
    vec3 size;       // metres
    int cost;        // wholesale, cents per unit
    int market;      // fair retail price, cents
    uint8_t stack;   // how many may be stacked on a shelf
    uint8_t px, py, pz;  // packing inside a delivery box
    uint32_t color;  // 0xRRGGBB main colour
    int perBox() const { return px * py * pz; }
    vec3 boxSize() const { return {px * size.x + .05f, py * size.y + .05f, pz * size.z + .05f}; }
};
extern const std::vector<Product> PRODUCTS;

struct Licence { const char* name; const char* blurb; int price; int level; };
extern const std::vector<Licence> LICENCES;

enum FurnKind : uint8_t { F_SHELF, F_FRIDGE, F_PRODUCE, F_FREEZER, F_RACK, F_TILL, F_SELF, F_DESK, F_PLANT, F_BIN, F_TANK, F_LAMP, F_COUNT };

struct SlotDef { vec3 pos; vec3 size; float tilt; };
struct FurnDef {
    const char* name;
    const char* blurb;
    int price;
    int level;
    int w, d;                // cells
    float height;
    float solidZ0, solidZ1;  // the part that blocks movement, local metres
    int powerPerDay;         // cents
    int charm;
    std::vector<SlotDef> slots;
    std::vector<vec3> boxSlots;  // storage positions for whole boxes
    Fix fix;
};
extern const std::array<FurnDef, F_COUNT> FURN;

struct Expansion { int w, d; int price; int level; int rent; };
extern const std::vector<Expansion> EXPANSIONS;

enum Role : uint8_t { R_CASHIER, R_STOCKER, R_PORTER, R_HOST, R_COUNT };
struct RoleDef { const char* name; const char* blurb; int wage; int hire; int level; uint32_t color; };
extern const std::array<RoleDef, R_COUNT> ROLES;

struct Finish { const char* name; uint32_t color; int price; int style; };
extern const std::vector<Finish> WALLS;
extern const std::vector<Finish> FLOORS;

int slotCapacity(const SlotDef& s, const Product& p);
// Where item `i` of a full slot sits, relative to the slot's origin. Items fill front to back, bottom to top.
vec3 slotItemPos(const SlotDef& s, const Product& p, int i);
std::string money(int cents);
