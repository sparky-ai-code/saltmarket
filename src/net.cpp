#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "net.h"

#include <winsock2.h>
#include <ws2tcpip.h>

constexpr uint32_t HELLO = 0x314D4C53, MAX_FROM_GUEST = 64 * 1024, MAX_FROM_HOST = 8 * 1024 * 1024;
enum Msg : uint8_t { M_HELLO, M_WELCOME, M_CMD, M_STATE };

struct Net::Peer {
    SOCKET s = INVALID_SOCKET; int player = -1; bool dead = false; std::vector<uint8_t> in, out;
    ~Peer() { if (s != INVALID_SOCKET) closesocket(s); }
    void queue(Msg t, const Archive& a) { uint32_t n = uint32_t(a.buf.size() + 1); auto p = reinterpret_cast<uint8_t*>(&n); out.insert(out.end(), p, p + 4); out.push_back(t); out.insert(out.end(), a.buf.begin(), a.buf.end()); }
    void pump() {
        char b[65536];
        while (!dead) { int n = recv(s, b, sizeof b, 0); if (n > 0) { in.insert(in.end(), b, b + n); if (in.size() > MAX_FROM_HOST * 2) dead = true; } else { if (n == 0 || WSAGetLastError() != WSAEWOULDBLOCK) dead = true; break; } }
        size_t sent = 0; while (sent < out.size()) { int n = ::send(s, reinterpret_cast<char*>(out.data() + sent), int(std::min<size_t>(out.size() - sent, 1 << 20)), 0); if (n > 0) sent += size_t(n); else { if (WSAGetLastError() != WSAEWOULDBLOCK) dead = true; break; } }
        out.erase(out.begin(), out.begin() + long(sent));
    }
    bool next(Msg& t, Archive& a, uint32_t limit) {
        if (dead || in.size() < 5) return false;
        uint32_t n; memcpy(&n, in.data(), 4); if (n < 1 || n > limit) { dead = true; return false; }
        if (in.size() < 4 + size_t(n)) return false;
        t = Msg(in[4]); a = {}; a.reading = true; a.buf.assign(in.begin() + 5, in.begin() + 4 + long(n)); in.erase(in.begin(), in.begin() + 4 + long(n));
        return true;
    }
};

static void tune(SOCKET s) { u_long nb = 1; ioctlsocket(s, FIONBIO, &nb); int one = 1; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&one), sizeof one); }
Net::Net() : listener(INVALID_SOCKET) { WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); }
Net::~Net() { stop(); WSACleanup(); }
void Net::stop() { peers.clear(); if (listener != INVALID_SOCKET) closesocket(listener); listener = INVALID_SOCKET; m = Mode::Off; mine = 0; }
int Net::guests() const { int n = 0; for (auto& p : peers) n += p->player >= 0; return n; }

std::string Net::localAddress() {
    char h[256]; if (gethostname(h, sizeof h)) return "unknown";
    addrinfo hint{}, *r = nullptr; hint.ai_family = AF_INET; std::string best = "127.0.0.1"; if (getaddrinfo(h, nullptr, &hint, &r)) return best;
    for (auto* p = r; p; p = p->ai_next) { char b[64]; inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(p->ai_addr)->sin_addr, b, sizeof b); std::string s = b; if (s.rfind("192.168.", 0) == 0) { best = s; break; } if (best == "127.0.0.1") best = s; }
    freeaddrinfo(r); return best;
}

bool Net::host(std::string& err) {
    stop(); SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(NET_PORT); a.sin_addr.s_addr = INADDR_ANY;
    if (s == INVALID_SOCKET || bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) || listen(s, 4)) { if (s != INVALID_SOCKET) closesocket(s); err = "Port 27431 is already in use"; return false; }
    tune(s); listener = s; m = Mode::Host; return true;
}

