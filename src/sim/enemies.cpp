// How each sound moves. Beats are the clock: a hop on the beat, a charge on the one, a wire that snaps on two and four.
#include "sim/world.h"

namespace rv::sim {

namespace {
float ab(float x) { return x < 0 ? -x : x; }
bool passed(double b, float db, double every, double off = 0) {  // did a multiple of `every` go by in this step?
    return std::floor((b - off) / every + 1e-9) != std::floor((b - double(db) - off) / every + 1e-9);
}
V2 toward(V2 v, V2 want, float rate) { return v + (want - v) * minv(rate * kDt, 1.0f); }
}  // namespace

void World::stepEnemies() {
    const float turn = kTau / 8;  // the needle, radians a beat
    // Who stands on whom: neighbours push apart, every other step.
    if (tick & 1) {
        constexpr int G = 20;
        i16 head[G * G], next[kMaxEnemies];
        for (i16& h : head) h = -1;
        for (int i = 0; i < enemies; ++i) {
            Enemy& x = e[i];
            if (!x.on || x.type == Foe::Note || x.type == Foe::Loop || x.type == Foe::ArpBody || x.type == Foe::Drone || (x.type == Foe::Crackle && x.link >= 0)) continue;
            const int cx = clampv(int((x.pos.x + 27) * 0.37f), 0, G - 1), cy = clampv(int((x.pos.y + 27) * 0.37f), 0, G - 1);
            for (int yy = maxv(cy - 1, 0); yy <= minv(cy + 1, G - 1); ++yy)
                for (int xx = maxv(cx - 1, 0); xx <= minv(cx + 1, G - 1); ++xx)
                    for (int k = head[yy * G + xx]; k >= 0; k = next[k]) {
                        Enemy& y = e[k];
                        if (y.side != x.side) continue;
                        const V2 d = x.pos - y.pos;
                        const float r = (kFoe[int(x.type)].r + kFoe[int(y.type)].r) * 0.95f, l2 = len2(d);
                        if (l2 >= r * r || l2 < 1e-6f) continue;
                        const float l = std::sqrt(l2), m = (r - l) * 0.5f;
                        const V2 n = d * (1 / l);
                        const float wx = x.type == Foe::Sub ? 0.1f : 1.0f, wy = y.type == Foe::Sub ? 0.1f : 1.0f;
                        x.pos += n * (m * wx * 0.6f), y.pos -= n * (m * wy * 0.6f);
                    }
            next[i] = head[cy * G + cx], head[cy * G + cx] = i16(i);
        }
    }
    for (int i = 0; i < enemies; ++i) {
        Enemy& x = e[i];
        if (!x.on) continue;
        const FoeDef& d = kFoe[int(x.type)];
        const bool live = x.side == 2 || active(x.side);
        const float pace = (live ? 1.0f : 0.25f) * drag, dt = kDt * pace, db = dBeat * pace;
        x.flash = maxv(0.0f, x.flash - 7 * kDt);
        if (x.birth > 0) {
            x.birth -= dBeat;
            if (x.type == Foe::Crackle) {
                if (x.link >= 0) x.pos = slot(flock[x.link], x.k);  // it comes up where its figure is by then
            } else if (x.birth <= 0) {
                emit(Ev::Land, x.pos, {}, d.r, 0, int(x.type), 0, x.side);
            }
            continue;
        }
        x.age += db;
        // In the air.
        if (x.y > 0 || x.vy > 0) {
            x.vy -= 21 * kDt;
            x.y += x.vy * kDt;
            x.spin += 9 * kDt;
            if (x.y <= 0) {
                if (x.vy < -3.5f && x.type != Foe::Crackle) emit(Ev::Slam, x.pos, {}, d.r, 0, int(x.type), 0, x.side);
                x.y = 0, x.vy = 0;
            }
        }
        const Player& q = closest(x.pos, x.side);
        const V2 to = q.pos - x.pos;
        const float dist = len(to);
        const V2 n = dist > 1e-4f ? to * (1 / dist) : V2{0, 1};
        if (x.stun > 0) {
            x.stun -= dBeat;
            x.vel = x.vel * (1 - minv(2.6f * kDt, 1.0f));
            x.pos = inside(x.pos + x.vel * kDt, 25.4f);
            continue;
        }
        x.t += db;

        // The needle: what it touches answers together, on the beat. (From record 4 on also between two beats; a note of the tune sounds on its
        // own sixteenth and fires with the others.) Told ahead, so that the sound is there on time and the eye sees it coming.
        const int sd = x.side == 2 ? q.side : x.side;
        const double grid = setup.record < 3 ? 1.0 : 0.5;
        if (live && x.type != Foe::Drone && x.type != Foe::Crackle && x.playAt < 0 && x.fireAt < 0) {
            const float rel = wrapPi(angleOf(x.pos) - needle(sd)) * needleDir(sd);
            if (rel > 0 && rel < turn * 0.5f * maxv(boss.on ? ab(boss.needleRate) : 1.0f, 0.4f)) {
                const double at = beat + double(rel / turn);
                const bool tune = x.flags & kMelody;
                x.fireAt = std::floor(at / grid + 0.999) * grid;
                if (x.fireAt < beat + 0.4 * grid) x.fireAt += grid;
                x.playAt = tune ? std::floor(at * 4 + 0.5) / 4 : x.fireAt;
                if (x.playAt <= beat) x.playAt = beat + 1e-6;
                emit(Ev::Ahead, x.pos, {}, clampv(x.height, 0.0f, 1.0f), tune ? 1.0f : 0.55f, int(x.type), tune ? int(x.k) : 0, sd, x.playAt);
            }
        }
        if (x.playAt >= 0 && beat >= x.playAt) x.playAt = -1, x.flash = maxv(x.flash, 0.7f), emit(Ev::Play, x.pos, {}, x.height, d.r, int(x.type), 0, sd);
        const bool play = x.fireAt >= 0 && beat >= x.fireAt;
        if (play) x.fireAt = -1;
        const bool shoots = play && live && d.plays && !dropping && !building && (dist > 3.2f || x.type == Foe::Sub) && hashf(u32(x.id) * 31u + u32(i64(beat * 2 + 0.5)) * 7u) < thin();
        const float bs = 7.2f;

        switch (x.type) {
            case Foe::Crackle: stepCrackle(x, n, dist, live); break;
            case Foe::Tick: {  // one hop a beat
                const float ph = float(beat - std::floor(beat));
                if (passed(beat, dBeat, 1)) x.dir = rot(n, (hashf(u32(x.id) * 7u + u32(i64(beat))) - 0.5f) * 0.9f);
                const float hop = ph < 0.5f ? std::sqrt(ph * 2) * (1 - ph * 2) * 5.2f : 0;
                x.vel = toward(x.vel, x.dir * (d.speed * hop), 16);
                break;
            }
            case Foe::Note:
                x.vel = toward(x.vel, (x.home - x.pos) * 3.0f, 6);
                if (shoots) fan(x.pos, angleOf(to), (x.flags & kElite) ? 3 : 1, 0.5f, bs, sd);
                break;
            case Foe::Kick:  // looks on the one, charges on three
                if (x.state == 0) {
                    x.vel = toward(x.vel, n * d.speed, 5);
                    x.dir = n;
                    if (passed(beat, dBeat, 4) && live && dist < 22) x.state = 1, x.t = 0, emit(Ev::Dash, x.pos, n, 0, 0, int(x.type), 0, x.side);
                } else if (x.state == 1) {
                    x.vel = toward(x.vel, x.dir * -1.2f, 8);
                    x.dir = x.t < 1.3f ? norm(lerp(x.dir, n, 6 * kDt), n) : x.dir;
                    if (x.t >= 2) x.state = 2, x.t = 0, emit(Ev::Dash, x.pos, x.dir, 1, 0, int(x.type), 0, x.side);
                } else {
                    x.vel = x.dir * (23.0f * (1 - 0.55f * x.t));
                    if (x.t >= 1.1f || len(x.pos) > 25) x.state = 0, x.t = 0;
                }
                break;
            case Foe::Hat:
                if (passed(beat, dBeat, 0.5)) {
                    const bool lr = (i64(beat * 2) + x.id) & 1;
                    x.dir = rot(n, (lr ? 1.0f : -1.0f) * (dist < 5 ? 1.5f : 0.85f));
                }
                x.vel = toward(x.vel, x.dir * d.speed, 14);
                x.spin += 7 * dt;
                if (shoots) fire(x.pos, n * (bs * 1.25f), sd, 1, 0.24f);
                break;
            case Foe::Snare: {  // keeps its distance; on the one it lays a wire, on two or four it snaps
                const float want = dist < 6.5f ? -1.0f : (dist > 9.5f ? 1.0f : 0.0f);
                x.vel = toward(x.vel, n * (want * d.speed) + perp(n) * (d.speed * (x.k > 0.5f ? 0.7f : -0.7f)), 4);
                if (live && !dropping && !building && passed(beat, dBeat, 8, x.k > 0.5f ? 4 : 0)) {
                    const V2 at = q.pos + q.vel * 0.35f;
                    const float a = angleOf(to) + kPi / 2 + (x.k - 0.5f) * 1.2f;
                    line(at - ddir(a) * 7.0f, at + ddir(a) * 7.0f, 0.24f, 2.0f, 0.55f, x.side);
                }
                break;
            }
            case Foe::Wobble:
                x.vel = toward(x.vel, n * d.speed + perp(n) * (dsin(float(std::fmod(beat, 64.0)) * kPi + x.k * 6) * 3.6f), 5);
                break;
            case Foe::Wob2:
                x.vel = toward(x.vel, n * d.speed, 3.2f);
                break;
            case Foe::Echo: {  // circles in, its shadows half a beat behind each other
                const float orbit = maxv(2.0f, 9.0f - x.age * 0.22f), out = dist - orbit;
                x.vel = toward(x.vel, norm(n * (out * 0.5f) + perp(n) * (x.k > 0.5f ? 1.0f : -1.0f)) * d.speed, 6);
                if (passed(beat, dBeat, 0.5)) x.trail[2] = x.trail[1], x.trail[1] = x.trail[0], x.trail[0] = x.pos;
                if (shoots) {
                    fire(x.pos, n * bs, sd);
                    for (const V2& t : x.trail) fire(t, norm(q.pos - t) * (bs * 0.8f), sd);
                }
                break;
            }
            case Foe::Chord: {  // three that turn round their middle; link names the first of them
                const int a = x.link;
                if (a >= 0 && a < kMaxEnemies && e[a].on) {
                    Enemy& lead = e[a];
                    if (a == i) lead.home += norm(q.pos - lead.home) * (d.speed * dt), lead.spin += 0.62f * dt;
                    const V2 want = lead.home + ddir(lead.spin + x.k) * 2.9f;
                    x.vel = toward(x.vel, (want - x.pos) * 7.0f, 12);
                } else {  // their first is gone: the next takes the lead
                    int nl = -1;
                    for (int k = 0; k < enemies; ++k)
                        if (e[k].on && e[k].type == Foe::Chord && e[k].link == a && k != a) nl = nl < 0 ? k : nl;
                    if (nl >= 0) {
                        e[nl].home = nl == i ? x.pos : e[nl].pos, e[nl].spin = 0;
                        const int old = a;
                        for (int k = 0; k < enemies; ++k)
                            if (e[k].on && e[k].type == Foe::Chord && e[k].link == old) e[k].link = i16(nl);
                    }
                    x.vel = toward(x.vel, n * d.speed, 4);
                }
                if (shoots) fire(x.pos, n * bs, sd);
                break;
            }
            case Foe::Loop: {  // the ring closes a step a beat; `k` its angle, `height` untouched, vel.x its radius
                const float rad = 11.0f - std::floor(x.t) * 1.15f;
                const float ease = float(sat(fract(x.t) * 5));
                const float r = maxv(rad + 1.15f * (1 - ease), 2.2f);
                x.dir = {r, 0};
                x.pos = x.home + ddir(x.k) * r;
                x.vel = {};
                if (x.t > 9) x.on = false, emit(Ev::Pop, x.pos, {}, d.r, 0, int(x.type), 0, x.side);
                break;
            }
            case Foe::Siren:
                x.vel = toward(x.vel, (x.home - x.pos) * 4.0f, 6);
                if (shoots) {
                    const float a = angleOf(to) - 0.85f * (x.k > 0.5f ? 1.0f : -1.0f);
                    if (Beam* bm = line(x.pos, x.pos + ddir(a) * 24.0f, 0.26f, 1.5f, 2.0f, x.side, i)) bm->spin = 0.95f * (x.k > 0.5f ? 1.0f : -1.0f);
                }
                break;
            case Foe::Clap: {  // pairs: they take their stand either side of you, then meet in the middle
                const bool first = x.k < 0.5f;
                if (x.state == 0) {
                    if (passed(beat, dBeat, 4) || x.t == db) x.home = q.pos + q.vel * 0.2f, x.dir = ddir(float(i64(beat / 4) % 5) * 1.25f + float(x.link & 7));
                    const V2 want = x.home + x.dir * (first ? 6.2f : -6.2f);
                    x.vel = toward(x.vel, (want - x.pos) * 4.5f, 10);
                    if (x.t >= 2.5f && passed(beat, dBeat, 4)) {
                        x.state = 1, x.t = 0;
                        if (first && live) burst(x.home, 2.6f, 2.0f, x.side);
                    }
                } else if (x.state == 1) {
                    x.vel = toward(x.vel, (x.home + x.dir * (first ? 6.8f : -6.8f) - x.pos) * 6.0f, 12);
                    if (x.t >= 1.72f) x.state = 2, x.t = 0;
                } else {
                    const V2 want = x.home + x.dir * (first ? 0.9f : -0.9f);
                    x.vel = toward(x.vel, (want - x.pos) * 26.0f, 60);
                    if (x.t >= 1.3f) x.state = 0, x.t = 0;
                }
                break;
            }
            case Foe::Sub:
                x.vel = toward(x.vel, n * d.speed, 2);
                if (passed(beat, dBeat, 4)) emit(Ev::Slam, x.pos, {}, 2.4f, 1, int(x.type), 0, x.side);
                if (shoots) ringOf(x.pos, 18, 5.4f, sd, x.k * 6, 0);
                if (live && !dropping && !building && passed(beat, dBeat, 8, 3)) wave(x.pos, 9.5f, 0.35f, x.side, angleOf(to) + (x.k - 0.5f) * 2.4f, 0.55f, 15);
                break;
            case Foe::Glitch:
                x.vel = toward(x.vel, {}, 8);
                if (passed(beat, dBeat, 4, 0.5 + 2 * double(x.id & 1))) {
                    emit(Ev::Teleport, x.pos, {}, 0, 0, int(x.type), 0, x.side);
                    const float a = hashf(u32(x.id) * 131u + u32(i64(beat))) * kTau;
                    x.pos = inside(q.pos + ddir(a) * (4.6f + 2.4f * x.k), 24);
                    emit(Ev::Teleport, x.pos, {}, 1, 0, int(x.type), 0, x.side);
                    x.state = 1;
                }
                if (x.state == 1 && passed(beat, dBeat, 4, 1.5 + 2 * double(x.id & 1))) {
                    x.state = 0;
                    if (live) fan(x.pos, angleOf(q.pos - x.pos), 2, 0.34f, bs * 1.1f, sd, 1);
                }
                break;
            case Foe::ArpHead: {
                const V2 want = norm(q.pos + perp(n) * (dsin(float(std::fmod(beat, 64.0)) * 0.9f + x.k * 6) * 5.0f) - x.pos, n);
                const float a = angleOf(x.dir), da = wrapPi(angleOf(want) - a);
                x.dir = ddir(a + clampv(da, -2.5f * dt, 2.5f * dt));
                x.vel = x.dir * d.speed;
                if (shoots) fan(x.pos, angleOf(to), 3, 0.5f, bs, sd);
                break;
            }
            case Foe::ArpBody: {
                if (x.link >= 0 && x.link < kMaxEnemies && e[x.link].on) {
                    const Enemy& a = e[x.link];
                    const V2 g = a.pos - x.pos;
                    const float l = len(g), gap = a.type == Foe::ArpHead ? 1.05f : 0.86f;
                    if (l > gap) x.pos += g * ((l - gap) / l);
                    x.dir = norm(g, x.dir);
                    x.vel = {};
                    if (shoots && (x.id & 1)) fire(x.pos, perp(x.dir) * (bs * 0.8f), sd), fire(x.pos, perp(x.dir) * (-bs * 0.8f), sd);
                } else {
                    x.type = Foe::ArpHead;
                    x.dir = n;
                }
                break;
            }
            case Foe::Peak:
                x.vel = toward(x.vel, n * d.speed, 3);
                if (x.state == 0 && dist < 3.2f && live) x.state = 1, x.t = 0, burst(x.pos, 3.0f, 1.5f, x.side);
                if (x.state == 1) {
                    x.vel = x.vel * (1 - 6 * kDt);
                    if (x.t >= 1.5f) x.state = 2, area(x.pos, 3.2f, 4.0f * hpScale(), x.side, 0, 6), x.on = false, emit(Ev::Kill, x.pos, {}, d.r, 0, int(x.type), 0, x.side);
                }
                break;
            case Foe::Drone: {
                x.vel = toward(x.vel, norm(q.pos + ddir(x.k * 6 + float(std::fmod(beat, 64.0)) * 0.4f) * 3.0f - x.pos) * d.speed, 2.6f);
                if (live && !dropping && !building && passed(beat, dBeat, 4, double(int(x.k * 4)))) burst(x.pos + x.vel * 0.2f, 2.3f, 2.0f, x.side);
                break;
            }
            case Foe::Phaser:
                if (passed(beat, dBeat, 0.5)) x.dir = rot(n, ((i64(beat * 2) + x.id) & 1 ? 1.0f : -1.0f) * 0.9f);
                x.vel = toward(x.vel, x.dir * d.speed, 9);
                x.spin += 3 * dt;
                if (passed(beat, dBeat, 8, x.k > 0.5f ? 4 : 0)) {
                    x.side ^= 1;
                    x.playAt = x.fireAt = -1;
                    emit(Ev::Teleport, x.pos, {}, 2, 0, int(x.type), 0, x.side);
                }
                if (shoots) fan(x.pos, angleOf(to), 2, 0.4f, bs, sd);
                break;
            case Foe::Stereo:
                x.vel = toward(x.vel, n * d.speed, 3);
                x.spin += 0.8f * dt;
                if (shoots && (q.side ? x.hp2 : x.hp) > 0) fan(x.pos, angleOf(to), setup.record < 6 ? 2 : 3, 0.7f, bs, sd);
                break;
            case Foe::Mute:
                x.vel = toward(x.vel, n * d.speed, 3);
                if (live)
                    for (int k = 0; k < players; ++k)
                        if (p[k].side == x.side && len2(p[k].pos - x.pos) < 4.6f * 4.6f) {
                            if (p[k].muted <= 0) emit(Ev::Mute, x.pos, {}, 0, 0, k, 0, x.side);
                            p[k].muted = 0.12f;
                        }
                break;
            default: break;
        }
        if (!x.on) continue;
        // The crowd leaps on the beat with everything else. (What hops or charges has its own time.)
        const float leap = x.type == Foe::Tick || x.type == Foe::Kick || x.type == Foe::Clap || x.type == Foe::Note || x.type == Foe::Siren || x.type == Foe::Glitch || (x.type == Foe::Crackle && x.link >= 0) ? 1.0f : surge;
        if (x.type != Foe::ArpBody && x.type != Foe::Loop) x.pos = inside(x.pos + x.vel * (dt * leap), x.type == Foe::Drone ? 27.0f : 25.2f);
        const float l = len(x.pos);
        if (l < kSpindle + d.r * 0.8f && x.type != Foe::Drone) x.pos = norm(x.pos, n) * (kSpindle + d.r * 0.8f);

        // Touching hurts.
        if (!live || x.y > 0.3f || x.type == Foe::Drone || dropping) continue;
        for (int k = 0; k < players; ++k) {
            const Player& v = p[k];
            if (!v.here || v.down || (x.side != 2 && v.side != x.side)) continue;
            if (len2(v.pos - x.pos) < sq(x.type == Foe::Crackle ? 0.50f : d.r * 0.82f + 0.34f)) hurtPlayer(k, x.pos, x.type == Foe::Crackle ? Why::Swarm : Why::Body);
            if (x.type == Foe::Echo)
                for (const V2& t : x.trail)
                    if (len2(v.pos - t) < sq(0.62f)) hurtPlayer(k, t, Why::Body);
            if (x.type == Foe::Chord && x.link >= 0)  // the lines between them
                for (int m = 0; m < enemies; ++m) {
                    if (m <= i || !e[m].on || e[m].type != Foe::Chord || e[m].link != x.link || x.age < 2 || e[m].age < 2) continue;
                    const V2 s2 = e[m].pos - x.pos, w2 = v.pos - x.pos;
                    const float t2 = sat(dot(w2, s2) / maxv(len2(s2), 1e-4f));
                    if (len2(v.pos - (x.pos + s2 * t2)) < sq(0.42f)) hurtPlayer(k, x.pos + s2 * t2, Why::Beam);
                }
        }
    }
}

}  // namespace rv::sim
