// LAN co-op over TCP. The host runs the shop; guests send commands and receive the whole state.
#pragma once
#include <memory>
#include "world.h"

constexpr uint16_t NET_PORT = 27431;
class Net {
  public:
    enum class Mode { Off, Host, Guest };
    Net(); ~Net();
    Net(const Net&) = delete;
    bool host(std::string& error);
    bool join(const std::string& address, const std::string& name, uint8_t look, std::string& error);
    void stop();
    Mode mode() const { return m; }
    int me() const { return mine; }
    int guests() const;
    static std::string localAddress();
    void hostPoll(World& w);                                  // accept guests, apply their commands
    void hostSend(World& w, const std::vector<Event>& ev);    // state plus the sounds and messages since last time
    void send(const Cmd& c);
    bool guestPoll(World& w, std::vector<Event>& ev);         // false when the connection has ended
  private:
    struct Peer; std::vector<std::unique_ptr<Peer>> peers; uintptr_t listener; Mode m = Mode::Off; int mine = 0;
};
