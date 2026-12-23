#include "net/link.h"

#include <enet/enet.h>

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

namespace rv::net {

namespace {

enum Packet : u8 { kHands = 1, kPing = 2, kPong = 3, kWord = 4 };
#pragma pack(push, 1)
struct Beacon { char magic[4]; u32 protocol, build; u16 port; u8 open; };
struct Hands { u8 type, run; i32 first; u8 n; i32 have; i8 spare; };  // then n wires
struct Ping { u8 type; double t0; };
struct Pong { u8 type; double t0, host, beat; float bps; u8 rolls; };
#pragma pack(pop)

int g_users = 0;
bool netUp() { return g_users++ > 0 || enet_initialize() == 0; }
void netDown() {
    if (--g_users == 0) enet_deinitialize();
}
[[maybe_unused]] bool privateNet(u32 ip) { return (ip >> 24) == 10 || (ip >> 20) == 0xAC1 || (ip >> 16) == 0xC0A8 || (ip >> 16) == 0xA9FE; }

}  // namespace

u32 ownAddress(u32* cast, int& n) {
    n = 0;
    u32 best = 0;
#ifdef _WIN32
    // Which address would carry a packet out of here? (Nothing is sent.)
    SOCKET s = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in to{};
    to.sin_family = AF_INET, to.sin_port = htons(9), to.sin_addr.s_addr = htonl(0xC0A80101);
    sockaddr_in me{};
    int len = sizeof me;
    if (s != INVALID_SOCKET && connect(s, reinterpret_cast<sockaddr*>(&to), sizeof to) == 0 && getsockname(s, reinterpret_cast<sockaddr*>(&me), &len) == 0) best = ntohl(me.sin_addr.s_addr);
    if (s != INVALID_SOCKET) closesocket(s);
    if (best) cast[n++] = best | 0xFF;
#else
    ifaddrs* all = nullptr;
    if (getifaddrs(&all) != 0) return 0;
    int rank = 0;
    for (const ifaddrs* i = all; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !(i->ifa_flags & IFF_UP) || (i->ifa_flags & IFF_LOOPBACK)) continue;
        const u32 ip = ntohl(reinterpret_cast<const sockaddr_in*>(i->ifa_addr)->sin_addr.s_addr);
        if (!privateNet(ip) || !std::strncmp(i->ifa_name, "rmnet", 5) || !std::strncmp(i->ifa_name, "tun", 3)) continue;
        const u32 mask = i->ifa_netmask ? ntohl(reinterpret_cast<const sockaddr_in*>(i->ifa_netmask)->sin_addr.s_addr) : 0xFFFFFF00u;
        if (n < 4) cast[n++] = ip | ~mask;
        // Wi-Fi first, then a hotspot of our own, then anything.
        const int r = !std::strncmp(i->ifa_name, "wlan", 4) ? 3 : (std::strstr(i->ifa_name, "ap") ? 2 : 1);
        if (r > rank) rank = r, best = ip;
    }
    freeifaddrs(all);
#endif
    return best;
}

bool Link::host(u32 build) {
    close();
    if (!netUp()) return trouble_ = "NO NETWORK", false;
    up_ = true, build_ = build, host_ = true;
    own_ = ownAddress(cast_, casts_);
    ENetAddress a;
    a.host = ENET_HOST_ANY, a.port = kPort;
    net_ = enet_host_create(&a, 1, 3, 0, 0);
    if (!net_) return trouble_ = "THE BOOTH IS TAKEN", close(), false;
    sock_ = (long long)enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    if (sock_ != -1) enet_socket_set_option(ENetSocket(sock_), ENET_SOCKOPT_BROADCAST, 1), enet_socket_set_option(ENetSocket(sock_), ENET_SOCKOPT_NONBLOCK, 1);
    offset_ = 0, trouble_ = "", state_ = State::Hosting;
    nextBeacon_ = 0;
    return true;
}

bool Link::look(u32 build) {
    close();
    if (!netUp()) return trouble_ = "NO NETWORK", false;
    up_ = true, build_ = build, host_ = false, booths_ = 0;
    own_ = ownAddress(cast_, casts_);
    sock_ = (long long)enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
    if (sock_ != -1) {
        enet_socket_set_option(ENetSocket(sock_), ENET_SOCKOPT_REUSEADDR, 1), enet_socket_set_option(ENetSocket(sock_), ENET_SOCKOPT_NONBLOCK, 1);
        ENetAddress a;
        a.host = ENET_HOST_ANY, a.port = kBeaconPort;
        if (enet_socket_bind(ENetSocket(sock_), &a) < 0) RV_WARN("net: cannot listen for booths");
    }
    trouble_ = "", state_ = State::Looking;
    return true;
}

