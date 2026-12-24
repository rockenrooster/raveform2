#include "sim/world.h"

#include <cstring>

namespace rv::sim {

namespace {
float ab(float x) { return x < 0 ? -x : x; }
constexpr float kFlipR = 8.5f, kMixR = 12.0f;
}  // namespace

// ---- Small things --------------------------------------------------------------------------------------------------------

void World::emit(Ev t, V2 at, V2 d, float v, float w, int a, int b2, int side, double bt) {
    if (evs >= kEvents) return;
    Event& e2 = ev[evs++];
    e2.type = t, e2.pos = at, e2.dir = d, e2.v = v, e2.w = w, e2.a = u8(a), e2.b = u8(b2), e2.side = u8(side), e2.beat = bt < 0 ? beat : bt;
}

float World::needleAt(int side, double bt) const {
    // Two bars a turn, from the far side of the record; side B's runs the other way round.
    const double t = bt / 8;
    const float f = float(t - std::floor(t)) * kTau;
    return (side ? -f : f) - kPi / 2 + boss.needleShift[side];
}
float World::needle(int side) const { return needleAt(side, beat); }

bool World::seen(int side) const {
    for (int i = 0; i < players; ++i)
        if (p[i].here && !p[i].down && p[i].side == side) return true;
    return false;
}
float World::hard() const { return setup.level == 0 ? 0.72f : (setup.level == 2 ? 1.25f : 1.0f); }
// The first game's rule, from its owner's play tests: half the bullets in the first three records, three quarters up to the seventh.
float World::thin() const {
    const float r = setup.record < 3 ? 0.5f : (setup.record < 7 ? 0.75f : 1.0f);
    return setup.level == 2 ? minv(1.0f, r + 0.25f) : (setup.level == 0 ? r * 0.8f : r);
}
float World::hpScale() const {
    const float r = float(setup.record) + 1.6f * float(setup.stage);
    // They must keep up with a ship that gains a cut every twenty seconds: tougher from record to record, and in its second half.
    return (1 + 0.55f * r + 0.07f * r * r) * (phase >= Phase::Part2 ? 1.35f : 1.0f) * (setup.level == 0 ? 0.8f : (setup.level == 2 ? 1.2f : 1.0f)) * (players > 1 ? 1.35f : 1.0f);
}
char World::bandAt(int riff, int level, int side, i64 n16) const {
    const char c = riffAt(riff, level, n16);
    if (riff != RiffPump || level <= 0 || !setup.kick[side & 1]) return c;
    return (setup.kick[side & 1] >> (n16 & 31)) & 1 ? (level >= 3 ? 'X' : 'x') : (c == 'o' ? c : char(0));
}
float World::pitch(u8 tone) const {
    int lo = 127, hi = 0;  // (of its strong notes: those beneath them are at the bottom)
    for (int k = 0; k < kTune; ++k)
        if (setup.strong[k]) lo = minv(lo, int(setup.tune[k])), hi = maxv(hi, int(setup.tune[k]));
    return tone && hi > lo ? sat(float(int(tone) - lo) / float(hi - lo)) : 0.5f;
}
V2 World::inside(V2 q, float r) const {
    const float l = len(q);
    return l > r ? q * (r / l) : q;
}

const Player& World::closest(V2 at, int side) const {
    const Player* best = &p[0];
    float d = 1e9f;
    for (int i = 0; i < players; ++i) {
        const Player& q = p[i];
        if (!q.here || q.down) continue;
        const float x = len2(q.pos - at) + (side < 2 && q.side != side && !dropping ? 900.0f : 0.0f);
        if (x < d) d = x, best = &q;
    }
    return *best;
}

V2 World::where(int t) const {
    if (t < 0) return {};
    if (t >= kMaxEnemies) return boss.part[t - kMaxEnemies].pos;
    return e[t].pos;
}

int World::nearest(V2 at, int side, float within, bool withBoss) const {
    int best = -1;
    float d = within * within;
    for (int i = 0; i < enemies; ++i) {
        const Enemy& x = e[i];
        if (!x.on || x.birth > 0.4f || !(dropping || x.side == 2 || x.side == side)) continue;
        if (x.type == Foe::ArpBody && x.link >= 0) continue;  // the head leads
        float q = len2(x.pos - at);
        if (x.type == Foe::Note) q *= 1.25f;                   // what walks at you comes before what sits still
        if (x.type == Foe::Crackle && q > sq(2.3f)) q = q * 1.15f + 70.0f;  // the swarm when nothing else is near: shots go through it anyway
        if (q < d) d = q, best = i;
    }
    if (withBoss && boss.on && !boss.dead) {
        float bd = 1e9f;
        int bp = -1;
        for (int i = 0; i < boss.parts; ++i) {
            const BossPart& q = boss.part[i];
            if (!q.on || !(dropping || q.side == 2 || q.side == side) || (q.hpMax > 0 && q.hp <= 0)) continue;
            const float x = len2(q.pos - at) * (q.open ? 1.0f : 9.0f);
            if (x < bd) bd = x, bp = i;
        }
        if (bp >= 0 && (best < 0 || d > 36.0f) && bd < 45.0f * 45.0f * 9) best = kMaxEnemies + bp;
    }
    return best;
}

Enemy* World::spawn(Foe f, V2 at, int side, float birth) {
    int slot = -1;
    for (int i = 0; i < enemies; ++i)
        if (!e[i].on) {
            slot = i;
            break;
        }
    if (slot < 0) {
        if (enemies >= kMaxEnemies) return nullptr;
        slot = enemies++;
    }
    Enemy& x = e[slot];
    x = Enemy{};
    const FoeDef& d = kFoe[int(f)];
    x.on = true;
    x.type = f, x.side = u8(side);
    x.pos = x.home = inside(at);
    // The crowd is there to be mown down, on every record; what is left of it, the big ones, keeps up with the ship.
    x.hp = x.hpMax = f == Foe::Crackle ? d.hp : d.hp * (d.cost < 1 ? minv(hpScale(), 1 + 0.12f * float(setup.record + setup.stage)) : hpScale());
    if (f == Foe::Stereo) x.hp2 = x.hp = x.hpMax * 0.5f;
    x.birth = birth;
    x.id = nextId++;
    x.height = rng.f(0.15f, 0.95f);
    x.k = rng.f();
    x.spin = rng.f(0, kTau);
    for (V2& t : x.trail) t = x.pos;
    if (f != Foe::Crackle) emit(Ev::Spawn, x.pos, {}, birth, d.r, int(f), 0, side);
    return &x;
}

void World::fire(V2 at, V2 v, int side, int kind, float r) {
    if (building || dropping) return;  // the drop is ours
    for (int i = 0; i < kMaxBullets; ++i) {
        const int k = i < bullets ? i : bullets;
        if (i < bullets && b[i].on) continue;
        if (k >= kMaxBullets) return;
        if (k == bullets) ++bullets;
        Bullet& q = b[k];
        q = Bullet{};
        q.on = true, q.side = u8(side), q.kind = u8(kind), q.pos = at, q.r = r;
        q.vel = v * (kRecord[setup.record].bulletSpeed * (setup.level == 0 ? 0.78f : 1.0f));
        q.life = 9;
        return;
    }
}
void World::fan(V2 at, float ang, int n, float spread, float speed, int side, int kind) {
    if (n > 3) n = maxv(3, int(float(n) * minv(1.0f, thin() + 0.15f) + 0.5f));  // the same shape, wider gaps
    for (int i = 0; i < n; ++i) {
        const float a = ang + (n > 1 ? (float(i) / float(n - 1) - 0.5f) * spread : 0);
        fire(at, ddir(a) * speed, side, kind);
    }
}
void World::ringOf(V2 at, int n, float speed, int side, float turn, int kind) {
    n = maxv(6, int(float(n) * minv(1.0f, thin() + 0.15f) + 0.5f));
    for (int i = 0; i < n; ++i) fire(at, ddir(turn + kTau * float(i) / float(n)) * speed, side, kind);
}
Beam* World::line(V2 a, V2 b2, float w, float warn, float live, int side, int owner) {
    for (Beam& q : beam)
        if (!q.on) {
            q = Beam{};
            q.on = true, q.a = a, q.b = b2, q.w = w, q.warn = q.warn0 = warn, q.live = live, q.side = u8(side), q.owner = i16(owner);
            q.len = len(b2 - a), q.ang = angleOf(b2 - a);
            emit(Ev::BeamWarn, a, b2, warn, w, 0, 0, side);
            return &q;
        }
    return nullptr;
}
void World::burst(V2 at, float r, float warn, int side) {
    for (Blast& q : blast)
        if (!q.on) {
            q = Blast{};
            q.on = true, q.pos = at, q.r = r, q.warn = q.warn0 = warn, q.side = u8(side);
            emit(Ev::BlastWarn, at, {}, warn, r, 0, 0, side);
            return;
        }
}
Ring* World::wave(V2 at, float speed, float w, int side, float gap, float gapW, float mx, float warn) {
    for (Ring& q : ring)
        if (!q.on) {
            q = Ring{};
            q.on = true, q.pos = at, q.speed = speed, q.w = w, q.side = u8(side), q.gap = gap, q.gapW = gapW, q.max = mx, q.warn = warn;
            if (warn > 0) emit(Ev::BlastWarn, at, {}, warn, 0, 1, 0, side);
            else emit(Ev::Ring, at, {}, speed, mx, 0, 0, side);
            return &q;
        }
    return nullptr;
}
Shot* World::shoot(int who, int kind, V2 at, V2 v, float dmg, float r, float life, int pierce) {
    for (int i = 0; i < kMaxShots; ++i) {
        const int k = i < shots ? i : shots;
        if (i < shots && s[i].on) continue;
        if (k >= kMaxShots) return nullptr;
        if (k == shots) ++shots;
        Shot& q = s[k];
        q = Shot{};
        q.on = true, q.owner = u8(who), q.side = p[who].side, q.kind = u8(kind), q.pos = at, q.vel = v, q.dmg = dmg, q.r = r, q.life = life, q.pierce = pierce;
        return &q;
    }
    return nullptr;
}

void World::addHype(int i, float v) {
    Player& q = p[i];
    if (dropping || building) return;
    const float was = q.hype;
    q.hype = sat(q.hype + v * (1 + 0.25f * float(q.lv(Cut::HypeMan))));
    q.bestHype = maxv(q.bestHype, q.hype);
    if (was < 1 && q.hype >= 1) emit(Ev::HypeFull, q.pos, {}, 0, 0, i);
}

// ---- Harm -------------------------------------------------------------------------------------------------------------------------

void World::kill(int i, int who) {
    Enemy& x = e[i];
    if (!x.on) return;
    x.on = false;
    const FoeDef& d = kFoe[int(x.type)];
    Player& q = p[who];
    const bool air = x.y > 0.35f;
    ++q.kills;
    q.sinceKill = 0;
    q.earn(double(d.score * (air ? 2 : 1) * (dropping ? 2 : 1)) / ((x.flags & kRush) ? 4 : 1));
    addHype(who, d.hype * (air ? 1.5f : 1.0f) / (1 + (x.type == Foe::Crackle ? 1.5f : 0.50f) * float(setup.record)));  // (the later, the more fall: a drop stays something to wait for)
    emit(Ev::Kill, x.pos, x.vel, d.r, x.y, int(x.type), (air ? 1 : 0) | (x.height > 0.5f ? 2 : 0) | (x.type == Foe::Crackle ? x.flags & 0x30 : 0), x.side);
    if (setup.mode == Mode::Listen) return;
    if (q.on(Single::Confetti) && !sparkling && (x.type != Foe::Crackle || rng.chance(0.30f)))
        for (int k = 0; k < 3; ++k)
            if (Shot* c = shoot(who, 2, x.pos, ddir(rng.f() * kTau) * 12.0f, 1.6f * hpScale(), 0.34f, 1.5f, 0)) c->side = dropping ? u8(2) : x.side, c->hue = u8(1 + rng.i(6));
    if (x.flags & kGold && x.type != Foe::Crackle) {  // what was inside
        int k = 0;
        for (int n = 0; n < 24 && ((dir.played >> (k = rng.i(kSingles))) & 1); ++n) {}
        dir.played = u16(dir.played | 1 << k);
        lay(kSingleAt + k, x.pos), spill(x.pos, 12), q.earn(double(d.score) * 9);
        if (q.cells < q.cellsMax) lay(0, x.pos + V2{2.2f, 1.2f});
    }
    if (x.type == Foe::Crackle) {  // one in a handful leaves a note
        if (rng.chance(dustNote(setup.record) * (q.on(Single::Magnet) ? 2.5f : 1.0f))) spill(x.pos, 1);
        if (rng.chance(0.75f)) return;
    } else {
        spill(x.pos, (x.flags & kRush) ? 1 : 1 + int(d.cost));
    }
    if (x.type == Foe::Wobble)
        for (int k = 0; k < 3; ++k) {
            const V2 v = ddir(x.spin + kTau * float(k) / 3);
            if (Enemy* c = spawn(Foe::Wob2, x.pos + v * 0.6f, x.side, 0)) c->vel = v * 9.0f;
        }
    if (x.type == Foe::Peak && x.state < 2) area(x.pos, 3.4f, 5.0f * hpScale(), x.side, who, 7), emit(Ev::Blast, x.pos, {}, 3.4f, 1, 1, 0, x.side);
    if (x.type == Foe::ArpHead)  // the next in line takes over
        for (int k = 0; k < enemies; ++k)
            if (e[k].on && e[k].type == Foe::ArpBody && e[k].link == i) {
                e[k].type = Foe::ArpHead;
                e[k].hp = e[k].hpMax = kFoe[int(Foe::ArpHead)].hp * 0.5f * hpScale();
                e[k].link = -1;
                break;
            }
    if (x.type == Foe::ArpBody)
        for (int k = 0; k < enemies; ++k)
            if (e[k].on && e[k].link == i && e[k].type == Foe::ArpBody) e[k].link = x.link;  // the chain closes up
    if (const int f = q.lv(Cut::Feedback); f > 0 && (!(x.flags & 128) || q.has(Mash::ChainReaction))) {
        V2 from = x.pos;
        int left = f;
        for (int k = 0; k < enemies && left > 0; ++k) {
            Enemy& y = e[k];
            if (!y.on || y.birth > 0.3f || !(dropping || y.side == x.side || y.side == 2) || len2(y.pos - from) > 36) continue;
            y.flags |= 128;  // a spark's own kill does not spark
            emit(Ev::Zap, from, y.pos, 0, 0, 0, 0, x.side);
            hurt(k, q.has(Mash::ChainReaction) ? 4.0f : 2.0f, from, who);
            y.flags &= 127;
            --left;
        }
    }
}

void World::hurt(int i, float dmg, V2 from, int who, bool) {
    Enemy& x = e[i];
    if (!x.on || x.birth > 0.4f) return;
    if (x.y > 0.35f) dmg *= 2;
    x.flash = 1;
    if (x.type == Foe::Stereo) {  // two bodies, one on each side
        float& h = p[who].side ? x.hp2 : x.hp;
        float& o = p[who].side ? x.hp : x.hp2;
        h -= dropping ? dmg * 0.6f : dmg;
        if (dropping) o -= dmg * 0.6f;
        emit(Ev::Hit, x.pos, x.pos - from, dmg, x.y, int(x.type), 0, x.side);
        if (x.hp <= 0 && x.hp2 <= 0) kill(i, who);
        return;
    }
    x.hp -= dmg;
    emit(Ev::Hit, x.pos, x.pos - from, dmg, x.y, int(x.type), 0, x.side);
    if (x.hp <= 0) kill(i, who);
}

void World::hurtBoss(int k, float dmg, V2 at, int who) {
    if (!boss.on || boss.dead) return;
    BossPart& q = boss.part[k];
    if (boss.state == 0) return;  // still arriving
    const float d = q.open ? dmg : dmg * 0.25f;
    q.flash = q.open ? 1.0f : 0.35f;
    if (q.hpMax > 0 && q.hp > 0) {
        q.hp -= d;
        if (q.hp <= 0) emit(Ev::BossPart, q.pos, {}, q.r, 0, k, boss.id, q.side);
    }
    boss.hp -= d;
    boss.flash = maxv(boss.flash, q.open ? 0.6f : 0.2f);
    p[who].earn(double(d) * 6);
    addHype(who, d * 0.0009f);
    if (boss.id == 4 && !dropping && ++boss.given % 7 == 0) {  // MIRRORBALL hands every seventh shot back, as a spot of light
        const V2 in = norm(at - p[who].pos), n = norm(at - q.pos, in * -1.0f);
        fire(q.pos + n * (q.r + 0.4f), rot(in - n * (2 * dot(in, n)), rng.f(-0.22f, 0.22f)) * 7.0f, p[who].side, 4, 0.34f);
    }
    emit(Ev::BossHurt, at, at - q.pos, d, q.y, k, q.open, q.side);
    if (boss.hp <= 0) bossDie();
}

void World::area(V2 at, float r, float dmg, int side, int who, float push) {
    for (int i = 0; i < enemies; ++i) {
        Enemy& x = e[i];
        if (!x.on || x.birth > 0.4f || !(dropping || side == 2 || x.side == 2 || x.side == side)) continue;
        const V2 d = x.pos - at;
        const float l = len(d), rr = r + kFoe[int(x.type)].r;
        if (l > rr) continue;
        if (push != 0 && x.type != Foe::Sub) x.vel += norm(d) * (push * (1 - 0.6f * l / rr));
        hurt(i, dmg, at, who);
    }
    if (boss.on && !boss.dead)
        for (int k = 0; k < boss.parts; ++k) {
            const BossPart& q = boss.part[k];
            if (q.on && (dropping || side == 2 || q.side == 2 || q.side == side) && len(q.pos - at) < r + q.r) hurtBoss(k, dmg, at, who);
        }
}

void World::hurtPlayer(int i, V2 from, Why why) {
    Player& q = p[i];
    if (!q.here || q.down || q.safe > 0 || dropping || building || phase == Phase::RunOut || setup.mode == Mode::Listen) return;
    ++q.hits;
    --q.cells;
    q.safe = 2.6f;
    q.hype *= 0.5f, q.chain /= 2, q.own /= 2;
    q.vel += norm(q.pos - from) * 9.0f;
    emit(Ev::Hurt, q.pos, q.pos - from, float(q.cells), 0, i, int(why), q.side);
    for (int k = 0; k < bullets; ++k)  // the panic clears the air
        if (b[k].on && b[k].side == q.side && len2(b[k].pos - q.pos) < 90) b[k].on = false, emit(Ev::Clear, b[k].pos, {}, 0, 0, 0, 0, b[k].side);
    area(q.pos, 6.5f, 1.5f, q.side, i, 13);
    if (q.cells > 0) return;
    if (q.rewinds > 0 && players == 1) {
        --q.rewinds;
        q.cells = 0;
        emit(Ev::RewindUse, q.pos, {}, 0, 0, i);
        return;
    }
    q.down = true;
    emit(Ev::Down, q.pos, {}, 0, 0, i, 0, q.side);
    bool any = false;
    for (int k = 0; k < players; ++k) any = any || (p[k].here && !p[k].down);
    if (!any) over = true, won = false, phaseTo(Phase::Over);
}

void World::clearAll(bool reward) {
    for (Flock& f : flock) f.on = false;
    for (int i = 0; i < bullets; ++i)
        if (b[i].on) b[i].on = false, emit(Ev::Clear, b[i].pos, {}, 0, 0, 0, 0, b[i].side);
    for (Beam& q : beam) q.on = false;
    for (Blast& q : blast) q.on = false;
    for (Ring& q : ring) q.on = false;
    for (int i = 0; i < enemies; ++i)
        if (e[i].on) {
            if (reward) p[0].earn(kFoe[int(e[i].type)].score);
            if (reward && e[i].type == Foe::Crackle && rng.chance(dustNote(setup.record))) spill(e[i].pos, 1);
            e[i].on = false;
            emit(Ev::Pop, e[i].pos, {}, kFoe[int(e[i].type)].r, 0, int(e[i].type), 0, e[i].side);
        }
}

// ---- Beginning and phases ----------------------------------------------------------------------------------------------------------

void World::begin(const Setup& st, const Player* carry, int n, double from) {
    std::memset(static_cast<void*>(this), 0, sizeof *this);
    setup = st;
    rng.reseed(st.seed * 977 + u64(st.record) * 31 + u64(st.stage) * 7919, 11);
    players = clampv(n, 1, kPlayers);
    boss = Boss{};
    nextId = 1;
    beat = start = from;
    dBeat = st.bpm / (60.0f * kTick);
    drag = 1;
    for (int i = 0; i < kPlayers; ++i) {
        p[i] = carry ? carry[i] : Player{};
        Player& q = p[i];
        q.here = i < players, q.down = false;
        q.pos = {players > 1 ? (i ? 3.0f : -3.0f) : 0.0f, 9.0f};
        q.vel = {};
        q.mark = q.own = 0;
        q.safe = 2.5f;
        q.side = u8(players > 1 ? i : 0);
        q.flipWait = 0, q.fresh = 0, q.charge = 0, q.muted = 0;
        for (V2& v : q.past) v = q.pos;
        if (carry && q.cells < q.cellsMax) ++q.cells;
        if (st.mode != Mode::Listen) q.rewinds = maxv(q.rewinds, 1);  // every record brings one (the owner, for the first game: "An Extra Life every Track")
        q.cells = maxv(q.cells, 3);
    }
    for (Enemy& x : e) x = Enemy{};
    if (st.mode == Mode::Listen) {
        phase = Phase::Part1, phaseEnd = 1e12;
        return;
    }
    phase = Phase::LeadIn;
    phaseEnd = from + 8;
    emit(Ev::Phase, {}, {}, 0, 0, int(phase));
}

void World::phaseTo(Phase ph) {
    phase = ph;
    rising = false;
    start = beat;
    const double bar = std::floor(beat / 4 + 1e-9) * 4;
    switch (ph) {
        case Phase::Part1:
            dir = Director{};
            dir.riseAt = bar + 32;  // eight bars of groove, four of build, eight of drop: the form the first game's play tests ended with
            phaseEnd = dir.riseAt + 48;
            dir.nextAt = bar;
            dir.cellAt = bar + 40;
            dir.singleAt = setup.record == 0 && setup.stage == 0 ? -1 : bar + 20;
            break;
        case Phase::Pick1:
        case Phase::Pick2:
            clearAll(true);
            for (int i = 0; i < players; ++i) p[i].cells = minv(p[i].cells + 1, p[i].cellsMax);  // a calm gives one back
            phaseEnd = 1e12;
            for (int i = 0; i < players; ++i) {
                if (trio[i].open) ++p[i].owed;
                chosen[i] = !p[i].here, trio[i].open = false;
                openTrio(i, 20);
            }
            break;
        case Phase::Part2:
            dir.riseAt = bar + 48;
            phaseEnd = dir.riseAt + 48;
            dir.nextAt = bar;
            dir.cellAt = bar + 48;
            dir.singleAt = bar + 10, dir.goldAt = bar + 26;
            break;
        case Phase::BossIn:
            phaseEnd = bar + 8;
            for (int i = 0; i < players; ++i)
                if (!p[i].down) p[i].cells = maxv(p[i].cells, minv(3, p[i].cellsMax));  // nobody meets a headliner on their last cell
            bossBegin();
            break;
        case Phase::Boss: phaseEnd = 1e12, dir.singleAt = beat + 24; break;
        case Phase::RunOut: phaseEnd = bar + 20; break;
        case Phase::Over: phaseEnd = 1e12; break;
        default: break;
    }
    emit(Ev::Phase, {}, {}, 0, 0, int(ph));
}

// ---- What the fallen leave, and what it buys ---------------------------------------------------------------------------------------

void World::spill(V2 at, int value) {
    const int n = minv(value, 3);
    for (int i = 0; i < n; ++i) {
        const int v = value / n + (i < value % n ? 1 : 0);
        int slot = -1;
        for (int k = 0; k < kMaxLoot && slot < 0; ++k)
            if (!loot[k].on) slot = k;
        if (slot < 0) {  // the record is full of them: one that lies there is worth more
            Loot& o = loot[rng.i(kMaxLoot)];
            o.v = u8(minv(255, int(o.v) + v));
            continue;
        }
        loot[slot] = {true, u8(minv(v, 255)), at, ddir(rng.f() * kTau) * rng.f(2.0f, 5.5f), 0};
    }
}

void World::lay(int kind, V2 at) {
    Pickup* q = nullptr;
    for (Pickup& c : pick)
        if (!c.on && !q) q = &c;
    if (!q) return;
    *q = {true, u8(kind), inside(at, 21.5f), 0};
    if (len(q->pos) < 3) q->pos = norm(q->pos, {0, 1}) * 3.0f;
    if (kind >= kSingleAt) emit(Ev::SingleIn, q->pos, {}, 0, 0, 0, kind - kSingleAt);
}

void World::grant(int i, Single k) {
    Player& q = p[i];
    if (k == Single::BlackHole) {  // it opens at once, ahead of the ship
        for (Whirl& w : whirl)
            if (!w.on) {
                w = {true, q.side, inside(q.pos + q.aimAt * 6.5f, 20), 0, 9, 1};
                break;
            }
    }
    int playing = 0, least = -1;
    for (int n = 0; n < kSingles; ++n)
        if (q.single[n] > 0 && n != int(k)) {
            ++playing;
            if (least < 0 || q.single[n] < q.single[least]) least = n;
        }
    if (playing >= 3) q.single[least] = 0;  // three at once, as in the first game: one more replaces the oldest
    q.single[int(k)] = kSingle[int(k)].beats;
    emit(Ev::Single, q.pos, {}, kSingle[int(k)].beats, 0, i, int(k));
}

void World::singles(int i, i64 n16, bool on16) {
    Player& q = p[i];
    const bool runs = phase == Phase::Part1 || phase == Phase::Part2 || phase == Phase::Boss;
    for (float& t : q.single)
        if (runs) t = maxv(0.0f, t - dBeat);
    if (!runs) return;
    if (q.on(Single::Giant)) {
        q.safe = maxv(q.safe, 0.10f);
        if (on16) area(q.pos, 2.4f, 3.0f * hpScale(), dropping ? 2 : q.side, i, 6);
    }
    if (q.on(Single::Lightning) && on16 && (n16 & 3) == 0) {  // from one to the next, nine of them
        V2 from = q.pos;
        i16 had[9];
        int n = 0;
        while (n < 9) {
            int best = -1;
            float d = n ? 34.0f : 120.0f;
            for (int k = 0; k < enemies; ++k) {
                const Enemy& x = e[k];
                if (!x.on || x.birth > 0.4f || !(dropping || x.side == 2 || x.side == q.side) || len2(x.pos - from) > d) continue;
                bool old = false;
                for (int m = 0; m < n; ++m) old = old || had[m] == k;
                if (!old) best = k, d = len2(x.pos - from);
            }
            if (best < 0) break;
            const V2 at = e[best].pos;
            had[n++] = i16(best);
            emit(Ev::Zap, from, at, 1, 0, 1, 0, q.side);
            hurt(best, 3.5f * hpScale(), from, i);
            from = at;
        }
        if (boss.on && !boss.dead && len2(boss.part[0].pos - q.pos) < 250) emit(Ev::Zap, q.pos, boss.part[0].pos, 1, 0, 1, 0, q.side), hurtBoss(0, 5.0f * hpScale(), boss.part[0].pos, i);
    }
}

void World::stepLoot() {
    const bool calm = phase == Phase::Pick1 || phase == Phase::Pick2;
    for (Loot& q : loot) {
        if (!q.on) continue;
        q.t += dBeat;
        if (q.t > 24) {
            q.on = false;
            continue;
        }
        q.vel = q.vel * (1 - 3.2f * kDt);
        for (int i = 0; i < players && q.on; ++i) {
            Player& v = p[i];
            if (!v.here || v.down || q.t < 0.35f) continue;
            const V2 d = v.pos - q.pos;
            const float l = len(d), reach = phase == Phase::RunOut || v.on(Single::Magnet) ? 60.0f : (dropping || calm ? 11.0f : 3.6f);
            if (l < reach) q.vel = norm(d) * maxv(len(q.vel), (v.on(Single::Magnet) ? 17.0f : 7.0f) + 16.0f * (1 - l / reach));  // it comes to the ship
            if (l > 0.95f) continue;
            q.on = false;
            v.xp += float(q.v), v.chain += q.v, v.own += q.v;
            emit(Ev::Loot, q.pos, {}, float(q.v), 0, i);
            while (v.xp >= v.need()) {
                v.xp -= v.need();
                ++v.level, ++v.owed;
                emit(Ev::Level, v.pos, {}, float(v.level), 0, i);
                area(v.pos, 6.0f, 2.0f * hpScale(), v.side, i, 13);  // and at once some room to breathe
                for (int k = 0; k < bullets; ++k)
                    if (b[k].on && (dropping || b[k].side == 2 || b[k].side == v.side) && len2(b[k].pos - v.pos) < 36) b[k].on = false, emit(Ev::Clear, b[k].pos, {}, 0, 0, 0, 0, b[k].side);
            }
        }
        q.pos = inside(q.pos + q.vel * kDt, 25.0f);
    }
}

// Three different ones: held cuts come back sooner, and one of the three is always for a weapon.
void World::deal(int i) {
    float w[kCuts];
    for (int k = 0; k < kCuts; ++k) {
        const CutDef& c = kCut[k];
        const int lv = p[i].cut[k];
        w[k] = lv >= c.max ? 0 : c.weight * (lv > 0 ? 2.1f : 1.0f);
        if (Cut(k) == Cut::Rewind && (players > 1 || p[i].rewinds >= 3)) w[k] = 0;
        if (Cut(k) == Cut::Headphones && p[i].cells <= 2) w[k] *= 3;
    }
    if (p[i].level <= 1 && p[i].cut[int(Cut::Harmony)] == 0 && p[i].cut[int(Cut::Sequencer)] == 0) w[int(Cut::Harmony)] = w[int(Cut::Sequencer)] = 40;  // the first choice of a run: more shots, or faster ones
    for (int n = 0; n < 3; ++n) {
        float sum = 0;
        for (int k = 0; k < kCuts; ++k) sum += (n == 0 && kCut[k].side == 2) ? 0 : w[k];
        float r = rng.f() * sum;
        int got = -1;
        for (int k = 0; k < kCuts; ++k) {
            const float x = (n == 0 && kCut[k].side == 2) ? 0 : w[k];
            if (x <= 0) continue;
            got = k;
            if ((r -= x) <= 0) break;
        }
        offer[i][n] = got;
        if (got >= 0) w[got] = 0;
    }
    for (int n = 0; n < 2; ++n) {  // the weapon's should not always lie in the same place
        const int m = n + rng.i(3 - n);
        const int t = offer[i][n];
        offer[i][n] = offer[i][m], offer[i][m] = t;
    }
    // Two that go together, both with two dots: their mashup takes the place ahead.
    for (int k = 0, m = rng.i(kMashes); k < kMashes; ++k, m = (m + 1) % kMashes)
        if (!p[i].has(Mash(m)) && p[i].lv(kMash[m].a) >= 2 && p[i].lv(kMash[m].b) >= 2) {
            offer[i][1] = kMashAt + m;
            return;
        }
}

// What somebody would carry who had come here record by record: `n` cuts, dealt and chosen by the same rules.
void World::pack(Player& to, int n, u64 seed) {
    const Player keep = p[0];
    const Rng r = rng;
    p[0] = to;
    rng.reseed(seed, 21);
    for (int k = 0; k < n; ++k) {
        p[0].level = 2 + k;
        deal(0);
        int c = offer[0][rng.i(3)];
        if (c < 0) c = offer[0][0];
        if (c >= 0 && Cut(c) != Cut::Rewind) gain(p[0], c);
    }
    p[0].cells = p[0].cellsMax, p[0].level = n;
    to = p[0], p[0] = keep, rng = r;
}

void World::openTrio(int i, float beats) {
    Player& q = p[i];
    Trio& T = trio[i];
    deal(i);
    if (offer[i][0] < 0 && offer[i][1] < 0 && offer[i][2] < 0) {  // everything is in the crate already
        q.cells = minv(q.cells + 1, q.cellsMax);
        addHype(i, 0.3f);
        chosen[i] = true;
        return;
    }
    T = Trio{};
    T.open = true, T.from = beat, T.to = beat + double(beats);
    const V2 c = inside(q.pos, 16.0f);
    static const V2 kWay[3] = {{-7.6f, 0.8f}, {0, -6.2f}, {7.6f, 0.8f}};  // wide apart, as the screen is: their words need the room
    for (int k = 0; k < 3; ++k) {
        T.at[k] = inside(c + kWay[k], 22.5f);
        if (len(T.at[k]) < 3.4f) T.at[k] = norm(T.at[k], kWay[k]) * 3.4f;
    }
    emit(Ev::Choice, c, {}, beats, 0, i);
}

void World::stepTrio(int i) {
    Player& q = p[i];
    Trio& T = trio[i];
    if (!q.here || q.down) return;
    const bool fight = phase == Phase::Part1 || phase == Phase::Part2 || (phase == Phase::Boss && !boss.dead);
    if (!T.open) {  // earned ones open on a bar line, wherever the fight is
        const bool bar = std::floor(beat / 4) != std::floor((beat - double(dBeat)) / 4);
        if (q.owed > 0 && bar && fight && !building && !dropping) --q.owed, chosen[i] = false, openTrio(i, 16);
        return;
    }
    if (beat < T.from + 1) return;  // not by accident: nothing can be taken for a beat, and then only by staying in it
    int in = -1;
    for (int k = 0; k < 3; ++k)
        if (offer[i][k] >= 0 && len2(q.pos - T.at[k]) < sq(kOrbR)) in = k;
    for (int k = 0; k < 3; ++k) T.hold[k] = k == in ? T.hold[k] + dBeat : maxv(0.0f, T.hold[k] - 2 * dBeat);
    if (in >= 0) {  // a shelter while the player chooses
        q.safe = maxv(q.safe, 0.10f);
        for (int k = 0; k < enemies; ++k) {
            Enemy& x = e[k];
            if (!x.on || x.type == Foe::Sub || !(x.side == 2 || x.side == q.side)) continue;
            const V2 d = x.pos - T.at[in];
            const float l = len(d), r = kOrbR + kFoe[int(x.type)].r + 0.3f;
            if (l < r) x.pos = T.at[in] + norm(d) * r;
        }
        if (T.hold[in] >= kOrbHold) {
            take(i, in);
            return;
        }
    }
    if (beat < T.to) return;
    int best = -1;  // the ring is the clock: the nearest one it is
    float d = 1e9f;
    for (int k = 0; k < 3; ++k)
        if (offer[i][k] >= 0 && len2(q.pos - T.at[k]) < d) d = len2(q.pos - T.at[k]), best = k;
    if (best >= 0) take(i, best);
}

void World::gain(Player& q, int c) {
    if (c >= kMashAt) {
        q.mash = u16(q.mash | 1 << (c - kMashAt));
        return;
    }
    if (q.cut[c] < kCut[c].max) ++q.cut[c];
    if (Cut(c) == Cut::Headphones) q.cellsMax = minv(q.cellsMax + 1, 8), q.cells = q.cellsMax;
    if (Cut(c) == Cut::Rewind) ++q.rewinds;
}

void World::take(int i, int n) {
    const int c = offer[i][n];
    if (c < 0 || !trio[i].open) return;
    const V2 at = trio[i].at[n];
    trio[i].open = false;
    chosen[i] = true;
    Player& q = p[i];
    gain(q, c);
    q.safe = maxv(q.safe, 1.0f);
    emit(Ev::Taken, at, {}, float(n), 0, i, c);
}

// ---- The ship -----------------------------------------------------------------------------------------------------------------------------

void World::doFlip(int i, bool onBeat) {
    Player& q = p[i];
    q.side ^= 1;
    ++q.flips;
    const int cf = q.lv(Cut::Crossfade);
    const float r = (onBeat ? kMixR : kFlipR) * (1 + 0.33f * float(cf));
    const float dmg = (onBeat ? 3.0f : 2.0f) * (1 + 1.0f * float(cf));
    q.safe = maxv(q.safe, 0.5f);
    q.fresh = onBeat ? 6.0f : 4.0f;
    q.flipWait = onBeat ? 0.45f : 2.0f;
    if (onBeat) ++q.mixes, addHype(i, 0.045f);
    emit(Ev::Flip, q.pos, {}, r, onBeat ? 1.0f : 0.0f, i, q.side, q.side);
    if (onBeat) emit(Ev::Mix, q.pos, {}, r, 0, i);
    q.flipAt = onBeat ? beat : -99;
    if (players > 1 && onBeat && !dropping) {  // both on the same beat: back to back
        Player& o = p[i ^ 1];
        if (o.here && !o.down && beat - o.flipAt < 0.5) {
            q.flipAt = o.flipAt = -99;
            for (int k = 0; k < 2; ++k) area(p[k].pos, 11, 5.0f, 2, k, 15), addHype(k, 0.16f), p[k].safe = maxv(p[k].safe, 1.0f);
            emit(Ev::Together, (q.pos + o.pos) * 0.5f, {}, len(q.pos - o.pos), 0, i);
        }
    }
    int tossed = 0;
    for (int k = 0; k < enemies; ++k) {
        Enemy& x = e[k];
        if (!x.on || x.birth > 0.6f || !(dropping || x.side == 2 || x.side == q.side)) continue;
        const V2 d = x.pos - q.pos;
        const float l = len(d);
        if (l > r + kFoe[int(x.type)].r) continue;
        const bool heavy = x.type == Foe::Sub;
        x.stun = heavy ? 0.5f : 1.25f;
        if (!heavy) x.vy = 7.6f, x.y = maxv(x.y, 0.05f), x.vel = norm(d) * (9.0f * (1 - 0.5f * l / r));
        x.state = 0, x.t = 0;
        ++tossed;
        hurt(k, dmg, q.pos, i);
    }
    if (tossed) emit(Ev::Toss, q.pos, {}, float(tossed), 0, i);
    const int sm = q.lv(Cut::Sampler);
    for (int k = 0; k < bullets; ++k) {
        Bullet& x = b[k];
        if (!x.on || x.side != q.side || (len2(x.pos - q.pos) > r * r && !q.has(Mash::Turntablism))) continue;
        x.on = false;
        emit(Ev::Clear, x.pos, {}, 0, 0, 0, 0, x.side);
        for (int c = 0; c < sm; ++c) shoot(i, 5, x.pos, rot(norm(x.pos - q.pos), (float(c) - float(sm - 1) * 0.5f) * 0.5f) * 22.0f, 5.0f * hpScale(), 0.38f, 2.2f, 1);
    }
    if (boss.on && !boss.dead)
        for (int k = 0; k < boss.parts; ++k)
            if (boss.part[k].on && (boss.part[k].side == 2 || boss.part[k].side == q.side) && len(boss.part[k].pos - q.pos) < r + boss.part[k].r) hurtBoss(k, dmg * 2, q.pos, i);
    if (const int bs = q.lv(Cut::Backspin)) {
        int left = q.has(Mash::Turntablism) ? 3 : 1;
        for (Whirl& w : whirl)
            if (!w.on && left > 0) --left, w = {true, q.side, left ? inside(q.pos + ddir(q.ang + float(left) * 2.1f) * 7.5f, 22) : q.pos, 0, bs, bs >= 3 ? 2 : 1};
    }
}

// Somebody drops the beat. While the song is building anyway, its drop comes at once, and lasts as long as it would have.
void World::doDrop(int i) {
    Player& q = p[i];
    building = true;
    dropBy = i;
    const double songs = rising ? dropFrom : 0;
    dropFrom = (std::floor((beat + 3.0) / 4) + 1) * 4;
    dropTo = rising ? songs + 32 : dropFrom + 32;
    own = rising, rising = false;
    ++q.drops;
    hush();
    emit(Ev::BuildStart, q.pos, {}, float(dropFrom - beat), 0, i, 0, 2, dropFrom);
}

void World::weapons(int i, bool on16, i64 n16) {
    Player& q = p[i];
    // Whom to shoot at: the stick decides where, or the ship finds the nearest itself.
    const int side = q.side;
    V2 dirv = q.aimAt;
    q.target = i16(nearest(q.pos, side, 23, true));
    const float speed = side ? 25.0f : 36.0f;
    auto lead = [&](int t) {
        const V2 at = where(t), v = t < kMaxEnemies ? e[t].vel : boss.vel;
        const float d = len(at - q.pos);
        return norm(at + v * minv(d / speed, 0.5f) - q.pos, q.aimAt);
    };
    if (q.aimed) {
        // A little help: within nine degrees the shot goes where it was meant.
        float best = 0.988f;
        for (int k = 0; k < enemies; ++k) {
            const Enemy& x = e[k];
            if (!x.on || x.birth > 0.4f || !(dropping || x.side == 2 || x.side == side)) continue;
            const V2 d = x.pos - q.pos;
            const float l = len(d);
            if (l < 0.5f || l > 24) continue;
            const float c = dot(d, q.aimAt) / l;
            if (c > best) best = c, dirv = lead(k);
        }
        q.firing = true;
    } else if (q.target >= 0) {
        dirv = lead(q.target);
        q.aimAt = norm(lerp(q.aimAt, dirv, 0.35f), dirv);
        q.firing = true;
    } else {
        q.firing = false;
    }
    if (setup.mode == Mode::Listen) q.firing = q.aimed;
    if (phase == Phase::Pick1 || phase == Phase::Pick2 || phase == Phase::RunOut || phase == Phase::LeadIn) q.firing = q.firing && q.aimed;
    if (q.muted > 0 && !dropping) q.firing = false;
    if (building || (rising && dropFrom - beat < 0.99)) q.firing = false;  // (and before the song's own drop everything holds its breath for a beat)

    const float boost = (q.fresh > 0 ? 1.5f : 1.0f) * (dropping ? 1.6f : 1.0f);
    const bool useA = side == 0 || dropping, useB = side == 1 || dropping;
    // Everything the ship fires is on the song's grid. A thumb on the stick fires twice as often as the ship by itself.
    const int sq = q.lv(Cut::Sequencer);
    const int base = q.aimed ? kThumbSteps[sq] : kAutoSteps[sq];
    const bool twice = q.charge > 0 || dropping || q.on(Single::DoubleTime);
    q.steps = minv(base * (twice ? 2 : 1), 16);
    // RAINBOW opens every shot into five; CHORUS has two more ships fire them.
    const int fan2 = q.on(Single::Rainbow) ? 2 : 0, crew = q.on(Single::Chorus) ? 1 : 0;
    const double from = beat - double(dBeat);
    const i64 nA = i64(std::floor(beat * q.steps + 1e-9)), wasA = i64(std::floor(from * q.steps + 1e-9));
    if (q.firing && useA && nA != wasA) {
        // Every shot is the tune's next note. The strong ones are heavy: harder, wider, and through one more.
        const TuneAt note = tuneAt(nA, q.steps);
        const bool accent = setup.strong[note.step] && !note.again;
        const u8 tone = u8(note.again ? tuneAgain(setup.tune[note.step]) : int(setup.tune[note.step]));
        const int h = q.lv(Cut::Harmony);
        const int lanes = h == 0 ? 1 : (h == 1 ? 2 : (h == 2 ? 3 : 5));
        const int pierce = (q.lv(Cut::Sustain) == 0 ? 0 : (q.lv(Cut::Sustain) == 1 ? 1 : (q.lv(Cut::Sustain) == 2 ? 3 : 99))) + (accent ? 1 : 0);
        for (int k = 0; k < lanes; ++k) {
            const float o = float(k) - float(lanes - 1) * 0.5f;
            const V2 d = lanes == 5 ? rot(dirv, o * 0.085f) : dirv;
            const V2 at = q.pos + d * 1.1f + perp(dirv) * (o * (lanes == 5 ? 0.22f : 0.42f));
            for (int w = -crew; w <= crew; ++w)
                for (int r = -fan2; r <= fan2; ++r) {
                    const V2 way = r ? rot(d, float(r) * 0.17f) : d, from2 = at + perp(dirv) * (2.5f * float(w)) - (w ? dirv * 1.3f : V2{});
                    if (Shot* x = shoot(i, 0, from2, way * 36.0f, (lanes == 5 ? 0.85f : 1.0f) * boost * (accent ? 2.2f : 0.85f) * (r || w ? 0.7f : 1.0f), accent ? 0.46f : 0.28f, 0.66f, pierce))
                        x->side = dropping ? u8(2) : u8(0), x->accent = accent, x->tone = tone, x->hue = fan2 ? u8(r + 3) : u8(0);
                }
        }
        emit(Ev::Shoot, q.pos + dirv * 1.2f, dirv, float(lanes), accent ? 1.0f : 0.0f, i, int(tone), 0);
        if (const int dl = q.lv(Cut::Delay))
            for (int k = 1; k <= dl; ++k) {
                const int back = int(float(k) * 0.5f / dBeat);
                if (back >= 96) break;
                const int at = (q.pastAt - back + 96 * 2) % 96;
                if (Shot* x = shoot(i, 4, q.past[at] + q.pastAim[at] * 0.8f, q.pastAim[at] * 32.0f, 0.9f * boost, 0.30f, 0.6f, pierce)) x->side = dropping ? u8(2) : u8(0);
            }
    }
    // The brush plays the same tune at the same pace: every stroke a note.
    const int stepsB = (q.aimed ? 4 : 2) * (twice ? 2 : 1);
    const i64 n8 = i64(std::floor(beat * stepsB + 1e-9)), was8 = i64(std::floor(from * stepsB + 1e-9));
    if (q.firing && useB && n8 != was8) {
        const bool accent = n8 % stepsB == 0;
        const float wide = 0.80f * (1 + 0.60f * float(q.lv(Cut::WideBrush))) * (accent ? 1.15f : 0.90f);
        const float dmg = 1.4f * (1 + 0.80f * float(q.lv(Cut::HeavyInk))) * boost * (accent ? 1.5f : 1.0f);
        const TuneAt note = tuneAt(n8, stepsB);
        const u8 tone = u8(note.again ? tuneAgain(setup.tune[note.step]) : int(setup.tune[note.step]));
        for (int w = -crew; w <= crew; ++w)
            for (int r = -(fan2 ? 1 : 0); r <= (fan2 ? 1 : 0); ++r) {
                const V2 way = r ? rot(dirv, float(r) * 0.55f) : dirv;
                if (Shot* x = shoot(i, 1, q.pos + way * 1.2f + perp(dirv) * (2.5f * float(w)), way * 25.0f, dmg * (r || w ? 0.7f : 1.0f), wide, 0.62f, accent ? 3 : 2))
                    x->side = dropping ? u8(2) : u8(1), x->accent = accent, x->tone = tone, x->hue = fan2 ? u8(2 * r + 3) : u8(0);
            }
        emit(Ev::Brush, q.pos + dirv * 1.2f, dirv, wide, accent ? 1.0f : 0.0f, i, int(tone), 1);
    }
    if (side == 1 && !dropping) q.steps = stepsB;
    if (!on16) return;
    const bool beatNow = (n16 & 3) == 0;
    // The band: what goes off by itself does it on the steps its instrument plays (core/band.h).
    auto plays = [&](int riff, int ahead = 0) { return bandAt(riff, q.lv(kRiffCut[riff]), side, n16 + ahead); };
    auto turn = [&](int whose) { return dropping || whose == 2 || whose == side; };  // whom it may touch
    if (dropping && beatNow) {  // the beat itself is a weapon while it is dropped
        area(q.pos, 4.4f, 2.0f, 2, i, 9);
        emit(Ev::Ring, q.pos, {}, 18, 4.6f, 1, 1, 2);
    }
    const u8 mark = dropping ? u8(2) : u8(1);
    if (beatNow && useA && q.firing && q.has(Mash::Orchestra))
        for (int k = 0; k < 14; ++k) {
            const V2 d = rot(dirv, kTau * (float(k) + 0.5f) / 14);
            if (Shot* x = shoot(i, 0, q.pos + d * 1.1f, d * 32.0f, 1.3f * boost, 0.32f, 0.55f, 2)) x->side = dropping ? u8(2) : u8(0);
        }
    const bool flock = q.has(Mash::Swarm);
    if (plays(RiffRun) && useB && q.target >= 0)  // two quills a note
        for (int k = 0; k < (flock ? 4 : 2); ++k)
            if (Shot* x = shoot(i, 2, q.pos, rot(dirv, (k & 1 ? 1.0f : -1.0f) * (0.35f + 0.45f * rng.f() + 0.5f * float(k / 2))) * 13.0f, 1.5f * boost, 0.32f, flock ? 2.6f : 1.6f, flock ? 2 : 0)) x->side = mark;
    if (plays(RiffStab) && useA && q.firing)
        for (int n = 0; n < (q.has(Mash::LaserShow) ? 3 : 1); ++n) {
            const V2 way = n ? rot(dirv, n == 1 ? 0.30f : -0.30f) : dirv, end = q.pos + way * 34.0f;
            emit(Ev::Laser, q.pos, end, 0.55f, 0, i, n, 0);
            for (int k = 0; k < enemies; ++k) {
                Enemy& x = e[k];
                if (!x.on || x.birth > 0.4f || !(dropping || x.side == 2 || x.side == 0)) continue;
                const V2 d = x.pos - q.pos;
                if (dot(d, way) > 0 && ab(cross(way, d)) < 0.6f + kFoe[int(x.type)].r) hurt(k, 4.0f * boost, q.pos, i);
            }
            if (boss.on && !boss.dead)
                for (int k = 0; k < boss.parts; ++k) {
                    const BossPart& x = boss.part[k];
                    const V2 d = x.pos - q.pos;
                    if (x.on && (dropping || x.side == 2 || x.side == 0) && dot(d, way) > 0 && ab(cross(way, d)) < 0.5f + x.r) hurtBoss(k, 4.0f * boost, x.pos, i);
                }
        }
    if (plays(RiffTom, 4) && useB) {  // it falls for a beat and lands with its drum
        for (int n = 0; n < (q.lv(Cut::Blot) >= 3 ? 2 : 1); ++n) {
            int best = -1, most = 0;  // where they stand thickest
            for (int k = 0; k < 14; ++k) {
                const int c = enemies ? rng.i(enemies) : 0;
                if (!enemies || !e[c].on || !(dropping || e[c].side == 1 || e[c].side == 2)) continue;
                int near = 0;
                for (int m = 0; m < enemies; ++m) near += e[m].on && len2(e[m].pos - e[c].pos) < 16;
                if (near > most) most = near, best = c;
            }
            const V2 at = best >= 0 ? e[best].pos : (boss.on ? boss.part[0].pos : q.pos + dirv * 8.0f);
            if (best >= 0 || boss.on)
                if (Shot* x = shoot(i, 3, at, {}, 9.0f * boost, 3.6f, 1.0f / (dBeat * kTick), 99)) x->side = mark;
        }
    }
    if (plays(RiffSplash) && useB) {  // one by itself, on whoever is nearest
        const int t = nearest(q.pos, dropping ? side : 1, 15, true), lv = q.lv(Cut::Splash);
        if (t >= 0) {
            const float r = 1.7f + 0.6f * float(lv);
            area(where(t), r, (1.5f + 1.0f * float(lv)) * boost, dropping ? 2 : 1, i, 5);
            emit(Ev::Blast, where(t), {}, r, 1, 2, 0, dropping ? 2 : 1);
        }
    }
    if (plays(RiffZap)) {  // a spark onto the nearest
        const int t = nearest(q.pos, side, 13, true);
        if (t >= 0) {
            const float dmg = (1.4f + 0.8f * float(q.lv(Cut::Feedback))) * boost;
            emit(Ev::Zap, q.pos, where(t), 0, 0, i, 0, 2);
            if (t < kMaxEnemies) hurt(t, dmg, q.pos, i);
            else hurtBoss(t - kMaxEnemies, dmg, where(t), i);
        }
    }
    if (plays(RiffSub)) {  // the deep note swallows what is close
        const float r = 2.2f + 0.5f * float(q.lv(Cut::Subwoofer));
        for (int k = 0; k < bullets; ++k)
            if (b[k].on && turn(b[k].side) && len2(b[k].pos - q.pos) < r * r) b[k].on = false, emit(Ev::Clear, b[k].pos, {}, 0, 0, 0, 0, b[k].side);
        emit(Ev::Ring, q.pos, {}, 9, r, 1, 2, side);
    }
    if (plays(RiffClap)) emit(Ev::Crowd, q.pos, {}, 0, 0, i);
    if (plays(RiffCrowd) && !dropping) addHype(i, 0.004f), emit(Ev::Crowd, q.pos, {}, float(q.lv(Cut::HypeMan)), 0, i);
    if (const char c = plays(RiffPump); c && !building) {
        const int sc = q.lv(Cut::Sidechain);
        const float r = (3.2f + 1.3f * float(sc - 1)) * (c == 'o' ? 0.6f : 1.0f);
        const bool wall = q.has(Mash::WallOfSound);
        area(q.pos, r, (1.0f + 1.0f * float(sc)) * boost, side, i, 11 + 2.0f * float(sc));
        for (int k = 0; k < bullets && wall; ++k)
            if (b[k].on && turn(b[k].side) && len2(b[k].pos - q.pos) < r * r) b[k].on = false, emit(Ev::Clear, b[k].pos, {}, 0, 0, 0, 0, b[k].side);
        emit(Ev::Ring, q.pos, {}, 14, r, 1, wall ? 3 : 1, side);
    }
}

// Moving: quick to answer, a little glide.
void World::glide(Player& q, V2 move) const {
    V2 want = move;
    if (len2(want) > 1) want = norm(want);
    const float top = 11.6f * (1 + 0.20f * float(q.lv(Cut::Slipmat))) * (dropping ? 1.12f : 1.0f);
    const float k = len2(want) > 0.0004f ? 17.0f : 8.5f;
    q.vel += (want * top - q.vel) * (k * kDt);
    q.pos += q.vel * kDt;
    const float l = len(q.pos);
    if (l > kEdge) {
        const V2 n = q.pos * (1 / l);
        q.pos = n * kEdge;
        const float out = dot(q.vel, n);
        if (out > 0) q.vel -= n * out;
    }
    if (l < kSpindle + 0.45f) q.pos = norm(q.pos, {0, 1}) * (kSpindle + 0.45f);
}

void World::stepPlayer(int i, const In& in) {
    Player& q = p[i];
    if (!q.here || q.down) return;
    const float db = dBeat;
    q.safe = maxv(0.0f, q.safe - kDt);
    q.flipWait = maxv(0.0f, q.flipWait - db);
    q.fresh = maxv(0.0f, q.fresh - db);
    q.charge = maxv(0.0f, q.charge - db);
    q.muted = maxv(0.0f, q.muted - kDt);
    q.sinceKill += kDt;
    if (q.sinceKill > 5 && !dropping && !building && q.hype < 1) q.hype = maxv(0.0f, q.hype - 0.012f * kDt);
    glide(q, in.move);
    q.aimed = len2(in.aim) > 0.04f;
    if (q.aimed) q.aimAt = norm(in.aim, q.aimAt);
    q.ang = q.firing ? angleOf(q.aimAt) : (len2(q.vel) > 1 ? angleOf(q.vel) : q.ang);
    q.pastAt = (q.pastAt + 1) % 96;
    q.past[q.pastAt] = q.pos, q.pastAim[q.pastAt] = q.aimAt;

    if (in.flip) {
        if (q.flipWait <= 0 && !building) {
            const float ph = float(beat - std::floor(beat)), off = minv(ph, 1 - ph) / dBeat * kDt;
            doFlip(i, in.mix < 0 ? off < kMixWindow : in.mix > 0);
        } else {
            emit(Ev::FlipDeny, q.pos, {}, 0, 0, i);
        }
    }
    if (in.drop && q.hype >= 1 && !building && !dropping && phase != Phase::Over && phase != Phase::RunOut && !(phase == Phase::BossIn)) doDrop(i);
    if (in.pick >= 0 && in.pick < 3 && trio[i].open) take(i, in.pick);
    if (setup.mode != Mode::Listen) stepTrio(i);

    const i64 n16 = i64(std::floor(beat * 4 + 1e-9)), w16 = i64(std::floor((beat - double(dBeat)) * 4 + 1e-9));
    weapons(i, n16 != w16, n16);
    singles(i, n16, n16 != w16);
    if (const int sl = q.lv(Cut::Slipmat); sl && n16 != w16 && bandAt(RiffRoll, sl, q.side, n16) && len2(q.vel) > 30) area(q.pos - norm(q.vel) * 1.4f, 1.6f, 2.2f * float(sl), dropping ? 2 : q.side, i, 2);

    // The needle's gift.
    if (const int nr = q.lv(Cut::NeedleRider)) {
        const float d = ab(wrapPi(angleOf(q.pos) - needle(q.side)));
        if (d < 0.10f && len(q.pos) > 3 && q.charge <= 0) q.charge = nr == 1 ? 2.0f : (nr == 2 ? 3.0f : 5.0f), emit(Ev::Shielded, q.pos, {}, 1, 0, i, 1, q.side);
    }
    if (const int hh = q.lv(Cut::HiHats)) {
        const int n = hh == 1 ? 2 : (hh == 2 ? 3 : 5);
        q.hatAng += kTau / 2 * db;
        const bool wide = q.has(Mash::Planetarium);
        const char c = n16 != w16 ? riffAt(RiffHats, hh, n16) : char(0);  // they cut on the notes the hats play
        const float bite = c == 'X' || c == 'r' ? 4.0f : (c == 'x' ? 3.0f : 1.6f);
        q.hatOut = c && c != 'o' ? 1.0f : maxv(0.0f, q.hatOut - 2.6f * db);  // and leap out on them
        for (int k2 = 0; k2 < (wide ? n + 6 : n); ++k2) {
            const V2 at = k2 < n ? q.pos + ddir(q.hatAng + kTau * float(k2) / float(n)) * q.hats() : q.pos + ddir(-0.6f * q.hatAng + kTau * float(k2 - n) / 6) * 5.2f;
            for (int m = 0; m < bullets; ++m)
                if (b[m].on && b[m].side == q.side && b[m].kind != 2 && len2(b[m].pos - at) < 0.5f) b[m].on = false, emit(Ev::Clear, b[m].pos, {}, 0, 0, 0, 0, q.side);
            if (c) area(at, 1.15f, bite, q.side, i, 0);
        }
    }
}

void World::stepTwo() {
    for (int i = 0; i < 2; ++i) {
        Player &q = p[i], &o = p[i ^ 1];
        if (!q.here || !q.down) continue;
        const bool by = o.here && !o.down && (dropping || o.side == q.side) && len2(o.pos - q.pos) < sq(3.4f);
        q.revive = by ? q.revive + dBeat : maxv(0.0f, q.revive - 0.5f * dBeat);
        if (q.revive < 4 && phase != Phase::Pick1 && phase != Phase::Pick2) continue;
        q.down = false, q.revive = 0, q.cells = 3, q.safe = 3, q.vel = {};
        emit(Ev::Revive, q.pos, {}, 0, 0, i, 0, q.side);
    }
}

// ---- What flies ------------------------------------------------------------------------------------------------------------------------------

void World::stepShots() {
    bursting = 4;
    auto bang = [&](Shot& q) {
        if (q.spent || bursting <= 0 || !p[q.owner].on(Single::Fireworks) || q.kind == 2) return;
        q.spent = true, --bursting;
        const Shot was = q;
        area(was.pos, 2.0f, maxv(was.dmg * 0.8f, 0.6f), was.side, was.owner, 4);
        emit(Ev::Blast, was.pos, {}, 2.0f, 1, 6, int(u32(tick) % 6), was.side);
    };
    // A grid of four-metre cells over the enemies.
    constexpr int G = 14;
    static_assert(G * 4 >= 54);
    i16 head[G * G], next[kMaxEnemies];
    for (i16& h : head) h = -1;
    auto cellOf = [&](V2 q) { return clampv(int((q.y + 28) * 0.25f), 0, G - 1) * G + clampv(int((q.x + 28) * 0.25f), 0, G - 1); };
    for (int i = 0; i < enemies; ++i) {
        if (!e[i].on || e[i].birth > 0.4f) continue;
        const int c = cellOf(e[i].pos);
        next[i] = head[c], head[c] = i16(i);
    }
    while (shots > 0 && !s[shots - 1].on) --shots;
    for (int i = 0; i < shots; ++i) {
        Shot& q = s[i];
        if (!q.on) continue;
        q.t += kDt;
        q.life -= kDt;
        if (q.kind == 3) {  // a blot, falling
            if (q.life <= 0) {
                q.on = false;
                const Shot was = q;  // (its place may be taken by the rain)
                area(was.pos, was.r, was.dmg, was.side, was.owner, 5);
                emit(Ev::Blast, was.pos, {}, was.r, 1, 3, 0, was.side == 2 ? 1 : was.side);
                if (was.r > 3 && p[was.owner].has(Mash::Downpour))
                    for (int n = 0; n < 7; ++n)
                        if (Shot* x = shoot(was.owner, 3, inside(was.pos + ddir(kTau * (float(n) + rng.f(-0.3f, 0.3f)) / 7) * rng.f(3.2f, 7.0f), 25), {}, was.dmg * 0.55f, 2.1f, (0.25f + 0.25f * float(n % 4)) / (dBeat * kTick), 99)) x->side = was.side;
            }
            continue;
        }
        if (q.kind == 2 || q.kind == 5) {  // they look for someone
            const int t = nearest(q.pos, q.side == 2 ? p[q.owner].side : q.side, 13, true);
            if (t >= 0) {
                const V2 d = norm(where(t) - q.pos);
                const float sp = minv(len(q.vel) + 26 * kDt, 24.0f);
                q.vel = norm(lerp(norm(q.vel), d, minv(11.0f * kDt * (1 + q.t * 2), 1.0f)), d) * sp;
            }
        }
        if (q.kind == 1) q.vel = q.vel * (1 - 1.5f * kDt);
        q.pos += q.vel * kDt;
        if (q.life <= 0 || len2(q.pos) > 27.5f * 27.5f) {
            q.on = false;
            continue;
        }
        const int cx = clampv(int((q.pos.x + 28) * 0.25f), 0, G - 1), cy = clampv(int((q.pos.y + 28) * 0.25f), 0, G - 1);
        const float st = p[q.owner].lv(Cut::Stereo) ? 0.25f + 0.25f * float(p[q.owner].lv(Cut::Stereo)) : 0.0f;
        for (int y = maxv(cy - 1, 0); y <= minv(cy + 1, G - 1) && q.on; ++y)
            for (int x = maxv(cx - 1, 0); x <= minv(cx + 1, G - 1) && q.on; ++x)
                for (int k = head[y * G + x]; k >= 0 && q.on; k = next[k]) {
                    Enemy& v = e[k];
                    if (!v.on) continue;
                    if (!(dropping || q.side == 2 || v.side == 2 || v.side == q.side)) continue;
                    const float rr = q.r + kFoe[int(v.type)].r;
                    if (len2(v.pos - q.pos) > rr * rr) continue;
                    if (q.last[0] == v.id || q.last[1] == v.id || q.last[2] == v.id) continue;
                    q.last[2] = q.last[1], q.last[1] = q.last[0], q.last[0] = v.id;
                    if (v.type != Foe::Sub && v.type != Foe::Siren && v.type != Foe::Note) v.vel += norm(q.vel) * (q.kind == 1 ? 3.6f : 1.1f);
                    const V2 at = v.pos;
                    if (v.type == Foe::Crackle) {  // a shot goes through the swarm as if it were not there
                        sparkling = q.kind == 2 && q.hue;
                        hurt(k, maxv(q.dmg, 0.5f), q.pos - norm(q.vel) * 0.5f, q.owner);
                        sparkling = false;
                        bang(q);
                        continue;
                    }
                    sparkling = q.kind == 2 && q.hue;
                    hurt(k, q.dmg, q.pos - norm(q.vel) * 0.5f, q.owner);
                    sparkling = false;
                    bang(q);
                    if (st > 0 && !dropping) {  // STEREO: the hit is heard on the other side of the record, by whoever is nearest there
                        int other = -1;
                        float d = 36;
                        for (int m = 0; m < enemies; ++m)
                            if (e[m].on && e[m].birth <= 0 && e[m].side == (p[q.owner].side ^ 1) && len2(e[m].pos - at) < d) d = len2(e[m].pos - at), other = m;
                        if (other >= 0) emit(Ev::Zap, at, e[other].pos, 0, 0, 1, 0, p[q.owner].side), hurt(other, q.dmg * st, at, q.owner);
                    }
                    if (q.kind == 1)
                        if (const int sp = p[q.owner].lv(Cut::Splash); sp && !q.last[1]) {
                            const float r = 1.9f + 0.75f * float(sp - 1);
                            area(q.pos, r, 1.4f + 0.7f * float(sp), q.side, q.owner, 4);
                            emit(Ev::Blast, q.pos, {}, r, 1, 2, 0, 1);
                        }
                    if (--q.pierce < 0) q.on = false;
                }
        if (q.on && boss.on && !boss.dead)
            for (int k = 0; k < boss.parts && q.on; ++k) {
                const BossPart& v = boss.part[k];
                if (!v.on || !(dropping || q.side == 2 || v.side == 2 || v.side == q.side) || (v.hpMax > 0 && v.hp <= 0)) continue;
                const float rr = q.r + v.r;
                if (len2(v.pos - q.pos) > rr * rr) continue;
                const u16 id = u16(60000 + k);
                if (q.last[0] == id || q.last[1] == id) continue;
                q.last[1] = q.last[0], q.last[0] = id;
                hurtBoss(k, q.dmg, q.pos, q.owner);
                if ((q.pierce -= 2) < 0) q.on = false;
            }
    }
}

void World::stepHazards() {
    const float db = dBeat;
    while (bullets > 0 && !b[bullets - 1].on) --bullets;
    for (int i = 0; i < bullets; ++i) {
        Bullet& q = b[i];
        if (!q.on) continue;
        const bool live = active(q.side) || q.side == 2;
        const float pace = live ? 1.0f : 0.25f;
        float drag = 1;
        for (int k = 0; k < players; ++k)
            if (const int sw = p[k].lv(Cut::Subwoofer); sw && p[k].side == q.side && len2(p[k].pos - q.pos) < 30) drag = minv(drag, sw == 1 ? 0.62f : (sw == 2 ? 0.44f : 0.28f));
        q.t += kDt * pace;
        q.life -= kDt * pace;
        q.pos += q.vel * (kDt * pace * drag * this->drag * surge);
        if (q.life <= 0 || len2(q.pos) > 28 * 28) {
            q.on = false;
            continue;
        }
        if (!live) continue;
        for (int k = 0; k < players; ++k) {
            Player& v = p[k];
            if (!v.here || v.down || (q.side != 2 && v.side != q.side)) continue;
            const float rr = q.r * 0.85f + 0.30f;
            if (len2(v.pos - q.pos) < rr * rr) {
                if (v.safe <= 0) q.on = false;
                hurtPlayer(k, q.pos, Why::Bullet);
            }
        }
    }
    for (Beam& q : beam) {
        if (!q.on) continue;
        const bool live = active(q.side) || q.side == 2;
        const float pace = live ? 1.0f : 0.25f;
        if (q.owner >= 0 && q.owner < kMaxEnemies && !e[q.owner].on) {
            q.on = false;
            continue;
        }
        if (q.spin != 0) q.ang += q.spin * db * pace, q.b = q.a + ddir(q.ang) * q.len;
        if (q.warn > 0) {
            q.warn -= db * pace;
            if (q.warn <= 0) {
                if (q.kind == 1) q.on = false;  // it only told where something will go
                else emit(Ev::Beam, q.a, q.b, q.live, q.w, q.kind, 0, q.side);
            }
            continue;
        }
        q.live -= db * pace;
        if (q.live <= 0) {
            q.on = false;
            continue;
        }
        if (!live) continue;
        for (int k = 0; k < players; ++k) {
            Player& v = p[k];
            if (!v.here || v.down || (q.side != 2 && v.side != q.side)) continue;
            const V2 d = q.b - q.a, w = v.pos - q.a;
            const float t = sat(dot(w, d) / maxv(len2(d), 1e-4f));
            const V2 near = q.a + d * t;
            if (len2(v.pos - near) < sq(q.w + 0.26f)) hurtPlayer(k, near, Why::Beam);
        }
    }
    for (Blast& q : blast) {
        if (!q.on) continue;
        const bool live = active(q.side) || q.side == 2;
        q.warn -= db * (live ? 1.0f : 0.25f);
        if (q.warn > 0) continue;
        q.on = false;
        emit(Ev::Blast, q.pos, {}, q.r, 0, 0, 0, q.side);
        if (!live) continue;
        for (int k = 0; k < players; ++k)
            if (p[k].here && !p[k].down && (q.side == 2 || p[k].side == q.side) && len2(p[k].pos - q.pos) < sq(q.r + 0.15f)) hurtPlayer(k, q.pos, Why::Blast);
    }
    for (Ring& q : ring) {
        if (!q.on) continue;
        const bool live = active(q.side) || q.side == 2;
        if (q.warn > 0) {
            if (q.from >= 0 && boss.on) q.pos = boss.part[q.from].pos;
            q.warn -= db * (live ? 1.0f : 0.25f);
            if (q.warn <= 0) emit(Ev::Ring, q.pos, {}, q.speed, q.max, 0, 0, q.side);
            continue;
        }
        q.rad += q.speed * kDt * (live ? 1.0f : 0.25f) * surge;
        if (q.rad > q.max) {
            q.on = false;
            continue;
        }
        if (!live || q.kind) continue;
        for (int k = 0; k < players; ++k) {
            Player& v = p[k];
            if (!v.here || v.down || (q.side != 2 && v.side != q.side)) continue;
            const V2 d = v.pos - q.pos;
            if (ab(len(d) - q.rad) > q.w + 0.2f) continue;
            if (q.gapW > 0 && ab(wrapPi(angleOf(d) - q.gap)) < q.gapW) continue;
            hurtPlayer(k, q.pos, Why::Ring);
        }
    }
    for (Whirl& w : whirl) {
        if (!w.on) continue;
        w.t += db;
        if (w.lv == 9) {  // it draws everything in for four beats, then lets go
            for (int i = 0; i < enemies; ++i) {
                Enemy& x = e[i];
                if (!x.on || x.type == Foe::Sub || !(dropping || x.side == 2 || x.side == w.side)) continue;
                const V2 d = w.pos - x.pos;
                const float l = len(d);
                if (l > 17 || l < 0.4f) continue;
                if (x.type == Foe::Crackle) x.link = -1;
                x.vel += (norm(d) * (75.0f - 2.5f * l) + perp(norm(d)) * 26.0f) * kDt, x.stun = maxv(x.stun, 0.1f);
            }
            for (int k = 0; k < bullets; ++k)
                if (b[k].on && (dropping || b[k].side == w.side || b[k].side == 2) && len2(b[k].pos - w.pos) < 196) b[k].vel = b[k].vel * 0.96f + norm(w.pos - b[k].pos) * 0.5f, b[k].on = len2(b[k].pos - w.pos) > 1.2f;
            if (w.t >= 4) {
                w.on = false;
                area(w.pos, 7.5f, 16.0f * hpScale(), dropping ? 2 : w.side, 0, 20);
                emit(Ev::Blast, w.pos, {}, 7.5f, 1, 7, 0, w.side);
            }
            continue;
        }
        const float r = 5.5f + 1.2f * float(w.lv);
        for (int i = 0; i < enemies; ++i) {
            Enemy& x = e[i];
            if (!x.on || !(dropping || x.side == 2 || x.side == w.side)) continue;
            const V2 d = w.pos - x.pos;
            const float l = len(d);
            if (l < r && l > 0.4f) x.vel += (norm(d) * 34.0f + perp(norm(d)) * 16.0f) * kDt, x.stun = maxv(x.stun, 0.1f);
        }
        if (w.t >= 2) {
            area(w.pos, r * 0.72f, 3.0f + 1.5f * float(w.lv), w.side, 0, 12);
            emit(Ev::Blast, w.pos, {}, r * 0.72f, 1, 1, 0, w.side);
            if (--w.bursts <= 0) w.on = false;
            w.t = 0;
        }
    }
    for (Pickup& q : pick) {
        if (!q.on) continue;
        q.t += db;
        if (q.t > 32) q.on = false;
        for (int k = 0; k < players && q.on; ++k) {
            Player& v = p[k];
            if (!v.here || v.down) continue;
            const V2 d = v.pos - q.pos;
            const float l = len(d);
            if (l < 4.5f) q.pos += norm(d) * ((4.8f - l) * 5.0f * kDt);
            if (l < 1.1f) {
                q.on = false;
                if (q.kind >= kSingleAt) {
                    grant(k, Single(q.kind - kSingleAt));
                    continue;
                }
                if (q.kind == 0) v.cells = minv(v.cells + 1, v.cellsMax), emit(Ev::Cell, v.pos, {}, float(v.cells), 0, k);
                else addHype(k, 0.12f);
                emit(Ev::Pickup, q.pos, {}, 0, 0, q.kind);
            }
        }
    }
}

// ---- One step ---------------------------------------------------------------------------------------------------------------------------------------

void World::step(const In* in) {
    ++tick;
    beat += double(dBeat);
    if (phase == Phase::Over) return;
    {
        const float u = 1 - float(beat - std::floor(beat));
        surge = 0.60f + 1.60f * u * u * u;
    }
    alive[0] = alive[1] = 0;
    for (int i = 0; i < enemies; ++i)
        if (e[i].on && e[i].type != Foe::Crackle) ++alive[e[i].side == 1 ? 1 : 0];
    // The drop comes and goes on its bars.
    if (building && beat >= dropFrom) {
        building = false, dropping = true, rising = false;
        if (const int en = p[dropBy].lv(Cut::Encore)) dropTo += 4 + 4 * double(en);
        emit(Ev::DropStart, p[dropBy].pos, {}, float(dropTo - dropFrom), 0, dropBy, 0, 2, dropTo);
        // The first beat shakes them all, but it leaves the swarm alone: that pours in now, and is there to be mown down.
        const V2 mid = p[dropBy].pos;
        for (int i = 0; i < enemies; ++i)
            if (e[i].on && e[i].birth <= 0.4f && e[i].type != Foe::Crackle) {
                if (e[i].type != Foe::Sub) e[i].vel += norm(e[i].pos - mid) * 9.0f;
                hurt(i, 3.0f, mid, dropBy);
            }
        if (boss.on && !boss.dead) hurtBoss(0, 6.0f, boss.part[0].pos, dropBy);
    }
    if (dropping && beat >= dropTo) {
        area(p[dropBy].pos, 16, 8.0f, 2, dropBy, 18);
        dropping = false;
        if (own)
            for (int i = 0; i < players; ++i) p[i].hype = kept[i];  // the song's own drop is a gift
        else p[dropBy].hype = p[dropBy].has(Mash::StageDive) ? 0.45f : 0.0f;
        own = false;
        for (int i = 0; i < players; ++i) p[i].safe = maxv(p[i].safe, 1.5f);
        emit(Ev::DropEnd, p[dropBy].pos, {}, 0, 0, dropBy);
    }
    bool slow = false;
    for (int i = 0; i < players; ++i) slow = slow || (p[i].here && !p[i].down && p[i].on(Single::SlowJam));
    drag += ((slow ? 0.42f : 1.0f) - drag) * 0.03f;
    for (int i = 0; i < players; ++i) stepPlayer(i, in[i]);
    if (players > 1) stepTwo();
    stepLoot();
    stepDirector();
    crowd();
    stepFlocks();
    stepEnemies();
    stepShots();
    if (boss.on) bossStep();
    stepHazards();
    while (enemies > 0 && !e[enemies - 1].on) --enemies;
}

u64 World::hash() const {
    u64 h = 1469598103934665603ull;
    auto mix = [&](const void* d, size_t n) {
        const u8* c = static_cast<const u8*>(d);
        for (size_t i = 0; i < n; ++i) h = (h ^ c[i]) * 1099511628211ull;
    };
    mix(&beat, sizeof beat);
    for (int i = 0; i < players; ++i) mix(&p[i].pos, sizeof(V2)), mix(&p[i].score, 8), mix(&p[i].cells, 4), mix(&p[i].xp, 4), mix(p[i].cut, sizeof p[i].cut);
    for (int i = 0; i < enemies; ++i)
        if (e[i].on) mix(&e[i].pos, sizeof(V2)), mix(&e[i].hp, 4);
    for (int i = 0; i < bullets; ++i)
        if (b[i].on) mix(&b[i].pos, sizeof(V2));
    return h;
}

}  // namespace rv::sim
