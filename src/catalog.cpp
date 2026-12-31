#include "catalog.h"

#include <cstdio>
#include <cstdlib>

const std::vector<Licence> LICENCES = {
    {"Pantry Basics", "Oats, pasta, tins and drinks. Every quay shop starts here.", 0, 1},
    {"Dairy & Chilled", "Milk, butter, cheese and eggs. Needs a tall fridge.", 45000, 3},
    {"Market Garden", "Loose fruit and veg from the hill farms. Needs a produce stand.", 80000, 5},
    {"Brews & Preserves", "Coffee, tea, honey, jam and oil.", 130000, 7},
    {"Snacks & Sweets", "Crisps, biscuits and caramel. Small boxes, quick sales.", 190000, 9},
    {"Frozen Catch", "Fish sticks, peas, pies and ice cream. Needs a chest freezer.", 280000, 12},
    {"House & Hearth", "Soap, towels, detergent and candles.", 400000, 15},
};

const std::vector<Product> PRODUCTS = {
    // Pantry Basics
    {"Porridge Oats", "Gull & Oat", 0, Fix::Shelf, Shape::Box, {.17f, .25f, .10f}, 165, 290, 1, 3, 1, 4, 0xE9B44C},
    {"Honey Hoops", "Moonrise", 0, Fix::Shelf, Shape::Box, {.21f, .29f, .09f}, 240, 420, 1, 2, 1, 4, 0x3D5A9E},
    {"Shell Pasta", "Pebble Bay", 0, Fix::Shelf, Shape::Bag, {.16f, .22f, .10f}, 95, 180, 1, 3, 1, 4, 0x2F9C95},
    {"Long Grain Rice", "Lantern", 0, Fix::Shelf, Shape::Bag, {.17f, .24f, .11f}, 130, 240, 1, 3, 1, 3, 0xD9483B},
    {"Baked Beans", "Barnacle", 0, Fix::Shelf, Shape::Can, {.115f, .14f, .115f}, 60, 120, 2, 4, 2, 3, 0x1F7A8C},
    {"Plum Tomatoes", "Old Pier", 0, Fix::Shelf, Shape::Can, {.115f, .14f, .115f}, 70, 135, 2, 4, 2, 3, 0xC73E3A},
    {"Cola", "Riptide", 0, Fix::Shelf, Shape::Bottle, {.105f, .31f, .105f}, 90, 175, 1, 5, 1, 3, 0x7A1F2B},
    {"Spring Water", "Clearwell", 0, Fix::Shelf, Shape::Bottle, {.105f, .31f, .105f}, 40, 95, 1, 5, 1, 3, 0x5AB6DD},
    // Dairy & Chilled
    {"Whole Milk", "Moonmilk", 1, Fix::Fridge, Shape::Carton, {.11f, .27f, .11f}, 85, 160, 1, 4, 1, 3, 0x6FA8DC},
    {"Salted Butter", "Cliffside", 1, Fix::Fridge, Shape::Box, {.17f, .09f, .11f}, 170, 310, 3, 3, 3, 3, 0xF2C14E},
    {"Sharp Cheddar", "Harbour", 1, Fix::Fridge, Shape::Box, {.18f, .11f, .12f}, 230, 415, 2, 3, 2, 3, 0xE58B2A},
    {"Dozen Eggs", "Cove Farm", 1, Fix::Fridge, Shape::Eggs, {.29f, .10f, .13f}, 210, 370, 3, 2, 3, 3, 0xB08968},
    {"Plain Yoghurt", "Cloudbank", 1, Fix::Fridge, Shape::Tub, {.13f, .13f, .13f}, 110, 210, 2, 4, 2, 3, 0xE8A0BF},
    {"Orange Juice", "Sunny Side", 1, Fix::Fridge, Shape::Carton, {.11f, .27f, .11f}, 150, 275, 1, 4, 1, 3, 0xF28C28},
    // Market Garden
    {"Apples", "Hill Farm", 2, Fix::Produce, Shape::Round, {.10f, .095f, .10f}, 30, 65, 2, 5, 3, 4, 0xC8352B},
    {"Oranges", "Hill Farm", 2, Fix::Produce, Shape::Round, {.10f, .10f, .10f}, 35, 75, 2, 5, 3, 4, 0xF0851D},
    {"Lemons", "Hill Farm", 2, Fix::Produce, Shape::Round, {.10f, .08f, .08f}, 28, 60, 2, 5, 3, 5, 0xF4D03F},
    {"Potatoes", "Hill Farm", 2, Fix::Produce, Shape::Round, {.12f, .085f, .09f}, 18, 45, 2, 4, 3, 4, 0xB58B5A},
    {"Tomatoes", "Hill Farm", 2, Fix::Produce, Shape::Round, {.09f, .08f, .09f}, 32, 70, 2, 6, 3, 4, 0xD8382E},
    {"Cabbages", "Hill Farm", 2, Fix::Produce, Shape::Leafy, {.19f, .17f, .19f}, 75, 150, 1, 3, 2, 2, 0x7DB249},
    // Brews & Preserves
    {"Dark Roast Coffee", "Foghorn", 3, Fix::Shelf, Shape::Bag, {.13f, .22f, .09f}, 390, 690, 1, 4, 1, 4, 0x4A3428},
    {"Breakfast Tea", "Driftwood", 3, Fix::Shelf, Shape::Box, {.15f, .12f, .10f}, 190, 345, 2, 3, 2, 3, 0x2E6B4F},
    {"Wildflower Honey", "Bee Sharp", 3, Fix::Shelf, Shape::Jar, {.11f, .15f, .11f}, 320, 570, 1, 4, 2, 3, 0xE3A018},
    {"Bramble Jam", "Hedgerow", 3, Fix::Shelf, Shape::Jar, {.11f, .15f, .11f}, 175, 320, 1, 4, 2, 3, 0x7B2D5B},
    {"Sunflower Oil", "Golden Reed", 3, Fix::Shelf, Shape::Bottle, {.105f, .31f, .105f}, 260, 465, 1, 5, 1, 3, 0xE8C33A},
    {"Plain Flour", "Millstone", 3, Fix::Shelf, Shape::Bag, {.16f, .21f, .11f}, 85, 165, 1, 3, 1, 3, 0xE8DCC4},
    // Snacks & Sweets
    {"Sea Salt Crisps", "Kelpie", 4, Fix::Shelf, Shape::Bag, {.19f, .25f, .09f}, 120, 225, 1, 3, 1, 4, 0x1E8E7E},
    {"Butter Biscuits", "Tugboat", 4, Fix::Shelf, Shape::Box, {.21f, .09f, .11f}, 135, 255, 3, 2, 3, 3, 0xD1495B},
    {"Caramel Bar", "Salt Lick", 4, Fix::Shelf, Shape::Box, {.17f, .045f, .10f}, 80, 160, 4, 3, 5, 3, 0x8C5A2B},
    {"Berry Gums", "Rockpool", 4, Fix::Shelf, Shape::Bag, {.14f, .19f, .07f}, 95, 185, 1, 4, 1, 5, 0x9B4F96},
    {"Ginger Fizz", "Foredeck", 4, Fix::Shelf, Shape::Can, {.10f, .16f, .10f}, 75, 150, 2, 5, 2, 3, 0xD98E04},
    // Frozen Catch
    {"Fish Sticks", "Finn's", 5, Fix::Freezer, Shape::Box, {.22f, .16f, .07f}, 260, 470, 1, 2, 2, 5, 0x2A6FBB},
    {"Garden Peas", "Frostfield", 5, Fix::Freezer, Shape::Bag, {.18f, .20f, .09f}, 120, 225, 1, 3, 1, 4, 0x4FA345},
    {"Vanilla Ice Cream", "Iceberg", 5, Fix::Freezer, Shape::Tub, {.17f, .15f, .17f}, 290, 530, 2, 3, 2, 2, 0xF5E6B8},
    {"Fisherman's Pie", "Old Pier", 5, Fix::Freezer, Shape::Box, {.21f, .06f, .16f}, 310, 560, 4, 2, 4, 2, 0x35507A},
    // House & Hearth
    {"Dish Soap", "Bubble Bay", 6, Fix::Shelf, Shape::Bottle, {.105f, .27f, .105f}, 145, 270, 1, 5, 1, 3, 0x37B5A2},
    {"Paper Towels", "Swab", 6, Fix::Shelf, Shape::Roll, {.14f, .24f, .14f}, 110, 215, 1, 4, 1, 3, 0xE4ECF2},
    {"Wash Powder", "Brine Bright", 6, Fix::Shelf, Shape::Box, {.22f, .27f, .12f}, 420, 740, 1, 2, 1, 3, 0x2D7DD2},
    {"Beeswax Candle", "Wickham", 6, Fix::Shelf, Shape::Jar, {.11f, .13f, .11f}, 280, 510, 1, 4, 2, 3, 0xC9A66B},
};