bool Link::join(u32 ip, u16 port) {
    if (state_ != State::Looking) return false;
    net_ = enet_host_create(nullptr, 1, 3, 0, 0);
    if (!net_) return trouble_ = "NO NETWORK", false;
    ENetAddress a;
    a.host = htonl(ip), a.port = port;
    peer_ = enet_host_connect(net_, &a, 3, build_);
    joinBy_ = 0;
    trouble_ = "", state_ = State::Joining;
    return peer_ != nullptr;
}

void Link::close() {
    if (held_) enet_packet_destroy(static_cast<ENetPacket*>(held_)), held_ = nullptr;
    while (qN_ > 0) enet_packet_destroy(static_cast<ENetPacket*>(queue_[qAt_])), qAt_ = (qAt_ + 1) % kWords, --qN_;
    if (net_) {
        if (peer_) enet_peer_disconnect_now(peer_, 0), enet_host_flush(net_);
        enet_host_destroy(net_);
    }
    net_ = nullptr, peer_ = nullptr;
    if (sock_ != -1) enet_socket_destroy(ENetSocket(sock_)), sock_ = -1;
    if (up_) netDown();
    up_ = false, state_ = State::Off, booths_ = 0, samples_ = 0, hisKnown_ = false, run_ = 0;
}

// ---- Calling out and listening ---------------------------------------------------------------------------------------------------------

void Link::beacon(double now) {
    if (now < nextBeacon_ || sock_ == -1) return;
    nextBeacon_ = now + 0.6;
    own_ = ownAddress(cast_, casts_);
    Beacon b{{'R', 'V', '2', 'B'}, kProtocol, build_, kPort, u8(state_ == State::Hosting)};
    ENetBuffer buf;
    buf.data = &b, buf.dataLength = sizeof b;
    for (int i = -2; i < casts_; ++i) {
        ENetAddress a;
        a.host = i == -2 ? htonl(0xFFFFFFFFu) : (i == -1 ? htonl(0x7F000001u) : htonl(cast_[i])), a.port = kBeaconPort;
        enet_socket_send(ENetSocket(sock_), &a, &buf, 1);
    }
}

void Link::listen(double now) {
    if (sock_ == -1) return;
    for (int k = 0; k < 16; ++k) {
        Beacon b{};
        ENetBuffer buf;
        buf.data = &b, buf.dataLength = sizeof b;
        ENetAddress from{};
        const int n = enet_socket_receive(ENetSocket(sock_), &from, &buf, 1);
        if (n <= 0) break;
        if (n != int(sizeof b) || std::memcmp(b.magic, "RV2B", 4)) continue;
        const u32 ip = ntohl(from.host);
        Booth* at = nullptr;
        for (int i = 0; i < booths_; ++i)
            if (booth_[i].ip == ip) at = &booth_[i];
        if (!at && booths_ < 6) at = &booth_[booths_++];
        if (at) *at = {ip, b.port, b.open ? now : -1.0, b.protocol == kProtocol && b.build == build_};
    }
    for (int i = 0; i < booths_;)
        if (now - booth_[i].seen > 3) booth_[i] = booth_[--booths_];
        else ++i;
}

// ---- A frame -------------------------------------------------------------------------------------------------------------------------------

void Link::send(u8 ch, const void* d, u32 n, bool sure) {
    if (!peer_) return;
    ENetPacket* p = enet_packet_create(d, n, sure ? u32(ENET_PACKET_FLAG_RELIABLE) : 0u);
    if (p && enet_peer_send(peer_, ch, p) < 0) enet_packet_destroy(p);
}

