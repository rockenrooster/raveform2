// Somebody to play when nobody does: it looks half a second ahead in sixteen directions and goes where it hurts least.
#include "sim/world.h"

namespace rv::sim {

In Bot::play(const World& w, int who) {
    In in;
    const Player& q = w.p[who];
    if (!q.here || q.down) return in;
    const Trio& T = w.trio[who];
    if (T.open && T.from != trioSeen) {  // which one? (any of them, the weapon's a little rather)
        trioSeen = T.from, pref = rng.i(3);
        while (w.offer[who][pref] < 0) pref = (pref + 1) % 3;
    }
    if (w.phase == Phase::Pick1 || w.phase == Phase::Pick2) {
        const V2 to = (T.open ? T.at[pref] : V2{0, 6}) - q.pos;
        in.move = len(to) > 0.5f ? norm(to) * minv(1.0f, len(to) * 0.6f) : V2{};
        return in;
    }
    think -= kDt;
    if (think > 0) {
        in.move = way;
    } else {
        think = skill < 0 ? 0.34f : (skill == 0 ? 0.20f : (skill == 1 ? 0.09f : 0.05f));
        const bool clumsy = skill < 0;  // somebody new to it: sees what is close, and not all of that
        const float sp = 11.0f;
        float best = 1e9f;
        V2 dir{};
        float stay = 0;
        const float want = w.boss.on ? 11.0f : 8.0f;
        for (int k = 0; k <= 16; ++k) {
            const V2 d = k == 16 ? V2{0, 0} : ddir(kTau * float(k) / 16);
            float cost = 0;
            for (int st = 1; st <= 4; ++st) {
                const float t = 0.14f * float(st);
                const V2 at = q.pos + d * (sp * t);
                const float l = len(at);
                if (l > 24) cost += (l - 24) * 3;
                if (l < 2) cost += 3;
                for (int i = 0; i < w.bullets; ++i) {
                    const Bullet& b = w.b[i];
                    if (!b.on || (b.side != 2 && b.side != q.side)) continue;
                    if (clumsy && (len2(b.pos - q.pos) > 22 || hashf(u32(i) * 13u + u32(w.beat * 0.5)) < 0.30f)) continue;
                    const V2 g = b.pos + b.vel * (clumsy ? 0.0f : t) - at;
                    const float x = len2(g);
                    if (x < 6.5f) cost += (6.5f - x) * (st < 3 ? 1.4f : 0.8f);
                }
                for (int i = 0; i < w.enemies; ++i) {
                    const Enemy& e = w.e[i];
                    if (!e.on || e.birth > 0.8f || (e.side != 2 && e.side != q.side) || e.stun > 0.3f) continue;
                    if (len2(e.pos - q.pos) > 144) continue;
                    if (clumsy && (len2(e.pos - q.pos) > 30 || hashf(u32(e.id) + u32(w.beat * 0.25)) < 0.25f)) continue;
                    const float r = kFoe[int(e.type)].r + 1.4f + (e.type == Foe::Kick && e.state ? 1.6f : 0.0f);
                    const V2 g = e.pos + e.vel * t - at;
                    const float x = len(g);
                    if (x < r + 1.2f) cost += (r + 1.2f - x) * 4;
                }
                for (const Beam& b : w.beam) {
                    if (!b.on || (b.side != 2 && b.side != q.side) || b.warn > (clumsy ? 0.7f : 1.2f)) continue;
                    V2 s = b.b - b.a;
                    const V2 g = at - b.a;
                    if (!clumsy && b.spin != 0 && b.warn <= t / kDt * w.dBeat) s = rot(s, b.spin * (t / kDt * w.dBeat - b.warn));  // it turns
                    const float u = sat(dot(g, s) / maxv(len2(s), 1e-4f)), x = len(at - (b.a + s * u));
                    if (x < b.w + 1.3f) cost += (b.w + 1.3f - x) * 9;
                }
                for (const Blast& b : w.blast) {
                    if (!b.on || (b.side != 2 && b.side != q.side)) continue;
                    const float x = len(at - b.pos);
                    if (x < b.r + 0.6f) cost += (b.r + 0.6f - x) * (b.warn < 1.5f ? 5.0f : 2.0f);
                }
                for (const Ring& b : w.ring) {
                    if (!b.on || b.kind || b.warn > 0.5f || (b.side != 2 && b.side != q.side)) continue;
                    if (clumsy && hashf(u32(b.gap * 977.0f) + 3u) < 0.35f) continue;
                    const V2 g = at - b.pos;
                    const float rad = b.rad + b.speed * t, x = len(g) - rad;
                    const float an = wrapPi(angleOf(g) - b.gap), miss = (an < 0 ? -an : an) - b.gapW * 0.7f;
                    if (b.gapW > 0 && miss < 0) continue;
                    if (x > 0 && x < b.speed * 1.6f && b.gapW > 0) cost += minv(miss * len(g), 12.0f) * 0.35f;  // toward the gap in time
                    if ((x < 0 ? -x : x) > 1.1f) continue;
                    cost += 7;
                }
                if (w.boss.on && !w.boss.dead && w.boss.id == 3) {  // the pendulum's path
                    const V2 ax = ddir(w.boss.part[0].k2);
                    const float x = cross(ax, at), off = x < 0 ? -x : x;
                    if (off < 3.6f) cost += (3.6f - off) * 2.2f;
                }
                if (w.boss.on && !w.boss.dead)
                    for (int i = 0; i < w.boss.parts; ++i) {
                        const BossPart& b = w.boss.part[i];
                        if (!b.on || b.side == 3) continue;
                        const float x = len(at - b.pos);
                        if (x < b.r + 1.8f) cost += (b.r + 1.8f - x) * 4;
                    }
            }
            // Where it would like to be: at arm's length of whoever is nearest, not stuck at the edge, near what helps.
            const V2 at = q.pos + d * 5.0f;
            const int n = w.nearest(at, q.side, 30, true);
            if (n >= 0) {
                const float x = len(w.where(n) - at);
                cost += (x < want ? want - x : (x - want) * 0.5f) * 0.12f;
            } else {
                cost += len(at) * 0.02f;
            }
            for (const Pickup& c : w.pick)
                if (c.on) cost += len(c.pos - at) * 0.10f;
            if (T.open && w.beat > T.from + 0.5) {
                const float now = len(T.at[pref] - q.pos), then = len(T.at[pref] - (q.pos + d * 1.6f));
                cost += now < kOrbR * 0.8f ? (k == 16 ? -2.5f : then * 1.2f) : (then - now) * 0.75f;
            } else {
                float n2 = 90;  // notes lying near
                for (const Loot& c : w.loot)
                    if (c.on) n2 = minv(n2, len2(c.pos - at));
                cost += std::sqrt(n2) * 0.05f;
            }
            if (w.players > 1 && w.p[who ^ 1].here && w.p[who ^ 1].down) cost += minv(len(w.p[who ^ 1].pos - at), 12.0f) * 0.45f;
            if (k < 16) cost -= dot(d, way) * 0.12f;
            else cost += 0.15f, stay = cost;
            cost += rng.f() * (clumsy ? 4.5f : (skill == 0 ? 1.6f : 0.15f));
            if (cost < best) best = cost, dir = d;
        }
        (void)stay;
        way = dir;
        react = best;
        in.move = dir;
    }
    // Flipping: out of danger, away from a side about to end, or to where the crowd is.
    const float ph = float(w.beat - std::floor(w.beat));
    const float off = minv(ph, 1 - ph) / w.dBeat * kDt;
    const bool onBeat = off < 0.05f;
    if (q.flipWait <= 0 && !w.building && !w.dropping && w.phase != Phase::LeadIn) {
        const bool flood = w.dir.floodAt >= 0 && w.dir.floodAt - w.beat < (skill <= 0 ? 2.0 : 1.2) && w.dir.floodSide == q.side;
        const int here = w.alive[q.side], there = w.alive[q.side ^ 1];
        const bool rest = there > here * 1.5f + 6 && q.fresh <= 0;
        const bool scared = react > (skill <= 0 ? 16.0f : 9.0f);
        const Player& o = w.p[who ^ 1];
        const bool help = w.players > 1 && o.here && o.down && o.side != q.side;
        if (flood || scared || help || (rest && (skill < 2 || onBeat))) in.flip = skill < 2 ? true : (onBeat || scared || flood);
        if (skill <= 0 && !flood) in.flip = in.flip && rng.chance(skill < 0 ? 0.008f : 0.03f);
    }
    if (q.hype >= 1 && !w.building && !w.dropping) in.drop = skill > 0 || rng.chance(0.004f);
    return in;
}

}  // namespace rv::sim
