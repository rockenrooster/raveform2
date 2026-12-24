#include "game/game.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game/platform.h"

namespace rv {

using sim::Ev;
using sim::Foe;
using sim::Phase;
namespace S = snd;

const char* certName(int c) {
    static const char* k[] = {"", "SILVER", "GOLD", "PLATINUM", "DIAMOND"};
    return k[clampv(c, 0, 4)];
}
// What the steady bot makes on each record (CLUB, never aiming; between a single record and one in a whole set, scripts\balance.ps1 prints both): GOLD is a little
// below that, PLATINUM wants a thumb that aims and flips in the mix, DIAMOND nearly twice as much. After a change to the rules: measure again.
i64 certScore(int rec, int c) {
    static const int kPar[10] = {22000000, 50000000, 100000000, 110000000, 145000000, 150000000, 235000000, 205000000, 175000000, 340000000};
    static const double k[] = {0, 0, 0.85, 1.35, 1.90};
    return i64(double(kPar[clampv(rec, 0, 9)]) * k[clampv(c, 0, 4)] / 100000 + 0.5) * 100000;
}

Content* makeGame() { return new Game(); }

Game::~Game() {
    delete w_;
    delete[] past_;
}

bool Game::init(const Args& a, const Env& e, const ModelPack&, const FontPack& f) {
    args_ = a, env_ = e;
    ui_.init(&f);
    if (!a.fresh) save_.load();
    w_ = new sim::World();
    past_ = new u8[kState * kPast];
    audio_.init(a.offscreen);
    if (a.film[0] || a.taught) save_.taught = ~0;  // a film explains nothing
    applyVolumes();
    rng_.reseed(a.seed >= 0 ? u64(a.seed) : u64(SDL_GetPerformanceCounter()), 5);
    botPlays_ = a.bot[0] != 0;
    bot_.skill = !std::strcmp(a.bot, "child") ? 0 : (!std::strcmp(a.bot, "new") ? -1 : 1);
    resize(e);
    if (!std::strcmp(a.scene, "play")) {  // straight into a record: tests, pictures, measurements
        startRecord(clampv(a.record, 0, 9), sim::Mode::Set, true, a.side == 1);
        giveCuts(a.cuts);
        if (a.at > 0 || a.phase[0]) fastForward(double(a.at), a.phase), giveCuts(std::strstr(a.cuts, "hype") ? "hype" : "");
        for (int k = 0; k < sim::kSingles; ++k) {  // singles play for a few bars only: they are given last (rainbow, slow_jam)
            char low[24];
            int n = 0;
            for (const char* c = sim::kSingle[k].name; *c && n < 23; ++c) low[n++] = *c == ' ' ? '_' : char(*c + 32);
            low[n] = 0;
            if (std::strstr(a.cuts, low)) w_->grant(me_, sim::Single(k));
        }
        openOn(a.screen);
        return true;
    }
    go(Screen::Title);
    crateAt_ = save_.last, crate_ = float(save_.last);
    preview(save_.last);
    openOn(a.screen);
    if (a.net[0]) {  // tests: two of these find each other and play
        tap(17);
        if (!std::strcmp(a.net, "host")) tap(210);
        int q[4];
        if (std::sscanf(a.net, "join:%d.%d.%d.%d", &q[0], &q[1], &q[2], &q[3]) == 4) link_.join(u32(q[0]) << 24 | u32(q[1]) << 16 | u32(q[2]) << 8 | u32(q[3]));
    }
    return true;
}

// ---- Tests and pictures ----------------------------------------------------------------------------------------------------------------------

void Game::giveCuts(const char* list) {
    sim::Player& q = mine();
    int n = 0;
    if (std::sscanf(list, "random:%d", &n) == 1) {
        for (int i = 0; i < n * 4 && n > 0; ++i) {
            const int c = rng_.i(sim::kCuts);
            if (q.cut[c] < sim::kCut[c].max) ++q.cut[c], --n;
        }
        return;
    }
    while (*list) {
        char name[32];
        int lv = 1, used = 0;
        if (std::sscanf(list, "%31[^:,]:%d%n", name, &lv, &used) < 2 && std::sscanf(list, "%31[^:,]%n", name, &used) < 1) return;
        for (char& ch : name)
            if (ch == '_') ch = ' ';  // hype_man
        if (!std::strcmp(name, "hype")) q.hype = 1;
        for (int m = 0; m < sim::kMashes; ++m)
            if (!SDL_strcasecmp(name, sim::kMash[m].name)) q.mash = u16(q.mash | 1 << m), q.cut[int(sim::kMash[m].a)] = q.cut[int(sim::kMash[m].b)] = 3;
        for (int c = 0; c < sim::kCuts; ++c)
            if (!SDL_strcasecmp(name, sim::kCut[c].name)) q.cut[c] = u8(clampv(lv, 0, int(sim::kCut[c].max)));
        list += used;
        while (*list == ',') ++list;
    }
}

void Game::fastForward(double to, const char* phase) {
    struct Named { const char* n; Phase p; };
    static const Named kNamed[] = {{"part1", Phase::Part1}, {"pick1", Phase::Pick1}, {"part2", Phase::Part2}, {"pick2", Phase::Pick2}, {"bossin", Phase::BossIn}, {"boss", Phase::Boss}, {"runout", Phase::RunOut}};
    const bool drop = !std::strcmp(phase, "drop"), dies = !std::strcmp(phase, "bossdead");
    Phase want = Phase::Over;
    for (const Named& n : kNamed)
        if (!std::strcmp(phase, n.n)) want = n.p;
    double from = -1;
    for (int guard = 0; guard < 120 * 60 * 12 && !w_->over; ++guard) {
        if (dies && w_->phase == Phase::Boss && !w_->boss.dead) w_->boss.hp = minv(w_->boss.hp, 20.0f);
        const bool there = dies ? w_->boss.dead : drop ? w_->dropping : (want == Phase::Over || w_->phase == want);
        if (there && from < 0) from = phase[0] ? w_->beat : 0;
        if (from >= 0 && w_->beat >= from + to) break;
        sim::In in[2];
        in[0] = bot_.play(*w_, 0);
        if (drop && w_->phase == Phase::Part2 && !w_->dropping && !w_->building) mine().hype = 1, in[0].drop = true;
        if (phase[0] && mine().cells < 3) mine().cells = mine().cellsMax;
        w_->evs = 0;
        w_->step(in);
        for (int i = 0; i < w_->evs; ++i)
            if (w_->ev[i].type == Ev::RewindUse) mine().cells = 3, mine().safe = 3;
    }
    w_->evs = 0;
    const bool rest = w_->phase == Phase::Pick1 || w_->phase == Phase::Pick2 || w_->phase == Phase::RunOut;
    audio_.muffle(20000, 0.01f), audio_.crackle(0.04f);
    playMusic(rec_, w_->beat, w_->dropping ? 4 : (rest ? 0 : 3), mine().side);
    eye_.settle(mine().side, w_->dropping);
    camT_ = 99, fade_ = 0, sayT_ = 99;
    camAt_ = camEye_ = {};
    scoreShown_ = double(mine().score), chainShown_ = double(mine().chain);
}

void Game::openOn(const char* n) {
    if (!n[0]) return;
    if (!std::strcmp(n, "crate")) go(Screen::Crate);
    if (!std::strcmp(n, "settings")) go(Screen::Settings);
    if (!std::strncmp(n, "booth", 5)) {
        tap(17);
        if (n[5] == '1') tap(210);
        if (n[5] == '2') tap(211), tap(220 + 0), tap(220 + 4), tap(220 + 3);
    }
    if (!std::strcmp(n, "pause")) go(Screen::Pause);
    if (!std::strcmp(n, "result")) finishRecord(true), go(Screen::Result);
    if (!std::strcmp(n, "over")) finishRecord(false), go(Screen::Over);
}

// The whole set by itself: title, crate, settings, ten records with pauses, results; a line a step.
void Game::flow() {
    if (args_.net[0]) flowAt_ = maxv(flowAt_, 10);
    if (guest()) return;
    if (flowAt_ == 0 && screen_ == Screen::Title && screenT_ > 1) tap(13), flowAt_ = 1;
    else if (flowAt_ == 1 && screenT_ > 1) tap(50), flowAt_ = 2, RV_LOG("flow: settings and back");
    else if (flowAt_ == 2 && screenT_ > 1) save_.plays = 1, tap(10), flowAt_ = 3;
    else if (flowAt_ == 3 && screenT_ > 1) crateAt_ = 2, flowAt_ = 4;
    else if (flowAt_ == 4 && screenT_ > 3) tap(12), crateAt_ = 0, flowAt_ = 5, RV_LOG("flow: the crate, heard record %d", heardRec_ + 1);
    else if (flowAt_ == 5 && screenT_ > 5) crateSide_ = 0, tap(16), flowAt_ = 6, RV_LOG("flow: listen");
    else if (flowAt_ == 6 && screenT_ > 6 && !w_->dropping && !w_->building) mine().hype = 1, flowAt_ = 7;
    else if (flowAt_ == 7 && screenT_ > 24) RV_LOG("flow: listened, side %d, drops %d", mine().side, mine().drops), go(Screen::Pause), flowAt_ = 8;
    else if (flowAt_ == 8 && screenT_ > 1) tap(22), flowAt_ = 9;
    else if (flowAt_ == 9 && screenT_ > 1) startRecord(maxv(0, args_.record), sim::Mode::Set, true), flowAt_ = 10;
    if (flowAt_ < 10) return;
    if (screen_ == Screen::Play && flowAt_ == 10 && w_->phase == Phase::Part2 && w_->beat - w_->start > 20) tap(3), flowAt_ = 11;
    else if (screen_ == Screen::Pause && screenT_ > 1.2f) tap(20);
    else if (screen_ == Screen::Result && screenT_ > 2) {
        RV_LOG("flow: record %d done: %s, %lld points, %d hits, %d of 10 screens fine", w_->setup.record + 1, certName(cert_), (long long)marked(), mine().hits - atStart_[0].hits, w_->setup.record + 1);
        flowAt_ = 10;
        if (w_->setup.record == 9) quit_ = true;
        else tap(30);
    } else if (screen_ == Screen::Over && screenT_ > 2) {
        RV_LOG("flow: record %d lost", w_->setup.record + 1);
        flowAt_ = 10;
        if (++flowFails_ > 12) quit_ = true;
        else tap(40);
    }
}

void Game::resize(const Env& e) {
    env_ = e;
    eye_.quality = e.tier == 0 ? 0.35f : (e.tier == 1 ? 0.6f : 1.0f);
}

void Game::applyVolumes() {
    const float m = float(args_.music >= 0 ? args_.music : save_.music) / 100, x = float(args_.effects >= 0 ? args_.effects : save_.effects) / 100;
    audio_.volumes(1, m * m, x * x * 0.84f);
}

// Even a small picture comes late: a step lighter, and remembered. (On a fast panel sixty clean frames beat a poorer picture.)
void Game::tooSlow() {
    if (save_.quality >= 0) return;
    if (env_.hz > 75 && env_.tier <= 1) platform::requestRefreshRate(60);
    else if (env_.tier > 0) wantTier_ = save_.autoTier = env_.tier - 1, save_.store();
}

void Game::report() {
    RV_LOG("RVBENCH {\"sound_load\":%.3f,\"sound_worst\":%.3f,\"delay_ms\":%.1f}", double(audio_.load()), double(audio_.worstMs()), double(latency_) * 1000);
#if defined(RV_DEV)
    char who[600];
    audio_.census(who, sizeof who);
    RV_LOG("RVBENCH {\"sound\":\"%s\"}", who);
#endif
}

int Game::wantTier() {
    const int t = wantTier_;
    wantTier_ = -1;
    return t;
}

void Game::background(bool away) {
    if (away) {
        if (screen_ == Screen::Play && !two_) go(Screen::Pause);
        save_.store();
    } else if (two_ && screen_ == Screen::Play) {
        pauseAsk_ = true;  // both stop, together
    }
}

// ---- Screens and records -------------------------------------------------------------------------------------------------------------

void Game::go(Screen s) {
    if (s == Screen::Settings) back_ = screen_;
    const Screen was = screen_;
    screen_ = s;
    screenT_ = 0;
    pressed_ = -1;
    move_.on = aim_.on = false;
    focus_ = 0;
    if (s == Screen::Pause) audio_.speed(0, 0.55f), audio_.shot(S::NeedleLift, 0.5f), speed_ = 0;
    if (s == Screen::Play && was == Screen::Pause) audio_.speed(1, 0.45f), speed_ = 1;
    if (s == Screen::Title || s == Screen::Crate || s == Screen::Booth) {
        if (was == Screen::Pause || was == Screen::Over || was == Screen::Result || was == Screen::Play) {
            audio_.speed(1, 0.01f), speed_ = 1;
            heardRec_ = -1;
            preview(s == Screen::Crate ? crateAt_ : save_.last);
        } else if (s == Screen::Crate) {
            crateSide_ = mine().side;  // the side that plays already
        }
        audio_.muffle(s != Screen::Crate ? 900.0f : 20000.0f, 0.6f);
        audio_.crowd(s == Screen::Title ? 0.05f : 0.02f);
    }
}

sim::Setup Game::setupFor(int rec, sim::Mode mode) const {
    sim::Setup st;
    st.record = rec, st.mode = mode, st.level = save_.level;
    st.seed = args_.seed >= 0 ? u64(args_.seed) : u64(const_cast<Rng&>(rng_).next());
    const S::Song& s = S::song(rec + 1);
    st.bpm = s.bpm;
    st.stage = stageN_;
    S::HookNote h[80];
    st.hooks = S::hookNotes(s, h, 80);
    for (int i = 0; i < st.hooks; ++i) st.hook[i] = {h[i].beat, h[i].midi, h[i].len};
    const S::Score sc = S::scoreOf(s);
    std::memcpy(st.tune, sc.tune, sizeof st.tune), std::memcpy(st.strong, sc.strong, sizeof st.strong), std::memcpy(st.kick, sc.kick, sizeof st.kick);
    return st;
}

void Game::playMusic(int rec, double from, int lv, int side) {
    audio_.play(rec + 1, from, lv, side);
    lvl_ = lv;
    clock_ = from;
    rolling_ = true;
    m_.bpm = S::song(rec + 1).bpm;
}

// The crate: a record is heard as soon as it is looked at.
void Game::preview(int rec) {
    if (heardRec_ == rec) return;
    heardRec_ = rec;
    stage_.start(rec);
    eye_.reset();
    calm_ = true;
    sim::Setup st = setupFor(rec, sim::Mode::Set);
    two_ = false, me_ = 0, eye_.me = 0;
    w_->begin(st, nullptr, 1, 0);  // behind the menus somebody plays
    mine().cut[int(sim::Cut::Harmony)] = 2, mine().cut[int(sim::Cut::Splash)] = 1;
    while (w_->phase == Phase::LeadIn) {
        sim::In in[2];
        w_->evs = 0;
        w_->step(in);
    }
    w_->phaseEnd = 1e12;
    playMusic(rec, w_->beat, 3, crateSide_);
    mine().side = u8(crateSide_);
    eye_.side.side = crateSide_;
}

// Straight to a later record: with what the player's own set carried there, else what a set would have brought.
void Game::packBag(int rec) {
    using sim::Cut;
    sim::Player& q = atStart_[0];
    int have = 0;
    for (int c = 0; c < sim::kCuts; ++c) have += int(save_.kit[rec] >> (2 * c)) & 3;
    if (have * 3 >= sim::cutsBy(rec) * 2) {
        for (int c = 0; c < sim::kCuts; ++c) q.cut[c] = u8((save_.kit[rec] >> (2 * c)) & 3);
        q.cellsMax = minv(q.cellsMax + q.cut[int(Cut::Headphones)], 8), q.cells = q.cellsMax, q.level = have;
        q.mash = u16((save_.kit[rec] >> 48) & ((1 << sim::kMashes) - 1));
    } else {
        w_->pack(q, sim::cutsBy(rec), rng_.next());
    }
}

void Game::startRecord(int rec, sim::Mode mode, bool fresh, int side) {
    rec_ = rec, mode_ = mode;
    if (fresh) {
        for (sim::Player& q : atStart_) q = sim::Player{};
        setScore_ = 0;
        stageN_ = 0;
        if (rec > 0 && !args_.cuts[0]) packBag(rec);
    }
    save_.last = mode == sim::Mode::After ? save_.last : rec;
    ++save_.plays;
    two_ = false, me_ = 0;
    w_->begin(setupFor(rec, mode), atStart_, 1, 0);
    mine().side = u8(side);
    if (save_.level == 0 && fresh) mine().cellsMax = maxv(mine().cellsMax, 7), mine().cells = mine().cellsMax;
    char after[32];
    std::snprintf(after, sizeof after, "AFTERHOURS  %d", stageN_ + 1);
    openRecord(rec, side, mode == sim::Mode::After ? after : (mode == sim::Mode::Listen ? "LISTEN" : nullptr));
}

// The world stands ready: lights, sound, the needle.
void Game::openRecord(int rec, int side, const char* sub) {
    rec_ = rec;
    stage_.start(rec);
    eye_.reset();
    eye_.me = me_;
    calm_ = true;
    eye_.side.side = side;
    pastN_ = 0;
    rewind_ = 0;
    flipAhead_ = false, stall_ = 0, braked_ = false, speedNow_ = 1;
    go(Screen::Play);
    heardRec_ = -1;
    audio_.speed(1, 0.01f), speed_ = 1;
    audio_.muffle(700, 0.01f);
    audio_.crackle(0.55f);
    audio_.crowd(0.035f);
    stage_.armUp = 1;
    playMusic(rec, 0, 0, side);
    listenAt_ = 0;
    camT_ = 0;
    fade_ = 1;
    scoreShown_ = double(mine().score), chainShown_ = double(mine().chain);
    say(S::song(rec + 1).title, sub, 3.4f, true);
}

// How much of the band plays in each part of a record.
void Game::levelFor(Phase ph) {
    const double bar = std::floor(clock_ / 4 + 1) * 4;
    switch (ph) {
        case Phase::Part1:
            audio_.level(1, w_->beat), audio_.level(1, bar);
            audio_.muffle(20000, 0.9f), audio_.crackle(0.04f);
            break;
        case Phase::Pick1:
        case Phase::Pick2: audio_.level(0, w_->beat), audio_.muffle(9000, 0.8f), audio_.shot(S::CheerS, 0.35f); break;  // the chords, and the player's own band over them
        case Phase::Part2: audio_.level(2, w_->beat), audio_.muffle(20000, 0.5f); break;
        case Phase::BossIn: audio_.level(1, w_->beat), audio_.muffle(1400, 0.4f), audio_.shot(S::SubDrop, 0.9f), audio_.shot(S::RevCym, 0.7f, 0, -5, w_->beat + 5); break;
        case Phase::Boss: audio_.level(3, w_->beat), audio_.muffle(20000, 0.2f), audio_.shot(S::Impact, 0.9f), audio_.shot(S::Roar, 0.35f); break;
        case Phase::RunOut: audio_.level(0, w_->beat), audio_.crackle(0.10f), audio_.shot(S::Roar, 0.6f), audio_.shot(S::Clapping, 0.4f, 0, 0, w_->beat + 3), audio_.crowd(0.10f); break;
        default: break;
    }
}

void Game::songFrom() {
    if (w_->rising || w_->building) audio_.build(w_->rising ? w_->riseFrom : w_->beat, w_->dropFrom);
    else if (w_->dropping) audio_.build(w_->beat, w_->beat + 0.05), audio_.dropEnds(w_->dropTo, w_->phase == Phase::Boss ? 3 : (w_->own ? 0 : maxv(partLv_, 1)));
    else if (w_->phase == Phase::Part1 || w_->phase == Phase::Part2) audio_.level(maxv(partLv_, 1), w_->beat);
    else if (w_->phase == Phase::Boss) audio_.level(3, w_->beat);
}

void Game::finishRecord(bool won) {
    sim::Player& q = mine();
    const sim::Player& a = atStart_[me_];
    save_.kills += q.kills - a.kills, save_.flips += q.flips - a.flips, save_.mixes += q.mixes - a.mixes, save_.drops += q.drops - a.drops;
    const i64 got = marked();
    cert_ = 0, newBest_ = false;
    if (won) {
        cert_ = 1;
        for (int c = 2; c <= 4; ++c)
            if (got >= certScore(rec_, c)) cert_ = c;
        if (stageN_ == 0) {
            newBest_ = got > save_.best[rec_] && w_->players == 1;
            if (w_->players == 1) save_.best[rec_] = maxv(save_.best[rec_], got);
            save_.cert[rec_] = maxv(save_.cert[rec_], cert_);
            save_.reached = maxv(save_.reached, minv(rec_ + 1, 9));
            if (mode_ == sim::Mode::Set && rec_ < 9 && w_->players == 1) {
                i64 k = 0;
                int now = 0, then = 0;
                for (int c = 0; c < sim::kCuts; ++c) k |= i64(q.cut[c] & 3) << (2 * c), now += q.cut[c], then += int(save_.kit[rec_ + 1] >> (2 * c)) & 3;
                if (now >= then) save_.kit[rec_ + 1] = k | i64(q.mash) << 48;
            }
        }
    }
    if (mode_ == sim::Mode::Set && w_->players == 1) save_.bestSet = maxv(save_.bestSet, q.score);
    if (mode_ == sim::Mode::After) save_.bestStage = maxv(save_.bestStage, stageN_ + (won ? 1 : 0));
    save_.store();
}

// ---- Hands ---------------------------------------------------------------------------------------------------------------------------------

sim::In Game::hands() {
    sim::In in;
    const float R = 15.0f * env_.dp * 1.9f;  // the stick's reach: about a thumb's swing
    if (move_.on) {
        V2 d = move_.at - move_.from;
        const float l = len(d);
        if (l > R) move_.from = move_.at - d * (R / l), d = d * (R / l);  // it follows the thumb
        in.move = d * (1 / R);
        if (len(in.move) < 0.08f) in.move = {};
        else in.move = norm(in.move) * minv(1.0f, (len(in.move) - 0.08f) * 1.35f);
    }
    if (aim_.on) {
        V2 d = aim_.at - aim_.from;
        const float l = len(d);
        if (l > R) aim_.from = aim_.at - d * (R / l), d = d * (R / l);
        if (l > R * 0.22f) in.aim = norm(d);
    }
    const V2 k{float(keys_[3]) - float(keys_[2]), float(keys_[1]) - float(keys_[0])};
    if (len2(k) > 0) in.move = norm(k);
    if (len2(padMove_) > 0.03f) in.move = padMove_;
    if (len2(padAim_) > 0.09f) in.aim = norm(padAim_);
    if (mouseFire_) {  // from the ship on the screen to the pointer
        const V3 at = ground(mine().pos, 0.6f);
        const M4 vp = viewProj(view_.eye, view_.at, view_.fov, float(env_.w) / float(env_.h), view_.shift);
        const V4 c = mul(vp, v4(at, 1));
        const V2 scr{(c.x / c.w * 0.5f + 0.5f) * float(env_.w), (c.y / c.w * 0.5f + 0.5f) * float(env_.h)};
        in.aim = norm(V2{mouse_.x - scr.x, (mouse_.y - scr.y) * 1.45f});
    }
    in.flip = flip_, in.drop = drop_, in.pick = i8(pick_);
    if (in.flip) in.mix = inTheMix();
    flip_ = drop_ = false;
    pick_ = -1;
    return in;
}

void Game::input(const Input& i) {
    const bool playing = screen_ == Screen::Play;
    switch (i.type) {
        case Input::Down: {
            mouse_ = {i.x, i.y};
            if (i.id == -3 && playing) {  // the right mouse button
                flip_ = true;
                return;
            }
            int hit = -1;
            for (int k = hotN_ - 1; k >= 0 && hit < 0; --k) {  // what was drawn last lies on top
                const Button& b = hots_[k];
                const float dx = i.x - b.x, dy = i.y - b.y;
                if (b.round ? dx * dx + dy * dy < b.w * b.w * 0.25f : (std::fabs(dx) < b.w * 0.5f && std::fabs(dy) < b.h * 0.5f)) hit = b.id;
            }
            if (playing && hit == 1) {  // FLIP answers the touch, not the release; dragging on from it aims
                flip_ = true;
                pressed_ = 1, pressId_ = i.id;
                if (i.id >= 0) aim_ = {true, i.id, {i.x, i.y}, {i.x, i.y}};
                return;
            }
            if (playing && hit == 2) {
                drop_ = true;
                pressed_ = 2, pressId_ = i.id;
                return;
            }
            if (hit >= 0) {
                pressed_ = hit, pressId_ = i.id;
                if (hit >= 100 && hit < 110) slide(hit, i.x);
                audio_.shot(S::Tick2, 0.35f);
                if (save_.haptics) platform::haptic(0);
                return;
            }
            if (playing) {
                if (i.id < 0) {
                    if (i.id == -1) mouseFire_ = true;
                    return;
                }
                const bool left = (i.x < float(env_.w) * 0.5f) != (save_.swap != 0);
                Stick& s = left ? move_ : aim_;
                if (!s.on) s = {true, i.id, {i.x, i.y}, {i.x, i.y}};
                return;
            }
            drag_ = {i.x, i.y};
            dragging_ = true;
            dragX_ = crate_;
            return;
        }
        case Input::Move:
            if (move_.on && move_.id == i.id) move_.at = {i.x, i.y};
            if (aim_.on && aim_.id == i.id) aim_.at = {i.x, i.y};
            if (pressed_ >= 100 && pressed_ < 110 && pressId_ == i.id) slide(pressed_, i.x);
            if (dragging_ && screen_ == Screen::Crate) crate_ = clampv(dragX_ - (i.x - drag_.x) / (float(env_.h) * 0.62f), -0.4f, 9.4f);
            mouse_ = {i.x, i.y};
            return;
        case Input::Mouse:
            mouse_ = {i.x, i.y};
            if (pressed_ >= 100 && pressed_ < 110) slide(pressed_, i.x);
            if (dragging_ && screen_ == Screen::Crate) crate_ = clampv(dragX_ - (i.x - drag_.x) / (float(env_.h) * 0.62f), -0.4f, 9.4f);
            return;
        case Input::Up: {
            if (move_.on && move_.id == i.id) move_.on = false;
            if (aim_.on && aim_.id == i.id) aim_.on = false;
            if (i.id == -1) mouseFire_ = false;
            if (pressed_ >= 0 && pressId_ == i.id) {
                const int p = pressed_;
                pressed_ = -1;
                bool still = false;
                for (int k = 0; k < hotN_; ++k) {
                    const Button& b = hots_[k];
                    if (b.id == p && std::fabs(i.x - b.x) < b.w * 0.5f + 20 * env_.dp && std::fabs(i.y - b.y) < b.h * 0.5f + 20 * env_.dp) still = true;
                }
                if (still && !(playing && p <= 2)) tap(p);
            }
            if (dragging_) {
                dragging_ = false;
                if (screen_ == Screen::Crate) {
                    const float moved = i.x - drag_.x;
                    if (std::fabs(moved) < 12 * env_.dp) {  // a tap beside the middle: the neighbour
                        const float off = (i.x - float(env_.w) * 0.5f) / (float(env_.h) * 0.62f);
                        if (std::fabs(off) > 0.45f && i.y < float(env_.h) * 0.75f) crateAt_ = clampv(crateAt_ + (off > 0 ? 1 : -1), 0, 9);
                    } else {
                        crateAt_ = clampv(int(std::floor(crate_ + 0.5f - moved * 0.0004f)), 0, 9);
                    }
                }
            }
            return;
        }
        case Input::Key:
        case Input::KeyUp: {
            const bool down = i.type == Input::Key;
            switch (i.key) {
                case SDLK_W: case SDLK_UP: keys_[0] = down; break;
                case SDLK_S: case SDLK_DOWN: keys_[1] = down; break;
                case SDLK_A: case SDLK_LEFT:
                    keys_[2] = down;
                    if (down && screen_ == Screen::Crate) crateAt_ = maxv(0, crateAt_ - 1);
                    break;
                case SDLK_D: case SDLK_RIGHT:
                    keys_[3] = down;
                    if (down && screen_ == Screen::Crate) crateAt_ = minv(9, crateAt_ + 1);
                    break;
                default: break;
            }
            if (!down) return;
            if (i.key == SDLK_SPACE) {
                if (playing) flip_ = true;
                else if (screen_ == Screen::Crate) tap(12);
            } else if (i.key == SDLK_E || i.key == SDLK_Q) {
                drop_ = playing;
            } else if (i.key == SDLK_ESCAPE || i.key == SDLK_AC_BACK) {
                if (screen_ == Screen::Play) tap(3);
                else if (screen_ == Screen::Pause) tap(20);
                else if (screen_ == Screen::Settings) go(back_), save_.store();
                else if (screen_ == Screen::Title) quit_ = true;
                else tap(14);
            } else if (i.key == SDLK_RETURN) {
                if (screen_ == Screen::Title) tap(10);
                else if (screen_ == Screen::Crate) tap(11);
                else if (screen_ == Screen::Pause) tap(20);
                else if (screen_ == Screen::Result) tap(30);
                else if (screen_ == Screen::Over) tap(40);
            } else if (playing && i.key >= int(SDLK_1) && i.key <= int(SDLK_3)) {
                pick_ = i.key - int(SDLK_1);
            }
            return;
        }
        case Input::PadAxis: {
            V2& s = i.key < 2 ? padMove_ : padAim_;
            if (i.key == SDL_GAMEPAD_AXIS_LEFTX || i.key == SDL_GAMEPAD_AXIS_RIGHTX) s.x = i.v;
            if (i.key == SDL_GAMEPAD_AXIS_LEFTY || i.key == SDL_GAMEPAD_AXIS_RIGHTY) s.y = i.v;
            return;
        }
        case Input::PadDown:
            if (playing) {
                if (i.key == SDL_GAMEPAD_BUTTON_SOUTH || i.key == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) flip_ = true;
                if (i.key == SDL_GAMEPAD_BUTTON_NORTH || i.key == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) drop_ = true;
            } else {
                Input k;
                k.type = Input::Key;
                k.key = i.key == SDL_GAMEPAD_BUTTON_SOUTH ? int(SDLK_RETURN) : (i.key == SDL_GAMEPAD_BUTTON_EAST ? int(SDLK_ESCAPE) : (i.key == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? int(SDLK_A) : (i.key == SDL_GAMEPAD_BUTTON_DPAD_RIGHT ? int(SDLK_D) : 0)));
                if (k.key) input(k), k.type = Input::KeyUp, input(k);
                return;
            }
            if (i.key == SDL_GAMEPAD_BUTTON_START) tap(3);
            return;
        default: return;
    }
}

// ---- What the events sound like ----------------------------------------------------------------------------------------------------------------

void Game::say(const char* t, const char* sub, float hold, bool big) {
    std::snprintf(say_, sizeof say_, "%s", t);
    std::snprintf(sub_, sizeof sub_, "%s", sub ? sub : "");
    sayT_ = 0, sayHold_ = hold, sayBig_ = big, sayHuge_ = false;
}
void Game::hint(int bit, const char* t, float hold, bool now) {
    if ((save_.taught & (1 << bit)) || (hintT_ > 0.25f && !now)) return;
    save_.taught |= 1 << bit;
    std::snprintf(hint_, sizeof hint_, "%s", t);
    hintT_ = hold;
}

void Game::event(const sim::Event& e) {
#if defined(RV_DEV)
    if (e.type == Ev::Shoot || e.type == Ev::Brush) {  // scripts/who-sings.ps1: every shot that is seen, to be held against the notes that are heard
        static std::FILE* f = [] {
            char n[400];
            const char* p = std::getenv("RV_STEMS");
            std::snprintf(n, sizeof n, "%s.shots", p ? p : "");
            return p && *p ? std::fopen(n, "w") : nullptr;
        }();
        if (f) std::fprintf(f, "%.4f %d %d\n", w_->beat, int(e.b), w_->p[e.a & 1].steps), std::fflush(f);
    }
#endif
    const bool behind = screen_ != Screen::Play && screen_ != Screen::Pause;  // the menus' demonstration stays quiet
    const float pan = clampv((e.pos.x - view_.at.x) / 24, -0.85f, 0.85f);
    const bool here = e.side >= 2 || e.side == mine().side || w_->dropping;
    const float vol = here ? 1.0f : 0.25f;
    auto sfx = [&](int id, float g, float semis = 0, double at = -1) {
        if (behind) return;
        // The same effect several times on one moment is one sound (the first game's play test 3): the second is half as loud, more are not heard.
        // (Kills climb a scale: each is its own note.)
        Heard& h = heard_[id];
        if (at < 0 && id != S::Pop) {
            if (std::fabs(w_->beat - h.beat) > 0.09) h = {w_->beat, 0};
            if (++h.n > 2) return;
            if (h.n == 2) g *= 0.5f;
        }
        static const bool tell = std::getenv("RV_SFX") != nullptr;  // scripts\loud.ps1: which effects make the noise
        if (tell) std::printf("SFX %.3f %d %.3f %.1f event %d\n", w_->beat, id, double(g * vol), double(semis), int(e.type));
        audio_.shot(id, g * vol, pan, semis, at);
    };
    auto buzz = [&](int k) {
        if (!behind && save_.haptics) platform::haptic(k);
    };
    if (two_ && e.a != me_) {  // what happens to my partner is heard from where they are
        const char* he = me_ ? "DJ 1" : "DJ 2";
        switch (e.type) {
            case Ev::Flip: audio_.shot(S::Whoosh, 0.25f, pan, e.b ? 4.0f : 0.0f); return;
            case Ev::Mix:
            case Ev::FlipDeny:
            case Ev::Loot:
            case Ev::Level:
            case Ev::Choice:
            case Ev::Crowd:
            case Ev::Toss: return;
            case Ev::Hurt: audio_.shot(S::Hurt, 0.35f, pan, 3); return;
            case Ev::Down:
                audio_.shot(S::Hurt, 0.8f, pan, -4), audio_.shot(S::CheerS, 0.3f, 0, -7), buzz(2);
                say(he, "IS DOWN. STAND BY THEM FOUR BEATS.", 2.6f);
                return;
            case Ev::Cell: audio_.shot(S::Shield, 0.2f, pan); return;
            case Ev::HypeFull: audio_.shot(S::Charge, 0.3f, pan, 5); return;
            case Ev::Taken: audio_.shot(S::Scratch1, 0.2f, pan); return;
            case Ev::BuildStart: say(he, "DROPS THE BEAT", 1.6f); break;  // the build is everybody's
            case Ev::Revive: audio_.shot(S::Shield, 0.8f, pan), audio_.shot(S::CheerL, 0.5f), say(he, "IS BACK", 1.4f); return;
            default: break;
        }
    }
    switch (e.type) {
        case Ev::Revive: sfx(S::Shield, 0.8f), sfx(S::CheerL, 0.5f), buzz(3), say("BACK ON YOUR FEET", nullptr, 1.4f); break;
        case Ev::Together:
            sfx(S::Impact, 0.8f), sfx(S::Scratch2, 0.6f, -4), audio_.shot(S::Roar, 0.45f), buzz(4);
            say("BACK TO BACK", "BOTH ON ONE BEAT", 1.4f, true);
            break;
        case Ev::Ahead:
            if (behind || !here || screen_ != Screen::Play) break;
            // Where it stands is where it is heard: a dry tick, no note, for notes are the bullets' alone; and those of one moment are one.
            if (std::fabs(e.beat - tickBeat_) < 0.05) break;
            tickBeat_ = e.beat;
            audio_.shot(S::Tick2, 0.05f, clampv((e.pos.x - mine().pos.x) / 16, -0.95f, 0.95f), 0, e.beat);
            break;
        case Ev::Kill: {
            if (Foe(e.a) == Foe::Crackle) {
                if (here) ++dusted_, dustPan_ = pan;
                break;
            }
            ++killsNow_;
            if (killsNow_ > 5) break;  // many at once are one sound
            // One after the other they climb the song's own scale and come down again; the thicker they fall, the softer each.
            const bool big = e.v > 0.9f, major = S::song(rec_ + 1).scale[2] == 4;
            static const float kStep[2][5] = {{0, 3, 5, 7, 10}, {0, 2, 4, 7, 9}};
            killRun_ = w_->beat - killBeat_ < 2.0 && w_->beat >= killBeat_ ? killRun_ + 1 : 0;
            killBeat_ = w_->beat;
            const int at = killRun_ % 18 < 10 ? killRun_ % 18 : 18 - killRun_ % 18;
            const float note = kStep[major][at % 5] + (at >= 5 ? 12.0f : 0.0f);
            if (big) sfx(S::PopBig, 0.36f, -3);
            sfx(S::Pop, (big ? 0.24f : 0.18f) / (1 + 0.45f * killHeat_), note);
            killHeat_ = minv(killHeat_ + 1, 8.0f);
            if (e.w > 0.3f) sfx(S::Glass, 0.20f, 0);
            break;
        }
        case Ev::Hit: if (e.v >= 2 && Foe(e.a) != Foe::Crackle && rng_.chance(0.5f)) sfx(S::Spark, 0.12f, rng_.f(-4, 4)); break;
        case Ev::Flip: {
            if (flipAhead_) {  // heard and seen when the thumb did it
                flipAhead_ = false;
                break;
            }
            sfx(S::Whoosh, 0.60f, e.b ? 2.0f : -2.0f);
            sfx(e.w > 0.5f ? S::Scratch2 : S::Scratch1, e.w > 0.5f ? 0.42f : 0.28f);
            audio_.side(e.b);
            buzz(3);
            if (behind) break;
            if (e.w > 0.5f) sfx(S::Glass, 0.32f, 0);
            // The cuts that act on a flip are heard in it: CROSSFADE sings up the chord, BACKSPIN spins, SAMPLER plays back what it caught.
            for (int k = 0, n = mine().lv(sim::Cut::Crossfade); n && k < 2 + n; ++k) audio_.shot(S::Glass, 0.15f - 0.012f * float(k), pan * 0.5f, float(k == 3 ? 12 + S::song(rec_ + 1).scale[2] : (k == 4 ? 19 : (k == 2 ? 12 : 7 * k))), w_->beat + 0.125 * double(k));
            for (int k = 0, n = mine().lv(sim::Cut::Sampler); n && k < 3 + n; ++k) audio_.shot(S::Toss, 0.13f, pan, float(-2 * k), w_->beat + 0.0625 * double(k));
            if (const int n = mine().lv(sim::Cut::Backspin)) audio_.shot(S::Spinback, 0.10f + 0.05f * float(n), pan);
            save_.taught |= 1 << 2;
            hintT_ = minv(hintT_, 0.2f);
            break;
        }
        case Ev::Mix: if (!behind && !w_->trio[me_].open) say("IN THE MIX", nullptr, 0.7f);
            if (!behind) audio_.shot(S::CheerS, 0.16f, rng_.f(-0.5f, 0.5f), rng_.f(-1, 2)); break;
        case Ev::FlipDeny:
            sfx(S::Deny, 0.22f);
            if (flipAhead_) flipAhead_ = false, eye_.turn(e.pos, mine().side), eye_.told = false, audio_.side(mine().side);  // too early after all
            break;
        case Ev::Land: ++landed_; break;
        case Ev::BlastWarn: if (e.a == 1 && here) sfx(S::RevCym, 0.13f, 4); break;  // a wave is coming, on the next beat
        case Ev::Ring: if (e.a == 0 && here) sfx(S::Whoosh, 0.26f, -4); break;
        case Ev::Toss: sfx(S::Toss, minv(0.12f + 0.012f * e.v, 0.28f)); break;
        case Ev::Hurt:
            sfx(S::Hurt, 0.95f);
            buzz(2);
            if (e.v <= 1 && !behind) audio_.shot(S::Deny, 0.4f, 0, 5), say("LAST CELL", nullptr, 1.0f);
            break;
        case Ev::Down: sfx(S::Hurt, 1.0f, -5), buzz(2); break;
        case Ev::Cell: sfx(S::Shield, 0.55f), buzz(1); break;
        case Ev::Pickup: sfx(S::Pickup, 0.30f); break;
        case Ev::HypeFull:
            if (behind) break;
            sfx(S::Charge, 0.55f);
            audio_.shot(S::CheerL, 0.40f);
            buzz(1);
            say("DROP THE BEAT", "HYPE IS FULL", 1.8f);
            break;
        case Ev::Rise:  // the song climbs to its own drop: four bars of roll and rise, the swarm gathers round the rim
            if (behind) break;
            audio_.build(w_->riseFrom, e.beat);
            audio_.crowd(0.09f), audio_.shot(S::CheerS, 0.30f);
            break;
        case Ev::BuildStart:
            if (behind) break;
            hintT_ = minv(hintT_, 0.2f);
            audio_.build(w_->beat, e.beat);
            audio_.crowd(0.12f);
            buzz(1);
            break;
        case Ev::DropStart:
            if (behind) break;
            audio_.dropEnds(e.beat, w_->phase == Phase::Boss ? 3 : (w_->own ? 0 : maxv(partLv_, 1)));
            say("DROP", nullptr, 0.95f, true), sayHuge_ = true;
            buzz(4);
            break;
        case Ev::DropEnd: sfx(S::Boom, 0.75f), audio_.crowd(0.035f), buzz(2); break;
        // A low thump is a drum as well, and the big drum is a cut's (the owner: "drum kicks should only come from powerups, otherwise quiet"): theirs
        // are quiet, ours heavier, and what blows on the same beat is heard once.
        case Ev::Blast: {
            const bool own = e.w > 0.5f;
            if (e.a == 6) {  // FIREWORKS
                if (here) sfx(S::Spark, 0.10f, float(e.b % 3) * 5), sfx(S::PopBig, 0.10f, 6);
                break;
            }
            if (e.a == 7) {
                sfx(S::Impact, 0.6f), sfx(S::Boom, 0.55f, -3), sfx(S::Glass, 0.35f, -12), buzz(3);
                break;
            }
            if (std::fabs(w_->beat - thump_[own]) < 0.06) break;
            thump_[own] = w_->beat;
            if (own) sfx(e.v > 3 ? S::Boom : S::PopBig, minv(0.20f + 0.10f * e.v, 0.7f) * (e.a == 2 || e.a == 3 ? 0.45f : (e.a == 1 ? 0.6f : 1.0f)), 3 - e.v);  // (a splash and a blot have their instruments)
            else sfx(S::PopBig, minv(0.09f + 0.05f * e.v, 0.30f), 3 - e.v);
            break;
        }
        case Ev::Beam: sfx(S::Zap, 0.34f, -5); break;
        case Ev::Laser: sfx(S::Zap, 0.10f, 0); break;
        case Ev::SingleIn: if (!behind) sfx(S::Glass, 0.20f, 12), sfx(S::Whoosh, 0.16f, 7); break;
        case Ev::Single: {
            if (behind) break;
            sfx(S::Scratch2, 0.34f, 2), sfx(S::Charge, 0.42f, 5), audio_.shot(S::CheerS, 0.45f), buzz(2);
            for (int k = 0; k < 5; ++k) audio_.shot(S::Glass, 0.15f, 0, float(k == 0 ? 0 : (k == 1 ? 7 : (k == 2 ? 12 : (k == 3 ? 19 : 24)))), (std::floor(w_->beat * 8) + 1 + double(k)) / 8);
            say(sim::kSingle[e.b].name, sim::kSingle[e.b].what, 1.7f);
            break;
        }
        case Ev::Zap: if (e.v > 0.5f) { sfx(S::Zap, 0.15f, 0); break; } if (!e.a && rng_.chance(0.5f)) sfx(S::Zap, 0.08f, 7); break;  // (STEREO's echo is heard in the tune)
        case Ev::Slam: {
            const bool big = e.a >= 200;  // a headliner's
            if (big && e.v > 3) buzz(1);
            if (std::fabs(w_->beat - thump_[2 + big]) < 0.06) break;
            thump_[2 + big] = w_->beat;
            sfx(big ? S::Boom : S::Thud, (big ? 0.5f : 0.4f) * minv(0.16f + 0.14f * e.v, 0.75f), big ? -2.0f : 0.0f);
            break;
        }
        case Ev::Dash: if (e.v > 0.5f && here) sfx(S::Whoosh, 0.26f, 5); break;
        case Ev::Teleport: sfx(S::Zap, 0.13f, 12); break;
        case Ev::Loot: {  // softly, up the song's own scale
            if (behind) break;
            static const float kUp[2][5] = {{0, 3, 5, 7, 10}, {0, 2, 4, 7, 9}};
            lootRun_ = w_->beat - lootBeat_ < 1.5 && w_->beat >= lootBeat_ ? lootRun_ + 1 : 0;
            if (w_->beat - lootBeat_ < 0.12 && w_->beat >= lootBeat_) break;
            lootBeat_ = w_->beat;
            const int at = lootRun_ % 28 < 15 ? lootRun_ % 28 : 28 - lootRun_ % 28;
            audio_.shot(S::Pickup, 0.055f, pan, kUp[S::song(rec_ + 1).scale[2] == 4][at % 5] + 12.0f * float(at / 5));
            break;
        }
        case Ev::Level:
            if (behind) break;
            for (int k = 0; k < 4; ++k) audio_.shot(S::Glass, 0.13f, 0, float(k == 0 ? 0 : (k == 1 ? 7 : (k == 2 ? 12 : 19))), (std::floor(w_->beat * 4) + 1 + double(k)) / 4);
            buzz(1);
            break;
        case Ev::Choice:
            if (behind) break;
            sfx(S::Whoosh, 0.30f, 5), sfx(S::Shield, 0.30f, 7);
            hint(5, "FLY INTO A RING AND STAY TWO BEATS:|THE CUT IS YOURS. IT IS SAFE IN THERE.", 8, true);
            break;
        case Ev::Taken:
            sfx(S::Scratch1, 0.26f), sfx(S::Pickup, 0.28f), sfx(S::NeedleDrop, 0.35f), buzz(1);
            if (behind) break;
            if (e.b >= sim::kMashAt) {
                say(sim::kMash[e.b - sim::kMashAt].name, "MASHUP", 2.4f, true);
                sfx(S::Impact, 0.7f), audio_.shot(S::Roar, 0.45f), audio_.shot(S::Scratch2, 0.4f, 0, 3), buzz(4);
            } else {
                say(sim::kCut[e.b].name, sim::kCut[e.b].brief, 1.7f);
                for (const sim::Cut c : sim::kRiffCut)
                    if (int(c) == e.b) hint(7, "IT PLAYS IN YOUR BAND NOW.|ITS NOTES ARE ON THE RECORD'S LABEL.", 7);
            }
            break;
        case Ev::Crowd: if (!behind) audio_.shot(S::CheerS, 0.10f, 0, 3); break;
        case Ev::SideFlood:
            if (behind) break;
            if (e.a == 0) say(e.side ? "SIDE B ENDS" : "SIDE A ENDS", "BE ON THE OTHER ONE", 2.6f), sfx(S::Charge, 0.4f, -12);
            else audio_.shot(S::Boom, 0.6f, 0, -4), audio_.shot(S::Spinback, 0.4f);
            break;
        case Ev::BossIn: say(sim::kRecord[w_->setup.record].boss, "HEADLINER", 3.2f, true); break;
        case Ev::BossPhase: if (e.a > 0) sfx(S::Impact, 0.7f), sfx(S::CheerL, 0.35f), buzz(2); break;
        case Ev::BossPart: sfx(S::Boom, 0.7f, 2), sfx(S::Glass, 0.45f, -12); break;
        case Ev::BossHurt: {  // every hit is heard (the first game's play test 3): those within a thirty-second are one; armour answers with a dull knock
            if (w_->beat - bossBeat_ < 0.12 && w_->beat >= bossBeat_) break;
            bossBeat_ = w_->beat;
            static const float kTick[2][4] = {{0, 7, 3, 10}, {0, 7, 4, 9}};
            if (e.b) sfx(S::Spark, minv(0.07f + 0.016f * e.v, 0.14f), kTick[S::song(rec_ + 1).scale[2] == 4][int(w_->beat * 8) & 3]);
            else sfx(S::Rim, 0.13f, -8);
            break;
        }
        case Ev::BossDead:
            sfx(S::Impact, 1.0f), sfx(S::Boom, 0.9f, -3);
            audio_.shot(S::Roar, 0.8f), buzz(4);
            if (!behind && !two_) audio_.speed(0.30f, 0.07f), speed_ = 0.30f, slowFor_ = 0.75f;  // the last blow, in slow motion: the record itself slows (alone: two keep one clock)
            if (!behind) say(sim::kRecord[w_->setup.record].boss, "HEADLINER SILENCED", 3.0f, true);
            break;
        case Ev::Phase: if (!behind) levelFor(Phase(e.a)); break;
        case Ev::RewindUse: {
            if (behind) {
                mine().cells = 3, mine().safe = 3;
                break;
            }
            // Back about three seconds, to a moment when it still lived.
            rewindBack_ = minv(pastN_ - 1, 46);
            if (rewindBack_ < 2) {
                mine().cells = 3, mine().safe = 3;
                break;
            }
            rewind_ = rewindFrom_ = 1.45f;
            sim::World* old = reinterpret_cast<sim::World*>(past_ + kState * size_t((pastAt_ - 1 - rewindBack_ + kPast * 4) % kPast));
            audio_.rewind(rewind_, old->beat);
            audio_.shot(S::Spinback, 0.5f);
            say("REWIND", nullptr, 1.6f, true);
            buzz(5);
            break;
        }
        default: break;
    }
}

// ---- The clock, the steps -----------------------------------------------------------------------------------------------------------------------------

bool Game::inTheMix() const {
    // The world is a picture's way ahead of the ear, and a touch takes its time to arrive: the thumb came down on an earlier beat than clock_ says.
    const double felt = clock_ - double((display_ + (display_ > 0 ? 0.012f : 0.0f)) * m_.bpm / 60);
    const float ph = float(fract(felt));
    return minv(ph, 1 - ph) / maxv(w_->dBeat, 1e-6f) * sim::kDt < sim::kMixWindow;
}

void Game::hear(float dt) {
    const double now = nowSeconds();
    const float bps = m_.bpm / 60;
    if (soundOn_ && !args_.fixed) {
        const S::Heard h = audio_.heard(now, latency_ + float(save_.delay) * 0.001f);
        clock_ += double(dt * bps * h.speed);
        const double off = h.beat + double(display_ * bps * h.speed) - clock_;  // (this picture will be seen a little later: it belongs to what is heard then)
        if (h.playing && rewind_ <= 0) clock_ += std::fabs(off) > 0.6 ? off : off * double(minv(dt * 5, 1.0f));  // the ear is right; the eye follows gently
    } else {
        // No sound card (pictures, tests): the band plays into nothing, exactly in step.
        static float sink[2 * 4096];
        static double carry = 0;
        carry += double(dt) * 48000;
        int n = int(carry);
        carry -= n;
        while (n > 0) {
            const int k = minv(n, 4096);
            audio_.mix(sink, k);
            if (args_.film[0]) {
                static std::FILE* f = nullptr;
                char name[300];
                std::snprintf(name, sizeof name, "%s.f32", args_.film);
                if (!f) f = std::fopen(name, "wb");
                if (f) std::fwrite(sink, 8, size_t(k), f);
            }
            n -= k;
        }
        const S::Heard h = audio_.heard(now, 0);
        clock_ += double(dt * bps * speed_);
        if (h.playing && rewind_ <= 0) clock_ = clock_ + (h.beat - clock_) * 0.2;
    }
    if (two_) {
        link_.tellBeat(clock_, bps, rolling_ && screen_ == Screen::Play && !braked_);
        if (!link_.isHost()) followHost(now);
    }
    // Envelopes from the cues, at the beat they are heard.
    auto fall = [&](float& v, float rate) { v *= std::exp(-rate * dt); };
    fall(m_.kick, 9), fall(m_.snare, 8), fall(m_.hat, 18), fall(m_.bass, 5), fall(m_.lead, 5), fall(m_.chord, 3);
    m_.cueCount = 0;
    m_.beats = clock_;
    S::Cue c;
    while (audio_.cue(clock_, c)) {
        const float v = minv(c.vel, 1.2f);
        switch (c.role) {
            case S::Role::Kick: m_.kick = maxv(m_.kick, v); break;
            case S::Role::Snare: m_.snare = maxv(m_.snare, v); break;
            case S::Role::Hat: m_.hat = maxv(m_.hat, v * 0.8f); break;
            case S::Role::Bass: m_.bass = maxv(m_.bass, v); break;
            case S::Role::Chord:
            case S::Role::Pad: m_.chord = maxv(m_.chord, v * 0.9f); break;
            case S::Role::Lead: m_.lead = maxv(m_.lead, v); break;
            default: break;
        }
        if (m_.cueCount < countOf(m_.cues) && (c.role == S::Role::Lead || c.role == S::Role::Chord || c.role == S::Role::Arp))
            m_.cues[m_.cueCount++] = {u8(c.role == S::Role::Lead ? 0 : (c.role == S::Role::Chord ? 1 : 3)), c.side, c.pitch, v, c.len};
    }
    float wave[256], spec[64], loud;
    audio_.look(maxv(latency_ + float(save_.delay) * 0.001f - display_, 0.0f), wave, spec, loud);
    for (int i = 0; i < 256; ++i) m_.wave[i] = damp(m_.wave[i], clampv(wave[i] * 1.6f, -1.0f, 1.0f), 30, dt);
    for (int i = 0; i < 64; ++i) m_.spec[i] = spec[i] > m_.spec[i] ? damp(m_.spec[i], spec[i], 40, dt) : damp(m_.spec[i], spec[i], 7, dt);
    m_.level = damp(m_.level, sat(loud * 3.6f), 8, dt);
}

void Game::events(DrawList& d) {
    SidePal pal[2];
    std::memcpy(static_cast<void*>(pal), recordLook(rec_ = w_->setup.record).side, sizeof pal);
    for (int i = 0; i < w_->evs; ++i) {
        eye_.event(w_->ev[i], *w_, d, pal);
        event(w_->ev[i]);
    }
    w_->evs = 0;
}

void Game::stepWorld(float dt, DrawList& d) {
    if (rewind_ > 0) {  // the past, backwards
        rewind_ -= dt;
        const float u = 1 - sat(rewind_ / rewindFrom_), way = float(rewindBack_) * (u * u * (3 - 2 * u));
        const int back = int(way + 0.5f);
        std::memcpy(static_cast<void*>(w_), past_ + kState * size_t((pastAt_ - 1 - back + kPast * 4) % kPast), kState);
        w_->evs = 0;
        eye_.settle(mine().side, w_->dropping);
        clock_ = w_->beat;
        between_ = double((float(back) - way) * 8 * w_->dBeat);  // (a state is kept every eight steps)
        if (rewind_ <= 0) {
            sim::Player& q = mine();
            q.cells = maxv(q.cells, 3), q.safe = 3.0f, q.rewinds = maxv(0, q.rewinds - 1);
            for (int i = 0; i < w_->bullets; ++i)
                if (len2(w_->b[i].pos - q.pos) < 120) w_->b[i].on = false;
            pastN_ = 0;
            songAgain_ = 0.25f;
        }
        return;
    }
    if (two_ && screen_ == Screen::Play) {
        stepTogether(dt, d);
        return;
    }
    int guard = 0;
    while (w_->beat + double(w_->dBeat) <= clock_ && guard++ < 14) {
        sim::In in[sim::kPlayers];
        const bool demo = screen_ != Screen::Play;
        if (demo || botPlays_) in[me_] = bot_.play(*w_, me_), flip_ = drop_ = false;
        else in[me_] = hands();
        if (demo) in[me_].drop = false, mine().safe = 1;
        if (screen_ == Screen::Crate) in[me_].flip = false;  // (its button does that)
        w_->step(in);
        events(d);
        if (rewind_ > 0) return;
        if (w_->tick - pastTick_ >= 8 || w_->tick < pastTick_) {
            pastTick_ = w_->tick;
            std::memcpy(past_ + kState * size_t(pastAt_), static_cast<const void*>(w_), kState);
            pastAt_ = (pastAt_ + 1) % kPast;
            pastN_ = minv(pastN_ + 1, kPast);
        }
    }
    if (guard >= 14 && clock_ - w_->beat > 1.5) clock_ = w_->beat;  // far behind (a long pause of the machine): do not race
}

// ---- The camera -----------------------------------------------------------------------------------------------------------------------------------------------

void Game::camera(float dt, Picture& p) {
    const sim::Player& q = mine();
    camT_ += dt;
    const float aspect = float(env_.w) / float(maxv(env_.h, 1));
    const bool menu = screen_ == Screen::Title || screen_ == Screen::Crate || (screen_ == Screen::Settings && back_ == Screen::Title) || screen_ == Screen::Booth;
    V3 at, eye;
    float fov = 0.86f, shift = 0.20f, bend = 0.0042f;
    if (menu) {  // low over the edge, the sky open for the words
        const float a = std::sin(time_ * 0.07f) * 0.5f;
        at = {q.pos.x * 0.12f, 2.6f, q.pos.y * 0.10f - 2};
        eye = {std::sin(a) * 33, 6.4f + 0.7f * std::sin(time_ * 0.21f), std::cos(a) * 33};
        fov = 0.72f, shift = -0.34f, bend = 0.0030f;
    } else {
        const V2 lead = q.pos * 0.80f + q.vel * 0.13f + q.aimAt * (q.aimed ? 1.6f : 0.5f);
        V2 want = lead;
        float zoom = 1.0f, low = 0;
        if (w_->boss.on && !w_->boss.dead) want = lerp(want, w_->boss.pos, 0.20f), zoom = 1.12f;
        if (w_->rising) zoom *= 1 - 0.13f * float(sat((w_->beat - w_->riseFrom) / 16));  // the walls come nearer
        if (w_->building) zoom *= 1 - (w_->rising ? 0.14f : 0.24f) * float(sat(1 - (w_->dropFrom - w_->beat) / 5));
        if (w_->dropping) {
            const float u = float(w_->beat - w_->dropFrom);
            zoom *= 1.10f + 0.30f * std::exp(-u * 0.55f), low = 0.55f * std::exp(-u * 0.4f);
        }
        if (w_->phase == Phase::BossIn) {
            const float u = float(w_->beat - w_->start);
            const float k = smooth(0, 1.5f, u) * (1 - smooth(5.5f, 7.8f, u));
            want = lerp(want, w_->boss.pos * 0.55f, k), low = maxv(low, 0.85f * k), zoom *= 1 + 0.12f * k;
        }
        if (w_->phase == Phase::RunOut || w_->phase == Phase::Over) low = maxv(low, 0.7f), zoom *= 1.15f;
        const float in = 1 - smooth(0.3f, 5.2f, camT_);  // the needle drops: from the rim's height up to our own
        low = maxv(low, in), zoom *= 1 + 0.35f * in;
        camZoom_ = damp(camZoom_, zoom, w_->dropping ? 9.0f : 3.2f, dt), camLow_ = damp(camLow_, low, w_->dropping ? 8.0f : 3.0f, dt);
        const float l = camLow_;
        at = ground(want, 0) + V3{0, 1.6f * l, -2.0f * l};
        eye = at + V3{0, lerp(13.2f, 5.2f, l), lerp(15.4f, 21.0f, l)} * camZoom_;
        fov = lerp(0.86f, 0.80f, l), shift = lerp(0.20f, 0.05f, l), bend = lerp(0.0042f, 0.0030f, l);
    }
    const float rate = menu ? 2.5f : 6.5f;
    if (camAt_.x == 0 && camAt_.y == 0 && camAt_.z == 0 && camEye_.y == 0) camAt_ = at, camEye_ = eye;
    camAt_ = damp(camAt_, at, rate, dt), camEye_ = damp(camEye_, eye, rate, dt);
    view_.fov = damp(view_.fov, fov, 4, dt), view_.shift = damp(view_.shift, shift, 4, dt), view_.bend = damp(view_.bend, bend, 4, dt);
    const float sh = eye_.shake * (save_.calm ? 0.35f : 1.0f) * 0.22f, t = time_ * 31;
    const V3 j{sh * std::sin(t * 1.1f), sh * std::sin(t * 1.37f + 1), sh * std::sin(t * 0.93f + 2)};
    view_.at = camAt_ + j * 0.6f;
    view_.eye = camEye_ + j;
    if (!menu) view_.eye += (view_.at - view_.eye) * (0.012f * m_.kick + 0.05f * eye_.punch);
    FrameU& f = p.f;
    f.vp = viewProj(view_.eye, view_.at, view_.fov, aspect, view_.shift);
    f.invVp = inverse(f.vp);
    // The sky is hung lower than the true horizon, where the curved record leaves room for it.
    float hor = 1.5f;
    const float back = len(V2{view_.eye.x - view_.at.x, view_.eye.z - view_.at.z});
    for (int i = 0; i < 40; ++i) {
        const float d = 4 + 2.0f * float(i), drop = view_.bend * sq(maxv(d - 5, 0.0f));
        hor = minv(hor, std::atan2(view_.eye.y + drop, d + back));
    }
    skyLift_ = damp(skyLift_, hor, 5, dt);
    // Shock waves, from the record to the lens.
    for (int i = 0; i < 3; ++i) {
        const V4 s = eye_.shock[i];
        if (s.w <= 0 || s.z <= 0) continue;
        V3 g = ground({s.x, s.y}, 0.4f);
        const float dx = g.x - view_.at.x, dz = g.z - view_.at.z, dd = maxv(std::sqrt(dx * dx + dz * dz) - 5, 0.0f);
        g.y -= view_.bend * dd * dd;
        const V4 c = mul(f.vp, v4(g, 1));
        if (c.w < 1) continue;
        const float h = 2 * c.w * std::tan(view_.fov * 0.5f);
        p.post.shock[i] = {c.x / c.w * 0.5f + 0.5f, c.y / c.w * 0.5f + 0.5f, s.z / h, s.w * 0.020f * (save_.calm ? 0.4f : 1.0f)};
    }
}

// ---- A frame ---------------------------------------------------------------------------------------------------------------------------------------------------------

void Game::frame(float dt, Picture& p) {
    time_ += dt, screenT_ += dt;
    ui_.begin(&p.d);
    p.d.rate = clampv(dt * 60, 0.2f, 2.0f);
    boothPump(dt);
    hear(dt);
    killsNow_ = 0, killHeat_ = damp(killHeat_, 0, 3, dt);
    if (slowFor_ > 0 && screen_ == Screen::Play && (slowFor_ -= dt) <= 0) audio_.speed(1, 0.5f), speed_ = 1;
    if (screen_ != Screen::Play) slowFor_ = 0;
    if (songAgain_ > 0 && (songAgain_ -= dt) <= 0 && screen_ == Screen::Play) songFrom();
    if (screen_ == Screen::Play && dusted_ > 0) {
        const double at = std::ceil(clock_ * 8 + 0.02) / 8;
        if (at > dustBeat_ + 0.06 || at < dustBeat_ - 1) {
            static const float kStep[2][5] = {{0, 3, 5, 7, 10}, {0, 2, 4, 7, 9}};
            dustRun_ = at - dustBeat_ < 0.30 && at >= dustBeat_ ? dustRun_ + 1 : 0;
            dustBeat_ = at;
            const int k = dustRun_ % 18 < 10 ? dustRun_ % 18 : 18 - dustRun_ % 18;
            static const bool tell = std::getenv("RV_SFX") != nullptr;
            if (tell) std::printf("SFX %.3f %d %.3f 0 swarm %d\n", at, int(S::Pop), double(minv(0.028f + 0.0055f * float(dusted_), 0.066f) / (1 + 0.05f * float(minv(dustRun_, 20)))), dusted_);
            audio_.shot(S::Pop, minv(0.028f + 0.0055f * float(dusted_), 0.066f) / (1 + 0.05f * float(minv(dustRun_, 20))), dustPan_, 12 + kStep[S::song(rec_ + 1).scale[2] == 4][k % 5] + (k >= 5 ? 12.0f : 0.0f), at);
        }
    }
    dusted_ = 0;
    if (screen_ == Screen::Play && (w_->phase == Phase::Part1 || w_->phase == Phase::Part2 || w_->phase == Phase::Boss)) {  // the record crackles as they come nearer
        dustBed_ = damp(dustBed_, minv(0.035f + 0.00016f * float(w_->dust[mine().side]), 0.060f), 2, dt);
        audio_.crackle(dustBed_);
        // The band grows inside a part as well: half of itself, then all of it, before the song begins to climb.
        const double in = w_->beat - w_->start;
        const int lv = w_->phase == Phase::Part1 ? (in < 15 ? 1 : 2) : (w_->phase == Phase::Part2 ? (in < 31 ? 2 : 3) : 0);
        if (lv > 0 && lv != partLv_ && !w_->rising && !w_->building && !w_->dropping) {
            if (lv > partLv_ && partLv_ > 0 && in > 4) audio_.level(lv, std::floor(clock_ / 4 + 1) * 4);
            partLv_ = lv;
        }
    }
    {   // SLOW JAM: the song goes under water with them
        const bool deep = screen_ == Screen::Play && w_->drag < 0.75f && !w_->dropping && !w_->rising;
        if (deep != deep_) deep_ = deep, audio_.muffle(deep ? 1700.0f : 20000.0f, 0.5f);
    }
    if (landed_) audio_.shot(S::Rim, minv(0.05f + 0.008f * float(landed_), 0.11f), 0, 5), landed_ = 0;  // a group lands together, on the beat (a tick: no drum but the player's own)
    if (screen_ == Screen::Crate) {  // the record in the middle is the one that plays
        const int mid = clampv(int(std::floor(crate_ + 0.5f)), 0, 9);
        if (mid != crateMid_) crateMid_ = mid, audio_.shot(S::Wood, 0.16f, 0, float(mid) - 3), audio_.shot(S::NeedleLift, 0.10f), save_.haptics ? platform::haptic(0) : void();
        if (!dragging_) crate_ = damp(crate_, float(crateAt_), 9, dt);
        if (heardRec_ != crateAt_) {
            crateWait_ += dt;
            if (crateWait_ > 0.32f) crateWait_ = 0, preview(crateAt_);
        } else {
            crateWait_ = 0;
        }
    }
    const bool runs = screen_ != Screen::Pause && !(screen_ == Screen::Settings && back_ == Screen::Pause) && screen_ != Screen::Over;
    if (runs) stepWorld(dt, p.d);
    if (screen_ == Screen::Play && mode_ == sim::Mode::Listen && !w_->dropping && !w_->building) {
        static const u8 kWay[8] = {1, 2, 3, 3, 0, 2, 3, 3};  // eight bars each
        const int k = int(clock_ / 32) & 7;
        if (k + 1 != listenAt_) listenAt_ = k + 1, audio_.level(kWay[k], std::floor(clock_ / 4) * 4), audio_.muffle(20000, 0.8f), audio_.crackle(0.04f), audio_.crowd(kWay[k] == 3 ? 0.06f : 0.03f);
        mine().hype = 1;
    }
    const bool demo = screen_ != Screen::Play && screen_ != Screen::Pause;
    if (demo) w_->dir.riseAt = -1;  // (behind the menus the song does not drop: words could not be read over two worlds)
    if (demo && screen_ != Screen::Result && screen_ != Screen::Over && w_->alive[0] + w_->alive[1] < 6 && w_->phase != Phase::Over) w_->dir.nextAt = minv(w_->dir.nextAt, w_->beat + 1);
    eye_.update(dt * (rewind_ > 0 ? 0.0f : 1.0f));
    if (!w_->dropping && eye_.side.split && !eye_.closing()) {  // the side we are on takes the record back
        eye_.close();
        audio_.side(mine().side);
    }
    const sim::Player& me = mine();
    const bool inPlay = (screen_ == Screen::Play || screen_ == Screen::Pause) && mode_ != sim::Mode::Listen;
    audio_.byShots(inPlay);  // the tune is what the ship fires; the menus and LISTEN let the band play it
    audio_.gun(screen_ == Screen::Play && me.firing && !me.down && rewind_ <= 0);
    audio_.gunSteps(me.steps);
    {   // every cut is heard: the ship's own instrument grows, and the band behind it
        using sim::Cut;
        const bool ours = screen_ == Screen::Play || screen_ == Screen::Pause || screen_ == Screen::Result;
        for (int k = 0; k < kRiffs; ++k) {
            int l = 0;
            for (int i = 0; i < w_->players; ++i) {
                l = maxv(l, w_->p[i].lv(sim::kRiffCut[k]));
                for (int m = 0; m < sim::kMashes; ++m)
                    if (w_->p[i].has(sim::Mash(m)) && (sim::kMash[m].a == sim::kRiffCut[k] || sim::kMash[m].b == sim::kRiffCut[k])) l = 4;  // doubled
            }
            audio_.band(k, ours ? l : 0);
        }
        audio_.stereo(ours ? me.lv(Cut::Stereo) : 0);
        audio_.eaten(ours && w_->boss.on && !w_->boss.dead && !w_->dropping && w_->phase == Phase::Boss ? w_->boss.eaten : 0);  // (a drop brings all of it back)
        if (me.side == 0 || w_->dropping) audio_.gunSound(me.lv(Cut::Harmony), me.lv(Cut::Delay), me.lv(Cut::Sustain), w_->dropping ? me.lv(Cut::HeavyInk) : 0);
        else audio_.gunSound(me.lv(Cut::WideBrush), 0, 0, me.lv(Cut::HeavyInk));
    }

    const sim::Player truly = mine();
    if (two_ && screen_ == Screen::Play && !truly.down) ahead(mine());
    camera(dt, p);
    stage_.calm = damp(stage_.calm, screen_ == Screen::Play && (w_->phase == Phase::Pick1 || w_->phase == Phase::Pick2 || w_->phase == Phase::LeadIn) ? 1.0f : 0.0f, 2, dt);
    const float build = w_->building ? float(sat(1 - (w_->dropFrom - w_->beat) / 5)) : 0, climb = w_->rising ? float(sat((w_->beat - w_->riseFrom) / 16)) : (w_->building ? 1.0f : 0.0f);
    // The arm comes down as a record starts and goes up when it stops.
    const bool lifted = screen_ == Screen::Pause || (screen_ == Screen::Settings && back_ == Screen::Pause) || screen_ == Screen::Over || (screen_ == Screen::Play && w_->phase == Phase::LeadIn && w_->beat < 0.8);
    const float was = stage_.armUp;
    stage_.armUp = lifted ? minv(1.0f, stage_.armUp + dt * 2.2f) : maxv(0.0f, stage_.armUp - dt * 1.7f);
    if (was > 0 && stage_.armUp <= 0 && screen_ == Screen::Play) {  // it touches
        const V2 at = ddir(w_->needle(mine().side)) * 25.0f;
        audio_.shot(S::NeedleDrop, 0.95f);
        if (save_.haptics) platform::haptic(1);
        p.d.ripple.add({{at.x, at.y, 3.5f, 3.5f}, {1, 0, kBlob, 0}, {0, -16, 0, 0}});
        p.d.push.add({{at.x, at.y, 9, 9}, {1, 0, kPush, 0}, {20, 0, 0, 0}});
        eye_.shake = maxv(eye_.shake, 0.6f);
    }
    stage_.quality = eye_.quality;
    // The needle glides, always: with the clock between two steps of the world (and on when the other phone keeps the world waiting for a moment), and
    // between the states of a rewind. It is the biggest thing on the record: it went round in steps of a sixteenth once, and that was a stutter
    // to the eye. The beat is in its light (Stage::draw).
    needleBeat_ = w_->beat + (rewind_ > 0 ? between_ : (runs ? clampv(clock_ - w_->beat, 0.0, 0.25) : 0.0));
    auto needleNow = [&](int side) { return w_->needleAt(side, needleBeat_); };
    stage_.needleOther = needleNow(eye_.side.side ^ 1);
    stage_.needleGlow = damp(stage_.needleGlow, stage_.armUp > 0.02f ? 0.0f : (w_->building ? 0.2f : (w_->phase == Phase::LeadIn ? 0.6f : 1.0f)), 4, dt);
    if (std::strstr(args_.without, "needle")) stage_.needleGlow = 0;
    stage_.update(dt, m_, me.hype, w_->dropping ? 1.0f : 0.0f, build);
    const float lead = float(clampv((clock_ - w_->beat) / double(maxv(w_->dBeat, 1e-6f)), 0.0, 2.0)) * (runs && rewind_ <= 0 ? 1.0f : 0.0f);
    const int nside = eye_.side.side;
    const M4 vp = p.f.vp, inv = p.f.invVp;
    stage_.draw(p.f, p.d, m_, view_, eye_.side, needleNow(nside), w_->needleDir(nside), time_);
    p.f.vp = vp, p.f.invVp = inv;
    p.f.label.y = skyLift_;
    p.f.label.z = stage_.needleOther;
    p.f.tier.z = float(save_.calm);
    eye_.draw(*w_, p.d, p.f, eye_.side, m_, lead, time_, me_);
    if (two_) mine() = truly;

    // The record's own breath: every kick a ring from the middle; dust in the air.
    if (m_.kick > 0.95f && !kicked_) p.d.ripple.add({{0, 0, 3.4f, 3.4f}, {1, 0, kBlob, 0}, {0, 5.5f + 3.0f * me.hype, 0, 0}}), kicked_ = true;
    if (m_.kick < 0.6f) kicked_ = false;
    dust_ += dt * 60;
    while (dust_ > 2) {
        dust_ -= 2;
        const V2 a = ddir(rng_.f() * kTau) * (24 * std::sqrt(rng_.f()));
        const SidePal& P = p.f.side[nside];
        const V4 c = P.acc[rng_.i(2)];
        Burst b{};
        b.pos = {a.x, 0.8f, a.y, 3.5f}, b.vel = {0, 1, 0, 2}, b.speed = {0.1f, 0.6f, 3.5f, 8}, b.look = {0.028f, kDust, 0, float(nside)};
        b.n[1] = u32(maxv(8.0f, 70 * eye_.quality)), b.n[3] = rng_.next();
        b.col[0] = packRgba8({c.x, c.y, c.z}, 0.28f), b.col[1] = packRgba8(lerp({c.x, c.y, c.z}, {1, 1, 1}, 0.5f), 0.20f);
        p.d.bursts.add(b);
    }
    p.d.excite = clampv(0.25f + 0.45f * me.hype + 0.35f * m_.level + (w_->dropping ? 0.5f : 0.0f) + 0.45f * climb - 0.35f * stage_.calm + 0.55f * eye_.cheer, 0.0f, 1.2f);
    p.d.sway = stage_.calm;
    p.d.barsTall = 2.0f + 1.4f * me.hype + (w_->dropping ? 1.6f : 1.2f * climb);
    p.ground.dt = dt * (screen_ == Screen::Pause ? 0.06f : (rewind_ > 0 ? 0.5f : 1.0f));
    p.ground.suck = build * build * 1.1f;
    p.ground.dyeFade = w_->dropping ? 0.95f : 0.68f;

    // The lens.
    Post& o = p.post;
    const float fl = eye_.flash * (save_.calm ? 0.25f : 1.0f);
    o.exposure = 1 + 0.65f * fl - 0.28f * build;
    o.split = (eye_.split + 0.0025f * m_.kick + 0.010f * build) * (save_.calm ? 0.4f : 1.0f);
    o.vignette = (nside ? 0.22f : 0.38f) + 0.35f * build + 0.16f * climb;
    o.saturation = 1.06f - 0.55f * eye_.hurt * 0.6f - (rewind_ > 0 ? 0.65f : 0.0f) + 0.10f * (w_->dropping ? 1.0f : 0.0f) - 0.38f * climb * climb;  // (the colours drain, and come back with the drop)
    o.tint = lerp(V3{1, 1, 1}, V3{1.25f, 0.62f, 0.66f}, 0.55f * eye_.hurt);
    o.bloom = nside ? 0.34f : 0.62f;
    if (screen_ == Screen::Pause || (screen_ == Screen::Settings && back_ == Screen::Pause)) o.exposure *= 0.55f, o.saturation = 0.75f;
    if (screen_ == Screen::Over) o.saturation = 0.25f, o.exposure *= 0.7f;
    if (rewind_ > 0) o.split = 0.03f + 0.02f * std::sin(time_ * 40);
    fade_ = damp(fade_, 0, 2.6f, dt);
    o.fade = sat(fade_);
    if (build > 0.8f) o.fade = maxv(o.fade, (build - 0.8f) * 1.4f);

    if (screen_ == Screen::Play && w_->phase == Phase::RunOut && int(std::floor(clock_)) != partyBeat_) {
        partyBeat_ = int(std::floor(clock_));
        const float side = rng_.f(-0.7f, 0.7f);
        audio_.shot(S::Whistle, 0.10f, side, rng_.f(-3, 4)), audio_.shot(S::PopBig, 0.30f, side, -7);
        if (partyBeat_ % 4 == 0) audio_.shot(S::CheerL, 0.35f, -side);
    }
    // What the hands feel: the kick, faintly, while the beat is dropped.
    if (w_->dropping && screen_ == Screen::Play && save_.haptics && int(std::floor(clock_)) != hapticBeat_) hapticBeat_ = int(std::floor(clock_)), platform::haptic(1);

    if (args_.shot[0] && std::getenv("RV_TRACE")) RV_LOG("beat %.2f clock %.2f phase %d", w_->beat, clock_, int(w_->phase));
    if (screen_ == Screen::Play && w_->phase == Phase::Over && rewind_ <= 0) {
        finishRecord(w_->won);
        if (w_->won) go(Screen::Result);
        else audio_.speed(0, 0.9f), audio_.shot(S::NeedleLift, 0.8f), go(Screen::Over);
    }
    if (!args_.noHud) drawUi(p, dt);
    if (args_.flow) flow();
}

}  // namespace rv
