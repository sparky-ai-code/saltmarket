// The same protocol on Windows sockets and POSIX sockets (Linux, Android).
#include "net.h"

#include <algorithm>
#include <chrono>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <mstcpip.h>
#include <netfw.h>
#include <shellapi.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <cerrno>
#include <dlfcn.h>
#endif

constexpr uint32_t HELLO = 0x314D4C53, ASK = 0x3F4D4C53, REPLY = 0x214D4C53, MAX_FROM_GUEST = 64 * 1024, MAX_FROM_HOST = 8 * 1024 * 1024;
enum Msg : uint8_t { M_HELLO, M_WELCOME, M_CMD, M_STATE, M_REFUSED };
constexpr double SILENCE = 15, CONNECT_WAIT = 6, ROOM_LIFE = 3.5;  // seconds

#ifdef _WIN32
using Sock = SOCKET;
using AddrLen = int;
constexpr int SEND_FLAGS = 0;
#else
using Sock = int;
using AddrLen = socklen_t;
constexpr int SEND_FLAGS = MSG_NOSIGNAL;  // a PC that vanished must not stop the phone with a signal
#endif
constexpr Sock NO_SOCK = Sock(-1);

namespace {
double now() {
#ifdef _WIN32
    return double(GetTickCount64()) / 1000;
#else
    timespec t{}; clock_gettime(CLOCK_MONOTONIC, &t); return double(t.tv_sec) + double(t.tv_nsec) * 1e-9;
#endif
}
bool wouldBlock() {
#ifdef _WIN32
    return WSAGetLastError() == WSAEWOULDBLOCK;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK;
#endif
}
void closeSock(Sock s) {
#ifdef _WIN32
    closesocket(s);
#else
    close(s);
#endif
}
void nonBlocking(Sock s) {
#ifdef _WIN32
    u_long nb = 1; ioctlsocket(s, FIONBIO, &nb);
#else
    fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
#endif
}
int socketError(Sock s) {
    int err = 0;
#ifdef _WIN32
    int len = sizeof err; getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&err), &len);
#else
    socklen_t len = sizeof err; getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &len);
#endif
    return err;
}
// Windows ignores the first argument of select, POSIX wants the highest descriptor plus one.
bool writable(Sock s, bool& failed) {
    fd_set w, e; FD_ZERO(&w); FD_ZERO(&e); FD_SET(s, &w); FD_SET(s, &e); timeval t{0, 0};
#ifdef _WIN32
    select(0, nullptr, &w, &e, &t);
#else
    select(int(s) + 1, nullptr, &w, &e, &t);
#endif
    failed = FD_ISSET(s, &e) != 0;
    return FD_ISSET(s, &w) != 0;
}
uint64_t processTag() {
#ifdef _WIN32
    return GetCurrentProcessId();
#else
    return uint64_t(getpid());
#endif
}
void tune(Sock s) { nonBlocking(s); int one = 1; setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char*>(&one), sizeof one); }
}  // namespace

