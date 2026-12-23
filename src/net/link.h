#pragma once
// Two players on one Wi-Fi. Both run the same world, step for step; what travels is only what their hands do, each step's input
// sent several times until the other side has it. The host's clock is the common one.
#include "sim/world.h"

struct _ENetHost;
struct _ENetPeer;

namespace rv::net {

constexpr u16 kPort = 47923, kBeaconPort = 47924;
constexpr u32 kProtocol = 1;

struct Booth {               // somebody's open booth, heard on the network
    u32 ip = 0;              // host byte order
    u16 port = 0;
    double seen = -1;
    bool fits = false;       // the same version of the game
};
struct Word {                // a message that must arrive: the game's own business
    u8 kind = 0;
    u32 n = 0;
    u8* data = nullptr;      // valid until the next hear()
};

struct StepHash { i64 step = 0; u64 hash = 0; };  // what a world was at a step

enum class State : u8 { Off, Hosting, Looking, Joining, Together, Lost };

class Link {
public:
    ~Link() { close(); }
    bool host(u32 build);             // opens a booth and calls it out
    bool look(u32 build);             // listens for booths
    bool join(u32 ip, u16 port = kPort);
    void close();
    void pump(double now);            // every frame
    State state() const { return state_; }
    bool isHost() const { return host_; }
    const char* trouble() const { return trouble_; }
    int booths(const Booth** out) const { return *out = booth_, booths_; }
    u32 ownIp() const { return own_; }
    float ping() const { return rtt_; }             // seconds, there and back
    double common(double now) const { return now + offset_; }  // the host's clock

    // ---- Words ----
    void say(u8 kind, const void* data = nullptr, u32 n = 0);
    bool hear(Word& w);

    // ---- The hands ----
    void beginRun();                                // before step 1 of a record
    void put(const sim::In& mine);                  // this side's next step
    i64 mine() const { return last_[me()]; }        // the last step put
    bool ready(i64 step) const { return step <= last_[0] && step <= last_[1]; }
    sim::In get(i64 step, int who) const;
    int me() const { return host_ ? 0 : 1; }
    int ahead() const { return ahead_; }            // steps between the hand and the world, as the network needs it
    void at(i64 step) { step_ = step; }             // where this side's world is
    float silence() { const float s = silence_; silence_ = 0; return s; }  // the other side's longest silence since last asked (seconds)
    // ---- The beat: the host tells where it hears the music ----
    void tellBeat(double beat, float bps, bool rolls) { beat_ = beat, bps_ = bps, rolls_ = rolls; }
    bool hostBeat(double now, double& beat) const;  // the guest: where the host is now

private:
    struct Wire { i8 mx, my, ax, ay; u8 flags; i8 pick; };
    static constexpr int kRing = 1024;
    void send(u8 channel, const void* d, u32 n, bool sure);
    void got(const u8* d, u32 n, u8 channel, double now);
    void beacon(double now);
    void listen(double now);
    static Wire pack(const sim::In& in);

    State state_ = State::Off;
    bool host_ = true, up_ = false;
    u32 build_ = 0, own_ = 0, cast_[4] = {};
    int casts_ = 0;
    const char* trouble_ = "";
    _ENetHost* net_ = nullptr;
    _ENetPeer* peer_ = nullptr;
    long long sock_ = -1;                           // the beacon's socket
    double nextBeacon_ = 0, nextPing_ = 0, joinBy_ = 0;
    Booth booth_[6];
    int booths_ = 0;
    Wire wire_[2][kRing] = {};
    i64 last_[2] = {0, 0}, has_ = 0, step_ = 0;     // has_: how much of ours the other side holds
    u8 run_ = 0;
    int ahead_ = 12, spare_ = 99, toldSpare_ = 99, easy_ = 0;
    double tuneAt_ = 0, sentAt_ = 0, heardAt_ = 0;
    float silence_ = 0;
    float rtt_ = 0.03f;
    double offset_ = 0;
    struct Sample { float rtt = 9; double off = 0; } sample_[16];
    int samples_ = 0;
    double beat_ = 0, hisBeat_ = 0, hisAt_ = 0;     // hisAt_: on the common clock
    float bps_ = 2, hisBps_ = 2;
    bool rolls_ = false, hisRolls_ = false, hisKnown_ = false;
    void* held_ = nullptr;                          // the packet of the word being read
    static constexpr int kWords = 32;
    void* queue_[kWords] = {};
    int qAt_ = 0, qN_ = 0;
};

u32 ownAddress(u32* broadcast, int& n);  // this device's address on the local network (host byte order), 0 when there is none

}  // namespace rv::net
