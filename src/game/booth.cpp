// B2B: two players, one record, each on a side. The link carries hands and words; this decides what they mean.
#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "build_stamp.h"
#include "game/game.h"
#include "game/platform.h"

namespace rv {

using net::State;
using sim::Ev;
using sim::Phase;
namespace S = snd;

namespace {

enum Kind : u8 { wStart = 1, wCrate, wResumeAsk, wResumeAt, wHash, wWant, wState };

u32 buildNumber() {  // both must run the very same rules
    u32 h = 2166136261u;
    for (const char* c = RV_VERSION " " RV_COMMIT; *c; ++c) h = (h ^ u8(*c)) * 16777619u;
    return h ^ u32(sizeof(sim::World));
}

void number(u32 ip, char* out, size_t n) { std::snprintf(out, n, "%03u %03u", (ip >> 8) & 255, ip & 255); }

}  // namespace

// ---- Coming together, and apart ------------------------------------------------------------------------------------------------------

void Game::leaveBooth(const char* why) {
    link_.close();
    was_ = State::Off;
    platform::wifi(false);
    startDue_ = false, resumeAt_ = 0, keypad_ = false;
    if (two_) {  // the record plays on for whoever is left
        two_ = false;
        other().here = false;
        if (braked_) braked_ = false;
        if (screen_ == Screen::Play) audio_.speed(1, 0.3f), speed_ = 1;
        if (why) say(why, "PLAY ON", 2.4f);
    }
}

void Game::boothPump(float) {
    if (link_.state() == State::Off) return;
    if (const double t = nowSeconds(); pumpAt_ > 0) longest_ = maxv(longest_, float(t - pumpAt_)), pumpAt_ = t;
    else pumpAt_ = t;
    if (args_.netFreeze > 0 && two_ && !link_.isHost() && w_->tick > 2400) {
        RV_LOG("net: standing still for %d ms", args_.netFreeze);
        SDL_Delay(u32(args_.netFreeze)), args_.netFreeze = 0;
    }
    const double now = nowSeconds();
    if (args_.netLag > 0) {
        if (now < lagAt_) return;
        lagAt_ = now + 0.001 * double(args_.netLag) * double(0.3f + 1.4f * rng_.f());
    }
    link_.pump(now);
    net::Word w;
    while (link_.hear(w)) boothWord(w);
    const State s = link_.state();
    if (s != was_) {
        const State from = was_;
        was_ = s;
        if (s == State::Together) {
            audio_.shot(S::CheerL, 0.5f), audio_.shot(S::Scratch2, 0.4f);
            if (save_.haptics) platform::haptic(3);
            stageN_ = 0, keypad_ = false;
            crateAt_ = save_.last, crate_ = float(crateAt_), toldCrate_ = -1;
            go(Screen::Crate);
            if (args_.net[0] && link_.isHost()) sendStart(clampv(args_.record, 0, 9), true);
        } else if (s == State::Lost && from == State::Together) {
            const char* why = link_.trouble();
            const bool on = two_;
            leaveBooth(why);
            if (!on) go(Screen::Title);
        }
    }
    if (s == State::Together && link_.isHost() && screen_ == Screen::Crate && toldCrate_ != crateAt_ * 2 + crateSide_) {
        toldCrate_ = crateAt_ * 2 + crateSide_;
        const u8 c[2] = {u8(crateAt_), u8(crateSide_)};
        link_.say(wCrate, c, 2);
    }
    if (two_ && screen_ == Screen::Play && now > noteAt_) {  // for the log: how well it goes
        double his = clock_;
        link_.hostBeat(now, his);
        if (noteAt_ > 0) RV_LOG("net: step %lld, hands %d ahead, ping %.0f ms, %.0f ms off the host's beat, stalls %d, repairs %d, checks %d; silent %.0f ms, frame %.0f ms", (long long)w_->tick,
                                link_.ahead(), double(link_.ping()) * 1000, (his - clock_) / double(m_.bpm) * 60000, stalls_, repairs_, checks_, double(link_.silence()) * 1000, double(longest_) * 1000);
        noteAt_ = now + 5, longest_ = 0;
    }
    if (startDue_ && link_.common(now) >= start_.at) beginTogether();
    if (resumeAt_ > 0 && link_.common(now) >= resumeAt_) {
        resumeAt_ = 0;
        if (screen_ == Screen::Pause) go(Screen::Play);
    }
}

void Game::boothWord(const net::Word& w) {
    switch (w.kind) {
        case wStart:
            if (w.n != sizeof start_ || link_.isHost()) return;
            std::memcpy(static_cast<void*>(&start_), w.data, sizeof start_);
            startDue_ = true;
            return;
        case wCrate:
            if (w.n != 2 || link_.isHost()) return;
            crateAt_ = minv(int(w.data[0]), 9);
            if (screen_ != Screen::Crate && screen_ != Screen::Settings) go(Screen::Crate);  // the host went back to choose
            return;
        case wResumeAsk:
            if (link_.isHost()) tap(20);
            return;
        case wResumeAt:
            if (w.n == sizeof resumeAt_) std::memcpy(&resumeAt_, w.data, sizeof resumeAt_);
            return;
        case wHash: {
            net::StepHash h;
            if (w.n != sizeof h) return;
            std::memcpy(&h, w.data, sizeof h);
            hisHash_[(h.step / 240) & 15] = h;
            compare(int((h.step / 240) & 15));
            return;
        }
        case wWant: {  // the guest's world went another way: here is mine
            if (!two_ || !link_.isHost()) return;
            RV_WARN("net: sending the world again, step %lld, %zu bytes", (long long)w_->tick, kState);
            link_.say(wState, static_cast<const void*>(w_), u32(kState));
            return;
        }
        case wState:
            if (w.n != kState || !two_ || link_.isHost()) return;
            std::memcpy(static_cast<void*>(w_), w.data, kState);
            w_->evs = 0;
            link_.at(w_->tick);
            for (net::StepHash& h : hisHash_) h = {};
            ++repairs_;
            eye_.settle(mine().side, w_->dropping);
            flipAhead_ = false;
            return;
        default: return;
    }
}

// Every two seconds both sides compare notes.
void Game::compare(int k) {
    if (link_.isHost() || !two_ || hash_[k].step == 0 || hash_[k].step != hisHash_[k].step) return;
    ++checks_;
    if (hash_[k].hash == hisHash_[k].hash) return;
    RV_WARN("net: the worlds differ at step %lld", (long long)hash_[k].step);
    hisHash_[k] = {};
    link_.say(wWant);
}

// ---- A record together -----------------------------------------------------------------------------------------------------------------

void Game::sendStart(int rec, bool fresh) {
    if (!link_.isHost() || startDue_) return;
    if (fresh) {
        atStart_[0] = atStart_[1] = sim::Player{};
        stageN_ = 0;
        if (rec > 0) packBag(rec);
        if (save_.level == 0) atStart_[0].cellsMax = maxv(atStart_[0].cellsMax, 7), atStart_[0].cells = atStart_[0].cellsMax;
        atStart_[1] = atStart_[0];
    }
    start_ = StartWord{};
    start_.setup = setupFor(rec, sim::Mode::Set);
    start_.setup.players = 2;
    start_.carry[0] = atStart_[0], start_.carry[1] = atStart_[1];
    start_.stage = stageN_, start_.fresh = fresh;
    start_.at = link_.common(nowSeconds()) + 1.0;
    link_.say(wStart, &start_, sizeof start_);
    startDue_ = true;
}

void Game::beginTogether() {
    startDue_ = false;
    two_ = true, me_ = link_.me(), mode_ = sim::Mode::Set, stageN_ = start_.stage;
    atStart_[0] = start_.carry[0], atStart_[1] = start_.carry[1];
    ++save_.plays;
    w_->begin(start_.setup, start_.carry, 2, 0);
    recordFrom_ = total();
    link_.beginRun();
    for (net::StepHash& h : hash_) h = {};
    for (net::StepHash& h : hisHash_) h = {};
    botFlip_ = 0;
    openRecord(start_.setup.record, me_, "BACK TO BACK");
}

void Game::stepTogether(float dt, DrawList& d) {
    bool waits = false;
    for (int guard = 0;;) {
        // The hands work some steps ahead of the world, so that they reach the other side in time.
        while (link_.mine() < w_->tick + link_.ahead()) {
            sim::In in;
            if (botPlays_) {
                in = bot_.play(*w_, me_);
                if (in.flip && link_.mine() < botFlip_) in.flip = false;
                if (in.flip) botFlip_ = link_.mine() + link_.ahead() + 40;
            } else {
                in = hands();
            }
            if (in.flip) {  // judged by the finger, and seen at once
                const float ph = float(fract(clock_));
                in.mix = minv(ph, 1 - ph) / w_->dBeat * sim::kDt < sim::kMixWindow;
                if (!flipAhead_ && !w_->building && mine().flipWait <= float(link_.ahead()) * w_->dBeat && !mine().down) {
                    flipAhead_ = true;
                    const int to = mine().side ^ 1;
                    sim::Player q = mine();
                    ahead(q);
                    eye_.turn(q.pos, to);
                    audio_.side(to);
                    audio_.shot(S::Whoosh, 0.8f, 0, to ? 2.0f : -2.0f), audio_.shot(in.mix ? S::Scratch2 : S::Scratch1, in.mix ? 0.42f : 0.28f);
                    if (save_.haptics) platform::haptic(3);
                }
            }
            in.pause = pauseAsk_, pauseAsk_ = false;
            link_.put(in);
        }
        if (w_->beat + double(w_->dBeat) > clock_ || guard++ >= 14) break;
        const i64 s = w_->tick + 1;
        if (!link_.ready(s)) {
            waits = true;
            break;
        }
        const sim::In in[2] = {link_.get(s, 0), link_.get(s, 1)};
        w_->step(in);
        if (args_.netWrong > 0 && !link_.isHost() && w_->tick % args_.netWrong == 0) w_->p[0].pos.x += 0.01f;
        link_.at(w_->tick);
        events(d);
        if (w_->tick % 240 == 0) {
            const int k = int((w_->tick / 240) & 15);
            hash_[k] = {w_->tick, w_->hash()};
            if (link_.isHost()) link_.say(wHash, &hash_[k], sizeof hash_[k]);
            compare(k);
        }
        if (in[0].pause || in[1].pause) {
            go(Screen::Pause);
            return;
        }
    }
    // The other side is silent for a while: the record brakes, and runs on when it is back.
    stall_ = waits ? stall_ + dt : 0;
    stalls_ += waits;
    if (stall_ > 0.30f && !braked_) braked_ = true, audio_.speed(0, 0.25f);
    if (!waits && braked_) braked_ = false, speedNow_ = 1, audio_.speed(1, 0.25f);
}

// The steps this side's hands have taken and the world has not: where the ship already is, for its own pilot.
void Game::ahead(sim::Player& q) const {
    for (i64 s = w_->tick + 1; s <= link_.mine(); ++s) w_->glide(q, link_.get(s, me_).move);
}

// The guest's music leans toward the host's: by half a percent, which nobody hears; harder while a record starts or when far off.
void Game::followHost(double now) {
    double his;
    if (now < speedAt_ || braked_ || screen_ != Screen::Play || !link_.hostBeat(now, his)) return;
    speedAt_ = now + 0.12;
    const double off = his - clock_;
    if (std::fabs(off) > 3) {
        RV_LOG("net: %.2f beats apart, jumping", off);
        audio_.play(rec_ + 1, his + 0.05, lvl_, eye_.side.side);
        clock_ = his;
        speedNow_ = 1;
        return;
    }
    const float most = camT_ < 3 || std::fabs(off) > 0.15 ? 0.030f : 0.006f, v = 1 + clampv(float(off) * 0.10f, -most, most);
    if (std::fabs(v - speedNow_) > 0.0004f) speedNow_ = v, audio_.speed(v, 0.1f);
}

// ---- The screens ----------------------------------------------------------------------------------------------------------------------------

bool Game::boothTap(int id) {
    if (id >= 200 && id < 206) {
        const net::Booth* b;
        const int n = link_.booths(&b);
        if (id - 200 < n) link_.join(b[id - 200].ip, b[id - 200].port);
        return true;
    }
    if (id >= 220 && id < 230) {
        const size_t n = std::strlen(code_);
        if (n < 6) code_[n] = char('0' + id - 220), code_[n + 1] = 0;
        if (std::strlen(code_) == 6) {
            int a = 0, b = 0;
            std::sscanf(code_, "%3d%3d", &a, &b);
            const u32 own = link_.ownIp();
            if (a < 256 && b < 256 && own) link_.join((own & 0xFFFF0000u) | u32(a << 8) | u32(b)), keypad_ = false;
            code_[0] = 0;
        }
        return true;
    }
    switch (id) {
        case 17:  // from the title
            go(Screen::Booth);
            platform::wifi(true);
            link_.look(buildNumber());
            return true;
        case 210: link_.host(buildNumber()); return true;
        case 211: keypad_ = true, code_[0] = 0; return true;
        case 212: keypad_ = false, link_.look(buildNumber()); return true;
        case 230:
            if (const size_t n = std::strlen(code_)) code_[n - 1] = 0;
            return true;
        default: return false;
    }
}

void Game::uiBooth() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp, cx = W * 0.5f;
    ui_.box(cx, H * 0.5f, W, H, 0, paper(0.42f));
    ui_.text("BACK TO BACK", cx, 46 * dp + env_.top, 24 * dp, kGroove, ink(1), {kMid, 0.03f});
    ui_.text("TWO DJS, ONE RECORD, EACH ON A SIDE", cx, 78 * dp + env_.top, 9.5f * dp, kText, ink(0.85f), {kMid, 0.26f});
    button(14, env_.left + 62 * dp, 34 * dp + env_.top, 88 * dp, 36 * dp, "BACK", 10 * dp, 0);
    const State s = link_.state();
    const float cw = minv((W - env_.left - env_.right - 80 * dp) * 0.5f, 340 * dp), y0 = H * 0.60f, ch = H * 0.52f;
    if (s == State::Hosting) {
        char n[16];
        number(link_.ownIp(), n, sizeof n);
        ui_.record(cx, H * 0.55f, H * 0.21f, float(clock_) * kTau / 8, eye_.side.side ? rgba(0xe9e4de) : rgba(0x0c0b14), accent(0), 0.36f, 0.1f, 0.8f);
        ui_.text(link_.ownIp() ? n : "NO WI-FI", cx, H * 0.55f, 34 * dp, kGroove, ink(1), {kMid, 0.04f, 0, 4 * dp, paper(0.9f)});
        ui_.text("YOUR BOOTH IS OPEN", cx, H * 0.55f - 44 * dp, 10 * dp, kText, ink(1), {kMid, 0.2f, 0, 2 * dp, paper(0.7f)});
        ui_.text("THE OTHER DJ PRESSES B2B ON THE SAME WI-FI", cx, H - env_.bottom - 74 * dp, 9.5f * dp, kText, ink(0.7f + 0.3f * std::sin(time_ * 3)), {kMid, 0.14f});
        button(212, cx, H - env_.bottom - 36 * dp, 150 * dp, 42 * dp, "CLOSE IT", 10 * dp, 0);
        return;
    }
    if (s == State::Joining) {
        ui_.arc(cx, H * 0.56f, 34 * dp, 0, 1, 4 * dp, ink(0.2f));
        ui_.arc(cx, H * 0.56f, 34 * dp, float(fract(double(time_) * 0.8)), float(fract(double(time_) * 0.8)) + 0.3f, 4 * dp, accent(1));
        ui_.text("KNOCKING", cx, H * 0.56f + 62 * dp, 12 * dp, kText, ink(1), {kMid, 0.3f});
        return;
    }
    if (keypad_) {
        char show[16];
        std::snprintf(show, sizeof show, "%-6s", code_);
        for (char& c : show)
            if (c == ' ') c = '-';
        char two[16];
        std::snprintf(two, sizeof two, "%.3s %.3s", show, show + 3);
        ui_.text(two, cx, H * 0.36f, 30 * dp, kGroove, ink(1), {kMid, 0.08f});
        for (int k = 0; k < 10; ++k) {
            char c[2] = {char('0' + k), 0};
            const int col = k == 0 ? 9 : k - 1;
            button(220 + k, cx + (float(col % 5) - 2) * 74 * dp, H * 0.56f + float(col / 5) * 62 * dp, 62 * dp, 52 * dp, c, 17 * dp, 0);
        }
        button(230, cx - 80 * dp, H - env_.bottom - 32 * dp, 130 * dp, 40 * dp, "DELETE", 10 * dp, 0);
        button(212, cx + 80 * dp, H - env_.bottom - 32 * dp, 130 * dp, 40 * dp, "CANCEL", 10 * dp, 0);
        return;
    }
    // Left: open one. Right: those nearby.
    const float lx = cx - cw * 0.5f - 12 * dp, rx = cx + cw * 0.5f + 12 * dp;
    ui_.box(lx, y0, cw, ch, 16 * dp, paper(0.55f), ink(0.35f), 1.3f * dp);
    ui_.box(rx, y0, cw, ch, 16 * dp, paper(0.55f), ink(0.35f), 1.3f * dp);
    ui_.text("YOU START", lx, y0 - ch * 0.5f + 28 * dp, 13 * dp, kGroove, ink(1));
    ui_.text("YOU PLAY SIDE A AND CHOOSE THE RECORDS", lx, y0 - ch * 0.5f + 54 * dp, 7.6f * dp, kText, ink(0.8f), {kMid, 0.10f});
    button(210, lx, y0 + ch * 0.12f, cw * 0.72f, 54 * dp, "OPEN A BOOTH", 14 * dp, 1);
    ui_.text("BOOTHS NEARBY", rx, y0 - ch * 0.5f + 28 * dp, 13 * dp, kGroove, ink(1));
    const net::Booth* b;
    const int n = link_.booths(&b);
    if (n == 0) ui_.text(link_.trouble()[0] ? link_.trouble() : "LISTENING...", rx, y0 - ch * 0.08f, 9.5f * dp, kText, ink(0.55f + 0.35f * std::sin(time_ * 3)), {kMid, 0.2f});
    for (int i = 0; i < minv(n, 2); ++i) {
        char t[32], num[16];
        number(b[i].ip, num, sizeof num);
        std::snprintf(t, sizeof t, b[i].fits ? "JOIN  %s" : "%s  OTHER VERSION", num);
        button(b[i].fits ? 200 + i : 199, rx, y0 - ch * 0.5f + 78 * dp + float(i) * 50 * dp, cw * 0.80f, 42 * dp, t, 11 * dp, b[i].fits ? 1 : 0);
    }
    button(211, rx, y0 + ch * 0.5f - 30 * dp, cw * 0.62f, 36 * dp, "ENTER ITS NUMBER", 9 * dp, 0);
    if (s == State::Lost) link_.look(buildNumber());
}