struct Net::Peer {
    Sock s = NO_SOCK; int player = -1; bool dead = false, connecting = false; uint64_t sent = 0; double heard = now(); std::vector<uint8_t> in, out; std::vector<Event> owed;
    ~Peer() { if (s != NO_SOCK) closeSock(s); }
    void queue(Msg t, const Archive& a) { uint32_t n = uint32_t(a.buf.size() + 1); auto p = reinterpret_cast<uint8_t*>(&n); out.insert(out.end(), p, p + 4); out.push_back(t); out.insert(out.end(), a.buf.begin(), a.buf.end()); }
    void pump() {
        if (connecting) {
            bool failed = false, ready = writable(s, failed);
            if (failed || now() - heard > CONNECT_WAIT) dead = true;
            if (dead || !ready) return;
            if (socketError(s)) { dead = true; return; }
            connecting = false; heard = now();
        }
        char b[65536];
        while (!dead) { int n = int(recv(s, b, sizeof b, 0)); if (n > 0) { heard = now(); in.insert(in.end(), b, b + n); if (in.size() > MAX_FROM_HOST * 2) dead = true; } else { if (n == 0 || !wouldBlock()) dead = true; break; } }
        size_t sent = 0; while (sent < out.size()) { int n = int(::send(s, reinterpret_cast<const char*>(out.data() + sent), std::min<size_t>(out.size() - sent, 1 << 20), SEND_FLAGS)); if (n > 0) sent += size_t(n); else { if (!wouldBlock()) dead = true; break; } }
        out.erase(out.begin(), out.begin() + long(sent)); this->sent += sent;
        if (now() - heard > SILENCE) dead = true;  // a PC that slept or lost Wi-Fi never says goodbye
    }
    // Messages that arrived before the connection closed are still read, so a refusal or a last state is not lost.
    bool next(Msg& t, Archive& a, uint32_t limit) {
        if (in.size() < 5) return false;
        uint32_t n; memcpy(&n, in.data(), 4); if (n < 1 || n > limit) { dead = true; in.clear(); return false; }
        if (in.size() < 4 + size_t(n)) return false;
        t = Msg(in[4]); a = {}; a.reading = true; a.buf.assign(in.begin() + 5, in.begin() + 4 + long(n)); in.erase(in.begin(), in.begin() + 4 + long(n));
        return true;
    }
};

Net::Net() : listener(intptr_t(NO_SOCK)), answers(intptr_t(NO_SOCK)) {
#ifdef _WIN32
    WSADATA d; WSAStartup(MAKEWORD(2, 2), &d);
#endif
}
Net::~Net() {
    stop();
#ifdef _WIN32
    WSACleanup();
#endif
}
void Net::stop() {
    peers.clear();
    if (listener != intptr_t(NO_SOCK)) closeSock(Sock(listener)); listener = intptr_t(NO_SOCK);
    if (answers != intptr_t(NO_SOCK)) closeSock(Sock(answers)); answers = intptr_t(NO_SOCK);
    m = Mode::Off; mine = 0;
}
int Net::guests() const { int n = 0; for (auto& p : peers) n += p->player >= 0; return n; }
uint64_t Net::bytesSent() const { uint64_t n = 0; for (auto& p : peers) n += p->sent; return n; }

static Sock udp(uint16_t port) {
    Sock s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(port); if (s == NO_SOCK) return s;
    if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a)) { closeSock(s); return NO_SOCK; }
    nonBlocking(s); int yes = 1; setsockopt(s, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<char*>(&yes), sizeof yes);
#ifdef _WIN32
    BOOL off = FALSE; DWORD got; WSAIoctl(s, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, nullptr, 0, &got, nullptr, nullptr);  // SIO_UDP_CONNRESET: a PC without the game is not an error
#endif
    return s;
}

bool Net::host(std::string& err) {
    stop(); Sock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(NET_PORT); a.sin_addr.s_addr = INADDR_ANY;
    if (s == NO_SOCK) { err = "Port 27431 is already in use"; return false; }
    int again = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<char*>(&again), sizeof again);
    if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) || listen(s, 16)) { closeSock(s); err = "Port 27431 is already in use"; return false; }
    tune(s); listener = intptr_t(s); answers = intptr_t(udp(NET_PORT)); if (answers == intptr_t(NO_SOCK)) { stop(); err = "Port 27431 is already in use"; return false; }
    id = uint64_t(now() * 1e9) ^ processTag() << 40; wallT = -10; m = Mode::Host; return true;
}

// Tells anyone who asks which shop this is.
void Net::answer(const World& w) {
    for (int k = 0; k < 64; k++) {
        uint8_t b[64]; sockaddr_in from{}; AddrLen len = sizeof from; int n = int(recvfrom(Sock(answers), reinterpret_cast<char*>(b), sizeof b, 0, reinterpret_cast<sockaddr*>(&from), &len)); if (n < 0) { if (wouldBlock()) break; continue; }
        Archive q; q.reading = true; q.buf.assign(b, b + n); uint32_t magic = 0, nonce = 0; q.all(magic, nonce); if (q.bad || magic != ASK) continue;
        Archive a; uint32_t r = REPLY, sv = SAVE_VERSION; std::string shop = w.shopName, name = w.players[0].name; int day = w.day; uint8_t count = 0; for (auto& p : w.players) count += p.active; bool open = w.open;
        a.all(r, nonce, id, sv, shop, name, day, count, open); sendto(Sock(answers), reinterpret_cast<const char*>(a.buf.data()), int(a.buf.size()), 0, reinterpret_cast<sockaddr*>(&from), len);
    }
}