void Link::pump(double now) {
    if (state_ == State::Off) return;
    if (state_ == State::Hosting) beacon(now);
    if (state_ == State::Looking) listen(now);
    if (state_ == State::Joining) {
        if (joinBy_ == 0) joinBy_ = now + 5;
        if (now > joinBy_) {
            trouble_ = "NOBODY ANSWERED";
            state_ = State::Lost;
        }
    }
    if (!net_) return;
    if (state_ == State::Together) {
        if (now >= nextPing_ && !host_) {
            nextPing_ = now + (samples_ < 16 ? 0.06 : 0.2);
            const Ping p{kPing, now};
            send(2, &p, sizeof p, false);
        }
        // The hands: everything the other side has not confirmed, at most half a second.
        const i64 to = last_[me()], from = maxv(has_ + 1, to - 59);
        if (to >= from && now - sentAt_ > 0.004) {
            u8 b[sizeof(Hands) + 60 * sizeof(Wire)];
            Hands h{kHands, run_, i32(from), u8(to - from + 1), i32(last_[me() ^ 1]), i8(clampv(spare_, -100, 100))};
            std::memcpy(b, &h, sizeof h);
            for (i64 i = from; i <= to; ++i) std::memcpy(b + sizeof h + size_t(i - from) * sizeof(Wire), &wire_[me()][i & (kRing - 1)], sizeof(Wire));
            send(1, b, u32(sizeof h + size_t(to - from + 1) * sizeof(Wire)), false);
            sentAt_ = now;
        }
        // How far ahead our hands must work: enough that the other side never waits, no more.
        if (now > tuneAt_) {
            tuneAt_ = now + 0.5;
            if (toldSpare_ < 3) ahead_ = minv(ahead_ + clampv(4 - toldSpare_, 2, 12), 60), easy_ = 0;
            else if (toldSpare_ > 8 && toldSpare_ < 90 && ++easy_ >= 8) ahead_ = maxv(ahead_ - 1, 6), easy_ = 4;  // back slowly: an uneven link comes in waves
            spare_ = 99;
        }
    }
    ENetEvent e;
    while (net_ && enet_host_service(net_, &e, 0) > 0) {
        switch (e.type) {
            case ENET_EVENT_TYPE_CONNECT:
                if (host_ && e.data != build_) {
                    enet_peer_disconnect(e.peer, 1);
                    break;
                }
                peer_ = e.peer;
                enet_peer_timeout(peer_, 8, 2500, 6000);
                // ENet throws unreliable packets away when the trip gets longer, for up to half a minute. Ours are the hands: never.
                enet_peer_throttle_configure(peer_, 5000, ENET_PEER_PACKET_THROTTLE_SCALE, 0);
                state_ = State::Together;
                samples_ = 0, hisKnown_ = false, nextPing_ = 0, ahead_ = 12;
                RV_LOG("net: together (%s)", host_ ? "host" : "guest");
                break;
            case ENET_EVENT_TYPE_RECEIVE:
                if (e.packet->dataLength > 0 && e.packet->data[0] == kWord && qN_ < kWords) {
                    queue_[(qAt_ + qN_++) % kWords] = e.packet;
                    break;
                }
                got(e.packet->data, u32(e.packet->dataLength), e.channelID, now);
                enet_packet_destroy(e.packet);
                break;
            case ENET_EVENT_TYPE_DISCONNECT:
                if (state_ == State::Joining || (state_ == State::Together && e.data == 1)) trouble_ = e.data == 1 ? "ANOTHER VERSION OF THE GAME" : "NOBODY ANSWERED";
                else trouble_ = "THE OTHER DJ LEFT";
                peer_ = nullptr;
                state_ = State::Lost;
                RV_LOG("net: apart: %s", trouble_);
                break;
            default: break;
        }
    }
}

