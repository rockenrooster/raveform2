// The swarm: the first game's crowd, come back as lights that dance. (Its owner's rule: the screen is full, and the player wins.) CRACKLES come by
// the dozen in figures: the outline of a shape that turns into the next one on the bar line, a wave rolling over the record, a galaxy, a stream
// along the groove, a spear. Before a drop they gather round the rim; when the beat drops they pour in.
#include "sim/world.h"

namespace rv::sim {

namespace {
bool passed(double b, float db, double every, double off = 0) { return std::floor((b - off) / every + 1e-9) != std::floor((b - double(db) - off) / every + 1e-9); }
V2 toward(V2 v, V2 want, float rate) { return v + (want - v) * minv(rate * kDt, 1.0f); }

// The first game's shapes, corner by corner: its drifter, hound, carom, blink, tether, and a star.
struct Fig {
    int n;
    V2 p[10];
};
const Fig kFig[] = {
    {6, {{1, 0}, {0.5f, 0.866f}, {-0.5f, 0.866f}, {-1, 0}, {-0.5f, -0.866f}, {0.5f, -0.866f}}},
    {4, {{1.2f, 0}, {-0.9f, 0.95f}, {-0.35f, 0}, {-0.9f, -0.95f}}},
    {4, {{0.9f, 0.9f}, {-0.9f, 0.9f}, {-0.9f, -0.9f}, {0.9f, -0.9f}}},
    {8, {{1.25f, 0}, {0.34f, 0.34f}, {0, 1.25f}, {-0.34f, 0.34f}, {-1.25f, 0}, {-0.34f, -0.34f}, {0, -1.25f}, {0.34f, -0.34f}}},
    {3, {{1.2f, 0}, {-0.6f, 1.04f}, {-0.6f, -1.04f}}},
    {10, {{1.2f, 0}, {0.388f, 0.282f}, {0.371f, 1.141f}, {-0.148f, 0.456f}, {-0.971f, 0.705f}, {-0.48f, 0}, {-0.971f, -0.705f}, {-0.148f, -0.456f}, {0.371f, -1.141f}, {0.388f, -0.282f}}},
};
constexpr int kCorners = int(sizeof kFig / sizeof kFig[0]), kFigures = kCorners + 4;

// A point of a figure's outline, u once round it; the round ones breathe with the beat.
V2 outline(int fig, float u, float t) {
    u -= std::floor(u);
    if (fig < kCorners) {
        const Fig& f = kFig[fig];
        float all = 0, l[10];
        for (int i = 0; i < f.n; ++i) l[i] = len(f.p[(i + 1) % f.n] - f.p[i]), all += l[i];
        float at = u * all;
        for (int i = 0; i < f.n; ++i) {
            if (at <= l[i] || i == f.n - 1) return lerp(f.p[i], f.p[(i + 1) % f.n], minv(at / l[i], 1.0f));
            at -= l[i];
        }
    }
    const float a = kTau * u, b = float(std::fmod(double(t), 64.0));
    switch (fig - kCorners) {
        case 0: return ddir(a) * (1 + 0.17f * dsin(6 * a + b * kPi));                                    // a waveform bent into a ring
        case 1: return {1.25f * dsin(a), 0.85f * dsin(2 * a)};                                          // an oscilloscope's figures: one to two,
        case 2: return {1.15f * dsin(2 * a + b * kPi / 8), 1.15f * dsin(3 * a)};                         // two to three,
        default: return {1.15f * dsin(3 * a + b * kPi / 8), 1.15f * dsin(4 * a)};                        // three to four
    }
}
}  // namespace

// Where one of them belongs, `u` along the whole flock.
V2 World::slot(const Flock& f, float u) const {
    const float t = f.t;
    switch (f.shape) {
        case Shape::Figure: {
            const float bar = t * 0.25f, w = sat((bar - std::floor(bar)) * 4 - 3);
            const V2 q = lerp(outline(f.fig, u, t), outline(f.next, u, t), w * w * (3 - 2 * w));
            return f.at + rot(q, f.turn) * f.r;
        }
        case Shape::Wave: {
            const float s = (u - 0.5f) * f.r;
            return f.at + perp(f.dir) * s + f.dir * (1.5f * dsin(s * 0.62f - float(std::fmod(double(t), 64.0)) * kPi * 0.5f));
        }
        case Shape::Galaxy: {
            const float arm = std::floor(u * 3), v = u * 3 - arm;
            return f.at + ddir(f.turn + arm * (kTau / 3) + v * 2.7f) * (1.0f + v * f.r);
        }
        case Shape::Groove: {
            const float d = u * float(f.n) * 0.60f;
            return ddir(f.turn - (f.side ? -1.0f : 1.0f) * d / maxv(f.r, 4.0f)) * (f.r + 0.05f * d);
        }
        case Shape::Spear: {
            const float s = 2 * u - 1, back = s < 0 ? -s : s;
            return f.at - f.dir * (back * f.r) + perp(f.dir) * (s * f.r * 0.62f);
        }
        case Shape::Rim: return ddir(f.turn + kTau * u) * (f.r + 0.45f * dsin(kTau * 9 * u + float(std::fmod(double(t), 64.0)) * kPi));
        case Shape::Pour: {  // in six arms, each a beat behind the next; the ship is where they meet
            const float lag = 1.1f * (1 + dsin(kTau * 6 * u)), s = maxv(0.0f, t - lag);
            const float r = maxv(f.r - 5.2f * s, 3.2f);
            return f.at * minv(s * 0.22f, 1.0f) + ddir(f.turn + kTau * u + 0.16f * s) * r;
        }
    }
    return f.at;
}

int World::muster(Shape shape, int n, int side) {
    int id = -1;
    for (int i = 0; i < kMaxFlocks && id < 0; ++i)
        if (!flock[i].on) id = i;
    n = minv(n, kMaxEnemies - 150 - dust[0] - dust[1]);  // room for the others, always
    if (id < 0 || n < 6) return -1;
    Flock& f = flock[id];
    f = Flock{};
    const Player& q = closest({}, side);
    float a = rng.f() * kTau;
    for (int i = 0; i < 6 && len2(ddir(a) * 22.0f - q.pos) < sq(13.0f); ++i) a += kTau * 0.21f;  // not where the ship is
    f.on = true, f.shape = shape, f.side = u8(side), f.n = f.left = i16(n), f.hue = u8(rng.i(3)), f.k = 0;
    f.fig = u8(rng.i(kFigures)), f.next = u8((f.fig + 1 + rng.i(kFigures - 1)) % kFigures);
    switch (shape) {
        case Shape::Figure: f.r = 1.6f + 0.062f * float(n), f.at = inside(q.pos + norm(ddir(a) * 22.0f - q.pos, ddir(a)) * (9.0f + f.r), 24.0f - f.r), f.turn = a; break;
        case Shape::Wave: f.r = minv(0.66f * float(n), 32.0f), f.at = ddir(a) * 23.5f, f.dir = norm(q.pos * 0.5f - f.at); break;
        case Shape::Galaxy: f.r = 2.4f + 0.055f * float(n), f.at = inside(q.pos + norm(ddir(a) * 22.0f - q.pos, ddir(a)) * (10.0f + f.r * 0.5f), 23.0f - f.r * 0.6f), f.turn = a; break;
        case Shape::Groove: f.r = 23.4f, f.turn = a; break;
        case Shape::Spear: f.r = 1.5f + 0.16f * float(n), f.at = ddir(a) * 21.0f, f.dir = norm(q.pos - f.at); break;
        default: f.turn = a, f.r = 23.6f, f.at = shape == Shape::Pour ? q.pos : V2{}; break;
    }
    const float draw = shape == Shape::Rim ? 11.0f : (shape == Shape::Pour ? 0.0f : 1.6f);  // the outline draws itself; round the rim it takes the whole build, a clock made of them
    for (int i = 0; i < n; ++i) {
        const float u = (float(i) + 0.5f) / float(n);
        Enemy* x = spawn(Foe::Crackle, slot(f, u), side, (shape == Shape::Pour ? 0.4f : 0.8f) + draw * u);
        if (!x) break;
        x->link = i16(id), x->k = u, x->flags = u8(f.hue << 4);
    }
    return id;
}

// They leave the figure and come one by one.
void World::disband(int id) {
    for (int i = 0; i < enemies; ++i)
        if (e[i].on && e[i].type == Foe::Crackle && e[i].link == id) e[i].link = -1, e[i].t = 0;
    flock[id].on = false;
}

void World::stepFlocks() {
    dust[0] = dust[1] = 0;
    for (Flock& f : flock) f.left = 0;
    for (int i = 0; i < enemies; ++i) {
        const Enemy& x = e[i];
        if (!x.on || x.type != Foe::Crackle) continue;
        ++dust[x.side & 1];
        if (x.link >= 0) ++flock[x.link].left;
    }
    for (int id = 0; id < kMaxFlocks; ++id) {
        Flock& f = flock[id];
        if (!f.on) continue;
        if (f.left == 0) {
            f.on = false;
            continue;
        }
        const bool live = active(f.side);
        const float db = dBeat * (live ? 1.0f : 0.25f) * drag, dt = kDt * (live ? 1.0f : 0.25f) * drag, leap = surge;
        const double was = double(f.t);
        f.t += db;
        const bool bar = std::floor(double(f.t) * 0.25) != std::floor(was * 0.25);
        const Player& q = closest(f.at, f.side);
        const V2 to = q.pos - f.at;
        const V2 n = norm(to, f.dir);
        const float dist = len(to);
        bool done = f.left * 10 < f.n * 3;
        switch (f.shape) {
            case Shape::Figure:
                // From one shape to the next on every bar line. When it has the ship nearly inside, it waits to be a ring: that can be read, and shot open.
                if (bar) f.fig = f.next, f.next = u8(dist < f.r * 1.5f ? kCorners : (f.fig + 1 + int(hashf(u32(id) * 77u + u32(f.t)) * float(kFigures - 1))) % kFigures);
                f.turn += 0.30f * db * (id & 1 ? 1.0f : -1.0f);
                if (dist > f.r * 1.35f || (f.fig == kCorners && f.next == kCorners)) f.at += n * (minv(dist, 2.6f + 0.05f * float(setup.record)) * leap * dt);
                if (dist < 1.5f && f.fig == kCorners) f.r = maxv(f.r - 0.22f * db, 2.6f), f.k += db;  // and closes round it
                done = done || f.t > 34 || f.k > 8;
                break;
            case Shape::Wave:
                f.at += f.dir * ((3.4f + 0.10f * float(setup.record)) * leap * dt);
                if (dot(f.at, f.dir) > 21) {  // over the edge: back it comes, wherever the ship is by then
                    if (f.k++ >= 1) done = true;
                    f.dir = norm(q.pos * 0.5f - f.at);
                }
                break;
            case Shape::Galaxy:
                f.turn += 0.62f * db;
                f.at += n * (minv(dist, 1.7f) * leap * dt);
                done = done || f.t > 34;
                break;
            case Shape::Groove:
                f.turn += (f.side ? -1.0f : 1.0f) * (5.6f + 0.15f * float(setup.record)) / maxv(f.r, 4.0f) * leap * dt;
                f.r = maxv(f.r - 0.42f * db, 5.0f);
                done = done || f.t > 46;
                break;
            case Shape::Spear: {  // takes aim for a beat, then runs for three
                const float ph = f.t - std::floor(f.t * 0.25f) * 4;
                if (ph < 1) f.dir = norm(lerp(f.dir, n, 5 * kDt), f.dir);
                else f.at = inside(f.at + f.dir * (11.5f * (1 - 0.25f * ph) * leap * dt), 23.5f);
                done = done || f.t > 24;
                break;
            }
            case Shape::Rim:  // a curtain round the record; as the song climbs it comes nearer
                f.turn += 0.16f * db * (id & 1 ? 1.0f : -1.0f);
                f.r = maxv(f.r - 0.38f * dBeat, 17.0f);
                if (dropping) {
                    f.shape = Shape::Pour, f.t = 0, f.at = q.pos;
                    for (int i = 0; i < enemies; ++i)
                        if (e[i].on && e[i].link == id && e[i].type == Foe::Crackle) e[i].birth = minv(e[i].birth, 0.0f);
                }
                break;
            case Shape::Pour: done = f.t > 6.5f; break;
        }
        if (done) disband(id);
    }
}

// One of them. In a figure it holds its place; alone it circles the ship, and now and then it aims for a beat and on the next dives at it.
void World::stepCrackle(Enemy& x, V2 n, float dist, bool live) {
    if (x.link >= 0) {
        const V2 way = (slot(flock[x.link], x.k) - x.pos) * 7.0f;
        const float l = len(way);
        x.vel = toward(x.vel, l > 19 ? way * (19 / l) : way, 16);
        x.dir = norm(x.vel, x.dir);
        return;
    }
    if (x.state == 2) {  // it takes aim for a beat, in the colour of danger
        x.vel = toward(x.vel, n * -0.8f, 7);
        if (x.t < 0.7f) x.dir = n;
        if (x.t >= 1 || building || dropping) x.state = building || dropping ? 0 : 1, x.t = 0;
        return;
    }
    if (x.state == 1) {
        x.vel = toward(x.vel, x.dir * (7.6f + 0.25f * float(setup.record)), 12);
        if (x.t >= 1.25f) x.state = 0, x.t = 0;
        return;
    }
    const float ring = 3.2f + 2.4f * x.height;
    x.vel = toward(x.vel, n * clampv((dist - ring) * 1.2f, -3.5f, 5.0f) + perp(n) * (x.id & 1 ? 2.7f : -2.7f), 5);
    x.dir = norm(x.vel, x.dir);
    if (live && !building && !dropping && dist < 7.5f && passed(beat, dBeat, 1) && hashf(u32(x.id) * 13u + u32(i64(beat)) * 101u) < (0.05f + 0.016f * float(setup.record)) * hard()) x.state = 2, x.t = 0, x.dir = n;
}

// How many there should be round the ship, by record and by part: what the screen shows is a little more than half of it.
static const float kCrowd[kRecords][2] = {{22, 64}, {62, 92}, {76, 108}, {88, 118}, {96, 126}, {102, 132}, {108, 138}, {114, 144}, {120, 150}, {124, 156}};

void World::crowd() {
    if (setup.mode == Mode::Listen || !passed(beat, dBeat, 1)) return;
    float k = 0;
    if (phase == Phase::Part1 || phase == Phase::Part2) k = dropping ? 2.0f : (building ? 0.0f : (rising ? 1.0f + 0.3f * float(sat((beat - riseFrom) / 16)) : 1.0f));
    else if (phase == Phase::Boss && !boss.dead) k = dropping ? 0.9f : (building ? 0.0f : 0.42f);
    if (k <= 0 || (dropping && beat > dropTo - 3)) return;
    const bool late = phase != Phase::Part1;
    float want = kCrowd[setup.record][late] * k * (setup.level == 0 ? 0.85f : (setup.level == 2 ? 1.1f : 1.0f));
    if (phase == Phase::Part1) want *= 0.45f + 0.55f * float(sat((beat - start) / 28));  // a record begins with a handful
    for (int side = 0; side < 2; ++side) {
        const bool here = active(side);
        if (!here && passed(beat, dBeat, 2)) continue;  // (every beat where the fight is, every other one where it is not)
        const V2 c = closest({}, side).pos;
        int near = 0;
        for (int i = 0; i < enemies; ++i) near += e[i].on && e[i].type == Foe::Crackle && e[i].side == side && len2(e[i].pos - c) < sq(19.0f);
        const float goal = want * (here ? 1.0f : 0.5f);
        const int gap = int(goal) - near;
        if (gap < maxv(9, int(goal * 0.22f))) continue;
        const int kinds = setup.record == 0 && !late ? 2 : (setup.record < 2 ? 3 : (setup.record < 3 ? 4 : 5));
        static const Shape kWay[5] = {Shape::Figure, Shape::Wave, Shape::Groove, Shape::Galaxy, Shape::Spear};
        for (int left = gap, n = 0; left >= 9 && n < (dropping ? 2 : 1); ++n) {
            const Shape shape = dropping && rng.chance(0.4f) ? Shape::Wave : kWay[rng.i(kinds)];
            const int many = clampv(left, 14, shape == Shape::Spear ? 26 : 54);
            muster(shape, many, side), left -= many;
        }
    }
}

}  // namespace rv::sim