bool Net::join(const Room& room, const std::string& name, uint8_t look, std::string& err) {
    stop(); why.clear(); Sock s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); if (s == NO_SOCK) { err = "The system wouldn't open a connection"; return false; }
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(NET_PORT); a.sin_addr.s_addr = room.address; tune(s); connect(s, reinterpret_cast<sockaddr*>(&a), sizeof a);
    auto p = std::make_unique<Peer>(); p->s = s; p->connecting = true; Archive o; uint32_t v = HELLO, sv = SAVE_VERSION; std::string n = name; o.all(v, sv, n, look); p->queue(M_HELLO, o); peers.push_back(std::move(p)); m = Mode::Guest; mine = -1;
    return true;
}

void Net::hostPoll(World& w) {
    if (m != Mode::Host) return;
    answer(w);
    for (Sock s; (s = accept(Sock(listener), nullptr, nullptr)) != NO_SOCK;) { tune(s); auto p = std::make_unique<Peer>(); p->s = s; if (peers.size() < size_t(MAX_PLAYERS) + 4) peers.push_back(std::move(p)); }
    for (auto& p : peers) {
        p->pump(); Msg t; Archive a;
        while (p->next(t, a, MAX_FROM_GUEST)) {
            if (t == M_HELLO && p->player < 0) {
                uint32_t v = 0, sv = 0; std::string n; uint8_t look = 0; a.all(v, sv, n, look); auto refuse = [&](std::string t) { Archive o; o.io(t); p->queue(M_REFUSED, o); p->pump(); p->dead = true; };
                if (a.bad || v != HELLO) { p->dead = true; break; } if (sv != SAVE_VERSION) { refuse("That shop runs a different version of the game"); break; }
                for (int k = 1; k < MAX_PLAYERS; k++) if (!w.players[size_t(k)].active) { p->player = k; break; }
                if (p->player < 0) { refuse("That shop is full"); break; }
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
    Archive state; w.io(state);
    for (auto& p : peers) if (p->player >= 0) {
        p->owed.insert(p->owed.end(), ev.begin(), ev.end()); if (p->owed.size() > 500) p->owed.erase(p->owed.begin(), p->owed.end() - 500);
        p->pump(); if (!p->out.empty()) continue;  // on slow Wi-Fi, skip to the newest state rather than fall further behind
        Archive a = state; a.io(p->owed); p->owed.clear(); p->queue(M_STATE, a); p->pump();
    }
}
void Net::send(const Cmd& c) { if (m != Mode::Guest || peers.empty()) return; Archive a; Cmd k = c; k.io(a); peers[0]->queue(M_CMD, a); }

bool Net::guestPoll(World& w, std::vector<Event>& ev) {
    if (m != Mode::Guest || peers.empty()) return false;
    Peer& p = *peers[0]; p.pump(); Msg t; Archive a;
    while (p.next(t, a, MAX_FROM_HOST)) {
        if (t == M_WELCOME) { int8_t id = 0; a.all(id); if (id < 1 || id >= MAX_PLAYERS) return false; mine = id; }
        else if (t == M_REFUSED) { a.io(why); return false; }
        else if (t == M_STATE) { World n = w; n.io(a); std::vector<Event> e; a.io(e); if (a.bad) return false; w = std::move(n); ev.insert(ev.end(), e.begin(), e.end()); }
    }
    if (p.dead) why = p.connecting ? "That shop didn't answer. Its PC may be blocking the game." : now() - p.heard > SILENCE ? "Lost the connection to the shop" : "The host closed the shop";
    return !p.dead;
}

// ---------------------------------------------------------------- finding shops

RoomFinder::RoomFinder() : sock(intptr_t(NO_SOCK)) {}
RoomFinder::~RoomFinder() { stop(); }
void RoomFinder::stop() { if (sock != intptr_t(NO_SOCK)) closeSock(Sock(sock)); sock = intptr_t(NO_SOCK); found.clear(); }
double RoomFinder::searching() const { return sock == intptr_t(NO_SOCK) ? 0 : now() - began; }

// One question to each network the PC is on: a plain broadcast leaves through a single adapter, which may be a VPN.
// Some Wi-Fi boxes drop broadcasts, so `everyone` also asks each neighbour on small private networks.
void RoomFinder::ask(bool everyone) {
    Archive q; uint32_t magic = ASK; q.all(magic, nonce);
    auto to = [&](uint32_t ip) { sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(NET_PORT); a.sin_addr.s_addr = htonl(ip); sendto(Sock(sock), reinterpret_cast<const char*>(q.buf.data()), int(q.buf.size()), 0, reinterpret_cast<sockaddr*>(&a), sizeof a); };
    auto each = [&](uint32_t ip, int bits) {
        if (bits < 8 || bits > 30) return;
        uint32_t host = 0xFFFFFFFFu >> bits; to(ip | host);
        bool home = ip >> 24 == 10 || ip >> 20 == 0xAC1 || ip >> 16 == 0xC0A8; if (everyone && home && bits >= 24) for (uint32_t k = 1; k < host; k++) to((ip & ~host) | k);
    };
    to(INADDR_LOOPBACK); to(INADDR_BROADCAST);
#ifdef _WIN32
    ULONG size = 32 * 1024; std::vector<uint8_t> mem; ULONG r; do { mem.resize(size); r = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr, reinterpret_cast<IP_ADAPTER_ADDRESSES*>(mem.data()), &size); } while (r == ERROR_BUFFER_OVERFLOW);
    if (r != NO_ERROR) return;
    for (auto* ad = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(mem.data()); ad; ad = ad->Next) {
        if (ad->OperStatus != IfOperStatusUp || ad->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (auto* u = ad->FirstUnicastAddress; u; u = u->Next) each(ntohl(reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr)->sin_addr.s_addr), u->OnLinkPrefixLength);
    }
#else
    // getifaddrs is Android 7 and later, so it is looked up at run time; older phones ask only the broadcast address
    using GetIfAddrs = int (*)(ifaddrs**); using FreeIfAddrs = void (*)(ifaddrs*);
    auto getifaddrs_ = reinterpret_cast<GetIfAddrs>(dlsym(RTLD_DEFAULT, "getifaddrs"));
    auto freeifaddrs_ = reinterpret_cast<FreeIfAddrs>(dlsym(RTLD_DEFAULT, "freeifaddrs"));
    ifaddrs* list = nullptr; if (!getifaddrs_ || getifaddrs_(&list) != 0) return;
    for (auto* a = list; a; a = a->ifa_next) {
        if (!a->ifa_addr || !a->ifa_netmask || a->ifa_addr->sa_family != AF_INET || !(a->ifa_flags & IFF_UP) || (a->ifa_flags & IFF_LOOPBACK)) continue;
        uint32_t ip = ntohl(reinterpret_cast<sockaddr_in*>(a->ifa_addr)->sin_addr.s_addr), mask = ntohl(reinterpret_cast<sockaddr_in*>(a->ifa_netmask)->sin_addr.s_addr);
        each(ip, __builtin_popcount(mask));
    }
    freeifaddrs_(list);
#endif
}

void RoomFinder::poll() {
    double t = now();
    if (sock == intptr_t(NO_SOCK)) { sock = intptr_t(udp(0)); if (sock == intptr_t(NO_SOCK)) return; found.clear(); began = t; asked = -10; swept = t - 7; nonce = uint32_t(t * 1000) * 2654435761u ^ uint32_t(processTag()); }
    if (t - asked > 1) { asked = t; bool everyone = found.empty() && t - swept > 10; if (everyone) swept = t; ask(everyone); }
    for (int k = 0; k < 256; k++) {
        uint8_t b[512]; sockaddr_in from{}; AddrLen len = sizeof from; int n = int(recvfrom(Sock(sock), reinterpret_cast<char*>(b), sizeof b, 0, reinterpret_cast<sockaddr*>(&from), &len)); if (n < 0) { if (wouldBlock()) break; continue; }
        Archive a; a.reading = true; a.buf.assign(b, b + n); uint32_t magic = 0, echo = 0, sv = 0; uint8_t count = 0; Room r; a.all(magic, echo, r.id, sv); if (a.bad || magic != REPLY || echo != nonce) continue;
        a.all(r.shop, r.host, r.day, count, r.open); if (a.bad) continue;
        auto tidy = [](std::string& s, size_t most) { std::erase_if(s, [](char c) { return c < 32 || c > 126; }); s.resize(std::min(s.size(), most)); }; tidy(r.shop, 18); tidy(r.host, 16);
        r.players = count; r.compatible = sv == SAVE_VERSION; r.address = from.sin_addr.s_addr; r.seen = t;
        auto it = std::find_if(found.begin(), found.end(), [&](const Room& o) { return o.id == r.id; });
        if (it == found.end()) { if (found.size() < 32) found.push_back(r); } else { r.address = it->address; *it = r; }  // a PC on two networks answers twice
    }
    std::erase_if(found, [&](const Room& r) { return t - r.seen > ROOM_LIFE; });
}

// ---------------------------------------------------------------- Windows Firewall

#ifdef _WIN32
static std::wstring program() { wchar_t p[MAX_PATH] = {}; GetModuleFileNameW(nullptr, p, MAX_PATH); return p; }
static bool portsShut() {
    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); INetFwMgr* fw = nullptr; bool shut = false;
    if (SUCCEEDED(CoCreateInstance(__uuidof(NetFwMgr), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwMgr), reinterpret_cast<void**>(&fw)))) {
        BSTR exe = SysAllocString(program().c_str());
        for (auto kind : {NET_FW_IP_PROTOCOL_TCP, NET_FW_IP_PROTOCOL_UDP}) { VARIANT ok, some; VariantInit(&ok); VariantInit(&some); if (SUCCEEDED(fw->IsPortAllowed(exe, NET_FW_IP_VERSION_V4, NET_PORT, nullptr, kind, &ok, &some)) && ok.vt == VT_BOOL && ok.boolVal == VARIANT_FALSE) shut = true; }
        SysFreeString(exe); fw->Release();
    }
    if (SUCCEEDED(co)) CoUninitialize(); return shut;
}
bool Net::blocked() {  // the check takes a moment, so it runs beside the game
    if (wall.valid()) { if (wall.wait_for(std::chrono::seconds(0)) == std::future_status::ready) walled = wall.get(); }
    else if (now() - wallT > 2) { wallT = now(); wall = std::async(std::launch::async, portsShut); }
    return walled;
}
// Replaces any "block" rule for this copy of the game with one that lets in PCs on the same network only.
bool Net::unblock() {
    wchar_t sys[MAX_PATH] = {}; GetSystemDirectoryW(sys, MAX_PATH); std::wstring exe = L"\"" + program() + L"\"", net = L"\"" + std::wstring(sys) + L"\\netsh.exe\" advfirewall firewall ", cmd = std::wstring(sys) + L"\\cmd.exe";
    std::wstring args = L"/s /c \"" + net + L"delete rule name=all dir=in program=" + exe + L" & " + net + L"add rule name=Saltmarket dir=in action=allow profile=any remoteip=localsubnet program=" + exe + L"\"";
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"runas", cmd.c_str(), args.c_str(), sys, SW_HIDE)) > 32;
}
#else
// Phones and Linux have no firewall prompt to answer.
bool Net::blocked() { return false; }
bool Net::unblock() { return false; }
#endif