void Link::got(const u8* d, u32 n, u8, double now) {
    if (n < 1) return;
    if (d[0] == kHands && n >= sizeof(Hands)) {
        Hands h;
        std::memcpy(&h, d, sizeof h);
        if (h.run != run_ || n < sizeof h + size_t(h.n) * sizeof(Wire)) return;
        if (heardAt_ > 0) silence_ = maxv(silence_, float(now - heardAt_));
        heardAt_ = now;
        const int he = me() ^ 1;
        has_ = maxv(has_, i64(h.have));
        toldSpare_ = h.spare;
        for (int i = 0; i < h.n; ++i) {
            const i64 s = i64(h.first) + i;
            if (s != last_[he] + 1) continue;  // known already, or a gap (it comes again)
            if (s - step_ >= kRing - 4) break;
            std::memcpy(&wire_[he][s & (kRing - 1)], d + sizeof h + size_t(i) * sizeof(Wire), sizeof(Wire));
            last_[he] = s;
        }
        spare_ = minv(spare_, int(clampv(last_[he] - step_, i64(-100), i64(100))));
    } else if (d[0] == kPing && n == sizeof(Ping) && host_) {
        Ping p;
        std::memcpy(&p, d, sizeof p);
        const Pong q{kPong, p.t0, now, beat_, bps_, u8(rolls_)};
        send(2, &q, sizeof q, false);
    } else if (d[0] == kPong && n == sizeof(Pong) && !host_) {
        Pong q;
        std::memcpy(&q, d, sizeof q);
        const float r = float(now - q.t0);
        if (r < 0 || r > 2) return;
        sample_[samples_++ & 15] = {r, q.host - (q.t0 + now) * 0.5};
        // The quickest of the last trips is the honest one.
        const Sample* best = &sample_[0];
        for (int i = 1; i < minv(samples_, 16); ++i)
            if (sample_[i].rtt < best->rtt) best = &sample_[i];
        offset_ = samples_ < 4 ? best->off : offset_ + (best->off - offset_) * 0.2;
        rtt_ += (r - rtt_) * 0.1f;
        hisBeat_ = q.beat, hisAt_ = q.host, hisBps_ = q.bps, hisRolls_ = q.rolls, hisKnown_ = true;
    }
}

bool Link::hostBeat(double now, double& b) const {
    // (Old news is no news: after a silence the host may well have stopped to wait for us.)
    if (!hisKnown_ || !hisRolls_ || samples_ < 6 || common(now) - hisAt_ > 0.7) return false;
    b = hisBeat_ + (common(now) - hisAt_) * double(hisBps_);
    return true;
}

// ---- Words -----------------------------------------------------------------------------------------------------------------------------------

void Link::say(u8 kind, const void* d, u32 n) {
    if (!peer_) return;
    ENetPacket* p = enet_packet_create(nullptr, n + 2, ENET_PACKET_FLAG_RELIABLE);
    if (!p) return;
    p->data[0] = kWord, p->data[1] = kind;
    if (n) std::memcpy(p->data + 2, d, n);
    if (enet_peer_send(peer_, 0, p) < 0) enet_packet_destroy(p);
}
bool Link::hear(Word& w) {
    if (held_) enet_packet_destroy(static_cast<ENetPacket*>(held_)), held_ = nullptr;
    if (qN_ == 0) return false;
    ENetPacket* p = static_cast<ENetPacket*>(queue_[qAt_]);
    qAt_ = (qAt_ + 1) % kWords, --qN_;
    held_ = p;
    if (p->dataLength < 2) return hear(w);
    w.kind = p->data[1], w.n = u32(p->dataLength) - 2, w.data = p->data + 2;
    return true;
}

// ---- The hands ----------------------------------------------------------------------------------------------------------------------------------

Link::Wire Link::pack(const sim::In& in) {
    auto q = [](float v) { return i8(clampv(v, -1.0f, 1.0f) * 127.0f); };
    return {q(in.move.x), q(in.move.y), q(in.aim.x), q(in.aim.y), u8((in.flip ? 1 : 0) | (in.drop ? 2 : 0) | (in.pause ? 4 : 0) | (in.mix >= 0 ? 8 : 0) | (in.mix > 0 ? 16 : 0)), in.pick};
}
sim::In Link::get(i64 s, int who) const {
    const Wire& w = wire_[who][s & (kRing - 1)];
    sim::In in;
    in.move = {float(w.mx) / 127, float(w.my) / 127}, in.aim = {float(w.ax) / 127, float(w.ay) / 127};
    in.flip = w.flags & 1, in.drop = w.flags & 2, in.pause = w.flags & 4, in.mix = w.flags & 8 ? i8((w.flags >> 4) & 1) : i8(-1), in.pick = w.pick;
    return in;
}
void Link::beginRun() {
    last_[0] = last_[1] = has_ = step_ = 0;
    ++run_;
    heardAt_ = 0, silence_ = 0;
    spare_ = toldSpare_ = 99;
}
void Link::put(const sim::In& in) {
    const i64 s = ++last_[me()];
    wire_[me()][s & (kRing - 1)] = pack(in);
}

}  // namespace rv::net