static std::vector<SlotDef> tiers(std::initializer_list<float> ys, int bays, float bayW, vec3 size, float z, float tilt = 0) {
    std::vector<SlotDef> out;
    for (float y : ys)
        for (int b = 0; b < bays; b++) out.push_back({{(b - (bays - 1) * .5f) * bayW, y, z}, size, tilt});
    return out;
}
static std::vector<vec3> rackSlots() {
    std::vector<vec3> out;
    for (float y : {.12f, .68f, 1.24f}) for (int b = 0; b < 3; b++) out.push_back({(b - 1) * .655f, y, 0});
    return out;
}

const std::array<FurnDef, F_COUNT> FURN = {{
    {"Pine Shelf", "Four tiers for anything dry.", 9000, 1, 3, 1, 1.95f, -.25f, .25f, 0, 0,
     tiers({.15f, .59f, 1.03f, 1.47f}, 2, .72f, {.69f, .37f, .42f}, .01f), {}, Fix::Shelf},
    {"Tall Fridge", "Glass-front chiller for dairy.", 32000, 3, 3, 2, 2.1f, -.5f, .35f, 180, 0,
     tiers({.24f, .66f, 1.08f, 1.50f}, 2, .68f, {.65f, .36f, .50f}, -.08f), {}, Fix::Fridge},
    {"Produce Stand", "Sloped crates for loose fruit and veg.", 16000, 5, 3, 2, 1.15f, -.5f, .4f, 0, 1,
     [] { auto a = tiers({.42f}, 3, .48f, {.44f, .22f, .40f}, .16f, .22f), b = tiers({.74f}, 3, .48f, {.44f, .22f, .40f}, -.26f, .22f);
          a.insert(a.end(), b.begin(), b.end()); return a; }(), {}, Fix::Produce},
    {"Chest Freezer", "Low freezer with a sliding lid.", 42000, 12, 4, 2, .95f, -.42f, .42f, 240, 0,
     tiers({.40f}, 3, .62f, {.58f, .36f, .62f}, 0), {}, Fix::Freezer},
    {"Stock Rack", "Holds nine delivery boxes. Stockers fetch from it.", 7000, 1, 4, 1, 1.85f, -.25f, .25f, 0, 0, {}, rackSlots(), Fix::Shelf},
    {"Checkout", "Belt, till and card reader. You or a cashier can run it.", 45000, 1, 5, 3, 1.25f, 0.f, .70f, 40, 0, {}, {}, Fix::Shelf},
    {"Self-Checkout", "Shoppers scan their own. Sometimes needs a hand.", 95000, 8, 2, 2, 1.5f, -.45f, .15f, 60, 0, {}, {}, Fix::Shelf},
    {"Office Desk", "Your computer. Order stock and run the shop.", 0, 1, 3, 2, 1.25f, -.45f, .25f, 20, 0, {}, {}, Fix::Shelf},
    {"Potted Palm", "A bit of green. Shoppers linger.", 3500, 1, 1, 1, 1.5f, -.2f, .2f, 0, 2, {}, {}, Fix::Shelf},
    {"Bin", "Drop empty boxes here.", 1500, 1, 1, 1, .8f, -.2f, .2f, 0, 0, {}, {}, Fix::Shelf},
    {"Crab Tank", "Nobody walks past Gerald.", 38000, 6, 3, 1, 1.45f, -.25f, .25f, 30, 9, {}, {}, Fix::Shelf},
    {"Ship's Lantern", "Brass floor lamp with a warm glow.", 9500, 2, 1, 1, 1.7f, -.15f, .15f, 10, 4, {}, {}, Fix::Shelf},
}};

