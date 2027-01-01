// Ties the simulation to a player: controls, aiming, camera, screens and sound.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include "audio.h"
#include "net.h"
#include "people.h"
#include "town.h"

inline const Renderer::Quality SAFE_QUALITY = {.72f, 1, false};
inline const Renderer::Quality QUALITY[3] = {{.72f, 1, false}, {.85f, 2, true}, {1.f, 4, true}};  // Fast, Good, Best
inline const Renderer::Quality PHONE_QUALITY[3] = {{1, 1, false, 720}, {1, 2, false, 900}, {1, 4, false, 1080}};  // the same three for the phone renderer
struct Settings {
    std::string name = "Skipper"; float master = .8f, music = .45f, effects = .9f, sens = 1, fov = 72;
    float stickSens = 1, lookSens = 1;  // phones: the joystick, and dragging to look about. `sens` is the PC's mouse.
    float view = platform::touchScreen() ? 80 : VIEW_FULL;  // how far to draw, in metres
    int quality = platform::touchScreen() ? 0 : 1; bool fullscreen = false, vsync = true, bob = true, showFps = false; uint8_t look = 7;
    void load(); void save() const;
};

enum class Screen : uint8_t { Title, Slots, Join, Settings, Play };
enum class Panel : uint8_t { None, Pause, Computer, Price, Summary, Settings };
enum class Tab : uint8_t { Order, Prices, Fittings, Licences, Crew, Shop, Money, COUNT };

struct Target { enum Kind : uint8_t { None, Box, Slot, RackSlot, Furniture, Sign, Switch, Litter, Truck, Skip } kind = None; int id = 0, slot = -1; float dist = 1e9f; };

class Ui {  // immediate-mode widgets on a canvas 900 units tall
  public:
    Renderer* r = nullptr; Input* in = nullptr; float s = 1, W = 1600, H = 900; bool active = true; std::string hot, focus; float clip[4] = {0, 0, 1e5f, 1e5f}; bool clicked = false;
    // phones: one unit is one dp, the page can be panned by `oy`, and touch targets are at least 48 dp
    bool touch = false; float density = 2.625f, oy = 0, maxY = 0, contentH = 0; bool sliding = false;  // a finger or the mouse holds a slider
    std::vector<std::array<float, 4>> pans, prevPans;  // pans: scroll lists this frame, in page units
    // zoom shrinks what is drawn and hit from the point (zx, zy) by k; the phone HUD cards and till panels use it
    float zk = 1, zx = 0, zy = 0; void zoom(float k, float x = 0, float y = 0) { zk = k; zx = x; zy = y; }
    float zX(float x) const { return zx + (x - zx) * zk; } float zY(float y) const { return zy + (y - zy) * zk; }
    void begin(Renderer& rr, Input& i, int w, int h);
    void rect(float x, float y, float w, float h, uint32_t c, float a = 1, float rad = 0, float border = 0, float blur = 0);
    void card(float x, float y, float w, float h, uint32_t c = 0xFBF4E4, float rad = 14);
    void text(const std::string& t, float x, float y, float size, uint32_t c, FontId f = FONT_UI, float a = 1);
    void center(const std::string& t, float x, float y, float size, uint32_t c, FontId f = FONT_UI, float a = 1);
    void right(const std::string& t, float x, float y, float size, uint32_t c, FontId f = FONT_UI, float a = 1);
    float wrap(const std::string& t, float x, float y, float w, float size, uint32_t c, FontId f = FONT_UI);
    void thumb(int slot, float x, float y, float w, float h, float a = 1);
    bool over(float x, float y, float w, float h) const;
    bool button(const std::string& t, float x, float y, float w, float h, uint32_t c = 0x2F9C95, bool on = true, float size = 20);
    bool slider(const std::string& id, float x, float y, float w, float& v, float lo, float hi);
    bool field(const std::string& id, float x, float y, float w, float h, std::string& v, size_t maxLen);
    void setClip(float x, float y, float w, float h); void noClip();
    float width(const std::string& t, float size, FontId f = FONT_UI) const { return r->textWidth(t, size * zk, f) / zk; }
    float mx() const { return in->mx / s; }
    float my() const { return in->my / s + oy; }
};

class Game {
  public:
    World world; Settings set; Screen screen = Screen::Title; Panel panel = Panel::None; Tab tab = Tab::Order; bool quit = false;
    Camera cam; Renderer render; Input input;

    void init(bool sound);
    void update(float dt);
    void draw(int w, int h);
    void startSlot(int slot, bool fresh); bool saveNow();
    void demo(World& w) const;           // a busy, well-run shop for the title screen and screenshots
    void lookAtPoint(vec3 p); void toast(const std::string& t, bool bad = false); void closePanelForTest() { closePanel(); } std::vector<vec3> beltSpots(const Till& t) const;
    void send(const Cmd& c); void send(C t, int a = 0, int b = 0, int c = 0, int d = 0);
    Player& me() { return world.players[size_t(std::max(0, net.mode() == Net::Mode::Guest ? net.me() : 0))]; }
    int myIndex() const { return std::max(0, net.mode() == Net::Mode::Guest ? net.me() : 0); }