bool Net::join(const std::string& address, const std::string& name, uint8_t look, std::string& err) {
    stop(); addrinfo hint{}, *r = nullptr; hint.ai_family = AF_INET; hint.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(address.c_str(), std::to_string(NET_PORT).c_str(), &hint, &r)) { err = "That address doesn't look right"; return false; }
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); tune(s); connect(s, r->ai_addr, int(r->ai_addrlen)); freeaddrinfo(r);
    fd_set w; FD_ZERO(&w); FD_SET(s, &w); timeval t{4, 0};
    if (select(0, nullptr, &w, nullptr, &t) != 1) { closesocket(s); err = "No shop answered at that address"; return false; }
    auto p = std::make_unique<Peer>(); p->s = s; Archive a; uint32_t v = HELLO, sv = SAVE_VERSION; std::string n = name; a.all(v, sv, n, look); p->queue(M_HELLO, a); peers.push_back(std::move(p)); m = Mode::Guest; mine = -1;
    return true;
}

void Net::hostPoll(World& w) {
    if (m != Mode::Host) return;
    for (SOCKET s; (s = accept(listener, nullptr, nullptr)) != INVALID_SOCKET;) { tune(s); auto p = std::make_unique<Peer>(); p->s = s; if (peers.size() < 8) peers.push_back(std::move(p)); }
    for (auto& p : peers) {
        p->pump(); Msg t; Archive a;
        while (p->next(t, a, MAX_FROM_GUEST)) {
            if (t == M_HELLO && p->player < 0) {
                uint32_t v = 0, sv = 0; std::string n; uint8_t look = 0; a.all(v, sv, n, look); if (a.bad || v != HELLO || sv != SAVE_VERSION) { p->dead = true; break; }
                for (int k = 1; k < MAX_PLAYERS; k++) if (!w.players[size_t(k)].active) { p->player = k; break; }
                if (p->player < 0) { p->dead = true; break; }
                Player& pl = w.players[size_t(p->player)]; pl = {}; pl.active = true; pl.name = n.substr(0, 16); pl.look = look; Archive o; int8_t id = int8_t(p->player); o.all(id); p->queue(M_WELCOME, o);
                w.events.push_back({Ev::Toast, {}, 0, pl.name + " joined the shop", -1});
            } else if (t == M_CMD && p->player >= 0) {
                Cmd c; c.io(a); if (a.bad) { p->dead = true; break; }
                // Guests help run the shop, but ending the day stays with the host.
                if (c.type != C::NextDay) w.apply(p->player, c);
            }
        }
    }
    for (auto& p : peers) if (p->dead && p->player >= 0) {
        Player& pl = w.players[size_t(p->player)]; Cmd c; c.type = C::LeaveTill; w.apply(p->player, c); c.type = C::LeaveTruck; w.apply(p->player, c); c.type = C::DropBox; c.x = pl.pos.x; c.y = .5f; c.z = pl.pos.z; w.apply(p->player, c);
        w.events.push_back({Ev::Toast, {}, 0, pl.name + " went home", -1}); pl = {};
    }
    std::erase_if(peers, [](auto& p) { return p->dead; });
}

void Net::hostSend(World& w, const std::vector<Event>& ev) {
    if (m != Mode::Host || peers.empty()) return;
    Archive a; w.io(a); auto e = ev; a.io(e);
    for (auto& p : peers) if (p->player >= 0) { if (p->out.size() > 4 * 1024 * 1024) { p->dead = true; continue; } p->queue(M_STATE, a); p->pump(); }
}
void Net::send(const Cmd& c) { if (m != Mode::Guest || peers.empty()) return; Archive a; Cmd k = c; k.io(a); peers[0]->queue(M_CMD, a); }

bool Net::guestPoll(World& w, std::vector<Event>& ev) {
    if (m != Mode::Guest || peers.empty()) return false;
    Peer& p = *peers[0]; p.pump(); Msg t; Archive a;
    while (p.next(t, a, MAX_FROM_HOST)) {
        if (t == M_WELCOME) { int8_t id = 0; a.all(id); if (id < 1 || id >= MAX_PLAYERS) return false; mine = id; }
        else if (t == M_STATE) { World n = w; n.io(a); std::vector<Event> e; a.io(e); if (a.bad) return false; w = std::move(n); ev.insert(ev.end(), e.begin(), e.end()); }
    }
    return !p.dead;
}
