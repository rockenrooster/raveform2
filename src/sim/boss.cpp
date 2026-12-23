// The ten headliners. Each stands on both sides at once; what it does, it does in time. (One function a boss.)
#include "sim/world.h"

namespace rv::sim {

namespace {
float ab(float x) { return x < 0 ? -x : x; }
bool passed(double b, float db, double every, double off = 0) { return std::floor((b - off) / every + 1e-9) != std::floor((b - double(db) - off) / every + 1e-9); }
V2 toward(V2 v, V2 want, float rate) { return v + (want - v) * minv(rate * kDt, 1.0f); }
}  // namespace

int World::addPart(int kind, float r, int side, float hp) {
    BossPart& q = boss.part[boss.parts];
    q = BossPart{};
    q.on = true, q.kind = u8(kind), q.r = r, q.side = u8(side), q.hp = q.hpMax = hp;
    return boss.parts++;
}

void World::bossBegin() {
    boss = Boss{};
    boss.on = true;
    boss.id = setup.record;
    boss.from = beat;
    boss.hp = boss.hpMax = kRecord[setup.record].bossHp * (setup.level == 0 ? 0.75f : (setup.level == 2 ? 1.25f : 1.0f)) * (players > 1 ? 1.5f : 1.0f) * (1 + 0.25f * float(setup.stage));
    boss.needleRate = 1;
    dir.cellAt = beat + 20;
    switch (boss.id) {
        case 0:                                    // SCRATCH: a mask and two hands
            boss.pos = {0, -19};
            addPart(0, 2.4f, 2), addPart(1, 2.1f, 2), addPart(1, 2.1f, 2);
            break;
        case 1:                                    // SUBWOOFER: a core and four cones round it
            boss.pos = {0, 0};
            addPart(0, 2.2f, 2);
            for (int i = 0; i < 4; ++i) addPart(1, 1.6f, i & 1, boss.hpMax * 0.13f);
            break;
        case 2:                                    // LEVIATHAN: a head and eleven rings of body
            boss.pos = {0, -24};
            addPart(0, 2.1f, 2);
            for (int i = 0; i < 11; ++i) addPart(i == 10 ? 2 : 1, 1.45f - 0.05f * float(i), 2);
            break;
        case 3:                                    // METRONOME: the bob, and the hub it swings from
            boss.pos = {0, 0};
            addPart(0, 2.4f, 2), addPart(1, 1.6f, 2);
            break;
        case 4:                                    // MIRRORBALL
            boss.pos = {0, -14};
            addPart(0, 2.5f, 2);
            break;
        case 5:                                    // KING SOUND: a wall that walks
            boss.pos = {0, -17};
            addPart(0, 3.3f, 2);
            for (int i = 0; i < 4; ++i) addPart(1, 0.9f, 2);
            break;
        case 6:                                    // JACKPOT: a machine with three reels
            boss.pos = {0, -15};
            addPart(0, 2.6f, 2);
            for (int i = 0; i < 3; ++i) addPart(1, 0.95f, 2);
            break;
        case 7:                                    // LASER HARP
            boss.pos = {0, -16};
            addPart(0, 2.6f, 0), addPart(0, 2.6f, 1);
            break;
        case 8:                                    // THE CHOIR: eight voices round the record
            boss.pos = {0, 0};
            for (int i = 0; i < 8; ++i) addPart(0, 1.35f, i & 1, boss.hpMax / 8);
            break;
        default:                                   // SILENCE
            boss.pos = {0, -10};
            addPart(0, 2.8f, 2);
            for (int i = 0; i < 4; ++i) addPart(1, 1.0f, i & 1, boss.hpMax * 0.07f);
            break;
    }
    emit(Ev::BossIn, boss.pos, {}, 0, 0, boss.id);
}

void World::bossDie() {
    boss.dead = true;
    boss.dying = 0;
    boss.needleRate = 1;
    for (int i = 0; i < bullets; ++i)
        if (b[i].on) b[i].on = false, emit(Ev::Clear, b[i].pos, {}, 0, 0, 0, 0, b[i].side);
    for (Beam& q : beam) q.on = false;
    for (Blast& q : blast) q.on = false;
    for (Ring& q : ring) q.on = false;
    for (int i = 0; i < enemies; ++i)
        if (e[i].on) e[i].on = false, emit(Ev::Pop, e[i].pos, {}, kFoe[int(e[i].type)].r, 0, int(e[i].type), 0, e[i].side);
    for (int i = 0; i < players; ++i) p[i].score += i64(2500 + 1500 * setup.record) * p[i].mult(), p[i].safe = 30, addHype(i, 0.3f);
    emit(Ev::BossDead, boss.part[0].pos, {}, 0, 0, boss.id);
}

void World::bossStep() {
    Boss& B = boss;
    const float db = dBeat;
    for (int i = 0; i < B.parts; ++i) B.part[i].flash = maxv(0.0f, B.part[i].flash - 6 * kDt);
    B.flash = maxv(0.0f, B.flash - 4 * kDt);
    for (float& s : B.needleShift) s = wrapPi(s);
    if (B.dead) {
        B.dying += db;
        for (float& s : B.needleShift) s *= 1 - 2 * kDt;
        if (B.dying < 6 && passed(beat, db, 0.5)) {
            const BossPart& q = B.part[rng.i(B.parts)];
            emit(Ev::Blast, q.pos + ddir(rng.f() * kTau) * (q.r * rng.f()), {}, 1.6f + 1.6f * rng.f(), 1, 4, 0, 2);
        }
        if (B.dying >= 6 && B.dying - db < 6)
            for (int i = 0; i < B.parts; ++i)
                if (B.part[i].on) B.part[i].on = false, emit(Ev::Blast, B.part[i].pos, {}, 5, 1, 5, 0, 2);
        return;
    }
    const float t = bossT();
    if (t < 8) {  // it arrives
        B.state = 0;
        B.k = t / 8;
    } else if (B.state == 0) {
        B.state = 1, B.t = 0;
        emit(Ev::BossPhase, B.pos, {}, 0, 0, 0, B.id);
    }
    const int ph = B.hp < B.hpMax * 0.33f ? 2 : (B.hp < B.hpMax * 0.68f ? 1 : 0);
    if (ph > B.phase) {
        B.phase = ph;
        emit(Ev::BossPhase, B.part[0].pos, {}, 0, 0, ph, B.id);
        for (int i = 0; i < bullets; ++i)
            if (b[i].on) b[i].on = false, emit(Ev::Clear, b[i].pos, {}, 0, 0, 0, 0, b[i].side);
        for (int i = 0; i < players; ++i)
            for (Pickup& c : pick)
                if (!c.on) {
                    c = {true, 0, inside(B.part[0].pos + ddir(rng.f() * kTau) * 5.0f, 20), 0};
                    break;
                }
    }
    B.t += db;
    const Player& q = closest(B.pos, 2);
    const bool act = B.state > 0 && !dropping && !building;  // the drop silences them
    const float bs = 7.0f;
    const i64 bt = i64(std::floor(beat + 1e-9));
    const int bar4 = int(((bt / 4) % 8 + 8) % 8);
    const float ease = B.state == 0 ? sat(B.k) : 1;

    // A few of the small ones, so there is always something to dance with.
    if (act && passed(beat, db, 16, 8) && alive[0] + alive[1] < 24) {
        later(beat, Foe::Tick, 6 + setup.record / 2, q.side);
        later(beat + 2, setup.record > 2 ? Foe::Hat : Foe::Tick, 4, q.side ^ 1);
    }

    switch (B.id) {
        case 0: {  // ---- SCRATCH. The hands play the record; when one lies on it, the needle goes where the hand goes.
            BossPart &mask = B.part[0], &L = B.part[1], &R = B.part[2];
            const float sway = dsin(float(std::fmod(beat, 16.0)) * kPi / 8);
            mask.pos = {sway * 4.0f, lerp(-34.0f, -20.5f, ease)};
            mask.y = 4.4f;
            mask.ang = kPi / 2 - sway * 0.25f;
            const float cyc = float(std::fmod(beat - B.from, 32.0));
            for (int h = 0; h < 2; ++h) {
                BossPart& H = h ? R : L;
                const float sd = h ? 1.0f : -1.0f;
                const float my = float(std::fmod(cyc + (h ? 16 : 0), 32.0));
                const V2 rest{sd * 13.5f, lerp(-30.0f, -12.5f + 1.2f * dsin(float(std::fmod(beat, 8.0)) * kPi / 4 + float(h)), ease)};
                V2 want = rest;
                float y = 4.2f;
                H.open = true;
                if (B.state > 0 && my >= 8 && my < 16) {
                    // It reaches over the ship, hangs a beat, slams on the bar.
                    if (my < 11) want = q.pos, y = 5.2f, H.k = my;
                    else if (my < 12) want = H.pos, y = 5.6f;
                    else want = H.pos, y = 0.4f;
                    if (my >= 8 && my - db < 8) emit(Ev::Dash, H.pos, {}, 0, 0, 200, h);
                    if (my >= 10.99f && my - db < 10.99f && act) burst(H.pos, 4.0f, 1.0f, 2);
                    if (my >= 12 && my - db < 12) {
                        emit(Ev::Slam, H.pos, {}, 4, 2, 200, h);
                        if (act) {
                            wave(H.pos, 10.5f, 0.38f, 2, angleOf(q.pos - H.pos) + 0.7f, B.phase ? 0.42f : 0.60f, 24, 0);  // (its fall was told by the disc)
                            if (B.phase >= 1) ringOf(H.pos, 10 + 4 * B.phase, 5.5f, q.side, rng.f() * 3);
                        }
                    }
                } else if (B.state > 0 && B.phase >= 1 && my >= 20 && my < 28) {
                    // It lies on the record and scratches: the needle jumps back and forth.
                    const float u = my - 20;
                    want = V2{sd * 9.0f, -9.0f} + V2{0, 1.0f} * (3.2f * dsin(u * kPi * 0.5f * float(1 + B.phase)));
                    y = 0.5f;
                    if (act && h == (bar4 & 1)) {
                        const float sp = 0.55f * float(1 + B.phase) * dcos(u * kPi * 0.5f * float(1 + B.phase)) * kPi * 0.5f;
                        B.needleShift[0] += sp * db, B.needleShift[1] -= sp * db;
                        if (passed(beat, db, 1)) emit(Ev::Cue, H.pos, {}, 0, 0, 1, h);
                    }
                }
                H.pos = lerp(H.pos, want, minv((my >= 8 && my < 11 ? 4.5f : 7.0f) * kDt, 1.0f));
                H.y += (y - H.y) * minv((y < 1 ? 26.0f : 5.0f) * kDt, 1.0f);
                H.ang = kPi / 2 + sd * 0.35f;
                H.tilt = H.y < 1 ? 0.0f : 0.5f;
                if (H.y < 0.9f && !dropping)
                    for (int i = 0; i < players; ++i)
                        if (len2(p[i].pos - H.pos) < sq(H.r * 0.9f)) hurtPlayer(i, H.pos, Why::Boss);
            }
            for (float& s2 : B.needleShift) s2 *= 1 - 0.25f * kDt;
            if (act && passed(beat, db, 4, 2) && mask.open) {
                // The mouth: a fan on the off beat, wider as it tires.
                fan(mask.pos + V2{0, 2}, angleOf(q.pos - mask.pos), 5 + 2 * B.phase, 0.95f, bs, q.side);
                emit(Ev::Cue, mask.pos, {}, 0, 0, 2, 0);
            }
            if (act && B.phase >= 2 && passed(beat, db, 2, 1)) fan(mask.pos + V2{0, 2}, kPi / 2 + sway * 1.1f, 3, 0.3f, bs * 1.2f, q.side ^ 1, 1);
            break;
        }
        case 1: {  // ---- SUBWOOFER. Four cones, two on each side; it breathes, and what it breathes out are walls of sound.
            BossPart& core = B.part[0];
            B.ang += (0.30f + 0.12f * float(B.phase)) * db;
            int left = 0;
            for (int i = 1; i < 5; ++i) left += B.part[i].hp > 0;
            B.anchor = toward(B.anchor, left ? V2{0, 0} : inside(q.pos * 0.3f, 6), 0.8f);
            core.pos = B.anchor + ddir(B.ang * 0.5f) * 2.2f;
            if (len(core.pos) < 3) core.pos = ddir(B.ang) * 3.0f;
            core.y = lerp(9.0f, 0.6f, ease);
            core.open = left == 0 || B.phase == 2;
            for (int i = 1; i < 5; ++i) {
                BossPart& c = B.part[i];
                const float a = B.ang + kTau * float(i - 1) / 4;
                c.pos = ddir(a) * (7.2f + 0.8f * dsin(float(std::fmod(beat, 8.0)) * kPi / 4));
                c.ang = a, c.y = lerp(10.0f, 1.4f, ease);
                c.on = c.hp > 0;
                c.k = maxv(0.0f, c.k - 3 * kDt);
                if (act && c.on && passed(beat, db, 4, float(i - 1))) {
                    c.k = 1;
                    fan(c.pos + ddir(a) * 1.4f, a, 7 + 2 * B.phase, 1.9f, 6.0f, c.side);
                    emit(Ev::Slam, c.pos, ddir(a), 1.6f, 0, 201, i);
                }
            }
            if (act && passed(beat, db, 8, 7))
                if (Ring* r = wave(core.pos, 8.5f, 0.4f, 2, angleOf(q.pos - core.pos) + (rng.f() - 0.5f) * 1.8f, 0.55f - 0.08f * float(B.phase), 27)) r->from = 0;
            if (act && passed(beat, db, 8)) core.k = 1;             // the cone jumps as the wave leaves it
            if (act && !left && passed(beat, db, 1)) fan(core.pos, B.ang * 5, 3 + B.phase, kTau * 0.75f, 6.5f, int(bt & 1));
            break;
        }
        case 2: {  // ---- LEVIATHAN. It swims round and through the record; where it dives, the skin breaks.
            const float w = 0.30f + 0.05f * float(B.phase);
            B.ang += w * db;
            const float rr = 14.5f + 7.0f * dsin(B.ang * 1.7f);
            const V2 want = ddir(B.ang * 1.0f) * rr;
            const V2 old = B.part[0].pos;
            B.part[0].pos = B.state == 0 ? lerp(V2{0, -40}, want, ease) : lerp(B.part[0].pos, want, minv(3.0f * kDt, 1.0f));
            const V2 go = B.part[0].pos - old;
            if (len2(go) > 1e-8f) B.part[0].ang = angleOf(go);
            for (int i = 0; i < B.parts; ++i) {
                BossPart& c = B.part[i];
                if (i > 0) {
                    const V2 g = B.part[i - 1].pos - c.pos;
                    const float l = len(g), gap = i == 1 ? 3.0f : 1.55f;
                    if (l > gap) c.pos += g * ((l - gap) / l);
                    c.ang = angleOf(g);
                }
                const float hgt = dsin(float(std::fmod(beat, 16.0)) * kPi / 4 - float(i) * 0.52f);
                c.y = 1.0f + 2.4f * hgt;
                c.open = hgt > 0.05f || i == 0;                 // a crest is soft, a trough is under the surface
                c.k = hgt;
                if (act && c.y < 1.0f && !dropping)
                    for (int k = 0; k < players; ++k)
                        if (len2(p[k].pos - c.pos) < sq(c.r * 0.85f + 0.3f)) hurtPlayer(k, c.pos, Why::Boss);
            }
            if (act && passed(beat, db, 4, 3))                      // it sings: rings from the head
                if (Ring* r = wave(B.part[0].pos, 7.5f, 0.34f, (bar4 & 1) ? q.side : q.side ^ 1, angleOf(q.pos - B.part[0].pos), 0.75f, 18)) r->from = 0;
            if (act && passed(beat, db, 4)) emit(Ev::Cue, B.part[0].pos, {}, 0, 0, 3, 0);
            if (act && passed(beat, db, 2, 1))
                for (int i = 2; i < B.parts; i += 4 - B.phase) {
                    const V2 n = perp(ddir(B.part[i].ang));
                    fire(B.part[i].pos, n * 5.5f, q.side), fire(B.part[i].pos, n * -5.5f, q.side);
                }
            if (act && B.phase >= 1 && passed(beat, db, 16, 12)) burst(q.pos, 4.2f, 3.0f, q.side), burst(inside(q.pos + ddir(rng.f() * 6) * 6.0f, 22), 4.2f, 3.5f, q.side);
            break;
        }
        case 3: {  // ---- METRONOME. The bob crosses the record twice a bar. It is on one side going out and on the other coming back.
            const float per = B.phase == 2 ? 2.0f : 4.0f;       // beats a swing
            const float u = float(std::fmod(beat, double(per) * 2)) / per;
            const float s2 = dcos(u * kPi);                      // -1..1 over one swing
            B.ang += 0.045f * db * (1 + 0.6f * float(B.phase));
            const V2 ax = ddir(B.ang * 4 + 0.6f);
            BossPart &bob = B.part[0], &hub = B.part[1];
            bob.pos = ax * (s2 * 19.0f * ease);
            bob.y = 1.1f + 3.4f * s2 * s2 + (1 - ease) * 14;
            bob.ang = angleOf(ax), bob.k = s2, bob.k2 = B.ang * 4 + 0.6f;
            bob.side = 2;
            bob.open = ab(s2) > 0.50f;                           // slow at the ends: strike there
            hub.pos = ddir(B.ang * 4 + 2.2f) * 1.4f, hub.y = 11.5f, hub.open = false, hub.on = true;
            hub.side = 3;                                        // out of reach
            if (act && ab(s2) < 0.75f && !dropping)
                for (int k = 0; k < players; ++k)
                    if (len2(p[k].pos - bob.pos) < sq(bob.r * 0.8f + 0.2f)) hurtPlayer(k, bob.pos, Why::Boss);
            if (act && passed(beat, db, double(per))) {          // tock
                emit(Ev::Slam, bob.pos, {}, 2.4f, 0, 203, 0);
                ringOf(bob.pos, 10 + 3 * B.phase, 6.0f, int(i64(beat / double(per)) & 1), B.ang * 9);
            }
            if (act && passed(beat, db, B.phase ? 8 : 12, 4)) {  // the second hand
                if (Beam* bm = line(ax * 1.2f, ax * 25.0f, 0.3f, 2.0f, 3.0f, q.side)) bm->spin = (bar4 & 1 ? 1.0f : -1.0f) * (0.26f + 0.05f * float(B.phase));  // a ship can outrun it
            }
            if (act && B.phase >= 1 && passed(beat, db, 16)) later(beat, Foe::Loop, 8, q.side);
            break;
        }
        case 4: {  // ---- MIRRORBALL. It rolls after you, throws light across the floor, and hands your shots back.
            BossPart& ball = B.part[0];
            const V2 to = norm(q.pos - ball.pos);
            if (B.state > 0) {
                const bool dash = std::fmod(beat - B.from, 16.0) >= 12;
                if (passed(beat - B.from, db, 16, 10) && act) {   // it looks where it will roll, then goes
                    B.k2 = angleOf(to);
                    if (Beam* bm = line(ball.pos, ball.pos + ddir(B.k2) * 45.0f, 1.6f, 2.0f, 0, 2)) bm->kind = 1;
                }
                if (passed(beat - B.from, db, 16, 12) && act) B.vel = ddir(B.k2) * 22.0f, emit(Ev::Dash, ball.pos, ddir(B.k2), 1, 0, 204, 0);
                B.vel = dash ? B.vel * (1 - 0.35f * kDt) : toward(B.vel, to * (std::fmod(beat - B.from, 16.0) >= 10 ? 0.6f : 3.0f + float(B.phase)), 1.6f);
                ball.pos += B.vel * kDt;
                const float l = len(ball.pos);
                if (l > 22.5f) {                                  // it bounces off the rim
                    const V2 n = ball.pos * (1 / l);
                    ball.pos = n * 22.5f;
                    const float o = dot(B.vel, n);
                    if (o > 0) {
                        B.vel -= n * (1.9f * o);
                        if (o > 8 && act) ringOf(ball.pos, 14, 6.5f, q.side), emit(Ev::Slam, ball.pos, {}, 3, 1, 204, 0);
                    }
                }
            } else {
                ball.pos = lerp(V2{0, -34}, V2{0, -14}, ease);
            }
            ball.y = 2.4f + (1 - ease) * 10;
            ball.ang = angleOf(B.vel), ball.k += len(B.vel) * kDt / 2.4f;
            B.ang += (0.35f + 0.12f * float(B.phase)) * db;
            if (act && passed(beat, db, 0.5)) {                   // spots of light that wander over the floor
                const int n = 2 + B.phase;
                for (int i = 0; i < n; ++i) fire(ball.pos, ddir(B.ang * 2.0f + kTau * float(i) / float(n)) * 6.2f, int((bt >> 1) & 1), 4, 0.36f);
            }
            if (act && passed(beat, db, 8, 6)) line(ball.pos, ball.pos + ddir(angleOf(to)) * 40.0f, 0.4f, 1.5f, 0.7f, q.side);
            if (act && !dropping)
                for (int k = 0; k < players; ++k)
                    if (len2(p[k].pos - ball.pos) < sq(ball.r * 0.9f + 0.3f)) hurtPlayer(k, ball.pos, Why::Boss);
            break;
        }
        case 5: {  // ---- KING SOUND. Each step shakes the record; the big cones push, the small ones spit.
            BossPart& body = B.part[0];
            const V2 to = q.pos - body.pos;
            const float an = angleOf(to), da = wrapPi(an - body.ang);
            if (B.state == 0) body.pos = lerp(V2{0, -36}, V2{0, -17}, ease), body.ang = kPi / 2;
            else body.ang += clampv(da, -0.55f * kDt, 0.55f * kDt);
            const float st = float(std::fmod(beat, 2.0));
            if (B.state > 0 && !dropping) body.pos = inside(body.pos + ddir(body.ang) * ((st < 0.5f ? 5.4f : 0.0f) * (len(to) > 7 ? 1.0f : 0.0f) * kDt), 20);
            if (len(body.pos) < 4.5f) body.pos = norm(body.pos, {0, -1}) * 4.5f;
            body.y = 3.4f + 0.35f * dsin(sat(st * 2) * kPi);
            for (int i = 1; i < 5; ++i) {
                BossPart& l = B.part[i];
                const float a = body.ang + (i & 1 ? 1.0f : -1.0f) * (i > 2 ? 2.3f : 0.85f);
                l.pos = body.pos + ddir(a) * 3.1f;
                l.ang = body.ang, l.y = 2.9f, l.side = 3;          // legs: only to look at
                l.k = ((bt + i) & 1) ? dsin(sat(st) * kPi) : 0;
            }
            if (act && passed(beat, db, 2)) emit(Ev::Slam, body.pos, {}, 3.4f, 0, 205, 0);
            if (act && passed(beat, db, 8, 7))
                if (Ring* r = wave(body.pos, 10, 0.42f, 2, body.ang + (rng.f() - 0.5f) * 1.8f, 0.62f - 0.05f * float(B.phase), 26)) r->from = 0;
            if (act && passed(beat, db, 8)) body.k = 1;
            if (act && passed(beat, db, 4, 2)) fan(body.pos + ddir(body.ang) * 2.6f, body.ang, 5 + 3 * B.phase, 1.5f, bs * 0.9f, q.side), body.k2 = 1;
            if (act && B.phase >= 1 && passed(beat, db, 1, 0.5)) fire(body.pos + ddir(body.ang + 0.4f) * 3.0f, ddir(an) * (bs * 1.35f), q.side ^ (int(bt) & 1), 1, 0.24f);
            if (act && B.phase >= 2 && passed(beat, db, 16, 8)) line(body.pos, body.pos + ddir(body.ang) * 40.0f, 1.5f, 3.0f, 2.0f, q.side);
            body.k = maxv(0.0f, body.k - 2.5f * kDt), body.k2 = maxv(0.0f, body.k2 - 3.5f * kDt);
            if (act)
                for (int k = 0; k < players; ++k)
                    if (len2(p[k].pos - body.pos) < sq(body.r * 0.85f)) hurtPlayer(k, body.pos, Why::Boss);
            break;
        }
        case 6: {  // ---- JACKPOT. It spins its reels every eight beats; what comes up is what you get.
            BossPart& m = B.part[0];
            m.pos = {5.0f * dsin(float(std::fmod(beat, 32.0)) * kPi / 16), lerp(-34.0f, -15.5f, ease)};
            m.ang = kPi / 2, m.y = 0.0f;
            const float cyc = float(std::fmod(beat - B.from, 8.0));
            for (int i = 1; i < 4; ++i) {
                BossPart& r = B.part[i];
                r.pos = m.pos + V2{(float(i) - 2) * 2.0f, 2.2f};
                r.y = 6.6f + (1 - ease) * 8;
                const bool spinning = cyc < 2.0f + 0.5f * float(i);
                if (spinning) r.ang += 13 * kDt * float(1 + (i & 1));
                else r.ang = std::floor(r.ang / (kTau / 8) + 0.5f) * (kTau / 8);
                if (passed(beat - B.from, db, 8, 2.0 + 0.5 * i)) emit(Ev::Cue, r.pos, {}, float(i), 0, 6, i);
            }
            m.open = cyc > 3.5f || dropping;                      // while they spin, the case is shut
            if (act && passed(beat - B.from, db, 8, 3.5)) {
                B.step = rng.i(4);
                emit(Ev::Cue, m.pos, {}, float(B.step), 0, 7, B.step);
                if (B.step == 0) {                                // tiles fall in rows with a hole
                    const int hole = rng.i(9);
                    for (int row = 0; row < 2 + B.phase; ++row)
                        for (int k = 0; k < 11; ++k)
                            if (ab(float(k - hole - (row & 1) * 2)) > 0.6f) fire({-20.0f + 4.0f * float(k), -21.0f - 3.4f * float(row)}, {0, 6.4f}, q.side, 3, 0.55f);
                } else if (B.step == 1) later(beat, Foe::Peak, 5 + B.phase, q.side);
                else if (B.step == 2) {                           // coins, everywhere
                    for (int k = 0; k < 3; ++k) burst(inside(q.pos + ddir(rng.f() * kTau) * (rng.f() * 7), 23), 2.8f, 2.0f + 0.5f * float(k), q.side);
                    ringOf(m.pos, 20 + 4 * B.phase, 6.0f, q.side);
                } else later(beat, Foe::ArpHead, 1 + B.phase / 2, q.side), fan(m.pos, kPi / 2, 9, 2.2f, bs, q.side ^ 1);
            }
            if (act && B.phase >= 1 && passed(beat, db, 2)) fan(m.pos + V2{0, 1.5f}, angleOf(q.pos - m.pos), 2 + B.phase, 0.5f, bs * 1.15f, q.side, 1);
            break;
        }
        case 7: {  // ---- LASER HARP. One on each side. Strings of light across the record; the song plucks them.
            for (int i = 0; i < 2; ++i) {
                BossPart& h = B.part[i];
                const float a = (i ? 0.0f : kPi) - kPi / 2 + 0.35f * dsin(float(std::fmod(beat, 32.0)) * kPi / 16);
                h.pos = ddir(a) * lerp(40.0f, 17.0f, ease);
                h.ang = angleOf(h.pos * -1.0f), h.y = 0;
                h.k = maxv(0.0f, h.k - 2.4f * kDt);
            }
            if (act) {
                const int every = B.phase == 2 ? 1 : 2;
                if (passed(beat, db, every)) {                     // the next note of the tune picks the string
                    const int k = setup.hooks ? int(setup.hook[(bt / every) % setup.hooks].pitch) : int(bt * 5);
                    const float lane = (float(k % 12) / 11 - 0.5f) * 30.0f;
                    const int s2 = int((bt / 4) & 1);
                    const BossPart& h = B.part[s2];
                    const V2 dirv = norm(h.pos * -1.0f), sd = perp(dirv);
                    line(sd * lane - dirv * 26.0f, sd * lane + dirv * 26.0f, 0.30f, 2.0f, 0.75f, s2);
                    if (B.phase >= 1) line(sd * (lane > 0 ? lane - 15 : lane + 15) - dirv * 26.0f, sd * (lane > 0 ? lane - 15 : lane + 15) + dirv * 26.0f, 0.30f, 2.0f, 0.75f, s2);
                    B.part[s2].k = 1;
                }
                if (passed(beat, db, 4, 2)) fan(B.part[q.side].pos, angleOf(q.pos - B.part[q.side].pos), 3 + 2 * B.phase, 0.9f, bs * 0.95f, q.side);
                if (passed(beat, db, 16, 8))
                    if (Beam* bm = line({0, 0}, ddir(rng.f() * kTau) * 26.0f, 0.3f, 2, 6, q.side ^ 1)) bm->spin = 0.5f;
            }
            break;
        }
        case 8: {  // ---- THE CHOIR. Eight voices, four on each side, singing in turn; a silent one can be sung over.
            B.ang += 0.06f * db * float(1 + B.phase);
            int left = 0;
            for (int i = 0; i < 8; ++i) {
                BossPart& v = B.part[i];
                const float a = B.ang + kTau * float(i) / 8;
                v.pos = ddir(a) * lerp(38.0f, 19.5f, ease);
                v.ang = a + kPi, v.y = 0;
                v.on = v.hp > 0;
                left += v.on;
                v.k = maxv(0.0f, v.k - 1.6f * kDt);
                const bool turn2 = int((bt / 2) % 8) == i;
                if (act && v.on && turn2 && passed(beat, db, 2)) {
                    v.k = 1;
                    emit(Ev::Cue, v.pos, {}, float(i) / 7, 0, 8, i);
                    fan(v.pos + ddir(v.ang), angleOf(q.pos - v.pos), 5 + 2 * B.phase, 0.9f, bs * 0.95f, v.side);
                    if (B.phase >= 1) wave(v.pos, 8, 0.32f, v.side, v.ang, 0.4f, 16);
                }
            }
            if (left == 0 && !B.dead) bossDie();
            if (act && passed(beat, db, 16)) {                      // all together: a chord of light
                const int s2 = int((bt / 16) & 1);
                for (int i = 0; i < 4; ++i) line(ddir(B.ang + kTau * float(i) / 8) * 25.0f, ddir(B.ang + kTau * float(i) / 8 + kPi) * 25.0f, 0.28f, 3.0f, 1.0f, s2);
            }
            break;
        }
        default: {  // ---- SILENCE. It swallows the band, one player at a time; every shard broken brings one back.
            BossPart& v = B.part[0];
            const float a = float(std::fmod(beat, 64.0)) * kPi / 16;
            const V2 want = ddir(a) * (9.0f + 4.0f * dsin(a * 3));
            v.pos = B.state == 0 ? lerp(V2{0, -36}, want, ease) : lerp(v.pos, want, minv(1.6f * kDt, 1.0f));
            v.y = 3.0f, v.ang += 0.5f * kDt;
            int left = 0;
            for (int i = 1; i < 5; ++i) {
                BossPart& c = B.part[i];
                const float an = -a * 2 + kTau * float(i) / 4;
                c.pos = v.pos + ddir(an) * 5.4f;
                c.y = 2.0f, c.ang = an;
                c.on = c.hp > 0;
                left += c.on;
                if (act && c.on && passed(beat, db, 4, float(i - 1))) fan(c.pos, angleOf(q.pos - c.pos), 3 + B.phase, 0.6f, bs, c.side), emit(Ev::Cue, c.pos, {}, float(i), 0, 9, i);
            }
            B.eaten = 0;                                            // it holds the song in its shards: break one, and that layer plays again
            for (int i = 1; i < 5; ++i) B.eaten = u8(B.eaten | (B.part[i].on ? 1 << (i - 1) : 0));
            v.open = left < 3;
            if (left == 0 && passed(beat, db, 32)) {                // they grow back, weaker
                for (int i = 1; i < 5; ++i) B.part[i].hp = B.part[i].hpMax * 0.6f, B.part[i].on = true;
                emit(Ev::BossPhase, v.pos, {}, 0, 0, 3, B.id);
            }
            if (act) {
                if (!dropping)                                       // it draws you in
                    for (int k = 0; k < players; ++k) {
                        const V2 g = v.pos - p[k].pos;
                        const float l = len(g);
                        if (l < 14 && l > 0.5f) p[k].vel += norm(g) * ((14 - l) * (0.75f + 0.25f * float(B.phase)) * kDt);
                        if (l < v.r * 0.85f) hurtPlayer(k, v.pos, Why::Boss);
                    }
                if (passed(beat, db, 1)) fan(v.pos, B.ang += 0.41f, 2 + B.phase, kTau * float(1 + B.phase) / float(2 + B.phase), 5.8f, int((bt >> 2) & 1));
                if (passed(beat, db, 16, 12)) dir.floodAt = beat + 4, dir.floodSide = q.side, emit(Ev::SideFlood, {}, {}, 4, 0, 0, 0, q.side, beat + 4);
                if (B.phase >= 1 && passed(beat, db, 8, 3))
                    if (Ring* r = wave(v.pos, 10, 0.4f, 2, angleOf(q.pos - v.pos) + (rng.f() - 0.5f) * 1.6f, 0.45f, 27)) r->from = 0;
            }
            break;
        }
    }
    B.pos = B.part[0].pos;
}

}  // namespace rv::sim
