// What turns up and when. Sixteen beats a phrase; every phrase fills both sides, so the one you are not on is never empty for long.
#include "sim/world.h"

namespace rv::sim {

namespace {
bool passed(double b, float db, double every, double off = 0) { return std::floor((b - off) / every + 1e-9) != std::floor((b - double(db) - off) / every + 1e-9); }
}  // namespace

void World::later(double at, Foe f, int n, int side) {
    for (Pend& q : dir.pend)
        if (q.at < 0) {
            q = {at, f, u8(clampv(n, 1, 60)), u8(side)};
            return;
        }
}

// A group of one kind, in a shape that suits it, round the player who is (or will be) there.
void World::squad(Foe f, int n, int side) {
    const Player& q = closest({}, side);
    const V2 c = q.pos;
    const float a0 = rng.f() * kTau;
    auto away = [&](V2 at) {  // never on top of the ship
        const V2 d = at - c;
        const float l = len(d);
        return l < 7.0f ? c + norm(d, ddir(a0)) * 7.0f : at;
    };
    switch (f) {
        case Foe::Loop: {
            const V2 home = inside(c, 14);
            for (int i = 0; i < 8; ++i)
                if (Enemy* x = spawn(f, home + ddir(a0 + kTau * float(i) / 8) * 11.0f, side, 2)) x->home = home, x->k = a0 + kTau * float(i) / 8;
            return;
        }
        case Foe::Clap:
            for (int i = 0; i < n; ++i) {
                const float a = a0 + float(i) * 1.3f;
                for (int k = 0; k < 2; ++k)
                    if (Enemy* x = spawn(f, away(c + ddir(a + float(k) * kPi) * 8.5f), side, 2)) x->k = k ? 0.75f : 0.25f, x->link = i16(i), x->dir = ddir(a), x->home = c;
            }
            return;
        case Foe::Chord:
            for (int i = 0; i < n; ++i) {
                const V2 at = away(inside(c + ddir(a0 + kTau * float(i) / float(n)) * 13.0f, 21));
                int lead = -1;
                for (int k = 0; k < 3; ++k) {
                    Enemy* x = spawn(f, at + ddir(kTau * float(k) / 3) * 2.9f, side, 2);
                    if (!x) continue;
                    const int id = int(x - e);
                    if (lead < 0) lead = id, x->home = at;
                    x->link = i16(lead), x->k = kTau * float(k) / 3, x->spin = 0;
                }
            }
            return;
        case Foe::ArpHead:
            for (int i = 0; i < n; ++i) {
                const float a = a0 + kTau * float(i) / float(n);
                const V2 at = away(ddir(a) * 21.0f);
                Enemy* h = spawn(f, at, side, 2);
                if (!h) return;
                h->dir = norm(c - at);
                int prev = int(h - e);
                const int body = 6 + minv(setup.record / 3, 3);
                for (int k = 0; k < body; ++k)
                    if (Enemy* x = spawn(Foe::ArpBody, inside(at - h->dir * (0.9f * float(k + 1))), side, 2)) x->link = i16(prev), prev = int(x - e);
            }
            return;
        case Foe::Siren:
        case Foe::Sub:
        case Foe::Mute:
        case Foe::Stereo:
            for (int i = 0; i < n; ++i) {
                const float a = a0 + kTau * float(i) / float(n);
                if (Enemy* x = spawn(f, away(ddir(a) * (f == Foe::Siren ? 14.0f : 18.0f)), f == Foe::Stereo ? 2 : side, 2)) x->home = x->pos;
            }
            return;
        default: break;
    }
    // The rest come as an arc from the rim, a ring, two clusters, or a line that sweeps.
    const int shape = rng.i(4);
    for (int i = 0; i < n; ++i) {
        const float u = n > 1 ? float(i) / float(n - 1) : 0.5f;
        V2 at;
        if (shape == 0) at = ddir(a0 + (u - 0.5f) * 1.7f) * (22.5f - 1.4f * float(i & 1));
        else if (shape == 1) at = c + ddir(a0 + kTau * u * float(n - 1) / float(n)) * (11.5f + 1.2f * float(i & 1));
        else if (shape == 2) at = ddir(a0 + (i & 1 ? kPi : 0.0f)) * 18.0f + ddir(float(i) * 2.4f) * (0.8f * std::sqrt(float(i)));
        else at = ddir(a0) * 20.0f + perp(ddir(a0)) * ((u - 0.5f) * 24.0f);
        spawn(f, away(inside(at, 24)), side, 2.0f);  // two beats to come up, and they land together
    }
}

// The tune, written on the record: angle is time, height is distance. It is the phrase the song has while the needle goes round next, so the
// needle reads each note as it is heard, and as the ship shoots it.
void World::melody(int side, int notes, double startBeat) {
    const double base = std::floor(startBeat / 8 + 0.999) * 8;  // where the next turn begins
    int lo = 127, hi = 0;
    for (int i = 0; i < setup.hooks; ++i) lo = minv(lo, int(setup.hook[i].pitch)), hi = maxv(hi, int(setup.hook[i].pitch));
    int made = 0;
    const float first = float(i64(base / 8 + 0.5) % 4) * 8;
    for (int i = 0; i < setup.hooks && made < notes; ++i) {
        const HookNote& h = setup.hook[i];
        if (h.beat < first || h.beat >= first + 8) continue;
        const float height = hi > lo ? float(int(h.pitch) - lo) / float(hi - lo) : 0.5f;
        const float a = needleAt(side, base + double(h.beat - first));
        const float r = 7.5f + 15.0f * height;
        const V2 at = ddir(a) * r;
        if (len(at - closest(at, side).pos) < 3.5f && seen(side)) continue;
        if (Enemy* x = spawn(Foe::Note, at, side, 1.0f + 0.25f * float(made))) {  // one after the other, a sixteenth apart
            x->flags |= kMelody;
            x->height = height;
            x->k = float(h.pitch);
            if (setup.record >= 5 && (made % 5) == 2) x->flags |= kElite;
        }
        ++made;
    }
}

void World::phrase(bool second) {
    const RecordDef& R = kRecord[setup.record];
    Director& D = dir;
    const int n = D.phrase++;
    const double t = std::floor(beat + 0.5);
    float budget = R.budget * (setup.record ? 1.20f + 0.05f * float(setup.record) : 1.0f) * (0.62f + 0.13f * float(n)) * (second ? 1.45f : 1.0f) * (setup.level == 0 ? 0.75f : (setup.level == 2 ? 1.25f : 1.0f));
    budget *= 1 + 0.18f * float(setup.stage);
    if (players > 1) budget *= 1.5f;
    const int here = p[0].side, there = here ^ 1;
    const int cap = 46 + 5 * setup.record;

    if (setup.record == 0 && !second && setup.mode != Mode::After && setup.stage == 0) {  // the first minutes: one new thing at a time
        switch (n) {
            case 0: later(t, Foe::Tick, 9, here), later(t + 4, Foe::Tick, 9, here), later(t + 8, Foe::Tick, 12, here); return;
            case 1: melody(here, 8, t + 2), later(t + 4, Foe::Tick, 10, here), later(t + 8, Foe::Tick, 10, here); return;
            case 2: later(t, Foe::Tick, 16, there), later(t + 4, Foe::Hat, 3, there), later(t + 4, Foe::Tick, 10, here); return;
            case 3: melody(there, 8, t + 2), later(t + 2, Foe::Kick, 2, here), later(t + 8, Foe::Tick, 12, here); return;
            default: break;
        }
    }
    // The tune comes back every other phrase.
    if ((n & 1) == 0) {
        const int side = (n & 2) ? there : here;
        if (alive[side] < cap) melody(side, 8 + setup.record / 2, t + 2), budget -= 4;
        if (setup.record >= 3 && alive[side ^ 1] < cap) melody(side ^ 1, 6 + setup.record / 2, t + 2), budget -= 3;
    }
    // The cast: the first two at once, one more every phrase, the newest most of all.
    const int seenN = minv(2 + (second ? 2 : 0) + n / 2, R.castN);
    float share[2] = {budget * 0.60f, budget * 0.46f};
    const int sides[2] = {here, there};
    for (int s2 = 0; s2 < 2; ++s2) {
        const int side = sides[s2];
        if (alive[side] >= cap) continue;
        for (int k = 0; k < 3 && share[s2] > 0.5f; ++k) {
            const int pickN = k == 0 ? seenN - 1 : rng.i(seenN);
            const Foe f = k == 2 ? Foe::Tick : R.cast[pickN];
            if (f == Foe::Note) continue;
            const float c = f == Foe::Loop ? 7.0f : (f == Foe::Clap ? kFoe[int(f)].cost * 1.6f : (f == Foe::Chord ? kFoe[int(f)].cost * 3 : (f == Foe::ArpHead ? 6.5f : kFoe[int(f)].cost)));
            float part = k == 2 ? share[s2] : share[s2] * 0.55f;
            int m = maxv(1, int(part / c + 0.5f));
            int have = 0;
            for (int i = 0; i < enemies; ++i) have += e[i].on && e[i].type == f && (e[i].side == side || e[i].side == 2);
            const int most = f == Foe::Sub ? 1 + int(setup.record >= 8) : (f == Foe::Siren || f == Foe::Mute ? 3 : (f == Foe::Stereo ? 4 : (f == Foe::Loop ? 1 : (f == Foe::Clap || f == Foe::ArpHead ? 3 : (f == Foe::Chord ? 4 : (f == Foe::Kick || f == Foe::Snare ? 6 : (f == Foe::Tick ? 30 : 14)))))));
            m = minv(m, maxv(0, most - have));
            if (m <= 0) continue;
            later(t + double(k) * 4 + (s2 ? 2 : 0), f, m, side);
            share[s2] -= float(m) * c;
        }
    }
    // Now and then a side ends: be on the other one.
    if (n >= (second ? 1 : 3) && (n % 3) == (second ? 1 : 0) && setup.mode != Mode::Listen && players == 1 && !building && !dropping && !trio[0].open) {
        D.floodAt = t + 12;
        D.floodSide = u8(here);
        emit(Ev::SideFlood, {}, {}, 12, 0, 0, 0, here, D.floodAt);
    }
}

void World::hush() {
    dir.floodAt = -1;
    for (int k = 0; k < bullets; ++k)
        if (b[k].on) b[k].on = false, emit(Ev::Clear, b[k].pos, {}, 0, 0, 0, 0, b[k].side);
    for (Beam& x : beam) x.on = false;
    for (Blast& x : blast) x.on = false;
    for (Ring& x : ring) x.on = false;
}

// The song begins to climb: four bars to its drop. Round the rim, on both sides, the swarm gathers.
void World::rise() {
    rising = true;
    riseFrom = std::floor(beat / 4 + 1e-6) * 4;
    dropFrom = riseFrom + 16, dropTo = dropFrom + 32;
    phaseEnd = dropTo;
    for (int i = 0; i < kPlayers; ++i) kept[i] = p[i].hype;
    const int n = 54 + 3 * setup.record;
    for (int side = 0; side < 2; ++side) muster(Shape::Rim, n, side), muster(Shape::Rim, active(side) ? n : n / 2, side);
    emit(Ev::Rise, {}, {}, 16, 0, 0, 0, 2, dropFrom);
}

// The drop: they pour in on every beat, on both sides at once, to be mown down.
void World::rush(int k) {
    const Player& q = p[dropBy];
    const RecordDef& R = kRecord[setup.record];
    const bool fight = phase == Phase::Boss;
    const int n = minv(fight ? 3 : 4 + setup.record / 3, (fight ? 16 : 50) - alive[0] - alive[1]);
    const float a0 = float(k) * 0.83f;
    for (int i = 0; i < n; ++i) {
        const float u = float(i) / float(n);
        V2 at;
        switch ((k / 4) & 3) {
            case 0: at = ddir(a0 + kTau * u) * 23.0f; break;                                          // from everywhere
            case 1: at = ddir(a0 + (u - 0.5f) * 1.4f) * (23.0f - 1.3f * float(i & 1)); break;           // a wall off one edge
            case 2: at = ddir(a0 * 0.6f + float(i & 1) * kPi + u) * (12.0f + 11.0f * u); break;         // two arms of a spiral
            default: at = q.pos + ddir(a0 + kTau * u) * 10.5f; break;                                 // a ring round the ship
        }
        Foe f = Foe::Tick;
        if (!fight && i % 3 == 2) {
            f = R.cast[rng.i(R.castN)];
            if (f == Foe::Note || f == Foe::Loop || f == Foe::Clap || f == Foe::Chord || kFoe[int(f)].cost > 3.0f) f = Foe::Hat;
        }
        if (Enemy* x = spawn(f, inside(at, 24), i & 1, 0.5f)) x->flags |= kRush;
    }
}

void World::stepDirector() {
    Director& D = dir;
    if (dropping && setup.mode != Mode::Listen && passed(beat, dBeat, 4) && beat > dropFrom + 2 && beat < dropTo - 5)  // on every bar another tide
        for (int side = 0; side < 2; ++side) muster(Shape::Pour, phase == Phase::Boss ? 30 : 44 + 2 * setup.record, side);
    if (dropping && setup.mode != Mode::Listen && beat > dropFrom + 0.6 && beat < dropTo - 2 && passed(beat, dBeat, 1)) rush(int(std::floor(beat - dropFrom + 0.01)));
    for (Pend& q : D.pend)
        if (q.at >= 0 && beat >= q.at) {
            if (phase == Phase::Part1 || phase == Phase::Part2 || phase == Phase::Boss) squad(q.f, q.n, q.side);
            q.at = -1;
        }
    if (D.floodAt >= 0 && beat >= D.floodAt) {
        D.floodAt = -1;
        const int s2 = D.floodSide;
        for (int i = 0; i < players; ++i)
            if (p[i].side == s2) hurtPlayer(i, {}, Why::Flood);
        for (int i = 0; i < enemies; ++i)
            if (e[i].on && e[i].side == s2) e[i].on = false, emit(Ev::Pop, e[i].pos, {}, kFoe[int(e[i].type)].r, 0, int(e[i].type), 0, s2);
        for (int i = 0; i < bullets; ++i)
            if (b[i].on && b[i].side == s2) b[i].on = false;
        emit(Ev::SideFlood, {}, {}, 0, 0, 1, 0, s2);
    }
    if (setup.mode == Mode::Listen) return;
    const bool busy = dropping || building;
    const bool fight = phase == Phase::Part1 || phase == Phase::Part2 || (phase == Phase::Boss && !boss.dead);
    if (fight && !busy && D.singleAt >= 0 && beat >= D.singleAt) {  // a single, a little way off: worth the flight
        D.singleAt = phase == Phase::Boss ? beat + 56 : (beat + 44 < phaseEnd - 40 ? beat + 44 : -1);
        if (D.played == (1 << kSingles) - 1) D.played = 0;
        int k = setup.record == 0 && D.played == 0 ? 0 : rng.i(kSingles);
        while ((D.played >> k) & 1) k = (k + 1) % kSingles;
        D.played = u16(D.played | 1 << k);
        const Player& q = p[players > 1 ? rng.i(2) : 0];
        const V2 out = norm(q.pos * -1.0f, ddir(rng.f() * kTau));
        lay(kSingleAt + k, q.pos + rot(out, rng.f(-1.0f, 1.0f)) * 10.5f);
    }
    if (fight && !busy && D.goldAt >= 0 && beat >= D.goldAt) {  // one of the cast in gold: big, tough, and with a single inside
        D.goldAt = -1;
        static const Foe kWho[] = {Foe::Kick, Foe::Snare, Foe::Wobble, Foe::Echo, Foe::Phaser, Foe::Drone};
        Foe f = Foe::Kick;
        for (int n = 0; n < 12; ++n) {
            const Foe c = kRecord[setup.record].cast[rng.i(kRecord[setup.record].castN)];
            for (const Foe w : kWho)
                if (c == w) f = c, n = 99;
        }
        const Player& q = closest({}, p[0].side);
        if (Enemy* x = spawn(f, inside(q.pos + norm(q.pos * -1.0f, ddir(rng.f() * kTau)) * 13.0f, 21), p[0].side, 2)) x->flags = kGold, x->hp = x->hpMax = (26.0f + 6.0f * float(setup.record)) * hpScale();
    }
    switch (phase) {
        case Phase::LeadIn:
            if (beat >= phaseEnd) phaseTo(Phase::Part1);
            break;
        case Phase::Part1:
        case Phase::Part2: {
            if (busy && !rising && !own && D.riseAt >= 0 && D.riseAt < dropTo + 4) D.riseAt = dropTo + 4, phaseEnd = D.riseAt + 48;  // a drop the player earned: the song's comes after it
            if (!busy && !rising && D.riseAt >= 0 && beat >= D.riseAt) D.riseAt = -1, rise();
            if (rising) {
                const float u = sat((beat - riseFrom) / 12);  // the crowd goes up with it: after three bars anybody may drop it
                for (int i = 0; i < players; ++i) {
                    const float was = p[i].hype;
                    p[i].hype = maxv(was, lerp(kept[i], 1.0f, u));
                    if (was < 1 && p[i].hype >= 1) emit(Ev::HypeFull, p[i].pos, {}, 1, 0, i);
                }
                if (!building && beat >= dropFrom - 4) {  // nobody did: the song does it by itself
                    building = own = true, dropBy = 0;
                    for (int i = 0; i < players; ++i) ++p[i].drops;
                    hush();
                }
            }
            if (beat >= D.nextAt && beat < phaseEnd - 10) {
                D.nextAt += 16;
                if (!busy && !(rising && beat > riseFrom + 6)) phrase(phase == Phase::Part2);
            }
            // Too quiet: the next ones come sooner.
            if (!busy && !rising && alive[0] + alive[1] < 5 && D.nextAt - beat > 5 && beat - start > 12 && beat < phaseEnd - 14 && passed(beat, dBeat, 4)) D.nextAt = std::floor(beat / 4 + 1) * 4;
            for (int i = 0; i < players; ++i) {
                const Player& q = p[i];
                if (beat < D.cellAt || q.cells >= q.cellsMax || q.down) continue;
                D.cellAt = beat + (q.cells <= 2 ? 16 : 32);
                for (Pickup& c : pick)
                    if (!c.on) {
                        c = {true, 0, inside(q.pos + ddir(rng.f() * kTau) * 9.0f, 21), 0};
                        break;
                    }
            }
            if (beat >= phaseEnd && !busy) phaseTo(phase == Phase::Part1 ? Phase::Pick1 : Phase::Pick2);
            break;
        }
        case Phase::Pick1:
        case Phase::Pick2: {  // the calm: until everybody has their one cut, then on with it at a bar line, not at once (more that were earned open in the next fight)
            bool all = beat - start >= 8;
            for (int i = 0; i < players; ++i) all = all && (chosen[i] || !p[i].here || p[i].down);
            if (all && phaseEnd > 1e11) phaseEnd = std::floor(beat / 4 + 1e-9) * 4 + (beat - std::floor(beat / 4) * 4 > 2.5 ? 8 : 4);
            if (beat >= phaseEnd) phaseTo(phase == Phase::Pick1 ? Phase::Part2 : Phase::BossIn);
            break;
        }
        case Phase::BossIn:
            if (beat >= phaseEnd) phaseTo(Phase::Boss);
            break;
        case Phase::Boss:
            for (int i = 0; i < players; ++i)
                if (beat >= D.cellAt && p[i].cells < p[i].cellsMax && !p[i].down) {
                    D.cellAt = beat + (p[i].cells <= 2 ? 16 : 32);
                    for (Pickup& c : pick)
                        if (!c.on) {
                            c = {true, 0, inside(p[i].pos + ddir(rng.f() * kTau) * 7.0f, 21), 0};
                            break;
                        }
                }
            if (boss.dead && boss.dying > 10 && !busy) phaseTo(Phase::RunOut);
            break;
        case Phase::RunOut:
            if (beat >= phaseEnd) over = true, won = true, phaseTo(Phase::Over);
            break;
        default: break;
    }
}

}  // namespace rv::sim