const std::vector<Expansion> EXPANSIONS = {
    {20, 14, 0, 1, 2500}, {20, 20, 90000, 4, 4000}, {28, 20, 220000, 8, 6500}, {28, 28, 420000, 12, 9500}, {36, 28, 750000, 16, 13500},
};

const std::array<RoleDef, R_COUNT> ROLES = {{
    {"Cashier", "Runs a checkout, start to finish.", 6000, 10000, 2, 0x2F9C95},
    {"Stocker", "Refills labelled shelf space from racks and boxes.", 7000, 14000, 4, 0xE07A3F},
    {"Porter", "Carries deliveries from the kerb to your stock racks.", 5000, 9000, 3, 0x3D5A9E},
    {"Floor Host", "Sweeps up, unsticks self-checkouts, keeps queues patient.", 5500, 12000, 6, 0xC9A227},
}};

const std::vector<Finish> WALLS = {
    {"Sailcloth", 0xF1E7D3, 0, 0}, {"Sea Glass", 0x9CCFC2, 12000, 0}, {"Coral", 0xEE9B84, 12000, 0}, {"Buttermilk", 0xF6DD9A, 12000, 0},
    {"Dusk Blue", 0x7D9CC0, 18000, 0}, {"Heather", 0xB79BC4, 18000, 0}, {"Slate", 0x5B6B78, 24000, 0},
};
const std::vector<Finish> FLOORS = {
    {"Deck Boards", 0xC79A67, 0, 24}, {"Harbour Tile", 0xE9E4D8, 20000, 25}, {"Teal Check", 0x4FA39A, 26000, 25},
    {"Bleached Oak", 0xE3CFAE, 30000, 24}, {"Terracotta", 0xCB7650, 30000, 26},
};

static int fit(float space, float item) { return std::max(1, int(space / (item + .004f))); }

int slotCapacity(const SlotDef& s, const Product& p) {
    int rows = std::min<int>(p.stack, std::max(1, int(s.size.y / p.size.y)));
    return fit(s.size.x, p.size.x) * fit(s.size.z, p.size.z) * rows;
}

vec3 slotItemPos(const SlotDef& s, const Product& p, int i) {
    int nx = fit(s.size.x, p.size.x), rows = std::min<int>(p.stack, std::max(1, int(s.size.y / p.size.y)));
    int col = i / rows, y = i % rows, x = col % nx, z = col / nx;
    float gap = s.size.x / nx;
    return {(x - (nx - 1) * .5f) * gap, y * p.size.y, s.size.z * .5f - p.size.z * .5f - z * (p.size.z + .004f)};
}

std::string money(int cents) {
    int a = std::abs(cents);
    std::string whole = std::to_string(a / 100);
    for (int i = int(whole.size()) - 3; i > 0; i -= 3) whole.insert(size_t(i), ",");
    char tail[8]; snprintf(tail, sizeof tail, ".%02d", a % 100);
    return (cents < 0 ? "-$" : "$") + whole + tail;
}
