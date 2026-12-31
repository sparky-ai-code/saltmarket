// Two copies of the co-op network code on one machine. The host shares its shop; the guest finds it by discovery,
// joins over TCP, and must see the host's state and get its own commands applied. Run `lan_test host` first, then `lan_test`.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>

#include "../src/net.h"

namespace {
double clock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void nap() { std::this_thread::sleep_for(std::chrono::milliseconds(4)); }

int host() {
    Net net; std::string err;
    if (!net.host(err)) { printf("host: FAIL %s\n", err.c_str()); return 1; }
    World w; w.shopName = "LAN TEST"; w.players[0].active = true; w.players[0].name = "Host"; w.money = 1234;
    std::vector<Event> none; bool joined = false, opened = false, moved = false; double deadline = clock() + 60, doneAt = 0;
    while (clock() < deadline) {
        net.hostPoll(w); w.tick(1.f / 30); w.events.clear();
        if (!joined && net.guests() > 0) { joined = true; w.money = 4242; printf("host: a guest joined\n"); }
        if (!opened && w.open) { opened = true; printf("host: the guest opened the shop\n"); }
        if (!moved && w.players[1].active && std::fabs(w.players[1].pos.x - 5) < .01f) { moved = true; printf("host: the guest walked to x=5\n"); }
        net.hostSend(w, none);
        if (opened && moved && !doneAt) doneAt = clock();
        if (doneAt && clock() > doneAt + 3) break;  // stay a moment so the last state reaches the guest
        nap();
    }
    bool pass = joined && opened && moved;
    printf(pass ? "host: PASS\n" : "host: FAIL joined %d opened %d moved %d\n", joined, opened, moved);
    return pass ? 0 : 1;
}

int guest() {
    RoomFinder finder; Room room; bool found = false; double deadline = clock() + 40;
    while (clock() < deadline && !found) {
        finder.poll();
        for (auto& r : finder.rooms()) if (r.shop == "LAN TEST") { room = r; found = true; }
        nap();
    }
    if (!found) { printf("guest: FAIL no shop was found\n"); return 1; }
    printf("guest: found %s, hosted by %s\n", room.shop.c_str(), room.host.c_str());
    Net net; std::string err;
    if (!net.join(room, "Guest", 3, err)) { printf("guest: FAIL %s\n", err.c_str()); return 1; }
    World w; std::vector<Event> ev; bool sent = false;
    while (clock() < deadline) {
        if (!net.guestPoll(w, ev)) { printf("guest: FAIL connection ended: %s\n", net.ending().c_str()); return 1; }
        ev.clear();
        if (!sent && net.me() >= 1 && w.shopName == "LAN TEST") {
            sent = true; printf("guest: joined as player %d\n", net.me());
            Cmd open; open.type = C::ToggleOpen; net.send(open);
            Cmd move; move.type = C::Move; move.x = 5; move.z = -2; net.send(move);
        }
        if (sent && w.money == 4242 && w.open) { printf("guest: PASS the host's money and open shop arrived\n"); return 0; }
        nap();
    }
    printf("guest: FAIL state did not arrive (money %d, open %d)\n", w.money, int(w.open));
    return 1;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && strcmp(argv[1], "host") == 0) return host();
    return guest();
}