    // phones: the app leaving and returning, and touch controls that press the same keys and clicks
    void suspend(); void resume(); int savedSlot() const { return slot; }
    struct TouchButton { std::string label, name; int key = -1, mouse = -1; float x = 0, y = 0, w = 0, h = 0; bool primary = false, on = false, quiet = false; };
    float fps = 0;  // measured by the main loop, for the small counter
    bool touchControls = false, keyboardUp = false, wifiUp = false; std::vector<TouchButton> touchBtns; std::vector<bool> touchHeld;
    float pageOy = 0; unsigned pageKey = ~0u;  // how far the open screen is panned, and which screen it belongs to
    std::string stateLine(); std::string buttonsLine();  // what the emulator test reads from the log; positions are in 1/100 metre
    int touchRole[10] = {}, touchIndex[10] = {}, stickSlot = -1; float stickX = 0, stickY = 0; bool touchKeys[256] = {}, touchMice[3] = {};
    float touchAlpha[2] = {}, stickDirX = 0, stickDirY = 0, stickHold = 0; int stickId = -1, buttonHits = 0; std::string touchLast[2];  // the round buttons' fade, and the stick's last push
    void touchFrame(); void touchDraw(); void placeForTest(const std::string& spot); void setKey(int k, bool on); void setMouse(int b, bool on); std::vector<TouchButton> touchLayout(); void touchActions(TouchButton& a, TouchButton& b);
    Target target; vec3 feet{4, 0, -2.6f}; float yaw = 0, pitch = 0; struct { bool on = false; int kind = 0, moveId = 0, rot = 0, gx = 0, gz = 0; bool ok = false; const char* why = ""; } place;
    bool driving() const { return world.truck.driver == myIndex(); }
    bool riding() const { return world.seatOf(myIndex()) > 0; }  // a passenger: sits, looks about, gets out
    std::array<int, 40> cart{}; bool pickup = false; float time = 0; bool hud = true, freeze = false; int priceProduct = 0; Net net; RoomFinder finder; int cash = 0; std::string typed; float scroll[8] = {};

  private:
    Town town; People people; Ui ui; DrawList list; bool sound = false; int slot = 0; uint32_t builtRev = ~0u; int builtArea = -1; float acc = 0, netT = 0, moveT = 0, door = 0, actT = 0, stepT = 0, fade = 0, holdT = 0, saveT = 0, gullT = 6, camYaw = 0, camPitch = -.22f, titleT = 0; bool cabView = false; std::vector<Event> netEvents; World title;
    struct Toast { std::string t; float age = 0; bool bad = false; }; std::vector<Toast> toasts; struct Floater { std::string t; vec3 p; float age = 0; }; std::vector<Floater> floaters;
    // The goods on one piece of furniture, kept from frame to frame: building them is most of the work of a full shop.
    struct Goods { uint64_t key = 0; std::vector<DrawItem> all, front, blocks; }; std::unordered_map<int, Goods> goods; View view;
    const Goods& goodsOn(int id, const Furn& f, const mat4& m);
    struct Smooth { vec3 p; float yaw = 0; uint32_t seen = 0; }; std::unordered_map<int, Smooth> smoothed; uint32_t frameNo = 0; std::unordered_map<int, std::vector<vec3>> belts; std::vector<int> portraitIds; std::string status;
    struct { bool lifted = false, stocked = false, opened = false, served = false, ordered = false; } done;
    bool arrived = false;
    int shapeMesh[11], furnMesh[F_COUNT], mBoxC, mBoxO, mTag, mSwitch, mLitter[3], mBag, mBasket, mTruck, mTruckGlass, mWheel, mSteer, mCrab, mFridgeG, mFreezerG, mTankG, mBroom, mPickup, mPickupGlass, mPickupHead, mPickupTail, mPickupWheel, mPickupSteer, mPickupGate; std::vector<vec4> posts;

    void simulate(float dt); void handle(const Event& e);
    void walk(float dt); void drive(float dt); void ride(float dt); void aim(); void act(float dt); void updatePlacement(); void collide(vec3& p, float r) const; void tillInput(); void closePanel(); vec3 glide(int id, vec3 p, float yaw, float* outYaw); float frameDt = 0;
    vec3 eye() const { return {feet.x, 1.62f, feet.z}; }
    // scene
    void scene(const World& w, bool first); void item(int prod, const mat4& m); void drawBox(const Box& b, const mat4& m, bool marked); void shadow(vec3 at, float w, float d, float yaw, float dark); void drawFurn(const World& w, const Furn& f, bool marked); mat4 drawTruck(const World& w); void thumbs(); void portraits();
    // screens
    void hudUi(); void titleUi(); void slotsUi(); void joinUi(); void joinRoom(const Room& r); void settingsUi(); void pauseUi(); void computerUi(); void priceUi(); void summaryUi(); void tillUi(); void prompt(const std::vector<std::pair<std::string, std::string>>& keys); std::vector<std::pair<std::string, std::string>> hints();
    void orderTab(float x, float y, float w, float h); void pricesTab(float x, float y, float w, float h); void fittingsTab(float x, float y, float w, float h); void licenceTab(float x, float y, float w, float h); void crewTab(float x, float y, float w, float h); void shopTab(float x, float y, float w, float h); void moneyTab(float x, float y, float w, float h); float scrollArea(int id, float x, float y, float w, float h, float content);
};
