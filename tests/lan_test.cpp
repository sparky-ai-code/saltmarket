// Co-op over real sockets, between separate processes. The host runs a shop; guests find it by discovery (or at an
// address), join, send commands, and must end with the same shop state as the host.
//   lan_test host <stop-file> <freeze-file> [seconds]      runs the shop until the stop file appears
//   lan_test guest <name> [address] [command]              joins; prints its state hash after the freeze file appears
// Exit codes: 0 pass, 1 fail, 3 refused by the host (the room was full or a different version).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>
#include <thread>

#include "../src/net.h"

namespace {
double clock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void nap(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
bool exists(const char* path) { std::ifstream f(path); return f.good(); }

// The whole shop, as the protocol writes it. Same bytes on every copy means the same shop.
uint64_t shopHash(const World& w) {
    World copy = w; Archive a; copy.io(a);
    uint64_t h = 1469598103934665603ull;
    for (uint8_t b : a.buf) { h ^= b; h *= 1099511628211ull; }
    return h;
}

int host(const char* stopFile, const char* freezeFile, double seconds) {
    Net net; std::string err;
    if (!net.host(err)) { printf("HOST FAIL %s\n", err.c_str()); return 1; }
    World w; w.shopName = "LAN TEST"; w.players[0].active = true; w.players[0].name = "Host"; w.money = 1234;
    std::vector<Event> none; double started = clock(), deadline = started + seconds; bool frozen = false; int loop = 0, lastGuests = -1;
    uint64_t bytesAtStart = 0; double lastMark = started; uint64_t bytesAtMark = 0;
    while (clock() < deadline && !exists(stopFile)) {
        net.hostPoll(w);
        if (!frozen && exists(freezeFile)) { frozen = true; printf("HOST frozen hash %016llx\n", (unsigned long long)shopHash(w)); fflush(stdout); }
        if (!frozen) { w.tick(1.f / 30); w.events.clear(); }
        if (++loop % 3 == 0) net.hostSend(w, none);  // about 10 state updates a second
        int guests = net.guests();
        if (guests != lastGuests) { lastGuests = guests; printf("HOST guests=%d players=%d\n", guests, 1 + guests); fflush(stdout); }
        if (clock() - lastMark >= 5) {  // bytes per second per guest, over the last few seconds
            uint64_t now = net.bytesSent(); double dt = clock() - lastMark;
            double sentBytes = now >= bytesAtMark ? double(now - bytesAtMark) : 0;  // guests that left take their count with them
            printf("HOST bytes-per-second-per-guest %.0f (guests %d)\n", sentBytes / dt / std::max(1, net.guests()), net.guests());
            fflush(stdout); lastMark = clock(); bytesAtMark = now;
        }
        nap(33);
    }
    (void)bytesAtStart;
    printf("HOST final hash %016llx money %d day %d\n", (unsigned long long)shopHash(w), w.money, w.day);
    printf("HOST PASS\n");
    return 0;
}

int guest(const char* name, const char* address, const char* command) {
    Room room; bool have = false; double deadline = clock() + 60;
    if (address && *address) {  // straight to the address: no discovery, for a forwarded port or a phone without broadcasts
        unsigned parts[4] = {0, 0, 0, 0}; int n = std::sscanf(address, "%u.%u.%u.%u", &parts[0], &parts[1], &parts[2], &parts[3]);
        if (n != 4) { printf("GUEST %s FAIL bad address %s\n", name, address); return 1; }
        uint32_t ip = 0; uint8_t* bytes = reinterpret_cast<uint8_t*>(&ip);  // network order: the first octet comes first in memory
        for (int i = 0; i < 4; i++) bytes[i] = uint8_t(parts[i]);
        room.address = ip; room.shop = "LAN TEST"; room.host = "Host"; room.compatible = true; have = true;
    } else {
        RoomFinder finder;
        while (clock() < deadline && !have) {
            finder.poll();
            for (auto& r : finder.rooms()) if (r.shop == "LAN TEST" && r.compatible) { room = r; have = true; }
            nap(20);
        }
    }
    if (!have) { printf("GUEST %s FAIL no shop was found\n", name); return 1; }
    Net net; std::string err;
    if (!net.join(room, name, 3, err)) { printf("GUEST %s FAIL %s\n", name, err.c_str()); return 1; }
    const char* freezeFile = std::getenv("LAN_FREEZE");  // the host's freeze file, shared through the environment
    World w; std::vector<Event> ev; bool sent = false, announced = false; double frozenAt = 0, lastMove = 0; bool frozen = false;
    while (clock() < deadline + 120) {
        if (!net.guestPoll(w, ev)) {
            std::string why = net.ending();
            if (why.find("full") != std::string::npos || why.find("version") != std::string::npos) { printf("GUEST %s REFUSED %s\n", name, why.c_str()); return 3; }
            printf("GUEST %s FAIL connection ended: %s\n", name, why.c_str()); return 1;
        }
        ev.clear();
        if (!sent && net.me() >= 1 && w.shopName == "LAN TEST") {
            sent = true; printf("GUEST %s joined as player %d\n", name, net.me()); fflush(stdout);
            Cmd move; move.type = C::Move; move.x = float(net.me()) * .8f; move.z = -2; net.send(move);
            if (command && std::strcmp(command, "shop") == 0) { Cmd open; open.type = C::ToggleOpen; net.send(open); }
            if (command && std::strcmp(command, "order") == 0) { Cmd order; order.type = C::Order; order.a = 1; order.list = {{2, 1}}; net.send(order); }
        }
        if (sent && !announced && w.players[size_t(net.me())].active && std::fabs(w.players[size_t(net.me())].pos.x - float(net.me()) * .8f) < .05f) {
            announced = true; printf("GUEST %s moved to x %.1f\n", name, w.players[size_t(net.me())].pos.x); fflush(stdout);
        }
        if (sent && clock() - lastMove > .2) {  // a phone or PC sends its position every 50 ms; the host drops silent guests
            lastMove = clock(); Cmd move; move.type = C::Move; move.x = float(net.me()) * .8f; move.z = -2; net.send(move);
        }
        if (command && std::strcmp(command, "until-killed") == 0) nap(20);
        else if (sent && freezeFile && exists(freezeFile)) {
            if (!frozen) { frozen = true; frozenAt = clock(); }
            if (clock() - frozenAt > 2) {  // the last state has had time to arrive
                printf("GUEST %s HASH %016llx money %d day %d\n", name, (unsigned long long)shopHash(w), w.money, w.day);
                printf("GUEST %s PASS\n", name); return 0;
            }
        }
        nap(20);
    }
    printf("GUEST %s FAIL timed out (money %d)\n", name, w.money);
    return 1;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 3 && std::strcmp(argv[1], "host") == 0) return host(argv[2], argv[3], argc > 4 ? atof(argv[4]) : 120);
    if (argc > 2 && std::strcmp(argv[1], "guest") == 0) return guest(argv[2], argc > 3 ? argv[3] : "", argc > 4 ? argv[4] : "");
    printf("usage: lan_test host <stop-file> <freeze-file> [seconds] | lan_test guest <name> [address] [command]\n");
    return 1;
}