// Where is my partner, and how are they?
void Game::uiPartner() {
    const float W = float(env_.w), H = float(env_.h), dp = env_.dp;
    const sim::Player& o = other();
    if (!o.here) return;
    const char* name = me_ ? "DJ 1" : "DJ 2";
    const V4 col = o.down ? shownDanger() : accent(djAccent(recordLook(w_->setup.record).side[glass_], glass_, me_ ? 0 : 1));
    // A line under the score: cells and side.
    const float x = env_.left + 20 * dp, y = 76 * dp + env_.top;
    ui_.text(name, x, y, 8.5f * dp, kText, ink(1), {kLeft, 0.1f});
    for (int k = 0; k < o.cellsMax; ++k) ui_.box(x + 44 * dp + float(k) * 11 * dp, y, 7 * dp, 7 * dp, 3.5f * dp, k < o.cells && !o.down ? col : ink(0.15f), ink(0.6f), 1 * dp);
    ui_.text(o.down ? "DOWN" : (o.side ? "ON B" : "ON A"), x + 52 * dp + float(o.cellsMax) * 11 * dp, y, 8 * dp, kText, o.down ? col : ink(0.8f), {kLeft, 0.1f});
    // And where: a tag over the ship, or at the edge of the picture on the way to it.
    V2 at;
    const bool seen = onScreen(ground(o.pos, 2.2f), at);
    const float m = 46 * dp;
    if (seen && at.x > m && at.x < W - m && at.y > m && at.y < H - m) {
        ui_.text(name, at.x, at.y, 8 * dp, kText, ink(0.95f), {kMid, 0.1f, 0, 1.8f * dp, paper(0.7f)});
        if (o.down) ui_.text(mine().side == o.side ? "STAND BY THEM" : "FLIP TO THEM", at.x, at.y - 16 * dp, 9 * dp, kText, col, {kMid, 0.1f, 0, 2 * dp, paper(0.8f)});
        return;
    }
    const V2 c{W * 0.5f, H * 0.5f}, dir = norm(V2{at.x - c.x, at.y - c.y} * (seen ? 1.0f : -1.0f));
    const float k = minv((W * 0.5f - m - env_.left) / maxv(std::fabs(dir.x), 1e-3f), (H * 0.5f - m) / maxv(std::fabs(dir.y), 1e-3f));
    const V2 e = c + dir * k;
    ui_.box(e.x, e.y, 30 * dp, 30 * dp, 15 * dp, col, ink(1), 1.5f * dp);
    ui_.text(me_ ? "1" : "2", e.x, e.y, 11 * dp, kGroove, eye_.side.side ? rgba(0xffffff) : rgba(0x07060f));
}

bool Game::onScreen(V3 g, V2& px) const {
    const float dx = g.x - view_.at.x, dz = g.z - view_.at.z, dd = maxv(std::sqrt(dx * dx + dz * dz) - 5, 0.0f);
    g.y -= view_.bend * dd * dd;
    const V4 c = mul(viewProj(view_.eye, view_.at, view_.fov, float(env_.w) / float(maxv(env_.h, 1)), view_.shift), v4(g, 1));
    const float w = c.w < 0 ? minv(c.w, -0.01f) : maxv(c.w, 0.01f);
    px = {(c.x / w * 0.5f + 0.5f) * float(env_.w), (c.y / w * 0.5f + 0.5f) * float(env_.h)};
    return c.w > 0.5f;
}

}  // namespace rv
