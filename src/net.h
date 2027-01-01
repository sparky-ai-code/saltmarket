// LAN co-op. Guests find open shops by asking the network, then join one over TCP.
// The host runs the shop; guests send commands and receive the whole state.
#pragma once
#include <cstdint>
#include <future>
#include <memory>
#include "world.h"

constexpr uint16_t NET_PORT = 27431;  // TCP for play, UDP for finding shops

struct Room { uint64_t id = 0; uint32_t address = 0; std::string shop, host; int day = 1, players = 1; bool open = false, compatible = true; double seen = 0; bool full() const { return players >= MAX_PLAYERS; } };

// Keeps a live list of the shops that are open to friends on every network this PC is on.
class RoomFinder {
  public:
    RoomFinder(); ~RoomFinder();
    RoomFinder(const RoomFinder&) = delete;
    void poll();   // call every frame while the list is on screen
    void stop();
    const std::vector<Room>& rooms() const { return found; }
    double searching() const;  // seconds since the search began
  private:
    void ask(bool everyone);
    intptr_t sock; std::vector<Room> found; double began = 0, asked = -10, swept = 0; uint32_t nonce = 0;
};

class Net {
  public:
    enum class Mode { Off, Host, Guest };
    Net(); ~Net();
    Net(const Net&) = delete;
    bool host(std::string& error);
    bool join(const Room& room, const std::string& name, uint8_t look, std::string& error);  // guestPoll reports how it went
    void stop();
    Mode mode() const { return m; }
    int me() const { return mine; }
    int guests() const;
    uint64_t bytesSent() const;  // bytes written to all guests so far, for tests and the log
    const std::string& ending() const { return why; }         // for the player, after guestPoll returns false
    bool blocked();                                           // Windows Firewall is keeping friends out of this copy of the game
    static bool unblock();                                    // asks Windows, which asks the player
    void hostPoll(World& w);                                  // accept guests, apply their commands
    void hostSend(World& w, const std::vector<Event>& ev);    // state plus the sounds and messages since last time
    void send(const Cmd& c);
    bool guestPoll(World& w, std::vector<Event>& ev);         // false when the connection has ended
  private:
    struct Peer; std::vector<std::unique_ptr<Peer>> peers; intptr_t listener, answers; Mode m = Mode::Off; int mine = 0; uint64_t id = 0; std::string why;
    std::future<bool> wall; bool walled = false; double wallT = -10; void answer(const World& w);
};
